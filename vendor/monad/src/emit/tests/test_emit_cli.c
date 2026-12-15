/// test_emit_cli.c — MDIR-to-x86-64 CLI emission contract
//// Artifact load, assembly file output, and native execution
#include "../emit_compat.h"
#include "ir.h"
#include "native_cli.h"

#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__x86_64__) && defined(__linux__)
static ir_inst_t instruction(ir_op_t op) {
  ir_inst_t in = {0};
  in.op = op;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}

static int fail(const char *stage, const char *detail) {
  fprintf(stderr, "emit CLI: %s failed%s%s\n", stage,
          detail && *detail ? ": " : "", detail && *detail ? detail : "");
  return 1;
}

static bool write_backend_rejection_fixture(const char *path) {
  ir_func_t ir = {0};
  ir_inst_t constant = instruction(IR_CONST_I64);
  constant.imm = 42;
  int scalar = ir_emit(&ir, constant);
  constant.imm = 1;
  int shift = ir_emit(&ir, constant);

  ir_inst_t broadcast = instruction(IR_VEC4_SET1_I64);
  broadcast.a = scalar;
  int lhs = ir_emit(&ir, broadcast);
  broadcast.a = shift;
  int rhs = ir_emit(&ir, broadcast);

  ir_inst_t sar = instruction(IR_VEC4_SAR_I64);
  sar.a = lhs;
  sar.b = rhs;
  int shifted = ir_emit(&ir, sar);

  ir_inst_t reduce = instruction(IR_VEC4_REDUCE_ADD_I64);
  reduce.a = scalar;
  reduce.b = shifted;
  int result = ir_emit(&ir, reduce);
  ir_inst_t ret = instruction(IR_RET);
  ret.a = result;
  (void)ir_emit(&ir, ret);

  char verify_error[256] = {0};
  bool verified = ir_verify(&ir, verify_error, sizeof(verify_error));
  FILE *output = fopen(path, "wb");
  bool serialized = output && ir_dump_binary(output, &ir, "backend_rejection");
  bool written = scalar >= 0 && shift >= 0 && lhs >= 0 && rhs >= 0 &&
                 shifted >= 0 && result >= 0 && verified && serialized;
  if (!verified)
    fprintf(stderr, "emit CLI: backend fixture verification failed: %s\n",
            verify_error);
  if (!written)
    fprintf(stderr,
            "emit CLI: backend fixture state: values=%d,%d,%d,%d,%d,%d "
            "verified=%d serialized=%d\n",
            scalar, shift, lhs, rhs, shifted, result, verified, serialized);
  if (output && fclose(output) != 0)
    written = false;
  ir_func_free(&ir);
  return written;
}

static bool
native_backend_failure_is_one_json_diagnostic(const char *input_path) {
  FILE *captured = tmpfile();
  int saved_stderr = dup(STDERR_FILENO);
  if (!captured || saved_stderr < 0) {
    if (captured)
      fclose(captured);
    if (saved_stderr >= 0)
      close(saved_stderr);
    return false;
  }

  fflush(stderr);
  if (dup2(fileno(captured), STDERR_FILENO) < 0) {
    close(saved_stderr);
    fclose(captured);
    return false;
  }

  MonDiagnosticPolicy policy;
  mon_diag_policy_init(&policy);
  policy.format = MON_DIAGNOSTIC_FORMAT_JSON;
  setenv("MONAD_EMIT_TRACE", "1", 1);
  setenv("MONAD_EMIT_LOG", "debug", 1);
  setenv("TRACE_DOM", "1", 1);
  setenv("TRACE_CARRY", "1", 1);
  setenv("DUMP_MACH", "1", 1);
  setenv("MONAD_EMIT_TRACE_LOCALS", "1", 1);
  setenv("MONAD_EMIT_DUMP_MACH", "1", 1);
  int status = native_cli_emit_x86_64(input_path, NULL, &policy);
  unsetenv("MONAD_EMIT_TRACE");
  unsetenv("MONAD_EMIT_LOG");
  unsetenv("TRACE_DOM");
  unsetenv("TRACE_CARRY");
  unsetenv("DUMP_MACH");
  unsetenv("MONAD_EMIT_TRACE_LOCALS");
  unsetenv("MONAD_EMIT_DUMP_MACH");
  fflush(stderr);
  bool restored = dup2(saved_stderr, STDERR_FILENO) >= 0;
  close(saved_stderr);

  char output[2048] = {0};
  bool read_ok = restored && fseek(captured, 0, SEEK_SET) == 0;
  size_t length = read_ok ? fread(output, 1, sizeof(output) - 1, captured) : 0;
  if (ferror(captured))
    read_ok = false;
  fclose(captured);

  unsigned newline_count = 0;
  for (size_t i = 0; i < length; ++i)
    newline_count += output[i] == '\n';
  return read_ok && status == 1 && newline_count == 1 &&
         strstr(output, "\"code\":\"MON-00030\"") != NULL &&
         strstr(output, "\"severity\":\"error\"") != NULL &&
         strstr(output, "\033[") == NULL && strstr(output, "function") == NULL;
}

typedef struct {
  pthread_t calling_thread;
  atomic_size_t worker_calls;
} parallel_trace_state_t;

static bool parallel_trace_task(size_t index, void *context) {
  parallel_trace_state_t *state = context;
  (void)index;
  if (!pthread_equal(pthread_self(), state->calling_thread))
    atomic_fetch_add_explicit(&state->worker_calls, 1, memory_order_relaxed);
  trace_line("policy-test", "parallel trace");
  return true;
}

static bool parallel_traces_respect_json_policy(void) {
  FILE *captured = tmpfile();
  int saved_stderr = dup(STDERR_FILENO);
  if (!captured || saved_stderr < 0) {
    if (captured)
      fclose(captured);
    if (saved_stderr >= 0)
      close(saved_stderr);
    return false;
  }

  fflush(stderr);
  if (dup2(fileno(captured), STDERR_FILENO) < 0) {
    close(saved_stderr);
    fclose(captured);
    return false;
  }

  MonDiagnosticPolicy policy;
  mon_diag_policy_init(&policy);
  policy.format = MON_DIAGNOSTIC_FORMAT_JSON;
  const MonDiagnosticPolicy *previous = emit_set_diagnostic_policy(&policy);
  parallel_trace_state_t state = {
      .calling_thread = pthread_self(),
      .worker_calls = ATOMIC_VAR_INIT(0),
  };
  setenv("MONAD_EMIT_TRACE", "1", 1);
  setenv("MONAD_EMIT_PARALLEL", "1", 1);
  bool ran = emit_parallel_for(16, EMIT_PARALLEL_MIN_WORK, parallel_trace_task,
                               &state);
  unsetenv("MONAD_EMIT_TRACE");
  unsetenv("MONAD_EMIT_PARALLEL");
  (void)emit_set_diagnostic_policy(previous);

  fflush(stderr);
  bool restored = dup2(saved_stderr, STDERR_FILENO) >= 0;
  close(saved_stderr);
  char output[256] = {0};
  bool read_ok = restored && fseek(captured, 0, SEEK_SET) == 0;
  size_t length = read_ok ? fread(output, 1, sizeof(output) - 1, captured) : 0;
  if (ferror(captured))
    read_ok = false;
  fclose(captured);
  return ran && read_ok && length == 0 &&
         atomic_load_explicit(&state.worker_calls, memory_order_relaxed) > 0;
}

static bool native_emitter_logs_follow_active_policy(void) {
  FILE *captured = tmpfile();
  int saved_stderr = dup(STDERR_FILENO);
  if (!captured || saved_stderr < 0) {
    if (captured)
      fclose(captured);
    if (saved_stderr >= 0)
      close(saved_stderr);
    return false;
  }

  fflush(stderr);
  if (dup2(fileno(captured), STDERR_FILENO) < 0) {
    close(saved_stderr);
    fclose(captured);
    return false;
  }

  MonDiagnosticPolicy policy;
  mon_diag_policy_init(&policy);
  policy.format = MON_DIAGNOSTIC_FORMAT_JSON;
  policy.categories_disabled = MON_WARNING_CATEGORY_NATIVE_BACKEND;
  const MonDiagnosticPolicy *previous = emit_set_diagnostic_policy(&policy);
  emit_log_emit(EMIT_LOG_DEBUG, "hidden native debug log");
  emit_log_emit(EMIT_LOG_SUCCESS, "hidden native success log");
  emit_log_emit(EMIT_LOG_WARN, "suppressed native warning");
  fflush(stderr);
  bool suppressed = ftell(captured) == 0;

  policy.categories_disabled = 0;
  policy.categories_promoted = MON_WARNING_CATEGORY_NATIVE_BACKEND;
  emit_log_emit(EMIT_LOG_WARN, "promoted native warning");
  fflush(stderr);
  (void)emit_set_diagnostic_policy(previous);

  bool restored = dup2(saved_stderr, STDERR_FILENO) >= 0;
  close(saved_stderr);
  char output[2048] = {0};
  bool read_ok = restored && fseek(captured, 0, SEEK_SET) == 0;
  size_t length = read_ok ? fread(output, 1, sizeof(output) - 1, captured) : 0;
  if (ferror(captured))
    read_ok = false;
  fclose(captured);
  return suppressed && read_ok && length > 0 &&
         strstr(output, "\"code\":\"MON-00401\"") != NULL &&
         strstr(output, "\"severity\":\"error\"") != NULL &&
         strstr(output, "\"original_severity\":\"warning\"") != NULL &&
         strstr(output, "promoted native warning") != NULL &&
         strstr(output, "suppressed native warning") == NULL;
}

int main(void) {
  char directory[] = "/tmp/monad-emit-cli-XXXXXX";
  if (!mkdtemp(directory))
    return fail("temporary directory", "mkdtemp failed");

  char input_path[256], assembly_path[256], shared_path[256];
  char rejected_path[256];
  snprintf(input_path, sizeof(input_path), "%s/function.mdir", directory);
  snprintf(assembly_path, sizeof(assembly_path), "%s/function.s", directory);
  snprintf(shared_path, sizeof(shared_path), "%s/function.so", directory);
  snprintf(rejected_path, sizeof(rejected_path), "%s/rejected.mdir", directory);

  ir_func_t ir = {0};
  ir_inst_t constant = instruction(IR_CONST_I64);
  constant.imm = 42;
  int value = ir_emit(&ir, constant);
  ir_inst_t ret = instruction(IR_RET);
  ret.a = value;
  FILE *input = fopen(input_path, "wb");
  if (value >= 0 && input)
    (void)ir_emit(&ir, ret);
  bool artifact_written =
      value >= 0 && input && ir_dump_binary(input, &ir, "cli_fixture");
  if (input && fclose(input) != 0)
    artifact_written = false;
  ir_func_free(&ir);
  if (!artifact_written) {
    remove(input_path);
    rmdir(directory);
    return fail("MDIR fixture", "could not serialize verified fixture IR");
  }

  if (native_cli_emit_x86_64(input_path, NULL, NULL) != 0) {
    remove(input_path);
    remove(assembly_path);
    rmdir(directory);
    return fail("native emitter CLI", "failed to emit assembly");
  }
  char command[768];
  snprintf(command, sizeof(command), "cc -shared -fPIC -o '%s' '%s'",
           shared_path, assembly_path);
  if (system(command) != 0) {
    remove(input_path);
    remove(assembly_path);
    remove(shared_path);
    rmdir(directory);
    return fail("assembler/linker", "emitted assembly did not build");
  }

  void *image = dlopen(shared_path, RTLD_NOW | RTLD_LOCAL);
  if (!image) {
    const char *error = dlerror();
    remove(input_path);
    remove(assembly_path);
    remove(shared_path);
    rmdir(directory);
    return fail("native load", error);
  }
  dlerror();
  void *address = dlsym(image, "monad_native_entry");
  const char *symbol_error = dlerror();
  int64_t (*entry)(void) = NULL;
  if (!symbol_error)
    memcpy(&entry, &address, sizeof(entry));
  int rc =
      !symbol_error && entry && entry() == 42
          ? 0
          : fail("native result", symbol_error ? symbol_error : "expected 42");

  dlclose(image);
  remove(input_path);
  remove(assembly_path);
  remove(shared_path);
  if (rc == 0)
    puts("emit CLI: verified MDIR -> x86-64 assembly -> native result 42");

  if (rc == 0 && !write_backend_rejection_fixture(rejected_path))
    rc = fail("backend rejection fixture", "could not serialize valid IR");
  if (rc == 0 && !native_backend_failure_is_one_json_diagnostic(rejected_path))
    rc = fail("JSON backend diagnostic",
              "expected one policy-rendered diagnostic without raw IR output");
  if (rc == 0 && !parallel_traces_respect_json_policy())
    rc = fail("parallel JSON trace policy",
              "worker traces escaped the active JSON diagnostic policy");
  if (rc == 0 && !native_emitter_logs_follow_active_policy())
    rc = fail("native log diagnostic policy",
              "native warning logs ignored suppression or promotion policy");

  remove(rejected_path);
  rmdir(directory);
  return rc;
}
#else
int main(void) {
  puts("emit CLI: skipped (requires Linux x86-64)");
  return 0;
}
#endif
