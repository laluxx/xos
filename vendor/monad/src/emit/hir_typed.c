/// hir_typed.c — verified typed HIR ownership, scalar ABI, and canonical transport
//// Includes, bounds and diagnostics
#include "hir_typed.h"
#include "hir_sha256.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HIR_TYPED_MAX_FUNCTIONS 4096u
#define HIR_TYPED_MAX_PARAMETERS 64u
#define HIR_TYPED_MAX_METADATA (2u * 1024u * 1024u)
#define HIR_TYPED_MAX_MHIR (32u * 1024u * 1024u)
#define HIR_TYPED_HEADER_SIZE 80u
static const unsigned char typed_magic[8] = {'M','H','T','Y',1,'\r','\n',0};

static bool fail(char *err, size_t cap, const char *why) {
  if (err && cap) snprintf(err, cap, "%s", why);
  return false;
}
static bool supported_abi(hir_abi_t abi) {
  return abi == HIR_ABI_SYSV_X86_64 || abi == HIR_ABI_WIN64_X86_64 ||
         abi == HIR_ABI_AAPCS64;
}
static void put16(unsigned char *p, uint16_t x) {
  p[0] = (unsigned char)x;
  p[1] = (unsigned char)(x >> 8);
}
static void put32(unsigned char *p, uint32_t x) {
  for (unsigned i = 0; i < 4; ++i) p[i] = (unsigned char)(x >> (8u * i));
}
static uint16_t get16(const unsigned char *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t get32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void encode_type(unsigned char *dst, hir_type_t t) {
  dst[0] = t.kind; dst[1] = t.bits; put16(dst + 2, t.address_space);
}
static hir_type_t decode_type(const unsigned char *src) {
  hir_type_t t = { src[0], src[1], get16(src + 2) };
  return t;
}

//// Type validity and explicit target layouts
bool hir_type_valid(hir_type_t t, bool allow_void) {
  switch ((hir_type_kind_t)t.kind) {
    case HIR_T_VOID: return allow_void && !t.bits && !t.address_space;
    case HIR_T_SINT:
    case HIR_T_UINT: return t.bits >= 1 && t.bits <= 64 && !t.address_space;
    case HIR_T_F32: return t.bits == 32 && !t.address_space;
    case HIR_T_F64: return t.bits == 64 && !t.address_space;
    case HIR_T_POINTER: return !t.bits && !t.address_space;
    default: return false;
  }
}
unsigned hir_type_storage_bits(hir_type_t t, hir_abi_t abi) {
  if (!supported_abi(abi) || !hir_type_valid(t, true)) return 0;
  return t.kind == HIR_T_POINTER ? 64u : (unsigned)t.bits;
}

//// Typed module ownership and verifier
static void signature_free(hir_signature_t *sig) {
  free(sig->name); free(sig->parameters);
  memset(sig, 0, sizeof(*sig));
}
void hir_typed_free(hir_typed_module_t *typed) {
  if (!typed) return;
  for (size_t i = 0; i < typed->signature_count; ++i)
    signature_free(&typed->signatures[i]);
  free(typed->signatures);
  hir_module_free(&typed->module);
  memset(typed, 0, sizeof(*typed));
}
const hir_signature_t *hir_typed_find(const hir_typed_module_t *typed,
                                      const char *name) {
  if (!typed || !name) return NULL;
  for (size_t i = 0; i < typed->signature_count; ++i)
    if (typed->signatures[i].name &&
        strcmp(typed->signatures[i].name, name) == 0)
      return &typed->signatures[i];
  return NULL;
}
static bool signature_valid(const hir_signature_t *sig, const hir_func_t *f) {
  if (!sig || !f || !hir_type_valid(sig->result, false) ||
      sig->parameter_count != f->param_count ||
      sig->parameter_count > HIR_TYPED_MAX_PARAMETERS ||
      (sig->parameter_count && (!sig->parameters || !f->param_types)))
    return false;
  for (size_t i = 0; i < sig->parameter_count; ++i) {
    hir_type_t type = sig->parameters[i];
    if (!hir_type_valid(type, false)) return false;
    ir_param_type_t repr = type.kind == HIR_T_F32 ? IR_PARAM_F32 :
                           type.kind == HIR_T_F64 ? IR_PARAM_F64 : IR_PARAM_I64;
    if (f->param_types[i] != repr) return false;
  }
  /* A serialized declaration cannot misstate an integer return as an FPR
   * return (or vice versa). Narrowness and signedness are not proven here:
   * those require value-level typed legalization, not signature annotations. */
  ir_type_map_t types = {0};
  if (!ir_type_map_init(&types, f, ir_max_local(f))) return false;
  bool valid = true;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op != IR_RET) continue;
    if (in->a < 0 || (size_t)in->a >= types.value_count) {
      valid = false; break;
    }
    size_t index = (size_t)in->a;
    bool is_f32 = types.value_f32 && types.value_f32[index];
    bool is_f64 = types.value_f64 && types.value_f64[index];
    if ((sig->result.kind == HIR_T_F32) != is_f32 ||
        (sig->result.kind == HIR_T_F64) != is_f64) {
      valid = false; break;
    }
  }
  ir_type_map_free(&types);
  return valid;
}
bool hir_typed_bind(hir_typed_module_t *typed, const char *name,
                    hir_type_t result, const hir_type_t *parameters,
                    size_t count, char *err, size_t cap) {
  if (!typed || !name || !supported_abi(typed->abi) ||
      hir_typed_find(typed, name) ||
      count > HIR_TYPED_MAX_PARAMETERS || (count && !parameters))
    return fail(err, cap, "invalid or duplicate typed HIR signature");
  const hir_func_t *f = hir_module_find(&typed->module, name);
  hir_signature_t next = {0};
  next.result = result;
  next.parameters = (hir_type_t *)parameters; /* borrowed only for verification */
  next.parameter_count = count;
  if (!signature_valid(&next, f))
    return fail(err, cap, "typed signature conflicts with HIR parameter representation");
  if (typed->signature_count >= HIR_TYPED_MAX_FUNCTIONS)
    return fail(err, cap, "too many typed HIR signatures");
  size_t len = strlen(name);
  if (!len || len > 255) return fail(err, cap, "invalid typed symbol name");
  next.name = malloc(len + 1);
  if (!next.name) return fail(err, cap, "signature allocation failed");
  memcpy(next.name, name, len + 1);
  next.parameters = NULL;
  if (count) {
    next.parameters = malloc(count * sizeof(*next.parameters));
    if (!next.parameters) { free(next.name); return fail(err, cap, "parameter allocation failed"); }
    memcpy(next.parameters, parameters, count * sizeof(*next.parameters));
  }
  hir_signature_t *grown = realloc(typed->signatures,
      (typed->signature_count + 1) * sizeof(*grown));
  if (!grown) { signature_free(&next); return fail(err, cap, "signature table allocation failed"); }
  typed->signatures = grown;
  typed->signatures[typed->signature_count++] = next;
  return true;
}
bool hir_typed_verify(const hir_typed_module_t *typed, char *err, size_t cap) {
  if (!typed || !supported_abi(typed->abi) ||
      !hir_module_verify(&typed->module, err, cap))
    return fail(err, cap, "invalid typed HIR module or ABI");
  if (typed->signature_count != typed->module.count ||
      (typed->signature_count && !typed->signatures))
    return fail(err, cap, "every HIR function requires one typed signature");
  for (size_t i = 0; i < typed->signature_count; ++i) {
    const hir_signature_t *sig = &typed->signatures[i];
    const hir_func_t *f = hir_module_find(&typed->module, sig->name);
    if (!signature_valid(sig, f))
      return fail(err, cap, "typed signature disagrees with verified HIR");
    for (size_t j = 0; j < i; ++j)
      if (strcmp(sig->name, typed->signatures[j].name) == 0)
        return fail(err, cap, "duplicate typed HIR signature");
  }
  return true;
}

//// Target-specific scalar calling-convention classification
void hir_abi_plan_free(hir_abi_plan_t *plan) {
  if (!plan) return;
  free(plan->arguments);
  memset(plan, 0, sizeof(*plan));
}
static bool is_float(hir_type_t t) {
  return t.kind == HIR_T_F32 || t.kind == HIR_T_F64;
}
bool hir_abi_classify(hir_abi_t abi, const hir_signature_t *sig,
                      hir_abi_plan_t *dst, char *err, size_t cap) {
  if (!supported_abi(abi) || !sig || !dst || dst->arguments ||
      dst->argument_count || dst->outgoing_stack_bytes ||
      !hir_type_valid(sig->result, false) ||
      sig->parameter_count > HIR_TYPED_MAX_PARAMETERS ||
      (sig->parameter_count && !sig->parameters))
    return fail(err, cap, "invalid or occupied scalar ABI plan");
  hir_abi_plan_t next = {0};
  if (sig->parameter_count) {
    next.arguments = calloc(sig->parameter_count, sizeof(*next.arguments));
    if (!next.arguments) return fail(err, cap, "ABI plan allocation failed");
  }
  next.argument_count = sig->parameter_count;
  next.result.kind = is_float(sig->result) ? HIR_ABI_FPR : HIR_ABI_GPR;
  next.result.index = 0;
  unsigned gpr = 0, fpr = 0;
  uint32_t stack = abi == HIR_ABI_WIN64_X86_64 ? 32u : 0u;
  unsigned gpr_limit = abi == HIR_ABI_AAPCS64 ? 8u :
                       abi == HIR_ABI_SYSV_X86_64 ? 6u : 4u;
  unsigned fpr_limit = abi == HIR_ABI_SYSV_X86_64 ? 8u :
                       abi == HIR_ABI_AAPCS64 ? 8u : 4u;
  for (size_t i = 0; i < sig->parameter_count; ++i) {
    hir_type_t type = sig->parameters[i];
    if (!hir_type_valid(type, false)) {
      hir_abi_plan_free(&next); return fail(err, cap, "invalid scalar ABI argument");
    }
    hir_abi_location_t *loc = &next.arguments[i];
    bool fp = is_float(type);
    if (abi == HIR_ABI_WIN64_X86_64) {
      /* Win64 has one shared positional slot for the first four arguments. */
      if (i < 4) { loc->kind = fp ? HIR_ABI_FPR : HIR_ABI_GPR;
                   loc->index = (uint16_t)i; }
      else { loc->kind = HIR_ABI_STACK; loc->stack_offset = stack; stack += 8; }
    } else if (fp && fpr < fpr_limit) {
      loc->kind = HIR_ABI_FPR; loc->index = (uint16_t)fpr++;
    } else if (!fp && gpr < gpr_limit) {
      loc->kind = HIR_ABI_GPR; loc->index = (uint16_t)gpr++;
    } else {
      loc->kind = HIR_ABI_STACK; loc->stack_offset = stack; stack += 8;
    }
  }
  next.outgoing_stack_bytes = (stack + 15u) & ~15u;
  *dst = next;
  return true;
}

//// Canonical MHTY transport helpers and deterministic ordering
static int signature_compare(const void *a, const void *b) {
  const hir_signature_t *const *lhs = a;
  const hir_signature_t *const *rhs = b;
  return strcmp((*lhs)->name, (*rhs)->name);
}
static bool collect_signatures(const hir_typed_module_t *typed,
                               unsigned char **data, uint32_t *bytes,
                               char *err, size_t cap) {
  size_t length = 0;
  for (size_t i = 0; i < typed->signature_count; ++i) {
    const hir_signature_t *s = &typed->signatures[i];
    size_t entry = 8 + strlen(s->name) + s->parameter_count * 4;
    if (entry > HIR_TYPED_MAX_METADATA - length)
      return fail(err, cap, "typed metadata exceeds limit");
    length += entry;
  }
  const hir_signature_t **order = calloc(typed->signature_count ? typed->signature_count : 1,
                                        sizeof(*order));
  unsigned char *buf = malloc(length ? length : 1);
  if (!order || !buf) {
    free(order); free(buf); return fail(err, cap, "typed metadata allocation failed");
  }
  for (size_t i = 0; i < typed->signature_count; ++i) order[i] = &typed->signatures[i];
  qsort(order, typed->signature_count, sizeof(*order), signature_compare);
  size_t offset = 0;
  for (size_t i = 0; i < typed->signature_count; ++i) {
    const hir_signature_t *s = order[i];
    size_t len = strlen(s->name);
    put16(buf + offset, (uint16_t)len);
    put16(buf + offset + 2, (uint16_t)s->parameter_count);
    encode_type(buf + offset + 4, s->result);
    offset += 8;
    memcpy(buf + offset, s->name, len); offset += len;
    for (size_t k = 0; k < s->parameter_count; ++k) {
      encode_type(buf + offset, s->parameters[k]); offset += 4;
    }
  }
  free(order);
  *data = buf; *bytes = (uint32_t)length;
  return true;
}
static bool get_mhir(const hir_module_t *module, unsigned char **out,
                     uint32_t *bytes, char *err, size_t cap) {
  FILE *temp = tmpfile();
  if (!temp) return fail(err, cap, "typed HIR spool unavailable");
  bool ok = false;
  if (hir_module_write(temp, module, err, cap)) {
    long len = ftell(temp);
    if (len > 0 && (unsigned long)len <= HIR_TYPED_MAX_MHIR &&
        fseek(temp, 0, SEEK_SET) == 0) {
      unsigned char *blob = malloc((size_t)len);
      if (blob && fread(blob, 1, (size_t)len, temp) == (size_t)len) {
        *out = blob; *bytes = (uint32_t)len; ok = true;
      } else free(blob);
    }
  }
  fclose(temp);
  return ok ? true : fail(err, cap, "typed MHIR size or serialization invalid");
}
bool hir_typed_write(FILE *out, const hir_typed_module_t *typed,
                     char *err, size_t cap) {
  if (!out || !hir_typed_verify(typed, err, cap)) return false;
  unsigned char *meta = NULL, *mhir = NULL;
  uint32_t meta_len = 0, mhir_len = 0;
  bool ok = false;
  if (!collect_signatures(typed, &meta, &meta_len, err, cap)) return false;
  if (get_mhir(&typed->module, &mhir, &mhir_len, err, cap)) {
    unsigned char hdr[HIR_TYPED_HEADER_SIZE] = {0};
    memcpy(hdr, typed_magic, sizeof(typed_magic));
    put32(hdr + 8, 1); put32(hdr + 12, (uint32_t)typed->abi);
    put32(hdr + 16, (uint32_t)typed->signature_count);
    put32(hdr + 20, meta_len); put32(hdr + 24, mhir_len);
    hir_sha256_state_t hash;
    hir_sha256_init(&hash);
    hir_sha256_update(&hash, hdr, 32);
    hir_sha256_update(&hash, meta, meta_len);
    hir_sha256_update(&hash, mhir, mhir_len);
    hir_sha256_finish(&hash, hdr + 32);
    ok = fwrite(hdr, 1, sizeof(hdr), out) == sizeof(hdr) &&
         fwrite(meta, 1, meta_len, out) == meta_len &&
         fwrite(mhir, 1, mhir_len, out) == mhir_len && !ferror(out);
  }
  free(meta); free(mhir);
  return ok ? true : fail(err, cap, "typed HIR wire serialization failed");
}

//// Fail-closed decoding and temporary ownership publication
static bool empty_typed(const hir_typed_module_t *dst) {
  return dst && !dst->abi && !dst->signatures && !dst->signature_count &&
         !dst->module.definitions && !dst->module.count &&
         !dst->module.capacity && !dst->module.entry_name;
}
bool hir_typed_read(FILE *in, hir_typed_module_t *dst,
                    char *err, size_t cap) {
  if (!in || !empty_typed(dst))
    return fail(err, cap, "typed HIR reader requires empty destination");
  unsigned char hdr[HIR_TYPED_HEADER_SIZE];
  if (fread(hdr, 1, sizeof(hdr), in) != sizeof(hdr))
    return fail(err, cap, "truncated MHTY header");
  uint32_t abi = get32(hdr + 12), count = get32(hdr + 16);
  uint32_t meta_len = get32(hdr + 20), mhir_len = get32(hdr + 24);
  if (memcmp(hdr, typed_magic, sizeof(typed_magic)) || get32(hdr + 8) != 1 ||
      !supported_abi((hir_abi_t)abi) || count > HIR_TYPED_MAX_FUNCTIONS ||
      meta_len > HIR_TYPED_MAX_METADATA || mhir_len > HIR_TYPED_MAX_MHIR ||
      mhir_len < 56 || get32(hdr + 28) != 0)
    return fail(err, cap, "invalid typed HIR wire header");
  for (size_t i = 64; i < sizeof(hdr); ++i)
    if (hdr[i]) return fail(err, cap, "noncanonical reserved MHTY header bytes");
  unsigned char *meta = malloc(meta_len ? meta_len : 1);
  unsigned char *blob = malloc(mhir_len);
  if (!meta || !blob) {
    free(meta); free(blob); return fail(err, cap, "typed HIR input allocation failed");
  }
  hir_typed_module_t temporary = {0};
  temporary.abi = (hir_abi_t)abi;
  bool ok = false;
  do {
    if (fread(meta, 1, meta_len, in) != meta_len ||
        fread(blob, 1, mhir_len, in) != mhir_len ||
        fgetc(in) != EOF || ferror(in)) break;
    hir_sha256_state_t hash;
    unsigned char computed[32];
    hir_sha256_init(&hash);
    hir_sha256_update(&hash, hdr, 32);
    hir_sha256_update(&hash, meta, meta_len);
    hir_sha256_update(&hash, blob, mhir_len);
    hir_sha256_finish(&hash, computed);
    if (memcmp(computed, hdr + 32, 32)) break;
    FILE *source = tmpfile();
    if (!source) break;
    bool loaded = fwrite(blob, 1, mhir_len, source) == mhir_len &&
                  fseek(source, 0, SEEK_SET) == 0 &&
                  hir_module_read(source, &temporary.module, err, cap);
    fclose(source);
    if (!loaded || temporary.module.count != count) break;
    size_t offset = 0;
    const char *previous = NULL;
    for (uint32_t i = 0; i < count; ++i) {
      if (meta_len - offset < 8) break;
      uint16_t name_len = get16(meta + offset);
      uint16_t params = get16(meta + offset + 2);
      hir_type_t result = decode_type(meta + offset + 4);
      offset += 8;
      if (!name_len || name_len > 255 || params > HIR_TYPED_MAX_PARAMETERS ||
          name_len > meta_len - offset ||
          (size_t)params * 4 > meta_len - offset - name_len) break;
      char name[256] = {0};
      memcpy(name, meta + offset, name_len); offset += name_len;
      if (memchr(name, 0, name_len) || (previous && strcmp(previous, name) >= 0)) break;
      hir_type_t arguments[HIR_TYPED_MAX_PARAMETERS];
      for (size_t j = 0; j < params; ++j) {
        arguments[j] = decode_type(meta + offset); offset += 4;
      }
      if (!hir_typed_bind(&temporary, name, result, arguments, params, err, cap)) break;
      previous = temporary.signatures[temporary.signature_count - 1].name;
    }
    if (temporary.signature_count != count || offset != meta_len ||
        !hir_typed_verify(&temporary, err, cap)) break;
    ok = true;
  } while (0);
  free(meta); free(blob);
  if (!ok) {
    hir_typed_free(&temporary);
    return fail(err, cap, "invalid, truncated or corrupted typed HIR module");
  }
  *dst = temporary;
  return true;
}
bool hir_typed_digest(const hir_typed_module_t *typed, unsigned char out[32],
                      char *err, size_t cap) {
  if (!out) return fail(err, cap, "missing typed HIR digest destination");
  FILE *spool = tmpfile();
  if (!spool) return fail(err, cap, "typed HIR digest spool unavailable");
  bool ok = false;
  if (hir_typed_write(spool, typed, err, cap) && fseek(spool, 0, SEEK_SET) == 0) {
    hir_sha256_state_t hash;
    hir_sha256_init(&hash);
    unsigned char buf[8192];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), spool)) != 0)
      hir_sha256_update(&hash, buf, n);
    if (!ferror(spool)) { hir_sha256_finish(&hash, out); ok = true; }
  }
  fclose(spool);
  return ok ? true : fail(err, cap, "typed HIR digest failed");
}
