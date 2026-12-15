/// emit_stats.c — emission telemetry and fallback counters
//// Implementation
/* Encode-outcome telemetry for the emit layer: how often the machine-form
 * encoder succeeded vs how often the IR encoder fell back, plus the scalar
 * division strategy and per-register-class allocation shapes that explain
 * "why did this function get slow".
 *
 * This file owns every encode-outcome counter. Encoders call the record
 * functions on their hot paths; tooling reads them through the paired
 * *_stats accessors.
 * (MIT, Copyright (c) 2026 x3ric). */
#include "emit_internal.h"

#include <stdio.h>

unsigned long long native_stat_mach_ok = 0;
unsigned long long native_stat_ir_fallback = 0;
unsigned long long native_stat_mach_div_magic = 0;
unsigned long long native_stat_mach_div_idiv = 0;
unsigned long long native_stat_regalloc_segments = 0;
unsigned long long native_stat_regalloc_colored = 0;
unsigned long long native_stat_regalloc_spilled = 0;
unsigned long long native_stat_regalloc_reloads = 0;
unsigned long long native_stat_regalloc_peak_live = 0;
unsigned long long native_stat_fpr_segments = 0;
unsigned long long native_stat_fpr_colored = 0;
unsigned long long native_stat_fpr_spilled = 0;
unsigned long long native_stat_fpr_reloads = 0;
unsigned long long native_stat_fpr_peak_live = 0;
unsigned long long native_stat_vector_segments = 0;
unsigned long long native_stat_vector_colored = 0;
unsigned long long native_stat_vector_spilled = 0;
unsigned long long native_stat_vector_reloads = 0;
unsigned long long native_stat_vector_peak_live = 0;

/* First fallback is the interesting one: later ones are usually the same
 * unsupported shape seen again. */
static char first_mach_fallback[512];
static int first_mach_fallback_set;

void native_mach_encode_stats(unsigned long long *mach_ok,
                              unsigned long long *ir_fallback) {
  if (mach_ok)
    *mach_ok = __atomic_load_n(&native_stat_mach_ok, __ATOMIC_RELAXED);
  if (ir_fallback)
    *ir_fallback = __atomic_load_n(&native_stat_ir_fallback, __ATOMIC_RELAXED);
}

/* Independence metrics: machine form encode success vs per-function IR
 * object fallback. Unsupported machine shapes remain explicit in the
 * per-function reason so a mixed bundle cannot hide its owner. */
static void native_mach_record(bool machine, const char *symbol,
                                   const char *reason) {
  if (machine) {
    __atomic_fetch_add(&native_stat_mach_ok, 1, __ATOMIC_RELAXED);
    return;
  }
  __atomic_fetch_add(&native_stat_ir_fallback, 1, __ATOMIC_RELAXED);
  if (__sync_bool_compare_and_swap(&first_mach_fallback_set, 0, 1))
    snprintf(first_mach_fallback, sizeof(first_mach_fallback), "%s: %s",
             symbol && symbol[0] ? symbol : "<unknown>",
             reason && reason[0] ? reason : "machine form unavailable");
}

void native_mach_note_encode(bool machine, const char *symbol,
                             const char *reason) {
  native_mach_record(machine, symbol, reason);
}

void native_mach_encode_fallback_detail(char *out, size_t out_len) {
  if (!out || out_len == 0)
    return;
  snprintf(out, out_len, "%s",
           first_mach_fallback_set ? first_mach_fallback : "none");
}

static void native_atomic_max_ull(unsigned long long *dst,
                                     unsigned long long value) {
  unsigned long long cur = __atomic_load_n(dst, __ATOMIC_RELAXED);
  while (cur < value &&
         !__atomic_compare_exchange_n(dst, &cur, value, false,
                                      __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
  }
}

void native_mach_div_record(bool magic) {
  unsigned long long *counter = magic ? &native_stat_mach_div_magic
                                      : &native_stat_mach_div_idiv;
  __atomic_fetch_add(counter, 1, __ATOMIC_RELAXED);
}

void native_mach_div_stats(unsigned long long *magic,
                              unsigned long long *idiv) {
  if (magic)
    *magic = __atomic_load_n(&native_stat_mach_div_magic, __ATOMIC_RELAXED);
  if (idiv)
    *idiv = __atomic_load_n(&native_stat_mach_div_idiv, __ATOMIC_RELAXED);
}

/*
 * Allocation counters for one register class. All three classes share this
 * shape, so the shape is described once instead of being restated (and
 * drifting) per class.
 */
typedef struct {
  unsigned long long *segments;
  unsigned long long *colored;
  unsigned long long *spilled;
  unsigned long long *reloads;
  unsigned long long *peak_live;
} mach_alloc_counters_t;

static void mach_alloc_record(const mach_alloc_counters_t *c, size_t segments,
                              size_t colored, size_t spilled, size_t reloads,
                              size_t peak_live) {
  __atomic_fetch_add(c->segments, (unsigned long long)segments, __ATOMIC_RELAXED);
  __atomic_fetch_add(c->colored, (unsigned long long)colored, __ATOMIC_RELAXED);
  __atomic_fetch_add(c->spilled, (unsigned long long)spilled, __ATOMIC_RELAXED);
  __atomic_fetch_add(c->reloads, (unsigned long long)reloads, __ATOMIC_RELAXED);
  native_atomic_max_ull(c->peak_live, (unsigned long long)peak_live);
}

static void mach_alloc_stats(const mach_alloc_counters_t *c,
                             unsigned long long *segments,
                             unsigned long long *colored,
                             unsigned long long *spilled,
                             unsigned long long *reloads,
                             unsigned long long *peak_live) {
  if (segments)
    *segments = __atomic_load_n(c->segments, __ATOMIC_RELAXED);
  if (colored)
    *colored = __atomic_load_n(c->colored, __ATOMIC_RELAXED);
  if (spilled)
    *spilled = __atomic_load_n(c->spilled, __ATOMIC_RELAXED);
  if (reloads)
    *reloads = __atomic_load_n(c->reloads, __ATOMIC_RELAXED);
  if (peak_live)
    *peak_live = __atomic_load_n(c->peak_live, __ATOMIC_RELAXED);
}

static const mach_alloc_counters_t mach_regalloc_counters = {
    &native_stat_regalloc_segments, &native_stat_regalloc_colored,
    &native_stat_regalloc_spilled, &native_stat_regalloc_reloads,
    &native_stat_regalloc_peak_live};

static const mach_alloc_counters_t mach_fpr_counters = {
    &native_stat_fpr_segments, &native_stat_fpr_colored,
    &native_stat_fpr_spilled, &native_stat_fpr_reloads,
    &native_stat_fpr_peak_live};

static const mach_alloc_counters_t mach_vector_counters = {
    &native_stat_vector_segments, &native_stat_vector_colored,
    &native_stat_vector_spilled, &native_stat_vector_reloads,
    &native_stat_vector_peak_live};

void native_mach_regalloc_record(size_t segments, size_t colored,
                                     size_t spilled, size_t reloads,
                                     size_t peak_live) {
  mach_alloc_record(&mach_regalloc_counters, segments, colored, spilled,
                    reloads, peak_live);
}

void native_mach_regalloc_stats(unsigned long long *segments,
                                   unsigned long long *colored,
                                   unsigned long long *spilled,
                                   unsigned long long *reloads,
                                   unsigned long long *peak_live) {
  mach_alloc_stats(&mach_regalloc_counters, segments, colored, spilled, reloads,
                   peak_live);
}

void native_mach_fpr_record(size_t segments, size_t colored, size_t spilled,
                               size_t reloads, size_t peak_live) {
  mach_alloc_record(&mach_fpr_counters, segments, colored, spilled, reloads,
                    peak_live);
}

void native_mach_fpr_stats(unsigned long long *segments,
                              unsigned long long *colored,
                              unsigned long long *spilled,
                              unsigned long long *reloads,
                              unsigned long long *peak_live) {
  mach_alloc_stats(&mach_fpr_counters, segments, colored, spilled, reloads,
                   peak_live);
}

void native_mach_vector_record(size_t segments, size_t colored,
                                  size_t spilled, size_t reloads,
                                  size_t peak_live) {
  mach_alloc_record(&mach_vector_counters, segments, colored, spilled, reloads,
                    peak_live);
}

void native_mach_vector_stats(unsigned long long *segments,
                                 unsigned long long *colored,
                                 unsigned long long *spilled,
                                 unsigned long long *reloads,
                                 unsigned long long *peak_live) {
  mach_alloc_stats(&mach_vector_counters, segments, colored, spilled, reloads,
                   peak_live);
}
