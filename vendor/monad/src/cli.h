#ifndef CLI_H
#define CLI_H
#include "compiler_diagnostic.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  CMD_COMPILE,
  CMD_REPL,
  CMD_TUI,
  CMD_CONNECT,
  CMD_HEADER,
  CMD_NEW,
  CMD_BUILD,
  CMD_RUN,
  CMD_CLEAN,
  CMD_INSTALL,
  CMD_TEST,
  CMD_BATCH,
  CMD_CHECK,
  CMD_LINT,
  CMD_FORMAT,
  CMD_LSP,
  CMD_EVAL,
  CMD_DEBUG,
  CMD_SPIRV,
  CMD_EMIT_X86_64,
} CommandMode;

typedef struct {
  CommandMode mode;
  bool emit_ir;
  bool emit_bc;
  bool emit_asm;
  bool emit_obj;
  bool emit_json;
  bool emit_typst;
  bool emit_bytecode;
  bool bytecode_verify;
  bool bytecode_disassemble;
  bool bytecode_decompile;
  bool bytecode_dump_sections;
  bool bytecode_trace;
  bool bytecode_baseline_jit;
  bool jit;
  int optimization_level;
  int verbose_level;
  bool trace_ast;
  bool trace_semantic;
  bool trace_dep;
  int trace_qtt; /* 0=off, 1=summary, 2=proof, 3=all modules */
  bool trace_codegen;
  bool timings; /* emit machine-readable compiler phase timings */
  bool lint_json;
  bool lint_fix;
  bool format_write;
  bool format_check;
  bool format_ascii;
  bool format_doc_glyph;
  bool allow_implicit_effects;
  bool diagnostic_failed;
  MonDiagnosticPolicy diagnostic_policy;
  bool debug_no_mouse;
  bool debug_truecolor;
  int debug_target_fps;
  int debug_blink_ms;
  int debug_blink_count;
  bool start_repl;
  bool repl_readline;
  bool test_mode;         // emit test blocks
  bool test_run;          // run and delete test binary (monad test)
  bool run_after_compile; // `monad run file.mon`
  char *test_suite;
  char *output_name;
  char *input_file;
  char *eval_code;
  char *package_name;
  char *spirv_name;
  uint64_t attach_pid;
  char *connect_target;
} CompilerFlags;

/* print_usage is now defined in completion.c */
CompilerFlags parse_flags(int argc, char **argv);
char *get_base_executable_name(const char *path);
char *get_default_executable_path(const char *path);

void cmd_new(const char *package_name, const CompilerFlags *flags);
bool monad_build_package(const char *source_path, const char *output_name,
                         const CompilerFlags *flags);
void cmd_build(const CompilerFlags *flags);
void cmd_run(const CompilerFlags *flags);
int cmd_run_executable(const char *path);
int cmd_run_executable_with_policy(const char *path,
                                   const MonDiagnosticPolicy *policy);
void cmd_clean(const CompilerFlags *flags);
void cmd_install(const CompilerFlags *flags);
void cmd_test(const CompilerFlags *flags);
void cmd_batch(const CompilerFlags *flags);
void cmd_check(const CompilerFlags *flags);
void cmd_lsp(void);
void cmd_eval(CompilerFlags *flags);
int cmd_header(const char *path, CompilerFlags *flags);
void cmd_debug(const CompilerFlags *flags);
#endif
