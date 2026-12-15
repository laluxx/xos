#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct allocation_counts {
    size_t attempts;
    size_t live;
};

static void *counted_allocate(void *context, size_t size) {
    struct allocation_counts *counts = context;
    counts->attempts++;
    void *pointer = malloc(size);
    if (pointer) counts->live++;
    return pointer;
}

static void counted_deallocate(void *context, void *pointer) {
    struct allocation_counts *counts = context;
    assert(pointer && counts->live);
    counts->live--;
    free(pointer);
}

int main(void) {
    struct allocation_counts counts = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    config.allocator.context = &counts;
    config.allocator.allocate = counted_allocate;
    config.allocator.deallocate = counted_deallocate;

    monad_error_t error = {0};
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    monad_object_space_t *space = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
    monad_value_t *nil = monad_value_nil(space);
    monad_object_space_t *other_space = NULL;
    assert(monad_object_space_create(thread, &other_space, &error) == MONAD_OK);

    size_t initialized_attempts = counts.attempts;
    for (int64_t expected = -256; expected <= 256; ++expected) {
        monad_value_t *value = NULL;
        int64_t actual = 0;
        assert(monad_value_make_i64(space, expected, &value, &error) == MONAD_OK);
        assert(value != NULL);
        assert(monad_value_as_i64(value, &actual, &error) == MONAD_OK);
        assert(actual == expected);
        if (MONAD_EMBED_HAS_IMMEDIATE_I64) {
            monad_value_t *fast = monad_value_i64_immediate(expected);
            assert(fast == value);
            assert(monad_value_i64_immediate_unbox(fast, &actual));
            assert(actual == expected);
        }
        monad_value_retain(value);
        monad_value_release(value);
        monad_value_release(value);
    }
    assert(counts.attempts == initialized_attempts);

    monad_value_t *from_other_space = NULL, *same_integer = NULL;
    assert(monad_value_make_i64(other_space, 42, &from_other_space, &error) == MONAD_OK);
    assert(monad_value_make_i64(space, 42, &same_integer, &error) == MONAD_OK);
    assert(monad_value_eq(from_other_space, same_integer));
    monad_value_release(from_other_space);
    monad_value_release(same_integer);
    assert(monad_object_space_destroy(other_space, &error) == MONAD_OK);

    /* Cached scalar cells can be read and updated without creating a boxed
     * dynamic value for ordinary machine-range integers. */
    monad_value_t *initial = monad_value_i64_immediate(41);
    monad_dynamic_binding_t *scalar_binding = NULL;
    assert(monad_dynamic_define(space, "scalar-i64", initial, NULL,
                                &scalar_binding, &error) == MONAD_OK);
    monad_value_release(initial);
    monad_dynamic_i64_ref_t scalar_ref;
    assert(monad_dynamic_binding_borrow_i64(
               scalar_binding, &scalar_ref, &error) == MONAD_OK);
    monad_dynamic_i64_ref_t scalar_ref_alias;
    assert(monad_dynamic_binding_borrow_i64(
               scalar_binding, &scalar_ref_alias, &error) == MONAD_OK);
    uint64_t ref_generation = monad_dynamic_binding_generation(scalar_binding);
    size_t ref_attempts = counts.attempts;
    for (int64_t expected = 43; expected <= 45; ++expected) {
        int64_t actual = 0;
        assert(monad_dynamic_i64_ref_write(&scalar_ref, expected));
        assert(monad_dynamic_i64_ref_read(&scalar_ref, &actual));
        assert(actual == expected);
    }
    int64_t ref_wide = 0;
    assert(monad_dynamic_i64_ref_write(&scalar_ref, INT64_MIN));
    assert(monad_dynamic_i64_ref_read(&scalar_ref_alias, &ref_wide));
    assert(ref_wide == INT64_MIN);
    assert(monad_dynamic_binding_generation(scalar_binding) == ref_generation);
    assert(counts.attempts == ref_attempts);
    size_t scalar_attempts = counts.attempts;
    for (int64_t expected = 40; expected <= 42; ++expected) {
        assert(monad_dynamic_binding_set_i64(
                   scalar_binding, expected, &error) == MONAD_OK);
        int64_t actual = 0;
        assert(monad_dynamic_binding_get_i64(
                   scalar_binding, &actual, &error) == MONAD_OK);
        assert(actual == expected);
    }
    assert(counts.attempts == scalar_attempts);
    int64_t not_a_number = 0;
    monad_value_t *false_value = monad_value_bool(space, 0);
    assert(false_value != NULL);
    assert(monad_dynamic_binding_set(scalar_binding, false_value, &error) == MONAD_OK);
    monad_value_release(false_value);
    assert(!monad_dynamic_i64_ref_read(&scalar_ref, &not_a_number));
    monad_dynamic_i64_ref_t rejected_ref;
    assert(monad_dynamic_binding_borrow_i64(
               scalar_binding, &rejected_ref, &error) ==
           MONAD_ERROR_TYPE_MISMATCH);
    assert(monad_dynamic_binding_get_i64(
               scalar_binding, &not_a_number, &error) == MONAD_ERROR_TYPE_MISMATCH);

    /* Moving between raw scalar storage and owned boxed values must retain
     * ordinary get/set semantics and release the old value exactly once. */
    monad_value_t *text_value = NULL;
    assert(monad_value_make_string(space, "boxed", 5, &text_value, &error) == MONAD_OK);
    assert(monad_dynamic_binding_set(scalar_binding, text_value, &error) == MONAD_OK);
    monad_value_release(text_value);
    monad_value_t *observed = NULL;
    assert(monad_dynamic_binding_get(scalar_binding, &observed, &error) == MONAD_OK);
    const char *text = NULL;
    size_t text_length = 0;
    assert(monad_value_bytes(observed, &text, &text_length, &error) == MONAD_OK);
    assert(text_length == 5 && memcmp(text, "boxed", 5) == 0);
    monad_value_release(observed);
    assert(monad_dynamic_binding_set_i64(scalar_binding, 43, &error) == MONAD_OK);
    assert(monad_dynamic_binding_get(scalar_binding, &observed, &error) == MONAD_OK);
    int64_t observed_i64 = 0;
    assert(monad_value_as_i64(observed, &observed_i64, &error) == MONAD_OK);
    assert(observed_i64 == 43);
    monad_value_release(observed);

    /* Values outside the immediate range retain the full i64 contract. */
    const int64_t wide_values[] = {INT64_MIN, INT64_MAX};
    for (size_t i = 0; i < sizeof(wide_values) / sizeof(wide_values[0]); ++i) {
        monad_value_t *value = NULL;
        int64_t actual = 0;
        assert(monad_value_make_i64(space, wide_values[i], &value, &error) == MONAD_OK);
        assert(monad_value_as_i64(value, &actual, &error) == MONAD_OK);
        assert(actual == wide_values[i]);
        monad_value_release(value);
    }
    if (MONAD_EMBED_HAS_IMMEDIATE_I64) {
        const int64_t edge_values[] = {
            -(INT64_C(1) << 60), (INT64_C(1) << 60) - 1,
            -(INT64_C(1) << 60) - 1, (INT64_C(1) << 60)
        };
        for (size_t i = 0; i < sizeof(edge_values) / sizeof(edge_values[0]); ++i) {
            monad_value_t *value = NULL;
            int64_t actual = 0;
            assert(monad_value_make_i64(space, edge_values[i], &value, &error) == MONAD_OK);
            assert(monad_value_as_i64(value, &actual, &error) == MONAD_OK);
            assert(actual == edge_values[i]);
            monad_value_release(value);
        }
    }

    monad_value_t *head = NULL, *tail = NULL, *pair = NULL;
    assert(monad_value_make_i64(space, 41, &head, &error) == MONAD_OK);
    assert(monad_value_make_i64(space, 42, &tail, &error) == MONAD_OK);
    assert(monad_value_cons(space, head, tail, &pair, &error) == MONAD_OK);
    monad_value_release(head);
    monad_value_release(tail);
    const monad_value_t *pair_car = NULL, *pair_cdr = NULL;
    assert(monad_value_pair_parts_borrowed(pair, &pair_car, &pair_cdr));
    monad_value_pair_view_t pair_view = monad_value_pair_borrowed(pair);
    assert(pair_view.car == pair_car && pair_view.cdr == pair_cdr);
    monad_i64_pair_step_t i64_step = monad_value_i64_pair_step_borrowed(pair);
    assert(i64_step.car == 41 && i64_step.cdr == pair_cdr);
    int64_t car = 0, cdr = 0;
    assert(monad_value_as_i64(pair_car, &car, &error) == MONAD_OK);
    assert(monad_value_as_i64(pair_cdr, &cdr, &error) == MONAD_OK);
    assert(car == 41 && cdr == 42);
    monad_value_t *wide_head = NULL, *wide_pair = NULL;
    assert(monad_value_make_i64(space, INT64_MAX, &wide_head, &error) == MONAD_OK);
    assert(monad_value_cons(space, wide_head, nil, &wide_pair, &error) == MONAD_OK);
    i64_step = monad_value_i64_pair_step_borrowed(wide_pair);
    assert(i64_step.cdr == nil && i64_step.car == INT64_MAX);
    monad_value_release(wide_head);
    monad_value_release(wide_pair);
    monad_value_t *zero_pair = NULL;
    assert(monad_value_cons(space, monad_value_i64_immediate(0), nil,
                            &zero_pair, &error) == MONAD_OK);
    i64_step = monad_value_i64_pair_step_borrowed(zero_pair);
    assert(i64_step.cdr == nil && i64_step.car == 0);
    monad_value_release(zero_pair);
    assert(!monad_value_pair_parts_borrowed(nil, &pair_car, &pair_cdr));
    pair_view = monad_value_pair_borrowed(nil);
    assert(pair_view.car == NULL && pair_view.cdr == NULL);
    i64_step = monad_value_i64_pair_step_borrowed(nil);
    assert(i64_step.cdr == NULL && i64_step.car == 0);
    monad_value_t *text_head = NULL, *text_pair = NULL;
    assert(monad_value_make_string(space, "head", 4, &text_head, &error) == MONAD_OK);
    assert(monad_value_cons(space, text_head, nil, &text_pair, &error) == MONAD_OK);
    i64_step = monad_value_i64_pair_step_borrowed(text_pair);
    assert(i64_step.cdr == NULL && i64_step.car == 0);
    monad_value_release(text_head);
    monad_value_release(text_pair);
    assert(pair_car == NULL && pair_cdr == NULL);
    assert(!monad_value_pair_parts_borrowed(pair, &pair_car, &pair_car));
    assert(pair_car == NULL);
    monad_value_release(pair);

    monad_value_release(nil);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    assert(counts.live == 0);
    puts("immediate i64 regressions passed");
    return 0;
}
