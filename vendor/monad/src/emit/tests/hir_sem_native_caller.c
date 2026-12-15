/// hir_sem_native_caller.c — external ABI contract for guarded HIR emission
//// Implementation
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
extern int64_t hir_sem_contract(int64_t x, int64_t y);
extern int64_t hir_sem_safe_div(int64_t x);
extern int64_t hir_sem_boolean_eq(int64_t a, int64_t b);
int main(void) {
  for (int64_t x = -9; x <= 9; ++x)
    for (int64_t y = -7; y <= 7; ++y) {
      int64_t diff = x - y;
      int64_t expected = diff < 0 ? -diff : diff;
      if (hir_sem_contract(x, y) != expected)
        return 1;
    }
  for (int64_t x = -15; x <= 15; ++x) {
    int64_t want = x == 0 ? 17 : 100 / x;
    if (hir_sem_safe_div(x) != want)
      return 2;
  }
  static const int64_t bool_inputs[] = {INT64_MIN, -2, 0, 1, 3, INT64_MAX};
  for (size_t a = 0; a < sizeof(bool_inputs) / sizeof(bool_inputs[0]); ++a)
    for (size_t b = 0; b < sizeof(bool_inputs) / sizeof(bool_inputs[0]); ++b) {
      int64_t expected = (bool_inputs[a] != 0) == (bool_inputs[b] != 0);
      int64_t actual = hir_sem_boolean_eq(bool_inputs[a], bool_inputs[b]);
      if (actual != expected) {
        fprintf(stderr,
                "Bool equality mismatch: %lld, %lld expected %lld got %lld\n",
                (long long)bool_inputs[a], (long long)bool_inputs[b],
                (long long)expected, (long long)actual);
        return 3;
      }
    }
  return 0;
}
