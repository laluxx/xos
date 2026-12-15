/*
:TEST-ID tests.embedding.dynamic-values.dispatch-safety
:TEST-CONTEXT monadc.context.embedding.public-abi
:TEST-PURPOSE Pin the active hook list during replacement and compare long proper lists.
:TEST-ATOM atom.embedding.38.dynamic-values.dispatch-safety
:TEST-EXPECT pinned hook generation completes; replacement runs next; long lists compare equal
:TEST-MENU-PATH embedding/branches/dynamic-values/atom.embedding.38.dynamic-values.dispatch-safety
*/
/* Cycle 38 atom: hook dispatch is safe when a hook replaces the hook list
 * during dispatch (the dispatch observes the list generation pinned at
 * entry), and structural equality scales to long proper lists because the
 * cdr chain is iterated rather than recursed.
 *
 * The host defines a hook list (log-a install log-b). The install hook
 * replaces the binding's list with (log-c) mid-dispatch. The first dispatch
 * must still run log-b from the pinned generation; the second dispatch runs
 * only the replacement. */

#include <monad/embed.h>

#include <stdio.h>
#include <string.h>

#define LIST_LENGTH 10000

static monad_object_space_t *space;

static int die(const char *what) {
    fprintf(stderr, "atom failed: %s\n", what);
    return 1;
}

static monad_status_t log_procedure(
    monad_object_space_t *dispatch_space, size_t argc,
    monad_value_t *const *argv, monad_value_t **result, void *context,
    monad_error_t *error) {
    (void)argc;
    (void)argv;
    (void)result;
    printf("dispatch %s\n", (const char *)context);
    return monad_value_make_i64(dispatch_space, 0, result, error);
}

typedef struct {
    const char *target_name;
    monad_value_t *replacement;
} install_context_t;

static monad_status_t install_procedure(
    monad_object_space_t *dispatch_space, size_t argc,
    monad_value_t *const *argv, monad_value_t **result, void *context,
    monad_error_t *error) {
    (void)argc;
    (void)argv;
    (void)result;
    install_context_t *install = context;
    monad_dynamic_binding_t *target = NULL;
    monad_status_t status = monad_dynamic_find(
        dispatch_space, install->target_name, &target, error);
    if (status != MONAD_OK) return status;
    printf("install: hook list replaced during dispatch\n");
    status = monad_dynamic_binding_set(target, install->replacement, error);
    if (status != MONAD_OK) return status;
    return monad_value_make_i64(dispatch_space, 0, result, error);
}

static monad_status_t define_log_procedure(
    const char *name, monad_error_t *error) {
    monad_dynamic_procedure_descriptor_t descriptor;
    monad_dynamic_procedure_descriptor_init(&descriptor);
    descriptor.name = name;
    descriptor.minimum_arity = 0;
    descriptor.maximum_arity = 0;
    descriptor.function = log_procedure;
    descriptor.context = (void *)name;
    return monad_dynamic_define_procedure(space, &descriptor, NULL, error);
}

static monad_status_t find_function(
    const char *name, monad_value_t **procedure, monad_error_t *error) {
    monad_dynamic_binding_t *binding = NULL;
    monad_status_t status = monad_dynamic_find(space, name, &binding, error);
    if (status != MONAD_OK) return status;
    return monad_dynamic_binding_get_function(binding, procedure, error);
}

static monad_status_t build_long_list(
    monad_value_t **head, monad_error_t *error) {
    for (size_t i = 0; i < LIST_LENGTH; i++) {
        monad_value_t *item = NULL;
        monad_status_t status =
            monad_value_make_i64(space, (int64_t)(i % 7), &item, error);
        if (status != MONAD_OK) return status;
        monad_value_t *cell = NULL;
        status = monad_value_cons(space, item, *head, &cell, error);
        monad_value_release(item);
        monad_value_release(*head);
        if (status != MONAD_OK) return status;
        *head = cell;
    }
    return MONAD_OK;
}

int main(void) {
    monad_error_t error = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    if (monad_runtime_create(&config, &runtime, &error) != MONAD_OK)
        return die("runtime create");
    if (monad_thread_attach(runtime, &thread, &error) != MONAD_OK)
        return die("thread attach");
    if (monad_object_space_create(thread, &space, &error) != MONAD_OK)
        return die("object space create");

    const char *labels[] = {"log-a", "log-b", "log-c"};
    for (size_t i = 0; i < 3; i++)
        if (define_log_procedure(labels[i], &error) != MONAD_OK)
            return die("define log procedure");

    /* Replacement list: (log-c). */
    monad_value_t *nil = monad_value_nil(space);
    monad_value_t *log_c = NULL;
    monad_value_t *replacement = NULL;
    if (find_function("log-c", &log_c, &error) != MONAD_OK)
        return die("find log-c");
    if (monad_value_cons(space, log_c, nil, &replacement, &error) != MONAD_OK)
        return die("cons replacement");

    static install_context_t install_context;
    install_context.target_name = "on-dispatch";
    install_context.replacement = replacement;
    monad_dynamic_procedure_descriptor_t install_descriptor;
    monad_dynamic_procedure_descriptor_init(&install_descriptor);
    install_descriptor.name = "install-new-list";
    install_descriptor.minimum_arity = 0;
    install_descriptor.maximum_arity = 0;
    install_descriptor.function = install_procedure;
    install_descriptor.context = &install_context;
    if (monad_dynamic_define_procedure(
            space, &install_descriptor, NULL, &error) != MONAD_OK)
        return die("define install procedure");

    /* Initial hook list: (log-a install-new-list log-b). */
    monad_value_t *log_a = NULL;
    monad_value_t *log_b = NULL;
    monad_value_t *install_value = NULL;
    if (find_function("log-a", &log_a, &error) != MONAD_OK ||
        find_function("log-b", &log_b, &error) != MONAD_OK ||
        find_function("install-new-list", &install_value, &error) != MONAD_OK)
        return die("find hook procedures");
    monad_value_t *tail = NULL;
    monad_value_t *middle = NULL;
    monad_value_t *list = NULL;
    if (monad_value_cons(space, log_b, nil, &tail, &error) != MONAD_OK ||
        monad_value_cons(space, install_value, tail, &middle, &error) !=
            MONAD_OK ||
        monad_value_cons(space, log_a, middle, &list, &error) != MONAD_OK)
        return die("cons hook list");
    monad_value_release(log_a);
    monad_value_release(log_b);
    monad_value_release(install_value);
    monad_value_release(tail);
    monad_value_release(middle);

    monad_dynamic_binding_t *hook_binding = NULL;
    if (monad_dynamic_define(
            space, "on-dispatch", list, "editor hooks", &hook_binding,
            &error) != MONAD_OK)
        return die("define hook");
    monad_value_release(list);

    /* First dispatch runs the pinned generation: the install hook replaces
     * the binding mid-dispatch, yet log-b still runs from the snapshot. */
    if (monad_dynamic_run_hook(space, "on-dispatch", 0, NULL, &error) !=
        MONAD_OK)
        return die("first hook dispatch");
    printf("hook generation: %llu\n", (unsigned long long)
        monad_dynamic_binding_generation(hook_binding));
    if (monad_dynamic_run_hook(space, "on-dispatch", 0, NULL, &error) !=
        MONAD_OK)
        return die("second hook dispatch");

    /* Structural equality must not spend its depth budget on the cdr chain. */
    monad_value_t *left = monad_value_nil(space);
    monad_value_t *right = monad_value_nil(space);
    if (build_long_list(&left, &error) != MONAD_OK ||
        build_long_list(&right, &error) != MONAD_OK)
        return die("build long lists");
    int equal = 0;
    if (monad_value_equal(left, right, &equal, &error) != MONAD_OK)
        return die("long-list equality");
    printf("long-list equality: %s\n", equal ? "true" : "false");

    monad_value_release(replacement);
    monad_value_release(log_c);
    monad_value_release(left);
    monad_value_release(right);
    monad_value_release(nil);
    if (monad_object_space_destroy(space, &error) != MONAD_OK)
        return die("object space destroy");
    if (monad_thread_detach(thread, &error) != MONAD_OK)
        return die("thread detach");
    if (monad_runtime_destroy(runtime, &error) != MONAD_OK)
        return die("runtime destroy");
    return 0;
}
