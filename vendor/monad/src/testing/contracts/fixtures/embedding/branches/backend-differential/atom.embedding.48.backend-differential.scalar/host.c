/*
:TEST-ID tests.embedding.backend-differential.scalar
:TEST-TIER regression
:TEST-STATUS active-2026-10-06
:TEST-EMBEDDING-ATOM atom.embedding.48.backend-differential.scalar
:TEST-QUALITY integration
:TEST-SUBSET native-call
:TEST-CATEGORY 02-certified-native
:TEST-SECTION embedding
:TEST-CONTEXT TODO.org::work-native-abi-widening-gate
:TEST-PURPOSE Compare real object-file and ORC outputs from the same certified source.
:TEST-ATOM batch object -> shared object -> direct calls == ORC-certified direct calls
:TEST-EXPECT exact ABI certificates and equal scalar results for every tested argument
:TEST-MENU branches/backend-differential/atom.embedding.48.backend-differential.scalar
:TEST-MENU-PATH embedding/branches/backend-differential/atom.embedding.48.backend-differential.scalar
:TEST-ATOM-LEAF atom.embedding.48.backend-differential.scalar
:TEST-CLI-TARGET embedding branches backend-differential
*/
#include <monad/monad.h>

#include <assert.h>
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Batch object code carries the CLI live-debug safe point. These pure scalar
 * bodies do not use REPL control state, so provide its documented no-op host
 * implementation while testing the embedding-generated ORC image. */
void __monad_live_checkpoint(void) {}
void __monad_live_register_source(const char *path) { (void)path; }
void __monad_live_register_include(const char *path, int system) {
    (void)path; (void)system;
}
void __monad_live_register_global(const char *name, const char *symbol,
                                  const char *type, const void *address) {
    (void)name; (void)symbol; (void)type; (void)address;
}
void __monad_live_register_function(const char *name, const char *symbol,
                                    const char *scheme, const void *address,
                                    int closure_abi) {
    (void)name; (void)symbol; (void)scheme; (void)address; (void)closure_abi;
}
void __monad_live_start(void) {}
void __monad_live_stop(void) {}
void __init_Data_Relation(void) {}
void __init_Function(void) {}
void __init_Numeric(void) {}
void __init_Sequence(void) {}

static void *load_function(void *object, const char *name, size_t size) {
    void *symbol = dlsym(object, name);
    assert(symbol);
    assert(size == sizeof(symbol));
    return symbol;
}

static void assert_signature(const monad_source_native_export_t *exported,
                             const char *name, monad_abi_type_t result,
                             const monad_abi_type_t *parameters,
                             size_t parameter_count) {
    assert(exported);
    assert(strcmp(exported->name, name) == 0);
    assert(exported->qtt_certificate_fingerprint != 0);
    assert(exported->signature.calling_convention == MONAD_ABI_C);
    assert(exported->signature.result == result);
    assert(exported->signature.parameter_count == parameter_count);
    for (size_t i = 0; i < parameter_count; i++)
        assert(exported->signature.parameters[i] == parameters[i]);
}

static monad_native_address_t find_native(
    monad_t *monad, const char *name, monad_abi_type_t result,
    const monad_abi_type_t *parameters, size_t parameter_count) {
    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, result, parameters, parameter_count);
    monad_native_handle_t *handle = NULL;
    monad_error_t error = {0};
    assert(monad_find_native_handle(monad, name, &signature, &handle, &error) ==
           MONAD_OK);
    monad_native_address_t address = monad_native_handle_address(handle);
    monad_native_handle_release(handle);
    return address;
}

static const monad_source_native_export_t *find_export(
    const monad_source_result_t *source, const char *name) {
    for (size_t i = 0; i < monad_source_result_native_export_count(source); i++) {
        const monad_source_native_export_t *entry =
            monad_source_result_native_export_at(source, i);
        if (entry && strcmp(entry->name, name) == 0) return entry;
    }
    return NULL;
}

#define CHECK_IDENTITY(object_handle, monad, source, tag, ctype, abi, samples) \
    do { \
        const char *name = "dual_" #tag; \
        const monad_abi_type_t parameters[] = {abi}; \
        assert_signature(find_export(source, name), name, abi, parameters, 1); \
        ctype (*object_function)(ctype) = NULL; \
        ctype (*orc_function)(ctype) = NULL; \
        char object_name[64]; \
        int object_name_size = snprintf(object_name, sizeof(object_name), \
                                        "Main__%s", name); \
        assert(object_name_size > 0 && (size_t)object_name_size < \
               sizeof(object_name)); \
        void *symbol = load_function(object_handle, object_name, \
                                     sizeof(object_function)); \
        memcpy(&object_function, &symbol, sizeof(object_function)); \
        monad_native_address_t address = find_native( \
            monad, name, abi, parameters, 1); \
        memcpy(&orc_function, &address, sizeof(orc_function)); \
        assert(object_function && orc_function); \
        const ctype *values = samples; \
        for (size_t i = 0; i < sizeof(samples) / sizeof((samples)[0]); i++) \
            assert(object_function(values[i]) == orc_function(values[i])); \
    } while (0)

int main(int argc, char **argv) {
    assert(argc == 3);
    void *object = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!object) fprintf(stderr, "dlopen: %s\n", dlerror());
    assert(object);

    monad_t *monad = NULL;
    monad_error_t error = {0};
    monad_source_result_t *source = NULL;
    assert(monad_open(&monad, &error) == MONAD_OK);
    monad_status_t status = monad_load_file(monad, argv[2], &source, &error);
    if (status != MONAD_OK) fprintf(stderr, "load: %s\n", error.message);
    assert(status == MONAD_OK);
    if (!monad_source_result_is_valid(source))
        for (size_t i = 0; i < monad_source_result_diagnostic_count(source); i++)
            fprintf(stderr, "%s: %s\n",
                    monad_source_result_diagnostic_code(source, i),
                    monad_source_result_diagnostic_message(source, i));
    assert(monad_source_result_is_valid(source));
    assert(monad_source_result_is_published(source));
    assert(monad_source_result_native_export_count(source) == 10);
    const int8_t i8[] = {INT8_MIN, -1, 0, INT8_MAX};
    const uint8_t u8[] = {0, 1, 127, UINT8_MAX};
    const int16_t i16[] = {INT16_MIN, -1, 0, INT16_MAX};
    const uint16_t u16[] = {0, 1, 32767, UINT16_MAX};
    const int32_t i32[] = {INT32_MIN, -1, 0, INT32_MAX};
    const uint32_t u32[] = {0, 1, INT32_MAX, UINT32_MAX};
    const int64_t i64[] = {INT64_MIN, -1, 0, 1, INT64_MAX};
    const uint64_t u64[] = {0, 1, INT64_MAX, UINT64_MAX};
    const float f32[] = {-1000.5f, -0.0f, 0.0f, 0.5f, 1000.25f};
    const double f64[] = {-1.0e100, -0.0, 0.0, 0.5, 1.0e100};
    CHECK_IDENTITY(object, monad, source, i8, int8_t, MONAD_ABI_I8, i8);
    CHECK_IDENTITY(object, monad, source, u8, uint8_t, MONAD_ABI_U8, u8);
    CHECK_IDENTITY(object, monad, source, i16, int16_t, MONAD_ABI_I16, i16);
    CHECK_IDENTITY(object, monad, source, u16, uint16_t, MONAD_ABI_U16, u16);
    CHECK_IDENTITY(object, monad, source, i32, int32_t, MONAD_ABI_I32, i32);
    CHECK_IDENTITY(object, monad, source, u32, uint32_t, MONAD_ABI_U32, u32);
    CHECK_IDENTITY(object, monad, source, i64, int64_t, MONAD_ABI_I64, i64);
    CHECK_IDENTITY(object, monad, source, u64, uint64_t, MONAD_ABI_U64, u64);
    CHECK_IDENTITY(object, monad, source, f32, float, MONAD_ABI_F32, f32);
    CHECK_IDENTITY(object, monad, source, f64, double, MONAD_ABI_F64, f64);

    monad_source_result_destroy(source);
    assert(monad_close(monad, &error) == MONAD_OK);
    assert(dlclose(object) == 0);
    puts("all ten scalar object-file and ORC ABI/results agree");
    return 0;
}
