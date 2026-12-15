/// opt_cfg_simplify.c — IR optimization pass: cfg simplify
//// Implementation
/*
 * CFG simplification: constant-branch folding, empty-block merging,
 * and trampoline branch threading (BR→LABEL→BR chains flattened,
 * 16-hop max). Runs to fixed point.
 *
 * References:
 *  Skiena — The Algorithm Design Manual, 3rd Ed., Ch.15 §15.1–15.3.
 *  Cooper & Torczon — Engineering a Compiler, 2nd Ed., Ch.9 §9.3.
 *  Cytron, Ferrante, Rosen, Wegman, Zadeck — "Efficiently Computing
 *   SSA Form and the Control Dependence Graph" (TOPLAS 1991).
 *
 */
#include "opt_util.h"
#include "ir_internal.h"
#include "emit_compat.h"
#include "emit_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * True when the block labelled `label` contains PHIs.  Valid IR places
 * PHIs contiguously between the LABEL and the first real instruction, so
 * scanning until the first non-NOP instruction suffices.  Unknown labels
 * report "has phi" so callers stay on the safe side.
 */
static bool cfg_simplify_block_has_phi(const ir_func_t *f, int64_t label) {
  if (label < 0)
    return true;
  size_t k = 0;
  while (k < f->len && !(f->data[k].op == IR_LABEL && f->data[k].imm == label))
    ++k;
  if (k == f->len)
    return true;
  for (++k; k < f->len; ++k) {
    if (f->data[k].op == IR_NOP)
      continue;
    return f->data[k].op == IR_PHI;
  }
  return false;
}

bool ir_cfg_simplify(ir_func_t *f) {
  if (!f)
    return true;

  bool *known = NULL;
  int64_t *value = NULL;
  if (f->next_value > 0) {
    known = (bool *)calloc((size_t)f->next_value, sizeof(bool));
    value = (int64_t *)calloc((size_t)f->next_value, sizeof(int64_t));
    if (!known || !value) {
      free(known);
      free(value);
      return false;
    }
    if (!ir_collect_consts(f, known, value)) {
      free(known);
      free(value);
      return false;
    }
  }

  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op == IR_BR_IF && in->a >= 0 && known && known[in->a] &&
        value[in->a] == 0 &&
        !cfg_simplify_block_has_phi(f, in->imm)) {
      /*
       * Removing a false edge keeps the lexical fallthrough edge. Its target
       * and PHIs are unchanged; the removed target must itself have no PHI.
       */
      *in = (ir_inst_t){.op = IR_NOP, .dst = -1, .a = -1, .b = -1,
                          .c = -1, .d = -1, .e = -1, .f = -1};
    }
    if (in->op == IR_BR || in->op == IR_RET) {
      /*
       * Instructions after an unconditional terminator until the next
       * label are USUALLY unreachable in linear layout -- but exotic
       * predecessor shapes (unlabeled join regions fed by a conditional
       * fallthrough elsewhere) make that assumption unsafe for anything
       * observable. Only erase suffixes made purely of value computation;
       * any store/call/bounds-check keeps the whole suffix alive (the
       * dedicated DCE/ADE passes own real dead-store cleanup).
       */
      bool observable = false;
      size_t jend = i + 1;
      for (; jend < f->len && f->data[jend].op != IR_LABEL; ++jend) {
        ir_op_t op = f->data[jend].op;
        if (op == IR_NOP || op == IR_BR || op == IR_BR_IF ||
            op == IR_RET)
          continue;
        if (op == IR_STORE_LOCAL || op == IR_STORE_I64 ||
            op == IR_CALL || op == IR_COPY_STRUCT ||
            op == IR_ALLOCA || op == IR_BOUNDS_CHECK ||
            op == IR_VEC4_STORE_F64 || op == IR_VEC8_STORE_F32 ||
            op == IR_VEC4_STORE_I64 || op == IR_VEC8_STORE_I64) {
          observable = true;
          break;
        }
      }
      if (!observable)
        for (size_t j = i + 1; j < jend; ++j)
          if (f->data[j].op != IR_NOP)
            (void)ir_erase_instruction(f, j);
    }
  }

  /*
   * Trampoline branch threading: flatten chains of BR -> LABEL -> BR
   * so branch targets point directly to the final destination block.
   *
   * An edge retargeted past a trampoline changes the destination block's
   * predecessor set, which would leave PHI predecessor labels stale (the
   * same hazard that keeps ir_jump_thread disabled).  Threading is
   * therefore skipped whenever the destination block contains PHIs.
   */
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op == IR_BR || in->op == IR_BR_IF) {
      int64_t target = in->imm;
      for (int hop = 0; hop < 16; ++hop) {
        int64_t next_target = -1;
        for (size_t k = 0; k < f->len; ++k) {
          if (f->data[k].op == IR_LABEL && f->data[k].imm == target) {
            size_t next = ir_next_non_nop(f, k + 1);
            if (next < f->len && f->data[next].op == IR_BR &&
                f->data[next].imm != target) {
              if (!cfg_simplify_block_has_phi(f, f->data[next].imm))
                next_target = f->data[next].imm;
            }
            break;
          }
        }
        if (next_target >= 0 && next_target != target)
          target = next_target;
        else
          break;
      }
      in->imm = target;
    }
  }

  free(known);
  free(value);
  return true;
}
