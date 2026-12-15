#define _POSIX_C_SOURCE 200809L
#include "../../../compiler_diagnostic.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static MonDiagnosticOptionResult apply(MonDiagnosticPolicy *policy,
                                       const char *option) {
  MonDiagnosticId invalid = MON_DIAG_UNKNOWN_WARNING_OPTION;
  MonDiagnosticOptionResult result =
      mon_diag_policy_parse_option(policy, option, &invalid);
  assert(result != MON_DIAG_OPTION_INVALID);
  return result;
}

static bool emit_to_buffer(const MonDiagnosticPolicy *policy,
                           MonDiagnosticId id, const char *message,
                           bool *failed, char *buffer, size_t capacity) {
  FILE *stream = tmpfile();
  assert(stream);
  *failed = mon_diag_emit(stream, policy, id, "dir/file with space.mon", 7, 3,
                          7, 9, message);
  assert(fflush(stream) == 0);
  assert(fseek(stream, 0, SEEK_SET) == 0);
  size_t read = fread(buffer, 1, capacity - 1, stream);
  buffer[read] = '\0';
  assert(!ferror(stream));
  fclose(stream);
  return read > 0;
}

static bool emit_with_file_to_buffer(const MonDiagnosticPolicy *policy,
                                     MonDiagnosticId id, const char *file,
                                     const char *message, bool *failed,
                                     char *buffer, size_t capacity) {
  FILE *stream = tmpfile();
  assert(stream);
  *failed = mon_diag_emit(stream, policy, id, file, 7, 3, 7, 9, message);
  assert(fflush(stream) == 0);
  assert(fseek(stream, 0, SEEK_SET) == 0);
  size_t read = fread(buffer, 1, capacity - 1, stream);
  buffer[read] = '\0';
  assert(!ferror(stream));
  fclose(stream);
  return read > 0;
}

static bool emit_source_to_buffer(const MonDiagnosticPolicy *policy,
                                  MonDiagnosticId id, const char *message,
                                  const char *source_text, bool *failed,
                                  char *buffer, size_t capacity) {
  FILE *stream = tmpfile();
  assert(stream);
  *failed = mon_diag_emit_source(stream, policy, id, "source.mon", 1, 5, 1, 8,
                                 message, source_text);
  assert(fflush(stream) == 0);
  assert(fseek(stream, 0, SEEK_SET) == 0);
  size_t read = fread(buffer, 1, capacity - 1, stream);
  buffer[read] = '\0';
  assert(!ferror(stream));
  fclose(stream);
  return read > 0;
}

typedef struct DiagnosticThreadArgs {
  FILE *stream;
  const MonDiagnosticPolicy *policy;
  unsigned thread_index;
  bool failed;
} DiagnosticThreadArgs;

static void *emit_concurrent_records(void *opaque) {
  DiagnosticThreadArgs *args = opaque;
  for (unsigned record = 0; record < 64; record++) {
    char message[64];
    snprintf(message, sizeof(message), "thread=%u record=%u",
             args->thread_index, record);
    if (mon_diag_emit(args->stream, args->policy,
                      MON_DIAG_RUNTIME_REFINEMENT_CHECK, NULL, 0, 0, 0, 0,
                      message)) {
      args->failed = true;
      break;
    }
  }
  return NULL;
}

static bool concurrent_records_are_atomic(const MonDiagnosticPolicy *policy) {
  enum { THREAD_COUNT = 8, RECORD_COUNT = 64 };
  pthread_t threads[THREAD_COUNT];
  DiagnosticThreadArgs args[THREAD_COUNT];
  bool seen[THREAD_COUNT][RECORD_COUNT] = {{false}};
  FILE *stream = tmpfile();
  if (!stream)
    return false;

  for (unsigned i = 0; i < THREAD_COUNT; i++) {
    args[i] = (DiagnosticThreadArgs){
        .stream = stream, .policy = policy, .thread_index = i};
    if (pthread_create(&threads[i], NULL, emit_concurrent_records, &args[i]) !=
        0) {
      for (unsigned joined = 0; joined < i; joined++)
        (void)pthread_join(threads[joined], NULL);
      fclose(stream);
      return false;
    }
  }
  for (unsigned i = 0; i < THREAD_COUNT; i++) {
    if (pthread_join(threads[i], NULL) != 0 || args[i].failed) {
      fclose(stream);
      return false;
    }
  }

  if (fflush(stream) != 0 || fseek(stream, 0, SEEK_SET) != 0) {
    fclose(stream);
    return false;
  }
  char line[128];
  unsigned line_count = 0;
  while (fgets(line, sizeof(line), stream)) {
    unsigned thread_index, record;
    int consumed = 0;
    if (sscanf(line, "information[MON-00293]: thread=%u record=%u%n",
               &thread_index, &record, &consumed) != 2 ||
        line[consumed] != '\n' || line[consumed + 1] != '\0' ||
        thread_index >= THREAD_COUNT || record >= RECORD_COUNT ||
        seen[thread_index][record]) {
      fclose(stream);
      return false;
    }
    seen[thread_index][record] = true;
    line_count++;
  }
  bool valid = !ferror(stream) && line_count == THREAD_COUNT * RECORD_COUNT;
  fclose(stream);
  return valid;
}

int main(void) {
  char error[128];
  if (!mon_diag_registry_validate(error, sizeof(error))) {
    fprintf(stderr, "diagnostic registry validation failed: %s\n", error);
    return 1;
  }
  assert(error[0] == '\0');

  assert(strcmp(mon_diag_severity_name(MON_DIAG_INFORMATION), "information") ==
         0);
  assert(strcmp(mon_diag_severity_name(MON_DIAG_HINT), "hint") == 0);
  assert(mon_diag_lookup(MON_DIAG_SOURCE_PARSE_FAILED)->status ==
         MON_DIAG_RETIRED);
  assert(strcmp(mon_diag_code(MON_DIAG_SOURCE_PARSE_FAILED), "MON-00148") == 0);
  assert(strcmp(mon_diag_code((MonDiagnosticId)UINT32_MAX), "MON-90040") == 0);
  const MonDiagnosticDescriptor *retired_inline_field =
      mon_diag_lookup(MON_DIAG_FFI_INLINE_FIELD);
  assert(retired_inline_field);
  assert(retired_inline_field->status == MON_DIAG_RETIRED);
  assert(strcmp(retired_inline_field->code, "MON-00297") == 0);
  assert(strcmp(retired_inline_field->name, "ffi-inline-field") == 0);
  const MonDiagnosticDescriptor *retired_argument_refinement =
      mon_diag_lookup(MON_DIAG_RETIRED_ARGUMENT_REFINEMENT_VIOLATION);
  assert(retired_argument_refinement);
  assert(retired_argument_refinement->status == MON_DIAG_RETIRED);
  assert(strcmp(retired_argument_refinement->code, "MON-00552") == 0);
  assert(strcmp(retired_argument_refinement->name,
                "retired-argument-refinement-violation") == 0);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_RETIRED_DIAGNOSTIC_EMITTED)
             ->default_severity == MON_DIAG_INTERNAL);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_READER_RECOVERY_STATE_INVALID)
             ->default_severity == MON_DIAG_INTERNAL);
  assert(strcmp(mon_diag_code(MON_DIAG_INTERNAL_READER_RECOVERY_STATE_INVALID),
                "MON-90042") == 0);
  assert(strcmp(mon_diag_lookup(MON_DIAG_INTERNAL_READER_RECOVERY_STATE_INVALID)
                    ->name,
                "internal-reader-recovery-state-invalid") == 0);
  assert(strcmp(mon_diag_code(MON_DIAG_INTERNAL_EMBED_CONS_SLAB_INVALID),
                "MON-90043") == 0);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_EMBED_CONS_SLAB_INVALID)
             ->default_severity == MON_DIAG_INTERNAL);
  assert(mon_diag_lookup(MON_DIAG_RUNTIME_REFINEMENT_CHECK)->default_severity ==
         MON_DIAG_INFORMATION);
  assert(mon_diag_lookup(MON_DIAG_INFERENCE_HOLE_UNSOLVED)->default_severity ==
         MON_DIAG_HINT);
  assert(
      mon_diag_lookup(MON_DIAG_UNKNOWN_COMMAND_LINE_OPTION)->default_severity ==
      MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_UNKNOWN_TYPECLASS_SUPERCLASS)
             ->default_severity == MON_DIAG_ERROR);
  assert(
      mon_diag_lookup(MON_DIAG_TYPECLASS_ALLOCATION_FAILED)->default_severity ==
      MON_DIAG_FATAL);
  assert(
      mon_diag_lookup(MON_DIAG_UNKNOWN_TYPECLASS_INSTANCE)->default_severity ==
      MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_UNKNOWN_COMMAND)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_UNKNOWN_TRACE_PASS)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_UNEXPECTED_COMMAND_LINE_ARGUMENT)
             ->default_severity == MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_LOWERCASE_REFINEMENT_TYPE_NAME)
             ->default_severity == MON_DIAG_ERROR);
  assert(
      mon_diag_lookup(MON_DIAG_INVALID_COMMAND_INVOCATION)->default_severity ==
      MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_MISSING_OPTION_ARGUMENT)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_INVALID_OPTION_VALUE)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_INVALID_PROCESS_ID)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_UNSUPPORTED_COMMAND_PLATFORM)
             ->default_severity == MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_CONFIG_DIRECTORY_CREATE_FAILED)
             ->warning_category == MON_WARNING_CATEGORY_CONFIGURATION);
  assert(mon_diag_lookup(MON_DIAG_BUILD_CACHE_WRITE_FAILED)->warning_category ==
         MON_WARNING_CATEGORY_INCREMENTAL_STATE);
  assert(mon_diag_lookup(MON_DIAG_LINK_STATE_COMMIT_FAILED)->warning_category ==
         MON_WARNING_CATEGORY_INCREMENTAL_STATE);
  assert(mon_diag_lookup(MON_DIAG_UNSOLVED_METAVARIABLES)->warning_category ==
         MON_WARNING_CATEGORY_UNSOLVED_METAVARIABLES);
  assert(mon_diag_lookup(MON_DIAG_REPL_TARGET_EXITED)->warning_category ==
         MON_WARNING_CATEGORY_PROCESS_CONTROL);
  assert(mon_diag_lookup(MON_DIAG_BUILD_DEPENDENCY_CYCLE)->default_severity ==
         MON_DIAG_ERROR);
  assert(
      mon_diag_lookup(MON_DIAG_BUILD_SYSTEM_OUT_OF_MEMORY)->default_severity ==
      MON_DIAG_FATAL);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_BUILD_BACKEND_UNCONFIGURED)
             ->default_severity == MON_DIAG_INTERNAL);
  assert(
      mon_diag_lookup(MON_DIAG_INTERNAL_LLVM_ORC_FAILURE)->default_severity ==
      MON_DIAG_INTERNAL);
  assert(mon_diag_lookup(MON_DIAG_SPIRV_MODULE_EMISSION_FAILED)
             ->default_severity == MON_DIAG_ERROR);
  assert(
      mon_diag_lookup(MON_DIAG_PACKAGE_MANIFEST_NOT_FOUND)->default_severity ==
      MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_EXECUTABLE_PATH_OUT_OF_MEMORY)
             ->default_severity == MON_DIAG_FATAL);
  assert(mon_diag_lookup(MON_DIAG_AST_JSON_WRITE_FAILED)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_TYPST_EMISSION_FAILED)->default_severity ==
         MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_TYPE_INFERENCE_FAILED)->status ==
         MON_DIAG_RETIRED);
  assert(strcmp(mon_diag_code(MON_DIAG_TYPE_INFERENCE_FAILED), "MON-00149") ==
         0);
  assert(mon_diag_lookup(MON_DIAG_FRONTEND_OUT_OF_MEMORY)->default_severity ==
         MON_DIAG_FATAL);
  assert(mon_diag_lookup(MON_DIAG_COMPILER_OUT_OF_MEMORY)->default_severity ==
         MON_DIAG_FATAL);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING)
             ->default_severity == MON_DIAG_INTERNAL);
  assert(mon_diag_lookup(MON_DIAG_CODEGEN_FAILED)->status == MON_DIAG_RETIRED);
  assert(strcmp(mon_diag_code(MON_DIAG_CODEGEN_FAILED), "MON-00181") == 0);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED)
             ->default_severity == MON_DIAG_INTERNAL);
  const MonDiagnosticDescriptor *retired_codegen_context = mon_diag_lookup(
      MON_DIAG_INTERNAL_CODEGEN_INIT_DIAGNOSTIC_CONTEXT_INVALID);
  assert(retired_codegen_context->status == MON_DIAG_RETIRED);
  assert(strcmp(retired_codegen_context->code, "MON-90037") == 0);
  assert(
      mon_diag_lookup(MON_DIAG_INVALID_CHARACTER_LITERAL)->default_severity ==
      MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_INTERNAL_INVALID_BINDING_TELESCOPE)
             ->default_severity == MON_DIAG_INTERNAL);
  assert(
      mon_diag_lookup(MON_DIAG_REPL_SINGLE_FORM_REQUIRED)->default_severity ==
      MON_DIAG_ERROR);
  assert(strcmp(mon_diag_code(MON_DIAG_REPL_SINGLE_FORM_REQUIRED),
                "MON-00600") == 0);
  assert(mon_diag_lookup(MON_DIAG_UNEXPECTED_CLOSING_DELIMITER)
             ->default_severity == MON_DIAG_ERROR);
  assert(
      mon_diag_lookup(MON_DIAG_INVALID_INTEGER_TYPE_WIDTH)->default_severity ==
      MON_DIAG_ERROR);
  assert(mon_diag_lookup(MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  assert(mon_diag_lookup(MON_DIAG_CONFLICTING_ARITY_ALIAS)->warning_category ==
         MON_WARNING_CATEGORY_ARITY_ALIASES);
  assert(mon_diag_lookup(MON_DIAG_CONFLICTING_ARITY_ALIAS)->warning_groups &
         MON_WARNING_GROUP_COMPAT);
  assert(mon_diag_lookup(MON_DIAG_ARITY_ALIAS_ARITY_MISMATCH)->warning_groups &
         MON_WARNING_GROUP_COMPAT);
  assert(mon_diag_lookup(MON_DIAG_LOWERCASE_TYPE_NAME)->warning_category ==
         MON_WARNING_CATEGORY_TYPE_NAME_STYLE);
  assert(mon_diag_lookup(MON_DIAG_PATTERN_PARSER_RECOVERY)->warning_category ==
         MON_WARNING_CATEGORY_PATTERN_PARSING);
  assert(mon_diag_lookup(MON_DIAG_NATIVE_EMIT_LOG_WARNING)->warning_category ==
         MON_WARNING_CATEGORY_NATIVE_BACKEND);
  assert(strcmp(mon_diag_lookup_name("unreachable-pattern-clause")->code,
                "MON-02002") == 0);
  assert(strcmp(mon_diag_code(MON_DIAG_INCOMPLETE_PATTERN_MATCH),
                "MON-02001") == 0);

  MonDiagnosticPolicy policy;
  mon_diag_policy_init(&policy);
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_DERIVE_SHOW_CLASS_MISSING));
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_LOWERCASE_TYPE_NAME));
  assert(mon_diag_warning_enabled(&policy,
                                  MON_DIAG_CONFIG_DIRECTORY_CREATE_FAILED));
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_REPL_TARGET_EXITED));
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_PATTERN_PARSER_RECOVERY));
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_NATIVE_EMIT_LOG_WARNING));
  apply(&policy, "-Wno-default");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_CONFLICTING_ARITY_ALIAS));
  apply(&policy, "-Wcompat");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_CONFLICTING_ARITY_ALIAS));
  assert(
      mon_diag_warning_enabled(&policy, MON_DIAG_ARITY_ALIAS_ARITY_MISMATCH));
  apply(&policy, "-Wno-compat");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_CONFLICTING_ARITY_ALIAS));
  mon_diag_policy_init(&policy);
  apply(&policy, "-Wno-native-backend");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_NATIVE_EMIT_LOG_WARNING));
  apply(&policy, "-Wnative-backend");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_NATIVE_EMIT_LOG_WARNING));
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_BUILD_CACHE_WRITE_FAILED));
  apply(&policy, "-Wno-process-control");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_REPL_TARGET_EXITED));
  apply(&policy, "-Wprocess-control");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_REPL_TARGET_EXITED));
  apply(&policy, "-Werror=process-control");
  assert(mon_diag_effective_severity(&policy, MON_DIAG_REPL_TARGET_EXITED) ==
         MON_DIAG_ERROR);
  apply(&policy, "-Wno-error=process-control");
  assert(mon_diag_effective_severity(&policy, MON_DIAG_REPL_TARGET_EXITED) ==
         MON_DIAG_WARNING);
  apply(&policy, "-Wno-configuration");
  assert(!mon_diag_warning_enabled(&policy,
                                   MON_DIAG_CONFIG_DIRECTORY_CREATE_FAILED));
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES));
  apply(&policy, "-Wextra");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_BUILD_CACHE_WRITE_FAILED));
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES));
  apply(&policy, "-Wno-incremental-state");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_BUILD_CACHE_WRITE_FAILED));
  apply(&policy, "-Wno-unsolved-metavariables");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES));
  apply(&policy, "-Wunsolved-metavariables");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES));
  apply(&policy, "-Wno-unsolved-metavariables");
  apply(&policy, "-Weverything");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES));
  apply(&policy, "-Wunsolved-metavariables");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES));
  mon_diag_policy_init(&policy);
  apply(&policy, "-Wno-type-name-style");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_LOWERCASE_TYPE_NAME));
  apply(&policy, "-Wtype-name-style");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_LOWERCASE_TYPE_NAME));
  apply(&policy, "-Werror");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));

  assert(apply(&policy, "-Wdefault") == MON_DIAG_OPTION_APPLIED);
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  assert(
      !mon_diag_warning_enabled(&policy, MON_DIAG_UNREACHABLE_PATTERN_CLAUSE));
  apply(&policy, "-Wno-incomplete-patterns");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  apply(&policy, "-Wunreachable-patterns");
  assert(
      mon_diag_warning_enabled(&policy, MON_DIAG_UNREACHABLE_PATTERN_CLAUSE));
  apply(&policy, "-Wall");
  assert(!mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  assert(
      mon_diag_warning_enabled(&policy, MON_DIAG_UNREACHABLE_PATTERN_CLAUSE));
  apply(&policy, "-Wincomplete-patterns");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  apply(&policy, "-Wno-unreachable-patterns");
  assert(
      !mon_diag_warning_enabled(&policy, MON_DIAG_UNREACHABLE_PATTERN_CLAUSE));
  apply(&policy, "-Wextra");
  assert(
      !mon_diag_warning_enabled(&policy, MON_DIAG_UNREACHABLE_PATTERN_CLAUSE));
  apply(&policy, "-Wunreachable-patterns");
  assert(
      mon_diag_warning_enabled(&policy, MON_DIAG_UNREACHABLE_PATTERN_CLAUSE));

  MonDiagnosticId invalid;
  assert(mon_diag_policy_parse_option(&policy, "-Wnot-registered", &invalid) ==
         MON_DIAG_OPTION_INVALID);
  assert(invalid == MON_DIAG_UNKNOWN_WARNING_OPTION);
  assert(mon_diag_policy_parse_option(&policy, "--diagnostic-format=xml",
                                      &invalid) == MON_DIAG_OPTION_INVALID);
  assert(invalid == MON_DIAG_UNKNOWN_DIAGNOSTIC_FORMAT);

  mon_diag_policy_init(&policy);
  apply(&policy, "--diagnostic-format=json");
  apply(&policy, "-Werror=incomplete-patterns");
  assert(mon_diag_warning_enabled(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH));
  assert(mon_diag_effective_severity(
             &policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH) == MON_DIAG_ERROR);
  char output[1024];
  bool failed = false;
  assert(emit_to_buffer(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH,
                        "pattern says \"no\"\n", &failed, output,
                        sizeof(output)));
  assert(failed);
  assert(strstr(output, "\"code\":\"MON-02001\""));
  assert(strstr(output, "\"severity\":\"error\""));
  assert(strstr(output, "warning_flag\":\"-Wincomplete-patterns\""));
  assert(strstr(output, "original_severity\":\"warning\""));
  assert(strstr(output, "pattern says \\\"no\\\"\\n"));
  assert(strstr(output, "\"line\":7,\"column\":3,\"end_line\":7,"
                        "\"end_column\":9"));

  apply(&policy, "-Wno-error=incomplete-patterns");
  assert(mon_diag_effective_severity(
             &policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH) == MON_DIAG_WARNING);
  apply(&policy, "-Werror");
  assert(mon_diag_effective_severity(
             &policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH) == MON_DIAG_WARNING);
  apply(&policy, "-Werror=incomplete-patterns");
  assert(mon_diag_effective_severity(
             &policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH) == MON_DIAG_ERROR);
  apply(&policy, "-Wno-error=incomplete-patterns");
  assert(mon_diag_effective_severity(
             &policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH) == MON_DIAG_WARNING);
  apply(&policy, "-Wno-error");
  assert(mon_diag_effective_severity(
             &policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH) == MON_DIAG_WARNING);

  mon_diag_policy_init(&policy);
  apply(&policy, "-Wall");
  assert(emit_to_buffer(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH, "warn",
                        &failed, output, sizeof(output)));
  assert(!failed);
  assert(strstr(output, "warning[MON-02001]"));
  assert(strstr(output, "[-Wincomplete-patterns]"));
  apply(&policy, "-Werror");
  assert(emit_to_buffer(&policy, MON_DIAG_INCOMPLETE_PATTERN_MATCH, "warn",
                        &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "error[MON-02001]"));

  mon_diag_policy_init(&policy);
  assert(emit_to_buffer(&policy, MON_DIAG_PATTERN_PARSER_RECOVERY,
                        "pattern parser recovered", &failed, output,
                        sizeof(output)));
  assert(!failed);
  assert(strstr(output, "warning[MON-02031]"));

  assert(emit_source_to_buffer(&policy, MON_DIAG_UNEXPECTED_TOKEN_IN_EXPRESSION,
                               "expected expression", "foo bar\n", &failed,
                               output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "source.mon:1:5"));
  assert(strstr(output, "1 | foo bar"));
  assert(strstr(output, "|     ^~~"));
  assert(emit_source_to_buffer(&policy, MON_DIAG_UNEXPECTED_TOKEN_IN_EXPRESSION,
                               "invalid token", "\tλxy\n", &failed, output,
                               sizeof(output)));
  assert(failed);
  assert(strchr(output, '\t') == NULL);
  assert(strstr(output, "λxy"));
  char expected_marker[32] = "      | ";
  memset(expected_marker + strlen(expected_marker), ' ', 10);
  expected_marker[18] = '^';
  expected_marker[19] = '\0';
  assert(strstr(output, expected_marker));

  {
    const char unsafe_source[] = {'a', '\x1b', ' ', (char)0xff,
                                  'z', '\n',   '\0'};
    assert(emit_source_to_buffer(
        &policy, MON_DIAG_UNEXPECTED_TOKEN_IN_EXPRESSION, "invalid source byte",
        unsafe_source, &failed, output, sizeof(output)));
    assert(failed);
    assert(strstr(output, "a\\x1B \\xFFz"));
    assert(strchr(output, '\x1b') == NULL);
    assert(strchr(output, (char)0xff) == NULL);
    assert(strstr(output, expected_marker));
  }

  {
    const char unsafe_file[] = {'d',        'i',    'r',  '/',
                                (char)0xff, '\x1b', '\n', '\0'};
    const char unsafe_message[] = {'b', 'a', 'd', '\x1b', (char)0xff, '\0'};
    assert(emit_with_file_to_buffer(
        &policy, MON_DIAG_UNEXPECTED_TOKEN_IN_EXPRESSION, unsafe_file,
        unsafe_message, &failed, output, sizeof(output)));
    assert(failed);
    assert(strstr(output, "dir/\\xFF\\x1B\\x0A:7:3:"));
    assert(strstr(output, "bad\\x1B\\xFF"));
    assert(strchr(output, '\x1b') == NULL);
    assert(strchr(output, (char)0xff) == NULL);
  }

  mon_diag_policy_init(&policy);
  apply(&policy, "--diagnostic-format=json");
  {
    const char invalid_utf8_message[] = {'b', 'a', 'd', ' ', (char)0xff, '\0'};
    assert(emit_to_buffer(&policy, MON_DIAG_UNEXPECTED_TOKEN_IN_EXPRESSION,
                          invalid_utf8_message, &failed, output,
                          sizeof(output)));
    assert(failed);
    assert(strstr(output, "\"message\":\"bad \\uFFFD\""));
    assert(strchr(output, (char)0xff) == NULL);
  }

  mon_diag_policy_init(&policy);
  assert(emit_to_buffer(&policy, MON_DIAG_RUNTIME_REFINEMENT_CHECK,
                        "runtime refinement check", &failed, output,
                        sizeof(output)));
  assert(!failed);
  assert(strstr(output, "information[MON-00293]"));

  assert(emit_to_buffer(&policy, MON_DIAG_INFERENCE_HOLE_UNSOLVED,
                        "inference hole remains", &failed, output,
                        sizeof(output)));
  assert(!failed);
  assert(strstr(output, "hint[MON-00294]"));

  assert(emit_to_buffer(&policy, (MonDiagnosticId)UINT32_MAX,
                        "must not be emitted under an unknown ID", &failed,
                        output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "internal compiler error[MON-90040]"));
  assert(strstr(output, "unregistered diagnostic ID 4294967295"));

  assert(emit_to_buffer(&policy, MON_DIAG_FFI_INLINE_FIELD,
                        "retired diagnostic must not be emitted", &failed,
                        output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "internal compiler error[MON-90041]"));
  assert(strstr(output, "retired diagnostic ID 297"));
  assert(emit_to_buffer(
      &policy, MON_DIAG_INTERNAL_READER_RECOVERY_STATE_INVALID,
      "reader cleanup state is inconsistent", &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "internal compiler error[MON-90042]"));
  assert(
      emit_to_buffer(&policy, MON_DIAG_INTERNAL_EMBED_CONS_SLAB_INVALID,
                     "embedding runtime cons-slab bookkeeping is inconsistent",
                     &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "internal compiler error[MON-90043]"));
  assert(emit_to_buffer(&policy, MON_DIAG_CODEGEN_FAILED,
                        "retired broad codegen fallback must not be emitted",
                        &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "internal compiler error[MON-90041]"));
  assert(strstr(output, "retired diagnostic ID 181"));
  assert(emit_to_buffer(&policy, MON_DIAG_SOURCE_PARSE_FAILED,
                        "retired source parse fallback must not be emitted",
                        &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "retired diagnostic ID 148"));
  assert(emit_to_buffer(&policy, MON_DIAG_TYPE_INFERENCE_FAILED,
                        "retired type inference fallback must not be emitted",
                        &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "retired diagnostic ID 149"));

  char *formatted = NULL;
  assert(mon_diag_format_source_with_help(
      &policy, (MonDiagnosticId)UINT32_MAX, "source.mon", 0, 0, 0, 0,
      "unknown diagnostic", NULL, NULL, &formatted, &failed));
  assert(failed);
  assert(formatted);
  assert(strstr(formatted, "internal compiler error[MON-90040]"));
  free(formatted);

  mon_diag_policy_init(&policy);
  apply(&policy, "--diagnostic-format=json");
  apply(&policy, "-Wno-everything");
  assert(emit_to_buffer(&policy, MON_DIAG_UNKNOWN_WARNING_OPTION, "bad flag",
                        &failed, output, sizeof(output)));
  assert(failed);
  assert(strstr(output, "\"schema_version\":1"));
  assert(strstr(output, "\"severity\":\"error\""));
  assert(strstr(output, "\"original_severity\":\"error\""));

  mon_diag_policy_init(&policy);
  assert(concurrent_records_are_atomic(&policy));

  return 0;
}
