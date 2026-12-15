/*
:TEST-ID tests.embedding.live-source.atomic-redefinition
:TEST-CONTEXT dec.embedding.live-image
:TEST-PURPOSE Prove source reload replaces a complete native generation.
:TEST-ATOM atom.embedding.39.live-source.atomic-redefinition
:TEST-EXPECT additions and replacements publish together; removed exports disappear while retained imports stay callable
:TEST-MENU-PATH embedding/branches/live-source/atom.embedding.39.live-source.atomic-redefinition
*/
#include <monad/monad.h>

#include <assert.h>
#include <stdio.h>

static void load(monad_t *monad, const char *name, const char *source) {
    monad_error_t error = {0};
    monad_source_result_t *result = NULL;
    monad_status_t status = monad_load_string(monad, name, source, &result, &error);
    if (status != MONAD_OK) fprintf(stderr, "%s: %s\n", name, error.message);
    assert(status == MONAD_OK);
    if (!monad_source_result_is_valid(result))
        for (size_t i = 0; i < monad_source_result_diagnostic_count(result); i++)
            fprintf(stderr, "%s: %s\n",
                    monad_source_result_diagnostic_code(result, i),
                    monad_source_result_diagnostic_message(result, i));
    assert(monad_source_result_is_valid(result));
    assert(monad_source_result_is_published(result));
    monad_source_result_destroy(result);
}

int main(void) {
    monad_t *monad = NULL;
    monad_error_t error = {0};
    monad_i64_handle_t *left_a = NULL, *right_a = NULL;
    monad_i64_handle_t *left_b = NULL, *right_b = NULL;
    monad_i64_handle_t *left_c = NULL;
    assert(monad_open(&monad, &error) == MONAD_OK);

    load(monad, "memory://generation.mon",
         "define left :: Int -> Int\n  value -> value + 1\n"
         "define right :: Int -> Int\n  value -> value + 10\n");
    assert(monad_find_i64_handle(monad, "left", &left_a, &error) == MONAD_OK);
    assert(monad_find_i64_handle(monad, "right", &right_a, &error) == MONAD_OK);
    monad_i64_function_t call_left_a = monad_i64_handle_address(left_a);
    monad_i64_function_t call_right_a = monad_i64_handle_address(right_a);
    assert(call_left_a(1) == 2 && call_right_a(1) == 11);

    load(monad, "memory://generation.mon",
         "define left :: Int -> Int\n  value -> value + 100\n"
         "define right :: Int -> Int\n  value -> value + 1000\n");
    assert(monad_find_i64_handle(monad, "left", &left_b, &error) == MONAD_OK);
    assert(monad_find_i64_handle(monad, "right", &right_b, &error) == MONAD_OK);
    monad_i64_function_t call_left_b = monad_i64_handle_address(left_b);
    monad_i64_function_t call_right_b = monad_i64_handle_address(right_b);
    assert(call_left_b(1) == 101 && call_right_b(1) == 1001);
    assert(call_left_a(1) == 2 && call_right_a(1) == 11);
    monad_native_handle_release((monad_native_handle_t *)left_a);
    monad_native_handle_release((monad_native_handle_t *)right_a);
    assert(monad_live_native_image_count(monad) == 1);

    /* The next source generation removes right. New lookups must no longer
     * discover it, while the previously retained import keeps its code alive. */
    load(monad, "memory://generation.mon",
         "define left :: Int -> Int\n  value -> value + 200\n");
    assert(monad_find_i64_handle(monad, "left", &left_c, &error) == MONAD_OK);
    monad_i64_function_t call_left_c = monad_i64_handle_address(left_c);
    assert(call_left_c(1) == 201);
    monad_i64_handle_t *removed = NULL;
    assert(monad_find_i64_handle(monad, "right", &removed, &error) ==
           MONAD_ERROR_NOT_FOUND);
    assert(removed == NULL);
    assert(call_left_b(1) == 101 && call_right_b(1) == 1001);
    assert(monad_live_native_image_count(monad) == 2);

    monad_source_result_t *rejected = NULL;
    assert(monad_load_string(
        monad, "memory://generation.mon",
        "define left :: Int -> Int\n  value -> value + 7\n"
        "[1 \"two\"]\n",
        &rejected, &error) == MONAD_OK);
    assert(!monad_source_result_is_valid(rejected));
    assert(!monad_source_result_is_published(rejected));
    monad_source_result_destroy(rejected);
    assert(call_left_c(1) == 201 && call_right_b(1) == 1001);

    /* An empty native export set removes the remaining live binding. */
    load(monad, "memory://generation.mon", "");
    monad_i64_handle_t *removed_left = NULL;
    assert(monad_find_i64_handle(monad, "left", &removed_left, &error) ==
           MONAD_ERROR_NOT_FOUND);
    assert(removed_left == NULL);
    assert(call_left_c(1) == 201);
    monad_native_handle_release((monad_native_handle_t *)left_b);
    monad_native_handle_release((monad_native_handle_t *)right_b);
    assert(monad_live_native_image_count(monad) == 1);
    monad_native_handle_release((monad_native_handle_t *)left_c);
    assert(monad_live_native_image_count(monad) == 0);

    assert(monad_close(monad, &error) == MONAD_OK);
    puts("native source generation reconciled atomically");
    return 0;
}
