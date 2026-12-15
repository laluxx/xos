#include "test_command.h"

#include "../compiler_diagnostic.h"
#include "cli.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *test_executable_suffix(void) {
#if defined(_WIN32) || defined(__CYGWIN__) || defined(__MSYS__)
  return ".exe";
#else
  return "";
#endif
}

int test_command_run_compiled(const char *input_file,
                              const MonDiagnosticPolicy *diagnostic_policy) {
  if (!input_file || !input_file[0]) {
    (void)mon_diag_emit(stderr, diagnostic_policy,
                        MON_DIAG_INVALID_COMMAND_INVOCATION, NULL, 0, 0, 0, 0,
                        "test command requires a source path");
    return 1;
  }

  char *base = get_default_executable_path(input_file);
  if (!base) {
    (void)mon_diag_emit(stderr, diagnostic_policy,
                        MON_DIAG_INVALID_COMMAND_INVOCATION, input_file, 0, 0,
                        0, 0,
                        "cannot derive an output path for test executable");
    return 1;
  }

  const char *exe_suffix = test_executable_suffix();
  size_t base_length = strlen(base);
  size_t exe_suffix_length = strlen(exe_suffix);
  const size_t test_suffix_length = sizeof("_test") - 1;
  const size_t state_suffix_length = sizeof(".mldstate") - 1;
  const size_t object_suffix_length = sizeof(".test.o") - 1;
  if (base_length > SIZE_MAX - test_suffix_length - exe_suffix_length -
                        state_suffix_length - 1) {
    free(base);
    (void)mon_diag_emit(stderr, diagnostic_policy,
                        MON_DIAG_INVALID_COMMAND_INVOCATION, input_file, 0, 0,
                        0, 0, "test executable output path is too long");
    return 1;
  }
  size_t path_capacity = base_length + test_suffix_length + exe_suffix_length +
                         state_suffix_length + 1;
  size_t object_capacity = base_length + object_suffix_length + 1;
  if (path_capacity < object_capacity)
    path_capacity = object_capacity;

  char *artifact_path = malloc(path_capacity);
  if (!artifact_path) {
    free(base);
    (void)mon_diag_emit(stderr, diagnostic_policy,
                        MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0, 0, 0,
                        "could not allocate test executable path");
    return 1;
  }

  snprintf(artifact_path, path_capacity, "%s_test%s", base, exe_suffix);
  printf("\n");
  int run_rc = cmd_run_executable(artifact_path);

  remove(artifact_path);
  size_t test_binary_length = strlen(artifact_path);
  memcpy(artifact_path + test_binary_length, ".mldstate", sizeof(".mldstate"));
  remove(artifact_path);
  snprintf(artifact_path, path_capacity, "%s.test.o", base);
  remove(artifact_path);

  if (run_rc != 0) {
    char message[128];
    snprintf(message, sizeof(message),
             "test executable returned exit status %d", run_rc);
    (void)mon_diag_emit(stderr, diagnostic_policy,
                        MON_DIAG_TEST_EXECUTABLE_FAILED, input_file, 0, 0, 0, 0,
                        message);
    free(artifact_path);
    free(base);
    return 1;
  }

  printf("\n\x1b[32m✓\x1b[0m %s tests passed\n", base);
  free(artifact_path);
  free(base);
  return 0;
}
