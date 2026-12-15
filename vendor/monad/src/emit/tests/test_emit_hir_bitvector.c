/// test_emit_hir_bitvector.c — bounded integer semantics and independent oracle
/// vectors
//// Deterministic test generation and definedness checks
#include "hir_bitvector.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static uint64_t state = UINT64_C(0x4d4f4e4144484952);
static uint64_t next_u64(void) {
  state ^= state >> 12;
  state ^= state << 25;
  state ^= state >> 27;
  return state * UINT64_C(2685821657736338717);
}
static hir_type_t integer_type(unsigned width, bool is_signed) {
  hir_type_t t = {is_signed ? HIR_T_SINT : HIR_T_UINT, (uint8_t)width, 0};
  return t;
}
static int selfcheck(void) {
  hir_type_t u8 = integer_type(8, false);
  hir_type_t s8 = integer_type(8, true);
  hir_type_t s64 = integer_type(64, true);
  hir_type_t u64 = integer_type(64, false);
  if (hir_bv_evaluate(HIR_BV_ADD, u8, 255, 1).bits != 0 ||
      hir_bv_evaluate(HIR_BV_ADD, s8, 127, 1).status != HIR_BV_UNDEFINED ||
      hir_bv_evaluate(HIR_BV_MUL, u64, UINT64_MAX, UINT64_MAX).bits != 1 ||
      hir_bv_evaluate(HIR_BV_MUL, s64, INT64_MAX, 2).status !=
          HIR_BV_UNDEFINED ||
      hir_bv_convert(u64, s64, UINT64_MAX).status !=
          HIR_BV_IMPLEMENTATION_DEFINED ||
      hir_bv_convert(s64, integer_type(8, true), UINT64_MAX).bits != 0xFF ||
      hir_bv_evaluate(HIR_BV_DIV, s64, UINT64_C(0x8000000000000000), UINT64_MAX)
              .status != HIR_BV_UNDEFINED ||
      hir_bv_evaluate(HIR_BV_DIV, u64, UINT64_MAX, 2).bits != UINT64_MAX / 2 ||
      hir_bv_evaluate(HIR_BV_SHL, s8, 0xFF, 1).status != HIR_BV_UNDEFINED ||
      hir_bv_evaluate(HIR_BV_SHR, s8, 0xFF, 1).status !=
          HIR_BV_IMPLEMENTATION_DEFINED ||
      hir_bv_evaluate(HIR_BV_SHR, s8, 0xFF, 1).bits != 0xFF ||
      hir_bv_convert(s8, u64, 0xFF).bits != UINT64_MAX ||
      hir_bv_convert(u8, u64, 0xFF).bits != 255 ||
      hir_bv_convert(u8, s8, 0xFF).status != HIR_BV_IMPLEMENTATION_DEFINED ||
      hir_bv_evaluate(HIR_BV_SHL, s8, 1, 7).status != HIR_BV_UNDEFINED)
    return 1;
  puts("typed HIR bitvector boundary cases OK");
  return 0;
}
int main(int argc, char **argv) {
  if (argc == 1)
    return selfcheck();
  if (argc != 2 ||
      (strcmp(argv[1], "--vectors") && strcmp(argv[1], "--conversions")))
    return 2;
  if (!strcmp(argv[1], "--vectors")) {
    const unsigned widths[] = {1, 2, 7, 8, 16, 31, 32, 63, 64};
    for (size_t i = 0; i < 10000; ++i) {
      unsigned width = widths[i % (sizeof(widths) / sizeof(widths[0]))];
      bool sign = (i / 9) % 2 == 1;
      hir_bv_op_t op = (hir_bv_op_t)(1 + (i % HIR_BV_LE));
      uint64_t lhs = next_u64(), rhs = next_u64();
      if (i % 17 == 0)
        rhs = 0;
      if (i % 19 == 0)
        rhs = width;
      if (i % 23 == 0)
        lhs = UINT64_MAX;
      if (i % 29 == 0)
        lhs = UINT64_C(1) << (width - 1);
      hir_bv_result_t res =
          hir_bv_evaluate(op, integer_type(width, sign), lhs, rhs);
      printf("%u %u %u %" PRIu64 " %" PRIu64 " %u %" PRIu64 "\n", width,
             (unsigned)sign, (unsigned)op, lhs, rhs, (unsigned)res.status,
             res.bits);
    }
  } else {
    for (unsigned source_width = 1; source_width <= 64; source_width += 3)
      for (unsigned dest_width = 1; dest_width <= 64; dest_width += 5)
        for (unsigned signedness = 0; signedness < 4; ++signedness) {
          uint64_t input = next_u64();
          hir_bv_result_t converted = hir_bv_convert(
              integer_type(source_width, (signedness & 1u) != 0),
              integer_type(dest_width, (signedness & 2u) != 0), input);
          printf("%u %u %u %" PRIu64 " %u %" PRIu64 "\n", source_width,
                 dest_width, signedness, input, (unsigned)converted.status,
                 converted.bits);
        }
  }
  return 0;
}
