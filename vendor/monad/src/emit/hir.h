/// hir.h — Monad HIR module, ownership, analysis and verified wire boundary
//// Public contract
#ifndef MONAD_EMIT_HIR_H
#define MONAD_EMIT_HIR_H

#include "ir.h"
#include "hir_ops.h"
#include "native.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Existing ir_* functions are the stable instruction-level ABI. HIR is the
 * authoritative PUBLIC vocabulary. See HIR.org for the migration policy. */
typedef ir_func_t hir_func_t;
typedef ir_inst_t hir_inst_t;
typedef ir_op_t hir_op_t;
typedef ir_effect_t hir_effect_t;
typedef ir_eval_result_t hir_eval_result_t;

typedef struct {
  char *name;                 /* owned, unique, nonempty */
  hir_func_t body;           /* deep-owned; always verified before insertion */
} hir_definition_t;

typedef struct {
  hir_definition_t *definitions;
  size_t count;
  size_t capacity;
  char *entry_name;          /* optional owned symbol from definitions */
} hir_module_t;

/* Constructors and mutations are failure-atomic: on failure the destination
 * remains unchanged. Add always deep-clones; caller retains input ownership. */
void hir_module_free(hir_module_t *module);
bool hir_module_add(hir_module_t *module, const char *name,
                    const hir_func_t *body, char *err, size_t err_len);
const hir_func_t *hir_module_find(const hir_module_t *module, const char *name);
bool hir_module_set_entry(hir_module_t *module, const char *name,
                          char *err, size_t err_len);
bool hir_module_verify(const hir_module_t *module, char *err, size_t err_len);
bool hir_module_clone(const hir_module_t *src, hir_module_t *dst,
                      char *err, size_t err_len);

/* Dense deterministic direct-call graph; edges[row * count + column].
 * Unknown/external calls are counted, never spuriously resolved by prefix. */
typedef struct {
  size_t count;
  unsigned char *edges;
  size_t unresolved_calls;
  size_t indirect_calls;
} hir_callgraph_t;
bool hir_callgraph_build(const hir_module_t *module, hir_callgraph_t *out,
                         char *err, size_t err_len);
void hir_callgraph_free(hir_callgraph_t *graph);
/* Returns reachable count; out_reachable must contain graph->count bytes. */
size_t hir_callgraph_reachable(const hir_callgraph_t *graph, size_t entry_index,
                               unsigned char *out_reachable);
/* Identifies strongly connected components, including mutually recursive
 * functions; IDs are stable for a fixed module insertion order. */
bool hir_callgraph_scc(const hir_callgraph_t *graph, size_t *components,
                       size_t *out_count);
bool hir_callgraph_write(FILE *out, const hir_module_t *module, bool json,
                          char *err, size_t err_len);

/* The module-level optimizer is an all-or-nothing transaction. Inlining sees
 * the original verified snapshot to prevent iteration-order dependencies.
 * The inliner registry is caller-owned per optimization invocation. PGO
 * profiles are thread-local; explicit contexts hold policy and oracle state. */
bool hir_module_optimize(hir_module_t *module, int opt_level,
                         char *err, size_t err_len);
/* Optimizes with an explicitly supplied, caller-owned isolated pass policy.
 * The inliner reads only a verified snapshot, never the currently mutating
 * module. Existing hir_module_optimize remains a compatible wrapper. */
bool hir_module_optimize_context(hir_module_t *module, int opt_level,
                                 ir_opt_context_t *ctx,
                                 char *err, size_t err_len);
/* Emit an ELF64/COFF/Mach-O x86-64 bundle through the existing Machine IR
 * and object pipeline, without changing the caller-owned module. */
bool hir_module_emit_object(const hir_module_t *module,
                            const native_target_info_t *target,
                            const char *object_path, char *err, size_t err_len);

/* MHIR v1: deterministic, endian-neutral, bounded multi-function envelope
 * containing legacy MDIR per-function payloads. On read, all functions are
 * independently reverified. No serialized proof-only metadata is trusted. */
bool hir_module_write(FILE *out, const hir_module_t *module,
                      char *err, size_t err_len);
bool hir_module_read(FILE *in, hir_module_t *empty_destination,
                     char *err, size_t err_len);
/* SHA-256 over canonical MHIR bytes; independent of insertion order. */
bool hir_module_digest(const hir_module_t *module, unsigned char out[32],
                       char *err, size_t err_len);

/* Cache keys bind canonical HIR, target and compiler policy. These are NOT
 * source-level proof certificates. */
typedef struct {
  const char *compiler_revision;
  const char *target_triple;
  const char *compile_options;
} hir_cache_policy_t;
bool hir_cache_key(const hir_module_t *module, const hir_cache_policy_t *policy,
                   unsigned char digest[32], char *err, size_t err_len);
/* Published cache records are validated by key, length and SHA-256. Saves
 * create a private temporary file and rename atomically on success. */
bool hir_cache_store(const char *path, const unsigned char key[32],
                     const void *artifact, size_t artifact_len,
                     char *err, size_t err_len);
bool hir_cache_load(const char *path, const unsigned char key[32],
                    void **artifact, size_t *artifact_len,
                    char *err, size_t err_len);

#endif
