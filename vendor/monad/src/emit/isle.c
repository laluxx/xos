/// isle.c — declarative instruction selection and rewrite rules
//// Implementation
/* Declarative instruction-selection rule table (ISLE-inspired shape,
 * clean-room). */
/*
 * ISLE pattern matcher: instruction-selection rules expressed as
 * declarative patterns that match IR subgraphs for native lowering.
 */
#include "ir.h"
#include "machine.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * Typed rewrite/selection rules (ISLE-inspired shape, clean-room).
 * One shared applicator for IR text rewrites and machine form identity folds so
 * peepole (`ir_apply_rules` / `isle_apply_ir`) and machine form byte
 * encoding share the same rule table.
 */

typedef enum {
  ISLE_MATCH_OP = 1,
  ISLE_MATCH_IMM_B = 2,
  ISLE_MATCH_SAME_AB = 4,
} isle_flags_t;

typedef struct {
  const char *name;
  ir_op_t match_op;
  unsigned flags;
  int64_t imm_b;
  ir_op_t emit_op;
  int64_t emit_imm;
  /*
   * cost: lower is better for extraction
   */
  int cost;
} isle_rule_t;

static const isle_rule_t isle_table[] = {
    {"add0", IR_ADD_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_COPY, 0, 1},
    {"mul1", IR_MUL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 1,
     IR_COPY, 0, 1},
    {"mul0", IR_MUL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_CONST_I64, 0, 1},
    {"sub_self", IR_SUB_I64, ISLE_MATCH_OP | ISLE_MATCH_SAME_AB, 0,
     IR_CONST_I64, 0, 1},
    {"xor_self", IR_XOR_I64, ISLE_MATCH_OP | ISLE_MATCH_SAME_AB, 0,
     IR_CONST_I64, 0, 1},
    {"and0", IR_AND_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_CONST_I64, 0, 1},
    {"or0", IR_OR_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0, IR_COPY,
     0, 1},
    /*
     * QBE/Cranelift-style strength identities (clean-room).
     */
    {"xor0", IR_XOR_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_COPY, 0, 1},
    {"and_neg1", IR_AND_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, -1,
     IR_COPY, 0, 1},
    {"or_neg1", IR_OR_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, -1,
     IR_CONST_I64, -1, 1},
    {"shl0", IR_SHL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_COPY, 0, 1},
    {"sar0", IR_SAR_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_COPY, 0, 1},
    {"sub0", IR_SUB_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 0,
     IR_COPY, 0, 1},
    {"div1", IR_DIV_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 1,
     IR_COPY, 0, 1},
    {"mod1", IR_MOD_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 1,
     IR_CONST_I64, 0, 1},
    /*
     * NOTE: no div_self/mod_self rules. x/x == 1 and x%y-style folds
     * delete the divide-by-zero trap when x may be 0 (hardware idiv
     * raises SIGFPE); folding them without a proven-nonzero divisor
     * range changes observable behavior, so they stay out of the shared
     * table (which has no range facts available on the machine path).
     */
    {"mul2", IR_MUL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 2,
     IR_SHL_I64, 1, 2},
    {"mul4", IR_MUL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 4,
     IR_SHL_I64, 2, 2},
    {"mul8", IR_MUL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 8,
     IR_SHL_I64, 3, 2},
    {"mul16", IR_MUL_I64, ISLE_MATCH_OP | ISLE_MATCH_IMM_B, 16,
     IR_SHL_I64, 4, 2},
    {"add_self", IR_ADD_I64, ISLE_MATCH_OP | ISLE_MATCH_SAME_AB, 0,
     IR_SHL_I64, 1, 2},
};

size_t isle_rule_count(void) {
  return sizeof(isle_table) / sizeof(isle_table[0]);
}

const char *isle_rule_name(size_t i) {
  return i < isle_rule_count() ? isle_table[i].name : NULL;
}

int isle_rule_cost(size_t i) {
  return i < isle_rule_count() ? isle_table[i].cost : 1000;
}

/*
 * Map IR op to machine form opcode for shared identity folds.
 */
static mach_opcode_t isle_ir_to_mir_op(ir_op_t op) {
  switch (op) {
  case IR_ADD_I64:
    return MACH_ADD;
  case IR_SUB_I64:
    return MACH_SUB;
  case IR_MUL_I64:
    return MACH_MUL;
  case IR_DIV_I64:
    return MACH_DIV;
  case IR_AND_I64:
    return MACH_AND;
  case IR_OR_I64:
    return MACH_OR;
  case IR_XOR_I64:
    return MACH_XOR;
  case IR_SHL_I64:
    return MACH_SHL;
  case IR_SAR_I64:
    return MACH_SAR;
  case IR_ROR32_I64:
    return MACH_ROR32;
  case IR_COPY:
    return MACH_COPY;
  case IR_SQRT_F64:
    return MACH_SQRT;
  case IR_SIN_F64:
    return MACH_SIN;
  case IR_COS_F64:
    return MACH_COS;
  default:
    return MACH_NOP;
  }
}

/*
 * Find a CONST_I64 with value `sh` defined in the SAME basic block as
 * instruction `idx` (scanning back to the block's LABEL). A definition
 * earlier in the same block dominates this use; a constant from another
 * block only linearly precedes it and may not dominate at all, so the
 * search must not cross the label boundary.
 */
static int isle_same_block_const(const ir_func_t *f, size_t idx,
                                     int64_t sh) {
  for (size_t j = idx; j-- > 0;) {
    ir_op_t op = f->data[j].op;
    if (op == IR_NOP)
      continue;
    if (op == IR_LABEL)
      break;
    if (op == IR_CONST_I64 && f->data[j].dst >= 0 &&
        f->data[j].imm == sh)
      return f->data[j].dst;
  }
  return -1;
}

/*
 * Apply one rule to a IR instruction when rhs const / same-operands match.
 */
static bool isle_try_ir_inst(ir_func_t *f, size_t idx,
                                  ir_inst_t *in, const bool *known,
                                  const int64_t *value) {
  if (!in || in->dst < 0 || in->a < 0)
    return false;
  for (size_t r = 0; r < isle_rule_count(); ++r) {
    const isle_rule_t *rule = &isle_table[r];
    if (in->op != rule->match_op)
      continue;
    if (rule->flags & ISLE_MATCH_SAME_AB) {
      if (in->b != in->a)
        continue;
      if (rule->emit_op == IR_CONST_I64) {
        *in = (ir_inst_t){.op = IR_CONST_I64,
                              .dst = in->dst,
                              .imm = rule->emit_imm};
      } else if (rule->emit_op == IR_SHL_I64) {
        /*
         * a + a → a << 1 or a * 2^n → a << n: need a const for the shift
         * amount.  Use an existing CONST from the same block only;
         * otherwise skip — the strength reduce pass handles the MUL form.
         */
        int sh_v = isle_same_block_const(f, idx, (int64_t)(int)rule->emit_imm);
        if (sh_v >= 0) {
          in->op = IR_SHL_I64;
          in->b = sh_v;
          in->flags = 0;
        } else {
          continue;
        }
      } else {
        *in = (ir_inst_t){
            .op = IR_COPY, .dst = in->dst, .a = in->a, .b = -1};
      }
      return true;
    }
    if ((rule->flags & ISLE_MATCH_IMM_B) == 0)
      continue;
    if (in->b < 0 || !known || !value || !known[in->b] ||
        value[in->b] != rule->imm_b)
      continue;
    if (rule->emit_op == IR_CONST_I64) {
      *in = (ir_inst_t){.op = IR_CONST_I64,
                            .dst = in->dst,
                            .imm = rule->emit_imm};
    } else if (rule->emit_op == IR_SHL_I64) {
      /*
       * mul by power-of-two: rewrite to SHL with a same-block const
       * shift amount; otherwise leave for strength_reduce.
       */
      int sh_v = isle_same_block_const(f, idx, (int64_t)(int)rule->emit_imm);
      if (sh_v >= 0) {
        in->op = IR_SHL_I64;
        in->b = sh_v;
        in->flags = 0;
      } else {
        continue;
      }
    } else {
      *in = (ir_inst_t){
          .op = IR_COPY, .dst = in->dst, .a = in->a, .b = -1};
    }
    return true;
  }
  return false;
}

bool isle_apply_ir(ir_func_t *f) {
  if (!f || f->next_value <= 0)
    return true;
  bool *known = calloc((size_t)f->next_value, sizeof(bool));
  int64_t *value = calloc((size_t)f->next_value, sizeof(int64_t));
  if (!known || !value) {
    free(known);
    free(value);
    return false;
  }
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op == IR_CONST_I64 && in->dst >= 0 &&
        (size_t)in->dst < (size_t)f->next_value) {
      known[in->dst] = true;
      value[in->dst] = in->imm;
    }
    (void)isle_try_ir_inst(f, i, in, known, value);
  }
  free(known);
  free(value);
  return true;
}

/*
 * Shared machine form identity fold using the same rule table (bytes path).
 */
bool isle_apply_mach(mach_func_t *mach) {
  if (!mach || mach->inst_len == 0)
    return true;
  for (size_t i = 0; i < mach->inst_len; ++i) {
    mach_inst_t *in = &mach->insts[i];
    for (size_t r = 0; r < isle_rule_count(); ++r) {
      const isle_rule_t *rule = &isle_table[r];
      mach_opcode_t mop = isle_ir_to_mir_op(rule->match_op);
      if (mop == MACH_NOP || in->opcode != mop)
        continue;
      if (rule->flags & ISLE_MATCH_SAME_AB) {
        if (in->src0.kind != MACH_OPERAND_VREG ||
            in->src1.kind != MACH_OPERAND_VREG ||
            in->src0.as.reg != in->src1.as.reg)
          continue;
        /*
         * Machine-form identity rules like add_self (x+x -> x) are only
         * valid for integer types.  Float ADD(x,x) = 2*x, not x, so
         * skip when the destination vreg is float-typed.
         */
        if (in->dst.kind == MACH_OPERAND_VREG &&
            (size_t)in->dst.as.reg < mach->vreg_len &&
            (mach->vreg_types[in->dst.as.reg] == MACH_TYPE_F64 ||
             mach->vreg_types[in->dst.as.reg] == MACH_TYPE_F32))
          continue;
        if (rule->emit_op == IR_CONST_I64) {
          in->opcode = MACH_COPY;
          in->src0.kind = MACH_OPERAND_IMM;
          in->src0.as.imm = rule->emit_imm;
          in->src1.kind = MACH_OPERAND_NONE;
        } else if (rule->emit_op == IR_SHL_I64) {
          /*
           * add_self (x + x → x << 1): keep the shift semantics; the
           * previous fallthrough turned this into COPY x, computing x
           * instead of 2x.
           */
          in->opcode = MACH_SHL;
          in->src1.kind = MACH_OPERAND_IMM;
          in->src1.as.imm = rule->emit_imm;
        } else {
          in->opcode = MACH_COPY;
          in->src1.kind = MACH_OPERAND_NONE;
        }
        break;
      }
      if ((rule->flags & ISLE_MATCH_IMM_B) == 0)
        continue;
      if (in->src1.kind != MACH_OPERAND_IMM ||
          in->src1.as.imm != rule->imm_b)
        continue;
      if (rule->emit_op == IR_CONST_I64) {
        in->opcode = MACH_COPY;
        in->src0.kind = MACH_OPERAND_IMM;
        in->src0.as.imm = rule->emit_imm;
        in->src1.kind = MACH_OPERAND_NONE;
      } else if (rule->emit_op == IR_SHL_I64) {
        in->opcode = MACH_SHL;
        in->src1.kind = MACH_OPERAND_IMM;
        in->src1.as.imm = rule->emit_imm;
      } else {
        in->opcode = MACH_COPY;
        in->src1.kind = MACH_OPERAND_NONE;
      }
      break;
    }
  }
  return true;
}

/*
 * Back-compat entry used by the optimizer.
 */
bool ir_apply_rules(ir_func_t *f) { return isle_apply_ir(f); }
