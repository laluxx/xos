/// x64_object.c — x86-64 direct IR object encoder fallback
//// Implementation
/* Direct-IR x86-64 byte encoder using stack-slot allocation and direct
 * byte emission when machine-form encoding is unavailable. */
#include "objbuf.h"
#include "emit_internal.h"
#include "machine.h"
#include "ir.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool x64_obj_bytes(x64_obj_ctx_t *c, const unsigned char *p,
                             size_t len) {
  if (!obj_emit(&c->code, p, len)) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: out of memory");
    return false;
  }
  return true;
}

static bool x64_obj_u8(x64_obj_ctx_t *c, unsigned v) {
  return x64_obj_bytes(c, (const unsigned char *)&(unsigned char){v}, 1);
}

static bool x64_obj_i32(x64_obj_ctx_t *c, int32_t v) {
  unsigned char b[4] = {(unsigned char)(v & 0xff),
                        (unsigned char)((uint32_t)v >> 8),
                        (unsigned char)((uint32_t)v >> 16),
                        (unsigned char)((uint32_t)v >> 24)};
  return x64_obj_bytes(c, b, sizeof(b));
}

static bool x64_obj_i64(x64_obj_ctx_t *c, int64_t v) {
  for (int i = 0; i < 8; ++i) {
    if (!x64_obj_u8(c, (unsigned)(((uint64_t)v >> (i * 8)) & 0xff)))
      return false;
  }
  return true;
}

static int x64_obj_align(int n, int align) {
  return (n + align - 1) & ~(align - 1);
}

static int x64_obj_value_off(const x64_obj_ctx_t *c, int value) {
  int slot = c->value_spill ? c->value_spill[value] : value;
  return -8 * (slot + 1);
}

static int x64_obj_local_off(const x64_obj_ctx_t *c, int local) {
  return -8 * (c->spill_slots + c->callee_save_slots + local + 1);
}

#define X64_EBP_OP(name, ...)                                               \
  static bool name(x64_obj_ctx_t *c, int off) {                             \
    static const unsigned char op[] = {__VA_ARGS__};                           \
    return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);      \
  }
X64_EBP_OP(x64_obj_load_rax, 0x48, 0x8b, 0x85)
X64_EBP_OP(x64_obj_lea_rax, 0x48, 0x8d, 0x85)
X64_EBP_OP(x64_obj_store_rax, 0x48, 0x89, 0x85)
X64_EBP_OP(x64_obj_load_r10, 0x4c, 0x8b, 0x95)
X64_EBP_OP(x64_obj_load_rcx, 0x48, 0x8b, 0x8d)
#undef X64_EBP_OP

static bool x64_obj_mov_rax_imm(x64_obj_ctx_t *c, int64_t v) {
  static const unsigned char op[] = {0x48, 0xb8};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i64(c, v);
}

static bool x64_obj_lea_reg(x64_obj_ctx_t *c, int reg, int off) {
  unsigned char op[] = {(unsigned char)(0x48 | (reg >= 8 ? 0x04 : 0)), 0x8d,
                        (unsigned char)(0x85 | ((reg & 7) << 3))};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

static bool x64_obj_mov_reg_reg(x64_obj_ctx_t *c, int src, int dst) {
  if (src < 0 || src > 15 || dst < 0 || dst > 15)
    return false;
  unsigned char op[] = {
      (unsigned char)(0x48 | (src >= 8 ? 0x04 : 0) |
                      (dst >= 8 ? 0x01 : 0)),
      0x89,
      (unsigned char)(0xc0 | ((src & 7) << 3) | (dst & 7))};
  return x64_obj_bytes(c, op, sizeof(op));
}

static bool x64_obj_store_reg(x64_obj_ctx_t *c, int reg, int off) {
  unsigned char op[] = {(unsigned char)(0x48 | (reg >= 8 ? 0x04 : 0)), 0x89,
                        (unsigned char)(0x85 | ((reg & 7) << 3))};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

static bool x64_obj_load_reg(x64_obj_ctx_t *c, int reg, int off) {
  unsigned char op[] = {(unsigned char)(0x48 | (reg >= 8 ? 0x04 : 0)), 0x8b,
                        (unsigned char)(0x85 | ((reg & 7) << 3))};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

static bool x64_obj_load_value_rax(x64_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid value v%d", value);
    return false;
  }
  if (c->value_reg && c->value_reg[value] >= 0)
    return x64_obj_mov_reg_reg(c, c->value_reg[value], 0);
  if (c->value_immediate && c->value_immediate[value]) {
    native_set_err(c->err, c->err_len,
                      "x86-64 object writer: immediate-only v%d was loaded",
                      value);
    return false;
  }
  return x64_obj_load_rax(c, x64_obj_value_off(c, value));
}

static bool x64_obj_load_value_r10(x64_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid value v%d", value);
    return false;
  }
  if (c->value_reg && c->value_reg[value] >= 0)
    return x64_obj_mov_reg_reg(c, c->value_reg[value], 10);
  if (c->value_immediate && c->value_immediate[value]) {
    native_set_err(c->err, c->err_len,
                      "x86-64 object writer: immediate-only v%d was loaded",
                      value);
    return false;
  }
  return x64_obj_load_r10(c, x64_obj_value_off(c, value));
}

static bool x64_obj_load_value_rcx(x64_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid value v%d", value);
    return false;
  }
  if (c->value_reg && c->value_reg[value] >= 0)
    return x64_obj_mov_reg_reg(c, c->value_reg[value], 1);
  if (c->value_immediate && c->value_immediate[value]) {
    native_set_err(c->err, c->err_len,
                      "x86-64 object writer: immediate-only v%d was loaded",
                      value);
    return false;
  }
  return x64_obj_load_rcx(c, x64_obj_value_off(c, value));
}

static bool x64_obj_store_value_rax(x64_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid destination v%d",
                      value);
    return false;
  }
  if (c->value_reg && c->value_reg[value] >= 0)
    return x64_obj_mov_reg_reg(c, 0, c->value_reg[value]);
  return x64_obj_store_rax(c, x64_obj_value_off(c, value));
}

static bool x64_obj_load_xmm(x64_obj_ctx_t *c, int off, int xmm) {
  if (xmm < 0 || xmm > 15)
    return false;
  unsigned char modrm = (unsigned char)(0x85 | ((xmm & 7) << 3));
  if (xmm >= 8) {
    unsigned char op[] = {0xf2, 0x44, 0x0f, 0x10, modrm};
    return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
  }
  unsigned char op[] = {0xf2, 0x0f, 0x10, modrm};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

static bool x64_obj_store_xmm(x64_obj_ctx_t *c, int off, int xmm) {
  if (xmm < 0 || xmm > 15)
    return false;
  unsigned char modrm = (unsigned char)(0x85 | ((xmm & 7) << 3));
  if (xmm >= 8) {
    unsigned char op[] = {0xf2, 0x44, 0x0f, 0x11, modrm};
    return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
  }
  unsigned char op[] = {0xf2, 0x0f, 0x11, modrm};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

static bool x64_obj_load_xmm_f32(x64_obj_ctx_t *c, int off, int xmm) {
  if (xmm < 0 || xmm > 15)
    return false;
  unsigned char modrm = (unsigned char)(0x85 | ((xmm & 7) << 3));
  if (xmm >= 8) {
    unsigned char op[] = {0xf3, 0x44, 0x0f, 0x10, modrm};
    return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
  }
  unsigned char op[] = {0xf3, 0x0f, 0x10, modrm};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

static bool x64_obj_store_xmm_f32(x64_obj_ctx_t *c, int off, int xmm) {
  if (xmm < 0 || xmm > 15)
    return false;
  unsigned char modrm = (unsigned char)(0x85 | ((xmm & 7) << 3));
  if (xmm >= 8) {
    unsigned char op[] = {0xf3, 0x44, 0x0f, 0x11, modrm};
    return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
  }
  unsigned char op[] = {0xf3, 0x0f, 0x11, modrm};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, off);
}

/*
 * Register-indirect SIMD move: movsd xmm, [base] / movsd [base], xmm.  Used
 * for MEM_F64 loads/stores whose address lives in a general register (the
 * common `buf + index*8` buffer access pattern), avoiding an integer->xmm
 * round-trip through rax.
 */
static bool x64_obj_load_xmm_reg(x64_obj_ctx_t *c, int xmm, int base) {
  if (xmm < 0 || xmm > 15 || base < 0 || base > 15)
    return false;
  unsigned char modrm = (unsigned char)(((xmm & 7) << 3) | (base & 7));
  unsigned char rex = (unsigned char)(0x40 | (xmm >= 8 ? 0x04 : 0) |
                                      (base >= 8 ? 0x01 : 0));
  unsigned char op[] = {0xf2, rex, 0x0f, 0x10, modrm};
  return x64_obj_bytes(c, op, sizeof(op));
}
static bool x64_obj_store_xmm_reg(x64_obj_ctx_t *c, int xmm, int base) {
  if (xmm < 0 || xmm > 15 || base < 0 || base > 15)
    return false;
  unsigned char modrm = (unsigned char)(((xmm & 7) << 3) | (base & 7));
  unsigned char rex = (unsigned char)(0x40 | (xmm >= 8 ? 0x04 : 0) |
                                      (base >= 8 ? 0x01 : 0));
  unsigned char op[] = {0xf2, rex, 0x0f, 0x11, modrm};
  return x64_obj_bytes(c, op, sizeof(op));
}

static bool x64_obj_mov_xmm(x64_obj_ctx_t *c, int src, int dst,
                                bool f32) {
  if (src < 0 || src > 15 || dst < 0 || dst > 15)
    return false;
  unsigned char modrm = (unsigned char)(0xc0 | ((dst & 7) << 3) | (src & 7));
  unsigned char rex = (unsigned char)(0x40 | ((dst & 8) ? 0x04 : 0) |
                                     ((src & 8) ? 0x01 : 0));
  if (rex != 0x40) {
    unsigned char op[] = {(unsigned char)(f32 ? 0xf3 : 0xf2), rex, 0x0f, 0x10,
                          modrm};
    return x64_obj_bytes(c, op, sizeof(op));
  }
  unsigned char op[] = {(unsigned char)(f32 ? 0xf3 : 0xf2), 0x0f, 0x10, modrm};
  return x64_obj_bytes(c, op, sizeof(op));
}

static bool x64_obj_store_float_bits(x64_obj_ctx_t *c, int value,
                                        bool f32) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid destination v%d",
                      value);
    return false;
  }
  if (c->value_xmm && c->value_xmm[value] >= 0) {
    int xmm = c->value_xmm[value];
    unsigned char modrm = (unsigned char)(0xc0 | ((xmm & 7) << 3));
    if (xmm >= 8) {
      unsigned char op64[] = {0x66, 0x48, 0x44, 0x0f, 0x6e, modrm};
      unsigned char op32[] = {0x66, 0x44, 0x0f, 0x6e, modrm};
      return f32 ? x64_obj_bytes(c, op32, sizeof(op32))
                 : x64_obj_bytes(c, op64, sizeof(op64));
    }
    unsigned char op64[] = {0x66, 0x48, 0x0f, 0x6e, modrm};
    unsigned char op32[] = {0x66, 0x0f, 0x6e, modrm};
    return f32 ? x64_obj_bytes(c, op32, sizeof(op32))
               : x64_obj_bytes(c, op64, sizeof(op64));
  }
  return x64_obj_store_value_rax(c, value);
}

static bool x64_obj_load_value_xmm(x64_obj_ctx_t *c, int value, int xmm) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid value v%d", value);
    return false;
  }
  if (c->value_xmm && c->value_xmm[value] >= 0)
    return c->value_xmm[value] == xmm
               ? true
               : x64_obj_mov_xmm(c, c->value_xmm[value], xmm, false);
  return x64_obj_load_xmm(c, x64_obj_value_off(c, value), xmm);
}

static bool x64_obj_load_value_xmm_f32(x64_obj_ctx_t *c, int value, int xmm) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid value v%d", value);
    return false;
  }
  if (c->value_xmm && c->value_xmm[value] >= 0)
    return c->value_xmm[value] == xmm
               ? true
               : x64_obj_mov_xmm(c, c->value_xmm[value], xmm, true);
  return x64_obj_load_xmm_f32(c, x64_obj_value_off(c, value), xmm);
}

static bool x64_obj_store_value_xmm_f32(x64_obj_ctx_t *c, int value, int xmm) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid destination v%d",
                      value);
    return false;
  }
  if (c->value_xmm && c->value_xmm[value] >= 0)
    return c->value_xmm[value] == xmm
               ? true
               : x64_obj_mov_xmm(c, xmm, c->value_xmm[value], true);
  return x64_obj_store_xmm_f32(c, x64_obj_value_off(c, value), xmm);
}

static bool x64_obj_store_value_xmm(x64_obj_ctx_t *c, int value, int xmm) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: invalid destination v%d",
                      value);
    return false;
  }
  if (c->value_xmm && c->value_xmm[value] >= 0)
    return c->value_xmm[value] == xmm
               ? true
               : x64_obj_mov_xmm(c, xmm, c->value_xmm[value], false);
  return x64_obj_store_xmm(c, x64_obj_value_off(c, value), xmm);
}

/*
 * Table mapping value ID to its defining instruction index in the IR function.
 * Built once per function emission, enables O(1) constant detection.
 */
void x64_obj_valmap_init(x64_obj_valmap_t *m, const ir_func_t *ir) {
  m->count = 0;
  m->defs = NULL;
  if (!ir || ir->len == 0)
    return;
  int max_v = 0;
  for (size_t i = 0; i < ir->len; ++i) {
    if (ir->data[i].dst >= 0 && ir->data[i].dst > max_v)
      max_v = ir->data[i].dst;
  }
  m->count = max_v + 1;
  m->defs = (const ir_inst_t **)calloc((size_t)m->count, sizeof(ir_inst_t *));
  if (!m->defs) { m->count = 0; return; }
  for (size_t i = 0; i < ir->len; ++i) {
    int v = ir->data[i].dst;
    if (v >= 0 && v < m->count)
      m->defs[v] = &ir->data[i];
  }
}

void x64_obj_valmap_free(x64_obj_valmap_t *m) {
  free(m->defs);
  m->defs = NULL;
  m->count = 0;
}

const ir_inst_t *x64_obj_valmap_def(x64_obj_valmap_t *m, int v) {
  if (v < 0 || v >= m->count || !m->defs)
    return NULL;
  return m->defs[v];
}

/*
 * Check if value `v` is defined by a CONST_I64 instruction with immediate `imm`.
 * Returns true and sets *out_imm on success.
 */
static bool x64_obj_try_const_i64(x64_obj_ctx_t *c, int v, int64_t *out_imm) {
  if (v < 0)
    return false;
  const ir_inst_t *inst = x64_obj_valmap_def(&c->valmap, v);
  if (!inst || inst->op != IR_CONST_I64)
    return false;
  if (out_imm)
    *out_imm = inst->imm;
  return true;
}

/*
 * Emit `op $imm, %rax` (sign-extended 32-bit immediate in %eax).
 * Returns true if the immediate fits in 32 bits.
 */
static bool x64_obj_alu_imm_rax(x64_obj_ctx_t *c, int64_t imm,
                                    const unsigned char *op_bytes, size_t op_len) {
  if (imm < INT32_MIN || imm > INT32_MAX)
    return false;
  return x64_obj_bytes(c, op_bytes, op_len) && x64_obj_i32(c, (int32_t)imm);
}

/*
 * Emit `cmp $imm, %rax` (comparison against immediate).
 */
static bool x64_obj_cmp_imm_rax(x64_obj_ctx_t *c, int64_t imm) {
  if (imm < INT32_MIN || imm > INT32_MAX)
    return false;
  static const unsigned char op[] = {0x48, 0x3d};
  return x64_obj_bytes(c, op, sizeof(op)) && x64_obj_i32(c, (int32_t)imm);
}

/*
 * Emit `add $imm, %rax` (or sub, and, or, xor with immediate).
 */
static bool x64_obj_binop_imm(x64_obj_ctx_t *c, int64_t imm,
                                  ir_op_t binop) {
  switch (binop) {
  case IR_ADD_I64: {
    static const unsigned char op[] = {0x48, 0x05};
    return x64_obj_alu_imm_rax(c, imm, op, sizeof(op));
  }
  case IR_SUB_I64: {
    static const unsigned char op[] = {0x48, 0x2d};
    return x64_obj_alu_imm_rax(c, imm, op, sizeof(op));
  }
  case IR_AND_I64: {
    static const unsigned char op[] = {0x48, 0x25};
    return x64_obj_alu_imm_rax(c, imm, op, sizeof(op));
  }
  case IR_OR_I64: {
    static const unsigned char op[] = {0x48, 0x0d};
    return x64_obj_alu_imm_rax(c, imm, op, sizeof(op));
  }
  case IR_XOR_I64: {
    static const unsigned char op[] = {0x48, 0x35};
    return x64_obj_alu_imm_rax(c, imm, op, sizeof(op));
  }
  default:
    return false;
  }
}

static int x64_obj_alu_opcode(ir_op_t op) {
  switch (op) {
  case IR_ADD_I64: return 0x03;
  case IR_SUB_I64: return 0x2b;
  case IR_AND_I64: return 0x23;
  case IR_OR_I64: return 0x0b;
  case IR_XOR_I64: return 0x33;
  default: return -1;
  }
}

static int x64_obj_alu_imm_group(ir_op_t op) {
  switch (op) {
  case IR_ADD_I64: return 0;
  case IR_OR_I64: return 1;
  case IR_AND_I64: return 4;
  case IR_SUB_I64: return 5;
  case IR_XOR_I64: return 6;
  default: return -1;
  }
}

static bool x64_obj_alu_reg_source(x64_obj_ctx_t *c, ir_op_t op,
                                      int dst_reg, int src_reg, int src_off,
                                      bool src_is_reg) {
  unsigned char rex = (unsigned char)(0x48 | (dst_reg >= 8 ? 0x04 : 0) |
                                       (src_is_reg && src_reg >= 8 ? 0x01 : 0));
  unsigned char modrm = (unsigned char)((src_is_reg ? 0xc0 : 0x85) |
                                        ((dst_reg & 7) << 3) |
                                        (src_is_reg ? src_reg & 7 : 0));
  if (op == IR_MUL_I64) {
    unsigned char bytes[] = {rex, 0x0f, 0xaf, modrm};
    return x64_obj_bytes(c, bytes, sizeof(bytes)) &&
           (src_is_reg || x64_obj_i32(c, src_off));
  }
  int opcode = x64_obj_alu_opcode(op);
  if (opcode < 0)
    return false;
  unsigned char bytes[] = {rex, (unsigned char)opcode, modrm};
  return x64_obj_bytes(c, bytes, sizeof(bytes)) &&
         (src_is_reg || x64_obj_i32(c, src_off));
}

static bool x64_obj_alu_reg_imm(x64_obj_ctx_t *c, ir_op_t op,
                                   int dst_reg, int64_t imm) {
  if (imm < INT32_MIN || imm > INT32_MAX)
    return false;
  unsigned char rex = (unsigned char)(0x48 | (dst_reg >= 8 ? 0x01 : 0));
  if (op == IR_MUL_I64) {
    unsigned char bytes[] = {
        rex, 0x69,
        (unsigned char)(0xc0 | ((dst_reg & 7) << 3) | (dst_reg & 7))};
    return x64_obj_bytes(c, bytes, sizeof(bytes)) &&
           x64_obj_i32(c, (int32_t)imm);
  }
  int group = x64_obj_alu_imm_group(op);
  if (group < 0)
    return false;
  unsigned char bytes[] = {
      rex, 0x81, (unsigned char)(0xc0 | (group << 3) | (dst_reg & 7))};
  return x64_obj_bytes(c, bytes, sizeof(bytes)) &&
         x64_obj_i32(c, (int32_t)imm);
}

static bool x64_obj_try_direct_binop(x64_obj_ctx_t *c,
                                        const ir_inst_t *in,
                                        bool *handled) {
  *handled = false;
  const char *disabled = getenv("MONAD_EMIT_NO_DIRECT_ALU");
  if (disabled && disabled[0] && strcmp(disabled, "0") != 0 &&
      strcmp(disabled, "false") != 0 && strcmp(disabled, "off") != 0)
    return true;
  if (!c->value_reg || in->dst < 0 || in->a < 0 || in->b < 0)
    return true;
  int dst = c->value_reg[in->dst];
  int lhs = c->value_reg[in->a];
  int rhs = c->value_reg[in->b];
  bool commutative = in->op == IR_ADD_I64 ||
                     in->op == IR_MUL_I64 ||
                     in->op == IR_AND_I64 ||
                     in->op == IR_OR_I64 || in->op == IR_XOR_I64;
  int source = in->b;
  int source_reg = rhs;
  if (dst < 0)
    return true;
  if (dst != lhs) {
    if (!commutative || dst != rhs)
      return true;
    source = in->a;
    source_reg = lhs;
  }
  int64_t imm = 0;
  *handled = true;
  if (x64_obj_try_const_i64(c, source, &imm) &&
      imm >= INT32_MIN && imm <= INT32_MAX)
    return x64_obj_alu_reg_imm(c, in->op, dst, imm);
  if (source_reg >= 0)
    return x64_obj_alu_reg_source(c, in->op, dst, source_reg, 0, true);
  return x64_obj_alu_reg_source(
      c, in->op, dst, 0, x64_obj_value_off(c, source), false);
}

static bool x64_obj_binop(x64_obj_ctx_t *c, const ir_inst_t *in,
                             const unsigned char *op, size_t op_len) {
  bool handled = false;
  if (!x64_obj_try_direct_binop(c, in, &handled))
    return false;
  if (handled)
    return true;
  int64_t imm = 0;
  /*
   * Try immediate operand for B: load A, op $imm, store.
   * We detect the operation from the opcode's last byte to pick the
   * correct immediate encoding.
   */
  if (x64_obj_try_const_i64(c, in->b, &imm) &&
      imm >= INT32_MIN && imm <= INT32_MAX &&
      x64_obj_load_value_rax(c, in->a) &&
      x64_obj_binop_imm(c, imm, in->op) &&
      x64_obj_store_value_rax(c, in->dst))
    return true;
  if (in->op != IR_SUB_I64 &&
      x64_obj_try_const_i64(c, in->a, &imm) &&
      imm >= INT32_MIN && imm <= INT32_MAX &&
      x64_obj_load_value_rax(c, in->b) &&
      x64_obj_binop_imm(c, imm, in->op) &&
      x64_obj_store_value_rax(c, in->dst))
    return true;
  return x64_obj_load_value_rax(c, in->a) &&
         x64_obj_load_value_r10(c, in->b) &&
         x64_obj_bytes(c, op, op_len) &&
         x64_obj_store_value_rax(c, in->dst);
}

static bool x64_obj_reserve_labels(x64_obj_ctx_t *c, size_t want) {
  if (want <= c->label_cap)
    return true;
  size_t cap = c->label_cap ? c->label_cap : 64;
  while (cap < want) {
    if (cap > SIZE_MAX / 2) {
      cap = want;
      break;
    }
    cap *= 2;
  }
  if (cap > SIZE_MAX / sizeof(*c->labels)) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: label storage too large");
    return false;
  }
  x64_obj_label_t *labels =
      realloc(c->labels, cap * sizeof(*labels));
  if (!labels) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: label allocation failed");
    return false;
  }
  c->labels = labels;
  c->label_cap = cap;
  return true;
}

static bool x64_obj_reserve_patches(x64_obj_ctx_t *c, size_t want) {
  if (want <= c->patch_cap)
    return true;
  size_t cap = c->patch_cap ? c->patch_cap : 64;
  while (cap < want) {
    if (cap > SIZE_MAX / 2) {
      cap = want;
      break;
    }
    cap *= 2;
  }
  if (cap > SIZE_MAX / sizeof(*c->patches)) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: patch storage too large");
    return false;
  }
  x64_obj_patch_t *patches =
      realloc(c->patches, cap * sizeof(*patches));
  if (!patches) {
    native_set_err(c->err, c->err_len,
                      "x86-64 ELF object writer: patch allocation failed");
    return false;
  }
  c->patches = patches;
  c->patch_cap = cap;
  return true;
}

static bool x64_obj_add_label(x64_obj_ctx_t *c, int64_t label) {
  if (!x64_obj_reserve_labels(c, c->label_count + 1))
    return false;
  for (size_t i = 0; i < c->label_count; ++i) {
    if (c->labels[i].label == label) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: duplicate label L%lld",
                        (long long)label);
      return false;
    }
  }
  c->labels[c->label_count++] =
      (x64_obj_label_t){.label = label, .off = c->code.len};
  return true;
}

static bool x64_obj_add_patch(x64_obj_ctx_t *c, int64_t label,
                                 size_t disp_off) {
  if (!x64_obj_reserve_patches(c, c->patch_count + 1))
    return false;
  c->patches[c->patch_count++] =
      (x64_obj_patch_t){.label = label, .disp_off = disp_off};
  return true;
}

static bool x64_obj_reloc_symbol(char *out, size_t out_len,
                                    const x64_obj_ctx_t *c,
                                    const char *symbol) {
  const char *prefix = c && c->target && c->target->symbol_prefix
                           ? c->target->symbol_prefix
                           : "";
  return obj_reloc_symbol(out, out_len, prefix, symbol);
}

static bool x64_obj_add_reloc(x64_obj_ctx_t *c, const char *symbol,
                                 size_t disp_off, int type) {
  if (c->reloc_count == c->reloc_cap) {
    size_t cap = c->reloc_cap ? c->reloc_cap * 2u : 64u;
    if (cap < c->reloc_cap || cap > X64_OBJ_MAX_RELOCS) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: relocation transport too large");
      return false;
    }
    x64_obj_reloc_t *grown =
        realloc(c->relocs, cap * sizeof(*grown));
    if (!grown) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: relocation allocation failed");
      return false;
    }
    c->relocs = grown;
    c->reloc_cap = cap;
  }
  snprintf(c->relocs[c->reloc_count].symbol,
           sizeof(c->relocs[0].symbol), "%s", symbol ? symbol : "");
  c->relocs[c->reloc_count].disp_off = disp_off;
  c->relocs[c->reloc_count].type = type;
  c->reloc_count++;
  return true;
}

static bool x64_obj_mov_rax_to_arg(x64_obj_ctx_t *c, const char *reg) {
  if (!reg)
    return false;
  if (strcmp(reg, "%rdi") == 0)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc7}, 3);
  if (strcmp(reg, "%rsi") == 0)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc6}, 3);
  if (strcmp(reg, "%rdx") == 0)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc2}, 3);
  if (strcmp(reg, "%rcx") == 0)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc1}, 3);
  if (strcmp(reg, "%r8") == 0)
    return x64_obj_bytes(c, (const unsigned char[]){0x49, 0x89, 0xc0}, 3);
  if (strcmp(reg, "%r9") == 0)
    return x64_obj_bytes(c, (const unsigned char[]){0x49, 0x89, 0xc1}, 3);
  native_set_err(c->err, c->err_len,
                    "x86-64 object writer: unsupported arg register %s", reg);
  return false;
}

static int x64_obj_arg_reg_code(const char *reg) {
  if (!reg) return -1;
  if (strcmp(reg, "%rdi") == 0) return 7;
  if (strcmp(reg, "%rsi") == 0) return 6;
  if (strcmp(reg, "%rdx") == 0) return 2;
  if (strcmp(reg, "%rcx") == 0) return 1;
  if (strcmp(reg, "%r8") == 0) return 8;
  if (strcmp(reg, "%r9") == 0) return 9;
  return -1;
}

static bool x64_obj_load_aggregate_gp(x64_obj_ctx_t *c, int offset,
                                         const char *reg) {
  int code = x64_obj_arg_reg_code(reg);
  if (code < 0 || offset < 0 || offset > 127)
    return false;
  unsigned char bytes[] = {
      (unsigned char)(0x48 | ((code & 8) ? 0x04 : 0)), 0x8b,
      (unsigned char)(0x40 | ((code & 7) << 3)), (unsigned char)offset};
  return x64_obj_bytes(c, bytes, sizeof(bytes));
}

static bool x64_obj_load_aggregate_sse(x64_obj_ctx_t *c, int offset,
                                          int xmm) {
  if (xmm < 0 || xmm > 7 || offset < 0 || offset > 127)
    return false;
  unsigned char bytes[] = {0xf3, 0x0f, 0x7e,
                           (unsigned char)(0x40 | (xmm << 3)),
                           (unsigned char)offset};
  return x64_obj_bytes(c, bytes, sizeof(bytes));
}

static bool x64_obj_sub_rsp(x64_obj_ctx_t *c, size_t bytes) {
  if (bytes == 0)
    return true;
  if (bytes <= 127)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x83, 0xec}, 3) &&
           x64_obj_u8(c, (unsigned)bytes);
  if (bytes <= INT32_MAX)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x81, 0xec}, 3) &&
           x64_obj_i32(c, (int32_t)bytes);
  native_set_err(c->err, c->err_len,
                    "x86-64 object writer: stack adjustment too large");
  return false;
}

static bool x64_obj_add_rsp(x64_obj_ctx_t *c, size_t bytes) {
  if (bytes == 0)
    return true;
  if (bytes <= 127)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x83, 0xc4}, 3) &&
           x64_obj_u8(c, (unsigned)bytes);
  if (bytes <= INT32_MAX)
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x81, 0xc4}, 3) &&
           x64_obj_i32(c, (int32_t)bytes);
  native_set_err(c->err, c->err_len,
                    "x86-64 object writer: stack adjustment too large");
  return false;
}

bool x64_obj_emit_code(x64_obj_ctx_t *c, const ir_func_t *ir,
                          bool tag_return);
static bool x64_obj_emit_epilogue(x64_obj_ctx_t *c);

bool x64_obj_append_function_debug(obj_buf_t *code,
                                       x64_obj_symbol_def_t *defs,
                                       size_t *def_count,
                                       x64_obj_reloc_t *relocs,
                                       size_t *reloc_count,
                                       const ir_func_t *ir,
                                       const native_target_info_t *target,
                                       const char *symbol_name,
                                       bool tag_return,
                                       const ir_func_t *source,
                                       native_debug_line_t **debug_lines,
                                       size_t *debug_line_count,
                                       size_t *debug_line_cap,
                                       char *err, size_t err_len) {
  if (!code || !defs || !def_count || !relocs || !reloc_count || !ir ||
      !target || !symbol_name || !symbol_name[0]) {
    native_set_err(err, err_len, "x86-64 object writer: missing function input");
    return false;
  }
  if (*def_count >= NATIVE_MAX_DEFS) {
    native_set_err(err, err_len, "x86-64 object writer: too many functions");
    return false;
  }
  if (x64_obj_def_index(defs, *def_count, symbol_name) >= 0) {
    native_set_err(err, err_len,
                      "x86-64 object writer: duplicate symbol %s", symbol_name);
    return false;
  }
  if (!obj_pad_to(code, 16)) {
    native_set_err(err, err_len, "x86-64 object writer: out of memory");
    return false;
  }
  size_t base = code->len;
  x64_obj_ctx_t ctx = {.target = target, .err = err, .err_len = err_len};
  if (!x64_obj_emit_code(&ctx, ir, tag_return)) {
    x64_obj_ctx_free(&ctx);
    return false;
  }
  if (*reloc_count + ctx.reloc_count > X64_OBJ_MAX_RELOCS) {
    native_set_err(err, err_len,
                      "x86-64 object writer: too many relocations");
    x64_obj_ctx_free(&ctx);
    return false;
  }
  if (!obj_emit(code, ctx.code.data, ctx.code.len)) {
    native_set_err(err, err_len, "x86-64 object writer: out of memory");
    x64_obj_ctx_free(&ctx);
    return false;
  }
  x64_obj_symbol_def_t *def = &defs[(*def_count)++];
  snprintf(def->name, sizeof(def->name), "%s", symbol_name);
  def->off = base;
  def->size = ctx.code.len;
  for (size_t i = 0; i < ctx.reloc_count; ++i) {
    relocs[*reloc_count] = ctx.relocs[i];
    relocs[*reloc_count].disp_off += base;
    (*reloc_count)++;
  }
  if (source && debug_lines && debug_line_count && debug_line_cap) {
    size_t map_len = ctx.inst_offsets ? source->len : 0;
    if (map_len > ir->len)
      map_len = ir->len;
    for (size_t i = 0; i < map_len; ++i) {
      const ir_debug_loc_t *loc = &source->data[i].debug;
      if (!loc->line || ctx.inst_offsets[i] == SIZE_MAX)
        continue;
      if (!native_debug_line_append(
              debug_lines, debug_line_count, debug_line_cap,
              (native_debug_line_t){*def_count - 1,
                                       base + ctx.inst_offsets[i], loc->file,
                                       loc->line, loc->column})) {
        native_set_err(err, err_len,
                          "x86-64 source map allocation failed");
        x64_obj_ctx_free(&ctx);
        return false;
      }
    }
  }
  x64_obj_ctx_free(&ctx);
  return true;
}

bool x64_obj_append_function(obj_buf_t *code,
                                x64_obj_symbol_def_t *defs,
                                size_t *def_count,
                                x64_obj_reloc_t *relocs,
                                size_t *reloc_count,
                                const ir_func_t *ir,
                                const native_target_info_t *target,
                                const char *symbol_name,
                                bool tag_return,
                                char *err, size_t err_len) {
  return x64_obj_append_function_debug(
      code, defs, def_count, relocs, reloc_count, ir, target, symbol_name,
      tag_return, NULL, NULL, NULL, NULL, err, err_len);
}

static bool x64_obj_patch_branches(x64_obj_ctx_t *c) {
  for (size_t i = 0; i < c->patch_count; ++i) {
    x64_obj_patch_t *p = &c->patches[i];
    bool found = false;
    size_t target = 0;
    for (size_t j = 0; j < c->label_count; ++j) {
      if (c->labels[j].label == p->label) {
        found = true;
        target = c->labels[j].off;
        break;
      }
    }
    if (!found) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: unresolved label L%lld",
                        (long long)p->label);
      return false;
    }
    int64_t rel = (int64_t)target - (int64_t)(p->disp_off + 4);
    if (rel < INT32_MIN || rel > INT32_MAX) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: branch out of range");
      return false;
    }
    obj_patch_u32(&c->code, p->disp_off, (uint32_t)(int32_t)rel);
  }
  return true;
}

static unsigned x64_obj_setcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ:
    return 0x94;
  case IR_CMP_NE:
    return 0x95;
  case IR_CMP_LT:
    return 0x9c;
  case IR_CMP_LE:
    return 0x9e;
  case IR_CMP_GT:
    return 0x9f;
  case IR_CMP_GE:
    return 0x9d;
  }
  return 0x94;
}

static unsigned x64_obj_f64_setcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ:
    return 0x94; /* sete */
  case IR_CMP_NE:
    return 0x95; /* setne */
  case IR_CMP_LT:
    return 0x92; /* setb */
  case IR_CMP_LE:
    return 0x96; /* setbe */
  case IR_CMP_GT:
    return 0x97; /* seta */
  case IR_CMP_GE:
    return 0x93; /* setae */
  }
  return 0x94;
}

/*
 * Signed division by a positive power of two truncates toward zero only after
 * a sign correction. Restrict the mask to imm32 so the encoder never relies
 * on a sign-extended immediate for a wider mask.
 */
static bool x64_obj_try_pow2_divisor(x64_obj_ctx_t *c, int value,
                                        unsigned *shift_out) {
  int64_t divisor = 0;
  if (!shift_out || !x64_obj_try_const_i64(c, value, &divisor) ||
      divisor <= 1 || divisor > INT32_MAX ||
      ((uint64_t)divisor & ((uint64_t)divisor - 1)) != 0)
    return false;
  unsigned shift = 0;
  while (divisor > 1) {
    divisor >>= 1;
    shift++;
  }
  if (shift >= 31)
    return false;
  *shift_out = shift;
  return true;
}

static bool x64_obj_emit_pow2_divmod(x64_obj_ctx_t *c,
                                        const ir_inst_t *in,
                                        unsigned shift) {
  uint32_t mask = ((uint32_t)1 << shift) - 1;
  if (!x64_obj_load_value_rax(c, in->a) ||
      !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc1}, 3))
    return false; /* mov %rax, %rcx */
  if (in->op == IR_DIV_I64) {
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, 0xf8, 0x3f}, 4) &&
           x64_obj_bytes(c, (const unsigned char[]){0x48, 0x81, 0xe0}, 3) &&
           x64_obj_i32(c, (int32_t)mask) &&
           x64_obj_bytes(c, (const unsigned char[]){0x48, 0x01, 0xc8}, 3) &&
           x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, 0xf8}, 3) &&
           x64_obj_u8(c, shift) && x64_obj_store_value_rax(c, in->dst);
  }
  return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc2}, 3) &&
         x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, 0xfa, 0x3f}, 4) &&
         x64_obj_bytes(c, (const unsigned char[]){0x48, 0x81, 0xe2}, 3) &&
         x64_obj_i32(c, (int32_t)mask) &&
         x64_obj_bytes(c, (const unsigned char[]){0x48, 0x01, 0xd0}, 3) &&
         x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, 0xf8}, 3) &&
         x64_obj_u8(c, shift) &&
         x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, 0xe0}, 3) &&
         x64_obj_u8(c, shift) &&
         x64_obj_bytes(c, (const unsigned char[]){0x48, 0x29, 0xc1, 0x48, 0x89, 0xc8}, 6) &&
         x64_obj_store_value_rax(c, in->dst);
}

static void x64_obj_sdiv_magic(uint64_t ad, int64_t *magic_out,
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
    if (r1 >= anc) { q1++; r1 -= anc; }
    q2 <<= 1;
    r2 <<= 1;
    if (r2 >= ad)  { q2++; r2 -= ad; }
    delta = ad - r2;
  } while (q1 < delta || (q1 == delta && r1 == 0));
  *magic_out = (int64_t)(q2 + 1);
  *shift_out = p - 64;
}

static bool x64_obj_emit_sdiv_magic(x64_obj_ctx_t *c,
                                       const ir_inst_t *in,
                                       int64_t divisor, bool want_rem) {
  uint64_t ad = divisor >= 0 ? (uint64_t)divisor
                             : (uint64_t)(-(divisor + 1)) + 1;
  int64_t magic = 0;
  unsigned s = 0;
  x64_obj_sdiv_magic(ad, &magic, &s);
  bool negate = divisor < 0;

  if (!x64_obj_load_value_rax(c, in->a))
    return false;
  if (!x64_obj_bytes(c, (const unsigned char[]){0x49, 0x89, 0xc1}, 3))
    return false;
  if (!x64_obj_bytes(c, (const unsigned char[]){0x49, 0xba}, 2) ||
      !x64_obj_i64(c, magic))
    return false;
  if (!x64_obj_bytes(c, (const unsigned char[]){0x49, 0xf7, 0xea, 0x48, 0x89, 0xd0}, 6))
    return false;
  if (magic < 0) {
    if (!x64_obj_bytes(c, (const unsigned char[]){0x4c, 0x01, 0xc8}, 3))
      return false;
  }
  if (s > 0) {
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, 0xf8}, 3) ||
        !x64_obj_u8(c, (unsigned char)s))
      return false;
  }
  if (!x64_obj_bytes(c, (const unsigned char[]){
        0x4c, 0x89, 0xc9,
        0x48, 0xc1, 0xf9, 0x3f,
        0x48, 0x29, 0xc8
      }, 10))
    return false;
  if (negate) {
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xf7, 0xd8}, 3))
      return false;
  }
  if (want_rem) {
    if (!x64_obj_bytes(c, (const unsigned char[]){0x49, 0x89, 0xc2, 0x4c, 0x89, 0xc8}, 6))
      return false;
    if ((int64_t)(int32_t)ad == (int64_t)ad) {
      if (!x64_obj_bytes(c, (const unsigned char[]){0x4d, 0x69, 0xd2}, 3) ||
          !x64_obj_i32(c, (int32_t)ad))
        return false;
    } else {
      if (!x64_obj_bytes(c, (const unsigned char[]){0x49, 0xbb}, 2) ||
          !x64_obj_i64(c, (int64_t)ad) ||
          !x64_obj_bytes(c, (const unsigned char[]){0x4d, 0x0f, 0xaf, 0xd3}, 4))
        return false;
    }
    if (!x64_obj_bytes(c, (const unsigned char[]){0x4c, 0x29, 0xd0}, 3))
      return false;
  }
  return x64_obj_store_value_rax(c, in->dst);
}

static bool x64_obj_emit_inst(x64_obj_ctx_t *c,
                                 const ir_inst_t *in) {
  static const unsigned char add[] = {0x4c, 0x01, 0xd0};
  static const unsigned char sub[] = {0x4c, 0x29, 0xd0};
  static const unsigned char imul[] = {0x49, 0x0f, 0xaf, 0xc2};
  static const unsigned char andq[] = {0x4c, 0x21, 0xd0};
  static const unsigned char orq[] = {0x4c, 0x09, 0xd0};
  static const unsigned char xorq[] = {0x4c, 0x31, 0xd0};
  switch (in->op) {
  case IR_NOP:
    return true;
  case IR_CONST_I64:
    if (c->value_immediate && in->dst >= 0 &&
        in->dst < c->value_slots && c->value_immediate[in->dst])
      return true;
    return x64_obj_mov_rax_imm(c, in->imm) &&
           x64_obj_store_value_rax(c, in->dst);
  case IR_CONST_F64:
    return x64_obj_mov_rax_imm(c, in->imm) &&
           x64_obj_store_float_bits(c, in->dst, false);
  case IR_CONST_F32:
    return x64_obj_mov_rax_imm(c, in->imm) &&
           x64_obj_store_float_bits(c, in->dst, true);
  case IR_COPY:
    return x64_obj_load_value_rax(c, in->a) &&
           x64_obj_store_value_rax(c, in->dst);
  case IR_ADD_I64:
    return x64_obj_binop(c, in, add, sizeof(add));
  case IR_SUB_I64:
    return x64_obj_binop(c, in, sub, sizeof(sub));
  case IR_MUL_I64: {
    int64_t imm = 0;
    /*
     * imul $imm, %rax, %rax (0x69 c0 imm32) for small constants
     */
    if (x64_obj_try_const_i64(c, in->b, &imm) &&
        imm >= INT32_MIN && imm <= INT32_MAX &&
        x64_obj_load_value_rax(c, in->a) &&
        x64_obj_bytes(c, (const unsigned char[]){0x48, 0x69, 0xc0}, 3) &&
        x64_obj_i32(c, (int32_t)imm))
      return x64_obj_store_value_rax(c, in->dst);
    /*
     * Commutative: try A as immediate
     */
    if (x64_obj_try_const_i64(c, in->a, &imm) &&
        imm >= INT32_MIN && imm <= INT32_MAX &&
        x64_obj_load_value_rax(c, in->b) &&
        x64_obj_bytes(c, (const unsigned char[]){0x48, 0x69, 0xc0}, 3) &&
        x64_obj_i32(c, (int32_t)imm))
      return x64_obj_store_value_rax(c, in->dst);
    return x64_obj_binop(c, in, imul, sizeof(imul));
  }
  case IR_AND_I64:
    return x64_obj_binop(c, in, andq, sizeof(andq));
  case IR_OR_I64:
    return x64_obj_binop(c, in, orq, sizeof(orq));
  case IR_XOR_I64:
    return x64_obj_binop(c, in, xorq, sizeof(xorq));
  case IR_DIV_I64:
  case IR_MOD_I64:
  {
    unsigned shift = 0;
    if (x64_obj_try_pow2_divisor(c, in->b, &shift))
      return x64_obj_emit_pow2_divmod(c, in, shift);
    int64_t d = 0;
    if (x64_obj_try_const_i64(c, in->b, &d) && d != 0 && d != 1 && d != -1) {
      uint64_t ad = d >= 0 ? (uint64_t)d : (uint64_t)(-(d + 1)) + 1;
      if ((ad & (ad - 1)) != 0)
        return x64_obj_emit_sdiv_magic(c, in, d, in->op == IR_MOD_I64);
    }
    if (!x64_obj_load_value_rax(c, in->a) ||
        !x64_obj_load_value_r10(c, in->b))
      return false;
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x99}, 2) ||
        !x64_obj_bytes(c, (const unsigned char[]){0x49, 0xf7, 0xfa}, 3))
      return false;
    if (in->op == IR_MOD_I64 &&
        !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xd0}, 3))
      return false;
    return x64_obj_store_value_rax(c, in->dst);
  }
  case IR_SHL_I64:
  case IR_SAR_I64: {
    int64_t shift_imm = 0;
    bool is_shl = (in->op == IR_SHL_I64);
    /*
     * Try immediate shift count: shl $imm, %rax (0xc1 e0/ f8)
     */
    if (x64_obj_try_const_i64(c, in->b, &shift_imm) &&
        shift_imm >= 1 && shift_imm <= 63 &&
        x64_obj_load_value_rax(c, in->a)) {
      unsigned char base = is_shl ? 0xe0 : 0xf8;
      if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc1, base}, 3) ||
          !x64_obj_u8(c, (unsigned char)shift_imm))
        return false;
      return x64_obj_store_value_rax(c, in->dst);
    }
    /*
     * Fallback: shift by %rcx
     */
    if (!x64_obj_load_value_rax(c, in->a) ||
        !x64_obj_load_value_rcx(c, in->b))
      return false;
    if (is_shl) {
      if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xd3, 0xe0}, 3))
        return false;
    } else if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xd3, 0xf8},
                                   3))
      return false;
    return x64_obj_store_value_rax(c, in->dst);
  }
  case IR_CMP_I64: {
    int64_t imm = 0;
    /*
     * cmp $imm, value_a if B is constant
     */
    if (x64_obj_try_const_i64(c, in->b, &imm) &&
        imm >= INT32_MIN && imm <= INT32_MAX &&
        x64_obj_load_value_rax(c, in->a) &&
        x64_obj_cmp_imm_rax(c, imm)) {
      if (!x64_obj_u8(c, 0x0f) ||
          !x64_obj_u8(c, x64_obj_setcc(in->cmp)) ||
          !x64_obj_u8(c, 0xc0) ||
          !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x0f, 0xb6, 0xc0},
                            4))
        return false;
      return x64_obj_store_value_rax(c, in->dst);
    }
    /*
     * For EQ/NE, swap and try A as immediate (commutative)
     */
    if ((in->cmp == IR_CMP_EQ || in->cmp == IR_CMP_NE) &&
        x64_obj_try_const_i64(c, in->a, &imm) &&
        imm >= INT32_MIN && imm <= INT32_MAX &&
        x64_obj_load_value_rax(c, in->b) &&
        x64_obj_cmp_imm_rax(c, imm)) {
      if (!x64_obj_u8(c, 0x0f) ||
          !x64_obj_u8(c, x64_obj_setcc(in->cmp)) ||
          !x64_obj_u8(c, 0xc0) ||
          !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x0f, 0xb6, 0xc0},
                            4))
        return false;
      return x64_obj_store_value_rax(c, in->dst);
    }
    /*
     * Fallback: both operands from memory
     */
    if (!x64_obj_load_value_rax(c, in->a) ||
        !x64_obj_load_value_r10(c, in->b) ||
        !x64_obj_bytes(c, (const unsigned char[]){0x4c, 0x39, 0xd0}, 3) ||
        !x64_obj_u8(c, 0x0f) ||
        !x64_obj_u8(c, x64_obj_setcc(in->cmp)) ||
        !x64_obj_u8(c, 0xc0) ||
        !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x0f, 0xb6, 0xc0},
                          4))
      return false;
    return x64_obj_store_value_rax(c, in->dst);
  }
  case IR_ADD_F64:
  case IR_SUB_F64:
  case IR_MUL_F64:
  case IR_DIV_F64: {
    unsigned char op = in->op == IR_ADD_F64 ? 0x58 :
                       in->op == IR_SUB_F64 ? 0x5c :
                       in->op == IR_MUL_F64 ? 0x59 : 0x5e;
    return x64_obj_load_value_xmm(c, in->a, 0) &&
           x64_obj_load_value_xmm(c, in->b, 1) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf2, 0x0f, op, 0xc1},
                            4) &&
           x64_obj_store_value_xmm(c, in->dst, 0);
  }
  case IR_I64_TO_F64:
    return x64_obj_load_value_rax(c, in->a) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf2, 0x48, 0x0f, 0x2a,
                                                       0xc0},
                            5) &&
           x64_obj_store_value_xmm(c, in->dst, 0);
  case IR_SQRT_F64:
    return x64_obj_load_value_xmm(c, in->a, 1) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf2, 0x0f, 0x51, 0xc1},
                            4) &&
           x64_obj_store_value_xmm(c, in->dst, 0);
  case IR_SIN_F64:
  case IR_COS_F64:
    return x64_obj_load_value_xmm(c, in->a, 0) &&
           x64_obj_sub_rsp(c, c->target->shadow_space_bytes) &&
           x64_obj_u8(c, 0xe8) &&
           x64_obj_i32(c, 0) &&
           x64_obj_add_reloc(c,
                              in->op == IR_SIN_F64 ? "sin" : "cos",
                              c->code.len - 4, OBJ_RELOC_PLT32) &&
           x64_obj_add_rsp(c, c->target->shadow_space_bytes) &&
           x64_obj_store_value_xmm(c, in->dst, 0);
  case IR_BOUNDS_CHECK: {
    if (!x64_obj_load_value_rax(c, in->b))
      return false;
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc7}, 3))
      return false;
    if (in->c >= 0) {
      if (!x64_obj_load_value_r10(c, in->c))
        return false;
      if (!x64_obj_bytes(c, (const unsigned char[]){0x4c, 0x89, 0xd6}, 3))
        return false;
    } else {
      if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xbe}, 2) ||
          !x64_obj_i64(c, in->imm))
        return false;
    }
    /*
     * Inline unsigned trap: cmp rdi(value), rsi(limit); jae ok; ud2.
     * A call would clobber caller-saved registers holding live values.
     */
    return x64_obj_bytes(c, (const unsigned char[]){0x48, 0x39, 0xf7,
                                                       0x72, 0x02, 0x0f,
                                                       0x0b},
                            7);
  }
  case IR_ADD_F32:
  case IR_SUB_F32:
  case IR_MUL_F32:
  case IR_DIV_F32: {
    unsigned char op = in->op == IR_ADD_F32 ? 0x58 :
                       in->op == IR_SUB_F32 ? 0x5c :
                       in->op == IR_MUL_F32 ? 0x59 : 0x5e;
    return x64_obj_load_value_xmm_f32(c, in->a, 0) &&
           x64_obj_load_value_xmm_f32(c, in->b, 1) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf3, 0x0f, op, 0xc1},
                            4) &&
           x64_obj_store_value_xmm_f32(c, in->dst, 0);
  }
  case IR_I64_TO_F32:
    return x64_obj_load_value_rax(c, in->a) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf3, 0x48, 0x0f, 0x2a,
                                                       0xc0},
                            5) &&
           x64_obj_store_value_xmm_f32(c, in->dst, 0);
  case IR_F32_TO_F64:
    return x64_obj_load_value_xmm_f32(c, in->a, 0) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf3, 0x0f, 0x5a, 0xc0},
                            4) &&
           x64_obj_store_value_xmm(c, in->dst, 0);
  case IR_F64_TO_F32:
    return x64_obj_load_value_xmm(c, in->a, 0) &&
           x64_obj_bytes(c, (const unsigned char[]){0xf2, 0x0f, 0x5a, 0xc0},
                            4) &&
           x64_obj_store_value_xmm_f32(c, in->dst, 0);
  case IR_CMP_F64: {
    unsigned unordered = in->cmp == IR_CMP_NE ? 1u : 0u;
    return x64_obj_load_value_xmm(c, in->a, 0) &&
           x64_obj_load_value_xmm(c, in->b, 1) &&
           x64_obj_bytes(c, (const unsigned char[]){0x31, 0xc0, 0x66, 0x0f,
                                                       0x2e, 0xc1, 0x7a, 0x05,
                                                       0x0f},
                            9) &&
           x64_obj_u8(c, x64_obj_f64_setcc(in->cmp)) &&
           x64_obj_bytes(c, (const unsigned char[]){0xc0, 0xeb, 0x02, 0xb0},
                            4) &&
           x64_obj_u8(c, unordered) &&
           x64_obj_store_value_rax(c, in->dst);
  }
  case IR_CMP_F32: {
    unsigned unordered = in->cmp == IR_CMP_NE ? 1u : 0u;
    return x64_obj_load_value_xmm_f32(c, in->a, 0) &&
           x64_obj_load_value_xmm_f32(c, in->b, 1) &&
           x64_obj_bytes(c, (const unsigned char[]){0x31, 0xc0, 0x0f, 0x2e,
                                                       0xc1, 0x7a, 0x05, 0x0f},
                            8) &&
           x64_obj_u8(c, x64_obj_f64_setcc(in->cmp)) &&
           x64_obj_bytes(c, (const unsigned char[]){0xc0, 0xeb, 0x02, 0xb0},
                            4) &&
           x64_obj_u8(c, unordered) &&
           x64_obj_store_value_rax(c, in->dst);
  }
  case IR_LABEL:
    return x64_obj_add_label(c, in->imm);
  case IR_LOAD_LOCAL:
    if (in->imm < 0 || in->imm >= c->local_slots) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: invalid local slot %lld",
                        (long long)in->imm);
      return false;
    }
    if (c->local_f64 && c->local_f64[in->imm])
      return x64_obj_load_xmm(c,
                                  x64_obj_local_off(c, (int)in->imm), 0) &&
             x64_obj_store_value_xmm(c, in->dst, 0);
    if (c->local_f32 && c->local_f32[in->imm])
      return x64_obj_load_xmm_f32(
                 c, x64_obj_local_off(c, (int)in->imm), 0) &&
             x64_obj_store_value_xmm_f32(c, in->dst, 0);
    if (c->value_reg && c->value_reg[in->dst] >= 0)
      return x64_obj_load_reg(c, c->value_reg[in->dst],
                                 x64_obj_local_off(c, (int)in->imm));
    return x64_obj_load_rax(c, x64_obj_local_off(c, (int)in->imm)) &&
           x64_obj_store_value_rax(c, in->dst);
  case IR_ADDR_LOCAL:
    if (in->imm < 0 || in->imm >= c->local_slots) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: invalid local slot %lld",
                        (long long)in->imm);
      return false;
    }
    if (c->value_reg && c->value_reg[in->dst] >= 0)
      return x64_obj_lea_reg(c, c->value_reg[in->dst],
                                x64_obj_local_off(c, (int)in->imm));
    return x64_obj_lea_rax(c, x64_obj_local_off(c, (int)in->imm)) &&
           x64_obj_store_value_rax(c, in->dst);
  case IR_ADDR_SYMBOL:
    if (!in->symbol || !in->symbol[0]) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: addr.symbol missing symbol name");
      return false;
    }
    if (c->value_reg && c->value_reg[in->dst] >= 0) {
      int reg = c->value_reg[in->dst];
      unsigned char op[] = {(unsigned char)(0x48 | (reg >= 8 ? 0x04 : 0)), 0x8d,
                            (unsigned char)(0x05 | ((reg & 7) << 3))};
      if (!x64_obj_bytes(c, op, sizeof(op)))
        return false;
    } else {
      if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x8d, 0x05}, 3))
        return false;
    }
    {
      char sym[256];
      if (!x64_obj_reloc_symbol(sym, sizeof(sym), c, in->symbol)) {
        native_set_err(c->err, c->err_len,
                          "x86-64 ELF object writer: invalid addr symbol");
        return false;
      }
      size_t disp = c->code.len;
      if (!x64_obj_i32(c, -4) || !x64_obj_add_reloc(c, sym, disp, OBJ_RELOC_PC32))
        return false;
      if (!c->value_reg || c->value_reg[in->dst] < 0) {
        if (!x64_obj_store_value_rax(c, in->dst))
          return false;
      }
    }
    return true;
  case IR_STORE_LOCAL:
    if (in->imm < 0 || in->imm >= c->local_slots) {
      native_set_err(c->err, c->err_len,
                        "x86-64 ELF object writer: invalid local slot %lld",
                        (long long)in->imm);
      return false;
    }
    if (c->local_f64 && c->local_f64[in->imm])
      return x64_obj_load_value_xmm(c, in->a, 0) &&
             x64_obj_store_xmm(c,
                                  x64_obj_local_off(c, (int)in->imm), 0);
    if (c->local_f32 && c->local_f32[in->imm])
      return x64_obj_load_value_xmm_f32(c, in->a, 0) &&
             x64_obj_store_xmm_f32(
                 c, x64_obj_local_off(c, (int)in->imm), 0);
    if (c->value_reg && c->value_reg[in->a] >= 0)
      return x64_obj_store_reg(c, c->value_reg[in->a],
                                  x64_obj_local_off(c, (int)in->imm));
    return x64_obj_load_value_rax(c, in->a) &&
           x64_obj_store_rax(c, x64_obj_local_off(c, (int)in->imm));
  case IR_BR: {
    if (!x64_obj_u8(c, 0xe9))
      return false;
    size_t disp = c->code.len;
    return x64_obj_i32(c, 0) && x64_obj_add_patch(c, in->imm, disp);
  }
  case IR_BR_IF: {
    if (!x64_obj_load_value_rax(c, in->a) ||
        !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x85, 0xc0, 0x0f,
                                                     0x85},
                          5))
      return false;
    size_t disp = c->code.len;
    return x64_obj_i32(c, 0) && x64_obj_add_patch(c, in->imm, disp);
  }
  case IR_RET:
    if (in->a >= 0) {
      if (c->value_f64 && in->a < c->value_slots && c->value_f64[in->a]) {
        if (!x64_obj_load_value_xmm(c, in->a, 0))
          return false;
      } else if (c->value_f32 && in->a < c->value_slots && c->value_f32[in->a]) {
        if (!x64_obj_load_value_xmm_f32(c, in->a, 0))
          return false;
      } else if (!x64_obj_load_value_rax(c, in->a)) {
        return false;
      }
    }
    return x64_obj_emit_epilogue(c);
  case IR_CALL: {
    int argc = (int)in->imm;
    if (argc < 0 || argc > IR_CALL_MAX_ARGS) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: call exceeds maximum supported arg count");
      return false;
    }
    if (!c->target) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: call ABI metadata unavailable");
      return false;
    }
    int args[IR_CALL_MAX_ARGS];
    if (argc > 0) args[0] = in->a;
    if (argc > 1) args[1] = in->b;
    if (argc > 2) args[2] = in->c;
    if (argc > 3) args[3] = in->d;
    if (argc > 4) args[4] = in->e;
    if (argc > 5) args[5] = in->f;
    for (int i = 6; i < argc; ++i)
      args[i] = (in->extra_args && (size_t)(i - 6) < in->extra_args_len)
                    ? in->extra_args[i - 6]
                    : -1;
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
      if (args[i] < 0) {
        native_set_err(c->err, c->err_len,
                          "x86-64 object writer: invalid call arg");
        return false;
      }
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
          if (cls != IR_ARG_CLASS_NONE &&
              cls != IR_ARG_CLASS_INTEGER &&
              cls != IR_ARG_CLASS_SSE)
            register_eligible = false;
        }
        if (register_eligible && size <= 16 &&
            gp + (int)gp_need <= (int)c->target->gp_arg_reg_count &&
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
      arg_f64[i] = c->value_f64 && args[i] < c->value_slots &&
                   c->value_f64[args[i]];
      arg_f32[i] = c->value_f32 && args[i] < c->value_slots &&
                   c->value_f32[args[i]];
      if (arg_f64[i] || arg_f32[i]) {
        if (sse < 8)
          sse_index[i] = sse++;
        else
          stack_argc++;
      } else {
        if ((size_t)gp < c->target->gp_arg_reg_count)
          gp_index[i] = gp++;
        else
          stack_argc++;
      }
    }
    int pad = stack_argc % 2;
    if (pad && !x64_obj_sub_rsp(c, 8))
      return false;
    for (int i = argc - 1; i >= 0; --i) {
      if (gp_index[i] >= 0 || sse_index[i] >= 0 || agg_in_regs[i])
        continue;
      if (in->arg_sizes && in->arg_sizes[i] > 0) {
        /*
         * byval: allocate stack space and copy aggregate
         */
        uint32_t size = IR_ARG_AGG_SIZE(in->arg_sizes[i]);
        int slots = (int)((size + 7) / 8);
        if (!x64_obj_sub_rsp(c, (size_t)slots * 8))
          return false;
        /*
         * load src ptr -> rsi, rsp -> rdi, movsb
         */
        if (!x64_obj_load_value_rax(c, args[i]))
          return false;
        /*
         * mov %rax, %rsi
         */
        if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc6}, 3))
          return false;
        /*
         * mov %rsp, %rdi
         */
        if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xe7}, 3))
          return false;
        /*
         * mov $size, %rcx
         */
        if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc7, 0xc1}, 3) ||
            !x64_obj_i32(c, (int32_t)size))
          return false;
        /*
         * rep movsb
         */
        if (!x64_obj_bytes(c, (const unsigned char[]){0xf3, 0xa4}, 2))
          return false;
        continue;
      }
      if (arg_f64[i]) {
        if (!x64_obj_sub_rsp(c, 8) ||
            !x64_obj_load_value_xmm(c, args[i], 0) ||
            !x64_obj_bytes(c, (const unsigned char[]){0xf2, 0x0f, 0x11,
                                                         0x04, 0x24},
                              5))
          return false;
      } else if (arg_f32[i]) {
        if (!x64_obj_sub_rsp(c, 8) ||
            !x64_obj_load_value_xmm_f32(c, args[i], 0) ||
            !x64_obj_bytes(c, (const unsigned char[]){0xf3, 0x0f, 0x11,
                                                         0x04, 0x24},
                              5))
          return false;
      } else if (!x64_obj_load_value_rax(c, args[i]) ||
                 !x64_obj_bytes(c, (const unsigned char[]){0x50}, 1)) {
        return false;
      }
    }
    for (int i = 0; i < argc; ++i) {
      if (agg_in_regs[i]) {
        if (!x64_obj_load_value_rax(c, args[i]))
          return false;
        for (int chunk = 0; chunk < 2; ++chunk) {
          if (agg_gp[i][chunk] >= 0) {
            if (!x64_obj_load_aggregate_gp(
                    c, chunk * 8,
                    c->target->gp_arg_regs[agg_gp[i][chunk]]))
              return false;
          } else if (agg_sse[i][chunk] >= 0 &&
                     !x64_obj_load_aggregate_sse(
                         c, chunk * 8, agg_sse[i][chunk])) {
            return false;
          }
        }
      } else if (sse_index[i] >= 0) {
        if (arg_f32[i]) {
          if (!x64_obj_load_value_xmm_f32(c, args[i], sse_index[i]))
            return false;
        } else if (!x64_obj_load_value_xmm(c, args[i], sse_index[i])) {
          return false;
        }
      } else if (gp_index[i] >= 0) {
        if (!x64_obj_load_value_rax(c, args[i]) ||
            !x64_obj_mov_rax_to_arg(c, c->target->gp_arg_regs[gp_index[i]]))
          return false;
      }
    }
    if (!x64_obj_sub_rsp(c, c->target->shadow_space_bytes))
      return false;
    if (!x64_obj_u8(c, 0xe8))
      return false;
    size_t disp = c->code.len;
    char symbol[256];
    if (in->flags & IR_INST_F_EXTERN) {
      const char *prefix = c->target->symbol_prefix ? c->target->symbol_prefix : "";
      int n = snprintf(symbol, sizeof(symbol), "%s%s", prefix,
                       in->symbol ? in->symbol : "<null>");
      if (n < 0 || (size_t)n >= sizeof(symbol)) {
        native_set_err(c->err, c->err_len,
                          "x86-64 object writer: extern symbol too long");
        return false;
      }
    } else if (!x64_obj_reloc_symbol(symbol, sizeof(symbol), c, in->symbol)) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: invalid call symbol");
      return false;
    }
    if (!x64_obj_i32(c, 0) || !x64_obj_add_reloc(c, symbol, disp, OBJ_RELOC_PLT32))
      return false;
    if (!x64_obj_add_rsp(c, c->target->shadow_space_bytes))
      return false;
    if (stack_argc + pad > 0 &&
        !x64_obj_add_rsp(c, (size_t)(stack_argc + pad) * 8))
      return false;
    if (in->dst < 0)
      return true;
    if (c->value_f64 && in->dst < c->value_slots && c->value_f64[in->dst])
      return x64_obj_store_value_xmm(c, in->dst, 0);
    if (c->value_f32 && in->dst < c->value_slots && c->value_f32[in->dst])
      return x64_obj_store_value_xmm_f32(c, in->dst, 0);
    return x64_obj_store_value_rax(c, in->dst);
  }
  case IR_LOAD_I64:
    if (in->flags & IR_INST_F_MEM_F64) {
      /*
       * Float load: read the double straight into an XMM register instead of
       * routing it through rax (which would force an integer->xmm move at the
       * consumer).  dst is a float value (see the register scan).
       */
      if (!x64_obj_load_value_rax(c, in->a))
        return false;
      if (c->value_xmm && c->value_xmm[in->dst] >= 0)
        return x64_obj_load_xmm_reg(c, c->value_xmm[in->dst], 0);
      if (!x64_obj_load_xmm_reg(c, 0, 0))
        return false;
      return x64_obj_store_value_xmm(c, in->dst, 0);
    }
    return x64_obj_load_value_rax(c, in->a) &&
           x64_obj_bytes(c, (const unsigned char[]){0x48, 0x8b, 0x00}, 3) &&
           x64_obj_store_value_rax(c, in->dst);
  case IR_STORE_I64:
    if (in->flags & IR_INST_F_MEM_F64) {
      if (!x64_obj_load_value_rax(c, in->a))
        return false;
      if (!x64_obj_load_value_xmm(c, in->c, 0))
        return false;
      return x64_obj_store_xmm_reg(c, 0, 0);
    }
    return x64_obj_load_value_rax(c, in->a) &&
           x64_obj_load_value_r10(c, in->c) &&
           x64_obj_bytes(c, (const unsigned char[]){0x4c, 0x89, 0x10}, 3);
  case IR_ALLOCA:
    if (in->dst < 0)
      return true;
    /*
     * subq $size, %rsp; andq $-16, %rsp; movq %rsp, %rax; store
     */
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x81, 0xec}, 3) ||
        !x64_obj_i32(c, (int32_t)in->imm))
      return false;
    /*
     * andq $-16, %rsp: 0x48 0x83 0xe4 0xf0
     */
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x83, 0xe4, 0xf0}, 4))
      return false;
    /*
     * mov %rsp, %rax
     */
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xe0}, 3))
      return false;
    return x64_obj_store_value_rax(c, in->dst);
  case IR_COPY_STRUCT:
    if (in->imm <= 0)
      return true;
    /*
     * load src (b) -> rsi, load dst (a) -> rdi, mov size -> rcx, rep movsb
     */
    if (!x64_obj_load_value_rax(c, in->b))
      return false;
    /*
     * mov %rax, %rsi
     */
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc6}, 3))
      return false;
    if (!x64_obj_load_value_rax(c, in->a))
      return false;
    /*
     * mov %rax, %rdi
     */
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x89, 0xc7}, 3))
      return false;
    /*
     * mov $size, %rcx
     */
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0xc7, 0xc1}, 3) ||
        !x64_obj_i32(c, (int32_t)in->imm))
      return false;
    /*
     * rep movsb
     */
    return x64_obj_bytes(c, (const unsigned char[]){0xf3, 0xa4}, 2);
  case IR_CAPTURE_RET:
    if (in->dst < 0)
      return true;
    switch (in->imm) {
    case 0: /* rdx -> rax */
      if (!x64_obj_bytes(c,
                            (const unsigned char[]){0x48, 0x89, 0xd0}, 3))
        return false;
      break;
    case 1: /* rax */
      break;
    case 2: /* xmm0 -> rax */
      if (!x64_obj_bytes(
              c, (const unsigned char[]){0x66, 0x48, 0x0f, 0x7e, 0xc0}, 5))
        return false;
      break;
    case 3: /* xmm1 -> rax */
      if (!x64_obj_bytes(
              c, (const unsigned char[]){0x66, 0x48, 0x0f, 0x7e, 0xc8}, 5))
        return false;
      break;
    default:
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: invalid capture.ret selector");
      return false;
    }
    return x64_obj_store_value_rax(c, in->dst);
  case IR_OP_COUNT:
    break;
  default:
    break;
  }
  native_set_err(c->err, c->err_len,
                    "x86-64 ELF object writer: unsupported op %s",
                    ir_op_name(in->op));
  return false;
}

static void x64_obj_scan_frame(x64_obj_ctx_t *c, const ir_func_t *ir) {
  c->value_slots = ir && ir->next_value > 0 ? ir->next_value : 0;
  c->local_slots = 0;
  for (size_t i = 0; ir && i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL) &&
        in->imm >= c->local_slots)
      c->local_slots = (int)in->imm + 1;
  }
  c->frame_bytes = x64_obj_align((c->value_slots + c->local_slots) * 8, 16);
}

static bool x64_obj_op_is_f64(ir_op_t op) {
  return ir_op_is_f64(op);
}

static bool x64_obj_op_is_f32(ir_op_t op) {
  return ir_op_is_f32(op);
}

static bool x64_obj_classify_values(x64_obj_ctx_t *c,
                                       const ir_func_t *ir) {
  if (!c)
    return false;
  if (c->value_slots > 0) {
    c->value_f64 = (bool *)calloc((size_t)c->value_slots, sizeof(bool));
    c->value_f32 = (bool *)calloc((size_t)c->value_slots, sizeof(bool));
    if (!c->value_f64 || !c->value_f32) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: out of memory");
      return false;
    }
  }
  if (c->local_slots > 0) {
    c->local_f64 = (bool *)calloc((size_t)c->local_slots, sizeof(bool));
    c->local_f32 = (bool *)calloc((size_t)c->local_slots, sizeof(bool));
    if (!c->local_f64 || !c->local_f32) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: out of memory");
      return false;
    }
  }
  for (size_t i = 0; ir && i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if (in->dst >= 0 && in->dst < c->value_slots &&
        (x64_obj_op_is_f64(in->op) ||
         (in->op == IR_CALL && (in->flags & IR_INST_F_RET_F64)) ||
         (in->op == IR_LOAD_I64 && (in->flags & IR_INST_F_MEM_F64))))
      c->value_f64[in->dst] = true;
    if (in->dst >= 0 && in->dst < c->value_slots &&
        (x64_obj_op_is_f32(in->op) ||
         ((in->flags & IR_INST_F_RET_F32) &&
          in->op == IR_CALL)))
      c->value_f32[in->dst] = true;
  }
  bool changed = true;
  while (changed) {
    changed = false;
    for (size_t i = 0; ir && i < ir->len; ++i) {
      const ir_inst_t *in = &ir->data[i];
      if (in->op == IR_COPY && in->dst >= 0 && in->a >= 0 &&
          in->dst < c->value_slots && in->a < c->value_slots &&
          c->value_f64[in->a] && !c->value_f64[in->dst]) {
        c->value_f64[in->dst] = true;
        changed = true;
      } else if (in->op == IR_COPY && in->dst >= 0 && in->a >= 0 &&
                 in->dst < c->value_slots && in->a < c->value_slots &&
                 c->value_f32[in->a] && !c->value_f32[in->dst]) {
        c->value_f32[in->dst] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < c->value_slots && in->imm < c->local_slots &&
                 c->local_f64[in->imm] && !c->value_f64[in->dst]) {
        c->value_f64[in->dst] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < c->value_slots && in->imm < c->local_slots &&
                 c->local_f32[in->imm] && !c->value_f32[in->dst]) {
        c->value_f32[in->dst] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < c->value_slots && in->imm < c->local_slots &&
                 c->value_f64[in->dst] && !c->local_f64[in->imm]) {
        c->local_f64[in->imm] = true;
        changed = true;
      } else if (in->op == IR_LOAD_LOCAL && in->dst >= 0 && in->imm >= 0 &&
                 in->dst < c->value_slots && in->imm < c->local_slots &&
                 c->value_f32[in->dst] && !c->local_f32[in->imm]) {
        c->local_f32[in->imm] = true;
        changed = true;
      } else if (in->op == IR_STORE_LOCAL && in->a >= 0 && in->imm >= 0 &&
                 in->a < c->value_slots && in->imm < c->local_slots &&
                 c->value_f64[in->a] && !c->local_f64[in->imm]) {
        c->local_f64[in->imm] = true;
        changed = true;
      } else if (in->op == IR_STORE_LOCAL && in->a >= 0 && in->imm >= 0 &&
                 in->a < c->value_slots && in->imm < c->local_slots &&
                 c->value_f32[in->a] && !c->local_f32[in->imm]) {
        c->local_f32[in->imm] = true;
        changed = true;
      }
      if (in->op == IR_ADD_F64 || in->op == IR_SUB_F64 ||
          in->op == IR_MUL_F64 || in->op == IR_DIV_F64 ||
          in->op == IR_CMP_F64 || in->op == IR_SIN_F64 ||
          in->op == IR_COS_F64) {
        if (in->a >= 0 && in->a < c->value_slots && !c->value_f64[in->a]) {
          c->value_f64[in->a] = true;
          changed = true;
        }
        if (in->b >= 0 && in->b < c->value_slots && !c->value_f64[in->b]) {
          c->value_f64[in->b] = true;
          changed = true;
        }
      }
      if (in->op == IR_ADD_F32 || in->op == IR_SUB_F32 ||
          in->op == IR_MUL_F32 || in->op == IR_DIV_F32 ||
          in->op == IR_CMP_F32) {
        if (in->a >= 0 && in->a < c->value_slots && !c->value_f32[in->a]) {
          c->value_f32[in->a] = true;
          changed = true;
        }
        if (in->b >= 0 && in->b < c->value_slots && !c->value_f32[in->b]) {
          c->value_f32[in->b] = true;
          changed = true;
        }
      }
    }
  }
  return true;
}

/*
 * Keep non-floating SSA intervals in caller-saved r11/r9/r8 when they neither
 * cross nor feed a call. Values with call-sensitive lifetimes remain spilled,
 * so ABI argument setup cannot clobber an allocated value.
 */
static bool x64_obj_allocate_registers(x64_obj_ctx_t *c,
                                          const ir_func_t *ir) {
  const char *disabled = getenv("MONAD_EMIT_NO_REGALLOC");
  if (disabled && disabled[0] && strcmp(disabled, "0") != 0 &&
      strcmp(disabled, "false") != 0 && strcmp(disabled, "off") != 0)
    return true;
  if (!c || !ir || c->value_slots <= 0)
    return true;
  c->value_reg = malloc((size_t)c->value_slots * sizeof(*c->value_reg));
  c->value_xmm = malloc((size_t)c->value_slots * sizeof(*c->value_xmm));
  int *last_use = malloc((size_t)c->value_slots * sizeof(*last_use));
  bool *call_use = calloc((size_t)c->value_slots, sizeof(*call_use));
  int *next_call = malloc((ir->len + 1u) * sizeof(*next_call));
  int *next_struct = malloc((ir->len + 1u) * sizeof(*next_struct));
  if (!c->value_reg || !c->value_xmm || !last_use || !call_use || !next_call ||
      !next_struct) {
    free(last_use);
    free(call_use);
    free(next_call);
    free(next_struct);
    native_set_err(c->err, c->err_len,
                      "x86-64 object writer: out of memory in register allocation");
    return false;
  }
  memset(c->value_reg, -1,
         (size_t)c->value_slots * sizeof(*c->value_reg));
  memset(c->value_xmm, -1,
         (size_t)c->value_slots * sizeof(*c->value_xmm));
  for (int v = 0; v < c->value_slots; ++v)
    last_use[v] = -1;
  for (size_t i = 0; ir && i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    const int operands[] = {in->a, in->b, in->c, in->d, in->e, in->f};
    for (size_t k = 0; k < sizeof(operands) / sizeof(operands[0]); ++k) {
      int v = operands[k];
      if (v >= 0 && v < c->value_slots) {
        last_use[v] = (int)i;
        if (in->op == IR_CALL)
          call_use[v] = true;
      }
    }
    if (in->op == IR_CALL) {
      for (size_t k = 0; k < in->extra_args_len; ++k) {
        int v = in->extra_args[k];
        if (v >= 0 && v < c->value_slots) {
          last_use[v] = (int)i;
          call_use[v] = true;
        }
      }
    }
  }
  next_call[ir->len] = INT_MAX;
  next_struct[ir->len] = INT_MAX;
  for (size_t i = ir->len; i > 0; --i) {
    unsigned op = ir->data[i - 1].op;
    next_call[i - 1] = (op == IR_CALL || op == IR_SIN_F64 ||
                        op == IR_COS_F64 || op == IR_BOUNDS_CHECK)
                           ? (int)(i - 1)
                           : next_call[i];
    /*
     * COPY_STRUCT clobbers rsi/rdi/rcx via rep movsb, so a value kept in a
     * caller register across one would be destroyed.  Treat it like a call
     * for the liveness decision: values live across a struct copy spill to
     * callee-saved registers (r12-r15/rbx), which survive it untouched.
     */
    next_struct[i - 1] = ir->data[i - 1].op == IR_COPY_STRUCT
                             ? (int)(i - 1)
                             : next_struct[i];
  }
  static const int caller_regs[] = {11, 9, 8, 6, 7};
  static const int callee_regs[] = {12, 13, 14, 15, 3};
  int caller_end[sizeof(caller_regs) / sizeof(caller_regs[0])];
  int callee_end[sizeof(callee_regs) / sizeof(callee_regs[0])];
  for (size_t r = 0; r < sizeof(caller_regs) / sizeof(caller_regs[0]); ++r)
    caller_end[r] = -1;
  for (size_t r = 0; r < sizeof(callee_regs) / sizeof(callee_regs[0]); ++r)
    callee_end[r] = -1;
  /*
   * Pass 1: callee-saved registers for values live across a call or struct
   * copy.  Done first so pass 2 can avoid aliasing r12-r15 with a live
   * callee value.
   */
  for (size_t i = 0; ir && i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    int v = in->dst;
    if (v < 0 || v >= c->value_slots || last_use[v] < (int)i ||
        (c->value_f64 && c->value_f64[v]) ||
        (c->value_f32 && c->value_f32[v]))
      continue;
    bool crosses_call = next_call[i + 1] < last_use[v];
    bool crosses_struct = next_struct[i + 1] < last_use[v];
    if (!(crosses_call || crosses_struct))
      continue;
    for (size_t r = 0; r < sizeof(callee_regs) / sizeof(callee_regs[0]); ++r) {
      if ((int)i >= callee_end[r]) {
        c->value_reg[v] = (int8_t)callee_regs[r];
        callee_end[r] = last_use[v];
        break;
      }
    }
  }
  /*
   * Pass 2: caller-saved registers for values with call-free lifetimes.
   * r12-r15 are also callee-saved; skip them here while a callee value is
   * live so the two register pools never alias the same register at once.
   */
  for (size_t i = 0; ir && i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    int v = in->dst;
    if (v < 0 || v >= c->value_slots || last_use[v] < (int)i ||
        (c->value_f64 && c->value_f64[v]) ||
        (c->value_f32 && c->value_f32[v]))
      continue;
    bool crosses_call = next_call[i + 1] < last_use[v];
    bool crosses_struct = next_struct[i + 1] < last_use[v];
    if (in->op == IR_CONST_I64 && !crosses_call && !crosses_struct)
      continue;
    if (crosses_call || crosses_struct || call_use[v])
      continue;
    for (size_t r = 0; r < sizeof(caller_regs) / sizeof(caller_regs[0]); ++r) {
      int reg = caller_regs[r];
      if (reg >= 12 && reg <= 15 && callee_end[reg - 12] >= 0 &&
          i < (size_t)callee_end[reg - 12])
        continue;
      if ((int)i >= caller_end[r]) {
        c->value_reg[v] = (int8_t)reg;
        caller_end[r] = last_use[v];
        break;
      }
    }
  }
  static const int xmm_regs[] = {2, 3, 4, 5, 6, 7, 8,
                                 9, 10, 11, 12, 13, 14, 15};
  int xmm_end[sizeof(xmm_regs) / sizeof(xmm_regs[0])];
  for (size_t r = 0; r < sizeof(xmm_regs) / sizeof(xmm_regs[0]); ++r)
    xmm_end[r] = -1;
  for (size_t i = 0; ir && i < ir->len; ++i) {
    int v = ir->data[i].dst;
    if (v < 0 || v >= c->value_slots || last_use[v] < (int)i || call_use[v] ||
        !((c->value_f64 && c->value_f64[v]) ||
          (c->value_f32 && c->value_f32[v])))
      continue;
    bool crosses_call = next_call[i + 1] < last_use[v];
    if (crosses_call)
      continue;
    for (size_t r = 0; r < sizeof(xmm_regs) / sizeof(xmm_regs[0]); ++r) {
      if ((int)i >= xmm_end[r]) {
        c->value_xmm[v] = (int8_t)xmm_regs[r];
        xmm_end[r] = last_use[v];
        break;
      }
    }
  }
  free(last_use);
  free(call_use);
  free(next_call);
  free(next_struct);
  return true;
}

static bool x64_obj_immediate_use(const ir_inst_t *in, int operand,
                                     int64_t imm) {
  if (imm < INT32_MIN || imm > INT32_MAX)
    return false;
  switch (in->op) {
  case IR_ADD_I64:
  case IR_AND_I64:
  case IR_OR_I64:
  case IR_XOR_I64:
  case IR_MUL_I64:
    return operand == 0 || operand == 1;
  case IR_SUB_I64:
    return operand == 1;
  case IR_SHL_I64:
  case IR_SAR_I64:
    return operand == 1 && imm >= 1 && imm <= 63;
  case IR_CMP_I64:
    return operand == 1 ||
           (operand == 0 &&
            (in->cmp == IR_CMP_EQ || in->cmp == IR_CMP_NE));
  default:
    return false;
  }
}

/*
 * Constants used exclusively by immediate-capable instructions need neither
 * emitted moves nor stack slots. Prove that property once per function so the
 * emitter stays O(1) at each use and an unexpected load fails explicitly.
 */
static bool x64_obj_classify_immediates(x64_obj_ctx_t *c,
                                           const ir_func_t *ir) {
  if (!c || !ir || c->value_slots <= 0)
    return true;
  c->value_immediate = calloc((size_t)c->value_slots,
                              sizeof(*c->value_immediate));
  if (!c->value_immediate) {
    native_set_err(c->err, c->err_len,
                      "x86-64 object writer: out of memory classifying immediates");
    return false;
  }
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if (in->op == IR_CONST_I64 && in->dst >= 0 &&
        in->dst < c->value_slots)
      c->value_immediate[in->dst] = true;
  }
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    /*
     * The scalar encoder can use one immediate operand, never two.  Keep
     * operand A materialized when both operands are otherwise eligible, so
     * the normal A-register/B-immediate encoding remains valid at -O0 too.
     */
    if (in->a >= 0 && in->a < c->value_slots && in->b >= 0 &&
        in->b < c->value_slots && c->value_immediate[in->a] &&
        c->value_immediate[in->b]) {
      const ir_inst_t *a_def = x64_obj_valmap_def(&c->valmap, in->a);
      const ir_inst_t *b_def = x64_obj_valmap_def(&c->valmap, in->b);
      if (a_def && b_def &&
          x64_obj_immediate_use(in, 0, a_def->imm) &&
          x64_obj_immediate_use(in, 1, b_def->imm))
        c->value_immediate[in->a] = false;
    }
    const int operands[] = {in->a, in->b, in->c, in->d, in->e, in->f};
    for (int operand = 0; operand < 6; ++operand) {
      int value = operands[operand];
      if (value < 0 || value >= c->value_slots ||
          !c->value_immediate[value])
        continue;
      const ir_inst_t *def = x64_obj_valmap_def(&c->valmap, value);
      if (!def || !x64_obj_immediate_use(in, operand, def->imm))
        c->value_immediate[value] = false;
    }
    for (size_t arg = 0; arg < in->extra_args_len; ++arg) {
      int value = in->extra_args[arg];
      if (value >= 0 && value < c->value_slots)
        c->value_immediate[value] = false;
    }
  }
  return true;
}

static bool x64_obj_layout_spills(x64_obj_ctx_t *c) {
  if (!c || c->value_slots < 0)
    return false;
  if (c->value_slots > 0) {
    c->value_spill = malloc((size_t)c->value_slots * sizeof(*c->value_spill));
    if (!c->value_spill) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: out of memory laying out spills");
      return false;
    }
  }
  c->spill_slots = 0;
  c->callee_save_slots = 0;
  for (int reg = 0; reg < 16; ++reg)
    c->callee_save_slot[reg] = -1;
  for (int reg = 0; reg < 16; ++reg)
    c->callee_save_xmm[reg] = -1;
  for (int v = 0; v < c->value_slots; ++v) {
    if ((c->value_reg && c->value_reg[v] >= 0) ||
        (c->value_xmm && c->value_xmm[v] >= 0) ||
        (c->value_immediate && c->value_immediate[v])) {
      c->value_spill[v] = -1;
      int reg = c->value_reg ? c->value_reg[v] : -1;
      if ((reg == 3 || (reg >= 12 && reg <= 15)) &&
          c->callee_save_slot[reg] < 0)
        c->callee_save_slot[reg] = c->callee_save_slots++;
      int xmm = c->value_xmm ? c->value_xmm[v] : -1;
      if (xmm >= 6 && xmm <= 15 && c->callee_save_xmm[xmm] < 0)
        c->callee_save_xmm[xmm] = c->callee_save_slots++;
    } else {
      c->value_spill[v] = c->spill_slots++;
    }
  }
  c->frame_bytes =
      x64_obj_align(
          (c->spill_slots + c->callee_save_slots + c->local_slots) * 8, 16);
  return true;
}

static int x64_obj_callee_off(const x64_obj_ctx_t *c, int reg) {
  return -8 * (c->spill_slots + c->callee_save_slot[reg] + 1);
}

static int x64_obj_callee_xmm_off(const x64_obj_ctx_t *c, int xmm) {
  return -8 * (c->spill_slots + c->callee_save_xmm[xmm] + 1);
}

static bool x64_obj_save_callee(x64_obj_ctx_t *c) {
  for (int reg = 0; reg < 16; ++reg) {
    if (c->callee_save_slot[reg] >= 0 &&
        !x64_obj_store_reg(c, reg, x64_obj_callee_off(c, reg)))
      return false;
  }
  for (int xmm = 6; xmm <= 15; ++xmm) {
    if (c->callee_save_xmm[xmm] >= 0 &&
        !x64_obj_store_xmm(c, x64_obj_callee_xmm_off(c, xmm), xmm))
      return false;
  }
  return true;
}

static bool x64_obj_emit_epilogue(x64_obj_ctx_t *c) {
  for (int reg = 15; reg >= 0; --reg) {
    if (c->callee_save_slot[reg] >= 0 &&
        !x64_obj_load_reg(c, reg, x64_obj_callee_off(c, reg)))
      return false;
  }
  for (int xmm = 15; xmm >= 6; --xmm) {
    if (c->callee_save_xmm[xmm] >= 0 &&
        !x64_obj_load_xmm(c, x64_obj_callee_xmm_off(c, xmm), xmm))
      return false;
  }
  return x64_obj_bytes(c, (const unsigned char[]){0xc9, 0xc3}, 2);
}

static bool x64_obj_emit_param_spill(x64_obj_ctx_t *c,
                                        const ir_func_t *ir) {
  if (!c || !ir || c->local_slots <= 0)
    return true;
  int max_local = c->local_slots;
  bool *stored = (bool *)calloc((size_t)max_local, sizeof(bool));
  bool *is_param = (bool *)calloc((size_t)max_local, sizeof(bool));
  if (!stored || !is_param) {
    free(stored);
    free(is_param);
    native_set_err(c->err, c->err_len,
                      "x86-64 object writer: OOM param spill");
    return false;
  }
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if (in->op == IR_STORE_LOCAL && in->imm >= 0 && in->imm < max_local)
      stored[(int)in->imm] = true;
    else if (in->op == IR_LOAD_LOCAL && in->imm >= 0 &&
             in->imm < max_local && !stored[(int)in->imm])
      is_param[(int)in->imm] = true;
  }
  static const unsigned char gp_reg_code[6] = {7, 6, 2, 1, 0, 1};
  static const bool gp_needs_rex_r[6] = {0, 0, 0, 0, 1, 1};
  int gp = 0;
  int sse = 0;
  int stack = 0;
  for (int i = 0; i < max_local; ++i) {
    if (!is_param[i])
      continue;
    int off = x64_obj_local_off(c, i);
    bool is_f64 = c->local_f64 && i < c->local_slots && c->local_f64[i];
    bool is_f32 = c->local_f32 && i < c->local_slots && c->local_f32[i];
    if ((is_f64 || is_f32) && sse < 8) {
      unsigned char modrm = (unsigned char)(0x85 | (sse << 3));
      unsigned char prefix = is_f32 ? 0xF3 : 0xF2;
      if (!x64_obj_bytes(c, (unsigned char[]){prefix, 0x0F, 0x11, modrm}, 4) ||
          !x64_obj_i32(c, off)) {
        free(stored);
        free(is_param);
        return false;
      }
      sse++;
    } else if (!is_f64 && !is_f32 && gp < 6) {
      unsigned char rex = gp_needs_rex_r[gp] ? 0x4C : 0x48;
      unsigned char modrm = (unsigned char)(0x85 | (gp_reg_code[gp] << 3));
      if (!x64_obj_bytes(c, &rex, 1) ||
          !x64_obj_bytes(c, (const unsigned char[]){0x89, modrm}, 2) ||
          !x64_obj_i32(c, off)) {
        free(stored);
        free(is_param);
        return false;
      }
      gp++;
    } else {
      int src_off = 16 + (int)c->target->shadow_space_bytes + stack * 8;
      if (!x64_obj_load_rax(c, src_off) ||
          !x64_obj_store_rax(c, off)) {
        free(stored);
        free(is_param);
        return false;
      }
      stack++;
    }
  }
  free(stored);
  free(is_param);
  return true;
}

bool x64_obj_emit_code(x64_obj_ctx_t *c, const ir_func_t *ir,
                                 bool tag_return) {
  c->ir = ir;
  x64_obj_valmap_init(&c->valmap, ir);
  x64_obj_scan_frame(c, ir);
  if (trace_enabled("TRACE_EMIT"))
    fprintf(stderr, "[obj emit] len=%zu vals=%d\n", ir ? ir->len : 0,
            ir ? ir->next_value : 0);
  if (!x64_obj_classify_values(c, ir))
    return false;
  if (trace_enabled("TRACE_EMIT"))
    fprintf(stderr, "[obj emit] classify_values done\n");
  if (!x64_obj_classify_immediates(c, ir))
    return false;
  if (trace_enabled("TRACE_EMIT"))
    fprintf(stderr, "[obj emit] classify_immediates done\n");
  if (!x64_obj_allocate_registers(c, ir))
    return false;
  if (trace_enabled("TRACE_EMIT"))
    fprintf(stderr, "[obj emit] allocate_registers done\n");
  if (!x64_obj_layout_spills(c))
    return false;
  if (trace_enabled("TRACE_EMIT"))
    fprintf(stderr, "[obj emit] layout_spills done\n");
  if (!x64_obj_bytes(c, (const unsigned char[]){0x55, 0x48, 0x89, 0xe5}, 4))
    return false;
  if (c->frame_bytes > 0) {
    if (!x64_obj_bytes(c, (const unsigned char[]){0x48, 0x81, 0xec}, 3) ||
        !x64_obj_i32(c, c->frame_bytes))
      return false;
  }
  if (!x64_obj_save_callee(c))
    return false;
  if (!x64_obj_emit_param_spill(c, ir))
    return false;
  if (ir && ir->len > 0) {
    if (ir->len > SIZE_MAX / sizeof(*c->inst_offsets)) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: instruction map too large");
      return false;
    }
    c->inst_offsets = malloc(ir->len * sizeof(*c->inst_offsets));
    if (!c->inst_offsets) {
      native_set_err(c->err, c->err_len,
                        "x86-64 object writer: instruction map allocation failed");
      return false;
    }
    for (size_t i = 0; i < ir->len; ++i)
      c->inst_offsets[i] = SIZE_MAX;
  }
  for (size_t i = 0; ir && i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if (c->inst_offsets)
      c->inst_offsets[i] = c->code.len;
    if (tag_return && in->op == IR_RET && in->a >= 0) {
      if (c->value_f64 && in->a < c->value_slots && c->value_f64[in->a]) {
        if (!x64_obj_load_value_xmm(c, in->a, 0) ||
            !x64_obj_emit_epilogue(c))
          return false;
        continue;
      }
      if (!x64_obj_load_value_rax(c, in->a) ||
          !x64_obj_bytes(c, (const unsigned char[]){0x48, 0x8d, 0x04, 0x45,
                                                       0x01, 0x00, 0x00,
                                                       0x00},
                            8) ||
          !x64_obj_emit_epilogue(c))
        return false;
      continue;
    }
    if (!x64_obj_emit_inst(c, in))
      return false;
  }
  if (ir && (ir->len == 0 || ir->data[ir->len - 1].op != IR_RET)) {
    if (!x64_obj_mov_rax_imm(c, 0) ||
        !x64_obj_emit_epilogue(c))
      return false;
  }
  return x64_obj_patch_branches(c);
}
void x64_obj_ctx_free(x64_obj_ctx_t *c) {
  if (!c)
    return;
  obj_free(&c->code);
  x64_obj_valmap_free(&c->valmap);
  free(c->value_f64);
  free(c->value_f32);
  free(c->local_f64);
  free(c->local_f32);
  free(c->value_immediate);
  free(c->value_reg);
  free(c->value_xmm);
  free(c->value_spill);
  free(c->labels);
  free(c->patches);
  free(c->relocs);
  free(c->inst_offsets);
  c->value_f64 = NULL;
  c->value_f32 = NULL;
  c->local_f64 = NULL;
  c->local_f32 = NULL;
  c->value_immediate = NULL;
  c->value_reg = NULL;
  c->value_xmm = NULL;
  c->value_spill = NULL;
  c->labels = NULL;
  c->patches = NULL;
  c->relocs = NULL;
  c->inst_offsets = NULL;
}
