/// oracle_driver.c — VM versus emitted x86-64 differential oracle
//// Seeded executable differential corpus
#include "emit_internal.h"

#include <stdio.h>

int main(void) {
  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV,
  };
  char err[512] = {0};
  if (!native_oracle_fuzz(&req, "cc", 24, err, sizeof(err))) {
    fprintf(stderr, "emit oracle: %s\n", err[0] ? err : "differential failure");
    return 1;
  }
  puts("emit oracle: VM/native differential corpus passed");
  return 0;
}
