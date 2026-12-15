/// hir_sha256.h — local dependency-free content digest for MHIR and cache
//// Public contract
#ifndef MONAD_HIR_SHA256_H
#define MONAD_HIR_SHA256_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
  uint32_t h[8];
  uint64_t total;
  unsigned char block[64];
  size_t used;
} hir_sha256_state_t;
void hir_sha256_init(hir_sha256_state_t *s);
void hir_sha256_update(hir_sha256_state_t *s, const void *data, size_t len);
void hir_sha256_finish(hir_sha256_state_t *s, unsigned char out[32]);
void hir_sha256(const void *data, size_t len, unsigned char out[32]);
#endif
