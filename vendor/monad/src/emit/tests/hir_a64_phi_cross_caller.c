/// hir_a64_phi_cross_caller.c — freestanding Linux AArch64 ABI oracle
//// Direct C calls into the exact object emitted from the C and Monad frontends
#include <stdint.h>
#ifndef HIR_A64_TRAP_CASE
#define HIR_A64_TRAP_CASE 0
#endif
extern int64_t c_pick(int64_t, int64_t);
extern int64_t mdfn_monad_pick(int64_t, int64_t);
extern int64_t mdfn_swap_iter(int64_t, int64_t, int64_t);
extern int64_t mdfn_safe_quotient(int64_t);
extern int64_t mdfn_div_pair(int64_t, int64_t);
extern int64_t mdfn_mod_pair(int64_t, int64_t);
static __attribute__((noreturn)) void finish(int code) {
  register long x0 __asm__("x0") = code;
  register long x8 __asm__("x8") = 93; /* Linux exit */
  __asm__ volatile("svc #0" : : "r"(x0), "r"(x8) : "memory");
  for (;;) {
  }
}
__attribute__((noreturn)) void _start(void) {
#if HIR_A64_TRAP_CASE == 1
  (void)mdfn_div_pair(7, 0);
#elif HIR_A64_TRAP_CASE == 2
  (void)mdfn_div_pair(INT64_MIN, -1);
#elif HIR_A64_TRAP_CASE == 3
  (void)mdfn_mod_pair(7, 0);
#elif HIR_A64_TRAP_CASE == 4
  (void)mdfn_mod_pair(INT64_MIN, -1);
#else
  for (int64_t x = -18; x <= 18; x++)
    for (int64_t y = -11; y <= 11; y++) {
      int64_t expected = x < y ? x + y : x - y;
      if (c_pick(x, y) != expected)
        finish(1);
      if (mdfn_monad_pick(x, y) != expected)
        finish(2);
      if (mdfn_safe_quotient(x) != (x == 0 ? 17 : 100 / x))
        finish(3);
      for (int64_t n = 0; n < 10; n++)
        if (mdfn_swap_iter(x, y, n) != ((n & 1) ? y - x : x - y))
          finish(4);
    }
  for (int64_t lhs = -18; lhs <= 18; lhs++)
    for (int64_t rhs = -11; rhs <= 11; rhs++)
      if (rhs) {
        if (mdfn_div_pair(lhs, rhs) != lhs / rhs)
          finish(5);
        if (mdfn_mod_pair(lhs, rhs) != lhs % rhs)
          finish(6);
      }
#endif
  finish(0);
}
