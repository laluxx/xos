#include <monad/monad.h>
#include "../surface_internal.h"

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

#define TRACKED_POINTER_CAPACITY 65536
static void *tracked_pointers[TRACKED_POINTER_CAPACITY];
static size_t tracked_count;
static size_t fail_at;
static size_t allocation_attempts;
static bool measuring_allocations;

static bool should_fail(void) {
    if (!measuring_allocations) return false;
    allocation_attempts++;
    return fail_at && allocation_attempts == fail_at;
}

static void track_pointer(void *pointer) {
    if (!pointer) return;
    assert(tracked_count < TRACKED_POINTER_CAPACITY);
    tracked_pointers[tracked_count++] = pointer;
}

static void untrack_pointer(void *pointer) {
    if (!pointer) return;
    for (size_t i = 0; i < tracked_count; i++) {
        if (tracked_pointers[i] == pointer) {
            tracked_pointers[i] = tracked_pointers[--tracked_count];
            return;
        }
    }
}

void *__wrap_malloc(size_t size) {
    if (should_fail()) return NULL;
    void *pointer = __real_malloc(size);
    track_pointer(pointer);
    return pointer;
}

void *__wrap_calloc(size_t count, size_t size) {
    if (should_fail()) return NULL;
    void *pointer = __real_calloc(count, size);
    track_pointer(pointer);
    return pointer;
}

void *__wrap_realloc(void *pointer, size_t size) {
    if (should_fail()) return NULL;
    void *grown = __real_realloc(pointer, size);
    if (grown && pointer) {
        untrack_pointer(pointer);
        track_pointer(grown);
    } else if (grown) {
        track_pointer(grown);
    }
    return grown;
}

void __wrap_free(void *pointer) {
    untrack_pointer(pointer);
    __real_free(pointer);
}

static size_t live_allocations(void) {
    return tracked_count;
}

static void begin_failure_at(size_t allocation) {
    allocation_attempts = 0;
    fail_at = allocation;
    measuring_allocations = true;
}

static size_t end_failure_sweep(void) {
    size_t attempts = allocation_attempts;
    measuring_allocations = false;
    fail_at = 0;
    allocation_attempts = 0;
    return attempts;
}

static int64_t increment(int64_t value) { return value + 1; }

static monad_status_t allocation_probe_procedure(
    monad_object_space_t *space, size_t argc, monad_value_t *const *argv,
    monad_value_t **result, void *context, monad_error_t *error) {
    (void)argc;
    (void)argv;
    (void)context;
    (void)error;
    *result = monad_value_nil(space);
    return MONAD_OK;
}

static monad_t *open_host_with_increment(void) {
    monad_t *host = NULL;
    monad_error_t error = {0};
    assert(monad_open(&host, &error) == MONAD_OK);
    assert(host);
    assert(monad_define_i64_function(
        host, "increment", increment, "increment", &error) == MONAD_OK);
    return host;
}

static monad_t *open_host(void) {
    monad_t *host = NULL;
    monad_error_t error = {0};
    assert(monad_open(&host, &error) == MONAD_OK);
    assert(host);
    return host;
}

static void sweep_open_failures(void) {
    size_t baseline = live_allocations();
    monad_t *host = NULL;
    monad_error_t error = {0};
    begin_failure_at(0);
    assert(monad_open(&host, &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0 && host);
    assert(monad_close(host, &error) == MONAD_OK);
    assert(live_allocations() == baseline);

    for (size_t i = 1; i <= attempts; i++) {
        host = (monad_t *)(uintptr_t)1;
        begin_failure_at(i);
        monad_status_t status = monad_open(&host, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(host == NULL);
        assert(live_allocations() == baseline);
    }
}

static void sweep_handle_failures(void) {
    monad_t *host = open_host_with_increment();
    monad_error_t error = {0};
    size_t baseline = live_allocations();
    monad_i64_handle_t *handle = NULL;
    begin_failure_at(0);
    assert(monad_find_i64_handle(host, "increment", &handle, &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(handle && monad_i64_handle_address(handle)(41) == 42);
    monad_i64_handle_release(handle);
    assert(live_allocations() == baseline);

    for (size_t i = 1; i <= attempts; i++) {
        handle = (monad_i64_handle_t *)(uintptr_t)1;
        begin_failure_at(i);
        monad_status_t status =
            monad_find_i64_handle(host, "increment", &handle, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(handle == NULL);
        if (live_allocations() != baseline)
            fprintf(stderr, "handle failure at %zu leaked: live=%zu baseline=%zu\n",
                    i, live_allocations(), baseline);
        assert(live_allocations() == baseline);
        monad_i64_handle_t *usable = NULL;
        assert(monad_find_i64_handle(host, "increment", &usable,
                                     &error) == MONAD_OK);
        assert(monad_i64_handle_address(usable)(8) == 9);
        monad_i64_handle_release(usable);
    }
    assert(monad_close(host, &error) == MONAD_OK);
}

static void sweep_registration_failures(void) {
    monad_error_t error = {0};
    size_t outer_baseline = live_allocations();
    monad_t *host = open_host();
    begin_failure_at(0);
    assert(monad_define_i64_function(
        host, "new_binding", increment, "new binding", &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0);
    assert(monad_close(host, &error) == MONAD_OK);
    assert(live_allocations() == outer_baseline);

    for (size_t i = 1; i <= attempts; i++) {
        host = open_host();
        begin_failure_at(i);
        monad_status_t status = monad_define_i64_function(
            host, "new_binding", increment, "new binding", &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        monad_i64_function_t function = NULL;
        assert(monad_find_i64_function(host, "new_binding", &function,
                                       &error) == MONAD_ERROR_NOT_FOUND);
        assert(function == NULL);
        assert(monad_close(host, &error) == MONAD_OK);
        assert(live_allocations() == outer_baseline);
    }
}

static void define_registry_growth_binding(monad_t *host, size_t index,
                                           monad_error_t *error) {
    char name[48];
    int length = snprintf(name, sizeof(name), "registry-growth-%zu", index);
    assert(length > 0 && (size_t)length < sizeof(name));
    assert(monad_define_i64_function(host, name, increment, name, error) ==
           MONAD_OK);
}

static void sweep_registry_index_growth_failures(void) {
    monad_error_t error = {0};
    size_t outer_baseline = live_allocations();
    monad_t *host = open_host_with_increment();

    /* One existing function plus eleven bindings fills the initial 16-slot
       index to its 75% growth boundary. */
    for (size_t i = 0; i < 11; i++)
        define_registry_growth_binding(host, i, &error);
    size_t populated_baseline = live_allocations();
    begin_failure_at(0);
    define_registry_growth_binding(host, 11, &error);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0);
    assert(monad_close(host, &error) == MONAD_OK);
    assert(live_allocations() == outer_baseline);

    for (size_t fail = 1; fail <= attempts; fail++) {
        host = open_host_with_increment();
        for (size_t i = 0; i < 11; i++)
            define_registry_growth_binding(host, i, &error);
        populated_baseline = live_allocations();
        begin_failure_at(fail);
        monad_status_t status = monad_define_i64_function(
            host, "registry-growth-11", increment, "registry growth", &error);
        size_t observed = end_failure_sweep();
        assert(observed >= fail);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(live_allocations() == populated_baseline);

        monad_i64_function_t function = NULL;
        assert(monad_find_i64_function(host, "registry-growth-11", &function,
                                       &error) == MONAD_ERROR_NOT_FOUND);
        assert(function == NULL);
        assert(monad_find_i64_function(host, "registry-growth-10", &function,
                                       &error) == MONAD_OK);
        assert(function && function(41) == 42);
        assert(monad_define_i64_function(
            host, "registry-growth-11", increment, "recovery", &error) ==
            MONAD_OK);
        assert(monad_find_i64_function(host, "registry-growth-11", &function,
                                       &error) == MONAD_OK);
        assert(function && function(8) == 9);
        assert(monad_close(host, &error) == MONAD_OK);
        assert(live_allocations() == outer_baseline);
    }
}

static void sweep_read_snapshot_failures(void) {
    monad_t *host = open_host_with_increment();
    monad_error_t error = {0};
    size_t host_baseline = live_allocations();
    monad_read_t *read = NULL;
    begin_failure_at(0);
    assert(monad_read_begin(host, &read, &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0 && read);
    monad_i64_function_t function = NULL;
    assert(monad_read_find_i64_function(read, "increment", &function,
                                        &error) == MONAD_OK);
    assert(function(19) == 20);
    monad_read_end(read);
    assert(live_allocations() == host_baseline);

    for (size_t i = 1; i <= attempts; i++) {
        read = (monad_read_t *)(uintptr_t)1;
        begin_failure_at(i);
        monad_status_t status = monad_read_begin(host, &read, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(read == NULL);
        assert(live_allocations() == host_baseline);
        monad_i64_handle_t *handle = NULL;
        assert(monad_find_i64_handle(host, "increment", &handle,
                                     &error) == MONAD_OK);
        assert(monad_i64_handle_address(handle)(20) == 21);
        monad_i64_handle_release(handle);
    }
    assert(monad_close(host, &error) == MONAD_OK);
}

static void sweep_object_space_creation_failures(void) {
    monad_t *host = open_host();
    monad_thread_t *thread = monad_thread_handle(host);
    monad_error_t error = {0};
    size_t baseline = live_allocations();
    monad_object_space_t *space = NULL;

    begin_failure_at(0);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0 && space);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(live_allocations() == baseline);

    for (size_t i = 1; i <= attempts; i++) {
        space = (monad_object_space_t *)(uintptr_t)1;
        begin_failure_at(i);
        monad_status_t status = monad_object_space_create(thread, &space, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(space == NULL);
        assert(live_allocations() == baseline);

        /* A failed singleton/index allocation must not poison a later create. */
        assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
        assert(monad_object_space_destroy(space, &error) == MONAD_OK);
        assert(live_allocations() == baseline);
    }
    assert(monad_close(host, &error) == MONAD_OK);
}

typedef enum {
    SPACE_OP_LARGE_I64,
    SPACE_OP_F64,
    SPACE_OP_STRING,
    SPACE_OP_SYMBOL,
    SPACE_OP_CONS,
    SPACE_OP_HOST_REF,
    SPACE_OP_PROCEDURE,
    SPACE_OP_DYNAMIC_DEFINE,
    SPACE_OP_DYNAMIC_DEFINE_PROCEDURE,
} space_operation_t;

static monad_status_t run_space_operation(
    monad_object_space_t *space, space_operation_t operation,
    monad_value_t **value, monad_dynamic_binding_t **binding,
    monad_error_t *error) {
    switch (operation) {
    case SPACE_OP_LARGE_I64:
        return monad_value_make_i64(space, INT64_MIN, value, error);
    case SPACE_OP_F64:
        return monad_value_make_f64(space, 3.5, value, error);
    case SPACE_OP_STRING:
        return monad_value_make_string(space, "allocation-probe", 16,
                                       value, error);
    case SPACE_OP_SYMBOL:
        return monad_value_intern_symbol(space, "allocation-probe-symbol",
                                         value, error);
    case SPACE_OP_HOST_REF: {
        static int host_object;
        return monad_value_intern_host_ref(space, "allocation-probe-host",
                                           &host_object, 1, value, error);
    }
    case SPACE_OP_CONS:
        return monad_value_cons(space, monad_value_i64_immediate(17),
                                monad_value_i64_immediate(23), value, error);
    case SPACE_OP_PROCEDURE: {
        monad_dynamic_procedure_descriptor_t descriptor;
        monad_dynamic_procedure_descriptor_init(&descriptor);
        descriptor.name = "allocation-probe-procedure";
        descriptor.docstring = "procedure allocation failure probe";
        descriptor.minimum_arity = 0;
        descriptor.maximum_arity = 0;
        descriptor.function = allocation_probe_procedure;
        return monad_value_make_procedure(space, &descriptor, value, error);
    }
    case SPACE_OP_DYNAMIC_DEFINE:
        return monad_dynamic_define(
            space, "allocation-probe-binding", monad_value_i64_immediate(17),
            "allocator regression", binding, error);
    case SPACE_OP_DYNAMIC_DEFINE_PROCEDURE: {
        monad_dynamic_procedure_descriptor_t descriptor;
        monad_dynamic_procedure_descriptor_init(&descriptor);
        descriptor.name = "allocation-probe-procedure-binding";
        descriptor.docstring = "dynamic procedure allocation failure probe";
        descriptor.minimum_arity = 0;
        descriptor.maximum_arity = 0;
        descriptor.function = allocation_probe_procedure;
        return monad_dynamic_define_procedure(space, &descriptor, binding,
                                              error);
    }
    }
    return MONAD_ERROR_INTERNAL;
}

static void release_space_operation_value(
    space_operation_t operation, monad_value_t *value) {
    if (value && operation != SPACE_OP_DYNAMIC_DEFINE &&
        operation != SPACE_OP_DYNAMIC_DEFINE_PROCEDURE)
        monad_value_release(value);
}

static void sweep_object_space_operation_failures(
    space_operation_t operation) {
    monad_t *host = open_host();
    monad_thread_t *thread = monad_thread_handle(host);
    monad_error_t error = {0};
    size_t baseline = live_allocations();
    monad_object_space_t *space = NULL;
    monad_value_t *value = NULL;
    monad_dynamic_binding_t *binding = NULL;

    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
    begin_failure_at(0);
    assert(run_space_operation(space, operation, &value, &binding, &error) ==
           MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0);
    release_space_operation_value(operation, value);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(live_allocations() == baseline);

    for (size_t i = 1; i <= attempts; i++) {
        assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
        value = (operation == SPACE_OP_DYNAMIC_DEFINE ||
                 operation == SPACE_OP_DYNAMIC_DEFINE_PROCEDURE)
            ? NULL : (monad_value_t *)(uintptr_t)1;
        binding = (monad_dynamic_binding_t *)(uintptr_t)1;
        begin_failure_at(i);
        monad_status_t status = run_space_operation(
            space, operation, &value, &binding, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(value == NULL);
        if (operation == SPACE_OP_DYNAMIC_DEFINE ||
            operation == SPACE_OP_DYNAMIC_DEFINE_PROCEDURE) {
            assert(binding == NULL);
            monad_dynamic_binding_t *found =
                (monad_dynamic_binding_t *)(uintptr_t)1;
            const char *name = operation == SPACE_OP_DYNAMIC_DEFINE
                ? "allocation-probe-binding"
                : "allocation-probe-procedure-binding";
            assert(monad_dynamic_find(space, name,
                                      &found, &error) == MONAD_ERROR_NOT_FOUND);
            assert(found == NULL);
        }

        /* Every allocation failure is recoverable within the same owner. */
        value = NULL;
        binding = NULL;
        assert(run_space_operation(space, operation, &value, &binding, &error) ==
               MONAD_OK);
        release_space_operation_value(operation, value);
        assert(monad_object_space_destroy(space, &error) == MONAD_OK);
        assert(live_allocations() == baseline);
    }
    assert(monad_close(host, &error) == MONAD_OK);
}

static void define_indexed_binding(monad_object_space_t *space, size_t index,
                                   monad_error_t *error) {
    char name[48];
    int length = snprintf(name, sizeof(name), "growth-binding-%zu", index);
    assert(length > 0 && (size_t)length < sizeof(name));
    monad_dynamic_binding_t *binding = NULL;
    assert(monad_dynamic_define(space, name, monad_value_i64_immediate(
        (int64_t)index), "dynamic index growth", &binding, error) == MONAD_OK);
    assert(binding);
}

static void sweep_dynamic_binding_index_growth_failures(void) {
    monad_t *host = open_host();
    monad_thread_t *thread = monad_thread_handle(host);
    monad_error_t error = {0};
    size_t baseline = live_allocations();
    monad_object_space_t *space = NULL;
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);

    /* The initial capacity is 16 and growth is required at 75% occupancy. */
    for (size_t i = 0; i < 12; i++)
        define_indexed_binding(space, i, &error);
    monad_dynamic_binding_t *binding = NULL;
    begin_failure_at(0);
    assert(monad_dynamic_define(space, "growth-binding-trigger",
                                monad_value_i64_immediate(12), "growth probe",
                                &binding, &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0 && binding);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(live_allocations() == baseline);

    for (size_t fail = 1; fail <= attempts; fail++) {
        assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
        for (size_t i = 0; i < 12; i++)
            define_indexed_binding(space, i, &error);
        size_t populated = live_allocations();
        binding = (monad_dynamic_binding_t *)(uintptr_t)1;
        begin_failure_at(fail);
        monad_status_t status = monad_dynamic_define(
            space, "growth-binding-trigger", monad_value_i64_immediate(12),
            "growth probe", &binding, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= fail);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(binding == NULL);
        assert(live_allocations() == populated);

        monad_dynamic_binding_t *found = (monad_dynamic_binding_t *)(uintptr_t)1;
        assert(monad_dynamic_find(space, "growth-binding-trigger", &found,
                                  &error) == MONAD_ERROR_NOT_FOUND);
        assert(found == NULL);
        found = NULL;
        assert(monad_dynamic_find(space, "growth-binding-11", &found,
                                  &error) == MONAD_OK);
        assert(found);
        define_indexed_binding(space, 12, &error);
        assert(monad_object_space_destroy(space, &error) == MONAD_OK);
        assert(live_allocations() == baseline);
    }
    assert(monad_close(host, &error) == MONAD_OK);
}

typedef enum { IDENTITY_SYMBOL, IDENTITY_HOST_REF } identity_index_t;

static monad_status_t intern_identity_value(
    monad_object_space_t *space, identity_index_t index, size_t ordinal,
    monad_value_t **value, monad_error_t *error) {
    char name[48];
    int length = snprintf(name, sizeof(name), "identity-growth-%zu", ordinal);
    assert(length > 0 && (size_t)length < sizeof(name));
    if (index == IDENTITY_SYMBOL)
        return monad_value_intern_symbol(space, name, value, error);
    static int host_objects[13];
    return monad_value_intern_host_ref(space, name, &host_objects[ordinal], 1,
                                       value, error);
}

static void sweep_identity_index_growth_failures(identity_index_t index) {
    monad_t *host = open_host();
    monad_thread_t *thread = monad_thread_handle(host);
    monad_error_t error = {0};
    size_t baseline = live_allocations();
    monad_object_space_t *space = NULL;
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
    for (size_t i = 0; i < 12; i++) {
        monad_value_t *value = NULL;
        assert(intern_identity_value(space, index, i, &value, &error) == MONAD_OK);
        monad_value_release(value);
    }

    monad_value_t *value = NULL;
    begin_failure_at(0);
    assert(intern_identity_value(space, index, 12, &value, &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0);
    monad_value_release(value);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(live_allocations() == baseline);

    for (size_t fail = 1; fail <= attempts; fail++) {
        assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);
        for (size_t i = 0; i < 12; i++) {
            value = NULL;
            assert(intern_identity_value(space, index, i, &value, &error) ==
                   MONAD_OK);
            monad_value_release(value);
        }
        size_t populated = live_allocations();
        value = (monad_value_t *)(uintptr_t)1;
        begin_failure_at(fail);
        monad_status_t status = intern_identity_value(
            space, index, 12, &value, &error);
        size_t observed = end_failure_sweep();
        assert(observed >= fail);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(value == NULL);
        assert(live_allocations() == populated);

        /* Re-interning every old key must hit the intact index without an
           allocation, even immediately after failed rehash preparation. */
        begin_failure_at(1);
        for (size_t i = 0; i < 12; i++) {
            value = NULL;
            assert(intern_identity_value(space, index, i, &value, &error) ==
                   MONAD_OK);
            monad_value_release(value);
        }
        assert(end_failure_sweep() == 0);
        value = NULL;
        assert(intern_identity_value(space, index, 12, &value, &error) ==
               MONAD_OK);
        monad_value_release(value);
        assert(monad_object_space_destroy(space, &error) == MONAD_OK);
        assert(live_allocations() == baseline);
    }
    assert(monad_close(host, &error) == MONAD_OK);
}

struct resource_state { size_t destructions; };

static void destroy_resource(void *payload) {
    struct resource_state *state = ((void **)payload)[0];
    state->destructions++;
    free(payload);
}

static void sweep_publication_failures(void) {
    static const monad_abi_type_t parameter = MONAD_ABI_I64;
    monad_abi_signature_t signature;
    monad_abi_signature_init(&signature, MONAD_ABI_I64, &parameter, 1);
    monad_surface_native_export_t export = {
        .name = "published_increment",
        .docstring = "increment",
        .signature = &signature,
        .qtt_fingerprint = UINT64_C(0xabc123),
        .address = (monad_native_address_t)increment,
    };
    struct resource_state resource_state = {0};
    monad_error_t error = {0};
    size_t outer_baseline = live_allocations();
    monad_t *host = open_host_with_increment();
    size_t host_baseline = live_allocations();
    void *payload = malloc(sizeof(void *));
    assert(payload);
    ((void **)payload)[0] = &resource_state;
    begin_failure_at(0);
    assert(monad_surface_publish_native_exports(
        host, "failure-source", &export, 1, payload, destroy_resource,
        &error) == MONAD_OK);
    size_t attempts = end_failure_sweep();
    assert(attempts > 0);
    assert(monad_live_native_image_count(host) == 1);
    monad_i64_handle_t *handle = NULL;
    assert(monad_find_i64_handle(host, "published_increment", &handle,
                                 &error) == MONAD_OK);
    assert(monad_i64_handle_address(handle)(5) == 6);
    monad_i64_handle_release(handle);
    assert(monad_close(host, &error) == MONAD_OK);
    assert(resource_state.destructions == 1);
    assert(live_allocations() == outer_baseline);

    for (size_t i = 1; i <= attempts; i++) {
        outer_baseline = live_allocations();
        host = open_host_with_increment();
        host_baseline = live_allocations();
        payload = malloc(sizeof(void *));
        assert(payload);
        ((void **)payload)[0] = &resource_state;
        size_t before_destroy = resource_state.destructions;
        begin_failure_at(i);
        monad_status_t status = monad_surface_publish_native_exports(
            host, "failure-source", &export, 1, payload, destroy_resource,
            &error);
        size_t observed = end_failure_sweep();
        assert(observed >= i);
        assert(status == MONAD_ERROR_OUT_OF_MEMORY);
        assert(monad_live_native_image_count(host) == 0);
        assert(resource_state.destructions == before_destroy + 1);
        assert(live_allocations() == host_baseline);
        monad_i64_function_t function = NULL;
        assert(monad_find_i64_function(host, "published_increment", &function,
                                       &error) == MONAD_ERROR_NOT_FOUND);
        assert(function == NULL);
        assert(monad_find_i64_function(host, "increment", &function,
                                       &error) == MONAD_OK);
        assert(function(10) == 11);
        assert(monad_close(host, &error) == MONAD_OK);
        assert(live_allocations() == outer_baseline);
    }
}

int main(void) {
    sweep_open_failures();
    sweep_registration_failures();
    sweep_registry_index_growth_failures();
    sweep_handle_failures();
    sweep_read_snapshot_failures();
    sweep_object_space_creation_failures();
    sweep_object_space_operation_failures(SPACE_OP_LARGE_I64);
    sweep_object_space_operation_failures(SPACE_OP_F64);
    sweep_object_space_operation_failures(SPACE_OP_STRING);
    sweep_object_space_operation_failures(SPACE_OP_SYMBOL);
    sweep_object_space_operation_failures(SPACE_OP_CONS);
    sweep_object_space_operation_failures(SPACE_OP_HOST_REF);
    sweep_object_space_operation_failures(SPACE_OP_PROCEDURE);
    sweep_object_space_operation_failures(SPACE_OP_DYNAMIC_DEFINE);
    sweep_object_space_operation_failures(SPACE_OP_DYNAMIC_DEFINE_PROCEDURE);
    sweep_dynamic_binding_index_growth_failures();
    sweep_identity_index_growth_failures(IDENTITY_SYMBOL);
    sweep_identity_index_growth_failures(IDENTITY_HOST_REF);
    sweep_publication_failures();
    assert(live_allocations() == 0);
    puts("embedding allocation-failure sweeps passed");
    return 0;
}
