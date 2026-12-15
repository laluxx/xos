#ifndef HIR_GRAPH_H
#define HIR_GRAPH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Monad HIR graph — strict C11 typed hierarchical graph kernel public API.
 *
 * Handles, not pointers, are semantic identity. Builder objects are mutable;
 * sealed graphs and frozen schema registries are immutable by API contract.
 */

typedef uint32_t HIRRegionId;
typedef uint32_t HIRNodeId;
typedef uint32_t HIRPortId;
typedef uint32_t HIREdgeId;
typedef uint32_t HIRBoundaryBindingId;
typedef uint32_t HIRExitId;
typedef uint32_t HIRSchemaId;
typedef uint32_t HIRProofId;
typedef uint32_t HIRAttributeId;
typedef uint64_t HIRTypeId;
typedef uint64_t HIRRoleId;

#define HIR_GRAPH_INVALID_ID UINT32_MAX
#define HIR_GRAPH_TYPE_INVALID UINT64_MAX
#define HIR_GRAPH_SCHEMA_PORT_UNBOUNDED UINT32_MAX

#define HIR_GRAPH_REGION_INVALID ((HIRRegionId)HIR_GRAPH_INVALID_ID)
#define HIR_GRAPH_NODE_INVALID ((HIRNodeId)HIR_GRAPH_INVALID_ID)
#define HIR_GRAPH_PORT_INVALID ((HIRPortId)HIR_GRAPH_INVALID_ID)
#define HIR_GRAPH_EDGE_INVALID ((HIREdgeId)HIR_GRAPH_INVALID_ID)
#define HIR_GRAPH_SCHEMA_INVALID ((HIRSchemaId)HIR_GRAPH_INVALID_ID)
#define HIR_GRAPH_EXIT_INVALID ((HIRExitId)HIR_GRAPH_INVALID_ID)

#define HIR_GRAPH_SHA256_SIZE 32u

typedef enum HIRStatus {
  HIR_GRAPH_STATUS_OK = 0,
  HIR_GRAPH_STATUS_INVALID_ARGUMENT,
  HIR_GRAPH_STATUS_OUT_OF_MEMORY,
  HIR_GRAPH_STATUS_OVERFLOW,
  HIR_GRAPH_STATUS_FROZEN,
  HIR_GRAPH_STATUS_NOT_FROZEN,
  HIR_GRAPH_STATUS_NOT_FOUND,
  HIR_GRAPH_STATUS_RANGE,
  HIR_GRAPH_STATUS_SCHEMA_MISMATCH,
  HIR_GRAPH_STATUS_UNSUPPORTED,
  HIR_GRAPH_STATUS_VERIFY_FAILED
} HIRStatus;

typedef enum HIRPortSort {
  HIR_GRAPH_PORT_VALUE = 0,
  HIR_GRAPH_PORT_STATE,
  HIR_GRAPH_PORT_CAPABILITY,
  HIR_GRAPH_PORT_LOAN,
  HIR_GRAPH_PORT_EFFECT,
  HIR_GRAPH_PORT_RESUMPTION,
  HIR_GRAPH_PORT_PROOF
} HIRPortSort;

typedef enum HIRPolarity {
  HIR_GRAPH_PORT_IN = 0,
  HIR_GRAPH_PORT_OUT
} HIRPolarity;

typedef enum HIRMultiplicity {
  HIR_GRAPH_MULT_UNRESTRICTED = 0,
  HIR_GRAPH_MULT_AFFINE,
  HIR_GRAPH_MULT_LINEAR
} HIRMultiplicity;

typedef enum HIRPhase {
  HIR_GRAPH_PHASE_RUNTIME = 0,
  HIR_GRAPH_PHASE_ERASED
} HIRPhase;

typedef enum HIROwnerKind {
  HIR_GRAPH_OWNER_NODE = 0,
  HIR_GRAPH_OWNER_REGION
} HIROwnerKind;

typedef enum HIRBoundaryKind {
  HIR_GRAPH_BOUNDARY_NONE = 0,
  HIR_GRAPH_BOUNDARY_IMPORT,
  HIR_GRAPH_BOUNDARY_EXIT
} HIRBoundaryKind;

typedef enum HIRBindingKind {
  HIR_GRAPH_BIND_IMPORT = 0,
  HIR_GRAPH_BIND_EXPORT
} HIRBindingKind;

typedef enum HIRObjectKind {
  HIR_GRAPH_OBJECT_NONE = 0,
  HIR_GRAPH_OBJECT_GRAPH,
  HIR_GRAPH_OBJECT_REGION,
  HIR_GRAPH_OBJECT_NODE,
  HIR_GRAPH_OBJECT_PORT,
  HIR_GRAPH_OBJECT_EDGE,
  HIR_GRAPH_OBJECT_BOUNDARY_BINDING,
  HIR_GRAPH_OBJECT_EXIT,
  HIR_GRAPH_OBJECT_SCHEMA,
  HIR_GRAPH_OBJECT_PROOF,
  HIR_GRAPH_OBJECT_ATTRIBUTE
} HIRObjectKind;

enum HIRSchemaFlags {
  HIR_GRAPH_SCHEMA_NONE = 0u,
  HIR_GRAPH_SCHEMA_PURE = 1u << 0,
  HIR_GRAPH_SCHEMA_TOTAL = 1u << 1,
  HIR_GRAPH_SCHEMA_STRUCTURED = 1u << 2,
  HIR_GRAPH_SCHEMA_BRANCH = 1u << 3,
  HIR_GRAPH_SCHEMA_IDENTITY = 1u << 4,
  /* Every realized child region presents the same parent-port interface.
   * This is stronger than structural cardinality: for each child, the set
   * of (import/export, parent-port) bindings must be identical. It is the
   * generic kernel primitive used for branch joins and protocol alternatives.
   */
  HIR_GRAPH_SCHEMA_UNIFORM_CHILD_INTERFACE = 1u << 5
};

/*
 * Schema ports are constraints on operation instances, not concrete SSA values.
 * By default one declaration materializes exactly one port with an exact type.
 * Dynamic payload keeps sort/multiplicity/phase fixed while letting each node
 * instance choose its canonical type/authority identity. Variadic declarations
 * materialize an ordered port group with explicit cardinality bounds.
 */
enum HIRSchemaChildRoleFlags {
  /* Default (zero flags): exactly one child region must realize the role. */
  HIR_GRAPH_CHILD_ROLE_NONE = 0u,
  HIR_GRAPH_CHILD_ROLE_OPTIONAL = 1u << 0,
  HIR_GRAPH_CHILD_ROLE_VARIADIC = 1u << 1
};

enum HIRSchemaPortFlags {
  HIR_GRAPH_SCHEMA_PORT_NONE = 0u,
  HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD = 1u << 0,
  HIR_GRAPH_SCHEMA_PORT_VARIADIC = 1u << 1
};

typedef struct HIRPortType {
  HIRPortSort sort;
  HIRTypeId payload;
  HIRMultiplicity multiplicity;
  HIRPhase phase;
} HIRPortType;

typedef struct HIRSchemaPortDecl {
  const char *name;
  HIRPolarity polarity;
  HIRPortType type;
} HIRSchemaPortDecl;

typedef struct HIRSchemaPortGroupDecl {
  HIRSchemaPortDecl port;
  uint32_t flags;
  /* Used only when HIR_GRAPH_SCHEMA_PORT_VARIADIC is set. */
  uint32_t min_count;
  uint32_t max_count;
} HIRSchemaPortGroupDecl;

typedef struct HIRNodePortGroup {
  const HIRPortType *types;
  size_t count;
} HIRNodePortGroup;

typedef struct HIRSchemaChildRoleDecl {
  const char *name;
  HIRRoleId role;
  uint32_t flags;
} HIRSchemaChildRoleDecl;

typedef struct HIRSchemaDesc {
  const char *name;
  uint32_t flags;
  const HIRSchemaPortDecl *ports;
  size_t port_count;
  const HIRSchemaChildRoleDecl *child_roles;
  size_t child_role_count;
} HIRSchemaDesc;

typedef struct HIRSchemaInstanceDesc {
  const char *name;
  uint32_t flags;
  const HIRSchemaPortGroupDecl *ports;
  size_t port_count;
  const HIRSchemaChildRoleDecl *child_roles;
  size_t child_role_count;
} HIRSchemaInstanceDesc;

typedef struct HIRPortDesc {
  HIROwnerKind owner_kind;
  uint32_t owner;
  HIRRegionId region;
  HIRPolarity polarity;
  HIRPortType type;
  HIRBoundaryKind boundary_kind;
  HIRExitId exit_id;
  uint32_t ordinal;
  /* HIR_GRAPH_INVALID_ID for region-owned boundary ports. */
  uint32_t schema_port_ordinal;
  uint32_t schema_port_instance;
} HIRPortDesc;

typedef struct HIRNodeDesc {
  HIRRegionId region;
  HIRSchemaId schema;
  uint32_t first_port;
  uint32_t port_count;
} HIRNodeDesc;

typedef struct HIREdgeDesc {
  HIRRegionId region;
  HIRPortId source;
  uint32_t target_count;
  HIRRoleId role;
} HIREdgeDesc;

typedef struct HIRBoundaryBindingDesc {
  HIRBindingKind kind;
  HIRNodeId parent_node;
  HIRRegionId child_region;
  HIRRoleId child_role;
  HIRPortId parent_port;
  HIRPortId child_port;
} HIRBoundaryBindingDesc;

typedef struct HIRExitDesc {
  HIRRegionId region;
  HIRRoleId role;
  uint32_t first_port;
  uint32_t port_count;
} HIRExitDesc;

typedef struct HIRAttributeDesc {
  HIRNodeId node;
  uint64_t key;
  const void *data;
  size_t size;
} HIRAttributeDesc;

typedef struct HIRProofDesc {
  uint64_t kind;
  const void *data;
  size_t size;
} HIRProofDesc;

typedef struct HIRRegionDesc {
  uint32_t kind;
  HIRRegionId parent;
  HIRNodeId owner_node;
  HIRRoleId owner_role;
} HIRRegionDesc;

typedef struct HIRSourceIdentity {
  uint64_t module_fingerprint;
  uint64_t typed_core_fingerprint;
  uint32_t source_begin;
  uint32_t source_end;
} HIRSourceIdentity;

typedef struct HIRSchemaRegistry HIRSchemaRegistry;
typedef struct HIRBuilder HIRBuilder;
typedef struct HIRGraph HIRGraph;

/* -------------------------- Schema registry -------------------------- */

HIRSchemaRegistry *hir_schema_registry_create(void);
void hir_schema_registry_destroy(HIRSchemaRegistry *registry);

HIRStatus hir_schema_registry_add(HIRSchemaRegistry *registry,
                                  const HIRSchemaDesc *desc,
                                  HIRSchemaId *out_schema);
HIRStatus
hir_schema_registry_add_instance_schema(HIRSchemaRegistry *registry,
                                        const HIRSchemaInstanceDesc *desc,
                                        HIRSchemaId *out_schema);
HIRStatus hir_schema_registry_freeze(HIRSchemaRegistry *registry);
bool hir_schema_registry_is_frozen(const HIRSchemaRegistry *registry);
size_t hir_schema_registry_count(const HIRSchemaRegistry *registry);
const uint8_t *hir_schema_registry_digest(const HIRSchemaRegistry *registry);

HIRStatus hir_schema_registry_find(const HIRSchemaRegistry *registry,
                                   const char *name, HIRSchemaId *out_schema);
HIRStatus hir_schema_registry_find_port(const HIRSchemaRegistry *registry,
                                        HIRSchemaId schema,
                                        const char *port_name,
                                        uint32_t *out_ordinal);

const char *hir_schema_registry_name(const HIRSchemaRegistry *registry,
                                     HIRSchemaId schema);
size_t hir_schema_registry_port_group_count(const HIRSchemaRegistry *registry,
                                            HIRSchemaId schema);
HIRStatus hir_schema_registry_port_group(const HIRSchemaRegistry *registry,
                                         HIRSchemaId schema,
                                         uint32_t group_ordinal,
                                         HIRSchemaPortGroupDecl *out_decl);

/* ----------------------------- Builder ------------------------------ */

HIRBuilder *hir_builder_create(const HIRSchemaRegistry *registry);
void hir_builder_destroy(HIRBuilder *builder);

HIRStatus hir_builder_add_region(HIRBuilder *builder, const HIRRegionDesc *desc,
                                 HIRRegionId *out_region);

HIRStatus hir_builder_add_node(HIRBuilder *builder, HIRRegionId region,
                               HIRSchemaId schema, HIRNodeId *out_node);

/*
 * Materialize a schema instance with concrete per-port-group types. This is the
 * primary constructor for polymorphic/variadic operations. group_count must
 * equal the schema's declaration count; fixed groups contain exactly one type.
 */
HIRStatus hir_builder_add_node_instance(HIRBuilder *builder, HIRRegionId region,
                                        HIRSchemaId schema,
                                        const HIRNodePortGroup *groups,
                                        size_t group_count,
                                        HIRNodeId *out_node);

HIRStatus hir_builder_node_port(const HIRBuilder *builder, HIRNodeId node,
                                uint32_t schema_port_ordinal,
                                HIRPortId *out_port);

HIRStatus hir_builder_node_port_instance(const HIRBuilder *builder,
                                         HIRNodeId node,
                                         uint32_t schema_port_ordinal,
                                         uint32_t instance_index,
                                         HIRPortId *out_port);

HIRStatus hir_builder_add_region_import(HIRBuilder *builder, HIRRegionId region,
                                        const HIRPortType *type,
                                        HIRPortId *out_port);

HIRStatus hir_builder_add_exit(HIRBuilder *builder, HIRRegionId region,
                               HIRRoleId role, HIRExitId *out_exit);

HIRStatus hir_builder_add_exit_port(HIRBuilder *builder, HIRExitId exit_id,
                                    const HIRPortType *type,
                                    HIRPortId *out_port);

HIRStatus hir_builder_add_edge(HIRBuilder *builder, HIRRegionId region,
                               HIRPortId source, const HIRPortId *targets,
                               size_t target_count, HIRRoleId role,
                               HIREdgeId *out_edge);

HIRStatus hir_builder_add_boundary_binding(
    HIRBuilder *builder, HIRBindingKind kind, HIRNodeId parent_node,
    HIRRegionId child_region, HIRRoleId child_role, HIRPortId parent_port,
    HIRPortId child_port, HIRBoundaryBindingId *out_binding);

HIRStatus hir_builder_add_attribute(HIRBuilder *builder, HIRNodeId node,
                                    uint64_t key, const void *data, size_t size,
                                    HIRAttributeId *out_attribute);

HIRStatus hir_builder_add_proof_object(HIRBuilder *builder, uint64_t kind,
                                       const void *data, size_t size,
                                       HIRProofId *out_proof);

HIRStatus hir_builder_set_source_identity(HIRBuilder *builder, HIRNodeId node,
                                          const HIRSourceIdentity *identity);

/*
 * Seal consumes no caller-owned objects. On success it returns an immutable
 * graph snapshot. The builder remains valid and may be destroyed immediately.
 * Sealing does not imply verification; the trusted kernel is a separate step.
 */
HIRStatus hir_builder_seal(const HIRBuilder *builder, HIRGraph **out_graph);

/* --------------------------- Sealed graph --------------------------- */

void hir_graph_destroy(HIRGraph *graph);

size_t hir_graph_region_count(const HIRGraph *graph);
size_t hir_graph_node_count(const HIRGraph *graph);
size_t hir_graph_port_count(const HIRGraph *graph);
size_t hir_graph_edge_count(const HIRGraph *graph);
size_t hir_graph_binding_count(const HIRGraph *graph);
size_t hir_graph_exit_count(const HIRGraph *graph);
size_t hir_graph_attribute_count(const HIRGraph *graph);
size_t hir_graph_proof_count(const HIRGraph *graph);

HIRStatus hir_graph_region(const HIRGraph *graph, HIRRegionId region,
                           HIRRegionDesc *out_desc);
HIRStatus hir_graph_node(const HIRGraph *graph, HIRNodeId node,
                         HIRNodeDesc *out_desc);
HIRStatus hir_graph_port(const HIRGraph *graph, HIRPortId port,
                         HIRPortDesc *out_desc);
HIRStatus hir_graph_edge(const HIRGraph *graph, HIREdgeId edge,
                         HIREdgeDesc *out_desc);
HIRStatus hir_graph_edge_target(const HIRGraph *graph, HIREdgeId edge,
                                uint32_t target_index, HIRPortId *out_port);
HIRStatus hir_graph_binding(const HIRGraph *graph, HIRBoundaryBindingId binding,
                            HIRBoundaryBindingDesc *out_desc);
HIRStatus hir_graph_exit(const HIRGraph *graph, HIRExitId exit_id,
                         HIRExitDesc *out_desc);
HIRStatus hir_graph_attribute(const HIRGraph *graph, HIRAttributeId attribute,
                              HIRAttributeDesc *out_desc);
HIRStatus hir_graph_proof(const HIRGraph *graph, HIRProofId proof,
                          HIRProofDesc *out_desc);
bool hir_graph_source_identity(const HIRGraph *graph, HIRNodeId node,
                               HIRSourceIdentity *out_identity);

/* SSA-style topology queries. These are derived from explicit edges and do not
 * trust the seal-time producer/consumer caches. */
HIRStatus hir_graph_input_def(const HIRGraph *graph, HIRPortId input,
                              HIREdgeId *out_edge, HIRPortId *out_source);
HIRStatus hir_graph_output_use_count(const HIRGraph *graph, HIRPortId output,
                                     size_t *out_count);
HIRStatus hir_graph_output_use(const HIRGraph *graph, HIRPortId output,
                               size_t use_index, HIREdgeId *out_edge,
                               HIRPortId *out_target);

const uint8_t *hir_graph_exact_hash(const HIRGraph *graph);
const uint8_t *hir_graph_schema_digest(const HIRGraph *graph);

/* --------------------------- Trusted kernel ------------------------- */

typedef enum HIRVerifyCode {
  HIR_GRAPH_VERIFY_OK = 0,
  HIR_GRAPH_VERIFY_ALLOCATION_FAILURE,
  HIR_GRAPH_VERIFY_SCHEMA_REGISTRY_NOT_FROZEN,
  HIR_GRAPH_VERIFY_SCHEMA_DIGEST_MISMATCH,
  HIR_GRAPH_VERIFY_HANDLE_RANGE,
  HIR_GRAPH_VERIFY_ROOT_REGION_COUNT,
  HIR_GRAPH_VERIFY_ROOT_HAS_PARENT,
  HIR_GRAPH_VERIFY_ROOT_HAS_OWNER,
  HIR_GRAPH_VERIFY_NONROOT_MISSING_PARENT,
  HIR_GRAPH_VERIFY_NONROOT_MISSING_OWNER,
  HIR_GRAPH_VERIFY_REGION_OWNER_MISMATCH,
  HIR_GRAPH_VERIFY_CHILD_ROLE_CARDINALITY,
  HIR_GRAPH_VERIFY_NODE_REGION_MISMATCH,
  HIR_GRAPH_VERIFY_NODE_SCHEMA_RANGE,
  HIR_GRAPH_VERIFY_NODE_PORT_COUNT,
  HIR_GRAPH_VERIFY_NODE_PORT_SCHEMA_MISMATCH,
  HIR_GRAPH_VERIFY_PORT_OWNER_RANGE,
  HIR_GRAPH_VERIFY_PORT_OWNER_REGION_MISMATCH,
  HIR_GRAPH_VERIFY_REGION_IMPORT_POLARITY,
  HIR_GRAPH_VERIFY_REGION_EXIT_POLARITY,
  HIR_GRAPH_VERIFY_EDGE_REGION_RANGE,
  HIR_GRAPH_VERIFY_EDGE_SOURCE_RANGE,
  HIR_GRAPH_VERIFY_EDGE_TARGET_RANGE,
  HIR_GRAPH_VERIFY_EDGE_SOURCE_POLARITY,
  HIR_GRAPH_VERIFY_EDGE_TARGET_POLARITY,
  HIR_GRAPH_VERIFY_EDGE_TYPE_MISMATCH,
  HIR_GRAPH_VERIFY_EDGE_CROSSES_REGION,
  HIR_GRAPH_VERIFY_INPUT_PRODUCER_COUNT,
  HIR_GRAPH_VERIFY_LINEAR_CONSUMER_COUNT,
  HIR_GRAPH_VERIFY_AFFINE_CONSUMER_COUNT,
  HIR_GRAPH_VERIFY_ERASURE_ESCAPE,
  HIR_GRAPH_VERIFY_EXIT_REGION_RANGE,
  HIR_GRAPH_VERIFY_EXIT_PORT_MISMATCH,
  HIR_GRAPH_VERIFY_BINDING_RANGE,
  HIR_GRAPH_VERIFY_BINDING_OWNER_MISMATCH,
  HIR_GRAPH_VERIFY_BINDING_ROLE_MISMATCH,
  HIR_GRAPH_VERIFY_BINDING_DIRECTION,
  HIR_GRAPH_VERIFY_BINDING_TYPE_MISMATCH,
  HIR_GRAPH_VERIFY_CHILD_INTERFACE_DUPLICATE,
  HIR_GRAPH_VERIFY_CHILD_INTERFACE_MISMATCH,
  HIR_GRAPH_VERIFY_INTERNAL_INCONSISTENCY
} HIRVerifyCode;

typedef struct HIRVerifyError {
  HIRVerifyCode code;
  HIRObjectKind object_kind;
  uint32_t object_id;
  HIRObjectKind related_kind;
  uint32_t related_id;
  uint64_t expected;
  uint64_t actual;
} HIRVerifyError;

bool hir_verify(const HIRGraph *graph, const HIRSchemaRegistry *registry,
                HIRVerifyError *error);

const char *hir_verify_code_name(HIRVerifyCode code);

/* Diagnostic formatting is intentionally outside the semantic decision path. */
size_t hir_format_verify_error(const HIRVerifyError *error, char *buffer,
                               size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* HIR_GRAPH_H */
