/// opt_memcombine.c — IR optimization pass: memcombine
//// Implementation
/*
 * Memory combination seam.
 *
 * SLP owns the legality proof and the actual widening.  This pass is only a
 * cheap gate, so do not require the scalar memory operations to be textually
 * adjacent: real address/value calculations commonly sit between them.  A
 * block with two scalar i64/f64-flagged loads or stores is enough to hand the
 * function to SLP; SLP still proves contiguity, lane ownership, trapping
 * order, and intervening effects before committing a candidate.
 *
 */
#include "opt_util.h"
#include "ir_internal.h"
#include "emit_compat.h"
#include "emit_internal.h"

bool ir_slp_vectorize(ir_func_t *f);

static bool memcombine_scalar_mem(ir_op_t op) {
  return op == IR_LOAD_I64 || op == IR_STORE_I64;
}

static bool memcombine_candidate(const ir_func_t *f) {
  if (!f || f->len < 2)
    return false;
  size_t block_mem = 0;
  for (size_t i = 0; i < f->len; ++i) {
    ir_op_t op = f->data[i].op;
    if (op == IR_LABEL || op == IR_BR || op == IR_BR_IF ||
        op == IR_RET) {
      block_mem = 0;
      continue;
    }
    if (memcombine_scalar_mem(op) && ++block_mem >= 2)
      return true;
  }
  return false;
}

bool ir_memcombine(ir_func_t *f) {
  if (!memcombine_candidate(f))
    return true;
  return ir_slp_vectorize(f);
}
