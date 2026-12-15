#define _POSIX_C_SOURCE 200809L
#include "common.h"
#include <emacs-module.h>

int plugin_is_GPL_compatible;

/* Local module handles remain rooted for this module invocation. Creating
 * and decoding them is part of the public Emacs C embedding boundary. */
static emacs_value identity(emacs_env *env, ptrdiff_t argc,
                            emacs_value *argv, void *context) {
    (void)context;
    if (argc != 1) {
        emacs_value nil = env->intern(env, "nil");
        env->non_local_exit_signal(env, env->intern(env, "error"), nil);
        return nil;
    }
    return argv[0];
}

static emacs_value increment(emacs_env *env, ptrdiff_t argc,
                             emacs_value *argv, void *context) {
    (void)context;
    emacs_value nil = env->intern(env, "nil");
    if (argc != 1) {
        env->non_local_exit_signal(env, env->intern(env, "error"), nil);
        return nil;
    }
    intmax_t input = env->extract_integer(env, argv[0]);
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return nil;
    return env->make_integer(env, input + 1);
}

static emacs_value run(emacs_env *env, ptrdiff_t argc,
                       emacs_value *argv, void *context) {
    (void)context;
    emacs_value nil = env->intern(env, "nil");
    emacs_value error = env->intern(env, "error");
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return nil;

#define REQUIRE(condition, operation) do { \
    if (!(condition)) { \
        fprintf(stderr, "Emacs benchmark failed: %s\n", (operation)); \
        if (env->non_local_exit_check(env) == emacs_funcall_exit_return) \
            env->non_local_exit_signal(env, error, nil); \
        return nil; \
    } \
} while (0)
#define CHECK(operation) REQUIRE(env->non_local_exit_check(env) == emacs_funcall_exit_return, operation)

    REQUIRE(argc == 2, "runner arity");
    char name[64];
    ptrdiff_t name_size = sizeof(name);
    REQUIRE(env->copy_string_contents(env, argv[0], name, &name_size), "case string");
    CHECK("case string status");
    bench_case_t test = bench_case_parse(name);
    REQUIRE(test != BENCH_INVALID, "unknown case");
    intmax_t input = env->extract_integer(env, argv[1]);
    CHECK("iterations integer");
    REQUIRE(input > 0 && (uintmax_t)input <= BENCH_MAX_ITERATIONS, "positive iterations");
    uint64_t iterations = (uint64_t)input;

    emacs_value car_fn = env->intern(env, "car");
    CHECK("car function");
    emacs_value cdr_fn = env->intern(env, "cdr");
    CHECK("cdr function");
    emacs_value cons_fn = env->intern(env, "cons");
    CHECK("cons function");
    emacs_value symbol_value_fn = env->intern(env, "symbol-value");
    CHECK("symbol-value function");
    emacs_value set_fn = env->intern(env, "set");
    CHECK("set function");

    char names[BENCH_BINDINGS][BENCH_NAME_CAPACITY];
    emacs_value symbols[BENCH_BINDINGS];
    emacs_value argument = nil, procedure = nil, pair = nil, list = nil;
    if (test == BENCH_SYMBOL || test == BENCH_BINDING) {
        bench_names_init(names);
        for (size_t i = 0; i < BENCH_BINDINGS; ++i) {
            symbols[i] = env->intern(env, names[i]);
            CHECK("symbol construction");
            if (test == BENCH_BINDING) {
                emacs_value value = env->make_integer(env, (intmax_t)i);
                CHECK("binding integer");
                emacs_value args[] = {symbols[i], value};
                (void)env->funcall(env, set_fn, 2, args);
                CHECK("binding construction");
            }
        }
    }
    if (test == BENCH_CALL || test == BENCH_NATIVE_CALL || test == BENCH_PAIR) {
        argument = env->make_integer(env, 41);
        CHECK("argument construction");
        if (test == BENCH_CALL) {
            procedure = env->make_function(env, 1, 1, identity, "Benchmark host identity.", NULL);
            CHECK("callback registration");
        } else if (test == BENCH_NATIVE_CALL) {
            procedure = env->make_function(env, 1, 1, increment,
                "Benchmark typed native increment.", NULL);
            CHECK("native callback registration");
        } else {
            emacs_value args[] = {argument, nil};
            pair = env->funcall(env, cons_fn, 2, args);
            CHECK("pair construction");
        }
    }
    if (test == BENCH_LIST || test == BENCH_LIST_LONG) {
        intmax_t length = test == BENCH_LIST ? BENCH_LIST_SHORT_LENGTH : BENCH_LIST_LONG_LENGTH;
        for (intmax_t i = length - 1; i >= 0; --i) {
            emacs_value value = env->make_integer(env, i);
            CHECK("list integer");
            emacs_value args[] = {value, list};
            list = env->funcall(env, cons_fn, 2, args);
            CHECK("list construction");
        }
    }

    uint64_t checksum = 0;
    struct timespec begin, end;
    REQUIRE(bench_now(&begin), "clock_gettime");
    switch (test) {
    case BENCH_INTEGER:
        for (uint64_t i = 0; i < iterations; ++i) {
            emacs_value value = env->make_integer(env, (intmax_t)(i % 1024u));
            CHECK("integer construction");
            intmax_t number = env->extract_integer(env, value);
            CHECK("integer decoding");
            REQUIRE(number == (intmax_t)(i % 1024u), "integer value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_SYMBOL:
        for (uint64_t i = 0; i < iterations; ++i) {
            size_t index = (size_t)bench_index(i);
            emacs_value value = env->intern(env, names[index]);
            CHECK("symbol interning");
            bool same = env->eq(env, value, symbols[index]);
            CHECK("symbol identity status");
            REQUIRE(same, "interned identity");
            ++checksum;
        }
        break;
    case BENCH_BINDING:
        for (uint64_t i = 0; i < iterations; ++i) {
            size_t index = (size_t)bench_index(i);
            emacs_value symbol = env->intern(env, names[index]);
            CHECK("binding lookup");
            emacs_value value = env->funcall(env, symbol_value_fn, 1, &symbol);
            CHECK("binding read");
            intmax_t number = env->extract_integer(env, value);
            CHECK("binding decoding");
            REQUIRE(number == (intmax_t)index, "binding value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_CALL:
        for (uint64_t i = 0; i < iterations; ++i) {
            emacs_value value = env->funcall(env, procedure, 1, &argument);
            CHECK("protected call status");
            intmax_t number = env->extract_integer(env, value);
            CHECK("callback decoding");
            REQUIRE(number == 41, "callback value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_NATIVE_CALL:
        for (uint64_t i = 0; i < iterations; ++i) {
            emacs_value input = env->make_integer(env, (intmax_t)(i % 1024u));
            CHECK("native-call input conversion");
            emacs_value value = env->funcall(env, procedure, 1, &input);
            CHECK("native-call function dispatch");
            intmax_t number = env->extract_integer(env, value);
            CHECK("native-call result conversion");
            REQUIRE(number == (intmax_t)(i % 1024u) + 1,
                    "native-call value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_PAIR:
        for (uint64_t i = 0; i < iterations; ++i) {
            emacs_value value = env->funcall(env, car_fn, 1, &pair);
            CHECK("pair car");
            emacs_value tail = env->funcall(env, cdr_fn, 1, &pair);
            CHECK("pair cdr");
            bool proper = env->eq(env, tail, nil);
            CHECK("pair tail status");
            REQUIRE(proper, "pair tail");
            intmax_t number = env->extract_integer(env, value);
            CHECK("pair decoding");
            REQUIRE(number == 41, "pair value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_LIST:
    case BENCH_LIST_LONG:
        for (uint64_t i = 0; i < iterations; ++i) {
            emacs_value cursor = list;
            intmax_t length = test == BENCH_LIST ? BENCH_LIST_SHORT_LENGTH : BENCH_LIST_LONG_LENGTH;
            for (intmax_t j = 0; j < length; ++j) {
                emacs_value value = env->funcall(env, car_fn, 1, &cursor);
                CHECK("list car");
                intmax_t number = env->extract_integer(env, value);
                CHECK("list decoding");
                REQUIRE(number == j, "list element");
                checksum += (uint64_t)number;
                cursor = env->funcall(env, cdr_fn, 1, &cursor);
                CHECK("list cdr");
            }
            bool ended = env->eq(env, cursor, nil);
            CHECK("list terminator status");
            REQUIRE(ended, "list terminator");
        }
        break;
    case BENCH_INVALID:
        REQUIRE(0, "case");
    }
    REQUIRE(bench_now(&end), "clock_gettime");
    REQUIRE(checksum == bench_expected(test, iterations), "checksum");
    char output[160];
    REQUIRE(bench_format(output, sizeof(output), name, iterations,
                        bench_elapsed(begin, end), checksum), "output");
    emacs_value result = env->make_string(env, output, (ptrdiff_t)strlen(output));
    CHECK("output string");
    return result;
#undef CHECK
#undef REQUIRE
}

int emacs_module_init(struct emacs_runtime *runtime) {
    if (runtime->size < (ptrdiff_t)sizeof(*runtime)) return 1;
    emacs_env *env = runtime->get_environment(runtime);
    if (env->size < (ptrdiff_t)sizeof(struct emacs_env_25)) return 1;
    emacs_value name = env->intern(env, "monad-compare-run");
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return 1;
    emacs_value function = env->make_function(env, 2, 2, run,
        "Run a validated embedding benchmark CASE for ITERATIONS.", NULL);
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return 1;
    emacs_value fset = env->intern(env, "fset");
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return 1;
    emacs_value args[] = {name, function};
    (void)env->funcall(env, fset, 2, args);
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return 1;
    emacs_value provide = env->intern(env, "provide");
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return 1;
    emacs_value feature = env->intern(env, "monad-compare");
    if (env->non_local_exit_check(env) != emacs_funcall_exit_return) return 1;
    (void)env->funcall(env, provide, 1, &feature);
    return env->non_local_exit_check(env) == emacs_funcall_exit_return ? 0 : 1;
}
