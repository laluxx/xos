#include "hir_internal.h"

static HIRStatus ensure_sources(HIRBuilder *builder, uint32_t needed) {
  HIRStatus st;
  uint32_t old = builder->source_capacity;

  st = hir_grow_array((void **)&builder->sources, &builder->source_capacity,
                      needed, sizeof(*builder->sources));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  if (builder->source_capacity > old)
    memset(builder->sources + old, 0,
           (size_t)(builder->source_capacity - old) *
               sizeof(*builder->sources));
  return HIR_GRAPH_STATUS_OK;
}

static HIRStatus append_blob(HIRBuilder *builder, const void *data, size_t size,
                             uint32_t *out_offset) {
  HIRStatus st;
  uint32_t needed;

  if (!builder || (!data && size != 0) || !out_offset)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (size > UINT32_MAX || builder->blob_size > UINT32_MAX - (uint32_t)size)
    return HIR_GRAPH_STATUS_OVERFLOW;
  needed = builder->blob_size + (uint32_t)size;
  st = hir_grow_array((void **)&builder->blob, &builder->blob_capacity, needed,
                      sizeof(*builder->blob));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  *out_offset = builder->blob_size;
  if (size)
    memcpy(builder->blob + builder->blob_size, data, size);
  builder->blob_size = needed;
  return HIR_GRAPH_STATUS_OK;
}

static bool valid_port_type(const HIRPortType *type) {
  return type && (unsigned)type->sort <= (unsigned)HIR_GRAPH_PORT_PROOF &&
         (unsigned)type->multiplicity <= (unsigned)HIR_GRAPH_MULT_LINEAR &&
         (unsigned)type->phase <= (unsigned)HIR_GRAPH_PHASE_ERASED &&
         type->payload != HIR_GRAPH_TYPE_INVALID;
}

static HIRStatus append_port(HIRBuilder *builder, const HIRPort *port,
                             HIRPortId *out_port) {
  HIRStatus st;
  if (!builder || !port || !out_port)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  st = hir_grow_array((void **)&builder->ports, &builder->port_capacity,
                      builder->port_count + 1u, sizeof(*builder->ports));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  builder->ports[builder->port_count] = *port;
  *out_port = builder->port_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRBuilder *hir_builder_create(const HIRSchemaRegistry *registry) {
  HIRBuilder *builder;
  if (!registry || !registry->frozen)
    return NULL;
  builder = (HIRBuilder *)calloc(1u, sizeof(*builder));
  if (!builder)
    return NULL;
  builder->registry = registry;
  return builder;
}

void hir_builder_destroy(HIRBuilder *builder) {
  if (!builder)
    return;
  free(builder->regions);
  free(builder->nodes);
  free(builder->ports);
  free(builder->edges);
  free(builder->edge_targets);
  free(builder->bindings);
  free(builder->exits);
  free(builder->attributes);
  free(builder->proofs);
  free(builder->blob);
  free(builder->sources);
  memset(builder, 0, sizeof(*builder));
  free(builder);
}

HIRStatus hir_builder_add_region(HIRBuilder *builder, const HIRRegionDesc *desc,
                                 HIRRegionId *out_region) {
  HIRStatus st;
  HIRRegion region;

  if (!builder || !desc || !out_region)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (builder->region_count == UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;

  if (desc->parent != HIR_GRAPH_REGION_INVALID &&
      desc->parent >= builder->region_count)
    return HIR_GRAPH_STATUS_RANGE;
  if (desc->owner_node != HIR_GRAPH_NODE_INVALID &&
      desc->owner_node >= builder->node_count)
    return HIR_GRAPH_STATUS_RANGE;

  st = hir_grow_array((void **)&builder->regions, &builder->region_capacity,
                      builder->region_count + 1u, sizeof(*builder->regions));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;

  region.kind = desc->kind;
  region.parent = desc->parent;
  region.owner_node = desc->owner_node;
  region.owner_role = desc->owner_role;
  builder->regions[builder->region_count] = region;
  *out_region = builder->region_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_node_instance(HIRBuilder *builder, HIRRegionId region,
                                        HIRSchemaId schema,
                                        const HIRNodePortGroup *groups,
                                        size_t group_count,
                                        HIRNodeId *out_node) {
  const HIRSchemaOwned *schema_desc;
  HIRStatus st;
  HIRNode node;
  uint32_t total_ports = 0u;
  uint32_t first_port;

  if (!builder || !out_node)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (region >= builder->region_count)
    return HIR_GRAPH_STATUS_RANGE;
  schema_desc = hir_schema_lookup(builder->registry, schema);
  if (!schema_desc)
    return HIR_GRAPH_STATUS_RANGE;
  if (group_count != schema_desc->port_count || (group_count != 0u && !groups))
    return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
  if (builder->node_count == UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;

  for (uint32_t g = 0; g < schema_desc->port_count; ++g) {
    const HIRSchemaPortOwned *decl = &schema_desc->ports[g];
    const HIRNodePortGroup *group = &groups[g];
    uint32_t min_count = hir_schema_port_min_count(decl);
    uint32_t max_count = hir_schema_port_max_count(decl);
    if (group->count > UINT32_MAX || group->count < min_count ||
        group->count > max_count || (group->count != 0u && !group->types))
      return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
    if (total_ports > UINT32_MAX - (uint32_t)group->count)
      return HIR_GRAPH_STATUS_OVERFLOW;
    for (size_t i = 0; i < group->count; ++i)
      if (!hir_schema_port_accepts(decl, &group->types[i]))
        return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
    total_ports += (uint32_t)group->count;
  }
  if (total_ports > UINT32_MAX - builder->port_count)
    return HIR_GRAPH_STATUS_OVERFLOW;

  st = hir_grow_array((void **)&builder->nodes, &builder->node_capacity,
                      builder->node_count + 1u, sizeof(*builder->nodes));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = ensure_sources(builder, builder->node_count + 1u);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = hir_grow_array((void **)&builder->ports, &builder->port_capacity,
                      builder->port_count + total_ports,
                      sizeof(*builder->ports));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;

  first_port = builder->port_count;
  node.region = region;
  node.schema = schema;
  node.first_port = first_port;
  node.port_count = total_ports;
  builder->nodes[builder->node_count] = node;

  for (uint32_t g = 0; g < schema_desc->port_count; ++g) {
    const HIRSchemaPortOwned *decl = &schema_desc->ports[g];
    const HIRNodePortGroup *group = &groups[g];
    for (uint32_t i = 0; i < (uint32_t)group->count; ++i) {
      HIRPort port;
      memset(&port, 0, sizeof(port));
      port.owner_kind = HIR_GRAPH_OWNER_NODE;
      port.owner = builder->node_count;
      port.region = region;
      port.polarity = decl->polarity;
      port.type = group->types[i];
      port.boundary_kind = HIR_GRAPH_BOUNDARY_NONE;
      port.exit_id = HIR_GRAPH_EXIT_INVALID;
      port.ordinal = builder->port_count - first_port;
      port.schema_port_ordinal = g;
      port.schema_port_instance = i;
      builder->ports[builder->port_count++] = port;
    }
  }

  builder->sources[builder->node_count].present = false;
  *out_node = builder->node_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_node(HIRBuilder *builder, HIRRegionId region,
                               HIRSchemaId schema, HIRNodeId *out_node) {
  const HIRSchemaOwned *schema_desc;
  HIRNodePortGroup *groups = NULL;
  HIRPortType *types = NULL;
  HIRStatus st;

  if (!builder || !out_node)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  schema_desc = hir_schema_lookup(builder->registry, schema);
  if (!schema_desc)
    return HIR_GRAPH_STATUS_RANGE;
  if (schema_desc->port_count) {
    groups =
        (HIRNodePortGroup *)calloc(schema_desc->port_count, sizeof(*groups));
    types = (HIRPortType *)calloc(schema_desc->port_count, sizeof(*types));
    if (!groups || !types) {
      free(groups);
      free(types);
      return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
    }
  }
  for (uint32_t i = 0; i < schema_desc->port_count; ++i) {
    const HIRSchemaPortOwned *decl = &schema_desc->ports[i];
    if ((decl->flags & (HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD |
                        HIR_GRAPH_SCHEMA_PORT_VARIADIC)) != 0u) {
      free(groups);
      free(types);
      return HIR_GRAPH_STATUS_UNSUPPORTED;
    }
    types[i] = decl->type;
    groups[i].types = &types[i];
    groups[i].count = 1u;
  }
  st = hir_builder_add_node_instance(builder, region, schema, groups,
                                     schema_desc->port_count, out_node);
  free(groups);
  free(types);
  return st;
}

HIRStatus hir_builder_node_port_instance(const HIRBuilder *builder,
                                         HIRNodeId node,
                                         uint32_t schema_port_ordinal,
                                         uint32_t instance_index,
                                         HIRPortId *out_port) {
  const HIRNode *n;
  if (!builder || !out_port || node >= builder->node_count)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  n = &builder->nodes[node];
  for (uint32_t i = 0; i < n->port_count; ++i) {
    HIRPortId id = n->first_port + i;
    const HIRPort *port = &builder->ports[id];
    if (port->schema_port_ordinal == schema_port_ordinal &&
        port->schema_port_instance == instance_index) {
      *out_port = id;
      return HIR_GRAPH_STATUS_OK;
    }
  }
  return HIR_GRAPH_STATUS_NOT_FOUND;
}

HIRStatus hir_builder_node_port(const HIRBuilder *builder, HIRNodeId node,
                                uint32_t schema_port_ordinal,
                                HIRPortId *out_port) {
  const HIRSchemaOwned *schema;
  const HIRNode *n;
  if (!builder || !out_port || node >= builder->node_count)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  n = &builder->nodes[node];
  schema = hir_schema_lookup(builder->registry, n->schema);
  if (!schema || schema_port_ordinal >= schema->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  if (schema->ports[schema_port_ordinal].flags & HIR_GRAPH_SCHEMA_PORT_VARIADIC)
    return HIR_GRAPH_STATUS_UNSUPPORTED;
  return hir_builder_node_port_instance(builder, node, schema_port_ordinal, 0u,
                                        out_port);
}

HIRStatus hir_builder_add_region_import(HIRBuilder *builder, HIRRegionId region,
                                        const HIRPortType *type,
                                        HIRPortId *out_port) {
  HIRPort port;
  if (!builder || region >= builder->region_count || !valid_port_type(type))
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  memset(&port, 0, sizeof(port));
  port.owner_kind = HIR_GRAPH_OWNER_REGION;
  port.owner = region;
  port.region = region;
  port.polarity = HIR_GRAPH_PORT_OUT;
  port.type = *type;
  port.boundary_kind = HIR_GRAPH_BOUNDARY_IMPORT;
  port.exit_id = HIR_GRAPH_EXIT_INVALID;
  port.ordinal = HIR_GRAPH_INVALID_ID;
  port.schema_port_ordinal = HIR_GRAPH_INVALID_ID;
  port.schema_port_instance = HIR_GRAPH_INVALID_ID;
  return append_port(builder, &port, out_port);
}

HIRStatus hir_builder_add_exit(HIRBuilder *builder, HIRRegionId region,
                               HIRRoleId role, HIRExitId *out_exit) {
  HIRStatus st;
  HIRExit exit;
  if (!builder || !out_exit || region >= builder->region_count)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (builder->exit_count == UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;
  st = hir_grow_array((void **)&builder->exits, &builder->exit_capacity,
                      builder->exit_count + 1u, sizeof(*builder->exits));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  exit.region = region;
  exit.role = role;
  exit.first_port = HIR_GRAPH_INVALID_ID;
  exit.port_count = 0u;
  builder->exits[builder->exit_count] = exit;
  *out_exit = builder->exit_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_exit_port(HIRBuilder *builder, HIRExitId exit_id,
                                    const HIRPortType *type,
                                    HIRPortId *out_port) {
  HIRPort port;
  HIRExit *exit;
  HIRStatus st;
  HIRPortId port_id;

  if (!builder || exit_id >= builder->exit_count || !valid_port_type(type) ||
      !out_port)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  exit = &builder->exits[exit_id];
  if (exit->port_count != 0u &&
      exit->first_port + exit->port_count != builder->port_count)
    return HIR_GRAPH_STATUS_UNSUPPORTED;

  memset(&port, 0, sizeof(port));
  port.owner_kind = HIR_GRAPH_OWNER_REGION;
  port.owner = exit->region;
  port.region = exit->region;
  port.polarity = HIR_GRAPH_PORT_IN;
  port.type = *type;
  port.boundary_kind = HIR_GRAPH_BOUNDARY_EXIT;
  port.exit_id = exit_id;
  port.ordinal = exit->port_count;
  port.schema_port_ordinal = HIR_GRAPH_INVALID_ID;
  port.schema_port_instance = HIR_GRAPH_INVALID_ID;

  st = append_port(builder, &port, &port_id);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  if (exit->port_count == 0u)
    exit->first_port = port_id;
  ++exit->port_count;
  *out_port = port_id;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_edge(HIRBuilder *builder, HIRRegionId region,
                               HIRPortId source, const HIRPortId *targets,
                               size_t target_count, HIRRoleId role,
                               HIREdgeId *out_edge) {
  HIRStatus st;
  HIREdge edge;
  uint32_t first_target;

  if (!builder || !out_edge || region >= builder->region_count ||
      source >= builder->port_count || !targets || target_count == 0u)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (target_count > UINT32_MAX ||
      builder->edge_target_count > UINT32_MAX - (uint32_t)target_count ||
      builder->edge_count == UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;
  for (size_t i = 0; i < target_count; ++i)
    if (targets[i] >= builder->port_count)
      return HIR_GRAPH_STATUS_RANGE;

  st = hir_grow_array((void **)&builder->edges, &builder->edge_capacity,
                      builder->edge_count + 1u, sizeof(*builder->edges));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = hir_grow_array((void **)&builder->edge_targets,
                      &builder->edge_target_capacity,
                      builder->edge_target_count + (uint32_t)target_count,
                      sizeof(*builder->edge_targets));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;

  first_target = builder->edge_target_count;
  memcpy(builder->edge_targets + first_target, targets,
         target_count * sizeof(*targets));
  builder->edge_target_count += (uint32_t)target_count;

  edge.region = region;
  edge.source = source;
  edge.first_target = first_target;
  edge.target_count = (uint32_t)target_count;
  edge.role = role;
  builder->edges[builder->edge_count] = edge;
  *out_edge = builder->edge_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_boundary_binding(
    HIRBuilder *builder, HIRBindingKind kind, HIRNodeId parent_node,
    HIRRegionId child_region, HIRRoleId child_role, HIRPortId parent_port,
    HIRPortId child_port, HIRBoundaryBindingId *out_binding) {
  HIRStatus st;
  HIRBoundaryBinding binding;

  if (!builder || !out_binding ||
      (unsigned)kind > (unsigned)HIR_GRAPH_BIND_EXPORT)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (parent_node >= builder->node_count ||
      child_region >= builder->region_count ||
      parent_port >= builder->port_count || child_port >= builder->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  if (builder->binding_count == UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;

  st = hir_grow_array((void **)&builder->bindings, &builder->binding_capacity,
                      builder->binding_count + 1u, sizeof(*builder->bindings));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  binding.kind = kind;
  binding.parent_node = parent_node;
  binding.child_region = child_region;
  binding.child_role = child_role;
  binding.parent_port = parent_port;
  binding.child_port = child_port;
  builder->bindings[builder->binding_count] = binding;
  *out_binding = builder->binding_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_attribute(HIRBuilder *builder, HIRNodeId node,
                                    uint64_t key, const void *data, size_t size,
                                    HIRAttributeId *out_attribute) {
  HIRStatus st;
  HIRAttribute attr;
  uint32_t offset;

  if (!builder || !out_attribute || node >= builder->node_count ||
      (!data && size != 0))
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (builder->attribute_count == UINT32_MAX || size > UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;
  st = hir_grow_array(
      (void **)&builder->attributes, &builder->attribute_capacity,
      builder->attribute_count + 1u, sizeof(*builder->attributes));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = append_blob(builder, data, size, &offset);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  attr.node = node;
  attr.key = key;
  attr.data_offset = offset;
  attr.data_size = (uint32_t)size;
  builder->attributes[builder->attribute_count] = attr;
  *out_attribute = builder->attribute_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_add_proof_object(HIRBuilder *builder, uint64_t kind,
                                       const void *data, size_t size,
                                       HIRProofId *out_proof) {
  HIRStatus st;
  HIRProofObject proof;
  uint32_t offset;

  if (!builder || !out_proof || (!data && size != 0))
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (builder->proof_count == UINT32_MAX || size > UINT32_MAX)
    return HIR_GRAPH_STATUS_OVERFLOW;
  st = hir_grow_array((void **)&builder->proofs, &builder->proof_capacity,
                      builder->proof_count + 1u, sizeof(*builder->proofs));
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  st = append_blob(builder, data, size, &offset);
  if (st != HIR_GRAPH_STATUS_OK)
    return st;
  proof.kind = kind;
  proof.data_offset = offset;
  proof.data_size = (uint32_t)size;
  builder->proofs[builder->proof_count] = proof;
  *out_proof = builder->proof_count++;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_builder_set_source_identity(HIRBuilder *builder, HIRNodeId node,
                                          const HIRSourceIdentity *identity) {
  if (!builder || !identity || node >= builder->node_count)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (node >= builder->source_capacity)
    return HIR_GRAPH_STATUS_RANGE;
  builder->sources[node].present = true;
  builder->sources[node].value = *identity;
  return HIR_GRAPH_STATUS_OK;
}
