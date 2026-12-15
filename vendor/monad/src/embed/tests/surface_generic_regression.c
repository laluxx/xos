#include "../include/monad/monad.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static int64_t add_three(int64_t x) { return x + 3; }
static const monad_abi_type_t i64_param[] = {MONAD_ABI_I64};
static const monad_abi_signature_t i64_sig = {
    sizeof(i64_sig), MONAD_NATIVE_ABI_VERSION, MONAD_ABI_C,
    MONAD_ABI_I64, i64_param, 1
};

int main(void) {
    monad_error_t error = {0};
    monad_t *monad = NULL;
    assert(monad_open(&monad, &error) == MONAD_OK);
    assert(monad_define_i64_function(
        monad, "add-three", add_three, "fixture", &error) == MONAD_OK);

    monad_native_handle_t *handle = NULL;
    assert(monad_find_native_handle(
        monad, "add-three", &i64_sig, &handle, &error) == MONAD_OK);
    monad_native_address_t address = monad_native_handle_address(handle);
    assert(address != NULL);
    assert(((int64_t (*)(int64_t))address)(39) == 42);
    assert(monad_close(monad, &error) == MONAD_ERROR_BUSY);
    monad_native_handle_release(handle);

    monad_read_t *read = NULL;
    assert(monad_read_begin_signature(monad, &i64_sig, &read, &error) == MONAD_OK);
    address = NULL;
    assert(monad_read_find_native(read, "add-three", &address, &error) == MONAD_OK);
    assert(((int64_t (*)(int64_t))address)(39) == 42);
    assert(monad_read_generation(read) != 0);
    monad_read_end(read);

    assert(monad_close(monad, &error) == MONAD_OK);
    puts("generic surface regressions passed");
    return 0;
}
