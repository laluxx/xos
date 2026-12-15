#ifndef HIR_RENDER_H
#define HIR_RENDER_H

#include "HIR/graph.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef HIRStatus (*HIRRenderWriteFn)(void *context, const char *bytes,
                                      size_t size);

typedef struct HIRRenderWriter {
  void *context;
  HIRRenderWriteFn write;
} HIRRenderWriter;

/*
 * Deterministic views derived only from explicit sealed topology.  Rendering is
 * deliberately outside the TCB; both functions first ask the trusted verifier
 * to accept the graph and reject invalid input.
 */
HIRStatus hir_render_text(const HIRGraph *graph,
                          const HIRSchemaRegistry *registry,
                          const HIRRenderWriter *writer,
                          HIRVerifyError *verify_error);

HIRStatus hir_render_dot(const HIRGraph *graph,
                         const HIRSchemaRegistry *registry,
                         const HIRRenderWriter *writer,
                         HIRVerifyError *verify_error);

#ifdef __cplusplus
}
#endif

#endif /* HIR_RENDER_H */
