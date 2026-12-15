/// native_cli.c — verified MDIR to x86-64 assembly command
//// Implementation
#include "native_cli.h"

#include "emit_compat.h"
#include "emit_internal.h"
#include "ir.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void
native_cli_emit_diagnostic(const MonDiagnosticPolicy *diagnostic_policy,
                           MonDiagnosticId id, const char *message) {
  (void)mon_diag_emit(stderr, diagnostic_policy, id, NULL, 0, 0, 0, 0, message);
}

static char *native_cli_default_output_path(const char *input_path) {
  if (!input_path || !*input_path)
    return NULL;
  const char *slash = strrchr(input_path, '/');
  const char *backslash = strrchr(input_path, '\\');
  const char *separator = slash;
  if (!separator || (backslash && backslash > separator))
    separator = backslash;
  const char *dot = strrchr(input_path, '.');
  if (dot && separator && dot < separator)
    dot = NULL;
  size_t stem_len = dot ? (size_t)(dot - input_path) : strlen(input_path);
  if (stem_len > SIZE_MAX - sizeof(".s"))
    return NULL;
  char *output_path = malloc(stem_len + sizeof(".s"));
  if (!output_path)
    return NULL;
  memcpy(output_path, input_path, stem_len);
  memcpy(output_path + stem_len, ".s", sizeof(".s"));
  return output_path;
}

static const char *native_cli_host_triple(void) {
#if defined(_WIN32)
  return "x86_64-pc-windows-msvc";
#elif defined(__APPLE__)
  return "x86_64-apple-darwin";
#else
  return "x86_64-unknown-linux-gnu";
#endif
}

static int
native_cli_emit_x86_64_impl(const char *input_path,
                            const char *requested_output,
                            const MonDiagnosticPolicy *diagnostic_policy) {
  if (!input_path || !*input_path) {
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_NATIVE_INPUT_REQUIRED,
                               "input MDIR path is required");
    return 1;
  }

  ir_func_t ir = {0};
  char err[512] = {0};
  FILE *input = fopen(input_path, "rb");
  if (!input) {
    char message[768];
    snprintf(message, sizeof(message), "cannot open input MDIR file '%s': %s",
             input_path, strerror(errno));
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_NATIVE_INPUT_OPEN_FAILED, message);
    return 1;
  }
  bool loaded = ir_load_binary(input, &ir, NULL, 0, err, sizeof(err));
  if (fclose(input) != 0 && loaded) {
    snprintf(err, sizeof(err), "failed to close input MDIR file");
    loaded = false;
  }
  if (!loaded) {
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_NATIVE_INPUT_LOAD_FAILED,
                               err[0] ? err : "invalid MDIR input");
    ir_func_free(&ir);
    return 1;
  }

  native_target_request_t request = {
      .host_triple = native_cli_host_triple(),
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_AUTO,
  };
  native_target_info_t target = {0};
  native_writer_t assembly = {0};
  if (!native_target_info_init(&target, &request)) {
    char message[256];
    snprintf(message, sizeof(message),
             "cannot initialize x86-64 native target for '%s'",
             request.host_triple);
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_TARGET_INITIALIZATION_FAILED, message);
    ir_func_free(&ir);
    return 1;
  }
  if (!native_x86_64_emit_ir(&assembly, &target, &ir, "monad_native_entry",
                             false, err, sizeof(err))) {
    MonDiagnosticId id = err[0] ? MON_DIAG_NATIVE_EMISSION_FAILED
                                : MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED;
    native_cli_emit_diagnostic(
        diagnostic_policy, id,
        err[0] ? err : "native x86-64 backend failed without a diagnostic");
    native_writer_free(&assembly);
    ir_func_free(&ir);
    return 1;
  }
  if (strcmp(target.object_format, "elf") == 0 &&
      !native_put(&assembly, "\t.section .note.GNU-stack,\"\",@progbits\n")) {
    native_cli_emit_diagnostic(
        diagnostic_policy, MON_DIAG_COMPILER_OUT_OF_MEMORY,
        "memory allocation failed while finalizing native assembly");
    native_writer_free(&assembly);
    ir_func_free(&ir);
    return 1;
  }

  char *derived_output = NULL;
  const char *output_path = requested_output;
  if (!output_path || !*output_path) {
    derived_output = native_cli_default_output_path(input_path);
    output_path = derived_output;
  }
  if (!output_path) {
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_NATIVE_OUTPUT_PATH_UNAVAILABLE,
                               "cannot derive an output path");
    free(derived_output);
    native_writer_free(&assembly);
    ir_func_free(&ir);
    return 1;
  }

  FILE *output = fopen(output_path, "wb");
  if (!output) {
    char message[768];
    snprintf(message, sizeof(message), "cannot open output file '%s': %s",
             output_path, strerror(errno));
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_NATIVE_OUTPUT_OPEN_FAILED, message);
    free(derived_output);
    native_writer_free(&assembly);
    ir_func_free(&ir);
    return 1;
  }
  bool written = fwrite(assembly.data, 1, assembly.len, output) == assembly.len;
  if (fclose(output) != 0)
    written = false;
  if (!written) {
    char message[768];
    snprintf(message, sizeof(message), "failed writing output file '%s'",
             output_path);
    native_cli_emit_diagnostic(diagnostic_policy,
                               MON_DIAG_NATIVE_OUTPUT_WRITE_FAILED, message);
  }

  free(derived_output);
  native_writer_free(&assembly);
  ir_func_free(&ir);
  return written ? 0 : 1;
}

int native_cli_emit_x86_64(const char *input_path, const char *requested_output,
                           const MonDiagnosticPolicy *diagnostic_policy) {
  const MonDiagnosticPolicy *previous =
      emit_set_diagnostic_policy(diagnostic_policy);
  int status = native_cli_emit_x86_64_impl(input_path, requested_output,
                                           diagnostic_policy);
  (void)emit_set_diagnostic_policy(previous);
  return status;
}
