/// opt_pipeline.c — IR optimization pass: pipeline
//// Implementation
/*
 * IR optimization pipeline: sequences passes in order, manages
 * per-pass verification, statistics, and early-stop diagnostics.
 *
 * O1 passes: const_fold, sccp, copy_prop, cse, peephole, cfg_simplify,
 *   dce, licm, strength_reduce, alias_store_sink, null_align_facts,
 *   bounds_check_elim, redundant_load_elim.
 *
 * O2 adds: loop_rotate, scev_lite, irce, loop_idiom, loop_interchange,
 *   loop_versioning, loop_predication, loop_unswitch, loop_vectorize,
 *   iv_elim, loop_unroll, inline_general, inline_small.
 *
 * O3 adds: slp_vectorize, unroll_jam, softpipe_rewrite,
 *   tbuf_private_object, sroa, dead_store_elim,
 *   adce, icp_profile, block_layout.
 *
 * NOP bloat: licm and alias_store_sink (the loop-phase NOP producers)
 * are followed by compact-if-sparse, which drains IR_NOPs
 * immediately so the instruction array doesn't grow across loop passes;
 * other phase tails already compact.
 *
 * References:
 *  QBE (https://c9x.me/git/qbe.git, e786f06032fefa2e3790d6b1c9e31ed138f475a6)
 *   — compact, independently verifiable CFG/SSA pass boundaries. This
 *   pipeline is independently maintained here; no QBE source is incorporated.
 *  Cooper & Torczon — Engineering a Compiler, 2nd Ed., Ch.9
 *   (pass ordering, dataflow analysis structure).
 *  Muchnick — Advanced Compiler Design and Implementation, Ch.12
 *   (phase coupling, pass dependencies).
 *  LLVM — Pass Manager Documentation (llvm.org/docs/Passes.html)
 *   (canonical O2 pipeline order).
 *
 */
#include "emit_compat.h"
#include "emit_internal.h"
#include "ir_internal.h"
#include "opt_loop.h"
#include "opt_util.h"

#include "../compiler_diagnostic.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Policies are call-scoped. An implicit thread-local context preserves the
 * old set_* API without leaking controls between independent threads. */
static _Thread_local ir_opt_context_t default_opt_ctx = {.cf_mem2reg_enabled =
                                                             true};
static _Thread_local ir_opt_context_t *active_opt_ctx;
ir_opt_context_t *ir_opt_context_current(void) {
  return active_opt_ctx ? active_opt_ctx : &default_opt_ctx;
}
void ir_opt_context_init(ir_opt_context_t *ctx) {
  if (ctx) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->cf_mem2reg_enabled = true;
  }
}
static bool control_name_copy(char dst[IR_OPT_CONTROL_NAME_CAP],
                              const char *src) {
  size_t n = src ? strlen(src) : 0;
  if (n >= IR_OPT_CONTROL_NAME_CAP)
    return false;
  memset(dst, 0, IR_OPT_CONTROL_NAME_CAP);
  if (n)
    memcpy(dst, src, n);
  return true;
}
bool ir_opt_context_set_pass_controls(ir_opt_context_t *ctx,
                                      const char *disable, const char *stop) {
  if (!ctx || (disable && strlen(disable) >= IR_OPT_CONTROL_NAME_CAP) ||
      (stop && strlen(stop) >= IR_OPT_CONTROL_NAME_CAP))
    return false;
  char d[IR_OPT_CONTROL_NAME_CAP], s[IR_OPT_CONTROL_NAME_CAP];
  if (!control_name_copy(d, disable) || !control_name_copy(s, stop))
    return false;
  memcpy(ctx->disabled_pass, d, sizeof(d));
  memcpy(ctx->stop_after_pass, s, sizeof(s));
  return true;
}
void ir_opt_context_set_inline_callees(ir_opt_context_t *ctx,
                                       const ir_inline_callee_t *callees,
                                       size_t count) {
  if (!ctx)
    return;
  ctx->inline_callees = callees;
  ctx->inline_callee_count = callees ? count : 0;
}
#define ir_disabled_pass (ir_opt_context_current()->disabled_pass)
#define ir_stop_after_pass (ir_opt_context_current()->stop_after_pass)
#define ir_pass_stopped (ir_opt_context_current()->pass_stopped)
#define ir_verify_each_pass (ir_opt_context_current()->verify_each_pass)
#define ir_per_pass_oracle (ir_opt_context_current()->per_pass_oracle)
#define ir_oracle_fn (ir_opt_context_current()->oracle_fn)
#define ir_oracle_userdata (ir_opt_context_current()->oracle_userdata)
#define ir_tv_trials (ir_opt_context_current()->tv_trials)
#define ir_cf_mem2reg_enabled (ir_opt_context_current()->cf_mem2reg_enabled)
#define ir_preserve_phis (ir_opt_context_current()->preserve_phis)

typedef enum {
#define MONAD_OPT_PASS(id, fn, name) IR_PASS_##id,
#include "opt_pass_catalog.def"
#undef MONAD_OPT_PASS
  IR_PASS_COUNT
} ir_pass_id_t;

typedef struct {
  bool (*run)(ir_func_t *);
  const char *name;
} ir_pass_descriptor_t;

//// Pass catalog
static const ir_pass_descriptor_t ir_pass_catalog[IR_PASS_COUNT] = {
#define MONAD_OPT_PASS(id, fn, name) [IR_PASS_##id] = {fn, name},
#include "opt_pass_catalog.def"
#undef MONAD_OPT_PASS
};

static const ir_pass_descriptor_t *ir_pass_descriptor(ir_pass_id_t pass) {
  if (pass < 0 || pass >= IR_PASS_COUNT)
    return NULL;
  return &ir_pass_catalog[pass];
}

bool ir_pass_catalog_verify(char *err, size_t err_len) {
  for (size_t i = 0; i < IR_PASS_COUNT; ++i) {
    const ir_pass_descriptor_t *pass = &ir_pass_catalog[i];
    if (!pass->run || !pass->name || !pass->name[0])
      return ir_err(err, err_len,
                    "emit pass catalog: incomplete descriptor at %zu", i);
    for (size_t j = 0; j < i; ++j) {
      if (pass->run == ir_pass_catalog[j].run)
        return ir_err(err, err_len,
                      "emit pass catalog: duplicate implementation for %s/%s",
                      ir_pass_catalog[j].name, pass->name);
      if (strcmp(pass->name, ir_pass_catalog[j].name) == 0)
        return ir_err(err, err_len, "emit pass catalog: duplicate pass name %s",
                      pass->name);
    }
  }
  if (err && err_len)
    err[0] = '\0';
  return true;
}

//// Pipeline controls and proof checkpoints
void ir_set_pass_controls(const char *disable_pass, const char *stop_after) {
  (void)ir_opt_context_set_pass_controls(ir_opt_context_current(), disable_pass,
                                         stop_after);
}

void ir_set_verify_each_pass(bool enable) { ir_verify_each_pass = enable; }

void ir_set_per_pass_oracle(bool enable, ir_per_pass_oracle_fn fn,
                            void *userdata) {
  ir_per_pass_oracle = enable;
  ir_oracle_fn = enable ? fn : NULL;
  ir_oracle_userdata = enable ? userdata : NULL;
}

void ir_set_tv_seed(int trials) { ir_tv_trials = trials > 0 ? trials : 0; }

static void ir_emit_internal_diagnostic(const char *message) {
  (void)mon_diag_emit(stderr, NULL,
                      MON_DIAG_INTERNAL_NATIVE_OPTIMIZATION_FAILED, NULL, 0, 0,
                      0, 0, message);
}

static bool ir_oracle_checkpoint(const ir_func_t *f, const char *pass_name) {
  if (!ir_per_pass_oracle || !ir_oracle_fn)
    return true;
  bool ok = ir_oracle_fn(f, pass_name, ir_oracle_userdata);
  if (!ok) {
    char message[512];
    snprintf(message, sizeof(message), "per-pass oracle failed after %s",
             pass_name ? pass_name : "pass");
    ir_emit_internal_diagnostic(message);
  }
  return ok;
}

static bool ir_tv_checkpoint(const ir_func_t *before, const ir_func_t *after,
                             const char *pass_name) {
  if (ir_tv_trials <= 0 || !before || !after)
    return true;
  char err[256] = {0};
  /*
   * Prefer SMT (Z3) for pure straight-line; multi-input covers CFG.
   */
  bool ok = ir_tv_smt_equiv(before, after, err, sizeof(err));
  if (!ok && err[0] == '\0')
    ok =
        ir_tv_equiv_straightline(before, after, ir_tv_trials, err, sizeof(err));
  if (ok)
    return true;
  char message[768];
  snprintf(message, sizeof(message),
           "translation validation failed after %s: %s",
           pass_name ? pass_name : "pass", err[0] ? err : "mismatch");
  ir_emit_internal_diagnostic(message);
  return false;
}

static bool ir_verify_checkpoint(ir_func_t *f, const char *pass_name) {
  if (!ir_verify_each_pass)
    return true;
  char err[256] = {0};
  if (ir_verify(f, err, sizeof(err)))
    return true;
  char message[768];
  snprintf(message, sizeof(message), "verification failed after %s: %s",
           pass_name ? pass_name : "pass", err[0] ? err : "unknown error");
  ir_emit_internal_diagnostic(message);
  return false;
}

static bool ir_pass_is_skipped(ir_pass_id_t pass) {
  if (ir_pass_stopped)
    return true;
  const ir_pass_descriptor_t *desc = ir_pass_descriptor(pass);
  const char *name = desc ? desc->name : "unknown";
  return ir_disabled_pass[0] && strcmp(ir_disabled_pass, name) == 0;
}

static void ir_finish_pass(ir_pass_id_t pass) {
  const ir_pass_descriptor_t *desc = ir_pass_descriptor(pass);
  const char *name = desc ? desc->name : "unknown";
  if (ir_stop_after_pass[0] && strcmp(ir_stop_after_pass, name) == 0)
    ir_pass_stopped = true;
}

static bool timed_pass(ir_func_t *f, ir_pass_id_t pass, double *out_ms) {
  if (!f) {
    if (out_ms)
      *out_ms = 0;
    return false;
  }
  if (ir_pass_is_skipped(pass)) {
    if (out_ms)
      *out_ms = 0;
    /*
     * A stop_after target that is also disabled must still end the
     * pipeline here; otherwise the marker never sets and every later
     * pass silently runs.
     */
    ir_finish_pass(pass);
    return true;
  }
  const ir_pass_descriptor_t *desc = ir_pass_descriptor(pass);
  if (!desc || !desc->run)
    return false;
  const char *name = desc->name;
  ir_func_t before = {0};
  bool want_tv = ir_tv_trials > 0;
  if (want_tv && !ir_func_clone(f, &before)) {
    if (out_ms)
      *out_ms = 0;
    return false;
  }
  emit_tick_t t0 = emit_ticks_now();
  bool ok = desc->run(f);
  if (ok)
    ir_refresh_metadata(f);
  if (ok)
    ok = ir_verify_checkpoint(f, name);
  if (ok)
    ok = ir_tv_checkpoint(&before, f, name);
  if (ok)
    ok = ir_oracle_checkpoint(f, name);
  if (!ok && trace_enabled("TRACE_PASS_FAIL"))
    trace_line("PASS_FAIL", "ir pass '%s' failed (insts=%zu values=%d)", name,
               f->len, f->next_value);
  if (out_ms)
    *out_ms = emit_ticks_elapsed_ms(t0);
  if (ok)
    ir_finish_pass(pass);
  ir_func_free(&before);
  return ok;
}

void ir_set_cf_mem2reg_enabled(bool enable) { ir_cf_mem2reg_enabled = enable; }

void ir_set_preserve_phis(bool preserve) { ir_preserve_phis = preserve; }

bool ir_get_preserve_phis(void) { return ir_preserve_phis; }

static bool ir_pass_control_valid(const char *name) {
  if (!name || !name[0] || strcmp(name, "scalar_cleanup") == 0)
    return true;
  for (size_t i = 0; i < IR_PASS_COUNT; ++i)
    if (strcmp(name, ir_pass_catalog[i].name) == 0)
      return true;
  return false;
}

//// Optimization pipeline driver
static bool ir_optimize_pipeline(ir_func_t *f, ir_opt_stats_t *stats,
                                 int opt_level, FILE *dump);

bool ir_optimize_with_stats(ir_func_t *f, ir_opt_stats_t *stats,
                            int opt_level) {
  return ir_optimize_pipeline(f, stats, opt_level, NULL);
}

bool ir_optimize(ir_func_t *f, int opt_level) {
  return ir_optimize_with_stats(f, NULL, opt_level);
}
bool ir_optimize_in_context(ir_opt_context_t *ctx, ir_func_t *f,
                            ir_opt_stats_t *stats, int opt_level) {
  if (!ctx || !f)
    return false;
  ir_opt_context_t *previous = active_opt_ctx;
  bool previous_fast_math = native_fast_math();
  active_opt_ctx = ctx;
  bool ok = ir_optimize_pipeline(f, stats, opt_level, NULL);
  active_opt_ctx = previous;
  native_set_fast_math(previous_fast_math);
  return ok;
}

static bool timed_pass_verified(ir_func_t *f, ir_pass_id_t pass, double *out_ms,
                                FILE *dump, bool *ok) {
  const ir_pass_descriptor_t *desc = ir_pass_descriptor(pass);
  if (!desc || !desc->run) {
    *ok = false;
    return false;
  }
  const char *pass_name = desc->name;
  char tag[64];
  ir_pass_tag(tag, sizeof(tag), pass_name);
  if (ir_pass_is_skipped(pass)) {
    if (out_ms)
      *out_ms = 0;
    if (dump)
      fprintf(dump, "· %s  skip\n", tag);
    return true;
  }
  size_t before_insts = f ? f->len : 0;
  int before_values = f ? f->next_value : 0;
  size_t before_blocks = ir_block_count(f);
  uint64_t before = ir_debug_fingerprint(f);
  ir_func_t tv_before = {0};
  ir_func_t dump_before = {0};
  bool want_tv = ir_tv_trials > 0;
  bool want_dump_diff = dump != NULL;
  if (want_tv && !ir_func_clone(f, &tv_before)) {
    *ok = false;
    if (out_ms)
      *out_ms = 0;
    return false;
  }
  if (want_dump_diff && !ir_func_clone(f, &dump_before)) {
    ir_func_free(&tv_before);
    *ok = false;
    if (out_ms)
      *out_ms = 0;
    return false;
  }
  emit_tick_t t0 = emit_ticks_now();
  *ok = desc->run(f);
  if (*ok)
    ir_refresh_metadata(f);
  if (out_ms)
    *out_ms = emit_ticks_elapsed_ms(t0);
  if (*ok) {
    char vbuf[256] = {0};
    if (!ir_verify(f, vbuf, sizeof(vbuf))) {
      /*
       * A folding pass may make a formerly reachable successor dead. That is
       * a normal transient CFG state, not a verifier escape hatch: normalize
       * it before the checkpoint, then require the strict verifier to pass.
       */
      if (strstr(vbuf, "unreachable CFG block") && ir_cfg_simplify(f)) {
        ir_refresh_metadata(f);
        memset(vbuf, 0, sizeof(vbuf));
      }
      if (!ir_verify(f, vbuf, sizeof(vbuf))) {
        if (dump)
          fprintf(dump, "· %s  VERIFY FAIL: %s\n", tag, vbuf);
        *ok = false;
      }
    }
  }
  if (*ok)
    *ok = ir_tv_checkpoint(&tv_before, f, pass_name);
  if (*ok)
    *ok = ir_oracle_checkpoint(f, pass_name);
  ir_func_free(&tv_before);
  if (dump) {
    size_t after_blocks = ir_block_count(f);
    uint64_t after = ir_debug_fingerprint(f);
    double ms = out_ms ? *out_ms : emit_ticks_elapsed_ms(t0);
    bool changed = before != after;
    /*
     * One compact status line: · <cfg-simplify>  Δ i25 b6→5  0.0ms
     */
    fprintf(dump, "· %s  ", tag);
    if (!changed) {
      fprintf(dump, "·  %.2fms\n", ms);
    } else {
      fprintf(dump, "Δ");
      if (before_insts != (f ? f->len : 0))
        fprintf(dump, " i%zu→%zu", before_insts, f ? f->len : 0);
      int after_values = f ? f->next_value : 0;
      if (before_values != after_values)
        fprintf(dump, " v%d→%d", before_values, after_values);
      if (before_blocks != after_blocks)
        fprintf(dump, " b%zu→%zu", before_blocks, after_blocks);
      if (before_insts == (f ? f->len : 0) && before_values == after_values &&
          before_blocks == after_blocks)
        fprintf(dump, " fp");
      fprintf(dump, "  %.2fms\n", ms);
      /*
       * Compact per-line diff instead of full IR re-dump.
       */
      ir_dump_diff(dump, &dump_before, f, tag);
    }
  }
  ir_func_free(&dump_before);
  if (*ok)
    ir_finish_pass(pass);
  return *ok;
}

static void ir_stats_append(ir_opt_stats_t *stats, const char *name, double ms,
                            size_t before_insts, size_t after_insts,
                            int before_values, int after_values,
                            size_t before_blocks, size_t after_blocks) {
  if (!stats)
    return;
  stats->total_time_ms += ms;
  if (stats->pass_count >= IR_MAX_PASS_STATS)
    return;
  stats->passes[stats->pass_count++] =
      (ir_pass_stat_t){.name = name,
                       .time_ms = ms,
                       .before_insts = before_insts,
                       .after_insts = after_insts,
                       .before_values = before_values,
                       .after_values = after_values,
                       .before_blocks = before_blocks,
                       .after_blocks = after_blocks};
}

/*
 * Shared O0–O3 pipeline. dump!=NULL enables verified+compact-diff mode.
 */
static bool ir_run_pass(ir_func_t *f, ir_pass_id_t pass, ir_opt_stats_t *stats,
                        FILE *dump, bool *ok) {
  bool skipped = ir_pass_is_skipped(pass);
  size_t before = f ? f->len : 0;
  int before_values = f ? f->next_value : 0;
  size_t before_blocks = ir_block_count(f);
  double ms = 0;
  bool r = dump ? timed_pass_verified(f, pass, &ms, dump, ok)
                : timed_pass(f, pass, &ms);
  if (!r)
    *ok = false;
  if (!skipped)
    ir_stats_append(stats, ir_pass_catalog[pass].name, ms, before,
                    f ? f->len : 0, before_values, f ? f->next_value : 0,
                    before_blocks, ir_block_count(f));
  return r;
}

static bool ir_run_seq(ir_func_t *f, const ir_pass_id_t *passes, size_t n,
                       ir_opt_stats_t *stats, FILE *dump, bool *ok) {
  for (size_t i = 0; i < n && *ok; ++i)
    if (!ir_run_pass(f, passes[i], stats, dump, ok))
      return false;
  return *ok;
}

static bool ir_run_finish_scalar(ir_func_t *f, ir_opt_stats_t *stats,
                                 FILE *dump, bool *ok) {
  if (!f || !ok)
    return false;
  if (!*ok || ir_pass_stopped)
    return *ok;
  if (ir_disabled_pass[0] && strcmp(ir_disabled_pass, "scalar_cleanup") == 0) {
    if (dump)
      fprintf(dump, "· <scalar-cleanup>  skip\n");
    return true;
  }

  bool has_cf = ir_has_control_flow(f);
  bool has_locals = ir_has_local_mem(f);
  if (f->len <= 2 && !has_locals && !has_cf) {
    ir_run_pass(f, IR_PASS_COMPACT, stats, dump, ok);
  } else {
    static const ir_pass_id_t base[] = {IR_PASS_CONST_FOLD,
                                        IR_PASS_STRENGTH_REDUCE,
                                        IR_PASS_NARROW,
                                        IR_PASS_PEEPHOLE,
                                        IR_PASS_APPLY_RULES,
                                        IR_PASS_COPY_PROP,
                                        IR_PASS_REDUNDANT_LOAD_ELIM,
                                        IR_PASS_BOUNDS_CHECK_ELIM,
                                        IR_PASS_CSE,
                                        IR_PASS_TBUF_SCALAR_LEN,
                                        IR_PASS_TBUF_PRIVATE_OBJECT};
    ir_run_seq(f, base, EMIT_ARRAY_LEN(base), stats, dump, ok);
    if (*ok && has_locals) {
      static const ir_pass_id_t memory[] = {
          IR_PASS_MEMORY_SSA_FORWARD, IR_PASS_TBUF_PRIVATE_OBJECT,
          IR_PASS_SROA_UNIFIED, IR_PASS_DEAD_STORE_ELIM, IR_PASS_DCE};
      ir_run_seq(f, memory, EMIT_ARRAY_LEN(memory), stats, dump, ok);
    }
    if (*ok && has_cf) {
      static const ir_pass_id_t control[] = {IR_PASS_POLYHEDRAL_NEST,
                                             IR_PASS_BLOCK_LAYOUT};
      ir_run_seq(f, control, EMIT_ARRAY_LEN(control), stats, dump, ok);
    }
    if (*ok) {
      static const ir_pass_id_t tail[] = {
          IR_PASS_KERNEL_HINT, IR_PASS_ICP_PROFILE, IR_PASS_CFG_SIMPLIFY,
          IR_PASS_DCE,         IR_PASS_CONST_FOLD,  IR_PASS_DCE,
          IR_PASS_COMPACT};
      ir_run_seq(f, tail, EMIT_ARRAY_LEN(tail), stats, dump, ok);
    }
  }
  if (*ok && ir_stop_after_pass[0] &&
      strcmp(ir_stop_after_pass, "scalar_cleanup") == 0)
    ir_pass_stopped = true;
  return *ok;
}

static bool ir_optimize_pipeline(ir_func_t *f, ir_opt_stats_t *stats,
                                 int opt_level, FILE *dump) {
  /*
   * Read fast-math mode from env config each pipeline invocation.
   */
  native_set_fast_math(active_opt_ctx
                           ? active_opt_ctx->fast_math
                           : emit_env_enabled("MONAD_EMIT_FAST_MATH"));
  ir_pass_stopped = false;
  if (!ir_pass_control_valid(ir_disabled_pass) ||
      !ir_pass_control_valid(ir_stop_after_pass)) {
    const char *bad = !ir_pass_control_valid(ir_disabled_pass)
                          ? ir_disabled_pass
                          : ir_stop_after_pass;
    char message[512];
    snprintf(message, sizeof(message), "unknown optimizer pass '%s'", bad);
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_UNKNOWN_NATIVE_OPTIMIZER_PASS,
                        NULL, 0, 0, 0, 0, message);
    return false;
  }
  if (stats) {
    memset(stats, 0, sizeof(*stats));
    ir_collect_stats(f, &stats->before_insts, &stats->before_values,
                     stats->before_ops, IR_OP_COUNT);
  }
  if (dump && f && f->len > 0)
    ir_dump(dump, f, "<before>");

  bool ok = true;

  if (opt_level <= 0) {
    static const ir_pass_id_t p0[] = {IR_PASS_COMPACT};
    ir_run_seq(f, p0, EMIT_ARRAY_LEN(p0), stats, dump, &ok);
  } else if (opt_level == 1) {
    static const ir_pass_id_t p1[] = {
        IR_PASS_CONST_FOLD, IR_PASS_PEEPHOLE,     IR_PASS_COPY_PROP,
        IR_PASS_CONST_FOLD, IR_PASS_CFG_SIMPLIFY, IR_PASS_IF_CONVERT,
        IR_PASS_DCE,        IR_PASS_CFG_SIMPLIFY, IR_PASS_COMPACT};
    ir_run_seq(f, p1, EMIT_ARRAY_LEN(p1), stats, dump, &ok);
    if (ok)
      ir_run_pass(f, IR_PASS_INLINE_SMALL, stats, dump, &ok);
    if (ok)
      ir_run_finish_scalar(f, stats, dump, &ok);
  } else if (opt_level == 2) {
    static const ir_pass_id_t p2[] = {
        IR_PASS_CONST_FOLD,   IR_PASS_PEEPHOLE,
        IR_PASS_COPY_PROP,    IR_PASS_CSE,
        IR_PASS_CFG_SIMPLIFY, IR_PASS_IF_CONVERT,
        IR_PASS_DCE,          IR_PASS_DEAD_STORE_ELIM,
        IR_PASS_CFG_SIMPLIFY, IR_PASS_COMPACT_IF_SPARSE};
    ir_run_seq(f, p2, EMIT_ARRAY_LEN(p2), stats, dump, &ok);
    if (ok && !ir_pass_stopped &&
        (!ir_has_control_flow(f) || ir_cf_mem2reg_enabled)) {
      static const ir_pass_id_t prom[] = {IR_PASS_MEM2REG, IR_PASS_SCCP,
                                          IR_PASS_DCE, IR_PASS_DEAD_STORE_ELIM,
                                          IR_PASS_COMPACT_IF_SPARSE};
      ir_run_seq(f, prom, EMIT_ARRAY_LEN(prom), stats, dump, &ok);
    }
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_INLINE_GENERAL, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_INLINE_SMALL, stats, dump, &ok);
    if (ok && !ir_pass_stopped) {
      static const ir_pass_id_t post_inline1[] = {
          IR_PASS_CONST_FOLD, IR_PASS_SCCP, IR_PASS_COPY_PROP};
      static const ir_pass_id_t post_inline2[] = {
          IR_PASS_CFG_SIMPLIFY, IR_PASS_IF_CONVERT, IR_PASS_DCE};
      /*
       * Inlining exposes constants and dead branch structure recursively.
       */
      uint64_t fp1 = ir_debug_fingerprint(f);
      ir_run_seq(f, post_inline1, EMIT_ARRAY_LEN(post_inline1), stats, dump,
                 &ok);
      if (ok && ir_debug_fingerprint(f) != fp1) {
        ir_run_seq(f, post_inline1, EMIT_ARRAY_LEN(post_inline1), stats, dump,
                   &ok);
      }
      if (ok)
        ir_run_seq(f, post_inline2, EMIT_ARRAY_LEN(post_inline2), stats, dump,
                   &ok);
    }
    if (ok && !ir_pass_stopped) {
      static const ir_pass_id_t loop_opts[] = {
          IR_PASS_LOOP_ROTATE, IR_PASS_SCEV_LITE, IR_PASS_IRCE,
          IR_PASS_LOOP_IDIOM,  IR_PASS_LICM,      IR_PASS_CSE,
          IR_PASS_SCEV_LITE,   IR_PASS_IRCE,      IR_PASS_ALIAS_STORE_SINK};
      /*
       * LICM/CSE can expose a simpler loop guard and can replace repeated
       * managed-buffer length helpers with one dominating SSA value.  Refresh
       * SCEV and IRCE once after those motions so O2 actually consumes the
       * newly exposed affine/bounds facts before vectorization.
       */
      ir_run_seq(f, loop_opts, EMIT_ARRAY_LEN(loop_opts), stats, dump, &ok);
    }
    /*
     * O2 is the default benchmark tier, so it must not skip the existing
     * vector pipeline entirely.  Keep the canonical induction/address form
     * through vectorization, then let IV elimination and SLP clean up the
     * remaining scalar regions/tails.
     */
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_LOOP_VECTORIZE, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_IV_ELIM, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_LOOP_PEEL, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_UNROLL_JAM, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_SOFTPIPE_REWRITE, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_LOOP_UNROLL, stats, dump, &ok);
    if (ok && !ir_pass_stopped) {
      static const ir_pass_id_t pre_slp[] = {
          IR_PASS_REDUNDANT_LOAD_ELIM, IR_PASS_MEMORY_SSA_FORWARD,
          IR_PASS_TBUF_PRIVATE_OBJECT, IR_PASS_SROA_UNIFIED,
          IR_PASS_DEAD_STORE_ELIM,     IR_PASS_DCE};
      /*
       * SLP sees better trees after private/local memory has been forwarded
       * into SSA.  Keep this immediately before SLP so later scalar cleanup
       * does not become the first point where load/store chains disappear.
       */
      ir_run_seq(f, pre_slp, EMIT_ARRAY_LEN(pre_slp), stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_MEMCOMBINE, stats, dump, &ok);
    }
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_SLP_VECTORIZE, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_finish_scalar(f, stats, dump, &ok);
  } else {
    /*
     * O3: build SSA once, keep PHIs through scalar/loop optimization, and
     * destroy them only at machine lowering.
     */
    static const ir_pass_id_t head[] = {
        IR_PASS_CONST_FOLD, IR_PASS_CFG_SIMPLIFY, IR_PASS_DCE,
        IR_PASS_CFG_SIMPLIFY, IR_PASS_IF_CONVERT};
    ir_run_seq(f, head, EMIT_ARRAY_LEN(head), stats, dump, &ok);

    /*
     * Run loop vectorization BEFORE mem2reg (in early passes) so that
     * memory accesses are still present for vectorization.
     */
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_LOOP_VECTORIZE, stats, dump, &ok);

    bool has_cf = ir_has_control_flow(f);
    if (ok && ir_has_local_mem(f) && !ir_pass_stopped &&
        (!has_cf || ir_cf_mem2reg_enabled)) {
      static const ir_pass_id_t early[] = {IR_PASS_MEM2REG,
                                           IR_PASS_SCCP,
                                           IR_PASS_CFG_SIMPLIFY,
                                           IR_PASS_DCE,
                                           IR_PASS_ALIAS_ANALYSIS,
                                           IR_PASS_COMPACT_IF_SPARSE,
                                           IR_PASS_REDUNDANT_LOAD_ELIM,
                                           IR_PASS_BOUNDS_CHECK_ELIM};
      ir_run_seq(f, early, EMIT_ARRAY_LEN(early), stats, dump, &ok);
    }
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_INLINE_GENERAL, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_INLINE_SMALL, stats, dump, &ok);
    if (ok && f->len > 2) {
      static const ir_pass_id_t mid[] = {IR_PASS_CONST_FOLD,
                                         IR_PASS_SCCP,
                                         IR_PASS_COPY_PROP,
                                         IR_PASS_CSE,
                                         IR_PASS_PEEPHOLE,
                                         IR_PASS_EGRAPH_REWRITE,
                                         IR_PASS_CFG_SIMPLIFY,
                                         IR_PASS_IF_CONVERT,
                                         IR_PASS_DCE,
                                         IR_PASS_NULL_CHECK_ELIM,
                                         IR_PASS_OVERFLOW_CHECK_ELIM,
                                         IR_PASS_VRP,
                                         IR_PASS_CVP};
      ir_run_seq(f, mid, EMIT_ARRAY_LEN(mid), stats, dump, &ok);
    }
    if (ok && !ir_pass_stopped) {
      static const ir_pass_id_t loop_analysis[] = {IR_PASS_LOOP_ROTATE,
                                                   IR_PASS_SCEV_LITE,
                                                   IR_PASS_NULL_ALIGN_FACTS,
                                                   IR_PASS_BOUNDS_CHECK_ELIM,
                                                   IR_PASS_IRCE,
                                                   IR_PASS_LOOP_IDIOM,
                                                   IR_PASS_LOOP_INTERCHANGE,
                                                   IR_PASS_LOOP_VERSIONING,
                                                   IR_PASS_LOOP_PREDICATION,
                                                   IR_PASS_AFFINE_NEST};
      ir_run_seq(f, loop_analysis, EMIT_ARRAY_LEN(loop_analysis), stats, dump,
                 &ok);
      /*
       * Polyhedral tiling: annotate hot loops with tile-size hints.
       */
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_POLYHEDRAL_TILING, stats, dump, &ok);
      /*
       * Drain NOPs licm left so the array doesn't bloat before further loop
       * passes; sparse-gated so it's a no-op when nothing was removed.
       */
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_COMPACT_IF_SPARSE, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_LOOP_UNSWITCH, stats, dump, &ok);
      /*
       * Prefetch insertion after loop structure is finalized.
       */
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_PREFETCH_INSERT, stats, dump, &ok);
      /*
       * Vectorization needs the canonical source IV and affine address
       * expressions.  Run it before IV elimination introduces secondary
       * recurrence PHIs; scalar IV elimination can then clean up the
       * remaining tail loops.
       */
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_LOOP_VECTORIZE, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_IV_ELIM, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_CSE, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_LOOP_PEEL, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_UNROLL_JAM, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_SOFTPIPE_REWRITE, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_LOOP_UNROLL, stats, dump, &ok);
      if (ok && !ir_pass_stopped) {
        static const ir_pass_id_t pre_slp[] = {
            IR_PASS_REDUNDANT_LOAD_ELIM, IR_PASS_MEMORY_SSA_FORWARD,
            IR_PASS_TBUF_PRIVATE_OBJECT, IR_PASS_SROA_UNIFIED,
            IR_PASS_DEAD_STORE_ELIM,     IR_PASS_DCE,
            IR_PASS_ALIAS_STORE_SINK};
        ir_run_seq(f, pre_slp, EMIT_ARRAY_LEN(pre_slp), stats, dump, &ok);
        if (ok && !ir_pass_stopped)
          ir_run_pass(f, IR_PASS_MEMCOMBINE, stats, dump, &ok);
      }
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_SLP_VECTORIZE, stats, dump, &ok);
      if (ok && !ir_pass_stopped)
        ir_run_pass(f, IR_PASS_COMPACT_IF_SPARSE, stats, dump, &ok);
    }
    if (ok && ir_has_control_flow(f))
      ir_run_pass(f, IR_PASS_JUMP_THREAD, stats, dump, &ok);
    if (ok)
      ir_run_pass(f, IR_PASS_ICP_PROFILE, stats, dump, &ok);
    if (ok)
      ir_run_pass(f, IR_PASS_BLOCK_LAYOUT, stats, dump, &ok);
    if (ok) {
      static const ir_pass_id_t cfg[] = {IR_PASS_CFG_SIMPLIFY, IR_PASS_PHIOPT,
                                         IR_PASS_IF_CONVERT, IR_PASS_DCE};
      ir_run_seq(f, cfg, EMIT_ARRAY_LEN(cfg), stats, dump, &ok);
    }
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_IPA_CONSTPROP, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_ADCE, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_pass(f, IR_PASS_DEAD_ARG_ELIM, stats, dump, &ok);
    if (ok && !ir_pass_stopped)
      ir_run_finish_scalar(f, stats, dump, &ok);
  }

  /*
   * Machine-form x86-64/AArch64 lowering resolves SSA PHIs with
   * predecessor-edge parallel copies. Other direct-IR encoders still need
   * the local-memory representation.
   */
  if (ok && !ir_pass_stopped && !ir_preserve_phis)
    ir_run_pass(f, IR_PASS_PHI_ELIM, stats, dump, &ok);

  /*
   * Final gate: verify the optimized function unconditionally. With
   * verify_each_pass defaulting off, the production path otherwise ships
   * whatever the last pass left behind with no semantic net at all.
   */
  if (ok) {
    char err[256] = {0};
    if (!ir_verify(f, err, sizeof(err))) {
      char message[768];
      snprintf(message, sizeof(message),
               "verification failed after optimization pipeline: %s",
               err[0] ? err : "unknown error");
      ir_emit_internal_diagnostic(message);
      ok = false;
    }
  }

  if (stats)
    ir_collect_stats(f, &stats->after_insts, &stats->after_values,
                     stats->after_ops, IR_OP_COUNT);
  if (ok)
    ir_refresh_metadata(f);

  if (dump && stats && stats->total_time_ms > 0.001) {
    fprintf(dump, "ir timing:");
    for (size_t i = 0; i < stats->pass_count; ++i) {
      const ir_pass_stat_t *r = &stats->passes[i];
      char tag[64];
      ir_pass_tag(tag, sizeof(tag), r->name ? r->name : "unknown");
      size_t len = strlen(tag);
      if (len >= 2 && tag[0] == '<' && tag[len - 1] == '>')
        fprintf(dump, " %.*s=%.2fms", (int)(len - 2), tag + 1, r->time_ms);
      else
        fprintf(dump, " %s=%.2fms", tag, r->time_ms);
      if (r->before_insts != r->after_insts ||
          r->before_values != r->after_values ||
          r->before_blocks != r->after_blocks)
        fprintf(dump, "[i%zu→%zu v%d→%d b%zu→%zu]", r->before_insts,
                r->after_insts, r->before_values, r->after_values,
                r->before_blocks, r->after_blocks);
    }
    fprintf(dump, " total=%.2fms\n", stats->total_time_ms);
  } else if (emit_verbose_level() >= 1 && stats &&
             stats->total_time_ms > 0.001) {
    bool grew = stats->after_insts > stats->before_insts;
    size_t delta = grew ? stats->after_insts - stats->before_insts
                        : stats->before_insts - stats->after_insts;
    double pct =
        stats->before_insts > 0
            ? (grew ? 1.0 : -1.0) * 100.0 * (double)delta / stats->before_insts
            : 0.0;
    fprintf(stderr, "ir opt(O%d): %zu->%zu insts (%c%zu, %+.1f%%) in %.2fms\n",
            opt_level, stats->before_insts, stats->after_insts,
            grew ? '+' : '-', delta, pct, stats->total_time_ms);
  }
  return ok;
}

bool ir_optimize_debug(ir_func_t *f, FILE *dump, ir_opt_stats_t *stats,
                       int opt_level) {
  if (!dump)
    dump = stderr;
  return ir_optimize_pipeline(f, stats, opt_level, dump);
}
