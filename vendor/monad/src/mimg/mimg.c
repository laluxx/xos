#define _POSIX_C_SOURCE 200809L
#include "mimg.h"
#include "../HIR/src/hir_sha256.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

enum {
  MIMG_HEADER_SIZE = 128,
  MIMG_ENTRY_SIZE = 80,
  MIMG_ROOT_OFFSET = 96,
  MIMG_MAX_SECTIONS = 64
};
static const uint64_t MIMG_MAX_FILE = UINT64_C(1073741824);
static const uint64_t MIMG_MAX_SECTION = UINT64_C(268435456);

static void fail(MonadImageError *e, MonadImageErrorCode code, const char *fmt,
                 ...) {
  if (!e)
    return;
  e->code = code;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(e->message, sizeof(e->message), fmt, ap);
  va_end(ap);
}
static void ok_error(MonadImageError *e) {
  if (e) {
    e->code = MONAD_IMAGE_OK;
    e->message[0] = '\0';
  }
}
static void put16(uint8_t *p, uint16_t v) {
  p[0] = v;
  p[1] = v >> 8;
}
static void put32(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = (uint8_t)(v >> (8 * i));
}
static void put64(uint8_t *p, uint64_t v) {
  for (unsigned i = 0; i < 8; i++)
    p[i] = (uint8_t)(v >> (8 * i));
}
static uint16_t get16(const uint8_t *p) {
  return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}
static uint32_t get32(const uint8_t *p) {
  uint32_t v = 0;
  for (unsigned i = 0; i < 4; i++)
    v |= (uint32_t)p[i] << (8 * i);
  return v;
}
static uint64_t get64(const uint8_t *p) {
  uint64_t v = 0;
  for (unsigned i = 0; i < 8; i++)
    v |= (uint64_t)p[i] << (8 * i);
  return v;
}
static void hash(const void *p, size_t n, uint8_t out[32]) {
  HIRSha256 h;
  hir_graph_sha256_init(&h);
  hir_graph_sha256_update(&h, p, n);
  hir_graph_sha256_final(&h, out);
}
static bool range(uint64_t o, uint64_t n, uint64_t total) {
  return o <= total && n <= total - o;
}
static bool sync_parent_directory(const char *path) {
  const char *slash = strrchr(path, '/');
  char *directory = NULL;
  if (!slash)
    directory = strdup(".");
  else if (slash == path)
    directory = strdup("/");
  else
    directory = strndup(path, (size_t)(slash - path));
  if (!directory)
    return false;
  int fd = open(directory, O_RDONLY | O_DIRECTORY);
  free(directory);
  if (fd < 0)
    return false;
  bool good = fsync(fd) == 0;
  if (close(fd) != 0)
    good = false;
  return good;
}

void monad_image_options_init(MonadImageOptions *o) {
  if (o)
    memset(o, 0, sizeof(*o));
}
void monad_image_limits_init(MonadImageLimits *l) {
  if (!l)
    return;
  l->max_sections = MIMG_MAX_SECTIONS;
  l->max_section_size = MIMG_MAX_SECTION;
  l->max_file_size = MIMG_MAX_FILE;
}

static bool load(const char *path, const MonadImageLimits *given, uint8_t **out,
                 size_t *out_size, MonadImageInfo *info,
                 MonadImageError *error) {
  MonadImageLimits defaults;
  monad_image_limits_init(&defaults);
  const MonadImageLimits *lim = given ? given : &defaults;
  FILE *f = fopen(path, "rb");
  if (!f) {
    fail(error, MONAD_IMAGE_IO, "open %s: %s", path, strerror(errno));
    return false;
  }
  struct stat st;
  bool good = fstat(fileno(f), &st) == 0 && st.st_size >= MIMG_HEADER_SIZE &&
              (uint64_t)st.st_size <= lim->max_file_size &&
              (uint64_t)st.st_size <= MIMG_MAX_FILE;
  uint8_t *b = good ? malloc((size_t)st.st_size) : NULL;
  good = good && b && fread(b, 1, (size_t)st.st_size, f) == (size_t)st.st_size;
  fclose(f);
  if (!good) {
    free(b);
    fail(error, MONAD_IMAGE_IO, "cannot read bounded image");
    return false;
  }
  uint64_t total = (uint64_t)st.st_size;
  uint32_t count = get32(b + 24), esize = get32(b + 28);
  if (memcmp(b, "MONADIMG", 8) || get16(b + 8) != 1 || get16(b + 10) != 0 ||
      get32(b + 12) != MIMG_HEADER_SIZE ||
      get32(b + 16) != UINT32_C(0x01020304) || get32(b + 20) != 0 || !count ||
      count > lim->max_sections || count > MIMG_MAX_SECTIONS ||
      esize != MIMG_ENTRY_SIZE || get64(b + 32) != MIMG_HEADER_SIZE ||
      get64(b + 40) != total ||
      !range(MIMG_HEADER_SIZE, (uint64_t)count * MIMG_ENTRY_SIZE, total)) {
    free(b);
    fail(error, MONAD_IMAGE_FORMAT, "invalid image envelope");
    return false;
  }
  uint8_t expected[32], actual[32];
  memcpy(expected, b + MIMG_ROOT_OFFSET, 32);
  memset(b + MIMG_ROOT_OFFSET, 0, 32);
  hash(b, (size_t)total, actual);
  memcpy(b + MIMG_ROOT_OFFSET, expected, 32);
  if (memcmp(expected, actual, 32)) {
    free(b);
    fail(error, MONAD_IMAGE_INTEGRITY, "manifest digest mismatch");
    return false;
  }
  uint64_t previous_end = MIMG_HEADER_SIZE + (uint64_t)count * MIMG_ENTRY_SIZE;
  uint32_t previous_kind = 0;
  for (uint32_t i = 0; i < count; i++) {
    const uint8_t *e = b + MIMG_HEADER_SIZE + (uint64_t)i * MIMG_ENTRY_SIZE;
    uint32_t kind = get32(e), align = get32(e + 8), compression = get32(e + 12);
    uint16_t flags = get16(e + 6);
    uint64_t off = get64(e + 16), size = get64(e + 24),
             unpacked = get64(e + 32);
    if (!kind || kind <= previous_kind ||
        flags & ~MONAD_IMAGE_SECTION_REQUIRED || align != 8 ||
        compression != 0 || size != unpacked || !size ||
        size > lim->max_section_size || size > MIMG_MAX_SECTION || off % 8 ||
        off < previous_end || !range(off, size, total)) {
      free(b);
      fail(error, MONAD_IMAGE_FORMAT, "invalid section table");
      return false;
    }
    uint8_t digest[32];
    hash(b + off, (size_t)size, digest);
    if (memcmp(digest, e + 40, 32)) {
      free(b);
      fail(error, MONAD_IMAGE_INTEGRITY, "section digest mismatch");
      return false;
    }
    if (kind > MONAD_IMAGE_PROVENANCE &&
        (flags & MONAD_IMAGE_SECTION_REQUIRED)) {
      free(b);
      fail(error, MONAD_IMAGE_UNSUPPORTED, "unknown required section");
      return false;
    }
    previous_kind = kind;
    previous_end = off + size;
  }
  if (previous_end != total) {
    free(b);
    fail(error, MONAD_IMAGE_FORMAT, "trailing or unaccounted bytes");
    return false;
  }
  if (info) {
    memset(info, 0, sizeof(*info));
    info->format_major = 1;
    info->section_count = count;
    info->epoch = get64(b + 48);
    info->feature_bits = get64(b + 56);
    memcpy(info->image_id, b + 64, 16);
    memcpy(info->parent_id, b + 80, 16);
  }
  *out = b;
  *out_size = (size_t)total;
  ok_error(error);
  return true;
}

bool monad_image_verify(const char *path, const MonadImageLimits *limits,
                        MonadImageInfo *info, MonadImageError *error) {
  if (!path) {
    fail(error, MONAD_IMAGE_INVALID_ARGUMENT, "null path");
    return false;
  }
  uint8_t *b = NULL;
  size_t n = 0;
  bool result = load(path, limits, &b, &n, info, error);
  free(b);
  return result;
}

bool monad_image_write(const char *path, const MonadImageOptions *o,
                       const MonadImageSection *s, size_t count,
                       MonadImageError *error) {
  if (!path || !*path || !o || !s || !count || count > MIMG_MAX_SECTIONS) {
    fail(error, MONAD_IMAGE_INVALID_ARGUMENT, "invalid write arguments");
    return false;
  }
  uint64_t offset = MIMG_HEADER_SIZE + (uint64_t)count * MIMG_ENTRY_SIZE;
  offset = (offset + 7) & ~UINT64_C(7);
  uint32_t prev = 0;
  for (size_t i = 0; i < count; i++) {
    if (!s[i].kind || s[i].kind <= prev || !s[i].schema_version ||
        s[i].flags & ~MONAD_IMAGE_SECTION_REQUIRED || !s[i].data ||
        !s[i].size || s[i].size > MIMG_MAX_SECTION ||
        offset > MIMG_MAX_FILE - s[i].size) {
      fail(error, MONAD_IMAGE_INVALID_ARGUMENT,
           "invalid or non-canonical sections");
      return false;
    }
    offset += s[i].size;
    if (i + 1 < count)
      offset = (offset + 7) & ~UINT64_C(7);
    prev = s[i].kind;
  }
  if (offset > MIMG_MAX_FILE || offset > SIZE_MAX) {
    fail(error, MONAD_IMAGE_LIMIT, "image too large");
    return false;
  }
  size_t total = (size_t)offset;
  uint8_t *b = calloc(1, total);
  if (!b) {
    fail(error, MONAD_IMAGE_IO, "allocation failed");
    return false;
  }
  memcpy(b, "MONADIMG", 8);
  put16(b + 8, 1);
  put16(b + 10, 0);
  put32(b + 12, MIMG_HEADER_SIZE);
  put32(b + 16, UINT32_C(0x01020304));
  put32(b + 24, (uint32_t)count);
  put32(b + 28, MIMG_ENTRY_SIZE);
  put64(b + 32, MIMG_HEADER_SIZE);
  put64(b + 40, total);
  put64(b + 48, o->epoch);
  put64(b + 56, o->feature_bits);
  memcpy(b + 64, o->image_id, 16);
  memcpy(b + 80, o->parent_id, 16);
  uint64_t at =
      (MIMG_HEADER_SIZE + (uint64_t)count * MIMG_ENTRY_SIZE + 7) & ~UINT64_C(7);
  for (size_t i = 0; i < count; i++) {
    uint8_t *e = b + MIMG_HEADER_SIZE + i * MIMG_ENTRY_SIZE;
    put32(e, s[i].kind);
    put16(e + 4, s[i].schema_version);
    put16(e + 6, s[i].flags);
    put32(e + 8, 8);
    put64(e + 16, at);
    put64(e + 24, s[i].size);
    put64(e + 32, s[i].size);
    memcpy(b + at, s[i].data, (size_t)s[i].size);
    hash(b + at, (size_t)s[i].size, e + 40);
    at += s[i].size;
    if (i + 1 < count)
      at = (at + 7) & ~UINT64_C(7);
  }
  hash(b, total, b + MIMG_ROOT_OFFSET);
  char tmp[4096];
  int written = snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", path, (long)getpid());
  if (written <= 0 || (size_t)written >= sizeof(tmp)) {
    free(b);
    fail(error, MONAD_IMAGE_LIMIT, "path too long");
    return false;
  }
  int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600);
  bool good = fd >= 0;
  size_t done = 0;
  while (good && done < total) {
    ssize_t n = write(fd, b + done, total - done);
    if (n <= 0)
      good = false;
    else
      done += (size_t)n;
  }
  if (good)
    good = fsync(fd) == 0;
  if (fd >= 0 && close(fd) != 0)
    good = false;
  free(b);
  MonadImageInfo check;
  if (good)
    good = monad_image_verify(tmp, NULL, &check, error);
  if (good)
    good = rename(tmp, path) == 0;
  if (good)
    good = sync_parent_directory(path);
  if (!good) {
    unlink(tmp);
    if (!error || error->code == MONAD_IMAGE_OK)
      fail(error, MONAD_IMAGE_IO, "atomic image publication failed");
    return false;
  }
  ok_error(error);
  return true;
}

bool monad_image_read_section(const char *path, uint32_t kind,
                              unsigned char **data, uint64_t *size,
                              MonadImageError *error) {
  if (!data || !size || !kind) {
    fail(error, MONAD_IMAGE_INVALID_ARGUMENT, "invalid read arguments");
    return false;
  }
  *data = NULL;
  *size = 0;
  uint8_t *b = NULL;
  size_t n = 0;
  if (!load(path, NULL, &b, &n, NULL, error))
    return false;
  uint32_t count = get32(b + 24);
  for (uint32_t i = 0; i < count; i++) {
    const uint8_t *e = b + MIMG_HEADER_SIZE + (uint64_t)i * MIMG_ENTRY_SIZE;
    if (get32(e) == kind) {
      uint64_t off = get64(e + 16), len = get64(e + 24);
      unsigned char *copy = malloc((size_t)len);
      if (!copy) {
        free(b);
        fail(error, MONAD_IMAGE_IO, "allocation failed");
        return false;
      }
      memcpy(copy, b + off, (size_t)len);
      free(b);
      *data = copy;
      *size = len;
      ok_error(error);
      return true;
    }
  }
  free(b);
  fail(error, MONAD_IMAGE_NOT_FOUND, "section not found");
  return false;
}
