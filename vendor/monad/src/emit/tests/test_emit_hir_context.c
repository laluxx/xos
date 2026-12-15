/// test_emit_hir_context.c — owner-scoped optimizer state and parallel policy
/// isolation
//// Context, inliner, PGO and atomic-module regression contracts
#include "hir_sexp.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *source =
    "(equation worker (params (x Int)) "
    "(guard (ge (ref x Int) (int 0)) "
    "(add (ref x Int) (int 17)) (sub (int 17) (ref x Int))))";

static bool make_body(hir_func_t *body) {
  hir_sem_tree_t tree = {0};
  char err[256] = {0};
  bool ok = hir_sem_parse_sexp(source, &tree, err, sizeof(err)) &&
            hir_sem_lower(&tree, body, err, sizeof(err));
  hir_sem_free(&tree);
  if (!ok)
    fprintf(stderr, "context fixture: %s\n", err);
  return ok;
}
static bool evaluate(const hir_func_t *body) {
  for (int64_t x = -7; x <= 7; x++) {
    int64_t locals[16] = {x};
    ir_eval_result_t result = {0};
    char err[256] = {0};
    int64_t expected = x >= 0 ? x + 17 : 17 - x;
    bool ok = ir_eval(body, locals, 16, 10000, &result, err, sizeof(err)) &&
              result.returned && result.result == expected;
    ir_eval_result_free(&result);
    if (!ok) {
      fprintf(stderr, "context evaluator x=%lld: %s\n", (long long)x, err);
      return false;
    }
  }
  return true;
}
typedef struct {
  int id;
  pthread_barrier_t *barrier;
  unsigned calls;
  bool ok;
} worker_t;
static bool observe_oracle(const ir_func_t *f, const char *name, void *data) {
  worker_t *worker = data;
  (void)f;
  if (!name || !worker || !ir_opt_context_current()->oracle_userdata ||
      ir_opt_context_current()->oracle_userdata != data ||
      native_fast_math() != (bool)(worker->id & 1))
    return false;
  worker->calls++;
  return true;
}
static void *worker_main(void *opaque) {
  worker_t *w = opaque;
  ir_opt_context_t ctx;
  ir_opt_context_init(&ctx);
  ctx.verify_each_pass = true;
  ctx.per_pass_oracle = true;
  ctx.oracle_fn = observe_oracle;
  ctx.oracle_userdata = w;
  ctx.fast_math = (bool)(w->id & 1);
  if (!ir_opt_context_set_pass_controls(&ctx, w->id & 1 ? "const_fold" : "",
                                        "copy_prop"))
    return NULL;
  ir_opt_context_t *default_ctx = ir_opt_context_current();
  native_profile_set_runtime((uint64_t)(w->id + 10), (uint64_t)(w->id + 100));
  native_set_fast_math(!(bool)(w->id & 1));
  pthread_barrier_wait(w->barrier);
  if (native_profile_edges() != (uint64_t)(w->id + 10) ||
      native_profile_steps() != (uint64_t)(w->id + 100))
    return NULL;
  for (int rep = 0; rep < 24; rep++) {
    hir_func_t f = {0};
    ir_opt_stats_t stats = {0};
    if (!make_body(&f)) {
      ir_func_free(&f);
      return NULL;
    }
    bool ok = ir_optimize_in_context(&ctx, &f, &stats, 2) &&
              ir_opt_context_current() == default_ctx &&
              native_fast_math() == !(bool)(w->id & 1) && evaluate(&f) &&
              stats.pass_count > 0;
    ir_func_free(&f);
    if (!ok)
      return NULL;
  }
  w->ok = w->calls >= 24;
  ir_eval_thread_cleanup();
  return NULL;
}
static bool failing_oracle(const ir_func_t *f, const char *name, void *ctx) {
  (void)f;
  (void)name;
  (void)ctx;
  return false;
}
static bool fail_atomic(void) {
  hir_func_t body = {0};
  hir_module_t m = {0};
  char err[512] = {0};
  unsigned char before[32] = {0}, after[32] = {0};
  bool ok = false;
  if (!make_body(&body) ||
      !hir_module_add(&m, "worker", &body, err, sizeof(err)) ||
      !hir_module_set_entry(&m, "worker", err, sizeof(err)) ||
      !hir_module_digest(&m, before, err, sizeof(err)))
    goto done;
  ir_opt_context_t ctx;
  ir_opt_context_init(&ctx);
  ctx.per_pass_oracle = true;
  ctx.oracle_fn = failing_oracle;
  if (hir_module_optimize_context(&m, 2, &ctx, err, sizeof(err)))
    goto done;
  if (ctx.inline_callees != NULL || ctx.inline_callee_count != 0 ||
      !hir_module_digest(&m, after, err, sizeof(err)) ||
      memcmp(before, after, sizeof before) != 0)
    goto done;
  ctx.per_pass_oracle = false;
  ctx.oracle_fn = NULL;
  if (!hir_module_optimize_context(&m, 2, &ctx, err, sizeof(err)))
    goto done;
  ok = evaluate(hir_module_find(&m, "worker"));
done:
  if (!ok)
    fprintf(stderr, "module context transaction failed: %s\n", err);
  hir_module_free(&m);
  ir_func_free(&body);
  ir_eval_thread_cleanup();
  return ok;
}
int main(int argc, char **argv) {
  (void)argv;
  if (argc != 1)
    return 1;
  enum { THREADS = 4 };
  pthread_t threads[THREADS];
  worker_t workers[THREADS] = {0};
  pthread_barrier_t barrier;
  if (pthread_barrier_init(&barrier, NULL, THREADS))
    return 1;
  int launched = 0, rc = 0;
  for (int k = 0; k < THREADS; k++) {
    workers[k].id = k;
    workers[k].barrier = &barrier;
    if (pthread_create(&threads[k], NULL, worker_main, &workers[k])) {
      /* A partial barrier cannot release: the setup itself must be checked
       * on the normal build host before adding further worker work. */
      fprintf(stderr, "pthread_create failed\n");
      return 1;
    }
    launched++;
  }
  for (int k = 0; k < launched; k++)
    pthread_join(threads[k], NULL);
  pthread_barrier_destroy(&barrier);
  for (int k = 0; k < THREADS; k++)
    if (!workers[k].ok) {
      fprintf(stderr, "context worker %d failed, calls %u\n", k,
              workers[k].calls);
      rc = 1;
    }
  if (rc || !fail_atomic())
    return 1;
  puts("HIR context: 4 parallel policies, 96 runs, thread-local PGO, atomic "
       "modules OK");
  return 0;
}
