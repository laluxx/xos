#ifndef MONAD_COMPARE_COMMON_H
#define MONAD_COMPARE_COMMON_H

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BENCH_BINDINGS 8192u
#define BENCH_NAME_CAPACITY 32u
#define BENCH_LIST_SHORT_LENGTH 32u
#define BENCH_LIST_LONG_LENGTH 256u
/* The largest per-operation checksum is the 256-cell list sum (32,640).
 * This also fits Emacs' signed iteration argument on supported 64-bit hosts. */
#define BENCH_MAX_ITERATIONS (UINT64_MAX / 32640u)

/* Prevent a compiler from folding round trips of known integer constants
 * into the checksum. Call it on corresponding boxed values in every backend. */
#if defined(__GNUC__) || defined(__clang__)
#  define BENCH_KEEP(value) __asm__ volatile("" : "+r"(value) : : "memory")
#else
#  define BENCH_KEEP(value) ((void)(&(value)))
#endif

typedef enum bench_case {
    BENCH_INTEGER,
    BENCH_SYMBOL,
    BENCH_BINDING,
    BENCH_CALL,
    BENCH_NATIVE_CALL,
    BENCH_PAIR,
    BENCH_LIST,
    BENCH_LIST_LONG,
    BENCH_INVALID
} bench_case_t;

static inline bench_case_t bench_case_parse(const char *name) {
    static const char *const names[] = {
        "integer-roundtrip", "symbol-intern", "binding-read",
        "protected-call", "native-call", "pair-read", "list-walk",
        "list-walk-256"
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (strcmp(name, names[i]) == 0) return (bench_case_t)i;
    return BENCH_INVALID;
}

static inline int bench_parse_iterations(const char *input, uint64_t *iterations) {
    char *end = NULL;
    if (input[0] < '0' || input[0] > '9') return 0;
    errno = 0;
    uintmax_t result = strtoumax(input, &end, 10);
    if (errno || !end || *end || !result || result > BENCH_MAX_ITERATIONS) return 0;
    *iterations = (uint64_t)result;
    return 1;
}

static inline uint64_t bench_index(uint64_t iteration) {
    return ((iteration % BENCH_BINDINGS) * 4051u) % BENCH_BINDINGS;
}

static inline void bench_names_init(char names[BENCH_BINDINGS][BENCH_NAME_CAPACITY]) {
    for (size_t i = 0; i < BENCH_BINDINGS; ++i)
        (void)snprintf(names[i], BENCH_NAME_CAPACITY, "bench-%05zu", i);
}

static inline uint64_t bench_expected(bench_case_t test, uint64_t iterations) {
    if (test == BENCH_INTEGER) {
        uint64_t remainder = iterations % 1024u;
        return (iterations / 1024u) * (1023u * 1024u / 2u) +
            remainder * (remainder - (remainder != 0)) / 2u;
    }
    if (test == BENCH_SYMBOL) return iterations;
    if (test == BENCH_BINDING) {
        uint64_t result = (iterations / BENCH_BINDINGS) *
            (UINT64_C(8191) * BENCH_BINDINGS / 2u);
        for (uint64_t i = 0; i < iterations % BENCH_BINDINGS; ++i)
            result += bench_index(i);
        return result;
    }
    if (test == BENCH_LIST) return iterations * 496u;
    if (test == BENCH_LIST_LONG) return iterations * 32640u;
    if (test == BENCH_NATIVE_CALL) {
        uint64_t remainder = iterations % 1024u;
        uint64_t roundtrip = (iterations / 1024u) * (1023u * 1024u / 2u) +
            remainder * (remainder - (remainder != 0)) / 2u;
        return roundtrip + iterations;
    }
    return iterations * 41u;
}

static inline int bench_now(struct timespec *time) {
    return clock_gettime(CLOCK_MONOTONIC, time) == 0;
}

static inline uint64_t bench_elapsed(struct timespec begin, struct timespec end) {
    int64_t seconds = (int64_t)end.tv_sec - (int64_t)begin.tv_sec;
    int64_t nanos = (int64_t)end.tv_nsec - (int64_t)begin.tv_nsec;
    return (uint64_t)(seconds * INT64_C(1000000000) + nanos);
}

static inline int bench_format(char *output, size_t size, const char *name,
                               uint64_t iterations, uint64_t elapsed, uint64_t checksum) {
    int count = snprintf(output, size, "BENCH %s %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                         name, iterations, elapsed, checksum);
    return count > 0 && (size_t)count < size;
}

#endif
