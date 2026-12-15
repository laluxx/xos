/// hir_graph_emit_artifact.c — QTT authorization before runtime projection
//// Verified artifact entry point
#include "HIR/emit.h"
#include "HIR/qtt_native.h"

#include <stdio.h>
#include <string.h>

/* This unit is deliberately separate from the generic lowering adapter.
 * Standalone HIR graph lowering only links the generic kernel; lowering a QTT
 * artifact requires the native dialect verifier and must never substitute
 * generic graph validity for QTT resource/effect/protocol authority. */
bool hir_emit_lower_artifact(const HIRQttNativeArtifact *artifact,
                             HIREmitConstantResolver resolve_constant,
                             void *constant_ctx,
                             HIREmitSymbolResolver resolve_symbol,
                             void *symbol_ctx, HIREmitFunction **out_function,
                             HIREmitError *error) {
  if (out_function)
    *out_function = NULL;
  if (!artifact || !out_function) {
    if (error) {
      *error = (HIREmitError){.code = HIR_GRAPH_EMIT_INVALID_ARGUMENT,
                              .node = HIR_GRAPH_NODE_INVALID};
      snprintf(error->detail, sizeof(error->detail),
               "missing QTT artifact or output pointer");
    }
    return false;
  }
  HIRQttNativeError verify_error = {0};
  if (!hir_qtt_native_verify_artifact(artifact, &verify_error)) {
    if (error) {
      *error = (HIREmitError){.code = HIR_GRAPH_EMIT_VERIFICATION_FAILED,
                              .node = artifact->function_node};
      snprintf(error->detail, sizeof(error->detail),
               "QTT dialect verifier rejected sealed artifact (code %u)",
               (unsigned)verify_error.code);
    }
    return false;
  }
  return hir_emit_lower(artifact->graph, artifact->registry,
                        artifact->function_node, resolve_constant, constant_ctx,
                        resolve_symbol, symbol_ctx, out_function, error);
}
