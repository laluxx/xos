#define _POSIX_C_SOURCE 200809L
#include "common.h"
#include <monad/embed.h>
#include <monad/monad.h>

static void require(int success, const char *operation) {
    if (!success) {
        fprintf(stderr, "Monad benchmark failed: %s\n", operation);
        exit(EXIT_FAILURE);
    }
}

#define OK(operation) require((operation) == MONAD_OK, #operation)

static inline int read_i64(
    const monad_value_t *value, int64_t *number, monad_error_t *error) {
    return monad_value_i64_immediate_unbox(value, number) ||
           monad_value_as_i64(value, number, error) == MONAD_OK;
}

static monad_status_t identity(monad_object_space_t *space, size_t argc,
                               monad_value_t *const *argv, monad_value_t **result,
                               void *context, monad_error_t *error) {
    (void)space;
    (void)context;
    (void)error;
    if (argc != 1) return MONAD_ERROR_INVALID_ARGUMENT;
    monad_value_retain(argv[0]);
    *result = argv[0];
    return MONAD_OK;
}

static int64_t native_increment(int64_t value) {
    return value + 1;
}

static int run_native_call(uint64_t iterations) {
    monad_error_t error = {0};
    monad_t *monad = NULL;
    monad_i64_function_t function = NULL;
    if (monad_open(&monad, &error) != MONAD_OK ||
        monad_define_i64_function(monad, "bench-native-increment",
                                  native_increment, NULL, &error) != MONAD_OK ||
        monad_find_i64_function(monad, "bench-native-increment",
                                &function, &error) != MONAD_OK) {
        fprintf(stderr, "Monad native-call setup failed: %s\n",
                error.message ? error.message : "unknown error");
        if (monad) (void)monad_close(monad, NULL);
        return EXIT_FAILURE;
    }

    uint64_t checksum = 0;
    struct timespec begin, end;
    if (!bench_now(&begin)) return EXIT_FAILURE;
    for (uint64_t i = 0; i < iterations; ++i) {
        int64_t input = (int64_t)(i % 1024u);
        BENCH_KEEP(input);
        int64_t output = function(input);
        BENCH_KEEP(output);
        if (output != input + 1) {
            fprintf(stderr, "Monad native-call returned an incorrect value\n");
            (void)monad_close(monad, NULL);
            return EXIT_FAILURE;
        }
        checksum += (uint64_t)output;
    }
    if (!bench_now(&end) || checksum != bench_expected(BENCH_NATIVE_CALL, iterations)) {
        fprintf(stderr, "Monad native-call timer or checksum failed\n");
        (void)monad_close(monad, NULL);
        return EXIT_FAILURE;
    }
    if (monad_close(monad, &error) != MONAD_OK) {
        fprintf(stderr, "Monad native-call teardown failed: %s\n",
                error.message ? error.message : "unknown error");
        return EXIT_FAILURE;
    }
    char output[160];
    if (!bench_format(output, sizeof(output), "native-call", iterations,
                      bench_elapsed(begin, end), checksum) ||
        fputs(output, stdout) < 0)
        return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    uint64_t iterations;
    bench_case_t test;
    if (argc != 3 || (test = bench_case_parse(argv[1])) == BENCH_INVALID ||
        !bench_parse_iterations(argv[2], &iterations)) {
        fprintf(stderr, "usage: %s CASE POSITIVE_ITERATIONS\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (test == BENCH_NATIVE_CALL) return run_native_call(iterations);

    monad_error_t error = {0};
    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_runtime_t *runtime = NULL;
    monad_thread_t *thread = NULL;
    monad_object_space_t *space = NULL;
    OK(monad_runtime_create(&config, &runtime, &error));
    OK(monad_thread_attach(runtime, &thread, &error));
    OK(monad_object_space_create(thread, &space, &error));

    char names[BENCH_BINDINGS][BENCH_NAME_CAPACITY];
    monad_value_t *symbols[BENCH_BINDINGS] = {0};
    monad_value_t *argument = NULL, *procedure = NULL, *pair = NULL, *pair_tail = NULL;
    monad_value_t *list = NULL;
    if (test == BENCH_SYMBOL || test == BENCH_BINDING) {
        bench_names_init(names);
        for (size_t i = 0; i < BENCH_BINDINGS; ++i) {
            if (test == BENCH_SYMBOL) {
                OK(monad_value_intern_symbol(space, names[i], &symbols[i], &error));
            } else {
                monad_value_t *value = NULL;
                monad_dynamic_binding_t *binding = NULL;
                OK(monad_value_make_i64(space, (int64_t)i, &value, &error));
                OK(monad_dynamic_define(space, names[i], value, NULL, &binding, &error));
                require(binding != NULL, "defined binding");
                monad_value_release(value);
            }
        }
    }
    if (test == BENCH_CALL || test == BENCH_PAIR) {
        OK(monad_value_make_i64(space, 41, &argument, &error));
        if (test == BENCH_CALL) {
            monad_dynamic_procedure_descriptor_t descriptor;
            monad_dynamic_procedure_descriptor_init(&descriptor);
            descriptor.name = "bench-identity";
            descriptor.minimum_arity = descriptor.maximum_arity = 1;
            descriptor.function = identity;
            OK(monad_value_make_procedure(space, &descriptor, &procedure, &error));
        } else {
            monad_value_t *nil = monad_value_nil(space);
            require(nil != NULL, "nil");
            pair_tail = nil;
            OK(monad_value_cons(space, argument, nil, &pair, &error));
            monad_value_release(nil);
        }
    }
    if (test == BENCH_LIST || test == BENCH_LIST_LONG) {
        int64_t length = test == BENCH_LIST ? BENCH_LIST_SHORT_LENGTH : BENCH_LIST_LONG_LENGTH;
        list = monad_value_nil(space);
        require(list != NULL, "nil");
        for (int64_t i = length - 1; i >= 0; --i) {
            monad_value_t *value = NULL, *next = NULL;
            OK(monad_value_make_i64(space, i, &value, &error));
            OK(monad_value_cons(space, value, list, &next, &error));
            monad_value_release(value);
            monad_value_release(list);
            list = next;
        }
    }

    uint64_t checksum = 0;
    struct timespec begin, end;
    require(bench_now(&begin), "clock_gettime");
    switch (test) {
    case BENCH_INTEGER:
        for (uint64_t i = 0; i < iterations; ++i) {
            monad_value_t *value = NULL;
            int64_t number = 0;
            int64_t expected = (int64_t)(i % 1024u);
            value = monad_value_i64_immediate(expected);
            if (!value)
                OK(monad_value_make_i64(space, expected, &value, &error));
            BENCH_KEEP(value);
            require(read_i64(value, &number, &error), "integer unbox");
            require(number == (int64_t)(i % 1024u), "integer value");
            checksum += (uint64_t)number;
            if (!monad_value_is_immediate_i64(value)) monad_value_release(value);
        }
        break;
    case BENCH_SYMBOL:
        for (uint64_t i = 0; i < iterations; ++i) {
            size_t index = (size_t)bench_index(i);
            monad_value_t *value = NULL;
            OK(monad_value_intern_symbol(space, names[index], &value, &error));
            require(value == symbols[index], "interned identity");
            ++checksum;
            monad_value_release(value);
        }
        break;
    case BENCH_BINDING:
        for (uint64_t i = 0; i < iterations; ++i) {
            size_t index = (size_t)bench_index(i);
            monad_dynamic_binding_t *binding = NULL;
            monad_value_t *value = NULL;
            int64_t number = 0;
            OK(monad_dynamic_find(space, names[index], &binding, &error));
            OK(monad_dynamic_binding_get(binding, &value, &error));
            require(read_i64(value, &number, &error), "binding integer unbox");
            require(number == (int64_t)index, "binding value");
            checksum += (uint64_t)number;
            monad_value_release(value);
        }
        break;
    case BENCH_CALL:
        for (uint64_t i = 0; i < iterations; ++i) {
            monad_value_t *value = NULL;
            int64_t number = 0;
            OK(monad_value_call(space, procedure, 1, &argument, &value, &error));
            require(read_i64(value, &number, &error), "callback integer unbox");
            require(number == 41, "callback value");
            checksum += (uint64_t)number;
            monad_value_release(value);
        }
        break;
    case BENCH_NATIVE_CALL:
        require(0, "native-call early dispatch");
        break;
    case BENCH_PAIR:
        for (uint64_t i = 0; i < iterations; ++i) {
            monad_i64_pair_step_t step =
                monad_value_i64_pair_step_borrowed(pair);
            int64_t number = step.car;
            require(step.cdr == pair_tail, "borrowed pair tail");
            require(number == 41, "pair value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_LIST:
    case BENCH_LIST_LONG:
        for (uint64_t i = 0; i < iterations; ++i) {
            const monad_value_t *cursor = list;
            int64_t length = test == BENCH_LIST ? BENCH_LIST_SHORT_LENGTH : BENCH_LIST_LONG_LENGTH;
            for (int64_t j = 0; j < length; ++j) {
                monad_i64_pair_step_t step =
                    monad_value_i64_pair_step_borrowed(cursor);
                int64_t number = step.car;
                require(step.cdr != NULL, "borrowed i64 list pair");
                require(number == j, "list element");
                checksum += (uint64_t)number;
                cursor = step.cdr;
                require(cursor != NULL, "borrowed list cdr");
            }
            require(monad_value_kind(cursor) == MONAD_VALUE_NIL, "list terminator");
        }
        break;
    case BENCH_INVALID:
        require(0, "case");
    }
    require(bench_now(&end), "clock_gettime");
    require(checksum == bench_expected(test, iterations), "checksum");

    for (size_t i = 0; i < BENCH_BINDINGS; ++i) monad_value_release(symbols[i]);
    monad_value_release(argument);
    monad_value_release(procedure);
    monad_value_release(pair);
    monad_value_release(list);
    OK(monad_object_space_destroy(space, &error));
    OK(monad_thread_detach(thread, &error));
    OK(monad_runtime_destroy(runtime, &error));

    char output[160];
    require(bench_format(output, sizeof(output), argv[1], iterations,
                         bench_elapsed(begin, end), checksum), "output");
    require(fputs(output, stdout) >= 0, "stdout");
    return EXIT_SUCCESS;
}
