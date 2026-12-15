/// runtime_abi.h — canonical Monad runtime-helper vocabulary
//// Identity, effects, and symbol classification
#ifndef MONADC_EMIT_RUNTIME_ABI_H
#define MONADC_EMIT_RUNTIME_ABI_H

#include "ir.h"

#include <stdbool.h>
#include <stddef.h>

/*
 * Runtime helper identity is deliberately typed.  Optimizers must not scatter
 * string comparisons for helper semantics: the symbol spelling, operational
 * effects, and helper identity are owned by runtime_abi.def.
 */
typedef enum {
  MONAD_RUNTIME_UNKNOWN = 0,
#define MONAD_RUNTIME_HELPER(id, symbol, effects) MONAD_RUNTIME_##id,
#include "runtime_abi.def"
#undef MONAD_RUNTIME_HELPER
  MONAD_RUNTIME_COUNT
} monad_runtime_helper_t;

#define MONAD_RUNTIME_SYMBOL_PREFIX "rt_"
#define MONAD_RUNTIME_ENTRY_SYMBOL "rt_main"

monad_runtime_helper_t monad_runtime_helper_lookup(const char *symbol);
const char *monad_runtime_helper_symbol(monad_runtime_helper_t helper);
unsigned monad_runtime_helper_effects(monad_runtime_helper_t helper);
bool monad_runtime_symbol_is(const char *symbol, monad_runtime_helper_t helper);
bool monad_runtime_abi_verify(char *err, size_t err_len);

#endif /* MONADC_EMIT_RUNTIME_ABI_H */
