#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Complement value_release_regression's deep-stack proof with ownership and
 * host allocator contracts: release needs no scratch allocation, retained
 * children survive, and a deallocator may reenter the owning object space. */
struct allocation_state {
    size_t attempts;
    size_t live;
    size_t largest_request;
    int reject_allocations;
    int reenter;
    size_t reentries;
    monad_object_space_t *space;
};

static void *allocate(void *context, size_t size) {
    struct allocation_state *state = context;
    state->attempts++;
    if (size > state->largest_request) state->largest_request = size;
    if (state->reject_allocations) return NULL;
    void *pointer = malloc(size);
    if (pointer) state->live++;
    return pointer;
}

static void deallocate(void *context, void *pointer) {
    struct allocation_state *state = context;
    assert(pointer && state->live);
    state->live--;
    free(pointer);
    if (state->reenter) {
        state->reenter = 0;
        state->reentries++;
        monad_error_t error = {0};
        monad_value_t *value = NULL;
        assert(monad_value_make_i64(state->space, 73, &value, &error) == MONAD_OK);
        int64_t number = 0;
        assert(monad_value_as_i64(value, &number, &error) == MONAD_OK);
        assert(number == 73);
        monad_value_release(value);
    }
}

static void release_without_allocating(
    struct allocation_state *state, monad_value_t *value) {
    size_t attempts = state->attempts;
    state->reject_allocations = 1;
    monad_value_release(value);
    state->reject_allocations = 0;
    assert(state->attempts == attempts);
}

int main(void) {
    struct allocation_state allocations = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    config.allocator.context = &allocations;
    config.allocator.allocate = allocate;
    config.allocator.deallocate = deallocate;
    monad_error_t error = {0};
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    monad_object_space_t *space = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
    allocations.space = space;
    monad_value_t *nil = monad_value_nil(space);
    size_t baseline = allocations.live;

    monad_value_t *text = NULL;
    assert(monad_value_make_string(space, "retained", 8, &text, &error) == MONAD_OK);
    monad_value_t *tail = NULL;
    assert(monad_value_cons(space, text, nil, &tail, &error) == MONAD_OK);
    monad_value_release(text);
    monad_value_t *head = tail;
    monad_value_retain(head);
    size_t cons_allocation_baseline = allocations.attempts;
    allocations.largest_request = 0;
    for (size_t i = 0; i < 100000; i++) {
        monad_value_t *pair = NULL;
        assert(monad_value_cons(space, nil, head, &pair, &error) == MONAD_OK);
        monad_value_release(head);
        head = pair;
    }
    /* The list remains individually owned values, but cons storage should
     * come from reclaimed batches instead of one host allocation per pair. */
    assert(allocations.attempts - cons_allocation_baseline < 100000 / 100);
    /* Keep the hot cons slots compact and prevent the old per-value allocator
     * from returning for every list element. */
    assert(allocations.largest_request < 9000);
    release_without_allocating(&allocations, head);
    const monad_value_t *retained = monad_value_car_borrowed(tail);
    const char *bytes = NULL;
    size_t byte_count = 0;
    assert(monad_value_bytes(retained, &bytes, &byte_count, &error) == MONAD_OK);
    assert(byte_count == 8 && memcmp(bytes, "retained", 8) == 0);
    assert(monad_value_cdr_borrowed(tail) == nil);
    release_without_allocating(&allocations, tail);
    assert(allocations.live == baseline);

    /* Distinct parents and two edges from one parent share an externally
     * retained heap child. Each edge must release exactly one internal
     * reference; the scalar leaf is now immediate and has no reference count. */
    monad_value_t *shared = NULL;
    monad_value_t *left = NULL;
    monad_value_t *right = NULL;
    monad_value_t *root = NULL;
    assert(monad_value_make_string(space, "shared", 6, &shared, &error) == MONAD_OK);
    assert(monad_value_cons(space, shared, shared, &left, &error) == MONAD_OK);
    assert(monad_value_cons(space, shared, nil, &right, &error) == MONAD_OK);
    assert(monad_value_cons(space, left, right, &root, &error) == MONAD_OK);
    monad_value_release(left);
    monad_value_release(right);
    release_without_allocating(&allocations, root);
    const char *shared_bytes = NULL;
    size_t shared_count = 0;
    assert(monad_value_bytes(shared, &shared_bytes, &shared_count, &error) == MONAD_OK);
    assert(shared_count == 6 && memcmp(shared_bytes, "shared", 6) == 0);
    assert(allocations.live == baseline + 2);
    release_without_allocating(&allocations, shared);
    assert(allocations.live == baseline);

    /* A host reference remains interned after the enclosing pair is gone. */
    int host_object = 17;
    monad_value_t *host_ref = NULL;
    assert(monad_value_intern_host_ref(
        space, "release-host", &host_object, 9, &host_ref, &error) == MONAD_OK);
    assert(monad_value_cons(space, host_ref, nil, &root, &error) == MONAD_OK);
    monad_value_release(host_ref);
    release_without_allocating(&allocations, root);
    monad_value_t *same_ref = NULL;
    assert(monad_value_intern_host_ref(
        space, "release-host", &host_object, 9, &same_ref, &error) == MONAD_OK);
    assert(monad_value_eq(host_ref, same_ref));
    void *pointer = NULL;
    uint64_t generation = 0;
    assert(monad_value_host_ref(
        same_ref, "release-host", &pointer, &generation, &error) == MONAD_OK);
    assert(pointer == &host_object && generation == 9);
    monad_value_release(same_ref);

    /* The outer destruction worklist stays coherent across nested allocation
     * and final release inside the host deallocator callback. */
    size_t interned_baseline = allocations.live;
    assert(monad_value_make_string(space, "reentry", 7, &text, &error) == MONAD_OK);
    assert(monad_value_cons(space, text, nil, &root, &error) == MONAD_OK);
    monad_value_release(text);
    allocations.reenter = 1;
    monad_value_release(root);
    assert(allocations.reentries == 1);
    assert(allocations.live == interned_baseline);

    monad_value_release(nil);
    /* Conses are no longer in the generic value inventory: slab scanning
     * must still reject destruction while a host-owned cons is retained. */
    monad_value_t *retained_cons = NULL;
    nil = monad_value_nil(space);
    assert(monad_value_cons(space, nil, nil, &retained_cons,
                            &error) == MONAD_OK);
    monad_value_release(nil);
    assert(monad_object_space_destroy(space, &error) == MONAD_ERROR_BUSY);
    monad_value_release(retained_cons);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    assert(allocations.live == 0);
    puts("dynamic value release ownership regressions passed");
    return 0;
}
