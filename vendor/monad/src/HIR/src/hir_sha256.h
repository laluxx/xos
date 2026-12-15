#ifndef HIR_GRAPH_SHA256_H
#define HIR_GRAPH_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct HIRSha256 {
    uint32_t state[8];
    uint64_t bit_count;
    uint8_t block[64];
    size_t block_len;
} HIRSha256;

void hir_graph_sha256_init(HIRSha256 *ctx);
void hir_graph_sha256_update(HIRSha256 *ctx, const void *data, size_t size);
void hir_graph_sha256_final(HIRSha256 *ctx, uint8_t out[32]);

#endif
