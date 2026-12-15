#ifndef HIR_GRAPH_EMIT_H
#define HIR_GRAPH_EMIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "HIR/graph.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * HIR graph -> emitter IR bridge.
 *
 * Lowers the value subgraph reachable from a sealed, verified QTT Core function
 * into the general emitter form (src/emit ir_func_t): a CFG of scalar
 * instructions over typed value ids.  Protocol ports (CAPABILITY/LOAN/EFFECT/
 * RESUMPTION/PROOF, all HIR_GRAPH_PHASE_ERASED) carry no runtime representation
 * and are never lowered; the resulting emitter function is the executable
 * interpretation of the certified Core topology.
 *
 * The emitter layer stays self-contained: this header only forward-declares
 * the emitter function object as an opaque HIREmitFunction.  The functions
 * produced are plain emitter IR (src/emit/ir.h ir_func_t) and flow through the
 * normal trusted pipeline (ir_verify -> optimization -> machine lowering).
 */

typedef struct HIREmitFunction HIREmitFunction;
/* Matches HIRQttNativeArtifact in HIR/qtt_native.h. */
typedef struct HIRQttNativeArtifact HIRQttNativeArtifact;

typedef enum HIREmitCode {
  HIR_GRAPH_EMIT_OK = 0,
  HIR_GRAPH_EMIT_INVALID_ARGUMENT,
  HIR_GRAPH_EMIT_UNSUPPORTED_CORE,
  HIR_GRAPH_EMIT_MISSING_OPERAND,
  HIR_GRAPH_EMIT_IR_ERROR,
  HIR_GRAPH_EMIT_ALLOCATION_FAILURE,
  HIR_GRAPH_EMIT_VERIFICATION_FAILED
} HIREmitCode;

typedef struct HIREmitError {
  HIREmitCode code;
  HIRNodeId node;
  uint32_t port;
  char detail[192];
} HIREmitError;

/*
 * The sealed graph carries no literal payloads or global names; those live in
 * QTT/AST compiler-side state. These resolvers let the compiler recover them.
 * A constant resolver is REQUIRED when a lowered value depends on qtt.literal:
 * type identity is not constant data. The symbol resolver may be NULL; direct
 * globals then use the stable module/binder-derived symbol convention.
 */
typedef bool (*HIREmitConstantResolver)(void *ctx, HIRNodeId node,
                                        uint32_t port, HIRTypeId payload_type,
                                        int64_t *out_value);
typedef bool (*HIREmitSymbolResolver)(void *ctx, uint64_t module_id,
                                      uint64_t binder_id, char *symbol,
                                      size_t symbol_cap);

const char *hir_emit_code_name(HIREmitCode code);
size_t hir_format_emit_error(const HIREmitError *error, char *buffer,
                             size_t buffer_size);

/*
 * Lower `function_node` (a qtt.function in the graph root region) to emitter
 * IR.  On success *out_function is owned by the caller and released with
 * ir_func_free. Generic HIR graph verification and output IR verification are
 * mandatory inside the call. On failure *out_function is set to NULL and
 * `error` is populated when non-NULL.
 */
bool hir_emit_lower(const HIRGraph *graph, const HIRSchemaRegistry *registry,
                    HIRNodeId function_node,
                    HIREmitConstantResolver resolve_constant,
                    void *constant_ctx, HIREmitSymbolResolver resolve_symbol,
                    void *symbol_ctx, HIREmitFunction **out_function,
                    HIREmitError *error);

/* Convenience entry over a sealed QttNativeArtifact produced by the native
 * bridge (uses artifact->graph / registry / function_node). */
/* The artifact overload additionally replays the sealed QTT dialect verifier
 * before runtime erasure. Both functions are provided by Emit's
 * libmonad_emit.a; using this overload also requires the QTT native adapter at
 * final link. */
bool hir_emit_lower_artifact(const HIRQttNativeArtifact *artifact,
                             HIREmitConstantResolver resolve_constant,
                             void *constant_ctx,
                             HIREmitSymbolResolver resolve_symbol,
                             void *symbol_ctx, HIREmitFunction **out_function,
                             HIREmitError *error);

#ifdef __cplusplus
}
#endif

#endif /* HIR_GRAPH_EMIT_H */
