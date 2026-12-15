/// opt_loop_unroll.c — proven counted-loop unrolling
//// Canonical counted-loop transform
/*
 * Unrolling is deliberately isolated from generic algebraic rewriting because
 * it changes CFG shape and therefore carries stronger proof obligations.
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

//// Loop unrolling
/*
 * Loop unrolling is implemented here with the other advanced IR transforms;
 * the pass keeps its local CFG and profile helpers next to its implementation.
 */
bool ir_loop_unroll(ir_func_t *f) {
  /*
   * Full unroll for tiny counted loops with a provably canonical shape:
   * - the compared value is a local slot stored exactly twice in the
   *   function: a constant-zero init before the guard and an add-one
   *   store inside the body;
   * - the guard is `load(slot) < const trip` with trip >= 2;
   * - the body is pure, lies entirely after the guard, and ends in a
   *   latch BR back to this loop's own header;
   * - the exit is an explicit BR whose target exists and is not part of
   *   the loop.
   * With init == 0 proven and trip >= 2, the entry guard is necessarily
   * taken, so replacing the backedge with straight-line copies preserves
   * the executed iteration count exactly.
   *
   * Partial unrolling was removed: its clone insertion wrote directly
   * into the live function tail without shifting it (clobbering the
   * latch and exit blocks), and its trip math silently assumed an entry
   * IV of zero without proof.
   */
  if (!f || f->len < 8)
    return true;
  /*
   * The current cloning algorithm does not rewrite predecessor labels or
   * incoming values. A function containing PHIs therefore needs a dedicated
   * CFG-edge clone, not linear instruction duplication.
   */
  for (size_t i = 0; i < f->len; ++i)
    if (f->data[i].op == IR_PHI)
      return true;

  for (size_t bi = 0; bi < f->len; ++bi) {
    if (f->data[bi].op != IR_BR_IF)
      continue;
    int cond = f->data[bi].a;
    int64_t body_lab = f->data[bi].imm;
    if (cond < 0)
      continue;
    /*
     * Find icmp.lt producing cond with const RHS trip.
     */
    int64_t trip = -1;
    int iv = -1;
    for (size_t j = 0; j < bi; ++j) {
      const ir_inst_t *c = &f->data[j];
      if (c->op == IR_CMP_I64 && c->dst == cond && c->cmp == IR_CMP_LT) {
        iv = c->a;
        for (size_t k = 0; k < j; ++k)
          if (f->data[k].op == IR_CONST_I64 && f->data[k].dst == c->b) {
            trip = f->data[k].imm;
            break;
          }
        break;
      }
    }
    uint64_t loop_heat = native_profile_loop_hot(bi);
    if (trip < 2 || iv < 0 || trip > 64)
      continue;

    /*
     * Body label region. The body must lie entirely after the guard so
     * clone insertion can never reorder the guard itself.
     */
    size_t body_start = 0, body_end = 0;
    bool have = false;
    for (size_t j = bi + 1; j < f->len; ++j) {
      if (f->data[j].op == IR_LABEL && f->data[j].imm == body_lab) {
        body_start = j + 1;
        for (size_t k = body_start; k < f->len; ++k) {
          if (f->data[k].op == IR_BR || f->data[k].op == IR_BR_IF ||
              f->data[k].op == IR_LABEL || f->data[k].op == IR_RET) {
            body_end = k;
            size_t body_limit = loop_heat >= 100 ? 128 : 96;
            have = (body_end - body_start) <= body_limit;
            break;
          }
        }
        break;
      }
    }
    if (!have)
      continue;
    /*
     * Latch must branch back to this loop's own header (the label that
     * directly precedes the guard).
     */
    int64_t header_lab = -1;
    for (size_t j = bi; j-- > 0;) {
      if (f->data[j].op == IR_NOP)
        continue;
      if (f->data[j].op == IR_LABEL) {
        header_lab = f->data[j].imm;
        break;
      }
      break;
    }
    if (header_lab < 0)
      continue;
    if (f->data[body_end].op != IR_BR || f->data[body_end].imm != header_lab)
      continue;
    bool pure = true;
    for (size_t k = body_start; k < body_end; ++k) {
      ir_op_t op = f->data[k].op;
      /*
       * Local loads/stores are safe across sequential copies: each copy keeps
       * the same local slot while the value map remaps its SSA operands.
       * Address-taken memory still needs alias-aware rematerialization.
       */
      if (op == IR_CALL || op == IR_PHI || op == IR_BR ||
          op == IR_BR_IF || op == IR_LABEL || op == IR_RET ||
          op == IR_ADDR_LOCAL || op == IR_ALLOCA) {
        pure = false;
        break;
      }
    }
    if (!pure)
      continue;

    /*
     * Prove the induction shape: the compared value must be a local slot
     * stored exactly twice in the whole function — a constant-zero init
     * before the guard and an add-one store inside this body. Without
     * this proof the unrolled copy count can diverge from the original
     * trip count (loops entered with iv > 0 or IVs stepped by other
     * amounts).
     */
    int64_t iv_slot = -1;
    {
      const ir_inst_t *iv_def = NULL;
      for (size_t j = 0; j < f->len; ++j)
        if (f->data[j].dst == iv) {
          iv_def = &f->data[j];
          break;
        }
      if (!iv_def || iv_def->op != IR_LOAD_LOCAL)
        continue;
      iv_slot = iv_def->imm;

/*
 * Trace a value through COPY chains to its producing instruction.
 */
#define UNROLL_TRACE_TO(v, out)                                                \
  do {                                                                         \
    int _v = (v);                                                              \
    (out) = NULL;                                                              \
    for (int _depth = 0; _depth < 8 && _v >= 0; ++_depth) {                    \
      const ir_inst_t *_def = NULL;                                          \
      for (size_t _j = 0; _j < f->len; ++_j)                                   \
        if (f->data[_j].dst == _v) {                                           \
          _def = &f->data[_j];                                                 \
          break;                                                               \
        }                                                                      \
      if (!_def)                                                               \
        break;                                                                 \
      if (_def->op == IR_COPY) {                                             \
        _v = _def->a;                                                          \
        continue;                                                              \
      }                                                                        \
      (out) = _def;                                                            \
      break;                                                                   \
    }                                                                          \
  } while (0)

      const ir_inst_t *init_def = NULL, *step_def = NULL;
      size_t init_at = 0;
      bool other_store = false;
      for (size_t j = 0; j < f->len; ++j) {
        const ir_inst_t *in = &f->data[j];
        if (in->op != IR_STORE_LOCAL || in->imm != iv_slot)
          continue;
        if (j > bi && j < body_start) {
          /*
           * Store between guard and body label: not a shape we prove.
           */
          other_store = true;
          break;
        }
        if (j >= body_start && j < body_end) {
          if (step_def) {
            other_store = true;
            break;
          }
          UNROLL_TRACE_TO(in->a, step_def);
          continue;
        }
        if (init_def) {
          other_store = true;
          break;
        }
        UNROLL_TRACE_TO(in->a, init_def);
        init_at = j;
      }
      if (other_store || !init_def || !step_def ||
          init_def->op != IR_CONST_I64 || init_def->imm != 0 ||
          init_at > bi || step_def->op != IR_ADD_I64)
        continue;
      const ir_inst_t *step_lhs = NULL, *step_rhs = NULL;
      for (size_t j = 0; j < f->len && !step_lhs; ++j)
        if (f->data[j].dst == step_def->a)
          step_lhs = &f->data[j];
      for (size_t j = 0; j < f->len && !step_rhs; ++j)
        if (f->data[j].dst == step_def->b)
          step_rhs = &f->data[j];
      bool reloads_iv = step_lhs && step_lhs->op == IR_LOAD_LOCAL &&
                        step_lhs->imm == iv_slot;
      const ir_inst_t *one = reloads_iv ? step_rhs : step_lhs;
      if (!reloads_iv || !one || one->op != IR_CONST_I64 || one->imm != 1)
        continue;
#undef UNROLL_TRACE_TO
    }

    size_t body_len = body_end - body_start;
    /*
     * Keep diagnostic and production compilation bounded.  Large unroll
     * expansions amplify SSA remapping and CFG edge risk without a measured
     * benefit; leave those loops in their canonical form.
     */
    if (body_len == 0 || trip > 64 || body_len > SIZE_MAX / (size_t)trip ||
        body_len * (size_t)trip > 4096)
      continue;
    {
      /*
       * Full unroll. The exit target must be an explicit BR after the
       * guard whose label exists and lies outside the loop.
       */
      size_t extra = (size_t)(trip - 1) * (body_end - body_start);
      if (extra == 0)
        continue;
      if (f->len + extra > f->cap) {
        size_t nc = f->cap ? f->cap * 2 : 64;
        while (nc < f->len + extra)
          nc *= 2;
        ir_inst_t *nd = native_realloc_array(f->data, nc, sizeof(*nd));
        if (!nd)
          return false;
        f->data = nd;
        f->cap = nc;
      }
      size_t insert_at = body_end;
      memmove(&f->data[insert_at + extra], &f->data[insert_at],
              (f->len - insert_at) * sizeof(ir_inst_t));
      f->len += extra;
      for (int t = 1; t < (int)trip; ++t) {
        size_t base = insert_at + (size_t)(t - 1) * (body_end - body_start);
        int *vmap = NULL;
        size_t vmap_n =
            (size_t)(f->next_value + (int)(body_end - body_start) + 8);
        if (vmap_n < 8)
          vmap_n = 8;
        vmap = native_malloc_array(vmap_n, sizeof(int));
        if (!vmap)
          return false;
        for (size_t m = 0; m < vmap_n; ++m)
          vmap[m] = -1;
        for (size_t k = 0; k < (size_t)(body_end - body_start); ++k) {
          ir_inst_t in = f->data[body_start + k];
          int old_dst = in.dst;
          if (in.dst >= 0) {
            int nd = f->next_value++;
            if ((size_t)old_dst >= vmap_n) {
              size_t nn = (size_t)old_dst + 8;
              int *nv = native_realloc_array(vmap, nn, sizeof(int));
              if (!nv) {
                free(vmap);
                return false;
              }
              for (size_t m = vmap_n; m < nn; ++m)
                nv[m] = -1;
              vmap = nv;
              vmap_n = nn;
            }
            vmap[old_dst] = nd;
            in.dst = nd;
          }
          if (in.a >= 0 && (size_t)in.a < vmap_n && vmap[in.a] >= 0)
            in.a = vmap[in.a];
          if (in.b >= 0 && (size_t)in.b < vmap_n && vmap[in.b] >= 0)
            in.b = vmap[in.b];
          if (in.c >= 0 && (size_t)in.c < vmap_n && vmap[in.c] >= 0)
            in.c = vmap[in.c];
          if (in.d >= 0 && (size_t)in.d < vmap_n && vmap[in.d] >= 0)
            in.d = vmap[in.d];
          f->data[base + k] = in;
        }
        free(vmap);
      }
      /*
       * After unrolling copies, force exit. The exit must be an explicit
       * BR immediately reachable from the guard whose target exists and
       * lies outside this loop; a LABEL fallback could pick the body
       * label itself and leave an infinite loop behind.
       */
      int64_t exit_lab = -1;
      for (size_t j = bi + 1; j < f->len; ++j) {
        if (f->data[j].op == IR_NOP)
          continue;
        if (f->data[j].op == IR_BR && f->data[j].imm != body_lab &&
            f->data[j].imm != header_lab)
          exit_lab = f->data[j].imm;
        break;
      }
      if (exit_lab >= 0) {
        bool exit_exists = false;
        for (size_t j = 0; j < f->len; ++j)
          if (f->data[j].op == IR_LABEL && f->data[j].imm == exit_lab) {
            exit_exists = true;
            break;
          }
        if (!exit_exists)
          exit_lab = -1;
      }
      if (exit_lab >= 0) {
        size_t latch = body_end + extra;
        if (latch < f->len && f->data[latch].op == IR_BR)
          f->data[latch].imm = exit_lab;
      }
      return true;
    }
  }
  return true;
}

