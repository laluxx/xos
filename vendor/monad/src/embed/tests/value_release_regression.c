#define _POSIX_C_SOURCE 200809L
#include <monad/embed.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/* A completion inventory must be releasable on a small host thread stack.
 * Include a shared tail and a nested car spine, not just a proper list. */
static size_t live;
static void *allocate(void *context, size_t size) {
    (void)context;
    void *p = malloc(size);
    if (p) live++;
    return p;
}
static void deallocate(void *context, void *p) {
    (void)context;
    assert(live > 0);
    live--;
    free(p);
}
static void *exercise(void *unused) {
    (void)unused;
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    config.allocator.allocate = allocate;
    config.allocator.deallocate = deallocate;
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    monad_object_space_t *space = NULL;
    monad_error_t error = {0};
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
    monad_value_t *nil = monad_value_nil(space);
    size_t baseline = live;
    for (int spine = 0; spine < 2; spine++) {
        monad_value_t *head = nil;
        monad_value_retain(head);
        for (int i = 0; i < 100000; i++) {
            monad_value_t *cell = NULL;
            assert(monad_value_cons(space, spine ? head : nil,
                                    spine ? nil : head, &cell, &error) == MONAD_OK);
            monad_value_release(head);
            head = cell;
        }
        monad_value_t *shared = NULL;
        assert(monad_value_cons(space, head, head, &shared, &error) == MONAD_OK);
        monad_value_release(head);
        monad_value_release(shared);
        assert(live == baseline);
    }
    monad_value_release(nil);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    assert(live == 0);
    return NULL;
}
int main(void) {
    pthread_attr_t attr;
    pthread_t worker;
    assert(pthread_attr_init(&attr) == 0);
    assert(pthread_attr_setstacksize(&attr, 128 * 1024) == 0);
    assert(pthread_create(&worker, &attr, exercise, NULL) == 0);
    assert(pthread_attr_destroy(&attr) == 0);
    assert(pthread_join(worker, NULL) == 0);
    puts("value release regressions passed");
    return 0;
}
