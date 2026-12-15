/// a64_object.h — AAPCS64 scalar HIR ELF64 object emission
//// Public contract
#ifndef MONAD_EMIT_A64_OBJECT_H
#define MONAD_EMIT_A64_OBJECT_H
#include "hir.h"
/* The first AArch64 vertical slice accepts integer/boolean SSA without PHIs,
 * <=8 integer arguments, direct named calls, and ELF64 relocations. A rejected
 * instruction NEVER triggers a host-target or interpreted fallback. */
bool hir_a64_emit_elf(const hir_module_t *module, const char *path,
                      char *err, size_t err_len);
#endif
