/// i386_object.c — i386 direct IR object encoder
//// Implementation
/* Direct-IR i386 byte encoder using x87 stack-machine emission for the
 * ELF32 object path. */
#include "objbuf.h"
#include "emit_internal.h"
#include "machine.h"
#include "ir.h"

bool obj_reloc_symbol(char *out, size_t out_len, const char *prefix,
                      const char *symbol);

void i386_obj_ctx_free(i386_obj_ctx_t *c) {
  if (c) {
    obj_free(&c->code);
    free(c->value_f64);
    free(c->value_f32);
    free(c->local_f64);
    free(c->local_f32);
    free(c->relocs);
  }
}

static int i386_obj_align(int n, int align) {
  return (n + align - 1) & ~(align - 1);
}

static int i386_obj_value_off(int value) {
  return -4 - 8 * (value + 1);
}

static int i386_obj_local_off(const i386_obj_ctx_t *c, int local) {
  return -4 - c->local_base - 8 * (local + 1);
}

static bool i386_obj_bytes(i386_obj_ctx_t *c, const unsigned char *p,
                              size_t len) {
  if (!obj_emit(&c->code, p, len)) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: out of memory");
    return false;
  }
  return true;
}

static bool i386_obj_u8(i386_obj_ctx_t *c, unsigned v) {
  return i386_obj_bytes(c, (const unsigned char *)&(unsigned char){v}, 1);
}

static bool i386_obj_i32(i386_obj_ctx_t *c, int32_t v) {
  unsigned char b[4] = {(unsigned char)((uint32_t)v & 0xff),
                        (unsigned char)(((uint32_t)v >> 8) & 0xff),
                        (unsigned char)(((uint32_t)v >> 16) & 0xff),
                        (unsigned char)(((uint32_t)v >> 24) & 0xff)};
  return i386_obj_bytes(c, b, sizeof(b));
}

/*
 * disp32(%ebp) memops: opcode bytes then i32 displacement.
 */
#define EMIT_I386_EBP_OP(name, ...)                                              \
  static bool name(i386_obj_ctx_t *c, int off) {                            \
    static const unsigned char op[] = {__VA_ARGS__};                           \
    return i386_obj_bytes(c, op, sizeof(op)) && i386_obj_i32(c, off);    \
  }
EMIT_I386_EBP_OP(i386_obj_load_eax, 0x8b, 0x85)
EMIT_I386_EBP_OP(i386_obj_lea_eax, 0x8d, 0x85)
EMIT_I386_EBP_OP(i386_obj_store_eax, 0x89, 0x85)
EMIT_I386_EBP_OP(i386_obj_load_ebx, 0x8b, 0x9d)
EMIT_I386_EBP_OP(i386_obj_load_ecx, 0x8b, 0x8d)
EMIT_I386_EBP_OP(i386_obj_store_edx, 0x89, 0x95)
EMIT_I386_EBP_OP(i386_obj_fldl, 0xdd, 0x85)
EMIT_I386_EBP_OP(i386_obj_fstpl, 0xdd, 0x9d)
EMIT_I386_EBP_OP(i386_obj_fildl, 0xdb, 0x85)
EMIT_I386_EBP_OP(i386_obj_flds, 0xd9, 0x85)
EMIT_I386_EBP_OP(i386_obj_fstps, 0xd9, 0x9d)
#undef EMIT_I386_EBP_OP

static bool i386_obj_mov_imm32(i386_obj_ctx_t *c, int off, uint32_t imm) {
  static const unsigned char op[] = {0xc7, 0x85};
  return i386_obj_bytes(c, op, sizeof(op)) && i386_obj_i32(c, off) &&
         i386_obj_i32(c, (int32_t)imm);
}

static bool i386_obj_store_f64_bits(i386_obj_ctx_t *c, int off,
                                       uint64_t bits) {
  return i386_obj_mov_imm32(c, off, (uint32_t)bits) &&
         i386_obj_mov_imm32(c, off + 4, (uint32_t)(bits >> 32));
}

static bool i386_obj_store_f32_bits(i386_obj_ctx_t *c, int off,
                                       uint32_t bits) {
  return i386_obj_mov_imm32(c, off, bits);
}

static bool i386_obj_f64_memop(i386_obj_ctx_t *c, unsigned modrm,
                                  int off) {
  return i386_obj_u8(c, 0xdc) && i386_obj_u8(c, modrm) &&
         i386_obj_i32(c, off);
}

static bool i386_obj_f32_memop(i386_obj_ctx_t *c, unsigned modrm,
                                  int off) {
  return i386_obj_u8(c, 0xd8) && i386_obj_u8(c, modrm) &&
         i386_obj_i32(c, off);
}

static bool i386_obj_load_value_f64(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid f64 value v%d", value);
    return false;
  }
  return i386_obj_fldl(c, i386_obj_value_off(value));
}

static bool i386_obj_store_value_f64(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid f64 destination v%d", value);
    return false;
  }
  return i386_obj_fstpl(c, i386_obj_value_off(value));
}

static bool i386_obj_load_value_f32(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid f32 value v%d", value);
    return false;
  }
  return i386_obj_flds(c, i386_obj_value_off(value));
}

static bool i386_obj_store_value_f32(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid f32 destination v%d", value);
    return false;
  }
  return i386_obj_fstps(c, i386_obj_value_off(value));
}

static bool i386_obj_load_value_eax(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid value v%d", value);
    return false;
  }
  return i386_obj_load_eax(c, i386_obj_value_off(value));
}

static bool i386_obj_store_value_eax(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid destination v%d", value);
    return false;
  }
  return i386_obj_store_eax(c, i386_obj_value_off(value));
}

static bool i386_obj_store_value_edx(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid destination v%d", value);
    return false;
  }
  return i386_obj_store_edx(c, i386_obj_value_off(value));
}

static bool i386_obj_load_value_ebx(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid value v%d", value);
    return false;
  }
  return i386_obj_load_ebx(c, i386_obj_value_off(value));
}

static bool i386_obj_load_value_ecx(i386_obj_ctx_t *c, int value) {
  if (value < 0 || value >= c->value_slots) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: invalid value v%d", value);
    return false;
  }
  return i386_obj_load_ecx(c, i386_obj_value_off(value));
}

static unsigned i386_obj_setcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ: return 0x94;
  case IR_CMP_NE: return 0x95;
  case IR_CMP_LT: return 0x9c;
  case IR_CMP_LE: return 0x9e;
  case IR_CMP_GT: return 0x9f;
  case IR_CMP_GE: return 0x9d;
  }
  return 0x94;
}

static unsigned i386_obj_f64_setcc(ir_cmp_t cmp) {
  switch (cmp) {
  case IR_CMP_EQ: return 0x94;
  case IR_CMP_NE: return 0x95;
  case IR_CMP_LT: return 0x92;
  case IR_CMP_LE: return 0x96;
  case IR_CMP_GT: return 0x97;
  case IR_CMP_GE: return 0x93;
  }
  return 0x94;
}

static bool i386_obj_label(i386_obj_ctx_t *c, int64_t label) {
  if (c->label_count >= sizeof(c->labels) / sizeof(c->labels[0])) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: too many labels");
    return false;
  }
  c->labels[c->label_count++] = (i386_obj_label_t){label, c->code.len};
  return true;
}

static bool i386_obj_add_patch(i386_obj_ctx_t *c, int64_t label,
                                  size_t disp_off) {
  if (c->patch_count >= sizeof(c->patches) / sizeof(c->patches[0])) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: too many branches");
    return false;
  }
  c->patches[c->patch_count++] = (i386_obj_patch_t){label, disp_off};
  return true;
}

static bool i386_obj_add_epilogue_patch(i386_obj_ctx_t *c,
                                           size_t disp_off) {
  if (c->epilogue_patch_count >=
      sizeof(c->epilogue_patches) / sizeof(c->epilogue_patches[0])) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: too many returns");
    return false;
  }
  c->epilogue_patches[c->epilogue_patch_count++] = disp_off;
  return true;
}

static bool i386_obj_reloc_symbol(char *out, size_t out_len,
                                     const i386_obj_ctx_t *c,
                                     const char *symbol) {
  const char *prefix = c && c->target && c->target->symbol_prefix
                           ? c->target->symbol_prefix
                           : "";
  return obj_reloc_symbol(out, out_len, prefix, symbol);
}

static bool i386_obj_add_reloc(i386_obj_ctx_t *c, const char *symbol,
                                  size_t disp_off) {
  if (c->reloc_count == c->reloc_cap) {
    size_t cap = c->reloc_cap ? c->reloc_cap * 2u : 64u;
    if (cap < c->reloc_cap || cap > X64_OBJ_MAX_RELOCS) {
      native_set_err(c->err, c->err_len,
                        "i386 ELF object writer: relocation transport too large");
      return false;
    }
    i386_obj_reloc_t *grown =
        realloc(c->relocs, cap * sizeof(*grown));
    if (!grown) {
      native_set_err(c->err, c->err_len,
                        "i386 ELF object writer: relocation allocation failed");
      return false;
    }
    c->relocs = grown;
    c->reloc_cap = cap;
  }
  i386_obj_reloc_t *r = &c->relocs[c->reloc_count++];
  snprintf(r->symbol, sizeof(r->symbol), "%s", symbol ? symbol : "");
  r->disp_off = disp_off;
  return true;
}

static bool i386_obj_rel32(i386_obj_ctx_t *c, size_t disp_off,
                              size_t target_off) {
  int64_t rel = (int64_t)target_off - (int64_t)(disp_off + 4);
  if (rel < INT32_MIN || rel > INT32_MAX) {
    native_set_err(c->err, c->err_len, "i386 ELF object writer: branch out of range");
    return false;
  }
  obj_patch_u32(&c->code, disp_off, (uint32_t)(int32_t)rel);
  return true;
}

int i386_obj_symbol_index(char symbols[][256], size_t count,
                                    const char *name) {
  for (size_t i = 0; i < count; ++i) {
    if (strcmp(symbols[i], name) == 0)
      return (int)i;
  }
  return -1;
}

int i386_obj_def_index(const i386_obj_symbol_def_t *defs,
                                 size_t def_count, const char *name) {
  for (size_t i = 0; defs && i < def_count; ++i) {
    if (strcmp(defs[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

bool i386_obj_collect_external_reloc_symbols(
    const i386_obj_reloc_t *relocs, size_t reloc_count,
    const i386_obj_symbol_def_t *defs, size_t def_count,
    char symbols[][256], size_t *symbol_count,
    char *err, size_t err_len) {
  size_t count = 0;
  for (size_t i = 0; i < reloc_count; ++i) {
    if (!relocs[i].symbol[0]) {
      native_set_err(err, err_len, "i386 ELF object writer: empty relocation symbol");
      return false;
    }
    if (i386_obj_def_index(defs, def_count, relocs[i].symbol) >= 0)
      continue;
    if (i386_obj_symbol_index(symbols, count, relocs[i].symbol) >= 0)
      continue;
    if (count >= X64_OBJ_MAX_RELOCS) {
      native_set_err(err, err_len,
                        "i386 ELF object writer: too many relocation symbols");
      return false;
    }
    snprintf(symbols[count++], 256, "%s", relocs[i].symbol);
  }
  *symbol_count = count;
  return true;
}

static bool i386_obj_patch_branches(i386_obj_ctx_t *c, size_t epilogue_off) {
  for (size_t i = 0; i < c->patch_count; ++i) {
    bool found = false;
    for (size_t j = 0; j < c->label_count; ++j) {
      if (c->labels[j].label == c->patches[i].label) {
        if (!i386_obj_rel32(c, c->patches[i].disp_off, c->labels[j].off))
          return false;
        found = true;
        break;
      }
    }
    if (!found) {
      native_set_err(c->err, c->err_len,
                        "i386 ELF object writer: unresolved label L%lld",
                        (long long)c->patches[i].label);
      return false;
    }
  }
  for (size_t i = 0; i < c->epilogue_patch_count; ++i) {
    if (!i386_obj_rel32(c, c->epilogue_patches[i], epilogue_off))
      return false;
  }
  return true;
}

static void i386_obj_mark_value_f64(i386_obj_ctx_t *c, int v,
                                       bool *changed) {
  if (!c || !c->value_f64 || v < 0 || v >= c->value_slots ||
      c->value_f64[v])
    return;
  c->value_f64[v] = true;
  if (changed)
    *changed = true;
}

static void i386_obj_mark_value_f32(i386_obj_ctx_t *c, int v,
                                       bool *changed) {
  if (!c || !c->value_f32 || v < 0 || v >= c->value_slots ||
      c->value_f32[v])
    return;
  c->value_f32[v] = true;
  if (changed)
    *changed = true;
}

static void i386_obj_mark_local_f64(i386_obj_ctx_t *c, int local,
                                       bool *changed) {
  if (!c || !c->local_f64 || local < 0 || local >= c->local_slots ||
      c->local_f64[local])
    return;
  c->local_f64[local] = true;
  if (changed)
    *changed = true;
}

static void i386_obj_mark_local_f32(i386_obj_ctx_t *c, int local,
                                       bool *changed) {
  if (!c || !c->local_f32 || local < 0 || local >= c->local_slots ||
      c->local_f32[local])
    return;
  c->local_f32[local] = true;
  if (changed)
    *changed = true;
}

static bool i386_obj_compute_frame(i386_obj_ctx_t *c,
                                      const ir_func_t *ir) {
  c->max_local_slot = 0;
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL) &&
        in->imm >= c->max_local_slot)
      c->max_local_slot = (int)in->imm + 1;
  }
  c->value_slots = ir->next_value > 0 ? ir->next_value : 0;
  c->local_slots = c->max_local_slot;
  c->local_base = c->value_slots * 8;
  c->frame_bytes = i386_obj_align((c->value_slots + c->local_slots) * 8, 16);
  c->value_f64 = c->value_slots > 0 ? calloc((size_t)c->value_slots, sizeof(bool)) : NULL;
  c->value_f32 = c->value_slots > 0 ? calloc((size_t)c->value_slots, sizeof(bool)) : NULL;
  c->local_f64 = c->local_slots > 0 ? calloc((size_t)c->local_slots, sizeof(bool)) : NULL;
  c->local_f32 = c->local_slots > 0 ? calloc((size_t)c->local_slots, sizeof(bool)) : NULL;
  if ((c->value_slots > 0 && !c->value_f64) ||
      (c->value_slots > 0 && !c->value_f32) ||
      (c->local_slots > 0 && !c->local_f64) ||
      (c->local_slots > 0 && !c->local_f32)) {
    native_set_err(c->err, c->err_len,
                      "i386 ELF object writer: OOM f64 frame classification");
    return false;
  }
  bool changed = true;
  for (int pass = 0; changed && pass < 8; ++pass) {
    changed = false;
    for (size_t i = 0; i < ir->len; ++i) {
      const ir_inst_t *in = &ir->data[i];
      switch (in->op) {
      case IR_CONST_F64:
      case IR_I64_TO_F64:
      case IR_F32_TO_F64:
        i386_obj_mark_value_f64(c, in->dst, &changed);
        break;
      case IR_CONST_F32:
      case IR_I64_TO_F32:
      case IR_F64_TO_F32:
        i386_obj_mark_value_f32(c, in->dst, &changed);
        break;
      case IR_ADD_F64:
      case IR_SUB_F64:
      case IR_MUL_F64:
      case IR_DIV_F64:
        i386_obj_mark_value_f64(c, in->a, &changed);
        i386_obj_mark_value_f64(c, in->b, &changed);
        i386_obj_mark_value_f64(c, in->dst, &changed);
        break;
      case IR_ADD_F32:
      case IR_SUB_F32:
      case IR_MUL_F32:
      case IR_DIV_F32:
        i386_obj_mark_value_f32(c, in->a, &changed);
        i386_obj_mark_value_f32(c, in->b, &changed);
        i386_obj_mark_value_f32(c, in->dst, &changed);
        break;
      case IR_CMP_F64:
        i386_obj_mark_value_f64(c, in->a, &changed);
        i386_obj_mark_value_f64(c, in->b, &changed);
        break;
      case IR_CMP_F32:
        i386_obj_mark_value_f32(c, in->a, &changed);
        i386_obj_mark_value_f32(c, in->b, &changed);
        break;
      case IR_COPY:
        if (in->a >= 0 && in->a < c->value_slots && c->value_f64 && c->value_f64[in->a])
          i386_obj_mark_value_f64(c, in->dst, &changed);
        if (in->dst >= 0 && in->dst < c->value_slots && c->value_f64 && c->value_f64[in->dst])
          i386_obj_mark_value_f64(c, in->a, &changed);
        if (in->a >= 0 && in->a < c->value_slots && c->value_f32 && c->value_f32[in->a])
          i386_obj_mark_value_f32(c, in->dst, &changed);
        if (in->dst >= 0 && in->dst < c->value_slots && c->value_f32 && c->value_f32[in->dst])
          i386_obj_mark_value_f32(c, in->a, &changed);
        break;
      case IR_LOAD_LOCAL:
        if (in->imm >= 0 && in->imm < c->local_slots && c->local_f64 && c->local_f64[in->imm])
          i386_obj_mark_value_f64(c, in->dst, &changed);
        if (in->dst >= 0 && in->dst < c->value_slots && c->value_f64 && c->value_f64[in->dst])
          i386_obj_mark_local_f64(c, (int)in->imm, &changed);
        if (in->imm >= 0 && in->imm < c->local_slots && c->local_f32 && c->local_f32[in->imm])
          i386_obj_mark_value_f32(c, in->dst, &changed);
        if (in->dst >= 0 && in->dst < c->value_slots && c->value_f32 && c->value_f32[in->dst])
          i386_obj_mark_local_f32(c, (int)in->imm, &changed);
        break;
      case IR_STORE_LOCAL:
        if (in->a >= 0 && in->a < c->value_slots && c->value_f64 && c->value_f64[in->a])
          i386_obj_mark_local_f64(c, (int)in->imm, &changed);
        if (in->imm >= 0 && in->imm < c->local_slots && c->local_f64 && c->local_f64[in->imm])
          i386_obj_mark_value_f64(c, in->a, &changed);
        if (in->a >= 0 && in->a < c->value_slots && c->value_f32 && c->value_f32[in->a])
          i386_obj_mark_local_f32(c, (int)in->imm, &changed);
        if (in->imm >= 0 && in->imm < c->local_slots && c->local_f32 && c->local_f32[in->imm])
          i386_obj_mark_value_f32(c, in->a, &changed);
        break;
      case IR_CALL:
        if ((in->flags & IR_INST_F_RET_F64) != 0)
          i386_obj_mark_value_f64(c, in->dst, &changed);
        if ((in->flags & IR_INST_F_RET_F32) != 0)
          i386_obj_mark_value_f32(c, in->dst, &changed);
        break;
      default:
        break;
      }
    }
  }
  return true;
}

static bool i386_obj_emit_binop(i386_obj_ctx_t *c, const ir_inst_t *in,
                                   const unsigned char *op, size_t op_len) {
  return i386_obj_load_value_eax(c, in->a) &&
         i386_obj_load_value_ebx(c, in->b) &&
         i386_obj_bytes(c, op, op_len) &&
         i386_obj_store_value_eax(c, in->dst);
}

static bool i386_obj_emit_f64_binop(i386_obj_ctx_t *c,
                                       const ir_inst_t *in,
                                       unsigned modrm) {
  return i386_obj_load_value_f64(c, in->a) &&
         i386_obj_f64_memop(c, modrm, i386_obj_value_off(in->b)) &&
         i386_obj_store_value_f64(c, in->dst);
}

static bool i386_obj_emit_f32_binop(i386_obj_ctx_t *c,
                                       const ir_inst_t *in,
                                       unsigned modrm) {
  return i386_obj_load_value_f32(c, in->a) &&
         i386_obj_f32_memop(c, modrm, i386_obj_value_off(in->b)) &&
         i386_obj_store_value_f32(c, in->dst);
}

static bool i386_obj_emit_param_spills(i386_obj_ctx_t *c,
                                          const ir_func_t *ir) {
  if (!c || !ir || c->max_local_slot <= 0)
    return true;
  bool *stored = calloc((size_t)c->max_local_slot, sizeof(bool));
  bool *param = calloc((size_t)c->max_local_slot, sizeof(bool));
  if (!stored || !param) {
    free(stored);
    free(param);
    native_set_err(c->err, c->err_len,
                      "i386 ELF object writer: OOM param spill");
    return false;
  }
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    if (in->op != IR_LOAD_LOCAL && in->op != IR_STORE_LOCAL)
      continue;
    int local = (int)in->imm;
    if (local < 0 || local >= c->max_local_slot)
      continue;
    if (in->op == IR_STORE_LOCAL) {
      stored[local] = true;
    } else if (!stored[local]) {
      param[local] = true;
    }
  }
  bool ok = true;
  int incoming = 8;
  for (int local = 0; local < c->max_local_slot && ok; ++local) {
    if (!param[local])
      continue;
    bool is_f64 = c->local_f64 && local < c->local_slots && c->local_f64[local];
    bool is_f32 = c->local_f32 && local < c->local_slots && c->local_f32[local];
    if (is_f64) {
      ok = i386_obj_fldl(c, incoming) &&
           i386_obj_fstpl(c, i386_obj_local_off(c, local));
      incoming += 8;
    } else if (is_f32) {
      ok = i386_obj_flds(c, incoming) &&
           i386_obj_fstps(c, i386_obj_local_off(c, local));
      incoming += 4;
    } else {
      ok = i386_obj_load_eax(c, incoming) &&
           i386_obj_store_eax(c, i386_obj_local_off(c, local));
      incoming += 4;
    }
  }
  free(stored);
  free(param);
  return ok;
}

static bool i386_obj_collect_call_args(i386_obj_ctx_t *c,
                                          const ir_inst_t *in,
                                          int *args, int *argc_out) {
  int argc = (int)in->imm;
  if (argc < 0 || argc > IR_CALL_MAX_ARGS) {
    native_set_err(c->err, c->err_len,
                      "i386 ELF object writer: call exceeds maximum supported arg count");
    return false;
  }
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
  for (int i = 0; i < argc; ++i) {
    if (args[i] < 0 || args[i] >= c->value_slots) {
      native_set_err(c->err, c->err_len,
                        "i386 ELF object writer: invalid call arg");
      return false;
    }
  }
  *argc_out = argc;
  return true;
}

bool i386_obj_emit_code(i386_obj_ctx_t *c, const ir_func_t *ir,
                                  bool tag_return) {
  if (!ir || !i386_obj_compute_frame(c, ir))
    return false;
  if (!i386_obj_bytes(c, (const unsigned char[]){0x55, 0x89, 0xe5, 0x53}, 4))
    return false;
  if (c->frame_bytes > 0 &&
      (!i386_obj_bytes(c, (const unsigned char[]){0x81, 0xec}, 2) ||
       !i386_obj_i32(c, c->frame_bytes)))
    return false;
  if (!i386_obj_emit_param_spills(c, ir))
    return false;
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    switch (in->op) {
    case IR_NOP:
      break;
    case IR_CONST_I64:
      if (in->imm < INT32_MIN || in->imm > UINT32_MAX) {
        native_set_err(c->err, c->err_len, "i386 ELF object writer: constant out of i32 range");
        return false;
      }
      if (!i386_obj_u8(c, 0xb8) || !i386_obj_i32(c, (int32_t)(uint32_t)in->imm) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_CONST_F64:
      if (!i386_obj_store_f64_bits(c, i386_obj_value_off(in->dst),
                                      (uint64_t)in->imm))
        return false;
      break;
    case IR_CONST_F32:
      if (!i386_obj_store_f32_bits(c, i386_obj_value_off(in->dst),
                                      (uint32_t)in->imm))
        return false;
      break;
    case IR_COPY:
      if ((in->a >= 0 && in->a < c->value_slots && c->value_f64 &&
           c->value_f64[in->a]) ||
          (in->dst >= 0 && in->dst < c->value_slots && c->value_f64 &&
           c->value_f64[in->dst])) {
        if (!i386_obj_load_value_f64(c, in->a) ||
            !i386_obj_store_value_f64(c, in->dst))
          return false;
      } else if ((in->a >= 0 && in->a < c->value_slots && c->value_f32 &&
                  c->value_f32[in->a]) ||
                 (in->dst >= 0 && in->dst < c->value_slots && c->value_f32 &&
                  c->value_f32[in->dst])) {
        if (!i386_obj_load_value_f32(c, in->a) ||
            !i386_obj_store_value_f32(c, in->dst))
          return false;
      } else if (!i386_obj_load_value_eax(c, in->a) ||
                 !i386_obj_store_value_eax(c, in->dst)) {
        return false;
      }
      break;
    case IR_ADD_I64:
      if (!i386_obj_emit_binop(c, in, (const unsigned char[]){0x01, 0xd8}, 2))
        return false;
      break;
    case IR_SUB_I64:
      if (!i386_obj_emit_binop(c, in, (const unsigned char[]){0x29, 0xd8}, 2))
        return false;
      break;
    case IR_MUL_I64:
      if (!i386_obj_emit_binop(c, in, (const unsigned char[]){0x0f, 0xaf, 0xc3}, 3))
        return false;
      break;
    case IR_AND_I64:
      if (!i386_obj_emit_binop(c, in, (const unsigned char[]){0x21, 0xd8}, 2))
        return false;
      break;
    case IR_OR_I64:
      if (!i386_obj_emit_binop(c, in, (const unsigned char[]){0x09, 0xd8}, 2))
        return false;
      break;
    case IR_XOR_I64:
      if (!i386_obj_emit_binop(c, in, (const unsigned char[]){0x31, 0xd8}, 2))
        return false;
      break;
    case IR_DIV_I64:
    case IR_MOD_I64:
      if (!i386_obj_load_value_eax(c, in->a) ||
          !i386_obj_load_value_ebx(c, in->b) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x99, 0xf7, 0xfb}, 3))
        return false;
      if (in->op == IR_DIV_I64) {
        if (!i386_obj_store_value_eax(c, in->dst))
          return false;
      } else if (!i386_obj_store_value_edx(c, in->dst)) {
        return false;
      }
      break;
    case IR_SHL_I64:
    case IR_SAR_I64:
      if (!i386_obj_load_value_eax(c, in->a) ||
          !i386_obj_load_value_ecx(c, in->b) ||
          !i386_obj_bytes(c, in->op == IR_SHL_I64
                                    ? (const unsigned char[]){0xd3, 0xe0}
                                    : (const unsigned char[]){0xd3, 0xf8},
                              2) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_CMP_I64:
      if (!i386_obj_load_value_eax(c, in->a) ||
          !i386_obj_load_value_ebx(c, in->b) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x39, 0xd8, 0x0f}, 3) ||
          !i386_obj_u8(c, i386_obj_setcc(in->cmp)) ||
          !i386_obj_bytes(c, (const unsigned char[]){0xc0, 0x0f, 0xb6, 0xc0}, 4) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_ADD_F64:
      if (!i386_obj_emit_f64_binop(c, in, 0x85))
        return false;
      break;
    case IR_SUB_F64:
      if (!i386_obj_emit_f64_binop(c, in, 0xa5))
        return false;
      break;
    case IR_MUL_F64:
      if (!i386_obj_emit_f64_binop(c, in, 0x8d))
        return false;
      break;
    case IR_DIV_F64:
      if (!i386_obj_emit_f64_binop(c, in, 0xb5))
        return false;
      break;
    case IR_ADD_F32:
      if (!i386_obj_emit_f32_binop(c, in, 0x85))
        return false;
      break;
    case IR_SUB_F32:
      if (!i386_obj_emit_f32_binop(c, in, 0xa5))
        return false;
      break;
    case IR_MUL_F32:
      if (!i386_obj_emit_f32_binop(c, in, 0x8d))
        return false;
      break;
    case IR_DIV_F32:
      if (!i386_obj_emit_f32_binop(c, in, 0xb5))
        return false;
      break;
    case IR_I64_TO_F64:
      if (!i386_obj_fildl(c, i386_obj_value_off(in->a)) ||
          !i386_obj_store_value_f64(c, in->dst))
        return false;
      break;
    case IR_I64_TO_F32:
      if (!i386_obj_fildl(c, i386_obj_value_off(in->a)) ||
          !i386_obj_store_value_f32(c, in->dst))
        return false;
      break;
    case IR_F32_TO_F64:
      if (!i386_obj_load_value_f32(c, in->a) ||
          !i386_obj_store_value_f64(c, in->dst))
        return false;
      break;
    case IR_F64_TO_F32:
      if (!i386_obj_load_value_f64(c, in->a) ||
          !i386_obj_store_value_f32(c, in->dst))
        return false;
      break;
    case IR_CMP_F64:
      /*
       * FCOMIP writes EFLAGS directly.  Keep the x87 stack balanced after
       * its implicit pop so conditional branches do not depend on SAHF.
       */
      if (!i386_obj_load_value_f64(c, in->b) ||
          !i386_obj_load_value_f64(c, in->a) ||
          !i386_obj_bytes(c, (const unsigned char[]){0xdf, 0xf1, 0xdd, 0xd8, 0x0f},
                             5) ||
          !i386_obj_u8(c, i386_obj_f64_setcc(in->cmp)) ||
          !i386_obj_u8(c, 0xc0) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x0f, 0xb6, 0xc0}, 3) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_CMP_F32:
      if (!i386_obj_load_value_f32(c, in->b) ||
          !i386_obj_load_value_f32(c, in->a) ||
          !i386_obj_bytes(c, (const unsigned char[]){0xdf, 0xf1, 0xdd, 0xd8, 0x0f},
                             5) ||
          !i386_obj_u8(c, i386_obj_f64_setcc(in->cmp)) ||
          !i386_obj_u8(c, 0xc0) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x0f, 0xb6, 0xc0}, 3) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_LABEL:
      if (!i386_obj_label(c, in->imm))
        return false;
      break;
    case IR_LOAD_LOCAL:
      if (in->imm >= 0 && in->imm < c->local_slots && c->local_f64 &&
          c->local_f64[in->imm]) {
        if (!i386_obj_fldl(c, i386_obj_local_off(c, (int)in->imm)) ||
            !i386_obj_store_value_f64(c, in->dst))
          return false;
      } else if (in->imm >= 0 && in->imm < c->local_slots && c->local_f32 &&
                 c->local_f32[in->imm]) {
        if (!i386_obj_flds(c, i386_obj_local_off(c, (int)in->imm)) ||
            !i386_obj_store_value_f32(c, in->dst))
          return false;
      } else if (!i386_obj_load_eax(c, i386_obj_local_off(c, (int)in->imm)) ||
                 !i386_obj_store_value_eax(c, in->dst)) {
        return false;
      }
      break;
    case IR_ADDR_LOCAL:
      if (in->imm < 0 || in->imm >= c->local_slots) {
        native_set_err(c->err, c->err_len,
                          "i386 ELF object writer: invalid local slot %lld",
                          (long long)in->imm);
        return false;
      }
      if (!i386_obj_lea_eax(c, i386_obj_local_off(c, (int)in->imm)) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_ADDR_SYMBOL:
      if (!in->symbol || !in->symbol[0]) {
        native_set_err(c->err, c->err_len,
                          "i386 ELF object writer: addr.symbol missing symbol name");
        return false;
      }
      if (!i386_obj_u8(c, 0xb8))
        return false;
      {
        char sym[256];
        if (!i386_obj_reloc_symbol(sym, sizeof(sym), c, in->symbol)) {
          native_set_err(c->err, c->err_len,
                            "i386 ELF object writer: invalid addr symbol");
          return false;
        }
        size_t disp = c->code.len;
        if (!i386_obj_i32(c, 0) || !i386_obj_add_reloc(c, sym, disp) ||
            !i386_obj_store_value_eax(c, in->dst))
          return false;
      }
      break;
    case IR_STORE_LOCAL:
      if (in->imm >= 0 && in->imm < c->local_slots && c->local_f64 &&
          c->local_f64[in->imm]) {
        if (!i386_obj_load_value_f64(c, in->a) ||
            !i386_obj_fstpl(c, i386_obj_local_off(c, (int)in->imm)))
          return false;
      } else if (in->imm >= 0 && in->imm < c->local_slots && c->local_f32 &&
                 c->local_f32[in->imm]) {
        if (!i386_obj_load_value_f32(c, in->a) ||
            !i386_obj_fstps(c, i386_obj_local_off(c, (int)in->imm)))
          return false;
      } else if (!i386_obj_load_value_eax(c, in->a) ||
                 !i386_obj_store_eax(c, i386_obj_local_off(c, (int)in->imm))) {
        return false;
      }
      break;
    case IR_RET:
      if (in->a >= 0) {
        if (in->a < c->value_slots && c->value_f64 && c->value_f64[in->a]) {
          if (!i386_obj_load_value_f64(c, in->a))
            return false;
        } else if (in->a < c->value_slots && c->value_f32 && c->value_f32[in->a]) {
          if (!i386_obj_load_value_f32(c, in->a))
            return false;
        } else if (!i386_obj_load_value_eax(c, in->a) ||
                   !i386_obj_u8(c, 0x99)) {
          return false;
        }
      }
      if (!i386_obj_u8(c, 0xe9))
        return false;
      if (!i386_obj_add_epilogue_patch(c, c->code.len) ||
          !i386_obj_i32(c, 0))
        return false;
      break;
    case IR_BR:
      if (!i386_obj_u8(c, 0xe9))
        return false;
      if (!i386_obj_add_patch(c, in->imm, c->code.len) ||
          !i386_obj_i32(c, 0))
        return false;
      break;
    case IR_BR_IF:
      if (!i386_obj_load_value_eax(c, in->a) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x85, 0xc0, 0x0f, 0x85}, 4))
        return false;
      if (!i386_obj_add_patch(c, in->imm, c->code.len) ||
          !i386_obj_i32(c, 0))
        return false;
      break;
    case IR_CALL: {
      int args[IR_CALL_MAX_ARGS];
      int argc = 0;
      if (!i386_obj_collect_call_args(c, in, args, &argc))
        return false;
      int stack_bytes = 0;
      for (int j = argc - 1; j >= 0; --j) {
        bool is_f64 = args[j] >= 0 && args[j] < c->value_slots &&
                      c->value_f64 && c->value_f64[args[j]];
        bool is_f32 = args[j] >= 0 && args[j] < c->value_slots &&
                      c->value_f32 && c->value_f32[args[j]];
        if (is_f64) {
          int off = i386_obj_value_off(args[j]);
          if (!i386_obj_load_eax(c, off + 4) ||
              !i386_obj_u8(c, 0x50) ||
              !i386_obj_load_eax(c, off) ||
              !i386_obj_u8(c, 0x50))
            return false;
          stack_bytes += 8;
          continue;
        }
        if (is_f32) {
          if (!i386_obj_load_eax(c, i386_obj_value_off(args[j])) ||
              !i386_obj_u8(c, 0x50))
            return false;
          stack_bytes += 4;
          continue;
        }
        if (!i386_obj_load_value_eax(c, args[j]) ||
            !i386_obj_u8(c, 0x50))
          return false;
        stack_bytes += 4;
      }
      if (!i386_obj_u8(c, 0xe8))
        return false;
      size_t disp = c->code.len;
      char symbol[256];
      if (in->flags & IR_INST_F_EXTERN) {
        const char *prefix = c->target && c->target->symbol_prefix
                                 ? c->target->symbol_prefix
                                 : "";
        int n = snprintf(symbol, sizeof(symbol), "%s%s", prefix,
                         in->symbol ? in->symbol : "<null>");
        if (n < 0 || (size_t)n >= sizeof(symbol)) {
          native_set_err(c->err, c->err_len,
                            "i386 ELF object writer: extern symbol too long");
          return false;
        }
      } else if (!i386_obj_reloc_symbol(symbol, sizeof(symbol), c, in->symbol)) {
        native_set_err(c->err, c->err_len,
                          "i386 ELF object writer: invalid call symbol");
        return false;
      }
      if (!i386_obj_i32(c, -4) || !i386_obj_add_reloc(c, symbol, disp))
        return false;
      if (stack_bytes > 0 &&
          (!i386_obj_bytes(c, (const unsigned char[]){0x81, 0xc4}, 2) ||
           !i386_obj_i32(c, stack_bytes)))
        return false;
      if (in->dst >= 0) {
        if (in->dst < c->value_slots && c->value_f64 && c->value_f64[in->dst]) {
          if (!i386_obj_store_value_f64(c, in->dst))
            return false;
        } else if (in->dst < c->value_slots && c->value_f32 && c->value_f32[in->dst]) {
          if (!i386_obj_store_value_f32(c, in->dst))
            return false;
        } else if (!i386_obj_store_value_eax(c, in->dst)) {
          return false;
        }
      }
      break;
    }
    case IR_LOAD_I64:
      if (!i386_obj_load_value_eax(c, in->a) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x8b, 0x00}, 2) ||
          !i386_obj_store_value_eax(c, in->dst))
        return false;
      break;
    case IR_STORE_I64:
      if (!i386_obj_load_value_eax(c, in->a) ||
          !i386_obj_load_value_ebx(c, in->c) ||
          !i386_obj_bytes(c, (const unsigned char[]){0x89, 0x18}, 2))
        return false;
      break;
    default:
      native_set_err(c->err, c->err_len, "i386 ELF object writer: unsupported op %s",
                        ir_op_name(in->op));
      return false;
    }
  }
  size_t epilogue_off = c->code.len;
  if (tag_return &&
      (!i386_obj_bytes(c, (const unsigned char[]){0x8d, 0x04, 0x45}, 3) ||
       !i386_obj_i32(c, 1)))
    return false;
  if (!i386_obj_bytes(c, (const unsigned char[]){0x8b, 0x5d, 0xfc, 0xc9, 0xc3}, 5))
    return false;
  return i386_obj_patch_branches(c, epilogue_off);
}
