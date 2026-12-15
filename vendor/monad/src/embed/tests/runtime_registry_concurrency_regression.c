#include "../include/monad/embed.h"
#include "../runtime_internal.h"

#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>

#define WORKER_COUNT 8
#define ENTRIES_PER_WORKER 512

static void target(void) {}
static void target_alt(void) {}

static atomic_uint retired_source_images;

static void source_image_destroy(void *opaque) {
    (void)opaque;
    atomic_fetch_add_explicit(&retired_source_images, 1, memory_order_relaxed);
}

struct worker_state {
    monad_runtime_t *runtime;
    size_t worker;
    atomic_int *start;
    monad_native_registration_t **registrations;
    monad_status_t status;
};

struct resolver_state {
    monad_runtime_t *runtime;
    const monad_abi_signature_t *signature;
    atomic_int *start;
    monad_status_t status;
    const char *name;
    size_t iterations;
};

static void *resolve_worker(void *context) {
    struct resolver_state *state = context;
    monad_error_t error = {0};
    monad_thread_t *thread = NULL;
    state->status = monad_thread_attach(state->runtime, &thread, &error);
    if (state->status != MONAD_OK) return NULL;
    while (!atomic_load_explicit(state->start, memory_order_acquire)) {}
    for (size_t i = 0; i < state->iterations; i++) {
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        state->status = monad_runtime_resolve_native(
            thread, state->name, state->signature,
            &native_import, &address, &error);
        if (state->status == MONAD_ERROR_NOT_FOUND) {
            state->status = MONAD_OK;
            continue;
        }
        if (state->status != MONAD_OK ||
            (address != (monad_native_address_t)target &&
             address != (monad_native_address_t)target_alt)) break;
        ((void (*)(void))address)();
        monad_native_import_release(native_import);
    }
    monad_status_t detach_status = monad_thread_detach(thread, &error);
    if (state->status == MONAD_OK) state->status = detach_status;
    return NULL;
}

static void *register_worker(void *context) {
    struct worker_state *state = context;
    monad_error_t error = {0};
    monad_thread_t *thread = NULL;
    state->status = monad_thread_attach(state->runtime, &thread, &error);
    if (state->status != MONAD_OK) return NULL;

    while (!atomic_load_explicit(state->start, memory_order_acquire)) {}

    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, MONAD_ABI_VOID, NULL, 0);
    for (size_t i = 0; i < ENTRIES_PER_WORKER; i++) {
        char name[48];
        int written = snprintf(name, sizeof(name), "worker-%02zu-native-%04zu",
                               state->worker, i);
        assert(written > 0 && (size_t)written < sizeof(name));
        state->status = monad_runtime_register_native(
            thread, name, &signature, (monad_native_address_t)target,
            NULL, &state->registrations[i], &error);
        if (state->status != MONAD_OK) break;
    }

    monad_status_t detach_status = monad_thread_detach(thread, &error);
    if (state->status == MONAD_OK) state->status = detach_status;
    return NULL;
}

int main(void) {
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_error_t error = {0};
    monad_runtime_t *runtime = NULL;
    monad_thread_t *main_thread = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &main_thread, &error) == MONAD_OK);

    static monad_native_registration_t *registrations
        [WORKER_COUNT][ENTRIES_PER_WORKER];
    struct worker_state states[WORKER_COUNT];
    pthread_t workers[WORKER_COUNT];
    atomic_int start = 0;

    for (size_t worker = 0; worker < WORKER_COUNT; worker++) {
        states[worker] = (struct worker_state){
            .runtime = runtime,
            .worker = worker,
            .start = &start,
            .registrations = registrations[worker],
            .status = MONAD_OK,
        };
        assert(pthread_create(&workers[worker], NULL, register_worker,
                              &states[worker]) == 0);
    }
    atomic_store_explicit(&start, 1, memory_order_release);
    for (size_t worker = 0; worker < WORKER_COUNT; worker++) {
        assert(pthread_join(workers[worker], NULL) == 0);
        assert(states[worker].status == MONAD_OK);
    }

    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, MONAD_ABI_VOID, NULL, 0);
    for (size_t worker = 0; worker < WORKER_COUNT; worker++) {
        for (size_t i = 0; i < ENTRIES_PER_WORKER; i += 17) {
            char name[48];
            int written = snprintf(name, sizeof(name),
                                   "worker-%02zu-native-%04zu", worker, i);
            assert(written > 0 && (size_t)written < sizeof(name));
            monad_native_import_t *native_import = NULL;
            monad_native_address_t address = NULL;
            assert(monad_runtime_resolve_native(
                main_thread, name, &signature, &native_import,
                &address, &error) == MONAD_OK);
            assert(address == (monad_native_address_t)target);
            monad_native_import_release(native_import);
        }
    }

    monad_native_registration_t *racing_registration = NULL;
    assert(monad_runtime_register_native(
        main_thread, "racing-native", &signature,
        (monad_native_address_t)target, NULL,
        &racing_registration, &error) == MONAD_OK);
    enum { RESOLVER_COUNT = 4 };
    pthread_t resolver_ids[RESOLVER_COUNT];
    struct resolver_state resolver_states[RESOLVER_COUNT];
    atomic_int resolve_start = 0;
    for (size_t i = 0; i < RESOLVER_COUNT; i++) {
        resolver_states[i] = (struct resolver_state){
            runtime, &signature, &resolve_start, MONAD_OK,
            "racing-native", 50000};
        assert(pthread_create(&resolver_ids[i], NULL, resolve_worker,
                              &resolver_states[i]) == 0);
    }
    atomic_store_explicit(&resolve_start, 1, memory_order_release);
    for (size_t i = 0; i < 20000; i++)
        assert(monad_native_registration_redefine(
            racing_registration, &signature,
            (monad_native_address_t)(i & 1 ? target : target_alt),
            NULL, &error) == MONAD_OK);
    for (size_t i = 0; i < RESOLVER_COUNT; i++) {
        assert(pthread_join(resolver_ids[i], NULL) == 0);
        assert(resolver_states[i].status == MONAD_OK);
    }
    assert(monad_native_registration_release(
        racing_registration, &error) == MONAD_OK);

    /* Repeatedly race readers with whole-source retirement and republishing.
     * A successful reader owns the old generation through its import; a
     * racing miss simply observes the new generation's absence. */
    atomic_store_explicit(&retired_source_images, 0, memory_order_relaxed);
    int source_image_token = 0;
    monad_native_registration_t *source_registrations[512] = {0};
    monad_native_registration_t *source_output[1] = {0};
    unsigned char source_created[1] = {0};
    monad_native_publication_t publication = {
        .name = "source-race-native",
        .signature = &signature,
        .qtt_fingerprint = 1,
        .address = (monad_native_address_t)target,
    };
    monad_native_owner_t *source_owner =
        monad_native_owner_create(&source_image_token, source_image_destroy);
    assert(source_owner);
    assert(monad_runtime_publish_native_batch(
        main_thread, "source-race", &publication, 1, source_owner,
        source_output, source_created, &error) == MONAD_OK);
    source_registrations[0] = source_output[0];
    monad_native_owner_release(source_owner);

    atomic_store_explicit(&resolve_start, 0, memory_order_relaxed);
    for (size_t i = 0; i < RESOLVER_COUNT; i++) {
        resolver_states[i] = (struct resolver_state){
            runtime, &signature, &resolve_start, MONAD_OK,
            "source-race-native", 50000};
        assert(pthread_create(&resolver_ids[i], NULL, resolve_worker,
                              &resolver_states[i]) == 0);
    }
    atomic_store_explicit(&resolve_start, 1, memory_order_release);
    size_t registration_count = 1;
    for (size_t i = 0; i < 128; i++) {
        assert(monad_runtime_publish_native_batch(
            main_thread, "source-race", NULL, 0, NULL,
            NULL, NULL, &error) == MONAD_OK);
        source_owner = monad_native_owner_create(
            &source_image_token, source_image_destroy);
        assert(source_owner);
        publication.address = (monad_native_address_t)(i & 1 ? target : target_alt);
        assert(monad_runtime_publish_native_batch(
            main_thread, "source-race", &publication, 1, source_owner,
            source_output, source_created, &error) == MONAD_OK);
        source_registrations[registration_count++] = source_output[0];
        monad_native_owner_release(source_owner);
    }
    assert(monad_runtime_publish_native_batch(
        main_thread, "source-race", NULL, 0, NULL,
        NULL, NULL, &error) == MONAD_OK);
    for (size_t i = 0; i < RESOLVER_COUNT; i++) {
        assert(pthread_join(resolver_ids[i], NULL) == 0);
        assert(resolver_states[i].status == MONAD_OK);
    }
    for (size_t i = 0; i < registration_count; i++)
        assert(monad_native_registration_release(
            source_registrations[i], &error) == MONAD_OK);
    assert(atomic_load_explicit(&retired_source_images,
                                memory_order_relaxed) == registration_count);

    for (size_t worker = 0; worker < WORKER_COUNT; worker++)
        for (size_t i = 0; i < ENTRIES_PER_WORKER; i++)
            assert(monad_native_registration_release(
                registrations[worker][i], &error) == MONAD_OK);

    assert(monad_thread_detach(main_thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    puts("runtime registry concurrency regressions passed");
    return 0;
}
