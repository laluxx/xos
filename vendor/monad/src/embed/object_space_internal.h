#ifndef MONAD_EMBED_OBJECT_SPACE_INTERNAL_H
#define MONAD_EMBED_OBJECT_SPACE_INTERNAL_H

#include "include/monad/embed.h"
#include "value_internal.h"

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

typedef struct monad_symbol_entry monad_symbol_entry_t;
typedef struct monad_host_ref_entry monad_host_ref_entry_t;

struct monad_dynamic_binding {
    monad_object_space_t *space;
    char *name;
    char *docstring;
    monad_value_t *value;
    int64_t i64_value;
    monad_value_t *function;
    int has_value;
    int has_i64_value;
    int has_function;
    uint64_t generation;
    uint64_t name_hash;
    struct monad_dynamic_binding *next;
};

struct monad_symbol_entry {
    monad_value_t *value;
    uint64_t hash;
    struct monad_symbol_entry *next;
};

struct monad_host_ref_entry {
    monad_value_t *value;
    uint64_t hash;
    struct monad_host_ref_entry *next;
};

struct monad_object_space {
    monad_runtime_t *runtime;
    pthread_t owner;
    pthread_mutex_t lock;
    struct monad_value_node *values;
    struct monad_cons_slab *cons_slabs;
    struct monad_cons_slab **cons_slab_index;
    size_t cons_slab_index_capacity;
    size_t cons_slab_free_hint;
    monad_symbol_entry_t *symbols;
    monad_symbol_entry_t **symbol_slots;
    size_t symbol_capacity;
    size_t symbol_count;
    monad_host_ref_entry_t *host_refs;
    monad_host_ref_entry_t **host_ref_slots;
    size_t host_ref_capacity;
    size_t host_ref_count;
    monad_dynamic_binding_t *bindings;
    monad_dynamic_binding_t **binding_slots;
    size_t binding_capacity;
    size_t binding_count;
    monad_value_t *nil_value;
    monad_value_t *false_value;
    monad_value_t *true_value;
};


/* Space allocation helpers (defined in object_space.c).  Value constructors
 * allocate their payloads through the owning space's accounting. */
monad_status_t embed_object_space_check(
    struct monad_object_space *space, monad_error_t *error);
monad_status_t embed_symbol_index_reserve(
    struct monad_object_space *space, monad_error_t *error);
monad_symbol_entry_t *embed_symbol_index_find(
    struct monad_object_space *space, const char *name, uint64_t hash);
void embed_symbol_index_insert(
    struct monad_object_space *space, monad_symbol_entry_t *entry);
monad_status_t embed_host_ref_index_reserve(
    struct monad_object_space *space, monad_error_t *error);
monad_host_ref_entry_t *embed_host_ref_index_find(
    struct monad_object_space *space, const char *type_name, void *pointer,
    uint64_t generation, uint64_t hash);
void embed_host_ref_index_insert(
    struct monad_object_space *space, monad_host_ref_entry_t *entry);

/* Space allocation helpers (defined in object_space.c).  Value constructors
 * allocate their payloads through the owning space's accounting. */
void *embed_space_allocate(struct monad_object_space *space, size_t size);
void embed_space_deallocate(struct monad_object_space *space, void *pointer);
char *embed_space_copy_bytes(
    struct monad_object_space *space, const char *bytes, size_t byte_count);
char *embed_space_copy_string(
    struct monad_object_space *space, const char *text);
uint64_t embed_dynamic_hash_host_ref(
    const char *type_name, const void *pointer, uint64_t generation);

#endif
