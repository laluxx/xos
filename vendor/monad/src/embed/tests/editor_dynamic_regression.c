#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <string.h>

static monad_status_t add_one(
    monad_object_space_t *space, size_t argc, monad_value_t *const *argv,
    monad_value_t **result, void *context, monad_error_t *error) {
    (void)context;
    assert(argc == 1);
    int64_t value = 0;
    monad_status_t status = monad_value_as_i64(argv[0], &value, error);
    if (status != MONAD_OK) return status;
    return monad_value_make_i64(space, value + 1, result, error);
}

int main(void) {
    monad_error_t error = {0};
    monad_runtime_config_t config;
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    monad_object_space_t *space = NULL;

    monad_runtime_config_init(&config);
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);

    monad_value_t *nil = monad_value_nil(space);
    monad_value_t *truth = monad_value_bool(space, 1);
    assert(nil && truth && !monad_value_is_true(nil) && monad_value_is_true(truth));
    monad_value_release(nil);
    monad_value_release(truth);

    monad_value_t *symbol_a = NULL;
    monad_value_t *symbol_b = NULL;
    assert(monad_value_intern_symbol(space, "buffer", &symbol_a, &error) == MONAD_OK);
    assert(monad_value_intern_symbol(space, "buffer", &symbol_b, &error) == MONAD_OK);
    assert(monad_value_eq(symbol_a, symbol_b));
    monad_value_release(symbol_a);
    monad_value_release(symbol_b);

    monad_value_t *string_a = NULL;
    monad_value_t *string_b = NULL;
    assert(monad_value_make_string(space, "abc", 3, &string_a, &error) == MONAD_OK);
    assert(monad_value_make_string(space, "abc", 3, &string_b, &error) == MONAD_OK);
    int equal = 0;
    assert(monad_value_equal(string_a, string_b, &equal, &error) == MONAD_OK && equal);
    assert(!monad_value_eq(string_a, string_b));
    monad_value_release(string_a);
    monad_value_release(string_b);

    int editor_object = 17;
    monad_value_t *ref_a = NULL;
    monad_value_t *ref_b = NULL;
    assert(monad_value_intern_host_ref(
        space, "buffer", &editor_object, 9, &ref_a, &error) == MONAD_OK);
    assert(monad_value_intern_host_ref(
        space, "buffer", &editor_object, 9, &ref_b, &error) == MONAD_OK);
    assert(monad_value_eq(ref_a, ref_b));
    void *pointer = NULL;
    uint64_t generation = 0;
    assert(monad_value_host_ref(
        ref_a, "buffer", &pointer, &generation, &error) == MONAD_OK);
    assert(pointer == &editor_object && generation == 9);
    monad_value_release(ref_a);
    monad_value_release(ref_b);

    monad_dynamic_procedure_descriptor_t descriptor;
    monad_dynamic_procedure_descriptor_init(&descriptor);
    descriptor.name = "add-one";
    descriptor.minimum_arity = 1;
    descriptor.maximum_arity = 1;
    descriptor.function = add_one;
    monad_dynamic_binding_t *binding = NULL;
    assert(monad_dynamic_define_procedure(
        space, &descriptor, &binding, &error) == MONAD_OK);
    assert(strcmp(monad_dynamic_binding_name(binding), "add-one") == 0);
    assert(monad_dynamic_binding_generation(binding) == 1);
    assert(monad_dynamic_binding_is_function_bound(binding));
    assert(!monad_dynamic_binding_is_bound(binding));

    /* Lisp-2/editor semantics: the same symbol may have independent value and
     * function cells. */
    monad_value_t *cell_value = NULL;
    assert(monad_value_make_i64(space, 5, &cell_value, &error) == MONAD_OK);
    assert(monad_dynamic_define(
        space, "add-one", cell_value, "Value cell.", &binding, &error) == MONAD_OK);
    monad_value_release(cell_value);
    assert(monad_dynamic_binding_is_bound(binding));

    monad_value_t *callable = NULL;
    assert(monad_dynamic_binding_get_function(binding, &callable, &error) == MONAD_OK);
    monad_value_t *arg = NULL;
    assert(monad_value_make_i64(space, 41, &arg, &error) == MONAD_OK);
    monad_value_t *argv[] = {arg};
    monad_value_t *result = NULL;
    assert(monad_value_call(space, callable, 1, argv, &result, &error) == MONAD_OK);
    int64_t answer = 0;
    assert(monad_value_as_i64(result, &answer, &error) == MONAD_OK && answer == 42);
    monad_value_release(result);
    result = NULL;
    assert(monad_dynamic_call_named(
        space, "add-one", 1, argv, &result, &error) == MONAD_OK);
    assert(monad_value_as_i64(result, &answer, &error) == MONAD_OK && answer == 42);
    monad_value_release(result);
    monad_value_release(arg);
    monad_value_release(callable);

    monad_value_t *new_value = NULL;
    assert(monad_value_make_i64(space, 7, &new_value, &error) == MONAD_OK);
    assert(monad_dynamic_binding_set(binding, new_value, &error) == MONAD_OK);
    assert(monad_dynamic_binding_generation(binding) == 2);
    monad_value_release(new_value);

    monad_value_t *leaked = NULL;
    assert(monad_value_make_string(space, "held", 4, &leaked, &error) == MONAD_OK);
    assert(monad_object_space_destroy(space, &error) == MONAD_ERROR_BUSY);
    monad_value_release(leaked);
    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    space = NULL;

    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    return 0;
}
