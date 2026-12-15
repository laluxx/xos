/// emit_internal.h — shared emit runtime utilities, contracts, and symbol vocabulary
//// Checked allocation, diagnostics, and symbol vocabulary
/*
 * MonadC emit-layer support infrastructure.
 *
 * General facilities every native backend needs: a growable text writer,
 * bounded error reporting, checked arithmetic, allocation helpers, and a
 * trace hook.
 *
 * Conventions for this directory (match src/emit/x86_64.c):
 *   - functions return bool and report through native_set_err();
 *   - plain malloc/calloc/realloc/free with overflow-checked growth;
 *   - output goes through native_writer_t, never raw stdio.
 */
#ifndef MONADC_EMIT_INTERNAL_H
#define MONADC_EMIT_INTERNAL_H

#include "ir.h"
#include "runtime_abi.h"
#include "machine.h"
#include "native.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Hostile-input allocation bounds, not language limits. */
#define NATIVE_MAX_SYMBOLS 16384u
#define NATIVE_MAX_RELOCS 262144u

static inline bool native_size_mul_ok(size_t count, size_t size, size_t *out) {
  if (size != 0 && count > SIZE_MAX / size)
    return false;
  if (out)
    *out = count * size;
  return true;
}

static inline void *native_malloc_array(size_t count, size_t size) {
  size_t bytes = 0;
  if (!native_size_mul_ok(count, size, &bytes))
    return NULL;
  return malloc(bytes ? bytes : 1);
}

static inline void *native_calloc_array(size_t count, size_t size) {
  size_t bytes = 0;
  if (!native_size_mul_ok(count, size, &bytes))
    return NULL;
  return calloc(bytes ? bytes : 1, 1);
}

static inline void *native_realloc_array(void *ptr, size_t count, size_t size) {
  size_t bytes = 0;
  if (!native_size_mul_ok(count, size, &bytes))
    return NULL;
  return realloc(ptr, bytes ? bytes : 1);
}

typedef struct native_writer_t {
  char *data;
  size_t len;
  size_t cap;
} native_writer_t;

bool native_put(native_writer_t *w, const char *s);
bool native_printf(native_writer_t *w, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
bool native_writer_reserve(native_writer_t *w, size_t extra);
void native_writer_free(native_writer_t *w);

void native_set_err(char *err, size_t err_len, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#define NATIVE_UNKNOWN_ERR "unsupported or unknown operation shape"
#define NATIVE_OOM "native IR VM: out of memory"
#define NATIVE_LOAD_OOM "native IR load: out of memory"

/* Typed-buffer magic header for interned literal arrays ('MGFUTBN'
 * little-endian), from the upstream runtime support layer. */
#define NATIVE_TBUF_MAGIC UINT64_C(0x4d4f4e4144544246) /* "MONADTBF" */

/* Literal-array element for the arraytab pool (see strtab.c). */
typedef struct native_array_elem_t {
  int64_t value;
  int64_t tag;
  const char *str;
  size_t str_len;
} native_array_elem_t;

/* Standard FNV-1a 64-bit (note: link_state.c's checksum variant uses a
 * truncated basis constant; this one is the interoperable standard). */
static inline uint64_t native_hash64(const void *data, size_t len) {
  const unsigned char *p = (const unsigned char *)data;
  uint64_t h = UINT64_C(14695981039346656037);
  for (size_t i = 0; i < len; ++i) {
    h ^= p[i];
    h *= UINT64_C(1099511628211);
  }
  return h;
}

static inline uint64_t native_hash64_cstr(const char *s) {
  return native_hash64(s, s ? strlen(s) : 0);
}

/* Oracle entries (oracle.c): differential VM-vs-native result checking
 * and the seeded IR program fuzzer. */
bool native_result_oracle_for_ir(ir_func_t *rt_main,
                                 const native_target_request_t *req,
                                 const char *cc, char *err, size_t err_len);
bool native_oracle_fuzz(const native_target_request_t *req, const char *cc,
                        int count, char *err, size_t err_len);

/* Text emitter entry (x86_64.c) — the IR -> x86-64 assembly path. */
bool native_x86_64_emit_ir(native_writer_t *w, const native_target_info_t *target,
                           const ir_func_t *ir, const char *func_name,
                           bool tag_return, char *err, size_t err_len);

/* Literal-pool assembly appendix (strtab.c): materializes interned
 * string/const/array pools as .data definitions before code. */
bool native_strtab_append_asm(native_writer_t *w, char *err, size_t err_len);
bool native_arraytab_append_asm(native_writer_t *w, char *err, size_t err_len);

/* Encode-outcome telemetry. Every counter and its accessors live in
 * emit_stats.c; encoders record, tooling reads. */
void native_mach_encode_stats(unsigned long long *mach_ok,
                              unsigned long long *ir_fallback);
void native_mach_encode_fallback_detail(char *out, size_t out_len);
void native_mach_note_encode(bool machine, const char *symbol,
                             const char *reason);
void native_mach_div_record(bool magic);
void native_mach_div_stats(unsigned long long *magic,
                           unsigned long long *idiv);
void native_mach_regalloc_record(size_t segments, size_t colored,
                                 size_t spilled, size_t reloads,
                                 size_t peak_live);
void native_mach_regalloc_stats(unsigned long long *segments,
                                unsigned long long *colored,
                                unsigned long long *spilled,
                                unsigned long long *reloads,
                                unsigned long long *peak_live);
void native_mach_fpr_record(size_t segments, size_t colored, size_t spilled,
                            size_t reloads, size_t peak_live);
void native_mach_fpr_stats(unsigned long long *segments,
                           unsigned long long *colored,
                           unsigned long long *spilled,
                           unsigned long long *reloads,
                           unsigned long long *peak_live);
void native_mach_vector_record(size_t segments, size_t colored, size_t spilled,
                               size_t reloads, size_t peak_live);
void native_mach_vector_stats(unsigned long long *segments,
                              unsigned long long *colored,
                              unsigned long long *spilled,
                              unsigned long long *reloads,
                              unsigned long long *peak_live);
extern unsigned long long native_stat_mach_ok;
extern unsigned long long native_stat_ir_fallback;

/* Emitted-symbol naming vocabulary.
 *
 * Lowering mints three symbol families and every writer must agree on them:
 *   NATIVE_SYM_FN_PREFIX  - functions this compiler generates
 *   NATIVE_SYM_LIT_PREFIX - interned literal payloads (strtab.c)
 *   MONAD_RUNTIME_SYMBOL_PREFIX - external C runtime symbols pass through
 *                           untouched so its ABI stays linker-visible
 * Centralizing them here keeps producers (strtab, lowering) and consumers
 * (object writers, textual emitters) from drifting apart. */
#define NATIVE_SYM_FN_PREFIX "mdfn_"
#define NATIVE_SYM_LIT_PREFIX "mdlit_"
#define NATIVE_SYM_ARRAY_PREFIX ".Lmonad.arr."
#define NATIVE_SYM_PREFIX_LEN(p) (sizeof(p) - 1u)
/* printf format for "<target prefix><fn prefix><name>" (target prefix may be
 * empty on ELF, "_" on Mach-O). */
#define NATIVE_FMT_FN "%s" NATIVE_SYM_FN_PREFIX "%s"

/* True when s starts with prefix. Length-free: never use plain strncmp with a
 * hardcoded count, which silently truncates when the prefix changes. */
static inline bool native_sym_has_prefix(const char *s, const char *prefix) {
  if (!s || !prefix || !prefix[0])
    return false;
  /* `prefix` is a pointer here: sizeof(prefix) would measure the pointer, not
   * the string. Keep the literal-only NATIVE_SYM_PREFIX_LEN macro for places
   * that need a compile-time constant, and use strlen at this generic API. */
  size_t n = strlen(prefix);
  return strncmp(s, prefix, n) == 0;
}

/* Trace hook: replace the frontend's trace facility with a env-var check
 * so the emit layer stays self-contained. Enable globally with MONAD_EMIT_TRACE=1. */
bool trace_enabled(const char *channel);

#endif
