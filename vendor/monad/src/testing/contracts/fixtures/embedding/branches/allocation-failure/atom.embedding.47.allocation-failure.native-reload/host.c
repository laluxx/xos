/*
:TEST-ID tests.embedding.allocation-failure.native-reload
:TEST-CONTEXT todo.embedding-allocator-failure-injection
:TEST-PURPOSE Sweep the source setup, parser, and inference allocation prefix while preserving the previous native generation.
:TEST-ATOM atom.embedding.47.allocation-failure.native-reload
:TEST-EXPECT Failed source reloads leave the old typed export callable and reclaim every staged image.
:TEST-MENU-PATH embedding/branches/allocation-failure/atom.embedding.47.allocation-failure.native-reload
*/
#include <monad/monad.h>

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *pointer, size_t size);
void __real_free(void *pointer);

static size_t failure_index;
static size_t allocation_calls;
static bool inject;

static bool allocation_fails(void) {
    if (!inject) return false;
    allocation_calls++;
    return failure_index && allocation_calls == failure_index;
}

void *__wrap_malloc(size_t size) {
    if (allocation_fails()) return NULL;
    return __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size) {
    if (allocation_fails()) return NULL;
    return __real_calloc(count, size);
}

void *__wrap_realloc(void *pointer, size_t size) {
    if (allocation_fails()) return NULL;
    return __real_realloc(pointer, size);
}

void __wrap_free(void *pointer) {
    __real_free(pointer);
}

static void injection_begin(size_t fail_index) {
    allocation_calls = 0;
    failure_index = fail_index;
    inject = true;
}

static size_t injection_end(void) {
    size_t calls = allocation_calls;
    inject = false;
    failure_index = 0;
    allocation_calls = 0;
    return calls;
}

static void load_source(monad_t *monad, const char *source,
                        monad_source_result_t **result,
                        monad_error_t *error) {
    monad_status_t status = monad_load_string(
        monad, "memory://allocation-failure.mon", source, result, error);
    if (status != MONAD_OK)
        fprintf(stderr, "source load: %s (%s)\n",
                monad_status_name(status), error->message ? error->message : "");
    assert(status == MONAD_OK);
    assert(*result && monad_source_result_is_valid(*result));
    assert(monad_source_result_is_published(*result));
}

static void assert_current_value(monad_t *monad, int64_t input,
                                 int64_t expected, monad_error_t *error) {
    monad_i64_handle_t *handle = NULL;
    assert(monad_find_i64_handle(monad, "call_host", &handle, error) == MONAD_OK);
    assert(monad_i64_handle_address(handle)(input) == expected);
    monad_i64_handle_release(handle);
}

static const char identity_source[] =
    "define call_host :: Int -> Int\n"
    "  value -> value\n";
static const char imported_source[] =
    "define call_host :: Int -> Int\n"
    "  value -> (host_increment value)\n";

static int64_t increment(int64_t value) { return value + 1; }

int main(int argc, char **argv) {
    monad_t *monad = NULL;
    monad_error_t error = {0};
    monad_source_result_t *result = NULL;
    assert(monad_open(&monad, &error) == MONAD_OK);
    assert(monad_define_i64_function(monad, "host_increment",
                                     (monad_i64_function_t)increment,
                                     "increment", &error) == MONAD_OK);
    load_source(monad, identity_source, &result, &error);
    monad_source_result_destroy(result);
    result = NULL;
    assert_current_value(monad, 41, 41, &error);

    injection_begin(0);
    load_source(monad, imported_source, &result, &error);
    size_t allocation_points = injection_end();
    assert(allocation_points > 0);
    assert_current_value(monad, 41, 42, &error);
    monad_source_result_destroy(result);
    result = NULL;
    load_source(monad, identity_source, &result, &error);
    monad_source_result_destroy(result);
    result = NULL;
    assert_current_value(monad, 41, 41, &error);

    size_t first_failure = 1;
    /* Sweep the currently proven compiler-owned allocation prefix. Extend
     * this endpoint as additional OOM paths are made recoverable. */
    size_t last_failure = allocation_points < 1829 ? allocation_points : 1829;
    if (argc == 2) {
        first_failure = (size_t)strtoull(argv[1], NULL, 10);
        last_failure = first_failure;
    }
    for (size_t failure = first_failure; failure <= last_failure; failure++) {
        monad_i64_handle_t *old_handle = NULL;
        assert(monad_find_i64_handle(monad, "call_host", &old_handle,
                                     &error) == MONAD_OK);
        assert(monad_i64_handle_address(old_handle)(41) == 41);

        injection_begin(failure);
        monad_status_t status = monad_load_string(
            monad, "memory://allocation-failure.mon", imported_source,
            &result, &error);
        size_t observed = injection_end();
        assert(observed >= failure);
        if (status == MONAD_OK) {
            if (!result || !monad_source_result_is_valid(result))
                fprintf(stderr,
                        "injected allocation %zu returned MONAD_OK with an invalid source result\n",
                        failure);
            assert(result && monad_source_result_is_valid(result));
            assert(monad_source_result_is_published(result));
        } else {
            if (status != MONAD_ERROR_OUT_OF_MEMORY)
                fprintf(stderr, "unexpected reload status at failure %zu: %s: %s\n",
                        failure, monad_status_name(status),
                        error.message ? error.message : "");
            assert(status == MONAD_ERROR_OUT_OF_MEMORY);
            assert(result == NULL);
        }

        int64_t expected_current = status == MONAD_OK ? 42 : 41;
        assert(monad_i64_handle_address(old_handle)(41) == 41);
        monad_i64_handle_release(old_handle);
        assert_current_value(monad, 41, expected_current, &error);
        monad_source_result_destroy(result);
        result = NULL;
        assert(monad_live_native_image_count(monad) == 1);

        if (status == MONAD_OK) {
            load_source(monad, identity_source, &result, &error);
            monad_source_result_destroy(result);
            result = NULL;
            assert_current_value(monad, 41, 41, &error);
        }
        assert(monad_live_native_image_count(monad) == 1);
    }

    assert(monad_close(monad, &error) == MONAD_OK);
    printf("source analysis allocation failures checked: %zu of %zu\n",
           last_failure, allocation_points);
    return 0;
}
