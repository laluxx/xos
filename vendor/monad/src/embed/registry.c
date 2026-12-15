#define _POSIX_C_SOURCE 200809L
#include "include/monad/embed.h"
#include "runtime_internal.h"
#include "registry_internal.h"

#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

/*
 * Runtime binding registry translation unit.  Owns the open-addressed
 * binding index, native registrations with generational live cells, i64
 * variable cells, immutable binding snapshots, and module binding/unload.
 */


monad_native_owner_t *monad_native_owner_create(
    void *value, monad_native_owner_destroy_t destroy) {
    if (!value || !destroy) return NULL;
    monad_native_owner_t *owner = malloc(sizeof(*owner));
    if (!owner) return NULL;
    *owner = (monad_native_owner_t){1, value, destroy};
    return owner;
}

void monad_native_owner_retain(monad_native_owner_t *owner) {
    if (owner) __atomic_add_fetch(&owner->references, 1, __ATOMIC_RELAXED);
}

void monad_native_owner_release(monad_native_owner_t *owner) {
    if (!owner) return;
    if (__atomic_sub_fetch(&owner->references, 1, __ATOMIC_ACQ_REL) != 0)
        return;
    owner->destroy(owner->value);
    free(owner);
}

struct monad_native_read_snapshot {
    monad_allocator_t allocator;
    monad_runtime_t *runtime;
    uint64_t generation;
    size_t count;
    monad_native_read_entry_t entries[];
};

static int native_read_entry_compare(const void *left, const void *right) {
    const monad_native_read_entry_t *a = left;
    const monad_native_read_entry_t *b = right;
    return strcmp(a->name, b->name);
}

static size_t runtime_binding_index_capacity_for(size_t count) {
    size_t capacity = MONAD_RUNTIME_BINDING_MIN_CAPACITY;
    while (count > capacity - capacity / 4) {
        if (capacity > SIZE_MAX / 2) return 0;
        capacity *= 2;
    }
    return capacity;
}

static monad_runtime_binding_slot_t *runtime_binding_index_find_hash_locked(
    monad_runtime_t *runtime, const char *name, uint64_t hash) {
    if (!runtime->binding_capacity) return NULL;
    size_t mask = runtime->binding_capacity - 1;
    size_t index = (size_t)hash & mask;
    for (;;) {
        monad_runtime_binding_slot_t *slot = &runtime->binding_slots[index];
        if (slot->kind == MONAD_RUNTIME_BINDING_EMPTY) return NULL;
        if (slot->hash == hash && strcmp(slot->name, name) == 0) return slot;
        index = (index + 1) & mask;
    }
}

static monad_runtime_binding_slot_t *runtime_binding_index_find_locked(
    monad_runtime_t *runtime, const char *name) {
    return runtime_binding_index_find_hash_locked(runtime, name,
                                                  embed_hash_string(name));
}

static void runtime_binding_index_insert_into(
    monad_runtime_binding_slot_t *slots, size_t capacity,
    monad_runtime_binding_slot_t entry) {
    size_t mask = capacity - 1;
    size_t index = (size_t)entry.hash & mask;
    while (slots[index].kind != MONAD_RUNTIME_BINDING_EMPTY)
        index = (index + 1) & mask;
    slots[index] = entry;
}

static void runtime_binding_index_insert_locked(
    monad_runtime_t *runtime, const char *name, uint64_t hash,
    monad_runtime_binding_slot_kind_t kind, void *binding) {
    monad_runtime_binding_slot_t entry = {
        .name = name,
        .binding = binding,
        .hash = hash,
        .kind = kind,
    };
    runtime_binding_index_insert_into(runtime->binding_slots,
                                      runtime->binding_capacity, entry);
    runtime->binding_count++;
}

static void runtime_binding_index_remove_locked(
    monad_runtime_t *runtime, const char *name, uint64_t hash,
    monad_runtime_binding_slot_kind_t kind, const void *binding) {
    monad_runtime_binding_slot_t *slot =
        runtime_binding_index_find_hash_locked(runtime, name, hash);
    if (!slot || slot->kind != kind || slot->binding != binding) return;

    size_t mask = runtime->binding_capacity - 1;
    size_t hole = (size_t)(slot - runtime->binding_slots);
    runtime->binding_slots[hole] = (monad_runtime_binding_slot_t){0};
    runtime->binding_count--;

    size_t index = (hole + 1) & mask;
    while (runtime->binding_slots[index].kind != MONAD_RUNTIME_BINDING_EMPTY) {
        monad_runtime_binding_slot_t moved = runtime->binding_slots[index];
        runtime->binding_slots[index] = (monad_runtime_binding_slot_t){0};
        runtime->binding_count--;
        runtime_binding_index_insert_locked(runtime, moved.name, moved.hash,
                                            moved.kind, moved.binding);
        index = (index + 1) & mask;
    }
}

static void runtime_binding_index_reservation_discard(
    monad_runtime_t *runtime, runtime_binding_index_reservation_t *reservation) {
    if (!reservation) return;
    embed_runtime_deallocate(runtime, reservation->slots);
    reservation->slots = NULL;
    reservation->capacity = 0;
}

/* Prepare growth storage without invoking the host allocator under the
 * runtime mutex. Writers revalidate capacity at commit time and retry if a
 * concurrent writer grew the namespace between prepare and commit. */
static monad_status_t runtime_binding_index_prepare(
    monad_runtime_t *runtime, size_t additional,
    runtime_binding_index_reservation_t *reservation, monad_error_t *error) {
    reservation->slots = NULL;
    reservation->capacity = 0;

    pthread_mutex_lock(&runtime->lock);
    size_t count = runtime->binding_count;
    size_t capacity = runtime->binding_capacity;
    pthread_mutex_unlock(&runtime->lock);

    if (additional > SIZE_MAX - count)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "runtime binding index is too large");
    size_t target = count + additional;
    if (capacity && target <= capacity - capacity / 4) return MONAD_OK;

    size_t needed = runtime_binding_index_capacity_for(target);
    if (!needed || needed > SIZE_MAX / sizeof(*reservation->slots))
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "runtime binding index is too large");
    reservation->slots = runtime->allocator.allocate(
        runtime->allocator.context, needed * sizeof(*reservation->slots));
    if (!reservation->slots)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not grow runtime binding index");
    memset(reservation->slots, 0,
           needed * sizeof(*reservation->slots));
    reservation->capacity = needed;
    return MONAD_OK;
}

/* Called with runtime->lock held. On success, retired receives the old table
 * so it can be freed after releasing the mutex. Returning zero means the
 * caller's prepared capacity was overtaken by a concurrent writer. */
static int runtime_binding_index_install_locked(
    monad_runtime_t *runtime, size_t additional,
    runtime_binding_index_reservation_t *reservation,
    monad_runtime_binding_slot_t **retired) {
    *retired = NULL;
    if (additional > SIZE_MAX - runtime->binding_count) return 0;
    size_t target = runtime->binding_count + additional;
    if (runtime->binding_capacity &&
        target <= runtime->binding_capacity - runtime->binding_capacity / 4)
        return 1;

    size_t needed = runtime_binding_index_capacity_for(target);
    if (!needed || !reservation->slots || reservation->capacity < needed)
        return 0;

    for (size_t i = 0; i < runtime->binding_capacity; i++) {
        monad_runtime_binding_slot_t entry = runtime->binding_slots[i];
        if (entry.kind == MONAD_RUNTIME_BINDING_EMPTY) continue;
        runtime_binding_index_insert_into(reservation->slots,
                                          reservation->capacity, entry);
    }
    *retired = runtime->binding_slots;
    runtime->binding_slots = reservation->slots;
    runtime->binding_capacity = reservation->capacity;
    reservation->slots = NULL;
    reservation->capacity = 0;
    return 1;
}

uint32_t monad_embed_abi_version(void) { return MONAD_EMBED_ABI_VERSION; }
const char *monad_embed_version_string(void) { return MONAD_VERSION_STRING; }


static int abi_type_valid(monad_abi_type_t type, int result_position) {
    if (type == MONAD_ABI_VOID) return result_position;
    return type >= MONAD_ABI_I8 && type <= MONAD_ABI_F64;
}

static int abi_signature_valid(const monad_abi_signature_t *signature) {
    if (!signature || signature->struct_size < sizeof(*signature) ||
        signature->abi_version != MONAD_NATIVE_ABI_VERSION ||
        signature->calling_convention != MONAD_ABI_C ||
        !abi_type_valid(signature->result, 1) ||
        (signature->parameter_count && !signature->parameters))
        return 0;
    for (size_t i = 0; i < signature->parameter_count; i++)
        if (!abi_type_valid(signature->parameters[i], 0)) return 0;
    return 1;
}

int monad_abi_signature_equal(const monad_abi_signature_t *left,
                              const monad_abi_signature_t *right) {
    if (!abi_signature_valid(left) || !abi_signature_valid(right) ||
        left->abi_version != right->abi_version ||
        left->calling_convention != right->calling_convention ||
        left->result != right->result ||
        left->parameter_count != right->parameter_count)
        return 0;
    for (size_t i = 0; i < left->parameter_count; i++)
        if (left->parameters[i] != right->parameters[i]) return 0;
    return 1;
}

static int runtime_has_binding_locked(monad_runtime_t *runtime,
                                      const char *name) {
    return runtime_binding_index_find_locked(runtime, name) != NULL;
}

static monad_native_registration_t *allocate_native_registration(
    monad_runtime_t *runtime, const char *name, const char *source_name,
    const monad_abi_signature_t *signature, monad_native_address_t address,
    const char *docstring) {
    monad_native_registration_t *created = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*created));
    if (!created) return NULL;
    memset(created, 0, sizeof(*created));
    size_t name_size = strlen(name) + 1;
    created->name = runtime->allocator.allocate(
        runtime->allocator.context, name_size);
    if (!created->name) goto failed;
    memcpy(created->name, name, name_size);
    if (source_name) {
        size_t source_size = strlen(source_name) + 1;
        created->source_name = runtime->allocator.allocate(
            runtime->allocator.context, source_size);
        if (!created->source_name) goto failed;
        memcpy(created->source_name, source_name, source_size);
    }
    if (docstring) {
        size_t size = strlen(docstring) + 1;
        created->docstring = runtime->allocator.allocate(
            runtime->allocator.context, size);
        if (!created->docstring) goto failed;
        memcpy(created->docstring, docstring, size);
    }
    if (signature->parameter_count) {
        size_t bytes = signature->parameter_count * sizeof(*created->parameters);
        created->parameters = runtime->allocator.allocate(
            runtime->allocator.context, bytes);
        if (!created->parameters) goto failed;
        memcpy(created->parameters, signature->parameters, bytes);
    }
    created->runtime = runtime;
    created->name_hash = embed_hash_string(created->name);
    created->signature = *signature;
    created->signature.parameters = created->parameters;
    created->address = address;
    created->generation = 1;
    return created;
failed:
    embed_runtime_deallocate(runtime, created->parameters);
    embed_runtime_deallocate(runtime, created->name);
    embed_runtime_deallocate(runtime, created->source_name);
    embed_runtime_deallocate(runtime, created->docstring);
    embed_runtime_deallocate(runtime, created);
    return NULL;
}

static void free_native_registration(monad_native_registration_t *entry) {
    if (!entry) return;
    monad_runtime_t *runtime = entry->runtime;
    embed_runtime_deallocate(runtime, entry->parameters);
    embed_runtime_deallocate(runtime, entry->name);
    embed_runtime_deallocate(runtime, entry->source_name);
    embed_runtime_deallocate(runtime, entry->docstring);
    embed_runtime_deallocate(runtime, entry);
}

typedef struct monad_native_publication_stage {
    monad_native_registration_t *prepared;
    char *old_docstring;
    monad_native_owner_t *old_owner;
} monad_native_publication_stage_t;

static int native_publication_name_compare(const void *left, const void *right) {
    const char *const *a = left;
    const char *const *b = right;
    return strcmp(*a, *b);
}

static int native_publications_contain(
    const char *const *sorted_names, size_t count, const char *name) {
    if (!count) return 0;
    return bsearch(&name, sorted_names, count, sizeof(*sorted_names),
                   native_publication_name_compare) != NULL;
}

/* The caller holds runtime->lock. Removed registrations become invisible to
 * new lookups immediately, while their registration records stay on a
 * separate list until the source owner releases them. Each import and read
 * snapshot owns its own image reference, so the code image can retire as soon
 * as the registration's reference is dropped outside the lock. */
static size_t runtime_retire_source_native_locked(
    monad_runtime_t *runtime, const char *source_name,
    const char *const *published_names, size_t published_count,
    monad_native_registration_t **batch) {
    size_t retired = 0;
    monad_native_registration_t *entry = runtime->native_registrations;
    while (entry) {
        monad_native_registration_t *next = entry->next;
        if (entry->source_name &&
            strcmp(entry->source_name, source_name) == 0 &&
            !native_publications_contain(
                published_names, published_count, entry->name)) {
            runtime_binding_index_remove_locked(
                runtime, entry->name, entry->name_hash,
                MONAD_RUNTIME_BINDING_NATIVE, entry);
            if (entry->previous) entry->previous->next = entry->next;
            else runtime->native_registrations = entry->next;
            if (entry->next) entry->next->previous = entry->previous;

            entry->retired = 1;
            entry->retirement_owner = entry->owner;
            entry->owner = NULL;
            entry->previous = NULL;
            entry->next = runtime->retired_native_registrations;
            if (entry->next) entry->next->previous = entry;
            runtime->retired_native_registrations = entry;
            entry->retirement_next = *batch;
            *batch = entry;
            retired++;
        }
        entry = next;
    }
    return retired;
}

static void runtime_release_retired_native_owners(
    monad_runtime_t *runtime, monad_native_registration_t *batch) {
    while (batch) {
        monad_native_registration_t *next = batch->retirement_next;
        monad_native_owner_t *owner = batch->retirement_owner;
        batch->retirement_next = NULL;
        monad_native_owner_release(owner);
        pthread_mutex_lock(&runtime->lock);
        batch->retirement_owner = NULL;
        pthread_mutex_unlock(&runtime->lock);
        batch = next;
    }
}

/* Internal all-or-nothing publisher. Every allocation precedes the single
 * mutex-protected validation/commit, following the prepare/commit structure
 * of transactional live programming systems:
 * https://www.kernel.org/doc/html/latest/RCU/Design/Requirements/Requirements.html#publish-subscribe-guarantee
 */
monad_status_t monad_runtime_publish_native_batch(
    monad_thread_t *thread, const char *source_name,
    const monad_native_publication_t *publications, size_t count,
    monad_native_owner_t *owner,
    monad_native_registration_t **registrations, unsigned char *created_flags,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !source_name || !source_name[0] ||
        (count && (!publications || !registrations || !created_flags || !owner)))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "initialized native publication batch is required");
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "native publication requires the owning attached thread");

    for (size_t i = 0; i < count; i++) {
        const monad_native_publication_t *publication = &publications[i];
        if (!publication->name || !publication->name[0] ||
            !publication->address || !publication->signature ||
            !abi_signature_valid(publication->signature))
            return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                        "every native export needs a valid name, ABI, and address");
        if (!publication->qtt_fingerprint)
            return embed_fail(error, MONAD_ERROR_CERTIFICATE_MISMATCH,
                        "native publication requires verified QTT authority");
    }

    monad_runtime_t *runtime = thread->runtime;
    if (!count) {
        monad_native_registration_t *retired = NULL;
        pthread_mutex_lock(&runtime->lock);
        pthread_rwlock_wrlock(&runtime->binding_lock);
        size_t retired_count = runtime_retire_source_native_locked(
            runtime, source_name, NULL, 0, &retired);
        if (retired_count) runtime->binding_epoch++;
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        runtime_release_retired_native_owners(runtime, retired);
        return MONAD_OK;
    }
    if (count > SIZE_MAX / sizeof(monad_native_publication_stage_t) ||
        count > SIZE_MAX / sizeof(const char *) ||
        count > SIZE_MAX / sizeof(*registrations))
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "native publication transaction is too large");
    size_t stage_bytes = count * sizeof(monad_native_publication_stage_t);
    size_t names_bytes = count * sizeof(const char *);
    if (stage_bytes > SIZE_MAX - names_bytes)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "native publication transaction is too large");

    void *transaction = runtime->allocator.allocate(
        runtime->allocator.context, stage_bytes + names_bytes);
    if (!transaction)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate native publication transaction");
    monad_native_publication_stage_t *stages = transaction;
    const char **sorted_names = (const char **)((char *)transaction + stage_bytes);
    memset(stages, 0, stage_bytes);
    memset(registrations, 0, count * sizeof(*registrations));
    memset(created_flags, 0, count * sizeof(*created_flags));
    for (size_t i = 0; i < count; i++) sorted_names[i] = publications[i].name;
    qsort(sorted_names, count, sizeof(*sorted_names),
          native_publication_name_compare);
    for (size_t i = 1; i < count; i++) {
        if (strcmp(sorted_names[i - 1], sorted_names[i]) != 0) continue;
        embed_runtime_deallocate(runtime, transaction);
        return embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                    "native publication contains a duplicate name");
    }

    for (size_t i = 0; i < count; i++) {
        stages[i].prepared = allocate_native_registration(
            runtime, publications[i].name, source_name,
            publications[i].signature, publications[i].address,
            publications[i].docstring);
        if (!stages[i].prepared) {
            for (size_t j = 0; j < i; j++)
                free_native_registration(stages[j].prepared);
            embed_runtime_deallocate(runtime, transaction);
            return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                        "could not stage native publication metadata");
        }
        stages[i].prepared->qtt_fingerprint = publications[i].qtt_fingerprint;
    }

    monad_status_t status = MONAD_OK;
    monad_native_registration_t *retired_batch = NULL;
    for (;;) {
        runtime_binding_index_reservation_t reservation = {0};
        status = runtime_binding_index_prepare(runtime, count, &reservation, error);
        if (status != MONAD_OK) break;

        monad_runtime_binding_slot_t *retired = NULL;
        size_t new_count = 0;
        memset(registrations, 0, count * sizeof(*registrations));
        pthread_mutex_lock(&runtime->lock);
        pthread_rwlock_wrlock(&runtime->binding_lock);
        for (size_t i = 0; i < count && status == MONAD_OK; i++) {
            monad_native_registration_t *prepared = stages[i].prepared;
            monad_runtime_binding_slot_t *slot =
                runtime_binding_index_find_hash_locked(
                    runtime, prepared->name, prepared->name_hash);
            monad_native_registration_t *found = NULL;
            if (slot) {
                if (slot->kind != MONAD_RUNTIME_BINDING_NATIVE) {
                    status = MONAD_ERROR_ALREADY_EXISTS;
                    break;
                }
                found = slot->binding;
                if (!found->source_name ||
                    strcmp(found->source_name, source_name) != 0) {
                    status = MONAD_ERROR_OWNERSHIP_VIOLATION;
                    break;
                }
                if (!monad_abi_signature_equal(&found->signature,
                                               publications[i].signature)) {
                    status = MONAD_ERROR_SIGNATURE_MISMATCH;
                    break;
                }
            } else {
                new_count++;
            }
            registrations[i] = found;
        }

        if (status == MONAD_OK &&
            !runtime_binding_index_install_locked(
                runtime, new_count, &reservation, &retired)) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            embed_runtime_deallocate(runtime, retired);
            runtime_binding_index_reservation_discard(runtime, &reservation);
            continue;
        }

        if (status == MONAD_OK) {
            for (size_t i = 0; i < count; i++) {
                monad_native_registration_t *entry = registrations[i];
                if (entry) {
                    stages[i].old_docstring = entry->docstring;
                    stages[i].old_owner = entry->owner;
                    entry->docstring = stages[i].prepared->docstring;
                    stages[i].prepared->docstring = NULL;
                    entry->qtt_fingerprint = publications[i].qtt_fingerprint;
                    entry->owner = owner;
                    monad_native_owner_retain(owner);
                    entry->generation++;
                    __atomic_store_n(&entry->address, publications[i].address,
                                     __ATOMIC_RELEASE);
                    created_flags[i] = 0;
                } else {
                    entry = stages[i].prepared;
                    entry->owner = owner;
                    monad_native_owner_retain(owner);
                    entry->previous = NULL;
                    entry->next = runtime->native_registrations;
                    if (entry->next) entry->next->previous = entry;
                    runtime->native_registrations = entry;
                    runtime_binding_index_insert_locked(
                        runtime, entry->name, entry->name_hash,
                        MONAD_RUNTIME_BINDING_NATIVE, entry);
                    registrations[i] = entry;
                    stages[i].prepared = NULL;
                    created_flags[i] = 1;
                }
            }
            (void)runtime_retire_source_native_locked(
                runtime, source_name, sorted_names, count, &retired_batch);
            runtime->binding_epoch++;
        }
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        embed_runtime_deallocate(runtime, retired);
        runtime_binding_index_reservation_discard(runtime, &reservation);
        runtime_release_retired_native_owners(runtime, retired_batch);
        break;
    }

    for (size_t i = 0; i < count; i++) {
        free_native_registration(stages[i].prepared);
        embed_runtime_deallocate(runtime, stages[i].old_docstring);
        monad_native_owner_release(stages[i].old_owner);
    }
    embed_runtime_deallocate(runtime, transaction);

    if (status != MONAD_OK) {
        memset(registrations, 0, count * sizeof(*registrations));
        memset(created_flags, 0, count * sizeof(*created_flags));
        if (status == MONAD_ERROR_SIGNATURE_MISMATCH)
            return embed_fail(error, status,
                        "native generation cannot change an existing signature");
        if (status == MONAD_ERROR_OWNERSHIP_VIOLATION)
            return embed_fail(error, status,
                        "native generation cannot replace a symbol owned by another source");
        if (status == MONAD_ERROR_OUT_OF_MEMORY) return status;
        return embed_fail(error, status,
                    "native generation conflicts with an existing binding");
    }
    return MONAD_OK;
}

monad_status_t monad_runtime_register_native(
    monad_thread_t *thread, const char *name,
    const monad_abi_signature_t *signature, monad_native_address_t address,
    const char *docstring,
    monad_native_registration_t **registration, monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !name || !name[0] || !signature || !address || !registration)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, name, signature, address, and output are required");
    *registration = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "native registration requires the owning attached thread");
    if (!abi_signature_valid(signature))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "native registration signature is malformed");

    monad_runtime_t *runtime = thread->runtime;
    pthread_mutex_lock(&runtime->lock);
    if (runtime_has_binding_locked(runtime, name)) {
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                    "binding name is already defined");
    }
    pthread_mutex_unlock(&runtime->lock);

    monad_native_registration_t *created = allocate_native_registration(
        runtime, name, NULL, signature, address, docstring);
    if (!created)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not copy native registration metadata");

    for (;;) {
        runtime_binding_index_reservation_t reservation = {0};
        monad_status_t status = runtime_binding_index_prepare(
            runtime, 1, &reservation, error);
        if (status != MONAD_OK) {
            free_native_registration(created);
            return status;
        }

        monad_runtime_binding_slot_t *retired = NULL;
        pthread_mutex_lock(&runtime->lock);
        pthread_rwlock_wrlock(&runtime->binding_lock);
        if (runtime_has_binding_locked(runtime, name)) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            runtime_binding_index_reservation_discard(runtime, &reservation);
            free_native_registration(created);
            return embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                        "binding name is already defined");
        }
        if (!runtime_binding_index_install_locked(
                runtime, 1, &reservation, &retired)) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            embed_runtime_deallocate(runtime, retired);
            runtime_binding_index_reservation_discard(runtime, &reservation);
            continue;
        }

        created->previous = NULL;
        created->next = runtime->native_registrations;
        if (created->next) created->next->previous = created;
        runtime->native_registrations = created;
        runtime_binding_index_insert_locked(
            runtime, created->name, created->name_hash,
            MONAD_RUNTIME_BINDING_NATIVE, created);
        runtime->binding_epoch++;
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);

        embed_runtime_deallocate(runtime, retired);
        runtime_binding_index_reservation_discard(runtime, &reservation);
        *registration = created;
        return MONAD_OK;
    }
}

monad_status_t monad_runtime_resolve_native(
    monad_thread_t *thread, const char *name,
    const monad_abi_signature_t *expected_signature,
    monad_native_import_t **native_import,
    monad_native_address_t *address, monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !name || !expected_signature || !native_import || !address)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, name, signature, and address output are required");
    *native_import = NULL;
    *address = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "native resolution requires the owning attached thread");

    monad_runtime_t *runtime = thread->runtime;
    monad_native_import_t *retained = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*retained));
    if (!retained)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not retain the native import");

    uint64_t hash = embed_hash_string(name);
    /* The shared index lock protects table replacement and registration
     * reclamation. The runtime mutex is deliberately absent from this hot
     * lookup; readers pin both the registration and its code owner before
     * dropping the read side. */
#if defined(MONAD_REGISTRY_MUTEX_READ)
    pthread_mutex_lock(&runtime->lock);
#else
    pthread_rwlock_rdlock(&runtime->binding_lock);
#endif
    monad_runtime_binding_slot_t *slot =
        runtime_binding_index_find_hash_locked(runtime, name, hash);
    if (!slot || slot->kind != MONAD_RUNTIME_BINDING_NATIVE) {
#if defined(MONAD_REGISTRY_MUTEX_READ)
        pthread_mutex_unlock(&runtime->lock);
#else
        pthread_rwlock_unlock(&runtime->binding_lock);
#endif
        embed_runtime_deallocate(runtime, retained);
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "native symbol was not found");
    }

    monad_native_registration_t *entry = slot->binding;
    if (!monad_abi_signature_equal(&entry->signature, expected_signature)) {
#if defined(MONAD_REGISTRY_MUTEX_READ)
        pthread_mutex_unlock(&runtime->lock);
#else
        pthread_rwlock_unlock(&runtime->binding_lock);
#endif
        embed_runtime_deallocate(runtime, retained);
        return embed_fail(error, MONAD_ERROR_SIGNATURE_MISMATCH,
                    "registered native signature does not match");
    }

    __atomic_add_fetch(&entry->consumers, 1, __ATOMIC_RELAXED);
    monad_native_owner_t *owner = entry->owner;
    monad_native_owner_retain(owner);
    monad_native_address_t resolved =
        __atomic_load_n(&entry->address, __ATOMIC_ACQUIRE);
    retained->registration = entry;
    retained->owner = owner;
    retained->address = resolved;
#if defined(MONAD_REGISTRY_MUTEX_READ)
    pthread_mutex_unlock(&runtime->lock);
#else
    pthread_rwlock_unlock(&runtime->binding_lock);
#endif

    *address = resolved;
    *native_import = retained;
    return MONAD_OK;
}

void monad_native_import_release(monad_native_import_t *native_import) {
    if (!native_import) return;
    monad_native_registration_t *registration = native_import->registration;
    monad_runtime_t *runtime = registration->runtime;
#if defined(MONAD_REGISTRY_MUTEX_READ)
    pthread_mutex_lock(&runtime->lock);
    __atomic_sub_fetch(&registration->consumers, 1, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&runtime->lock);
#else
    __atomic_sub_fetch(&registration->consumers, 1, __ATOMIC_RELAXED);
#endif
    monad_native_owner_release(native_import->owner);
    embed_runtime_deallocate(runtime, native_import);
}

/* A generation token separates publication from reclamation: it copies one
 * epoch's addresses and retains their cells before releasing the registry
 * lock. This follows the old/new-version lifetime discipline of RCU:
 * https://www.kernel.org/doc/html/latest/RCU/whatisRCU.html
 */
monad_status_t monad_runtime_capture_native_generation(
    monad_thread_t *thread, const monad_abi_signature_t *signature,
    monad_native_read_snapshot_t **output, monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !signature || !output || !abi_signature_valid(signature))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, native signature, and read output are required");
    *output = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "native generation capture requires the owning thread");
    monad_runtime_t *runtime = thread->runtime;
    for (unsigned attempt = 0; attempt < 8; attempt++) {
        size_t count = 0, name_bytes = 0;
        pthread_mutex_lock(&runtime->lock);
        uint64_t epoch = runtime->binding_epoch;
        for (monad_native_registration_t *entry = runtime->native_registrations;
             entry; entry = entry->next)
            if (monad_abi_signature_equal(&entry->signature, signature)) {
                size_t size = strlen(entry->name) + 1;
                if (size > SIZE_MAX - name_bytes) {
                    pthread_mutex_unlock(&runtime->lock);
                    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                                "native generation names are too large");
                }
                count++;
                name_bytes += size;
            }
        pthread_mutex_unlock(&runtime->lock);
        if (count > (SIZE_MAX - sizeof(monad_native_read_snapshot_t)) /
                    sizeof(monad_native_read_entry_t))
            return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                        "native generation is too large");
        size_t bytes = sizeof(monad_native_read_snapshot_t) +
            count * sizeof(monad_native_read_entry_t);
        if (name_bytes > SIZE_MAX - bytes)
            return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                        "native generation names are too large");
        bytes += name_bytes;
        monad_native_read_snapshot_t *snapshot = runtime->allocator.allocate(
            runtime->allocator.context, bytes);
        if (!snapshot)
            return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                        "could not allocate native read generation");
        memset(snapshot, 0, bytes);
        snapshot->allocator = runtime->allocator;
        snapshot->runtime = runtime;
        snapshot->generation = epoch;
        char *names = (char *)(snapshot->entries + count);
        pthread_mutex_lock(&runtime->lock);
        if (runtime->binding_epoch != epoch) {
            pthread_mutex_unlock(&runtime->lock);
            embed_runtime_deallocate(runtime, snapshot);
            continue;
        }
        size_t index = 0;
        for (monad_native_registration_t *entry = runtime->native_registrations;
             entry; entry = entry->next) {
            if (!monad_abi_signature_equal(&entry->signature, signature))
                continue;
            size_t size = strlen(entry->name) + 1;
            memcpy(names, entry->name, size);
            snapshot->entries[index] = (monad_native_read_entry_t){
                names,
                __atomic_load_n(&entry->address, __ATOMIC_ACQUIRE), entry,
                entry->owner};
            monad_native_owner_retain(entry->owner);
            __atomic_add_fetch(&entry->consumers, 1, __ATOMIC_RELAXED);
            names += size;
            index++;
        }
        snapshot->count = index;
        pthread_mutex_unlock(&runtime->lock);
        qsort(snapshot->entries, snapshot->count,
              sizeof(*snapshot->entries), native_read_entry_compare);
        *output = snapshot;
        return MONAD_OK;
    }
    return embed_fail(error, MONAD_ERROR_BUSY,
                "native generation changed repeatedly during capture");
}

uint64_t monad_native_read_snapshot_generation(
    const monad_native_read_snapshot_t *snapshot) {
    return snapshot ? snapshot->generation : 0;
}

monad_native_address_t monad_native_read_snapshot_find(
    const monad_native_read_snapshot_t *snapshot, const char *name) {
    if (!snapshot || !name) return NULL;
    monad_native_read_entry_t key = {.name = name};
    const monad_native_read_entry_t *found = bsearch(
        &key, snapshot->entries, snapshot->count,
        sizeof(*snapshot->entries), native_read_entry_compare);
    return found ? found->address : NULL;
}

void monad_native_read_snapshot_release(monad_native_read_snapshot_t *snapshot) {
    if (!snapshot) return;
    monad_runtime_t *runtime = snapshot->runtime;
    pthread_mutex_lock(&runtime->lock);
    for (size_t i = 0; i < snapshot->count; i++)
        __atomic_sub_fetch(&snapshot->entries[i].registration->consumers, 1,
                           __ATOMIC_RELAXED);
    pthread_mutex_unlock(&runtime->lock);
    for (size_t i = 0; i < snapshot->count; i++)
        monad_native_owner_release(snapshot->entries[i].owner);
    snapshot->allocator.deallocate(snapshot->allocator.context, snapshot);
}

monad_native_address_t monad_native_import_address(
    const monad_native_import_t *native_import) {
    if (!native_import) return NULL;
    return native_import->address;
}

monad_status_t monad_native_registration_redefine(
    monad_native_registration_t *registration,
    const monad_abi_signature_t *signature, monad_native_address_t address,
    const char *docstring, monad_error_t *error) {
    embed_clear_error(error);
    if (!registration || !signature || !address)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "registration, signature, and address are required");
    if (!monad_abi_signature_equal(&registration->signature, signature))
        return embed_fail(error, MONAD_ERROR_SIGNATURE_MISMATCH,
                    "live redefinition cannot change the native signature");
    monad_runtime_t *runtime = registration->runtime;
    char *replacement_docstring = NULL;
    if (docstring) {
        size_t size = strlen(docstring) + 1;
        replacement_docstring = runtime->allocator.allocate(
            runtime->allocator.context, size);
        if (!replacement_docstring)
            return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                        "could not copy the updated docstring");
        memcpy(replacement_docstring, docstring, size);
    }
    pthread_mutex_lock(&runtime->lock);
    pthread_rwlock_wrlock(&runtime->binding_lock);
    if (registration->retired) {
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        embed_runtime_deallocate(runtime, replacement_docstring);
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "native registration was retired by source reload");
    }
    char *old_docstring = registration->docstring;
    monad_native_owner_t *old_owner = registration->owner;
    registration->docstring = replacement_docstring;
    registration->owner = NULL;
    registration->generation++;
    runtime->binding_epoch++;
    __atomic_store_n(&registration->address, address, __ATOMIC_RELEASE);
    pthread_rwlock_unlock(&runtime->binding_lock);
    pthread_mutex_unlock(&runtime->lock);
    embed_runtime_deallocate(runtime, old_docstring);
    monad_native_owner_release(old_owner);
    return MONAD_OK;
}

monad_status_t monad_native_registration_info(
    const monad_native_registration_t *registration,
    monad_binding_info_t *info, monad_error_t *error) {
    embed_clear_error(error);
    if (!registration || !info)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "registration and binding info output are required");
    monad_runtime_t *runtime = registration->runtime;
    pthread_mutex_lock(&runtime->lock);
    if (registration->retired) {
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "native registration was retired by source reload");
    }
    memset(info, 0, sizeof(*info));
    info->struct_size = (uint32_t)sizeof(*info);
    info->kind = MONAD_BINDING_FUNCTION;
    info->name = registration->name;
    info->docstring = registration->docstring;
    info->signature = &registration->signature;
    info->value_type = MONAD_ABI_VOID;
    info->i64_value = 0;
    info->generation = registration->generation;
    pthread_mutex_unlock(&runtime->lock);
    return MONAD_OK;
}

monad_status_t monad_native_registration_release(
    monad_native_registration_t *registration, monad_error_t *error) {
    embed_clear_error(error);
    if (!registration)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "native registration is required");
    monad_runtime_t *runtime = registration->runtime;
    pthread_mutex_lock(&runtime->lock);
    pthread_rwlock_wrlock(&runtime->binding_lock);
    if (__atomic_load_n(&registration->consumers, __ATOMIC_RELAXED) != 0) {
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_BUSY,
                    "release native imports before unregistering the symbol");
    }
    if (registration->retired) {
        if (registration->retirement_owner != NULL) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            return embed_fail(error, MONAD_ERROR_BUSY,
                        "source retirement is still releasing its native image");
        }
        monad_native_registration_t **link =
            &runtime->retired_native_registrations;
        while (*link && *link != registration) link = &(*link)->next;
        if (*link != registration) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                        "retired registration does not belong to its runtime");
        }
        *link = registration->next;
        if (registration->next)
            registration->next->previous = registration->previous;
        if (registration->previous)
            registration->previous->next = registration->next;
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        free_native_registration(registration);
        return MONAD_OK;
    }
    monad_runtime_binding_slot_t *slot =
        runtime_binding_index_find_hash_locked(
            runtime, registration->name, registration->name_hash);
    if (!slot || slot->kind != MONAD_RUNTIME_BINDING_NATIVE ||
        slot->binding != registration) {
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "native registration does not belong to its runtime");
    }

    runtime_binding_index_remove_locked(
        runtime, registration->name, registration->name_hash,
        MONAD_RUNTIME_BINDING_NATIVE, registration);
    if (registration->previous)
        registration->previous->next = registration->next;
    else
        runtime->native_registrations = registration->next;
    if (registration->next)
        registration->next->previous = registration->previous;
    monad_native_owner_t *owner = registration->owner;
    runtime->binding_epoch++;
    pthread_rwlock_unlock(&runtime->binding_lock);
    pthread_mutex_unlock(&runtime->lock);

    free_native_registration(registration);
    monad_native_owner_release(owner);
    return MONAD_OK;
}

monad_status_t monad_runtime_define_i64(
    monad_thread_t *thread, const char *name, int64_t initial_value,
    const char *docstring, monad_variable_t **variable, monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !name || !name[0] || !variable)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, variable name, and output are required");
    *variable = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "variable definition requires the owning attached thread");
    monad_runtime_t *runtime = thread->runtime;
    monad_variable_t *created = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*created));
    if (!created)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate variable cell");
    memset(created, 0, sizeof(*created));
    created->name = embed_allocator_copy_string(runtime, name);
    created->docstring = embed_allocator_copy_string(runtime, docstring);
    if (!created->name || (docstring && !created->docstring)) {
        embed_runtime_deallocate(runtime, created->docstring);
        embed_runtime_deallocate(runtime, created->name);
        embed_runtime_deallocate(runtime, created);
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not copy variable metadata");
    }
    created->runtime = runtime;
    created->value = initial_value;
    created->generation = 1;
    created->name_hash = embed_hash_string(created->name);

    for (;;) {
        runtime_binding_index_reservation_t reservation = {0};
        monad_status_t status = runtime_binding_index_prepare(
            runtime, 1, &reservation, error);
        if (status != MONAD_OK) {
            embed_runtime_deallocate(runtime, created->docstring);
            embed_runtime_deallocate(runtime, created->name);
            embed_runtime_deallocate(runtime, created);
            return status;
        }

        monad_runtime_binding_slot_t *retired = NULL;
        pthread_mutex_lock(&runtime->lock);
        pthread_rwlock_wrlock(&runtime->binding_lock);
        if (runtime_binding_index_find_hash_locked(
                runtime, created->name, created->name_hash)) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            runtime_binding_index_reservation_discard(runtime, &reservation);
            embed_runtime_deallocate(runtime, created->docstring);
            embed_runtime_deallocate(runtime, created->name);
            embed_runtime_deallocate(runtime, created);
            return embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                        "binding name is already defined");
        }
        if (!runtime_binding_index_install_locked(
                runtime, 1, &reservation, &retired)) {
            pthread_rwlock_unlock(&runtime->binding_lock);
            pthread_mutex_unlock(&runtime->lock);
            embed_runtime_deallocate(runtime, retired);
            runtime_binding_index_reservation_discard(runtime, &reservation);
            continue;
        }

        created->previous = NULL;
        created->next = runtime->variables;
        if (created->next) created->next->previous = created;
        runtime->variables = created;
        runtime_binding_index_insert_locked(
            runtime, created->name, created->name_hash,
            MONAD_RUNTIME_BINDING_VARIABLE, created);
        runtime->binding_epoch++;
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);

        embed_runtime_deallocate(runtime, retired);
        runtime_binding_index_reservation_discard(runtime, &reservation);
        *variable = created;
        return MONAD_OK;
    }
}

monad_status_t monad_variable_get_i64(const monad_variable_t *variable,
                                      int64_t *value, monad_error_t *error) {
    embed_clear_error(error);
    if (!variable || !value)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "variable and value output are required");
    *value = __atomic_load_n(&variable->value, __ATOMIC_ACQUIRE);
    return MONAD_OK;
}

monad_status_t monad_variable_set_i64(monad_variable_t *variable,
                                      int64_t value, monad_error_t *error) {
    embed_clear_error(error);
    if (!variable)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "variable is required");
    monad_runtime_t *runtime = variable->runtime;
    pthread_mutex_lock(&runtime->lock);
    __atomic_store_n(&variable->value, value, __ATOMIC_RELEASE);
    variable->generation++;
    runtime->binding_epoch++;
    pthread_mutex_unlock(&runtime->lock);
    return MONAD_OK;
}

monad_status_t monad_variable_compare_exchange_i64(
    monad_variable_t *variable, int64_t *expected, int64_t replacement,
    int *changed, monad_error_t *error) {
    embed_clear_error(error);
    if (!variable || !expected || !changed)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "variable, expected value, and result are required");
    monad_runtime_t *runtime = variable->runtime;
    pthread_mutex_lock(&runtime->lock);
    int64_t current = __atomic_load_n(&variable->value, __ATOMIC_RELAXED);
    if (current == *expected) {
        __atomic_store_n(&variable->value, replacement, __ATOMIC_RELEASE);
        variable->generation++;
        runtime->binding_epoch++;
        *changed = 1;
    } else {
        *expected = current;
        *changed = 0;
    }
    pthread_mutex_unlock(&runtime->lock);
    return MONAD_OK;
}

monad_status_t monad_variable_release(monad_variable_t *variable,
                                      monad_error_t *error) {
    embed_clear_error(error);
    if (!variable)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "variable is required");
    monad_runtime_t *runtime = variable->runtime;
    pthread_mutex_lock(&runtime->lock);
    pthread_rwlock_wrlock(&runtime->binding_lock);
    monad_runtime_binding_slot_t *slot =
        runtime_binding_index_find_hash_locked(
            runtime, variable->name, variable->name_hash);
    if (!slot || slot->kind != MONAD_RUNTIME_BINDING_VARIABLE ||
        slot->binding != variable) {
        pthread_rwlock_unlock(&runtime->binding_lock);
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "variable does not belong to its runtime");
    }

    runtime_binding_index_remove_locked(
        runtime, variable->name, variable->name_hash,
        MONAD_RUNTIME_BINDING_VARIABLE, variable);
    if (variable->previous)
        variable->previous->next = variable->next;
    else
        runtime->variables = variable->next;
    if (variable->next)
        variable->next->previous = variable->previous;
    runtime->binding_epoch++;
    pthread_rwlock_unlock(&runtime->binding_lock);
    pthread_mutex_unlock(&runtime->lock);

    embed_runtime_deallocate(runtime, variable->docstring);
    embed_runtime_deallocate(runtime, variable->name);
    embed_runtime_deallocate(runtime, variable);
    return MONAD_OK;
}

void monad_binding_filter_init(monad_binding_filter_t *filter) {
    if (!filter) return;
    filter->struct_size = (uint32_t)sizeof(*filter);
    filter->kind_mask = MONAD_BINDING_MASK_ALL;
    filter->exact_type = MONAD_ABI_VOID;
    filter->name_prefix = NULL;
}

static int snapshot_name_matches(const char *name, const char *prefix) {
    if (!prefix || !prefix[0]) return 1;
    return strncmp(name, prefix, strlen(prefix)) == 0;
}

static int snapshot_function_matches(const monad_binding_filter_t *filter,
                                     const monad_native_registration_t *entry) {
    (void)entry;
    return (filter->kind_mask & MONAD_BINDING_MASK_FUNCTION) &&
           filter->exact_type == MONAD_ABI_VOID &&
           snapshot_name_matches(entry->name, filter->name_prefix);
}

static int snapshot_variable_matches(const monad_binding_filter_t *filter,
                                     const monad_variable_t *entry) {
    return (filter->kind_mask & MONAD_BINDING_MASK_VARIABLE) &&
           (filter->exact_type == MONAD_ABI_VOID ||
            filter->exact_type == MONAD_ABI_I64) &&
           snapshot_name_matches(entry->name, filter->name_prefix);
}

static int snapshot_foreign_type_matches(
    const monad_binding_filter_t *filter,
    const monad_foreign_type_t *entry) {
    return (filter->kind_mask & MONAD_BINDING_MASK_FOREIGN_TYPE) &&
           filter->exact_type == MONAD_ABI_VOID &&
           snapshot_name_matches(entry->name, filter->name_prefix);
}

static size_t align_size(size_t value, size_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

static size_t snapshot_measure_locked(monad_runtime_t *runtime,
                                      const monad_binding_filter_t *filter,
                                      size_t *count, bool host_only) {
    size_t bytes = align_size(sizeof(monad_binding_snapshot_t),
                              sizeof(void *));
    *count = 0;
    for (monad_native_registration_t *entry = runtime->native_registrations;
         entry; entry = entry->next) {
        if (!snapshot_function_matches(filter, entry) ||
            (host_only && entry->owner)) continue;
        (*count)++;
        bytes += strlen(entry->name) + 1;
        if (entry->docstring) bytes += strlen(entry->docstring) + 1;
        bytes = align_size(bytes, sizeof(void *));
        bytes += sizeof(monad_abi_signature_t) +
                 entry->signature.parameter_count * sizeof(monad_abi_type_t);
    }
    for (monad_variable_t *entry = runtime->variables;
         entry; entry = entry->next) {
        if (!snapshot_variable_matches(filter, entry)) continue;
        (*count)++;
        bytes += strlen(entry->name) + 1;
        if (entry->docstring) bytes += strlen(entry->docstring) + 1;
    }
    for (monad_foreign_type_t *entry = runtime->foreign_types;
         entry; entry = entry->next) {
        if (!snapshot_foreign_type_matches(filter, entry)) continue;
        (*count)++;
        bytes += strlen(entry->name) + 1;
        if (entry->docstring) bytes += strlen(entry->docstring) + 1;
    }
    bytes = align_size(bytes, sizeof(void *));
    bytes += *count * sizeof(monad_binding_info_t);
    return bytes;
}

static char *snapshot_copy_string(char **cursor, const char *source) {
    if (!source) return NULL;
    size_t size = strlen(source) + 1;
    char *result = *cursor;
    memcpy(result, source, size);
    *cursor += size;
    return result;
}

static int compare_binding_info(const void *left, const void *right) {
    const monad_binding_info_t *a = left;
    const monad_binding_info_t *b = right;
    return strcmp(a->name, b->name);
}

static monad_status_t runtime_snapshot_bindings(
    monad_thread_t *thread, const monad_binding_filter_t *filter,
    monad_binding_snapshot_t **snapshot, monad_error_t *error,
    bool host_only) {
    embed_clear_error(error);
    if (!thread || !filter || !snapshot ||
        filter->struct_size < sizeof(*filter))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, initialized filter, and snapshot output are required");
    *snapshot = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "snapshot requires the owning attached thread");
    monad_runtime_t *runtime = thread->runtime;
    for (int attempt = 0; attempt < 8; attempt++) {
        pthread_mutex_lock(&runtime->lock);
        uint64_t epoch = runtime->binding_epoch;
        size_t count = 0;
        size_t bytes = snapshot_measure_locked(
            runtime, filter, &count, host_only);
        pthread_mutex_unlock(&runtime->lock);
        monad_binding_snapshot_t *created = runtime->allocator.allocate(
            runtime->allocator.context, bytes);
        if (!created)
            return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                        "could not allocate binding snapshot");
        memset(created, 0, bytes);
        pthread_mutex_lock(&runtime->lock);
        if (epoch != runtime->binding_epoch) {
            pthread_mutex_unlock(&runtime->lock);
            embed_runtime_deallocate(runtime, created);
            continue;
        }
        created->allocator = runtime->allocator;
        created->count = count;
        created->items = (monad_binding_info_t *)((char *)created + bytes -
                         count * sizeof(monad_binding_info_t));
        char *cursor = (char *)created +
                       align_size(sizeof(*created), sizeof(void *));
        size_t index = 0;
        for (monad_native_registration_t *entry = runtime->native_registrations;
             entry; entry = entry->next) {
            if (!snapshot_function_matches(filter, entry) ||
                (host_only && entry->owner)) continue;
            monad_binding_info_t *info = &created->items[index++];
            info->struct_size = (uint32_t)sizeof(*info);
            info->kind = MONAD_BINDING_FUNCTION;
            info->name = snapshot_copy_string(&cursor, entry->name);
            info->docstring = snapshot_copy_string(&cursor, entry->docstring);
            cursor = (char *)align_size((size_t)cursor, sizeof(void *));
            monad_abi_signature_t *signature = (monad_abi_signature_t *)cursor;
            cursor += sizeof(*signature);
            *signature = entry->signature;
            monad_abi_type_t *parameters = (monad_abi_type_t *)cursor;
            size_t parameter_bytes = signature->parameter_count *
                                     sizeof(*parameters);
            if (parameter_bytes)
                memcpy(parameters, entry->parameters, parameter_bytes);
            cursor += parameter_bytes;
            signature->parameters = parameters;
            info->signature = signature;
            info->value_type = MONAD_ABI_VOID;
            info->generation = entry->generation;
        }
        for (monad_variable_t *entry = runtime->variables;
             entry; entry = entry->next) {
            if (!snapshot_variable_matches(filter, entry)) continue;
            monad_binding_info_t *info = &created->items[index++];
            info->struct_size = (uint32_t)sizeof(*info);
            info->kind = MONAD_BINDING_VARIABLE;
            info->name = snapshot_copy_string(&cursor, entry->name);
            info->docstring = snapshot_copy_string(&cursor, entry->docstring);
            info->value_type = MONAD_ABI_I64;
            info->i64_value = __atomic_load_n(&entry->value, __ATOMIC_RELAXED);
            info->generation = entry->generation;
        }
        for (monad_foreign_type_t *entry = runtime->foreign_types;
             entry; entry = entry->next) {
            if (!snapshot_foreign_type_matches(filter, entry)) continue;
            monad_binding_info_t *info = &created->items[index++];
            info->struct_size = (uint32_t)sizeof(*info);
            info->kind = MONAD_BINDING_FOREIGN_TYPE;
            info->name = snapshot_copy_string(&cursor, entry->name);
            info->docstring = snapshot_copy_string(&cursor, entry->docstring);
            info->value_type = MONAD_ABI_VOID;
            info->generation = 1;
            info->foreign_type_identity = entry->identity;
            info->foreign_ownership = entry->ownership;
            info->foreign_has_executor = entry->executor.schedule != NULL;
        }
        pthread_mutex_unlock(&runtime->lock);
        qsort(created->items, created->count, sizeof(*created->items),
              compare_binding_info);
        *snapshot = created;
        return MONAD_OK;
    }
    return embed_fail(error, MONAD_ERROR_BUSY,
                "bindings changed repeatedly while creating the snapshot");
}

monad_status_t monad_runtime_snapshot_bindings(
    monad_thread_t *thread, const monad_binding_filter_t *filter,
    monad_binding_snapshot_t **snapshot, monad_error_t *error) {
    return runtime_snapshot_bindings(
        thread, filter, snapshot, error, false);
}

monad_status_t monad_runtime_snapshot_host_bindings(
    monad_thread_t *thread, monad_binding_snapshot_t **snapshot,
    monad_error_t *error) {
    monad_binding_filter_t filter;
    monad_binding_filter_init(&filter);
    filter.kind_mask = MONAD_BINDING_MASK_FUNCTION;
    return runtime_snapshot_bindings(
        thread, &filter, snapshot, error, true);
}

size_t monad_binding_snapshot_count(const monad_binding_snapshot_t *snapshot) {
    return snapshot ? snapshot->count : 0;
}

const monad_binding_info_t *monad_binding_snapshot_at(
    const monad_binding_snapshot_t *snapshot, size_t index) {
    return snapshot && index < snapshot->count ? &snapshot->items[index] : NULL;
}

void monad_binding_snapshot_release(monad_binding_snapshot_t *snapshot) {
    if (!snapshot) return;
    monad_allocator_t allocator = snapshot->allocator;
    allocator.deallocate(allocator.context, snapshot);
}

static monad_status_t module_descriptor_validate(
    const monad_module_descriptor_t *descriptor, monad_error_t *error) {
    if (!descriptor || descriptor->struct_size < sizeof(*descriptor) ||
        !descriptor->name || !descriptor->name[0] ||
        (descriptor->export_count && !descriptor->exports))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "module descriptor is malformed");
    if (descriptor->abi_version != MONAD_MODULE_ABI_VERSION)
        return embed_fail(error, MONAD_ERROR_ABI_MISMATCH,
                    "module ABI is not supported");

    const char *previous = NULL;
    for (size_t i = 0; i < descriptor->export_count; i++) {
        const monad_native_export_descriptor_t *entry = &descriptor->exports[i];
        if (!entry->name || !entry->name[0] || !entry->signature ||
            !abi_signature_valid(entry->signature) || !entry->address)
            return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                        "module export descriptor is malformed");
        if (previous && strcmp(previous, entry->name) >= 0)
            return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                        "module exports must be strictly sorted by name");
        previous = entry->name;
    }
    return MONAD_OK;
}

static void module_initialization_discard(
    monad_runtime_t *runtime, struct monad_module_initialization *entry) {
    if (!entry) return;
    pthread_cond_destroy(&entry->ready);
    embed_runtime_deallocate(runtime, entry->name);
    embed_runtime_deallocate(runtime, entry);
}

static monad_status_t module_initialize_once(
    monad_runtime_t *runtime, const monad_module_descriptor_t *descriptor,
    monad_error_t *error) {
    if (!descriptor->initialize) return MONAD_OK;

    struct monad_module_initialization *candidate = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*candidate));
    if (!candidate)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate module initialization state");
    memset(candidate, 0, sizeof(*candidate));
    candidate->name = embed_allocator_copy_string(runtime, descriptor->name);
    if (!candidate->name) {
        embed_runtime_deallocate(runtime, candidate);
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not copy module initialization identity");
    }
    candidate->artifact_fingerprint = descriptor->artifact_fingerprint;
    candidate->owner = pthread_self();
    if (pthread_cond_init(&candidate->ready, NULL) != 0) {
        embed_runtime_deallocate(runtime, candidate->name);
        embed_runtime_deallocate(runtime, candidate);
        return embed_fail(error, MONAD_ERROR_INTERNAL,
                    "could not initialize module initialization state");
    }

    pthread_mutex_lock(&runtime->lock);
    struct monad_module_initialization *entry = runtime->module_initializations;
    while (entry) {
        if (entry->artifact_fingerprint == descriptor->artifact_fingerprint &&
            strcmp(entry->name, descriptor->name) == 0)
            break;
        entry = entry->next;
    }
    if (entry) {
        while (!entry->complete) {
            if (pthread_equal(entry->owner, pthread_self())) {
                pthread_mutex_unlock(&runtime->lock);
                module_initialization_discard(runtime, candidate);
                return embed_fail(error, MONAD_ERROR_BUSY,
                            "module initializer recursively bound the same module");
            }
            if (pthread_cond_wait(&entry->ready, &runtime->lock) != 0) {
                pthread_mutex_unlock(&runtime->lock);
                module_initialization_discard(runtime, candidate);
                return embed_fail(error, MONAD_ERROR_INTERNAL,
                            "could not wait for module initialization");
            }
        }
        pthread_mutex_unlock(&runtime->lock);
        module_initialization_discard(runtime, candidate);
        return MONAD_OK;
    }

    candidate->next = runtime->module_initializations;
    runtime->module_initializations = candidate;
    pthread_mutex_unlock(&runtime->lock);

    /* Never invoke host/module code while the runtime registry lock is held. */
    descriptor->initialize();

    pthread_mutex_lock(&runtime->lock);
    candidate->complete = 1;
    pthread_cond_broadcast(&candidate->ready);
    pthread_mutex_unlock(&runtime->lock);
    return MONAD_OK;
}

static const monad_native_export_descriptor_t *module_export_find(
    const monad_module_descriptor_t *descriptor, const char *name) {
    size_t first = 0;
    size_t count = descriptor->export_count;
    while (count) {
        size_t step = count / 2;
        size_t index = first + step;
        const monad_native_export_descriptor_t *entry =
            &descriptor->exports[index];
        int order = strcmp(entry->name, name);
        if (order < 0) {
            first = index + 1;
            count -= step + 1;
        } else if (order > 0) {
            count = step;
        } else {
            return entry;
        }
    }
    return NULL;
}

monad_status_t monad_module_bind(
    monad_thread_t *thread, const monad_module_descriptor_t *descriptor,
    uint64_t expected_artifact_fingerprint, monad_module_t **module,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !descriptor || !module)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, descriptor, and module output are required");
    *module = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "module binding requires the owning attached thread");
    monad_status_t status = module_descriptor_validate(descriptor, error);
    if (status != MONAD_OK) return status;
    if (descriptor->artifact_fingerprint != expected_artifact_fingerprint)
        return embed_fail(error, MONAD_ERROR_CERTIFICATE_MISMATCH,
                    "module bytes do not match the expected certificate");

    monad_runtime_t *runtime = thread->runtime;
    monad_module_t *bound = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*bound));
    if (!bound)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate the module handle");
    bound->runtime = runtime;
    bound->descriptor = descriptor;
    bound->retained_functions = 0;

    status = module_initialize_once(runtime, descriptor, error);
    if (status != MONAD_OK) {
        embed_runtime_deallocate(runtime, bound);
        return status;
    }

    pthread_mutex_lock(&runtime->lock);
    runtime->loaded_modules++;
    pthread_mutex_unlock(&runtime->lock);
    *module = bound;
    return MONAD_OK;
}

static monad_status_t module_find_native_impl(
    monad_module_t *module, const char *name,
    const monad_abi_signature_t *expected_signature,
    uint64_t expected_qtt_fingerprint, int require_qtt,
    monad_function_t **function,
    monad_native_address_t *address, monad_error_t *error) {
    embed_clear_error(error);
    if (!module || !name || !expected_signature || !function || !address)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "module, name, signature, function, and address outputs are required");
    if (require_qtt && !expected_qtt_fingerprint)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "certified lookup requires a nonzero QTT fingerprint");
    *function = NULL;
    *address = NULL;
    const monad_native_export_descriptor_t *found =
        module_export_find(module->descriptor, name);
    if (!found)
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "native export was not found");
    if (!monad_abi_signature_equal(found->signature, expected_signature))
        return embed_fail(error, MONAD_ERROR_SIGNATURE_MISMATCH,
                    "native export signature does not match");
    if (require_qtt && found->qtt_fingerprint != expected_qtt_fingerprint)
        return embed_fail(error, MONAD_ERROR_CERTIFICATE_MISMATCH,
                    "native export QTT certificate does not match");
    monad_runtime_t *runtime = module->runtime;
    monad_function_t *retained = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*retained));
    if (!retained)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not retain the native export");
    retained->module = module;
    pthread_mutex_lock(&runtime->lock);
    module->retained_functions++;
    pthread_mutex_unlock(&runtime->lock);
    *function = retained;
    *address = found->address;
    return MONAD_OK;
}

monad_status_t monad_module_find_native(
    monad_module_t *module, const char *name,
    const monad_abi_signature_t *expected_signature,
    monad_function_t **function,
    monad_native_address_t *address, monad_error_t *error) {
    return module_find_native_impl(
        module, name, expected_signature, 0, 0, function, address, error);
}

monad_status_t monad_module_find_native_certified(
    monad_module_t *module, const char *name,
    const monad_abi_signature_t *expected_signature,
    uint64_t expected_qtt_fingerprint,
    monad_function_t **function,
    monad_native_address_t *address, monad_error_t *error) {
    return module_find_native_impl(
        module, name, expected_signature, expected_qtt_fingerprint, 1,
        function, address, error);
}

void monad_function_release(monad_function_t *function) {
    if (!function) return;
    monad_module_t *module = function->module;
    monad_runtime_t *runtime = module->runtime;
    pthread_mutex_lock(&runtime->lock);
    module->retained_functions--;
    pthread_mutex_unlock(&runtime->lock);
    embed_runtime_deallocate(runtime, function);
}

monad_status_t monad_module_unload(monad_module_t *module,
                                   monad_error_t *error) {
    embed_clear_error(error);
    if (!module)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "module is required");
    monad_runtime_t *runtime = module->runtime;
    pthread_mutex_lock(&runtime->lock);
    if (module->retained_functions != 0) {
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_BUSY,
                    "release native functions before unloading the module");
    }
    runtime->loaded_modules--;
    pthread_mutex_unlock(&runtime->lock);
    embed_runtime_deallocate(runtime, module);
    return MONAD_OK;
}
