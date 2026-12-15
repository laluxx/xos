/// opt_facts.c — scalar facts, induction simplification, and bounds proofs
//// Conservative fact propagation
/*
 * Local facts are optimizer evidence, never serialized authority.  This unit
 * owns bounded scalar reasoning used to justify null/alignment, induction, and
 * bounds-check transformations before the verifier re-establishes IR validity.
 */
#include "../compiler_diagnostic.h"
#include "emit_compat.h"
#include "emit_internal.h"
#include "ir_internal.h"
#include "opt_loop.h"
#include "opt_util.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool ir_advanced_fact_singleton(const ir_value_fact_t *fact,
                                       int64_t *value) {
  if (!fact || !value)
    return false;
  if (fact->known_const) {
    *value = fact->const_value;
    return true;
  }
  if (fact->range.has_min && fact->range.has_max &&
      fact->range.min == fact->range.max) {
    *value = fact->range.min;
    return true;
  }
  return false;
}

//// Scalar facts and induction simplification
/*
 * Null/alignment fact seed: after `x != 0` / `x > 0` compare+branch, mark the
 * compared value's range as excluding zero when the true edge is taken. We
 * only strengthen instruction-local range metadata on the compare result and
 * on proven non-zero AND masks (low-bit alignment).
 */
bool ir_null_align_facts(ir_func_t *f) {
  if (!f || f->next_value <= 0)
    return true;
  ir_value_fact_t *facts =
      native_calloc_array((size_t)f->next_value, sizeof(*facts));
  if (!facts || !ir_analyze_values(f, facts, (size_t)f->next_value, NULL, 0)) {
    free(facts);
    return false;
  }
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    /*
     * (x & (align-1)) == 0 for power-of-two align → alignment fact on range of
     * the AND result is already 0..mask; nothing to rewrite. Strengthen known
     * non-null: if a value is proven > 0 by range, attach min=1 when missing.
     */
    if (in->dst >= 0 && in->dst < f->next_value) {
      const ir_range_t *r = &facts[in->dst].range;
      if (r->has_min && r->min > 0 && !in->range.has_min) {
        in->range.has_min = true;
        in->range.min = r->min;
        if (r->has_max) {
          in->range.has_max = true;
          in->range.max = r->max;
        }
      }
    }
    /*
     * Known-bits upper bound: x & non-negative mask is always in
     * [0, mask], even when the mask is not the all-low-bits form.
     * This is the useful fact for parity/bit-field consumers.
     */
    if (in->op == IR_AND_I64 && in->b >= 0 && in->b < f->next_value &&
        facts[in->b].known_const && facts[in->b].const_value >= 0) {
      int64_t mask = facts[in->b].const_value;
      in->range.has_min = true;
      in->range.has_max = true;
      in->range.min = 0;
      in->range.max = mask;
    }
    int64_t rhs_singleton = 0;
    bool rhs_is_singleton =
        in->b >= 0 && in->b < f->next_value &&
        ir_advanced_fact_singleton(&facts[in->b], &rhs_singleton);
    if (in->op == IR_MOD_I64 && rhs_is_singleton && rhs_singleton != 0 &&
        rhs_singleton != INT64_MIN && facts[in->a].range.has_min &&
        facts[in->a].range.min >= 0) {
      int64_t mod = rhs_singleton < 0 ? -rhs_singleton : rhs_singleton;
      in->range.has_min = true;
      in->range.has_max = true;
      in->range.min = 0;
      in->range.max = mod - 1;
      /*
       * A non-negative dividend that cannot reach the modulus is unchanged
       * by the operation (a % m == a), so keep the tighter dividend bound
       * instead of widening to m-1.
       */
      if (facts[in->a].range.has_max && facts[in->a].range.max < mod - 1)
        in->range.max = facts[in->a].range.max;
    }
    if (in->op == IR_SAR_I64 && rhs_is_singleton && rhs_singleton >= 0 &&
        rhs_singleton < 64 && facts[in->a].range.has_min &&
        facts[in->a].range.min >= 0 && facts[in->a].range.has_max) {
      unsigned shift = (unsigned)rhs_singleton;
      in->range.has_min = true;
      in->range.has_max = true;
      in->range.min = facts[in->a].range.min >> shift;
      in->range.max = facts[in->a].range.max >> shift;
    }
    if (in->op == IR_SHL_I64 && rhs_is_singleton && rhs_singleton >= 0 &&
        rhs_singleton < 63 && facts[in->a].range.has_min &&
        facts[in->a].range.min >= 0 && facts[in->a].range.has_max &&
        facts[in->a].range.max <= (INT64_MAX >> (unsigned)rhs_singleton)) {
      unsigned shift = (unsigned)rhs_singleton;
      in->range.has_min = true;
      in->range.has_max = true;
      in->range.min = facts[in->a].range.min << shift;
      in->range.max = facts[in->a].range.max << shift;
    }
  }
  free(facts);
  return true;
}

/*
 * Induction simplification seed: i = i + C with C const → keep as add (already
 * strength-reduced when C is power-of-two related). Detect `x - x` style and
 * `phi` self-add of constant step already handled by SCCP/peephole. Here we
 * fold `(i + c) - c` and `(i - c) + c` via local e-graph style peep.
 */
bool ir_iv_simplify(ir_func_t *f) {
  if (!f || f->len < 2)
    return true;
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->dst < 0 || in->a < 0 || in->b < 0)
      continue;
    /*
     * (x + c) - c  or  (x - c) + c → x when c is the same SSA const use.
     */
    if (in->op != IR_ADD_I64 && in->op != IR_SUB_I64)
      continue;
    /*
     * Look for def of a as ADD/SUB with same const b.
     */
    for (size_t j = i; j > 0; --j) {
      const ir_inst_t *def = &f->data[j - 1];
      if (def->dst != in->a)
        continue;
      if (def->op == IR_ADD_I64 && in->op == IR_SUB_I64 && def->b == in->b &&
          def->b >= 0) {
        ir_make_copy(in, def->a);
      } else if (def->op == IR_SUB_I64 && in->op == IR_ADD_I64 &&
                 def->b == in->b && def->b >= 0) {
        ir_make_copy(in, def->a);
      }
      break;
    }
  }
  return true;
}

static int ir_value_skip_copies(const ir_func_t *f, const int *defs,
                                int value) {
  for (int depth = 0;
       f && defs && value >= 0 && value < f->next_value && depth < 16;
       ++depth) {
    int def_i = defs[value];
    if (def_i < 0)
      break;
    const ir_inst_t *def = &f->data[def_i];
    if (def->op != IR_COPY || def->a < 0)
      break;
    value = def->a;
  }
  return value;
}

static bool ir_const_i64_value(const ir_func_t *f, const int *defs, int value,
                               int64_t *out) {
  value = ir_value_skip_copies(f, defs, value);
  if (!f || !defs || value < 0 || value >= f->next_value)
    return false;
  int def_i = defs[value];
  if (def_i < 0)
    return false;
  const ir_inst_t *def = &f->data[def_i];
  if (def->op != IR_CONST_I64)
    return false;
  if (out)
    *out = def->imm;
  return true;
}

static bool ir_scaled_base(const ir_func_t *f, const int *defs, int value,
                           int *base_out, unsigned *scale_out) {
  value = ir_value_skip_copies(f, defs, value);
  if (!f || !defs || value < 0 || value >= f->next_value)
    return false;
  int def_i = defs[value];
  if (def_i >= 0) {
    const ir_inst_t *def = &f->data[def_i];
    int64_t scale = 0;
    if (def->op == IR_SHL_I64 && ir_const_i64_value(f, defs, def->b, &scale) &&
        scale >= 0 && scale < 31) {
      *base_out = ir_value_skip_copies(f, defs, def->a);
      *scale_out = (unsigned)1u << (unsigned)scale;
      return true;
    }
    if (def->op == IR_MUL_I64) {
      if (ir_const_i64_value(f, defs, def->a, &scale) && scale > 0 &&
          (uint64_t)scale <= UINT_MAX) {
        *base_out = ir_value_skip_copies(f, defs, def->b);
        *scale_out = (unsigned)scale;
        return true;
      }
      if (ir_const_i64_value(f, defs, def->b, &scale) && scale > 0 &&
          (uint64_t)scale <= UINT_MAX) {
        *base_out = ir_value_skip_copies(f, defs, def->a);
        *scale_out = (unsigned)scale;
        return true;
      }
    }
  }
  *base_out = value;
  *scale_out = 1;
  return true;
}

static bool ir_values_same_at(const ir_func_t *f, const int *defs, int a, int b,
                              size_t at) {
  a = ir_value_skip_copies(f, defs, a);
  b = ir_value_skip_copies(f, defs, b);
  return (a >= 0 && a == b) || ir_operands_same_value(f, a, b, at);
}

static bool ir_value_is_minus_one_from(const ir_func_t *f, const int *defs,
                                       int value, int base, size_t at) {
  value = ir_value_skip_copies(f, defs, value);
  base = ir_value_skip_copies(f, defs, base);
  if (!f || !defs || value < 0 || value >= f->next_value)
    return false;
  int def_i = defs[value];
  if (def_i < 0)
    return false;
  const ir_inst_t *def = &f->data[def_i];
  int64_t c = 0;
  if (def->op == IR_SUB_I64 && ir_values_same_at(f, defs, def->a, base, at) &&
      ir_const_i64_value(f, defs, def->b, &c) && c == 1)
    return true;
  if (def->op == IR_ADD_I64 && ir_values_same_at(f, defs, def->a, base, at) &&
      ir_const_i64_value(f, defs, def->b, &c) && c == -1)
    return true;
  if (def->op == IR_ADD_I64 && ir_values_same_at(f, defs, def->b, base, at) &&
      ir_const_i64_value(f, defs, def->a, &c) && c == -1)
    return true;
  return false;
}

static size_t ir_previous_non_nop(const ir_func_t *f, size_t i) {
  while (i > 0) {
    --i;
    if (f->data[i].op != IR_NOP)
      return i;
  }
  return SIZE_MAX;
}

static size_t ir_label_pred_count(const ir_func_t *f, int label,
                                  size_t label_i) {
  size_t count = 0;
  for (size_t i = 0; f && i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if ((in->op == IR_BR || in->op == IR_BR_IF) && in->imm == label)
      ++count;
  }
  size_t prev = ir_previous_non_nop(f, label_i);
  if (prev != SIZE_MAX) {
    ir_op_t op = f->data[prev].op;
    if (op != IR_BR && op != IR_RET)
      ++count;
  }
  return count;
}

static bool ir_cmp_proves_index_in_len(const ir_func_t *f, const int *defs,
                                       const ir_inst_t *cmp, bool true_edge,
                                       int index, int len, size_t at) {
  if (!cmp || cmp->op != IR_CMP_I64)
    return false;
  int lhs = ir_value_skip_copies(f, defs, cmp->a);
  int rhs = ir_value_skip_copies(f, defs, cmp->b);
  index = ir_value_skip_copies(f, defs, index);
  len = ir_value_skip_copies(f, defs, len);
  if (!ir_values_same_at(f, defs, lhs, index, at))
    return false;
  if (true_edge) {
    if (cmp->cmp == IR_CMP_LT && ir_values_same_at(f, defs, rhs, len, at))
      return true;
    return cmp->cmp == IR_CMP_LE &&
           ir_value_is_minus_one_from(f, defs, rhs, len, at);
  }
  if (cmp->cmp == IR_CMP_GE && ir_values_same_at(f, defs, rhs, len, at))
    return true;
  return cmp->cmp == IR_CMP_GT &&
         ir_value_is_minus_one_from(f, defs, rhs, len, at);
}

static const ir_inst_t *ir_branch_cmp(const ir_func_t *f, const int *defs,
                                      const ir_inst_t *br) {
  if (!f || !defs || !br || br->op != IR_BR_IF)
    return NULL;
  int cond = ir_value_skip_copies(f, defs, br->a);
  if (cond < 0 || cond >= f->next_value)
    return NULL;
  int def_i = defs[cond];
  return def_i >= 0 ? &f->data[def_i] : NULL;
}

static bool ir_guard_proves_index_in_len(const ir_func_t *f, const int *defs,
                                         size_t label_i, int label, int index,
                                         int len, size_t at) {
  if (ir_label_pred_count(f, label, label_i) != 1)
    return false;
  size_t prev = ir_previous_non_nop(f, label_i);
  if (prev != SIZE_MAX) {
    const ir_inst_t *br = &f->data[prev];
    if (br->op == IR_BR_IF && br->imm != label) {
      const ir_inst_t *cmp = ir_branch_cmp(f, defs, br);
      if (ir_cmp_proves_index_in_len(f, defs, cmp, false, index, len, at))
        return true;
    }
  }
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *br = &f->data[i];
    if (br->op != IR_BR_IF || br->imm != label)
      continue;
    const ir_inst_t *cmp = ir_branch_cmp(f, defs, br);
    return ir_cmp_proves_index_in_len(f, defs, cmp, true, index, len, at);
  }
  return false;
}

static bool ir_bounds_check_guard_safe(const ir_func_t *f, const int *defs,
                                       size_t check_i, size_t label_i,
                                       int label) {
  const ir_inst_t *check = &f->data[check_i];
  if (check->op != IR_BOUNDS_CHECK || check->c < 0)
    return false;
  int index = -1, len = -1;
  unsigned index_shift = 0, len_shift = 0;
  if (!ir_scaled_base(f, defs, check->b, &index, &index_shift) ||
      !ir_scaled_base(f, defs, check->c, &len, &len_shift) ||
      index_shift != len_shift)
    return false;
  return ir_guard_proves_index_in_len(f, defs, label_i, label, index, len,
                                      check_i);
}

static bool ir_bce_trace_enabled(void) { return trace_enabled("TRACE_BCE"); }

static void ir_bce_trace(const ir_func_t *f, size_t pc, const char *status,
                         const char *reason);

static bool ir_bounds_check_same_operands(const ir_inst_t *a,
                                          const ir_inst_t *b) {
  return a && b && a->op == IR_BOUNDS_CHECK && b->op == IR_BOUNDS_CHECK &&
         a->a == b->a && a->b == b->b && a->c == b->c && a->imm == b->imm;
}

/*
 * Remove a bounds check when an identical check dominates it.  SSA operands
 * cannot change between the two checks, and reaching the later check proves
 * the earlier one already succeeded, so this preserves both safety and trap
 * ordering while avoiding repeated checks across common CFG joins/blocks.
 */
static bool ir_remove_dominated_bounds_checks(ir_func_t *f) {
  if (!f || f->len == 0)
    return true;
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(f, &cfg))
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *check = &f->data[i];
    if (check->op != IR_BOUNDS_CHECK)
      continue;
    size_t use_block = cfg.inst_block[i];
    for (size_t j = 0; j < i; ++j) {
      const ir_inst_t *prior = &f->data[j];
      if (!ir_bounds_check_same_operands(prior, check))
        continue;
      size_t def_block = cfg.inst_block[j];
      if (!ir_cfg_dominates(&cfg, def_block, use_block))
        continue;
      ir_bce_trace(f, i, "eliminate",
                   "identical earlier bounds check dominates this check");
      ir_inst_discard(check);
      break;
    }
  }
  ir_cfg_free(&cfg);
  return true;
}

static void ir_bce_trace(const ir_func_t *f, size_t pc, const char *status,
                         const char *reason) {
  if (!ir_bce_trace_enabled())
    return;
  const ir_inst_t *in = f && pc < f->len ? &f->data[pc] : NULL;
  const char *file = in && in->debug.file ? in->debug.file : "<unknown>";
  unsigned line = in ? in->debug.line : 0;
  unsigned column = in ? in->debug.column : 0;
  char message[1024];
  snprintf(message, sizeof(message),
           "bounds-check elimination %s at instruction %zu "
           "(block heat=%" PRIu64 ", loop heat=%" PRIu64 "): %s",
           status ? status : "remark", pc, native_profile_block_hot(pc),
           native_profile_loop_hot(pc), reason ? reason : "none");
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_NATIVE_OPTIMIZER_REMARK, file,
                      line, column, 0, 0, message);
}

/*
 * Bounds-check elimination. The first case folds simple masked comparisons.
 * The second case removes lowered list/byte-buffer checks on the taken or
 * fall-through edge of a single-predecessor loop guard (`if i < len goto body`,
 * `if i <= len - 1 goto body`, `if i >= len goto exit`, or
 * `if i > len - 1 goto exit`) when the checked offset and dynamic byte length
 * share the same scale.
 */
bool ir_bounds_check_elim(ir_func_t *f) {
  if (!f || f->next_value <= 0)
    return true;
  bool *known = calloc((size_t)f->next_value, sizeof(bool));
  int64_t *value = calloc((size_t)f->next_value, sizeof(int64_t));
  int *defs = ir_build_defs(f);
  ir_value_fact_t *facts = calloc((size_t)f->next_value, sizeof(*facts));
  if (!known || !value || !defs || !facts) {
    free(known);
    free(value);
    free(defs);
    free(facts);
    return false;
  }
  bool have_facts = ir_analyze_values(f, facts, (size_t)f->next_value, NULL, 0);
  if (!ir_remove_dominated_bounds_checks(f)) {
    free(known);
    free(value);
    free(defs);
    free(facts);
    return false;
  }
  ir_scev_info_t scev = {0};
  bool have_scev = ir_scev_analyze(f, &scev);

  size_t current_label_i = SIZE_MAX;
  int current_label = -1;
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op == IR_LABEL) {
      current_label_i = i;
      current_label = (int)in->imm;
    }
    if (in->op == IR_BOUNDS_CHECK && current_label_i != SIZE_MAX &&
        ir_bounds_check_guard_safe(f, defs, i, current_label_i,
                                   current_label)) {
      ir_bce_trace(f, i, "eliminate",
                   "dominating loop guard proves index within length");
      *in = (ir_inst_t){.op = IR_NOP,
                        .dst = -1,
                        .a = -1,
                        .b = -1,
                        .c = -1,
                        .d = -1,
                        .e = -1,
                        .f = -1};
      continue;
    }
    if (in->op == IR_BOUNDS_CHECK && have_scev &&
        ir_scev_tbuf_bounds_check_safe(f, &scev, defs, i, in)) {
      ir_bce_trace(f, i, "eliminate",
                   "bounded affine tbuf offset is within tracked length");
      ir_inst_discard(in);
      continue;
    }

    if (in->op == IR_BOUNDS_CHECK && have_facts && in->b >= 0 &&
        in->b < f->next_value) {
      const ir_range_t *off = &facts[in->b].range;
      bool proven = off->has_min && off->has_max && off->min >= 0;
      if (proven && in->c >= 0 && in->c < f->next_value) {
        const ir_range_t *len = &facts[in->c].range;
        proven = len->has_min && len->min > 0 && off->max < len->min;
      } else if (proven && in->c < 0) {
        proven = in->imm > 0 && off->max < in->imm;
      } else {
        proven = false;
      }
      if (!proven && defs && in->b >= 0 && in->b < f->next_value &&
          defs[in->b] >= 0 && (size_t)defs[in->b] < f->len) {
        const ir_range_t *inst_off = &f->data[defs[in->b]].range;
        if (inst_off->has_min && inst_off->has_max && inst_off->min >= 0) {
          if (in->c >= 0 && in->c < f->next_value) {
            const ir_range_t *inst_len = &facts[in->c].range;
            if (!inst_len->has_min && defs[in->c] >= 0 &&
                (size_t)defs[in->c] < f->len)
              inst_len = &f->data[defs[in->c]].range;
            proven = inst_len->has_min && inst_len->min > 0 &&
                     inst_off->max < inst_len->min;
          } else if (in->c < 0) {
            proven = in->imm > 0 && inst_off->max < in->imm;
          }
        }
      }
      if (proven) {
        ir_bce_trace(f, i, "eliminate",
                     "retained range facts prove byte offset within length");
        ir_inst_discard(in);
        continue;
      }
    }
    if (in->op == IR_CONST_I64 && in->dst >= 0 && in->dst < f->next_value) {
      known[in->dst] = true;
      value[in->dst] = in->imm;
    }
    if (in->op != IR_CMP_I64 || in->a < 0 || in->b < 0)
      continue;
    if (in->cmp != IR_CMP_LT && in->cmp != IR_CMP_LE)
      continue;
    if (!known[in->b])
      continue;
    int64_t lim = value[in->b];
    /*
     * Find if a is AND with const mask.
     */
    for (size_t j = i; j > 0; --j) {
      const ir_inst_t *def = &f->data[j - 1];
      if (def->dst != in->a)
        continue;
      if (def->op == IR_AND_I64 && def->b >= 0 && known[def->b]) {
        int64_t mask = value[def->b];
        if (mask >= 0 && lim > 0 &&
            (in->cmp == IR_CMP_LT ? mask < lim : mask <= lim)) {
          *in = (ir_inst_t){
              .op = IR_CONST_I64,
              .dst = in->dst,
              .a = -1,
              .b = -1,
              .imm = 1,
              .range = {.has_min = true, .has_max = true, .min = 1, .max = 1}};
        }
      }
      break;
    }
  }
  if (ir_bce_trace_enabled()) {
    for (size_t i = 0; i < f->len; ++i) {
      const ir_inst_t *check = &f->data[i];
      if (check->op != IR_BOUNDS_CHECK)
        continue;
      const char *reason =
          "no recognized dominating guard discharges the check";
      if (have_facts && check->b >= 0 && check->b < f->next_value &&
          (!facts[check->b].range.has_min || !facts[check->b].range.has_max)) {
        reason = "checked offset has no retained range fact";
      } else if (have_facts && check->b >= 0 && check->b < f->next_value &&
                 facts[check->b].range.has_min &&
                 facts[check->b].range.min < 0) {
        reason = "checked offset may be negative";
      } else if (check->c >= 0 && have_facts && check->c < f->next_value &&
                 (!facts[check->c].range.has_min ||
                  !facts[check->c].range.has_max)) {
        reason = "dynamic length has no retained range fact";
      } else if (check->c >= 0 && have_facts && check->b >= 0 &&
                 check->b < f->next_value && check->c < f->next_value &&
                 facts[check->b].range.has_max &&
                 facts[check->c].range.has_min &&
                 facts[check->b].range.max >= facts[check->c].range.min) {
        reason = "offset maximum is not proven below the length minimum";
      } else if (check->c < 0 && check->imm <= 0) {
        reason = "check has no positive static or dynamic length proof";
      }
      ir_bce_trace(f, i, "retain", reason);
    }
  }
  ir_scev_free(&scev);
  free(facts);
  free(defs);
  free(known);
  free(value);
  return true;
}

/*
 * Local e-graph seed: reassociate pure (a+b)+c chains and commute consts to
 * the right on ADD/MUL for CSE friendliness. Bounded single forward pass.
 */
