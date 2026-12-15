#ifndef WISP_ARITY_H
#define WISP_ARITY_H

#include "env.h"
#include <stdbool.h>
#include <stddef.h>

#define ARITY_BUCKETS 128

typedef struct ArityEntry {
  char *name;
  int arity;
  bool nullary_function;
  bool constructor;
  ParamKind param_kinds[WISP_MAX_PARAMS];
  int param_fn_arities[WISP_MAX_PARAMS];
  struct ArityEntry *next;
} ArityEntry;

typedef struct ArityTable {
  ArityEntry *inline_buckets[ARITY_BUCKETS];
  ArityEntry **expanded_buckets;
  size_t bucket_count;
  size_t entry_count;
  bool failed;
} ArityTable;

typedef int (*WispArityFallback)(void *context, const char *name);

void arity_set(ArityTable *table, const char *name, int arity);
void arity_set_with_kinds(ArityTable *table, const char *name, int arity,
                          const ParamKind *kinds);
void arity_mark_nullary_function(ArityTable *table, const char *name);
void arity_mark_constructor(ArityTable *table, const char *name);
void arity_set_nullary_function(ArityTable *table, const char *name,
                                bool is_function);
void arity_set_name_aliases(ArityTable *table, const char *name, int arity);
void arity_remove(ArityTable *table, const char *name);
ArityEntry *arity_get_entry(ArityTable *table, const char *name);
int arity_table_get(ArityTable *table, const char *name,
                    WispArityFallback fallback, void *context);
size_t arity_index(const ArityTable *table, const char *name);
size_t arity_bucket_count(const ArityTable *table);
ArityEntry *arity_bucket_at(const ArityTable *table, size_t index);
void arity_free(ArityTable *table);

#endif
