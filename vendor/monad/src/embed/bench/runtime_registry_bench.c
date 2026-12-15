#define _POSIX_C_SOURCE 200809L
#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#ifndef MONAD_BENCH_NATIVE_BINDINGS
#define MONAD_BENCH_NATIVE_BINDINGS 8192
#endif
#ifndef MONAD_BENCH_NATIVE_LOOKUPS
#define MONAD_BENCH_NATIVE_LOOKUPS 200000
#endif

static void target(void) {}

static double elapsed_ns(struct timespec begin, struct timespec end) {
    return (double)(end.tv_sec - begin.tv_sec) * 1000000000.0 +
        (double)(end.tv_nsec - begin.tv_nsec);
}

int main(void) {
    monad_error_t error = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);

    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, MONAD_ABI_VOID, NULL, 0);
    static char names[MONAD_BENCH_NATIVE_BINDINGS][32];
    static monad_native_registration_t *registrations[MONAD_BENCH_NATIVE_BINDINGS];

    struct timespec begin, end;
    assert(clock_gettime(CLOCK_MONOTONIC, &begin) == 0);
    for (size_t i = 0; i < MONAD_BENCH_NATIVE_BINDINGS; i++) {
        int written = snprintf(names[i], sizeof(names[i]), "native-%05zu", i);
        assert(written > 0 && (size_t)written < sizeof(names[i]));
        assert(monad_runtime_register_native(
            thread, names[i], &signature, (monad_native_address_t)target,
            NULL, &registrations[i], &error) == MONAD_OK);
    }
    assert(clock_gettime(CLOCK_MONOTONIC, &end) == 0);
    printf("register_native: %.1f ns/binding (%d bindings)\n",
           elapsed_ns(begin, end) / (double)MONAD_BENCH_NATIVE_BINDINGS,
           MONAD_BENCH_NATIVE_BINDINGS);

    uintptr_t checksum = 0;
    assert(clock_gettime(CLOCK_MONOTONIC, &begin) == 0);
    for (size_t i = 0; i < MONAD_BENCH_NATIVE_LOOKUPS; i++) {
        size_t index = (i * 4051u) & (MONAD_BENCH_NATIVE_BINDINGS - 1);
        monad_native_import_t *native_import = NULL;
        monad_native_address_t address = NULL;
        assert(monad_runtime_resolve_native(
            thread, names[index], &signature,
            &native_import, &address, &error) == MONAD_OK);
        checksum ^= (uintptr_t)address;
        monad_native_import_release(native_import);
    }
    assert(clock_gettime(CLOCK_MONOTONIC, &end) == 0);
    printf("resolve_native: %.1f ns/lookup (%d bindings, %d lookups; checksum=%zu)\n",
           elapsed_ns(begin, end) / (double)MONAD_BENCH_NATIVE_LOOKUPS,
           MONAD_BENCH_NATIVE_BINDINGS, MONAD_BENCH_NATIVE_LOOKUPS,
           (size_t)checksum);

    assert(clock_gettime(CLOCK_MONOTONIC, &begin) == 0);
    for (size_t i = 0; i < MONAD_BENCH_NATIVE_BINDINGS; i++)
        assert(monad_native_registration_release(
            registrations[i], &error) == MONAD_OK);
    assert(clock_gettime(CLOCK_MONOTONIC, &end) == 0);
    printf("unregister_native: %.1f ns/binding (%d bindings)\n",
           elapsed_ns(begin, end) / (double)MONAD_BENCH_NATIVE_BINDINGS,
           MONAD_BENCH_NATIVE_BINDINGS);

    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    return 0;
}
