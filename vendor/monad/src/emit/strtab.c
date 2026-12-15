/// strtab.c — interned strings, constants, globals, and literal-array symbols
//// Implementation
/* Interned string/const/array pools with open-addressing hashing — the
 * symbol/literal substrate for object emission. */
/*
 * Native string table: interned-symbol storage for ELF/Mach-O object
 * files, mapping symbol names to section-relative offsets.
 */
#include "emit_internal.h"
#include "objbuf.h"

#include "../compiler_diagnostic.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * Session-local C-string pool for the pure native path. Strings are interned
 * during IR lower as STR_SYMBOL_TEMPLATE symbols and emitted into the code blob
 * after functions so LEA/PC32 can resolve them without a separate .rodata
 * section. Each symbol points at the bytes, preceded by the standard 16-byte
 * runtime string header.  This keeps the same address usable by C-string
 * helpers and by runtime diagnostics/type inspection.
 *
 * Lookup is indexed by an open-addressing hash table keyed on (len, hash) so a
 * dedup hit is O(1) average instead of a linear scan over all prior entries.
 */

enum { STRTAB_NAME = 32 };

typedef struct {
  char name[STRTAB_NAME];
  char *bytes;
  size_t len;
} strtab_ent_t;

static strtab_ent_t *strtab_state;
static size_t strtab_len;
static size_t strtab_cap;
static uint32_t *strtab_hash;
static size_t strtab_hash_cap;

static inline size_t strtab_slot(size_t len, uint64_t hash) {
  return (size_t)((hash ^ ((uint64_t)len * 0x9E3779B97F4A7C15ULL)) &
                  (strtab_hash_cap - 1u));
}

static bool strtab_reserve(size_t want) {
  if (want <= strtab_cap)
    return true;
  size_t cap = strtab_cap ? strtab_cap : 64;
  while (cap < want) {
    if (cap > SIZE_MAX / 2)
      return false;
    cap *= 2;
  }
  strtab_ent_t *entries =
      native_realloc_array(strtab_state, cap, sizeof(*entries));
  if (!entries)
    return false;
  strtab_state = entries;
  strtab_cap = cap;
  return true;
}

static bool strtab_rehash(size_t want_cap) {
  if (strtab_hash && want_cap <= SIZE_MAX / 2u &&
      strtab_hash_cap >= want_cap * 2u)
    return true;
  size_t cap = strtab_hash_cap ? strtab_hash_cap : 128;
  while (cap < want_cap * 2u) {
    if (cap > SIZE_MAX / 2)
      return false;
    cap *= 2;
  }
  uint32_t *hash = native_calloc_array(cap, sizeof(*hash));
  if (!hash)
    return false;
  for (size_t i = 0; i < strtab_len; ++i) {
    uint64_t h = native_hash64(strtab_state[i].bytes, strtab_state[i].len);
    size_t slot =
        (size_t)((h ^ ((uint64_t)strtab_state[i].len * 0x9E3779B97F4A7C15ULL)) &
                 (cap - 1u));
    while (hash[slot])
      slot = (slot + 1u) & (cap - 1u);
    hash[slot] = (uint32_t)(i + 1u);
  }
  free(strtab_hash);
  strtab_hash = hash;
  strtab_hash_cap = cap;
  return true;
}

void native_strtab_clear(void) {
  for (size_t i = 0; i < strtab_len; ++i) {
    free(strtab_state[i].bytes);
    strtab_state[i].bytes = NULL;
    strtab_state[i].len = 0;
    strtab_state[i].name[0] = '\0';
  }
  free(strtab_state);
  free(strtab_hash);
  strtab_state = NULL;
  strtab_hash = NULL;
  strtab_len = 0;
  strtab_cap = 0;
  strtab_hash_cap = 0;
}

const char *native_strtab_intern(const char *s, size_t len, char *name_out,
                                 size_t name_cap) {
  if (!s)
    s = "";
  if (len == (size_t)-1)
    len = strlen(s);
  if (len == SIZE_MAX || !strtab_rehash(strtab_len + 1u) ||
      !strtab_reserve(strtab_len + 1u))
    return NULL;
  uint64_t hash = native_hash64(s, len);
  size_t mask = strtab_hash_cap - 1u;
  size_t idx = strtab_slot(len, hash);
  for (;;) {
    uint32_t existing = strtab_hash[idx];
    if (existing == 0)
      break;
    const strtab_ent_t *e = &strtab_state[existing - 1u];
    if (e->len == len && memcmp(e->bytes, s, len) == 0) {
      if (name_out && name_cap)
        snprintf(name_out, name_cap, "%s", e->name);
      return e->name;
    }
    idx = (idx + 1u) & mask;
  }
  char *copy = (char *)malloc(len + 1u);
  if (!copy)
    return NULL;
  memcpy(copy, s, len);
  copy[len] = '\0';
  strtab_ent_t *e = &strtab_state[strtab_len];
  snprintf(e->name, sizeof(e->name), NATIVE_SYM_LIT_PREFIX "%zu", strtab_len);
  e->bytes = copy;
  e->len = len;
  strtab_hash[idx] = (uint32_t)(strtab_len + 1u);
  strtab_len++;
  if (name_out && name_cap)
    snprintf(name_out, name_cap, "%s", e->name);
  return e->name;
}

const char *native_strtab_get(const char *name, size_t *len_out) {
  if (!name || !name[0])
    return NULL;
  for (size_t i = 0; i < strtab_len; ++i) {
    if (strcmp(strtab_state[i].name, name) == 0) {
      if (len_out)
        *len_out = strtab_state[i].len;
      return strtab_state[i].bytes;
    }
  }
  return NULL;
}

bool native_strtab_append_defs(obj_buf_t *code, x64_obj_symbol_def_t *defs,
                               size_t *def_count, char *err, size_t err_len) {
  if (!code || !defs || !def_count)
    return false;
  for (size_t i = 0; i < strtab_len; ++i) {
    if (x64_obj_def_index(defs, *def_count, strtab_state[i].name) >= 0)
      continue;
    if (*def_count >= NATIVE_MAX_DEFS) {
      native_set_err(err, err_len, "native strtab: too many symbols");
      return false;
    }
    /*
     * 8-byte align for clean LEA targets and 8-byte aligned pointer tagging.
     */
    while (code->len & 7u) {
      if (!obj_u8(code, 0)) {
        native_set_err(err, err_len, "native strtab: out of memory");
        return false;
      }
    }
    if (!obj_u64(code, (uint64_t)(strtab_state[i].len * 2u + 1u)) ||
        !obj_u64(code, 121u)) {
      native_set_err(err, err_len, "native strtab: out of memory");
      return false;
    }
    size_t off = code->len;
    if (!obj_emit(code, strtab_state[i].bytes, strtab_state[i].len + 1)) {
      native_set_err(err, err_len, "native strtab: out of memory");
      return false;
    }
    snprintf(defs[*def_count].name, sizeof(defs[*def_count].name), "%s",
             strtab_state[i].name);
    defs[*def_count].off = off;
    defs[*def_count].size = strtab_state[i].len + 1;
    defs[*def_count].is_data = true;
    (*def_count)++;
  }
  return true;
}

/*
 * Session-local pool of foldable top-level `def` constants referenced as
 * object symbols. The table grows geometrically; the name width remains a
 * symbol-format sanity bound.
 */
enum { CONSTTAB_NAME = 256 };

typedef struct {
  char name[CONSTTAB_NAME];
  int64_t value;
} consttab_ent_t;

static consttab_ent_t *consttab_state;
static size_t consttab_len;
static size_t consttab_cap;

static bool consttab_reserve(size_t want) {
  if (want <= consttab_cap)
    return true;
  size_t cap = consttab_cap ? consttab_cap : 64;
  while (cap < want) {
    if (cap > SIZE_MAX / 2)
      return false;
    cap *= 2;
  }
  consttab_ent_t *entries =
      native_realloc_array(consttab_state, cap, sizeof(*entries));
  if (!entries)
    return false;
  consttab_state = entries;
  consttab_cap = cap;
  return true;
}

void native_consttab_clear(void) {
  free(consttab_state);
  consttab_state = NULL;
  consttab_len = 0;
  consttab_cap = 0;
}

bool native_consttab_add(const char *name, int64_t value) {
  if (!name || !name[0])
    return false;
  if (strlen(name) >= CONSTTAB_NAME) {
    char message[512];
    snprintf(message, sizeof(message), "symbol name exceeds %u bytes: %s",
             CONSTTAB_NAME - 1u, name);
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_NATIVE_SYMBOL_NAME_TOO_LONG,
                        NULL, 0, 0, 0, 0, message);
    return false;
  }
  for (size_t i = 0; i < consttab_len; ++i) {
    if (strcmp(consttab_state[i].name, name) == 0)
      return true; /* already registered — keep first value */
  }
  if (!consttab_reserve(consttab_len + 1u))
    return false;
  snprintf(consttab_state[consttab_len].name,
           sizeof(consttab_state[consttab_len].name), "%s", name);
  consttab_state[consttab_len].value = value;
  consttab_len++;
  return true;
}

bool native_consttab_has(const char *name) {
  if (!name)
    return false;
  for (size_t i = 0; i < consttab_len; ++i)
    if (strcmp(consttab_state[i].name, name) == 0)
      return true;
  return false;
}
bool native_consttab_get(const char *name, int64_t *value) {
  if (!name || !value)
    return false;
  for (size_t i = 0; i < consttab_len; ++i) {
    if (strcmp(consttab_state[i].name, name) == 0) {
      *value = consttab_state[i].value;
      return true;
    }
  }
  return false;
}

bool native_consttab_get_tail(const char *name, int64_t *value) {
  if (!name || !*name || !value)
    return false;
  const consttab_ent_t *match = NULL;
  size_t name_len = strlen(name);
  for (size_t i = 0; i < consttab_len; ++i) {
    const char *candidate = consttab_state[i].name;
    size_t candidate_len = strlen(candidate);
    if (candidate_len < name_len ||
        strcmp(candidate + candidate_len - name_len, name) != 0 ||
        (candidate_len > name_len &&
         candidate[candidate_len - name_len - 1] != '.'))
      continue;
    if (match && match->value != consttab_state[i].value)
      return false;
    match = &consttab_state[i];
  }
  if (!match)
    return false;
  *value = match->value;
  return true;
}

bool native_consttab_append_defs(obj_buf_t *code, x64_obj_symbol_def_t *defs,
                                 size_t *def_count, char *err, size_t err_len) {
  if (!code || !defs || !def_count)
    return false;
  for (size_t i = 0; i < consttab_len; ++i) {
    if (x64_obj_def_index(defs, *def_count, consttab_state[i].name) >= 0)
      continue;
    if (*def_count >= NATIVE_MAX_DEFS) {
      native_set_err(err, err_len, "native consttab: too many symbols");
      return false;
    }
    /*
     * 8-byte align for clean .data values.
     */
    while (code->len & 7u) {
      if (!obj_u8(code, 0)) {
        native_set_err(err, err_len, "native consttab: out of memory");
        return false;
      }
    }
    size_t off = code->len;
    uint64_t raw = (uint64_t)consttab_state[i].value;
    for (int b = 0; b < 8; ++b) {
      unsigned char byte = (unsigned char)((raw >> (b * 8)) & 0xff);
      if (!obj_u8(code, byte)) {
        native_set_err(err, err_len, "native consttab: out of memory");
        return false;
      }
    }
    snprintf(defs[*def_count].name, sizeof(defs[*def_count].name), "%s",
             consttab_state[i].name);
    defs[*def_count].off = off;
    defs[*def_count].size = 8;
    defs[*def_count].is_data = true;
    (*def_count)++;
  }
  return true;
}

typedef struct {
  char name[CONSTTAB_NAME];
} globaltab_ent_t;

static globaltab_ent_t *globaltab_state;
static size_t globaltab_len;
static size_t globaltab_cap;

void native_globaltab_clear(void) {
  free(globaltab_state);
  globaltab_state = NULL;
  globaltab_len = 0;
  globaltab_cap = 0;
}

bool native_globaltab_add(const char *name) {
  if (!name || !name[0] || strlen(name) >= CONSTTAB_NAME)
    return false;
  for (size_t i = 0; i < globaltab_len; ++i)
    if (strcmp(globaltab_state[i].name, name) == 0)
      return true;
  if (globaltab_len == globaltab_cap) {
    size_t cap = globaltab_cap ? globaltab_cap * 2u : 64u;
    if (cap < globaltab_cap)
      return false;
    globaltab_ent_t *entries =
        native_realloc_array(globaltab_state, cap, sizeof(*entries));
    if (!entries)
      return false;
    globaltab_state = entries;
    globaltab_cap = cap;
  }
  snprintf(globaltab_state[globaltab_len].name,
           sizeof(globaltab_state[globaltab_len].name), "%s", name);
  ++globaltab_len;
  return true;
}

const char *native_globaltab_name(const char *name) {
  if (!name)
    return NULL;
  for (size_t i = 0; i < globaltab_len; ++i)
    if (strcmp(globaltab_state[i].name, name) == 0)
      return globaltab_state[i].name;
  return NULL;
}
const char *native_globaltab_name_tail(const char *name) {
  if (!name || !*name)
    return NULL;
  const char *match = NULL;
  for (size_t i = 0; i < globaltab_len; ++i) {
    const char *dot = strrchr(globaltab_state[i].name, '.');
    const char *tail = dot ? dot + 1 : globaltab_state[i].name;
    if (strcmp(tail, name) != 0)
      continue;
    if (!match)
      match = globaltab_state[i].name;
  }
  return match;
}

bool native_globaltab_has(const char *name) {
  return native_globaltab_name(name) != NULL;
}
bool native_globaltab_append_defs(obj_buf_t *code, x64_obj_symbol_def_t *defs,
                                  size_t *def_count, char *err,
                                  size_t err_len) {
  if (!code || !defs || !def_count)
    return false;
  for (size_t i = 0; i < globaltab_len; ++i) {
    /*
     * A symbol may also have been discovered as a foldable top-level value.
     * Emit exactly one definition: strict system linkers reject duplicate
     * globals even when both definitions come from the same object.
     */
    if (x64_obj_def_index(defs, *def_count, globaltab_state[i].name) >= 0)
      continue;
    if (*def_count >= NATIVE_MAX_DEFS) {
      native_set_err(err, err_len, "native globaltab: too many symbols");
      return false;
    }
    while (code->len & 7u)
      if (!obj_u8(code, 0))
        return native_set_err(err, err_len, "native globaltab: out of memory"),
               false;
    size_t off = code->len;
    for (int b = 0; b < 8; ++b)
      if (!obj_u8(code, 0))
        return native_set_err(err, err_len, "native globaltab: out of memory"),
               false;
    snprintf(defs[*def_count].name, sizeof(defs[*def_count].name), "%s",
             globaltab_state[i].name);
    defs[*def_count].off = off;
    defs[*def_count].size = 8;
    defs[*def_count].is_data = true;
    ++*def_count;
  }
  return true;
}

/*
 * Session-local pool of constant arrays (list literals with all-constant
 * elements). IR_E_LIST lowering interns the element values here and emits a
 * IR_ADDR_SYMBOL to the generated .Lmonad.arr.N symbol; the object emitters
 * write a 24-byte tbuf header followed by count * stride bytes of .data.
 */
enum { ARRAYTAB_NAME = 32, ARRAYTAB_MAX_ELEMS = 65536 };
typedef struct {
  char name[ARRAYTAB_NAME];
  native_array_elem_t *values;
  char **strings;
  size_t count;
  size_t stride;
  void *data_ptr;
} arraytab_ent_t;

static arraytab_ent_t *arraytab_state;
static size_t arraytab_len;
static size_t arraytab_cap;

static bool arraytab_reserve(size_t want) {
  if (want <= arraytab_cap)
    return true;
  size_t cap = arraytab_cap ? arraytab_cap : 32;
  while (cap < want) {
    if (cap > SIZE_MAX / 2)
      return false;
    cap *= 2;
  }
  arraytab_ent_t *entries =
      native_realloc_array(arraytab_state, cap, sizeof(*entries));
  if (!entries)
    return false;
  memset(entries + arraytab_cap, 0, (cap - arraytab_cap) * sizeof(*entries));
  arraytab_state = entries;
  arraytab_cap = cap;
  return true;
}

void native_arraytab_clear(void) {
  for (size_t i = 0; i < arraytab_len; ++i) {
    for (size_t k = 0; k < arraytab_state[i].count; ++k)
      free(arraytab_state[i].strings[k]);
    free(arraytab_state[i].strings);
    free(arraytab_state[i].values);
    free(arraytab_state[i].data_ptr);
  }
  free(arraytab_state);
  arraytab_state = NULL;
  arraytab_len = 0;
  arraytab_cap = 0;
}

const char *native_arraytab_intern(const native_array_elem_t *v, size_t n,
                                   size_t stride, char *out, size_t cap) {
  if (!v || !n || n > ARRAYTAB_MAX_ELEMS || (stride != 8 && stride != 24))
    return NULL;
  for (size_t i = 0; i < arraytab_len; ++i) {
    bool equal =
        arraytab_state[i].count == n && arraytab_state[i].stride == stride;
    for (size_t k = 0; equal && k < n; ++k) {
      equal = arraytab_state[i].values[k].value == v[k].value &&
              arraytab_state[i].values[k].tag == v[k].tag &&
              arraytab_state[i].values[k].str_len == v[k].str_len;
      if (equal && v[k].str_len)
        equal =
            memcmp(arraytab_state[i].strings[k], v[k].str, v[k].str_len) == 0;
    }
    if (equal) {
      if (out && cap)
        snprintf(out, cap, "%s", arraytab_state[i].name);
      return arraytab_state[i].name;
    }
  }
  if (!arraytab_reserve(arraytab_len + 1u))
    return NULL;
  arraytab_ent_t *e = &arraytab_state[arraytab_len];
  e->values = calloc(n, sizeof(*e->values));
  e->strings = calloc(n, sizeof(*e->strings));
  if (!e->values || !e->strings) {
    free(e->strings);
    free(e->values);
    memset(e, 0, sizeof(*e));
    return NULL;
  }
  memcpy(e->values, v, n * sizeof(*e->values));
  snprintf(e->name, sizeof(e->name), NATIVE_SYM_ARRAY_PREFIX "%zu",
           arraytab_len);
  e->count = n;
  e->stride = stride;
  for (size_t k = 0; k < n; ++k) {
    if (!v[k].str)
      continue;
    if (v[k].str_len == SIZE_MAX) {
      for (size_t j = 0; j < k; ++j)
        free(e->strings[j]);
      free(e->strings);
      free(e->values);
      memset(e, 0, sizeof(*e));
      return NULL;
    }
    e->strings[k] = malloc(v[k].str_len + 1);
    if (!e->strings[k]) {
      for (size_t j = 0; j < k; ++j)
        free(e->strings[j]);
      free(e->strings);
      free(e->values);
      memset(e, 0, sizeof(*e));
      return NULL;
    }
    memcpy(e->strings[k], v[k].str, v[k].str_len);
    e->strings[k][v[k].str_len] = '\0';
    e->values[k].str = e->strings[k];
  }
  ++arraytab_len;
  if (out && cap)
    snprintf(out, cap, "%s", e->name);
  return e->name;
}

bool native_arraytab_get(const char *name,
                         const native_array_elem_t **elems_out,
                         size_t *count_out, size_t *stride_out) {
  if (!name)
    return false;
  for (size_t i = 0; i < arraytab_len; ++i) {
    if (strcmp(arraytab_state[i].name, name) == 0) {
      if (elems_out)
        *elems_out = arraytab_state[i].values;
      if (count_out)
        *count_out = arraytab_state[i].count;
      if (stride_out)
        *stride_out = arraytab_state[i].stride;
      return true;
    }
  }
  return false;
}

void *native_arraytab_data(const char *name) {
  if (!name)
    return NULL;
  for (size_t i = 0; i < arraytab_len; ++i) {
    if (strcmp(arraytab_state[i].name, name) == 0) {
      arraytab_ent_t *e = &arraytab_state[i];
      if (!e->data_ptr) {
        size_t total = 32 + e->count * e->stride;
        uint8_t *raw = calloc(1, total);
        if (!raw)
          return NULL;
        int64_t *hdr = (int64_t *)raw;
        hdr[0] = (int64_t)NATIVE_TBUF_MAGIC;
        hdr[1] = (int64_t)e->count;
        hdr[2] = (int64_t)e->stride;
        hdr[3] = (int64_t)e->count;
        uint8_t *data = raw + 32;
        for (size_t k = 0; k < e->count; ++k) {
          if (e->stride == 8) {
            ((int64_t *)data)[k] = e->values[k].value;
          } else if (e->stride == 24) {
            int64_t *slot = (int64_t *)(data + k * 24);
            slot[0] = e->values[k].value;
            slot[1] = 0;
            slot[2] = e->values[k].tag;
          }
        }
        e->data_ptr = raw;
      }
      return (void *)((uintptr_t)e->data_ptr + 32);
    }
  }
  return NULL;
}

bool native_arraytab_append_defs(obj_buf_t *code, x64_obj_symbol_def_t *defs,
                                 size_t *def_count, char *err, size_t err_len) {
  if (!code || !defs || !def_count)
    return false;
  for (size_t i = 0; i < arraytab_len; ++i) {
    arraytab_ent_t *e = &arraytab_state[i];
    if (*def_count >= NATIVE_MAX_DEFS) {
      native_set_err(err, err_len, "native arraytab: too many symbols");
      return false;
    }
    while (code->len & 7u)
      if (!obj_u8(code, 0))
        goto oom;
    uint64_t magic = NATIVE_TBUF_MAGIC;
    for (int b = 0; b < 8; ++b)
      if (!obj_u8(code, (unsigned char)((magic >> (b * 8)) & 255)))
        goto oom;
    for (int b = 0; b < 8; ++b)
      if (!obj_u8(code, (unsigned char)(((uint64_t)e->count >> (b * 8)) & 255)))
        goto oom;
    for (int b = 0; b < 8; ++b)
      if (!obj_u8(code,
                  (unsigned char)(((uint64_t)e->stride >> (b * 8)) & 255)))
        goto oom;
    for (int b = 0; b < 8; ++b)
      if (!obj_u8(code, (unsigned char)(((uint64_t)e->count >> (b * 8)) & 255)))
        goto oom;

    size_t off = code->len;
    size_t string_base = e->count * e->stride;
    size_t string_cursor = 0;
    for (size_t k = 0; k < e->count; ++k) {
      int64_t words[3] = {e->values[k].value, 0, e->values[k].tag};
      if (e->stride == 24 && e->values[k].str) {
        words[0] = (int64_t)(string_base + string_cursor - k * 24);
        words[1] = (int64_t)e->values[k].str_len;
        words[2] = 121;
      }
      for (size_t word = 0; word < e->stride / 8; ++word) {
        uint64_t raw = (uint64_t)words[word];
        for (int b = 0; b < 8; ++b)
          if (!obj_u8(code, (unsigned char)((raw >> (b * 8)) & 255)))
            goto oom;
      }
      if (e->stride == 24 && e->values[k].str)
        string_cursor += e->values[k].str_len + 1;
    }
    if (e->stride == 24) {
      for (size_t k = 0; k < e->count; ++k) {
        if (e->values[k].str &&
            !obj_emit(code, e->strings[k], e->values[k].str_len + 1))
          goto oom;
      }
    }
    snprintf(defs[*def_count].name, sizeof(defs[*def_count].name), "%s",
             e->name);
    defs[*def_count].off = off;
    defs[*def_count].size = code->len - off;
    defs[*def_count].is_data = true;
    ++(*def_count);
  }
  return true;

oom:
  native_set_err(err, err_len, "native arraytab: out of memory");
  return false;
}

bool native_strtab_append_asm(native_writer_t *w, char *err, size_t err_len) {
  if (!w)
    return false;
  if (!native_put(w, "\t.section\t.rodata\n\t.p2align\t2\n"))
    return false;
  for (size_t i = 0; i < strtab_len; ++i) {
    if (!native_printf(w, "\t.globl\t%s\n%s:\n", strtab_state[i].name,
                       strtab_state[i].name))
      return false;
    for (size_t j = 0; j < strtab_state[i].len + 1; ++j)
      if (!native_printf(w, "\t.byte\t%u\n",
                         (unsigned char)strtab_state[i].bytes[j]))
        return false;
  }
  if (!native_put(w, "\t.text\n"))
    return false;
  (void)err;
  (void)err_len;
  return true;
}

bool native_arraytab_append_asm(native_writer_t *w, char *err, size_t err_len) {
  if (!w)
    return false;
  /*
   * List literals live in this pool, and Monad lists are mutable
   * (`msg[1] = 7` mutates in place).  The pool must therefore land in a
   * writable section; .rodata made any element store fault at runtime.
   */
  if (!native_put(w, "\t.section\t.data\n\t.p2align\t3\n"))
    return false;
  for (size_t i = 0; i < arraytab_len; ++i) {
    arraytab_ent_t *e = &arraytab_state[i];
    if (!native_printf(w,
                       "\t.quad\t%" PRIu64
                       "\n\t.quad\t%zu\n\t.quad\t%zu\n\t.quad\t%zu\n%s:\n",
                       (uint64_t)NATIVE_TBUF_MAGIC, e->count, e->stride,
                       e->count, e->name))
      return false;
    size_t so = e->count * e->stride;
    size_t sc = 0;
    for (size_t k = 0; k < e->count; ++k) {
      int64_t words[3] = {e->values[k].value, 0, 0};
      if (e->stride == 24) {
        if (e->values[k].str) {
          words[0] = (int64_t)(so + sc - k * 24);
          words[1] = (int64_t)e->values[k].str_len;
          words[2] = 121;
        } else {
          words[2] = 3;
        }
      }
      for (size_t word = 0; word < e->stride / 8; ++word)
        if (!native_printf(w, "\t.quad\t%" PRId64 "\n", words[word]))
          return false;
      if (e->stride == 24 && e->values[k].str)
        sc += e->values[k].str_len + 1;
    }
    if (e->stride == 24) {
      for (size_t k = 0; k < e->count; ++k) {
        if (!e->values[k].str)
          continue;
        for (size_t j = 0; j < e->values[k].str_len + 1; ++j)
          if (!native_printf(w, "\t.byte\t%u\n",
                             (unsigned char)e->strings[k][j]))
            return false;
      }
    }
  }
  if (!native_put(w, "\t.text\n"))
    return false;
  (void)err;
  (void)err_len;
  return true;
}
/*
 * Shared relocation-symbol naming. Lowering emits pooled literals as local
 * object symbols (for example pooled mdlit_0); they already name a
 * definition in this object and must not pass through the function-name
 * formatter. Everything else is a callable symbol and gets the target's
 * function prefix.
 */
bool obj_reloc_symbol(char *out, size_t out_len, const char *prefix,
                      const char *symbol) {
  if (!out || out_len == 0 || !symbol || !symbol[0])
    return false;
  if (symbol[0] == '.' ||
      native_sym_has_prefix(symbol, NATIVE_SYM_LIT_PREFIX)) {
    int n = snprintf(out, out_len, "%s", symbol);
    return n > 0 && (size_t)n < out_len;
  }
  if (native_globaltab_has(symbol) || native_consttab_has(symbol) ||
      native_sym_has_prefix(symbol, NATIVE_SYM_FN_PREFIX) ||
      native_sym_has_prefix(symbol, MONAD_RUNTIME_SYMBOL_PREFIX)) {
    int n = snprintf(out, out_len, "%s", symbol);
    return n > 0 && (size_t)n < out_len;
  }
  int n = snprintf(out, out_len, NATIVE_FMT_FN, prefix ? prefix : "", symbol);
  return n > 0 && (size_t)n < out_len;
}
