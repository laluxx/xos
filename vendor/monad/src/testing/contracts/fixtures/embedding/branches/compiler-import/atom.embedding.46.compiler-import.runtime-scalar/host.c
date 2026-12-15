/*
:TEST-ID tests.embedding.compiler-import.runtime-scalar
:TEST-CONTEXT todo.embedding.compiler-imports
:TEST-PURPOSE Prove source calls a registered closed scalar host import directly.
:TEST-ATOM atom.embedding.46.compiler-import.runtime-scalar
:TEST-EXPECT typed host import compiles, publishes, and runs without dynamic boxing
:TEST-MENU-PATH embedding/branches/compiler-import/atom.embedding.46.compiler-import.runtime-scalar
*/
#include <monad/monad.h>

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static int64_t host_increment(int64_t value) { return value + 1; }

int main(void) {
    monad_t *monad = NULL;
    monad_error_t error = {0};
    monad_source_result_t *result = NULL;
    monad_native_registration_t *host_registration = NULL;
    monad_i64_handle_t *call_handle = NULL;
    monad_i64_function_t call_host = NULL;

    assert(monad_open(&monad, &error) == MONAD_OK);
    const monad_abi_type_t parameter = MONAD_ABI_I64;
    monad_abi_signature_t host_signature;
    monad_abi_signature_init(
        &host_signature, MONAD_ABI_I64, &parameter, 1);
    assert(monad_runtime_register_native(
        monad_thread_handle(monad), "host_increment", &host_signature,
        (monad_native_address_t)host_increment,
        "Increment one scalar in the host ABI.", &host_registration,
        &error) == MONAD_OK);
    monad_status_t status = monad_load_string(
        monad, "memory://host-import.mon",
        "define call_host :: Int -> Int\n"
        "  value -> host_increment value\n",
        &result, &error);
    if (status != MONAD_OK)
        fprintf(stderr, "source load failed: %s\n", error.message);
    assert(status == MONAD_OK);
    if (result && !monad_source_result_is_valid(result))
        for (size_t i = 0; i < monad_source_result_diagnostic_count(result); i++)
            fprintf(stderr, "%s: %s\n",
                    monad_source_result_diagnostic_code(result, i),
                    monad_source_result_diagnostic_message(result, i));
    assert(result && monad_source_result_is_valid(result));
    assert(monad_source_result_is_published(result));
    assert(monad_source_result_native_export_count(result) == 1);
    const monad_source_native_export_t *exported =
        monad_source_result_native_export_at(result, 0);
    assert(exported && strcmp(exported->name, "call_host") == 0);
    assert(exported->signature.calling_convention == MONAD_ABI_C);
    assert(exported->signature.result == MONAD_ABI_I64);
    assert(exported->signature.parameter_count == 1);
    assert(exported->signature.parameters[0] == MONAD_ABI_I64);
    assert(exported->qtt_certificate_fingerprint != 0);
    assert(monad_find_i64_handle(monad, "call_host", &call_handle, &error)
           == MONAD_OK);
    call_host = monad_i64_handle_address(call_handle);
    /* The compiled image owns a resolved import handle. Retiring the host
     * registration removes future lookup but must leave this call executable. */
    assert(monad_native_registration_release(host_registration, &error)
           == MONAD_ERROR_BUSY);
    assert(call_host(41) == 42);
    monad_i64_handle_release(call_handle);
    monad_source_result_destroy(result);
    monad_source_result_t *empty = NULL;
    assert(monad_load_string(
        monad, "memory://host-import.mon", "", &empty, &error) == MONAD_OK);
    assert(empty && monad_source_result_is_valid(empty));
    monad_source_result_destroy(empty);
    assert(monad_native_registration_release(host_registration, &error)
           == MONAD_OK);
    assert(monad_close(monad, &error) == MONAD_OK);
    puts("Monad source called registered scalar host import directly");
    return 0;
}
