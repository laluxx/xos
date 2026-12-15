#include "wisp_arity.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ArityEntry **arity_buckets(ArityTable *table) {
  return table->expanded_buckets ? table->expanded_buckets
                                 : table->inline_buckets;
}

size_t arity_bucket_count(const ArityTable *table) {
  return table && table->bucket_count ? table->bucket_count : ARITY_BUCKETS;
}

ArityEntry *arity_bucket_at(const ArityTable *table, size_t index) {
  if (!table || index >= arity_bucket_count(table))
    return NULL;
  return table->expanded_buckets ? table->expanded_buckets[index]
                                 : table->inline_buckets[index];
}

static size_t arity_hash(const char *name) {
  size_t hash = 5381;
  if (name)
    while (*name)
      hash = hash * 33 + (unsigned char)*name++;
  return hash;
}

size_t arity_index(const ArityTable *table, const char *name) {
  return arity_hash(name) % arity_bucket_count(table);
}

static bool arity_grow(ArityTable *table) {
  size_t old_size = arity_bucket_count(table);
  if (old_size > SIZE_MAX / 2)
    return false;
  size_t new_size = old_size * 2;
  if (new_size > SIZE_MAX / sizeof(ArityEntry *))
    return false;

  ArityEntry **buckets = calloc(new_size, sizeof(*buckets));
  if (!buckets)
    return false;
  ArityEntry **old_buckets = arity_buckets(table);
  for (size_t i = 0; i < old_size; i++) {
    ArityEntry *entry = old_buckets[i];
    while (entry) {
      ArityEntry *next = entry->next;
      size_t index = arity_hash(entry->name) % new_size;
      entry->next = buckets[index];
      buckets[index] = entry;
      entry = next;
    }
    old_buckets[i] = NULL;
  }
  if (table->expanded_buckets)
    free(table->expanded_buckets);
  table->expanded_buckets = buckets;
  table->bucket_count = new_size;
  return true;
}

static bool arity_name_valid(const char *name) {
  return name && name[0] != '\0';
}

ArityEntry *arity_get_entry(ArityTable *table, const char *name) {
  if (!table || !arity_name_valid(name))
    return NULL;
  size_t index = arity_index(table, name);
  for (ArityEntry *entry = arity_buckets(table)[index]; entry;
       entry = entry->next)
    if (strcmp(entry->name, name) == 0)
      return entry;
  return NULL;
}

void arity_set(ArityTable *table, const char *name, int arity) {
  if (!table || !arity_name_valid(name))
    return;
  ArityEntry *entry = arity_get_entry(table, name);
  if (entry) {
    entry->arity = arity;
    return;
  }

  entry = calloc(1, sizeof(*entry));
  if (!entry) {
    table->failed = true;
    return;
  }
  entry->name = strdup(name);
  if (!entry->name) {
    free(entry);
    table->failed = true;
    return;
  }
  entry->arity = arity;
  memset(entry->param_kinds, PARAM_VALUE, sizeof(entry->param_kinds));
  memset(entry->param_fn_arities, -1, sizeof(entry->param_fn_arities));
  size_t index = arity_index(table, name);
  entry->next = arity_buckets(table)[index];
  arity_buckets(table)[index] = entry;
  table->entry_count++;
  if (table->entry_count >
          arity_bucket_count(table) - arity_bucket_count(table) / 4 &&
      !arity_grow(table))
    table->failed = true;
}

void arity_mark_nullary_function(ArityTable *table, const char *name) {
  ArityEntry *entry = arity_get_entry(table, name);
  if (entry)
    entry->nullary_function = true;
}

void arity_mark_constructor(ArityTable *table, const char *name) {
  ArityEntry *entry = arity_get_entry(table, name);
  if (entry)
    entry->constructor = true;
}

void arity_set_nullary_function(ArityTable *table, const char *name,
                                bool is_function) {
  ArityEntry *entry = arity_get_entry(table, name);
  if (entry)
    entry->nullary_function = is_function;
}

void arity_set_name_aliases(ArityTable *table, const char *name, int arity) {
  if (!table || !name || arity < 0)
    return;

  const char *suffix = name + strlen(name);
  while (suffix > name && suffix[-1] >= '0' && suffix[-1] <= '9')
    suffix--;
  const char *digits = suffix;
  char *owned_base = NULL;
  const char *base = name;
  if (digits < name + strlen(name)) {
    char *end = NULL;
    long encoded = strtol(digits, &end, 10);
    if (end != name + strlen(name) || encoded != arity)
      return;
    size_t base_length =
        (size_t)((digits > name && digits[-1] == '/') ? digits - name - 1
                                                      : digits - name);
    owned_base = strndup(name, base_length);
    if (!owned_base) {
      table->failed = true;
      return;
    }
    base = owned_base;
  }

  size_t capacity = strlen(base) + 32;
  char *alias = malloc(capacity);
  if (!alias) {
    table->failed = true;
    free(owned_base);
    return;
  }
  ArityEntry *existing = arity_get_entry(table, base);
  if (!existing || existing->arity == arity)
    arity_set(table, base, arity);
  snprintf(alias, capacity, "%s%d", base, arity);
  existing = arity_get_entry(table, alias);
  if (!existing || existing->arity == arity)
    arity_set(table, alias, arity);
  snprintf(alias, capacity, "%s/%d", base, arity);
  existing = arity_get_entry(table, alias);
  if (!existing || existing->arity == arity)
    arity_set(table, alias, arity);
  free(alias);
  free(owned_base);
}

void arity_set_with_kinds(ArityTable *table, const char *name, int arity,
                          const ParamKind *kinds) {
  if (!table || !arity_name_valid(name))
    return;
  arity_set(table, name, arity);
  if (!kinds)
    return;
  ArityEntry *entry = arity_get_entry(table, name);
  if (entry)
    for (int i = 0; i < arity && i < WISP_MAX_PARAMS; i++)
      entry->param_kinds[i] = kinds[i];
  arity_set_name_aliases(table, name, arity);
}

int arity_table_get(ArityTable *table, const char *name,
                    WispArityFallback fallback, void *context) {
  ArityEntry *entry = arity_get_entry(table, name);
  if (entry)
    return entry->arity;
  if (fallback) {
    int arity = fallback(context, name);
    if (arity != -2)
      return arity;
  }
  return -2;
}

void arity_remove(ArityTable *table, const char *name) {
  if (!table || !arity_name_valid(name))
    return;
  size_t index = arity_index(table, name);
  ArityEntry **link = &arity_buckets(table)[index];
  while (*link) {
    ArityEntry *entry = *link;
    if (strcmp(entry->name, name) == 0) {
      *link = entry->next;
      free(entry->name);
      free(entry);
      table->entry_count--;
      return;
    }
    link = &entry->next;
  }
}

void arity_free(ArityTable *table) {
  if (!table)
    return;
  size_t count = arity_bucket_count(table);
  ArityEntry **buckets = arity_buckets(table);
  for (size_t i = 0; i < count; i++) {
    ArityEntry *entry = buckets[i];
    while (entry) {
      ArityEntry *next = entry->next;
      free(entry->name);
      free(entry);
      entry = next;
    }
  }
  free(table->expanded_buckets);
  memset(table, 0, sizeof(*table));
}
