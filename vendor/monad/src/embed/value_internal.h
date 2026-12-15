#ifndef MONAD_EMBED_VALUE_INTERNAL_H
#define MONAD_EMBED_VALUE_INTERNAL_H

#include "include/monad/embed.h"

#include <stddef.h>

struct monad_object_space;
struct monad_cons_slab;
struct monad_value_node;

struct monad_value {
    monad_object_space_t *space;
    size_t references;
    size_t internal_references;
    monad_value_kind_t kind;
    uint32_t cons_slab_id;
    union {
        int boolean;
        int64_t i64;
        double f64;
        struct { char *bytes; size_t byte_count; } text;
        struct { monad_value_t *car; monad_value_t *cdr; } cons;
    } as;
};

/* Non-cons values need inventory links for object-space ownership checks.
 * Conses live in slabs and use no per-cell inventory links. Keeping those
 * links in this side node lets the hot pair payload occupy only 48 bytes. */
struct monad_value_node {
    struct monad_value_node *previous;
    struct monad_value_node *next;
    monad_value_t *pending_next;
    monad_value_t value;
};

struct monad_value_procedure_data {
    char *name;
    char *docstring;
    size_t minimum_arity;
    size_t maximum_arity;
    monad_dynamic_native_fn function;
    void *context;
};

static inline struct monad_value_procedure_data *embed_value_procedure_data(
    monad_value_t *value) {
    return (struct monad_value_procedure_data *)
        ((unsigned char *)value + sizeof(*value));
}

static inline const struct monad_value_procedure_data *
embed_value_procedure_data_const(const monad_value_t *value) {
    return (const struct monad_value_procedure_data *)
        ((const unsigned char *)value + sizeof(*value));
}

struct monad_value_host_ref_data {
    char *type_name;
    void *pointer;
    uint64_t generation;
};

static inline struct monad_value_host_ref_data *embed_value_host_ref_data(
    monad_value_t *value) {
    return (struct monad_value_host_ref_data *)
        ((unsigned char *)value + sizeof(*value));
}

static inline const struct monad_value_host_ref_data *
embed_value_host_ref_data_const(const monad_value_t *value) {
    return (const struct monad_value_host_ref_data *)
        ((const unsigned char *)value + sizeof(*value));
}

#define MONAD_CONS_SLAB_CAPACITY 128
struct monad_cons_slab {
    struct monad_cons_slab *next;
    monad_object_space_t *space;
    monad_value_t *free_values;
    size_t live_values;
    uint32_t id;
    _Alignas(16) monad_value_t values[MONAD_CONS_SLAB_CAPACITY];
    monad_value_t *pending_next[MONAD_CONS_SLAB_CAPACITY];
};

_Static_assert(_Alignof(struct monad_value) >= 8,
               "heap values must leave three low pointer tag bits clear");
_Static_assert(sizeof(struct monad_value) <= 48,
               "cons cells must stay dense enough to reduce pointer-chase footprint");
_Static_assert(sizeof(struct monad_value) % 16 == 0,
               "cons slot stride must preserve payload alignment");
_Static_assert(offsetof(struct monad_cons_slab, values) % 16 == 0,
               "cons slab payload array must be 16-byte aligned");
_Static_assert(offsetof(struct monad_value, as.cons) % 16 == 0,
               "cons pair payload must be 16-byte aligned");

/* Internal value lifetime helpers (defined in value.c).  The object space
 * uses them for binding slots and space teardown, where the caller already
 * holds the space lock and the public checked entry points would re-enter. */
void embed_value_retain_internal(monad_value_t *value);
void embed_value_release_internal(monad_value_t *value);
int embed_value_is_immediate(const monad_value_t *value);
monad_value_kind_t embed_value_kind(const monad_value_t *value);
int embed_value_belongs_to_space(const monad_value_t *value,
                                 const monad_object_space_t *space);
int64_t embed_value_i64(const monad_value_t *value);

/* Root scalars (nil/bool singletons) are allocated during space creation. */
monad_value_t *embed_value_make_root_scalar(
    struct monad_object_space *space, monad_value_kind_t kind, int truth);

#endif
