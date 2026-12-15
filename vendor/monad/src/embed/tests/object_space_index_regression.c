#include <monad/embed.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY_COUNT 4096

static void make_name(char *buffer, size_t size, const char *prefix, size_t index) {
    int written = snprintf(buffer, size, "%s-%05zu", prefix, index);
    assert(written > 0 && (size_t)written < size);
}

int main(void) {
    monad_error_t error = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    monad_object_space_t *space = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);
    assert(monad_thread_attach(runtime, &thread, &error) == MONAD_OK);
    assert(monad_object_space_create(thread, &space, &error) == MONAD_OK);

    monad_value_t *car_value = NULL;
    monad_value_t *cdr_value = NULL;
    monad_value_t *pair = NULL;
    assert(monad_value_make_i64(space, 11, &car_value, &error) == MONAD_OK);
    assert(monad_value_make_i64(space, 22, &cdr_value, &error) == MONAD_OK);
    assert(monad_value_cons(space, car_value, cdr_value, &pair, &error) ==
           MONAD_OK);
    /* Borrowed access is the zero-retain ABI used by hot modeline/list
     * walkers.  The pair remains retained for the entire observation. */
    assert(monad_value_car_borrowed(pair) == car_value);
    assert(monad_value_cdr_borrowed(pair) == cdr_value);
    monad_value_release(pair);
    monad_value_release(car_value);
    monad_value_release(cdr_value);

    monad_value_t **symbols = calloc(ENTRY_COUNT, sizeof(*symbols));
    monad_value_t **host_refs = calloc(ENTRY_COUNT, sizeof(*host_refs));
    monad_dynamic_binding_t **bindings = calloc(ENTRY_COUNT, sizeof(*bindings));
    uintptr_t *objects = calloc(ENTRY_COUNT, sizeof(*objects));
    assert(symbols && host_refs && bindings && objects);

    char name[64];
    for (size_t i = 0; i < ENTRY_COUNT; i++) {
        make_name(name, sizeof(name), "symbol", i);
        assert(monad_value_intern_symbol(
            space, name, &symbols[i], &error) == MONAD_OK);

        objects[i] = i + 1;
        make_name(name, sizeof(name), "host-type", i % 31);
        assert(monad_value_intern_host_ref(
            space, name, &objects[i], (uint64_t)i + 1,
            &host_refs[i], &error) == MONAD_OK);

        monad_value_t *value = NULL;
        assert(monad_value_make_i64(
            space, (int64_t)i, &value, &error) == MONAD_OK);
        make_name(name, sizeof(name), "binding", i);
        assert(monad_dynamic_define(
            space, name, value, "indexed binding", &bindings[i],
            &error) == MONAD_OK);
        monad_value_release(value);
    }

    /* Probe in a permutation that repeatedly crosses table clusters and forces
     * lookups through every growth generation. */
    for (size_t step = 0; step < ENTRY_COUNT; step++) {
        size_t i = (step * 4051u) & (ENTRY_COUNT - 1);

        make_name(name, sizeof(name), "symbol", i);
        monad_value_t *symbol = NULL;
        assert(monad_value_intern_symbol(space, name, &symbol, &error) == MONAD_OK);
        assert(monad_value_eq(symbol, symbols[i]));
        monad_value_release(symbol);

        make_name(name, sizeof(name), "host-type", i % 31);
        monad_value_t *host_ref = NULL;
        assert(monad_value_intern_host_ref(
            space, name, &objects[i], (uint64_t)i + 1,
            &host_ref, &error) == MONAD_OK);
        assert(monad_value_eq(host_ref, host_refs[i]));
        monad_value_release(host_ref);

        make_name(name, sizeof(name), "binding", i);
        monad_dynamic_binding_t *binding = NULL;
        assert(monad_dynamic_find(space, name, &binding, &error) == MONAD_OK);
        assert(binding == bindings[i]);
        monad_value_t *value = NULL;
        assert(monad_dynamic_binding_get(binding, &value, &error) == MONAD_OK);
        int64_t number = -1;
        assert(monad_value_as_i64(value, &number, &error) == MONAD_OK);
        assert(number == (int64_t)i);
        monad_value_release(value);
    }

    assert(monad_dynamic_find(
        space, "binding-does-not-exist", &bindings[0],
        &error) == MONAD_ERROR_NOT_FOUND);

    for (size_t i = 0; i < ENTRY_COUNT; i++) {
        monad_value_release(symbols[i]);
        monad_value_release(host_refs[i]);
    }
    free(symbols);
    free(host_refs);
    free(bindings);
    free(objects);

    assert(monad_object_space_destroy(space, &error) == MONAD_OK);
    assert(monad_thread_detach(thread, &error) == MONAD_OK);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);
    puts("object-space index regressions passed");
    return 0;
}
