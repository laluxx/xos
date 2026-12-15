#ifndef STRING_INDEX_H
#define STRING_INDEX_H

#include <stdbool.h>
#include <stddef.h>

typedef struct StringIndex StringIndex;

/* Keys are borrowed and must remain valid until the index is freed. */
StringIndex *string_index_create(void);
void string_index_free(StringIndex *index);
bool string_index_get(const StringIndex *index, const char *key,
                      size_t *value_out);
bool string_index_insert(StringIndex *index, const char *key, size_t value);

#endif
