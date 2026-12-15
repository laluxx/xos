/// binary.c — versioned IR serialization
//// Implementation
/*
 * IR binary format: reads and writes the versioned, pointer-free
 * IR program bundle for cross-session caching and diagnostics.
 *
 */
#include "ir_internal.h"
#include "emit_internal.h"
#include "native.h"
#include "emit_compat.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Versioned IR binary serialization and loading. Keep byte-order codecs and
 * load-owned strings together so the core IR/optimizer does not own file I/O.
 */

enum {
  IR_BINARY_VERSION = 13,
  IR_BINARY_MIN_VERSION = 1,
  IR_PHI_VERSION = 8,
  IR_PARAM_TYPES_VERSION = 10,
  /*
   * Versions 1--7 predate IR_PHI, which was inserted after COPY. Their
   * wire opcode table therefore has 44 entries and must be normalized before
   * the current verifier or a backend observes it.
   */
  IR_LEGACY_OP_COUNT = 44,
  /*
   * Untrusted/stale cache artifacts are parsed before verification.  Bound the
   * aggregate work done by the decoder so a structurally valid header cannot
   * request unbounded allocations.  These ceilings are deliberately much
   * larger than normal compilation units; they are corruption/DoS guards, not
   * optimizer limits.
   */
  IR_BINARY_MAX_INSTRUCTIONS = 4 * 1024 * 1024,
  IR_BINARY_MAX_VALUES = 16 * 1024 * 1024,
  IR_BINARY_MAX_PARAMS = 64 * 1024,
  IR_BINARY_MAX_AUX_ENTRIES = 16 * 1024 * 1024,
  IR_BINARY_MAX_STRING_BYTES = 64 * 1024 * 1024,
};

static const unsigned char IR_BINARY_MAGIC[4] = {'M', 'D', 'I', 'R'};

/*
 * Binary IR is an untrusted transport format.  Derived range/effect proofs and
 * proof-minting flags belong to the current verified optimization session and
 * must not cross a byte boundary as authority.  Persist only semantic/ABI
 * flags; reconstruct opcode effects and canonical constant/compare ranges after
 * loading.
 */
static uint32_t ir_binary_semantic_flags(const ir_inst_t *in) {
  return in ? in->flags & ~IR_INST_F_EPHEMERAL_PROOF_MASK : 0u;
}

static unsigned ir_binary_semantic_effects(const ir_inst_t *in) {
  return ir_inst_effects(in);
}

static const char *ir_func_own_symbol(ir_func_t *f, char *s) {
  if (!f || !s)
    return NULL;
  if (f->owned_symbols_len >= f->owned_symbols_cap) {
    if (f->owned_symbols_cap > SIZE_MAX / 2 / sizeof(*f->owned_symbols)) {
      free(s);
      return NULL;
    }
    size_t cap = f->owned_symbols_cap ? f->owned_symbols_cap * 2 : 16;
    if (cap > SIZE_MAX / sizeof(*f->owned_symbols)) {
      free(s);
      return NULL;
    }
    char **data = realloc(f->owned_symbols, cap * sizeof(*data));
    if (!data) {
      free(s);
      return NULL;
    }
    f->owned_symbols = data;
    f->owned_symbols_cap = cap;
  }
  f->owned_symbols[f->owned_symbols_len++] = s;
  return s;
}

static bool ir_write_u8(FILE *out, uint8_t v) {
  return out && fwrite(&v, 1, 1, out) == 1;
}

static bool ir_write_u16le(FILE *out, uint16_t v) {
  uint8_t b[2] = {(uint8_t)(v & 0xff), (uint8_t)((v >> 8) & 0xff)};
  return out && fwrite(b, 1, sizeof(b), out) == sizeof(b);
}

static bool ir_write_u32le(FILE *out, uint32_t v) {
  uint8_t b[4] = {
      (uint8_t)(v & 0xff),
      (uint8_t)((v >> 8) & 0xff),
      (uint8_t)((v >> 16) & 0xff),
      (uint8_t)((v >> 24) & 0xff),
  };
  return out && fwrite(b, 1, sizeof(b), out) == sizeof(b);
}

static bool ir_write_i32le(FILE *out, int32_t v) {
  return ir_write_u32le(out, (uint32_t)v);
}

static bool ir_write_i64le(FILE *out, int64_t v) {
  uint64_t u = (uint64_t)v;
  uint8_t b[8] = {
      (uint8_t)(u & 0xff),
      (uint8_t)((u >> 8) & 0xff),
      (uint8_t)((u >> 16) & 0xff),
      (uint8_t)((u >> 24) & 0xff),
      (uint8_t)((u >> 32) & 0xff),
      (uint8_t)((u >> 40) & 0xff),
      (uint8_t)((u >> 48) & 0xff),
      (uint8_t)((u >> 56) & 0xff),
  };
  return out && fwrite(b, 1, sizeof(b), out) == sizeof(b);
}

static bool ir_write_str(FILE *out, const char *s, uint32_t max_len) {
  size_t n = s ? strlen(s) : 0u;
  if (n > max_len || n > UINT32_MAX)
    return false;
  return ir_write_u32le(out, (uint32_t)n) &&
         (n == 0 || fwrite(s, 1, n, out) == n);
}

static bool ir_read_exact(FILE *in, void *p, size_t n) {
  return in && (n == 0 || fread(p, 1, n, in) == n);
}

static bool ir_read_u16le(FILE *in, uint16_t *out) {
  uint8_t b[2];
  if (!out || !ir_read_exact(in, b, sizeof(b)))
    return false;
  *out = (uint16_t)b[0] | ((uint16_t)b[1] << 8);
  return true;
}

static bool ir_read_u32le(FILE *in, uint32_t *out) {
  uint8_t b[4];
  if (!out || !ir_read_exact(in, b, sizeof(b)))
    return false;
  *out = (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
         ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
  return true;
}

static bool ir_read_i32le(FILE *in, int32_t *out) {
  uint32_t u = 0;
  if (!out || !ir_read_u32le(in, &u))
    return false;
  *out = (int32_t)u;
  return true;
}

static bool ir_read_i64le(FILE *in, int64_t *out) {
  uint8_t b[8];
  if (!out || !ir_read_exact(in, b, sizeof(b)))
    return false;
  uint64_t u = (uint64_t)b[0] | ((uint64_t)b[1] << 8) |
               ((uint64_t)b[2] << 16) | ((uint64_t)b[3] << 24) |
               ((uint64_t)b[4] << 32) | ((uint64_t)b[5] << 40) |
               ((uint64_t)b[6] << 48) | ((uint64_t)b[7] << 56);
  *out = (int64_t)u;
  return true;
}

static bool ir_read_str(FILE *in, char **out, uint32_t max_len) {
  uint32_t n = 0;
  if (!out || !ir_read_u32le(in, &n) || n > max_len)
    return false;
  char *s = (char *)malloc((size_t)n + 1);
  if (!s)
    return false;
  if (!ir_read_exact(in, s, n)) {
    free(s);
    return false;
  }
  s[n] = '\0';
  *out = s;
  return true;
}

static bool ir_decode_opcode(uint16_t encoded, uint16_t version,
                                 uint16_t *decoded) {
  if (!decoded)
    return false;
  if (version < IR_PHI_VERSION) {
    if (encoded >= IR_LEGACY_OP_COUNT)
      return false;
    /*
     * PHI occupies current opcode 3; legacy opcode 3 was ADD_I64.
     */
    if (encoded >= 3)
      ++encoded;
  }
  if (encoded >= IR_OP_COUNT)
    return false;
  *decoded = encoded;
  return true;
}

//// Canonical proof-erasing writer
bool ir_dump_binary(FILE *out, const ir_func_t *f, const char *name) {
  if (!out || !f || !ir_verify(f, NULL, 0))
    return false;
  if (f->len > UINT32_MAX || f->len > IR_BINARY_MAX_INSTRUCTIONS ||
      f->next_value < 0 || f->next_value > IR_BINARY_MAX_VALUES ||
      f->param_count > UINT32_MAX || f->param_count > IR_BINARY_MAX_PARAMS ||
      (f->param_count && !f->param_types))
    return false;
  if (fwrite(IR_BINARY_MAGIC, 1, sizeof(IR_BINARY_MAGIC), out) != sizeof(IR_BINARY_MAGIC))
    return false;
  if (!ir_write_u16le(out, IR_BINARY_VERSION) || /* format version */
      !ir_write_u16le(out, 0) ||              /* flags */
      !ir_write_str(out, name && name[0] ? name : "<anon>", 1024) ||
      !ir_write_i32le(out, f->next_value) ||
      !ir_write_u32le(out, (uint32_t)f->len) ||
      !ir_write_u32le(out, (uint32_t)f->param_count))
    return false;
  for (size_t i = 0; i < f->param_count; ++i)
    if (f->param_types[i] > IR_PARAM_F64 ||
        !ir_write_u8(out, (uint8_t)f->param_types[i]))
      return false;
  size_t aux_entries = 0;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op < 0 || in->op >= IR_OP_COUNT || in->cmp < 0 ||
        in->cmp > IR_CMP_GE || in->extra_args_len > IR_CALL_MAX_ARGS ||
        in->phi_incoming_len > f->len ||
        aux_entries > IR_BINARY_MAX_AUX_ENTRIES - in->extra_args_len ||
        aux_entries + in->extra_args_len >
            IR_BINARY_MAX_AUX_ENTRIES - in->phi_incoming_len)
      return false;
    aux_entries += in->extra_args_len + in->phi_incoming_len;
    if (in->arg_sizes &&
        (in->op != IR_CALL || in->imm <= 0 ||
         in->imm > IR_CALL_MAX_ARGS))
      return false;
    if ((in->op != IR_PHI && in->phi_incoming_len != 0) ||
        (in->op == IR_PHI && !in->phi_incoming))
      return false;
    if (!ir_write_u16le(out, (uint16_t)in->op) ||
        !ir_write_u16le(out, (uint16_t)in->cmp) ||
        !ir_write_i32le(out, in->dst) ||
        !ir_write_i32le(out, in->a) ||
        !ir_write_i32le(out, in->b) ||
        !ir_write_i32le(out, in->c) ||
        !ir_write_i32le(out, in->d) ||
        !ir_write_i32le(out, in->e) ||
        !ir_write_i32le(out, in->f) ||
        !ir_write_i64le(out, in->imm) ||
        !ir_write_u32le(out, ir_binary_semantic_flags(in)) ||
        !ir_write_u32le(out, ir_binary_semantic_effects(in)) ||
        !ir_write_u32le(out, in->debug.line) ||
        !ir_write_u32le(out, in->debug.column) ||
        !ir_write_u8(out, 0) || /* derived range facts are not authority */
        !ir_write_u8(out, 0) ||
        !ir_write_i64le(out, 0) ||
        !ir_write_i64le(out, 0) ||
        !ir_write_str(out, in->debug.file, 4096) ||
        !ir_write_str(out, in->symbol, 4096) ||
        !ir_write_u32le(out, (uint32_t)in->extra_args_len))
      return false;
    for (size_t k = 0; k < in->extra_args_len; ++k) {
      if (!ir_write_i32le(out, in->extra_args[k]))
        return false;
    }
    uint32_t arg_sizes_len = in->arg_sizes ? (uint32_t)in->imm : 0;
    if (!ir_write_u32le(out, arg_sizes_len))
      return false;
    for (uint32_t k = 0; k < arg_sizes_len; ++k) {
      if (!ir_write_u32le(out, in->arg_sizes[k]))
        return false;
    }
    if (!ir_write_u32le(out, (uint32_t)in->phi_incoming_len))
      return false;
    for (size_t k = 0; k < in->phi_incoming_len; ++k)
      if (!ir_write_i64le(out, in->phi_incoming[k].predecessor_label) ||
          !ir_write_i32le(out, in->phi_incoming[k].value))
        return false;
  }
  return true;
}

//// Hostile-input decoder and trust-boundary reconstruction
bool ir_load_binary(FILE *in, ir_func_t *out, char *name,
                        size_t name_len, char *err, size_t err_len) {
  if (!in || !out)
    return ir_err(err, err_len, "native IR load: missing input");
  ir_func_t loaded = {0};
  char magic[4];
  uint16_t version = 0;
  uint16_t flags = 0;
  char *loaded_name = NULL;
  int32_t next_value = 0;
  uint32_t inst_count = 0;

  if (!ir_read_exact(in, magic, sizeof(magic)) ||
      memcmp(magic, IR_BINARY_MAGIC, sizeof(IR_BINARY_MAGIC)) != 0)
    goto malformed;
  if (!ir_read_u16le(in, &version) || !ir_read_u16le(in, &flags))
    goto malformed;
  if (version < IR_BINARY_MIN_VERSION || version > IR_BINARY_VERSION)
    return ir_err(err, err_len, "native IR load: unsupported version %u",
                   (unsigned)version);
  if (flags != 0)
    return ir_err(err, err_len, "native IR load: unsupported flags 0x%x",
                   (unsigned)flags);
  if (!ir_read_str(in, &loaded_name, 1024) ||
      !ir_read_i32le(in, &next_value) ||
      !ir_read_u32le(in, &inst_count))
    goto malformed;
  if (next_value < 0 || next_value > IR_BINARY_MAX_VALUES ||
      inst_count > IR_BINARY_MAX_INSTRUCTIONS) {
    free(loaded_name);
    ir_func_free(&loaded);
    return ir_err(err, err_len,
                  "native IR load: artifact exceeds decode budget");
  }
  if (version >= IR_PARAM_TYPES_VERSION) {
    uint32_t param_count = 0;
    if (!ir_read_u32le(in, &param_count) || param_count > INT32_MAX ||
        param_count > IR_BINARY_MAX_PARAMS)
      goto malformed;
    if (param_count) {
      loaded.param_types = malloc((size_t)param_count * sizeof(*loaded.param_types));
      if (!loaded.param_types) {
        free(loaded_name);
        return ir_err(err, err_len, NATIVE_LOAD_OOM);
      }
      loaded.param_count = param_count;
      for (uint32_t i = 0; i < param_count; ++i) {
        uint8_t type = 0;
        if (!ir_read_exact(in, &type, 1) || type > IR_PARAM_F64)
          goto malformed;
        loaded.param_types[i] = (ir_param_type_t)type;
      }
    }
  }
  if (inst_count > (uint32_t)(SIZE_MAX / sizeof(*loaded.data))) {
    free(loaded_name);
    ir_func_free(&loaded);
    return ir_err(err, err_len, "native IR load: instruction count too large");
  }
  if (inst_count > 0) {
    loaded.data = (ir_inst_t *)calloc(inst_count, sizeof(*loaded.data));
    if (!loaded.data) {
      free(loaded_name);
      ir_func_free(&loaded);
      return ir_err(err, err_len, NATIVE_LOAD_OOM);
    }
    loaded.cap = inst_count;
  }
  loaded.next_value = next_value;
  size_t aux_entries = 0;
  size_t owned_string_bytes = loaded_name ? strlen(loaded_name) + 1 : 0;
  if (owned_string_bytes > IR_BINARY_MAX_STRING_BYTES)
    goto malformed;

  for (uint32_t i = 0; i < inst_count; ++i) {
    ir_inst_t inst = {.dst = -1,
                          .a = -1,
                          .b = -1,
                          .c = -1,
                          .d = -1,
                          .e = -1,
                          .f = -1};
    uint16_t op = 0;
    uint16_t cmp = 0;
    int32_t dst = 0;
    int32_t a = 0;
    int32_t b = 0;
    uint32_t flags32 = 0;
    uint32_t effects32 = 0;
    uint32_t debug_line = 0;
    uint32_t debug_column = 0;
    uint8_t has_min = 0;
    uint8_t has_max = 0;
    char *debug_file = NULL;
    char *symbol = NULL;
    if (!ir_read_u16le(in, &op) || !ir_read_u16le(in, &cmp) ||
        !ir_read_i32le(in, &dst) || !ir_read_i32le(in, &a) ||
        !ir_read_i32le(in, &b))
      goto malformed;
    if (version >= 3) {
      if (!ir_read_i32le(in, &inst.c) || !ir_read_i32le(in, &inst.d))
        goto malformed;
    }
    if (version >= 4) {
      if (!ir_read_i32le(in, &inst.e) || !ir_read_i32le(in, &inst.f))
        goto malformed;
    }
    if (!ir_read_i64le(in, &inst.imm) || !ir_read_u32le(in, &flags32))
      goto malformed;
    if (!ir_decode_opcode(op, version, &op))
      goto malformed;
    if (version >= 2) {
      if (!ir_read_u32le(in, &effects32) ||
          !ir_read_u32le(in, &debug_line) ||
          !ir_read_u32le(in, &debug_column) ||
          !ir_read_exact(in, &has_min, 1) ||
          !ir_read_exact(in, &has_max, 1) ||
          !ir_read_i64le(in, &inst.range.min) ||
          !ir_read_i64le(in, &inst.range.max) ||
          !ir_read_str(in, &debug_file, 4096))
        goto malformed;
    }
    if (!ir_read_str(in, &symbol, 4096)) {
      free(debug_file);
      goto malformed;
    }
    uint32_t extra_len = 0;
    int *extra = NULL;
    uint32_t *arg_sizes = NULL;
    if (version >= 5) {
      if (!ir_read_u32le(in, &extra_len) ||
          extra_len > IR_CALL_MAX_ARGS ||
          aux_entries > IR_BINARY_MAX_AUX_ENTRIES - extra_len) {
        free(debug_file);
        free(symbol);
        goto malformed;
      }
      aux_entries += extra_len;
      if (extra_len > 0) {
        extra = (int *)malloc((size_t)extra_len * sizeof(*extra));
        if (!extra) {
          free(debug_file);
          free(symbol);
          free(loaded_name);
          ir_func_free(&loaded);
          return ir_err(err, err_len, NATIVE_LOAD_OOM);
        }
        for (uint32_t k = 0; k < extra_len; ++k) {
          int32_t v = 0;
          if (!ir_read_i32le(in, &v)) {
            free(debug_file);
            free(extra);
            free(symbol);
            goto malformed;
          }
          extra[k] = (int)v;
        }
      }
    }
    if (version >= 6) {
      uint32_t arg_sizes_len = 0;
      if (!ir_read_u32le(in, &arg_sizes_len) ||
          (arg_sizes_len != 0 &&
           (op != IR_CALL || inst.imm <= 0 ||
            arg_sizes_len != (uint32_t)inst.imm ||
            arg_sizes_len > IR_CALL_MAX_ARGS)) ||
          aux_entries > IR_BINARY_MAX_AUX_ENTRIES - arg_sizes_len) {
        free(debug_file);
        free(extra);
        free(symbol);
        goto malformed;
      }
      aux_entries += arg_sizes_len;
      if (arg_sizes_len > 0) {
        arg_sizes = (uint32_t *)malloc((size_t)arg_sizes_len * sizeof(*arg_sizes));
        if (!arg_sizes) {
          free(debug_file);
          free(extra);
          free(symbol);
          free(loaded_name);
          ir_func_free(&loaded);
          return ir_err(err, err_len, NATIVE_LOAD_OOM);
        }
        for (uint32_t k = 0; k < arg_sizes_len; ++k) {
          if (!ir_read_u32le(in, &arg_sizes[k])) {
            free(debug_file);
            free(arg_sizes);
            free(extra);
            free(symbol);
            goto malformed;
          }
          if (version < 7 && arg_sizes[k] > 0)
            arg_sizes[k] =
                (arg_sizes[k] & IR_ARG_AGG_SIZE_MASK) |
                (IR_ARG_CLASS_MEMORY << IR_ARG_AGG_CLASS0_SHIFT);
        }
      }
    }
    uint32_t phi_len = 0;
    ir_phi_incoming_t *phi = NULL;
    if (version >= 8 &&
        (!ir_read_u32le(in, &phi_len) || phi_len > inst_count ||
         aux_entries > IR_BINARY_MAX_AUX_ENTRIES - phi_len)) {
      free(debug_file); free(arg_sizes); free(extra); free(symbol); goto malformed;
    }
    aux_entries += phi_len;
    if (phi_len) {
      if (op != IR_PHI) { free(debug_file); free(arg_sizes); free(extra); free(symbol); goto malformed; }
      phi = malloc((size_t)phi_len * sizeof(*phi));
      if (!phi) { free(debug_file); free(arg_sizes); free(extra); free(symbol); goto malformed; }
      for (uint32_t k = 0; k < phi_len; ++k) {
        int32_t value = 0;
        if (!ir_read_i64le(in, &phi[k].predecessor_label) ||
            !ir_read_i32le(in, &value)) {
          free(debug_file); free(phi); free(arg_sizes); free(extra); free(symbol); goto malformed;
        }
        phi[k].value = (int)value;
      }
    }
    if (op >= IR_OP_COUNT || cmp > IR_CMP_GE) {
      free(debug_file);
      free(phi);
      free(arg_sizes);
      free(extra);
      free(symbol);
      goto malformed;
    }
    inst.arg_sizes = arg_sizes;
    inst.phi_incoming = phi;
    inst.phi_incoming_len = phi_len;
    inst.extra_args = extra;
    inst.extra_args_len = extra_len;
    inst.op = (ir_op_t)op;
    inst.cmp = (ir_cmp_t)cmp;
    inst.dst = dst;
    inst.a = a;
    inst.b = b;
    /*
     * Never let serialized optimization evidence mint authority.  Keep only
     * semantic/ABI flags and reconstruct the opcode's baseline effects.  The
     * serialized range bytes are parsed for format compatibility but ignored.
     */
    (void)effects32;
    (void)has_min;
    (void)has_max;
    inst.flags = flags32 & ~IR_INST_F_EPHEMERAL_PROOF_MASK;
    inst.effects = ir_inst_effects(&inst);
    inst.debug.line = debug_line;
    inst.debug.column = debug_column;
    inst.range = (ir_range_t){0};
    size_t debug_bytes = debug_file ? strlen(debug_file) + 1 : 0;
    size_t symbol_bytes = symbol ? strlen(symbol) + 1 : 0;
    if (debug_bytes > IR_BINARY_MAX_STRING_BYTES - owned_string_bytes ||
        symbol_bytes > IR_BINARY_MAX_STRING_BYTES - owned_string_bytes - debug_bytes) {
      free(debug_file);
      free(symbol);
      free(inst.phi_incoming);
      free(inst.arg_sizes);
      free(inst.extra_args);
      goto malformed;
    }
    owned_string_bytes += debug_bytes + symbol_bytes;
    if (debug_file && debug_file[0]) {
      inst.debug.file = ir_func_own_symbol(&loaded, debug_file);
      if (!inst.debug.file) {
        free(inst.phi_incoming);
        free(inst.arg_sizes);
        free(inst.extra_args);
        free(symbol);
        free(loaded_name);
        ir_func_free(&loaded);
        return ir_err(err, err_len, NATIVE_LOAD_OOM);
      }
    } else {
      free(debug_file);
    }
    if (symbol[0]) {
      inst.symbol = ir_func_own_symbol(&loaded, symbol);
      if (!inst.symbol) {
        free(inst.phi_incoming);
        free(inst.arg_sizes);
        free(inst.extra_args);
        free(loaded_name);
        ir_func_free(&loaded);
        return ir_err(err, err_len, NATIVE_LOAD_OOM);
      }
    } else {
      free(symbol);
    }
    loaded.data[loaded.len++] = inst;
  }

  /* Canonical MDIR consumes the whole stream; reject polyglot/trailing data. */
  int trailing = fgetc(in);
  if (trailing != EOF || ferror(in))
    goto malformed;

  if (!ir_verify(&loaded, err, err_len)) {
    free(loaded_name);
    ir_func_free(&loaded);
    return false;
  }
  ir_refresh_metadata(&loaded);
  if (name && name_len > 0) {
    snprintf(name, name_len, "%s", loaded_name ? loaded_name : "");
  }
  free(loaded_name);
  ir_func_free(out);
  *out = loaded;
  if (err && err_len > 0)
    err[0] = '\0';
  return true;

malformed:
  free(loaded_name);
  ir_func_free(&loaded);
  return ir_err(err, err_len, "native IR load: malformed binary dump");
}
