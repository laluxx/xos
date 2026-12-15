#ifndef HIR_QTT_IMPORT_H
#define HIR_QTT_IMPORT_H

#include "HIR/graph.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * QTT -> HIR graph import boundary.
 *
 * The real Monad QTT structs deliberately do not leak into the HIR graph
 * kernel. A compiler-side adapter projects one QttSemanticFunction into this
 * immutable, read-only semantic view. The importer remains untrusted; the
 * sealed result is accepted only after hir_verify() succeeds.
 *
 * The adapter MUST account for every relevant QTT evidence object.  If it
 * encounters evidence that cannot be represented explicitly, it records an
 * unsupported item and the importer fails closed with UNSUPPORTED_IMPORT.
 */

typedef uint64_t HIRQttId;
#define HIR_GRAPH_QTT_ID_INVALID UINT64_MAX

enum HIRQttViewFlags { HIR_GRAPH_QTT_VIEW_COMPLETE = 1u << 0 };

typedef enum HIRQttEndpointKind {
  HIR_GRAPH_QTT_ENDPOINT_NODE_PORT = 0,
  HIR_GRAPH_QTT_ENDPOINT_REGION_IMPORT,
  HIR_GRAPH_QTT_ENDPOINT_EXIT_PORT
} HIRQttEndpointKind;

typedef struct HIRQttEndpoint {
  HIRQttEndpointKind kind;
  HIRQttId object;
  /* Required only for NODE_PORT. Resolved against the frozen schema. */
  const char *port_name;
} HIRQttEndpoint;

typedef struct HIRQttRegionRecord {
  HIRQttId id;
  uint32_t kind;
  HIRQttId parent_region;
  HIRQttId owner_node;
  HIRRoleId owner_role;
} HIRQttRegionRecord;

typedef struct HIRQttNodeRecord {
  HIRQttId id;
  HIRQttId region;
  const char *schema_name;
  bool has_source_identity;
  HIRSourceIdentity source_identity;
} HIRQttNodeRecord;

typedef struct HIRQttRegionImportRecord {
  HIRQttId id;
  HIRQttId region;
  HIRPortType type;
} HIRQttRegionImportRecord;

typedef struct HIRQttExitRecord {
  HIRQttId id;
  HIRQttId region;
  HIRRoleId role;
} HIRQttExitRecord;

typedef struct HIRQttExitPortRecord {
  HIRQttId id;
  HIRQttId exit_id;
  HIRPortType type;
} HIRQttExitPortRecord;

typedef struct HIRQttEdgeRecord {
  HIRQttId id;
  HIRQttId region;
  HIRQttEndpoint source;
  const HIRQttEndpoint *targets;
  size_t target_count;
  HIRRoleId role;
} HIRQttEdgeRecord;

typedef struct HIRQttBindingRecord {
  HIRQttId id;
  HIRBindingKind kind;
  HIRQttId parent_node;
  HIRQttId child_region;
  HIRRoleId child_role;
  HIRQttEndpoint parent_port;
  HIRQttEndpoint child_port;
} HIRQttBindingRecord;

typedef struct HIRQttFacetRecord {
  HIRQttId id;
  HIRQttId node;
  uint64_t key;
  const void *data;
  size_t size;
} HIRQttFacetRecord;

typedef struct HIRQttProofRecord {
  HIRQttId id;
  uint64_t kind;
  const void *data;
  size_t size;
  /* Optional attachment as a proof-facet reference on a node. */
  HIRQttId subject_node;
  uint64_t facet_key;
} HIRQttProofRecord;

typedef struct HIRQttUnsupportedRecord {
  HIRQttId id;
  uint64_t kind;
} HIRQttUnsupportedRecord;

typedef struct HIRQttFunctionView {
  HIRQttId function_id;
  uint32_t flags;

  const HIRQttRegionRecord *regions;
  size_t region_count;
  const HIRQttNodeRecord *nodes;
  size_t node_count;
  const HIRQttRegionImportRecord *region_imports;
  size_t region_import_count;
  const HIRQttExitRecord *exits;
  size_t exit_count;
  const HIRQttExitPortRecord *exit_ports;
  size_t exit_port_count;
  const HIRQttEdgeRecord *edges;
  size_t edge_count;
  const HIRQttBindingRecord *bindings;
  size_t binding_count;
  const HIRQttFacetRecord *facets;
  size_t facet_count;
  const HIRQttProofRecord *proofs;
  size_t proof_count;

  const HIRQttUnsupportedRecord *unsupported;
  size_t unsupported_count;
} HIRQttFunctionView;

typedef enum HIRQttSourceKind {
  HIR_GRAPH_QTT_SOURCE_FUNCTION = 0,
  HIR_GRAPH_QTT_SOURCE_REGION,
  HIR_GRAPH_QTT_SOURCE_NODE,
  HIR_GRAPH_QTT_SOURCE_REGION_IMPORT,
  HIR_GRAPH_QTT_SOURCE_EXIT,
  HIR_GRAPH_QTT_SOURCE_EXIT_PORT,
  HIR_GRAPH_QTT_SOURCE_EDGE,
  HIR_GRAPH_QTT_SOURCE_BINDING,
  HIR_GRAPH_QTT_SOURCE_FACET,
  HIR_GRAPH_QTT_SOURCE_PROOF,
  HIR_GRAPH_QTT_SOURCE_UNSUPPORTED
} HIRQttSourceKind;

typedef enum HIRQttImportCode {
  HIR_GRAPH_QTT_IMPORT_OK = 0,
  HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
  HIR_GRAPH_QTT_IMPORT_INCOMPLETE_VIEW,
  HIR_GRAPH_QTT_IMPORT_UNSUPPORTED_IMPORT,
  HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID,
  HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
  HIR_GRAPH_QTT_IMPORT_DEPENDENCY_CYCLE,
  HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA,
  HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA_PORT,
  HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
  HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
  HIR_GRAPH_QTT_IMPORT_VERIFY_FAILURE
} HIRQttImportCode;

typedef struct HIRQttImportError {
  HIRQttImportCode code;
  HIRQttSourceKind source_kind;
  HIRQttId source_id;
  HIRStatus hir_status;
  HIRVerifyError verify_error;
} HIRQttImportError;

typedef struct HIRQttCorrespondence HIRQttCorrespondence;

/*
 * Import, seal, and verify one semantic function.  On success ownership of the
 * graph and correspondence table is transferred to the caller.  On failure no
 * partially accepted graph escapes.
 */
bool hir_qtt_import_function(const HIRSchemaRegistry *registry,
                             const HIRQttFunctionView *view,
                             HIRGraph **out_graph,
                             HIRQttCorrespondence **out_correspondence,
                             HIRQttImportError *error);

void hir_qtt_correspondence_destroy(HIRQttCorrespondence *correspondence);
size_t hir_qtt_correspondence_count(const HIRQttCorrespondence *correspondence);

bool hir_qtt_correspondence_lookup(const HIRQttCorrespondence *correspondence,
                                   HIRQttSourceKind source_kind,
                                   HIRQttId source_id, HIRObjectKind *out_kind,
                                   uint32_t *out_id);

const char *hir_qtt_import_code_name(HIRQttImportCode code);
size_t hir_format_qtt_import_error(const HIRQttImportError *error, char *buffer,
                                   size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* HIR_QTT_IMPORT_H */
