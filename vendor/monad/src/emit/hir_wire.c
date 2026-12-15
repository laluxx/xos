/// hir_wire.c — MHIR v1 deterministic, verified multi-function transport
//// Implementation
#include "hir.h"
#include "hir_sha256.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HIR_MAX_DEFINITIONS 4096u
#define HIR_MAX_BLOB (32u * 1024u * 1024u)
#define HIR_MAX_TOTAL (128u * 1024u * 1024u)
static const unsigned char magic[8] = {'M', 'H', 'I', 'R', 1, '\r', '\n', 0};

static bool fail(char *e, size_t n, const char *message) {
  if (e && n)
    snprintf(e, n, "%s", message);
  return false;
}
static void wr16(unsigned char *p, uint16_t v) {
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
}
static void wr32(unsigned char *p, uint32_t v) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = (unsigned char)(v >> (i * 8));
}
static uint16_t rd16(const unsigned char *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t rd32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}
static bool send(FILE *out, const void *buf, size_t len) {
  return fwrite(buf, 1, len, out) == len;
}
static bool receive(FILE *in, void *buf, size_t len) {
  return fread(buf, 1, len, in) == len;
}
/* Bounded spool transfer used with pipes and ordinary files alike. */
static bool transfer(FILE *out, FILE *in, size_t len,
                     hir_sha256_state_t *hash) {
  unsigned char block[16384];
  while (len) {
    size_t n = len < sizeof(block) ? len : sizeof(block);
    if (!receive(in, block, n))
      return false;
    if (hash)
      hir_sha256_update(hash, block, n);
    if (out && !send(out, block, n))
      return false;
    len -= n;
  }
  return true;
}
static int cmp_def(const void *a, const void *b) {
  const hir_definition_t *const *da = a;
  const hir_definition_t *const *db = b;
  return strcmp((*da)->name, (*db)->name);
}
static bool spool_function(FILE *body, const hir_definition_t *def,
                           size_t *total, char *err, size_t cap) {
  FILE *single = tmpfile();
  if (!single)
    return fail(err, cap, "cannot create HIR function spool");
  bool ok = false;
  do {
    if (!ir_dump_binary(single, &def->body, def->name))
      break;
    long end = ftell(single);
    if (end <= 0 || (unsigned long)end > HIR_MAX_BLOB)
      break;
    size_t nlen = strlen(def->name);
    if (nlen > 255 || nlen == 0)
      break;
    size_t size = 8 + nlen + (size_t)end;
    if (size > HIR_MAX_TOTAL - *total)
      break;
    unsigned char meta[8] = {0};
    wr16(meta, (uint16_t)nlen);
    wr32(meta + 4, (uint32_t)end);
    if (!send(body, meta, sizeof(meta)) || !send(body, def->name, nlen))
      break;
    if (fseek(single, 0, SEEK_SET) != 0)
      break;
    if (!transfer(body, single, (size_t)end, NULL))
      break;
    *total += size;
    ok = true;
  } while (0);
  fclose(single);
  if (!ok)
    return fail(err, cap,
                "HIR function serialization exceeded bounds or failed");
  return true;
}
bool hir_module_write(FILE *out, const hir_module_t *module, char *err,
                      size_t cap) {
  if (!out || !hir_module_verify(module, err, cap))
    return false;
  if (module->count > HIR_MAX_DEFINITIONS)
    return fail(err, cap, "HIR module exceeds function cap");
  const hir_definition_t **ordered =
      calloc(module->count ? module->count : 1, sizeof(*ordered));
  if (!ordered)
    return fail(err, cap, "HIR ordering allocation failed");
  FILE *body = tmpfile();
  if (!body) {
    free(ordered);
    return fail(err, cap, "HIR spool allocation failed");
  }
  bool ok = false;
  do {
    for (size_t i = 0; i < module->count; i++)
      ordered[i] = &module->definitions[i];
    qsort(ordered, module->count, sizeof(*ordered), cmp_def);
    size_t body_len = 0;
    uint32_t entry = UINT32_MAX;
    for (size_t i = 0; i < module->count; i++) {
      if (module->entry_name && !strcmp(module->entry_name, ordered[i]->name))
        entry = (uint32_t)i;
      if (!spool_function(body, ordered[i], &body_len, err, cap))
        break;
      if (i + 1 == module->count)
        ok = true;
    }
    if (!module->count)
      ok = true;
    if (!ok)
      break;
    unsigned char header[56] = {0};
    memcpy(header, magic, sizeof(magic));
    wr32(header + 8, 1);
    wr32(header + 12, (uint32_t)module->count);
    wr32(header + 16, entry);
    if (fseek(body, 0, SEEK_SET) != 0) {
      ok = false;
      break;
    }
    hir_sha256_state_t hash;
    hir_sha256_init(&hash);
    hir_sha256_update(&hash, header, 24);
    if (!transfer(NULL, body, body_len, &hash)) {
      ok = false;
      break;
    }
    hir_sha256_finish(&hash, header + 24);
    if (fseek(body, 0, SEEK_SET) != 0 || !send(out, header, sizeof(header)) ||
        !transfer(out, body, body_len, NULL)) {
      ok = false;
      break;
    }
    ok = !ferror(out);
  } while (0);
  fclose(body);
  free(ordered);
  return ok ? true : fail(err, cap, "HIR wire output failed");
}
bool hir_module_read(FILE *in, hir_module_t *dst, char *err, size_t cap) {
  if (!in || !dst || dst->definitions || dst->count || dst->capacity ||
      dst->entry_name)
    return fail(err, cap, "HIR wire import requires empty destination");
  unsigned char header[56];
  if (!receive(in, header, sizeof(header)))
    return fail(err, cap, "truncated MHIR header");
  uint32_t count = rd32(header + 12), entry = rd32(header + 16);
  if (memcmp(header, magic, sizeof(magic)) || rd32(header + 8) != 1 ||
      rd32(header + 20) != 0 || count > HIR_MAX_DEFINITIONS ||
      (entry != UINT32_MAX && entry >= count))
    return fail(err, cap, "invalid MHIR header");
  hir_sha256_state_t hash;
  hir_sha256_init(&hash);
  hir_sha256_update(&hash, header, 24);
  hir_module_t tmp = {0};
  char *entry_name = NULL;
  size_t total = 0;
  bool ok = false;
  do {
    for (uint32_t i = 0; i < count; i++) {
      unsigned char meta[8] = {0};
      if (!receive(in, meta, sizeof(meta)))
        break;
      hir_sha256_update(&hash, meta, sizeof(meta));
      uint16_t name_len = rd16(meta);
      uint32_t blob_len = rd32(meta + 4);
      if (rd16(meta + 2) != 0 || !name_len || name_len > 255 || !blob_len ||
          blob_len > HIR_MAX_BLOB ||
          total > HIR_MAX_TOTAL - (size_t)8 - name_len ||
          (size_t)blob_len > HIR_MAX_TOTAL - total - (size_t)8 - name_len)
        break;
      total += 8 + (size_t)name_len + blob_len;
      char name[256] = {0};
      if (!receive(in, name, name_len))
        break;
      hir_sha256_update(&hash, name, name_len);
      if (memchr(name, 0, name_len))
        break;
      unsigned char *blob = malloc(blob_len);
      if (!blob)
        break;
      bool blob_read = receive(in, blob, blob_len);
      if (blob_read)
        hir_sha256_update(&hash, blob, blob_len);
      FILE *single = blob_read ? tmpfile() : NULL;
      bool loaded = false;
      hir_func_t body = {0};
      if (single && send(single, blob, blob_len) &&
          fseek(single, 0, SEEK_SET) == 0) {
        char decoded[256] = {0};
        if (ir_load_binary(single, &body, decoded, sizeof(decoded), err, cap) &&
            strcmp(decoded, name) == 0 &&
            hir_module_add(&tmp, name, &body, err, cap)) {
          loaded = true;
          if (entry == i)
            entry_name = tmp.definitions[tmp.count - 1].name;
        }
      }
      ir_func_free(&body);
      if (single)
        fclose(single);
      free(blob);
      if (!loaded)
        break;
      if (i + 1 == count)
        ok = true;
    }
    if (!count)
      ok = true;
    if (!ok)
      break;
    if (fgetc(in) != EOF || ferror(in)) {
      ok = false;
      break;
    }
    unsigned char expected[32];
    hir_sha256_finish(&hash, expected);
    if (memcmp(expected, header + 24, 32)) {
      ok = false;
      break;
    }
    if (entry_name && !hir_module_set_entry(&tmp, entry_name, err, cap)) {
      ok = false;
      break;
    }
    if (!hir_module_verify(&tmp, err, cap)) {
      ok = false;
      break;
    }
  } while (0);
  if (!ok) {
    hir_module_free(&tmp);
    return fail(err, cap, "invalid, corrupted or truncated MHIR module");
  }
  *dst = tmp;
  return true;
}
bool hir_module_digest(const hir_module_t *module, unsigned char out[32],
                       char *err, size_t cap) {
  if (!out)
    return fail(err, cap, "null HIR digest");
  FILE *tmp = tmpfile();
  if (!tmp)
    return fail(err, cap, "HIR digest spool failed");
  bool ok = false;
  if (hir_module_write(tmp, module, err, cap)) {
    long end = ftell(tmp);
    if (end >= 0 && fseek(tmp, 0, SEEK_SET) == 0) {
      hir_sha256_state_t hash;
      hir_sha256_init(&hash);
      unsigned char buf[16384];
      size_t remaining = (size_t)end;
      bool read_ok = true;
      while (remaining) {
        size_t chunk = remaining < sizeof(buf) ? remaining : sizeof(buf);
        size_t n = fread(buf, 1, chunk, tmp);
        if (n != chunk) {
          read_ok = false;
          break;
        }
        hir_sha256_update(&hash, buf, n);
        remaining -= n;
      }
      if (read_ok) {
        hir_sha256_finish(&hash, out);
        ok = true;
      }
    }
  }
  fclose(tmp);
  return ok ? true : fail(err, cap, "HIR digest failed");
}
