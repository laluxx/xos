/*
:TEST-ID tests.embedding.executable-source.native-string
:TEST-CONTEXT dec.embedding.executable-source
:TEST-PURPOSE Prove a checked Monad string becomes a direct native C call.
:TEST-ATOM atom.embedding.38.executable-source.native-string
:TEST-EXPECT valid source publishes atomically; invalid replacement preserves old code
:TEST-MENU-PATH embedding/branches/executable-source/atom.embedding.38.executable-source.native-string
*/
#include <monad/monad.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    monad_t *monad = NULL;
    monad_error_t error = {0};
    monad_source_result_t *result = NULL;
    monad_i64_function_t increment = NULL;

    assert(monad_open(&monad, &error) == MONAD_OK);
    monad_status_t load_status = monad_load_string(
        monad, "memory://increment.mon",
        "define increment :: Int -> Int\n"
        "  value -> value + 1\n",
        &result, &error);
    if (load_status != MONAD_OK)
        fprintf(stderr, "load failed: %s\n", error.message);
    assert(load_status == MONAD_OK);
    if (!monad_source_result_is_valid(result))
        for (size_t i = 0; i < monad_source_result_diagnostic_count(result); i++)
            fprintf(stderr, "%s: %s\n",
                    monad_source_result_diagnostic_code(result, i),
                    monad_source_result_diagnostic_message(result, i));
    assert(monad_source_result_is_valid(result));
    assert(monad_source_result_is_published(result));
    assert(monad_source_result_native_export_count(result) == 1);
    const monad_source_native_export_t *exported =
        monad_source_result_native_export_at(result, 0);
    assert(exported != NULL);
    assert(strcmp(exported->name, "increment") == 0);
    assert(exported->signature.calling_convention == MONAD_ABI_C);
    assert(exported->signature.result == MONAD_ABI_I64);
    assert(exported->signature.parameter_count == 1);
    assert(exported->signature.parameters[0] == MONAD_ABI_I64);
    assert(exported->qtt_certificate_fingerprint != 0);
    monad_source_result_destroy(result);

    assert(monad_find_i64_function(
        monad, "increment", &increment, &error) == MONAD_OK);
    assert(increment(41) == 42);

    result = NULL;
    assert(monad_load_string(
        monad, "memory://broken.mon",
        "[1 \"two\"]\n",
        &result, &error) == MONAD_OK);
    assert(!monad_source_result_is_valid(result));
    assert(!monad_source_result_is_published(result));
    assert(monad_source_result_native_export_count(result) == 0);
    monad_source_result_destroy(result);
    assert(increment(9) == 10);

    assert(monad_close(monad, &error) == MONAD_OK);
    puts("Monad source string compiled to a direct native call");
    return 0;
}
