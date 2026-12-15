/// runtime_abi.c — canonical runtime-helper semantics for Emit
//// Catalog construction and lookup
/*
 * The runtime ABI is an optimization trust boundary.  A helper's textual
 * symbol is mapped once to a typed identity and one conservative operational
 * effect summary.  Unknown symbols are never guessed: they remain external,
 * potentially effectful calls.
 */
#include "runtime_abi.h"
#include "ir_internal.h"

#include <string.h>

typedef struct {
  const char *symbol;
  unsigned effects;
} monad_runtime_helper_info_t;

static const monad_runtime_helper_info_t monad_runtime_helpers[MONAD_RUNTIME_COUNT] = {
    [MONAD_RUNTIME_UNKNOWN] = {NULL, 0},
#define MONAD_RUNTIME_HELPER(id, symbol, effects) \
    [MONAD_RUNTIME_##id] = {symbol, effects},
#include "runtime_abi.def"
#undef MONAD_RUNTIME_HELPER
};

monad_runtime_helper_t monad_runtime_helper_lookup(const char *symbol) {
  if (!symbol || !symbol[0])
    return MONAD_RUNTIME_UNKNOWN;

  /* runtime_abi.def is lexicographically sorted; keep lookup O(log n). */
  size_t lo = 1;
  size_t hi = MONAD_RUNTIME_COUNT;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    int cmp = strcmp(symbol, monad_runtime_helpers[mid].symbol);
    if (cmp == 0)
      return (monad_runtime_helper_t)mid;
    if (cmp < 0)
      hi = mid;
    else
      lo = mid + 1;
  }
  return MONAD_RUNTIME_UNKNOWN;
}

const char *monad_runtime_helper_symbol(monad_runtime_helper_t helper) {
  if (helper <= MONAD_RUNTIME_UNKNOWN || helper >= MONAD_RUNTIME_COUNT)
    return NULL;
  return monad_runtime_helpers[helper].symbol;
}

unsigned monad_runtime_helper_effects(monad_runtime_helper_t helper) {
  if (helper <= MONAD_RUNTIME_UNKNOWN || helper >= MONAD_RUNTIME_COUNT)
    return IR_EFFECT_CALL | IR_EFFECT_FFI | IR_EFFECT_UNKNOWN_SIDE_EFFECT;
  return monad_runtime_helpers[helper].effects;
}

bool monad_runtime_symbol_is(const char *symbol, monad_runtime_helper_t helper) {
  return helper > MONAD_RUNTIME_UNKNOWN && helper < MONAD_RUNTIME_COUNT &&
         monad_runtime_helper_lookup(symbol) == helper;
}

//// Catalog invariants
unsigned ir_effect_known_mask(void) {
  return IR_EFFECT_READ_LOCAL | IR_EFFECT_WRITE_LOCAL | IR_EFFECT_CALL |
         IR_EFFECT_CONTROL | IR_EFFECT_READ_MEMORY | IR_EFFECT_WRITE_MEMORY |
         IR_EFFECT_MAY_TRAP | IR_EFFECT_VOLATILE | IR_EFFECT_ALLOCATION |
         IR_EFFECT_UNKNOWN_SIDE_EFFECT | IR_EFFECT_IO | IR_EFFECT_THREAD |
         IR_EFFECT_FFI | IR_EFFECT_FENV;
}

bool monad_runtime_abi_verify(char *err, size_t err_len) {
  const unsigned known = ir_effect_known_mask();
  const char *previous = NULL;
  for (size_t i = 1; i < MONAD_RUNTIME_COUNT; ++i) {
    const monad_runtime_helper_info_t *entry = &monad_runtime_helpers[i];
    if (!entry->symbol || !entry->symbol[0])
      return ir_err(err, err_len,
                    "emit runtime ABI: empty helper symbol at %zu", i);
    if (previous && strcmp(previous, entry->symbol) >= 0)
      return ir_err(err, err_len,
                    "emit runtime ABI: helper table is not strictly sorted at %s",
                    entry->symbol);
    if ((entry->effects & IR_EFFECT_CALL) == 0)
      return ir_err(err, err_len,
                    "emit runtime ABI: helper %s lacks CALL effect",
                    entry->symbol);
    if ((entry->effects & ~known) != 0)
      return ir_err(err, err_len,
                    "emit runtime ABI: helper %s has unknown effects 0x%x",
                    entry->symbol, entry->effects & ~known);
    if (monad_runtime_helper_lookup(entry->symbol) !=
        (monad_runtime_helper_t)i)
      return ir_err(err, err_len,
                    "emit runtime ABI: lookup mismatch for helper %s",
                    entry->symbol);
    previous = entry->symbol;
  }
  if (err && err_len)
    err[0] = '\0';
  return true;
}

//// IR effect queries
unsigned ir_call_effect_summary(const ir_inst_t *inst) {
  if (!inst || inst->op != IR_CALL)
    return IR_EFFECT_NONE;
  monad_runtime_helper_t helper = monad_runtime_helper_lookup(inst->symbol);
  return monad_runtime_helper_effects(helper);
}

unsigned ir_effective_effects(const ir_inst_t *inst) {
  if (!inst)
    return IR_EFFECT_NONE;
  if (inst->op == IR_CALL) {
    /*
     * Verified interprocedural summaries on user calls outrank runtime lookup.
     * Deserialization erases this authority, so only locally reconstructed
     * EFFECTS_KNOWN metadata can enter this branch.
     */
    if (inst->flags & IR_INST_F_EFFECTS_KNOWN)
      return inst->effects;
    return ir_call_effect_summary(inst);
  }
  return inst->effects | ir_inst_effects(inst);
}

bool ir_effect_summary(const ir_func_t *f, unsigned *out_mask,
                       size_t *out_reads, size_t *out_writes,
                       size_t *out_calls) {
  if (!f || !out_mask)
    return false;
  unsigned mask = 0;
  size_t reads = 0;
  size_t writes = 0;
  size_t calls = 0;
  for (size_t i = 0; i < f->len; ++i) {
    unsigned effects = ir_effective_effects(&f->data[i]);
    mask |= effects;
    if (effects & (IR_EFFECT_READ_LOCAL | IR_EFFECT_READ_MEMORY))
      ++reads;
    if (effects & (IR_EFFECT_WRITE_LOCAL | IR_EFFECT_WRITE_MEMORY))
      ++writes;
    if (effects & IR_EFFECT_CALL)
      ++calls;
  }
  *out_mask = mask;
  if (out_reads)
    *out_reads = reads;
  if (out_writes)
    *out_writes = writes;
  if (out_calls)
    *out_calls = calls;
  return true;
}
