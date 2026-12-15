#include "string_index.h"

#include "compiler_diagnostic.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const char *key;
  size_t value;
} StringIndexSlot;

struct StringIndex {
  StringIndexSlot *slots;
  size_t count;
  size_t capacity;
};

static void *string_index_xcalloc(size_t count, size_t size) {
  void *result = calloc(count, size);
  if (!result) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0,
                        0, 0, 0, "could not allocate string-index storage");
    abort();
  }
  return result;
}

static uint64_t string_index_hash(const char *key) {
  uint64_t hash = UINT64_C(0xcbf29ce484222325);
  for (const unsigned char *p = (const unsigned char *)key; *p; p++) {
    hash ^= *p;
    hash *= UINT64_C(0x100000001b3);
  }
  return hash;
}

static size_t string_index_slot(const StringIndexSlot *slots, size_t capacity,
                                const char *key, uint64_t hash) {
  size_t slot = (size_t)hash & (capacity - 1);
  while (slots[slot].key && strcmp(slots[slot].key, key) != 0)
    slot = (slot + 1) & (capacity - 1);
  return slot;
}

static void string_index_grow(StringIndex *index) {
  size_t new_capacity = index->capacity ? index->capacity * 2 : 16;
  StringIndexSlot *new_slots =
      string_index_xcalloc(new_capacity, sizeof(*new_slots));

  for (size_t i = 0; i < index->capacity; i++) {
    StringIndexSlot old = index->slots[i];
    if (!old.key)
      continue;
    size_t slot = string_index_slot(new_slots, new_capacity, old.key,
                                    string_index_hash(old.key));
    new_slots[slot] = old;
  }

  free(index->slots);
  index->slots = new_slots;
  index->capacity = new_capacity;
}

StringIndex *string_index_create(void) {
  return string_index_xcalloc(1, sizeof(StringIndex));
}

void string_index_free(StringIndex *index) {
  if (!index)
    return;
  free(index->slots);
  free(index);
}

bool string_index_get(const StringIndex *index, const char *key,
                      size_t *value_out) {
  if (!index || !key || !index->capacity)
    return false;

  size_t slot = string_index_slot(index->slots, index->capacity, key,
                                  string_index_hash(key));
  if (!index->slots[slot].key)
    return false;
  if (value_out)
    *value_out = index->slots[slot].value;
  return true;
}

bool string_index_insert(StringIndex *index, const char *key, size_t value) {
  if (!index || !key)
    return false;

  uint64_t hash = string_index_hash(key);
  if (index->capacity) {
    size_t slot = string_index_slot(index->slots, index->capacity, key, hash);
    if (index->slots[slot].key)
      return false;
  }

  if (!index->capacity || index->count >= index->capacity - index->capacity / 4)
    string_index_grow(index);

  size_t slot = string_index_slot(index->slots, index->capacity, key, hash);
  index->slots[slot].key = key;
  index->slots[slot].value = value;
  index->count++;
  return true;
}
