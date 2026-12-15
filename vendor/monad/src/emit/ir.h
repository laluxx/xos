/// ir.h — semantic IR contract and public API
//// Public contract
#ifndef MONADC_EMIT_IR_H
#define MONADC_EMIT_IR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
  IR_NOP = 0,
  IR_CONST_I64,
  IR_COPY,
  /* SSA join. Incoming pairs are owned by the instruction. */
  IR_PHI,
  IR_ADD_I64,
  IR_SUB_I64,
  IR_MUL_I64,
  IR_DIV_I64,
  IR_MOD_I64,
  IR_AND_I64,
  IR_OR_I64,
  IR_XOR_I64,
  IR_SHL_I64,
  IR_SAR_I64,
  IR_ROR_I64,
  IR_CMP_I64,
  IR_LABEL,
  IR_LOAD_LOCAL,
  IR_STORE_LOCAL,
  IR_CALL,
  IR_RET,
  IR_BR,
  IR_BR_IF,
  IR_CONST_F64,
  IR_ADD_F64,
  IR_SUB_F64,
  IR_MUL_F64,
  IR_DIV_F64,
  IR_I64_TO_F64,
  IR_F64_TO_I64,
  IR_F32_TO_I64,
  IR_CMP_F64,
  IR_SQRT_F64,
  IR_CONST_F32,
  IR_ADD_F32,
  IR_SUB_F32,
  IR_MUL_F32,
  IR_DIV_F32,
  IR_I64_TO_F32,
  IR_F64_TO_F32,
  IR_F32_TO_F64,
  IR_CMP_F32,
  IR_ADDR_LOCAL,
  IR_LOAD_I64,
  IR_STORE_I64,
  IR_ADDR_SYMBOL, /* leaq symbol(%rip), dst — RIP-relative address of a named
                     symbol */
  IR_ALLOCA,      /* allocate stack space for byval/sret */
  IR_COPY_STRUCT, /* copy aggregate data */
  IR_CAPTURE_RET, /* capture a secondary ABI return register */
  /* SIMD vec4 packed f64 (maps to AVX2 ymm or SSE2 xmm pairs) */
  IR_VEC4_LOAD_F64,    /* dst = vec4_load(addr) */
  IR_VEC4_STORE_F64,   /* vec4_store(addr, val) */
  IR_VEC4_ADD_F64,     /* dst = a + b (packed) */
  IR_VEC4_SUB_F64,     /* dst = a - b (packed) */
  IR_VEC4_MUL_F64,     /* dst = a * b (packed) */
  IR_VEC4_DIV_F64,     /* dst = a / b (packed) */
  IR_VEC4_FMA_F64,     /* dst = a * b + c (packed fused multiply-add) */
  IR_VEC4_SET1_F64,    /* dst = {a, a, a, a} (broadcast) */
  IR_VEC4_SHUFFLE_F64, /* dst = shuffle(a, imm8) */
  /* SIMD vec8 packed f32 (maps to AVX2 ymm or SSE xmm) */
  IR_VEC8_LOAD_F32,
  IR_VEC8_STORE_F32,
  IR_VEC8_ADD_F32,
  IR_VEC8_SUB_F32,
  IR_VEC8_MUL_F32,
  IR_VEC8_DIV_F32,
  IR_VEC8_FMA_F32,
  IR_VEC8_SET1_F32,
  IR_VEC8_SHUFFLE_F32,
  /* SIMD vec4 packed i64 */
  IR_VEC4_LOAD_I64,
  IR_VEC4_STORE_I64,
  IR_VEC4_ADD_I64,
  IR_VEC4_SUB_I64,
  IR_VEC4_AND_I64,
  IR_VEC4_OR_I64,
  IR_VEC4_XOR_I64,
  IR_VEC4_SHL_I64,
  IR_VEC4_SAR_I64,
  IR_VEC4_REDUCE_ADD_I64, /* dst = scalar a + sum of four lanes in b */
  /* SIMD vec8 packed i64 (256-bit, 4--i64).  Verifier/type-map/vectorizer
   * are fully wired.  Object encoders lower these through the IR-fallback
   * path until native ymm (x86-64) / SVE (AArch64) emission is added. */
  IR_VEC8_LOAD_I64,
  IR_VEC8_STORE_I64,
  IR_VEC8_ADD_I64,
  IR_VEC8_SUB_I64,
  IR_VEC8_AND_I64,
  IR_VEC8_OR_I64,
  IR_VEC8_XOR_I64,
  IR_VEC8_REDUCE_ADD_I64, /* dst = scalar a + sum of eight lanes in b */
  /* Bounds check: verifies addr + offset within [base, base+len).
   * .a = base pointer, .b = offset, .imm = byte length.
   * Elided at lowering time when the index type is Fin<N> and
   * N matches a comptime-known buffer length. */
  IR_BOUNDS_CHECK,
  IR_SIN_F64,
  IR_COS_F64,
  /* Appended to preserve serialized opcode numbers from older IR binaries. */
  IR_VEC4_REDUCE_ADD_F64, /* dst = scalar a + sum of packed lanes in b */
  IR_VEC4_SET1_I64,       /* dst = {a, a} (128-bit i64 broadcast) */
  /* Evaluated i64 boolean: dst = a ? b : c. */
  IR_SELECT_I64,
  IR_ROR32_I64,
  IR_OP_COUNT,
} ir_op_t;

typedef enum {
  IR_CMP_EQ = 0,
  IR_CMP_NE,
  IR_CMP_LT,
  IR_CMP_LE,
  IR_CMP_GT,
  IR_CMP_GE,
} ir_cmp_t;

typedef enum {
  IR_EFFECT_NONE = 0,
  IR_EFFECT_READ_LOCAL = 1u << 0,
  IR_EFFECT_WRITE_LOCAL = 1u << 1,
  IR_EFFECT_CALL = 1u << 2,
  IR_EFFECT_CONTROL = 1u << 3,
  IR_EFFECT_READ_MEMORY = 1u << 4,
  IR_EFFECT_WRITE_MEMORY = 1u << 5,
  IR_EFFECT_MAY_TRAP = 1u << 6,
  IR_EFFECT_VOLATILE = 1u << 7,
  IR_EFFECT_ALLOCATION = 1u << 8,
  IR_EFFECT_UNKNOWN_SIDE_EFFECT = 1u << 9,
  IR_EFFECT_IO = 1u << 10,
  IR_EFFECT_THREAD = 1u << 11,
  IR_EFFECT_FFI = 1u << 12,
  IR_EFFECT_FENV = 1u << 13,
} ir_effect_t;

#define IR_INST_F_EXTERN 1u
#define IR_INST_F_RET_F64 2u
#define IR_INST_F_RET_F32 4u
#define IR_INST_F_SRET 8u
#define IR_INST_F_MEM_F64 16u
#define IR_INST_F_MEM_BYTE 32u
/* Set by ir_narrow() on scalar-int ALU ops (add/sub/and/or/xor/mul) whose
 * operands and destination are provably non-negative and within
 * [0, INT32_MAX]. x86-64's 32-bit register ALU forms zero-extend the upper
 * 32 bits of the destination on write, so a 32-bit load + 32-bit op +
 * full 64-bit store round-trips to the identical 64-bit value as the
 * 64-bit form, letting the emitter drop the REX.W prefix. NOTE: only
 * sound for non-negative ranges -- a value that can go negative would
 * need explicit sign-extension after a 32-bit op, which this flag does
 * not provide, so ir_narrow() must never set it otherwise. */
#define IR_INST_F_NARROW32 64u
/*
 * Set on IR_CALL by the native builder after interprocedural effect
 * inference when the callee is a user function whose full observable effect
 * set is known (see native_patch_call_effects).  When set,
 * ir_effective_effects() trusts inst->effects instead of the
 * symbol-table default (CALL|FFI|UNKNOWN_SIDE_EFFECT), which lets LICM and
 * friends treat provably pure user calls like any other pure operation.
 */
#define IR_INST_F_EFFECTS_KNOWN 128u

/*
 * Set on integer ALU operations (add/sub/mul/shl) when range analysis proves
 * the operation cannot overflow. Allows codegen to emit non-checking variants.
 */
#define IR_INST_F_NO_OVERFLOW 256u

/*
 * Ephemeral proof/analysis flags.  These may be minted only by verified Emit
 * transforms in the current process.  They are deliberately erased at binary
 * import/export boundaries: a cache file is a transport artifact, not a proof
 * certificate capable of granting stronger optimization authority.
 */
#define IR_INST_F_EPHEMERAL_PROOF_MASK                                         \
  (IR_INST_F_EFFECTS_KNOWN | IR_INST_F_NARROW32 | IR_INST_F_NO_OVERFLOW)

/* Packed IR_CALL aggregate-argument metadata. */
#define IR_ARG_AGG_SIZE_MASK 0x00ffffffu
#define IR_ARG_AGG_CLASS0_SHIFT 24u
#define IR_ARG_AGG_CLASS1_SHIFT 28u
#define IR_ARG_AGG_CLASS_MASK 0x0fu
#define IR_ARG_CLASS_NONE 0u
#define IR_ARG_CLASS_INTEGER 1u
#define IR_ARG_CLASS_SSE 2u
#define IR_ARG_CLASS_MEMORY 3u
#define IR_ARG_CLASS_UNSUPPORTED 4u
#define IR_ARG_CLASS_HFA_F32 5u
#define IR_ARG_CLASS_HFA_F64 6u
#define IR_ARG_CLASS_HVA_V128 7u
#define IR_ARG_CLASS_AAPCS_INTEGER_A16 8u
#define IR_ARG_AGG_SIZE(v) ((v) & IR_ARG_AGG_SIZE_MASK)
#define IR_ARG_AGG_CLASS(v, n)                                                 \
  (((v) >> ((n) ? IR_ARG_AGG_CLASS1_SHIFT : IR_ARG_AGG_CLASS0_SHIFT)) &        \
   IR_ARG_AGG_CLASS_MASK)

/* Calls with more than 6 args carry args[6..] out-of-line in extra_args,
 * covering the SysV/Win64 stack-passed portion of the call ABI. The cap is
 * an implementation sanity bound, not an ABI limit. */
#define IR_CALL_MAX_ARGS 64

typedef struct {
  const char *file;
  uint32_t line;
  uint32_t column;
} ir_debug_loc_t;

typedef struct {
  bool has_min;
  bool has_max;
  int64_t min;
  int64_t max;
} ir_range_t;

typedef struct {
  bool known_const;
  int64_t const_value;
  ir_range_t range;
  size_t use_count;
  unsigned effects;
} ir_value_fact_t;

/* Compact rebuilt use-def index. `offsets[v]..offsets[v + 1]` indexes the
 * instruction indices in `users` that consume value v. One instruction may
 * appear more than once when it uses a value in multiple operand positions. */
typedef struct {
  size_t value_count;
  size_t use_count;
  size_t *offsets;
  size_t *users;
} ir_use_def_t;

typedef struct {
  int64_t predecessor_label;
  int value;
} ir_phi_incoming_t;

typedef struct {
  size_t from_pc;
  size_t to_pc;
  uint64_t count;
} ir_profile_edge_t;

typedef struct {
  bool returned;
  int64_t result;
  size_t steps;
  size_t op_counts[IR_OP_COUNT];
  size_t branch_taken;
  size_t branch_not_taken;
  size_t call_count;
  size_t max_value_index;
  size_t max_local_index;
  size_t max_pc;
  uint64_t *pc_counts;
  size_t pc_count_len;
  ir_profile_edge_t *edges;
  size_t edge_count;
  size_t edge_cap;
} ir_eval_result_t;

typedef struct {
  size_t instructions;
  size_t values;
  size_t locals;
  size_t labels;
  size_t branches;
  size_t conditional_branches;
  size_t calls;
  size_t returns;
  size_t range_facts;
  size_t debug_locs;
  size_t vectorize_attempted_loops;
  size_t vectorize_rejected_loops;
  size_t vectorized_loops;
  unsigned effect_mask;
  size_t ops[IR_OP_COUNT];
} ir_metadata_summary_t;

typedef bool (*ir_call_resolver_t)(void *ctx, const char *symbol,
                                   const int64_t *args, size_t arg_count,
                                   int64_t *result, char *err, size_t err_len);

/*
 * Semantic representation of a produced value (ir_inst_t.semantic_rep).
 *
 * These describe runtime representation, not source syntax. The IR owns this
 * vocabulary because the field lives on the instruction: lowering records the
 * facts at the verified producer-to-IR boundary, and the optimization passes
 * read them back to reason about aliasing and null-check elimination. A value
 * known to be IR_SEM_REP_OBJECT or IR_SEM_REP_STRING is never a raw pointer, so
 * passes must not insert null checks around it.
 */
typedef enum {
  IR_SEM_REP_UNKNOWN = 0,
  IR_SEM_REP_RAW_INT,
  IR_SEM_REP_F32,
  IR_SEM_REP_F64,
  IR_SEM_REP_TAGGED_DYNAMIC,
  IR_SEM_REP_STRING,
  IR_SEM_REP_TYPED_BUFFER,
  IR_SEM_REP_OBJECT,
  IR_SEM_REP_POINTER,
  IR_SEM_REP_CLOSURE,
  IR_SEM_REP_AGGREGATE,
} ir_sem_rep_t;

typedef enum {
  IR_SEM_OWN_UNKNOWN = 0,
  IR_SEM_OWN_BORROWED,
} ir_sem_ownership_t;

typedef struct {
  ir_op_t op;
  int dst;
  int a;
  int b;
  int c;
  int d;
  int e;
  int f;
  int64_t imm;
  ir_cmp_t cmp;
  const char *symbol;
  unsigned flags;
  unsigned effects;
  /* Immutable source-semantic facts for the produced value. Numeric values
   * match semantic-rep / semantic-ownership at the verified IR boundary. */
  uint8_t semantic_rep;
  uint8_t semantic_ownership;
  bool semantic_mutable;
  uint32_t alias_class;
  ir_debug_loc_t debug;
  ir_range_t range;
  /* IR_CALL args beyond the 6 carried in a..f (stack-passed ABI args).
   * Owned by the instruction; freed by ir_func_free and by any pass
   * that discards the instruction. NULL/0 when unused. */
  int *extra_args;
  size_t extra_args_len;
  /* For IR_CALL: if non-NULL, an array of length imm (the call arity)
   * containing packed by-value aggregate size and SysV eightbyte classes.
   * Zero marks a scalar argument. Owned by the instruction. */
  uint32_t *arg_sizes;
  /* IR_PHI incoming edges.  Each predecessor label occurs exactly once.
   * The array is owned by the instruction. */
  ir_phi_incoming_t *phi_incoming;
  size_t phi_incoming_len;
} ir_inst_t;

/* Decode and validate the positional value IDs carried by a call instruction.
 * Backends share this boundary so a..f/extra_args cannot drift by target. */
bool ir_call_args(const ir_inst_t *in, int value_count, int *args,
                  size_t args_cap, int *argc_out, char *err, size_t err_len);

typedef struct {
  bool *value_f64;
  bool *value_f32;
  bool *value_v128_i64;
  bool *value_v256_i64;
  bool *value_v128_f64;
  bool *value_v128_f32;
  bool *local_f64;
  bool *local_f32;
  bool *local_v128_i64;
  bool *local_v256_i64;
  bool *local_v128_f64;
  bool *local_v128_f32;
  size_t value_count;
  size_t local_count;
} ir_type_map_t;

typedef enum {
  IR_PARAM_I64 = 0,
  IR_PARAM_F32,
  IR_PARAM_F64,
} ir_param_type_t;

typedef struct {
  ir_inst_t *data;
  size_t len;
  size_t cap;
  int next_value;
  /* Optimization diagnostics retained with the function so tier/performance
   * reports can distinguish loops that remained scalar from loops that were
   * successfully widened. These counters are non-semantic and are not part
   * of the IR binary format. */
  size_t vectorize_attempted_loops;
  size_t vectorize_rejected_loops;
  size_t vectorized_loops;
  ir_param_type_t *param_types;
  size_t param_count;
  char **owned_symbols;
  size_t owned_symbols_len;
  size_t owned_symbols_cap;
} ir_func_t;

/**
 * Reusable control-flow and dominance view of one IR function.
 *
 * Topology is compact CSR adjacency. Dominance-related fact fields are packed
 * per-block bitsets. The view borrows no IR storage and must be released
 * with ir_cfg_free().
 */
typedef struct {
  size_t block_count;
  size_t *block_start;
  size_t *block_end;
  int64_t *block_label;
  size_t *inst_block;
  /* Successor lists are in block order and predecessor lists are in
   * predecessor order, making CFG traversal deterministic. */
  size_t *succ_offsets;
  size_t *succ_blocks;
  size_t *pred_offsets;
  size_t *pred_blocks;
  /* Entry-reachability computed from edges. */
  bool *reachable;
  /* Parallel to succ_blocks: this edge is a natural backedge when its
   * successor dominates its source block. */
  bool *backedge_edges;
  /* Packed row-major dominance bitsets: row `block` contains its dominators.
   * Query through ir_cfg_dominates rather than indexing this storage. */
  uint64_t *dominators;
  size_t dominator_words;
  uint64_t *frontiers;
  size_t frontier_words;
  int *idom;
} ir_cfg_t;

bool ir_type_map_init(ir_type_map_t *map, const ir_func_t *ir,
                      size_t local_count);
void ir_type_map_free(ir_type_map_t *map);

#define IR_MAX_PASS_STATS 96

typedef struct {
  const char *name;
  double time_ms;
  size_t before_insts;
  size_t after_insts;
  int before_values;
  int after_values;
  size_t before_blocks;
  size_t after_blocks;
} ir_pass_stat_t;

typedef struct {
  size_t before_insts;
  size_t after_insts;
  int before_values;
  int after_values;
  size_t before_ops[IR_OP_COUNT];
  size_t after_ops[IR_OP_COUNT];
  ir_pass_stat_t passes[IR_MAX_PASS_STATS];
  size_t pass_count;
  double total_time_ms;
} ir_opt_stats_t;

void ir_func_free(ir_func_t *f);
/* Deep-copy `src` into empty `dst`. Caller owns `dst` and must free it. */
bool ir_func_clone(const ir_func_t *src, ir_func_t *dst);
int ir_emit(ir_func_t *f, ir_inst_t inst);
/* Resets *in to a NOP, freeing all instruction-owned metadata. Used by
 * optimizer passes that discard an instruction in place. */
void ir_inst_discard(ir_inst_t *in);
/* Replace every operand use of `old_value` with `new_value`. Definitions are
 * never rewritten. Both values must belong to `f`; returns false otherwise. */
bool ir_replace_all_uses(ir_func_t *f, int old_value, int new_value);
/* Erase an instruction in place as a NOP, releasing its owned operands. */
bool ir_erase_instruction(ir_func_t *f, size_t index);
int *ir_build_defs(const ir_func_t *f);
bool ir_ensure_inst_space(ir_func_t *f, size_t extra);
bool ir_build_use_def(const ir_func_t *f, ir_use_def_t *out);
void ir_use_def_free(ir_use_def_t *uses);
bool ir_verify(const ir_func_t *f, char *err, size_t err_len);
/** Build CFG, dominators, immediate dominators, and dominance frontiers.
 * Reinitializes `cfg`; returns false without a partially usable analysis. */
bool ir_cfg_build(const ir_func_t *f, ir_cfg_t *cfg);
/* Builds block topology, predecessor/successor lists, and reachability only.
 * Use this for transformations that do not consume dominance facts. */
bool ir_cfg_build_topology(const ir_func_t *f, ir_cfg_t *cfg);
void ir_cfg_free(ir_cfg_t *cfg);
/* Allocates the entry-reachable blocks in deterministic reverse-postorder.
 * The caller owns the returned block array and releases it with free(). */
bool ir_cfg_reverse_postorder(const ir_cfg_t *cfg, size_t **out_blocks,
                              size_t *out_len);
bool ir_cfg_dominates(const ir_cfg_t *cfg, size_t dominator, size_t block);
bool ir_cfg_is_backedge(const ir_cfg_t *cfg, size_t predecessor,
                        size_t successor);
/* Compute the natural-loop block set for a dominance backedge. `member`
 * must have at least cfg->block_count entries and is cleared before use. */
bool ir_cfg_natural_loop_blocks(const ir_cfg_t *cfg, size_t latch,
                                size_t header, bool *member,
                                size_t member_count);
/**
 * Promote initialized, non-address-taken scalar locals to SSA values.
 *
 * On success `f` contains owned IR_PHI metadata. Optimizers preserve
 * those PHIs; machine lowering destroys them with predecessor-edge copies.
 */
bool ir_validate_constraints(const ir_func_t *f, char *err, size_t err_len);
bool ir_metadata_summary(const ir_func_t *f, ir_metadata_summary_t *summary,
                         char *err, size_t err_len);
void ir_metadata_summary_dump(FILE *out, const char *name,
                              const ir_metadata_summary_t *summary);
bool ir_analyze_values(const ir_func_t *f, ir_value_fact_t *facts,
                       size_t fact_count, char *err, size_t err_len);
bool ir_eval(const ir_func_t *f, int64_t *locals, size_t local_count,
             size_t max_steps, ir_eval_result_t *result, char *err,
             size_t err_len);
void ir_eval_result_dump(FILE *out, const char *name,
                         const ir_eval_result_t *result);
/* Release the calling thread's cached evaluator values/label maps/globals.
 * Invoke at worker shutdown after any nested evaluations have completed.
 * Does not affect other threads; idempotent when the evaluator is idle. */
void ir_eval_thread_cleanup(void);
void ir_eval_result_free(ir_eval_result_t *result);
bool ir_eval_with_calls(const ir_func_t *f, int64_t *locals, size_t local_count,
                        size_t max_steps, ir_eval_result_t *result,
                        ir_call_resolver_t resolver, void *resolver_ctx,
                        char *err, size_t err_len);
void ir_refresh_metadata(ir_func_t *f);
unsigned ir_inst_effects(const ir_inst_t *inst);
void ir_dump(FILE *out, const ir_func_t *f, const char *name);
void ir_dump_compact(FILE *out, const ir_func_t *f, const char *name);
/* Compact one-line-per-change dump: before → after. Skips unchanged/nops. */
void ir_dump_diff(FILE *out, const ir_func_t *before, const ir_func_t *after,
                  const char *pass_tag);
void ir_dump_cfg(FILE *out, const ir_func_t *f, const char *name);
void ir_dump_stats(FILE *out, const ir_opt_stats_t *stats);
bool ir_dump_binary(FILE *out, const ir_func_t *f, const char *name);
/** Load a versioned, untrusted IR transport into `out`, freeing its old
 * contents. Current output is v13.  v1--v7 are normalized into the current
 * opcode table; v8 introduces phi/effect fields, v10 parameter types, and v11
 * f64 reductions. v13 makes the trust boundary explicit: serialized range facts
 * and ephemeral optimizer-proof flags never grant authority on import, baseline
 * effects are reconstructed from opcode/symbol semantics, and canonical streams
 * must end exactly after the function payload.  Rejects incompatible/corrupt
 * formats and writes a diagnostic to `err`. */
bool ir_load_binary(FILE *in, ir_func_t *out, char *name, size_t name_len,
                    char *err, size_t err_len);
/* Canonical optimizer pass surface.  Declarations and pipeline identity are
 * generated from one manifest so pass names and implementation prototypes
 * cannot drift independently. */
#define MONAD_OPT_PASS(id, fn, name) bool fn(ir_func_t *f);
#include "opt_pass_catalog.def"
#undef MONAD_OPT_PASS

/** Optimize `f` at O0--O3. `stats` may be NULL; when supplied it receives
 * before/after counts and per-pass timings. O2+ preserve SSA PHIs until
 * machine lowering. */
void ir_set_cf_mem2reg_enabled(bool enable);
void ir_set_preserve_phis(bool preserve);
bool ir_get_preserve_phis(void);
/* Optional diagnostic controls. Names are target-independent IR pass names
 * such as "const_fold", "dce", or "cfg_simplify". */
void ir_set_pass_controls(const char *disable_pass, const char *stop_after);
/* Require verifier checkpoints after every normal optimization pass. */
void ir_set_verify_each_pass(bool enable);
/* Optional per-pass oracle callback.  Called after every successful verifier
 * checkpoint with the current IR function (usually rt_main).  The callback
 * owns any comparison state (VM, native, expected values, auxiliary functions).
 * Returning false aborts the optimization pipeline. */
typedef bool (*ir_per_pass_oracle_fn)(const ir_func_t *f, const char *pass_name,
                                      void *userdata);
void ir_set_per_pass_oracle(bool enable, ir_per_pass_oracle_fn fn,
                            void *userdata);
/* Translation-validation seed: after each pass, when both before/after are
 * pure integer straight-line IR, compare results across `trials` local
 * input vectors. trials<=0 disables. Diagnostic mode only. */
void ir_set_tv_seed(int trials);
/* True when f is pure i64 straight-line (locals + arithmetic/cmp/ret only). */
bool ir_is_pure_i64_straightline(const ir_func_t *f);
/* Differential interpreter equivalence for pure i64 straight-line before/after.
 * Returns true when ineligible (not pure straight-line) or all trials match.
 * Returns false with err filled on a concrete mismatch. */
bool ir_tv_equiv_straightline(const ir_func_t *before, const ir_func_t *after,
                              int trials, char *err, size_t err_len);
/* Z3 bitvector equivalence for pure i64 straight-line; falls back to
 * multi-input interpreter TV for branches or when Z3 is unavailable. */
bool ir_tv_smt_equiv(const ir_func_t *before, const ir_func_t *after, char *err,
                     size_t err_len);

/*
 * Return the audited effects for a known runtime call. Unknown calls retain
 * the conservative CALL|UNKNOWN_SIDE_EFFECT summary.
 */
unsigned ir_call_effect_summary(const ir_inst_t *inst);
/* Return the analysis-visible effect set, replacing a CALL's conservative
 * stored CALL|UNKNOWN summary with its audited runtime-helper summary. */
unsigned ir_effective_effects(const ir_inst_t *inst);
bool ir_effect_summary(const ir_func_t *f, unsigned *out_mask,
                       size_t *out_reads, size_t *out_writes,
                       size_t *out_calls);
bool ir_tbuf_promote_alloca(ir_func_t *f);
bool ir_devirtualize(ir_func_t *f);
bool ir_func_specialize(ir_func_t *f);
/* Self-tail-call conversion. `func_name` is the name of the function
 * currently being optimized (supplied by the builder); without a matching
 * name the pass proves nothing and must leave `f` unchanged, since IR
 * instructions carry no callee identity for self-recursion detection.
 * Argument rebinding relies on the ABI convention that parameters live in
 * local slots 0..param_count-1, spilled by the machine prologue. */
bool ir_tail_call(ir_func_t *f, const char *func_name);

size_t isle_rule_count(void);
const char *isle_rule_name(size_t i);
int isle_rule_cost(size_t i);
/** Shared ISLE applicator for IR (text/optimizer path). */
bool isle_apply_ir(ir_func_t *f);
bool ir_rewrite_fuel(ir_func_t *f);
/** Equality-saturation e-graph over pure scalar integer ops (see opt/egraph.c).
 */
void ir_egraph_stats(unsigned long long *runs,
                     unsigned long long *fuel_exhausted);

typedef struct {
  const char *name;
  const ir_func_t *func;
} ir_inline_callee_t;
void ir_set_inline_callees(const ir_inline_callee_t *callees, size_t count);

/* Cycle 06: caller-owned optimizer policy. Independent contexts can be used
 * on separate threads; simultaneous re-entry into the SAME context is not
 * supported. Callee pointers are borrowed for the duration of optimization.
 * Legacy setter functions continue to affect only the calling thread. */
#define IR_OPT_CONTROL_NAME_CAP 96u
typedef struct {
  char disabled_pass[IR_OPT_CONTROL_NAME_CAP];
  char stop_after_pass[IR_OPT_CONTROL_NAME_CAP];
  bool verify_each_pass, pass_stopped, cf_mem2reg_enabled, preserve_phis;
  bool per_pass_oracle, fast_math;
  ir_per_pass_oracle_fn oracle_fn;
  void *oracle_userdata;
  int tv_trials;
  const ir_inline_callee_t *inline_callees;
  size_t inline_callee_count;
} ir_opt_context_t;
void ir_opt_context_init(ir_opt_context_t *ctx);
bool ir_opt_context_set_pass_controls(ir_opt_context_t *ctx,
                                      const char *disable, const char *stop);
void ir_opt_context_set_inline_callees(ir_opt_context_t *ctx,
                                       const ir_inline_callee_t *callees,
                                       size_t count);
bool ir_optimize_in_context(ir_opt_context_t *ctx, ir_func_t *f,
                            ir_opt_stats_t *stats, int opt_level);
/* For optimizer submodules/callbacks: returns the active policy during an
 * invocation and this thread's legacy default context otherwise. Do not
 * retain the pointer beyond the synchronous call. */
ir_opt_context_t *ir_opt_context_current(void);

bool native_profile_write(FILE *out, uint64_t edge_count, uint64_t steps,
                          uint64_t hash);
bool native_profile_read(FILE *in, uint64_t *edge_count, uint64_t *steps,
                         uint64_t *hash);
void native_profile_set_runtime(uint64_t edges, uint64_t steps);
bool native_profile_should_inline(size_t callee_insts);
uint64_t native_profile_edges(void);
uint64_t native_profile_steps(void);
bool native_profile_load_path(const char *path, char *err, size_t err_len);
void native_profile_clear(void);
void native_profile_select(const char *name);
uint64_t native_profile_block_hot(size_t pc);
uint64_t native_profile_edge_hot(size_t from_pc, size_t to_pc);
uint64_t native_profile_loop_hot(size_t header_pc);

/*
 * Fast-math mode: when enabled (MONAD_EMIT_FAST_MATH=1), the optimizer may
 * reorder floating-point operations, fold NaN/Inf checks, and use
 * reciprocal-based strength reduction.
 */
void native_set_fast_math(bool on);
bool native_fast_math(void);

bool ir_optimize_with_stats(ir_func_t *f, ir_opt_stats_t *stats, int opt_level);
bool ir_optimize(ir_func_t *f, int opt_level);
bool ir_optimize_debug(ir_func_t *f, FILE *dump, ir_opt_stats_t *stats,
                       int opt_level);
const char *ir_op_name(ir_op_t op);

/* Count of local slots referenced in f (LOAD_LOCAL / STORE_LOCAL / ADDR_LOCAL).
 * Returns 0 when no locals are used. */
size_t ir_max_local(const ir_func_t *f);

/* Type classifiers shared by the machine lowering and the byte-emitting object
 * writers so both agree on which value classes an opcode produces. */
static inline bool ir_op_is_f64(ir_op_t op) {
  return op == IR_CONST_F64 || op == IR_ADD_F64 || op == IR_SUB_F64 ||
         op == IR_MUL_F64 || op == IR_DIV_F64 || op == IR_I64_TO_F64 ||
         op == IR_F32_TO_F64 || op == IR_SQRT_F64 || op == IR_SIN_F64 ||
         op == IR_COS_F64;
}

static inline bool ir_op_is_f32(ir_op_t op) {
  return op == IR_CONST_F32 || op == IR_ADD_F32 || op == IR_SUB_F32 ||
         op == IR_MUL_F32 || op == IR_DIV_F32 || op == IR_I64_TO_F32 ||
         op == IR_F64_TO_F32;
}

/* True when op is a control-flow barrier (label, branch, call). */
static inline bool ir_is_barrier(ir_op_t op) {
  return op == IR_LABEL || op == IR_BR || op == IR_BR_IF || op == IR_CALL;
}

#endif
