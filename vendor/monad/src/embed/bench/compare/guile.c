#define _POSIX_C_SOURCE 200809L
#include "common.h"
#include <libguile.h>

static void require(int success, const char *operation) {
    if (!success) {
        fprintf(stderr, "Guile benchmark failed: %s\n", operation);
        exit(EXIT_FAILURE);
    }
}

static SCM identity(SCM argument) {
    return argument;
}

static SCM increment(SCM argument) {
    return scm_from_int64(scm_to_int64(argument) + 1);
}

typedef struct protected_call {
    SCM procedure;
    SCM argument;
    int failed;
} protected_call_t;

static SCM invoke_identity(void *context) {
    protected_call_t *call = context;
    return scm_call_1(call->procedure, call->argument);
}

static SCM catch_failure(void *context, SCM tag, SCM args) {
    (void)tag;
    (void)args;
    ((protected_call_t *)context)->failed = 1;
    return SCM_UNDEFINED;
}

int main(int argc, char **argv) {
    uint64_t iterations;
    bench_case_t test;
    if (argc != 3 || (test = bench_case_parse(argv[1])) == BENCH_INVALID ||
        !bench_parse_iterations(argv[2], &iterations)) {
        fprintf(stderr, "usage: %s CASE POSITIVE_ITERATIONS\n", argv[0]);
        return EXIT_FAILURE;
    }
    scm_init_guile();

    char names[BENCH_BINDINGS][BENCH_NAME_CAPACITY];
    SCM symbols[BENCH_BINDINGS];
    SCM pair = SCM_EOL, list = SCM_EOL;
    protected_call_t call = {SCM_UNDEFINED, SCM_UNDEFINED, 0};
    if (test == BENCH_SYMBOL || test == BENCH_BINDING) {
        bench_names_init(names);
        for (size_t i = 0; i < BENCH_BINDINGS; ++i) {
            if (test == BENCH_SYMBOL) {
                symbols[i] = scm_from_utf8_symbol(names[i]);
                require(scm_is_symbol(symbols[i]), "symbol construction");
                scm_gc_protect_object(symbols[i]);
            } else {
                SCM variable = scm_c_define(names[i], scm_from_int64((int64_t)i));
                require(scm_is_true(scm_variable_bound_p(variable)), "binding construction");
            }
        }
    }
    if (test == BENCH_CALL || test == BENCH_NATIVE_CALL) {
        /* Guile's public scm_t_subr is void*: its registration API explicitly
         * requires conversion from a C callback address on supported hosts. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
        call.procedure = scm_c_make_gsubr(
            test == BENCH_CALL ? "bench-identity" : "bench-native-increment",
            1, 0, 0, (scm_t_subr)(test == BENCH_CALL ? identity : increment));
#pragma GCC diagnostic pop
        require(scm_is_true(scm_procedure_p(call.procedure)), "callback registration");
        call.argument = scm_from_int64(41);
        scm_gc_protect_object(call.procedure);
        scm_gc_protect_object(call.argument);
    }
    if (test == BENCH_PAIR) {
        pair = scm_cons(scm_from_int64(41), SCM_EOL);
        require(scm_is_pair(pair), "pair construction");
        scm_gc_protect_object(pair);
    }
    if (test == BENCH_LIST || test == BENCH_LIST_LONG) {
        int64_t length = test == BENCH_LIST ? BENCH_LIST_SHORT_LENGTH : BENCH_LIST_LONG_LENGTH;
        for (int64_t i = length - 1; i >= 0; --i) list = scm_cons(scm_from_int64(i), list);
        require(scm_ilength(list) == length, "list construction");
        scm_gc_protect_object(list);
    }

    uint64_t checksum = 0;
    struct timespec begin, end;
    require(bench_now(&begin), "clock_gettime");
    switch (test) {
    case BENCH_INTEGER:
        for (uint64_t i = 0; i < iterations; ++i) {
            SCM value = scm_from_int64((int64_t)(i % 1024u));
            BENCH_KEEP(value);
            int64_t number = scm_to_int64(value);
            require(number == (int64_t)(i % 1024u), "integer value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_SYMBOL:
        for (uint64_t i = 0; i < iterations; ++i) {
            size_t index = (size_t)bench_index(i);
            SCM value = scm_from_utf8_symbol(names[index]);
            require(scm_is_eq(value, symbols[index]), "interned identity");
            ++checksum;
        }
        break;
    case BENCH_BINDING:
        for (uint64_t i = 0; i < iterations; ++i) {
            size_t index = (size_t)bench_index(i);
            SCM variable = scm_c_lookup(names[index]);
            int64_t number = scm_to_int64(scm_variable_ref(variable));
            require(number == (int64_t)index, "binding value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_CALL:
        for (uint64_t i = 0; i < iterations; ++i) {
            SCM value = scm_c_catch(SCM_BOOL_T, invoke_identity, &call,
                                    catch_failure, &call, NULL, NULL);
            require(!call.failed, "protected call status");
            int64_t number = scm_to_int64(value);
            require(number == 41, "callback value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_NATIVE_CALL:
        for (uint64_t i = 0; i < iterations; ++i) {
            SCM argument = scm_from_int64((int64_t)(i % 1024u));
            BENCH_KEEP(argument);
            SCM value = scm_call_1(call.procedure, argument);
            int64_t number = scm_to_int64(value);
            require(number == (int64_t)(i % 1024u) + 1,
                    "native-call value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_PAIR:
        for (uint64_t i = 0; i < iterations; ++i) {
            int64_t number = scm_to_int64(scm_car(pair));
            require(scm_is_null(scm_cdr(pair)), "pair tail");
            require(number == 41, "pair value");
            checksum += (uint64_t)number;
        }
        break;
    case BENCH_LIST:
    case BENCH_LIST_LONG:
        for (uint64_t i = 0; i < iterations; ++i) {
            SCM cursor = list;
            int64_t length = test == BENCH_LIST ? BENCH_LIST_SHORT_LENGTH : BENCH_LIST_LONG_LENGTH;
            for (int64_t j = 0; j < length; ++j) {
                int64_t number = scm_to_int64(scm_car(cursor));
                require(number == j, "list element");
                checksum += (uint64_t)number;
                cursor = scm_cdr(cursor);
            }
            require(scm_is_null(cursor), "list terminator");
        }
        break;
    case BENCH_INVALID:
        require(0, "case");
    }
    require(bench_now(&end), "clock_gettime");
    require(checksum == bench_expected(test, iterations), "checksum");

    if (test == BENCH_SYMBOL)
        for (size_t i = 0; i < BENCH_BINDINGS; ++i) scm_gc_unprotect_object(symbols[i]);
    if (test == BENCH_CALL || test == BENCH_NATIVE_CALL) {
        scm_gc_unprotect_object(call.procedure);
        scm_gc_unprotect_object(call.argument);
    }
    if (test == BENCH_PAIR) scm_gc_unprotect_object(pair);
    if (test == BENCH_LIST) scm_gc_unprotect_object(list);

    char output[160];
    require(bench_format(output, sizeof(output), argv[1], iterations,
                         bench_elapsed(begin, end), checksum), "output");
    require(fputs(output, stdout) >= 0, "stdout");
    return EXIT_SUCCESS;
}
