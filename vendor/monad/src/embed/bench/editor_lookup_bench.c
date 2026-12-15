#define _POSIX_C_SOURCE 200809L
#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#ifndef MONAD_BENCH_BINDINGS
#define MONAD_BENCH_BINDINGS 8192
#endif
#ifndef MONAD_BENCH_LOOKUPS
#define MONAD_BENCH_LOOKUPS 200000
#endif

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
    monad_object_space_t *space = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);

    static char names[MONAD_BENCH_BINDINGS][32];
    for (size_t i = 0; i < MONAD_BENCH_BINDINGS; i++) {
        int written = snprintf(names[i], sizeof(names[i]), "binding-%05zu", i);
        assert(written > 0 && (size_t)written < sizeof(names[i]));
        monad_value_t *value = NULL;
        monad_dynamic_binding_t *binding = NULL;
        assert(monad_value_make_i64(space, (int64_t)i, &value, &error) == MONAD_OK);
        assert(monad_dynamic_define(
            space, names[i], value, NULL, &binding, &error) == MONAD_OK);
        monad_value_release(value);
    }

    uintptr_t checksum = 0;
    struct timespec begin, end;
    assert(clock_gettime(CLOCK_MONOTONIC, &begin) == 0);
    for (size_t i = 0; i < MONAD_BENCH_LOOKUPS; i++) {
        size_t index = (i * 4051u) & (MONAD_BENCH_BINDINGS - 1);
        monad_dynamic_binding_t *binding = NULL;
        assert(monad_dynamic_find(
            space, names[index], &binding, &error) == MONAD_OK);
        checksum ^= (uintptr_t)binding;
    }
    assert(clock_gettime(CLOCK_MONOTONIC, &end) == 0);

    double total = elapsed_ns(begin, end);
    printf("dynamic_find: %.1f ns/lookup (%d bindings, %d lookups; checksum=%zu)\n",
           total / (double)MONAD_BENCH_LOOKUPS,
           MONAD_BENCH_BINDINGS, MONAD_BENCH_LOOKUPS, (size_t)checksum);

    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    return 0;
}
