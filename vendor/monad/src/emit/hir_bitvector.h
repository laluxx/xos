/// hir_bitvector.h — language-neutral bitvector semantics and C-definedness oracle
//// Exact integer semantics, distinct from native instruction selection
#ifndef MONAD_HIR_BITVECTOR_H
#define MONAD_HIR_BITVECTOR_H
#include "hir_typed.h"
#include <stdint.h>

typedef enum {
  HIR_BV_ADD = 1, HIR_BV_SUB, HIR_BV_MUL,
  HIR_BV_DIV, HIR_BV_REM, HIR_BV_SHL, HIR_BV_SHR,
  HIR_BV_AND, HIR_BV_OR, HIR_BV_XOR,
  HIR_BV_EQ, HIR_BV_LT, HIR_BV_LE
} hir_bv_op_t;
typedef enum {
  HIR_BV_OK = 0,
  HIR_BV_UNDEFINED = 1,             /* C signed overflow, invalid shift, div0 */
  HIR_BV_IMPLEMENTATION_DEFINED = 2,/* negative signed right shift */
  HIR_BV_INVALID_TYPE = 3
} hir_bv_status_t;
typedef struct {
  hir_bv_status_t status;
  uint64_t bits;                     /* always normalized to operand width */
} hir_bv_result_t;

/* Inputs are raw bit patterns, not host-language signed values.
 * Arithmetic is exact for every signed/unsigned width 1..64; unsigned
 * arithmetic wraps modulo 2^width. Signed operations report ISO C undefined
 * cases explicitly rather than treating them as wrapping optimizations.
 * Negative signed >> returns the conventional arithmetic result but is
 * marked implementation-defined (frontend selects a target policy). */
hir_bv_result_t hir_bv_evaluate(hir_bv_op_t op, hir_type_t type,
                                uint64_t lhs, uint64_t rhs);
/* Explicit conversion: unsigned destination is modulo 2^width; signed
 * destination outside its range is implementation-defined in C. We return
 * a two's-complement candidate value with that status, not a conformance
 * guarantee. Signed-source widening sign-extends; unsigned zero-extends. */
hir_bv_result_t hir_bv_convert(hir_type_t from, hir_type_t to,
                               uint64_t input);
#endif
