#include "../include/monad/embed.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static int64_t old_inc(int64_t x) { return x + 1; }
static int64_t new_inc(int64_t x) { return x + 2; }
static const monad_abi_type_t i64_param[] = {MONAD_ABI_I64};
static const monad_abi_signature_t i64_sig = {
    sizeof(i64_sig), MONAD_NATIVE_ABI_VERSION, MONAD_ABI_C,
    MONAD_ABI_I64, i64_param, 1
};

int main(void) {
    monad_error_t error = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    monad_thread_t *thread = NULL;
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);

    monad_native_registration_t *registration = NULL;
    assert(monad_runtime_register_native(
        thread, "inc", &i64_sig, (monad_native_address_t)old_inc,
        "old", &registration, &error) == MONAD_OK);

    monad_native_import_t *frozen = NULL;
    monad_native_address_t address = NULL;
    assert(monad_runtime_resolve_native(
        thread, "inc", &i64_sig, &frozen, &address, &error) == MONAD_OK);
    assert(address == (monad_native_address_t)old_inc);
    assert(monad_native_import_address(frozen) == address);

    assert(monad_native_registration_redefine(
        registration, &i64_sig, (monad_native_address_t)new_inc,
        "new", &error) == MONAD_OK);
    assert(monad_native_import_address(frozen) == (monad_native_address_t)old_inc);
    assert(((int64_t (*)(int64_t))monad_native_import_address(frozen))(40) == 41);

    const monad_native_export_descriptor_t exports[] = {{
        "certified", &i64_sig, UINT64_C(0xabcddcba),
        (monad_native_address_t)old_inc
    }};
    const monad_module_descriptor_t descriptor = {
        sizeof(descriptor), MONAD_MODULE_ABI_VERSION, "runtime-regression",
        UINT64_C(0x12345678), NULL, exports, 1
    };
    monad_module_t *module = NULL;
    assert(monad_module_bind(
        thread, &descriptor, descriptor.artifact_fingerprint,
        &module, &error) == MONAD_OK);
    monad_function_t *function = NULL;
    address = NULL;
    assert(monad_module_find_native_certified(
        module, "certified", &i64_sig, UINT64_C(0xfeed),
        &function, &address, &error) == MONAD_ERROR_CERTIFICATE_MISMATCH);
    assert(function == NULL && address == NULL);
    assert(monad_module_find_native_certified(
        module, "certified", &i64_sig, exports[0].qtt_fingerprint,
        &function, &address, &error) == MONAD_OK);
    assert(address == (monad_native_address_t)old_inc);
    monad_function_release(function);
    assert(monad_module_unload(module, &error) == MONAD_OK);

    monad_native_import_release(frozen);
    assert(monad_native_registration_release(registration, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    puts("embedding runtime regressions passed");
    return 0;
}
