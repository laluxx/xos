/// hir_bitvector.c — bounded exact bitvector oracle for typed HIR legalization
//// Mathematical representation and failure categories
#include "hir_bitvector.h"
#include <limits.h>

#if !defined(__SIZEOF_INT128__)
#error "HIR exact 64-bit oracle needs a signed 128-bit intermediate"
#endif

__extension__ typedef __int128 hir_wide_t;
static uint64_t mask_width(unsigned width) {
  return width == 64 ? UINT64_MAX : (UINT64_C(1) << width) - UINT64_C(1);
}
static hir_wide_t signed_value(uint64_t bits, unsigned width) {
  uint64_t mask = mask_width(width);
  uint64_t normalized = bits & mask;
  hir_wide_t value = (hir_wide_t)normalized;
  if (normalized & (UINT64_C(1) << (width - 1)))
    value -= (hir_wide_t)1 << width;
  return value;
}
static hir_bv_result_t result(hir_bv_status_t status, uint64_t value,
                              unsigned width) {
  hir_bv_result_t out = {status, value & mask_width(width)};
  return out;
}
static bool integer_type(hir_type_t type) {
  return hir_type_valid(type, false) &&
         (type.kind == HIR_T_SINT || type.kind == HIR_T_UINT);
}

//// Fully defined integer conversions independent of host signed casts
hir_bv_result_t hir_bv_convert(hir_type_t from, hir_type_t to, uint64_t input) {
  if (!integer_type(from) || !integer_type(to))
    return (hir_bv_result_t){HIR_BV_INVALID_TYPE, 0};
  hir_wide_t value = from.kind == HIR_T_SINT
                         ? signed_value(input, from.bits)
                         : (hir_wide_t)(input & mask_width(from.bits));
  if (to.kind == HIR_T_SINT) {
    hir_wide_t lower = -((hir_wide_t)1 << (to.bits - 1));
    hir_wide_t upper = ((hir_wide_t)1 << (to.bits - 1)) - 1;
    if (value < lower || value > upper)
      return result(HIR_BV_IMPLEMENTATION_DEFINED, (uint64_t)value, to.bits);
  }
  return result(HIR_BV_OK, (uint64_t)value, to.bits);
}

//// Exact signed and unsigned arithmetic, shifts and comparisons
hir_bv_result_t hir_bv_evaluate(hir_bv_op_t op, hir_type_t type, uint64_t lhs,
                                uint64_t rhs) {
  if (!integer_type(type))
    return (hir_bv_result_t){HIR_BV_INVALID_TYPE, 0};
  unsigned width = type.bits;
  uint64_t mask = mask_width(width);
  uint64_t a = lhs & mask, b = rhs & mask;
  bool signed_int = type.kind == HIR_T_SINT;
  hir_wide_t x = signed_int ? signed_value(a, width) : (hir_wide_t)a;
  hir_wide_t y = signed_int ? signed_value(b, width) : (hir_wide_t)b;
  hir_wide_t min_signed = -((hir_wide_t)1 << (width - 1));
  hir_wide_t max_signed = ((hir_wide_t)1 << (width - 1)) - 1;
  hir_wide_t answer = 0;
  switch (op) {
  case HIR_BV_ADD:
    answer = x + y;
    break;
  case HIR_BV_SUB:
    answer = x - y;
    break;
  case HIR_BV_MUL:
    /* Keep unsigned multiplication in its defined modulo-2^64 domain.
     * A signed 128-bit intermediate cannot represent UINT64_MAX squared. */
    if (!signed_int)
      return result(HIR_BV_OK, a * b, width);
    answer = x * y;
    break;
  case HIR_BV_DIV:
  case HIR_BV_REM:
    if (!b || (signed_int && x == min_signed && y == -1))
      return result(HIR_BV_UNDEFINED, 0, width);
    answer = op == HIR_BV_DIV ? x / y : x % y;
    break;
  case HIR_BV_SHL:
    if (b >= width || (signed_int && x < 0))
      return result(HIR_BV_UNDEFINED, 0, width);
    answer = x * ((hir_wide_t)1 << b);
    break;
  case HIR_BV_SHR:
    if (b >= width)
      return result(HIR_BV_UNDEFINED, 0, width);
    if (!signed_int)
      return result(HIR_BV_OK, a >> b, width);
    if (x < 0) {
      hir_wide_t divisor = (hir_wide_t)1 << b;
      answer = -((-x + divisor - 1) / divisor);
      return result(HIR_BV_IMPLEMENTATION_DEFINED, (uint64_t)answer, width);
    }
    answer = x / ((hir_wide_t)1 << b);
    break;
  case HIR_BV_AND:
    return result(HIR_BV_OK, a & b, width);
  case HIR_BV_OR:
    return result(HIR_BV_OK, a | b, width);
  case HIR_BV_XOR:
    return result(HIR_BV_OK, a ^ b, width);
  case HIR_BV_EQ:
    return result(HIR_BV_OK, a == b, width);
  case HIR_BV_LT:
    return result(HIR_BV_OK, x < y, width);
  case HIR_BV_LE:
    return result(HIR_BV_OK, x <= y, width);
  default:
    return result(HIR_BV_INVALID_TYPE, 0, width);
  }
  if (signed_int && (answer < min_signed || answer > max_signed))
    return result(HIR_BV_UNDEFINED, 0, width);
  return result(HIR_BV_OK, (uint64_t)answer, width);
}
