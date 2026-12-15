/*
:TEST-ID tests.embedding.native-call.nullary-void-export
:TEST-CONTEXT dec.embedding.performance-contract
:TEST-PURPOSE Prove a void -> Int export publishes certified and calls unboxed.
:TEST-ATOM atom.embedding.45.native-call.nullary-void-export
:TEST-EXPECT nullary definition verifies, publishes, and the host calls the
  exact int64_t (*)(void) machine address with no wrapper in between.
:TEST-MENU-PATH embedding/branches/native-call/atom.embedding.45.native-call.nullary-void-export
*/
#include <monad/monad.h>
#include <monad/embed.h>

#include <assert.h>
#include <stdio.h>

int main(void) {
    monad_t *monad = NULL;
    monad_error_t error = {0};
    assert(monad_open(&monad, &error) == MONAD_OK);
    monad_source_result_t *result = NULL;
    assert(monad_load_string(
        monad, "memory://nullary.mon",
        "define seven :: Int\n  (lambda () 7)\n",
        &result, &error) == MONAD_OK);
    if (!monad_source_result_is_valid(result))
        for (size_t i = 0;
             i < monad_source_result_diagnostic_count(result); i++)
            fprintf(stderr, "%s: %s\n",
                    monad_source_result_diagnostic_code(result, i),
                    monad_source_result_diagnostic_message(result, i));
    assert(monad_source_result_is_published(result));
    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, MONAD_ABI_I64, NULL, 0);
    monad_read_t *read = NULL;
    assert(monad_read_begin_signature(
        monad, &signature, &read, &error) == MONAD_OK);
    monad_native_address_t address = NULL;
    assert(monad_read_find_native(read, "seven", &address, &error)
           == MONAD_OK);
    int64_t (*seven)(void) = (int64_t (*)(void))address;
    assert(seven && seven() == 7);
    monad_read_end(read);
    monad_source_result_destroy(result);
    assert(monad_close(monad, &error) == MONAD_OK);
    puts("nullary void export certified and called unboxed");
    return 0;
}
