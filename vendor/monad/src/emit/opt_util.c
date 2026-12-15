/// opt_util.c — IR optimization pass: util
//// Implementation
/*
 * IR opt utilities: shared helpers for pass registration, IR
 * traversal, dead-block removal, and value-replacement bookkeeping.
 *
 * References:
 *  Cytron, Ferrante, Rosen, Wegman, Zadeck — "Efficiently Computing
 *   Static Single Assignment Form and the Control Dependence Graph"
 *   (TOPLAS 1991). §3–5: dominance frontiers, φ-node placement,
 *   renaming pass for SSA construction.
 *  Cooper & Torczon — Engineering a Compiler, 2nd Ed., Ch.8 §8.5.
 *
 */
#include "opt_util.h"
#include "ir_internal.h"
#include "emit_compat.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t ir_local_slot_count(const ir_func_t *f) {
  if (!f)
    return 0;
  size_t max_slot = 0;
  bool have_slot = false;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if ((in->op != IR_ADDR_LOCAL && in->op != IR_LOAD_LOCAL &&
         in->op != IR_STORE_LOCAL) || in->imm < 0)
      continue;
    size_t slot = (size_t)in->imm;
    if (!have_slot || slot > max_slot)
      max_slot = slot;
    have_slot = true;
  }
  return have_slot ? max_slot + 1u : 0u;
}

static int ir_local_slot_from_value(const ir_func_t *f, const int *defs,
                                      int value) {
  if (!f || !defs)
    return -1;
  for (unsigned depth = 0; depth < 16 && value >= 0 &&
                           value < f->next_value; ++depth) {
    int di = defs[value];
    if (di < 0 || (size_t)di >= f->len)
      return -1;
    const ir_inst_t *def = &f->data[(size_t)di];
    if (def->op == IR_ADDR_LOCAL)
      return def->imm >= 0 && def->imm <= INT_MAX ? (int)def->imm : -1;
    if (def->op != IR_COPY)
      return -1;
    value = def->a;
  }
  return -1;
}

static void ir_mark_local_escape(ir_local_escape_info_t *info,
                                   size_t slot_count, int slot, size_t pc,
                                   bool from_call, bool returned, bool stored) {
  if (!info || slot < 0 || (size_t)slot >= slot_count)
    return;
  ir_local_escape_info_t *e = &info[slot];
  if (from_call) {
    e->passed_to_call = true;
    /*
     * Only mark as escaping if the call has effects that could capture
     * the argument. The flags ffi_escape, thread_escape, and
     * unknown_call_escape are set by the caller based on effective effects.
     */
    if (e->ffi_escape) {
      e->escapes = true;
    }
    if (e->thread_escape) {
      e->escapes = true;
    }
    if (e->unknown_call_escape) {
      e->escapes = true;
    }
  } else {
    e->address_taken = true;
    e->escapes = true;
  }
  e->returned |= returned;
  e->stored_to_memory |= stored;
  if (returned || stored) {
    e->escapes = true;
  }
  if (e->escapes && e->first_escape_pc == SIZE_MAX)
    e->first_escape_pc = pc;
}

bool ir_analyze_local_escapes(const ir_func_t *f,
                                ir_local_escape_info_t *info,
                                size_t slot_count) {
  if (!f || (!info && slot_count))
    return false;
  for (size_t i = 0; i < slot_count; ++i) {
    info[i] = (ir_local_escape_info_t){0};
    info[i].first_escape_pc = SIZE_MAX;
  }
  if (!slot_count)
    return true;
  int *defs = ir_build_defs(f);
  if (f->next_value > 0 && !defs)
    return false;
  for (size_t pc = 0; pc < f->len; ++pc) {
    const ir_inst_t *in = &f->data[pc];
    if (in->op == IR_ADDR_LOCAL && in->imm >= 0 &&
        (size_t)in->imm < slot_count) {
      ir_local_escape_info_t *e = &info[in->imm];
      e->address_taken = true;
      e->escapes = true;
      if (e->first_escape_pc == SIZE_MAX)
        e->first_escape_pc = pc;
    }

    if (in->op == IR_CALL) {
      unsigned effects = ir_effective_effects(in);
      int args[6] = {in->a, in->b, in->c, in->d, in->e, in->f};
      for (size_t k = 0; k < 6; ++k) {
        int slot = ir_local_slot_from_value(f, defs, args[k]);
        if (slot >= 0 && (size_t)slot < slot_count) {
          info[slot].ffi_escape |= (effects & IR_EFFECT_FFI) != 0;
          info[slot].thread_escape |= (effects & IR_EFFECT_THREAD) != 0;
          info[slot].unknown_call_escape |=
              (effects & IR_EFFECT_UNKNOWN_SIDE_EFFECT) != 0;
        }
        ir_mark_local_escape(info, slot_count, slot, pc, true,
                               false, false);
      }
      for (size_t k = 0; k < in->extra_args_len; ++k) {
        int slot = ir_local_slot_from_value(f, defs, in->extra_args[k]);
        if (slot >= 0 && (size_t)slot < slot_count) {
          info[slot].ffi_escape |= (effects & IR_EFFECT_FFI) != 0;
          info[slot].thread_escape |= (effects & IR_EFFECT_THREAD) != 0;
          info[slot].unknown_call_escape |=
              (effects & IR_EFFECT_UNKNOWN_SIDE_EFFECT) != 0;
        }
        ir_mark_local_escape(info, slot_count, slot, pc, true,
                               false, false);
      }
    } else if (in->op == IR_RET) {
      int slot = ir_local_slot_from_value(f, defs, in->a);
      ir_mark_local_escape(info, slot_count, slot, pc, false, true, false);
    } else if (in->op == IR_STORE_I64) {
      /*
       * Storing a local address as the value publishes it through memory.
       */
      int slot = ir_local_slot_from_value(f, defs, in->c);
      ir_mark_local_escape(info, slot_count, slot, pc, false, false, true);
    }
  }
  free(defs);
  return true;
}

bool ir_collect_consts(const ir_func_t *f, bool *known, int64_t *value) {
  if (!f || !known || !value)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if ((in->op == IR_CONST_I64 || in->op == IR_CONST_F64 ||
         in->op == IR_CONST_F32) &&
        in->dst >= 0) {
      known[in->dst] = true;
      value[in->dst] = in->imm;
    } else if (in->op == IR_COPY && in->dst >= 0 && in->a >= 0 &&
               known[in->a]) {
      known[in->dst] = true;
      value[in->dst] = value[in->a];
    } else if (in->dst >= 0) {
      known[in->dst] = false;
    }
  }
  return true;
}

void ir_make_copy(ir_inst_t *in, int src) {
  int dst = in->dst;
  ir_debug_loc_t debug = in->debug;
  ir_range_t range = in->range;
  *in = (ir_inst_t){.op = IR_COPY, .dst = dst, .a = src, .b = -1,
                      .c = -1, .d = -1, .e = -1, .f = -1,
                      .debug = debug, .range = range};
}

void ir_make_const(ir_inst_t *in, int64_t value) {
  int dst = in->dst;
  ir_debug_loc_t debug = in->debug;
  *in = (ir_inst_t){.op = IR_CONST_I64,
                      .dst = dst,
                      .a = -1, .b = -1, .c = -1, .d = -1,
                      .e = -1, .f = -1,
                      .imm = value,
                      .debug = debug,
                      .range = {.has_min = true, .has_max = true,
                                .min = value, .max = value}};
}

void ir_make_f64_const(ir_inst_t *in, int64_t bitcast) {
  int dst = in->dst;
  ir_debug_loc_t debug = in->debug;
  *in = (ir_inst_t){.op = IR_CONST_F64,
                      .dst = dst,
                      .a = -1, .b = -1, .c = -1, .d = -1,
                      .e = -1, .f = -1,
                      .imm = bitcast,
                      .debug = debug};
}

void ir_make_f32_const(ir_inst_t *in, int64_t bitcast) {
  int dst = in->dst;
  *in = (ir_inst_t){.op = IR_CONST_F32,
                        .dst = dst,
                        .a = -1,
                        .b = -1,
                        .imm = bitcast};
}

bool ir_cmp_same_value(ir_cmp_t cmp, int64_t *out) {
  if (!out)
    return false;
  switch (cmp) {
  case IR_CMP_EQ:
  case IR_CMP_LE:
  case IR_CMP_GE:
    *out = 1;
    return true;
  case IR_CMP_NE:
  case IR_CMP_LT:
  case IR_CMP_GT:
    *out = 0;
    return true;
  }
  return false;
}

bool ir_cmp_range_fold(ir_cmp_t cmp, const ir_range_t *a,
                        const ir_range_t *b, int64_t *out) {
  if (!a || !b || !out || !a->has_min || !a->has_max || !b->has_min ||
      !b->has_max)
    return false;
  bool disjoint = a->max < b->min || b->max < a->min;
  switch (cmp) {
  case IR_CMP_EQ:
    if (disjoint) {
      *out = 0;
      return true;
    }
    return false;
  case IR_CMP_NE:
    if (disjoint) {
      *out = 1;
      return true;
    }
    return false;
  case IR_CMP_LT:
    if (a->max < b->min) {
      *out = 1;
      return true;
    }
    if (a->min >= b->max) {
      *out = 0;
      return true;
    }
    return false;
  case IR_CMP_LE:
    if (a->max <= b->min) {
      *out = 1;
      return true;
    }
    if (a->min > b->max) {
      *out = 0;
      return true;
    }
    return false;
  case IR_CMP_GT:
    if (a->min > b->max) {
      *out = 1;
      return true;
    }
    if (a->max <= b->min) {
      *out = 0;
      return true;
    }
    return false;
  case IR_CMP_GE:
    if (a->min >= b->max) {
      *out = 1;
      return true;
    }
    if (a->max < b->min) {
      *out = 0;
      return true;
    }
    return false;
  }
  return false;
}

bool ir_range_excludes_zero(const ir_range_t *r) {
  if (!r)
    return false;
  if (r->has_min && r->min > 0)
    return true;
  if (r->has_max && r->max < 0)
    return true;
  return false;
}

static bool ir_local_address_taken(const ir_func_t *f, int64_t local) {
  if (!f || local < 0)
    return true;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op == IR_ADDR_LOCAL && in->imm == local)
      return true;
  }
  return false;
}

static bool ir_inst_may_clobber_escaped_local(const ir_inst_t *in) {
  unsigned effects = ir_effective_effects(in);
  return (effects & (IR_EFFECT_WRITE_MEMORY | IR_EFFECT_UNKNOWN_SIDE_EFFECT |
                     IR_EFFECT_FFI | IR_EFFECT_THREAD | IR_EFFECT_VOLATILE)) != 0;
}

bool ir_recover_load_local_range(const ir_func_t *f,
                                  const ir_value_fact_t *facts, int value,
                                  size_t at, ir_range_t *out) {
  if (!f || !facts || !out || value < 0 || value >= f->next_value)
    return false;
  for (size_t j = at; j > 0; --j) {
    const ir_inst_t *def = &f->data[j - 1];
    if (def->dst != value)
      continue;
    if (def->op != IR_LOAD_LOCAL)
      return false;
    bool escaped = ir_local_address_taken(f, def->imm);
    for (size_t k = j - 1; k > 0; --k) {
      const ir_inst_t *store = &f->data[k - 1];
      if (store->op == IR_STORE_LOCAL && store->imm == def->imm) {
        if (store->a >= 0 && store->a < f->next_value &&
            (facts[store->a].range.has_min || facts[store->a].range.has_max)) {
          *out = facts[store->a].range;
          return true;
        }
        return false;
      }
      if (store->op == IR_LABEL || store->op == IR_BR ||
          store->op == IR_BR_IF)
        return false;
      if (escaped && ir_inst_may_clobber_escaped_local(store))
        return false;
    }
    return false;
  }
  return false;
}

static ir_cmp_t ir_cmp_invert(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ: return IR_CMP_NE;
  case IR_CMP_NE: return IR_CMP_EQ;
  case IR_CMP_LT: return IR_CMP_GE;
  case IR_CMP_LE: return IR_CMP_GT;
  case IR_CMP_GT: return IR_CMP_LE;
  case IR_CMP_GE: return IR_CMP_LT;
  }
  return cmp;
}

static ir_cmp_t ir_cmp_swap(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_LT: return IR_CMP_GT;
  case IR_CMP_LE: return IR_CMP_GE;
  case IR_CMP_GT: return IR_CMP_LT;
  case IR_CMP_GE: return IR_CMP_LE;
  default: return cmp;
  }
}

static int ir_strip_copy_value(const ir_func_t *f, const int *defs,
                                int value) {
  for (unsigned depth = 0; f && defs && depth < 16 && value >= 0 &&
                           value < f->next_value; ++depth) {
    int di = defs[value];
    if (di < 0 || (size_t)di >= f->len || f->data[di].op != IR_COPY)
      break;
    value = f->data[di].a;
  }
  return value;
}

static bool ir_fact_singleton(const ir_value_fact_t *facts, size_t count,
                               int value, int64_t *out) {
  if (!facts || !out || value < 0 || (size_t)value >= count)
    return false;
  if (facts[value].known_const) {
    *out = facts[value].const_value;
    return true;
  }
  if (facts[value].range.has_min && facts[value].range.has_max &&
      facts[value].range.min == facts[value].range.max) {
    *out = facts[value].range.min;
    return true;
  }
  return false;
}

static bool ir_intersect_cmp_bound(ir_range_t *r, ir_cmp_t cmp,
                                    int64_t c) {
  if (!r)
    return false;
  ir_range_t next = *r;
  switch (cmp) {
  case IR_CMP_EQ:
    if ((next.has_min && c < next.min) || (next.has_max && c > next.max))
      return false;
    next = (ir_range_t){.has_min = true, .has_max = true, .min = c, .max = c};
    break;
  case IR_CMP_NE:
    return false; /* a hole is not representable by one interval */
  case IR_CMP_LT:
    if (c == INT64_MIN)
      return false;
    if (!next.has_max || c - 1 < next.max) {
      next.has_max = true;
      next.max = c - 1;
    }
    break;
  case IR_CMP_LE:
    if (!next.has_max || c < next.max) {
      next.has_max = true;
      next.max = c;
    }
    break;
  case IR_CMP_GT:
    if (c == INT64_MAX)
      return false;
    if (!next.has_min || c + 1 > next.min) {
      next.has_min = true;
      next.min = c + 1;
    }
    break;
  case IR_CMP_GE:
    if (!next.has_min || c > next.min) {
      next.has_min = true;
      next.min = c;
    }
    break;
  }
  if (next.has_min && next.has_max && next.min > next.max)
    return false;
  *r = next;
  return true;
}

/*
 * Refine an interval along a chain of unique-predecessor CFG edges.  This is
 * intentionally local: joins retain the globally merged interval, while a
 * dominated true/false edge can recover the comparison bound that is valid
 * only on that path.  It lets BCE/peepholes consume branch facts without
 * making branch-local assumptions global metadata.
 */
static void ir_refine_range_from_edges(const ir_func_t *f,
                                        const ir_value_fact_t *facts,
                                        int value, size_t at,
                                        ir_range_t *range) {
  if (!f || !facts || !range || at >= f->len || value < 0 ||
      value >= f->next_value)
    return;
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build_topology(f, &cfg) || !cfg.block_count) {
    ir_cfg_free(&cfg);
    return;
  }
  int *defs = ir_build_defs(f);
  if (!defs) {
    ir_cfg_free(&cfg);
    return;
  }
  int root_value = ir_strip_copy_value(f, defs, value);
  size_t child = cfg.inst_block[at];
  for (unsigned depth = 0; depth < 8 && child < cfg.block_count; ++depth) {
    size_t pb = cfg.pred_offsets[child], pe = cfg.pred_offsets[child + 1];
    if (pe - pb != 1)
      break;
    size_t pred = cfg.pred_blocks[pb];
    if (pred >= cfg.block_count || pred == child)
      break;
    size_t start = cfg.block_start[pred];
    size_t end = cfg.block_end[pred];
    if (end <= start) {
      child = pred;
      continue;
    }
    /*
     * Canonical IR commonly encodes an if/loop guard as BR_IF followed by
     * an explicit fallback BR.  Looking only at block_end-1 sees the fallback
     * and loses the path predicate.  Find the last conditional terminator and
     * separately resolve its false destination from the trailing BR or
     * fallthrough edge.
     */
    const ir_inst_t *cond = NULL;
    const ir_inst_t *fallback = NULL;
    for (size_t k = end; k > start; --k) {
      const ir_inst_t *term = &f->data[k - 1];
      if (term->op == IR_NOP)
        continue;
      if (!fallback && term->op == IR_BR) {
        fallback = term;
        continue;
      }
      if (term->op == IR_BR_IF) {
        cond = term;
        break;
      }
      if (term->op != IR_LABEL)
        break;
    }
    if (cond && cond->a >= 0 && cond->a < f->next_value &&
        defs[cond->a] >= 0) {
      int cdef = defs[cond->a];
      const ir_inst_t *cmp = &f->data[(size_t)cdef];
      if (cmp->op == IR_CMP_I64) {
        bool true_edge = cfg.block_label[child] == cond->imm;
        bool false_edge = false;
        if (!true_edge) {
          if (fallback)
            false_edge = cfg.block_label[child] == fallback->imm;
          else
            false_edge = pred + 1 == child;
        }
        /*
         * When BOTH arms of the guard land in the same block (the CFG
         * builder dedups the identical edge, leaving a single
         * predecessor), the predicate is valid on only one path and is
         * not a block-wide fact -- refining here would delete guards
         * that fail on the other path.
         */
        if (!(true_edge && false_edge) && (true_edge || false_edge)) {
          int lhs = ir_strip_copy_value(f, defs, cmp->a);
          int rhs = ir_strip_copy_value(f, defs, cmp->b);
          ir_cmp_t relation = cmp->cmp;
          int other = -1;
          if (lhs == root_value) {
            other = rhs;
          } else if (rhs == root_value) {
            other = lhs;
            relation = ir_cmp_swap(relation);
          }
          if (!true_edge)
            relation = ir_cmp_invert(relation);
          int64_t constant = 0;
          if (other >= 0 &&
              ir_fact_singleton(facts, (size_t)f->next_value, other,
                                 &constant))
            (void)ir_intersect_cmp_bound(range, relation, constant);
        }
      }
    }
    child = pred;
  }
  free(defs);
  ir_cfg_free(&cfg);
}

bool ir_value_range_at(const ir_func_t *f,
                        const ir_value_fact_t *facts, int value, size_t at,
                        ir_range_t *out) {
  if (!f || !facts || !out || value < 0 || value >= f->next_value)
    return false;
  bool have = false;
  if (facts[value].range.has_min || facts[value].range.has_max) {
    *out = facts[value].range;
    have = true;
  } else {
    have = ir_recover_load_local_range(f, facts, value, at, out);
  }
  if (!have)
    *out = (ir_range_t){0};
  if (at < f->len)
    ir_refine_range_from_edges(f, facts, value, at, out);
  return out->has_min || out->has_max;
}

bool ir_operands_same_value(const ir_func_t *f, int a, int b, size_t at) {
  if (a >= 0 && a == b)
    return true;
  if (!f || a < 0 || b < 0)
    return false;
  size_t ia = 0;
  size_t ib = 0;
  bool have_a = false;
  bool have_b = false;
  for (size_t j = at; j > 0 && (!have_a || !have_b); --j) {
    const ir_inst_t *def = &f->data[j - 1];
    if (!have_a && def->dst == a) {
      ia = j - 1;
      have_a = true;
    }
    if (!have_b && def->dst == b) {
      ib = j - 1;
      have_b = true;
    }
  }
  if (!have_a || !have_b)
    return false;
  const ir_inst_t *da = &f->data[ia];
  const ir_inst_t *db = &f->data[ib];
  if (da->op == IR_COPY && da->a == b)
    return true;
  if (db->op == IR_COPY && db->a == a)
    return true;
  if (da->op == IR_COPY && db->op == IR_COPY && da->a >= 0 &&
      da->a == db->a)
    return true;
  if (da->op == IR_LOAD_LOCAL && db->op == IR_LOAD_LOCAL &&
      da->imm == db->imm) {
    size_t lo = ia < ib ? ia : ib;
    size_t hi = ia < ib ? ib : ia;
    int64_t local = da->imm;
    bool escaped = ir_local_address_taken(f, local);
    for (size_t k = lo + 1; k < hi; ++k) {
      const ir_inst_t *mid = &f->data[k];
      if (mid->op == IR_STORE_LOCAL && mid->imm == local)
        return false;
      if (mid->op == IR_LABEL || mid->op == IR_BR ||
          mid->op == IR_BR_IF)
        return false;
      if (escaped && ir_inst_may_clobber_escaped_local(mid))
        return false;
    }
    return true;
  }
  return false;
}

bool ir_range_excludes_int64_min(const ir_range_t *r) {
  return r && r->has_min && r->min > INT64_MIN;
}

int ir_find_block_const0(const ir_func_t *f, size_t at) {
  if (!f)
    return -1;
  int found = -1;
  for (size_t j = 0; j < at; ++j) {
    const ir_inst_t *in = &f->data[j];
    if (in->op == IR_LABEL) {
      found = -1;
      continue;
    }
    if (in->op == IR_CONST_I64 && in->dst >= 0 && in->imm == 0)
      found = in->dst;
  }
  return found;
}

bool ir_rewrite_shl(ir_func_t *f, size_t *i, int src, int shift) {
  if (!f || !i || *i >= f->len || src < 0 || shift <= 0 || shift >= 63)
    return false;
  int dst = f->data[*i].dst;
  if (dst < 0)
    return false;
  int shift_val = f->next_value++;
  if (f->len + 1 > f->cap) {
    size_t new_cap = f->cap ? f->cap * 2 : 64;
    if (new_cap < f->cap || new_cap > SIZE_MAX / sizeof(ir_inst_t))
      return false;
    ir_inst_t *new_data =
        (ir_inst_t *)realloc(f->data, new_cap * sizeof(ir_inst_t));
    if (!new_data)
      return false;
    f->data = new_data;
    f->cap = new_cap;
  }
  memmove(&f->data[*i + 1], &f->data[*i],
          (f->len - *i) * sizeof(ir_inst_t));
  f->len++;
  f->data[*i] = (ir_inst_t){.op = IR_CONST_I64,
                                .dst = shift_val,
                                .a = -1,
                                .b = -1,
                                .imm = (int64_t)shift};
  (*i)++;
  f->data[*i] = (ir_inst_t){.op = IR_SHL_I64,
                                .dst = dst,
                                .a = src,
                                .b = shift_val,
                                .effects = IR_EFFECT_NONE};
  return true;
}

bool ir_rewrite_neg(ir_func_t *f, size_t *i, int src) {
  if (!f || !i || *i >= f->len || src < 0)
    return false;
  int dst = f->data[*i].dst;
  if (dst < 0)
    return false;
  int zero = ir_find_block_const0(f, *i);
  if (zero < 0) {
    zero = f->next_value++;
    if (f->len + 1 > f->cap) {
      size_t new_cap = f->cap ? f->cap * 2 : 64;
      if (new_cap < f->cap || new_cap > SIZE_MAX / sizeof(ir_inst_t))
        return false;
      ir_inst_t *new_data =
          (ir_inst_t *)realloc(f->data, new_cap * sizeof(ir_inst_t));
      if (!new_data)
        return false;
      f->data = new_data;
      f->cap = new_cap;
    }
    memmove(&f->data[*i + 1], &f->data[*i],
            (f->len - *i) * sizeof(ir_inst_t));
    f->len++;
    f->data[*i] = (ir_inst_t){.op = IR_CONST_I64,
                                  .dst = zero,
                                  .a = -1,
                                  .b = -1,
                                  .imm = 0};
    (*i)++;
  }
  f->data[*i] = (ir_inst_t){.op = IR_SUB_I64,
                                .dst = dst,
                                .a = zero,
                                .b = src,
                                .effects = IR_EFFECT_NONE};
  return true;
}

size_t ir_next_non_nop(const ir_func_t *f, size_t start) {
  if (!f)
    return 0;
  for (size_t i = start; i < f->len; ++i) {
    if (f->data[i].op != IR_NOP)
      return i;
  }
  return f->len;
}

bool ir_remap_value(const int *map, int map_len, int value, int *out) {
  if (!out)
    return false;
  if (value < 0) {
    *out = value;
    return true;
  }
  if (!map || value >= map_len || map[value] < 0)
    return false;
  *out = map[value];
  return true;
}


bool ir_has_control_flow(const ir_func_t *f) {
  if (!f)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    ir_op_t op = f->data[i].op;
    if (op == IR_LABEL || op == IR_BR || op == IR_BR_IF)
      return true;
  }
  return false;
}

bool ir_has_loop(const ir_func_t *f) {
  if (!f || f->len == 0)
    return false;
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(f, &cfg))
    return false;
  bool has = false;
  if (cfg.backedge_edges) {
    for (size_t p = 0; p < cfg.block_count && !has; ++p) {
      for (size_t e = cfg.succ_offsets[p]; e < cfg.succ_offsets[p + 1]; ++e) {
        if (cfg.backedge_edges[e]) {
          has = true;
          break;
        }
      }
    }
  }
  ir_cfg_free(&cfg);
  return has;
}

bool ir_has_local_mem(const ir_func_t *f) {
  if (!f)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    ir_op_t op = f->data[i].op;
    if (op == IR_LOAD_LOCAL || op == IR_STORE_LOCAL ||
        op == IR_ADDR_LOCAL)
      return true;
  }
  return false;
}

/*
 * SSA def index: defs[v] = instruction index of the definition of value v,
 * or -1 when v has no in-function definition (parameter, undef, unseen call
 * result).  Returns NULL on allocation failure; callers free() the result.
 */
int *ir_build_defs(const ir_func_t *f) {
  if (!f || f->next_value <= 0)
    return NULL;
  int *defs = malloc((size_t)f->next_value * sizeof(*defs));
  if (!defs)
    return NULL;
  for (int v = 0; v < f->next_value; ++v)
    defs[v] = -1;
  for (size_t i = 0; i < f->len; ++i)
    if (f->data[i].dst >= 0 && f->data[i].dst < f->next_value)
      defs[f->data[i].dst] = (int)i;
  return defs;
}

size_t ir_count_nops(const ir_func_t *f) {
  size_t n = 0;
  if (!f)
    return 0;
  for (size_t i = 0; i < f->len; ++i)
    if (f->data[i].op == IR_NOP)
      n++;
  return n;
}

/*
 * Compaction threshold: compact when at least this fraction of the
 * instruction array is dead NOPs.  One eighth of the array.
 */
#define IR_COMPACT_SPARSE_DIVISOR 8u

bool ir_compact_if_sparse(ir_func_t *f) {
  if (!f || f->len == 0)
    return true;
  size_t nops = ir_count_nops(f);
  /*
   * Compact when at least 1/IR_COMPACT_SPARSE_DIVISOR of the array is dead
   * NOPs (plus a floor of 2).  The former second arm (nops * 2 >= f->len)
   * was redundant under the OR: whenever the first arm fails, the second
   * fails too, so it could never be the deciding term and was removed.
   * ceil(f->len / divisor) is computed without a multiply so the threshold
   * can never overflow size_t.
   */
  size_t min_nops =
      f->len / IR_COMPACT_SPARSE_DIVISOR +
      (f->len % IR_COMPACT_SPARSE_DIVISOR != 0);
  if (nops >= 2 && nops >= min_nops)
    return ir_compact(f);
  return true;
}

size_t ir_block_count(const ir_func_t *f) {
  if (!f || f->len == 0)
    return 0;
  size_t count = 1;
  for (size_t i = 1; i < f->len; ++i) {
    ir_op_t prev = f->data[i - 1].op;
    if (f->data[i].op == IR_LABEL || prev == IR_BR ||
        prev == IR_BR_IF || prev == IR_RET)
      ++count;
  }
  return count;
}

uint64_t ir_debug_fingerprint(const ir_func_t *f) {
  uint64_t hash = UINT64_C(1469598103934665603);
  if (!f)
    return hash;
#define IR_HASH(v)                                                            \
  do {                                                                         \
    hash ^= (uint64_t)(v);                                                     \
    hash *= UINT64_C(1099511628211);                                           \
  } while (0)
  IR_HASH(f->len);
  IR_HASH(f->next_value);
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    IR_HASH(in->op);
    IR_HASH(in->cmp);
    IR_HASH(in->dst);
    IR_HASH(in->a);
    IR_HASH(in->b);
    IR_HASH(in->c);
    IR_HASH(in->d);
    IR_HASH(in->e);
    IR_HASH(in->f);
    IR_HASH(in->imm);
    IR_HASH(in->flags);
    IR_HASH(in->effects);
    IR_HASH(in->extra_args_len);
    IR_HASH(in->phi_incoming_len);
    for (size_t k = 0; k < in->extra_args_len; ++k)
      IR_HASH(in->extra_args[k]);
    for (size_t k = 0; k < in->phi_incoming_len; ++k) {
      IR_HASH(in->phi_incoming[k].predecessor_label);
      IR_HASH(in->phi_incoming[k].value);
    }
  }
#undef IR_HASH
  return hash;
}

void ir_pass_tag(char *buf, size_t n, const char *pass_name) {
  if (!buf || n < 4) {
    if (buf && n)
      buf[0] = '\0';
    return;
  }
  size_t j = 0;
  buf[j++] = '<';
  for (size_t i = 0; pass_name && pass_name[i] && j + 2 < n; ++i) {
    char c = pass_name[i];
    if (c == '_' || c == ' ')
      c = '-';
    else if (c == '(' || c == ')')
      continue;
    buf[j++] = c;
  }
  buf[j++] = '>';
  buf[j] = '\0';
}

/*
 * Fold a float binary operation when both operands are constant.  Returns true
 * and writes the bit-pattern result into *out_imm and *out_kind when the fold
 * is valid (no div-by-zero).
 */
bool ir_float_fold_binary(ir_op_t op, int64_t a_imm, int64_t b_imm,
                              unsigned char kind, int64_t *out_imm,
                              unsigned char *out_kind) {
  if (kind != 2 && kind != 3)
    return false;
  bool is_f32 = kind == 3;
  double av, bv, r = 0.0;
  if (is_f32) {
    uint32_t au = (uint32_t)(unsigned)a_imm;
    uint32_t bu = (uint32_t)(unsigned)b_imm;
    float af, bf;
    memcpy(&af, &au, sizeof(af));
    memcpy(&bf, &bu, sizeof(bf));
    av = (double)af;
    bv = (double)bf;
  } else {
    memcpy(&av, &a_imm, sizeof(av));
    memcpy(&bv, &b_imm, sizeof(bv));
  }
  bool ok = false;
  switch (op) {
  case IR_ADD_F64:
  case IR_ADD_F32:
    r = av + bv;
    ok = true;
    break;
  case IR_SUB_F64:
  case IR_SUB_F32:
    r = av - bv;
    ok = true;
    break;
  case IR_MUL_F64:
  case IR_MUL_F32:
    r = av * bv;
    ok = true;
    break;
  case IR_DIV_F64:
    if (bv != 0.0) {
      r = av / bv;
      ok = true;
    }
    break;
  case IR_DIV_F32:
    if ((float)bv != 0.0f) {
      r = (double)((float)av / (float)bv);
      ok = true;
    }
    break;
  default:
    break;
  }
  if (!ok)
    return false;
  if (is_f32) {
    float rf = (float)r;
    uint32_t bits = 0;
    memcpy(&bits, &rf, sizeof(bits));
    *out_imm = (int64_t)bits;
    *out_kind = 3;
  } else {
    memcpy(out_imm, &r, sizeof(*out_imm));
    *out_kind = 2;
  }
  return true;
}
