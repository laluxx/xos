/// hir_typed_native_caller.c — linked scalar HIR after typed module import
//// Independent external C caller, ABI subset tested at 64-bit canonical inputs
#include <stdint.h>
#include <stdio.h>

extern int64_t alpha(int64_t x);
extern int64_t mdfn_beta(void);
int main(void) {
  for (int64_t x = 0; x < 65536; ++x) {
    if (alpha(x) != x + 42) return 1;
  }
  if (mdfn_beta() != 7) return 2;
  puts("65537 typed-envelope/native SSA calls OK");
  return 0;
}
