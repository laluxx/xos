#ifndef MONAD_EMBED_REGISTRY_INTERNAL_H
#define MONAD_EMBED_REGISTRY_INTERNAL_H

#include "include/monad/embed.h"
#include "runtime_internal.h"

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

/* Shared embedding internals.  Nothing here is public ABI: the installed
 * headers never expose runtime, registration, or thread structures, and the
 * build hides symbols by default, so these declarations exist only so the
 * embedding subsystem's own translation units can cooperate.
 */

struct monad_module_initialization;

typedef enum monad_runtime_binding_slot_kind {
    MONAD_RUNTIME_BINDING_EMPTY = 0,
    MONAD_RUNTIME_BINDING_NATIVE = 1,
    MONAD_RUNTIME_BINDING_VARIABLE = 2
} monad_runtime_binding_slot_kind_t;

typedef struct monad_runtime_binding_slot {
    const char *name;
    void *binding;
    uint64_t hash;
    monad_runtime_binding_slot_kind_t kind;
} monad_runtime_binding_slot_t;

struct monad_runtime {
    monad_allocator_t allocator;
    pthread_mutex_t lock;
    /* Secondary index lock: writers hold lock then binding_lock for write;
     * native lookup readers use only binding_lock. */
    pthread_rwlock_t binding_lock;
    size_t attached_threads;
    size_t loaded_modules;
    size_t object_spaces;
    struct monad_native_registration *native_registrations;
    struct monad_native_registration *retired_native_registrations;
    struct monad_variable *variables;
    monad_runtime_binding_slot_t *binding_slots;
    size_t binding_capacity;
    size_t binding_count;
    struct monad_foreign_type *foreign_types;
    struct monad_module_initialization *module_initializations;
    uint64_t binding_epoch;
    uint64_t identity;
    uint64_t next_foreign_type_identity;
};

struct monad_thread {
    monad_runtime_t *runtime;
    pthread_t owner;
};

struct monad_module_initialization {
    char *name;
    uint64_t artifact_fingerprint;
    pthread_cond_t ready;
    pthread_t owner;
    int complete;
    struct monad_module_initialization *next;
};

struct monad_module {
    monad_runtime_t *runtime;
    const monad_module_descriptor_t *descriptor;
    size_t retained_functions;
};

struct monad_function {
    monad_module_t *module;
};

struct monad_native_registration {
    monad_runtime_t *runtime;
    char *name;
    char *source_name;
    char *docstring;
    monad_abi_signature_t signature;
    monad_abi_type_t *parameters;
    monad_native_address_t address;
    uint64_t generation;
    uint64_t qtt_fingerprint;
    size_t consumers;
    struct monad_native_owner *owner;
    int retired;
    struct monad_native_registration *retirement_next;
    struct monad_native_owner *retirement_owner;
    uint64_t name_hash;
    struct monad_native_registration *previous;
    struct monad_native_registration *next;
};

struct monad_native_import {
    monad_native_registration_t *registration;
    struct monad_native_owner *owner;
    monad_native_address_t address;
};

typedef struct {
    const char *name;
    monad_native_address_t address;
    monad_native_registration_t *registration;
    struct monad_native_owner *owner;
} monad_native_read_entry_t;

struct monad_native_owner {
    size_t references;
    void *value;
    monad_native_owner_destroy_t destroy;
};

/* The final reference owns the whole LLJIT image. ORCv2 explicitly assigns
 * generated definitions to removable resource lifetimes; this owner supplies
 * the host-side old-reader grace period before destruction:
 * https://llvm.org/docs/ORCv2.html#how-to-remove-code
 */

struct monad_variable {
    monad_runtime_t *runtime;
    char *name;
    char *docstring;
    int64_t value;
    uint64_t generation;
    uint64_t name_hash;
    struct monad_variable *previous;
    struct monad_variable *next;
};

struct monad_binding_snapshot {
    monad_allocator_t allocator;
    size_t count;
    monad_binding_info_t *items;
};

struct monad_foreign_type {
    monad_runtime_t *runtime;
    char *name;
    char *docstring;
    monad_foreign_destroy_fn destroy;
    void *destroy_context;
    monad_foreign_ownership_t ownership;
    monad_foreign_executor_t executor;
    monad_foreign_type_identity_t identity;
    size_t live_objects;
    struct monad_foreign_type *next;
};

struct monad_foreign_object {
    monad_foreign_type_t *type;
    void *payload;
    size_t references;
};

#define MONAD_RUNTIME_BINDING_MIN_CAPACITY ((size_t)16)

typedef struct runtime_binding_index_reservation {
    monad_runtime_binding_slot_t *slots;
    size_t capacity;
} runtime_binding_index_reservation_t;

#ifndef MONAD_VERSION_STRING
#define MONAD_VERSION_STRING "0.1-dev"
#endif

/* Shared helpers (defined in runtime.c): error boundaries, allocator
 * wrappers, and hashing serve every embedding translation unit. */
monad_status_t embed_fail(monad_error_t *error, monad_status_t status,
                          const char *message);
void embed_clear_error(monad_error_t *error);
void embed_runtime_deallocate(monad_runtime_t *runtime, void *pointer);
char *embed_allocator_copy_string(monad_runtime_t *runtime,
                                  const char *source);
uint64_t embed_hash_mix(uint64_t value);
uint64_t embed_hash_string(const char *text);

#endif
