/// a64_object.c — direct AArch64 scalar encoder and ELF64 relocatable writer
//// AAPCS64, verified input, and explicit capability boundary
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "a64_object.h"
#include "objbuf.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
  int64_t label;
  size_t off;
} label_t;
typedef struct {
  int64_t label;
  size_t off;
  bool conditional;
} patch_t;
typedef struct {
  char *symbol;
  size_t off;
} call_t;
typedef struct {
  char *symbol;
  size_t off;
  size_t size;
} def_t;
typedef struct {
  obj_buf_t text;
  label_t *labels;
  size_t nl, cl;
  patch_t *patches;
  size_t np, cp;
  call_t *calls;
  size_t nc, cc;
  def_t *defs;
  size_t nd, cd;
  size_t epilogue;
  unsigned slots, locals, frame, phi_scratch;
  const ir_func_t *current_function; /* borrowed only while lowering */
  const ir_cfg_t *current_cfg;       /* built and released by function() */
  size_t current_instruction;
  char *err;
  size_t cap;
} a64_t;
static bool bad(a64_t *c, const char *reason) {
  native_set_err(c->err, c->cap, "HIR AArch64: %s", reason);
  return false;
}
static bool word(a64_t *c, uint32_t w) {
  if (!obj_u32(&c->text, w))
    return bad(c, "out of code memory");
  return true;
}
static bool grow(void **p, size_t *capacity, size_t need, size_t elem) {
  if (need <= *capacity)
    return true;
  size_t next = *capacity ? *capacity : 8;
  while (next < need) {
    if (next > SIZE_MAX / 2)
      return false;
    next *= 2;
  }
  if (next > SIZE_MAX / elem)
    return false;
  void *q = realloc(*p, next * elem);
  if (!q)
    return false;
  *p = q;
  *capacity = next;
  return true;
}
static char *copy_name(const char *p) {
  if (!p || !*p || strlen(p) > 255)
    return NULL;
  size_t n = strlen(p) + 1;
  char *s = malloc(n);
  if (s)
    memcpy(s, p, n);
  return s;
}
static bool record_label(a64_t *c, int64_t name) {
  if (name == INT64_MIN)
    return bad(c, "reserved branch label");
  for (size_t i = 0; i < c->nl; i++)
    if (c->labels[i].label == name)
      return bad(c, "duplicate label");
  if (!grow((void **)&c->labels, &c->cl, c->nl + 1, sizeof(*c->labels)))
    return bad(c, "label allocation failed");
  c->labels[c->nl++] = (label_t){name, c->text.len};
  return true;
}
static bool record_patch(a64_t *c, int64_t name, bool conditional) {
  if (!grow((void **)&c->patches, &c->cp, c->np + 1, sizeof(*c->patches)))
    return bad(c, "patch allocation failed");
  c->patches[c->np++] = (patch_t){name, c->text.len, conditional};
  return true;
}
static bool record_call(a64_t *c, const char *symbol) {
  if (!grow((void **)&c->calls, &c->cc, c->nc + 1, sizeof(*c->calls)))
    return bad(c, "call allocation failed");
  char *name = copy_name(symbol);
  if (!name)
    return bad(c, "invalid or oversized call symbol");
  c->calls[c->nc++] = (call_t){name, c->text.len};
  return true;
}
static bool adjust(a64_t *c, bool sub, unsigned n) {
  while (n) {
    unsigned chunk = n > 4095 ? 4095 : n;
    if (!word(c, (sub ? 0xd10003ffu : 0x910003ffu) | (chunk << 10)))
      return false;
    n -= chunk;
  }
  return true;
}
static bool move_imm(a64_t *c, unsigned dest, uint64_t imm) {
  bool first = true;
  for (unsigned i = 0; i < 4; i++) {
    unsigned part = (unsigned)((imm >> (i * 16)) & 0xffffu);
    if (part || (first && i == 3)) {
      uint32_t opcode = first ? 0xd2800000u : 0xf2800000u;
      if (!word(c, opcode | (i << 21) | (part << 5) | dest))
        return false;
      first = false;
    }
  }
  return true;
}
static bool mem(a64_t *c, bool load, unsigned reg, unsigned index) {
  if (index > 4095)
    return bad(c, "scalar frame exceeds 32 KiB addressing limit");
  return word(c, (load ? 0xf94003e0u : 0xf90003e0u) | (index << 10) | reg);
}
static bool slot(a64_t *c, bool load, unsigned reg, int id) {
  if (id < 0 || (unsigned)id >= c->slots)
    return bad(c, "invalid SSA value ID");
  return mem(c, load, reg, (unsigned)id);
}
static bool local(a64_t *c, bool load, unsigned reg, int64_t id) {
  if (id < 0 || (uint64_t)id >= c->locals)
    return bad(c, "invalid local slot");
  return mem(c, load, reg, c->slots + (unsigned)id);
}
/// SSA edge semantics and parallel PHI resolution
//// All incoming operands are read before any destination is overwritten.
/*
 * A PHI use belongs to its incoming CFG edge, not to the textual position
 * of the PHI.  Instead of mutating the caller's HIR or inserting loads in a
 * predecessor block, split each taken edge in machine code.  Stage sources
 * into private scratch slots and publish destinations together.  This also
 * resolves loop-carried PHIs that exchange each other's previous values.
 */
static bool phi_edge(a64_t *c, size_t source, size_t destination) {
  const ir_cfg_t *cfg = c->current_cfg;
  if (!cfg)
    return true;
  const ir_func_t *f = c->current_function;
  if (source >= cfg->block_count || destination >= cfg->block_count)
    return bad(c, "invalid PHI control-flow edge");
  int64_t predecessor = cfg->block_label[source];
  unsigned pending = 0;
  for (size_t i = cfg->block_start[destination];
       i < cfg->block_end[destination]; i++) {
    const ir_inst_t *phi = &f->data[i];
    if (phi->op == IR_LABEL || phi->op == IR_NOP)
      continue;
    if (phi->op != IR_PHI)
      break;
    int source_value = -1;
    size_t matches = 0;
    for (size_t k = 0; k < phi->phi_incoming_len; k++)
      if (phi->phi_incoming[k].predecessor_label == predecessor) {
        source_value = phi->phi_incoming[k].value;
        matches++;
      }
    if (matches != 1 || pending >= c->phi_scratch)
      return bad(c, "ambiguous or absent PHI incoming predecessor");
    if (!slot(c, true, 9, source_value) ||
        !mem(c, false, 9, c->slots + c->locals + pending))
      return false;
    pending++;
  }
  unsigned ready = 0;
  for (size_t i = cfg->block_start[destination];
       i < cfg->block_end[destination]; i++) {
    const ir_inst_t *phi = &f->data[i];
    if (phi->op == IR_LABEL || phi->op == IR_NOP)
      continue;
    if (phi->op != IR_PHI)
      break;
    if (!mem(c, true, 9, c->slots + c->locals + ready) ||
        !slot(c, false, 9, phi->dst))
      return false;
    ready++;
  }
  return ready == pending;
}
/* CFG successors are identified by blocks, never guessed from linear labels.
 * For conditional branches the fallthrough and target can be identical. */
static bool branch_target(a64_t *c, int64_t name, size_t *out) {
  const ir_cfg_t *cfg = c->current_cfg;
  size_t src = cfg->inst_block[c->current_instruction];
  for (size_t edge = cfg->succ_offsets[src]; edge < cfg->succ_offsets[src + 1];
       edge++) {
    size_t dst = cfg->succ_blocks[edge];
    if (cfg->block_label[dst] == name) {
      *out = dst;
      return true;
    }
  }
  return bad(c, "branch target is not a CFG successor");
}
static bool branch_fallthrough(a64_t *c, size_t *out) {
  const ir_cfg_t *cfg = c->current_cfg;
  size_t src = cfg->inst_block[c->current_instruction];
  if (src + 1 >= cfg->block_count)
    return bad(c, "missing fallthrough block");
  for (size_t edge = cfg->succ_offsets[src]; edge < cfg->succ_offsets[src + 1];
       edge++) {
    if (cfg->succ_blocks[edge] == src + 1) {
      *out = src + 1;
      return true;
    }
  }
  return bad(c, "conditional fallthrough is not a CFG successor");
}
static bool emit_branch(a64_t *c, const ir_inst_t *in) {
  const ir_cfg_t *cfg = c->current_cfg;
  size_t src = cfg->inst_block[c->current_instruction], target = 0;
  if (!branch_target(c, in->imm, &target))
    return false;
  if (in->op == IR_BR) {
    return phi_edge(c, src, target) && record_patch(c, in->imm, false) &&
           word(c, 0);
  }
  size_t fall = 0;
  if (!branch_fallthrough(c, &fall) || !slot(c, true, 9, in->a))
    return false;
  /* cbz x9, after_taken. Taken edge executes its own PHI writes, then
   * branches. False edge executes only the fallthrough PHI writes. */
  size_t skip = c->text.len;
  if (!word(c, 0))
    return false;
  if (!phi_edge(c, src, target) || !record_patch(c, in->imm, false) ||
      !word(c, 0))
    return false;
  size_t after_taken = c->text.len;
  int64_t disp = ((int64_t)after_taken - (int64_t)skip) / 4;
  if (disp < -(1 << 18) || disp >= (1 << 18))
    return bad(c, "split PHI edge exceeds CBZ range");
  obj_patch_u32(&c->text, skip,
                0xb4000009u | (((uint32_t)disp & 0x7ffffu) << 5));
  return phi_edge(c, src, fall);
}
static bool implicit_fallthrough(a64_t *c) {
  const ir_cfg_t *cfg = c->current_cfg;
  size_t src = cfg->inst_block[c->current_instruction];
  if (c->current_instruction + 1 != cfg->block_end[src] ||
      src + 1 >= cfg->block_count)
    return true;
  ir_op_t op = c->current_function->data[c->current_instruction].op;
  if (op == IR_BR || op == IR_BR_IF || op == IR_RET)
    return true;
  for (size_t edge = cfg->succ_offsets[src]; edge < cfg->succ_offsets[src + 1];
       edge++)
    if (cfg->succ_blocks[edge] == src + 1)
      return phi_edge(c, src, src + 1);
  return true;
}
static bool phi_preflight(a64_t *c, const ir_func_t *f, const ir_cfg_t *cfg) {
  unsigned max = 0;
  for (size_t b = 0; b < cfg->block_count; b++) {
    unsigned count = 0;
    size_t first = cfg->block_start[b], end = cfg->block_end[b];
    for (size_t i = first; i < end; i++) {
      const ir_inst_t *in = &f->data[i];
      if (in->op == IR_LABEL || in->op == IR_NOP)
        continue;
      if (in->op != IR_PHI)
        break;
      ++count;
      /* The older verifier checks membership but doesn't prohibit repeated
       * incoming predecessor labels. Reject these rather than guessing. */
      for (size_t k = 0; k < in->phi_incoming_len; k++) {
        size_t occurrences = 0;
        for (size_t j = 0; j < in->phi_incoming_len; j++)
          if (in->phi_incoming[j].predecessor_label ==
              in->phi_incoming[k].predecessor_label)
            occurrences++;
        if (occurrences != 1)
          return bad(c, "duplicate PHI incoming edge");
      }
    }
    if (count > max)
      max = count;
    if (count) {
      for (size_t i = cfg->pred_offsets[b]; i < cfg->pred_offsets[b + 1]; i++) {
        int64_t label = cfg->block_label[cfg->pred_blocks[i]];
        for (size_t j = i + 1; j < cfg->pred_offsets[b + 1]; j++)
          if (label == cfg->block_label[cfg->pred_blocks[j]])
            return bad(c, "ambiguous unlabeled PHI predecessor blocks");
      }
    }
  }
  c->phi_scratch = max;
  return true;
}

/// Arithmetic traps
//// A64 SDIV does not trap: match verified IR's undefined-domain rejection
static bool checked_divmod(a64_t *c, const ir_inst_t *in) {
  if (!slot(c, true, 9, in->a) || !slot(c, true, 10, in->b))
    return false;
  /* Nonzero denominator skips a deliberate architectural BRK trap. */
  if (!word(c, 0xb500004au) || !word(c, 0xd4200000u))
    return false;
  if (!move_imm(c, 12, (uint64_t)INT64_MIN) || !word(c, 0xeb0c013fu))
    return false; /* cmp x9, x12 */
  size_t not_min = c->text.len;
  if (!word(c, 0))
    return false; /* b.ne arithmetic */
  if (!move_imm(c, 12, UINT64_MAX) || !word(c, 0xeb0c015fu))
    return false;
  size_t not_negone = c->text.len;
  if (!word(c, 0) || !word(c, 0xd4200000u))
    return false;
  size_t arithmetic = c->text.len;
  int64_t d0 = ((int64_t)arithmetic - (int64_t)not_min) / 4;
  int64_t d1 = ((int64_t)arithmetic - (int64_t)not_negone) / 4;
  if (d0 >= 1 << 18 || d1 >= 1 << 18)
    return bad(c, "checked division branch out of range");
  obj_patch_u32(&c->text, not_min,
                0x54000001u | (((uint32_t)d0 & 0x7ffffu) << 5));
  obj_patch_u32(&c->text, not_negone,
                0x54000001u | (((uint32_t)d1 & 0x7ffffu) << 5));
  if (!word(c, 0x9aca0d2bu))
    return false; /* sdiv x11, x9, x10 */
  if (in->op == IR_MOD_I64 && !word(c, 0x9b0aa56bu))
    return false;
  return slot(c, false, 11, in->dst);
}

static bool unary(a64_t *c, const ir_inst_t *in) {
  return slot(c, true, 9, in->a) && slot(c, false, 9, in->dst);
}
static bool binary(a64_t *c, const ir_inst_t *in, uint32_t opcode) {
  return slot(c, true, 9, in->a) && slot(c, true, 10, in->b) &&
         word(c, opcode | (10u << 16) | (9u << 5) | 11u) &&
         slot(c, false, 11, in->dst);
}
static bool patch_branches(a64_t *c) {
  for (size_t i = 0; i < c->np; i++) {
    patch_t *p = &c->patches[i];
    size_t target = SIZE_MAX;
    if (p->label == INT64_MIN)
      target = c->epilogue;
    else
      for (size_t j = 0; j < c->nl; j++)
        if (c->labels[j].label == p->label) {
          target = c->labels[j].off;
          break;
        }
    if (target == SIZE_MAX)
      return bad(c, "undefined branch label");
    int64_t disp = ((int64_t)target - (int64_t)p->off) / 4;
    if (p->conditional) {
      if (disp < -(1 << 18) || disp >= (1 << 18))
        return bad(c, "conditional branch out of range");
      obj_patch_u32(&c->text, p->off,
                    0xb5000009u | (((uint32_t)disp & 0x7ffffu) << 5));
    } else {
      if (disp < -(1 << 25) || disp >= (1 << 25))
        return bad(c, "branch out of range");
      obj_patch_u32(&c->text, p->off,
                    0x14000000u | ((uint32_t)disp & 0x03ffffffu));
    }
  }
  return true;
}
static bool checked_inst(a64_t *c, const ir_inst_t *in) {
  switch (in->op) {
  case IR_NOP:
    return true;
  case IR_PHI:
    return true; /* published on its incoming CFG edge */
  case IR_LABEL:
    return record_label(c, in->imm);
  case IR_CONST_I64:
    return move_imm(c, 9, (uint64_t)in->imm) && slot(c, false, 9, in->dst);
  case IR_COPY:
    return unary(c, in);
  case IR_LOAD_LOCAL:
    return local(c, true, 9, in->imm) && slot(c, false, 9, in->dst);
  case IR_STORE_LOCAL:
    return slot(c, true, 9, in->a) && local(c, false, 9, in->imm);
  case IR_ADD_I64:
    return binary(c, in, 0x8b000000u);
  case IR_SUB_I64:
    return binary(c, in, 0xcb000000u);
  case IR_MUL_I64:
    return binary(c, in, 0x9b007c00u);
  case IR_DIV_I64:
  case IR_MOD_I64:
    return checked_divmod(c, in);
  case IR_AND_I64:
    return binary(c, in, 0x8a000000u);
  case IR_OR_I64:
    return binary(c, in, 0xaa000000u);
  case IR_XOR_I64:
    return binary(c, in, 0xca000000u);
  case IR_SHL_I64:
    return binary(c, in, 0x9ac02000u);
  case IR_SAR_I64:
    return binary(c, in, 0x9ac02800u);
  case IR_ROR_I64:
    return binary(c, in, 0x9ac02c00u);
  case IR_ROR32_I64:
    return binary(c, in, 0x1ac02c00u);
  case IR_CMP_I64: {
    unsigned cond;
    switch (in->cmp) {
    case IR_CMP_EQ:
      cond = 0;
      break;
    case IR_CMP_NE:
      cond = 1;
      break;
    case IR_CMP_LT:
      cond = 11;
      break;
    case IR_CMP_LE:
      cond = 13;
      break;
    case IR_CMP_GT:
      cond = 12;
      break;
    case IR_CMP_GE:
      cond = 10;
      break;
    default:
      return bad(c, "unknown integer condition");
    }
    return slot(c, true, 9, in->a) && slot(c, true, 10, in->b) &&
           word(c, 0xeb0a013fu) && word(c, 0x9a9f07e9u | ((cond ^ 1u) << 12)) &&
           slot(c, false, 9, in->dst);
  }
  case IR_SELECT_I64:
    return slot(c, true, 9, in->a) && slot(c, true, 10, in->b) &&
           slot(c, true, 11, in->c) && word(c, 0xf100013fu) &&
           word(c, 0x9a8b1149u) && slot(c, false, 9, in->dst);
  case IR_BR:
  case IR_BR_IF:
    return emit_branch(c, in);
  case IR_CALL: {
    if (in->imm < 0 || in->imm > 8 || in->arg_sizes ||
        (in->flags & (IR_INST_F_RET_F64 | IR_INST_F_RET_F32 | IR_INST_F_SRET)))
      return bad(
          c, "unsupported call signature (scalar i64, up to 8 args required)");
    int args[IR_CALL_MAX_ARGS] = {0}, argc = 0;
    if (!ir_call_args(in, (int)c->slots, args, IR_CALL_MAX_ARGS, &argc, c->err,
                      c->cap))
      return false;
    if (argc != (int)in->imm)
      return bad(c, "call arity mismatch");
    for (int j = 0; j < argc; j++)
      if (!slot(c, true, (unsigned)j, args[j]))
        return false;
    if (!record_call(c, in->symbol) || !word(c, 0x94000000u))
      return false;
    return in->dst < 0 || slot(c, false, 0, in->dst);
  }
  case IR_RET:
    if (in->a >= 0) {
      if (!slot(c, true, 0, in->a))
        return false;
    } else if (!move_imm(c, 0, 0))
      return false;
    return record_patch(c, INT64_MIN, false) && word(c, 0);
  default:
    return bad(
        c, "unsupported instruction: AArch64 scalar slice refuses fallback");
  }
}
/// Verified function compilation
//// CFG-owned temporaries and target-specific frame layout
static bool function(a64_t *c, const ir_func_t *body, const char *name) {
  if (!ir_verify(body, c->err, c->cap))
    return false;
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(body, &cfg))
    return bad(c, "unable to build CFG for PHI lowering");
  c->current_function = body;
  c->current_cfg = &cfg;
  bool ok = false;
  if (!phi_preflight(c, body, &cfg))
    goto done;
  /* All error exits below free the borrowed CFG view. */
  if (body->param_count > 8) {
    bad(c, "at most 8 scalar parameters supported");
    goto done;
  }
  for (size_t i = 0; i < body->param_count; i++)
    if (body->param_types && body->param_types[i] != IR_PARAM_I64) {
      bad(c, "FP/aggregate parameters are not supported");
      goto done;
    }
  size_t local_slots = ir_max_local(body);
  if (body->param_count > local_slots)
    local_slots = body->param_count;
  if (body->next_value < 0 || (unsigned)body->next_value > 4000 ||
      local_slots > 4000) {
    bad(c, "oversized frame or corrupt value count");
    goto done;
  }
  unsigned locals = (unsigned)local_slots;
  c->slots = (unsigned)body->next_value;
  c->locals = locals;
  uint64_t bytes = ((uint64_t)c->slots + locals + c->phi_scratch) * 8;
  if (bytes > 32768) {
    bad(c, "frame exceeds scalar encoder limit");
    goto done;
  }
  c->frame = (unsigned)((bytes + 15) & ~15ull);
  /* Functions are four-byte aligned; x29/x30 are preserved per AAPCS64. */
  if (!grow((void **)&c->defs, &c->cd, c->nd + 1, sizeof(*c->defs))) {
    bad(c, "symbol allocation failed");
    goto done;
  }
  char *owned = copy_name(name);
  if (!owned) {
    bad(c, "invalid definition name");
    goto done;
  }
  size_t offset = c->text.len;
  c->defs[c->nd++] = (def_t){owned, offset, 0};
  c->nl = c->np = 0;
  if (!word(c, 0xa9bf7bfdu) || !word(c, 0x910003fdu) ||
      !adjust(c, true, c->frame))
    goto done;
  /* Uninitialized locals are deterministic zeros, never leaked stack bytes. */
  for (unsigned i = 0; i < locals; i++)
    if (!local(c, false, 31, i))
      goto done;
  for (unsigned i = 0; i < body->param_count; i++)
    if (!local(c, false, i, i))
      goto done;
  for (size_t i = 0; i < body->len; i++) {
    c->current_instruction = i;
    if (!checked_inst(c, &body->data[i]) || !implicit_fallthrough(c))
      goto done;
  }
  c->epilogue = c->text.len;
  if (!adjust(c, false, c->frame) || !word(c, 0xa8c17bfdu) ||
      !word(c, 0xd65f03c0u))
    goto done;
  if (!patch_branches(c))
    goto done;
  c->defs[c->nd - 1].size = c->text.len - offset;
  ok = true;
done:
  c->current_cfg = NULL;
  c->current_function = NULL;
  ir_cfg_free(&cfg);
  return ok;
}
static bool sym(obj_buf_t *b, uint32_t name, unsigned info, uint16_t shndx,
                uint64_t val, uint64_t size) {
  return obj_u32(b, name) && obj_u8(b, info) && obj_u8(b, 0) &&
         obj_u16(b, shndx) && obj_u64(b, val) && obj_u64(b, size);
}
static bool section(obj_buf_t *b, uint32_t name, uint32_t type, uint64_t flags,
                    uint64_t offset, uint64_t size, uint32_t link,
                    uint32_t info, uint64_t align, uint64_t entry_size) {
  return obj_u32(b, name) && obj_u32(b, type) && obj_u64(b, flags) &&
         obj_u64(b, 0) && obj_u64(b, offset) && obj_u64(b, size) &&
         obj_u32(b, link) && obj_u32(b, info) && obj_u64(b, align) &&
         obj_u64(b, entry_size);
}
static int find_def(const a64_t *c, const char *s) {
  for (size_t i = 0; i < c->nd; i++)
    if (strcmp(c->defs[i].symbol, s) == 0)
      return (int)i;
  return -1;
}
static bool write_object(a64_t *c, const char *path) {
  obj_buf_t names = {0}, strs = {0}, symbols = {0}, rels = {0}, file = {0};
  char **externs = NULL;
  size_t ne = 0, ce = 0;
  uint32_t *def_names = NULL, *ext_names = NULL;
  bool ok = false;
  if (!obj_u8(&strs, 0) || !obj_u8(&names, 0))
    goto done;
  /* External symbols are uniqued in first-use order for reproducibility. */
  for (size_t i = 0; i < c->nc; i++) {
    const char *s = c->calls[i].symbol;
    if (find_def(c, s) >= 0)
      continue;
    size_t k = 0;
    while (k < ne && strcmp(externs[k], s))
      k++;
    if (k != ne)
      continue;
    if (!grow((void **)&externs, &ce, ne + 1, sizeof(*externs)))
      goto done;
    externs[ne++] = c->calls[i].symbol;
  }
  def_names = calloc(c->nd ? c->nd : 1, sizeof(*def_names));
  ext_names = calloc(ne ? ne : 1, sizeof(*ext_names));
  if (!def_names || !ext_names)
    goto done;
  for (size_t i = 0; i < c->nd; i++) {
    def_names[i] = (uint32_t)strs.len;
    if (!obj_emit(&strs, c->defs[i].symbol, strlen(c->defs[i].symbol) + 1))
      goto done;
  }
  for (size_t i = 0; i < ne; i++) {
    ext_names[i] = (uint32_t)strs.len;
    if (!obj_emit(&strs, externs[i], strlen(externs[i]) + 1))
      goto done;
  }
  if (!obj_zero(&symbols, 24) || !sym(&symbols, 0, 3, 1, 0, 0))
    goto done;
  for (size_t i = 0; i < c->nd; i++)
    if (!sym(&symbols, def_names[i], 0x12, 1, c->defs[i].off, c->defs[i].size))
      goto done;
  for (size_t i = 0; i < ne; i++)
    if (!sym(&symbols, ext_names[i], 0x12, 0, 0, 0))
      goto done;
  for (size_t i = 0; i < c->nc; i++) {
    int d = find_def(c, c->calls[i].symbol);
    size_t si = 0;
    if (d >= 0)
      si = 2 + (size_t)d;
    else {
      size_t k = 0;
      while (k < ne && strcmp(externs[k], c->calls[i].symbol))
        k++;
      if (k == ne)
        goto done;
      si = 2 + c->nd + k;
    }
    /* R_AARCH64_CALL26 = 283; addend 0, encoded BL immediate 0. */
    if (!obj_u64(&rels, c->calls[i].off) ||
        !obj_u64(&rels, ((uint64_t)si << 32) | 283u) || !obj_u64(&rels, 0))
      goto done;
  }
  const char *section_names[] = {".text", ".rela.text", ".symtab", ".strtab",
                                 ".shstrtab"};
  uint32_t sn[5];
  for (size_t i = 0; i < 5; i++) {
    sn[i] = (uint32_t)names.len;
    if (!obj_emit(&names, section_names[i], strlen(section_names[i]) + 1))
      goto done;
  }
  /* ELF64 header, e_machine=EM_AARCH64(183), ET_REL. */
  const unsigned char magic[16] = {0x7f, 'E', 'L', 'F', 2, 1, 1, 0};
  if (!obj_emit(&file, magic, 16) || !obj_u16(&file, 1) ||
      !obj_u16(&file, 183) || !obj_u32(&file, 1) || !obj_u64(&file, 0) ||
      !obj_u64(&file, 0) || !obj_u64(&file, 0) || !obj_u32(&file, 0) ||
      !obj_u16(&file, 64) || !obj_u16(&file, 0) || !obj_u16(&file, 0) ||
      !obj_u16(&file, 64) || !obj_u16(&file, 6) || !obj_u16(&file, 5))
    goto done;
  if (!obj_pad_to(&file, 16))
    goto done;
  uint64_t text_off = file.len;
  if (!obj_emit(&file, c->text.data, c->text.len) || !obj_pad_to(&file, 8))
    goto done;
  uint64_t rela_off = file.len;
  if (!obj_emit(&file, rels.data, rels.len) || !obj_pad_to(&file, 8))
    goto done;
  uint64_t sym_off = file.len;
  if (!obj_emit(&file, symbols.data, symbols.len))
    goto done;
  uint64_t str_off = file.len;
  if (!obj_emit(&file, strs.data, strs.len))
    goto done;
  uint64_t shstr_off = file.len;
  if (!obj_emit(&file, names.data, names.len) || !obj_pad_to(&file, 8))
    goto done;
  uint64_t shoff = file.len;
  if (!obj_zero(&file, 64) ||
      !section(&file, sn[0], 1, 6, text_off, c->text.len, 0, 0, 4, 0) ||
      !section(&file, sn[1], 4, 0, rela_off, rels.len, 3, 1, 8, 24) ||
      !section(&file, sn[2], 2, 0, sym_off, symbols.len, 4, 2, 8, 24) ||
      !section(&file, sn[3], 3, 0, str_off, strs.len, 0, 0, 1, 0) ||
      !section(&file, sn[4], 3, 0, shstr_off, names.len, 0, 0, 1, 0))
    goto done;
  obj_patch_u64(&file, 40, shoff);
  /* Publish atomically: a failed compilation must leave the old path intact. */
  size_t len = strlen(path);
  if (len > SIZE_MAX - 16)
    goto done;
  char *tmp = malloc(len + 16);
  if (!tmp)
    goto done;
  snprintf(tmp, len + 16, "%s.tmpXXXXXX", path);
  int fd = mkstemp(tmp);
  if (fd < 0) {
    free(tmp);
    goto done;
  }
  FILE *stream = fdopen(fd, "wb");
  if (!stream) {
    close(fd);
    unlink(tmp);
    free(tmp);
    goto done;
  }
  bool saved = fwrite(file.data, 1, file.len, stream) == file.len;
  if (fclose(stream) != 0)
    saved = false;
  if (saved && rename(tmp, path) == 0)
    ok = true;
  else
    unlink(tmp);
  free(tmp);
done:
  if (!ok && c->err && c->cap && !c->err[0])
    native_set_err(c->err, c->cap,
                   "HIR AArch64: ELF output or allocation failed");
  free(def_names);
  free(ext_names);
  free(externs);
  obj_free(&names);
  obj_free(&strs);
  obj_free(&symbols);
  obj_free(&rels);
  obj_free(&file);
  return ok;
}
static void cleanup(a64_t *c) {
  for (size_t i = 0; i < c->nc; i++)
    free(c->calls[i].symbol);
  for (size_t i = 0; i < c->nd; i++)
    free(c->defs[i].symbol);
  free(c->calls);
  free(c->defs);
  free(c->labels);
  free(c->patches);
  obj_free(&c->text);
}
bool hir_a64_emit_elf(const hir_module_t *module, const char *path, char *err,
                      size_t err_len) {
  a64_t ctx = {.err = err, .cap = err_len};
  bool ok = false;
  if (err && err_len)
    err[0] = 0;
  if (!module || !path || !*path || !module->entry_name)
    return bad(&ctx, "missing module, entry, or output path");
  if (!hir_module_verify(module, err, err_len))
    return false;
  /* Entry must be first to preserve the HIR module bundle contract. */
  const hir_func_t *entry = hir_module_find(module, module->entry_name);
  if (!entry)
    return bad(&ctx, "missing entry");
  if (!function(&ctx, entry, module->entry_name))
    goto done;
  for (size_t i = 0; i < module->count; i++) {
    const hir_definition_t *def = &module->definitions[i];
    if (!strcmp(def->name, module->entry_name))
      continue;
    if (strlen(def->name) > 250) {
      bad(&ctx, "oversized function symbol");
      goto done;
    }
    char label[256];
    snprintf(label, sizeof(label), "mdfn_%s", def->name);
    if (find_def(&ctx, label) >= 0) {
      bad(&ctx, "duplicate emitted symbol");
      goto done;
    }
    if (!function(&ctx, &def->body, label))
      goto done;
  }
  ok = write_object(&ctx, path);
done:
  cleanup(&ctx);
  return ok;
}
