/// opt_loop.h — IR optimization pass: loop
//// Public contract
#ifndef MONADC_EMIT_OPT_LOOP_H
#define MONADC_EMIT_OPT_LOOP_H

#include "ir.h"

typedef struct {
  size_t header_block;
  size_t latch_block;
  size_t preheader_block;
  size_t header_index;
  size_t latch_index;
  int64_t header_label;
  int iv;
  int init_value;
  int next_value;
  int limit_value;
  int64_t init;
  int64_t step;
  int64_t limit;
  ir_cmp_t predicate;
  bool limit_is_const;
  bool trip_count_known;
  uint64_t trip_count;
} ir_scev_loop_t;

/*
 * A bounded affine value over at most two counted-loop induction variables.
 * `range` is valid only when every term is bounded without i64 overflow at
 * the queried program point.
 */
typedef struct {
  int iv[2];
  int64_t coefficient[2];
  int64_t constant;
  ir_range_t range;
} ir_scev_affine_t;

typedef struct {
  ir_scev_loop_t *loops;
  size_t count;
} ir_scev_info_t;

bool ir_scev_analyze(const ir_func_t *f, ir_scev_info_t *out);
void ir_scev_free(ir_scev_info_t *info);
bool ir_scev_affine_at(const ir_func_t *f, const ir_scev_info_t *info,
                         const int *defs, int value, size_t at,
                         ir_scev_affine_t *out);
bool ir_scev_tbuf_bounds_check_safe(const ir_func_t *f,
                                      const ir_scev_info_t *info,
                                      const int *defs, size_t at,
                                      const ir_inst_t *check);
bool ir_scev_lite(ir_func_t *f);
bool ir_irce(ir_func_t *f);
bool ir_loop_idiom(ir_func_t *f);
bool ir_loop_rotate(ir_func_t *f);
bool ir_loop_interchange(ir_func_t *f);
bool ir_loop_versioning(ir_func_t *f);
bool ir_loop_peel(ir_func_t *f);
bool ir_unroll_jam(ir_func_t *f);
bool ir_softpipe_rewrite(ir_func_t *f);
bool ir_loop_predication(ir_func_t *f);
bool ir_loop_unswitch(ir_func_t *f);
bool ir_loop_vectorize(ir_func_t *f);

/*
 * Design notes for future loop transforms.  These passes were historically
 * advertised as no-ops; the stubs have been removed, but the specifications
 * and references below remain the contract for a real implementation.
 *
 * Loop Alignment: aligns loop bodies to cache line boundaries for better
 * performance. Inserts padding NOPs before loop headers to align them.
 *  References:
 *   Fog — Optimizing subroutines in assembly (Vol.2), Ch.16 §16.8:
 *    loop alignment and cache-line padding.
 *   Allen & Kennedy — Optimizing Compilers for Modern Architectures,
 *    Ch.5 §5.3: peeling for alignment.
 *   Fog Vol.3 Ch.9 §9.1 — Cache alignment effects on loop performance.
 *
 * Loop Distribution (Fission): splits a loop with multiple independent
 * statements into multiple loops. This enables better vectorization,
 * parallelization, and register allocation for each loop fragment.
 *  References:
 *   Kennedy & McKinley — "Maximizing Loop Parallelism and Improving
 *    Data Locality via Loop Fusion and Distribution" (LCPC 1993).
 *   Wolfe — "High Performance Compilers for Parallel Computing",
 *    Ch.5 §5.3: Loop fission for parallelization and register pressure.
 *   Allen & Kennedy — Optimizing Compilers for Modern Architectures,
 *    Ch.5 §5.4: Fission and fusion legality.
 *
 * Loop Fusion: combines adjacent loops with the same iteration space
 * into a single loop. This reduces loop overhead and improves cache locality.
 *  References:
 *   Kennedy & McKinley — "Maximizing Loop Parallelism and Improving
 *    Data Locality via Loop Fusion and Distribution" (LCPC 1993).
 *   Wolfe — "High Performance Compilers for Parallel Computing",
 *    Ch.5 §5.5: Fusion for data locality and register pressure reduction.
 *   Kennedy & McKinley — "Loop Fusion with Data Dependence" (CACM 1993).
 *
 * Loop rerolling: rerolling a pair such as a[i] += x; a[i + 1] += x requires a
 * canonical induction representation plus an alias proof for both stores.
 * The IR has scalar and vector memory operations, but no representation for that
 * proof (or for the overflow/trap contract of a widened update).  Creating a
 * vector operation without those facts is speculation: calls, unknown trip
 * counts, aliases, and mismatched stores could all change the observable
 * behavior.  A reroll pass must remain a verifier-safe no-op, retaining every
 * input byte-for-byte and reporting success even when the loop is not a reroll
 * candidate, until those facts have a first-class representation.
 */

/*
 * Affine nest analysis and adjacent counted-loop fusion.  Merges
 * consecutive same-trip loops whose bodies are free of writes and calls.
 */
bool ir_affine_nest(ir_func_t *f);

#endif
