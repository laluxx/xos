#include "compiler_diagnostic.h"

#include <stdlib.h>

/*
 * Keep the standalone failure handlers in their own archive member. The REPL
 * supplies recovery-aware versions, so its executable does not extract this
 * object. Compiled programs do extract it, giving COFF and ELF linkers the
 * same strong runtime symbols without platform-specific weak linkage.
 */
void __monad_runtime_error(const char *file, long line, long col,
                           const char *msg) {
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_RUNTIME_FAILURE,
                      file ? file : "<input>", line > 0 ? (uint32_t)line : 0,
                      col > 0 ? (uint32_t)col : 0, 0, 0, msg);
  abort();
}

void __monad_assert_fail(const char *label) {
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_RUNTIME_ASSERTION_FAILED,
                      "<input>", 0, 0, 0, 0, label);
  abort();
}
