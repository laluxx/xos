#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned initialization_count;

static void initialize_fixture(void) {
    initialization_count++;
}

static int64_t alpha(int64_t value) { return value + 1; }
static int64_t beta(int64_t value) { return value + 2; }
static int64_t omega(int64_t value) { return value + 3; }

static monad_status_t lookup_and_call(
    monad_module_t *module, const char *name,
    const monad_abi_signature_t *signature,
    int64_t (*expected)(int64_t), int64_t input, int64_t result) {
    monad_error_t error = {0};
    monad_function_t *function = NULL;
    monad_native_address_t address = NULL;
    monad_status_t status = monad_module_find_native(
        module, name, signature, &function, &address, &error);
    if (status != MONAD_OK) return status;
    assert(address == (monad_native_address_t)expected);
    assert(((int64_t (*)(int64_t))address)(input) == result);
    monad_function_release(function);
    return MONAD_OK;
}

int main(void) {
    monad_error_t error = {0};
    const monad_abi_type_t i64_parameter[] = {MONAD_ABI_I64};
    monad_abi_signature_t i64_signature;
    monad_abi_signature_init(
        &i64_signature, MONAD_ABI_I64, i64_parameter, 1);

    const monad_native_export_descriptor_t exports[] = {
        {"alpha", &i64_signature, UINT64_C(0x1111),
         (monad_native_address_t)alpha},
        {"beta", &i64_signature, UINT64_C(0x2222),
         (monad_native_address_t)beta},
        {"omega", &i64_signature, UINT64_C(0x3333),
         (monad_native_address_t)omega},
    };
    monad_module_descriptor_t descriptor;
    monad_module_descriptor_init(&descriptor);
    descriptor.name = "descriptor-regression";
    descriptor.artifact_fingerprint = UINT64_C(0xd15ea5e5);
    descriptor.initialize = initialize_fixture;
    descriptor.exports = exports;
    descriptor.export_count = sizeof(exports) / sizeof(exports[0]);

    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);

    monad_module_t *module = NULL;
    assert(monad_module_bind(
        thread, &descriptor, UINT64_C(0xdeadbeef), &module,
        &error) == MONAD_ERROR_CERTIFICATE_MISMATCH);
    assert(module == NULL && initialization_count == 0);

    monad_module_descriptor_t bad_abi = descriptor;
    bad_abi.abi_version++;
    assert(monad_module_bind(
        thread, &bad_abi, bad_abi.artifact_fingerprint, &module,
        &error) == MONAD_ERROR_ABI_MISMATCH);

    const monad_native_export_descriptor_t unsorted[] = {
        exports[2], exports[0]
    };
    monad_module_descriptor_t bad_order = descriptor;
    bad_order.exports = unsorted;
    bad_order.export_count = sizeof(unsorted) / sizeof(unsorted[0]);
    assert(monad_module_bind(
        thread, &bad_order, bad_order.artifact_fingerprint, &module,
        &error) == MONAD_ERROR_INVALID_ARGUMENT);

    const monad_native_export_descriptor_t duplicate[] = {
        exports[0], exports[0]
    };
    monad_module_descriptor_t bad_duplicate = descriptor;
    bad_duplicate.exports = duplicate;
    bad_duplicate.export_count = sizeof(duplicate) / sizeof(duplicate[0]);
    assert(monad_module_bind(
        thread, &bad_duplicate, bad_duplicate.artifact_fingerprint, &module,
        &error) == MONAD_ERROR_INVALID_ARGUMENT);

    monad_native_export_descriptor_t missing_address = exports[0];
    missing_address.address = NULL;
    monad_module_descriptor_t bad_export = descriptor;
    bad_export.exports = &missing_address;
    bad_export.export_count = 1;
    assert(monad_module_bind(
        thread, &bad_export, bad_export.artifact_fingerprint, &module,
        &error) == MONAD_ERROR_INVALID_ARGUMENT);

    monad_abi_signature_t malformed_signature = i64_signature;
    const monad_abi_type_t bad_parameter[] = {MONAD_ABI_VOID};
    malformed_signature.parameters = bad_parameter;
    monad_native_export_descriptor_t malformed_export = exports[0];
    malformed_export.signature = &malformed_signature;
    bad_export.exports = &malformed_export;
    assert(monad_module_bind(
        thread, &bad_export, bad_export.artifact_fingerprint, &module,
        &error) == MONAD_ERROR_INVALID_ARGUMENT);

    monad_module_t *first = NULL;
    monad_module_t *second = NULL;
    assert(monad_module_bind(
        thread, &descriptor, descriptor.artifact_fingerprint,
        &first, &error) == MONAD_OK);
    assert(monad_module_bind(
        thread, &descriptor, descriptor.artifact_fingerprint,
        &second, &error) == MONAD_OK);
    assert(initialization_count == 1);

    assert(lookup_and_call(first, "alpha", &i64_signature, alpha, 39, 40) == MONAD_OK);
    assert(lookup_and_call(first, "beta", &i64_signature, beta, 40, 42) == MONAD_OK);
    assert(lookup_and_call(first, "omega", &i64_signature, omega, 39, 42) == MONAD_OK);

    monad_function_t *function = NULL;
    monad_native_address_t address = NULL;
    assert(monad_module_find_native(
        first, "missing", &i64_signature, &function, &address,
        &error) == MONAD_ERROR_NOT_FOUND);
    assert(function == NULL && address == NULL);

    monad_abi_signature_t wrong_signature;
    monad_abi_signature_init(&wrong_signature, MONAD_ABI_I64, NULL, 0);
    assert(monad_module_find_native(
        first, "beta", &wrong_signature, &function, &address,
        &error) == MONAD_ERROR_SIGNATURE_MISMATCH);

    assert(monad_module_find_native_certified(
        first, "beta", &i64_signature, UINT64_C(0x9999),
        &function, &address, &error) == MONAD_ERROR_CERTIFICATE_MISMATCH);
    assert(monad_module_find_native_certified(
        first, "beta", &i64_signature, exports[1].qtt_fingerprint,
        &function, &address, &error) == MONAD_OK);
    assert(address == (monad_native_address_t)beta);
    assert(monad_module_unload(first, &error) == MONAD_ERROR_BUSY);
    monad_function_release(function);
    assert(monad_module_unload(first, &error) == MONAD_OK);
    assert(monad_module_unload(second, &error) == MONAD_OK);

    monad_module_t *third = NULL;
    assert(monad_module_bind(
        thread, &descriptor, descriptor.artifact_fingerprint,
        &third, &error) == MONAD_OK);
    assert(initialization_count == 1);
    assert(monad_module_unload(third, &error) == MONAD_OK);

    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);

    runtime = NULL;
    thread = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_module_bind(
        thread, &descriptor, descriptor.artifact_fingerprint,
        &module, &error) == MONAD_OK);
    assert(initialization_count == 2);
    assert(monad_module_unload(module, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);

    puts("module descriptor regressions passed");
    return 0;
}
