/// opt_algebraic.c — bounded algebraic canonicalization and rewrite closure
//// Canonical scalar rewrites
/*
 * Pure scalar rewrites live together so their termination and canonical-form
 * obligations are reviewable independently of loop and profile machinery.
 */
#include "opt_util.h"
#include "opt_loop.h"
#include "ir_internal.h"
#include "emit_compat.h"
#include "emit_internal.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//// Local equality-saturation seed
bool ir_egraph_local(ir_func_t *f) {
  if (!f || f->next_value <= 0)
    return true;
  int *defs = ir_build_defs(f);
  if (!defs)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if ((in->op != IR_ADD_I64 && in->op != IR_MUL_I64) || in->a < 0 ||
        in->b < 0)
      continue;
    int ad = in->a < f->next_value ? defs[in->a] : -1;
    int bd = in->b < f->next_value ? defs[in->b] : -1;
    bool a_const =
        ad >= 0 && (size_t)ad < i && f->data[ad].op == IR_CONST_I64;
    bool b_const =
        bd >= 0 && (size_t)bd < i && f->data[bd].op == IR_CONST_I64;
    /*
     * Canonicalize commutative scalar ops with constants on the right.
     */
    if (a_const && !b_const) {
      int t = in->a;
      in->a = in->b;
      in->b = t;
    }
  }
  free(defs);
  return true;
}

/*
 * apply_rules / isle_apply_ir live in isle.c (shared IR + machine form).
 */

//// Algebraic canonicalization
/* A rewrite can insert at most one temporary per original instruction.
 * Reserve its fact space up-front, before mutating IR, so SSA insertions do
 * not leave stale/out-of-bounds analysis tables. */
static bool algebraic_fact_capacity(const ir_func_t *f, size_t *out) {
  if (!f || f->next_value < 0 || f->len > (size_t)INT_MAX - (size_t)f->next_value)
    return false;
  *out = (size_t)f->next_value + f->len + 1;
  return true;
}

bool ir_algebraic_combine(ir_func_t *f) {
  if (!f || f->next_value <= 0)
    return true;
  size_t facts_cap = 0;
  if (!algebraic_fact_capacity(f, &facts_cap))
    return false;
  bool *known = native_calloc_array(facts_cap, sizeof(*known));
  int64_t *value = native_calloc_array(facts_cap, sizeof(*value));
  if (!known || !value) {
    free(known);
    free(value);
    return false;
  }
  bool ok = true;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op == IR_CONST_I64 && in->dst >= 0 &&
        (size_t)in->dst < facts_cap) {
      known[in->dst] = true;
      value[in->dst] = in->imm;
    }
    if ((in->op != IR_ADD_I64 && in->op != IR_AND_I64) ||
        in->dst < 0 || in->a < 0 || in->b < 0 ||
        (size_t)in->b >= facts_cap || !known[in->b])
      continue;
    for (size_t j = 0; j < i; ++j) {
      const ir_inst_t *prev = &f->data[j];
      if (prev->op != in->op || prev->dst != in->a ||
          prev->a < 0 || prev->b < 0 ||
          (size_t)prev->b >= facts_cap || !known[prev->b])
        continue;
      if ((size_t)f->next_value >= facts_cap || f->next_value == INT_MAX) {
        ok = false;
        goto done;
      }
      int64_t folded = 0;
      if (in->op == IR_ADD_I64) {
        if (!ir_analyze_binary_fold(IR_ADD_I64, value[prev->b],
                                    value[in->b], &folded)) {
          ok = false;
          goto done;
        }
      } else {
        folded = value[prev->b] & value[in->b];
      }
      /* Save SSA identity and operand provenance before memmove overwrites
       * the insertion point. The old code captured in->dst *after* the
       * insertion and accidentally defined the new temporary twice. */
      ir_inst_t rewritten = *in;
      rewritten.a = prev->a;
      rewritten.b = f->next_value;
      rewritten.flags &= ~IR_INST_F_EPHEMERAL_PROOF_MASK;
      memset(&rewritten.range, 0, sizeof(rewritten.range));
      if (f->len == f->cap) {
        if (f->cap > (SIZE_MAX / 2)) {
          ok = false;
          goto done;
        }
        size_t next = f->cap ? f->cap * 2 : 64;
        ir_inst_t *grown = native_realloc_array(f->data, next, sizeof(*grown));
        if (!grown) {
          ok = false;
          goto done;
        }
        f->data = grown;
        f->cap = next;
      }
      memmove(&f->data[i + 1], &f->data[i],
              (f->len - i) * sizeof(*f->data));
      int temp = f->next_value++;
      ++f->len;
      f->data[i] = (ir_inst_t){
          .op = IR_CONST_I64, .dst = temp, .a = -1, .b = -1,
          .c = -1, .d = -1, .e = -1, .f = -1, .imm = folded,
          .range = {.has_min = true, .has_max = true,
                    .min = folded, .max = folded}};
      f->data[i + 1] = rewritten;
      known[temp] = true;
      value[temp] = folded;
      ++i; /* New binary is already in canonical form. */
      break;
    }
  }
done:
  free(known);
  free(value);
  return ok;
}

bool ir_double_neg(ir_func_t *f) {
  if (!f)
    return true;
  /*
   * ~(~x) / -(-x) via xor -1 twice or sub 0 patterns: x ^ -1 twice → copy x
   */
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op != IR_XOR_I64 || in->a < 0 || in->b < 0)
      continue;
    /*
     * find if b is const -1 and a is also xor with -1
     */
    bool b_neg1 = false;
    for (size_t j = 0; j < i; ++j)
      if (f->data[j].op == IR_CONST_I64 && f->data[j].dst == in->b &&
          f->data[j].imm == -1)
        b_neg1 = true;
    if (!b_neg1)
      continue;
    for (size_t j = 0; j < i; ++j) {
      ir_inst_t *p = &f->data[j];
      if (p->op == IR_XOR_I64 && p->dst == in->a && p->a >= 0 && p->b >= 0) {
        bool pb = false;
        for (size_t k = 0; k < j; ++k)
          if (f->data[k].op == IR_CONST_I64 && f->data[k].dst == p->b &&
              f->data[k].imm == -1)
            pb = true;
        if (pb) {
          *in = (ir_inst_t){
              .op = IR_COPY, .dst = in->dst, .a = p->a, .b = -1};
          break;
        }
      }
    }
  }
  /*
   * sub 0, x → neg; sub 0, (sub 0, x) → copy x
   */
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op != IR_SUB_I64 || in->a < 0 || in->b < 0)
      continue;
    bool a0 = false;
    for (size_t j = 0; j < i; ++j)
      if (f->data[j].op == IR_CONST_I64 && f->data[j].dst == in->a &&
          f->data[j].imm == 0)
        a0 = true;
    if (!a0)
      continue;
    for (size_t j = 0; j < i; ++j) {
      ir_inst_t *p = &f->data[j];
      if (p->op == IR_SUB_I64 && p->dst == in->b && p->a >= 0 && p->b >= 0) {
        bool pa0 = false;
        for (size_t k = 0; k < j; ++k)
          if (f->data[k].op == IR_CONST_I64 && f->data[k].dst == p->a &&
              f->data[k].imm == 0)
            pa0 = true;
        if (pa0) {
          *in = (ir_inst_t){
              .op = IR_COPY, .dst = in->dst, .a = p->b, .b = -1};
          break;
        }
      }
    }
  }
  return true;
}

bool ir_reassoc_add(ir_func_t *f) {
  /*
   * (a + b) + c with c const, b const already handled in algebraic; here
   * reassoc (a + k1) + (b + k2) is out of scope. Reassoc a + (b + k) →
   * (a + b) + k when k const for better fold.
   */
  if (!f || f->next_value <= 0)
    return true;
  size_t facts_cap = 0;
  if (!algebraic_fact_capacity(f, &facts_cap))
    return false;
  bool *known = native_calloc_array(facts_cap, sizeof(*known));
  int64_t *value = native_calloc_array(facts_cap, sizeof(*value));
  int *def_idx = native_malloc_array(facts_cap, sizeof(*def_idx));
  if (!known || !value || !def_idx) {
    free(known);
    free(value);
    free(def_idx);
    return false;
  }
  memset(def_idx, -1, facts_cap * sizeof(*def_idx));

  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->dst >= 0 && (size_t)in->dst < (size_t)f->next_value)
      def_idx[in->dst] = (int)i;
    if (in->op == IR_CONST_I64 && in->dst >= 0 &&
        (size_t)in->dst < (size_t)f->next_value) {
      known[in->dst] = true;
      value[in->dst] = in->imm;
    }
    if (in->op != IR_ADD_I64 || in->a < 0 || in->b < 0)
      continue;
    /*
     * a + (b + k) where right is add with const
     */
    int j = (in->b < f->next_value) ? def_idx[in->b] : -1;
    if (j >= 0 && (size_t)j < i) {
      ir_inst_t *r = &f->data[j];
      if (r->op == IR_ADD_I64 && r->dst == in->b && r->a >= 0 && r->b >= 0 &&
          known[r->b]) {
        if ((size_t)f->next_value >= facts_cap || f->next_value == INT_MAX) {
          free(known); free(value); free(def_idx);
          return false;
        }
        int tdst = f->next_value;
        if (f->len + 1 > f->cap) {
          size_t nc = f->cap ? f->cap * 2 : 64;
          ir_inst_t *nd = native_realloc_array(f->data, nc, sizeof(*nd));
          if (!nd) {
            free(known);
            free(value);
            free(def_idx);
            return false;
          }
          f->data = nd;
          f->cap = nc;
          in = &f->data[i];
          r = &f->data[j];
        }
        int adst = in->dst;
        int aa = in->a;
        memmove(&f->data[i + 1], &f->data[i],
                (f->len - i) * sizeof(ir_inst_t));
        f->len++;
        ++f->next_value;
        f->data[i] =
            (ir_inst_t){.op = IR_ADD_I64, .dst = tdst, .a = aa, .b = r->a};
        f->data[i + 1] = (ir_inst_t){
            .op = IR_ADD_I64, .dst = adst, .a = tdst, .b = r->b};
        i++;
      }
    }
  }
  free(known);
  free(value);
  free(def_idx);
  return true;
}

bool ir_rewrite_fuel(ir_func_t *f) {
  /*
   * Run the local rewrite group to a structural fixed point.  Instruction
   * count is not a sufficient progress test: reassociation and algebraic
   * canonicalization can change operands/opcodes without changing f->len,
   * while two individually-correct rules can also oscillate between equal-
   * sized forms.  Fingerprints let us stop on both no-progress and cycles.
   *
   * The bounded history remains a hard safety/resource limit for malformed
   * or unexpectedly adversarial IR, but normal termination is driven by
   * useful structural progress rather than a fixed number of blind repeats.
   */
  if (!f)
    return true;
  enum { IR_REWRITE_HISTORY = 16 };
  uint64_t seen[IR_REWRITE_HISTORY] = {0};
  size_t seen_len = 0;
  seen[seen_len++] = ir_debug_fingerprint(f);

  for (;;) {
    if (!ir_apply_rules(f) || !ir_double_neg(f) ||
        !ir_algebraic_combine(f) || !ir_reassoc_add(f))
      return false;

    uint64_t after = ir_debug_fingerprint(f);
    if (after == seen[seen_len - 1])
      break;

    bool cycle = false;
    for (size_t i = 0; i < seen_len; ++i) {
      if (seen[i] == after) {
        cycle = true;
        break;
      }
    }
    if (cycle)
      break;
    if (seen_len == IR_REWRITE_HISTORY)
      break;
    seen[seen_len++] = after;
  }
  return true;
}

/*
 * Apply MEP1 profile: boost inline candidate size when edge density is high.
 */
/*
 * Dense profile-style ICP: count monomorphic direct CALL targets in the function.
 * When a single symbol dominates (>= 2 sites, or unique among multi-call),
 * boost profile so inline_small admits that callee's body.
 */
