#include "hir_sha256.h"

#include <string.h>

static uint32_t rotr32(uint32_t x, unsigned n) {
  return (x >> n) | (x << (32u - n));
}

static uint32_t load_be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void store_be32(uint8_t *p, uint32_t x) {
  p[0] = (uint8_t)(x >> 24);
  p[1] = (uint8_t)(x >> 16);
  p[2] = (uint8_t)(x >> 8);
  p[3] = (uint8_t)x;
}

static void store_be64(uint8_t *p, uint64_t x) {
  for (unsigned i = 0; i < 8u; ++i)
    p[i] = (uint8_t)(x >> (56u - 8u * i));
}

static void transform(HIRSha256 *ctx, const uint8_t block[64]) {
  static const uint32_t k[64] = {
      0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu,
      0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u,
      0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u,
      0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
      0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau, 0x983e5152u,
      0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
      0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu,
      0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
      0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u,
      0xd6990624u, 0xf40e3585u, 0x106aa070u, 0x19a4c116u, 0x1e376c08u,
      0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu,
      0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
      0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
  uint32_t w[64];
  uint32_t a, b, c, d, e, f, g, h;

  for (unsigned i = 0; i < 16u; ++i)
    w[i] = load_be32(block + i * 4u);
  for (unsigned i = 16u; i < 64u; ++i) {
    uint32_t s0 =
        rotr32(w[i - 15u], 7u) ^ rotr32(w[i - 15u], 18u) ^ (w[i - 15u] >> 3u);
    uint32_t s1 =
        rotr32(w[i - 2u], 17u) ^ rotr32(w[i - 2u], 19u) ^ (w[i - 2u] >> 10u);
    w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
  }

  a = ctx->state[0];
  b = ctx->state[1];
  c = ctx->state[2];
  d = ctx->state[3];
  e = ctx->state[4];
  f = ctx->state[5];
  g = ctx->state[6];
  h = ctx->state[7];

  for (unsigned i = 0; i < 64u; ++i) {
    uint32_t s1 = rotr32(e, 6u) ^ rotr32(e, 11u) ^ rotr32(e, 25u);
    uint32_t ch = (e & f) ^ ((~e) & g);
    uint32_t t1 = h + s1 + ch + k[i] + w[i];
    uint32_t s0 = rotr32(a, 2u) ^ rotr32(a, 13u) ^ rotr32(a, 22u);
    uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t t2 = s0 + maj;
    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }

  ctx->state[0] += a;
  ctx->state[1] += b;
  ctx->state[2] += c;
  ctx->state[3] += d;
  ctx->state[4] += e;
  ctx->state[5] += f;
  ctx->state[6] += g;
  ctx->state[7] += h;
}

void hir_graph_sha256_init(HIRSha256 *ctx) {
  static const uint32_t init[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                                   0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                                   0x1f83d9abu, 0x5be0cd19u};
  if (!ctx)
    return;
  memcpy(ctx->state, init, sizeof(init));
  ctx->bit_count = 0;
  ctx->block_len = 0;
}

void hir_graph_sha256_update(HIRSha256 *ctx, const void *data, size_t size) {
  const uint8_t *p = (const uint8_t *)data;
  if (!ctx || (!p && size != 0))
    return;

  while (size != 0) {
    size_t room = 64u - ctx->block_len;
    size_t take = size < room ? size : room;
    memcpy(ctx->block + ctx->block_len, p, take);
    ctx->block_len += take;
    p += take;
    size -= take;
    ctx->bit_count += (uint64_t)take * 8u;
    if (ctx->block_len == 64u) {
      transform(ctx, ctx->block);
      ctx->block_len = 0;
    }
  }
}

void hir_graph_sha256_final(HIRSha256 *ctx, uint8_t out[32]) {
  uint8_t len[8];
  uint8_t one = 0x80u;
  uint8_t zero = 0;
  uint64_t bits;

  if (!ctx || !out)
    return;
  bits = ctx->bit_count;
  store_be64(len, bits);
  hir_graph_sha256_update(ctx, &one, 1u);
  while (ctx->block_len != 56u)
    hir_graph_sha256_update(ctx, &zero, 1u);
  /* update() counts padding; restore encoded original length explicitly. */
  memcpy(ctx->block + 56u, len, 8u);
  transform(ctx, ctx->block);
  ctx->block_len = 0;

  for (unsigned i = 0; i < 8u; ++i)
    store_be32(out + i * 4u, ctx->state[i]);

  memset(ctx, 0, sizeof(*ctx));
}
