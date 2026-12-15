#include <monad/embed.h>

#include <assert.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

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

struct wrong_thread_case {
    monad_thread_t *thread;
    monad_status_t status;
};

static void *detach_from_wrong_thread(void *context) {
    struct wrong_thread_case *test = context;
    monad_error_t error = {0};
    test->status = monad_thread_detach(test->thread, &error);
    return NULL;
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
    assert(monad_runtime_destroy(runtime, &error) == MONAD_ERROR_BUSY);

    struct wrong_thread_case test = {thread, MONAD_OK};
    pthread_t worker;
    assert(pthread_create(&worker, NULL, detach_from_wrong_thread, &test) == 0);
    assert(pthread_join(worker, NULL) == 0);
    assert(test.status == MONAD_ERROR_WRONG_THREAD);

    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    assert(allocations.live == 0);
    assert(allocations.allocations == allocations.deallocations);

    puts("runtime contract regressions passed");
    return 0;
}
