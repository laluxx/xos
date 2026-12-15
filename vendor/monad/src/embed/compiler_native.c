#include "compiler_internal.h"
#include "native_compile.h"

#include <stdio.h>
#include <string.h>

static bool build_native(const MonadCompilationUnit *unit, void **product,
                         monad_compiler_hook_failure_t *failure) {
  MonadNativeBuildError native = {0};
  if (monad_native_image_build((MonadCompilationUnit *)unit,
                               (MonadNativeImage **)product, &native))
    return true;
  if (!failure)
    return false;
  failure->status = native.status;
  failure->definition = native.definition;
  failure->line = native.line;
  failure->column = native.column;
  failure->end_column = native.end_column;
  switch (native.stage) {
  case MONAD_NATIVE_BUILD_QTT:
    failure->phase = MONAD_COMPILER_PHASE_QTT;
    failure->diagnostic_id = MON_DIAG_NATIVE_QTT_CERTIFICATION_FAILED;
    break;
  case MONAD_NATIVE_BUILD_CODEGEN:
    failure->phase = MONAD_COMPILER_PHASE_CODEGEN;
    failure->diagnostic_id = native.diagnostic_id != MON_DIAG_NONE
                                 ? native.diagnostic_id
                                 : MON_DIAG_INTERNAL_NATIVE_EMISSION_FAILED;
    break;
  case MONAD_NATIVE_BUILD_VERIFY:
    failure->phase = MONAD_COMPILER_PHASE_CODEGEN;
    failure->diagnostic_id = native.diagnostic_id != MON_DIAG_NONE
                                 ? native.diagnostic_id
                                 : MON_DIAG_INTERNAL_INVALID_LLVM_IR;
    break;
  case MONAD_NATIVE_BUILD_ORC:
    failure->phase = MONAD_COMPILER_PHASE_CODEGEN;
    failure->diagnostic_id = MON_DIAG_INTERNAL_LLVM_ORC_FAILURE;
    break;
  case MONAD_NATIVE_BUILD_ABI:
  case MONAD_NATIVE_BUILD_NONE:
  default:
    failure->phase = MONAD_COMPILER_PHASE_CODEGEN;
    failure->diagnostic_id = MON_DIAG_NATIVE_ABI_UNSUPPORTED;
    break;
  }
  const char *message =
      native.message[0] ? native.message : "native compilation failed";
  size_t capacity = sizeof(failure->message) - 1;
  size_t used = strlen(message);
  if (used > capacity)
    used = capacity;
  memcpy(failure->message, message, used);

  if (native.definition && used < capacity) {
    static const char prefix[] = " (definition: ";
    size_t fragment_length = sizeof(prefix) - 1;
    if (fragment_length > capacity - used)
      fragment_length = capacity - used;
    memcpy(failure->message + used, prefix, fragment_length);
    used += fragment_length;

    fragment_length = strlen(native.definition);
    if (fragment_length > capacity - used)
      fragment_length = capacity - used;
    memcpy(failure->message + used, native.definition, fragment_length);
    used += fragment_length;
    if (used < capacity)
      failure->message[used++] = ')';
  }
  failure->message[used] = '\0';
  return false;
}

monad_status_t monad_compiler_analyze_native_source(
    monad_compiler_session_t *session, const monad_compiler_source_t *source,
    monad_compiler_diagnostic_set_t **diagnostics,
    monad_compiler_environment_t **environment, MonadNativeImage **image,
    const monad_compiler_native_import_t *imports, size_t import_count,
    bool *imported, monad_error_t *error) {
  return monad_compiler_analyze_source_hook_imports(
      session, source, diagnostics, environment, build_native, imports,
      import_count, imported, (void **)image, error);
}
