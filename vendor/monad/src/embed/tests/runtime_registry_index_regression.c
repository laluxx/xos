#include "../include/monad/embed.h"
#include "../runtime_internal.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REGISTRY_ENTRIES 4096
#define BATCH_ENTRIES 257

struct allocation_state {
    size_t allocations;
    size_t deallocations;
    size_t live;
};

static void *counting_allocate(void *context, size_t size) {
    struct allocation_state *state = context;
    void *pointer = malloc(size);
    if (pointer) {
        state->allocations++;
        state->live++;
    }
    return pointer;
}

static void counting_deallocate(void *context, void *pointer) {
    struct allocation_state *state = context;
    assert(pointer != NULL);
    assert(state->live != 0);
    state->deallocations++;
    state->live--;
    free(pointer);
}

static void target_a(void) {}
static void target_b(void) {}

static void owner_destroy(void *value) {
    int *destroyed = value;
    (*destroyed)++;
}

int main(void) {
    struct allocation_state allocations = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    config.allocator.context = &allocations;
    config.allocator.allocate = counting_allocate;
    config.allocator.deallocate = counting_deallocate;

    monad_error_t error = {0};
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);

    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, MONAD_ABI_VOID, NULL, 0);

    static char native_names[REGISTRY_ENTRIES][32];
    static char variable_names[REGISTRY_ENTRIES][32];
    static monad_native_registration_t *registrations[REGISTRY_ENTRIES];
    static monad_variable_t *variables[REGISTRY_ENTRIES];

    for (size_t i = 0; i < REGISTRY_ENTRIES; i++) {
        int native_written = snprintf(native_names[i], sizeof(native_names[i]),
                                      "native-%05zu", i);
        int variable_written = snprintf(variable_names[i], sizeof(variable_names[i]),
                                        "variable-%05zu", i);
        assert(native_written > 0 &&
               (size_t)native_written < sizeof(native_names[i]));
        assert(variable_written > 0 &&
               (size_t)variable_written < sizeof(variable_names[i]));
        assert(monad_runtime_register_native(
            thread, native_names[i], &signature,
            (monad_native_address_t)target_a, NULL,
            &registrations[i], &error) == MONAD_OK);
        assert(monad_runtime_define_i64(
            thread, variable_names[i], (int64_t)i, NULL,
            &variables[i], &error) == MONAD_OK);
    }

    monad_variable_t *duplicate_variable = NULL;
    assert(monad_runtime_define_i64(
        thread, native_names[REGISTRY_ENTRIES / 2], 0, NULL,
        &duplicate_variable, &error) == MONAD_ERROR_ALREADY_EXISTS);
    assert(duplicate_variable == NULL);
    monad_native_registration_t *duplicate_native = NULL;
    assert(monad_runtime_register_native(
        thread, variable_names[REGISTRY_ENTRIES / 2], &signature,
        (monad_native_address_t)target_a, NULL,
        &duplicate_native, &error) == MONAD_ERROR_ALREADY_EXISTS);
    assert(duplicate_native == NULL);

    for (size_t i = 0; i < REGISTRY_ENTRIES * 3; i++) {
        size_t index = (i * 4051u) & (REGISTRY_ENTRIES - 1);
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        assert(monad_runtime_resolve_native(
            thread, native_names[index], &signature,
            &native_import, &address, &error) == MONAD_OK);
        assert(address == (monad_native_address_t)target_a);
        monad_native_import_release(native_import);
    }

    /* Delete alternating entries to exercise backward-cluster repair in the
     * open-addressed table, then repopulate the exact same names. */
    for (size_t i = 0; i < REGISTRY_ENTRIES; i += 2) {
        assert(monad_native_registration_release(
            registrations[i], &error) == MONAD_OK);
        registrations[i] = NULL;
    }
    for (size_t i = 1; i < REGISTRY_ENTRIES; i += 2) {
        assert(monad_variable_release(variables[i], &error) == MONAD_OK);
        variables[i] = NULL;
    }

    for (size_t i = 0; i < REGISTRY_ENTRIES; i += 2) {
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        assert(monad_runtime_resolve_native(
            thread, native_names[i], &signature,
            &native_import, &address, &error) == MONAD_ERROR_NOT_FOUND);
        assert(native_import == NULL && address == NULL);
        assert(monad_runtime_register_native(
            thread, native_names[i], &signature,
            (monad_native_address_t)target_b, "reinserted",
            &registrations[i], &error) == MONAD_OK);
    }
    for (size_t i = 1; i < REGISTRY_ENTRIES; i += 2) {
        assert(monad_runtime_define_i64(
            thread, variable_names[i], -(int64_t)i, "reinserted",
            &variables[i], &error) == MONAD_OK);
    }

    for (size_t i = 0; i < REGISTRY_ENTRIES; i++) {
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        assert(monad_runtime_resolve_native(
            thread, native_names[i], &signature,
            &native_import, &address, &error) == MONAD_OK);
        monad_native_address_t expected = (i & 1)
            ? (monad_native_address_t)target_a
            : (monad_native_address_t)target_b;
        assert(address == expected);
        monad_native_import_release(native_import);

        int64_t value = 0;
        assert(monad_variable_get_i64(variables[i], &value, &error) == MONAD_OK);
        assert(value == ((i & 1) ? -(int64_t)i : (int64_t)i));
    }

    /* Batch publication uses the same index for conflict detection and commit.
     * Replacement must preserve registration identity and retire the old owner
     * only after the generation switches atomically. */
    static char batch_names[BATCH_ENTRIES][32];
    static monad_native_publication_t publications[BATCH_ENTRIES];
    static monad_native_registration_t *batch_registrations[BATCH_ENTRIES];
    static monad_native_registration_t *first_generation[BATCH_ENTRIES];
    static unsigned char created[BATCH_ENTRIES];
    for (size_t i = 0; i < BATCH_ENTRIES; i++) {
        int written = snprintf(batch_names[i], sizeof(batch_names[i]),
                               "batch-%05zu", i);
        assert(written > 0 && (size_t)written < sizeof(batch_names[i]));
        publications[i] = (monad_native_publication_t){
            .name = batch_names[i],
            .docstring = "generation-a",
            .signature = &signature,
            .qtt_fingerprint = UINT64_C(0x1000) + i,
            .address = (monad_native_address_t)target_a,
        };
    }

    int owner_a_destroyed = 0;
    monad_native_owner_t *owner_a =
        monad_native_owner_create(&owner_a_destroyed, owner_destroy);
    assert(owner_a != NULL);
    assert(monad_runtime_publish_native_batch(
        thread, "registry-regression", publications, BATCH_ENTRIES, owner_a,
        batch_registrations, created, &error) == MONAD_OK);
    for (size_t i = 0; i < BATCH_ENTRIES; i++) {
        assert(created[i] == 1);
        assert(batch_registrations[i] != NULL);
        first_generation[i] = batch_registrations[i];
        publications[i].docstring = "generation-b";
        publications[i].qtt_fingerprint += UINT64_C(0x10000);
        publications[i].address = (monad_native_address_t)target_b;
    }
    monad_native_owner_release(owner_a);
    assert(owner_a_destroyed == 0);

    int owner_b_destroyed = 0;
    monad_native_owner_t *owner_b =
        monad_native_owner_create(&owner_b_destroyed, owner_destroy);
    assert(owner_b != NULL);
    assert(monad_runtime_publish_native_batch(
        thread, "registry-regression", publications, BATCH_ENTRIES, owner_b,
        batch_registrations, created, &error) == MONAD_OK);
    for (size_t i = 0; i < BATCH_ENTRIES; i++) {
        assert(created[i] == 0);
        assert(batch_registrations[i] == first_generation[i]);
    }
    assert(owner_a_destroyed == 1);
    monad_native_owner_release(owner_b);
    assert(owner_b_destroyed == 0);

    monad_native_registration_t *conflict_outputs[BATCH_ENTRIES];
    unsigned char conflict_created[BATCH_ENTRIES];
    memset(conflict_outputs, 0xff, sizeof(conflict_outputs));
    memset(conflict_created, 0xff, sizeof(conflict_created));
    int conflict_owner_destroyed = 0;
    monad_native_owner_t *conflict_owner =
        monad_native_owner_create(&conflict_owner_destroyed, owner_destroy);
    assert(conflict_owner != NULL);
    assert(monad_runtime_publish_native_batch(
        thread, "different-source", publications, BATCH_ENTRIES,
        conflict_owner, conflict_outputs, conflict_created,
        &error) == MONAD_ERROR_OWNERSHIP_VIOLATION);
    for (size_t i = 0; i < BATCH_ENTRIES; i++) {
        assert(conflict_outputs[i] == NULL);
        assert(conflict_created[i] == 0);
    }
    monad_native_owner_release(conflict_owner);
    assert(conflict_owner_destroyed == 1);

    monad_native_publication_t duplicate_publications[2] = {
        publications[0], publications[0]
    };
    monad_native_registration_t *duplicate_outputs[2] = {(void *)1, (void *)1};
    unsigned char duplicate_created[2] = {1, 1};
    int duplicate_owner_destroyed = 0;
    monad_native_owner_t *duplicate_owner =
        monad_native_owner_create(&duplicate_owner_destroyed, owner_destroy);
    assert(duplicate_owner != NULL);
    assert(monad_runtime_publish_native_batch(
        thread, "registry-regression", duplicate_publications, 2,
        duplicate_owner, duplicate_outputs, duplicate_created,
        &error) == MONAD_ERROR_ALREADY_EXISTS);
    monad_native_owner_release(duplicate_owner);
    assert(duplicate_owner_destroyed == 1);

    for (size_t i = 0; i < BATCH_ENTRIES; i++) {
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        assert(monad_runtime_resolve_native(
            thread, batch_names[i], &signature,
            &native_import, &address, &error) == MONAD_OK);
        assert(address == (monad_native_address_t)target_b);
        monad_native_import_release(native_import);
        assert(monad_native_registration_release(
            batch_registrations[i], &error) == MONAD_OK);
    }
    assert(owner_b_destroyed == 1);

    for (size_t i = 0; i < REGISTRY_ENTRIES; i++) {
        assert(monad_native_registration_release(
            registrations[i], &error) == MONAD_OK);
        assert(monad_variable_release(variables[i], &error) == MONAD_OK);
    }

    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    assert(allocations.live == 0);
    assert(allocations.allocations == allocations.deallocations);

    puts("runtime registry index regressions passed");
    return 0;
}
