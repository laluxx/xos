/// fuzz_mdir.c — hostile MDIR decoder fuzz harness
//// Arbitrary byte-stream import
#include "ir.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * The binary reader is a trust boundary: arbitrary cache/artifact bytes must
 * either decode to verified IR or fail without memory unsafety.  This harness
 * intentionally performs no semantic repair beyond the public loader.
 */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  FILE *file = tmpfile();
  if (!file)
    return 0;
  if (size && fwrite(data, 1, size, file) != size) {
    fclose(file);
    return 0;
  }
  rewind(file);

  ir_func_t f = {0};
  char err[256] = {0};
  if (ir_load_binary(file, &f, NULL, 0, err, sizeof(err))) {
    char verify_err[256] = {0};
    if (!ir_verify(&f, verify_err, sizeof(verify_err)))
      abort();
  }

  ir_func_free(&f);
  fclose(file);
  return 0;
}
