#ifndef HIR_INTERNAL_H
#define HIR_INTERNAL_H

#include "HIR/graph.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define HIR_GRAPH_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/* Internal ownership records are POD so they can be hashed deterministically.
 */
typedef struct HIRSchemaPortOwned {
  char *name;
  HIRPolarity polarity;
  HIRPortType type;
  uint32_t flags;
  uint32_t min_count;
  uint32_t max_count;
} HIRSchemaPortOwned;

typedef struct HIRSchemaChildRoleOwned {
  char *name;
  HIRRoleId role;
  uint32_t flags;
} HIRSchemaChildRoleOwned;

typedef struct HIRSchemaOwned {
  char *name;
  uint32_t flags;
  HIRSchemaPortOwned *ports;
  uint32_t port_count;
  HIRSchemaChildRoleOwned *child_roles;
  uint32_t child_role_count;
} HIRSchemaOwned;

struct HIRSchemaRegistry {
  HIRSchemaOwned *schemas;
  uint32_t count;
  uint32_t capacity;
  bool frozen;
  uint8_t digest[HIR_GRAPH_SHA256_SIZE];
};

typedef struct HIRRegion {
  uint32_t kind;
  HIRRegionId parent;
  HIRNodeId owner_node;
  HIRRoleId owner_role;
} HIRRegion;

typedef struct HIRNode {
  HIRRegionId region;
  HIRSchemaId schema;
  uint32_t first_port;
  uint32_t port_count;
} HIRNode;

typedef struct HIRPort {
  HIROwnerKind owner_kind;
  uint32_t owner;
  HIRRegionId region;
  HIRPolarity polarity;
  HIRPortType type;
  HIRBoundaryKind boundary_kind;
  HIRExitId exit_id;
  uint32_t ordinal;
  uint32_t schema_port_ordinal;
  uint32_t schema_port_instance;
} HIRPort;

typedef struct HIREdge {
  HIRRegionId region;
  HIRPortId source;
  uint32_t first_target;
  uint32_t target_count;
  HIRRoleId role;
} HIREdge;

typedef struct HIRBoundaryBinding {
  HIRBindingKind kind;
  HIRNodeId parent_node;
  HIRRegionId child_region;
  HIRRoleId child_role;
  HIRPortId parent_port;
  HIRPortId child_port;
} HIRBoundaryBinding;

typedef struct HIRExit {
  HIRRegionId region;
  HIRRoleId role;
  uint32_t first_port;
  uint32_t port_count;
} HIRExit;

typedef struct HIRAttribute {
  HIRNodeId node;
  uint64_t key;
  uint32_t data_offset;
  uint32_t data_size;
} HIRAttribute;

typedef struct HIRProofObject {
  uint64_t kind;
  uint32_t data_offset;
  uint32_t data_size;
} HIRProofObject;

typedef struct HIRSourceIdentitySlot {
  bool present;
  HIRSourceIdentity value;
} HIRSourceIdentitySlot;

struct HIRBuilder {
  const HIRSchemaRegistry *registry;

  HIRRegion *regions;
  uint32_t region_count;
  uint32_t region_capacity;

  HIRNode *nodes;
  uint32_t node_count;
  uint32_t node_capacity;

  HIRPort *ports;
  uint32_t port_count;
  uint32_t port_capacity;

  HIREdge *edges;
  uint32_t edge_count;
  uint32_t edge_capacity;

  HIRPortId *edge_targets;
  uint32_t edge_target_count;
  uint32_t edge_target_capacity;

  HIRBoundaryBinding *bindings;
  uint32_t binding_count;
  uint32_t binding_capacity;

  HIRExit *exits;
  uint32_t exit_count;
  uint32_t exit_capacity;

  HIRAttribute *attributes;
  uint32_t attribute_count;
  uint32_t attribute_capacity;

  HIRProofObject *proofs;
  uint32_t proof_count;
  uint32_t proof_capacity;

  uint8_t *blob;
  uint32_t blob_size;
  uint32_t blob_capacity;

  HIRSourceIdentitySlot *sources;
  uint32_t source_capacity;
};

struct HIRGraph {
  HIRRegion *regions;
  uint32_t region_count;

  HIRNode *nodes;
  uint32_t node_count;

  HIRPort *ports;
  uint32_t port_count;

  HIREdge *edges;
  uint32_t edge_count;

  HIRPortId *edge_targets;
  uint32_t edge_target_count;

  HIRBoundaryBinding *bindings;
  uint32_t binding_count;

  HIRExit *exits;
  uint32_t exit_count;

  HIRAttribute *attributes;
  uint32_t attribute_count;

  HIRProofObject *proofs;
  uint32_t proof_count;

  uint8_t *blob;
  uint32_t blob_size;

  HIRSourceIdentitySlot *sources;

  /* Cached adjacency / ownership indexes produced at seal time. */
  uint32_t *port_producer_count;
  uint32_t *port_consumer_count;

  uint32_t *region_node_offsets;
  HIRNodeId *region_node_ids;
  uint32_t *region_port_offsets;
  HIRPortId *region_port_ids;
  uint32_t *region_edge_offsets;
  HIREdgeId *region_edge_ids;

  uint8_t schema_digest[HIR_GRAPH_SHA256_SIZE];
  uint8_t exact_hash[HIR_GRAPH_SHA256_SIZE];
};

bool hir_checked_add_size(size_t a, size_t b, size_t *out);
bool hir_checked_mul_size(size_t a, size_t b, size_t *out);
HIRStatus hir_grow_array(void **ptr, uint32_t *capacity, uint32_t needed,
                         size_t elem_size);
char *hir_strdup_owned(const char *s);

bool hir_port_type_equal(const HIRPortType *a, const HIRPortType *b);
bool hir_schema_port_accepts(const HIRSchemaPortOwned *decl,
                             const HIRPortType *actual);
uint32_t hir_schema_port_min_count(const HIRSchemaPortOwned *decl);
uint32_t hir_schema_port_max_count(const HIRSchemaPortOwned *decl);

const HIRSchemaOwned *hir_schema_lookup(const HIRSchemaRegistry *registry,
                                        HIRSchemaId id);

HIRStatus hir_build_indexes(HIRGraph *graph);
void hir_compute_exact_hash(HIRGraph *graph);
void hir_compute_registry_digest(HIRSchemaRegistry *registry);

#endif /* HIR_INTERNAL_H */
