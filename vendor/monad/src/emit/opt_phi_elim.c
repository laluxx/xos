/// opt_phi_elim.c — IR optimization pass: phi elim
//// Implementation
/*
 * PHI elimination for direct-IR backends.
 *
 * The IR optimizer produces SSA PHIs at O2/O3, but the direct-IR
 * encoders (x86-64 assembler, object encoders, portable/stack backends)
 * have no IR_PHI support.  This pass runs as the last optimization
 * step and lowers every PHI through memory while keeping the
 * single-definition property the IR verifier enforces:
 *
 *   dst = phi (L_a: v_a, L_b: v_b)   ->
 *       store local S, v_a        (end of block L_a)
 *       store local S, v_b        (end of block L_b)
 *       load local S -> dst       (block header, replaces the PHI)
 *
 * Each PHI gets a fresh local slot, so every vreg still has exactly one
 * definition (the header load).  Incoming values are read at the
 * predecessor terminator, where they are guaranteed to be defined (the
 * verifier checks PHI edge operands), so there is no parallel-copy
 * hazard: stores only write memory, loads only happen at the header
 * after the branch, and cross-dependent PHIs (v1 = phi(.., v2),
 * v2 = phi(.., v1)) read the live SSA values of their own block.
 *
 */
#include "emit_compat.h"
#include "emit_internal.h"
#include "ir_internal.h"
#include "opt_util.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
  size_t insert_at; /* f->data index to insert the store before */
  int slot;         /* local slot written */
  int value;        /* value stored (defined at the insert point) */
} ir_phi_store_t;

bool ir_phi_elim(ir_func_t *f) {
  if (!f || f->len == 0)
    return true;
  if (!f->data)
    return false;

  bool has_phi = false;
  for (size_t i = 0; i < f->len; ++i) {
    if (f->data[i].op == IR_PHI) {
      if (!f->data[i].phi_incoming || f->data[i].phi_incoming_len == 0)
        return false;
      has_phi = true;
    }
  }
  if (!has_phi)
    return true;

  /*
   * Block map: next_label[i] is the index of the next IR_LABEL at or
   * after i (f->len when none).  The block starting at a label position
   * p occupies [p, next_label[p + 1]).  The entry block (which has no
   * label instruction) occupies [0, first_label).
   */
  size_t stk_next_lbl[257] = {0};
  size_t *next_label = f->len <= 256
                           ? stk_next_lbl
                           : (size_t *)calloc(f->len + 1, sizeof(*next_label));
  if (!next_label)
    return false;
  next_label[f->len] = f->len;
  for (size_t i = f->len; i-- > 0;)
    next_label[i] = f->data[i].op == IR_LABEL ? i : next_label[i + 1];
  size_t first_label = next_label[0];

  ir_phi_store_t *stores = NULL;
  size_t store_count = 0, store_cap = 0;
  /*
   * Fresh slots start past every existing local reference so they can
   * never alias a program local.
   */
  int slot = (int)ir_max_local(f);
  bool ok = true;

  /*
   * Unlabeled (-1) PHI predecessors may name the entry block, but
   * mid-function fallthrough blocks after BR_IF are unlabeled too.
   * Routing every -1 edge's store into the entry block misplaces it
   * (wrong value or use-before-def). Accept the entry-fallthrough shape
   * only when there is exactly one -1 incoming overall and its value is
   * defined inside the entry region; otherwise leave the PHIs untouched
   * (the native machine path lowers them itself).
   */
  {
    size_t neg_count = 0;
    int neg_value = -1;
    for (size_t i = 0; i < f->len; ++i) {
      const ir_inst_t *in = &f->data[i];
      if (in->op != IR_PHI || !in->phi_incoming)
        continue;
      for (size_t k = 0; k < in->phi_incoming_len; ++k) {
        if (in->phi_incoming[k].predecessor_label < 0) {
          ++neg_count;
          neg_value = in->phi_incoming[k].value;
        }
      }
    }
    if (neg_count > 1)
      return true;
    if (neg_count == 1 && neg_value >= 0) {
      bool defined_in_entry = false;
      for (size_t j = 0; j < first_label; ++j)
        if (f->data[j].dst == neg_value) {
          defined_in_entry = true;
          break;
        }
      if (!defined_in_entry)
        return true;
    }
  }

  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op != IR_PHI)
      continue;
    if (!in->phi_incoming || in->phi_incoming_len == 0) {
      ok = false;
      goto done;
    }

    /*
     * Header position of this PHI: the nearest preceding label.
     */
    size_t header_pos = SIZE_MAX;
    for (size_t j = i; j-- > 0;) {
      if (f->data[j].op == IR_LABEL) {
        header_pos = j;
        break;
      }
    }

    for (size_t k = 0; k < in->phi_incoming_len; ++k) {
      int64_t pred = in->phi_incoming[k].predecessor_label;
      int value = in->phi_incoming[k].value;
      size_t insert_at = SIZE_MAX;

      /*
       * A label can cover several CFG blocks: the fallthrough after BR_IF
       * need not have its own IR_LABEL.  The PHI predecessor names the
       * block that starts at the label, so its edge terminator is the first
       * terminator after that label, not the last one before the next label.
       * Choosing the last terminator skips the store when an earlier BR_IF
       * jumps directly to the PHI header.
       */
      for (size_t j = 0; j < f->len; ++j) {
        if (f->data[j].op != IR_LABEL || f->data[j].imm != pred)
          continue;
        size_t pend = next_label[j + 1];
        insert_at = pend;
        for (size_t t = j + 1; t < pend; ++t) {
          ir_op_t op = f->data[t].op;
          if (op == IR_BR || op == IR_BR_IF || op == IR_RET) {
            insert_at = t;
            break;
          }
        }
        break;
      }
      if (insert_at == SIZE_MAX) {
        /*
         * Unlabeled predecessor: the entry block.  The edge into the
         * header is either the entry block's fallthrough (the header is
         * the first labeled block) or its terminator branch.  Bound the
         * scan to the entry block itself, [0, first_label): a header
         * beyond another labeled block must be reached by an explicit
         * branch, which lives inside the entry block.
         */
        if (header_pos == SIZE_MAX)
          continue; /* defensively skip a malformed shape */
        insert_at = first_label;
        for (size_t t = 0; t < first_label; ++t) {
          ir_op_t op = f->data[t].op;
          if (op == IR_BR || op == IR_BR_IF || op == IR_RET) {
            insert_at = t;
            break;
          }
        }
      }

      if (store_count == store_cap) {
        size_t ncap = store_cap ? store_cap * 2 : 8;
        ir_phi_store_t *ns =
            (ir_phi_store_t *)realloc(stores, ncap * sizeof(*ns));
        if (!ns) {
          ok = false;
          goto done;
        }
        stores = ns;
        store_cap = ncap;
      }
      stores[store_count++] = (ir_phi_store_t){
          .insert_at = insert_at, .slot = slot, .value = value};
    }

    /*
     * Rewrite the PHI into a single header load (keeps SSA single-def).
     */
    int dst = in->dst;
    /* PHI edges and auxiliary operands are instruction-owned.  Dropping the
     * struct without disposing it leaks incoming arrays on every lowered
     * join. Keep the destination SSA identity, release only PHI metadata. */
    ir_inst_discard(in);
    *in = (ir_inst_t){.op = IR_LOAD_LOCAL,
                      .dst = dst,
                      .imm = slot,
                      .a = -1,
                      .b = -1,
                      .c = -1,
                      .d = -1,
                      .e = -1,
                      .f = -1,
                      .effects = IR_EFFECT_READ_LOCAL};
    ++slot;
  }

  /*
   * Insert stores newest-position-first so earlier insert points stay
   * valid (inserting at position p shifts only indices >= p).
   */
  for (size_t i = 1; i < store_count; ++i) {
    ir_phi_store_t key = stores[i];
    size_t j = i;
    while (j > 0 && stores[j - 1].insert_at < key.insert_at) {
      stores[j] = stores[j - 1];
      --j;
    }
    stores[j] = key;
  }
  for (size_t i = 0; i < store_count; ++i) {
    size_t at = stores[i].insert_at;
    if (!ir_ensure_inst_space(f, 1)) {
      ok = false;
      goto done;
    }
    memmove(&f->data[at + 1], &f->data[at], (f->len - at) * sizeof(ir_inst_t));
    f->data[at] = (ir_inst_t){.op = IR_STORE_LOCAL,
                              .dst = -1,
                              .a = stores[i].value,
                              .b = -1,
                              .c = -1,
                              .d = -1,
                              .e = -1,
                              .f = -1,
                              .imm = stores[i].slot,
                              .effects = IR_EFFECT_WRITE_LOCAL};
    ++f->len;
  }

done:
  free(stores);
  if (next_label != stk_next_lbl)
    free(next_label);
  return ok;
}
