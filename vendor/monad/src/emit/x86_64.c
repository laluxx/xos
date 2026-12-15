/// x86_64.c — x86-64 textual and machine-form emission
//// Implementation
/*
 * x86-64 native backend.
 *
 * Two deliberately separated lowering paths:
 *   1. optimized IR -> x86-64 instruction selection (native_x86_64_emit_ir);
 *   2. finalized machine-form -> x86-64 scalar text emission
 *      (native_x86_64_emit_mach_scalar).
 *
 * Source/frontend emission is intentionally absent: this unit consumes only
 * verified backend IR and machine form.
 *
 * Target-independent IR and machine-form semantics belong outside this file.
 * Everything here is x86-64-specific: ABI details, fixed-register constraints,
 * instruction selection, stack-frame layout, textual assembly, and target
 * legality checks. Keep correctness checks ahead of emission so an unsupported
 * shape falls back cleanly instead of producing partially valid assembly.
 *
 * Research rule: no target-specific fold is legal merely because the values fit
 * in a wider register. Memory width, ABI location, register clobbers, and fault
 * behavior are semantic properties and must be preserved explicitly.
 *
 */
#include "emit_compat.h"
#include "emit_internal.h"

#define X64_IR_MAX_SLOTS 4096

typedef struct {
  const char *name;
  int offset;
  bool known_const;
  int64_t const_value;
} x64_local_t;

typedef struct {
  native_writer_t *w;
  const native_target_info_t *target;
  const ir_func_t *ir;
  int slot_offset[X64_IR_MAX_SLOTS];
  int frame_slots;
  int frame_bytes;
  int max_local_slot;
  bool value_f64[X64_IR_MAX_SLOTS];
  bool value_f32[X64_IR_MAX_SLOTS];
  bool local_f64[X64_IR_MAX_SLOTS];
  bool local_f32[X64_IR_MAX_SLOTS];
  /*
   * valmap[i] = index of the IR instruction that defines value i,
   * or -1 if not defined.  Used for immediate-operand detection.
   */
  int def_index[X64_IR_MAX_SLOTS];
  int use_count[X64_IR_MAX_SLOTS];
  bool fused_cmp[X64_IR_MAX_SLOTS];
  bool fused_const[X64_IR_MAX_SLOTS];
  int64_t fused_imm[X64_IR_MAX_SLOTS];
  bool is_leaf;
  const char *label_prefix;
  char epilogue_label[128];
  char *err;
  size_t err_len;
} x64_ir_ctx_t;

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int x64_ir_slot(x64_ir_ctx_t *c, int value_id) {
  if (value_id < 0 || value_id >= c->ir->next_value)
    return -1;
  int s = c->frame_slots + value_id * 2;
  if (s < 0 || s + 1 >= X64_IR_MAX_SLOTS)
    return -1;
  c->slot_offset[s] = (s + 1) * 8;
  c->slot_offset[s + 1] = (s + 2) * 8;
  return s;
}

static bool x64_ir_inst_uses_value(const ir_inst_t *in, int value_id) {
  const int args[] = {in->a, in->b, in->c, in->d, in->e, in->f};
  for (size_t i = 0; i < sizeof(args) / sizeof(args[0]); ++i) {
    if (args[i] == value_id)
      return true;
  }
  if (in->op == IR_CALL) {
    for (size_t i = 0; i < in->extra_args_len; ++i) {
      if (in->extra_args[i] == value_id)
        return true;
    }
  }
  return false;
}

static void x64_ir_compute_frame(x64_ir_ctx_t *c) {
  int max_val = c->ir->next_value;
  int max_local = c->ir->param_count > 0 ? (int)c->ir->param_count - 1 : -1;
  for (int v = 0; v < max_val && v < X64_IR_MAX_SLOTS; ++v) {
    c->def_index[v] = -1;
    c->use_count[v] = 0;
  }
  for (size_t i = 0; i < c->ir->len; ++i) {
    const ir_inst_t *in = &c->ir->data[i];
    if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL) &&
        (int)in->imm > max_local)
      max_local = (int)in->imm;
    if (in->dst >= 0 && in->dst < X64_IR_MAX_SLOTS)
      c->def_index[in->dst] = (int)i;
    /*
     * Count uses of input values for next-use fusion.
     */
    const int args[] = {in->a, in->b, in->c, in->d, in->e, in->f};
    for (size_t j = 0; j < sizeof(args) / sizeof(args[0]); ++j) {
      if (args[j] >= 0 && args[j] < X64_IR_MAX_SLOTS)
        c->use_count[args[j]]++;
    }
    if (in->op == IR_CALL && in->extra_args && in->extra_args_len > 0) {
      for (size_t j = 0; j < in->extra_args_len; ++j) {
        int a = in->extra_args[j];
        if (a >= 0 && a < X64_IR_MAX_SLOTS)
          c->use_count[a]++;
      }
    }
  }
  c->is_leaf = true;
  for (size_t i = 0; i < c->ir->len; ++i) {
    ir_op_t op = c->ir->data[i].op;
    if (op == IR_CALL) {
      c->is_leaf = false;
      break;
    }
    /*
     * Vector ops and x87 trig hardcode -N(%rbp) slot addressing; force a
     * rbp frame so those references are valid even for otherwise-leaf
     * functions.
     */
    if (op == IR_VEC4_LOAD_F64 || op == IR_VEC4_STORE_F64 ||
        op == IR_VEC4_ADD_F64 || op == IR_VEC4_SUB_F64 ||
        op == IR_VEC4_MUL_F64 || op == IR_VEC4_DIV_F64 ||
        op == IR_VEC4_FMA_F64 || op == IR_VEC4_SET1_F64 ||
        op == IR_VEC4_SHUFFLE_F64 || op == IR_VEC8_LOAD_F32 ||
        op == IR_VEC8_STORE_F32 || op == IR_VEC8_ADD_F32 ||
        op == IR_VEC8_SUB_F32 || op == IR_VEC8_MUL_F32 ||
        op == IR_VEC8_DIV_F32 || op == IR_VEC8_FMA_F32 ||
        op == IR_VEC8_SET1_F32) {
      c->is_leaf = false;
      break;
    }
  }
  c->max_local_slot = max_local + 1;
  c->frame_slots = c->max_local_slot;
  /*
   * Pre-compute two consecutive slots for every IR value. Vector values
   * use the second slot for their upper half; scalar values simply leave it
   * unused.
   */
  for (int v = 0; v < max_val && c->frame_slots + v * 2 + 1 < X64_IR_MAX_SLOTS;
       ++v)
    x64_ir_slot(c, v);
  int total = c->frame_slots + max_val * 2;
  int raw = total * 8;
  /*
   * %rbx is no longer saved: after pushq %rbp, a 16-byte multiple keeps
   * %rsp SysV-aligned at every nested call.
   */
  c->frame_bytes = (raw + 15) & ~15;
}

static void x64_ir_slot_str(x64_ir_ctx_t *c, int slot, char *buf, size_t len) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS) {
    buf[0] = '\0';
    return;
  }
  if (c->is_leaf) {
    snprintf(buf, len, "%d(%%rsp)", c->frame_bytes - (slot + 2) * 8);
  } else {
    int off = slot < c->frame_slots ? (slot + 1) * 8 : c->slot_offset[slot];
    snprintf(buf, len, "-%d(%%rbp)", off);
  }
}

/*
 * A rematerialized immediate must not cross an instruction that consumes a
 * fixed register.  The value's stack home is the conservative handoff across
 * those boundaries.
 */
static bool x64_ir_is_fixed_clobber(x64_ir_ctx_t *c, const ir_inst_t *in,
                                    size_t idx);

/*
 * Resolve a value through explicit COPY definitions to its CONST_I64 root.
 * The complete chain must lie in one fixed-register-safe region.
 */
static bool x64_ir_try_remat_i64(x64_ir_ctx_t *c, int value_id, size_t use_idx,
                                 int64_t *out) {
  if (value_id < 0 || value_id >= X64_IR_MAX_SLOTS || use_idx > c->ir->len)
    return false;
  int current = value_id;
  size_t before = use_idx;
  size_t root = 0;
  int64_t imm = 0;
  for (size_t hops = 0; hops < X64_IR_MAX_SLOTS; ++hops) {
    int di = c->def_index[current];
    if (di < 0 || (size_t)di >= before)
      return false;
    const ir_inst_t *def = &c->ir->data[di];
    if (def->dst != current)
      return false;
    if (def->op == IR_CONST_I64) {
      root = (size_t)di;
      imm = def->imm;
      break;
    }
    if (def->op != IR_COPY || def->a < 0 || def->a >= X64_IR_MAX_SLOTS)
      return false;
    current = def->a;
    before = (size_t)di;
    if (hops + 1 == X64_IR_MAX_SLOTS)
      return false;
  }
  for (size_t i = root + 1; i < use_idx; ++i) {
    if (x64_ir_is_fixed_clobber(c, &c->ir->data[i], i))
      return false;
  }
  *out = imm;
  return true;
}

static bool x64_ir_is_fixed_clobber(x64_ir_ctx_t *c, const ir_inst_t *in,
                                    size_t idx) {
  switch (in->op) {
  case IR_CALL:
  case IR_DIV_I64:
  case IR_MOD_I64:
    return true;
  case IR_SHL_I64:
  case IR_SAR_I64: {
    int64_t count = 0;
    return !x64_ir_try_remat_i64(c, in->b, idx, &count) || count < 1 ||
           count > 63;
  }
  case IR_ROR32_I64: {
    int64_t count = 0;
    return !x64_ir_try_remat_i64(c, in->b, idx, &count) || count < 0 ||
           count >= 32;
  }
  default:
    return false;
  }
}

static bool x64_ir_find_const_val(x64_ir_ctx_t *c, int value_id, int64_t *out) {
  if (!c || !c->ir || value_id < 0 || value_id >= (int)c->ir->next_value)
    return false;
  int current = value_id;
  for (size_t hops = 0; hops < 32; ++hops) {
    if (current < 0 || current >= (int)c->ir->next_value)
      return false;
    int di = c->def_index[current];
    if (di < 0 || (size_t)di >= c->ir->len)
      return false;
    const ir_inst_t *def = &c->ir->data[di];
    if (def->dst != current)
      return false;
    if (def->op == IR_CONST_I64) {
      if (out)
        *out = def->imm;
      return true;
    }
    if (def->op == IR_COPY && def->a >= 0) {
      current = def->a;
      continue;
    }
    return false;
  }
  return false;
}

/*
 * Check whether value_id has a constant/COPY definition that fits an x86-64
 * sign-extended imm32.
 */
static bool x64_ir_try_const_i32(x64_ir_ctx_t *c, int value_id, size_t use_idx,
                                 int64_t *out) {
  (void)use_idx;
  int64_t v = 0;
  if (!x64_ir_find_const_val(c, value_id, &v) || v < INT32_MIN || v > INT32_MAX)
    return false;
  *out = v;
  return true;
}

/*
 * Check whether value_id is a constant/COPY shift count.
 * x86-64 immediate shifts use counts 1 through 63.
 */
static bool x64_ir_try_shift_imm(x64_ir_ctx_t *c, int value_id, size_t use_idx,
                                 int *out) {
  (void)use_idx;
  int64_t v = 0;
  if (!x64_ir_find_const_val(c, value_id, &v) || v < 1 || v > 63)
    return false;
  *out = (int)v;
  return true;
}

/*
 * Return the shift count only for a positive power-of-two divisor. Shift
 * operands accept any count; division and modulo must not confuse a literal
 * divisor such as 5 with a shift count of 5.
 */
static bool x64_ir_try_pow2_divisor(x64_ir_ctx_t *c, int value_id,
                                    size_t use_idx, int *out) {
  int64_t divisor = 0;
  if (!x64_ir_try_const_i32(c, value_id, use_idx, &divisor) || divisor <= 1 ||
      (divisor & (divisor - 1)) != 0)
    return false;
  int shift = 0;
  while (divisor > 1) {
    divisor >>= 1;
    shift++;
  }
  *out = shift;
  return true;
}

static bool x64_ir_remat_consumer(const ir_inst_t *in, int value_id) {
  if (!x64_ir_inst_uses_value(in, value_id))
    return false;
  switch (in->op) {
  case IR_ADD_I64:
  case IR_SUB_I64:
  case IR_MUL_I64:
  case IR_AND_I64:
  case IR_OR_I64:
  case IR_XOR_I64:
  case IR_SHL_I64:
  case IR_SAR_I64:
  case IR_ROR32_I64:
  case IR_CALL:
    return true;
  default:
    return false;
  }
}

/*
 * A home may be skipped only when this value has one COPY-only path to a
 * consumer in the same safe region.  Any unknown segment keeps its home.
 */
static bool x64_ir_can_fuse_const(x64_ir_ctx_t *c, int value_id, size_t def_idx,
                                  int64_t *out) {
  int current = value_id;
  size_t current_def = def_idx;
  for (size_t hops = 0; hops < X64_IR_MAX_SLOTS; ++hops) {
    if (current < 0 || current >= X64_IR_MAX_SLOTS ||
        c->use_count[current] != 1)
      return false;
    size_t use_idx = current_def + 1;
    while (use_idx < c->ir->len &&
           !x64_ir_inst_uses_value(&c->ir->data[use_idx], current))
      use_idx++;
    if (use_idx == c->ir->len)
      return false;
    const ir_inst_t *use = &c->ir->data[use_idx];
    if (use->op == IR_COPY && use->a == current && use->dst >= 0 &&
        use->dst < X64_IR_MAX_SLOTS) {
      current = use->dst;
      current_def = use_idx;
      continue;
    }
    if (!x64_ir_remat_consumer(use, current))
      return false;
    return x64_ir_try_remat_i64(c, value_id, use_idx, out);
  }
  return false;
}

static bool x64_ir_load(x64_ir_ctx_t *c, int slot) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS)
    return false;
  if (c->is_leaf) {
    int off = c->frame_bytes - (slot + 2) * 8;
    return native_printf(c->w, "\tmovq\t%d(%%rsp), %%rax\n", off);
  }
  if (c->slot_offset[slot] <= 0)
    return false;
  return native_printf(c->w, "\tmovq\t-%d(%%rbp), %%rax\n",
                       c->slot_offset[slot]);
}

static bool x64_ir_store(x64_ir_ctx_t *c, int slot) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS)
    return false;
  if (c->is_leaf) {
    int off = c->frame_bytes - (slot + 2) * 8;
    return native_printf(c->w, "\tmovq\t%%rax, %d(%%rsp)\n", off);
  }
  if (c->slot_offset[slot] <= 0)
    return false;
  return native_printf(c->w, "\tmovq\t%%rax, -%d(%%rbp)\n",
                       c->slot_offset[slot]);
}

static bool x64_ir_materialize_i64(x64_ir_ctx_t *c, int64_t imm) {
  if (imm >= INT32_MIN && imm <= INT32_MAX)
    return native_printf(c->w, "\tmovq\t$%" PRId64 ", %%rax\n", imm);
  return native_printf(c->w, "\tmovabsq\t$%" PRId64 ", %%rax\n", imm);
}

/*
 * Load a value that may be a next-use-fused CONST_I64 whose home store was
 * skipped (see can_fuse_const).  Fused constants are rematerialized with the
 * signed form that preserves their full i64 value.
 */
static bool x64_ir_load_value(x64_ir_ctx_t *c, int value_id) {
  if (value_id >= 0 && value_id < X64_IR_MAX_SLOTS &&
      c->fused_const[value_id]) {
    return x64_ir_materialize_i64(c, c->fused_imm[value_id]);
  }
  return x64_ir_load(c, x64_ir_slot(c, value_id));
}

static bool x64_ir_load_xmm(x64_ir_ctx_t *c, int slot, int xmm) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS || xmm < 0 || xmm > 15)
    return false;
  if (c->is_leaf) {
    int off = c->frame_bytes - (slot + 2) * 8;
    return native_printf(c->w, "\tmovsd\t%d(%%rsp), %%xmm%d\n", off, xmm);
  }
  if (c->slot_offset[slot] <= 0)
    return false;
  return native_printf(c->w, "\tmovsd\t-%d(%%rbp), %%xmm%d\n",
                       c->slot_offset[slot], xmm);
}

static bool x64_ir_store_xmm(x64_ir_ctx_t *c, int slot, int xmm) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS || xmm < 0 || xmm > 15)
    return false;
  if (c->is_leaf) {
    int off = c->frame_bytes - (slot + 2) * 8;
    return native_printf(c->w, "\tmovsd\t%%xmm%d, %d(%%rsp)\n", xmm, off);
  }
  if (c->slot_offset[slot] <= 0)
    return false;
  return native_printf(c->w, "\tmovsd\t%%xmm%d, -%d(%%rbp)\n", xmm,
                       c->slot_offset[slot]);
}

static bool x64_ir_load_xmm_f32(x64_ir_ctx_t *c, int slot, int xmm) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS || xmm < 0 || xmm > 15)
    return false;
  if (c->is_leaf) {
    int off = c->frame_bytes - (slot + 2) * 8;
    return native_printf(c->w, "\tmovss\t%d(%%rsp), %%xmm%d\n", off, xmm);
  }
  if (c->slot_offset[slot] <= 0)
    return false;
  return native_printf(c->w, "\tmovss\t-%d(%%rbp), %%xmm%d\n",
                       c->slot_offset[slot], xmm);
}

static bool x64_ir_store_xmm_f32(x64_ir_ctx_t *c, int slot, int xmm) {
  if (slot < 0 || slot >= X64_IR_MAX_SLOTS || xmm < 0 || xmm > 15)
    return false;
  if (c->is_leaf) {
    int off = c->frame_bytes - (slot + 2) * 8;
    return native_printf(c->w, "\tmovss\t%%xmm%d, %d(%%rsp)\n", xmm, off);
  }
  if (c->slot_offset[slot] <= 0)
    return false;
  return native_printf(c->w, "\tmovss\t%%xmm%d, -%d(%%rbp)\n", xmm,
                       c->slot_offset[slot]);
}

static void x64_ir_classify_values(x64_ir_ctx_t *c) {
  if (!c || !c->ir)
    return;
  size_t param_count = c->ir->param_count < X64_IR_MAX_SLOTS
                           ? c->ir->param_count
                           : X64_IR_MAX_SLOTS;
  for (size_t i = 0; i < param_count; ++i) {
    c->local_f64[i] = c->ir->param_types[i] == IR_PARAM_F64;
    c->local_f32[i] = c->ir->param_types[i] == IR_PARAM_F32;
  }
  for (size_t i = 0; i < c->ir->len; ++i) {
    const ir_inst_t *in = &c->ir->data[i];
    if (in->dst >= 0 && in->dst < X64_IR_MAX_SLOTS &&
        (ir_op_is_f64(in->op) ||
         (in->op == IR_CALL && (in->flags & IR_INST_F_RET_F64)) ||
         (in->op == IR_LOAD_I64 && (in->flags & IR_INST_F_MEM_F64))))
      c->value_f64[in->dst] = true;
    if (in->dst >= 0 && in->dst < X64_IR_MAX_SLOTS &&
        (ir_op_is_f32(in->op) ||
         ((in->flags & IR_INST_F_RET_F32) && in->op == IR_CALL)))
      c->value_f32[in->dst] = true;
  }
  bool changed = true;
  while (changed) {
    changed = false;
    for (size_t i = 0; i < c->ir->len; ++i) {
      const ir_inst_t *in = &c->ir->data[i];
      if (in->op == IR_COPY && in->dst >= 0 && in->a >= 0 &&
          in->dst < X64_IR_MAX_SLOTS && in->a < X64_IR_MAX_SLOTS &&
          c->value_f64[in->a] && !c->value_f64[in->dst]) {
        c->value_f64[in->dst] = true;
        changed = true;
      } else if (in->op == IR_COPY && in->dst >= 0 && in->a >= 0 &&
                 in->dst < X64_IR_MAX_SLOTS && in->a < X64_IR_MAX_SLOTS &&
                 c->value_f32[in->a] && !c->value_f32[in->dst]) {
        c->value_f32[in->dst] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < X64_IR_MAX_SLOTS && in->imm < X64_IR_MAX_SLOTS &&
                 c->local_f64[in->imm] && !c->value_f64[in->dst]) {
        c->value_f64[in->dst] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < X64_IR_MAX_SLOTS && in->imm < X64_IR_MAX_SLOTS &&
                 c->local_f32[in->imm] && !c->value_f32[in->dst]) {
        c->value_f32[in->dst] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < X64_IR_MAX_SLOTS && in->imm < X64_IR_MAX_SLOTS &&
                 c->value_f64[in->dst] && !c->local_f64[in->imm]) {
        c->local_f64[in->imm] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < X64_IR_MAX_SLOTS && in->imm < X64_IR_MAX_SLOTS &&
                 c->value_f32[in->dst] && !c->local_f32[in->imm]) {
        c->local_f32[in->imm] = true;
        changed = true;
      } else if (in->op == IR_STORE_LOCAL && in->a >= 0 && in->imm >= 0 &&
                 in->a < X64_IR_MAX_SLOTS && in->imm < X64_IR_MAX_SLOTS &&
                 c->value_f64[in->a] && !c->local_f64[in->imm]) {
        c->local_f64[in->imm] = true;
        changed = true;
      } else if (in->op == IR_STORE_LOCAL && in->a >= 0 && in->imm >= 0 &&
                 in->a < X64_IR_MAX_SLOTS && in->imm < X64_IR_MAX_SLOTS &&
                 c->value_f32[in->a] && !c->local_f32[in->imm]) {
        c->local_f32[in->imm] = true;
        changed = true;
      }
      if ((in->op == IR_ADD_F64 || in->op == IR_SUB_F64 ||
           in->op == IR_MUL_F64 || in->op == IR_DIV_F64 ||
           in->op == IR_SQRT_F64 || in->op == IR_SIN_F64 ||
           in->op == IR_COS_F64)) {
        if (in->a >= 0 && in->a < X64_IR_MAX_SLOTS && !c->value_f64[in->a]) {
          c->value_f64[in->a] = true;
          changed = true;
        }
        if (in->b >= 0 && in->b < X64_IR_MAX_SLOTS && !c->value_f64[in->b]) {
          c->value_f64[in->b] = true;
          changed = true;
        }
      }
      if ((in->op == IR_ADD_F32 || in->op == IR_SUB_F32 ||
           in->op == IR_MUL_F32 || in->op == IR_DIV_F32)) {
        if (in->a >= 0 && in->a < X64_IR_MAX_SLOTS && !c->value_f32[in->a]) {
          c->value_f32[in->a] = true;
          changed = true;
        }
        if (in->b >= 0 && in->b < X64_IR_MAX_SLOTS && !c->value_f32[in->b]) {
          c->value_f32[in->b] = true;
          changed = true;
        }
      }
    }
  }
}

static const char *x64_ir_setcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ:
    return "sete";
  case IR_CMP_NE:
    return "setne";
  case IR_CMP_LT:
    return "setl";
  case IR_CMP_LE:
    return "setle";
  case IR_CMP_GT:
    return "setg";
  case IR_CMP_GE:
    return "setge";
  }
  return "sete";
}

static const char *x64_ir_jcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ:
    return "je";
  case IR_CMP_NE:
    return "jne";
  case IR_CMP_LT:
    return "jl";
  case IR_CMP_LE:
    return "jle";
  case IR_CMP_GT:
    return "jg";
  case IR_CMP_GE:
    return "jge";
  }
  return "jne";
}

static const char *x64_ir_f64_setcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ:
    return "sete";
  case IR_CMP_NE:
    return "setne";
  case IR_CMP_LT:
    return "setb";
  case IR_CMP_LE:
    return "setbe";
  case IR_CMP_GT:
    return "seta";
  case IR_CMP_GE:
    return "setae";
  }
  return "sete";
}

/*
 * Check whether value_id has a full-width constant/COPY definition in this
 * use's safe region.
 */
static bool x64_ir_try_const_i64(x64_ir_ctx_t *c, int value_id, size_t use_idx,
                                 int64_t *out) {
  (void)use_idx;
  return x64_ir_find_const_val(c, value_id, out);
}

/*
 * Granlund-Montgomery signed division magic for a positive divisor ad > 1
 * (Hacker's Delight 10-3, 64-bit form).  Returns the magic multiplier M (a
 * signed 64-bit value; negative means the top bit is set) and post-shift s
 * such that, for every int64 x:
 *   q = mulhs(x, M); if (M < 0) q += x; q >>= s; q -= (x >> 63);
 * equals x / ad (C truncation toward zero).
 */
static void x64_ir_sdiv_magic(uint64_t ad, int64_t *magic_out,
                              unsigned *shift_out) {
  const uint64_t two63 = (uint64_t)1 << 63;
  uint64_t anc = two63 - 1 - (two63 % ad);
  unsigned p = 63;
  uint64_t q1 = two63 / anc;
  uint64_t r1 = two63 - q1 * anc;
  uint64_t q2 = two63 / ad;
  uint64_t r2 = two63 - q2 * ad;
  uint64_t delta;
  do {
    p++;
    q1 <<= 1;
    r1 <<= 1;
    if (r1 >= anc) {
      q1++;
      r1 -= anc;
    }
    q2 <<= 1;
    r2 <<= 1;
    if (r2 >= ad) {
      q2++;
      r2 -= ad;
    }
    delta = ad - r2;
  } while (q1 < delta || (q1 == delta && r1 == 0));
  *magic_out = (int64_t)(q2 + 1);
  *shift_out = p - 64;
}

/*
 * Emit the magic-reciprocal sequence for x / divisor (or x % divisor) where
 * divisor is a known non-power-of-2 constant and in->a holds the i64 dividend.
 * Leaves the result in %rax and stores it to in->dst.
 */
static bool x64_ir_emit_sdiv_magic(x64_ir_ctx_t *c, const ir_inst_t *in,
                                   int64_t divisor, bool want_rem) {
  uint64_t ad =
      divisor >= 0 ? (uint64_t)divisor : (uint64_t)(-(divisor + 1)) + 1;
  int64_t magic = 0;
  unsigned s = 0;
  x64_ir_sdiv_magic(ad, &magic, &s);
  bool negate = divisor < 0;
  if (!x64_ir_load_value(c, in->a) ||
      !native_put(c->w, "\tmovq\t%rax, %r9\n") ||
      !native_printf(c->w, "\tmovabsq\t$%" PRId64 ", %%r10\n", magic) ||
      !native_put(c->w, "\timulq\t%r10\n\tmovq\t%rdx, %rax\n"))
    return false;
  if (magic < 0 && !native_put(c->w, "\taddq\t%r9, %rax\n"))
    return false;
  if (s > 0 && !native_printf(c->w, "\tsarq\t$%u, %%rax\n", s))
    return false;
  if (!native_put(c->w,
                  "\tmovq\t%r9, %rcx\n\tsarq\t$63, %rcx\n\tsubq\t%rcx, %rax\n"))
    return false;
  if (negate && !native_put(c->w, "\tnegq\t%rax\n"))
    return false;
  if (want_rem) {
    if (!native_put(c->w, "\tmovq\t%rax, %r10\n\tmovq\t%r9, %rax\n"))
      return false;
    if ((int64_t)(int32_t)ad == (int64_t)ad) {
      if (!native_printf(c->w, "\timulq\t$%" PRId64 ", %%r10, %%r10\n",
                         (int64_t)ad))
        return false;
    } else if (!native_printf(c->w,
                              "\tmovabsq\t$%" PRId64
                              ", %%r11\n\timulq\t%%r11, %%r10\n",
                              (int64_t)ad)) {
      return false;
    }
    if (!native_put(c->w, "\tsubq\t%r10, %rax\n"))
      return false;
  }
  return x64_ir_store(c, x64_ir_slot(c, in->dst));
}

static bool x64_ir_emit_inst(x64_ir_ctx_t *c, const ir_inst_t *in, size_t idx) {
  switch (in->op) {
  case IR_NOP:
    return true;
  case IR_CONST_I64: {
    int64_t imm = 0;
    if (in->dst < 0)
      return true;
    x64_ir_slot(c, in->dst);
    if (x64_ir_can_fuse_const(c, in->dst, idx, &imm)) {
      c->fused_const[in->dst] = true;
      c->fused_imm[in->dst] = imm;
      return true;
    }
    return x64_ir_materialize_i64(c, in->imm) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_CONST_F64:
  case IR_CONST_F32:
    if (in->dst < 0)
      return true;
    x64_ir_slot(c, in->dst);
    return native_printf(c->w, "\tmovabsq\t$%" PRId64 ", %%rax\n", in->imm) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_COPY: {
    int64_t imm = 0;
    if (in->dst < 0)
      return true;
    if (x64_ir_can_fuse_const(c, in->dst, idx, &imm)) {
      c->fused_const[in->dst] = true;
      c->fused_imm[in->dst] = imm;
      return true;
    }
    return x64_ir_load_value(c, in->a) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_LOAD_LOCAL:
    if (in->dst < 0)
      return true;
    /*
     * Load from a local (param/mut) slot into a value slot.
     */
    if (in->imm < 0 || (int)in->imm >= c->max_local_slot) {
      native_set_err(c->err, c->err_len,
                     "ir x86-64: load.local invalid slot %" PRId64, in->imm);
      return false;
    }
    c->slot_offset[in->imm] = (in->imm + 1) * 8;
    if (emit_debug_env_enabled("MONAD_EMIT_TRACE_LOCALS"))
      fprintf(stderr,
              "[native-local] load slot=%" PRId64 " f64=%d f32=%d dst=%d\\n",
              in->imm, in->imm < X64_IR_MAX_SLOTS ? c->local_f64[in->imm] : 0,
              in->imm < X64_IR_MAX_SLOTS ? c->local_f32[in->imm] : 0, in->dst);
    if (in->imm < X64_IR_MAX_SLOTS && c->local_f64[in->imm])
      return x64_ir_load_xmm(c, (int)in->imm, 0) &&
             x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
    if (in->imm < X64_IR_MAX_SLOTS && c->local_f32[in->imm])
      return x64_ir_load_xmm_f32(c, (int)in->imm, 0) &&
             x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
    return x64_ir_load(c, (int)in->imm) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_ADDR_LOCAL:
    if (in->dst < 0)
      return true;
    if (in->imm < 0 || (int)in->imm >= c->max_local_slot) {
      native_set_err(c->err, c->err_len,
                     "ir x86-64: addr.local invalid slot %" PRId64, in->imm);
      return false;
    }
    c->slot_offset[in->imm] = (in->imm + 1) * 8;
    /*
     * Leaf functions do not establish %rbp.  Use the same slot spelling as
     * loads/stores so addr_of(local) aliases the actual O0 frame slot.
     */
    char addr[64];
    x64_ir_slot_str(c, (int)in->imm, addr, sizeof(addr));
    return native_printf(c->w, "\tleaq\t%s, %%rax\n", addr) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_ADDR_SYMBOL:
    if (in->dst < 0)
      return true;
    if (!in->symbol || !in->symbol[0]) {
      native_set_err(c->err, c->err_len,
                     "ir x86-64: addr.symbol missing symbol name");
      return false;
    }
    return native_printf(c->w, "\tleaq\t%s(%%rip), %%rax\n", in->symbol) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_ALLOCA:
    if (in->dst < 0)
      return true;
    return native_printf(c->w,
                         "\tsubq\t$%" PRId64
                         ", %%rsp\n\tandq\t$-16, %%rsp\n\tmovq\t%%rsp, %%rax\n",
                         in->imm) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_COPY_STRUCT:
    if (in->imm <= 0)
      return true;
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %rsi\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovq\t%rax, %rdi\n") &&
           native_printf(c->w, "\tmovq\t$%" PRId64 ", %%rcx\n\trep movsb\n",
                         in->imm);
  case IR_CAPTURE_RET:
    if (in->dst < 0)
      return true;
    switch (in->imm) {
    case 0:
      if (!native_put(c->w, "\tmovq\t%rdx, %rax\n"))
        return false;
      break;
    case 1:
      break;
    case 2:
      if (!native_put(c->w, "\tmovq\t%xmm0, %rax\n"))
        return false;
      break;
    case 3:
      if (!native_put(c->w, "\tmovq\t%xmm1, %rax\n"))
        return false;
      break;
    default:
      native_set_err(c->err, c->err_len,
                     "ir x86-64: invalid capture.ret selector");
      return false;
    }
    return x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_VEC4_ADD_F64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovapd\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\taddpd\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_SUB_F64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovapd\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tsubpd\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_MUL_F64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovapd\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tmulpd\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_DIV_F64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovapd\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tdivpd\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_FMA_F64: {
    int aslot = x64_ir_slot(c, in->a);
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, aslot, 0) &&
           native_printf(c->w, "\tmovapd\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           x64_ir_load_xmm(c, x64_ir_slot(c, in->c), 2) &&
           native_put(c->w, "\tmulpd\t%xmm1, %xmm0\n\taddpd\t%xmm2, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_SET1_F64: {
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_put(c->w, "\tmovddup\t%xmm0, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_LOAD_F64: {
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovupd\t(%rax), %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_STORE_F64: {
    return x64_ir_load_value(c, in->a) &&
           x64_ir_load_xmm(c, x64_ir_slot(c, in->b), 0) &&
           native_put(c->w, "\tmovupd\t%xmm0, (%rax)\n");
  }
  case IR_VEC4_SHUFFLE_F64: {
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tshufpd\t$%" PRId64 ", %%xmm0, %%xmm0\n",
                         in->imm & 3) &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_REDUCE_ADD_F64: {
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->b), 0) &&
           native_put(c->w, "\tmovapd\t%xmm0, %xmm1\n"
                            "\tshufpd\t$1, %xmm1, %xmm1\n"
                            "\taddsd\t%xmm1, %xmm0\n") &&
           x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 1) &&
           native_put(c->w, "\taddsd\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_ADD_F32: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovaps\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\taddps\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_SUB_F32: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovaps\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tsubps\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_MUL_F32: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovaps\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tmulps\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_DIV_F32: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovaps\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tdivps\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_FMA_F32: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovaps\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->c), 2) &&
           native_put(c->w, "\tmulps\t%xmm1, %xmm0\n\taddps\t%xmm2, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_SET1_F32: {
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_put(c->w, "\tshufps\t$0, %xmm0, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_LOAD_F32: {
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovups\t(%rax), %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC8_STORE_F32: {
    return x64_ir_load_value(c, in->a) &&
           x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->b), 0) &&
           native_put(c->w, "\tmovups\t%xmm0, (%rax)\n");
  }
  case IR_VEC8_SHUFFLE_F32: {
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tshufps\t$%" PRId64 ", %%xmm0, %%xmm0\n",
                         in->imm & 0xff) &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_SET1_I64: {
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovq\t%rax, %xmm0\n"
                            "\tpunpcklqdq\t%xmm0, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_ADD_I64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovdqa\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tpaddq\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_SUB_I64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovdqa\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tpsubq\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_AND_I64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovdqa\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tpand\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_OR_I64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovdqa\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tpor\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_XOR_I64: {
    int bslot = x64_ir_slot(c, in->b);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\tmovdqa\t-%d(%%rbp), %%xmm1\n",
                         c->slot_offset[bslot]) &&
           native_put(c->w, "\tpxor\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_LOAD_I64: {
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovdqu\t(%rax), %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_STORE_I64: {
    return x64_ir_load_value(c, in->a) &&
           x64_ir_load_xmm(c, x64_ir_slot(c, in->b), 0) &&
           native_put(c->w, "\tmovdqu\t%xmm0, (%rax)\n");
  }
  case IR_VEC4_SHL_I64: {
    int shift = 0;
    if (x64_ir_try_shift_imm(c, in->b, idx, &shift))
      return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
             native_printf(c->w,
                           "\tmovdqa\t%%xmm0, %%xmm1\n\tmovq\t$%d, %%r11\n"
                           "\tmovq\t%%r11, %%xmm2\n"
                           "\tpsllq\t%%xmm2, %%xmm0\n",
                           shift) &&
             x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %xmm1\n") &&
           native_put(c->w, "\tshufps\t$0xe0, %xmm1, %xmm1\n") &&
           native_put(c->w, "\tpsllq\t%xmm1, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_VEC4_SAR_I64:
    /*
     * No producer lowers this opcode today, and there is no single
     * SSE2/AVX2 instruction for packed-qword arithmetic right shift
     * (vpsraq is AVX512-only). Fail loudly if one appears rather than
     * executing garbage; a psrad-per-dword decomposition belongs with
     * whichever feature introduces a real producer.
     */
    native_set_err(c->err, c->err_len,
                   "ir x86-64: VEC4_SAR_I64 has no producer and no "
                   "SSE2/AVX2 form");
    return false;
  case IR_STORE_LOCAL:
    if (in->imm < 0 || (int)in->imm >= c->max_local_slot) {
      native_set_err(c->err, c->err_len,
                     "ir x86-64: store.local invalid slot %" PRId64, in->imm);
      return false;
    }
    c->slot_offset[in->imm] = (in->imm + 1) * 8;
    if (emit_debug_env_enabled("MONAD_EMIT_TRACE_LOCALS"))
      fprintf(stderr,
              "[native-local] store slot=%" PRId64
              " f64=%d f32=%d value=%d vf64=%d\\n",
              in->imm, in->imm < X64_IR_MAX_SLOTS ? c->local_f64[in->imm] : 0,
              in->imm < X64_IR_MAX_SLOTS ? c->local_f32[in->imm] : 0, in->a,
              in->a >= 0 && in->a < X64_IR_MAX_SLOTS ? c->value_f64[in->a] : 0);
    if (in->a >= 0 && in->a < X64_IR_MAX_SLOTS && c->value_f64[in->a])
      return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
             x64_ir_store_xmm(c, (int)in->imm, 0);
    if (in->a >= 0 && in->a < X64_IR_MAX_SLOTS && c->value_f32[in->a])
      return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
             x64_ir_store_xmm_f32(c, (int)in->imm, 0);
    return x64_ir_load_value(c, in->a) && x64_ir_store(c, (int)in->imm);
  case IR_LOAD_I64:
    return x64_ir_load_value(c, in->a) &&
           ((in->flags & IR_INST_F_MEM_BYTE)
                ? native_put(c->w, "\tmovzbl\t(%rax), %eax\n")
                : native_put(c->w, "\tmovq\t(%rax), %rax\n")) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  case IR_STORE_I64: {
    const char *st = (in->flags & IR_INST_F_MEM_BYTE)
                         ? "\tmovb\t%r10b, (%rax)\n"
                         : "\tmovq\t%r10, (%rax)\n";
    return x64_ir_load_value(c, in->c) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) && native_put(c->w, st);
  }
  case IR_ADD_I64: {
    int64_t imm = 0;
    /*
     * addq $imm, %rax  (sign-extended 32-bit)
     */
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\taddq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    if (x64_ir_try_const_i32(c, in->a, idx, &imm))
      return x64_ir_load_value(c, in->b) &&
             native_printf(c->w, "\taddq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\taddq\t%r10, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_SUB_I64: {
    int64_t imm = 0;
    /*
     * subq $imm, %rax
     */
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\tsubq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tsubq\t%r10, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_MUL_I64: {
    int64_t imm = 0;
    /*
     * Power-of-2 strength reduction: a * 2^n → shlq $n, %rax
     */
    if (x64_ir_try_const_i32(c, in->b, idx, &imm) && imm > 0 &&
        (imm & (imm - 1)) == 0) {
      int shift = 0;
      int64_t v = imm;
      while (v > 1) {
        v >>= 1;
        shift++;
      }
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\tshlq\t$%d, %%rax\n", shift) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    }
    if (x64_ir_try_const_i32(c, in->a, idx, &imm) && imm > 0 &&
        (imm & (imm - 1)) == 0) {
      int shift = 0;
      int64_t v = imm;
      while (v > 1) {
        v >>= 1;
        shift++;
      }
      return x64_ir_load_value(c, in->b) &&
             native_printf(c->w, "\tshlq\t$%d, %%rax\n", shift) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    }
    /*
     * imulq $imm, %rax, %rax
     */
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\timulq\t$%" PRId64 ", %%rax, %%rax\n",
                           imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    if (x64_ir_try_const_i32(c, in->a, idx, &imm))
      return x64_ir_load_value(c, in->b) &&
             native_printf(c->w, "\timulq\t$%" PRId64 ", %%rax, %%rax\n",
                           imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\timulq\t%r10, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_DIV_I64: {
    int shift = 0;
    if (x64_ir_try_pow2_divisor(c, in->b, idx, &shift)) {
      int64_t mask = (1LL << shift) - 1;
      return x64_ir_load_value(c, in->a) &&
             native_put(c->w, "\tmovq\t%rax, %rcx\n") &&
             native_put(c->w, "\tsarq\t$63, %rax\n") &&
             native_printf(c->w, "\tandq\t$%" PRId64 ", %%rax\n", mask) &&
             native_put(c->w, "\taddq\t%rcx, %rax\n") &&
             native_printf(c->w, "\tsarq\t$%d, %%rax\n", shift) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    }
    int64_t d = 0;
    if (x64_ir_try_const_i64(c, in->b, idx, &d) && d != 0 && d != 1 &&
        d != -1) {
      uint64_t ad = d >= 0 ? (uint64_t)d : (uint64_t)(-(d + 1)) + 1;
      if ((ad & (ad - 1)) != 0)
        return x64_ir_emit_sdiv_magic(c, in, d, false);
    }
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tcqto\n\tidivq\t%r10\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_MOD_I64: {
    int shift = 0;
    if (x64_ir_try_pow2_divisor(c, in->b, idx, &shift)) {
      int64_t mask = (1LL << shift) - 1;
      return x64_ir_load_value(c, in->a) &&
             native_put(c->w, "\tmovq\t%rax, %rcx\n") &&
             native_put(c->w, "\tmovq\t%rax, %rdx\n") &&
             native_put(c->w, "\tsarq\t$63, %rdx\n") &&
             native_printf(c->w, "\tandq\t$%" PRId64 ", %%rdx\n", mask) &&
             native_put(c->w, "\taddq\t%rdx, %rax\n") &&
             native_printf(c->w, "\tsarq\t$%d, %%rax\n", shift) &&
             native_printf(c->w, "\tshlq\t$%d, %%rax\n", shift) &&
             native_put(c->w, "\tsubq\t%rax, %rcx\n") &&
             native_put(c->w, "\tmovq\t%rcx, %rax\n") &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    }
    int64_t d = 0;
    if (x64_ir_try_const_i64(c, in->b, idx, &d) && d != 0 && d != 1 &&
        d != -1) {
      uint64_t ad = d >= 0 ? (uint64_t)d : (uint64_t)(-(d + 1)) + 1;
      if ((ad & (ad - 1)) != 0)
        return x64_ir_emit_sdiv_magic(c, in, d, true);
    }
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tcqto\n\tidivq\t%r10\n\tmovq\t%rdx, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_AND_I64: {
    int64_t imm = 0;
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\tandq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    if (x64_ir_try_const_i32(c, in->a, idx, &imm))
      return x64_ir_load_value(c, in->b) &&
             native_printf(c->w, "\tandq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tandq\t%r10, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_OR_I64: {
    int64_t imm = 0;
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\torq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    if (x64_ir_try_const_i32(c, in->a, idx, &imm))
      return x64_ir_load_value(c, in->b) &&
             native_printf(c->w, "\torq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\torq\t%r10, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_XOR_I64: {
    int64_t imm = 0;
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\txorq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    if (x64_ir_try_const_i32(c, in->a, idx, &imm))
      return x64_ir_load_value(c, in->b) &&
             native_printf(c->w, "\txorq\t$%" PRId64 ", %%rax\n", imm) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\txorq\t%r10, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_SHL_I64: {
    int shift = 0;
    if (x64_ir_try_shift_imm(c, in->b, idx, &shift))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\tshlq\t$%d, %%rax\n", shift) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovb\t%r10b, %cl\n\tshlq\t%cl, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_SAR_I64: {
    int shift = 0;
    if (x64_ir_try_shift_imm(c, in->b, idx, &shift))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\tsarq\t$%d, %%rax\n", shift) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tmovb\t%r10b, %cl\n\tsarq\t%cl, %rax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_ROR32_I64: {
    int64_t shift = 0;
    if (x64_ir_try_const_i32(c, in->b, idx, &shift) && shift >= 0 && shift < 32)
      return x64_ir_load_value(c, in->a) &&
             native_printf(
                 c->w, "\tmovl\t%%eax, %%eax\n\trorl\t$%" PRId64 ", %%eax\n",
                 shift) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(
               c->w,
               "\tmovl\t%eax, %eax\n\tmovb\t%r10b, %cl\n\trorl\t%cl, %eax\n") &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_ADD_F64:
  case IR_SUB_F64:
  case IR_MUL_F64:
  case IR_DIV_F64: {
    const char *insn = in->op == IR_ADD_F64   ? "addsd"
                       : in->op == IR_SUB_F64 ? "subsd"
                       : in->op == IR_MUL_F64 ? "mulsd"
                                              : "divsd";
    int bslot = x64_ir_slot(c, in->b);
    char baddr[64];
    x64_ir_slot_str(c, bslot, baddr, sizeof(baddr));
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\t%s\t%s, %%xmm0\n", insn, baddr) &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_I64_TO_F64:
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tcvtsi2sdq\t%rax, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  case IR_SQRT_F64:
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_put(c->w, "\tsqrtsd\t%xmm0, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  case IR_SIN_F64:
  case IR_COS_F64: {
    char addr[64];
    x64_ir_slot_str(c, x64_ir_slot(c, in->a), addr, sizeof(addr));
    return native_printf(c->w, "\tfldl\t%s\n\tf%s\n\tfstpl\t-%d(%%rbp)\n", addr,
                         in->op == IR_SIN_F64 ? "sin" : "cos",
                         x64_ir_slot(c, in->dst));
  }
  case IR_ADD_F32:
  case IR_SUB_F32:
  case IR_MUL_F32:
  case IR_DIV_F32: {
    const char *insn = in->op == IR_ADD_F32   ? "addss"
                       : in->op == IR_SUB_F32 ? "subss"
                       : in->op == IR_MUL_F32 ? "mulss"
                                              : "divss";
    int bslot = x64_ir_slot(c, in->b);
    char baddr[64];
    x64_ir_slot_str(c, bslot, baddr, sizeof(baddr));
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_printf(c->w, "\t%s\t%s, %%xmm0\n", insn, baddr) &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  }
  case IR_I64_TO_F32:
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tcvtsi2ssq\t%rax, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  case IR_F32_TO_F64:
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           native_put(c->w, "\tcvtss2sd\t%xmm0, %xmm0\n") &&
           x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
  case IR_F64_TO_F32:
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           native_put(c->w, "\tcvtsd2ss\t%xmm0, %xmm0\n") &&
           x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
  case IR_CMP_I64: {
    if (c->fused_cmp[in->dst])
      return true;
    int64_t imm = 0;
    /*
     * cmpq $imm, %rax + setcc
     */
    if (x64_ir_try_const_i32(c, in->b, idx, &imm))
      return x64_ir_load_value(c, in->a) &&
             native_printf(c->w, "\tcmpq\t$%" PRId64 ", %%rax\n", imm) &&
             native_printf(c->w, "\t%s\t%%al\n\tmovzbq\t%%al, %%rax\n",
                           x64_ir_setcc(in->cmp)) &&
             x64_ir_store(c, x64_ir_slot(c, in->dst));
    return x64_ir_load_value(c, in->b) &&
           native_put(c->w, "\tmovq\t%rax, %r10\n") &&
           x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\tcmpq\t%r10, %rax\n") &&
           native_printf(c->w, "\t%s\t%%al\n\tmovzbq\t%%al, %%rax\n",
                         x64_ir_setcc(in->cmp)) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_CMP_F64: {
    char unordered[96];
    char done[96];
    snprintf(unordered, sizeof(unordered), ".Lir_%s_fcmp_unordered_%d",
             c->label_prefix, in->dst);
    snprintf(done, sizeof(done), ".Lir_%s_fcmp_done_%d", c->label_prefix,
             in->dst);
    int unordered_result = in->cmp == IR_CMP_NE ? 1 : 0;
    return x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0) &&
           x64_ir_load_xmm(c, x64_ir_slot(c, in->b), 1) &&
           native_put(c->w, "\tucomisd\t%xmm1, %xmm0\n") &&
           native_printf(c->w, "\tjp\t%s\n", unordered) &&
           native_printf(c->w, "\t%s\t%%al\n\tjmp\t%s\n",
                         x64_ir_f64_setcc(in->cmp), done) &&
           native_printf(c->w,
                         "%s:\n\tmovb\t$%d, %%al\n%s:\n\tmovzbq\t%%al, %%rax\n",
                         unordered, unordered_result, done) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_CMP_F32: {
    char unordered[96];
    char done[96];
    snprintf(unordered, sizeof(unordered), ".Lir_%s_fcmp_unordered_%d",
             c->label_prefix, in->dst);
    snprintf(done, sizeof(done), ".Lir_%s_fcmp_done_%d", c->label_prefix,
             in->dst);
    int unordered_result = in->cmp == IR_CMP_NE ? 1 : 0;
    return x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0) &&
           x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->b), 1) &&
           native_put(c->w, "\tucomiss\t%xmm1, %xmm0\n") &&
           native_printf(c->w, "\tjp\t%s\n", unordered) &&
           native_printf(c->w, "\t%s\t%%al\n\tjmp\t%s\n",
                         x64_ir_f64_setcc(in->cmp), done) &&
           native_printf(c->w,
                         "%s:\n\tmovb\t$%d, %%al\n%s:\n\tmovzbq\t%%al, %%rax\n",
                         unordered, unordered_result, done) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_SELECT_I64: {
    char true_addr[64];
    x64_ir_slot_str(c, x64_ir_slot(c, in->b), true_addr, sizeof(true_addr));
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\ttestq\t%rax, %rax\n") &&
           x64_ir_load_value(c, in->c) &&
           native_printf(c->w, "\tcmovne\t%s, %%rax\n", true_addr) &&
           x64_ir_store(c, x64_ir_slot(c, in->dst));
  }
  case IR_BOUNDS_CHECK: {
    char ok[128];
    snprintf(ok, sizeof(ok), ".Lir_%s_bounds_ok_%zu", c->label_prefix, idx);
    if (!x64_ir_load_value(c, in->b))
      return false;
    if (in->c >= 0) {
      if (!x64_ir_load_value(c, in->c) ||
          !native_put(c->w, "\tmovq\t%rax, %r10\n") ||
          !x64_ir_load_value(c, in->b) ||
          !native_put(c->w, "\tcmpq\t%r10, %rax\n"))
        return false;
    } else if (!native_printf(c->w, "\tcmpq\t$%" PRId64 ", %%rax\n", in->imm)) {
      return false;
    }
    return native_printf(c->w, "\tjb\t%s\n\tud2\n%s:\n", ok, ok);
  }
  case IR_LABEL:
    return native_printf(c->w, ".Lir_%s_L%" PRId64 ":\n", c->label_prefix,
                         in->imm);
  case IR_BR:
    return native_printf(c->w, "\tjmp\t.Lir_%s_L%" PRId64 "\n", c->label_prefix,
                         in->imm);
  case IR_BR_IF: {
    if (in->a >= 0 && in->a < X64_IR_MAX_SLOTS) {
      int di = c->def_index[in->a];
      if (di >= 0 && (size_t)di < c->ir->len) {
        const ir_inst_t *cmp = &c->ir->data[di];
        if (cmp->op == IR_CMP_I64 && cmp->dst == in->a) {
          c->fused_cmp[in->a] = true;
          int64_t bimm = 0;
          bool b_is_imm = x64_ir_try_const_i32(c, cmp->b, idx, &bimm);
          if (b_is_imm)
            return x64_ir_load_value(c, cmp->a) &&
                   native_printf(c->w, "\tcmpq\t$%" PRId64 ", %%rax\n", bimm) &&
                   native_printf(c->w, "\t%s\t.Lir_%s_L%" PRId64 "\n",
                                 x64_ir_jcc(cmp->cmp), c->label_prefix,
                                 in->imm);
          return x64_ir_load_value(c, cmp->b) &&
                 native_put(c->w, "\tmovq\t%rax, %r10\n") &&
                 x64_ir_load_value(c, cmp->a) &&
                 native_printf(c->w, "\tcmpq\t%%r10, %%rax\n") &&
                 native_printf(c->w, "\t%s\t.Lir_%s_L%" PRId64 "\n",
                               x64_ir_jcc(cmp->cmp), c->label_prefix, in->imm);
        }
      }
    }
    return x64_ir_load_value(c, in->a) &&
           native_put(c->w, "\ttestq\t%rax, %rax\n") &&
           native_printf(c->w, "\tjne\t.Lir_%s_L%" PRId64 "\n", c->label_prefix,
                         in->imm);
  }
  case IR_RET: {
    /*
     * Load return value into %rax (skip if -1 = void return).
     */
    if (in->a >= 0) {
      if (in->a < X64_IR_MAX_SLOTS && c->value_f64[in->a]) {
        if (!x64_ir_load_xmm(c, x64_ir_slot(c, in->a), 0))
          return false;
      } else if (in->a < X64_IR_MAX_SLOTS && c->value_f32[in->a]) {
        if (!x64_ir_load_xmm_f32(c, x64_ir_slot(c, in->a), 0))
          return false;
      } else if (!x64_ir_load_value(c, in->a)) {
        return false;
      }
    } else {
      if (!native_put(c->w, "\txorq\t%rax, %rax\n"))
        return false;
    }
    return native_printf(c->w, "\tjmp\t%s\n", c->epilogue_label);
  }
  case IR_CALL: {
    int argc = (int)in->imm;
    const char *sym_name = in->symbol ? in->symbol : "<null>";
    if (in->symbol &&
        monad_runtime_symbol_is(in->symbol, MONAD_RUNTIME_SQRT_F64) &&
        argc == 1 && in->a >= 0 && in->dst >= 0) {
      char val_str[64], dst_str[64];
      x64_ir_slot_str(c, x64_ir_slot(c, in->a), val_str, sizeof(val_str));
      x64_ir_slot_str(c, x64_ir_slot(c, in->dst), dst_str, sizeof(dst_str));
      return native_printf(c->w,
                           "\tmovsd\t%s, %%xmm0\n\tsqrtsd\t%%xmm0, "
                           "%%xmm0\n\tmovsd\t%%xmm0, %s\n",
                           val_str, dst_str);
    }
    if (argc < 0 || argc > IR_CALL_MAX_ARGS) {
      native_set_err(
          c->err, c->err_len,
          "ir x86-64: call exceeds the maximum supported argument count");
      return false;
    }
    int arg_vals[IR_CALL_MAX_ARGS];
    arg_vals[0] = in->a;
    if (argc > 1)
      arg_vals[1] = in->b;
    if (argc > 2)
      arg_vals[2] = in->c;
    if (argc > 3)
      arg_vals[3] = in->d;
    if (argc > 4)
      arg_vals[4] = in->e;
    if (argc > 5)
      arg_vals[5] = in->f;
    for (int i = 6; i < argc; ++i)
      arg_vals[i] = (in->extra_args && (size_t)(i - 6) < in->extra_args_len)
                        ? in->extra_args[i - 6]
                        : -1;
    for (int i = 0; i < argc; ++i) {
      if (arg_vals[i] < 0)
        return false;
    }
    bool arg_f64[IR_CALL_MAX_ARGS] = {0};
    bool arg_f32[IR_CALL_MAX_ARGS] = {0};
    int gp_index[IR_CALL_MAX_ARGS];
    int sse_index[IR_CALL_MAX_ARGS];
    int agg_gp[IR_CALL_MAX_ARGS][2];
    int agg_sse[IR_CALL_MAX_ARGS][2];
    bool agg_in_regs[IR_CALL_MAX_ARGS] = {0};
    int gp = 0;
    int sse = 0;
    int stack_argc = 0;
    for (int i = 0; i < argc; ++i) {
      gp_index[i] = -1;
      sse_index[i] = -1;
      agg_gp[i][0] = agg_gp[i][1] = -1;
      agg_sse[i][0] = agg_sse[i][1] = -1;
      if (in->arg_sizes && in->arg_sizes[i] > 0) {
        arg_f64[i] = false;
        arg_f32[i] = false;
        uint32_t size = IR_ARG_AGG_SIZE(in->arg_sizes[i]);
        unsigned gp_need = 0, sse_need = 0;
        bool register_eligible = true;
        for (int chunk = 0; chunk < 2; ++chunk) {
          unsigned cls = IR_ARG_AGG_CLASS(in->arg_sizes[i], chunk);
          gp_need += cls == IR_ARG_CLASS_INTEGER;
          sse_need += cls == IR_ARG_CLASS_SSE;
          if (cls != IR_ARG_CLASS_NONE && cls != IR_ARG_CLASS_INTEGER &&
              cls != IR_ARG_CLASS_SSE)
            register_eligible = false;
        }
        if (register_eligible && size <= 16 && gp + (int)gp_need <= 6 &&
            sse + (int)sse_need <= 8) {
          for (int chunk = 0; chunk < 2; ++chunk) {
            unsigned cls = IR_ARG_AGG_CLASS(in->arg_sizes[i], chunk);
            if (cls == IR_ARG_CLASS_INTEGER)
              agg_gp[i][chunk] = gp++;
            else if (cls == IR_ARG_CLASS_SSE)
              agg_sse[i][chunk] = sse++;
          }
          agg_in_regs[i] = true;
        } else {
          stack_argc += (int)((size + 7) / 8);
        }
        continue;
      }
      arg_f64[i] = arg_vals[i] < X64_IR_MAX_SLOTS && c->value_f64[arg_vals[i]];
      arg_f32[i] = arg_vals[i] < X64_IR_MAX_SLOTS && c->value_f32[arg_vals[i]];
      if (arg_f64[i] || arg_f32[i]) {
        if (sse < 8)
          sse_index[i] = sse++;
        else
          stack_argc++;
      } else {
        if (gp < 6)
          gp_index[i] = gp++;
        else
          stack_argc++;
      }
    }

    /*
     * Stack-passed args permanently move %rsp for
     * the duration of the call; pad to an even slot count so %rsp is
     * 16-byte aligned at the `call` instruction (shadow space, if any, is
     * itself a multiple of 16).
     */
    int pad = stack_argc % 2;
    if (pad && !native_put(c->w, "\tsubq\t$8, %rsp\n"))
      return false;
    /*
     * Push stack args highest-index first so the first stack arg ends up
     * closest to the top of stack (lowest address) at call time.
     */
    for (int i = argc - 1; i >= 0; --i) {
      if (gp_index[i] >= 0 || sse_index[i] >= 0 || agg_in_regs[i])
        continue;
      if (in->arg_sizes && in->arg_sizes[i] > 0) {
        uint32_t size = IR_ARG_AGG_SIZE(in->arg_sizes[i]);
        int slots = (int)((size + 7) / 8);
        if (!native_printf(c->w, "\tsubq\t$%d, %%rsp\n", slots * 8))
          return false;
        if (!x64_ir_load_value(c, arg_vals[i]))
          return false;
        if (!native_put(c->w, "\tmovq\t%rax, %rsi\n\tmovq\t%rsp, %rdi\n") ||
            !native_printf(c->w, "\tmovq\t$%" PRIu32 ", %%rcx\n\trep movsb\n",
                           size))
          return false;
        continue;
      }
      if (arg_f64[i]) {
        if (!x64_ir_load_xmm(c, x64_ir_slot(c, arg_vals[i]), 0) ||
            !native_put(c->w, "\tsubq\t$8, %rsp\n\tmovsd\t%xmm0, (%rsp)\n"))
          return false;
      } else if (arg_f32[i]) {
        if (!x64_ir_load_xmm_f32(c, x64_ir_slot(c, arg_vals[i]), 0) ||
            !native_put(c->w, "\tsubq\t$8, %rsp\n\tmovss\t%xmm0, (%rsp)\n"))
          return false;
      } else if (!x64_ir_load_value(c, arg_vals[i]) ||
                 !native_put(c->w, "\tpushq\t%rax\n")) {
        return false;
      }
    }
    for (int i = 0; i < argc; ++i) {
      if (agg_in_regs[i]) {
        if (!x64_ir_load_value(c, arg_vals[i]))
          return false;
        for (int chunk = 0; chunk < 2; ++chunk) {
          int off = chunk * 8;
          if (agg_gp[i][chunk] >= 0) {
            if (!native_printf(c->w, "\tmovq\t%d(%%rax), %s\n", off,
                               c->target->gp_arg_regs[agg_gp[i][chunk]]))
              return false;
          } else if (agg_sse[i][chunk] >= 0 &&
                     !native_printf(c->w, "\tmovq\t%d(%%rax), %%xmm%d\n", off,
                                    agg_sse[i][chunk])) {
            return false;
          }
        }
      } else if (sse_index[i] >= 0) {
        if (arg_f32[i]) {
          if (!x64_ir_load_xmm_f32(c, x64_ir_slot(c, arg_vals[i]),
                                   sse_index[i]))
            return false;
        } else if (!x64_ir_load_xmm(c, x64_ir_slot(c, arg_vals[i]),
                                    sse_index[i])) {
          return false;
        }
      } else if (gp_index[i] >= 0) {
        int64_t carg_imm = 0;
        if (x64_ir_try_const_i32(c, arg_vals[i], idx, &carg_imm)) {
          if (!native_printf(c->w, "\tmovq\t$%" PRId64 ", %s\n", carg_imm,
                             c->target->gp_arg_regs[gp_index[i]]))
            return false;
        } else {
          if (!x64_ir_load_value(c, arg_vals[i]) ||
              !native_printf(c->w, "\tmovq\t%%rax, %s\n",
                             c->target->gp_arg_regs[gp_index[i]]))
            return false;
        }
      }
    }
    if (c->target->shadow_space_bytes > 0 &&
        !native_printf(c->w, "\tsubq\t$%zu, %%rsp\n",
                       c->target->shadow_space_bytes))
      return false;
    char fn_label[256];
    if (in->flags & IR_INST_F_EXTERN) {
      snprintf(fn_label, sizeof(fn_label), "%s%s", c->target->symbol_prefix,
               sym_name);
    } else if (native_sym_has_prefix(sym_name, NATIVE_SYM_FN_PREFIX)) {
      snprintf(fn_label, sizeof(fn_label), "%s%s", c->target->symbol_prefix,
               sym_name);
    } else {
      snprintf(fn_label, sizeof(fn_label), NATIVE_FMT_FN,
               c->target->symbol_prefix, sym_name);
    }
    if (!native_printf(c->w, "\tcall\t%s\n", fn_label))
      return false;
    if (c->target->shadow_space_bytes > 0 &&
        !native_printf(c->w, "\taddq\t$%zu, %%rsp\n",
                       c->target->shadow_space_bytes))
      return false;
    if (stack_argc + pad > 0 &&
        !native_printf(c->w, "\taddq\t$%d, %%rsp\n", (stack_argc + pad) * 8))
      return false;
    if (in->dst >= 0) {
      if (in->dst < X64_IR_MAX_SLOTS && c->value_f64[in->dst])
        return x64_ir_store_xmm(c, x64_ir_slot(c, in->dst), 0);
      if (in->dst < X64_IR_MAX_SLOTS && c->value_f32[in->dst])
        return x64_ir_store_xmm_f32(c, x64_ir_slot(c, in->dst), 0);
      return x64_ir_store(c, x64_ir_slot(c, in->dst));
    }
    return true;
  }
  default:
    native_set_err(c->err, c->err_len, "ir x86-64: unsupported opcode %s",
                   ir_op_name(in->op));
    return false;
  }
}

//// Verified IR text emission
bool native_x86_64_emit_ir(native_writer_t *w,
                           const native_target_info_t *target,
                           const ir_func_t *ir, const char *func_name,
                           bool tag_return, char *err, size_t err_len) {
  if (!w || !target || !ir)
    return false;

  const char *name =
      func_name && func_name[0] ? func_name : MONAD_RUNTIME_ENTRY_SYMBOL;

  x64_ir_ctx_t ctx = {.w = w,
                      .target = target,
                      .ir = ir,
                      .frame_bytes = 0,
                      .max_local_slot = 0,
                      .label_prefix = name,
                      .err = err,
                      .err_len = err_len};
  snprintf(ctx.epilogue_label, sizeof(ctx.epilogue_label), ".Lir_epilogue_%s",
           name);
  memset(ctx.slot_offset, 0, sizeof(ctx.slot_offset));
  memset(ctx.fused_cmp, 0, sizeof(ctx.fused_cmp));
  x64_ir_compute_frame(&ctx);
  x64_ir_classify_values(&ctx);

  const char *sym = target->symbol_prefix;

  /*
   * Function header.
   */
  if (strcmp(target->object_format, "macho") == 0) {
    if (!native_put(w, "\t.p2align 4, 0x90\n"))
      return false;
  } else if (!native_printf(w, "\t.type\t%s%s,@function\n", sym, name)) {
    return false;
  }
  if (!native_printf(w, "\t.globl\t%s%s\n%s%s:\n", sym, name, sym, name))
    return false;

  /*
   * Prologue: save rbp, allocate frame.
   */
  if (ctx.is_leaf) {
    if (ctx.frame_bytes > 0 &&
        !native_printf(w, "\tsubq\t$%d, %%rsp\n", ctx.frame_bytes))
      return false;
  } else {
    if (!native_put(w, "\tpushq\t%rbp\n\tmovq\t%rsp, %rbp\n"))
      return false;
    if (ctx.frame_bytes > 0 &&
        !native_printf(w, "\tsubq\t$%d, %%rsp\n", ctx.frame_bytes))
      return false;
  }

  /*
   * Detect parameters: locals loaded before any store to that slot.
   */
  bool *param_init = NULL;
  bool *stored = NULL;
  int max_local = ctx.max_local_slot;
  if (strcmp(name, MONAD_RUNTIME_ENTRY_SYMBOL) != 0 && max_local > 0) {
    param_init = (bool *)calloc((size_t)max_local, sizeof(bool));
    stored = (bool *)calloc((size_t)max_local, sizeof(bool));
    if (ir->param_count > 0 && ir->param_count <= (size_t)max_local) {
      for (size_t i = 0; i < ir->param_count; ++i)
        param_init[i] = true;
    } else {
      for (size_t i = 0; ir && i < ir->len && param_init && stored; ++i) {
        const ir_inst_t *in = &ir->data[i];
        int lid = (int)in->imm;
        if (in->op == IR_STORE_LOCAL && lid >= 0 && lid < max_local)
          stored[lid] = true;
        else if (in->op == IR_LOAD_LOCAL && lid >= 0 && lid < max_local &&
                 !stored[lid])
          param_init[lid] = true;
      }
    }
    int gp = 0;
    int sse = 0;
    int stack = 0;
    for (int i = 0; i < max_local; ++i) {
      if (!param_init || !param_init[i])
        continue;
      bool is_f64 = i < X64_IR_MAX_SLOTS && ctx.local_f64[i];
      bool is_f32 = i < X64_IR_MAX_SLOTS && ctx.local_f32[i];
      char dst[64];
      x64_ir_slot_str(&ctx, i, dst, sizeof(dst));
      if ((is_f64 || is_f32) && sse < 8) {
        if (!native_printf(w, "\t%s\t%%xmm%d, %s\n", is_f32 ? "movss" : "movsd",
                           sse, dst)) {
          free(param_init);
          free(stored);
          return false;
        }
        sse++;
      } else if (!is_f64 && !is_f32 && gp < 6) {
        if (!native_printf(w, "\tmovq\t%s, %s\n", target->gp_arg_regs[gp],
                           dst)) {
          free(param_init);
          free(stored);
          return false;
        }
        gp++;
      } else {
        /*
         * Stack-passed parameters sit above the return address at entry.
         * A leaf frame has no %rbp save, so address it from the post-frame
         * %rsp there; non-leaf functions retain the conventional %rbp form.
         */
        int src_off = ctx.is_leaf
                          ? ctx.frame_bytes + 8 +
                                (int)target->shadow_space_bytes + stack * 8
                          : 16 + (int)target->shadow_space_bytes + stack * 8;
        const char *src_base = ctx.is_leaf ? "%rsp" : "%rbp";
        if (!native_printf(w, "\tmovq\t%d(%s), %%rax\n", src_off, src_base) ||
            !native_printf(w, "\tmovq\t%%rax, %s\n", dst)) {
          free(param_init);
          free(stored);
          return false;
        }
        stack++;
      }
    }
    free(param_init);
    free(stored);
  }

  /*
   * Emit each IR instruction.
   */
  for (size_t i = 0; i < ir->len; ++i) {
    if (trace_enabled("MONAD_EMIT_TRACE"))
      fprintf(stderr, "[emit %s] i=%zu op=%s\n", name, i,
              ir_op_name(ir->data[i].op));
    if (!x64_ir_emit_inst(&ctx, &ir->data[i], i)) {
      native_set_err(err, err_len,
                     "x86-64 emission failed in '%s' at instruction %zu (%s)",
                     name ? name : "<unknown>", i, ir_op_name(ir->data[i].op));
      return false;
    }
  }

  /*
   * Epilogue.
   */
  if (!native_printf(w, "%s:\n", ctx.epilogue_label))
    return false;
  if (tag_return && !native_put(w, "\tleaq\t1(,%rax,2), %rax\n"))
    return false;
  if (ctx.is_leaf) {
    if (ctx.frame_bytes > 0 &&
        !native_printf(w, "\taddq\t$%d, %%rsp\n", ctx.frame_bytes))
      return false;
    if (!native_put(w, "\tret\n"))
      return false;
  } else {
    if (!native_put(w, "\tleave\n\tret\n"))
      return false;
  }

  if (strcmp(target->object_format, "macho") != 0) {
    if (!native_printf(w, "\t.size\t%s%s, .-%s%s\n", sym, name, sym, name))
      return false;
  }
  return true;
}

/*
 * machine form scalar text emitter
 *
 * This is deliberately small and conservative: it is the first live
 * consumer of finalized machine form, not a second full backend.  The
 * established IR emitter remains the fallback for floats, pointers,
 * calls, aggregates, vectors, and any unsupported target shape.
 */

static bool x64_mach_is_gpr(const mach_func_t *mach, const mach_operand_t *op) {
  return op && op->kind == MACH_OPERAND_VREG && op->as.reg < mach->vreg_len &&
         (mach->vreg_types[op->as.reg] == MACH_TYPE_I64 ||
          mach->vreg_types[op->as.reg] == MACH_TYPE_PTR);
}

static bool x64_mach_is_i64(const mach_func_t *mach, const mach_operand_t *op) {
  return op && op->kind == MACH_OPERAND_VREG && op->as.reg < mach->vreg_len &&
         mach->vreg_types[op->as.reg] == MACH_TYPE_I64;
}

static bool x64_mach_is_ptr(const mach_func_t *mach, const mach_operand_t *op) {
  return op && op->kind == MACH_OPERAND_VREG && op->as.reg < mach->vreg_len &&
         mach->vreg_types[op->as.reg] == MACH_TYPE_PTR;
}

static bool x64_mach_is_f64(const mach_func_t *mach, const mach_operand_t *op) {
  return op && op->kind == MACH_OPERAND_VREG && op->as.reg < mach->vreg_len &&
         mach->vreg_types[op->as.reg] == MACH_TYPE_F64;
}

static bool x64_mach_is_f32(const mach_func_t *mach, const mach_operand_t *op) {
  return op && op->kind == MACH_OPERAND_VREG && op->as.reg < mach->vreg_len &&
         mach->vreg_types[op->as.reg] == MACH_TYPE_F32;
}

static bool x64_mach_is_float(const mach_func_t *mach,
                              const mach_operand_t *op) {
  return x64_mach_is_f64(mach, op) || x64_mach_is_f32(mach, op);
}
static bool x64_mach_is_f64_operand(const mach_func_t *mach,
                                    const mach_operand_t *op) {
  if (!op)
    return false;
  if (op->kind == MACH_OPERAND_VREG) {
    return op->as.reg < mach->vreg_len &&
           mach->vreg_types[op->as.reg] == MACH_TYPE_F64;
  }
  if (op->kind == MACH_OPERAND_FRAME) {
    return op->as.frame_index < mach->frame_slot_len &&
           mach->frame_slots[op->as.frame_index].type == MACH_TYPE_F64;
  }
  return false;
}

/*
 * Formal parameters occupy a dense frame-slot prefix. Infer its end from the
 * highest slot read before its first write, preserving unused leading params.
 */
static bool x64_mach_params(const mach_func_t *mach, bool *params,
                            size_t *gp_count, size_t *fp_count) {
  if (!mach || !gp_count || !fp_count || (!params && mach->frame_slot_len))
    return false;
  bool *stored = calloc(mach->frame_slot_len, sizeof(*stored));
  if (mach->frame_slot_len && !stored)
    return false;
  size_t prefix = mach->param_count;
  if (prefix > mach->frame_slot_len) {
    free(stored);
    return false;
  }
  for (size_t i = 0; prefix == 0 && i < mach->inst_len; ++i) {
    const mach_inst_t *in = &mach->insts[i];
    if (in->opcode == MACH_STORE && in->dst.kind == MACH_OPERAND_FRAME) {
      if (in->dst.as.frame_index >= mach->frame_slot_len) {
        free(stored);
        return false;
      }
      stored[in->dst.as.frame_index] = true;
    } else if (in->opcode == MACH_LOAD && in->src0.kind == MACH_OPERAND_FRAME) {
      if (in->src0.as.frame_index >= mach->frame_slot_len) {
        free(stored);
        return false;
      }
      if (!stored[in->src0.as.frame_index] &&
          in->src0.as.frame_index + 1 > prefix)
        prefix = in->src0.as.frame_index + 1;
    }
  }
  for (size_t i = 0; i < prefix; ++i)
    params[i] = true;
  *gp_count = 0;
  *fp_count = 0;
  for (size_t i = 0; i < prefix; ++i) {
    if (mach->frame_slots[i].type == MACH_TYPE_F32 ||
        mach->frame_slots[i].type == MACH_TYPE_F64)
      ++*fp_count;
    else
      ++*gp_count;
  }
  free(stored);
  return true;
}

static bool x64_mach_call_supported(const mach_func_t *mach,
                                    const native_target_info_t *target,
                                    const mach_inst_t *in) {
  if (!mach || !target || !in)
    return false;
  if (in->arg_sizes)
    for (size_t arg = 0; arg < in->args_len; ++arg)
      if (in->arg_sizes[arg] != 0)
        return false;
  for (size_t arg = 0; arg < in->args_len; ++arg) {
    if (!x64_mach_is_float(mach, &in->args[arg]) &&
        !x64_mach_is_gpr(mach, &in->args[arg]))
      return false;
  }
  return target->abi == NATIVE_ABI_SYSV || target->abi == NATIVE_ABI_WIN64;
}

static bool x64_mach_scalar_supported(const mach_func_t *mach,
                                      const native_target_info_t *target,
                                      const char *name) {
  if (!mach || !target || !name)
    return false;
  bool *params = calloc(mach->frame_slot_len, sizeof(*params));
  if (mach->frame_slot_len && !params)
    return false;
  size_t gp_params = 0, fp_params = 0;
  bool params_ok = x64_mach_params(mach, params, &gp_params, &fp_params);
  free(params);
  if (!params_ok ||
      (target->abi != NATIVE_ABI_SYSV && target->abi != NATIVE_ABI_WIN64))
    return false;
  for (size_t v = 0; v < mach->vreg_len; ++v)
    if (mach->vreg_types[v] != MACH_TYPE_I64 &&
        mach->vreg_types[v] != MACH_TYPE_PTR &&
        mach->vreg_types[v] != MACH_TYPE_F64 &&
        mach->vreg_types[v] != MACH_TYPE_F32)
      return false;
  for (size_t s = 0; s < mach->frame_slot_len; ++s)
    if (mach->frame_slots[s].type != MACH_TYPE_I64 &&
        mach->frame_slots[s].type != MACH_TYPE_F64 &&
        mach->frame_slots[s].type != MACH_TYPE_F32)
      return false;
  for (size_t i = 0; i < mach->inst_len; ++i) {
    const mach_inst_t *in = &mach->insts[i];
    switch (in->opcode) {
    case MACH_COPY:
      if ((!x64_mach_is_gpr(mach, &in->dst) &&
           !x64_mach_is_float(mach, &in->dst)) ||
          (in->src0.kind != MACH_OPERAND_IMM &&
           ((x64_mach_is_f64(mach, &in->dst) &&
             !x64_mach_is_f64(mach, &in->src0)) ||
            (x64_mach_is_f32(mach, &in->dst) &&
             !x64_mach_is_f32(mach, &in->src0)) ||
            (!x64_mach_is_float(mach, &in->dst) &&
             !x64_mach_is_gpr(mach, &in->src0)))))
        return false;
      break;
    case MACH_LEA:
      if (!x64_mach_is_ptr(mach, &in->dst) ||
          (in->src0.kind != MACH_OPERAND_FRAME &&
           in->src0.kind != MACH_OPERAND_SYMBOL))
        return false;
      break;
    case MACH_CONVERT:
      if (!((x64_mach_is_f64(mach, &in->dst) &&
             (x64_mach_is_i64(mach, &in->src0) ||
              x64_mach_is_f32(mach, &in->src0))) ||
            (x64_mach_is_f32(mach, &in->dst) &&
             (x64_mach_is_i64(mach, &in->src0) ||
              x64_mach_is_f64(mach, &in->src0)))))
        return false;
      break;
    case MACH_SQRT:
    case MACH_SIN:
    case MACH_COS:
      if (!x64_mach_is_f64_operand(mach, &in->dst) ||
          !x64_mach_is_f64_operand(mach, &in->src0))
        return false;
      break;
    case MACH_LOAD:
      if ((!x64_mach_is_i64(mach, &in->dst) &&
           !x64_mach_is_float(mach, &in->dst)) ||
          (in->src0.kind != MACH_OPERAND_FRAME &&
           !x64_mach_is_ptr(mach, &in->src0) &&
           !x64_mach_is_i64(mach, &in->src0)))
        return false;
      break;
    case MACH_STORE:
      if ((in->dst.kind != MACH_OPERAND_FRAME &&
           !x64_mach_is_ptr(mach, &in->dst) &&
           !x64_mach_is_i64(mach, &in->dst)) ||
          (!x64_mach_is_i64(mach, &in->src0) &&
           !x64_mach_is_float(mach, &in->src0)))
        return false;
      break;
    case MACH_ADD:
    case MACH_SUB:
    case MACH_MUL:
    case MACH_DIV:
    case MACH_MOD:
    case MACH_AND:
    case MACH_OR:
    case MACH_XOR:
    case MACH_SHL:
    case MACH_SAR:
    case MACH_ROR:
    case MACH_ROR32:
      if (!((x64_mach_is_i64(mach, &in->dst) &&
             x64_mach_is_i64(mach, &in->src0) &&
             x64_mach_is_i64(mach, &in->src1)) ||
            ((in->opcode == MACH_ADD || in->opcode == MACH_SUB ||
              in->opcode == MACH_MUL || in->opcode == MACH_DIV) &&
             x64_mach_is_f64(mach, &in->dst) &&
             x64_mach_is_f64(mach, &in->src0) &&
             x64_mach_is_f64(mach, &in->src1)) ||
            ((in->opcode == MACH_ADD || in->opcode == MACH_SUB ||
              in->opcode == MACH_MUL || in->opcode == MACH_DIV) &&
             x64_mach_is_f32(mach, &in->dst) &&
             x64_mach_is_f32(mach, &in->src0) &&
             x64_mach_is_f32(mach, &in->src1))))
        return false;
      break;
    case MACH_SELECT:
      if (!(x64_mach_is_i64(mach, &in->dst) &&
            x64_mach_is_i64(mach, &in->src0) &&
            x64_mach_is_i64(mach, &in->src1) &&
            x64_mach_is_i64(mach, &in->src2) && in->condition == MACH_COND_NE))
        return false;
      break;
    case MACH_CMP:
      if (!(x64_mach_is_i64(mach, &in->dst) &&
            ((x64_mach_is_i64(mach, &in->src0) &&
              x64_mach_is_i64(mach, &in->src1)) ||
             (x64_mach_is_f64(mach, &in->src0) &&
              x64_mach_is_f64(mach, &in->src1)) ||
             (x64_mach_is_f32(mach, &in->src0) &&
              x64_mach_is_f32(mach, &in->src1))) &&
            in->condition != MACH_COND_ALWAYS))
        return false;
      break;
    case MACH_RET:
      if (in->src0.kind != MACH_OPERAND_NONE &&
          !x64_mach_is_gpr(mach, &in->src0) &&
          !x64_mach_is_float(mach, &in->src0))
        return false;
      break;
    case MACH_BR:
      if (in->src1.kind != MACH_OPERAND_BLOCK)
        return false;
      break;
    case MACH_BR_IF:
      if (!x64_mach_is_gpr(mach, &in->src0) ||
          in->src1.kind != MACH_OPERAND_BLOCK)
        return false;
      break;
    case MACH_TRAP:
      break;
    case MACH_CALL:
      if ((in->dst.kind != MACH_OPERAND_NONE &&
           !x64_mach_is_gpr(mach, &in->dst) &&
           !x64_mach_is_float(mach, &in->dst)) ||
          in->src0.kind != MACH_OPERAND_SYMBOL ||
          !x64_mach_call_supported(mach, target, in))
        return false;
      break;
    default:
      return false;
    }
  }
  return true;
}

static long long x64_mach_offset_ll(const mach_func_t *mach,
                                    const mach_operand_t *op) {
  /*
   * Offsets are printed into "-%d(%%rbp)" strings; compute in 64-bit so
   * large frame/vreg indices cannot overflow int (UBSan caught
   * 452884203*8 here on big functions).
   */
  long long v = op->kind == MACH_OPERAND_FRAME
                    ? (long long)(op->as.frame_index + 1) * 8
                    : ((long long)mach->frame_slot_len + op->as.reg + 1) * 8;
  return v;
}
static int x64_mach_offset(const mach_func_t *mach, const mach_operand_t *op) {
  long long v = x64_mach_offset_ll(mach, op);
  return v > INT_MAX ? INT_MAX : (int)v;
}

static const char *x64_mach_setcc(mach_cond_t condition) {
  switch (condition) {
  case MACH_COND_EQ:
    return "sete";
  case MACH_COND_NE:
    return "setne";
  case MACH_COND_LT:
    return "setl";
  case MACH_COND_LE:
    return "setle";
  case MACH_COND_GT:
    return "setg";
  case MACH_COND_GE:
    return "setge";
  case MACH_COND_B:
    return "setb";
  case MACH_COND_AE:
    return "setae";
  case MACH_COND_BE:
    return "setbe";
  case MACH_COND_A:
    return "seta";
  default:
    return NULL;
  }
}

static const char *x64_mach_float_setcc(mach_cond_t condition) {
  switch (condition) {
  case MACH_COND_EQ:
    return "sete";
  case MACH_COND_NE:
    return "setne";
  case MACH_COND_LT:
    return "setb";
  case MACH_COND_LE:
    return "setbe";
  case MACH_COND_GT:
    return "seta";
  case MACH_COND_GE:
    return "setae";
  default:
    return NULL;
  }
}

/*
 * Emit `movq -off(%rbp), %rax` unless %rax already holds this vreg slot, as
 * tracked by rax_cached_off (set only when the previous instruction stored or
 * loaded that slot and nothing since clobbered %rax). Only vreg operands are
 * cached: frame slots can be address-taken and are always reloaded.
 */
static bool x64_scalar_emit_rax_load(native_writer_t *w,
                                     const mach_operand_t *op, int off,
                                     int rax_cached_off) {
  if (op->kind == MACH_OPERAND_VREG && rax_cached_off == off)
    return true;
  return native_printf(w, "\tmovq\t-%d(%%rbp), %%rax\n", off);
}

/*
 * 32-bit counterpart of x64_scalar_emit_rax_load, for mach_inst_t
 * narrow32 ops (see its field comment). A movl into %eax zero-extends the
 * upper 32 bits of %rax on real hardware, so the %rax cache stays a fully
 * valid 64-bit value afterward -- callers may keep treating
 * rax_cached_off the same way after a narrow load as after a full movq.
 */
static bool x64_scalar_emit_eax_load(native_writer_t *w,
                                     const mach_operand_t *op, int off,
                                     int rax_cached_off) {
  if (op->kind == MACH_OPERAND_VREG && rax_cached_off == off)
    return true;
  return native_printf(w, "\tmovl\t-%d(%%rbp), %%eax\n", off);
}

bool native_x86_64_emit_mach_scalar(native_writer_t *w,
                                    const native_target_info_t *target,
                                    const mach_func_t *mach,
                                    const char *func_name, bool tag_return,
                                    char *err, size_t err_len) {
  const char *name =
      func_name && func_name[0] ? func_name : MONAD_RUNTIME_ENTRY_SYMBOL;
  if (!w || !target)
    return false;
  if (!x64_mach_scalar_supported(mach, target, name)) {
    if (emit_debug_env_enabled("MONAD_EMIT_DUMP_MACH"))
      mach_dump(mach, stderr);
    if (err && err_len)
      native_set_err(err, err_len, "x86-64 scalar machine form rejected for %s",
                     name);
    return false;
  }
  if (tag_return) {
    for (size_t i = 0; i < mach->inst_len; ++i)
      if (mach->insts[i].opcode == MACH_RET &&
          x64_mach_is_float(mach, &mach->insts[i].src0))
        return false;
  }
  int frame_bytes = (int)((mach->frame_slot_len + mach->vreg_len) * 8);
  frame_bytes = (frame_bytes + 15) & ~15;
  const char *sym = target->symbol_prefix;
  char epilogue[160];
  snprintf(epilogue, sizeof(epilogue), ".Lmach_epilogue_%s", name);
  if ((strcmp(target->object_format, "macho") == 0 &&
       !native_put(w, "\t.p2align 4, 0x90\n")) ||
      (strcmp(target->object_format, "macho") != 0 &&
       !native_printf(w, "\t.type\t%s%s,@function\n", sym, name)) ||
      !native_printf(
          w, "\t.globl\t%s%s\n%s%s:\n\tpushq\t%%rbp\n\tmovq\t%%rsp, %%rbp\n",
          sym, name, sym, name) ||
      (frame_bytes && !native_printf(w, "\tsubq\t$%d, %%rsp\n", frame_bytes)))
    return false;
  if (strcmp(name, MONAD_RUNTIME_ENTRY_SYMBOL) != 0 && mach->frame_slot_len) {
    bool *params = calloc(mach->frame_slot_len, sizeof(*params));
    if (!params)
      return false;
    size_t gp_params = 0, fp_params = 0;
    if (!x64_mach_params(mach, params, &gp_params, &fp_params)) {
      free(params);
      return false;
    }
    size_t arg = 0, fp_arg = 0, ordinal = 0, stack_arg = 0;
    for (size_t slot = 0; slot < mach->frame_slot_len; ++slot)
      if (params[slot]) {
        bool is_f32 = mach->frame_slots[slot].type == MACH_TYPE_F32;
        bool is_f64 = mach->frame_slots[slot].type == MACH_TYPE_F64;
        bool from_stack = target->abi == NATIVE_ABI_WIN64
                              ? ordinal >= target->gp_arg_reg_count
                          : (is_f32 || is_f64)
                              ? fp_arg >= target->fp_arg_reg_count
                              : arg >= target->gp_arg_reg_count;
        size_t incoming = target->abi == NATIVE_ABI_WIN64 ? 16 + ordinal * 8
                                                          : 16 + stack_arg * 8;
        bool saved = false;
        if (from_stack) {
          const char *move = is_f32 ? "movss" : is_f64 ? "movsd" : "movq";
          saved = native_printf(
              w, "\t%s\t%zu(%%rbp), %s\n\t%s\t%s, -%zu(%%rbp)\n", move,
              incoming, is_f32 || is_f64 ? "%xmm0" : "%rax", move,
              is_f32 || is_f64 ? "%xmm0" : "%rax", (slot + 1) * 8);
          ++stack_arg;
        } else if (is_f32) {
          size_t index = target->abi == NATIVE_ABI_WIN64 ? ordinal : fp_arg;
          saved = native_printf(w, "\tmovss\t%s, -%zu(%%rbp)\n",
                                target->fp_arg_regs[index], (slot + 1) * 8);
        } else if (is_f64) {
          size_t index = target->abi == NATIVE_ABI_WIN64 ? ordinal : fp_arg;
          saved = native_printf(w, "\tmovsd\t%s, -%zu(%%rbp)\n",
                                target->fp_arg_regs[index], (slot + 1) * 8);
        } else {
          size_t index = target->abi == NATIVE_ABI_WIN64 ? ordinal : arg;
          saved = native_printf(w, "\tmovq\t%s, -%zu(%%rbp)\n",
                                target->gp_arg_regs[index], (slot + 1) * 8);
        }
        if (!saved) {
          free(params);
          return false;
        }
        if (target->abi == NATIVE_ABI_WIN64)
          ++ordinal;
        else if (is_f32 || is_f64)
          ++fp_arg;
        else
          ++arg;
      }
    free(params);
  }
  /*
   * Tracks the mach-offset of the vreg whose value currently sits live in
   * %rax within the current block, or -1 if unknown/stale. Only vregs are
   * ever cached here: frame slots can be address-taken (aliased through a
   * pointer), vregs by construction cannot be, so caching them is always
   * safe. Reset at every block boundary since %rax's contents on entry to
   * a block with multiple predecessors can't be assumed.
   */
  int rax_cached_off = -1;
  for (size_t block = 0; block < mach->block_len; ++block) {
    if (!native_printf(w, ".Lmach_%s_%zu:\n", name, block))
      return false;
    rax_cached_off = -1;
    const mach_block_t *b = &mach->blocks[block];
    for (size_t n = 0; n < b->inst_count; ++n) {
      const mach_inst_t *in = &mach->insts[b->first_inst + n];
      int dst = x64_mach_offset(mach, &in->dst);
      int a = x64_mach_offset(mach, &in->src0);
      int b_off = x64_mach_offset(mach, &in->src1);
      switch (in->opcode) {
      case MACH_COPY:
        if (x64_mach_is_float(mach, &in->dst)) {
          bool f32 = x64_mach_is_f32(mach, &in->dst);
          if (in->src0.kind == MACH_OPERAND_IMM) {
            if (!native_printf(w,
                               "\tmovabsq\t$%" PRId64
                               ", %%rax\n\tmovq\t%%rax, %%xmm0\n",
                               in->src0.as.imm))
              return false;
          } else if (!native_printf(w, "\t%s\t-%d(%%rbp), %%xmm0\n",
                                    f32 ? "movss" : "movsd", a)) {
            return false;
          }
          if (!native_printf(w, "\t%s\t%%xmm0, -%d(%%rbp)\n",
                             f32 ? "movss" : "movsd", dst))
            return false;
          break;
        }
        if (in->src0.kind == MACH_OPERAND_IMM) {
          if (!native_printf(w, "\tmovabsq\t$%" PRId64 ", %%rax\n",
                             in->src0.as.imm))
            return false;
        } else if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        if (!native_printf(w, "\tmovq\t%%rax, -%d(%%rbp)\n", dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG
                             ? dst
                             : (in->src0.kind == MACH_OPERAND_VREG ? a : -1);
        break;
      case MACH_LEA:
        if (in->src0.kind == MACH_OPERAND_FRAME) {
          if (!native_printf(w, "\tleaq\t-%d(%%rbp), %%rax\n", a))
            return false;
        } else if (!native_printf(w, "\tleaq\t%s(%%rip), %%rax\n",
                                  in->src0.as.symbol)) {
          return false;
        }
        if (!native_printf(w, "\tmovq\t%%rax, -%d(%%rbp)\n", dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      case MACH_CONVERT:
        if (x64_mach_is_f64(mach, &in->dst)) {
          if (x64_mach_is_i64(mach, &in->src0)) {
            if (!native_printf(
                    w,
                    "\tmovq\t-%d(%%rbp), %%rax\n\tcvtsi2sdq\t%%rax, %%xmm0\n",
                    a))
              return false;
          } else if (!native_printf(w,
                                    "\tmovss\t-%d(%%rbp), "
                                    "%%xmm0\n\tcvtss2sd\t%%xmm0, %%xmm0\n",
                                    a)) {
            return false;
          }
          if (!native_printf(w, "\tmovsd\t%%xmm0, -%d(%%rbp)\n", dst))
            return false;
        } else {
          if (x64_mach_is_i64(mach, &in->src0)) {
            if (!native_printf(
                    w,
                    "\tmovq\t-%d(%%rbp), %%rax\n\tcvtsi2ssq\t%%rax, %%xmm0\n",
                    a))
              return false;
          } else if (!native_printf(w,
                                    "\tmovsd\t-%d(%%rbp), "
                                    "%%xmm0\n\tcvtsd2ss\t%%xmm0, %%xmm0\n",
                                    a)) {
            return false;
          }
          if (!native_printf(w, "\tmovss\t%%xmm0, -%d(%%rbp)\n", dst))
            return false;
        }
        rax_cached_off = -1;
        break;
      case MACH_SQRT:
        if (!native_printf(w,
                           "\tmovsd\t-%d(%%rbp), %%xmm0\n\tsqrtsd\t%%xmm0, "
                           "%%xmm0\n\tmovsd\t%%xmm0, -%d(%%rbp)\n",
                           a, dst))
          return false;
        rax_cached_off = -1;
        break;
      case MACH_LOAD:
        if (x64_mach_is_float(mach, &in->dst)) {
          const char *move =
              x64_mach_is_f32(mach, &in->dst) ? "movss" : "movsd";
          if (in->src0.kind == MACH_OPERAND_FRAME) {
            if (!native_printf(
                    w, "\t%s\t-%d(%%rbp), %%xmm0\n\t%s\t%%xmm0, -%d(%%rbp)\n",
                    move, a, move, dst))
              return false;
          } else if (!native_printf(w,
                                    "\tmovq\t-%d(%%rbp), %%rax\n\t%s\t(%%rax), "
                                    "%%xmm0\n\t%s\t%%xmm0, -%d(%%rbp)\n",
                                    a, move, move, dst))
            return false;
          rax_cached_off = -1;
          break;
        }
        if (in->src0.kind == MACH_OPERAND_FRAME) {
          if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
            return false;
        } else {
          if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
            return false;
          if (in->byte_width) {
            if (!native_printf(w, "\tmovzbl\t(%%rax), %%eax\n"))
              return false;
          } else if (!native_printf(w, "\tmovq\t(%%rax), %%rax\n")) {
            return false;
          }
        }
        if (!native_printf(w, "\tmovq\t%%rax, -%d(%%rbp)\n", dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      case MACH_STORE:
        if (x64_mach_is_float(mach, &in->src0)) {
          const char *move =
              x64_mach_is_f32(mach, &in->src0) ? "movss" : "movsd";
          if (in->dst.kind == MACH_OPERAND_FRAME) {
            if (!native_printf(
                    w, "\t%s\t-%d(%%rbp), %%xmm0\n\t%s\t%%xmm0, -%d(%%rbp)\n",
                    move, a, move, dst))
              return false;
          } else {
            /*
             * Indirect store: MACH_STORE convention is dst=POINTER,
             * src0=VALUE. The previous form loaded the value bits into
             * rax and dereferenced them (wild read + garbage store).
             */
            if (!native_printf(w, "\tmovq\t-%d(%%rbp), %%rax\n", a))
              return false;
            if (!native_printf(w, "\tmovq\t-%d(%%rbp), %%rcx\n", dst))
              return false;
            if (!native_printf(w, "\t%s\t(%%rcx), %%xmm0\n", move))
              return false;
            if (!native_printf(w, "\t%s\t%%xmm0, (%%rax)\n", move))
              return false;
          }
          rax_cached_off = -1;
          break;
        }
        if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        if (in->dst.kind == MACH_OPERAND_FRAME) {
          if (!native_printf(w, "\tmovq\t%%rax, -%d(%%rbp)\n", dst))
            return false;
        } else if (in->byte_width) {
          if (!native_printf(
                  w, "\tmovq\t-%d(%%rbp), %%rcx\n\tmovb\t%%al, (%%rcx)\n", dst))
            return false;
        } else if (!native_printf(
                       w, "\tmovq\t-%d(%%rbp), %%rcx\n\tmovq\t%%rax, (%%rcx)\n",
                       dst)) {
          return false;
        }
        rax_cached_off = in->src0.kind == MACH_OPERAND_VREG ? a : -1;
        break;
      case MACH_ADD:
      case MACH_SUB:
      case MACH_AND:
      case MACH_OR:
      case MACH_XOR:
      case MACH_MUL:
        if (x64_mach_is_float(mach, &in->dst)) {
          bool f32 = x64_mach_is_f32(mach, &in->dst);
          const char *op = in->opcode == MACH_ADD   ? "addsd"
                           : in->opcode == MACH_SUB ? "subsd"
                                                    : "mulsd";
          if (f32)
            op = in->opcode == MACH_ADD   ? "addss"
                 : in->opcode == MACH_SUB ? "subss"
                                          : "mulss";
          if (!native_printf(w,
                             "\t%s\t-%d(%%rbp), %%xmm0\n\t%s\t-%d(%%rbp), "
                             "%%xmm0\n\t%s\t%%xmm0, -%d(%%rbp)\n",
                             f32 ? "movss" : "movsd", a, op, b_off,
                             f32 ? "movss" : "movsd", dst))
            return false;
          rax_cached_off = -1;
          break;
        }
        if (in->narrow32) {
          /*
           * Non-negative i32-safe operands/result (see mach_inst_t's
           * narrow32 field): 32-bit load + op zero-extends on write, and
           * the store below is still the full 64-bit %rax, so this is
           * bit-identical to the 64-bit path below but a byte shorter
           * per instruction (no REX.W).
           */
          if (!x64_scalar_emit_eax_load(w, &in->src0, a, rax_cached_off))
            return false;
          {
            const char *op = in->opcode == MACH_ADD   ? "addl"
                             : in->opcode == MACH_SUB ? "subl"
                             : in->opcode == MACH_AND ? "andl"
                             : in->opcode == MACH_OR  ? "orl"
                             : in->opcode == MACH_XOR ? "xorl"
                                                      : "imull";
            if (!native_printf(
                    w, "\t%s\t-%d(%%rbp), %%eax\n\tmovq\t%%rax, -%d(%%rbp)\n",
                    op, b_off, dst))
              return false;
          }
          rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
          break;
        }
        if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        {
          const char *op = in->opcode == MACH_ADD   ? "addq"
                           : in->opcode == MACH_SUB ? "subq"
                           : in->opcode == MACH_AND ? "andq"
                           : in->opcode == MACH_OR  ? "orq"
                           : in->opcode == MACH_XOR ? "xorq"
                                                    : "imulq";
          if (!native_printf(
                  w, "\t%s\t-%d(%%rbp), %%rax\n\tmovq\t%%rax, -%d(%%rbp)\n", op,
                  b_off, dst))
            return false;
        }
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      case MACH_DIV:
      case MACH_MOD:
        if (x64_mach_is_float(mach, &in->dst)) {
          bool f32 = x64_mach_is_f32(mach, &in->dst);
          if (!native_printf(w,
                             "\t%s\t-%d(%%rbp), %%xmm0\n\t%s\t-%d(%%rbp), "
                             "%%xmm0\n\t%s\t%%xmm0, -%d(%%rbp)\n",
                             f32 ? "movss" : "movsd", a,
                             f32 ? "divss" : "divsd", b_off,
                             f32 ? "movss" : "movsd", dst))
            return false;
          rax_cached_off = -1;
          break;
        }
        if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        if (!native_printf(
                w, "\tcqto\n\tidivq\t-%d(%%rbp)\n\tmovq\t%%%s, -%d(%%rbp)\n",
                b_off, in->opcode == MACH_DIV ? "rax" : "rdx", dst))
          return false;
        rax_cached_off =
            in->opcode == MACH_DIV && in->dst.kind == MACH_OPERAND_VREG ? dst
                                                                        : -1;
        break;
      case MACH_SHL:
      case MACH_SAR:
      case MACH_ROR:
        if (!x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        if (!native_printf(w,
                           "\tmovq\t-%d(%%rbp), %%rcx\n\t%s\t%%cl, "
                           "%%rax\n\tmovq\t%%rax, -%d(%%rbp)\n",
                           b_off,
                           in->opcode == MACH_SHL   ? "shlq"
                           : in->opcode == MACH_SAR ? "sarq"
                                                    : "rorq",
                           dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      case MACH_ROR32:
        if (!native_printf(
                w,
                "\tmovl\t-%d(%%rbp), %%eax\n\tmovq\t-%d(%%rbp), "
                "%%rcx\n\trorl\t%%cl, %%eax\n\tmovq\t%%rax, -%d(%%rbp)\n",
                a, b_off, dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      case MACH_SELECT: {
        int false_off = x64_mach_offset(mach, &in->src2);
        if (!native_printf(
                w,
                "\tmovq\t-%d(%%rbp), %%rax\n\ttestq\t%%rax, "
                "%%rax\n\tmovq\t-%d(%%rbp), %%rax\n\tcmovne\t-%d(%%rbp), "
                "%%rax\n\tmovq\t%%rax, -%d(%%rbp)\n",
                a, false_off, b_off, dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      }
      case MACH_CMP: {
        if (x64_mach_is_float(mach, &in->src0)) {
          const char *cc = x64_mach_float_setcc(in->condition);
          const char *cmp =
              x64_mach_is_f32(mach, &in->src0) ? "ucomiss" : "ucomisd";
          const char *move =
              x64_mach_is_f32(mach, &in->src0) ? "movss" : "movsd";
          int unordered_result = in->condition == MACH_COND_NE ? 1 : 0;
          char unordered[192];
          char done[192];
          snprintf(unordered, sizeof(unordered), ".Lmach_fcmp_unordered_%s_%u",
                   name, in->dst.as.reg);
          snprintf(done, sizeof(done), ".Lmach_fcmp_done_%s_%u", name,
                   in->dst.as.reg);
          if (!cc ||
              !native_printf(w,
                             "\t%s\t-%d(%%rbp), %%xmm0\n\t%s\t-%d(%%rbp), "
                             "%%xmm1\n\t%s\t%%xmm1, "
                             "%%xmm0\n\tjp\t%s\n\t%s\t%%al\n\tjmp\t%s\n%s:"
                             "\n\tmovb\t$%d, %%al\n%s:\n\tmovzbq\t%%al, "
                             "%%rax\n\tmovq\t%%rax, -%d(%%rbp)\n",
                             move, a, move, b_off, cmp, unordered, cc, done,
                             unordered, unordered_result, done, dst))
            return false;
          rax_cached_off = -1;
          break;
        }
        const char *cc = x64_mach_setcc(in->condition);
        if (!cc || !x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        if (!cc || !native_printf(
                       w,
                       "\tcmpq\t-%d(%%rbp), %%rax\n\t%s\t%%al\n\tmovzbq\t%%al, "
                       "%%rax\n\tmovq\t%%rax, -%d(%%rbp)\n",
                       b_off, cc, dst))
          return false;
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG ? dst : -1;
        break;
      }
      case MACH_BR:
        if (!native_printf(w, "\tjmp\t.Lmach_%s_%u\n", name,
                           in->src1.as.block_index))
          return false;
        break;
      case MACH_BR_IF:
        if (!native_printf(w, "\tcmpq\t$0, -%d(%%rbp)\n\tjne\t.Lmach_%s_%u\n",
                           a, name, in->src1.as.block_index))
          return false;
        break;
      case MACH_TRAP:
        /*
         * ud2 — raises #UD, terminating the process.
         */
        if (!native_printf(w, "\tud2\n"))
          return false;
        break;
      case MACH_CALL:
        if (in->src0.kind == MACH_OPERAND_SYMBOL && in->src0.as.symbol &&
            monad_runtime_symbol_is(in->src0.as.symbol,
                                    MONAD_RUNTIME_SQRT_F64) &&
            in->args_len == 1) {
          int arg_off = x64_mach_offset(mach, &in->args[0]);
          if (!native_printf(w,
                             "\tmovsd\t-%d(%%rbp), %%xmm0\n\tsqrtsd\t%%xmm0, "
                             "%%xmm0\n\tmovsd\t%%xmm0, -%d(%%rbp)\n",
                             arg_off, dst))
            return false;
          rax_cached_off = -1;
          break;
        }
        {
          size_t gp = 0, fp = 0, stack_args = 0;
          for (size_t arg = 0; arg < in->args_len; ++arg) {
            bool is_float = x64_mach_is_float(mach, &in->args[arg]);
            bool on_stack = target->abi == NATIVE_ABI_WIN64
                                ? arg >= target->gp_arg_reg_count
                            : is_float ? fp >= target->fp_arg_reg_count
                                       : gp >= target->gp_arg_reg_count;
            if (on_stack)
              ++stack_args;
            else if (target->abi == NATIVE_ABI_SYSV && is_float)
              ++fp;
            else if (target->abi == NATIVE_ABI_SYSV)
              ++gp;
          }
          size_t call_bytes = target->shadow_space_bytes + stack_args * 8;
          size_t stack_bytes = (call_bytes + 15) & ~(size_t)15;
          if (stack_bytes &&
              !native_printf(w, "\tsubq\t$%zu, %%rsp\n", stack_bytes))
            return false;
          gp = fp = 0;
          size_t stack_arg = 0;
          for (size_t arg = 0; arg < in->args_len; ++arg) {
            int arg_off = x64_mach_offset(mach, &in->args[arg]);
            size_t gp_index = target->abi == NATIVE_ABI_WIN64 ? arg : gp;
            size_t fp_index = target->abi == NATIVE_ABI_WIN64 ? arg : fp;
            bool is_f32 = x64_mach_is_f32(mach, &in->args[arg]);
            bool is_f64 = x64_mach_is_f64(mach, &in->args[arg]);
            bool on_stack = target->abi == NATIVE_ABI_WIN64
                                ? arg >= target->gp_arg_reg_count
                            : (is_f32 || is_f64)
                                ? fp >= target->fp_arg_reg_count
                                : gp >= target->gp_arg_reg_count;
            if (on_stack) {
              size_t offset = target->shadow_space_bytes + stack_arg * 8;
              const char *move = is_f32 ? "movss" : is_f64 ? "movsd" : "movq";
              const char *scratch = is_f32 || is_f64 ? "%xmm0" : "%rax";
              if (!native_printf(w,
                                 "\t%s\t-%d(%%rbp), %s\n\t%s\t%s, %zu(%%rsp)\n",
                                 move, arg_off, scratch, move, scratch, offset))
                return false;
              ++stack_arg;
            } else if (is_f32) {
              if (!native_printf(w, "\tmovss\t-%d(%%rbp), %s\n", arg_off,
                                 target->fp_arg_regs[fp_index]))
                return false;
              if (target->abi == NATIVE_ABI_SYSV)
                ++fp;
            } else if (is_f64) {
              if (!native_printf(w, "\tmovsd\t-%d(%%rbp), %s\n", arg_off,
                                 target->fp_arg_regs[fp_index]))
                return false;
              if (target->abi == NATIVE_ABI_SYSV)
                ++fp;
            } else {
              if (!native_printf(w, "\tmovq\t-%d(%%rbp), %s\n", arg_off,
                                 target->gp_arg_regs[gp_index]))
                return false;
              if (target->abi == NATIVE_ABI_SYSV)
                ++gp;
            }
          }
          if (!native_printf(w, "\tcall\t%s%s%s\n", target->symbol_prefix,
                             !in->call_is_extern && !native_sym_has_prefix(
                                                        in->src0.as.symbol,
                                                        NATIVE_SYM_FN_PREFIX)
                                 ? NATIVE_SYM_FN_PREFIX
                                 : "",
                             in->src0.as.symbol))
            return false;
          if (stack_bytes &&
              !native_printf(w, "\taddq\t$%zu, %%rsp\n", stack_bytes))
            return false;
          if (x64_mach_is_f32(mach, &in->dst)) {
            if (!native_printf(w, "\tmovss\t%%xmm0, -%d(%%rbp)\n", dst))
              return false;
          } else if (x64_mach_is_f64(mach, &in->dst)) {
            if (!native_printf(w, "\tmovsd\t%%xmm0, -%d(%%rbp)\n", dst))
              return false;
          } else if (in->dst.kind != MACH_OPERAND_NONE &&
                     !native_printf(w, "\tmovq\t%%rax, -%d(%%rbp)\n", dst))
            return false;
        }
        rax_cached_off = in->dst.kind == MACH_OPERAND_VREG &&
                                 !x64_mach_is_float(mach, &in->dst)
                             ? dst
                             : -1;
        break;
      case MACH_RET:
        if (x64_mach_is_float(mach, &in->src0)) {
          if (x64_mach_is_f32(mach, &in->src0)) {
            if (!native_printf(
                    w, "\tmovss\t-%d(%%rbp), %%xmm0\n\tmovd\t%%xmm0, %%eax\n",
                    a))
              return false;
          } else if (!native_printf(
                         w,
                         "\tmovsd\t-%d(%%rbp), %%xmm0\n\tmovq\t%%xmm0, %%rax\n",
                         a))
            return false;
        } else if (in->src0.kind != MACH_OPERAND_NONE &&
                   !x64_scalar_emit_rax_load(w, &in->src0, a, rax_cached_off))
          return false;
        if (!native_printf(w, "\tjmp\t%s\n", epilogue))
          return false;
        rax_cached_off = -1;
        break;
      default:
        return false;
      }
    }
  }
  if (!native_printf(w, "%s:\n", epilogue) ||
      (tag_return && !native_put(w, "\tleaq\t1(,%rax,2), %rax\n")) ||
      !native_put(w, "\tleave\n\tret\n"))
    return false;
  if (strcmp(target->object_format, "macho") != 0 &&
      !native_printf(w, "\t.size\t%s%s, .-%s%s\n", sym, name, sym, name))
    return false;
  (void)err;
  (void)err_len;
  return true;
}
