#ifndef MONAD_TOOLING_FAST_HASH64_H
#define MONAD_TOOLING_FAST_HASH64_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint64_t total_length;
  uint64_t lane1;
  uint64_t lane2;
  uint64_t lane3;
  uint64_t lane4;
  unsigned char buffer[32];
  size_t buffered;
} FastHash64;

void fast_hash64_init(FastHash64 *state);
void fast_hash64_update(FastHash64 *state, const void *data, size_t length);
uint64_t fast_hash64_digest(const FastHash64 *state);

#ifdef __cplusplus
}
#endif

#endif
