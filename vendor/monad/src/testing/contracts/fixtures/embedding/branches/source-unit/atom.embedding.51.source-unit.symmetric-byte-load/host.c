#define _POSIX_C_SOURCE 200809L
/*
:TEST-ID tests.embedding.source-unit.symmetric-byte-load
:TEST-CONTEXT dec.embedding.executable-source
:TEST-PURPOSE Verify byte, string, and file loads share exact-byte publication semantics.
:TEST-ATOM atom.embedding.51.source-unit.symmetric-byte-load
:TEST-EXPECT Exact source bounds, consistent failed-output state, file equivalence, and rollback
:TEST-MENU-PATH embedding/branches/source-unit/atom.embedding.51.source-unit.symmetric-byte-load
*/
#include <monad/monad.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static monad_source_result_t *load_ok(
    monad_t *monad, const char *name, const char *source) {
    monad_source_result_t *result = NULL;
    monad_error_t error = {0};
    assert(monad_load_string(monad, name, source, &result, &error) == MONAD_OK);
    assert(result && monad_source_result_is_valid(result));
    assert(monad_source_result_is_published(result));
    return result;
}

static void write_bytes(const char *path, const void *bytes, size_t count) {
    FILE *file = fopen(path, "wb");
    assert(file);
    assert(fwrite(bytes, 1, count, file) == count);
    assert(fclose(file) == 0);
}

static int64_t find_and_call(monad_t *monad, const char *name, int64_t input) {
    monad_i64_function_t function = NULL;
    monad_error_t error = {0};
    assert(monad_find_i64_function(monad, name, &function, &error) == MONAD_OK);
    assert(function);
    return function(input);
}

int main(void) {
    monad_t *monad = NULL;
    monad_error_t error = {0};
    monad_source_result_t *result = NULL;
    assert(monad_open(&monad, &error) == MONAD_OK);

    result = (monad_source_result_t *)(uintptr_t)1;
    assert(monad_load_string(monad, "memory://null-string.mon", NULL,
                             &result, &error) == MONAD_ERROR_INVALID_ARGUMENT);
    assert(result == NULL);
    result = (monad_source_result_t *)(uintptr_t)1;
    assert(monad_prepare_string(monad, "memory://null-prepare.mon", NULL,
                                &result, &error) == MONAD_ERROR_INVALID_ARGUMENT);
    assert(result == NULL);

    static const char exact_source[] =
        "define byte_view :: Int -> Int\n"
        "  value -> value + 1\n"
        "this suffix is outside byte_count and must not be parsed\n";
    static const char exact_prefix[] =
        "define byte_view :: Int -> Int\n"
        "  value -> value + 1\n";
    result = NULL;
    assert(monad_load_source(
        monad, "memory://exact-byte-view.mon", exact_source,
        sizeof(exact_prefix) - 1, &result, &error) == MONAD_OK);
    assert(result && monad_source_result_is_valid(result));
    assert(monad_source_result_is_published(result));
    monad_source_result_destroy(result);
    assert(find_and_call(monad, "byte_view", 41) == 42);

    static const char broken_replacement[] = "[1 \"two\"]\n";
    result = NULL;
    assert(monad_load_source(
        monad, "memory://exact-byte-view.mon", broken_replacement,
        sizeof(broken_replacement) - 1, &result, &error) == MONAD_OK);
    assert(result && !monad_source_result_is_valid(result));
    assert(!monad_source_result_is_published(result));
    monad_source_result_destroy(result);
    assert(find_and_call(monad, "byte_view", 9) == 10);

    static const char string_source[] =
        "define string_view :: Int -> Int\n"
        "  value -> value + 2\n";
    result = load_ok(monad, "memory://string-view.mon", string_source);
    monad_source_result_destroy(result);
    assert(find_and_call(monad, "string_view", 40) == 42);

    char path[] = "/tmp/monad-cycle51-load-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    assert(close(fd) == 0);
    static const char file_source[] =
        "define file_view :: Int -> Int\n"
        "  value -> value + 3\n";
    write_bytes(path, file_source, sizeof(file_source) - 1);
    result = NULL;
    assert(monad_prepare_file(monad, path, &result, &error) == MONAD_OK);
    assert(result && monad_source_result_is_valid(result));
    assert(!monad_source_result_is_published(result));
    monad_source_result_destroy(result);

    result = NULL;
    assert(monad_load_file(monad, path, &result, &error) == MONAD_OK);
    assert(result && monad_source_result_is_valid(result));
    assert(monad_source_result_is_published(result));
    monad_source_result_destroy(result);
    assert(find_and_call(monad, "file_view", 39) == 42);

    write_bytes(path, broken_replacement, sizeof(broken_replacement) - 1);
    result = NULL;
    assert(monad_load_file(monad, path, &result, &error) == MONAD_OK);
    assert(result && !monad_source_result_is_valid(result));
    assert(!monad_source_result_is_published(result));
    monad_source_result_destroy(result);
    assert(find_and_call(monad, "file_view", 8) == 11);
    assert(unlink(path) == 0);

    static const char embedded_nul[] =
        "define truncated :: Int -> Int\n  value -> value + 1\n\0ignored";
    result = (monad_source_result_t *)(uintptr_t)1;
    assert(monad_load_source(
        monad, "memory://embedded-nul.mon", embedded_nul,
        sizeof(embedded_nul) - 1, &result, &error) ==
        MONAD_ERROR_INVALID_ARGUMENT);
    assert(result == NULL);

    assert(monad_close(monad, &error) == MONAD_OK);
    puts("Cycle 51 exact-byte, string, file, and rollback contracts PASS");
    return 0;
}
