/// emit_parallel.c — parallel execution shim
//// Implementation
/*
 * emit_parallel.c — portable fan-out behind emit_compat.h's parallel-for.
 *
 * The optimization passes call emit_parallel_for() over independent work
 * items: separate IR functions, or disjoint instruction ranges within one
 * function. The only guarantee they rely on is that every index is visited
 * exactly once and that the first failing task aborts.
 *
 * Serial is the default. Real builds are dominated by small functions, so
 * thread setup would cost more than it saves, and a serial pass keeps a
 * backtrace meaningful. MONAD_EMIT_PARALLEL=1 turns on a bounded worker pool
 * for the large sweeps (whole-program const folding, loop vectorization).
 *
 */
#include "emit_compat.h"

#include <stdatomic.h>
#if !defined(_WIN32) && defined(__unix__)
#include <pthread.h>
#define EMIT_HAVE_PTHREADS 1
#endif

#define EMIT_PARALLEL_MAX_THREADS 16

static emit_parallel_stats_t stats;
static _Atomic uint64_t region_count;
static _Atomic uint64_t task_count;
static _Atomic uint64_t serial_count;

void emit_parallel_stats(emit_parallel_stats_t *out) {
  if (!out)
    return;
  out->regions = atomic_load_explicit(&region_count, memory_order_relaxed);
  out->tasks = atomic_load_explicit(&task_count, memory_order_relaxed);
  out->serial_regions =
      atomic_load_explicit(&serial_count, memory_order_relaxed);
  (void)stats;
}

void emit_parallel_stats_reset(void) {
  atomic_store_explicit(&region_count, 0, memory_order_relaxed);
  atomic_store_explicit(&task_count, 0, memory_order_relaxed);
  atomic_store_explicit(&serial_count, 0, memory_order_relaxed);
}

static bool emit_parallel_serial(size_t count, emit_parallel_task_fn fn,
                                 void *ctx) {
  for (size_t i = 0; i < count; ++i)
    if (!fn(i, ctx))
      return false;
  return true;
}

#ifdef EMIT_HAVE_PTHREADS
typedef struct {
  emit_parallel_task_fn fn;
  void *ctx;
  size_t count;
  size_t lo;
  size_t hi;
  _Atomic int *failed;
  const struct MonDiagnosticPolicy *diagnostic_policy;
} emit_parallel_job_t;

static void *emit_parallel_worker(void *arg) {
  emit_parallel_job_t *job = (emit_parallel_job_t *)arg;
  const struct MonDiagnosticPolicy *previous =
      emit_set_diagnostic_policy(job->diagnostic_policy);
  for (size_t i = job->lo; i < job->hi; ++i) {
    if (atomic_load_explicit(job->failed, memory_order_relaxed))
      break;
    if (!job->fn(i, job->ctx))
      atomic_store_explicit(job->failed, 1, memory_order_relaxed);
  }
  (void)emit_set_diagnostic_policy(previous);
  return NULL;
}
#endif

bool emit_parallel_for(size_t count, size_t work_items,
                       emit_parallel_task_fn fn, void *ctx) {
  if (!fn)
    return false;
  atomic_fetch_add_explicit(&region_count, 1, memory_order_relaxed);
  atomic_fetch_add_explicit(&task_count, count, memory_order_relaxed);

  if (count < 2 || !emit_parallel_enabled(work_items)) {
    atomic_fetch_add_explicit(&serial_count, 1, memory_order_relaxed);
    return emit_parallel_serial(count, fn, ctx);
  }

#ifdef EMIT_HAVE_PTHREADS
  {
    _Atomic int failed = 0;
    size_t workers = EMIT_PARALLEL_MAX_THREADS;
    if (workers > count)
      workers = count;
    /*
     * Static contiguous chunks: the passes write per-index, so a contiguous
     * partition keeps each worker's stores sequential in memory.
     */
    size_t chunk = (count + workers - 1) / workers;
    const struct MonDiagnosticPolicy *diagnostic_policy =
        emit_active_diagnostic_policy();

    pthread_t tids[EMIT_PARALLEL_MAX_THREADS];
    emit_parallel_job_t jobs[EMIT_PARALLEL_MAX_THREADS];
    unsigned started = 0;
    for (size_t w = 1; w < workers; ++w) {
      size_t lo = w * chunk;
      if (lo >= count)
        break;
      size_t hi = lo + chunk;
      if (hi > count)
        hi = count;
      jobs[started] = (emit_parallel_job_t){
          fn, ctx, count, lo, hi, &failed, diagnostic_policy};
      if (pthread_create(&tids[started], NULL, emit_parallel_worker,
                         &jobs[started]) != 0)
        break;
      started++;
    }
    /* This thread takes chunk zero instead of idling on a join. */
    for (size_t i = 0; i < chunk; ++i) {
      if (atomic_load_explicit(&failed, memory_order_relaxed))
        break;
      if (!fn(i, ctx))
        atomic_store_explicit(&failed, 1, memory_order_relaxed);
    }
    for (unsigned w = 0; w < started; ++w)
      pthread_join(tids[w], NULL);
    return !atomic_load_explicit(&failed, memory_order_relaxed);
  }
#else
  return emit_parallel_serial(count, fn, ctx);
#endif
}
