/// hir_patterns_native_caller.c — external C ABI contract for tagged HIR
//// Native execution matrix
#include <stdint.h>
#include <stdio.h>
extern int64_t hir_option_case(int64_t);
extern int64_t hir_result_case(int64_t, int64_t);
extern int64_t hir_option_safe_div(int64_t);
extern int64_t hir_extreme_payload(void);
extern int64_t hir_nested_tags_case(int64_t, int64_t);
int main(void) {
  if (hir_extreme_payload() != 1)
    return 4;
  for (int64_t x = -28; x <= 28; x++) {
    if (hir_option_case(x) != (x < 0 ? -7 : x * 3))
      return 1;
    if (hir_option_safe_div(x) != (x == 0 ? 17 : 100 / x))
      return 3;
    for (int64_t y = -11; y <= 11; y++) {
      if (hir_result_case(x, y) != (y == 0 ? x + 1 : y * 2))
        return 2;
      int64_t actual = hir_nested_tags_case(x, y);
      int64_t expected = x < 0 ? (y == 0 ? x + 1 : 14) : 18;
      if (actual != expected) {
        fprintf(stderr, "nested x=%lld y=%lld: got %lld, expected %lld\n",
                (long long)x, (long long)y, (long long)actual,
                (long long)expected);
        return 5;
      }
    }
  }
  return 0;
}
