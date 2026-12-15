#ifndef MONAD_COMPILER_INTERNAL_H
#define MONAD_COMPILER_INTERNAL_H

#include "frontend_transaction.h"
#include "include/monad/compiler.h"

typedef struct monad_compiler_hook_failure {
  monad_status_t status;
  monad_compiler_phase_t phase;
  MonDiagnosticId diagnostic_id;
  /* Borrowed while the caller translates this failure, before unit teardown. */
  const char *definition;
  int line;
  int column;
  int end_column;
  char message[2048];
} monad_compiler_hook_failure_t;

typedef bool (*monad_compiler_unit_hook_t)(
    const MonadCompilationUnit *unit, void **product,
    monad_compiler_hook_failure_t *failure);

typedef struct monad_compiler_native_import {
  const char *name;
  /* Wisp application arity, derived from the validated host signature. */
  int arity;
  monad_native_address_t address;
  monad_native_import_t *lifetime;
} monad_compiler_native_import_t;

monad_status_t monad_compiler_analyze_source_hook(
    monad_compiler_session_t *session, const monad_compiler_source_t *source,
    monad_compiler_diagnostic_set_t **diagnostics,
    monad_compiler_environment_t **environment, monad_compiler_unit_hook_t hook,
    void **product, monad_error_t *error);
monad_status_t monad_compiler_analyze_source_hook_imports(
    monad_compiler_session_t *session, const monad_compiler_source_t *source,
    monad_compiler_diagnostic_set_t **diagnostics,
    monad_compiler_environment_t **environment, monad_compiler_unit_hook_t hook,
    const monad_compiler_native_import_t *imports, size_t import_count,
    bool *imported, void **product, monad_error_t *error);

#endif
