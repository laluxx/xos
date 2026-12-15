/*
 * repl.c
 *
 * Architecture:
 *   - One LLVMContext + one Env live for the whole session.
 *   - One ORC LLJIT instance accumulates modules (one per expression).
 *   - fresh_module(): creates a new LLVMModule + builder, declares runtime
 *     functions, re-declares all env globals/funcs as extern so the verifier
 *     is happy, then hands the module to ORC for incremental linking.
 *   - codegen_expr() from codegen.c is called directly — no reimplementation.
 *   - exit() is shadowed by a macro that longjmps back to the eval loop so
 *     errors don't kill the process.
 */

#include "repl.h"
#include "../HIR/src/hir_sha256.h"
#include "../compiler_diagnostic.h"
#include "codegen.h"
#include "compat.h"
#include "dep.h"
#include "env.h"
#include "features.h"
#include "ffi.h"
#include "infer.h"
#include "module.h"
#include "reader.h"
#include "reader_diagnostic.h"
#include "repl_tui.h"
#include "runtime.h"
#include "typeclass.h"
#include "types.h"
#include "wisp.h"
#if !defined(_WIN32)
#include "../mimg/cache.h"
#include "mimg/control.h"
#endif

#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#if !defined(_WIN32)
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#else
/* winnt.h declares an enum member named TokenType, which collides with the
 * compiler's TokenType typedef.  Keep the Windows SDK name out of this TU. */
#define TokenType WindowsTokenType
#include <windows.h>
#undef TokenType
#define RTLD_DEFAULT NULL
#define RTLD_NOW 0
#define RTLD_GLOBAL 0
static void *dlopen(const char *path, int flags) {
  (void)flags;
  HMODULE module = path ? LoadLibraryA(path) : GetModuleHandleA(NULL);
  return (void *)(uintptr_t)module;
}
static void *dlsym(void *handle, const char *name) {
  FARPROC proc = GetProcAddress((HMODULE)(uintptr_t)handle, name);
  return (void *)(uintptr_t)proc;
}
static const char *dlerror(void) {
  static char message[128];
  snprintf(message, sizeof(message), "Windows loader error %lu",
           (unsigned long)GetLastError());
  return message;
}
#endif

#include <readline/history.h>
#include <readline/keymaps.h>
#include <readline/readline.h>
#include <signal.h>

#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <llvm-c/Error.h>
#include <llvm-c/LLJIT.h>
#include <llvm-c/Orc.h>
#include <llvm-c/Support.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>
#include <llvm-c/Transforms/PassBuilder.h>
#include <llvm/Config/llvm-config.h>

/* Arm the reader escape point. Usage:
 *   REPL_PARSE(var, source)  — sets var to the parsed AST or NULL on error */
#define REPL_PARSE(out, src)                                                   \
  do {                                                                         \
    g_reader_escape_set = true;                                                \
    if (setjmp(g_reader_escape) != 0) {                                        \
      g_reader_escape_set = false;                                             \
      (out) = NULL;                                                            \
    } else {                                                                   \
      (out) = parse(src);                                                      \
      g_reader_escape_set = false;                                             \
    }                                                                          \
  } while (0)

#define REPL_PARSE_ALL(out, src, filename)                                     \
  do {                                                                         \
    (out) = (ASTList){0};                                                      \
    g_reader_escape_set = true;                                                \
    if (setjmp(g_reader_escape) != 0) {                                        \
      g_reader_escape_set = false;                                             \
      (out) = (ASTList){0};                                                    \
    } else {                                                                   \
      (out) = wisp_parse_all((src), (filename));                               \
      g_reader_escape_set = false;                                             \
    }                                                                          \
  } while (0)

/* -------------------------------------------------------------------------
 * Error recovery: shadow exit() so codegen errors don't kill the process.
 * Only active while g_in_eval is true.
 * ------------------------------------------------------------------------- */
#if defined(_WIN32)
typedef jmp_buf repl_jmp_buf;
#define repl_setjmp(env) setjmp(env)
#define repl_longjmp(env, val) longjmp(env, val)
#else
typedef sigjmp_buf repl_jmp_buf;
#define repl_setjmp(env) sigsetjmp(env, 1)
#define repl_longjmp(env, val) siglongjmp(env, val)
#endif

static repl_jmp_buf g_repl_escape;
static repl_jmp_buf g_repl_input_escape;
static bool g_in_eval = false;
static const char *g_active_source_name = "<input>";
static volatile sig_atomic_t g_input_escape_armed = 0;
static volatile sig_atomic_t g_interrupted = 0;
static volatile sig_atomic_t g_repl_tui_mode = 0;
static volatile sig_atomic_t g_repl_json_diagnostics = 0;

static void repl_sigint_handler(int sig) {
  (void)sig;
  g_interrupted = 1;
  rt_interrupted = 1;
  // NO arena_reset here — the arena is still live on the call stack
  if (!g_repl_tui_mode)
    write(STDERR_FILENO, "\n", 1);
  if (!g_in_eval && g_input_escape_armed)
    repl_longjmp(g_repl_input_escape, 1);
}

/* Catch SIGSEGV/SIGBUS from JIT-compiled code and longjmp back to the
 * eval loop so the REPL stays alive instead of crashing the process. */
static void repl_signal_handler(int sig) {
  /* Reinstall ourselves immediately so the next crash is also caught */
  signal(SIGSEGV, repl_signal_handler);
#if !defined(_WIN32)
  signal(SIGBUS, repl_signal_handler);
#endif
  if (g_in_eval) {
    g_in_eval = false; /* prevent re-entrancy */
                       /* Use write() — async-signal-safe, unlike fprintf */
    if (g_repl_json_diagnostics) {
#if !defined(_WIN32)
      if (sig == SIGBUS) {
        static const char bus_json[] =
            "{\"schema_version\":1,\"code\":\"MON-00262\","
            "\"name\":\"runtime-crash\",\"severity\":\"error\","
            "\"original_severity\":\"error\",\"warning_flag\":null,"
            "\"message\":\"runtime crash (SIGBUS) in JIT code\","
            "\"notes\":[],\"primary_span\":{\"file\":null,\"line\":0,"
            "\"column\":0,\"end_line\":0,\"end_column\":0}}\n";
        write(STDERR_FILENO, bus_json, sizeof(bus_json) - 1);
      } else
#endif
      {
        static const char segv_json[] =
            "{\"schema_version\":1,\"code\":\"MON-00262\","
            "\"name\":\"runtime-crash\",\"severity\":\"error\","
            "\"original_severity\":\"error\",\"warning_flag\":null,"
            "\"message\":\"runtime crash (SIGSEGV) in JIT code\","
            "\"notes\":[],\"primary_span\":{\"file\":null,\"line\":0,"
            "\"column\":0,\"end_line\":0,\"end_column\":0}}\n";
        write(STDERR_FILENO, segv_json, sizeof(segv_json) - 1);
      }
    } else {
#if !defined(_WIN32)
      if (sig == SIGBUS) {
        static const char bus_msg[] =
            "\nerror[MON-00262]: runtime crash (SIGBUS) in JIT code\n";
        write(STDERR_FILENO, bus_msg, sizeof(bus_msg) - 1);
      } else
#endif
      {
        static const char segv_msg[] =
            "\nerror[MON-00262]: runtime crash (SIGSEGV) in JIT code\n";
        write(STDERR_FILENO, segv_msg, sizeof(segv_msg) - 1);
      }
    }
    repl_longjmp(g_repl_escape, 99);
  }
  /* Not in eval: restore default and re-raise for core dump */
  signal(sig, SIG_DFL);
  raise(sig);
}

static jmp_buf *g_assert_jmp_ptr = NULL;

void __monad_assert_fail(const char *label) {
  char message[1024];
  snprintf(message, sizeof(message), "assertion failed: %s",
           label ? label : "assertion");
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_RUNTIME_ASSERTION_FAILED,
                      g_active_source_name, 0, 0, 0, 0, message);
  if (g_assert_jmp_ptr)
    longjmp(*g_assert_jmp_ptr, 1);
  abort();
}

static void repl_clear_diagnostic(REPLContext *ctx) {
  free(ctx->diagnostic_source);
  free(ctx->diagnostic_message);
  free(ctx->diagnostic_output);
  ctx->diagnostic_source = ctx->diagnostic_message = ctx->diagnostic_output =
      NULL;
  memset(&ctx->diagnostic, 0, sizeof(ctx->diagnostic));
}

static void repl_capture_diagnostic(REPLContext *ctx,
                                    monad_compiler_phase_t phase,
                                    MonDiagnosticId id, const char *file,
                                    unsigned line, unsigned column,
                                    unsigned end_column, const char *message,
                                    const char *source_text, const char *help,
                                    bool already_emitted) {
  char fallback_message[128];
  if (id == MON_DIAG_NONE) {
    id = MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING;
  } else {
    const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
    if (!descriptor) {
      snprintf(fallback_message, sizeof(fallback_message),
               "emission referenced unregistered diagnostic ID %u",
               (unsigned)id);
      message = fallback_message;
      id = MON_DIAG_INTERNAL_UNREGISTERED_DIAGNOSTIC_ID;
    } else if (descriptor->status == MON_DIAG_RETIRED) {
      snprintf(fallback_message, sizeof(fallback_message),
               "emission referenced retired diagnostic ID %u", (unsigned)id);
      message = fallback_message;
      id = MON_DIAG_INTERNAL_RETIRED_DIAGNOSTIC_EMITTED;
    }
  }
  const char *code = mon_diag_code(id);
  repl_clear_diagnostic(ctx);
  ctx->diagnostic_source = strdup(file ? file : "<input>");
  ctx->diagnostic_message = strdup(message ? message : "unknown error");
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
  const char *captured_message =
      ctx->diagnostic_message ? ctx->diagnostic_message : descriptor->summary;
  MonDiagnosticSeverity effective_severity =
      mon_diag_effective_severity(&ctx->cg.diagnostic_policy, id);
  monad_compiler_diagnostic_severity_t severity =
      effective_severity == MON_DIAG_WARNING ? MONAD_COMPILER_DIAGNOSTIC_WARNING
      : effective_severity == MON_DIAG_FATAL ? MONAD_COMPILER_DIAGNOSTIC_FATAL
      : effective_severity == MON_DIAG_INTERNAL
          ? MONAD_COMPILER_DIAGNOSTIC_INTERNAL
      : effective_severity == MON_DIAG_INFORMATION
          ? MONAD_COMPILER_DIAGNOSTIC_INFORMATION
      : effective_severity == MON_DIAG_HINT ? MONAD_COMPILER_DIAGNOSTIC_HINT
      : effective_severity == MON_DIAG_NOTE ? MONAD_COMPILER_DIAGNOSTIC_NOTE
                                            : MONAD_COMPILER_DIAGNOSTIC_ERROR;
  ctx->diagnostic =
      (monad_compiler_diagnostic_t){.struct_size = sizeof(ctx->diagnostic),
                                    .severity = severity,
                                    .phase = phase,
                                    .code = code,
                                    .source_name = ctx->diagnostic_source,
                                    .line = line,
                                    .column = column,
                                    .message = ctx->diagnostic_message};
  bool formatted = mon_diag_format_source_with_help(
      &ctx->cg.diagnostic_policy, id, ctx->diagnostic_source, line, column,
      line, end_column, captured_message, source_text, help,
      &ctx->diagnostic_output, NULL);
  if (!formatted && !already_emitted) {
    (void)mon_diag_emit_source_with_help(
        stderr, &ctx->cg.diagnostic_policy, id, ctx->diagnostic_source, line,
        column, line, end_column, captured_message, source_text, help);
  }
  snprintf(ctx->last_diagnostic, sizeof(ctx->last_diagnostic), "%s",
           ctx->diagnostic_output ? ctx->diagnostic_output : "");
  if (!ctx->diagnostic_output &&
      !(descriptor->default_severity == MON_DIAG_WARNING &&
        !mon_diag_warning_enabled(&ctx->cg.diagnostic_policy, id)))
    snprintf(ctx->last_diagnostic, sizeof(ctx->last_diagnostic), "%s[%s]: %s",
             mon_diag_severity_name(effective_severity), code,
             captured_message);
}

static bool repl_source_span_bytes(const char *source, unsigned line,
                                   unsigned column, unsigned end_column,
                                   size_t *byte_start, size_t *byte_end) {
  if (!source || !line || !column || !byte_start || !byte_end)
    return false;
  const char *line_start = source;
  unsigned source_line = 1;
  while (source_line < line && *line_start) {
    if (*line_start == '\n')
      source_line++;
    line_start++;
  }
  if (source_line != line)
    return false;
  const char *line_end = strchr(line_start, '\n');
  size_t line_length =
      line_end ? (size_t)(line_end - line_start) : strlen(line_start);
  size_t start_column = (size_t)column - 1;
  if (start_column > line_length)
    start_column = line_length;
  size_t finish_column = end_column > 0 ? (size_t)end_column - 1 : start_column;
  if (finish_column < start_column)
    finish_column = start_column;
  if (finish_column > line_length)
    finish_column = line_length;
  size_t line_offset = (size_t)(line_start - source);
  *byte_start = line_offset + start_column;
  *byte_end = line_offset + finish_column;
  return true;
}

static void repl_capture_codegen_diagnostic(REPLContext *ctx) {
  if (!ctx || ctx->cg.last_diagnostic_id == MON_DIAG_NONE) {
    if (ctx)
      snprintf(ctx->last_diagnostic, sizeof(ctx->last_diagnostic), "%s",
               ctx->cg.error_msg[0] ? ctx->cg.error_msg
                                    : "code generation failed");
    return;
  }
  unsigned line = ctx->cg.last_diagnostic_line > 0
                      ? (unsigned)ctx->cg.last_diagnostic_line
                      : 0;
  unsigned column = ctx->cg.last_diagnostic_column > 0
                        ? (unsigned)ctx->cg.last_diagnostic_column
                        : 0;
  unsigned end_column = ctx->cg.last_diagnostic_end_column > 0
                            ? (unsigned)ctx->cg.last_diagnostic_end_column
                            : 0;
  const char *source_text = original_source ? original_source : current_source;
  repl_capture_diagnostic(ctx, MONAD_COMPILER_PHASE_CODEGEN,
                          ctx->cg.last_diagnostic_id, parser_get_filename(),
                          line, column, end_column, ctx->cg.error_msg,
                          source_text, NULL, true);
  (void)repl_source_span_bytes(source_text, line, column, end_column,
                               &ctx->diagnostic.byte_start,
                               &ctx->diagnostic.byte_end);
}

typedef struct {
  REPLContext *context;
  const char *source;
} ReplReaderSink;
static void repl_reader_diagnostic(void *opaque, const ReaderDiagnostic *d) {
  ReplReaderSink *sink = opaque;
  REPLContext *ctx = sink->context;
  const char *source = sink->source ? sink->source : "";
  const char *begin = source;
  for (int line = 1; line < d->line && *begin; ++line) {
    const char *next = strchr(begin, '\n');
    begin = next ? next + 1 : begin + strlen(begin);
  }
  const char *end = strchr(begin, '\n');
  size_t length = end ? (size_t)(end - begin) : strlen(begin);
  size_t column = d->column > 0 ? (size_t)d->column - 1 : 0;
  if (column > length)
    column = length;
  size_t end_column = d->end_column > 0 ? (size_t)d->end_column - 1 : column;
  if (end_column < column)
    end_column = column;
  if (end_column > length)
    end_column = length;
  size_t line_offset = (size_t)(begin - source);
  repl_capture_diagnostic(ctx, MONAD_COMPILER_PHASE_PARSE,
                          d->id != MON_DIAG_NONE
                              ? d->id
                              : MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING,
                          d->filename, d->line > 0 ? (unsigned)d->line : 0,
                          d->column > 0 ? (unsigned)d->column : 0,
                          d->end_column > 0 ? (unsigned)d->end_column : 0,
                          d->message, source, d->hint, false);
  ctx->diagnostic.byte_start = line_offset + column;
  ctx->diagnostic.byte_end = line_offset + end_column;
}

typedef struct RuntimeCallbackGuard {
  jmp_buf escape;
  struct RuntimeCallbackGuard *previous;
  REPLContext *context;
} RuntimeCallbackGuard;

static _Thread_local RuntimeCallbackGuard *runtime_callback_guard;

bool repl_call_closure_guarded(REPLContext *ctx, RuntimeValue *closure,
                               int argc, RuntimeValue **argv,
                               RuntimeValue **result) {
  if (!ctx || !closure || !result || argc < 0)
    return false;
  if (!runtime_callback_guard)
    repl_clear_diagnostic(ctx);
  RuntimeCallbackGuard guard = {.previous = runtime_callback_guard,
                                .context = ctx};
  runtime_callback_guard = &guard;
  *result = NULL;
  if (setjmp(guard.escape)) {
    runtime_callback_guard = guard.previous;
    return false;
  }
  *result = rt_closure_calln(closure, argc, argv);
  runtime_callback_guard = guard.previous;
  return true;
}

void __monad_runtime_error(const char *file, long line, long col,
                           const char *msg) {
  if (runtime_callback_guard) {
    RuntimeCallbackGuard *guard = runtime_callback_guard;
    repl_capture_diagnostic(
        guard->context, MONAD_COMPILER_PHASE_RUNTIME, MON_DIAG_RUNTIME_FAILURE,
        file, line > 0 ? (unsigned)line : 0, col > 0 ? (unsigned)col : 0, 0,
        msg, NULL, NULL, false);
    longjmp(guard->escape, 1);
  }
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_RUNTIME_FAILURE,
                      file ? file : g_active_source_name,
                      line > 0 ? (uint32_t)line : 0,
                      col > 0 ? (uint32_t)col : 0, 0, 0, msg);
  if (g_assert_jmp_ptr)
    longjmp(*g_assert_jmp_ptr, 1);
  if (g_in_eval) {
    g_in_eval = false;
    repl_longjmp(g_repl_escape, 1);
  }
  abort();
}

void repl_raise_language_error(const char *message) {
  __monad_runtime_error("<host primitive>", 0, 0, message);
}

/* -------------------------------------------------------------------------
 * Globals
 * ------------------------------------------------------------------------- */
/* Wrapper name is unique per expression so ORC lookup always resolves the
 * current module's entry point. Format: __repl_wrap_N */
#define WRAPPER_FMT "__repl_wrap_%u"
static char g_wrapper_name[64] = "__repl_wrap_0";
static unsigned int g_wrapper_seq = 0;

static REPLContext *g_repl_ctx = NULL;
static char **g_repl_source_directories;
static size_t g_repl_source_directory_count;

static void repl_set_last_diagnostic(REPLContext *ctx, const char *message) {
  if (!ctx)
    return;
  snprintf(ctx->last_diagnostic, sizeof(ctx->last_diagnostic), "%s",
           message && *message ? message : "Monad evaluation failed");
}

typedef struct {
  char name[256];
} OrcDefinedSym;
#define MAX_ORC_DEFINED 8192
static OrcDefinedSym g_orc_defined[MAX_ORC_DEFINED];
static int g_orc_defined_count = 0;

struct ReplClosureEnvSlot {
  uint8_t key[32];
  void *value;
  struct ReplClosureEnvSlot *next;
};

static void repl_capture_backend_error(void *opaque, LLVMErrorRef err) {
  REPLContext *ctx = opaque;
  if (!ctx || !err)
    return;
  char *message = LLVMGetErrorMessage(err);
  snprintf(ctx->backend_error, sizeof(ctx->backend_error), "%s",
           message ? message : "unknown compiler backend failure");
  ctx->backend_error_pending = true;
  LLVMDisposeErrorMessage(message);
}

static void repl_report_llvm_error(REPLContext *ctx, const char *prefix,
                                   LLVMErrorRef err) {
  if (!err)
    return;
  char *msg = LLVMGetErrorMessage(err);
  const char *reported = msg;
  if (ctx && ctx->backend_error_pending && ctx->backend_error[0])
    reported = ctx->backend_error;
  MonDiagnosticId id = MON_DIAG_INTERNAL_REPL_BACKEND_FAILURE;
  if (reported && strstr(reported, "Symbols not found:"))
    id = MON_DIAG_REPL_HOST_BINDING_UNAVAILABLE;
  else if (reported && strstr(reported, "materialize"))
    id = MON_DIAG_REPL_JIT_MATERIALIZATION_FAILED;
  else if (reported && strstr(reported, "lookup"))
    id = MON_DIAG_REPL_SYMBOL_RESOLUTION_FAILED;
  char diagnostic[2048];
  snprintf(diagnostic, sizeof(diagnostic), "%.160s: %.1800s",
           prefix ? prefix : "REPL LLVM JIT failure",
           reported ? reported : "unknown LLVM error");
  repl_set_last_diagnostic(ctx, diagnostic);
  MonDiagnosticPolicy default_policy;
  const MonDiagnosticPolicy *policy = ctx ? &ctx->cg.diagnostic_policy : NULL;
  if (!policy) {
    mon_diag_policy_init(&default_policy);
    policy = &default_policy;
  }
  if (mon_diag_emit(stderr, policy, id, parser_get_filename(), 0, 0, 0, 0,
                    diagnostic) &&
      ctx && ctx->cg.diagnostic_failed)
    *ctx->cg.diagnostic_failed = true;
  if (ctx) {
    ctx->backend_error[0] = '\0';
    ctx->backend_error_pending = false;
  }
  LLVMDisposeErrorMessage(msg);
}

static bool orc_symbol_already_defined(const char *name) {
  for (int i = 0; i < g_orc_defined_count; i++)
    if (strcmp(g_orc_defined[i].name, name) == 0)
      return true;
  return false;
}

static void orc_note_defined_symbol(const char *name) {
  if (!name || !*name || orc_symbol_already_defined(name))
    return;
  if (g_orc_defined_count >= MAX_ORC_DEFINED)
    return;
  strncpy(g_orc_defined[g_orc_defined_count].name, name,
          sizeof(g_orc_defined[g_orc_defined_count].name) - 1);
  g_orc_defined[g_orc_defined_count]
      .name[sizeof(g_orc_defined[g_orc_defined_count].name) - 1] = '\0';
  g_orc_defined_count++;
}

static bool repl_orc_define_absolute(REPLContext *ctx, const char *name,
                                     void *addr, bool callable) {
  if (!ctx || !ctx->jit || !ctx->jd || !name || !*name || !addr)
    return true;
  if (orc_symbol_already_defined(name))
    return true;

  LLVMOrcSymbolStringPoolEntryRef interned =
      LLVMOrcLLJITMangleAndIntern(ctx->jit, name);
  LLVMOrcCSymbolMapPair pair;
  memset(&pair, 0, sizeof(pair));
  pair.Name = interned;
  pair.Sym.Address = (LLVMOrcExecutorAddress)(uintptr_t)addr;
  pair.Sym.Flags.GenericFlags =
      LLVMJITSymbolGenericFlagsExported |
      (callable ? LLVMJITSymbolGenericFlagsCallable : 0);
  pair.Sym.Flags.TargetFlags = 0;

  LLVMOrcMaterializationUnitRef mu = LLVMOrcAbsoluteSymbols(&pair, 1);
  LLVMErrorRef err = LLVMOrcJITDylibDefine(ctx->jd, mu);
  if (err) {
    repl_report_llvm_error(ctx, "REPL: ORC absolute symbol definition failed",
                           err);
    return false;
  }

  orc_note_defined_symbol(name);
  return true;
}

static void repl_closure_env_symbol_name(const uint8_t key[32], char *name,
                                         size_t capacity) {
  static const char hex[] = "0123456789abcdef";
  const char prefix[] = "__monad_closure_env_";
  size_t prefix_size = sizeof(prefix) - 1;
  if (!name || capacity < prefix_size + sizeof(uint8_t) * 64 + 1)
    return;
  memcpy(name, prefix, prefix_size);
  for (size_t i = 0; i < 32; ++i) {
    name[prefix_size + i * 2] = hex[key[i] >> 4];
    name[prefix_size + i * 2 + 1] = hex[key[i] & 0x0f];
  }
  name[prefix_size + 64] = '\0';
}

static bool repl_register_closure_env_slot(REPLContext *ctx, const char *name,
                                           const char *symbol,
                                           void *closure_env,
                                           uint8_t out_key[32],
                                           bool *out_key_valid) {
  if (!ctx || !name || !symbol || !out_key || !out_key_valid)
    return false;
  memset(out_key, 0, 32);
  *out_key_valid = false;
  if (!closure_env)
    return true;

  HIRSha256 hash;
  uint8_t key[32];
  static const char domain[] = "monad-host-closure-env-v1";
  hir_graph_sha256_init(&hash);
  hir_graph_sha256_update(&hash, domain, sizeof(domain));
  hir_graph_sha256_update(&hash, name, strlen(name) + 1);
  hir_graph_sha256_update(&hash, symbol, strlen(symbol) + 1);
  hir_graph_sha256_final(&hash, key);

  ReplClosureEnvSlot *slot = ctx->closure_env_slots;
  while (slot && memcmp(slot->key, key, sizeof(key)) != 0)
    slot = slot->next;
  if (slot) {
    slot->value = closure_env;
    memcpy(out_key, key, sizeof(key));
    *out_key_valid = true;
    return true;
  }

  slot = calloc(1, sizeof(*slot));
  if (!slot)
    return false;
  memcpy(slot->key, key, sizeof(key));
  slot->value = closure_env;
  char slot_name[96];
  repl_closure_env_symbol_name(key, slot_name, sizeof(slot_name));
  if (!slot_name[0]) {
    free(slot);
    return false;
  }

  LLVMOrcSymbolStringPoolEntryRef interned =
      LLVMOrcLLJITMangleAndIntern(ctx->jit, slot_name);
  LLVMOrcCSymbolMapPair pair;
  memset(&pair, 0, sizeof(pair));
  pair.Name = interned;
  pair.Sym.Address = (LLVMOrcExecutorAddress)(uintptr_t)&slot->value;
  pair.Sym.Flags.GenericFlags = LLVMJITSymbolGenericFlagsExported;
  LLVMOrcMaterializationUnitRef mu = LLVMOrcAbsoluteSymbols(&pair, 1);
  LLVMErrorRef err = LLVMOrcJITDylibDefine(ctx->jd, mu);
  if (err) {
    repl_report_llvm_error(
        ctx, "REPL: closure environment symbol registration failed", err);
    free(slot);
    return false;
  }

  slot->next = ctx->closure_env_slots;
  ctx->closure_env_slots = slot;
  memcpy(out_key, key, sizeof(key));
  *out_key_valid = true;
  return true;
}

static void repl_free_closure_env_slots(REPLContext *ctx) {
  ReplClosureEnvSlot *slot = ctx ? ctx->closure_env_slots : NULL;
  while (slot) {
    ReplClosureEnvSlot *next = slot->next;
    free(slot);
    slot = next;
  }
  if (ctx)
    ctx->closure_env_slots = NULL;
}

// Host-side table mapping variable name -> malloc'd layout heap pointer
typedef struct {
  char name[256];
  void *ptr;
} LayoutPtr;
#define MAX_LAYOUT_PTRS 1024
static LayoutPtr g_layout_ptrs[MAX_LAYOUT_PTRS];
static int g_layout_ptr_count = 0;

static void layout_ptr_set(const char *name, void *ptr) {
  for (int i = 0; i < g_layout_ptr_count; i++) {
    if (strcmp(g_layout_ptrs[i].name, name) == 0) {
      g_layout_ptrs[i].ptr = ptr;
      return;
    }
  }
  if (g_layout_ptr_count < MAX_LAYOUT_PTRS) {
    strncpy(g_layout_ptrs[g_layout_ptr_count].name, name, 255);
    g_layout_ptrs[g_layout_ptr_count].ptr = ptr;
    g_layout_ptr_count++;
  }
}

static void *layout_ptr_get(const char *name) {
  for (int i = 0; i < g_layout_ptr_count; i++)
    if (strcmp(g_layout_ptrs[i].name, name) == 0)
      return g_layout_ptrs[i].ptr;
  return NULL;
}

// Called from JIT-compiled code to register a layout heap pointer
__attribute__((weak)) void __layout_ptr_set(const char *name, void *ptr) {
  layout_ptr_set(name, ptr);
}

// Called from JIT-compiled code to retrieve a layout heap pointer
__attribute__((weak)) void *__layout_ptr_get(const char *name) {
  void *result = layout_ptr_get(name);
  return result;
}

/* -------------------------------------------------------------------------
 * Runtime symbol table
 *
 * ORC can resolve exported process symbols through its process generator.
 * On Windows and static-link-heavy builds that is not enough, so the REPL
 * also defines known runtime host addresses as absolute ORC symbols once
 * during initialization.
 * ------------------------------------------------------------------------- */
typedef struct {
  const char *name;
  void *addr;
} RTSym;

/* Populate the table lazily once using direct host addresses. */
static RTSym g_rt_syms[256];
static int g_rt_sym_count = 0;

static void rt_sym_table_init(void) {
  if (g_rt_sym_count > 0)
    return;

#define ADD(n)                                                                 \
  do {                                                                         \
    g_rt_syms[g_rt_sym_count].name = #n;                                       \
    g_rt_syms[g_rt_sym_count].addr = (void *)(uintptr_t)&n;                    \
    g_rt_sym_count++;                                                          \
  } while (0)

  // Runtime list
  ADD(rt_ast_to_runtime_value);
  ADD(rt_list_car);
  ADD(rt_list_cdr);
  ADD(rt_list_cons);
  ADD(rt_list_nth);
  ADD(rt_list_length);
  ADD(rt_list_append_lists);
  ADD(rt_list_copy);
  ADD(rt_make_list);
  ADD(rt_list_empty);
  ADD(rt_thunk_of_value);
  ADD(rt_equal_p);
  ADD(rt_list_lazy_cons);
  ADD(rt_list_is_empty_list);
  ADD(rt_thunk_create);
  ADD(rt_force);
  ADD(rt_list_range);
  ADD(rt_list_from);
  ADD(rt_list_from_step);
  ADD(rt_list_take);
  ADD(rt_list_drop);
  ADD(rt_value_thunk);
  ADD(rt_string_take);
  ADD(rt_string_drop);
  ADD(rt_string_byte);

  // Map
  ADD(rt_map_new);
  ADD(rt_map_assoc);
  ADD(rt_map_assoc_mut);
  ADD(rt_map_dissoc);
  ADD(rt_map_dissoc_mut);
  ADD(rt_map_get);
  ADD(rt_map_contains);
  ADD(rt_map_find);
  ADD(rt_map_count);
  ADD(rt_map_keys);
  ADD(rt_map_vals);
  ADD(rt_map_merge);
  ADD(rt_value_map);
  ADD(rt_unbox_map);

  // Set
  ADD(rt_set_new);
  ADD(rt_set_of);
  ADD(rt_set_from_list);
  ADD(rt_set_from_array);
  ADD(rt_set_contains);
  ADD(rt_set_conj);
  ADD(rt_set_disj);
  ADD(rt_set_conj_mut);
  ADD(rt_set_disj_mut);
  ADD(rt_set_get);
  ADD(rt_set_count);
  ADD(rt_set_seq);
  ADD(rt_value_set);
  ADD(rt_unbox_set);

  ADD(rt_set_foldl);
  ADD(rt_set_map);
  ADD(rt_set_filter);
  ADD(rt_closure_calln);
  ADD(rt_value_closure);

  ADD(__layout_ptr_set);
  ADD(__layout_ptr_get);
  ADD(__monad_runtime_error);
  ADD(__print_i128);
  ADD(__print_u128);
  ADD(rt_closure_calln);
  ADD(rt_closure_get_env);

  /* Unboxing */
  ADD(rt_unbox_int);
  ADD(rt_unbox_float);
  ADD(rt_unbox_char);
  ADD(rt_unbox_string);
  ADD(rt_unbox_list);
  ADD(rt_string_to_list);
  ADD(rt_value_is_nil);
  ADD(rt_print_value_newline);

  /* Value constructors */
  ADD(rt_value_int);
  ADD(rt_value_float);
  ADD(rt_value_char);
  ADD(rt_value_string);
  ADD(rt_value_symbol);
  ADD(rt_value_keyword);
  ADD(rt_value_array);
  ADD(rt_array_set);
  ADD(rt_array_get);
  ADD(rt_array_length);
  ADD(rt_value_list);
  ADD(rt_value_nil);
  ADD(rt_print_value);
  ADD(rt_print_list);
  /* Ratio */
  ADD(rt_value_ratio);
  ADD(rt_ratio_add);
  ADD(rt_ratio_sub);
  ADD(rt_ratio_mul);
  ADD(rt_ratio_div);
  ADD(rt_ratio_to_int);
  ADD(rt_ratio_to_float);
  /* C stdlib used by codegen */
  ADD(printf);
  ADD(sprintf);
  ADD(fprintf);
  ADD(strlen);
  ADD(strcmp);
  ADD(strdup);
  ADD(malloc);
  ADD(calloc);
  ADD(memset);
  ADD(free);
  ADD(abort);
#undef ADD
}

static bool repl_orc_define_host_symbols(REPLContext *ctx) {
  for (int i = 0; i < g_rt_sym_count; i++) {
    if (!repl_orc_define_absolute(ctx, g_rt_syms[i].name, g_rt_syms[i].addr,
                                  true))
      return false;
  }
  if (!repl_orc_define_absolute(ctx, "__monad_assert_fail",
                                (void *)__monad_assert_fail, true))
    return false;
  return true;
}

static LLVMTargetMachineRef
repl_orc_create_target_machine(LLVMCodeGenOptLevel level) {
  char *triple = LLVMGetDefaultTargetTriple();
  if (!triple)
    return NULL;

  LLVMTargetRef target = NULL;
  char *target_err = NULL;
  if (LLVMGetTargetFromTriple(triple, &target, &target_err) != 0 || !target) {
    if (target_err)
      LLVMDisposeMessage(target_err);
    LLVMDisposeMessage(triple);
    return NULL;
  }
  if (target_err)
    LLVMDisposeMessage(target_err);

  char *cpu = LLVMGetHostCPUName();
  char *features = LLVMGetHostCPUFeatures();
  LLVMTargetMachineRef tm = LLVMCreateTargetMachine(
      target, triple, cpu ? cpu : "generic", features ? features : "", level,
      LLVMRelocDefault, LLVMCodeModelDefault);

  if (features)
    LLVMDisposeMessage(features);
  if (cpu)
    LLVMDisposeMessage(cpu);
  LLVMDisposeMessage(triple);
  return tm;
}

static void repl_orc_configure_module(REPLContext *ctx, LLVMModuleRef mod,
                                      LLVMTargetMachineRef tm) {
  if (!mod)
    return;

  char *triple = LLVMGetDefaultTargetTriple();
  if (triple) {
    LLVMSetTarget(mod, triple);
    LLVMDisposeMessage(triple);
  }

  if (ctx && ctx->jit) {
    const char *layout = LLVMOrcLLJITGetDataLayoutStr(ctx->jit);
    if (layout && *layout) {
      LLVMSetDataLayout(mod, layout);
      return;
    }
  }

  if (!tm)
    return;
  LLVMTargetDataRef data = LLVMCreateTargetDataLayout(tm);
  if (!data)
    return;

  char *layout = LLVMCopyStringRepOfTargetData(data);
  if (layout) {
    LLVMSetDataLayout(mod, layout);
    LLVMDisposeMessage(layout);
  }
  LLVMDisposeTargetData(data);
}

static bool repl_orc_run_pass_pipeline(REPLContext *ctx, LLVMModuleRef mod,
                                       LLVMTargetMachineRef tm) {
  LLVMPassBuilderOptionsRef opts = LLVMCreatePassBuilderOptions();
  if (!opts)
    return true;

  /* close_and_run already verifies the wrapper and complete module before
   * handing it to ORC.  LLVM's per-pass verifier repeats that work after
   * every O0 pass and is disproportionately expensive for Glemax, which
   * submits many small live-image forms.  Keep it opt-in for compiler
   * debugging while making the normal embedding path pay for one verifier
   * pass, not dozens. */
  LLVMPassBuilderOptionsSetVerifyEach(opts,
                                      getenv("MONAD_REPL_VERIFY_EACH") ? 1 : 0);
  LLVMErrorRef err = LLVMRunPasses(mod, "default<O0>", tm, opts);
  LLVMDisposePassBuilderOptions(opts);
  if (err) {
    repl_report_llvm_error(ctx, "REPL: ORC pass pipeline failed", err);
    return false;
  }
  return true;
}

/* -------------------------------------------------------------------------
 * Re-declare env globals/funcs as extern in the current module
 *
 * LLVM verifier rejects IR that references globals from a different module.
 * We add extern declarations so the verifier passes, and the JIT resolves
 * them through ORC's accumulated JITDylib symbol table.
 * ------------------------------------------------------------------------- */
/*
 * Imported-symbol address table.
 * When handle_import runs repl_compile_module + dlopen, it registers each
 * mangled symbol name and its host address here for reflection and fallback
 * bookkeeping. ORC normally resolves these through its process generator after
 * dlopen(..., RTLD_GLOBAL).
 */
typedef struct {
  char name[256];
  void *addr;
} ImportedSym;
#define MAX_IMPORTED 4096
static ImportedSym g_imported[MAX_IMPORTED];
static int g_imported_count = 0;

typedef struct {
  char name[256];
  void *addr;
  size_t size;
  TypeKind kind;
} ReplHostGlobal;

#define MAX_REPL_HOST_GLOBALS 1024
static ReplHostGlobal g_repl_host_globals[MAX_REPL_HOST_GLOBALS];
static int g_repl_host_global_count = 0;

static void register_imported_sym(const char *name, void *addr) {
  if (!name || !*name || !addr)
    return;

  for (int i = 0; i < g_imported_count; i++) {
    if (strcmp(g_imported[i].name, name) == 0) {
      g_imported[i].addr = addr;
      return;
    }
  }

  if (g_imported_count >= MAX_IMPORTED)
    return;

  strncpy(g_imported[g_imported_count].name, name, 255);
  g_imported[g_imported_count].name[255] = '\0';
  g_imported[g_imported_count].addr = addr;
  g_imported_count++;
}

static size_t repl_host_global_size(Type *t) {
  if (!t)
    return sizeof(void *);
  switch (t->kind) {
  case TYPE_CHAR:
  case TYPE_BYTE:
  case TYPE_BOOL:
  case TYPE_I8:
  case TYPE_U8:
    return 1;
  case TYPE_I16:
  case TYPE_U16:
    return 2;
  case TYPE_I32:
  case TYPE_U32:
  case TYPE_F32:
    return 4;
  case TYPE_INT:
  case TYPE_HEX:
  case TYPE_BIN:
  case TYPE_OCT:
  case TYPE_I64:
  case TYPE_U64:
  case TYPE_FLOAT:
    return 8;
  case TYPE_I128:
  case TYPE_U128:
    return 16;
  case TYPE_LAYOUT:
    if (t->layout_is_scalar && t->layout_total_size > 0)
      return (size_t)t->layout_total_size;
    return sizeof(void *);
  default:
    return sizeof(void *);
  }
}

static bool repl_ensure_host_global(REPLContext *ctx, EnvEntry *e) {
  if (!ctx || !e || e->kind != ENV_VAR || !e->value)
    return true;

  const char *name = LLVMGetValueName(e->value);
  if (!name || !*name)
    return true;

  for (int i = 0; i < g_repl_host_global_count; i++) {
    if (strcmp(g_repl_host_globals[i].name, name) == 0) {
      LLVMSetInitializer(e->value, NULL);
      LLVMSetLinkage(e->value, LLVMExternalLinkage);
      return true;
    }
  }

  if (g_repl_host_global_count >= MAX_REPL_HOST_GLOBALS) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_REPL_HOST_GLOBAL_LIMIT_REACHED, NULL, 0, 0, 0,
                        0, "too many persisted value bindings");
    return false;
  }

  size_t size = repl_host_global_size(e->type);
  if (size == 0)
    size = sizeof(void *);
  void *addr = calloc(1, size);
  if (!addr) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0, 0, 0,
                        "could not allocate persisted value storage");
    return false;
  }

  if (!repl_orc_define_absolute(ctx, name, addr, false)) {
    free(addr);
    return false;
  }

  ReplHostGlobal *slot = &g_repl_host_globals[g_repl_host_global_count++];
  strncpy(slot->name, name, sizeof(slot->name) - 1);
  slot->name[sizeof(slot->name) - 1] = '\0';
  slot->addr = addr;
  slot->size = size;
  slot->kind = e->type ? e->type->kind : TYPE_UNKNOWN;
  /* The host allocation is the sole definition.  This snippet only emits
   * stores/loads through an external declaration of that storage. */
  LLVMSetInitializer(e->value, NULL);
  LLVMSetLinkage(e->value, LLVMExternalLinkage);
  return true;
}

/* A top-level dynamic value is initially written by generated LLVM code.
 * That write happens before close_and_run resets the evaluation arena, so a
 * boxed value produced by the defining form would otherwise leave a dangling
 * pointer in the persistent host-global cell.  `setq` goes through
 * repl_binding_runtime_set and already snapshots its RHS; perform the same
 * commit for the first value of every dynamic live-image global.  Native
 * scalar globals deliberately stay untouched: their raw storage is the
 * embedding fast lane and has no arena ownership to transfer. */
static void repl_persist_dynamic_globals(void) {
  for (int i = 0; i < g_repl_host_global_count; ++i) {
    ReplHostGlobal *slot = &g_repl_host_globals[i];
    if (!slot->addr || slot->kind != TYPE_UNKNOWN ||
        slot->size < sizeof(RuntimeValue *))
      continue;
    RuntimeValue *current = NULL;
    memcpy(&current, slot->addr, sizeof(current));
    if (!current)
      continue;
    RuntimeValue *persistent = rt_value_persist(current);
    if (persistent)
      memcpy(slot->addr, &persistent, sizeof(persistent));
  }
}

bool repl_publish_external_global(REPLContext *ctx, const char *name,
                                  const char *symbol, const char *type_name,
                                  void *address) {
  if (!ctx || !name || !*name || !symbol || !*symbol || !type_name ||
      !*type_name || !address)
    return false;

  Type *type = env_lookup_layout(ctx->cg.env, type_name);
  type = type ? type_clone(type) : type_from_name(type_name);
  if (!type)
    return false;

  LLVMTypeRef llvm_type =
      type && type->kind == TYPE_LAYOUT
          ? LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0)
          : type_to_llvm(&ctx->cg, type);
  LLVMValueRef global = LLVMGetNamedGlobal(ctx->cg.module, symbol);
  if (!global)
    global = LLVMAddGlobal(ctx->cg.module, llvm_type, symbol);
  LLVMSetLinkage(global, LLVMExternalLinkage);

  if (!repl_orc_define_absolute(ctx, symbol, address, false))
    return false;
  env_insert(ctx->cg.env, name, type, global);
  env_hm_register_type(ctx->cg.env, name, type);
  EnvEntry *entry = env_lookup(ctx->cg.env, name);
  if (!entry)
    return false;
  free(entry->llvm_name);
  entry->llvm_name = strdup(symbol);
  free(entry->module_name);
  entry->module_name = strdup("<live-program>");
  entry->is_mutable = true;
  return true;
}

/* Install a function that was compiled into the target executable.  The
 * target gives us its portable HM scheme and native address; the persistent
 * REPL then gets the same callable type and resolves calls directly to the
 * target's code instead of trying to reconstruct the function from source. */
bool repl_publish_external_function_with_context(
    REPLContext *ctx, const char *name, const char *symbol,
    const char *scheme_text, void *address, void *closure_env,
    bool closure_abi) {
  if (!ctx || !name || !*name || !symbol || !*symbol || !scheme_text ||
      !*scheme_text || !address)
    return false;

  TypeScheme *portable = infer_type_scheme_deserialize(scheme_text);
  Type *signature = portable && portable->type ? type_clone(portable->type)
                                               : type_from_name(scheme_text);
  if (!signature) {
    scheme_free(portable);
    return false;
  }

  bool fn_signature = signature->kind == TYPE_FN;
  Type *cursor = signature;
  int param_count = 0;
  Type *return_type = NULL;
  if (fn_signature) {
    param_count = signature->param_count;
    return_type = signature->return_type ? type_clone(signature->return_type)
                                         : type_unknown();
  } else {
    while (cursor && cursor->kind == TYPE_ARROW && !cursor->arrow_is_nullary) {
      ++param_count;
      cursor = cursor->arrow_ret;
    }
    return_type =
        cursor && cursor->kind == TYPE_ARROW && cursor->arrow_is_nullary
            ? type_clone(cursor->arrow_ret)
            : type_clone(cursor);
  }
  if (!return_type || param_count > WISP_MAX_PARAMS) {
    type_free(signature);
    scheme_free(portable);
    return false;
  }

  EnvParam *params =
      param_count ? calloc((size_t)param_count, sizeof(*params)) : NULL;
  LLVMTypeRef *param_types =
      param_count ? calloc((size_t)param_count, sizeof(*param_types)) : NULL;
  if (param_count && (!params || !param_types)) {
    free(params);
    free(param_types);
    type_free(signature);
    scheme_free(portable);
    return false;
  }

  cursor = signature;
  for (int i = 0; i < param_count; ++i) {
    params[i].name = strdup("_");
    if (fn_signature) {
      params[i].type = signature->params[i].type
                           ? type_clone(signature->params[i].type)
                           : type_unknown();
    } else {
      params[i].type = type_clone(cursor->arrow_param);
      cursor = cursor->arrow_ret;
    }
    param_types[i] = type_to_llvm(&ctx->cg, params[i].type);
  }

  LLVMTypeRef function_type;
  if (closure_abi) {
    LLVMTypeRef pointer_type =
        LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
    LLVMTypeRef closure_params[] = {
        pointer_type, LLVMInt32TypeInContext(ctx->cg.context), pointer_type};
    function_type = LLVMFunctionType(pointer_type, closure_params, 3, 0);
  } else {
    LLVMTypeRef return_llvm = type_to_llvm(&ctx->cg, return_type);
    function_type =
        LLVMFunctionType(return_llvm, param_types, (unsigned)param_count, 0);
  }
  LLVMValueRef function = LLVMGetNamedFunction(ctx->cg.module, symbol);
  if (!function)
    function = LLVMAddFunction(ctx->cg.module, symbol, function_type);
  LLVMSetLinkage(function, LLVMExternalLinkage);

  uint8_t closure_env_key[32];
  bool closure_env_key_valid = false;
  bool ok = repl_orc_define_absolute(ctx, symbol, address, true);
  if (ok)
    ok =
        repl_register_closure_env_slot(ctx, name, symbol, closure_env,
                                       closure_env_key, &closure_env_key_valid);
  if (ok) {
    env_insert_func(ctx->cg.env, name, params, param_count,
                    type_clone(return_type), function, NULL, NULL);
    EnvEntry *entry = env_lookup(ctx->cg.env, name);
    if (entry) {
      entry->is_closure_abi = closure_abi;
      entry->closure_env = closure_env;
      memcpy(entry->closure_env_key, closure_env_key,
             sizeof(entry->closure_env_key));
      entry->closure_env_key_valid = closure_env_key_valid;
      if (fn_signature) {
        int minimum = 0;
        bool variadic = false;
        for (int i = 0; i < signature->param_count; ++i) {
          if (signature->params[i].rest) {
            variadic = true;
            break;
          }
          if (!signature->params[i].optional)
            ++minimum;
        }
        entry->arity_min = minimum;
        entry->arity_max = variadic ? -1 : signature->param_count;
      }
      entry->llvm_name = strdup(symbol);
      entry->module_name = strdup("<live-program>");
      if (portable) {
        env_set_scheme(ctx->cg.env, name, portable);
      } else {
        TypeScheme *fallback = scheme_mono(type_clone(signature));
        env_set_scheme(ctx->cg.env, name, fallback);
        scheme_free(fallback);
      }
    } else
      ok = false;
  } else {
    for (int i = 0; i < param_count; ++i)
      free(params[i].name);
    free(params);
  }
  free(param_types);
  type_free(signature);
  scheme_free(portable);
  return ok;
}

bool repl_publish_external_function(REPLContext *ctx, const char *name,
                                    const char *symbol, const char *scheme_text,
                                    void *address, bool closure_abi) {
  return repl_publish_external_function_with_context(
      ctx, name, symbol, scheme_text, address, NULL, closure_abi);
}

static bool repl_file_exists(const char *path) {
  return access(path, F_OK) == 0;
}

static char *repl_runtime_archive_path(void) {
  const char *env_runtime = getenv("MONAD_RUNTIME_LIB");
  if (env_runtime && *env_runtime)
    return strdup(env_runtime);

  if (repl_file_exists("libmonad.a"))
    return strdup("libmonad.a");

  char self_path[1024] = {0};
#if defined(_WIN32)
  DWORD self_len =
      GetModuleFileNameA(NULL, self_path, (DWORD)sizeof(self_path));
  if (self_len == 0 || self_len >= sizeof(self_path))
    self_path[0] = '\0';
#else
  ssize_t self_len =
      readlink("/proc/self/exe", self_path, sizeof(self_path) - 1);
  if (self_len > 0)
    self_path[self_len] = '\0';
  else
    self_path[0] = '\0';
#endif
  if (self_path[0]) {
    char *slash = strrchr(self_path, '/');
    char *backslash = strrchr(self_path, '\\');
    if (!slash || (backslash && backslash > slash))
      slash = backslash;
    if (slash) {
      slash[1] = '\0';
      char adjacent[1200];
      snprintf(adjacent, sizeof(adjacent), "%slibmonad.a", self_path);
      if (repl_file_exists(adjacent))
        return strdup(adjacent);
    }
  }

  return strdup("/usr/local/lib/libmonad.a");
}

static bool repl_name_needs_unicode_mangle(const char *name) {
  if (!name)
    return false;

  for (const unsigned char *p = (const unsigned char *)name; *p; p++) {
    if (*p >= 128)
      return true;
  }

  return false;
}

static void redeclare_env_symbols(REPLContext *ctx) {
  Env *env = ctx->cg.env;
  for (size_t bi = 0; bi < env->size; bi++) {
    for (EnvEntry *e = env->buckets[bi]; e; e = e->next) {
      if (e->kind == ENV_VAR) {

        const char *name =
            (e->llvm_name && e->llvm_name[0]) ? e->llvm_name : e->name;

        LLVMValueRef existing = LLVMGetNamedGlobal(ctx->cg.module, name);
        if (existing) {
          e->value = existing;
          continue;
        }

        // Layout variables are stored as i8* globals (holding heap ptr)
        LLVMTypeRef lt;
        if (e->type && e->type->kind == TYPE_LAYOUT) {
          lt = LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
        } else {
          lt = type_to_llvm(&ctx->cg, e->type);
        }
        LLVMValueRef gv = LLVMAddGlobal(ctx->cg.module, lt, name);
        LLVMSetLinkage(gv, LLVMExternalLinkage);
        e->value = gv;

        /* Imported globals live in the dlopen'd module and are
         * resolved directly by ORC's process generator. Getters are
         * only needed for values defined by earlier REPL snippets,
         * whose storage is owned by this process. */
        if (e->module_name)
          continue;

        char getter_name[512];
        monad_repl_global_getter_name(name, getter_name, sizeof(getter_name));
        if (!LLVMGetNamedFunction(ctx->cg.module, getter_name)) {
          LLVMTypeRef ft = LLVMFunctionType(lt, NULL, 0, 0);
          LLVMValueRef getter =
              LLVMAddFunction(ctx->cg.module, getter_name, ft);
          LLVMSetLinkage(getter, LLVMExternalLinkage);
        }
      } else if ((e->kind == ENV_FUNC || e->kind == ENV_ADT_CTOR) &&
                 e->func_ref) {
        const char *name =
            (e->llvm_name && e->llvm_name[0]) ? e->llvm_name : e->name;

        /* Only real non-ASCII names need alias mangling here.
         * ASCII names such as char-upcase are legal LLVM names and
         * must keep their typed ABI across REPL modules. */
        char *mangled_name = NULL;
        if (repl_name_needs_unicode_mangle(name)) {
          mangled_name = mangle_unicode_name(name);
          if (mangled_name) {
            name = mangled_name;
          }
        }

        LLVMValueRef existing = LLVMGetNamedFunction(ctx->cg.module, name);
        if (existing) {
          /* For FFI functions, do NOT update func_ref — the stored
           * func_ref has the correct type (i32 for Color etc.).
           * Just use the existing declaration as-is.            */
          if (!e->is_ffi)
            e->func_ref = existing;
          if (mangled_name)
            free(mangled_name);
          continue;
        }

        LLVMTypeRef ft;
        if (e->is_closure_abi) {
          /* Closure ABI: always (ptr env, i32 n, ptr args) -> ptr */
          LLVMTypeRef ptr_t =
              LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
          LLVMTypeRef i32_t = LLVMInt32TypeInContext(ctx->cg.context);
          LLVMTypeRef params[] = {ptr_t, i32_t, ptr_t};
          ft = LLVMFunctionType(ptr_t, params, 3, 0);
        } else {
          if (e->is_ffi) {
            /* For FFI functions, rebuild the type using the
             * same ABI rules as ffi_inject_into_env — layout
             * params become packed integers, not pointers.  */
            LLVMTypeRef *pt = e->param_count > 0
                                  ? malloc(sizeof(LLVMTypeRef) * e->param_count)
                                  : NULL;
            for (int i = 0; i < e->param_count; i++) {
              Type *ptype = e->params[i].type;
              if (!ptype) {
                pt[i] =
                    LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
              } else if (ptype->kind == TYPE_I32 || ptype->kind == TYPE_U32) {
                pt[i] = LLVMInt32TypeInContext(ctx->cg.context);
              } else if (ptype->kind == TYPE_LAYOUT) {
                Type *full = env_lookup_layout(ctx->cg.env, ptype->layout_name);
                int sz = full ? full->layout_total_size : 0;
                if (sz > 0 && sz <= 4)
                  pt[i] = LLVMInt32TypeInContext(ctx->cg.context);
                else if (sz > 4 && sz <= 8)
                  pt[i] = LLVMInt64TypeInContext(ctx->cg.context);
                else
                  pt[i] = LLVMPointerType(
                      LLVMInt8TypeInContext(ctx->cg.context), 0);
              } else {
                pt[i] = type_to_llvm(&ctx->cg, ptype);
              }
            }
            LLVMTypeRef ret_t = e->return_type
                                    ? type_to_llvm(&ctx->cg, e->return_type)
                                    : LLVMVoidTypeInContext(ctx->cg.context);
            ft = LLVMFunctionType(ret_t, pt, e->param_count, 0);
            if (pt)
              free(pt);
          } else {
            LLVMTypeRef *pt = e->param_count > 0
                                  ? malloc(sizeof(LLVMTypeRef) * e->param_count)
                                  : NULL;

            for (int i = 0; i < e->param_count; i++) {
              Type *ptype = e->params[i].type;
              pt[i] = ptype ? type_to_llvm(&ctx->cg, ptype)
                            : LLVMPointerType(
                                  LLVMInt8TypeInContext(ctx->cg.context), 0);
            }

            LLVMTypeRef ret_t = e->return_type
                                    ? type_to_llvm(&ctx->cg, e->return_type)
                                    : LLVMVoidTypeInContext(ctx->cg.context);

            ft = LLVMFunctionType(ret_t, pt, e->param_count, 0);

            if (pt)
              free(pt);
          }
        }

        LLVMValueRef fn = LLVMAddFunction(ctx->cg.module, name, ft);
        LLVMSetLinkage(fn, LLVMExternalLinkage);
        /* For FFI functions, do NOT update func_ref — keep the
         * original declaration with correct ABI types (i32 etc.) */
        if (!e->is_ffi)
          e->func_ref = fn;
        if (mangled_name)
          free(mangled_name);
      }
    }
  }
}

/// Module lifecycle

static void fresh_module(REPLContext *ctx, const char *mod_name) {
  if (ctx->cg.builder) {
    LLVMDisposeBuilder(ctx->cg.builder);
    ctx->cg.builder = NULL;
  }
  /* close_and_run clears module after transferring ownership to ORC.
   * A non-NULL module here is an unused pre-created or recovered module,
   * so retaining it would leak an LLVM module on every REPL expression. */
  if (ctx->cg.module) {
    LLVMDisposeModule(ctx->cg.module);
    ctx->cg.module = NULL;
  }

  ctx->cg.module = LLVMModuleCreateWithNameInContext(mod_name, ctx->cg.context);
  ctx->cg.builder = LLVMCreateBuilderInContext(ctx->cg.context);
  repl_orc_configure_module(ctx, ctx->cg.module, NULL);

  /* Reset cached format strings */
  ctx->cg.fmt_str = ctx->cg.fmt_char = ctx->cg.fmt_int = ctx->cg.fmt_float =
      ctx->cg.fmt_hex = ctx->cg.fmt_bin = ctx->cg.fmt_oct = NULL;

  /* 1. Declare runtime functions in this module */
  declare_runtime_functions(&ctx->cg);

  /* 2. Re-declare env globals/funcs from previous modules as declarations.
   * ORC resolves them from the persistent main JITDylib. */
  redeclare_env_symbols(ctx);
}

static void repl_define_value_getter(REPLContext *ctx, EnvEntry *e) {
  if (!ctx || !e || e->kind != ENV_VAR || !e->value || !e->type)
    return;
  if (!LLVMIsAGlobalVariable(e->value))
    return;

  const char *global_name = LLVMGetValueName(e->value);
  if (!global_name || !*global_name)
    return;

  LLVMTypeRef ret_t = type_to_llvm(&ctx->cg, e->type);
  if (!ret_t || LLVMGetTypeKind(ret_t) == LLVMVoidTypeKind)
    return;

  char getter_name[512];
  monad_repl_global_getter_name(global_name, getter_name, sizeof(getter_name));

  LLVMValueRef getter = LLVMGetNamedFunction(ctx->cg.module, getter_name);
  /* fresh_module imports the existing getter as a declaration for a
   * persisted global.  Redefinition stores into that same raw host cell;
   * its first permanent getter therefore remains valid.  Emitting another
   * body for the declaration would export the same symbol twice into ORC.
   * A batch may also already contain the getter body, which needs no work. */
  if (getter)
    return;

  LLVMTypeRef ft = LLVMFunctionType(ret_t, NULL, 0, 0);
  if (!getter) {
    getter = LLVMAddFunction(ctx->cg.module, getter_name, ft);
  }
  LLVMSetLinkage(getter, LLVMExternalLinkage);

  LLVMBasicBlockRef saved_bb = LLVMGetInsertBlock(ctx->cg.builder);
  LLVMBasicBlockRef bb =
      LLVMAppendBasicBlockInContext(ctx->cg.context, getter, "entry");
  LLVMPositionBuilderAtEnd(ctx->cg.builder, bb);
  LLVMValueRef value =
      LLVMBuildLoad2(ctx->cg.builder, ret_t, e->value, "value");
  LLVMBuildRet(ctx->cg.builder, value);

  if (saved_bb)
    LLVMPositionBuilderAtEnd(ctx->cg.builder, saved_bb);
}

static bool repl_binding_native_value(REPLContext *ctx, EnvEntry *entry,
                                      RuntimeValue **value);

static bool repl_binding_global_address(REPLContext *ctx, EnvEntry *entry,
                                        const void **address, size_t *size) {
  if (!ctx || !entry || !entry->type || !address || !size)
    return false;
  const char *global_name = entry->llvm_name;
  if ((!global_name || !*global_name) && entry->value &&
      LLVMIsAGlobalVariable(entry->value))
    global_name = LLVMGetValueName(entry->value);
  if (!global_name || !*global_name)
    return false;

  for (int i = 0; i < g_repl_host_global_count; ++i) {
    ReplHostGlobal *storage = &g_repl_host_globals[i];
    if (storage->addr && strcmp(storage->name, global_name) == 0) {
      *address = storage->addr;
      *size = storage->size;
      return true;
    }
  }

  LLVMOrcJITTargetAddress jit_address = 0;
  LLVMErrorRef lookup_error =
      LLVMOrcLLJITLookup(ctx->jit, &jit_address, global_name);
  if (lookup_error) {
    LLVMConsumeError(lookup_error);
    return false;
  }
  if (!jit_address)
    return false;
  *address = (const void *)(uintptr_t)jit_address;
  *size = repl_host_global_size(entry->type);
  return true;
}

bool repl_binding_runtime_value(REPLContext *ctx, const char *name,
                                RuntimeValue **value) {
  if (!ctx || !name || !*name || !value)
    return false;
  *value = NULL;
  EnvEntry *entry = env_lookup(ctx->cg.env, name);
  if (!entry)
    return false;

  /* Top-level unannotated image functions use the uniform boxed closure
   * ABI.  Expose that already-materialized JIT address as a RuntimeValue
   * closure instead of pretending functions are only discoverable through
   * the slow binding enumeration path.  The returned closure has the same
   * `(env, arity, argv) -> RuntimeValue*` contract used by generated image
   * procedures and remains valid while the persistent LLJIT lives. */
  if (entry->kind == ENV_FUNC) {
    if (!entry->is_closure_abi)
      return repl_binding_native_value(ctx, entry, value);
    const char *function_name = entry->llvm_name;
    if ((!function_name || !*function_name) && entry->func_ref)
      function_name = LLVMGetValueName(entry->func_ref);
    if (!function_name || !*function_name)
      return false;

    LLVMOrcJITTargetAddress address = 0;
    LLVMErrorRef lookup_error =
        LLVMOrcLLJITLookup(ctx->jit, &address, function_name);
    if (lookup_error) {
      LLVMConsumeError(lookup_error);
      return false;
    }
    if (!address)
      return false;

    int arity = entry->arity_max >= 0 ? entry->arity_max : entry->arity_min;
    *value = rt_value_closure_with_context_named((void *)(uintptr_t)address,
                                                 NULL, arity, entry->name);
    return *value != NULL;
  }

  if (entry->kind != ENV_VAR || !entry->type)
    return false;

  /* Resolve the stable linker name instead of dereferencing EnvEntry LLVM
   * values, which may belong to a retired submission module. */
  const void *storage_address = NULL;
  size_t storage_size = 0;
  if (!repl_binding_global_address(ctx, entry, &storage_address, &storage_size))
    return false;
  /* Top-level REPL values are represented by the same boxed runtime
   * pointers used by generated code.  Keep this conversion deliberately
   * small and total: help/introspection must never dereference a foreign
   * layout it cannot prove. */
  switch (entry->type->kind) {
  case TYPE_INT:
  case TYPE_HEX:
  case TYPE_BIN:
  case TYPE_OCT:
  case TYPE_I64:
  case TYPE_U64: {
    int64_t number = 0;
    memcpy(&number, storage_address,
           storage_size < sizeof(number) ? storage_size : sizeof(number));
    *value = rt_value_int(number);
    return true;
  }
  case TYPE_FLOAT:
  case TYPE_F32: {
    double number = 0.0;
    memcpy(&number, storage_address,
           storage_size < sizeof(number) ? storage_size : sizeof(number));
    *value = rt_value_float(number);
    return true;
  }
  case TYPE_CHAR:
  case TYPE_BYTE:
  case TYPE_U8: {
    unsigned char character = 0;
    memcpy(&character, storage_address, sizeof(character));
    *value = rt_value_char((char)character);
    return true;
  }
  case TYPE_BOOL: {
    unsigned char truth = 0;
    memcpy(&truth, storage_address, sizeof(truth));
    *value = rt_value_int(truth ? 1 : 0);
    return true;
  }
  case TYPE_STRING: {
    const char *text = NULL;
    memcpy(&text, storage_address, sizeof(text));
    *value = rt_value_string(text ? text : "");
    return true;
  }
  case TYPE_SYMBOL: {
    RuntimeValue *boxed = NULL;
    memcpy(&boxed, storage_address, sizeof(boxed));
    if (!boxed)
      return false;
    *value = boxed;
    return true;
  }
  case TYPE_KEYWORD:
  case TYPE_RATIO:
  case TYPE_SET:
  case TYPE_MAP:
  case TYPE_OPTIONAL:
  case TYPE_PTR:
  case TYPE_UNKNOWN:
  case TYPE_VAR: {
    RuntimeValue *boxed = NULL;
    memcpy(&boxed, storage_address, sizeof(boxed));
    if (!boxed)
      return false;
    *value = boxed;
    return true;
  }
  case TYPE_LIST: {
    RuntimeValue *boxed = NULL;
    memcpy(&boxed, storage_address, sizeof(boxed));
    /* Quoted/list expressions already produce RuntimeValue*.  The
     * primitive list constructor historically leaves a raw RuntimeList*
     * in the erased pointer slot, so accept both representations at this
     * reflection boundary. */
    if (boxed && boxed->type == RT_LIST)
      *value = boxed;
    else
      *value = rt_value_list((RuntimeList *)boxed);
    return true;
  }
  case TYPE_NIL:
  case TYPE_UNIT:
    *value = rt_value_nil();
    return true;
  default:
    return false;
  }
}

static bool repl_runtime_integer(const RuntimeValue *value, int64_t *result) {
  if (!value || !result)
    return false;
  switch (value->type) {
  case RT_INT:
    *result = value->data.int_val;
    return true;
  case RT_CHAR:
    *result = (unsigned char)value->data.char_val;
    return true;
  case RT_NIL:
    *result = 0;
    return true;
  default:
    return false;
  }
}

static bool repl_runtime_float(const RuntimeValue *value, double *result) {
  if (!value || !result)
    return false;
  switch (value->type) {
  case RT_FLOAT:
    *result = value->data.float_val;
    return true;
  case RT_INT:
    *result = (double)value->data.int_val;
    return true;
  case RT_CHAR:
    *result = (double)(unsigned char)value->data.char_val;
    return true;
  default:
    return false;
  }
}

static bool repl_store_runtime_value(void *address, size_t size, TypeKind kind,
                                     RuntimeValue *value) {
  if (!address || !value)
    return false;
  switch (kind) {
  case TYPE_INT:
  case TYPE_HEX:
  case TYPE_BIN:
  case TYPE_OCT:
  case TYPE_I8:
  case TYPE_U8:
  case TYPE_I16:
  case TYPE_U16:
  case TYPE_I32:
  case TYPE_U32:
  case TYPE_I64:
  case TYPE_U64:
  case TYPE_I128:
  case TYPE_U128: {
    int64_t number = 0;
    if (!repl_runtime_integer(value, &number))
      return false;
    size_t width = size < sizeof(number) ? size : sizeof(number);
    memcpy(address, &number, width);
    return true;
  }
  case TYPE_FLOAT:
  case TYPE_F32:
  case TYPE_F80: {
    double number = 0.0;
    if (!repl_runtime_float(value, &number))
      return false;
    if (kind == TYPE_F32) {
      float narrow = (float)number;
      memcpy(address, &narrow, size < sizeof(narrow) ? size : sizeof(narrow));
    } else {
      memcpy(address, &number, size < sizeof(number) ? size : sizeof(number));
    }
    return true;
  }
  case TYPE_CHAR: {
    int64_t number = 0;
    if (!repl_runtime_integer(value, &number))
      return false;
    unsigned char character = (unsigned char)number;
    memcpy(address, &character,
           size < sizeof(character) ? size : sizeof(character));
    return true;
  }
  case TYPE_BOOL: {
    int64_t number = 0;
    if (!repl_runtime_integer(value, &number))
      return false;
    unsigned char truth = number != 0;
    memcpy(address, &truth, size < sizeof(truth) ? size : sizeof(truth));
    return true;
  }
  case TYPE_STRING:
    if (value->type != RT_STRING)
      return false;
    memcpy(address, &value->data.string_val,
           size < sizeof(value->data.string_val)
               ? size
               : sizeof(value->data.string_val));
    return true;
  case TYPE_NIL:
  case TYPE_UNIT:
    return value->type == RT_NIL;
  case TYPE_SYMBOL:
  case TYPE_KEYWORD:
  case TYPE_LIST:
  case TYPE_RATIO:
  case TYPE_ARR:
  case TYPE_SET:
  case TYPE_MAP:
  case TYPE_UNKNOWN:
  case TYPE_VAR:
  case TYPE_OPTIONAL:
  case TYPE_PTR:
  case TYPE_PATH:
  case TYPE_ESCAPE:
  case TYPE_FINITE_SET:
  case TYPE_APP:
  case TYPE_COLL:
  case TYPE_FN:
  case TYPE_ARROW:
  case TYPE_VARIADIC:
    if (size < sizeof(value))
      return false;
    memcpy(address, &value, sizeof(value));
    return true;
  default:
    return false;
  }
}

bool repl_binding_runtime_scalar(REPLContext *ctx, const char *name,
                                 const void **address, size_t *size,
                                 int *kind) {
  if (!ctx || !name || !*name || !address || !size || !kind)
    return false;
  *address = NULL;
  *size = 0;
  *kind = 0;

  EnvEntry *entry = env_lookup(ctx->cg.env, name);
  if (!entry || entry->kind != ENV_VAR || !entry->type)
    return false;
  const void *storage_address = NULL;
  size_t storage_size = 0;
  if (!repl_binding_global_address(ctx, entry, &storage_address, &storage_size))
    return false;

  switch (entry->type->kind) {
  case TYPE_BOOL:
    *kind = 1;
    break;
  case TYPE_INT:
  case TYPE_HEX:
  case TYPE_BIN:
  case TYPE_OCT:
  case TYPE_I8:
  case TYPE_I16:
  case TYPE_I32:
  case TYPE_I64:
    *kind = 2;
    break;
  case TYPE_U8:
  case TYPE_U16:
  case TYPE_U32:
  case TYPE_U64:
    *kind = 3;
    break;
  case TYPE_F32:
    *kind = 4;
    break;
  case TYPE_FLOAT:
    *kind = 5;
    break;
  default:
    return false;
  }
  *address = storage_address;
  *size = storage_size;
  return true;
}

bool repl_binding_runtime_set(REPLContext *ctx, const char *name,
                              RuntimeValue *value) {
  if (!ctx || !name || !*name || !value)
    return false;
  EnvEntry *entry = env_lookup(ctx->cg.env, name);
  if (!entry || entry->kind != ENV_VAR || !entry->type)
    return false;

  const char *global_name = entry->llvm_name;
  if ((!global_name || !*global_name) && entry->value &&
      LLVMIsAGlobalVariable(entry->value))
    global_name = LLVMGetValueName(entry->value);
  if (!global_name || !*global_name)
    return false;

  ReplHostGlobal *storage = NULL;
  for (int i = 0; i < g_repl_host_global_count; ++i) {
    if (strcmp(g_repl_host_globals[i].name, global_name) == 0) {
      storage = &g_repl_host_globals[i];
      break;
    }
  }
  if (!storage || !storage->addr)
    return false;

  /* `value` was produced by the current JIT transaction and normally lives
   * in g_eval_arena.  Snapshot it before publishing the pointer into the
   * persistent host-global cell; otherwise the next form's arena reset
   * turns image-owned lists (timers/hooks/keymaps) into dangling pointers. */
  RuntimeValue *persistent = rt_value_persist(value);
  if (!persistent)
    return false;

  TypeKind kind = entry->type->kind;
  LLVMOrcJITTargetAddress jit_address = 0;
  LLVMErrorRef lookup_error =
      LLVMOrcLLJITLookup(ctx->jit, &jit_address, global_name);
  if (lookup_error)
    LLVMConsumeError(lookup_error);
  void *addresses[2] = {storage->addr,
                        jit_address ? (void *)(uintptr_t)jit_address : NULL};
  size_t address_count = addresses[1] && addresses[1] != addresses[0] ? 2 : 1;
  for (size_t i = 0; i < address_count; ++i) {
    if (!repl_store_runtime_value(addresses[i], storage->size, kind,
                                  persistent)) {
      return false;
    }
  }
  return true;
}

/* Every submitted definition lives in its own permanent ORC module.  ORC
 * cannot replace an exported symbol in-place, so give all functions emitted
 * for a definition (including lifted `where` helpers) a generation-qualified
 * linker name while retaining their source names as Env keys. */
static void repl_version_definition_symbols(REPLContext *ctx) {
  if (!ctx || !ctx->cg.module || !ctx->cg.env)
    return;

  for (LLVMValueRef fn = LLVMGetFirstFunction(ctx->cg.module); fn;
       fn = LLVMGetNextFunction(fn)) {
    if (LLVMCountBasicBlocks(fn) == 0 ||
        strcmp(LLVMGetValueName(fn), g_wrapper_name) == 0)
      continue;

    const char *old_name = LLVMGetValueName(fn);
    /* A batch keeps earlier definitions in the same LLVM module.  They
     * have already received their generation-qualified linker name; do
     * not version them again when the next form is appended. */
    if (old_name && (strncmp(old_name, "__repl_", 7) == 0 ||
                     strncmp(old_name, "__monad_repl_get_", 17) == 0))
      continue;
    char versioned[768];
    snprintf(versioned, sizeof(versioned), "__repl_%u.%s", ctx->expr_count,
             old_name);
    /* LLVM owns old_name and invalidates it when the value is renamed.
     * Resolve the source key while that borrowed string is still live. */
    EnvEntry *direct = env_lookup(ctx->cg.env, old_name);
    LLVMSetValueName(fn, versioned);

    /* In the ordinary path LLVM keeps the source function name as the
     * environment key.  Looking that entry up directly avoids walking
     * every builtin/imported binding for every definition (the old scan
     * made a large live image increasingly quadratic).  Retain the scan
     * only for mangled names and lifted helpers, where no direct key is
     * available. */
    if (direct && direct->func_ref == fn) {
      free(direct->llvm_name);
      direct->llvm_name = strdup(versioned);
      continue;
    }
    Env *env = ctx->cg.env;
    for (size_t bi = 0; bi < env->size; bi++) {
      for (EnvEntry *e = env->buckets[bi]; e; e = e->next) {
        if (e->func_ref != fn)
          continue;
        free(e->llvm_name);
        e->llvm_name = strdup(versioned);
      }
    }
  }
}

static void open_wrapper(REPLContext *ctx) {
  LLVMTypeRef ft =
      LLVMFunctionType(LLVMVoidTypeInContext(ctx->cg.context), NULL, 0, 0);
  LLVMValueRef wfn = LLVMAddFunction(ctx->cg.module, g_wrapper_name, ft);
  LLVMBasicBlockRef bb =
      LLVMAppendBasicBlockInContext(ctx->cg.context, wfn, "entry");
  LLVMPositionBuilderAtEnd(ctx->cg.builder, bb);
  ctx->cg.init_fn = wfn;
  ctx->cg.top_level_fn = wfn;
}

/// Auto-print

static bool expr_is_silent(AST *ast) {
  if (!ast)
    return false;
  if (ast->type == AST_LAYOUT)
    return true;
  if (ast->type != AST_LIST || ast->list.count == 0)
    return false;
  if (ast->list.items[0]->type != AST_SYMBOL)
    return false;
  const char *s = ast->list.items[0]->symbol;
  return strcmp(s, "define") == 0 || strcmp(s, "show") == 0 ||
         strcmp(s, "include") == 0 || strcmp(s, "for") == 0;
}

typedef struct {
  char *key;
  uint64_t hash;
} ReplReloadState;

typedef struct {
  char *text;
  char *key;
  uint64_t hash;
  bool loadable;
  bool bootstrap;
} ReplReloadForm;

static uint64_t repl_reload_hash(const char *text, size_t length) {
  uint64_t hash = UINT64_C(1469598103934665603);
  for (size_t i = 0; i < length; ++i) {
    hash ^= (unsigned char)text[i];
    hash *= UINT64_C(1099511628211);
  }
  return hash;
}

static void repl_reload_forms_free(ReplReloadForm *forms, size_t count) {
  if (!forms)
    return;
  for (size_t i = 0; i < count; ++i) {
    free(forms[i].text);
    free(forms[i].key);
  }
  free(forms);
}

static void repl_reload_state_clear(REPLContext *ctx) {
  ReplReloadState *states = ctx ? ctx->reload_forms : NULL;
  if (states) {
    for (size_t i = 0; i < ctx->reload_form_count; ++i)
      free(states[i].key);
    free(states);
  }
  if (ctx) {
    ctx->reload_forms = NULL;
    ctx->reload_form_count = 0;
  }
}

static ssize_t repl_reload_state_find(const REPLContext *ctx, const char *key) {
  ReplReloadState *states = ctx ? ctx->reload_forms : NULL;
  for (size_t i = 0; i < (ctx ? ctx->reload_form_count : 0); ++i)
    if (strcmp(states[i].key, key) == 0)
      return (ssize_t)i;
  return -1;
}

static bool repl_reload_state_set(REPLContext *ctx, const char *key,
                                  uint64_t hash) {
  ssize_t found = repl_reload_state_find(ctx, key);
  if (found >= 0) {
    ((ReplReloadState *)ctx->reload_forms)[found].hash = hash;
    return true;
  }
  ReplReloadState *states = realloc(
      ctx->reload_forms, sizeof(*states) * (ctx->reload_form_count + 1));
  if (!states)
    return false;
  ctx->reload_forms = states;
  states[ctx->reload_form_count].key = strdup(key);
  if (!states[ctx->reload_form_count].key)
    return false;
  states[ctx->reload_form_count].hash = hash;
  ctx->reload_form_count++;
  return true;
}

static char *repl_reload_form_key(AST *form, size_t index, bool *loadable,
                                  bool *bootstrap) {
  *loadable = false;
  *bootstrap = false;
  if (!form || form->type != AST_LIST || form->list.count == 0 ||
      form->list.items[0]->type != AST_SYMBOL) {
    char fallback[64];
    snprintf(fallback, sizeof(fallback), "form:%zu", index);
    return strdup(fallback);
  }
  const char *head = form->list.items[0]->symbol;
  if (strcmp(head, "define") == 0 && form->list.count >= 2) {
    AST *name = form->list.items[1];
    const char *binding = NULL;
    if (name->type == AST_SYMBOL)
      binding = name->symbol;
    else if (name->type == AST_LIST && name->list.count > 0 &&
             name->list.items[0]->type == AST_SYMBOL)
      binding = name->list.items[0]->symbol;
    if (binding) {
      char key[512];
      snprintf(key, sizeof(key), "define:%s", binding);
      *loadable = true;
      return strdup(key);
    }
  }
  if (strcmp(head, "type") == 0 || strcmp(head, "layout") == 0 ||
      strcmp(head, "class") == 0 || strcmp(head, "instance") == 0) {
    const char *name =
        form->list.count > 1 && form->list.items[1]->type == AST_SYMBOL
            ? form->list.items[1]->symbol
            : NULL;
    char key[512];
    snprintf(key, sizeof(key), "%s:%s", head, name ? name : "_");
    *loadable = true;
    *bootstrap = true;
    return strdup(key);
  }
  if (strcmp(head, "import") == 0 || strcmp(head, "include") == 0) {
    const char *name =
        form->list.count > 1 && form->list.items[1]->type == AST_SYMBOL
            ? form->list.items[1]->symbol
            : NULL;
    char key[512];
    snprintf(key, sizeof(key), "%s:%s", head, name ? name : "_");
    *loadable = true;
    return strdup(key);
  }
  char fallback[64];
  snprintf(fallback, sizeof(fallback), "form:%zu", index);
  return strdup(fallback);
}

static bool repl_reload_collect(const char *volatile source, const char *path,
                                ReplReloadForm **out, size_t *count) {
  ReplReloadForm *forms = NULL;
  size_t form_count = 0;
  const char *volatile cursor = source;
  const char *volatile start = NULL;
  while (*cursor) {
    const char *volatile line_end = strchr(cursor, '\n');
    if (!line_end)
      line_end = cursor + strlen(cursor);
    const char *first = cursor;
    while (first < line_end && (*first == ' ' || *first == '\t'))
      first++;
    bool blank = first == line_end;
    bool comment = !blank && *first == ';';
    bool top_level = !blank && !comment && first == cursor;
    if (top_level) {
      if (start) {
        volatile size_t length = (size_t)(cursor - start);
        while (length && isspace((unsigned char)start[length - 1]))
          length--;
        char *text = strndup(start, length);
        if (!text)
          goto failed;
        ASTList parsed = {0};
        REPL_PARSE_ALL(parsed, text, path);
        AST *form = parsed.count == 1 ? parsed.exprs[0] : NULL;
        bool loadable = false, bootstrap = false;
        char *key =
            repl_reload_form_key(form, form_count, &loadable, &bootstrap);
        if (form)
          ast_free(form);
        free(parsed.exprs);
        if (!key) {
          free(text);
          goto failed;
        }
        ReplReloadForm *grown =
            realloc(forms, sizeof(*forms) * (form_count + 1));
        if (!grown) {
          free(text);
          free(key);
          goto failed;
        }
        forms = grown;
        forms[form_count++] = (ReplReloadForm){
            text, key, repl_reload_hash(text, length), loadable, bootstrap};
      }
      start = cursor;
    }
    cursor = *line_end ? line_end + 1 : line_end;
  }
  if (start) {
    volatile size_t length = strlen(start);
    while (length && isspace((unsigned char)start[length - 1]))
      length--;
    char *text = strndup(start, (size_t)length);
    if (!text)
      goto failed;
    ASTList parsed = {0};
    REPL_PARSE_ALL(parsed, text, path);
    AST *form = parsed.count == 1 ? parsed.exprs[0] : NULL;
    bool loadable = false, bootstrap = false;
    char *key = repl_reload_form_key(form, form_count, &loadable, &bootstrap);
    if (form)
      ast_free(form);
    free(parsed.exprs);
    if (!key) {
      free(text);
      goto failed;
    }
    ReplReloadForm *grown = realloc(forms, sizeof(*forms) * (form_count + 1));
    if (!grown) {
      free(text);
      free(key);
      goto failed;
    }
    forms = grown;
    forms[form_count++] = (ReplReloadForm){
        text, key, repl_reload_hash(text, length), loadable, bootstrap};
  }
  *out = forms;
  *count = form_count;
  return true;
failed:
  repl_reload_forms_free(forms, form_count);
  return false;
}

/* A saved source definition is not necessarily safe to replay as `define`
 * after attach.  A live-program binding already owns storage in the target
 * process; replaying `define` would create a second REPL global and leave the
 * running program reading the old value.  Build a canonical Lisp expression
 * for the value and lower the reload to `set!` instead.
 *
 * The reload collector already has the transformed AST, so this deliberately
 * serializes that AST rather than trying to split the original Wisp line at
 * `::`.  That matters for value constructors such as:
 *
 *   define head-color :: (Color 224 245 188 255)
 *
 * which Wisp lowers to a typed definition whose value is the Color call.
 */
typedef struct {
  char *data;
  size_t length;
  size_t capacity;
} ReplSourceBuilder;

static bool repl_source_putn(ReplSourceBuilder *sb, const char *text,
                             size_t length) {
  if (!sb || !text)
    return false;
  if (length > SIZE_MAX - sb->length - 1)
    return false;
  size_t needed = sb->length + length + 1;
  if (needed > sb->capacity) {
    size_t capacity = sb->capacity ? sb->capacity : 128;
    while (capacity < needed) {
      if (capacity > SIZE_MAX / 2) {
        capacity = needed;
        break;
      }
      capacity *= 2;
    }
    char *grown = realloc(sb->data, capacity);
    if (!grown)
      return false;
    sb->data = grown;
    sb->capacity = capacity;
  }
  memcpy(sb->data + sb->length, text, length);
  sb->length += length;
  sb->data[sb->length] = '\0';
  return true;
}

static bool repl_source_puts(ReplSourceBuilder *sb, const char *text) {
  return text && repl_source_putn(sb, text, strlen(text));
}

static bool repl_source_put_char(ReplSourceBuilder *sb, char ch) {
  return repl_source_putn(sb, &ch, 1);
}

static bool repl_source_emit_ast(ReplSourceBuilder *sb, const AST *ast);

static bool repl_source_emit_string(ReplSourceBuilder *sb, const char *text) {
  if (!repl_source_put_char(sb, '"'))
    return false;
  for (const unsigned char *p = (const unsigned char *)(text ? text : ""); *p;
       ++p) {
    switch (*p) {
    case '\\':
      if (!repl_source_puts(sb, "\\\\"))
        return false;
      break;
    case '"':
      if (!repl_source_puts(sb, "\\\""))
        return false;
      break;
    case '\n':
      if (!repl_source_puts(sb, "\\n"))
        return false;
      break;
    case '\r':
      if (!repl_source_puts(sb, "\\r"))
        return false;
      break;
    case '\t':
      if (!repl_source_puts(sb, "\\t"))
        return false;
      break;
    default:
      if (!repl_source_put_char(sb, (char)*p))
        return false;
      break;
    }
  }
  return repl_source_put_char(sb, '"');
}

static bool repl_source_emit_ast_list(ReplSourceBuilder *sb, AST **items,
                                      size_t count, char open, char close) {
  if (!repl_source_put_char(sb, open))
    return false;
  for (size_t i = 0; i < count; ++i) {
    if (i && !repl_source_put_char(sb, ' '))
      return false;
    if (!repl_source_emit_ast(sb, items[i]))
      return false;
  }
  return repl_source_put_char(sb, close);
}

static bool repl_source_emit_ast(ReplSourceBuilder *sb, const AST *ast) {
  if (!ast)
    return repl_source_puts(sb, "nil");
  char number[96];
  switch (ast->type) {
  case AST_NUMBER:
    if (ast->has_raw_int && ast->literal_str)
      return repl_source_puts(sb, ast->literal_str);
    snprintf(number, sizeof(number), "%g", ast->number);
    return repl_source_puts(sb, number);
  case AST_SYMBOL:
    return repl_source_puts(sb, ast->symbol);
  case AST_STRING:
    return repl_source_emit_string(sb, ast->string);
  case AST_PATH:
    return repl_source_puts(sb, ast->string ? ast->string : "");
  case AST_KEYWORD:
    return repl_source_put_char(sb, ':') && repl_source_puts(sb, ast->keyword);
  case AST_CHAR:
    if (!repl_source_put_char(sb, '\''))
      return false;
    if (ast->character == '\\' || ast->character == '\'') {
      if (!repl_source_put_char(sb, '\\'))
        return false;
    }
    return repl_source_put_char(sb, ast->character) &&
           repl_source_put_char(sb, '\'');
  case AST_RATIO:
    snprintf(number, sizeof(number), "%lld/%lld", ast->ratio.numerator,
             ast->ratio.denominator);
    return repl_source_puts(sb, number);
  case AST_LIST:
    return repl_source_emit_ast_list(sb, ast->list.items, ast->list.count, '(',
                                     ')');
  case AST_ARRAY:
    if (ast->array.is_heap && !repl_source_put_char(sb, '~'))
      return false;
    return repl_source_emit_ast_list(sb, ast->array.elements,
                                     ast->array.element_count, '[', ']');
  case AST_SET:
    return repl_source_emit_ast_list(sb, ast->set.elements,
                                     ast->set.element_count, '{', '}');
  case AST_MAP:
    if (!repl_source_put_char(sb, '{'))
      return false;
    for (size_t i = 0; i < ast->map.count; ++i) {
      if (i && !repl_source_put_char(sb, ' '))
        return false;
      if (!repl_source_emit_ast(sb, ast->map.keys[i]) ||
          !repl_source_puts(sb, " -> ") ||
          !repl_source_emit_ast(sb, ast->map.vals[i]))
        return false;
    }
    return repl_source_put_char(sb, '}');
  case AST_ADDRESS_OF:
    return repl_source_put_char(sb, '&') &&
           repl_source_emit_ast(sb, ast->list.items[0]);
  case AST_RANGE:
    if (!repl_source_put_char(sb, ast->range.is_array ? '[' : '(') ||
        !repl_source_emit_ast(sb, ast->range.start))
      return false;
    if (ast->range.step && (!repl_source_put_char(sb, ',') ||
                            !repl_source_emit_ast(sb, ast->range.step)))
      return false;
    if (!repl_source_puts(sb, ".."))
      return false;
    if (ast->range.end && !repl_source_emit_ast(sb, ast->range.end))
      return false;
    return repl_source_put_char(sb, ast->range.is_array ? ']' : ')');
  default:
    /* Definitions of functions and declarations are handled by the
     * ordinary reload path.  Mutable value globals use the expression
     * forms above; refusing an unknown value is safer than silently
     * shadowing a live target global. */
    return false;
  }
}

static const char *repl_reload_binding_name(AST *form) {
  if (!form || form->type != AST_LIST || form->list.count < 2)
    return NULL;
  AST *name = form->list.items[1];
  if (name->type == AST_SYMBOL)
    return name->symbol;
  if (name->type == AST_LIST && name->list.count > 0 &&
      name->list.items[0]->type == AST_SYMBOL)
    return name->list.items[0]->symbol;
  return NULL;
}

/* Return 0 when the form is not an existing live value, 1 on success, and
 * -1 when it is a live value but could not be updated in place. */
static int repl_reload_external_define(REPLContext *ctx, AST *form) {
  if (!ctx || !form || form->type != AST_LIST || form->list.count < 3 ||
      form->list.items[0]->type != AST_SYMBOL ||
      strcmp(form->list.items[0]->symbol, "define") != 0)
    return 0;

  const char *name = repl_reload_binding_name(form);
  EnvEntry *entry = name ? env_lookup(ctx->cg.env, name) : NULL;
  if (!entry || entry->kind != ENV_VAR || !entry->module_name ||
      strcmp(entry->module_name, "<live-program>") != 0)
    return 0;

  ReplSourceBuilder sb = {0};
  bool emitted = repl_source_puts(&sb, "(set! ") &&
                 repl_source_puts(&sb, name) &&
                 repl_source_put_char(&sb, ' ') &&
                 repl_source_emit_ast(&sb, form->list.items[2]) &&
                 repl_source_put_char(&sb, ')');
  if (!emitted) {
    free(sb.data);
    char message[512];
    snprintf(message, sizeof(message), "cannot serialize reloaded value '%s'",
             name);
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_REPL_LIVE_RELOAD_BASELINE_FAILED, NULL, 0, 0,
                        0, 0, message);
    return -1;
  }

  bool ok = repl_eval_line(ctx, sb.data);
  free(sb.data);
  return ok ? 1 : -1;
}

static bool repl_reload_source(REPLContext *ctx, const char *path,
                               bool baseline) {
  FILE *file = fopen(path, "rb");
  if (!file) {
    char message[1024];
    snprintf(message, sizeof(message), "cannot open source for live reload: %s",
             strerror(errno));
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_SOURCE_FILE_OPEN_FAILED, path, 0, 0, 0, 0,
                        message);
    return false;
  }
  fseek(file, 0, SEEK_END);
  long size = ftell(file);
  rewind(file);
  char *source = size >= 0 ? malloc((size_t)size + 1) : NULL;
  bool ok = source && fread(source, 1, (size_t)size, file) == (size_t)size;
  fclose(file);
  if (!ok) {
    free(source);
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_SOURCE_FILE_OPEN_FAILED, path, 0, 0, 0, 0,
                        "could not read source for live reload");
    return false;
  }
  source[size] = '\0';

  ReplReloadForm *forms = NULL;
  size_t form_count = 0;
  ok = repl_reload_collect(source, path, &forms, &form_count);
  free(source);
  if (!ok)
    return false;
  if (baseline) {
    repl_reload_state_clear(ctx);
    free(ctx->reload_source_path);
    ctx->reload_source_path = strdup(path);
    for (size_t i = 0; i < form_count; ++i) {
      if (forms[i].bootstrap && !repl_eval_line(ctx, forms[i].text)) {
        repl_reload_forms_free(forms, form_count);
        return false;
      }
      repl_reload_state_set(ctx, forms[i].key, forms[i].hash);
    }
    repl_reload_forms_free(forms, form_count);
    return true;
  }

  size_t changed = 0, unchanged = 0, skipped = 0, failed = 0;
  for (size_t i = 0; i < form_count; ++i) {
    ssize_t old = repl_reload_state_find(ctx, forms[i].key);
    if (old >= 0 &&
        ((ReplReloadState *)ctx->reload_forms)[old].hash == forms[i].hash) {
      unchanged++;
      continue;
    }
    if (!forms[i].loadable) {
      skipped++;
      continue;
    }
    ASTList changed_parse = {0};
    REPL_PARSE_ALL(changed_parse, forms[i].text, path);
    AST *changed_form =
        changed_parse.count == 1 ? changed_parse.exprs[0] : NULL;
    int external = repl_reload_external_define(ctx, changed_form);
    bool loaded =
        external > 0 || (external == 0 && repl_eval_line(ctx, forms[i].text));
    if (changed_form)
      ast_free(changed_form);
    free(changed_parse.exprs);
    if (loaded) {
      repl_reload_state_set(ctx, forms[i].key, forms[i].hash);
      changed++;
    } else
      failed++;
  }
  printf("[live reload] %s: %zu changed, %zu unchanged%s\n", path, changed,
         unchanged, skipped ? ", executable forms skipped" : "");
  repl_reload_forms_free(forms, form_count);
  return failed == 0;
}

/* -------------------------------------------------------------------------
 * build_proc_description — format:
 *
 *   [name :: Fn (_ => _ . _)] ~[0x7f2dfcb50040]
 *   [Module.name :: Fn (param1 param2)] ~[0x...]
 *
 * Signature conventions:
 *   _         = required positional arg
 *   => _      = optional arg (from that point on)
 *   . _       = variadic rest arg
 *   Fn _      = zero-min variadic (e.g. list)
 *
 * The address suffix ~[0xADDR] shows the function pointer if known.
 * ------------------------------------------------------------------------- */
static void build_proc_description(EnvEntry *e, char *buf, size_t sz) {
  char name_buf[128];
  if (e->module_name)
    snprintf(name_buf, sizeof(name_buf), "%s.%s", e->module_name, e->name);
  else
    snprintf(name_buf, sizeof(name_buf), "%s", e->name);

  char sig[256] = "";

  if (e->kind == ENV_FUNC) {
    /* Named parameters from env */
    if (e->param_count == 0) {
      strcpy(sig, "");
    } else {
      for (int i = 0; i < e->param_count; i++) {
        if (i > 0)
          strncat(sig, " ", sizeof(sig) - strlen(sig) - 1);
        const char *pn = (e->params[i].name && e->params[i].name[0])
                             ? e->params[i].name
                             : "_";
        strncat(sig, pn, sizeof(sig) - strlen(sig) - 1);
      }
    }
    /* Addr from func_ref */
    char addr_buf[32] = "";
    if (e->func_ref) {
      snprintf(addr_buf, sizeof(addr_buf), " ~[%p]",
               (void *)(uintptr_t)e->func_ref);
    }
    if (sig[0])
      snprintf(buf, sz, "[%s :: Fn (%s)]%s", name_buf, sig, addr_buf);
    else
      snprintf(buf, sz, "[%s :: Fn]%s", name_buf, addr_buf);
  } else {
    /* Builtin: render arity as _  =>  .  convention */
    int mn = e->arity_min > 0 ? e->arity_min : 0;
    int mx = e->arity_max; /* -1 = variadic */

    if (mn == 0 && mx == -1) {
      /* zero-min variadic: Fn _ */
      strcpy(sig, "");
      snprintf(buf, sz, "[%s :: Fn _]", name_buf);
      return;
    }

    /* Required args */
    for (int i = 0; i < mn; i++) {
      if (i > 0)
        strncat(sig, " ", sizeof(sig) - strlen(sig) - 1);
      strncat(sig, "_", sizeof(sig) - strlen(sig) - 1);
    }

    /* Optional args */
    if (mx > mn && mx != -1) {
      strncat(sig, mn > 0 ? " =>" : "=>", sizeof(sig) - strlen(sig) - 1);
      for (int i = mn; i < mx; i++)
        strncat(sig, " _", sizeof(sig) - strlen(sig) - 1);
    }

    /* Rest / variadic */
    if (mx == -1 && mn > 0) {
      strncat(sig, " => _ . _", sizeof(sig) - strlen(sig) - 1);
    }

    if (sig[0])
      snprintf(buf, sz, "[%s :: Fn (%s)]", name_buf, sig);
    else
      snprintf(buf, sz, "[%s :: Fn]", name_buf);
  }
}

static void emit_char_annotation(REPLContext *ctx, LLVMValueRef v64) {
  LLVMValueRef pf = get_or_declare_printf(&ctx->cg);
  LLVMValueRef fmt = LLVMBuildGlobalStringPtr(
      ctx->cg.builder, " (0o%lo, 0x%lX, %ld)\n", "fmt_char_ann");
  LLVMValueRef args[] = {fmt, v64, v64, v64};
  LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, args, 4, "");
}

static void emit_numeric_annotation(REPLContext *ctx, LLVMValueRef val,
                                    bool show_hex) {
  LLVMValueRef pf = get_or_declare_printf(&ctx->cg);
  LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
  LLVMValueRef func =
      LLVMGetBasicBlockParent(LLVMGetInsertBlock(ctx->cg.builder));

  LLVMValueRef v = val;
  if (LLVMTypeOf(val) != i64)
    v = LLVMBuildZExt(ctx->cg.builder, val, i64, "ann_i64");

  LLVMValueRef lo = LLVMConstInt(i64, 0, 0);
  LLVMValueRef hi = LLVMConstInt(i64, 127, 0);
  LLVMValueRef ge = LLVMBuildICmp(ctx->cg.builder, LLVMIntSGE, v, lo, "ge0");
  LLVMValueRef le = LLVMBuildICmp(ctx->cg.builder, LLVMIntSLE, v, hi, "le127");
  LLVMValueRef in_range = LLVMBuildAnd(ctx->cg.builder, ge, le, "in_range");

  LLVMBasicBlockRef range_bb =
      LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_range");
  LLVMBasicBlockRef norange_bb =
      LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_norange");
  LLVMBasicBlockRef cont_bb =
      LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_cont");
  LLVMBuildCondBr(ctx->cg.builder, in_range, range_bb, norange_bb);

  LLVMPositionBuilderAtEnd(ctx->cg.builder, range_bb);
  {
    LLVMValueRef c32 = LLVMConstInt(i64, 32, 0);
    LLVMValueRef is_ctrl =
        LLVMBuildICmp(ctx->cg.builder, LLVMIntSLT, v, c32, "is_ctrl");
    LLVMBasicBlockRef ctrl_bb =
        LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_ctrl");
    LLVMBasicBlockRef nctrl_bb =
        LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_nctrl");
    LLVMBuildCondBr(ctx->cg.builder, is_ctrl, ctrl_bb, nctrl_bb);

    LLVMPositionBuilderAtEnd(ctx->cg.builder, ctrl_bb);
    {
      static const char *ctrl_names[32] = {
          "\\0",   "\\x01", "\\x02", "\\x03", "\\x04", "\\x05", "\\x06",
          "\\a",   "\\b",   "\\t",   "\\n",   "\\v",   "\\f",   "\\r",
          "\\x0E", "\\x0F", "\\x10", "\\x11", "\\x12", "\\x13", "\\x14",
          "\\x15", "\\x16", "\\x17", "\\x18", "\\x19", "\\x1A", "\\x1B",
          "\\x1C", "\\x1D", "\\x1E", "\\x1F"};
      const char *fmt_str =
          show_hex ? " (0o%lo, 0x%lx, '%s')\n" : " (0o%lo, %ld, '%s')\n";
      LLVMValueRef fmt_with =
          LLVMBuildGlobalStringPtr(ctx->cg.builder, fmt_str, "fmt_ctrl");
      LLVMBasicBlockRef ctrl_cont =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ctrl_cont");
      LLVMValueRef sw = LLVMBuildSwitch(ctx->cg.builder, v, ctrl_cont, 32);
      for (int i = 0; i < 32; i++) {
        LLVMBasicBlockRef bb =
            LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ctrl_case");
        LLVMAddCase(sw, LLVMConstInt(i64, i, 0), bb);
        LLVMPositionBuilderAtEnd(ctx->cg.builder, bb);
        LLVMValueRef name =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, ctrl_names[i], "cname");
        LLVMValueRef args[] = {fmt_with, v, v, name};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, args, 4,
                       "");
        LLVMBuildBr(ctx->cg.builder, ctrl_cont);
      }
      LLVMPositionBuilderAtEnd(ctx->cg.builder, ctrl_cont);
      LLVMBuildBr(ctx->cg.builder, cont_bb);
    }

    LLVMPositionBuilderAtEnd(ctx->cg.builder, nctrl_bb);
    {
      LLVMValueRef c127 = LLVMConstInt(i64, 127, 0);
      LLVMValueRef is_del =
          LLVMBuildICmp(ctx->cg.builder, LLVMIntEQ, v, c127, "is_del");
      LLVMBasicBlockRef del_bb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_del");
      LLVMBasicBlockRef print_bb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func, "ann_print");
      LLVMBuildCondBr(ctx->cg.builder, is_del, del_bb, print_bb);

      LLVMPositionBuilderAtEnd(ctx->cg.builder, del_bb);
      {
        const char *fmt_str = show_hex ? " (0o%lo, 0x%lx, 'delete')\n"
                                       : " (0o%lo, %ld, 'delete')\n";
        LLVMValueRef fmt =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, fmt_str, "fmt_del");
        LLVMValueRef args[] = {fmt, v, v};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, args, 3,
                       "");
      }
      LLVMBuildBr(ctx->cg.builder, cont_bb);

      LLVMPositionBuilderAtEnd(ctx->cg.builder, print_bb);
      {
        const char *fmt_str =
            show_hex ? " (0o%lo, 0x%lx, '%c')\n" : " (0o%lo, %ld, '%c')\n";
        LLVMValueRef fmt =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, fmt_str, "fmt_print");
        LLVMValueRef args[] = {fmt, v, v, v};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, args, 4,
                       "");
      }
      LLVMBuildBr(ctx->cg.builder, cont_bb);
    }
  }

  LLVMPositionBuilderAtEnd(ctx->cg.builder, norange_bb);
  {
    const char *fmt_str = show_hex ? " (0o%lo, 0x%lx)\n" : " (0o%lo, %ld)\n";
    LLVMValueRef fmt =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, fmt_str, "fmt_norange");
    LLVMValueRef args[] = {fmt, v, v};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, args, 3,
                   "");
  }
  LLVMBuildBr(ctx->cg.builder, cont_bb);

  LLVMPositionBuilderAtEnd(ctx->cg.builder, cont_bb);
}

/* -------------------------------------------------------------------------
 * emit_auto_print — generate IR to print `val` of type `t`.
 *
 * Key design decisions:
 *
 *   TYPE_LIST  — codegen returns a raw RuntimeList* (from rt_list_create /
 *                rt_list_cons etc.).  We call rt_print_list(list) + "\n".
 *                NOT rt_print_value_newline — that expects a RuntimeValue*.
 *
 *   TYPE_ARR   — val is a stack [N x ElemT]*.  We print it with a compile-
 *                time-unrolled printf loop.  We never call rt_value_array
 *                because that symbol may not be exported from the runtime.
 *
 *   TYPE_RATIO / TYPE_SYMBOL / TYPE_KEYWORD / TYPE_UNKNOWN
 *              — val IS already a RuntimeValue*. Use rt_print_value_newline.
 *
 *   NULL type  — imported function result whose type wasn't propagated.
 *                Treat as RuntimeValue* and call rt_print_value_newline.
 * ------------------------------------------------------------------------- */
static void emit_auto_print(REPLContext *ctx, LLVMValueRef val, Type *t,
                            bool list_is_rv) {
  if (!val)
    return;

  LLVMValueRef pf = get_or_declare_printf(&ctx->cg);
  LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);

  /* Emit call to rt_print_value_newline(val) — val must be RuntimeValue* */
#define EMIT_RV_PRINT(v)                                                       \
  do {                                                                         \
    LLVMValueRef _pfn = get_rt_print_value_newline(&ctx->cg);                  \
    LLVMTypeRef _ft =                                                          \
        LLVMFunctionType(LLVMVoidTypeInContext(ctx->cg.context), &ptr, 1, 0);  \
    LLVMValueRef _a[] = {(v)};                                                 \
    LLVMBuildCall2(ctx->cg.builder, _ft, _pfn, _a, 1, "");                     \
  } while (0)

  /* NULL type signals void return — nothing to print */
  if (!t) {
    return;
  }

  switch (t->kind) {

  case TYPE_FLOAT: {
    LLVMValueRef a[] = {get_fmt_float(&ctx->cg), val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    break;
  }

  case TYPE_INT:
  case TYPE_I8:
  case TYPE_I16:
  case TYPE_I32:
  case TYPE_I64: {
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
    LLVMValueRef v = LLVMTypeOf(val) != i64
                         ? LLVMBuildSExt(ctx->cg.builder, val, i64, "ext")
                         : val;
    LLVMValueRef fn = get_rt_print_int_grouped(&ctx->cg);
    LLVMTypeRef ft = LLVMFunctionType(
        LLVMVoidTypeInContext(ctx->cg.context),
        (LLVMTypeRef[]){i64, LLVMInt32TypeInContext(ctx->cg.context)}, 2, 0);
    LLVMBuildCall2(
        ctx->cg.builder, ft, fn,
        (LLVMValueRef[]){
            v, LLVMConstInt(LLVMInt32TypeInContext(ctx->cg.context), 1, 0)},
        2, "");
    break;
  }

  case TYPE_U8:
  case TYPE_U16:
  case TYPE_U32:
  case TYPE_U64: {
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
    LLVMValueRef v = LLVMTypeOf(val) != i64
                         ? LLVMBuildZExt(ctx->cg.builder, val, i64, "ext")
                         : val;
    LLVMValueRef fn = get_rt_print_uint_grouped(&ctx->cg);
    LLVMTypeRef ft = LLVMFunctionType(
        LLVMVoidTypeInContext(ctx->cg.context),
        (LLVMTypeRef[]){i64, LLVMInt32TypeInContext(ctx->cg.context)}, 2, 0);
    LLVMBuildCall2(
        ctx->cg.builder, ft, fn,
        (LLVMValueRef[]){
            v, LLVMConstInt(LLVMInt32TypeInContext(ctx->cg.context), 1, 0)},
        2, "");
    break;
  }

  case TYPE_I128:
  case TYPE_U128: {
    /* Split into sign + absolute value, print as decimal.
     * Strategy: if negative (I128), negate and print with '-' prefix.
     * Use repeated division by 10 via i64 chunks is complex in IR —
     * simplest correct approach: declare a C helper and call it.     */
    LLVMTypeRef i128 = LLVMInt128TypeInContext(ctx->cg.context);

    LLVMValueRef v =
        LLVMTypeOf(val) != i128
            ? (t->kind == TYPE_U128
                   ? LLVMBuildZExt(ctx->cg.builder, val, i128, "ext128")
                   : LLVMBuildSExt(ctx->cg.builder, val, i128, "ext128"))
            : val;

    /* Declare __print_i128 / __print_u128 helpers if not present */
    const char *helper =
        (t->kind == TYPE_U128) ? "__print_u128" : "__print_i128";
    LLVMValueRef hfn = LLVMGetNamedFunction(ctx->cg.module, helper);
    if (!hfn) {
      LLVMTypeRef ft =
          LLVMFunctionType(LLVMVoidTypeInContext(ctx->cg.context), &i128, 1, 0);
      hfn = LLVMAddFunction(ctx->cg.module, helper, ft);
      LLVMSetLinkage(hfn, LLVMExternalLinkage);
    }
    LLVMValueRef a[] = {v};
    LLVMBuildCall2(
        ctx->cg.builder,
        LLVMFunctionType(LLVMVoidTypeInContext(ctx->cg.context), &i128, 1, 0),
        hfn, a, 1, "");
    break;
  }

  case TYPE_F32: {
    /* widen to double for printf */
    LLVMTypeRef dbl = LLVMDoubleTypeInContext(ctx->cg.context);
    LLVMValueRef v = LLVMBuildFPExt(ctx->cg.builder, val, dbl, "f32_ext");
    LLVMValueRef a[] = {get_fmt_float(&ctx->cg), v};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    break;
  }
  case TYPE_HEX: {
    LLVMValueRef fmt =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, "0x%lX\n", "fmt_hex");
    LLVMValueRef a[] = {fmt, val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    emit_numeric_annotation(ctx, val, false);
    break;
  }
  case TYPE_BIN: {
    LLVMValueRef bin_fn = get_or_declare_print_binary(&ctx->cg);
    LLVMValueRef a[] = {val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(bin_fn), bin_fn, a,
                   1, "");
    emit_numeric_annotation(ctx, val, true);
    break;
  }
  case TYPE_OCT: {
    LLVMValueRef fmt =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, "0o%lo\n", "fmt_oct");
    LLVMValueRef a[] = {fmt, val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    emit_numeric_annotation(ctx, val, true);
    break;
  }

  case TYPE_CHAR: {
    LLVMValueRef fmt =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, "'%c'\n", "fmt_char_quoted");
    LLVMValueRef a[] = {fmt, val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
    LLVMValueRef v64 = LLVMBuildZExt(ctx->cg.builder, val, i64, "char_i64");
    emit_char_annotation(ctx, v64);
    break;
  }

  case TYPE_STRING: {
    LLVMValueRef fmt =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, "\"%s\"\n", "fmt_str_quoted");
    LLVMValueRef a[] = {fmt, val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    break;
  }

  case TYPE_BOOL: {
    LLVMValueRef ts = LLVMBuildGlobalStringPtr(ctx->cg.builder, "True\n", "ts");
    LLVMValueRef fs =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, "False\n", "fs");
    LLVMValueRef s = LLVMBuildSelect(ctx->cg.builder, val, ts, fs, "bs");
    LLVMValueRef a[] = {s};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 1, "");
    break;
  }

  case TYPE_LIST:
    /* Two cases:
     *  list_is_rv=true  → val is RuntimeValue* (imported fn like cadr)
     *                     → call rt_print_value_newline directly
     *  list_is_rv=false → val is RuntimeList* (quote, (list), cons…)
     *                     → box via rt_value_list then print              */
    if (list_is_rv) {
      EMIT_RV_PRINT(val);
    } else {
      LLVMValueRef box_fn = get_rt_value_list(&ctx->cg);
      LLVMTypeRef ft2 = LLVMFunctionType(ptr, &ptr, 1, 0);
      LLVMValueRef bargs[] = {val};
      LLVMValueRef boxed =
          LLVMBuildCall2(ctx->cg.builder, ft2, box_fn, bargs, 1, "boxed_list");
      EMIT_RV_PRINT(boxed);
    }
    break;

  case TYPE_KEYWORD:
    /* Keyword expressions carry RuntimeValue*, just like symbols. */
    EMIT_RV_PRINT(val);
    break;

  case TYPE_MAP:
  case TYPE_SET:
  case TYPE_RATIO:
  case TYPE_SYMBOL:
  case TYPE_UNKNOWN:
  case TYPE_APP:
  case TYPE_OPTIONAL:
  case TYPE_NIL:
    /* val is RuntimeValue* */
    EMIT_RV_PRINT(val);
    break;

  case TYPE_COLL:
    /* Erased collection results carry a tagged RuntimeValue so the REPL
     * must dispatch on the runtime representation (Array/List/Set). */
    EMIT_RV_PRINT(val);
    break;

  case TYPE_PTR: {
    LLVMValueRef fmt =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, "%p\n", "fmt_ptr");
    LLVMValueRef a[] = {fmt, val};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
    break;
  }

  case TYPE_ARR: {
    if (t->arr_is_matrix) {
      /* Matrix values use the boxed nested-list ABI, not arr.fat storage. */
      EMIT_RV_PRINT(val);
      break;
    }
    /* Fat pointer path — val is arr.fat* */
    if (t->arr_is_fat) {
      LLVMValueRef sz = arr_fat_size(&ctx->cg, val);
      Type *et = t->arr_element_type ? t->arr_element_type : type_int();
      LLVMValueRef dp = arr_fat_data(&ctx->cg, val, et);
      LLVMTypeRef el = type_to_llvm(&ctx->cg, et);
      LLVMValueRef pf2 = get_or_declare_printf(&ctx->cg);
      LLVMValueRef open2 = LLVMBuildGlobalStringPtr(ctx->cg.builder, "[", "op");
      LLVMValueRef oa2[] = {open2};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf2), pf2, oa2, 1,
                     "");
      LLVMValueRef func2 =
          LLVMGetBasicBlockParent(LLVMGetInsertBlock(ctx->cg.builder));
      LLVMTypeRef i64t = LLVMInt64TypeInContext(ctx->cg.context);
      LLVMValueRef iptr = LLVMBuildAlloca(ctx->cg.builder, i64t, "pi");
      LLVMBuildStore(ctx->cg.builder, LLVMConstInt(i64t, 0, 0), iptr);
      LLVMBasicBlockRef lc =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func2, "flc");
      LLVMBasicBlockRef lb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func2, "flb");
      LLVMBasicBlockRef la =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func2, "fla");
      LLVMBuildBr(ctx->cg.builder, lc);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, lc);
      LLVMValueRef iv = LLVMBuildLoad2(ctx->cg.builder, i64t, iptr, "iv");
      LLVMValueRef cmp2 =
          LLVMBuildICmp(ctx->cg.builder, LLVMIntSLT, iv, sz, "lc");
      LLVMBuildCondBr(ctx->cg.builder, cmp2, lb, la);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, lb);
      LLVMValueRef iv2 = LLVMBuildLoad2(ctx->cg.builder, i64t, iptr, "iv2");
      /* space between elements */
      LLVMValueRef nz = LLVMBuildICmp(ctx->cg.builder, LLVMIntNE, iv2,
                                      LLVMConstInt(i64t, 0, 0), "nz");
      LLVMBasicBlockRef spbb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func2, "sp");
      LLVMBasicBlockRef nspbb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func2, "nsp");
      LLVMBuildCondBr(ctx->cg.builder, nz, spbb, nspbb);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, spbb);
      LLVMValueRef spstr = LLVMBuildGlobalStringPtr(ctx->cg.builder, " ", "sp");
      LLVMValueRef spa[] = {spstr};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf2), pf2, spa, 1,
                     "");
      LLVMBuildBr(ctx->cg.builder, nspbb);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, nspbb);
      LLVMValueRef iv3 = LLVMBuildLoad2(ctx->cg.builder, i64t, iptr, "iv3");
      LLVMValueRef ep2 = LLVMBuildGEP2(ctx->cg.builder, el, dp, &iv3, 1, "ep");
      LLVMValueRef ev2 = LLVMBuildLoad2(ctx->cg.builder, el, ep2, "ev");
      if (type_is_float(et)) {
        LLVMValueRef a2[] = {get_fmt_float_no_newline(&ctx->cg), ev2};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf2), pf2, a2, 2,
                       "");
      } else {
        LLVMValueRef ext2 =
            LLVMTypeOf(ev2) != i64t
                ? LLVMBuildZExt(ctx->cg.builder, ev2, i64t, "wi")
                : ev2;
        LLVMValueRef a2[] = {get_fmt_int_no_newline(&ctx->cg), ext2};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf2), pf2, a2, 2,
                       "");
      }
      LLVMValueRef nxt =
          LLVMBuildAdd(ctx->cg.builder, iv3, LLVMConstInt(i64t, 1, 0), "nxt");
      LLVMBuildStore(ctx->cg.builder, nxt, iptr);
      LLVMBuildBr(ctx->cg.builder, lc);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, la);
      LLVMValueRef cl2 = LLVMBuildGlobalStringPtr(ctx->cg.builder, "]\n", "cl");
      LLVMValueRef cla[] = {cl2};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf2), pf2, cla, 1,
                     "");
      break;
    }
    /* val is a stack-allocated [N x ElemType]*.
     * We never call rt_value_array (may not be exported).
     * Instead: print "[" then each element with printf, then "]\n".
     * All element types we support are either i64, double, or i8. */
    if (!t->arr_element_type || t->arr_size <= 0) {
      /* Unknown shape — print as pointer */
      LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
      LLVMValueRef as_int = LLVMBuildPtrToInt(ctx->cg.builder, val, i64, "ap");
      LLVMValueRef a[] = {get_fmt_int(&ctx->cg), as_int};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
      break;
    }

    int n = t->arr_size;
    LLVMTypeRef arr_llvm = type_to_llvm(&ctx->cg, t);
    LLVMTypeRef elem_llvm = type_to_llvm(&ctx->cg, t->arr_element_type);
    TypeKind ek = t->arr_element_type->kind;

    /* "[" */
    {
      LLVMValueRef s = LLVMBuildGlobalStringPtr(ctx->cg.builder, "[", "ob");
      LLVMValueRef a[] = {s};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 1, "");
    }

    for (int i = 0; i < n; i++) {
      if (i > 0) {
        LLVMValueRef sp = LLVMBuildGlobalStringPtr(ctx->cg.builder, " ", "sp");
        LLVMValueRef a[] = {sp};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 1,
                       "");
      }
      LLVMValueRef zero =
          LLVMConstInt(LLVMInt32TypeInContext(ctx->cg.context), 0, 0);
      LLVMValueRef idx =
          LLVMConstInt(LLVMInt32TypeInContext(ctx->cg.context), i, 0);
      LLVMValueRef el;
      if (LLVMGetTypeKind(LLVMTypeOf(val)) == LLVMArrayTypeKind) {
        /* val is a bare [N x T] value (loaded from global) —
         * extract element by index directly, no GEP needed */
        el = LLVMBuildExtractValue(ctx->cg.builder, val, (unsigned)i, "el");
      } else {
        /* val is a pointer to [N x T] (alloca or global ptr) */
        LLVMValueRef idxs[] = {zero, idx};
        LLVMValueRef ep =
            LLVMBuildGEP2(ctx->cg.builder, arr_llvm, val, idxs, 2, "ep");
        el = LLVMBuildLoad2(ctx->cg.builder, elem_llvm, ep, "el");
      }

      if (ek == TYPE_FLOAT) {
        LLVMValueRef a[] = {get_fmt_float_no_newline(&ctx->cg), el};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2,
                       "");
      } else if (ek == TYPE_CHAR) {
        LLVMValueRef a[] = {get_fmt_char_no_newline(&ctx->cg), el};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2,
                       "");
      } else {
        /* INT / HEX / BIN / OCT — widen to i64 if needed */
        LLVMTypeRef i64t = LLVMInt64TypeInContext(ctx->cg.context);
        if (LLVMTypeOf(el) != i64t)
          el = LLVMBuildZExt(ctx->cg.builder, el, i64t, "wi");
        LLVMValueRef a[] = {get_fmt_int_no_newline(&ctx->cg), el};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2,
                       "");
      }
    }

    /* "]\n" */
    {
      LLVMValueRef s = LLVMBuildGlobalStringPtr(ctx->cg.builder, "]\n", "cb");
      LLVMValueRef a[] = {s};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 1, "");
    }
    break;
  }

  case TYPE_LAYOUT: {
    /* Resolve layout ref to full type if needed */
    if (t->layout_field_count == 0 && t->layout_name) {
      Type *full = env_lookup_layout(ctx->cg.env, t->layout_name);
      if (full && full->layout_field_count > 0)
        t = full;
    }
    char struct_name[256];
    snprintf(struct_name, sizeof(struct_name), "layout.%s", t->layout_name);
    LLVMTypeRef struct_llvm = LLVMGetTypeByName2(ctx->cg.context, struct_name);
    if (!struct_llvm)
      break;
    if (t->layout_field_count == 0)
      break;

    /* val is already a ptr to the struct data — use it directly.
     * We do NOT call __layout_ptr_get here; that helper is only
     * for named variables stored in the layout pointer table.    */
    LLVMValueRef heap_ptr = val;

    int max_name_len = 0;
    for (int i = 0; i < t->layout_field_count; i++) {
      int n = (int)strlen(t->layout_fields[i].name);
      if (n > max_name_len)
        max_name_len = n;
    }

    // We can't know value widths at IR-gen time, so we use a two-pass
    // approach: emit a sprintf into a temp buffer, measure with strlen,
    // track max across fields, then print aligned.
    // Since this is complex in IR, we use a simpler approach:
    // print each field into a host-side buffer at JIT runtime via a
    // helper function. Instead, we use printf with %*#g and let the
    // caller figure out width by printing name+value into fixed buf.
    //
    // Simplest practical approach: use snprintf at codegen time on
    // constant values — but values aren't constant. So: emit the
    // struct name line, then for each field emit "[name value]" with
    // the value printed via printf, using max_name_len for name padding
    // and a runtime-computed value width via two printf calls (one to
    // a buffer, one to stdout). This is complex.
    //
    // Practical compromise: use a fixed value column of max(12, longest_name+2)
    // but make the ] position dynamic by printing into a stack buffer
    // and then printing that buffer.

    // Print "(StructName \n"

    char open_buf[128];
    snprintf(open_buf, sizeof(open_buf), "(%s", t->layout_name);
    LLVMValueRef open_s =
        LLVMBuildGlobalStringPtr(ctx->cg.builder, open_buf, "lay_open");
    LLVMValueRef oa[] = {open_s};
    LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, oa, 1, "");

    int indent = (int)strlen(t->layout_name) + 2;

    // Declare snprintf
    LLVMValueRef snprintf_fn = LLVMGetNamedFunction(ctx->cg.module, "snprintf");
    if (!snprintf_fn) {
      LLVMTypeRef i32 = LLVMInt32TypeInContext(ctx->cg.context);
      LLVMTypeRef ptr =
          LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
      LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
      LLVMTypeRef params[] = {ptr, i64, ptr};
      LLVMTypeRef ft = LLVMFunctionType(i32, params, 3, true);
      snprintf_fn = LLVMAddFunction(ctx->cg.module, "snprintf", ft);
      LLVMSetLinkage(snprintf_fn, LLVMExternalLinkage);
    }
    LLVMValueRef strlen_fn = LLVMGetNamedFunction(ctx->cg.module, "strlen");
    if (!strlen_fn) {
      LLVMTypeRef ptr =
          LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
      LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
      LLVMTypeRef ft = LLVMFunctionType(i64, &ptr, 1, 0);
      strlen_fn = LLVMAddFunction(ctx->cg.module, "strlen", ft);
      LLVMSetLinkage(strlen_fn, LLVMExternalLinkage);
    }

    // For each field: snprintf value into a 64-byte stack buffer,
    // then print "[name<pad> <valbuf><pad>]" aligned by value length.
    // We track max_val_len across fields using alloca'd variables.
    LLVMTypeRef i32 = LLVMInt32TypeInContext(ctx->cg.context);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->cg.context);
    LLVMTypeRef ptr =
        LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);

    // Allocate one 64-byte buffer per field for value strings
    // and store their lengths
    LLVMValueRef *val_bufs =
        malloc(sizeof(LLVMValueRef) * t->layout_field_count);
    LLVMValueRef *val_lens =
        malloc(sizeof(LLVMValueRef) * t->layout_field_count);

    LLVMValueRef max_len_ptr =
        LLVMBuildAlloca(ctx->cg.builder, i32, "max_val_len");
    LLVMBuildStore(ctx->cg.builder, LLVMConstInt(i32, 1, 0), max_len_ptr);

    LLVMValueRef func =
        LLVMGetBasicBlockParent(LLVMGetInsertBlock(ctx->cg.builder));

    for (int i = 0; i < t->layout_field_count; i++) {
      val_bufs[i] = LLVMBuildArrayAlloca(ctx->cg.builder,
                                         LLVMInt8TypeInContext(ctx->cg.context),
                                         LLVMConstInt(i32, 64, 0), "vbuf");

      LLVMValueRef fidx_v = LLVMConstInt(i32, i, 0);
      LLVMValueRef zero_idx = LLVMConstInt(i32, 0, 0);
      LLVMValueRef idxs[] = {zero_idx, fidx_v};
      LLVMValueRef gep =
          LLVMBuildGEP2(ctx->cg.builder, struct_llvm, heap_ptr, idxs, 2, "fp");
      Type *ft_field = t->layout_fields[i].type;
      LLVMTypeRef ft_llvm = type_to_llvm(&ctx->cg, ft_field);
      LLVMValueRef fval = LLVMBuildLoad2(ctx->cg.builder, ft_llvm, gep, "fv");

      // snprintf value into buffer
      LLVMValueRef buf_size = LLVMConstInt(i64, 64, 0);
      if (ft_field->kind == TYPE_FLOAT) {
        LLVMValueRef fmt_s =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, "%g", "fmtf");
        LLVMTypeRef sn_params[] = {ptr, i64, ptr,
                                   LLVMDoubleTypeInContext(ctx->cg.context)};
        LLVMTypeRef sn_ft = LLVMFunctionType(i32, sn_params, 4, false);
        LLVMValueRef sargs[] = {val_bufs[i], buf_size, fmt_s, fval};
        LLVMBuildCall2(ctx->cg.builder, sn_ft, snprintf_fn, sargs, 4, "");
        // If no '.' or 'e' in result, append ".0" to show it's a float
        LLVMValueRef strchr_fn = LLVMGetNamedFunction(ctx->cg.module, "strchr");
        if (!strchr_fn) {
          LLVMTypeRef sc_params[] = {ptr, i32};
          LLVMTypeRef sc_ft = LLVMFunctionType(ptr, sc_params, 2, false);
          strchr_fn = LLVMAddFunction(ctx->cg.module, "strchr", sc_ft);
          LLVMSetLinkage(strchr_fn, LLVMExternalLinkage);
        }
        LLVMValueRef strcat_fn = LLVMGetNamedFunction(ctx->cg.module, "strcat");
        if (!strcat_fn) {
          LLVMTypeRef sc_params[] = {ptr, ptr};
          LLVMTypeRef sc_ft = LLVMFunctionType(ptr, sc_params, 2, false);
          strcat_fn = LLVMAddFunction(ctx->cg.module, "strcat", sc_ft);
          LLVMSetLinkage(strcat_fn, LLVMExternalLinkage);
        }
        // has_dot = strchr(buf, '.') != NULL
        LLVMValueRef dot_char = LLVMConstInt(i32, '.', 0);
        LLVMValueRef sc_args1[] = {val_bufs[i], dot_char};
        LLVMTypeRef sc_ft1_p[] = {ptr, i32};
        LLVMValueRef has_dot = LLVMBuildCall2(
            ctx->cg.builder, LLVMFunctionType(ptr, sc_ft1_p, 2, false),
            strchr_fn, sc_args1, 2, "has_dot");
        // has_e = strchr(buf, 'e') != NULL
        LLVMValueRef e_char = LLVMConstInt(i32, 'e', 0);
        LLVMValueRef sc_args2[] = {val_bufs[i], e_char};
        LLVMValueRef has_e = LLVMBuildCall2(
            ctx->cg.builder, LLVMFunctionType(ptr, sc_ft1_p, 2, false),
            strchr_fn, sc_args2, 2, "has_e");
        // null ptr = 0
        LLVMValueRef null_ptr = LLVMConstPointerNull(ptr);
        LLVMValueRef no_dot = LLVMBuildICmp(ctx->cg.builder, LLVMIntEQ, has_dot,
                                            null_ptr, "no_dot");
        LLVMValueRef no_e =
            LLVMBuildICmp(ctx->cg.builder, LLVMIntEQ, has_e, null_ptr, "no_e");
        LLVMValueRef needs_dot =
            LLVMBuildAnd(ctx->cg.builder, no_dot, no_e, "needs_dot");
        LLVMBasicBlockRef append_bb =
            LLVMAppendBasicBlockInContext(ctx->cg.context, func, "append_dot");
        LLVMBasicBlockRef skip_bb =
            LLVMAppendBasicBlockInContext(ctx->cg.context, func, "skip_dot");
        LLVMBuildCondBr(ctx->cg.builder, needs_dot, append_bb, skip_bb);
        LLVMPositionBuilderAtEnd(ctx->cg.builder, append_bb);
        LLVMValueRef dot_str =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, ".0", "dot_str");
        LLVMValueRef cat_args[] = {val_bufs[i], dot_str};
        LLVMTypeRef cat_ft_p[] = {ptr, ptr};
        LLVMBuildCall2(ctx->cg.builder,
                       LLVMFunctionType(ptr, cat_ft_p, 2, false), strcat_fn,
                       cat_args, 2, "");
        LLVMBuildBr(ctx->cg.builder, skip_bb);
        LLVMPositionBuilderAtEnd(ctx->cg.builder, skip_bb);
      } else if (ft_field->kind == TYPE_CHAR) {
        /* Print as decimal integer, not char — char fields in
         * C structs (like Color.r) are numeric, not text        */
        LLVMTypeRef i64t = LLVMInt64TypeInContext(ctx->cg.context);
        LLVMValueRef fval_ext =
            LLVMBuildZExt(ctx->cg.builder, fval, i64t, "char_ext");
        LLVMValueRef fmt_s =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, "%ld", "fmtc");
        LLVMTypeRef sn_p[] = {ptr, i64, ptr, i64t};
        LLVMBuildCall2(
            ctx->cg.builder, LLVMFunctionType(i32, sn_p, 4, false), snprintf_fn,
            (LLVMValueRef[]){val_bufs[i], buf_size, fmt_s, fval_ext}, 4, "");
      } else if (ft_field->kind == TYPE_STRING) {
        LLVMValueRef fmt_s =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, "\"%s\"", "fmts");
        LLVMValueRef sargs[] = {val_bufs[i], buf_size, fmt_s, fval};
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(snprintf_fn),
                       snprintf_fn, sargs, 4, "");
      } else if (ft_field->kind == TYPE_ARR) {
        // Print array fields as "[...]"
        LLVMValueRef fmt_s =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, "[array]", "fmtarr");
        LLVMTypeRef sn_p[] = {ptr, i64, ptr};
        LLVMBuildCall2(ctx->cg.builder, LLVMFunctionType(i32, sn_p, 3, false),
                       snprintf_fn,
                       (LLVMValueRef[]){val_bufs[i], buf_size, fmt_s}, 3, "");
      } else {
        LLVMTypeRef i64t = LLVMInt64TypeInContext(ctx->cg.context);
        LLVMValueRef fval_ext = fval;
        if (LLVMTypeOf(fval) != i64t) {
          /* Use ZExt for unsigned types, SExt for signed */
          bool is_unsigned =
              (ft_field->kind == TYPE_U8 || ft_field->kind == TYPE_U16 ||
               ft_field->kind == TYPE_U32 || ft_field->kind == TYPE_U64);
          fval_ext = is_unsigned
                         ? LLVMBuildZExt(ctx->cg.builder, fval, i64t, "wi")
                         : LLVMBuildSExt(ctx->cg.builder, fval, i64t, "wi");
        }
        LLVMValueRef fmt_s =
            LLVMBuildGlobalStringPtr(ctx->cg.builder, "%ld", "fmti");
        LLVMTypeRef sn_p[] = {ptr, i64, ptr, i64t};
        LLVMBuildCall2(
            ctx->cg.builder, LLVMFunctionType(i32, sn_p, 4, false), snprintf_fn,
            (LLVMValueRef[]){val_bufs[i], buf_size, fmt_s, fval_ext}, 4, "");
      }

      // strlen of the buffer
      LLVMValueRef slen_args[] = {val_bufs[i]};
      LLVMValueRef slen =
          LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(strlen_fn),
                         strlen_fn, slen_args, 1, "slen");
      LLVMValueRef slen32 =
          LLVMBuildTrunc(ctx->cg.builder, slen, i32, "slen32");
      val_lens[i] = slen32;

      // update max_len_ptr if slen32 > current max
      LLVMValueRef cur_max =
          LLVMBuildLoad2(ctx->cg.builder, i32, max_len_ptr, "cur_max");
      LLVMValueRef is_bigger = LLVMBuildICmp(ctx->cg.builder, LLVMIntSGT,
                                             slen32, cur_max, "is_bigger");
      LLVMBasicBlockRef update_bb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func, "upd");
      LLVMBasicBlockRef cont_bb =
          LLVMAppendBasicBlockInContext(ctx->cg.context, func, "cont");
      LLVMBuildCondBr(ctx->cg.builder, is_bigger, update_bb, cont_bb);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, update_bb);
      LLVMBuildStore(ctx->cg.builder, slen32, max_len_ptr);
      LLVMBuildBr(ctx->cg.builder, cont_bb);
      LLVMPositionBuilderAtEnd(ctx->cg.builder, cont_bb);
    }

    // Now print each field using max_val_len for alignment
    LLVMValueRef max_len =
        LLVMBuildLoad2(ctx->cg.builder, i32, max_len_ptr, "max_len");

    for (int i = 0; i < t->layout_field_count; i++) {
      // prefix: indent + "[" + name padded to max_name_len + " "
      char prefix_buf[256];
      if (i == 0) {
        snprintf(prefix_buf, sizeof(prefix_buf), " [%-*s ", max_name_len,
                 t->layout_fields[i].name);
      } else {
        snprintf(prefix_buf, sizeof(prefix_buf), "%*s[%-*s ", indent, "",
                 max_name_len, t->layout_fields[i].name);
      }

      LLVMValueRef pre_s =
          LLVMBuildGlobalStringPtr(ctx->cg.builder, prefix_buf, "lay_pre");
      LLVMValueRef pa[] = {pre_s};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, pa, 1,
                     "");

      // print value from buffer
      LLVMValueRef fmt_s =
          LLVMBuildGlobalStringPtr(ctx->cg.builder, "%-*s", "fmtv");
      LLVMValueRef vargs[] = {fmt_s, max_len, val_bufs[i]};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, vargs, 3,
                     "");

      // closing bracket + newline
      const char *suffix = (i < t->layout_field_count - 1) ? "]\n" : "])\n";
      LLVMValueRef suf_s =
          LLVMBuildGlobalStringPtr(ctx->cg.builder, suffix, "lay_suf");
      LLVMValueRef sa[] = {suf_s};
      LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, sa, 1,
                     "");
    }

    free(val_bufs);
    free(val_lens);
    break;
  }

  default:
    break;
  }

#undef EMIT_RV_PRINT
}

/* -------------------------------------------------------------------------
 * emit_proc_print — emit IR that prints a procedure description string.
 * We bake the description as a global string constant at JIT compile time.
 * ------------------------------------------------------------------------- */
static void emit_proc_print(REPLContext *ctx, EnvEntry *e) {
  char desc[512];
  build_proc_description(e, desc, sizeof(desc));

  /* Append newline */
  char desc_nl[520];
  snprintf(desc_nl, sizeof(desc_nl), "%s\n", desc);

  LLVMValueRef gs =
      LLVMBuildGlobalStringPtr(ctx->cg.builder, desc_nl, "procdesc");
  LLVMValueRef pf = get_or_declare_printf(&ctx->cg);
  LLVMValueRef fmt = get_fmt_str(&ctx->cg);
  LLVMValueRef a[] = {fmt, gs};
  LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(pf), pf, a, 2, "");
}

/// JIT compile and run

static bool repl_jit_cache_path(REPLContext *ctx, LLVMModuleRef mod, char *path,
                                size_t capacity);
static LLVMMemoryBufferRef repl_jit_cache_load(const char *path,
                                               const uint8_t fingerprint[32]);
static void repl_jit_cache_arm(REPLContext *ctx, const char *path);
static LLVMErrorRef repl_jit_cache_capture_object(void *opaque,
                                                  LLVMMemoryBufferRef *object);

static bool close_and_run_impl(REPLContext *ctx, bool commit_values) {
  LLVMBuildRetVoid(ctx->cg.builder);

  if (getenv("REPL_DUMP_IR") &&
      ctx->cg.diagnostic_policy.format != MON_DIAGNOSTIC_FORMAT_JSON) {
    char *ir = LLVMPrintModuleToString(ctx->cg.module);
    fprintf(stderr, "=== IR ===\n%s=== END IR ===\n", ir);
    LLVMDisposeMessage(ir);
  }

  LLVMValueRef wfn = LLVMGetNamedFunction(ctx->cg.module, g_wrapper_name);
  if (LLVMVerifyFunction(wfn, LLVMReturnStatusAction) != 0) {
    const char *diagnostic = "generated REPL function failed LLVM verification";
    repl_set_last_diagnostic(ctx, diagnostic);
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  MON_DIAG_INTERNAL_INVALID_LLVM_IR, parser_get_filename(), 0,
                  0, 0, 0, diagnostic);
    return false;
  }

  char *err = NULL;
  if (LLVMVerifyModule(ctx->cg.module, LLVMReturnStatusAction, &err) != 0) {
    char diagnostic[4096];
    snprintf(diagnostic, sizeof(diagnostic),
             "generated REPL module failed LLVM verification: %s",
             err ? err : "unknown LLVM module verification failure");
    repl_set_last_diagnostic(ctx, diagnostic);
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  MON_DIAG_INTERNAL_INVALID_LLVM_IR, parser_get_filename(), 0,
                  0, 0, 0, diagnostic);
    LLVMDisposeMessage(err);
    return false;
  }
  if (err)
    LLVMDisposeMessage(err);

  LLVMModuleRef mod = ctx->cg.module;
  ctx->cg.module = NULL;
  repl_orc_configure_module(ctx, mod, NULL);

  /* A Glemax startup batch can contain the whole compatibility image in a
   * single ORC module.  The old 512-name cap silently dropped later
   * getters/functions, so a following form reported a misleading missing
   * host binding.  Keep ample headroom for the live image; the fixed-width
   * names preserve the existing bounded symbol-registration contract. */
  char defined_names[4096][256];
  int defined_count = 0;
  for (LLVMValueRef fnv = LLVMGetFirstFunction(mod);
       fnv && defined_count < 4096; fnv = LLVMGetNextFunction(fnv)) {
    const char *name = LLVMGetValueName(fnv);
    if (!name || !*name)
      continue;
    if (strncmp(name, "__repl_wrap_", 12) == 0)
      continue;
    if (LLVMCountBasicBlocks(fnv) == 0)
      continue;
    LLVMLinkage linkage = LLVMGetLinkage(fnv);
    if (linkage == LLVMPrivateLinkage || linkage == LLVMInternalLinkage)
      continue;
    strncpy(defined_names[defined_count], name,
            sizeof(defined_names[defined_count]) - 1);
    defined_names[defined_count][sizeof(defined_names[defined_count]) - 1] =
        '\0';
    defined_count++;
  }
  /* Do not LLJITLookup data symbols here. LLVM 18's ORC path can fault on
   * cross-module data lookups in this REPL shape; value definitions expose
   * exported getter functions instead, and those are covered above. */

  char cache_path[4096] = "";
  bool cache_available =
      commit_values &&
      repl_jit_cache_path(ctx, mod, cache_path, sizeof(cache_path));
  LLVMMemoryBufferRef cached_object =
      cache_available
          ? repl_jit_cache_load(cache_path, ctx->jit_cache_object_fingerprint)
          : NULL;
  bool cache_hit = cached_object != NULL;
  LLVMErrorRef add_err = NULL;
  if (cache_hit) {
    add_err = LLVMOrcLLJITAddObjectFile(ctx->jit, ctx->jd, cached_object);
    if (add_err) {
      LLVMConsumeError(add_err);
      add_err = NULL;
      remove(cache_path);
      cache_hit = false;
      if (getenv("MONAD_JIT_CACHE_TRACE"))
        fprintf(stderr, "[monad-jit-cache] repair %s\n", cache_path);
    } else {
      LLVMDisposeModule(mod);
      mod = NULL;
      if (getenv("MONAD_JIT_CACHE_TRACE"))
        fprintf(stderr, "[monad-jit-cache] hit %s source=%s\n", cache_path,
                g_active_source_name ? g_active_source_name : "<input>");
    }
  }

  if (!cache_hit) {
    LLVMTargetMachineRef tm =
        repl_orc_create_target_machine(LLVMCodeGenLevelNone);
    repl_orc_configure_module(ctx, mod, tm);
    if (!repl_orc_run_pass_pipeline(ctx, mod, tm)) {
      if (tm)
        LLVMDisposeTargetMachine(tm);
      LLVMDisposeModule(mod);
      return false;
    }
    if (tm)
      LLVMDisposeTargetMachine(tm);

    LLVMOrcThreadSafeModuleRef tsm =
        LLVMOrcCreateNewThreadSafeModule(mod, ctx->tsc);
    repl_jit_cache_arm(ctx, cache_available ? cache_path : "");
    add_err = LLVMOrcLLJITAddLLVMIRModule(ctx->jit, ctx->jd, tsm);
    if (add_err) {
      ctx->jit_cache_pending_path[0] = '\0';
      ctx->jit_cache_pending_fingerprint_valid = false;
    }
  }
  if (add_err) {
    repl_report_llvm_error(ctx, "Error: ORC could not add REPL module",
                           add_err);
    return false;
  }

  LLVMOrcExecutorAddress wrapper_addr = 0;
  LLVMErrorRef lookup_err =
      LLVMOrcLLJITLookup(ctx->jit, &wrapper_addr, g_wrapper_name);
  ctx->jit_cache_pending_path[0] = '\0';
  ctx->jit_cache_pending_fingerprint_valid = false;
  if (lookup_err) {
    repl_report_llvm_error(ctx, "Error: ORC lookup failed", lookup_err);
    return false;
  }

  void (*fn)(void) = (void (*)(void))(uintptr_t)wrapper_addr;

  if (!fn) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_REPL_WRAPPER_NOT_FOUND, NULL, 0, 0, 0, 0,
                        "JIT could not find the generated evaluation wrapper");
    return false;
  }

  fn();

  for (int i = 0; i < defined_count; i++) {
    LLVMOrcExecutorAddress addr = 0;
    LLVMErrorRef sym_err =
        LLVMOrcLLJITLookup(ctx->jit, &addr, defined_names[i]);
    if (sym_err) {
      repl_report_llvm_error(ctx, "REPL: ORC symbol registration lookup failed",
                             sym_err);
      continue;
    }
    if (addr)
      register_imported_sym(defined_names[i], (void *)(uintptr_t)addr);
  }

  /* Commit boxed live-image cells before their transient evaluation arena
   * is recycled.  This is the define-side counterpart of
   * repl_binding_runtime_set (the setq path). */
  if (commit_values) {
    repl_persist_dynamic_globals();
    arena_reset(&g_eval_arena);
  }
  return true;
}

static bool close_and_run(REPLContext *ctx) {
  return close_and_run_impl(ctx, true);
}

// Discard a broken module and recover a clean state
static void recover_module(REPLContext *ctx) {
  if (ctx->cg.module) {
    LLVMDisposeModule(ctx->cg.module);
    ctx->cg.module = NULL;
  }
  if (ctx->cg.builder) {
    LLVMDisposeBuilder(ctx->cg.builder);
    ctx->cg.builder = NULL;
  }
}

static bool repl_binding_native_value(REPLContext *ctx, EnvEntry *entry,
                                      RuntimeValue **value) {
  if (ctx->batch_active) {
    repl_set_last_diagnostic(
        ctx, "cannot reflect a native procedure during an open source batch");
    return false;
  }
  char previous_wrapper[sizeof(g_wrapper_name)];
  memcpy(previous_wrapper, g_wrapper_name, sizeof(previous_wrapper));
  snprintf(g_wrapper_name, sizeof(g_wrapper_name), WRAPPER_FMT,
           g_wrapper_seq++);
  fresh_module(ctx, "__repl_native_reflection");
  open_wrapper(ctx);
  ctx->cg.last_diagnostic_id = MON_DIAG_NONE;
  ctx->cg.last_diagnostic_line = 0;
  ctx->cg.last_diagnostic_column = 0;
  ctx->cg.last_diagnostic_end_column = 0;
  bool previous_error_jmp = ctx->cg.error_jmp_set;
  ctx->cg.error_jmp_set = true;
  bool ok = false;
  if (setjmp(ctx->cg.error_jmp) == 0) {
    LLVMValueRef closure = codegen_function_value(&ctx->cg, entry);
    if (closure) {
      LLVMTypeRef output_type = LLVMPointerType(LLVMTypeOf(closure), 0);
      LLVMValueRef output = LLVMConstIntToPtr(
          LLVMConstInt(LLVMInt64TypeInContext(ctx->cg.context),
                       (uint64_t)(uintptr_t)value, 0),
          output_type);
      LLVMBuildStore(ctx->cg.builder, closure, output);
      ctx->cg.error_jmp_set = previous_error_jmp;
      /* Reflection creates a heap-owned closure, no image variable.
       * Do not reset the evaluation arena: a host may request this
       * adapter while an outer JIT frame still holds arena values. */
      ok = close_and_run_impl(ctx, false) && *value != NULL;
    }
  } else {
    repl_capture_codegen_diagnostic(ctx);
  }
  ctx->cg.error_jmp_set = previous_error_jmp;
  if (!ok)
    recover_module(ctx);
  memcpy(g_wrapper_name, previous_wrapper, sizeof(g_wrapper_name));
  char next[64];
  snprintf(next, sizeof(next), "__repl_%u", ctx->expr_count);
  fresh_module(ctx, next);
  return ok;
}

/// Import support

// Compile the module to a shared library, dlopen it, run its init function,
// then use nm to discover exported symbols and inject them into the env.

static bool file_exists_r(const char *p) { return access(p, F_OK) == 0; }

#define MONAD_REPL_CACHE_ABI "monad-repl-image-v1"
#define MONAD_REPL_JIT_CACHE_ABI "monad-repl-jit-object-mimg-v1"

static uint64_t repl_cache_hash_bytes(uint64_t hash, const void *data,
                                      size_t size) {
  const unsigned char *bytes = data;
  for (size_t i = 0; i < size; i++) {
    hash ^= bytes[i];
    hash *= UINT64_C(1099511628211);
  }
  return hash;
}

static uint64_t repl_cache_hash_string(uint64_t hash, const char *value) {
  return repl_cache_hash_bytes(hash, value, strlen(value) + 1);
}

static bool repl_cache_hash_file(uint64_t *hash, const char *path) {
  FILE *file = fopen(path, "rb");
  if (!file)
    return false;
  unsigned char buffer[64 * 1024];
  size_t count;
  while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
    *hash = repl_cache_hash_bytes(*hash, buffer, count);
  bool ok = !ferror(file);
  fclose(file);
  return ok;
}

static void repl_jit_hash_bytes(HIRSha256 *hash, const void *data,
                                size_t size) {
  hir_graph_sha256_update(hash, data, size);
}

static void repl_jit_hash_string(HIRSha256 *hash, const char *value) {
  const char *text = value ? value : "";
  repl_jit_hash_bytes(hash, text, strlen(text) + 1);
}

static bool repl_jit_hash_file(HIRSha256 *hash, const char *path) {
  FILE *file = fopen(path, "rb");
  if (!file)
    return false;
  unsigned char buffer[64 * 1024];
  size_t count;
  while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
    repl_jit_hash_bytes(hash, buffer, count);
  bool ok = !ferror(file);
  fclose(file);
  return ok;
}

static void repl_cache_compiler_path(char *path, size_t capacity);

static bool repl_jit_cache_build_fingerprint(LLVMOrcLLJITRef jit,
                                             uint8_t fingerprint[32]) {
#if defined(__linux__)
  HIRSha256 hash;
  hir_graph_sha256_init(&hash);
  repl_jit_hash_string(&hash, "monad-repl-jit-build-v2");
  repl_jit_hash_string(&hash, LLVM_VERSION_STRING);

  char *triple = LLVMGetDefaultTargetTriple();
  char *cpu = LLVMGetHostCPUName();
  char *features = LLVMGetHostCPUFeatures();
  repl_jit_hash_string(&hash, triple);
  repl_jit_hash_string(&hash, cpu);
  repl_jit_hash_string(&hash, features);
  const char *layout = jit ? LLVMOrcLLJITGetDataLayoutStr(jit) : NULL;
  repl_jit_hash_string(&hash, layout);
  if (triple)
    LLVMDisposeMessage(triple);
  if (cpu)
    LLVMDisposeMessage(cpu);
  if (features)
    LLVMDisposeMessage(features);

  char compiler_path[1024];
  repl_cache_compiler_path(compiler_path, sizeof(compiler_path));
  if (!compiler_path[0] || !repl_jit_hash_file(&hash, compiler_path))
    return false;
  hir_graph_sha256_final(&hash, fingerprint);
  return true;
#else
  (void)jit;
  (void)fingerprint;
  return false;
#endif
}

static void repl_cache_compiler_path(char *path, size_t capacity) {
#if defined(_WIN32)
  DWORD count = GetModuleFileNameA(NULL, path, (DWORD)capacity);
  if (count == 0 || count >= capacity)
    path[0] = '\0';
#elif defined(__linux__)
  ssize_t count = readlink("/proc/self/exe", path, capacity - 1);
  if (count < 0)
    path[0] = '\0';
  else
    path[count] = '\0';
#else
  path[0] = '\0';
#endif
}

static bool repl_cache_artifact_sane(const char *path) {
  struct stat info;
#if !defined(_WIN32)
  if (lstat(path, &info) != 0 || !S_ISREG(info.st_mode) ||
      info.st_uid != geteuid() || info.st_size < 4096)
    return false;
#else
  if (stat(path, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 4096)
    return false;
#endif
#if !defined(_WIN32)
  unsigned char magic[4] = {0};
  FILE *file = fopen(path, "rb");
  if (!file)
    return false;
  size_t count = fread(magic, 1, sizeof(magic), file);
  fclose(file);
  return count == sizeof(magic) && magic[0] == 0x7f && magic[1] == 'E' &&
         magic[2] == 'L' && magic[3] == 'F';
#else
  return true;
#endif
}

/* Temporary JIT objects live in /tmp, while the persistent cache normally
 * lives on $HOME.  Those are often different filesystems (tmpfs versus the
 * user's disk), so rename(2) returns EXDEV and silently discarded the cache.
 * Publish through a same-directory temporary file in that case; this keeps
 * the cache atomic without requiring the compiler to place large build
 * artifacts in the user's home directory. */
static bool repl_cache_publish(const char *source, const char *destination) {
  if (rename(source, destination) == 0)
    return true;
  if (errno != EXDEV)
    return false;

  size_t n = strlen(destination) + 32;
  char *temporary = malloc(n);
  if (!temporary)
    return false;
  snprintf(temporary, n, "%s.tmp.%ld", destination, (long)getpid());
  int in = open(source, O_RDONLY);
  int out = open(temporary, O_WRONLY | O_CREAT | O_EXCL, 0600);
  bool ok = in >= 0 && out >= 0;
  unsigned char buffer[64 * 1024];
  while (ok) {
    ssize_t got = read(in, buffer, sizeof(buffer));
    if (got == 0)
      break;
    if (got < 0) {
      ok = false;
      break;
    }
    ssize_t at = 0;
    while (at < got) {
      ssize_t wrote = write(out, buffer + at, (size_t)(got - at));
      if (wrote <= 0) {
        ok = false;
        break;
      }
      at += wrote;
    }
  }
  if (ok)
    ok = fsync(out) == 0;
  if (in >= 0)
    close(in);
  if (out >= 0 && close(out) != 0)
    ok = false;
  if (ok)
    ok = rename(temporary, destination) == 0;
  if (!ok)
    unlink(temporary);
  free(temporary);
  if (ok)
    unlink(source);
  return ok;
}

static bool repl_cache_trace_enabled(const MonDiagnosticPolicy *policy) {
  if (policy && policy->format == MON_DIAGNOSTIC_FORMAT_JSON)
    return false;
  const char *value = getenv("MONAD_CACHE_TRACE");
  return value && value[0] && strcmp(value, "0") != 0;
}

static const char *repl_llvm_config_command(void) {
#if defined(_WIN32)
  /* popen() is serviced by cmd.exe for this native executable.  Keep shell
   * diagnostics out of the language protocol; command failure is handled by
   * the empty-flags/link failure path below. */
  return "llvm-config --ldflags --libs core 2>NUL";
#else
  return "llvm-config --ldflags --libs core 2>/dev/null";
#endif
}

static void repl_format_nm_command(char *command, size_t capacity,
                                   const char *module_path) {
#if defined(_WIN32)
  snprintf(command, capacity, "nm -D --defined-only \"%s\" 2>NUL", module_path);
#else
  snprintf(command, capacity, "nm -D --defined-only \"%s\" 2>/dev/null",
           module_path);
#endif
}

static bool repl_cache_prepare_dir(char *dir, size_t capacity) {
  const char *enabled = getenv("MONAD_CACHE");
  if (enabled && (strcmp(enabled, "0") == 0 || strcmp(enabled, "off") == 0 ||
                  strcmp(enabled, "false") == 0))
    return false;

  const char *cache_override = getenv("MONAD_REPL_CACHE_DIR");
  const char *xdg_cache = getenv("XDG_CACHE_HOME");
  const char *home = getenv("HOME");
  if ((!cache_override || !cache_override[0]) &&
      (!xdg_cache || !xdg_cache[0]) && (!home || !home[0]))
    return false;

  char path[4096];
  if (cache_override && cache_override[0]) {
    snprintf(path, sizeof(path), "%s", cache_override);
    monad_mkdir(path);
  } else if (xdg_cache && xdg_cache[0]) {
    snprintf(path, sizeof(path), "%s", xdg_cache);
    monad_mkdir(path);
  } else {
    snprintf(path, sizeof(path), "%s/.cache", home);
    monad_mkdir(path);
  }
  char cache_root[1024];
  if (snprintf(cache_root, sizeof(cache_root), "%s", path) >=
      (int)sizeof(cache_root))
    return false;
  if (snprintf(path, sizeof(path), "%s/monad", cache_root) >= (int)sizeof(path))
    return false;
  monad_mkdir(path);
  if (snprintf(path, sizeof(path), "%s/monad/repl", cache_root) >=
      (int)sizeof(path))
    return false;
  monad_mkdir(path);
  if (snprintf(dir, capacity, "%s/monad/repl/v3", cache_root) >= (int)capacity)
    return false;
  monad_mkdir(dir);
  return access(dir, W_OK) == 0;
}

static bool repl_jit_cache_path(REPLContext *ctx, LLVMModuleRef mod, char *path,
                                size_t capacity) {
#if defined(__linux__)
  if (ctx)
    ctx->jit_cache_object_fingerprint_valid = false;
  if (!ctx || !mod || !path || !capacity || !getenv("MONAD_REPL_CACHE_DIR") ||
      !getenv("MONAD_REPL_CACHE_DIR")[0] ||
      !ctx->jit_cache_build_fingerprint_valid ||
      !ctx->jit_cache_source_fingerprint_valid)
    return false;

  char cache_dir[1024];
  if (!repl_cache_prepare_dir(cache_dir, sizeof(cache_dir)))
    return false;

  char *ir = LLVMPrintModuleToString(mod);
  if (!ir)
    return false;
  HIRSha256 hash;
  uint8_t digest[32];
  hir_graph_sha256_init(&hash);
  repl_jit_hash_string(&hash, MONAD_REPL_JIT_CACHE_ABI);
  repl_jit_hash_bytes(&hash, ctx->jit_cache_build_fingerprint,
                      sizeof(ctx->jit_cache_build_fingerprint));
  repl_jit_hash_bytes(&hash, ctx->jit_cache_source_fingerprint,
                      sizeof(ctx->jit_cache_source_fingerprint));
  repl_jit_hash_bytes(&hash, ir, strlen(ir));
  LLVMDisposeMessage(ir);

  const char *layout = ctx->jit ? LLVMOrcLLJITGetDataLayoutStr(ctx->jit) : NULL;
  char *triple = LLVMGetDefaultTargetTriple();
  char *cpu = LLVMGetHostCPUName();
  char *features = LLVMGetHostCPUFeatures();
  repl_jit_hash_string(&hash, layout);
  repl_jit_hash_string(&hash, triple);
  repl_jit_hash_string(&hash, cpu);
  repl_jit_hash_string(&hash, features);
  if (triple)
    LLVMDisposeMessage(triple);
  if (cpu)
    LLVMDisposeMessage(cpu);
  if (features)
    LLVMDisposeMessage(features);

  hir_graph_sha256_final(&hash, digest);
  static const char hex[] = "0123456789abcdef";
  char key[65];
  for (size_t i = 0; i < sizeof(digest); ++i) {
    key[i * 2] = hex[digest[i] >> 4];
    key[i * 2 + 1] = hex[digest[i] & 15];
  }
  key[sizeof(key) - 1] = '\0';
  memcpy(ctx->jit_cache_object_fingerprint, digest, sizeof(digest));
  ctx->jit_cache_object_fingerprint_valid = true;
  int written = snprintf(path, capacity, "%s/jit-%s.mimg", cache_dir, key);
  return written > 0 && (size_t)written < capacity;
#else
  (void)ctx;
  (void)mod;
  (void)path;
  (void)capacity;
  return false;
#endif
}

static LLVMMemoryBufferRef repl_jit_cache_load(const char *path,
                                               const uint8_t fingerprint[32]) {
#if defined(__linux__)
  if (!path || !*path || !fingerprint)
    return NULL;
  unsigned char *bytes = NULL;
  size_t size = 0;
  MonadImageError image_error = {0};
  if (!monad_mimg_read_jit_object(path, fingerprint, &bytes, &size,
                                  &image_error)) {
    if (file_exists_r(path)) {
      remove(path);
      if (getenv("MONAD_JIT_CACHE_TRACE"))
        fprintf(stderr, "[monad-jit-cache] repair %s\n", path);
    }
    return NULL;
  }
  LLVMMemoryBufferRef object = LLVMCreateMemoryBufferWithMemoryRangeCopy(
      (const char *)bytes, size, path);
  free(bytes);
  return object;
#else
  (void)path;
  (void)fingerprint;
  return NULL;
#endif
}

static void repl_jit_cache_arm(REPLContext *ctx, const char *path) {
  if (!ctx)
    return;
  if (!path || !*path) {
    ctx->jit_cache_pending_path[0] = '\0';
    ctx->jit_cache_pending_fingerprint_valid = false;
    return;
  }
  snprintf(ctx->jit_cache_pending_path, sizeof(ctx->jit_cache_pending_path),
           "%s", path);
  if (ctx->jit_cache_object_fingerprint_valid) {
    memcpy(ctx->jit_cache_pending_fingerprint,
           ctx->jit_cache_object_fingerprint,
           sizeof(ctx->jit_cache_pending_fingerprint));
    ctx->jit_cache_pending_fingerprint_valid = true;
  } else {
    ctx->jit_cache_pending_fingerprint_valid = false;
  }
}

static LLVMErrorRef repl_jit_cache_capture_object(void *opaque,
                                                  LLVMMemoryBufferRef *object) {
#if defined(__linux__)
  REPLContext *ctx = opaque;
  if (!ctx || !object || !*object || !ctx->jit_cache_pending_path[0] ||
      !ctx->jit_cache_pending_fingerprint_valid)
    return NULL;

  const char *path = ctx->jit_cache_pending_path;
  const char *bytes = LLVMGetBufferStart(*object);
  size_t size = LLVMGetBufferSize(*object);
  MonadImageError image_error = {0};
  bool ok = monad_mimg_write_jit_object(
      path, ctx->jit_cache_pending_fingerprint, bytes, size, &image_error);
  if (ok && getenv("MONAD_JIT_CACHE_TRACE"))
    fprintf(stderr, "[monad-jit-cache] store %s source=%s\n", path,
            g_active_source_name ? g_active_source_name : "<input>");
#else
  (void)opaque;
  (void)object;
#endif
  return NULL;
}

static void repl_jit_cache_note_source(REPLContext *ctx, const char *name,
                                       const char *source) {
  if (!ctx)
    return;
  if (!ctx->jit_cache_source_fingerprint_valid) {
    HIRSha256 initial;
    hir_graph_sha256_init(&initial);
    repl_jit_hash_string(&initial, "monad-repl-source-history-v2");
    hir_graph_sha256_final(&initial, ctx->jit_cache_source_fingerprint);
    ctx->jit_cache_source_fingerprint_valid = true;
  }
  HIRSha256 hash;
  uint8_t next[32];
  hir_graph_sha256_init(&hash);
  repl_jit_hash_string(&hash, "monad-repl-source-step-v2");
  repl_jit_hash_bytes(&hash, ctx->jit_cache_source_fingerprint,
                      sizeof(ctx->jit_cache_source_fingerprint));
  repl_jit_hash_string(&hash, name ? name : "<input>");
  if (source)
    repl_jit_hash_bytes(&hash, source, strlen(source) + 1);
  hir_graph_sha256_final(&hash, next);
  memcpy(ctx->jit_cache_source_fingerprint, next, sizeof(next));
}

static void repl_cache_module_stem(const char *module_name, char *stem,
                                   size_t capacity) {
  size_t used = 0;
  for (const char *p = module_name; *p && used + 1 < capacity; p++) {
    unsigned char ch = (unsigned char)*p;
    stem[used++] = (isalnum(ch) || ch == '_' || ch == '-') ? (char)ch : '_';
  }
  stem[used] = '\0';
}

typedef struct {
  char path[4096];
  bool held;
#if !defined(_WIN32)
  int fd;
#endif
} ReplCacheLease;

static void repl_cache_pause(void) {
#if defined(_WIN32)
  Sleep(10);
#else
  struct timespec delay = {.tv_sec = 0, .tv_nsec = 10 * 1000 * 1000};
  nanosleep(&delay, NULL);
#endif
}

static bool repl_cache_lease_acquire(const char *module_name,
                                     ReplCacheLease *lease) {
  memset(lease, 0, sizeof(*lease));
#if !defined(_WIN32)
  lease->fd = -1;
#endif
  char cache_dir[1024];
  if (!repl_cache_prepare_dir(cache_dir, sizeof(cache_dir)))
    return true; /* A read-only/no-HOME environment simply runs uncached. */

  char lock_dir[1200];
  snprintf(lock_dir, sizeof(lock_dir), "%s/locks", cache_dir);
  monad_mkdir(lock_dir);

  char stem[256];
  repl_cache_module_stem(module_name, stem, sizeof(stem));
#if !defined(_WIN32)
  /* flock is owned by the open file description.  The kernel releases it
   * on normal close, process exit, signal termination, and crashes, so an
   * abandoned REPL can never strand future startups behind a stale lease.
   * Use a new suffix so legacy directory locks are harmless. */
  snprintf(lease->path, sizeof(lease->path), "%s/%s.lease", lock_dir, stem);
  lease->fd = open(lease->path, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
  if (lease->fd < 0)
    return false;

  for (int attempt = 0; attempt < 3000; attempt++) {
    if (flock(lease->fd, LOCK_EX | LOCK_NB) == 0) {
      lease->held = true;
      return true;
    }
    if (errno != EWOULDBLOCK && errno != EAGAIN) {
      close(lease->fd);
      lease->fd = -1;
      return false;
    }
    repl_cache_pause();
  }
  close(lease->fd);
  lease->fd = -1;
  return false;
#else
  snprintf(lease->path, sizeof(lease->path), "%s/%s.lock", lock_dir, stem);

  for (int attempt = 0; attempt < 3000; attempt++) {
    if (monad_mkdir(lease->path) == 0) {
      lease->held = true;
      return true;
    }
    if (errno != EEXIST)
      return false;

    struct stat info;
    if (stat(lease->path, &info) == 0 && time(NULL) - info.st_mtime > 120) {
#if defined(_WIN32)
      _rmdir(lease->path);
#else
      rmdir(lease->path);
#endif
      continue;
    }
    repl_cache_pause();
  }
  return false;
#endif
}

static void repl_cache_lease_release(ReplCacheLease *lease) {
  if (!lease->held)
    return;
#if defined(_WIN32)
  _rmdir(lease->path);
#else
  flock(lease->fd, LOCK_UN);
  close(lease->fd);
  lease->fd = -1;
#endif
  lease->held = false;
}

static bool module_already_loaded(REPLContext *ctx, const char *mod_name) {
  Env *env = ctx->cg.env;
  for (size_t bi = 0; bi < env->size; bi++)
    for (EnvEntry *e = env->buckets[bi]; e; e = e->next)
      if (e->module_name && strcmp(e->module_name, mod_name) == 0)
        return true;
  return false;
}

/* -------------------------------------------------------------------------
 * harvest_source_for_module
 *
 * Walk every top-level form in src_buf (the content of the module source
 * file at src_path).  For each (define name ...) found — whether at the
 * top level or nested one level inside a (module Name ...) wrapper — patch
 * the matching env entry with source_text and docstring.
 *
 * The cursor is advanced with a string-aware depth-walker so that string
 * values containing parentheses don't confuse the parser.
 * ------------------------------------------------------------------------- */
static void harvest_patch_entry(Env *env, const char *mod_name,
                                const char *fn_name, const char *form_src,
                                size_t form_len, AST *form,
                                const char *source_name) {
  char qn[512];
  snprintf(qn, sizeof(qn), "%s.%s", mod_name, fn_name);

  /* Patch both the qualified entry and the bare-name entry — they are
   * separate EnvEntry structs inserted by declare_externals, and (code)
   * may look up either one depending on how the user wrote the name.   */
  EnvEntry *entries[2] = {
      env_lookup(env, qn),
      env_lookup(env, fn_name),
  };

  for (int i = 0; i < 2; i++) {
    EnvEntry *ent = entries[i];
    if (!ent)
      continue;
    if (!ent->module_name || strcmp(ent->module_name, mod_name) != 0)
      continue;

    env_entry_set_source_location(
        ent, source_name, form && form->line > 0 ? (uint32_t)form->line : 0,
        form && form->column > 0 ? (uint32_t)form->column : 0);

    if (!ent->source_text && form_len > 0)
      ent->source_text = strndup(form_src, form_len);

    if (!ent->docstring && form->list.count >= 3) {
      AST *lam = form->list.items[2];
      if (lam->type == AST_LAMBDA && lam->lambda.docstring &&
          lam->lambda.docstring[0])
        ent->docstring = strdup(lam->lambda.docstring);
    }
  }
}

/* Advance *pp past one complete top-level form, respecting strings.
 * Returns a pointer to the start of the form (after leading whitespace),
 * or NULL if no form is found. Sets *len to the byte length of the form. */
static const char *advance_form(const char **pp, size_t *len) {
  const char *p = *pp;

  /* Skip whitespace and line comments */
  while (*p) {
    while (*p && isspace((unsigned char)*p))
      p++;
    if (*p == ';') {
      while (*p && *p != '\n')
        p++;
      continue;
    }
    break;
  }
  if (!*p) {
    *pp = p;
    return NULL;
  }

  const char *start = p;

  if (*p == '"') {
    p++;
    while (*p) {
      if (*p == '\\' && p[1]) {
        p += 2;
      } else if (*p == '"') {
        p++;
        break;
      } else {
        p++;
      }
    }
  } else if (*p == '(') {
    int depth = 0;
    bool in_str = false;
    while (*p) {
      if (in_str) {
        if (*p == '\\') {
          p++;
          if (*p)
            p++;
          continue;
        }
        if (*p == '"') {
          in_str = false;
          p++;
          continue;
        }
        p++;
      } else {
        if (*p == '"') {
          in_str = true;
          p++;
          continue;
        }
        if (*p == '(') {
          depth++;
          p++;
          continue;
        }
        if (*p == ')') {
          depth--;
          p++;
          if (depth == 0)
            break;
          continue;
        }
        p++;
      }
    }
  } else {
    /* Atom */
    while (*p && !isspace((unsigned char)*p))
      p++;
  }

  *len = (size_t)(p - start);
  *pp = p;
  return start;
}

/* Walk one parsed AST node: if it's a (define ...), patch the entry.
 * If it's a (module Name ...) or (begin ...), recurse into children. */
static void harvest_one_form(Env *env, const char *mod_name, AST *form,
                             const char *volatile form_src, size_t form_len,
                             const char *source_name) {
  if (!form || form->type != AST_LIST || form->list.count < 1)
    return;
  AST *head = form->list.items[0];
  if (!head || head->type != AST_SYMBOL)
    return;

  if (strcmp(head->symbol, "define") == 0 && form->list.count >= 2) {
    AST *name_node = form->list.items[1];
    const char *fn_name = NULL;
    if (name_node->type == AST_SYMBOL)
      fn_name = name_node->symbol;
    else if (name_node->type == AST_LIST && name_node->list.count > 0 &&
             name_node->list.items[0]->type == AST_SYMBOL)
      fn_name = name_node->list.items[0]->symbol;
    if (fn_name)
      harvest_patch_entry(env, mod_name, fn_name, form_src, form_len, form,
                          source_name);
    return;
  }

  /* (module Name body...) or (begin body...) — recurse into children */
  if ((strcmp(head->symbol, "module") == 0 ||
       strcmp(head->symbol, "begin") == 0) &&
      form->list.count >= 2 && form_src) {
    /* We don't have per-child source offsets here, so we re-parse the
     * form_src to find each child's source range.  form_src is the
     * text of the outer (module ...) form.  We skip past "(module Name"
     * and then walk child forms with advance_form. */
    const char *p = form_src;
    /* Skip the opening ( and the keyword */
    if (*p == '(')
      p++;
    while (*p && !isspace((unsigned char)*p))
      p++; /* skip "module"/"begin" */
    /* For (module Name ...), skip the Name token too */
    if (strcmp(head->symbol, "module") == 0) {
      while (*p && isspace((unsigned char)*p))
        p++;
      while (*p && !isspace((unsigned char)*p) && *p != ')')
        p++;
    }
    /* Now p is at the start of the child forms */
    while (*p) {
      size_t child_len = 0;
      const char *child_src = advance_form(&p, &child_len);
      if (!child_src)
        break;
      if (*child_src != '(')
        continue; /* skip atoms */
      /* We need a parsed AST for the child to check for define/lambda */
      char *child_copy = strndup(child_src, child_len);
      if (!child_copy)
        continue;
      parser_set_context("<module>", child_copy);
      AST *child_ast = NULL;
      REPL_PARSE(child_ast, child_copy);
      if (child_ast) {
        int line = form->line > 0 ? form->line : 1;
        for (const char *scan = form_src; scan < child_src; scan++)
          if (*scan == '\n')
            line++;
        child_ast->line += line - 1;
        harvest_one_form(env, mod_name, child_ast, child_src, child_len,
                         source_name);
        ast_free(child_ast);
      }
      free(child_copy);
    }
  }
}

static void harvest_source_for_module(Env *env, const char *mod_name,
                                      const char *src_path,
                                      const char *src_buf) {
  /* Module sources are Wisp, not a sequence of parenthesized reader forms.
   * Reusing the raw-form walker here made commentary and layout syntax emit
   * spurious diagnostics after an otherwise successful import. */
  ASTList forms = {0};
  REPL_PARSE_ALL(forms, src_buf, src_path);
  for (size_t i = 0; i < forms.count; i++) {
    harvest_one_form(env, mod_name, forms.exprs[i], NULL, 0, src_path);
    ast_free(forms.exprs[i]);
  }
  free(forms.exprs);
}

static bool handle_import(REPLContext *ctx, AST *ast, bool announce) {
  if (ast->list.count < 2 || ast->list.items[1]->type != AST_SYMBOL) {
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  MON_DIAG_INVALID_IMPORT_DECLARATION, g_active_source_name,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->column > 0 ? (uint32_t)ast->column : 0,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->end_column > 0 ? (uint32_t)ast->end_column : 0,
                  "import requires a module name symbol");
    return false;
  }
  ModuleParseDiagnostic parse_diagnostic;
  ImportDecl *imp = parse_import_decl(ast, &parse_diagnostic);
  if (!imp) {
    const AST *location =
        parse_diagnostic.location ? parse_diagnostic.location : ast;
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  parse_diagnostic.id ? parse_diagnostic.id
                                      : MON_DIAG_INVALID_IMPORT_DECLARATION,
                  g_active_source_name,
                  location->line > 0 ? (uint32_t)location->line : 0,
                  location->column > 0 ? (uint32_t)location->column : 0,
                  location->line > 0 ? (uint32_t)location->line : 0,
                  location->end_column > 0 ? (uint32_t)location->end_column : 0,
                  parse_diagnostic.message ? parse_diagnostic.message
                                           : "invalid import declaration");
    return false;
  }

  const char *mod_name = imp->module_name;

  if (repl_core_loading_disabled()) {
    char message[512];
    snprintf(message, sizeof(message),
             "Monad import '%s' skipped because core loading is disabled",
             mod_name);
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  MON_DIAG_MISSING_IMPORT_MODULE, g_active_source_name,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->column > 0 ? (uint32_t)ast->column : 0,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->end_column > 0 ? (uint32_t)ast->end_column : 0, message);
    return false;
  }

  if (module_already_loaded(ctx, mod_name)) {
    module_context_add_import(ctx->cg.module_ctx, imp);
    if (announce)
      printf("Module '%s' already loaded.\n", mod_name);
    return true;
  }

  ReplCacheLease cache_lease;
  if (!repl_cache_lease_acquire(mod_name, &cache_lease)) {
    char message[512];
    snprintf(message, sizeof(message),
             "timed out acquiring the module cache lease for '%s'", mod_name);
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  MON_DIAG_REPL_CACHE_LEASE_TIMEOUT, g_active_source_name,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->column > 0 ? (uint32_t)ast->column : 0,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->end_column > 0 ? (uint32_t)ast->end_column : 0, message);
    return false;
  }

  /* ------------------------------------------------------------------ */
  /* Step 1: Compile the module (populates env with typed exports)       */
  /* ------------------------------------------------------------------ */
  if (!repl_compile_module(&ctx->cg, imp)) {
    repl_cache_lease_release(&cache_lease);
    return false;
  }

  /* ------------------------------------------------------------------ */
  /* Step 2: Build .so from the exact native module artifacts registered.  */
  /*                                                                     */
  /* repl_get_compiled_obj_paths() returns every .o/.mo that compile_one() */
  /* produced, in order, with deduplication already handled by the       */
  /* registry.  No find glob, no path exclusions, no duplicates.         */
  /* ------------------------------------------------------------------ */
  char so_path[1400];
#if defined(_WIN32)
  char temp_dir[384];
  DWORD temp_len = GetTempPathA((DWORD)sizeof(temp_dir), temp_dir);
  if (temp_len == 0 || temp_len >= sizeof(temp_dir)) {
    strcpy(temp_dir, ".\\");
  }
  for (char *p = temp_dir; *p; p++)
    if (*p == '\\')
      *p = '/';
  snprintf(so_path, sizeof(so_path), "%s__mrepl_%ld_%s.dll", temp_dir,
           (long)getpid(), mod_name);
#else
  snprintf(so_path, sizeof(so_path), "/tmp/__mrepl_%ld_%s.so", (long)getpid(),
           mod_name);
#endif
  if (file_exists_r(so_path))
    remove(so_path);

  {
    const char **all_objs = repl_get_compiled_obj_paths();
    char *runtime_archive = repl_runtime_archive_path();
    char llvm_flags[2048] = "";
    FILE *llvm_pipe = popen(repl_llvm_config_command(), "r");
    if (llvm_pipe) {
      size_t used = fread(llvm_flags, 1, sizeof(llvm_flags) - 1, llvm_pipe);
      pclose(llvm_pipe);
      llvm_flags[used] = '\0';
      for (size_t i = 0; i < used; i++)
        if (llvm_flags[i] == '\r' || llvm_flags[i] == '\n')
          llvm_flags[i] = ' ';
    }

    uint64_t cache_hash = UINT64_C(1469598103934665603);
    cache_hash = repl_cache_hash_string(cache_hash, MONAD_REPL_CACHE_ABI);
    cache_hash = repl_cache_hash_string(cache_hash, mod_name);
    cache_hash = repl_cache_hash_string(cache_hash, llvm_flags);

    bool hash_ok = true;
    for (int i = 0; all_objs[i]; i++) {
      cache_hash = repl_cache_hash_string(cache_hash, all_objs[i]);
      if (!repl_cache_hash_file(&cache_hash, all_objs[i]))
        hash_ok = false;
    }
    if (!repl_cache_hash_file(&cache_hash, runtime_archive))
      hash_ok = false;

    char compiler_path[1024];
    repl_cache_compiler_path(compiler_path, sizeof(compiler_path));
    if (!compiler_path[0] || !repl_cache_hash_file(&cache_hash, compiler_path))
      hash_ok = false;

    char cache_dir[1024];
    char cache_path[1400] = "";
    char module_stem[256];
    repl_cache_module_stem(mod_name, module_stem, sizeof(module_stem));
    bool cache_available =
        hash_ok && repl_cache_prepare_dir(cache_dir, sizeof(cache_dir));
    if (cache_available) {
#if defined(_WIN32)
      snprintf(cache_path, sizeof(cache_path), "%s/%s-%016llx.dll",
#else
      snprintf(cache_path, sizeof(cache_path), "%s/%s-%016llx.so",
#endif
               cache_dir, module_stem, (unsigned long long)cache_hash);
    }

    bool cache_hit = cache_available && file_exists_r(cache_path);
    if (cache_hit && !repl_cache_artifact_sane(cache_path)) {
      if (repl_cache_trace_enabled(&ctx->cg.diagnostic_policy))
        fprintf(stderr, "[monad-cache] repair %s\n", mod_name);
      remove(cache_path);
      cache_hit = false;
    }

    if (cache_hit) {
      if (repl_cache_trace_enabled(&ctx->cg.diagnostic_policy))
        fprintf(stderr, "[monad-cache] hit %s %016llx\n", mod_name,
                (unsigned long long)cache_hash);
      snprintf(so_path, sizeof(so_path), "%s", cache_path);
    }

    char cmd[16384];
    int w = 0;
    if (!cache_hit) {
      w = snprintf(cmd, sizeof(cmd), "gcc -shared -fPIC -o \"%s\"", so_path);
      for (int i = 0; all_objs[i]; i++)
        w += snprintf(cmd + w, sizeof(cmd) - w, " \"%s\"", all_objs[i]);
      w += snprintf(cmd + w, sizeof(cmd) - w,
                    " -Wl,--unresolved-symbols=ignore-all"
                    " \"%s\" %s -lm -lgmp 2>&1",
                    runtime_archive, llvm_flags);
    }
    free(runtime_archive);
    free(all_objs);

    if (!cache_hit && system(cmd) != 0) {
      repl_cache_lease_release(&cache_lease);
      char message[512];
      snprintf(message, sizeof(message),
               "failed to link the REPL shared library for module '%s'",
               mod_name);
      mon_diag_emit(
          stderr, &ctx->cg.diagnostic_policy, MON_DIAG_REPL_MODULE_LINK_FAILED,
          g_active_source_name, ast->line > 0 ? (uint32_t)ast->line : 0,
          ast->column > 0 ? (uint32_t)ast->column : 0,
          ast->line > 0 ? (uint32_t)ast->line : 0,
          ast->end_column > 0 ? (uint32_t)ast->end_column : 0, message);
      return false;
    }

    if (!cache_hit && cache_available) {
      if (!repl_cache_publish(so_path, cache_path)) {
        if (repl_cache_artifact_sane(cache_path)) {
          remove(so_path);
          snprintf(so_path, sizeof(so_path), "%s", cache_path);
        }
      } else {
        snprintf(so_path, sizeof(so_path), "%s", cache_path);
      }
      if (repl_cache_trace_enabled(&ctx->cg.diagnostic_policy))
        fprintf(stderr, "[monad-cache] store %s %016llx\n", mod_name,
                (unsigned long long)cache_hash);
    }
  }
  repl_cache_lease_release(&cache_lease);

  /* ------------------------------------------------------------------ */
  /* Step 3: dlopen — make symbols live in the host process              */
  /* ------------------------------------------------------------------ */
  {
    void *self = dlopen(NULL, RTLD_NOW | RTLD_GLOBAL);
    (void)self;
  }
  void *handle = dlopen(so_path, RTLD_NOW | RTLD_GLOBAL);
  if (!handle) {
    char message[1024];
    const char *loader_error = dlerror();
    snprintf(message, sizeof(message),
             "cannot load REPL module '%.300s': %.600s", so_path,
             loader_error ? loader_error : "dynamic loader failed");
    mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                  MON_DIAG_REPL_MODULE_LOAD_FAILED, g_active_source_name,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->column > 0 ? (uint32_t)ast->column : 0,
                  ast->line > 0 ? (uint32_t)ast->line : 0,
                  ast->end_column > 0 ? (uint32_t)ast->end_column : 0, message);
    return false;
  }

  /* Run module init so top-level stores execute */
  char init_name[256];
  snprintf(init_name, sizeof(init_name), "__init_%s", mod_name);
  for (char *p = init_name + 8; *p; p++)
    if (*p == '.')
      *p = '_';
  void (*init_fn)(void) = (void (*)(void))dlsym(handle, init_name);
  if (init_fn)
    init_fn();

  /* Register alias symbols from env — these have Unicode names that
   * nm won't find but their addresses are in the dlopen'd .so       */
  {
    Env *env = ctx->cg.env;
    for (size_t bi = 0; bi < env->size; bi++) {
      for (EnvEntry *e = env->buckets[bi]; e; e = e->next) {
        if (!e->module_name || strcmp(e->module_name, mod_name) != 0)
          continue;
        /* Try to find the symbol by its mangled llvm_name */
        const char *lname =
            (e->llvm_name && e->llvm_name[0]) ? e->llvm_name : e->name;
        void *addr = dlsym(handle, lname);
        if (!addr) {
          /* Try mangled version of the name */
          char *mangled = mangle_unicode_name(lname);
          if (mangled) {
            addr = dlsym(handle, mangled);
            if (addr)
              register_imported_sym(mangled, addr);
            free(mangled);
          }
        }
        if (addr) {
          register_imported_sym(lname, addr);
          /* Also register under the original name */
          if (strcmp(lname, e->name) != 0)
            register_imported_sym(e->name, addr);
        }
      }
    }
  }

  /* ------------------------------------------------------------------ */
  /* Step 4: Register symbol addresses from the .so                      */
  /* ------------------------------------------------------------------ */
  char prefix[256];
  size_t ml = strlen(mod_name);
  for (size_t i = 0; i < ml; i++)
    prefix[i] = (mod_name[i] == '.') ? '_' : mod_name[i];
  prefix[ml] = prefix[ml + 1] = '_';
  prefix[ml + 2] = '\0';
  size_t prefix_len = ml + 2;

  char nm_cmd[1600];
  repl_format_nm_command(nm_cmd, sizeof(nm_cmd), so_path);
  FILE *nm = popen(nm_cmd, "r");
  int count = 0;
  if (nm) {
    char line[512];
    while (fgets(line, sizeof(line), nm)) {
      char addr_s[32], tc[4], sym[256];
      if (sscanf(line, "%31s %3s %255s", addr_s, tc, sym) != 3)
        continue;
      if (tc[0] != 'T' && tc[0] != 'D' && tc[0] != 'B')
        continue;
      if (strncmp(sym, prefix, prefix_len) != 0)
        continue;
      void *addr = dlsym(handle, sym);
      if (!addr)
        continue;
      register_imported_sym(sym, addr);
      /* Also register under any further-mangled name that
       * mangle_unicode_name would produce for this symbol */
      char *remangled = mangle_unicode_name(sym);
      if (remangled) {
        register_imported_sym(remangled, addr);
        free(remangled);
      }
      count++;
    }
    pclose(nm);
  }

  /* ------------------------------------------------------------------ */
  /* Step 5: Harvest source_text + docstrings from the module source.   */
  /*                                                                    */
  /* We re-open the source file and walk every top-level form.  For     */
  /* each (define name ...) we find, we look up the env entry and patch */
  /* source_text (the pretty-printed source) and docstring (if the body */
  /* is a lambda with a docstring).  This makes (code fn) and (doc fn)  */
  /* work for imported symbols.                                         */
  /*                                                                    */
  /* The cursor is advanced with a paren-aware walker that respects     */
  /* string literals, so forms whose values contain ( or ) are handled  */
  /* correctly.                                                         */
  /* ------------------------------------------------------------------ */
  {
    char *src_path = module_name_to_path(mod_name);
    FILE *sf = src_path ? fopen(src_path, "r") : NULL;
    if (sf) {
      fseek(sf, 0, SEEK_END);
      long fsz = ftell(sf);
      rewind(sf);
      char *src_buf = malloc(fsz + 1);
      if (src_buf && fsz > 0) {
        fread(src_buf, 1, fsz, sf);
        src_buf[fsz] = '\0';
        fclose(sf);
        harvest_source_for_module(ctx->cg.env, mod_name, src_path, src_buf);
        free(src_buf);
      } else {
        if (src_buf)
          free(src_buf);
        fclose(sf);
      }
    }
    free(src_path);
  }

  if (announce)
    printf("Imported %d symbol(s) from '%s'.\n", count, mod_name);
  module_context_add_import(ctx->cg.module_ctx, imp);
  return true;
}

static char *repl_source_module_name(const char *source) {
  /* Routing must not parse the source before compile_one(): doing so with
   * the live REPL arity table recreated a second, stateful frontend pass.
   * A module declaration is a column-zero header, so extract only its name
   * lexically and leave all validation and semantics to the compiler. */
  for (const char *line = source; line && *line;) {
    const char *end = strchr(line, '\n');
    if (!end)
      end = line + strlen(line);
    if ((size_t)(end - line) >= 7 && strncmp(line, "module", 6) == 0 &&
        (line[6] == ' ' || line[6] == '\t')) {
      const char *start = line + 7;
      while (start < end && (*start == ' ' || *start == '\t'))
        start++;
      const char *finish = start;
      while (finish < end && (isalnum((unsigned char)*finish) ||
                              *finish == '.' || *finish == '_'))
        finish++;
      char *name = strndup(start, (size_t)(finish - start));
      if (name && module_name_is_valid(name))
        return name;
      free(name);
      return NULL;
    }
    line = *end ? end + 1 : end;
  }
  return NULL;
}

#if !defined(_WIN32)
static bool repl_make_parent_directories(char *path) {
  for (char *p = path + 1; *p; ++p) {
    if (*p != '/')
      continue;
    *p = '\0';
    if (mkdir(path, 0700) != 0 && errno != EEXIST) {
      *p = '/';
      return false;
    }
    *p = '/';
  }
  return true;
}

static void repl_remove_tree(const char *path) {
  DIR *directory = opendir(path);
  if (!directory) {
    unlink(path);
    return;
  }
  struct dirent *entry;
  while ((entry = readdir(directory)) != NULL) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
      continue;
    size_t size = strlen(path) + strlen(entry->d_name) + 2;
    char *child = malloc(size);
    if (!child)
      continue;
    snprintf(child, size, "%s/%s", path, entry->d_name);
    struct stat status;
    if (lstat(child, &status) == 0 && S_ISDIR(status.st_mode))
      repl_remove_tree(child);
    else
      unlink(child);
    free(child);
  }
  closedir(directory);
  rmdir(path);
}

static bool repl_remember_source_directory(const char *path) {
  char **grown = realloc(g_repl_source_directories,
                         sizeof(*grown) * (g_repl_source_directory_count + 1));
  if (!grown)
    return false;
  g_repl_source_directories = grown;
  grown[g_repl_source_directory_count] = strdup(path);
  if (!grown[g_repl_source_directory_count])
    return false;
  ++g_repl_source_directory_count;
  return true;
}
#endif

static bool repl_eval_source_unit(REPLContext *ctx, const char *source) {
  char *module_name = repl_source_module_name(source);
  if (!module_name) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_INVALID_MODULE_DECLARATION, NULL, 0, 0, 0, 0,
                        "REPL source-unit input requires a module declaration");
    return false;
  }
#if defined(_WIN32)
  (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                      MON_DIAG_UNSUPPORTED_COMMAND_PLATFORM, NULL, 0, 0, 0, 0,
                      "REPL source-unit paste is not available on Windows");
  free(module_name);
  return false;
#else
  char directory[] = "/tmp/monad-repl-source-XXXXXX";
  if (!mkdtemp(directory)) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_REPL_SOURCE_UNIT_CREATE_FAILED, NULL, 0, 0, 0,
                        0, strerror(errno));
    free(module_name);
    return false;
  }
  size_t relative_size = strlen(module_name) + 5;
  char *relative = malloc(relative_size);
  char *path = malloc(strlen(directory) + relative_size + 2);
  if (!relative || !path) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0, 0, 0,
                        "could not allocate temporary source-unit paths");
    free(relative);
    free(path);
    free(module_name);
    repl_remove_tree(directory);
    return false;
  }
  for (size_t i = 0; i < strlen(module_name); ++i)
    relative[i] = module_name[i] == '.' ? '/' : module_name[i];
  strcpy(relative + strlen(module_name), ".mon");
  snprintf(path, strlen(directory) + relative_size + 2, "%s/%s", directory,
           relative);
  bool ok = repl_make_parent_directories(path);
  FILE *file = ok ? fopen(path, "wb") : NULL;
  if (!file)
    ok = false;
  if (ok) {
    size_t length = strlen(source);
    ok = fwrite(source, 1, length, file) == length && fclose(file) == 0;
    file = NULL;
  }
  if (file)
    fclose(file);
  if (!ok) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_REPL_SOURCE_UNIT_CREATE_FAILED, path, 0, 0, 0,
                        0, "could not write temporary source-unit file");
  }

  const char *old_path = getenv("MONAD_MODULE_PATH");
  char *saved_path = old_path ? strdup(old_path) : NULL;
  size_t search_size =
      strlen(directory) + (old_path ? strlen(old_path) : 0) + 2;
  char *search = malloc(search_size);
  if (!search) {
    ok = false;
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0, 0, 0,
                        "could not allocate temporary module search path");
  }
  if (ok) {
    snprintf(search, search_size, old_path && *old_path ? "%s:%s" : "%s",
             directory, old_path);
    setenv("MONAD_MODULE_PATH", search, 1);
    size_t import_size = strlen(module_name) + 9;
    char *import_source = malloc(import_size);
    if (!import_source) {
      ok = false;
      (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                          MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0, 0, 0,
                          "could not allocate source-unit import");
    } else {
      snprintf(import_source, import_size, "import %s", module_name);
      ASTList imports = wisp_parse_all(import_source, "<repl-source-unit>");
      ok = imports.count == 1 && handle_import(ctx, imports.exprs[0], false);
      for (size_t i = 0; i < imports.count; ++i)
        ast_free(imports.exprs[i]);
      free(imports.exprs);
      free(import_source);
    }
  }
  if (saved_path)
    setenv("MONAD_MODULE_PATH", saved_path, 1);
  else
    unsetenv("MONAD_MODULE_PATH");
  free(saved_path);
  free(search);
  free(relative);
  free(path);
  free(module_name);
  if (ok)
    ok = repl_remember_source_directory(directory);
  if (!ok)
    repl_remove_tree(directory);
  return ok;
#endif
}

/// API

static double repl_boot_monotonic_seconds(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
}

static bool repl_disable_core;

bool repl_core_loading_disabled(void) { return repl_disable_core; }

static void repl_init_internal(REPLContext *ctx, bool install_sigint_handler,
                               const MonDiagnosticPolicy *diagnostic_policy,
                               bool disable_core) {
  if (!ctx)
    return;
  repl_disable_core = disable_core;
  bool profile_boot = getenv("MONAD_PROFILE_REPL_BOOT") != NULL &&
                      (!diagnostic_policy ||
                       diagnostic_policy->format != MON_DIAGNOSTIC_FORMAT_JSON);
  double boot_start = profile_boot ? repl_boot_monotonic_seconds() : 0.0;
  memset(ctx, 0, sizeof(*ctx));
  if (diagnostic_policy)
    ctx->cg.diagnostic_policy = *diagnostic_policy;
  else
    mon_diag_policy_init(&ctx->cg.diagnostic_policy);
  g_repl_json_diagnostics =
      ctx->cg.diagnostic_policy.format == MON_DIAGNOSTIC_FORMAT_JSON;
  ctx->types_state = types_persistent_state_create();
  if (!ctx->types_state || !types_persistent_state_enter(ctx->types_state)) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_INTERNAL_REPL_BACKEND_FAILURE, NULL, 0, 0, 0,
                        0, "failed to create persistent type environment");
    _Exit(1);
  }
  LLVMInitializeNativeTarget();
  LLVMInitializeNativeAsmPrinter();
  LLVMInitializeNativeAsmParser();

  rt_sym_table_init();

  /* Install signal handlers so JIT crashes don't kill the process.
   * No SA_RESETHAND — we want the handler to persist across crashes. */
#if defined(_WIN32)
  signal(SIGSEGV, repl_signal_handler);
  if (install_sigint_handler)
    signal(SIGINT, repl_sigint_handler);
#else
  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = repl_signal_handler;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0; /* persistent, no SA_RESETHAND */
  sigaction(SIGSEGV, &sa, NULL);
  sigaction(SIGBUS, &sa, NULL);

  if (install_sigint_handler) {
    struct sigaction sa_int;
    memset(&sa_int, 0, sizeof(sa_int));
    sa_int.sa_handler = repl_sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;
    sigaction(SIGINT, &sa_int, NULL);
  }
#endif

  ctx->jit = NULL;
  ctx->jd = NULL;
  ctx->cg.context = LLVMContextCreate();
#if LLVM_VERSION_MAJOR >= 19
  ctx->tsc = LLVMOrcCreateNewThreadSafeContextFromLLVMContext(ctx->cg.context);
#else
  ctx->tsc = LLVMOrcCreateNewThreadSafeContext();
#endif
  ctx->cg.module = NULL;
  ctx->cg.builder = NULL;
  ctx->cg.env = env_create();
  env_set_diagnostic_format(ctx->cg.env, ctx->cg.diagnostic_policy.format);
  ctx->cg.env->dep_ctx = dep_ctx_create("<repl>");
  dep_register_builtins(ctx->cg.env->dep_ctx);
  env_init_infer(ctx->cg.env);
  ctx->cg.module_ctx = module_context_create();
  ctx->cg.init_fn = NULL;
  ctx->cg.top_level_fn = NULL;
  ctx->cg.test_mode = false;
  ctx->cg.fmt_str = ctx->cg.fmt_char = ctx->cg.fmt_int = ctx->cg.fmt_float =
      ctx->cg.fmt_hex = ctx->cg.fmt_bin = ctx->cg.fmt_oct = NULL;
  ctx->cg.error_jmp_set = false;
  ctx->cg.repl_host_globals = true;
  memset(ctx->cg.error_msg, 0, sizeof(ctx->cg.error_msg));
  ctx->cg.current_function_name = NULL;
  ctx->cg.tc_registry = tc_registry_create();

  LLVMErrorRef jit_err = LLVMOrcCreateLLJIT(&ctx->jit, NULL);
  if (jit_err) {
    repl_report_llvm_error(ctx, "REPL: ORC LLJIT creation failed", jit_err);
    _Exit(1);
  }
  const char *jit_cache_root = getenv("MONAD_REPL_CACHE_DIR");
  if (jit_cache_root && jit_cache_root[0]) {
    ctx->jit_cache_build_fingerprint_valid = repl_jit_cache_build_fingerprint(
        ctx->jit, ctx->jit_cache_build_fingerprint);
    if (ctx->jit_cache_build_fingerprint_valid)
      LLVMOrcObjectTransformLayerSetTransform(
          LLVMOrcLLJITGetObjTransformLayer(ctx->jit),
          repl_jit_cache_capture_object, ctx);
  }
  LLVMOrcExecutionSessionSetErrorReporter(
      LLVMOrcLLJITGetExecutionSession(ctx->jit), repl_capture_backend_error,
      ctx);
  ctx->jd = LLVMOrcLLJITGetMainJITDylib(ctx->jit);

  LLVMOrcDefinitionGeneratorRef process_gen = NULL;
  LLVMErrorRef gen_err = LLVMOrcCreateDynamicLibrarySearchGeneratorForProcess(
      &process_gen, LLVMOrcLLJITGetGlobalPrefix(ctx->jit), NULL, NULL);
  if (gen_err) {
    repl_report_llvm_error(ctx, "REPL: ORC process symbol generator failed",
                           gen_err);
    _Exit(1);
  }
  LLVMOrcJITDylibAddGenerator(ctx->jd, process_gen);

  if (!repl_orc_define_host_symbols(ctx)) {
    _Exit(1);
  }

  ctx->cg.ffi = ffi_context_create();
  if (!ctx->cg.ffi) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0, 0, 0,
                        "out of memory creating the REPL FFI context");
    _Exit(1);
  }
  ctx->cg.ffi->diagnostic_policy = ctx->cg.diagnostic_policy;
  ctx->cg.ffi->diagnostic_failed = ctx->cg.diagnostic_failed;
  register_builtins(&ctx->cg);
  arena_init(&g_eval_arena, 4 * 1024 * 1024);
  ctx->expr_count = 0;

  /* Populate feature detection and build *features* runtime variable */
  {
    AST *_feat = detect_features();
    ast_free(_feat);
  }

  /* First real module */
  fresh_module(ctx, "__repl_0");
  open_wrapper(ctx);

  {
    AST *feat_ast = detect_features();
    LLVMValueRef feat_list;
    LLVMValueRef empty_fn = get_rt_list_empty(&ctx->cg);
    feat_list =
        LLVMBuildCall2(ctx->cg.builder, LLVMGlobalGetValueType(empty_fn),
                       empty_fn, NULL, 0, "feats");
    for (int i = (int)feat_ast->list.count - 1; i >= 0; i--) {
      AST *fk = feat_ast->list.items[i];
      if (fk->type != AST_KEYWORD)
        continue;
      LLVMValueRef kwf = get_rt_value_keyword(&ctx->cg);
      LLVMValueRef kws =
          LLVMBuildGlobalStringPtr(ctx->cg.builder, fk->keyword, "fk");
      LLVMValueRef ka[] = {kws};
      LLVMValueRef kv = LLVMBuildCall2(
          ctx->cg.builder, LLVMGlobalGetValueType(kwf), kwf, ka, 1, "kv");
      LLVMValueRef cons_fn = get_rt_list_cons(&ctx->cg);
      LLVMTypeRef ptr =
          LLVMPointerType(LLVMInt8TypeInContext(ctx->cg.context), 0);
      LLVMTypeRef cons_ft =
          LLVMFunctionType(ptr, (LLVMTypeRef[]){ptr, ptr}, 2, 0);
      LLVMValueRef ca[] = {kv, feat_list};
      feat_list =
          LLVMBuildCall2(ctx->cg.builder, cons_ft, cons_fn, ca, 2, "feat_list");
    }
    ast_free(feat_ast);
    Type *kw_t = type_keyword();
    Type *ft = type_list(&kw_t, 1);
    LLVMTypeRef flt = type_to_llvm(&ctx->cg, ft);
    LLVMValueRef fgv = LLVMAddGlobal(ctx->cg.module, flt, "__features__");
    LLVMSetLinkage(fgv, LLVMExternalLinkage);
    LLVMBuildStore(ctx->cg.builder, feat_list, fgv);
    EnvEntry *feat_entry = NULL;
    env_insert(ctx->cg.env, "*features*", ft, fgv);
    feat_entry = env_lookup(ctx->cg.env, "*features*");
    if (feat_entry) {
      feat_entry->llvm_name = strdup("__features__");
      if (!repl_ensure_host_global(ctx, feat_entry)) {
        _Exit(1);
      }
      repl_define_value_getter(ctx, feat_entry);
    }
    close_and_run(ctx);
  }

  snprintf(g_wrapper_name, sizeof(g_wrapper_name), WRAPPER_FMT,
           g_wrapper_seq++);
  fresh_module(ctx, "__repl_1");
  ctx->expr_count = 1;
  if (profile_boot) {
    double now = repl_boot_monotonic_seconds();
    fprintf(stderr, "[monad-repl-boot] base-init=%.3fms\n",
            (now - boot_start) * 1000.0);
    boot_start = now;
  }

  /* Embedded editor hosts can disable core loading while the Monad core is
   * unavailable. The host still gets a live evaluator and native bindings,
   * but no implicit prelude import is allowed to take startup down. */
  if (!repl_core_loading_disabled()) {
    /* Import the core-owned prelude definitions used directly at the prompt,
     * without user-facing import chatter. Their exported environment entries
     * provide Wisp arities, so applications such as `id 3` and `take xs 3`
     * parse as one form without compiler-owned knowledge of those functions. */
    const char *implicit_prelude_modules[] = {"Function", "Sequence", "Data.Eq",
                                              "Data.Set", "Data.Nat", NULL};
    for (size_t i = 0; implicit_prelude_modules[i]; i++) {
      double import_start = profile_boot ? repl_boot_monotonic_seconds() : 0.0;
      AST *imp = ast_new_list();
      ast_list_append(imp, ast_new_symbol("import"));
      ast_list_append(imp, ast_new_symbol(implicit_prelude_modules[i]));
      bool imported = handle_import(ctx, imp, false);
      if (!imported) {
        ctx->core_init_failed = true;
        (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                            MON_DIAG_REPL_CORE_PRELUDE_LOAD_FAILED, NULL, 0, 0,
                            0, 0,
                            "failed to load a required core REPL prelude");
      }
      ast_free(imp);
      if (profile_boot)
        fprintf(stderr,
                "[monad-repl-boot] import=%s result=%s elapsed=%.3fms\n",
                implicit_prelude_modules[i], imported ? "ok" : "failed",
                (repl_boot_monotonic_seconds() - import_start) * 1000.0);
      if (!imported)
        break;
    }
  }
}

void repl_init(REPLContext *ctx) { repl_init_internal(ctx, true, NULL, false); }

void repl_init_with_policy(REPLContext *ctx,
                           const MonDiagnosticPolicy *diagnostic_policy) {
  repl_init_internal(ctx, true, diagnostic_policy, false);
}

void repl_init_embedded(REPLContext *ctx) {
  repl_init_internal(ctx, false, NULL, false);
}

void repl_init_embedded_without_core(REPLContext *ctx) {
  repl_init_internal(ctx, false, NULL, true);
}

void repl_dispose(REPLContext *ctx) {
  repl_clear_diagnostic(ctx);
  repl_reload_state_clear(ctx);
  free(ctx->reload_source_path);
  ctx->reload_source_path = NULL;
  if (ctx->cg.builder)
    LLVMDisposeBuilder(ctx->cg.builder);
  if (ctx->cg.module)
    LLVMDisposeModule(ctx->cg.module);
  if (ctx->jit) {
    LLVMErrorRef err = LLVMOrcDisposeLLJIT(ctx->jit);
    if (err)
      repl_report_llvm_error(ctx, "REPL: ORC LLJIT disposal failed", err);
    ctx->jit = NULL;
  }
  repl_free_closure_env_slots(ctx);
  if (ctx->tsc) {
    LLVMOrcDisposeThreadSafeContext(ctx->tsc);
    ctx->tsc = NULL;
  }
#if LLVM_VERSION_MAJOR < 19
  if (ctx->cg.context) {
    LLVMContextDispose(ctx->cg.context);
    ctx->cg.context = NULL;
  }
#endif
  if (ctx->cg.tc_registry) {
    tc_registry_free(ctx->cg.tc_registry);
    ctx->cg.tc_registry = NULL;
  }
  module_context_free(ctx->cg.module_ctx);
  ctx->cg.module_ctx = NULL;
  DepCtx *dep_ctx = ctx->cg.env ? ctx->cg.env->dep_ctx : NULL;
  env_free(ctx->cg.env);
  dep_ctx_free(dep_ctx);
  if (ctx->types_state) {
    types_persistent_state_leave(ctx->types_state);
    types_persistent_state_destroy(ctx->types_state);
    ctx->types_state = NULL;
  }
#if !defined(_WIN32)
  for (size_t i = 0; i < g_repl_source_directory_count; ++i) {
    repl_remove_tree(g_repl_source_directories[i]);
    free(g_repl_source_directories[i]);
  }
  free(g_repl_source_directories);
  g_repl_source_directories = NULL;
  g_repl_source_directory_count = 0;
#endif
}

int cmp_entry(const void *a, const void *b) {
  EnvEntry *ea = *(EnvEntry **)a;
  EnvEntry *eb = *(EnvEntry **)b;
  if (ea->kind == ENV_BUILTIN && eb->kind != ENV_BUILTIN)
    return 1;
  if (ea->kind != ENV_BUILTIN && eb->kind == ENV_BUILTIN)
    return -1;
  int ma = ea->module_name ? 1 : 0;
  int mb = eb->module_name ? 1 : 0;
  if (ma != mb)
    return ma - mb;
  if (ea->module_name && eb->module_name) {
    int mc = strcmp(ea->module_name, eb->module_name);
    if (mc)
      return mc;
  }
  return strcmp(ea->name, eb->name);
}

static void repl_seed_wisp_arities(REPLContext *ctx) {
  if (!ctx || !ctx->cg.env)
    return;

  /* Core forms and operators that Wisp needs before parsing a REPL snippet.
   * Keep this runtime seed until all REPL registrations are derived from the
   * same frontend environment as file compilation. */
  wisp_register_arity("define", -1);
  wisp_register_arity("show", 1);
  wisp_register_arity("import", 1);
  wisp_register_arity("module", -1);

  wisp_register_arity("+", -1);
  wisp_register_arity("-", -1);
  wisp_register_arity("*", -1);
  wisp_register_arity("/", -1);
  wisp_register_arity("%", 2);

  wisp_register_arity("=", 2);
  wisp_register_arity("!=", 2);
  wisp_register_arity("<", 2);
  wisp_register_arity(">", 2);
  wisp_register_arity("<=", 2);
  wisp_register_arity(">=", 2);

  wisp_register_arity("and", 2);
  wisp_register_arity("or", 2);
  wisp_register_arity("not", 1);
  /* Language-provided reflective value: bare-symbol use, like *features*. */
  wisp_register_arity("*context*", 0);

  Env *env = ctx->cg.env;
  for (size_t bi = 0; bi < env->size; bi++) {
    for (EnvEntry *e = env->buckets[bi]; e; e = e->next) {
      if (!e || !e->name)
        continue;

      switch (e->kind) {
      case ENV_VAR:
        wisp_register_arity(e->name, 0);
        break;

      case ENV_FUNC:
        wisp_register_arity(e->name, e->param_count);
        break;

      case ENV_ADT_CTOR:
        /* Symbolic constructors (notably Vec's `.`) must replace
         * any prelude syntax arity after an import.  Otherwise the
         * Wisp parser can group the same constructor call according
         * to stale builtin/function metadata.  Imported polymorphic
         * constructors may not retain source parameter metadata, so
         * use their callable ABI as the authoritative fallback. */
        {
          int ctor_arity = e->param_count;
          if (ctor_arity == 0 && e->func_ref) {
            LLVMTypeRef fn_type = LLVMGlobalGetValueType(e->func_ref);
            if (fn_type && LLVMGetTypeKind(fn_type) == LLVMFunctionTypeKind)
              ctor_arity = LLVMCountParamTypes(fn_type);
          }
          wisp_register_arity(e->name, ctor_arity);
        }
        break;

      case ENV_BUILTIN:
        if (e->arity_max == -1)
          wisp_register_arity(e->name, -1);
        else if (e->arity_max == 0)
          wisp_register_arity(e->name, e->arity_min);
        else
          wisp_register_arity(e->name, e->arity_max);
        break;

      default:
        break;
      }
    }
  }

  /* Canonical syntax arities win over broad builtin metadata (for example,
   * show is represented as variadic internally but needs one leading Wisp
   * operand before optional formatting arguments). */
  wisp_register_arity("define", -1);
  wisp_register_arity("show", 1);
}

static bool repl_infer(REPLContext *ctx, AST *ast) {
  /* File compilation and the REPL must share the dependent judgment
   * checker.  Avoid a second, legacy HM interpretation here. */
  if (ast && ast->type == AST_JUDGMENT)
    return true;
  InferEnv *ienv = env_get_infer(ctx->cg.env);
  InferCtx *ictx =
      infer_ctx_create(ienv, ctx->cg.env->dep_ctx, parser_get_filename());
  infer_ctx_set_diagnostic_format(ictx, ctx->cg.diagnostic_policy.format);
  (void)infer_toplevel(ictx, ast);
  if (ictx->had_error) {
    repl_capture_diagnostic(
        ctx, MONAD_COMPILER_PHASE_TYPE,
        ictx->diagnostic_id != MON_DIAG_NONE
            ? ictx->diagnostic_id
            : MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING,
        parser_get_filename(),
        ictx->diagnostic_line > 0 ? ictx->diagnostic_line
                                  : (ast ? ast->line : 0),
        ictx->diagnostic_column > 0 ? ictx->diagnostic_column
                                    : (ast ? ast->column : 0),
        0, ictx->error_msg, NULL,
        "location identifies the rejected top-level form", false);
    if (ctx->diagnostic_output)
      fputs(ctx->diagnostic_output, stderr);
    infer_ctx_free(ictx);
    return false;
  }
  /* For defines: env_hm_infer_define already ran during codegen and
   * inserted the generalised scheme into both ienv and EnvEntry.
   * Do NOT re-run generalise/insert here — that causes double-free
   * on the second definition of the same name.                     */
  infer_ctx_free(ictx);
  return true;
}

static bool repl_print_expression_type(REPLContext *ctx,
                                       const char *volatile source) {
  while (*source && isspace((unsigned char)*source))
    source++;
  if (!*source) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_INVALID_COMMAND_INVOCATION, NULL, 0, 0, 0, 0,
                        "type query requires an expression");
    return false;
  }
  ASTList forms = {0};
  g_reader_escape_set = true;
  if (setjmp(g_reader_escape) != 0) {
    g_reader_escape_set = false;
    return false;
  }
  repl_seed_wisp_arities(ctx);
  forms = wisp_parse_all(source, "<type-query>");
  g_reader_escape_set = false;
  if (forms.count != 1) {
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_INVALID_COMMAND_INVOCATION, NULL, 0, 0, 0, 0,
                        "type query expected one complete expression");
    for (size_t i = 0; i < forms.count; ++i)
      ast_free(forms.exprs[i]);
    free(forms.exprs);
    return false;
  }
  AST *ast = forms.exprs[0];
  free(forms.exprs);
  if (ast->type == AST_SYMBOL) {
    EnvEntry *entry = env_lookup(ctx->cg.env, ast->symbol);
    Type *known =
        entry ? (entry->scheme && entry->scheme->type
                     ? entry->scheme->type
                     : (entry->type && entry->type->kind != TYPE_UNKNOWN &&
                                entry->type->kind != TYPE_VAR
                            ? entry->type
                            : entry->return_type))
              : NULL;
    if (known && known->kind != TYPE_UNKNOWN && known->kind != TYPE_VAR) {
      printf("%s :: %s\n", source, type_to_string(known));
      ast_free(ast);
      return true;
    }
  }
  InferCtx *infer = infer_ctx_create(env_get_infer(ctx->cg.env),
                                     ctx->cg.env->dep_ctx, "<type-query>");
  infer_ctx_set_diagnostic_format(infer, ctx->cg.diagnostic_policy.format);
  Type *type = infer_toplevel(infer, ast);
  bool ok = type && !infer->had_error;
  if (ok)
    printf("%s :: %s\n", source, type_to_string(type));
  else {
    repl_capture_diagnostic(ctx, MONAD_COMPILER_PHASE_TYPE,
                            infer->diagnostic_id != MON_DIAG_NONE
                                ? infer->diagnostic_id
                                : MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING,
                            "<type-query>",
                            infer->diagnostic_line > 0 ? infer->diagnostic_line
                                                       : (ast ? ast->line : 0),
                            infer->diagnostic_column > 0
                                ? infer->diagnostic_column
                                : (ast ? ast->column : 0),
                            0, infer->error_msg, NULL, NULL, false);
    if (ctx->diagnostic_output)
      fputs(ctx->diagnostic_output, stderr);
  }
  infer_ctx_free(infer);
  ast_free(ast);
  return ok;
}

bool repl_eval_source(REPLContext *ctx, const char *line,
                      const char *source_name) {
  if (!line)
    return true;
  if (ctx) {
    ctx->last_diagnostic[0] = '\0';
    repl_clear_diagnostic(ctx);
    ctx->cg.last_diagnostic_id = MON_DIAG_NONE;
    ctx->cg.last_diagnostic_line = 0;
    ctx->cg.last_diagnostic_column = 0;
    ctx->cg.last_diagnostic_end_column = 0;
  }
  const char *volatile definition_source_name =
      (source_name && *source_name) ? source_name : "<input>";
  g_active_source_name = definition_source_name;
  const char *p = line;
  while (*p && isspace((unsigned char)*p))
    p++;
  if (!*p)
    return true;
  repl_jit_cache_note_source(ctx, source_name, line);

  /* Colon forms dispatch only when their keyword is registered as a REPL
   * command.  Every other colon form remains an ordinary keyword value. */
  bool legacy_command = (*p == ',');
  bool colon_command = false;
  if (*p == ':') {
    static const char *commands[] = {
        "env", "load", "reload", "reload-baseline", "complete", "help", "ir",
        "t",   "type", NULL};
    for (int i = 0; commands[i]; i++) {
      size_t n = strlen(commands[i]);
      if (strncmp(p + 1, commands[i], n) == 0 &&
          (p[n + 1] == '\0' || isspace((unsigned char)p[n + 1]))) {
        colon_command = true;
        break;
      }
    }
  }
  if (legacy_command || colon_command) {
    const char *cmd = p + 1;

    if ((cmd[0] == 't' && (cmd[1] == '\0' || isspace((unsigned char)cmd[1]))) ||
        (strncmp(cmd, "type", 4) == 0 &&
         (cmd[4] == '\0' || isspace((unsigned char)cmd[4])))) {
      const char *expression = cmd + (cmd[1] == 'y' ? 4 : 1);
      return repl_print_expression_type(ctx, expression);
    }

    if (strncmp(cmd, "ir", 2) == 0 && isspace((unsigned char)cmd[2])) {
      const char *name = cmd + 3;
      while (*name && isspace((unsigned char)*name))
        name++;
      EnvEntry *e = env_lookup(ctx->cg.env, name);
      if (!e || !e->repl_ir) {
        char message[512];
        snprintf(message, sizeof(message), "no REPL IR recorded for '%s'",
                 name);
        (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                            MON_DIAG_REPL_IR_UNAVAILABLE, NULL, 0, 0, 0, 0,
                            message);
        return false;
      }
      fputs(e->repl_ir, stdout);
      if (e->repl_ir[0] && e->repl_ir[strlen(e->repl_ir) - 1] != '\n')
        putchar('\n');
      return true;
    }

    if (strncmp(cmd, "env", 3) == 0 &&
        (!cmd[3] || isspace((unsigned char)cmd[3]))) {
      env_print(ctx->cg.env);
      return true;
    }

    if (strncmp(cmd, "reload-baseline", 15) == 0 &&
        isspace((unsigned char)cmd[15])) {
      const char *path = cmd + 16;
      while (*path && isspace((unsigned char)*path))
        path++;
      return *path && repl_reload_source(ctx, path, true);
    }

    if (strncmp(cmd, "reload", 6) == 0 && isspace((unsigned char)cmd[6])) {
      const char *path = cmd + 7;
      while (*path && isspace((unsigned char)*path))
        path++;
      return *path && repl_reload_source(ctx, path, false);
    }

    if (strncmp(cmd, "load", 4) == 0 && (cmd[4] == ' ' || cmd[4] == '\t')) {
      const char *path = cmd + 5;
      while (*path && isspace((unsigned char)*path))
        path++;

      char fpath[512];
      strncpy(fpath, path, sizeof(fpath) - 1);
      fpath[sizeof(fpath) - 1] = '\0';
      char *end = fpath + strlen(fpath) - 1;
      while (end > fpath && isspace((unsigned char)*end))
        *end-- = '\0';

      FILE *f = fopen(fpath, "r");
      if (!f) {
        char message[768];
        snprintf(message, sizeof(message), "cannot open REPL source file '%s'",
                 fpath);
        mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                      MON_DIAG_SOURCE_FILE_OPEN_FAILED, fpath, 0, 0, 0, 0,
                      message);
        return false;
      }

      fseek(f, 0, SEEK_END);
      long fsz = ftell(f);
      rewind(f);
      char *volatile src = malloc(fsz + 1);
      if (!src) {
        fclose(f);
        mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                      MON_DIAG_REPL_SOURCE_LOAD_OUT_OF_MEMORY, fpath, 0, 0, 0,
                      0, "out of memory while loading REPL source file");
        return false;
      }
      fread(src, 1, (size_t)fsz, f);
      src[fsz] = '\0';
      fclose(f);

      /* Parse the source through the same Wisp/layout pipeline as the
       * compiler.  The old loader fed whitespace-delimited fragments
       * to the parenthesized reader, so an export list such as
       * `[Vec vec-head ...]` was misread as a standalone form. */
      repl_seed_wisp_arities(ctx);
      ASTList load_forms = {0};
      REPL_PARSE_ALL(load_forms, src, fpath);
      char *found_module = NULL;
      for (size_t form_index = 0; form_index < load_forms.count; form_index++) {
        AST *form = load_forms.exprs[form_index];
        if (form && form->type == AST_LIST && form->list.count >= 2 &&
            form->list.items[0]->type == AST_SYMBOL &&
            strcmp(form->list.items[0]->symbol, "module") == 0 &&
            form->list.items[1]->type == AST_SYMBOL) {
          found_module = strdup(form->list.items[1]->symbol);
          break;
        }
      }
      for (size_t form_index = 0; form_index < load_forms.count; form_index++)
        ast_free(load_forms.exprs[form_index]);
      free(load_forms.exprs);
      free(src);

      if (found_module) {
        printf("Loading module '%s' from '%s'\n", found_module, fpath);
        char import_expr[256];
        snprintf(import_expr, sizeof(import_expr), "(import %s)", found_module);
        free(found_module);

        parser_set_context("<load>", import_expr);
        AST *imp_ast = NULL;
        REPL_PARSE(imp_ast, import_expr);
        if (!imp_ast) {
          mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_INTERNAL_REPL_IMPORT_CONSTRUCTION_FAILED,
                        fpath, 0, 0, 0, 0,
                        "failed to parse the REPL-generated module import");
          return false;
        }
        bool ok = handle_import(ctx, imp_ast, true);
        ast_free(imp_ast);
        return ok;
      }

      /* ---- re-open for the actual load loop ---- */
      FILE *f2 = fopen(fpath, "r");
      if (!f2) {
        char message[768];
        snprintf(message, sizeof(message),
                 "cannot reopen REPL source file '%s'", fpath);
        mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                      MON_DIAG_SOURCE_FILE_OPEN_FAILED, fpath, 0, 0, 0, 0,
                      message);
        return false;
      }
      fseek(f2, 0, SEEK_END);
      fsz = ftell(f2);
      rewind(f2);
      src = malloc(fsz + 1);
      if (!src) {
        fclose(f2);
        mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                      MON_DIAG_REPL_SOURCE_LOAD_OUT_OF_MEMORY, fpath, 0, 0, 0,
                      0, "out of memory while loading REPL source file");
        return false;
      }
      fread(src, 1, fsz, f2);
      src[fsz] = '\0';
      fclose(f2);

      const char *cursor = src;
      volatile int loaded = 0, failed = 0, skipped = 0;

      while (*cursor) {
        /* skip whitespace and line comments */
        while (*cursor && isspace((unsigned char)*cursor))
          cursor++;
        if (!*cursor)
          break;
        if (*cursor == ';') {
          while (*cursor && *cursor != '\n')
            cursor++;
          continue;
        }

        const char *form_start = cursor;

        /* ---- string-aware depth walker to find form_end ---- */
        if (*cursor == '(') {
          int depth = 0;
          bool in_str = false;
          while (*cursor) {
            if (in_str) {
              if (*cursor == '\\') {
                cursor++;
                if (*cursor)
                  cursor++;
                continue;
              }
              if (*cursor == '"') {
                in_str = false;
                cursor++;
                continue;
              }
              cursor++;
            } else {
              if (*cursor == '"') {
                in_str = true;
                cursor++;
                continue;
              }
              if (*cursor == '(') {
                depth++;
                cursor++;
                continue;
              }
              if (*cursor == ')') {
                depth--;
                cursor++;
                if (depth == 0)
                  break;
                continue;
              }
              cursor++;
            }
          }
        } else {
          while (*cursor && !isspace((unsigned char)*cursor))
            cursor++;
        }
        const char *form_end = cursor;

        /* ---- parse the form we just measured ---- */
        char *form_copy = strndup(form_start, form_end - form_start);
        if (!form_copy)
          continue;
        parser_set_context(fpath, form_copy);
        AST *form = NULL;
        REPL_PARSE(form, form_copy);
        free(form_copy);
        if (!form)
          break;

        if (form->type != AST_LIST || form->list.count < 1 ||
            form->list.items[0]->type != AST_SYMBOL) {
          ast_free(form);
          skipped++;
          continue;
        }

        const char *head = form->list.items[0]->symbol;

        if (strcmp(head, "tests") == 0) {
          ast_free(form);
          skipped++;
          continue;
        }
        if (strcmp(head, "import") == 0) {
          handle_import(ctx, form, true);
          ast_free(form);
          skipped++;
          continue;
        }

        /* ---- harvest source_text and docstring before codegen ---- */
        char harvested_name[256] = {0};
        char *volatile harvested_doc = NULL;
        volatile bool is_define =
            (strcmp(head, "define") == 0 && form->list.count >= 2);
        volatile bool is_layout = (form->type == AST_LAYOUT);

        if (is_define) {
          AST *name_expr = form->list.items[1];
          if (name_expr->type == AST_SYMBOL)
            strncpy(harvested_name, name_expr->symbol, 255);
          else if (name_expr->type == AST_LIST && name_expr->list.count > 0 &&
                   name_expr->list.items[0]->type == AST_SYMBOL)
            strncpy(harvested_name, name_expr->list.items[0]->symbol, 255);

          if (form->list.count >= 3) {
            AST *body = form->list.items[2];
            if (body->type == AST_LAMBDA && body->lambda.docstring &&
                body->lambda.docstring[0])
              harvested_doc = strdup(body->lambda.docstring);
          }
          /* Value definitions carry their trailing Lisp-style
           * docstring as the fourth item of the normalized define
           * form.  Keep it in EnvEntry so every live-image client
           * can inspect the same compiler-owned metadata. */
          if (!harvested_doc && form->list.count >= 4 &&
              form->list.items[3]->type == AST_STRING &&
              form->list.items[3]->string) {
            harvested_doc = strdup(form->list.items[3]->string);
          }
        }

        char mod_name[64];
        snprintf(mod_name, sizeof(mod_name), "__repl_%u", ctx->expr_count);
        snprintf(g_wrapper_name, sizeof(g_wrapper_name), WRAPPER_FMT,
                 g_wrapper_seq++);
        fresh_module(ctx, mod_name);
        open_wrapper(ctx);

        ctx->cg.error_jmp_set = true;
        if (setjmp(ctx->cg.error_jmp) != 0) {
          ctx->cg.error_jmp_set = false;
          repl_capture_codegen_diagnostic(ctx);
          ast_free(form);
          free(harvested_doc);
          recover_module(ctx);
          fresh_module(ctx, "__repl_recover");
          failed++;
          continue;
        }

        /* Inference errors are a hard boundary for this form.  The
         * previous loader continued into code generation after a
         * failed judgment, which left the transient function/module
         * state half-open.  The next independent .mon form then
         * reported a misleading "define inside a function body"
         * diagnostic.  Recover before continuing so one bad module
         * cannot poison the persistent image or hide later errors. */
        if (form && !repl_infer(ctx, form)) {
          ast_free(form);
          free(harvested_doc);
          recover_module(ctx);
          fresh_module(ctx, "__repl_recover");
          failed++;
          continue;
        }
        CodegenResult res = codegen_expr(&ctx->cg, form);
        ctx->cg.error_jmp_set = false;

        if (is_define && harvested_name[0]) {
          EnvEntry *e = env_lookup(ctx->cg.env, harvested_name);
          if (e)
            env_entry_set_source_location(
                e, definition_source_name,
                form->line > 0 ? (uint32_t)form->line : 0,
                form->column > 0 ? (uint32_t)form->column : 0);
          if (e && e->kind == ENV_FUNC && e->source_text) {
            free(e->source_text);
            e->source_text = NULL;
          }
        }

        ast_free(form);

        /* ---- patch env entry with source_text + docstring ---- */
        if (is_define && harvested_name[0]) {
          EnvEntry *e = env_lookup(ctx->cg.env, harvested_name);
          if (e) {
            if (e->kind != ENV_FUNC && !e->source_text)
              e->source_text = strndup(form_start, form_end - form_start);
            if (!e->docstring && harvested_doc) {
              e->docstring = harvested_doc;
              harvested_doc = NULL;
            }
          }
        }
        if (is_layout) {
          /* layout name is in form->layout.name but form is freed —
           * we can recover it from the env: the most recently added
           * ENV_LAYOUT entry without source_text is ours.
           * Simpler: re-derive from form_start which still points
           * into src (valid until free(src) below). */
          /* parse just the layout name from form_start */
          const char *lp = form_start;
          if (*lp == '(')
            lp++;
          while (*lp && isspace((unsigned char)*lp))
            lp++;
          while (*lp && !isspace((unsigned char)*lp))
            lp++; /* skip "layout" */
          while (*lp && isspace((unsigned char)*lp))
            lp++;
          const char *lname_start = lp;
          while (*lp && !isspace((unsigned char)*lp) && *lp != ')')
            lp++;
          char lname[256] = {0};
          strncpy(lname, lname_start,
                  (size_t)(lp - lname_start) < 255 ? (size_t)(lp - lname_start)
                                                   : 255);
          if (lname[0]) {
            EnvEntry *e = env_lookup(ctx->cg.env, lname);
            if (e && e->kind == ENV_LAYOUT && !e->source_text)
              e->source_text = strndup(form_start, form_end - form_start);
          }
        }
        free(harvested_doc);
        harvested_doc = NULL;

        if (!res.value) {
          recover_module(ctx);
          fresh_module(ctx, "__repl_recover");
          failed++;
          continue;
        }

        jmp_buf assert_jmp;
        g_assert_jmp_ptr = &assert_jmp;
        g_in_eval = true;
        volatile bool ran = false;
        if (setjmp(assert_jmp) != 0) {
          g_assert_jmp_ptr = NULL;
          g_in_eval = false;
          rt_interrupted = 0;
          recover_module(ctx);
          free((void *)src);
          return false;
        }
        if (repl_setjmp(g_repl_escape) == 0)
          ran = close_and_run(ctx);
        g_in_eval = false;
        g_assert_jmp_ptr = NULL;
        rt_interrupted = 0;

        if (ran) {
          ctx->expr_count++;
          char next[64];
          snprintf(next, sizeof(next), "__repl_%u", ctx->expr_count);
          fresh_module(ctx, next);
          loaded++;
        } else {
          recover_module(ctx);
          fresh_module(ctx, "__repl_recover");
          failed++;
        }
      }

      free((void *)src);
      printf("Loaded '%s': %d ok, %d skipped, %d failed.\n", fpath, (int)loaded,
             (int)skipped, (int)failed);
      return failed == 0;
    }

    if (strncmp(cmd, "complete", 8) == 0 && isspace((unsigned char)cmd[8])) {
      const char *prefix = cmd + 9;
      while (*prefix && isspace((unsigned char)*prefix))
        prefix++;
      size_t plen = strlen(prefix);

      /* An empty editor request used to serialize the entire compiler
       * environment into the user's terminal.  Besides being enormous,
       * that exposed implementation symbols and made startup appear
       * nondeterministic when an editor probed completion eagerly. */
      if (plen == 0) {
        return true;
      }

      printf("__COMPLETIONS__\n");

      Env *env = ctx->cg.env;
      bool context_emitted = false;
      for (size_t bi = 0; bi < env->size; bi++) {
        for (EnvEntry *e = env->buckets[bi]; e; e = e->next) {
          if (!e->name)
            continue;
          if (e->name[0] == '_' && e->name[1] == '_')
            continue;
          if (strncmp(e->name, prefix, plen) != 0)
            continue;
          if (strcmp(e->name, "*context*") == 0)
            context_emitted = true;

          char sig[256] = "";
          switch (e->kind) {
          case ENV_VAR:
            printf("%s\tvar\t%s\t%s\n", e->name,
                   e->type ? type_to_string(e->type) : "?",
                   e->docstring ? e->docstring : "");
            break;
          case ENV_BUILTIN: {
            int mn = e->arity_min > 0 ? e->arity_min : 0;
            int mx = e->arity_max;
            if (mn == 0 && mx == -1) {
              strcpy(sig, "Fn _");
            } else {
              strcpy(sig, "Fn (");
              for (int i = 0; i < mn; i++) {
                if (i > 0)
                  strncat(sig, " ", sizeof(sig) - strlen(sig) - 1);
                strncat(sig, "_", sizeof(sig) - strlen(sig) - 1);
              }
              if (mx > mn && mx != -1) {
                strncat(sig, mn > 0 ? " =>" : "=>",
                        sizeof(sig) - strlen(sig) - 1);
                for (int i = mn; i < mx; i++)
                  strncat(sig, " _", sizeof(sig) - strlen(sig) - 1);
              }
              if (mx == -1 && mn > 0)
                strncat(sig, " => _ . _", sizeof(sig) - strlen(sig) - 1);
              strncat(sig, ")", sizeof(sig) - strlen(sig) - 1);
            }
            printf("%s\tbuiltin\t%s\t%s\n", e->name, sig,
                   e->docstring ? e->docstring : "");
            break;
          }
          case ENV_FUNC: {
            snprintf(sig, sizeof(sig), "(%s", e->name);
            for (int i = 0; i < e->param_count; i++) {
              const char *pn = (e->params[i].name && e->params[i].name[0])
                                   ? e->params[i].name
                                   : "_";
              char param[128] = "";
              if (e->params[i].type)
                snprintf(param, sizeof(param), " [%s :: %s]", pn,
                         type_to_string(e->params[i].type));
              else
                snprintf(param, sizeof(param), " [%s]", pn);
              strncat(sig, param, sizeof(sig) - strlen(sig) - 1);
            }
            if (e->return_type) {
              strncat(sig, " -> ", sizeof(sig) - strlen(sig) - 1);
              strncat(sig, type_to_string(e->return_type),
                      sizeof(sig) - strlen(sig) - 1);
            }
            strncat(sig, ")", sizeof(sig) - strlen(sig) - 1);
            {
              /* Escape newlines in docstring so the tab-separated
               * protocol stays on one line per entry */
              char esc_doc[2048] = {0};
              if (e->docstring) {
                int di = 0;
                for (const char *dp = e->docstring;
                     *dp && di < (int)sizeof(esc_doc) - 3; dp++) {
                  if (*dp == '\n') {
                    esc_doc[di++] = '\\';
                    esc_doc[di++] = 'n';
                  } else {
                    esc_doc[di++] = *dp;
                  }
                }
              }
              printf("%s\tfunc\t%s\t%s\t%s\n", e->name, sig, esc_doc,
                     e->header_path ? e->header_path : "");
            }
            break;
          }
          default:
            break;
          }
        }
      }

      static const char *kws[] = {
          "Int",         "Float",       "Char",        "String",
          "Hex",         "Bin",         "Oct",         "Bool",
          "define",      "show",        "if",          "for",
          "quote",       "begin",       "set!",        "and",
          "or",          "not",         "import",      "cons",
          "car",         "cdr",         "list",        "append",
          "list-ref",    "list-length", "make-list",   "equal?",
          "list-empty?", "list-copy",   "append!",     "string-length",
          "string-ref",  "string-set!", "make-string", "show-value",
          NULL};
      for (int i = 0; kws[i]; i++)
        if (strncmp(kws[i], prefix, plen) == 0)
          printf("%s\tkeyword\t\t\n", kws[i]);

      /* Language-provided reflective value: special-cased in
       * codegen/infer/dep rather than stored in env, but report it
       * as a variable just like the *features* env var. */
      if (!context_emitted && strncmp("*context*", prefix, plen) == 0)
        printf("*context*\tvar\tSet\t\n");

      printf("__END__\n");
      fflush(stdout);
      return true;
    }

    if (strncmp(cmd, "help", 4) == 0) {
      printf("REPL commands:\n");
      printf("  :env              dump all bindings\n");
      printf("  :complete <pfx>   list completions for prefix\n");
      printf("  :load <path>      load and evaluate a source file\n");
      printf("  :reload <path>    incrementally load changed declarations\n");
      printf("  :ir <name>        print a REPL definition's LLVM IR\n");
      printf("  :t <expr>         print the inferred type of an expression\n");
      printf("  :type <expr>      long spelling of :t\n");
      printf("  :help             show this help\n");
      return true;
    }

    char message[256];
    snprintf(message, sizeof(message), "unknown REPL command '%c%s'", *p, cmd);
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_UNKNOWN_COMMAND, NULL, 0, 0, 0, 0, message);
    return false;
  }

  ///// Parse

  const char *volatile chk = line;
  while (*chk && isspace((unsigned char)*chk))
    chk++;
  if (!*chk)
    return true;

  ASTList forms = {0};

  g_reader_escape_set = true;
  if (setjmp(g_reader_escape) != 0) {
    g_reader_escape_set = false;
    return false;
  }

  ReaderDiagnosticContext reader_context;
  ReplReaderSink reader_sink = {ctx, line};
  reader_diagnostic_context_push(&reader_context, repl_reader_diagnostic,
                                 &reader_sink);
  if (setjmp(reader_context.escape)) {
    g_reader_escape_set = false;
    if (ctx->diagnostic_output)
      fputs(ctx->diagnostic_output, stderr);
    return false;
  }
  reader_diagnostic_context_arm(&reader_context);
  repl_seed_wisp_arities(ctx);
  WispInputStatus input_status = wisp_classify_input(line, false);
  if (input_status == WISP_INPUT_INVALID) {
    parser_set_context(g_active_source_name, line);
    READER_ERROR_ID(MON_DIAG_UNEXPECTED_CLOSING_DELIMITER, 1, 1,
                    "unexpected or mismatched closing delimiter");
  }
  forms = wisp_parse_all(line, g_active_source_name);
  if (!reader_diagnostic_context_pop(&reader_context))
    reader_diagnostic_abort_invariant(
        "could not restore reader context after REPL parsing");
  if (forms.count == 0 && *chk == ':') {
    free(forms.exprs);
    forms.exprs = malloc(sizeof(*forms.exprs));
    parser_set_context(g_active_source_name, line);
    forms.exprs[0] = parse(line);
    forms.count = forms.exprs[0] ? 1 : 0;
  }
  g_reader_escape_set = false;

  if (forms.count == 0) {
    free(forms.exprs);
    return true;
  }

  /* A source unit may parse as one outer module AST (for a compact module)
   * or as a module header plus top-level forms (for the usual layout).  In
   * both shapes it must go through the compiler's module/import path so the
   * whole unit can use the persistent shared-object cache. */
  char *source_module = repl_source_module_name(line);
  if (source_module) {
    free(source_module);
    for (size_t i = 0; i < forms.count; i++)
      ast_free(forms.exprs[i]);
    free(forms.exprs);
    return repl_eval_source_unit(ctx, line);
  }
  if (forms.count != 1) {
    char message[384];
    snprintf(message, sizeof(message),
             "REPL expected one complete form, got %zu; terminate multiline "
             "Wisp forms with a blank line or send one top-level form at a "
             "time",
             forms.count);
    (void)mon_diag_emit(stderr, &ctx->cg.diagnostic_policy,
                        MON_DIAG_REPL_SINGLE_FORM_REQUIRED,
                        g_active_source_name, 1, 1, 1, 2, message);
    for (size_t i = 0; i < forms.count; i++) {
      ast_free(forms.exprs[i]);
    }
    free(forms.exprs);
    return false;
  }

  AST *ast = forms.exprs[0];
  free(forms.exprs);

  /* String is a concrete sequence rather than the higher-kinded Coll
   * instance that owns list take.  Preserve the public `take amount value`
   * spelling for an immediately visible String operand by selecting the
   * matching primitive before inference/codegen chooses the Coll method. */
  if (ast->type == AST_LIST && ast->list.count == 3 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      (strcmp(ast->list.items[0]->symbol, "take") == 0 ||
       strcmp(ast->list.items[0]->symbol, "drop") == 0) &&
      ast->list.items[2]->type == AST_STRING) {
    bool is_take = strcmp(ast->list.items[0]->symbol, "take") == 0;
    AST *amount = ast->list.items[1];
    ast->list.items[1] = ast->list.items[2];
    ast->list.items[2] = amount;
    free(ast->list.items[0]->symbol);
    ast->list.items[0]->symbol =
        strdup(is_take ? "__rt_string_take" : "__rt_string_drop");
  }

  /* Wisp's transformed buffer is intentionally temporary.  Later import,
   * inference, and macro work may also replace the global reader context;
   * restore a lifetime-safe context for every diagnostic emitted while
   * this REPL input is being compiled. */
  parser_set_context(g_active_source_name, line);
  parser_set_original_source(line);

  /* Definition reflection refers to the user's declaration, not a lambda
   * or body node created by syntax lowering. The original lexer is the
   * source-coordinate authority for this one-form submission. */
  Lexer declaration_lexer;
  lexer_init(&declaration_lexer, line);
  Token declaration_token = lexer_next_token(&declaration_lexer);
  uint32_t declaration_line =
      declaration_token.line > 0 ? (uint32_t)declaration_token.line : 0;
  uint32_t declaration_column =
      declaration_token.column > 0 ? (uint32_t)declaration_token.column : 0;
  free(declaration_token.value);

  /* Special: (import ...) */
  if (ast->type == AST_LIST && ast->list.count >= 1 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "import") == 0) {
    bool ok = handle_import(ctx, ast, true);
    ast_free(ast);
    return ok;
  }

  volatile bool silent = ctx->suppress_result_output || expr_is_silent(ast);

  /* -----------------------------------------------------------------------
   * Fast path: bare layout name — print its definition
   * ----------------------------------------------------------------------- */
  if (!silent && ast->type == AST_SYMBOL) {
    Type *lay = env_lookup_layout(ctx->cg.env, ast->symbol);
    if (lay && lay->kind == TYPE_LAYOUT) {
      bool erased_adt = lay->layout_field_count > 0 &&
                        lay->layout_fields[0].name &&
                        strcmp(lay->layout_fields[0].name, "__tag") == 0;
      if (erased_adt) {
        printf("%s : data type\n", lay->layout_name);
        ast_free(ast);
        return true;
      }
      printf("(layout %s\n", lay->layout_name);
      for (int i = 0; i < lay->layout_field_count; i++) {
        LayoutField *f = &lay->layout_fields[i];
        if (f->type && f->type->kind == TYPE_ARR) {
          printf("  [%s :: [%s %ld]]", f->name,
                 f->type->arr_element_type
                     ? type_to_string(f->type->arr_element_type)
                     : "?",
                 (long)f->type->arr_size);
        } else {
          printf("  [%s :: %s]", f->name,
                 f->type ? type_to_string(f->type) : "?");
        }
        if (i < lay->layout_field_count - 1)
          printf("\n");
      }
      if (lay->layout_packed)
        printf("\n  :packed True");
      if (lay->layout_align)
        printf("\n  :align %d", lay->layout_align);
      printf(")\n");
      ast_free(ast);
      return true;
    }
  }

  /* -----------------------------------------------------------------------
   * Fast path: bare symbol naming a function or builtin
   * ----------------------------------------------------------------------- */
  if (!silent && ast->type == AST_SYMBOL) {
    EnvEntry *e = env_lookup(ctx->cg.env, ast->symbol);
    /* For non-ASCII symbols, try mangled name lookup */
    if (!e) {
      char *mn = mangle_unicode_name(ast->symbol);
      if (mn) {
        e = env_lookup(ctx->cg.env, mn);
        free(mn);
      }
    }
    if (e && (e->kind == ENV_FUNC || e->kind == ENV_BUILTIN)) {
      char mod_name[64];
      snprintf(mod_name, sizeof(mod_name), "__repl_%u", ctx->expr_count);
      snprintf(g_wrapper_name, sizeof(g_wrapper_name), WRAPPER_FMT,
               g_wrapper_seq++);
      fresh_module(ctx, mod_name);
      open_wrapper(ctx);
      emit_proc_print(ctx, e);
      ast_free(ast);

      g_in_eval = true;
      volatile bool ran = false;
      if (repl_setjmp(g_repl_escape) == 0)
        ran = close_and_run(ctx);
      g_in_eval = false;
      rt_interrupted = 0;

      if (ran)
        ctx->expr_count++;
      char next[64];
      snprintf(next, sizeof(next), "__repl_%u", ctx->expr_count);
      fresh_module(ctx, next);
      return (bool)ran;
    }
  }

  /* -----------------------------------------------------------------------
   * Normal path: codegen + JIT
   * ----------------------------------------------------------------------- */
  char mod_name[64];
  snprintf(mod_name, sizeof(mod_name), "__repl_%u", ctx->expr_count);
  if (!ctx->batch_active) {
    snprintf(g_wrapper_name, sizeof(g_wrapper_name), WRAPPER_FMT,
             g_wrapper_seq++);
    fresh_module(ctx, mod_name);
    open_wrapper(ctx);
  } else if (!ctx->cg.module || !ctx->cg.builder || !ctx->cg.init_fn) {
    ctx->batch_failed = true;
    return false;
  }

  /* Phase 1: codegen */
  ctx->cg.error_jmp_set = true;
  if (setjmp(ctx->cg.error_jmp) != 0) {
    ctx->cg.error_jmp_set = false;
    repl_capture_codegen_diagnostic(ctx);
    if (ast) {
      ast_free(ast);
      ast = NULL;
    }
    recover_module(ctx);
    fresh_module(ctx, "__repl_recover");
    return false;
  }

  bool ast_was_layout = (ast->type == AST_LAYOUT);
  char layout_name_buf[256] = {0};
  if (ast_was_layout)
    strncpy(layout_name_buf, ast->layout.name, sizeof(layout_name_buf) - 1);

  // Store source text for value defines only.
  // Do not attach source_text to typed functions: codegen uses source_text
  // as a dynamic/source-backed call hint, which corrupts the REPL ABI path.
  char *source_copy = NULL;
  if (ast->type == AST_LIST && ast->list.count >= 3 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "define") == 0) {
    AST *name_expr = ast->list.items[1];
    if (name_expr->type == AST_SYMBOL)
      source_copy = strdup(line);
  }

  /* Run HM type inference — annotates ast->inferred_type on every node.
   * This is non-fatal: if inference fails we emit a warning but still
   * proceed with codegen so the REPL stays usable during development.  */
  if (ast && !repl_infer(ctx, ast)) {
    /* Never send an AST with a failed judgment to code generation.  Apart
     * from producing a second, less useful backend error, doing so can
     * leave the transient module in function scope and poison the next
     * REPL/file form. */
    ast_free(ast);
    recover_module(ctx);
    fresh_module(ctx, "__repl_recover");
    return false;
  }

  CodegenResult res = codegen_expr(&ctx->cg, ast);
  ctx->cg.error_jmp_set = false;

  if (ast && ast->type == AST_LIST && ast->list.count >= 1 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "define") == 0) {
    repl_version_definition_symbols(ctx);
    if (ast->list.count >= 2) {
      AST *name_expr = ast->list.items[1];
      const char *name =
          name_expr->type == AST_SYMBOL
              ? name_expr->symbol
              : (name_expr->type == AST_LIST && name_expr->list.count > 0 &&
                         name_expr->list.items[0]->type == AST_SYMBOL
                     ? name_expr->list.items[0]->symbol
                     : NULL);
      EnvEntry *e = name ? env_lookup(ctx->cg.env, name) : NULL;
      if (e)
        env_entry_set_source_location(e, definition_source_name,
                                      declaration_line, declaration_column);
      if (e && e->func_ref) {
        char *printed = LLVMPrintValueToString(e->func_ref);
        free(e->repl_ir);
        e->repl_ir = printed ? strdup(printed) : NULL;
        if (printed)
          LLVMDisposeMessage(printed);
      }
    }
  }

  if (ast && ast->type == AST_LIST && ast->list.count >= 3 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "define") == 0) {
    AST *name_expr = ast->list.items[1];
    const char *fn_name = NULL;

    if (name_expr->type == AST_LIST && name_expr->list.count > 0 &&
        name_expr->list.items[0]->type == AST_SYMBOL)
      fn_name = name_expr->list.items[0]->symbol;

    if (fn_name) {
      EnvEntry *e = env_lookup(ctx->cg.env, fn_name);
      if (e && e->kind == ENV_FUNC && e->source_text) {
        free(e->source_text);
        e->source_text = NULL;
      }
    }
  }

  if (source_copy && ast && ast->type == AST_LIST && ast->list.count >= 3) {
    AST *name_expr = ast->list.items[1];
    const char *fn_name = NULL;
    if (name_expr->type == AST_SYMBOL)
      fn_name = name_expr->symbol;
    else if (name_expr->type == AST_LIST && name_expr->list.count > 0 &&
             name_expr->list.items[0]->type == AST_SYMBOL)
      fn_name = name_expr->list.items[0]->symbol;
    if (fn_name) {
      EnvEntry *e = env_lookup(ctx->cg.env, fn_name);
      if (e && e->kind != ENV_FUNC) {
        free(e->source_text);
        e->source_text = source_copy;
        source_copy = NULL;
      }
    }
  }
  free(source_copy);

  /* The reader normalizes a value definition with a trailing docstring to
   * (define name value "doc" ...).  Preserve that compiler metadata in the
   * live environment just as module loading does. */
  if (ast && ast->type == AST_LIST && ast->list.count >= 4 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "define") == 0 &&
      ast->list.items[3]->type == AST_STRING && ast->list.items[3]->string) {
    AST *name_expr = ast->list.items[1];
    const char *binding_name =
        name_expr->type == AST_SYMBOL
            ? name_expr->symbol
            : (name_expr->type == AST_LIST && name_expr->list.count > 0 &&
                       name_expr->list.items[0]->type == AST_SYMBOL
                   ? name_expr->list.items[0]->symbol
                   : NULL);
    if (binding_name) {
      EnvEntry *e = env_lookup(ctx->cg.env, binding_name);
      if (e && !e->docstring)
        e->docstring = strdup(ast->list.items[3]->string);
    }
  }

  if (ast && ast->type == AST_LIST && ast->list.count >= 3 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "define") == 0) {
    AST *name_expr = ast->list.items[1];
    const char *binding_name =
        name_expr->type == AST_SYMBOL
            ? name_expr->symbol
            : (name_expr->type == AST_LIST && name_expr->list.count > 0 &&
                       name_expr->list.items[0]->type == AST_SYMBOL
                   ? name_expr->list.items[0]->symbol
                   : NULL);
    if (binding_name) {
      EnvEntry *e = env_lookup(ctx->cg.env, binding_name);
      if (!repl_ensure_host_global(ctx, e)) {
        if (ast)
          ast_free(ast);
        recover_module(ctx);
        fresh_module(ctx, "__repl_recover");
        return false;
      }
      repl_define_value_getter(ctx, e);
    }
  }

  bool definition_or_layout =
      ast_was_layout || (ast && ast->type == AST_LIST && ast->list.count >= 1 &&
                         ast->list.items[0]->type == AST_SYMBOL &&
                         strcmp(ast->list.items[0]->symbol, "define") == 0);

  if (!res.value && !definition_or_layout) {
    if (ctx->cg.error_msg[0])
      repl_set_last_diagnostic(ctx, ctx->cg.error_msg);
    else
      repl_set_last_diagnostic(ctx, "Monad code generation produced no value");
    if (ast)
      ast_free(ast);
    recover_module(ctx);
    fresh_module(ctx, "__repl_recover");
    return false;
  }

  /* Phase 2: emit auto-print */
  bool list_is_rv = false;
  if (res.type && res.type->kind == TYPE_LIST && ast->type == AST_LIST &&
      ast->list.count > 0 && ast->list.items[0]->type == AST_SYMBOL) {
    EnvEntry *ce = env_lookup(ctx->cg.env, ast->list.items[0]->symbol);
    const char *callee = ast->list.items[0]->symbol;
    /* Function-call collection results cross the uniform boxed ABI.
     * Only the three primitive list constructors return raw RuntimeList*.
     * Typeclass methods such as map are often re-exported without a
     * module_name, so module provenance is not a representation proof. */
    if ((strcmp(callee, "list") != 0 && strcmp(callee, "cons") != 0 &&
         strcmp(callee, ".") != 0) ||
        (ce && ce->module_name) || strcmp(callee, "quote") == 0)
      list_is_rv = true;
  }

  ast_free(ast);
  ast = NULL;

  if (!silent && !definition_or_layout && res.type != NULL)
    emit_auto_print(ctx, res.value, res.type, list_is_rv);

  /* Keep the wrapper open for the batch transaction.  Definitions already
   * updated the persistent environment and syntax transformers while the
   * form was compiled; only their execution is deferred to commit. */
  if (ctx->batch_active) {
    ctx->expr_count++;
    return true;
  }

  /* Phase 3: JIT compile + run */
  jmp_buf assert_jmp;
  g_assert_jmp_ptr = &assert_jmp;
  g_in_eval = true;
  volatile bool ran = false;
  if (setjmp(assert_jmp) != 0) {
    g_assert_jmp_ptr = NULL;
    g_in_eval = false;
    rt_interrupted = 0;
    recover_module(ctx);
    return false;
  }
  if (repl_setjmp(g_repl_escape) == 0)
    ran = close_and_run(ctx);
  g_in_eval = false;
  g_assert_jmp_ptr = NULL;
  rt_interrupted = 0;

  if (ran) {
    ctx->expr_count++;
    // Attach source text to layout env entry for (code Layout) reflection
    if (ast_was_layout) {
      EnvEntry *e = env_lookup(ctx->cg.env, layout_name_buf);
      if (e && e->kind == ENV_LAYOUT && !e->source_text)
        e->source_text = strdup(line);
    }
    char next[64];
    snprintf(next, sizeof(next), "__repl_%u", ctx->expr_count);
    fresh_module(ctx, next);
  } else {
    recover_module(ctx);
    fresh_module(ctx, "__repl_recover");
  }
  return ran;
}

bool repl_eval_batch_begin(REPLContext *ctx) {
  if (!ctx || ctx->batch_active)
    return false;
  /* The ordinary REPL keeps one empty next-expression module ready after a
   * successful form.  Replace that staging module with the transaction
   * module instead of making callers know about this implementation detail. */
  recover_module(ctx);
  ctx->batch_active = true;
  ctx->batch_failed = false;
  snprintf(g_wrapper_name, sizeof(g_wrapper_name), WRAPPER_FMT,
           g_wrapper_seq++);
  fresh_module(ctx, "__repl_batch");
  open_wrapper(ctx);
  return true;
}

bool repl_eval_batch_end(REPLContext *ctx, bool commit) {
  if (!ctx || !ctx->batch_active)
    return false;
  ctx->batch_active = false;
  bool ok = commit && !ctx->batch_failed && ctx->cg.module && ctx->cg.builder;
  if (ok) {
    jmp_buf assert_jmp;
    g_assert_jmp_ptr = &assert_jmp;
    g_in_eval = true;
    if (setjmp(assert_jmp) != 0) {
      ok = false;
    } else if (repl_setjmp(g_repl_escape) == 0) {
      ok = close_and_run(ctx);
    } else {
      ok = false;
    }
    g_in_eval = false;
    g_assert_jmp_ptr = NULL;
    rt_interrupted = 0;
  }
  if (!ok)
    recover_module(ctx);
  /* Return to the ordinary one-form state even after an aborted batch. */
  char next[64];
  snprintf(next, sizeof(next), "__repl_%u", ctx->expr_count);
  fresh_module(ctx, next);
  ctx->batch_failed = !ok;
  return ok;
}

const char *repl_last_diagnostic(const REPLContext *ctx) {
  return ctx && ctx->last_diagnostic[0] ? ctx->last_diagnostic : NULL;
}

bool repl_eval_line(REPLContext *ctx, const char *line) {
  return repl_eval_source(ctx, line, "<input>");
}

/// readline completion

/* -------------------------------------------------------------------------
 * repl_completion_generator — readline tab-completion.
 *
 * FIX: The original state machine advanced `cur = cur->next` at the TOP of
 * the function, before the entry was checked.  This caused two bugs:
 *   1. The very first entry in each bucket was skipped (cur started NULL,
 *      was set to buckets[bi] inside the inner loop, then immediately
 *      advanced past it on the next call).
 *   2. When an imported symbol had a NULL or short name, strncmp crashed.
 *
 * New approach: initialize cur = buckets[0] on reset, advance AFTER match,
 * null-check e->name before comparing.
 * ------------------------------------------------------------------------- */
char *repl_completion_generator(const char *text, int state) {
  static size_t bi;
  static EnvEntry *cur;
  static size_t len;
  static int ki;
  static int did_context;

  static const char *kws[] = {
      "Int",         "Float",       "Char",        "String",
      "Hex",         "Bin",         "Oct",         "Bool",
      "define",      "show",        "if",          "for",
      "quote",       "begin",       "set!",        "and",
      "or",          "not",         "import",      "cons",
      "car",         "cdr",         "list",        "append",
      "list-ref",    "list-length", "make-list",   "equal?",
      "list-empty?", "list-copy",   "append!",     "string-length",
      "string-ref",  "string-set!", "make-string", "show-value",
      NULL};

  if (!g_repl_ctx)
    return NULL;
  Env *env = g_repl_ctx->cg.env;
  if (!env)
    return NULL;

  if (!state) {
    bi = 0;
    cur = env->buckets[0]; /* FIX: start at first bucket entry */
    len = strlen(text);
    ki = 0;
    did_context = 0;
  }

  /* Walk env hash table */
  while (bi < env->size) {
    while (cur) {
      EnvEntry *e = cur;
      cur = cur->next; /* advance BEFORE returning so next call is safe */
      if (!e->name)
        continue; /* FIX: null-check */
      if (e->name[0] == '_' && e->name[1] == '_')
        continue;
      if (strncmp(e->name, text, len) == 0)
        return strdup(e->name);
    }
    /* Move to next bucket */
    bi++;
    cur = (bi < env->size) ? env->buckets[bi] : NULL;
  }

  /* Walk static keyword list */
  while (kws[ki]) {
    const char *k = kws[ki++];
    if (strncmp(k, text, len) == 0)
      return strdup(k);
  }
  /* Language-provided reflective value: not an env entry (see codegen.c,
   * infer.c, dep.c special cases), but complete it as a variable just
   * like the *features* env var. */
  if (!did_context) {
    did_context = 1;
    if (strncmp("*context*", text, len) == 0)
      return strdup("*context*");
  }
  return NULL;
}

char **repl_completion(const char *text, int start, int end) {
  (void)start;
  (void)end;
  rl_attempted_completion_over = 1;
  return rl_completion_matches(text, repl_completion_generator);
}

/* -------------------------------------------------------------------------
 * Electric pair mode — mirrors Emacs electric-pair-mode:
 *
 *  Typing ( inserts ()   cursor between them
 *  Typing [ inserts []   cursor between them
 *  Typing { inserts {}   cursor between them
 *  Typing " inserts ""   cursor between them; skip if next char is "
 *
 *  NOTE: ' is intentionally NOT electric — it is the quote shorthand.
 *
 *  Backspace at (|) / [|] / {|} / "|"  deletes the whole pair.
 *  Backspace elsewhere behaves normally.
 *  Both C-h (ASCII 8) and DEL (127 / actual Backspace) are bound.
 * ------------------------------------------------------------------------- */

static int electric_insert_pair(int count, int key) {
  (void)count;
  char close;
  switch (key) {
  case '(':
    close = ')';
    break;
  case '[':
    close = ']';
    break;
  case '{':
    close = '}';
    break;
  case '"':
    close = '"';
    break;
  default:
    rl_insert(1, key);
    return 0;
  }

  /* For ": if next char is already the close, skip over it */
  if (key == '"' && rl_point < rl_end && rl_line_buffer[rl_point] == close) {
    rl_point++;
    return 0;
  }

  rl_insert(1, key);
  rl_insert(1, close);
  rl_point--;
  return 0;
}

static int electric_skip_close(int count, int key) {
  (void)count;
  if (rl_point < rl_end && rl_line_buffer[rl_point] == key) {
    rl_point++;
    return 0;
  }
  return rl_insert(1, key);
}

static int repl_accept_or_continue(int count, int key) {
  (void)count;
  (void)key;

  /* Return in the middle of a buffer is an editing operation: split at
   * point and move the suffix onto an indented continuation.  Completeness
   * only decides whether Return at the end submits the form. */
  if (rl_point < rl_end) {
    int point_line_start = rl_point;
    while (point_line_start > 0 && rl_line_buffer[point_line_start - 1] != '\n')
      point_line_start--;

    int indent = 10;
    if (point_line_start > 0) {
      indent = 0;
      while (point_line_start + indent < rl_point &&
             rl_line_buffer[point_line_start + indent] == ' ')
        indent++;
    }
    int word_end = rl_point;
    while (word_end > point_line_start &&
           isspace((unsigned char)rl_line_buffer[word_end - 1]))
      word_end--;
    int word_start = word_end;
    while (word_start > point_line_start &&
           !isspace((unsigned char)rl_line_buffer[word_start - 1]))
      word_start--;
    if (word_end - word_start == 5 &&
        strncmp(rl_line_buffer + word_start, "where", 5) == 0)
      indent += 2;

    char inserted[128];
    if (indent > (int)sizeof(inserted) - 2)
      indent = (int)sizeof(inserted) - 2;
    inserted[0] = '\n';
    memset(inserted + 1, ' ', (size_t)indent);
    inserted[indent + 1] = '\0';
    rl_insert_text(inserted);
    return 0;
  }

  const char *line_start = strrchr(rl_line_buffer, '\n');
  line_start = line_start ? line_start + 1 : rl_line_buffer;
  bool current_line_blank = true;
  for (const char *p = line_start; *p; p++) {
    if (*p != ' ' && *p != '\t') {
      current_line_blank = false;
      break;
    }
  }
  bool blank_terminator = line_start != rl_line_buffer && current_line_blank;
  WispInputStatus status =
      wisp_classify_input(rl_line_buffer, blank_terminator);

  if (status != WISP_INPUT_INCOMPLETE || blank_terminator) {
    /* Do not retain indentation from the terminating blank line. */
    if (blank_terminator) {
      int new_end = (int)(line_start - rl_line_buffer) - 1;
      rl_delete_text(new_end, rl_end);
      rl_end = rl_point = new_end;
      rl_line_buffer[rl_end] = '\0';
    }
    rl_crlf();
    rl_done = 1;
    return 0;
  }

  /* Readline redisplays an embedded newline at terminal column zero rather
   * than beneath the first input character.  Preserve the current semantic
   * indentation and add one Wisp level after `where`; the first continuation
   * starts below the prompt plus Wisp's normal two-column body indent. */
  int indent = 10;
  if (line_start != rl_line_buffer) {
    indent = 0;
    while (line_start[indent] == ' ')
      indent++;

    const char *end = rl_line_buffer + rl_end;
    while (end > line_start && isspace((unsigned char)end[-1]))
      end--;
    const char *word = end;
    while (word > line_start && !isspace((unsigned char)word[-1]))
      word--;
    if ((size_t)(end - word) == 5 && strncmp(word, "where", 5) == 0)
      indent += 2;
  }

  char continuation[128];
  if (indent > (int)sizeof(continuation) - 2)
    indent = (int)sizeof(continuation) - 2;
  continuation[0] = '\n';
  memset(continuation + 1, ' ', (size_t)indent);
  continuation[indent + 1] = '\0';
  rl_point = rl_end;
  rl_insert_text(continuation);
  return 0;
}

static int repl_previous_logical_line(int count, int key) {
  (void)count;
  (void)key;
  int start = rl_point;
  while (start > 0 && rl_line_buffer[start - 1] != '\n')
    start--;
  if (start == 0)
    return rl_get_previous_history(1, key);
  int column = rl_point - start;
  int previous_end = start - 1;
  int previous_start = previous_end;
  while (previous_start > 0 && rl_line_buffer[previous_start - 1] != '\n')
    previous_start--;
  int previous_length = previous_end - previous_start;
  if (previous_start == 0) {
    column -= 8;
    if (column < 0)
      column = 0;
  }
  rl_point =
      previous_start + (column < previous_length ? column : previous_length);
  return 0;
}

static int repl_next_logical_line(int count, int key) {
  (void)count;
  (void)key;
  int start = rl_point;
  while (start > 0 && rl_line_buffer[start - 1] != '\n')
    start--;
  int column = rl_point - start;
  int end = rl_point;
  while (end < rl_end && rl_line_buffer[end] != '\n')
    end++;
  if (end == rl_end)
    return rl_get_next_history(1, key);
  int next_start = end + 1;
  int next_end = next_start;
  while (next_end < rl_end && rl_line_buffer[next_end] != '\n')
    next_end++;
  int next_length = next_end - next_start;
  if (start == 0)
    column += 8;
  rl_point = next_start + (column < next_length ? column : next_length);
  return 0;
}

static int repl_beginning_of_logical_line(int count, int key) {
  (void)count;
  (void)key;
  int start = rl_point;
  while (start > 0 && rl_line_buffer[start - 1] != '\n')
    start--;
  while (start < rl_end &&
         (rl_line_buffer[start] == ' ' || rl_line_buffer[start] == '\t'))
    start++;
  rl_point = start;
  return 0;
}

static int repl_end_of_logical_line(int count, int key) {
  (void)count;
  (void)key;
  while (rl_point < rl_end && rl_line_buffer[rl_point] != '\n')
    rl_point++;
  return 0;
}

static int repl_beginning_of_input(int count, int key) {
  (void)count;
  (void)key;
  rl_point = 0;
  return 0;
}

static int repl_end_of_input(int count, int key) {
  (void)count;
  (void)key;
  rl_point = rl_end;
  return 0;
}

static int repl_open_line(int count, int key) {
  (void)key;
  if (count < 1)
    count = 1;
  int saved_point = rl_point;
  while (count-- > 0)
    rl_insert_text("\n        ");
  rl_point = saved_point;
  return 0;
}

static int repl_backward_char_protected(int count, int key) {
  (void)key;
  while (count-- > 0 && rl_point > 0) {
    int line_start = rl_point;
    while (line_start > 0 && rl_line_buffer[line_start - 1] != '\n')
      line_start--;
    if (line_start > 0 && rl_point <= line_start + 8)
      rl_point = line_start - 1;
    else
      rl_point--;
  }
  return 0;
}

static int repl_forward_char_protected(int count, int key) {
  (void)key;
  while (count-- > 0 && rl_point < rl_end) {
    if (rl_line_buffer[rl_point] == '\n') {
      int next = rl_point + 1;
      int padding = 0;
      while (next + padding < rl_end && padding < 8 &&
             rl_line_buffer[next + padding] == ' ')
        padding++;
      rl_point = next + padding;
    } else {
      rl_point++;
    }
  }
  return 0;
}

static bool repl_pair_matches(char open, char close) {
  return (open == '(' && close == ')') || (open == '[' && close == ']') ||
         (open == '{' && close == '}');
}

static int repl_forward_pair(int count, int key) {
  (void)key;
  while (count-- > 0) {
    int origin = rl_point;
    while (rl_point < rl_end &&
           isspace((unsigned char)rl_line_buffer[rl_point]))
      rl_point++;
    if (rl_point >= rl_end)
      return 0;

    char open = rl_line_buffer[rl_point];
    if (open != '(' && open != '[' && open != '{') {
      rl_point = origin;
      return 0;
    }

    char stack[256];
    int depth = 0;
    bool in_string = false;
    for (int i = rl_point; i < rl_end; i++) {
      char c = rl_line_buffer[i];
      if (in_string) {
        if (c == '\\')
          i++;
        else if (c == '"')
          in_string = false;
        continue;
      }
      if (c == '"') {
        in_string = true;
        continue;
      }
      if (c == '(' || c == '[' || c == '{') {
        if (depth < (int)sizeof(stack))
          stack[depth++] = c;
      } else if (c == ')' || c == ']' || c == '}') {
        if (depth > 0 && repl_pair_matches(stack[depth - 1], c))
          depth--;
        if (depth == 0) {
          rl_point = i + 1;
          break;
        }
      }
    }
  }
  return 0;
}

static int repl_backward_pair(int count, int key) {
  (void)key;
  while (count-- > 0) {
    int origin = rl_point;
    while (rl_point > 0 && isspace((unsigned char)rl_line_buffer[rl_point - 1]))
      rl_point--;
    if (rl_point <= 0)
      return 0;

    char close = rl_line_buffer[rl_point - 1];
    if (close != ')' && close != ']' && close != '}') {
      rl_point = origin;
      return 0;
    }

    char stack[256];
    int depth = 0;
    for (int i = rl_point - 1; i >= 0; i--) {
      char c = rl_line_buffer[i];
      if (c == ')' || c == ']' || c == '}') {
        if (depth < (int)sizeof(stack))
          stack[depth++] = c;
      } else if (c == '(' || c == '[' || c == '{') {
        if (depth > 0 && repl_pair_matches(c, stack[depth - 1]))
          depth--;
        if (depth == 0) {
          rl_point = i;
          break;
        }
      }
    }
  }
  return 0;
}

static int repl_kill_forward_pair(int count, int key) {
  (void)key;
  int start = rl_point;
  repl_forward_pair(count, key);
  int end = rl_point;
  if (end == start) {
    while (rl_point < rl_end &&
           isspace((unsigned char)rl_line_buffer[rl_point]))
      rl_point++;
    while (rl_point < rl_end &&
           !isspace((unsigned char)rl_line_buffer[rl_point]))
      rl_point++;
    end = rl_point;
  }
  rl_point = start;
  if (end > start)
    return rl_kill_text(start, end);
  return 0;
}

static int electric_backspace(int count, int key) {
  (void)count;
  (void)key;

  int line_start = rl_point;
  while (line_start > 0 && rl_line_buffer[line_start - 1] != '\n')
    line_start--;
  if (line_start > 0 && rl_point == line_start + 8) {
    int previous_end = line_start - 1;
    memmove(rl_line_buffer + previous_end, rl_line_buffer + line_start + 8,
            (size_t)(rl_end - line_start - 7));
    rl_end -= 9; /* newline plus eight protected display spaces */
    rl_point = previous_end;
    return 0;
  }

  if (rl_point > 0 && rl_point < rl_end) {
    char prev = rl_line_buffer[rl_point - 1];
    char next = rl_line_buffer[rl_point];
    int is_pair = (prev == '(' && next == ')') ||
                  (prev == '[' && next == ']') ||
                  (prev == '{' && next == '}') || (prev == '"' && next == '"');
    if (is_pair) {
      int pair_start = rl_point - 1;
      memmove(rl_line_buffer + pair_start, rl_line_buffer + pair_start + 2,
              (size_t)(rl_end - pair_start - 1));
      rl_end -= 2;
      rl_point = pair_start;
      return 0;
    }
  }
  rl_rubout(1, '\b');
  return 0;
}

static void setup_electric_pairs(void) {
  rl_bind_key('(', electric_insert_pair);
  rl_bind_key('[', electric_insert_pair);
  rl_bind_key('{', electric_insert_pair);
  rl_bind_key('"', electric_insert_pair);
  rl_bind_key(')', electric_skip_close);
  rl_bind_key(']', electric_skip_close);
  rl_bind_key('}', electric_skip_close);
  rl_bind_key('\n', repl_accept_or_continue);
  rl_bind_key('\r', repl_accept_or_continue);
  rl_bind_key(16, repl_previous_logical_line);    /* C-p */
  rl_bind_key(14, repl_next_logical_line);        /* C-n */
  rl_bind_key(1, repl_beginning_of_logical_line); /* C-a */
  rl_bind_key(5, repl_end_of_logical_line);       /* C-e */
  rl_bind_key(15, repl_open_line);                /* C-o */
  rl_bind_key(2, repl_backward_char_protected);   /* C-b */
  rl_bind_key(6, repl_forward_char_protected);    /* C-f */
  rl_bind_key_in_map(16, repl_previous_logical_line, emacs_standard_keymap);
  rl_bind_key_in_map(14, repl_next_logical_line, emacs_standard_keymap);
  rl_bind_key_in_map(1, repl_beginning_of_logical_line, emacs_standard_keymap);
  rl_bind_key_in_map(5, repl_end_of_logical_line, emacs_standard_keymap);
  rl_bind_key_in_map(15, repl_open_line, emacs_standard_keymap);
  rl_bind_key_in_map(2, repl_backward_char_protected, emacs_standard_keymap);
  rl_bind_key_in_map(6, repl_forward_char_protected, emacs_standard_keymap);
  rl_bind_key_in_map(16, repl_previous_logical_line, vi_insertion_keymap);
  rl_bind_key_in_map(14, repl_next_logical_line, vi_insertion_keymap);
  rl_bind_key_in_map(1, repl_beginning_of_logical_line, vi_insertion_keymap);
  rl_bind_key_in_map(5, repl_end_of_logical_line, vi_insertion_keymap);
  rl_bind_key_in_map(15, repl_open_line, vi_insertion_keymap);
  rl_bind_key_in_map(2, repl_backward_char_protected, vi_insertion_keymap);
  rl_bind_key_in_map(6, repl_forward_char_protected, vi_insertion_keymap);
  rl_bind_keyseq("\\ep", rl_get_previous_history);    /* M-p */
  rl_bind_keyseq("\\en", rl_get_next_history);        /* M-n */
  rl_bind_keyseq("\\ea", repl_beginning_of_input);    /* M-a */
  rl_bind_keyseq("\\ee", repl_end_of_input);          /* M-e */
  rl_bind_keyseq("\\e\\C-p", repl_backward_pair);     /* C-M-p */
  rl_bind_keyseq("\\e\\C-n", repl_forward_pair);      /* C-M-n */
  rl_bind_keyseq("\\e\\C-k", repl_kill_forward_pair); /* C-M-k */
  /* C-h (ASCII 8) — traditional backspace */
  rl_bind_key('\b', electric_backspace);
  /* DEL (127) — the actual Backspace key on most terminals.
   * rl_bind_key() clips its argument to 0-127 but key 127 sits exactly
   * at the boundary.  Bind both the direct keymap slot and key-sequence
   * spelling because Readline versions differ in which path handles it. */
  rl_bind_key(127, electric_backspace);
  rl_bind_key_in_map(127, electric_backspace, emacs_standard_keymap);
  rl_bind_key_in_map(127, electric_backspace, vi_insertion_keymap);
  rl_bind_keyseq("\\177", electric_backspace); /* \177 = octal 127 = DEL */
  /* Also bind the VT220 / xterm "Backspace sends ^?" sequence */
  rl_bind_keyseq("\\C-?", electric_backspace);
}

static int repl_readline_startup(void) {
  /* Readline may select/reload a keymap while entering readline(). */
  setup_electric_pairs();
  return 0;
}

/* -------------------------------------------------------------------------
 * Colored prompt.
 *
 * On success: "Monad \033[32mλ\033[0m "  (green λ)
 * On error:   "Monad \033[31mλ\033[0m "  (red λ)
 *
 * readline requires RL_PROMPT_START_IGNORE / RL_PROMPT_END_IGNORE wrappers
 * (\001 and \002) around invisible escape sequences so it can measure the
 * visible width correctly.
 * ------------------------------------------------------------------------- */
#define PROMPT_OK                                                              \
  "\001\033[34m\002Monad\001\033[0m\002 \001\033[32m\002λ\001\033[0m\002 "
#define PROMPT_ERROR                                                           \
  "\001\033[34m\002Monad\001\033[0m\002 \001\033[31m\002λ\001\033[0m\002 "
// When under Emacs
#define PROMPT_OK_PLAIN "\033[34mMonad\033[0m \033[32m\xce\xbb\033[0m "
#define PROMPT_ERROR_PLAIN "\033[34mMonad\033[0m \033[31m\xce\xbb\033[0m "

static bool repl_line_is_blank_or_comment(const char *line) {
  const char *p = line;
  while (*p == ' ' || *p == '\t')
    p++;
  return *p == '\0' || *p == ';';
}

#if !defined(_WIN32)
static MonadControlServer *g_repl_control = NULL;

static int repl_control_readline_event(void) {
  if (g_repl_control)
    monad_control_checkpoint(g_repl_control);
  return 0;
}

static bool repl_control_directory(char *path, size_t size) {
  const char *override = getenv("MONAD_RUNTIME_DIR");
  if (override && *override)
    return snprintf(path, size, "%s", override) > 0 && strlen(override) < size;
  const char *xdg = getenv("XDG_RUNTIME_DIR");
  int written = xdg && *xdg ? snprintf(path, size, "%s/monad", xdg)
                            : snprintf(path, size, "/tmp/monad-%llu",
                                       (unsigned long long)getuid());
  return written > 0 && (size_t)written < size;
}

static void repl_print_control_status(const MonadControlStatus *status) {
  printf("pid=%llu start=%llu epoch=%llu state=%s requested=%s\n",
         (unsigned long long)status->pid,
         (unsigned long long)status->start_identity,
         (unsigned long long)status->epoch,
         status->paused ? "paused" : "running",
         status->pause_requested ? "yes" : "no");
  fflush(stdout);
}

static bool repl_attach_restore_running(MonadControlClient *client,
                                        bool restore,
                                        MonadControlStatus *status,
                                        MonadControlError *error) {
  return !restore || monad_control_resume(client, status, error);
}

static bool repl_control_bindings(void *opaque, MonadControlBinding *records,
                                  uint32_t capacity, uint32_t *count,
                                  bool *truncated) {
  REPLContext *ctx = opaque;
  if (!ctx || !ctx->cg.env || !records || !count || !truncated)
    return false;
  *count = 0;
  *truncated = false;
  for (Env *scope = ctx->cg.env; scope; scope = scope->parent) {
    for (size_t bucket = 0; bucket < scope->size; ++bucket) {
      for (EnvEntry *entry = scope->buckets[bucket]; entry;
           entry = entry->next) {
        /* Connected completion mirrors local completion: publish all
         * visible names except private compiler-generated entries. */
        if (!entry->name || (entry->name[0] == '_' && entry->name[1] == '_'))
          continue;
        bool duplicate = false;
        for (uint32_t i = 0; i < *count; ++i)
          if (strcmp(records[i].name, entry->name) == 0)
            duplicate = true;
        if (duplicate)
          continue;
        if (*count == capacity) {
          *truncated = true;
          continue;
        }
        MonadControlBinding *record = &records[(*count)++];
        memset(record, 0, sizeof(*record));
        snprintf(record->name, sizeof(record->name), "%s", entry->name);
        Type *type = entry->type ? entry->type : entry->return_type;
        snprintf(record->type, sizeof(record->type), "%s",
                 type ? type_to_string(type) : "?");
        snprintf(record->doc, sizeof(record->doc), "%s",
                 entry->docstring ? entry->docstring : "");
        switch (entry->kind) {
        case ENV_FUNC:
          record->kind = MONAD_CONTROL_BINDING_FUNCTION;
          break;
        case ENV_LAYOUT:
          record->kind = MONAD_CONTROL_BINDING_TYPE;
          break;
        case ENV_ADT_CTOR:
          record->kind = MONAD_CONTROL_BINDING_CONSTRUCTOR;
          break;
        default:
          record->kind = MONAD_CONTROL_BINDING_VAR;
          break;
        }
      }
    }
  }
  /* Language-provided *context* is not an env entry, but publish it as a
   * variable just like *features* so connected completion mirrors local. */
  {
    bool have_context = false;
    for (uint32_t i = 0; i < *count; ++i)
      if (strcmp(records[i].name, "*context*") == 0)
        have_context = true;
    if (!have_context) {
      if (*count == capacity) {
        *truncated = true;
      } else {
        MonadControlBinding *record = &records[(*count)++];
        memset(record, 0, sizeof(*record));
        snprintf(record->name, sizeof(record->name), "*context*");
        snprintf(record->type, sizeof(record->type), "Set");
        record->doc[0] = '\0';
        record->kind = MONAD_CONTROL_BINDING_VAR;
      }
    }
  }
  for (uint32_t i = 1; i < *count; ++i) {
    MonadControlBinding value = records[i];
    uint32_t j = i;
    while (j && strcmp(records[j - 1].name, value.name) > 0) {
      records[j] = records[j - 1];
      --j;
    }
    records[j] = value;
  }
  return true;
}

static bool repl_control_threads(void *opaque, MonadControlThread *records,
                                 uint32_t capacity, uint32_t *count,
                                 bool *truncated) {
  (void)opaque;
  if (!records || !count || !truncated)
    return false;
  *count = 0;
  *truncated = capacity == 0;
  if (capacity == 0)
    return true;
  records[0].id = 1;
  records[0].paused = true;
  snprintf(records[0].name, sizeof(records[0].name), "repl-main");
  *count = 1;
  return true;
}

static bool repl_control_evaluate(void *opaque, const char *source,
                                  char *output, uint32_t capacity,
                                  uint32_t *length, bool *succeeded) {
  REPLContext *ctx = opaque;
  if (!ctx || !source || !output || !capacity || !length || !succeeded)
    return false;
  FILE *capture = tmpfile();
  if (!capture)
    return false;
  fflush(stdout);
  fflush(stderr);
  int saved_stdout = dup(STDOUT_FILENO), saved_stderr = dup(STDERR_FILENO);
  if (saved_stdout < 0 || saved_stderr < 0 ||
      dup2(fileno(capture), STDOUT_FILENO) < 0 ||
      dup2(fileno(capture), STDERR_FILENO) < 0) {
    if (saved_stdout >= 0)
      close(saved_stdout);
    if (saved_stderr >= 0)
      close(saved_stderr);
    fclose(capture);
    return false;
  }
  *succeeded = repl_eval_line(ctx, source);
  fflush(stdout);
  fflush(stderr);
  bool restored = dup2(saved_stdout, STDOUT_FILENO) >= 0 &&
                  dup2(saved_stderr, STDERR_FILENO) >= 0;
  close(saved_stdout);
  close(saved_stderr);
  if (!restored || fseek(capture, 0, SEEK_SET) != 0) {
    fclose(capture);
    return false;
  }
  size_t read_count = fread(output, 1, capacity, capture);
  fclose(capture);
  *length = (uint32_t)read_count;
  return true;
}

static const char *repl_binding_kind(MonadControlBindingKind kind) {
  switch (kind) {
  case MONAD_CONTROL_BINDING_FUNCTION:
    return "function";
  case MONAD_CONTROL_BINDING_TYPE:
    return "type";
  case MONAD_CONTROL_BINDING_CONSTRUCTOR:
    return "constructor";
  default:
    return "var";
  }
}

static MonadControlBinding
    attach_completion_bindings[MONAD_CONTROL_BINDING_MAX];
static uint32_t attach_completion_count;

static char *attach_completion_generator(const char *text, int state) {
  static uint32_t index;
  static const char *commands[] = {":status", ":threads", ":bindings", ":pause",
                                   ":stop",   ":resume",  ":t",        ":type",
                                   ":detach", NULL};
  if (state == 0)
    index = 0;
  size_t prefix = strlen(text);
  while (index < attach_completion_count + 9) {
    const char *candidate = index < 9
                                ? commands[index]
                                : attach_completion_bindings[index - 9].name;
    ++index;
    if (strncmp(candidate, text, prefix) == 0)
      return strdup(candidate);
  }
  return NULL;
}

static char **attach_completion(const char *text, int start, int end) {
  (void)start;
  (void)end;
  return rl_completion_matches(text, attach_completion_generator);
}

static MonadControlClient *attach_readline_client;
static bool attach_readline_disconnected;
static bool attach_output_line_start = true;
static MonadControlStatus *attach_readline_status;
static const char *attach_readline_source_path;
static int64_t *attach_readline_source_mtime;

static int attach_reload_if_changed(MonadControlClient *client,
                                    MonadControlStatus *status,
                                    const char *source_path,
                                    int64_t *last_mtime, bool interactive);

static void attach_print_program_output(const char *bytes, uint32_t length,
                                        bool interactive) {
  if (!length)
    return;
  if (interactive)
    fputs("\r\033[K", stdout);
  fputs("\033[90m", stdout);
  for (uint32_t i = 0; i < length; ++i) {
    if (attach_output_line_start) {
      fputs("  │ ", stdout);
      attach_output_line_start = false;
    }
    unsigned char byte = (unsigned char)bytes[i];
    if (byte == '\n') {
      putchar('\n');
      attach_output_line_start = true;
    } else if (byte == '\r' || byte == '\t' || byte >= 0x20) {
      putchar(byte);
    }
  }
  fputs("\033[0m", stdout);
  fflush(stdout);
  if (interactive) {
    rl_on_new_line();
    rl_redisplay();
  }
}

static void attach_print_reload_line(const char *line, size_t length) {
  static const char tag[] = "[live reload]";
  if (!line || length < sizeof(tag) - 1 ||
      memcmp(line, tag, sizeof(tag) - 1) != 0) {
    fwrite(line, 1, length, stdout);
    return;
  }

  const char *body = line + sizeof(tag) - 1;
  size_t body_length = length - (sizeof(tag) - 1);
  while (body_length && (*body == ' ' || *body == '\t')) {
    body++;
    body_length--;
  }

  /* The source path is followed by the stable summary separator.  Parse
   * the counts so the line remains useful at a glance while preserving a
   * plain fallback if a future summary grows a different shape. */
  const char *separator = NULL;
  for (size_t i = 0; i + 1 < body_length; ++i) {
    if (body[i] == ':' && body[i + 1] == ' ')
      separator = body + i;
  }
  const char *stats = separator ? separator + 2 : NULL;
  char *changed_end = NULL;
  unsigned long long changed = stats ? strtoull(stats, &changed_end, 10) : 0;
  const char changed_word[] = " changed, ";
  bool counts =
      stats && changed_end &&
      strncmp(changed_end, changed_word, sizeof(changed_word) - 1) == 0;
  char *unchanged_start =
      counts ? changed_end + sizeof(changed_word) - 1 : NULL;
  char *unchanged_end = NULL;
  unsigned long long unchanged =
      counts ? strtoull(unchanged_start, &unchanged_end, 10) : 0;
  const char unchanged_word[] = " unchanged";
  counts =
      counts && unchanged_end &&
      strncmp(unchanged_end, unchanged_word, sizeof(unchanged_word) - 1) == 0;

  if (!counts) {
    fputs("\033[90m╭─\033[0m \033[36m[live reload]\033[0m ", stdout);
    fwrite(body, 1, body_length, stdout);
    fputs("\033[0m", stdout);
    return;
  }

  size_t path_length = (size_t)(separator - body);
  fputs("\033[90m╭─\033[0m \033[36m[live reload]\033[0m ", stdout);
  fputs("\033[34m", stdout);
  fwrite(body, 1, path_length, stdout);
  fputs("\033[0m \033[90m·\033[0m ", stdout);
  printf("\033[32m%llu changed\033[0m \033[90m·\033[0m ", changed);
  printf("\033[90m%llu unchanged\033[0m", unchanged);

  const char *suffix = unchanged_end + sizeof(unchanged_word) - 1;
  size_t suffix_length = (size_t)(body + body_length - suffix);
  while (suffix_length && (*suffix == '\r' || *suffix == '\n'))
    suffix_length--;
  if (suffix_length) {
    fputs(" \033[90m", stdout);
    fwrite(suffix, 1, suffix_length, stdout);
    fputs("\033[0m", stdout);
  }
}

static void attach_print_reload_output(const char *bytes, uint32_t length,
                                       bool interactive) {
  if (!length)
    return;
  if (interactive)
    fputs("\r\033[K", stdout);
  size_t start = 0;
  while (start < length) {
    size_t end = start;
    while (end < length && bytes[end] != '\n')
      end++;
    size_t line_length = end - start;
    attach_print_reload_line(bytes + start, line_length);
    if (end < length)
      putchar('\n');
    start = end < length ? end + 1 : end;
  }
  fflush(stdout);
}

static bool attach_drain_program_output(MonadControlClient *client,
                                        bool interactive) {
  char output[8192];
  for (;;) {
    uint32_t length = 0;
    bool dropped = false;
    MonadControlError ignored = {0};
    if (!monad_control_output(client, output, sizeof(output), &length, &dropped,
                              &ignored))
      return ignored.code == MONAD_CONTROL_BUSY;
    if (dropped) {
      static const char notice[] = "[earlier program output was dropped]\n";
      attach_print_program_output(notice, sizeof(notice) - 1, interactive);
    }
    if (!length)
      return true;
    attach_print_program_output(output, length, interactive);
    if (length < sizeof(output))
      return true;
  }
}

static int attach_readline_event(void) {
  if (attach_readline_client)
    (void)attach_drain_program_output(attach_readline_client, true);
  if (attach_readline_client &&
      monad_control_peer_closed(attach_readline_client)) {
    attach_readline_disconnected = true;
    rl_done = 1;
  } else if (attach_readline_client && attach_readline_status &&
             attach_readline_source_path && attach_readline_source_mtime) {
    int reloaded = attach_reload_if_changed(
        attach_readline_client, attach_readline_status,
        attach_readline_source_path, attach_readline_source_mtime, true);
    if (reloaded > 0) {
      rl_on_new_line();
      rl_redisplay();
    }
  }
  return 0;
}

static void attach_refresh_completions(MonadControlClient *client) {
  bool truncated = false;
  MonadControlError ignored = {0};
  uint32_t count = 0;
  if (monad_control_bindings(client, attach_completion_bindings,
                             MONAD_CONTROL_BINDING_MAX, &count, &truncated,
                             &ignored))
    attach_completion_count = count;
}

static int64_t attach_source_mtime_ns(const char *path) {
  struct stat info;
  if (!path || stat(path, &info) != 0)
    return 0;
#if defined(__APPLE__)
  return (int64_t)info.st_mtimespec.tv_sec * INT64_C(1000000000) +
         info.st_mtimespec.tv_nsec;
#elif defined(_WIN32)
  return (int64_t)info.st_mtime * INT64_C(1000000000);
#else
  return (int64_t)info.st_mtim.tv_sec * INT64_C(1000000000) +
         info.st_mtim.tv_nsec;
#endif
}

static int attach_reload_if_changed(MonadControlClient *client,
                                    MonadControlStatus *status,
                                    const char *source_path,
                                    int64_t *last_mtime, bool interactive) {
  int64_t current = attach_source_mtime_ns(source_path);
  if (!current || current == *last_mtime)
    return 0;

  bool restore_running = !status->paused;
  MonadControlError error = {0};
  if (restore_running && !monad_control_pause(client, status, &error)) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_REPL_CONTROL_REQUEST_FAILED,
                        source_path, 0, 0, 0, 0, error.message);
    return -1;
  }

  char request[MONAD_CONTROL_PATH_MAX + 16];
  snprintf(request, sizeof(request), ":reload %s", source_path);
  char output[4096];
  uint32_t output_length = 0;
  bool succeeded = false;
  bool ok = monad_control_evaluate(client, request, output, sizeof(output),
                                   &output_length, &succeeded, &error);
  if (ok && output_length) {
    attach_print_reload_output(output, output_length, interactive);
    if (output[output_length - 1] != '\n')
      putchar('\n');
  }
  if (!ok)
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_REPL_CONTROL_REQUEST_FAILED,
                        source_path, 0, 0, 0, 0, error.message);
  else if (!succeeded)
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_REPL_LIVE_EVALUATION_FAILED,
                        source_path, 0, 0, 0, 0,
                        "live reload evaluation failed");
  /* Consume this save even when the new source is invalid.  A broken save
   * should produce one useful diagnostic, not a reload storm; the next
   * save gets a fresh attempt. */
  *last_mtime = current;

  if (restore_running && !monad_control_resume(client, status, &error)) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_REPL_CONTROL_RECONNECT_FAILED,
                        source_path, 0, 0, 0, 0, error.message);
    return -1;
  }
  return ok && succeeded ? 1 : -1;
}
#endif

static bool
repl_emit_connect_diagnostic(const MonDiagnosticPolicy *diagnostic_policy,
                             MonDiagnosticId id, const char *message);

int repl_attach(uint64_t pid, const MonDiagnosticPolicy *diagnostic_policy) {
#if defined(_WIN32)
  (void)pid;
  repl_emit_connect_diagnostic(
      diagnostic_policy, MON_DIAG_UNSUPPORTED_COMMAND_PLATFORM,
      "REPL process attachment is not available on Windows");
  return 1;
#else
  char directory[512];
  if (!repl_control_directory(directory, sizeof(directory))) {
    repl_emit_connect_diagnostic(
        diagnostic_policy, MON_DIAG_REPL_CONTROL_DIRECTORY_TOO_LONG,
        "the process-control runtime directory exceeds its supported length");
    return 1;
  }
  MonadControlError error = {0};
  MonadControlClient *client = NULL;
  MonadControlStatus status;
  bool diagnostic_failed = false;
  if (!monad_control_attach(directory, pid, &client, &error)) {
    char message[768];
    snprintf(message, sizeof(message), "cannot attach to process %llu: %s",
             (unsigned long long)pid, error.message);
    repl_emit_connect_diagnostic(diagnostic_policy,
                                 MON_DIAG_REPL_PROCESS_ATTACH_FAILED, message);
    return 1;
  }
  if (!monad_control_pause(client, &status, &error)) {
    char message[768];
    snprintf(message, sizeof(message),
             "cannot pause attached process before inspection: %s",
             error.message);
    repl_emit_connect_diagnostic(diagnostic_policy,
                                 MON_DIAG_REPL_CONTROL_REQUEST_FAILED, message);
    monad_control_detach(client);
    return 1;
  }
  const char *source_path = monad_control_source_path(client);
  int64_t source_mtime = attach_source_mtime_ns(source_path);
  if (source_path && source_mtime) {
    char request[MONAD_CONTROL_PATH_MAX + 24];
    snprintf(request, sizeof(request), ":reload-baseline %s", source_path);
    char output[4096];
    uint32_t output_length = 0;
    bool succeeded = false;
    if (!monad_control_evaluate(client, request, output, sizeof(output),
                                &output_length, &succeeded, &error) ||
        !succeeded) {
      char message[768];
      snprintf(message, sizeof(message), "live reload baseline failed: %s",
               error.message[0] ? error.message : "evaluation failed");
      if (repl_emit_connect_diagnostic(
              diagnostic_policy, MON_DIAG_REPL_LIVE_RELOAD_BASELINE_FAILED,
              message))
        diagnostic_failed = true;
    }
    source_mtime = attach_source_mtime_ns(source_path);
  }
  printf("attached pid=%llu\n", (unsigned long long)pid);
  repl_print_control_status(&status);

  bool interactive = isatty(STDIN_FILENO);
  char prompt[160];
  snprintf(prompt, sizeof(prompt),
           "\001\033[36m\002live[\001\033[35m\002%llu"
           "\001\033[36m\002]\001\033[0m\002 "
           "\001\033[32m\002λ\001\033[0m\002 ",
           (unsigned long long)pid);
  if (interactive) {
    attach_refresh_completions(client);
    rl_readline_name = "monad-connect";
    rl_attempted_completion_function = attach_completion;
    attach_readline_client = client;
    attach_readline_disconnected = false;
    attach_readline_status = &status;
    attach_readline_source_path = source_path;
    attach_readline_source_mtime = &source_mtime;
    rl_event_hook = attach_readline_event;
  }
  attach_output_line_start = true;
  (void)attach_drain_program_output(client, false);
  char line_buffer[4096];
  char *line = NULL;
  bool target_exited = false;
  for (;;) {
    if (source_path)
      (void)attach_reload_if_changed(client, &status, source_path,
                                     &source_mtime, interactive);
    if (interactive) {
      line = readline(prompt);
      if (attach_readline_disconnected) {
        free(line);
        line = NULL;
        target_exited = true;
        break;
      }
    } else {
      for (;;) {
        struct pollfd input = {STDIN_FILENO, POLLIN | POLLHUP, 0};
        int ready = poll(&input, 1, 100);
        if (ready < 0 && errno == EINTR)
          continue;
        if (monad_control_peer_closed(client)) {
          target_exited = true;
          break;
        }
        if (source_path)
          (void)attach_reload_if_changed(client, &status, source_path,
                                         &source_mtime, false);
        (void)attach_drain_program_output(client, false);
        if (ready > 0)
          break;
        if (ready < 0)
          break;
      }
      if (target_exited)
        break;
      line = fgets(line_buffer, sizeof(line_buffer), stdin);
    }
    if (!line)
      break;
    if (interactive && *line)
      add_history(line);
    line[strcspn(line, "\r\n")] = 0;
    if (!*line) {
      if (interactive)
        free(line);
      continue;
    }
    if (strcmp(line, ":detach") == 0 || strcmp(line, "detach") == 0) {
      printf("detached\n");
      if (interactive)
        free(line);
      break;
    }
    bool explicit_control =
        strcmp(line, ":status") == 0 || strcmp(line, "status") == 0 ||
        strcmp(line, ":pause") == 0 || strcmp(line, "pause") == 0 ||
        strcmp(line, ":stop") == 0 || strcmp(line, "stop") == 0 ||
        strcmp(line, ":resume") == 0 || strcmp(line, "resume") == 0;
    bool restore_running = !explicit_control && !status.paused;
    if (restore_running && !monad_control_pause(client, &status, &error)) {
      char message[768];
      snprintf(message, sizeof(message),
               "cannot pause target before live evaluation: %s", error.message);
      repl_emit_connect_diagnostic(
          diagnostic_policy, MON_DIAG_REPL_CONTROL_REQUEST_FAILED, message);
      if (interactive)
        free(line);
      break;
    }
    bool ok;
    if (strcmp(line, ":status") == 0 || strcmp(line, "status") == 0)
      ok = monad_control_status(client, &status, &error);
    else if (strcmp(line, ":pause") == 0 || strcmp(line, "pause") == 0 ||
             strcmp(line, ":stop") == 0 || strcmp(line, "stop") == 0)
      ok = monad_control_pause(client, &status, &error);
    else if (strcmp(line, ":resume") == 0 || strcmp(line, "resume") == 0)
      ok = monad_control_resume(client, &status, &error);
    else if (strcmp(line, ":threads") == 0 || strcmp(line, "threads") == 0) {
      MonadControlThread records[32];
      uint32_t count = 0;
      bool truncated = false;
      ok = monad_control_threads(client, records, 32, &count, &truncated,
                                 &error);
      if (ok)
        for (uint32_t i = 0; i < count; ++i)
          printf("thread %llu %s %s\n", (unsigned long long)records[i].id,
                 records[i].paused ? "paused" : "running", records[i].name);
      if (ok && truncated)
        printf("threads truncated\n");
      if (ok) {
        ok = repl_attach_restore_running(client, restore_running, &status,
                                         &error);
      }
      if (ok) {
        fflush(stdout);
        if (interactive)
          free(line);
        continue;
      }
    } else if (strcmp(line, ":bindings") == 0 ||
               strcmp(line, "bindings") == 0) {
      MonadControlBinding *records =
          calloc(MONAD_CONTROL_BINDING_MAX, sizeof(*records));
      uint32_t count = 0;
      bool truncated = false;
      ok = records &&
           monad_control_bindings(client, records, MONAD_CONTROL_BINDING_MAX,
                                  &count, &truncated, &error);
      if (ok)
        for (uint32_t i = 0; i < count; ++i)
          printf("binding %s %s %s%s%s\n", records[i].name,
                 repl_binding_kind(records[i].kind), records[i].type,
                 records[i].doc[0] ? "\t" : "", records[i].doc);
      free(records);
      if (ok && truncated)
        printf("bindings truncated\n");
      if (ok) {
        ok = repl_attach_restore_running(client, restore_running, &status,
                                         &error);
      }
      if (ok) {
        fflush(stdout);
        if (interactive)
          free(line);
        continue;
      }
    } else {
      char output[4096];
      uint32_t output_length = 0;
      bool succeeded = false;
      ok = monad_control_evaluate(client, line, output, sizeof(output),
                                  &output_length, &succeeded, &error);
      if (ok) {
        if (output_length) {
          fwrite(output, 1, output_length, stdout);
          if (output[output_length - 1] != '\n')
            putchar('\n');
        }
        fflush(stdout);
        if (!succeeded) {
          if (repl_emit_connect_diagnostic(
                  diagnostic_policy, MON_DIAG_REPL_LIVE_EVALUATION_FAILED,
                  "the connected process rejected the live evaluation"))
            diagnostic_failed = true;
        }
        if (succeeded)
          attach_refresh_completions(client);
        ok = repl_attach_restore_running(client, restore_running, &status,
                                         &error);
        if (!ok) {
          char message[768];
          snprintf(message, sizeof(message),
                   "cannot resume target after live evaluation: %s",
                   error.message);
          repl_emit_connect_diagnostic(
              diagnostic_policy, MON_DIAG_REPL_CONTROL_REQUEST_FAILED, message);
          if (interactive)
            free(line);
          monad_control_detach(client);
          return 1;
        }
        if (interactive)
          free(line);
        continue;
      }
      if (error.code == MONAD_CONTROL_BUSY) {
        (void)repl_attach_restore_running(client, restore_running, &status,
                                          &error);
        if (repl_emit_connect_diagnostic(
                diagnostic_policy, MON_DIAG_REPL_LIVE_EVALUATOR_UNAVAILABLE,
                "this target does not yet publish a live evaluator; control "
                "commands remain available"))
          diagnostic_failed = true;
        if (interactive)
          free(line);
        continue;
      }
      if (error.code == MONAD_CONTROL_PROTOCOL) {
        (void)repl_attach_restore_running(client, restore_running, &status,
                                          &error);
        if (repl_emit_connect_diagnostic(
                diagnostic_policy, MON_DIAG_REPL_CONTROL_PROTOCOL_OUTDATED,
                "target uses an older control protocol; rebuild and restart "
                "it to enable live evaluation"))
          diagnostic_failed = true;
        monad_control_detach(client);
        client = NULL;
        if (!monad_control_attach(directory, pid, &client, &error) ||
            !monad_control_pause(client, &status, &error)) {
          char message[768];
          snprintf(message, sizeof(message), "control reconnect failed: %s",
                   error.message);
          repl_emit_connect_diagnostic(diagnostic_policy,
                                       MON_DIAG_REPL_CONTROL_RECONNECT_FAILED,
                                       message);
          if (interactive)
            free(line);
          if (interactive) {
            rl_event_hook = NULL;
            attach_readline_client = NULL;
            attach_readline_disconnected = false;
            attach_readline_status = NULL;
            attach_readline_source_path = NULL;
            attach_readline_source_mtime = NULL;
          }
          monad_control_detach(client);
          return 1;
        }
        if (interactive)
          attach_readline_client = client;
        if (interactive)
          free(line);
        continue;
      }
    }
    if (!ok) {
      (void)repl_attach_restore_running(client, restore_running, &status,
                                        &error);
      char message[768];
      snprintf(message, sizeof(message), "process-control request failed: %s",
               error.message);
      repl_emit_connect_diagnostic(
          diagnostic_policy, MON_DIAG_REPL_CONTROL_REQUEST_FAILED, message);
      if (interactive)
        free(line);
      if (interactive) {
        rl_event_hook = NULL;
        attach_readline_client = NULL;
        attach_readline_disconnected = false;
        attach_readline_status = NULL;
        attach_readline_source_path = NULL;
        attach_readline_source_mtime = NULL;
      }
      monad_control_detach(client);
      return 1;
    }
    repl_print_control_status(&status);
    if (interactive)
      free(line);
  }
  if (interactive) {
    rl_event_hook = NULL;
    attach_readline_client = NULL;
    attach_readline_disconnected = false;
    attach_readline_status = NULL;
    attach_readline_source_path = NULL;
    attach_readline_source_mtime = NULL;
  }
  if (target_exited) {
    if (repl_emit_connect_diagnostic(diagnostic_policy,
                                     MON_DIAG_REPL_TARGET_EXITED,
                                     "target process exited; detached"))
      diagnostic_failed = true;
    fflush(stderr);
  }
  monad_control_detach(client);
  return diagnostic_failed ? 1 : 0;
#endif
}

static void repl_normalize_process_name(const char *source, char *normalized,
                                        size_t capacity) {
  size_t used = 0;
  for (const unsigned char *p = (const unsigned char *)source;
       *p && used + 1 < capacity; ++p)
    if (isalnum(*p))
      normalized[used++] = (char)tolower(*p);
  normalized[used] = 0;
}

static bool
repl_emit_connect_diagnostic(const MonDiagnosticPolicy *diagnostic_policy,
                             MonDiagnosticId id, const char *message) {
  MonDiagnosticPolicy default_policy;
  if (!diagnostic_policy) {
    mon_diag_policy_init(&default_policy);
    diagnostic_policy = &default_policy;
  }
  return mon_diag_emit(stderr, diagnostic_policy, id, NULL, 0, 0, 0, 0,
                       message);
}

int repl_connect(const char *target,
                 const MonDiagnosticPolicy *diagnostic_policy) {
  if (!target || !*target) {
    repl_emit_connect_diagnostic(diagnostic_policy,
                                 MON_DIAG_MISSING_OPTION_ARGUMENT,
                                 "connect requires a PID or process name");
    return 1;
  }
  char *end = NULL;
  errno = 0;
  unsigned long long numeric = strtoull(target, &end, 10);
  if (!errno && end && !*end && numeric > 0)
    return repl_attach((uint64_t)numeric, diagnostic_policy);

#if defined(_WIN32) || !defined(__linux__)
  repl_emit_connect_diagnostic(
      diagnostic_policy, MON_DIAG_UNSUPPORTED_COMMAND_PLATFORM,
      "process-name connection is currently supported on Linux");
  return 1;
#else
  char directory[512];
  if (!repl_control_directory(directory, sizeof(directory))) {
    repl_emit_connect_diagnostic(
        diagnostic_policy, MON_DIAG_REPL_CONTROL_DIRECTORY_TOO_LONG,
        "the process-control runtime directory exceeds its supported length");
    return 1;
  }
  DIR *records = opendir(directory);
  if (!records) {
    char message[768];
    snprintf(message, sizeof(message),
             "cannot read process-control runtime directory '%s': %s",
             directory, strerror(errno));
    repl_emit_connect_diagnostic(diagnostic_policy,
                                 MON_DIAG_REPL_CONTROL_DIRECTORY_OPEN_FAILED,
                                 message);
    return 1;
  }
  uint64_t matches[32];
  size_t match_count = 0;
  char normalized_target[512];
  repl_normalize_process_name(target, normalized_target,
                              sizeof(normalized_target));
  struct dirent *entry;
  while ((entry = readdir(records)) != NULL) {
    size_t length = strlen(entry->d_name);
    if (length < 5 || strcmp(entry->d_name + length - 4, ".ctl") != 0)
      continue;
    char *pid_end = NULL;
    unsigned long long pid = strtoull(entry->d_name, &pid_end, 10);
    if (!pid || !pid_end || strcmp(pid_end, ".ctl") != 0)
      continue;
    char proc_path[64], name[512];
    bool matched = false;
    snprintf(proc_path, sizeof(proc_path), "/proc/%llu/exe", pid);
    ssize_t name_length = readlink(proc_path, name, sizeof(name) - 1);
    if (name_length > 0) {
      name[name_length] = 0;
      const char *base = strrchr(name, '/');
      base = base ? base + 1 : name;
      char normalized_name[512];
      repl_normalize_process_name(base, normalized_name,
                                  sizeof(normalized_name));
      matched = strcmp(base, target) == 0 ||
                (normalized_target[0] &&
                 strcmp(normalized_name, normalized_target) == 0);
    }
    if (!matched) {
      snprintf(proc_path, sizeof(proc_path), "/proc/%llu/comm", pid);
      FILE *comm = fopen(proc_path, "r");
      if (comm) {
        if (fgets(name, sizeof(name), comm)) {
          name[strcspn(name, "\r\n")] = 0;
          char normalized_name[512];
          repl_normalize_process_name(name, normalized_name,
                                      sizeof(normalized_name));
          matched = strcmp(name, target) == 0 ||
                    (normalized_target[0] &&
                     strcmp(normalized_name, normalized_target) == 0);
        }
        fclose(comm);
      }
    }
    if (matched && match_count < sizeof(matches) / sizeof(matches[0]))
      matches[match_count++] = (uint64_t)pid;
  }
  closedir(records);
  if (match_count == 0) {
    char message[512];
    snprintf(message, sizeof(message),
             "no live Monad process matches the requested name '%s'", target);
    repl_emit_connect_diagnostic(diagnostic_policy,
                                 MON_DIAG_REPL_PROCESS_NAME_NOT_FOUND, message);
    return 1;
  }
  if (match_count > 1) {
    char message[1024];
    int written =
        snprintf(message, sizeof(message),
                 "process name '%s' is ambiguous; matching PIDs:", target);
    size_t used = written < 0                          ? 0
                  : (size_t)written >= sizeof(message) ? sizeof(message) - 1
                                                       : (size_t)written;
    for (size_t i = 0; i < match_count && used < sizeof(message) - 1; ++i) {
      written = snprintf(message + used, sizeof(message) - used, " %llu",
                         (unsigned long long)matches[i]);
      if (written < 0 || (size_t)written >= sizeof(message) - used)
        break;
      used += (size_t)written;
    }
    repl_emit_connect_diagnostic(diagnostic_policy,
                                 MON_DIAG_REPL_PROCESS_NAME_AMBIGUOUS, message);
    return 1;
  }
  return repl_attach(matches[0], diagnostic_policy);
#endif
}

typedef struct {
  REPLContext *ctx;
  const MonDiagnosticPolicy *diagnostic_policy;
  bool initialized;
  bool tui_module_attempted;
#if !defined(_WIN32)
  MonadControlServer *control;
#endif
} ReplRunState;

static bool repl_run_import_tui_module(REPLContext *ctx) {
  static const char source[] = "import Tui";
  ASTList imports = wisp_parse_all(source, "<repl-tui-config>");
  bool imported =
      imports.count == 1 && handle_import(ctx, imports.exprs[0], false);
  for (size_t i = 0; i < imports.count; ++i)
    ast_free(imports.exprs[i]);
  free(imports.exprs);
  if (!imported)
    fputs("error: unable to load Monad TUI configuration module Tui\n", stderr);
  return imported;
}

static void repl_run_load_tui_module(ReplRunState *state) {
  if (!state || !state->ctx || state->tui_module_attempted)
    return;
  state->tui_module_attempted = true;
  (void)repl_run_import_tui_module(state->ctx);
}

static void repl_run_initialize(void *opaque) {
  ReplRunState *state = opaque;
  if (!state || !state->ctx)
    return;
  if (!state->initialized) {
    repl_init_internal(state->ctx, true, state->diagnostic_policy, false);
    state->initialized = true;
    repl_seed_wisp_arities(state->ctx);
#if !defined(_WIN32)
    char control_directory[512];
    MonadControlError control_error = {0};
    if (repl_control_directory(control_directory, sizeof(control_directory))) {
      MonadControlConfig control_config;
      monad_control_config_init(&control_config);
      control_config.runtime_directory = control_directory;
      control_config.bindings_provider = repl_control_bindings;
      control_config.threads_provider = repl_control_threads;
      control_config.evaluate_provider = repl_control_evaluate;
      control_config.inspection_context = state->ctx;
      if (!monad_control_server_start(&control_config, &state->control,
                                      &control_error))
        repl_emit_connect_diagnostic(state->diagnostic_policy,
                                     MON_DIAG_REPL_LIVE_EVALUATOR_UNAVAILABLE,
                                     control_error.message);
      else
        g_repl_control = state->control;
    }
#endif
  }
  g_repl_ctx = state->ctx;
  if (g_repl_tui_mode)
    repl_run_load_tui_module(state);
}

static bool repl_run_evaluate(void *opaque, const char *source,
                              bool source_unit, bool *interrupted) {
  ReplRunState *state = opaque;
  bool succeeded = source_unit ? repl_eval_source_unit(state->ctx, source)
                               : repl_eval_line(state->ctx, source);
  *interrupted = g_interrupted != 0 || rt_interrupted != 0;
  if (*interrupted) {
    g_interrupted = 0;
    rt_interrupted = 0;
  }
  return succeeded;
}

static void repl_run_idle(void *opaque) {
#if !defined(_WIN32)
  ReplRunState *state = opaque;
  if (state->control)
    monad_control_checkpoint(state->control);
#else
  (void)opaque;
#endif
}

static bool repl_tui_read_color(REPLContext *ctx, const char *name,
                                uint32_t *color) {
  const void *address = NULL;
  size_t size = 0;
  int kind = 0;
  if (!color ||
      !repl_binding_runtime_scalar(ctx, name, &address, &size, &kind) ||
      !address || size == 0)
    return false;
  uint64_t raw = 0;
  size_t copy_size = size < sizeof(raw) ? size : sizeof(raw);
  memcpy(&raw, address, copy_size);
  if ((int64_t)raw < 0 || raw > 0xFFFFFFu)
    return false;
  *color = (uint32_t)raw;
  return true;
}

static bool repl_tui_read_list(REPLContext *ctx, const char *name,
                               RuntimeList **list) {
  EnvEntry *entry = ctx && ctx->cg.env ? env_lookup(ctx->cg.env, name) : NULL;
  if (!entry || entry->kind != ENV_VAR || !entry->type ||
      (entry->type->kind != TYPE_LIST && entry->type->kind != TYPE_COLL) ||
      !list)
    return false;
  const void *address = NULL;
  size_t size = 0;
  if (!repl_binding_global_address(ctx, entry, &address, &size) ||
      size < sizeof(*list))
    return false;
  RuntimeValue *stored = NULL;
  memcpy(&stored, address, sizeof(stored));
  if (!stored)
    return false;
  if (stored->type == RT_LIST) {
    *list = stored->data.list_val;
  } else if (entry->type->kind == TYPE_LIST) {
    *list = (RuntimeList *)stored;
  } else {
    return false;
  }
  return *list != NULL;
}

static bool repl_tui_copy_string(RuntimeValue *value, char *destination,
                                 size_t capacity) {
  if (!value || value->type != RT_STRING || !value->data.string_val ||
      !capacity)
    return false;
  snprintf(destination, capacity, "%s", value->data.string_val);
  return destination[0] != '\0';
}

static void repl_tui_read_pairs(REPLContext *ctx, const char *name,
                                bool key_bindings, ReplTuiConfig *config) {
  RuntimeList *list = NULL;
  if (!repl_tui_read_list(ctx, name, &list))
    return;

  if (key_bindings)
    config->key_binding_count = 0;
  else
    config->command_count = 0;
  size_t limit =
      key_bindings ? REPL_TUI_KEY_BINDING_LIMIT : REPL_TUI_COMMAND_LIMIT;
  for (size_t index = 0; index < limit; ++index) {
    RuntimeValue *pair = rt_list_nth(list, (int64_t)index);
    if (!pair || pair->type == RT_NIL)
      break;
    if (pair->type != RT_LIST)
      continue;
    RuntimeValue *key = rt_list_nth(pair->data.list_val, 0);
    RuntimeValue *action = rt_list_nth(pair->data.list_val, 1);
    if (!key || !action || key->type != RT_STRING || action->type != RT_STRING)
      continue;

    if (key_bindings) {
      ReplTuiKeyBinding *binding =
          &config->key_bindings[config->key_binding_count];
      if (!repl_tui_copy_string(key, binding->sequence,
                                sizeof(binding->sequence)) ||
          !repl_tui_copy_string(action, binding->action,
                                sizeof(binding->action)))
        continue;
      config->key_binding_count++;
    } else {
      ReplTuiCommand *command = &config->commands[config->command_count];
      if (!repl_tui_copy_string(key, command->label, sizeof(command->label)) ||
          !repl_tui_copy_string(action, command->action,
                                sizeof(command->action)))
        continue;
      config->command_count++;
    }
  }
}

static void repl_run_tui_configure(void *opaque, ReplTuiConfig *config) {
  ReplRunState *state = opaque;
  if (!state || !state->ctx || !config)
    return;
  static const struct {
    ReplTuiStyle style;
    const char *foreground;
    const char *background;
  } styles[] = {
      {REPL_TUI_STYLE_DEFAULT, "tui-style-default-foreground",
       "tui-style-default-background"},
      {REPL_TUI_STYLE_PROMPT, "tui-style-prompt-foreground",
       "tui-style-prompt-background"},
      {REPL_TUI_STYLE_OUTPUT, "tui-style-output-foreground",
       "tui-style-output-background"},
      {REPL_TUI_STYLE_STATUS, "tui-style-status-foreground",
       "tui-style-status-background"},
      {REPL_TUI_STYLE_STATUS_DIM, "tui-style-status-dim-foreground",
       "tui-style-status-dim-background"},
      {REPL_TUI_STYLE_STATUS_TEXT, "tui-style-status-text-foreground",
       "tui-style-status-text-background"},
      {REPL_TUI_STYLE_STATUS_ACCENT, "tui-style-status-accent-foreground",
       "tui-style-status-accent-background"},
      {REPL_TUI_STYLE_STATUS_GOOD, "tui-style-status-good-foreground",
       "tui-style-status-good-background"},
      {REPL_TUI_STYLE_STATUS_GIT, "tui-style-status-git-foreground",
       "tui-style-status-git-background"},
      {REPL_TUI_STYLE_STATUS_WARNING, "tui-style-status-warning-foreground",
       "tui-style-status-warning-background"},
      {REPL_TUI_STYLE_STATUS_ICON, "tui-style-status-icon-foreground",
       "tui-style-status-icon-background"},
      {REPL_TUI_STYLE_MENU_BORDER, "tui-style-menu-border-foreground",
       "tui-style-menu-border-background"},
      {REPL_TUI_STYLE_MENU_HEADER, "tui-style-menu-header-foreground",
       "tui-style-menu-header-background"},
      {REPL_TUI_STYLE_MENU_ITEM, "tui-style-menu-item-foreground",
       "tui-style-menu-item-background"},
      {REPL_TUI_STYLE_MENU_SELECTED, "tui-style-menu-selected-foreground",
       "tui-style-menu-selected-background"},
      {REPL_TUI_STYLE_MENU_CHECKED, "tui-style-menu-checked-foreground",
       "tui-style-menu-checked-background"},
  };
  for (size_t i = 0; i < sizeof(styles) / sizeof(styles[0]); ++i) {
    uint32_t color;
    if (repl_tui_read_color(state->ctx, styles[i].foreground, &color))
      config->foreground[styles[i].style] = color;
    if (repl_tui_read_color(state->ctx, styles[i].background, &color))
      config->background[styles[i].style] = color;
  }
  repl_tui_read_pairs(state->ctx, "tui-palette-commands", false, config);
  repl_tui_read_pairs(state->ctx, "tui-global-keymap", true, config);
}

int repl_run(const MonDiagnosticPolicy *diagnostic_policy, bool force_readline,
             bool force_tui) {
  REPLContext ctx;
  ReplRunState run_state = {.ctx = &ctx,
                            .diagnostic_policy = diagnostic_policy};
  const volatile bool readline_requested = force_readline;
  /* Emacs runs the process with INSIDE_EMACS set, or with TERM=dumb.
   * In both cases readline is useless (no terminal, no electric pairs)
   * and — crucially — it reads one line at a time via the pty, which
   * breaks multiline input.  Use the plain accumulation loop instead. */
  bool stdin_is_terminal = isatty(STDIN_FILENO);
  bool readline_capable =
      stdin_is_terminal && !getenv("INSIDE_EMACS") &&
      !(getenv("TERM") && strcmp(getenv("TERM"), "dumb") == 0);
  bool show_prompt = !(getenv("MONAD_NO_PROMPT") &&
                       strcmp(getenv("MONAD_NO_PROMPT"), "0") != 0);
  bool terminal_ui_capable = readline_capable && isatty(STDOUT_FILENO);
  if (force_tui && (!terminal_ui_capable || readline_requested)) {
    fputs("monad tui requires an interactive ANSI terminal\n", stderr);
    return 1;
  }
  bool use_tui =
      terminal_ui_capable && (show_prompt || force_tui) && !readline_requested;
  bool use_readline = readline_capable;
  bool initialized = false;

  /* Source-unit burst detection polls the descriptor after each physical
   * line.  Disable stdio read-ahead for pipes so bytes already buffered by
   * fgets cannot become invisible to that readiness check. */
  if (!stdin_is_terminal)
    setvbuf(stdin, NULL, _IONBF, 0);

  if (use_tui) {
    g_repl_tui_mode = 1;
    ReplTuiResult tui_result =
        repl_tui_run(&run_state, repl_run_initialize, repl_run_evaluate,
                     repl_run_idle, repl_run_tui_configure);
    g_repl_tui_mode = 0;
    if (tui_result == REPL_TUI_EXIT) {
#if !defined(_WIN32)
      g_repl_control = NULL;
      monad_control_server_stop(run_state.control);
#endif
      repl_dispose(&ctx);
      return 0;
    }
    if (tui_result == REPL_TUI_TO_READLINE) {
      initialized = true;
      use_readline = true;
    } else {
      if (force_tui) {
        fputs("monad tui could not initialize its terminal interface\n",
              stderr);
        return 1;
      }
      use_readline = readline_capable;
    }
  }

  if (!initialized)
    repl_run_initialize(&run_state);

  if (use_readline) {
    /* Force inputrc/keymap initialization before installing application
     * bindings; otherwise the first readline() call can overwrite them. */
    rl_readline_name = "monad";
    rl_initialize();
    rl_attempted_completion_function = repl_completion;
#if !defined(_WIN32)
    rl_event_hook = repl_control_readline_event;
#endif
    setup_electric_pairs();
    rl_startup_hook = repl_readline_startup;
  }

  /* Readline needs \001/\002 wrappers around invisible escape sequences
   * so it can measure the visible prompt width correctly.  Emacs (and
   * plain pipes) must never see those control characters.              */
  const char *prompt_ok = use_readline ? PROMPT_OK : PROMPT_OK_PLAIN;
  const char *prompt_error = use_readline ? PROMPT_ERROR : PROMPT_ERROR_PLAIN;
  const char *prompt = prompt_ok;

  char accum[65536];
  int accum_len = 0;
  bool multiline = false;
  bool source_unit_mode = false;

  char *line;
  while (1) {
#if !defined(_WIN32)
    if (run_state.control)
      monad_control_checkpoint(run_state.control);
#endif
    bool readline_submission = false;
    if (use_readline) {
      if (repl_setjmp(g_repl_input_escape) != 0) {
        g_input_escape_armed = 0;
        g_interrupted = 0;
        rt_interrupted = 0;
        accum_len = 0;
        accum[0] = '\0';
        multiline = false;
        prompt = prompt_error;
        rl_free_line_state();
        rl_cleanup_after_signal();
        continue;
      }
      g_input_escape_armed = 1;
      line = readline(multiline ? "" : prompt);
      readline_submission = true;
      g_input_escape_armed = 0;
      if (!line)
        break;
    } else {
      /* Print prompt only at the start of a new expression */
      if (show_prompt && !multiline) {
        fprintf(stdout, "%s", prompt);
        fflush(stdout);
      }

      char buf[4096];
#if !defined(_WIN32)
      if (run_state.control) {
        for (;;) {
          struct pollfd input = {STDIN_FILENO, POLLIN | POLLHUP, 0};
          int ready = poll(&input, 1, 100);
          if (ready < 0 && errno == EINTR)
            continue;
          if (ready != 0)
            break;
          monad_control_checkpoint(run_state.control);
        }
      }
#endif
      if (!fgets(buf, sizeof(buf), stdin))
        break;
      size_t n = strlen(buf);
      if (n > 0 && buf[n - 1] == '\n')
        buf[--n] = '\0';
      line = strdup(buf);
    }

    /* SIGINT while readline is collecting a continuation cancels the
     * entire pending form immediately.  Do not let the empty line that
     * readline returns inherit multiline state or contaminate the next
     * expression. */
    if (g_interrupted) {
      g_interrupted = 0;
      rt_interrupted = 0;
      free(line);
      accum_len = 0;
      accum[0] = '\0';
      multiline = false;
      prompt = prompt_error;
      if (use_readline) {
        rl_free_line_state();
        rl_cleanup_after_signal();
      }
      continue;
    }

    if (readline_submission && !source_unit_mode && accum_len == 0 &&
        !multiline) {
      const char *command = line;
      while (*command && isspace((unsigned char)*command))
        command++;
      const char *command_end = command + strlen(command);
      while (command_end > command && isspace((unsigned char)command_end[-1]))
        command_end--;
      if (command_end - command == 4 && memcmp(command, ":tui", 4) == 0) {
        free(line);
        if (!terminal_ui_capable) {
          fputs(":tui requires an interactive ANSI terminal\n", stderr);
          continue;
        }
        g_repl_tui_mode = 1;
        repl_run_load_tui_module(&run_state);
        ReplTuiResult tui_result =
            repl_tui_run(&run_state, repl_run_initialize, repl_run_evaluate,
                         repl_run_idle, repl_run_tui_configure);
        g_repl_tui_mode = 0;
        if (tui_result == REPL_TUI_EXIT)
          break;
        if (tui_result == REPL_TUI_UNAVAILABLE)
          fputs("monad tui could not initialize its terminal interface\n",
                stderr);
        prompt = prompt_ok;
        continue;
      }
    }

    if (!source_unit_mode && accum_len == 0 && strncmp(line, ";;;", 3) == 0 &&
        strstr(line, "---"))
      source_unit_mode = true;

    bool line_blank = repl_line_is_blank_or_comment(line);
    bool blank_terminator = readline_submission || (multiline && line_blank);

    /* Skip blank lines when not mid-expression */
    if (!source_unit_mode && !multiline && line_blank) {
      free(line);
      continue;
    }

    int len = strlen(line);
    if (accum_len + len + 2 < (int)sizeof(accum)) {
      if (accum_len > 0)
        accum[accum_len++] = '\n';
      memcpy(accum + accum_len, line, len);
      accum_len += len;
      accum[accum_len] = '\0';
    }

    free(line);

#if !defined(_WIN32)
    if (source_unit_mode) {
      struct pollfd pending = {STDIN_FILENO, POLLIN | POLLHUP, 0};
      int ready;
      do {
        ready = poll(&pending, 1, 100);
      } while (ready < 0 && errno == EINTR);
      if (ready > 0 && (pending.revents & POLLIN))
        continue;
      bool ok = repl_eval_source_unit(&ctx, accum);
      prompt = ok ? prompt_ok : prompt_error;
      accum_len = 0;
      accum[0] = '\0';
      multiline = false;
      source_unit_mode = false;
      continue;
    }
#endif

    WispInputStatus input_status = wisp_classify_input(accum, blank_terminator);
    if (input_status == WISP_INPUT_INCOMPLETE) {
      multiline = true;
      continue;
    }

    /* Invalid input is deliberately sent through the real parser below:
     * classification decides only whether to wait, while the parser owns
     * the canonical source-located diagnostic. */
    multiline = false;

    if (*accum) {
      if (use_readline)
        add_history(accum);
      bool ok = repl_eval_line(&ctx, accum);
      if (g_interrupted) {
        g_interrupted = 0;
        if (use_readline) {
          rl_free_line_state();
          rl_cleanup_after_signal();
        }
        prompt = prompt_error;
      } else {
        prompt = ok ? prompt_ok : prompt_error;
      }
    }

    accum_len = 0;
    accum[0] = '\0';
  }

  /* EOF mid-expression — evaluate whatever we have */
  if (accum_len > 0) {
    if (source_unit_mode)
      repl_eval_source_unit(&ctx, accum);
    else
      repl_eval_line(&ctx, accum);
  }

  printf("\n");
#if !defined(_WIN32)
  rl_event_hook = NULL;
  g_repl_control = NULL;
  monad_control_server_stop(run_state.control);
#endif
  repl_dispose(&ctx);
  return 0;
}
