/// opt_util.h — IR optimization pass: util
//// Public contract
#ifndef MONADC_EMIT_OPT_UTIL_H
#define MONADC_EMIT_OPT_UTIL_H

#include "ir.h"
#include "ir_internal.h"
#include "emit_compat.h"

/* Float folding helpers used by const_fold and sccp. */
bool ir_float_fold_binary(ir_op_t op, int64_t a_imm, int64_t b_imm,
                              unsigned char kind, int64_t *out_imm,
                              unsigned char *out_kind);

/* Constant collection used by peephole and cfg_simplify. */
bool ir_collect_consts(const ir_func_t *f, bool *known, int64_t *value);

/* Instruction shape constructors used by peephole and strength_reduce. */
void ir_make_copy(ir_inst_t *in, int src);
void ir_make_const(ir_inst_t *in, int64_t value);
void ir_make_f64_const(ir_inst_t *in, int64_t bitcast);
void ir_make_f32_const(ir_inst_t *in, int64_t bitcast);

/* Compare/range helpers used by peephole. */
bool ir_cmp_same_value(ir_cmp_t cmp, int64_t *out);
bool ir_cmp_range_fold(ir_cmp_t cmp, const ir_range_t *a,
                        const ir_range_t *b, int64_t *out);
bool ir_range_excludes_zero(const ir_range_t *r);
bool ir_range_excludes_int64_min(const ir_range_t *r);

/* Value range recovery used by peephole and strength_reduce. */
bool ir_recover_load_local_range(const ir_func_t *f,
                                  const ir_value_fact_t *facts, int value,
                                  size_t at, ir_range_t *out);
bool ir_value_range_at(const ir_func_t *f,
                        const ir_value_fact_t *facts, int value, size_t at,
                        ir_range_t *out);
bool ir_operands_same_value(const ir_func_t *f, int a, int b, size_t at);

/* Rewriting helpers used by peephole and strength_reduce. */
int ir_find_block_const0(const ir_func_t *f, size_t at);
bool ir_rewrite_neg(ir_func_t *f, size_t *i, int src);
bool ir_rewrite_shl(ir_func_t *f, size_t *i, int src, int shift);
size_t ir_next_non_nop(const ir_func_t *f, size_t start);

/* Value remapping used by compact. */
bool ir_remap_value(const int *map, int map_len, int value, int *out);

typedef struct {
  bool address_taken;
  bool passed_to_call;
  bool returned;
  bool stored_to_memory;
  bool ffi_escape;
  bool thread_escape;
  bool unknown_call_escape;
  bool escapes;
  size_t first_escape_pc;
} ir_local_escape_info_t;

/* Shared local-slot escape classification for SROA/alias/reporting passes. */
size_t ir_local_slot_count(const ir_func_t *f);
bool ir_analyze_local_escapes(const ir_func_t *f,
                                ir_local_escape_info_t *info,
                                size_t slot_count);

/* Function-level queries used by the optimization pipeline. */
bool ir_has_control_flow(const ir_func_t *f);
bool ir_has_loop(const ir_func_t *f);
bool ir_has_local_mem(const ir_func_t *f);
/* SSA def index shared by loop/vectorizer passes. */
int *ir_build_defs(const ir_func_t *f);
size_t ir_count_nops(const ir_func_t *f);
bool ir_compact_if_sparse(ir_func_t *f);
size_t ir_block_count(const ir_func_t *f);
uint64_t ir_debug_fingerprint(const ir_func_t *f);
void ir_pass_tag(char *buf, size_t n, const char *pass_name);
bool ir_sroa_unified(ir_func_t *f);

#endif /* IR_OPT_UTIL_H */
