#include "fast_hash64.h"

#include <string.h>

/*
 * Streaming XXH64 (seed 0), implemented from the published xxHash algorithm:
 * https://github.com/Cyan4973/xxHash/blob/v0.8.2/xxhash.h
 * Non-cryptographic; suitable for cache fingerprints, not authenticity checks.
 */
#define PRIME64_1 UINT64_C(11400714785074694791)
#define PRIME64_2 UINT64_C(14029467366897019727)
#define PRIME64_3 UINT64_C(1609587929392839161)
#define PRIME64_4 UINT64_C(9650029242287828579)
#define PRIME64_5 UINT64_C(2870177450012600261)

static uint64_t rotate_left(uint64_t value, unsigned shift) {
  return (value << shift) | (value >> (64 - shift));
}

static uint64_t read_u64_le(const unsigned char *data) {
#if defined(_WIN32) ||                                                         \
    (defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) &&            \
     __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
  uint64_t value;
  memcpy(&value, data, sizeof(value));
  return value;
#else
  return (uint64_t)data[0] | ((uint64_t)data[1] << 8) |
         ((uint64_t)data[2] << 16) | ((uint64_t)data[3] << 24) |
         ((uint64_t)data[4] << 32) | ((uint64_t)data[5] << 40) |
         ((uint64_t)data[6] << 48) | ((uint64_t)data[7] << 56);
#endif
}

static uint32_t read_u32_le(const unsigned char *data) {
#if defined(_WIN32) ||                                                         \
    (defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) &&            \
     __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
  uint32_t value;
  memcpy(&value, data, sizeof(value));
  return value;
#else
  return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
         ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
#endif
}

static uint64_t round_lane(uint64_t lane, uint64_t input) {
  lane += input * PRIME64_2;
  lane = rotate_left(lane, 31);
  return lane * PRIME64_1;
}

static uint64_t merge_lane(uint64_t hash, uint64_t lane) {
  hash ^= round_lane(0, lane);
  return hash * PRIME64_1 + PRIME64_4;
}

static void process_stripe(FastHash64 *state, const unsigned char *data) {
  state->lane1 = round_lane(state->lane1, read_u64_le(data));
  state->lane2 = round_lane(state->lane2, read_u64_le(data + 8));
  state->lane3 = round_lane(state->lane3, read_u64_le(data + 16));
  state->lane4 = round_lane(state->lane4, read_u64_le(data + 24));
}

void fast_hash64_init(FastHash64 *state) {
  state->total_length = 0;
  state->lane1 = PRIME64_1 + PRIME64_2;
  state->lane2 = PRIME64_2;
  state->lane3 = 0;
  state->lane4 = UINT64_C(0) - PRIME64_1;
  state->buffered = 0;
}

void fast_hash64_update(FastHash64 *state, const void *input, size_t length) {
  const unsigned char *data = (const unsigned char *)input;
  if (length == 0)
    return;

  state->total_length += (uint64_t)length;
  if (length < sizeof(state->buffer) - state->buffered) {
    memcpy(state->buffer + state->buffered, data, length);
    state->buffered += length;
    return;
  }

  if (state->buffered != 0) {
    size_t fill = sizeof(state->buffer) - state->buffered;
    memcpy(state->buffer + state->buffered, data, fill);
    process_stripe(state, state->buffer);
    data += fill;
    length -= fill;
    state->buffered = 0;
  }

  while (length >= sizeof(state->buffer)) {
    process_stripe(state, data);
    data += sizeof(state->buffer);
    length -= sizeof(state->buffer);
  }

  if (length != 0) {
    memcpy(state->buffer, data, length);
    state->buffered = length;
  }
}

uint64_t fast_hash64_digest(const FastHash64 *state) {
  uint64_t hash;
  if (state->total_length >= sizeof(state->buffer)) {
    hash = rotate_left(state->lane1, 1) + rotate_left(state->lane2, 7) +
           rotate_left(state->lane3, 12) + rotate_left(state->lane4, 18);
    hash = merge_lane(hash, state->lane1);
    hash = merge_lane(hash, state->lane2);
    hash = merge_lane(hash, state->lane3);
    hash = merge_lane(hash, state->lane4);
  } else {
    hash = PRIME64_5;
  }
  hash += state->total_length;

  const unsigned char *data = state->buffer;
  const unsigned char *end = data + state->buffered;
  while ((size_t)(end - data) >= 8) {
    hash ^= round_lane(0, read_u64_le(data));
    hash = rotate_left(hash, 27) * PRIME64_1 + PRIME64_4;
    data += 8;
  }
  if ((size_t)(end - data) >= 4) {
    hash ^= (uint64_t)read_u32_le(data) * PRIME64_1;
    hash = rotate_left(hash, 23) * PRIME64_2 + PRIME64_3;
    data += 4;
  }
  while (data < end) {
    hash ^= (uint64_t)*data * PRIME64_5;
    hash = rotate_left(hash, 11) * PRIME64_1;
    data++;
  }

  hash ^= hash >> 33;
  hash *= PRIME64_2;
  hash ^= hash >> 29;
  hash *= PRIME64_3;
  hash ^= hash >> 32;
  return hash;
}
