/// objbuf.c — object byte buffer and relocation utilities
//// Ownership, bounds, and deterministic little-endian output
/* Growable byte buffer with LE primitive writers and patch points — the
 * substrate every object/JIT writer in this directory builds on. */
#include "objbuf.h"

#include <stdlib.h>
#include <string.h>

void obj_free(obj_buf_t *b) {
  if (!b)
    return;
  free(b->data);
  b->data = NULL;
  b->len = 0;
  b->cap = 0;
}

static bool obj_reserve(obj_buf_t *b, size_t add) {
  size_t needed = 0;
  if (!b || b->len > SIZE_MAX - add)
    return false;
  needed = b->len + add;
  if (needed <= b->cap)
    return true;
  size_t cap = b->cap ? b->cap : 256;
  while (cap < needed) {
    if (cap > SIZE_MAX / 2) {
      cap = needed;
      break;
    }
    cap *= 2;
  }
  unsigned char *p = (unsigned char *)realloc(b->data, cap);
  if (!p)
    return false;
  b->data = p;
  b->cap = cap;
  return true;
}

bool obj_emit(obj_buf_t *b, const void *data, size_t len) {
  if (!b || (len && !data))
    return false;
  if (!len)
    return true; /* memcpy(NULL, NULL, 0) is UB under strict sanitizers. */
  if (!obj_reserve(b, len))
    return false;
  memcpy(b->data + b->len, data, len);
  b->len += len;
  return true;
}

bool obj_u8(obj_buf_t *b, unsigned v) {
  unsigned char c = (unsigned char)v;
  return obj_emit(b, &c, 1);
}

bool obj_pad_to(obj_buf_t *b, size_t align) {
  if (align == 0)
    return true;
  size_t rem = b->len % align;
  if (rem == 0)
    return true;
  for (size_t i = rem; i < align; i++) {
    if (!obj_u8(b, 0))
      return false;
  }
  return true;
}

bool obj_zero(obj_buf_t *b, size_t len) {
  if (!b)
    return false;
  if (!len)
    return true; /* never call memset on a null allocation, even for zero */
  if (!obj_reserve(b, len))
    return false;
  memset(b->data + b->len, 0, len);
  b->len += len;
  return true;
}

bool obj_u16(obj_buf_t *b, uint16_t v) {
  unsigned char c[2];
  for (int i = 0; i < 2; i++)
    c[i] = (unsigned char)((v >> (i * 8)) & 0xff);
  return obj_emit(b, c, sizeof(c));
}

bool obj_u32(obj_buf_t *b, uint32_t v) {
  unsigned char c[4];
  for (int i = 0; i < 4; i++)
    c[i] = (unsigned char)((v >> (i * 8)) & 0xff);
  return obj_emit(b, c, sizeof(c));
}

bool obj_u64(obj_buf_t *b, uint64_t v) {
  for (int i = 0; i < 8; i++) {
    if (!obj_u8(b, (unsigned)((v >> (i * 8)) & 0xff)))
      return false;
  }
  return true;
}

void obj_patch_u16(obj_buf_t *b, size_t off, uint16_t v) {
  if (!b || !b->data || off > b->len || b->len - off < 2)
    return;
  for (int i = 0; i < 2; i++)
    b->data[off + i] = (unsigned char)((v >> (i * 8)) & 0xff);
}

void obj_patch_u32(obj_buf_t *b, size_t off, uint32_t v) {
  if (!b || !b->data || off > b->len || b->len - off < 4)
    return;
  for (int i = 0; i < 4; i++)
    b->data[off + i] = (unsigned char)((v >> (i * 8)) & 0xff);
}

void obj_patch_u64(obj_buf_t *b, size_t off, uint64_t v) {
  if (!b || !b->data || off > b->len || b->len - off < 8)
    return;
  for (int i = 0; i < 8; i++)
    b->data[off + i] = (unsigned char)((v >> (i * 8)) & 0xff);
}

bool elf32_write_sym(obj_buf_t *b, uint32_t name, uint32_t value,
                     uint32_t size, unsigned char info, uint16_t shndx) {
  return obj_u32(b, name) && obj_u32(b, value) && obj_u32(b, size) &&
         obj_u8(b, info) && obj_u8(b, 0) && obj_u16(b, shndx);
}

bool elf32_write_sh(obj_buf_t *b, uint32_t name, uint32_t type, uint32_t flags,
                    uint32_t off, uint32_t size, uint32_t link, uint32_t info,
                    uint32_t addralign, uint32_t entsize) {
  return obj_u32(b, name) && obj_u32(b, type) && obj_u32(b, flags) &&
         obj_u32(b, 0) && obj_u32(b, off) && obj_u32(b, size) &&
         obj_u32(b, link) && obj_u32(b, info) &&
         obj_u32(b, addralign) && obj_u32(b, entsize);
}

/* Debug-line record appender (from object emission). */
bool native_debug_line_append(native_debug_line_t **lines,
                                 size_t *count, size_t *cap,
                                 native_debug_line_t line) {
  if (!lines || !count || !cap || *count > *cap)
    return false;
  if (*count == *cap) {
    if (*count == SIZE_MAX)
      return false;
    size_t next = *cap > SIZE_MAX / 2 ? *count + 1
                                      : (*cap ? *cap * 2 : 32);
    if (next < *count + 1 || next > SIZE_MAX / sizeof(**lines))
      return false;
    native_debug_line_t *grown = realloc(*lines, next * sizeof(**lines));
    if (!grown)
      return false;
    *lines = grown;
    *cap = next;
  }
  (*lines)[(*count)++] = line;
  return true;
}
int x64_obj_def_index(const x64_obj_symbol_def_t *defs,
                                size_t def_count, const char *name) {
  for (size_t i = 0; defs && i < def_count; ++i) {
    if (strcmp(defs[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

int x64_obj_symbol_index(char symbols[][256], size_t count,
                                   const char *name) {
  for (size_t i = 0; i < count; ++i) {
    if (strcmp(symbols[i], name) == 0)
      return (int)i;
  }
  return -1;
}

bool x64_obj_collect_external_reloc_symbols(
    const x64_obj_reloc_t *relocs, size_t reloc_count,
    const x64_obj_symbol_def_t *defs, size_t def_count,
    char symbols[][256], size_t *symbol_count, char *err, size_t err_len) {
  size_t count = 0;
  for (size_t i = 0; i < reloc_count; ++i) {
    if (!relocs[i].symbol[0]) {
      native_set_err(err, err_len,
                        "x86-64 object writer: empty relocation symbol");
      return false;
    }
    if (x64_obj_def_index(defs, def_count, relocs[i].symbol) >= 0)
      continue;
    if (x64_obj_symbol_index(symbols, count, relocs[i].symbol) >= 0)
      continue;
    if (count >= X64_OBJ_MAX_RELOCS) {
      native_set_err(err, err_len,
                        "x86-64 object writer: too many relocation symbols");
      return false;
    }
    snprintf(symbols[count++], 256, "%s", relocs[i].symbol);
  }
  *symbol_count = count;
  return true;
}

bool x64_obj_collect_reloc_symbols(const x64_obj_reloc_t *relocs,
                                             size_t reloc_count,
                                             char symbols[][256],
                                             size_t *symbol_count,
                                             char *err, size_t err_len) {
  size_t count = 0;
  for (size_t i = 0; i < reloc_count; ++i) {
    if (!relocs[i].symbol[0]) {
      native_set_err(err, err_len, "x86-64 object writer: empty relocation symbol");
      return false;
    }
    if (x64_obj_symbol_index(symbols, count, relocs[i].symbol) >= 0)
      continue;
    if (count >= X64_OBJ_MAX_RELOCS) {
      native_set_err(err, err_len, "x86-64 object writer: too many relocation symbols");
      return false;
    }
    snprintf(symbols[count++], 256, "%s", relocs[i].symbol);
  }
  *symbol_count = count;
  return true;
}
