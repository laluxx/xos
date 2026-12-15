#define _POSIX_C_SOURCE 200809L
#include "../include/monad/embed.h"

#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void target(void) {}

struct worker {
    monad_runtime_t *runtime;
    const monad_abi_signature_t *signature;
    uint64_t iterations;
    atomic_uint *ready;
    atomic_int *start;
    uint64_t checksum;
    int failed;
};

static uint64_t now_ns(void) {
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) abort();
    return (uint64_t)value.tv_sec * UINT64_C(1000000000) +
           (uint64_t)value.tv_nsec;
}

static void *run_worker(void *opaque) {
    struct worker *worker = opaque;
    monad_error_t error = {0};
    monad_thread_t *thread = NULL;
    if (monad_thread_attach(worker->runtime, &thread, &error) != MONAD_OK) {
        worker->failed = 1;
        return NULL;
    }
    atomic_fetch_add_explicit(worker->ready, 1, memory_order_release);
    while (!atomic_load_explicit(worker->start, memory_order_acquire)) {}
    for (uint64_t i = 0; i < worker->iterations; ++i) {
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        if (monad_runtime_resolve_native(thread, "bench.target",
                worker->signature, &native_import, &address, &error) != MONAD_OK ||
            address != (monad_native_address_t)target) {
            worker->failed = 1;
            break;
        }
        worker->checksum += address == (monad_native_address_t)target;
        monad_native_import_release(native_import);
    }
    if (monad_thread_detach(thread, &error) != MONAD_OK) worker->failed = 1;
    return NULL;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s THREADS ITERATIONS\n", argv[0]);
        return EXIT_FAILURE;
    }
    char *end = NULL;
    unsigned long threads = strtoul(argv[1], &end, 10);
    if (!threads || threads > 256 || !end || *end) return EXIT_FAILURE;
    uint64_t iterations = strtoull(argv[2], &end, 10);
    if (!iterations || !end || *end || iterations > UINT64_MAX / threads)
        return EXIT_FAILURE;

    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    monad_thread_t *publisher = NULL;
    monad_error_t error = {0};
    monad_abi_signature_t signature;
    monad_native_registration_t *registration = NULL;
    monad_abi_signature_init(&signature, MONAD_ABI_VOID, NULL, 0);
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &publisher, &error) == MONAD_OK);
    assert(monad_runtime_register_native(publisher, "bench.target", &signature,
        (monad_native_address_t)target, NULL, &registration, &error) == MONAD_OK);

    pthread_t *ids = calloc(threads, sizeof(*ids));
    struct worker *workers = calloc(threads, sizeof(*workers));
    if (!ids || !workers) abort();
    atomic_uint ready = 0;
    atomic_int start = 0;
    for (unsigned long i = 0; i < threads; ++i) {
        workers[i] = (struct worker){ runtime, &signature, iterations,
                                      &ready, &start, 0, 0 };
        if (pthread_create(&ids[i], NULL, run_worker, &workers[i]) != 0) abort();
    }
    while (atomic_load_explicit(&ready, memory_order_acquire) != threads) {}
    uint64_t begin = now_ns();
    atomic_store_explicit(&start, 1, memory_order_release);
    for (unsigned long i = 0; i < threads; ++i)
        if (pthread_join(ids[i], NULL) != 0 || workers[i].failed) abort();
    uint64_t elapsed = now_ns() - begin;
    uint64_t checksum = 0;
    for (unsigned long i = 0; i < threads; ++i) checksum += workers[i].checksum;
    if (checksum != (uint64_t)threads * iterations) abort();

    assert(monad_native_registration_release(registration, &error) == MONAD_OK);
    assert(monad_thread_detach(publisher, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    printf("REGISTRY_LOOKUP threads=%lu iterations=%llu elapsed_ns=%llu ns_per_lookup=%.2f checksum=%llu\n",
        threads, (unsigned long long)iterations, (unsigned long long)elapsed,
        (double)elapsed / (double)checksum, (unsigned long long)checksum);
    free(ids);
    free(workers);
    return EXIT_SUCCESS;
}
