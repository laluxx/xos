/// emit_compat.h — portable compatibility and diagnostics support
//// Public contract
/*
 * emit_compat.h — upstream base/ shims for the ported emit infrastructure.
 *
 * The the compatibility-facing emitter files (ir/eval.c, the ir/opt pass
 * family, ir/tv.c, native/machine/stack.c, ...) include two upstream headers
 * that describe the *process*, not the emitter:
 *
 *   base/compat.h  — platform shims (dlfcn, size arithmetic, alloc helpers)
 *   base/common.h  — env truthiness, colors, arena, progress locking, timers
 *
 * This layer must not depend on them: it is linked into the compiler driver
 * and into the standalone emit test binary. So the small set of primitives
 * those files actually use is reimplemented here, self-contained and with
 * the same semantics, and the two includes collapse to this one header.
 *
 */
#ifndef MONADC_EMIT_COMPAT_H
#define MONADC_EMIT_COMPAT_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EMIT_ARRAY_LEN(array) (sizeof(array) / sizeof((array)[0]))

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <time.h>
#endif

/* --- size arithmetic (base/compat.h) ---------------------------------- */

static inline bool emit_size_add_ok(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a)
    return false;
  if (out)
    *out = a + b;
  return true;
}

static inline bool emit_size_mul_ok(size_t a, size_t b, size_t *out) {
  if (a != 0 && b > SIZE_MAX / a)
    return false;
  if (out)
    *out = a * b;
  return true;
}

/* --- env truthiness (base/common.h) ------------------------------------
 * A variable is "set" unless it is empty or spells a negative. Kept
 * deliberately wider than the dump-color check in ir_internal.h: infra
 * files use it for opt-in feature gates. */

static inline unsigned char emit_ascii_lower(unsigned char c) {
  return c >= 'A' && c <= 'Z' ? (unsigned char)(c + ('a' - 'A')) : c;
}

static inline bool emit_ascii_ieq(const char *left, const char *right) {
  if (!left || !right)
    return false;
  while (*left && *right) {
    if (emit_ascii_lower((unsigned char)*left) !=
        emit_ascii_lower((unsigned char)*right))
      return false;
    ++left;
    ++right;
  }
  return *left == '\0' && *right == '\0';
}

static inline bool emit_env_truthy(const char *v) {
  return v && *v && strcmp(v, "0") != 0 && !emit_ascii_ieq(v, "false") &&
         !emit_ascii_ieq(v, "off") && !emit_ascii_ieq(v, "no") &&
         !emit_ascii_ieq(v, "never");
}

struct MonDiagnosticPolicy;

/* A backend invocation may supply its active diagnostic policy. The returned
 * prior pointer lets nested invocations restore the outer scope; emit parallel
 * workers inherit the scoped policy until their joined tasks complete. */
const struct MonDiagnosticPolicy *
emit_set_diagnostic_policy(const struct MonDiagnosticPolicy *policy);
const struct MonDiagnosticPolicy *emit_active_diagnostic_policy(void);
bool emit_json_diagnostics_active(void);
bool emit_debug_env_enabled(const char *name);

/* --- verbosity (base/common.h) -----------------------------------------
 * Pass pipelines report per-pass timings at level 1 and above. The emit layer
 * reads MONAD_EMIT_VERBOSE rather than a mutable global, so two pipelines in
 * one process cannot disagree about the level. */

static inline int emit_verbose_level(void) {
  if (emit_json_diagnostics_active())
    return 0;
  const char *flag = getenv("MONAD_EMIT_VERBOSE");
  if (!flag || !*flag)
    return 0;
  char *end = NULL;
  long v = strtol(flag, &end, 10);
  if (end && *end == '\0')
    return (int)v;
  return emit_env_truthy(flag) ? 1 : 0;
}

/* --- named feature gates (base/util.h) --------------------------------
 * Individual passes gate experimental behaviour on env vars. Same negative
 * spelling as the truthiness rule above. */

static inline bool emit_env_enabled(const char *name) {
  return name && emit_env_truthy(getenv(name));
}

/* --- malloc-family leaf classification (base/common.h) ----------------
 * The vectorizer asks whether a callee is an allocator, because replacing
 * an allocation with a vector one changes failure behavior. Classification
 * is on the leaf symbol name after stripping an optional "__" mangling. */

typedef enum {
  EMIT_BUILTIN_ALLOC_NONE = 0,
  EMIT_BUILTIN_ALLOC_MALLOC,
  EMIT_BUILTIN_ALLOC_CALLOC,
  EMIT_BUILTIN_ALLOC_REALLOC,
  EMIT_BUILTIN_ALLOC_FREE,
} emit_builtin_alloc_kind_t;

static inline const char *emit_tail_name(const char *name) {
  const char *tail = name ? strrchr(name, '.') : NULL;
  return tail ? tail + 1 : name;
}

static inline emit_builtin_alloc_kind_t
emit_builtin_alloc_kind(const char *name) {
  const char *leaf = emit_tail_name(name);
  if (!leaf)
    return EMIT_BUILTIN_ALLOC_NONE;
  if (strncmp(leaf, "__", 2) == 0)
    leaf += 2;
  if (strcmp(leaf, "malloc") == 0 || strcmp(leaf, "zalloc") == 0)
    return EMIT_BUILTIN_ALLOC_MALLOC;
  if (strcmp(leaf, "calloc") == 0)
    return EMIT_BUILTIN_ALLOC_CALLOC;
  if (strcmp(leaf, "realloc") == 0)
    return EMIT_BUILTIN_ALLOC_REALLOC;
  if (strcmp(leaf, "free") == 0)
    return EMIT_BUILTIN_ALLOC_FREE;
  return EMIT_BUILTIN_ALLOC_NONE;
}

/* --- monotonic clock (base/compat.h) ----------------------------------
 * Pass pipelines budget themselves with these. Nanoseconds on POSIX,
 * QueryPerformanceCounter ticks on Windows. */

typedef uint64_t emit_tick_t;

static inline emit_tick_t emit_ticks_now(void) {
#ifdef _WIN32
  LARGE_INTEGER counter;
  QueryPerformanceCounter(&counter);
  return (emit_tick_t)counter.QuadPart;
#elif defined(__APPLE__)
  return (emit_tick_t)mach_absolute_time();
#else
  struct timespec ts = {0};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (emit_tick_t)ts.tv_sec * 1000000000ull + (emit_tick_t)ts.tv_nsec;
#endif
}

static inline double emit_ticks_delta_sec(emit_tick_t start, emit_tick_t end) {
#ifdef _WIN32
  static LARGE_INTEGER freq;
  if (freq.QuadPart == 0)
    QueryPerformanceFrequency(&freq);
  if (freq.QuadPart <= 0)
    return 0.0;
  return (double)(end - start) / (double)freq.QuadPart;
#else
  return (double)(end - start) / 1000000000.0;
#endif
}

static inline double emit_ticks_elapsed_sec(emit_tick_t start) {
  return emit_ticks_delta_sec(start, emit_ticks_now());
}

static inline double emit_ticks_elapsed_ms(emit_tick_t start) {
  return emit_ticks_elapsed_sec(start) * 1000.0;
}

static inline double emit_ticks_delta_ms(emit_tick_t start, emit_tick_t end) {
  return emit_ticks_delta_sec(start, end) * 1000.0;
}

/* --- parallel-for (base/parallel.h) -----------------------------------
 * The passes fan out over independent functions and instruction ranges. The
 * emit layer stays portable and predictable by default: work below the
 * threshold runs inline on the calling thread, and MONAD_EMIT_PARALLEL=1
 * opts into threads. */

typedef bool (*emit_parallel_task_fn)(size_t index, void *ctx);

#define EMIT_PARALLEL_MIN_WORK 256u

static inline bool emit_parallel_enabled(size_t work_items) {
  return work_items >= EMIT_PARALLEL_MIN_WORK &&
         emit_env_enabled("MONAD_EMIT_PARALLEL");
}

bool emit_parallel_for(size_t count, size_t work_items,
                       emit_parallel_task_fn fn, void *ctx);

typedef struct {
  uint64_t regions;
  uint64_t tasks;
  uint64_t serial_regions;
} emit_parallel_stats_t;

void emit_parallel_stats(emit_parallel_stats_t *out);
void emit_parallel_stats_reset(void);

/* --- tracing (base/trace.h) --------------------------------------------
 * Pass traces are opt-in per channel. MONAD_EMIT_TRACE enables all emitter
 * traces; TRACE_FOO call-site keys map to MONAD_EMIT_TRACE_FOO externally. */

bool trace_enabled(const char *channel);
void trace_line(const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/* --- process symbol resolution (base/compat.h) -------------------------
 * Resolve a symbol exported by the current process without forcing POSIX
 * dlfcn headers on Windows callers. */

static inline void *emit_process_symbol(const char *name) {
  if (!name || !*name)
    return NULL;
#ifdef _WIN32
  HMODULE module = GetModuleHandleA(NULL);
  return module ? (void *)GetProcAddress(module, name) : NULL;
#else
  return dlsym(RTLD_DEFAULT, name);
#endif
}

/* --- logging levels (base/common.h) ------------------------------------
 * The infra files log diagnostics through these; emit routes them all to a
 * caller-supplied sink so the layer stays frontend-free. Level filtering is
 * controlled by MONAD_EMIT_LOG (empty/0 disables). */

typedef enum {
  EMIT_LOG_DEBUG = 0,
  EMIT_LOG_INFO,
  EMIT_LOG_WARN,
  EMIT_LOG_ERR,
  EMIT_LOG_SUCCESS
} emit_log_level_t;

typedef void (*emit_log_sink_t)(emit_log_level_t level, const char *msg,
                                void *ctx);

void emit_log_set_sink(emit_log_sink_t sink, void *ctx);
void emit_log_emit(emit_log_level_t level, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
bool emit_log_enabled(emit_log_level_t level);

#define EMIT_LOG_V1(level, ...)                                                \
  do {                                                                         \
    if (emit_log_enabled((level)))                                             \
      emit_log_emit((level), __VA_ARGS__);                                     \
  } while (0)

#define EMIT_LOG_V2(level, ...) EMIT_LOG_V1(level, __VA_ARGS__)
#define EMIT_LOG_V3(level, ...) EMIT_LOG_V1(level, __VA_ARGS__)

#endif /* MONADC_EMIT_COMPAT_H */
