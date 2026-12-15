#include "hir_internal.h"

static void *copy_array(const void *src, uint32_t count, size_t elem_size) {
  size_t bytes;
  void *dst;
  if (count == 0u)
    return NULL;
  if (!src || !hir_checked_mul_size((size_t)count, elem_size, &bytes))
    return NULL;
  dst = malloc(bytes);
  if (!dst)
    return NULL;
  memcpy(dst, src, bytes);
  return dst;
}

static bool add_count(uint32_t *value, uint32_t inc) {
  if (*value > UINT32_MAX - inc)
    return false;
  *value += inc;
  return true;
}

HIRStatus hir_build_indexes(HIRGraph *graph) {
  uint32_t *node_counts = NULL, *port_counts = NULL, *edge_counts = NULL;
  uint32_t *node_cursor = NULL, *port_cursor = NULL, *edge_cursor = NULL;
  size_t offset_count;

  if (!graph)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;

  if (graph->port_count) {
    graph->port_producer_count =
        (uint32_t *)calloc(graph->port_count, sizeof(uint32_t));
    graph->port_consumer_count =
        (uint32_t *)calloc(graph->port_count, sizeof(uint32_t));
    if (!graph->port_producer_count || !graph->port_consumer_count)
      return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
  }

  for (uint32_t e = 0; e < graph->edge_count; ++e) {
    const HIREdge *edge = &graph->edges[e];
    if (edge->source < graph->port_count &&
        !add_count(&graph->port_consumer_count[edge->source],
                   edge->target_count))
      return HIR_GRAPH_STATUS_OVERFLOW;
    if (edge->first_target <= graph->edge_target_count &&
        edge->target_count <= graph->edge_target_count - edge->first_target) {
      for (uint32_t i = 0; i < edge->target_count; ++i) {
        HIRPortId p = graph->edge_targets[edge->first_target + i];
        if (p < graph->port_count &&
            !add_count(&graph->port_producer_count[p], 1u))
          return HIR_GRAPH_STATUS_OVERFLOW;
      }
    }
  }

  if (!hir_checked_add_size((size_t)graph->region_count, 1u, &offset_count) ||
      offset_count > SIZE_MAX / sizeof(uint32_t))
    return HIR_GRAPH_STATUS_OVERFLOW;

  graph->region_node_offsets =
      (uint32_t *)calloc(offset_count, sizeof(uint32_t));
  graph->region_port_offsets =
      (uint32_t *)calloc(offset_count, sizeof(uint32_t));
  graph->region_edge_offsets =
      (uint32_t *)calloc(offset_count, sizeof(uint32_t));
  if ((graph->region_count != 0u) &&
      (!graph->region_node_offsets || !graph->region_port_offsets ||
       !graph->region_edge_offsets))
    return HIR_GRAPH_STATUS_OUT_OF_MEMORY;

  if (graph->region_count) {
    node_counts = (uint32_t *)calloc(graph->region_count, sizeof(uint32_t));
    port_counts = (uint32_t *)calloc(graph->region_count, sizeof(uint32_t));
    edge_counts = (uint32_t *)calloc(graph->region_count, sizeof(uint32_t));
    node_cursor = (uint32_t *)calloc(graph->region_count, sizeof(uint32_t));
    port_cursor = (uint32_t *)calloc(graph->region_count, sizeof(uint32_t));
    edge_cursor = (uint32_t *)calloc(graph->region_count, sizeof(uint32_t));
    if (!node_counts || !port_counts || !edge_counts || !node_cursor ||
        !port_cursor || !edge_cursor)
      goto oom;
  }

  for (uint32_t i = 0; i < graph->node_count; ++i)
    if (graph->nodes[i].region < graph->region_count &&
        !add_count(&node_counts[graph->nodes[i].region], 1u))
      goto overflow;
  for (uint32_t i = 0; i < graph->port_count; ++i)
    if (graph->ports[i].region < graph->region_count &&
        !add_count(&port_counts[graph->ports[i].region], 1u))
      goto overflow;
  for (uint32_t i = 0; i < graph->edge_count; ++i)
    if (graph->edges[i].region < graph->region_count &&
        !add_count(&edge_counts[graph->edges[i].region], 1u))
      goto overflow;

  for (uint32_t r = 0; r < graph->region_count; ++r) {
    graph->region_node_offsets[r + 1u] =
        graph->region_node_offsets[r] + node_counts[r];
    graph->region_port_offsets[r + 1u] =
        graph->region_port_offsets[r] + port_counts[r];
    graph->region_edge_offsets[r + 1u] =
        graph->region_edge_offsets[r] + edge_counts[r];
    node_cursor[r] = graph->region_node_offsets[r];
    port_cursor[r] = graph->region_port_offsets[r];
    edge_cursor[r] = graph->region_edge_offsets[r];
  }

  if (graph->node_count) {
    graph->region_node_ids = (HIRNodeId *)malloc(
        (size_t)graph->node_count * sizeof(*graph->region_node_ids));
    if (!graph->region_node_ids)
      goto oom;
  }
  if (graph->port_count) {
    graph->region_port_ids = (HIRPortId *)malloc(
        (size_t)graph->port_count * sizeof(*graph->region_port_ids));
    if (!graph->region_port_ids)
      goto oom;
  }
  if (graph->edge_count) {
    graph->region_edge_ids = (HIREdgeId *)malloc(
        (size_t)graph->edge_count * sizeof(*graph->region_edge_ids));
    if (!graph->region_edge_ids)
      goto oom;
  }

  for (uint32_t i = 0; i < graph->node_count; ++i) {
    HIRRegionId r = graph->nodes[i].region;
    if (r < graph->region_count)
      graph->region_node_ids[node_cursor[r]++] = i;
  }
  for (uint32_t i = 0; i < graph->port_count; ++i) {
    HIRRegionId r = graph->ports[i].region;
    if (r < graph->region_count)
      graph->region_port_ids[port_cursor[r]++] = i;
  }
  for (uint32_t i = 0; i < graph->edge_count; ++i) {
    HIRRegionId r = graph->edges[i].region;
    if (r < graph->region_count)
      graph->region_edge_ids[edge_cursor[r]++] = i;
  }

  free(node_counts);
  free(port_counts);
  free(edge_counts);
  free(node_cursor);
  free(port_cursor);
  free(edge_cursor);
  return HIR_GRAPH_STATUS_OK;

overflow:
  free(node_counts);
  free(port_counts);
  free(edge_counts);
  free(node_cursor);
  free(port_cursor);
  free(edge_cursor);
  return HIR_GRAPH_STATUS_OVERFLOW;
oom:
  free(node_counts);
  free(port_counts);
  free(edge_counts);
  free(node_cursor);
  free(port_cursor);
  free(edge_cursor);
  return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
}

HIRStatus hir_builder_seal(const HIRBuilder *builder, HIRGraph **out_graph) {
  HIRGraph *graph;
  HIRStatus st;

  if (!builder || !out_graph || !builder->registry)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (!builder->registry->frozen)
    return HIR_GRAPH_STATUS_NOT_FROZEN;

  graph = (HIRGraph *)calloc(1u, sizeof(*graph));
  if (!graph)
    return HIR_GRAPH_STATUS_OUT_OF_MEMORY;

#define COPY_FIELD(name, count_field)                                          \
  do {                                                                         \
    graph->name = copy_array(builder->name, builder->count_field,              \
                             sizeof(*builder->name));                          \
    graph->count_field = builder->count_field;                                 \
    if (builder->count_field && !graph->name)                                  \
      goto oom;                                                                \
  } while (0)

  COPY_FIELD(regions, region_count);
  COPY_FIELD(nodes, node_count);
  COPY_FIELD(ports, port_count);
  COPY_FIELD(edges, edge_count);
  COPY_FIELD(edge_targets, edge_target_count);
  COPY_FIELD(bindings, binding_count);
  COPY_FIELD(exits, exit_count);
  COPY_FIELD(attributes, attribute_count);
  COPY_FIELD(proofs, proof_count);
#undef COPY_FIELD

  if (builder->blob_size) {
    graph->blob = (uint8_t *)copy_array(builder->blob, builder->blob_size,
                                        sizeof(uint8_t));
    if (!graph->blob)
      goto oom;
  }
  graph->blob_size = builder->blob_size;

  if (builder->node_count) {
    graph->sources = (HIRSourceIdentitySlot *)copy_array(
        builder->sources, builder->node_count, sizeof(*builder->sources));
    if (!graph->sources)
      goto oom;
  }

  memcpy(graph->schema_digest, builder->registry->digest,
         HIR_GRAPH_SHA256_SIZE);
  st = hir_build_indexes(graph);
  if (st != HIR_GRAPH_STATUS_OK) {
    hir_graph_destroy(graph);
    return st;
  }
  hir_compute_exact_hash(graph);
  *out_graph = graph;
  return HIR_GRAPH_STATUS_OK;

oom:
  hir_graph_destroy(graph);
  return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
}

void hir_graph_destroy(HIRGraph *graph) {
  if (!graph)
    return;
  free(graph->regions);
  free(graph->nodes);
  free(graph->ports);
  free(graph->edges);
  free(graph->edge_targets);
  free(graph->bindings);
  free(graph->exits);
  free(graph->attributes);
  free(graph->proofs);
  free(graph->blob);
  free(graph->sources);
  free(graph->port_producer_count);
  free(graph->port_consumer_count);
  free(graph->region_node_offsets);
  free(graph->region_node_ids);
  free(graph->region_port_offsets);
  free(graph->region_port_ids);
  free(graph->region_edge_offsets);
  free(graph->region_edge_ids);
  memset(graph, 0, sizeof(*graph));
  free(graph);
}

size_t hir_graph_region_count(const HIRGraph *graph) {
  return graph ? graph->region_count : 0u;
}
size_t hir_graph_node_count(const HIRGraph *graph) {
  return graph ? graph->node_count : 0u;
}
size_t hir_graph_port_count(const HIRGraph *graph) {
  return graph ? graph->port_count : 0u;
}
size_t hir_graph_edge_count(const HIRGraph *graph) {
  return graph ? graph->edge_count : 0u;
}
size_t hir_graph_binding_count(const HIRGraph *graph) {
  return graph ? graph->binding_count : 0u;
}
size_t hir_graph_exit_count(const HIRGraph *graph) {
  return graph ? graph->exit_count : 0u;
}
const uint8_t *hir_graph_exact_hash(const HIRGraph *graph) {
  return graph ? graph->exact_hash : NULL;
}
const uint8_t *hir_graph_schema_digest(const HIRGraph *graph) {
  return graph ? graph->schema_digest : NULL;
}

size_t hir_graph_attribute_count(const HIRGraph *graph) {
  return graph ? graph->attribute_count : 0u;
}

size_t hir_graph_proof_count(const HIRGraph *graph) {
  return graph ? graph->proof_count : 0u;
}

HIRStatus hir_graph_region(const HIRGraph *graph, HIRRegionId region,
                           HIRRegionDesc *out_desc) {
  const HIRRegion *r;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (region >= graph->region_count)
    return HIR_GRAPH_STATUS_RANGE;
  r = &graph->regions[region];
  out_desc->kind = r->kind;
  out_desc->parent = r->parent;
  out_desc->owner_node = r->owner_node;
  out_desc->owner_role = r->owner_role;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_node(const HIRGraph *graph, HIRNodeId node,
                         HIRNodeDesc *out_desc) {
  const HIRNode *n;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (node >= graph->node_count)
    return HIR_GRAPH_STATUS_RANGE;
  n = &graph->nodes[node];
  out_desc->region = n->region;
  out_desc->schema = n->schema;
  out_desc->first_port = n->first_port;
  out_desc->port_count = n->port_count;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_port(const HIRGraph *graph, HIRPortId port,
                         HIRPortDesc *out_desc) {
  const HIRPort *p;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (port >= graph->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  p = &graph->ports[port];
  out_desc->owner_kind = p->owner_kind;
  out_desc->owner = p->owner;
  out_desc->region = p->region;
  out_desc->polarity = p->polarity;
  out_desc->type = p->type;
  out_desc->boundary_kind = p->boundary_kind;
  out_desc->exit_id = p->exit_id;
  out_desc->ordinal = p->ordinal;
  out_desc->schema_port_ordinal = p->schema_port_ordinal;
  out_desc->schema_port_instance = p->schema_port_instance;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_edge(const HIRGraph *graph, HIREdgeId edge,
                         HIREdgeDesc *out_desc) {
  const HIREdge *e;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (edge >= graph->edge_count)
    return HIR_GRAPH_STATUS_RANGE;
  e = &graph->edges[edge];
  out_desc->region = e->region;
  out_desc->source = e->source;
  out_desc->target_count = e->target_count;
  out_desc->role = e->role;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_edge_target(const HIRGraph *graph, HIREdgeId edge,
                                uint32_t target_index, HIRPortId *out_port) {
  const HIREdge *e;
  if (!graph || !out_port)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (edge >= graph->edge_count)
    return HIR_GRAPH_STATUS_RANGE;
  e = &graph->edges[edge];
  if (target_index >= e->target_count ||
      e->first_target > graph->edge_target_count ||
      e->target_count > graph->edge_target_count - e->first_target)
    return HIR_GRAPH_STATUS_RANGE;
  *out_port = graph->edge_targets[e->first_target + target_index];
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_binding(const HIRGraph *graph, HIRBoundaryBindingId binding,
                            HIRBoundaryBindingDesc *out_desc) {
  const HIRBoundaryBinding *b;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (binding >= graph->binding_count)
    return HIR_GRAPH_STATUS_RANGE;
  b = &graph->bindings[binding];
  out_desc->kind = b->kind;
  out_desc->parent_node = b->parent_node;
  out_desc->child_region = b->child_region;
  out_desc->child_role = b->child_role;
  out_desc->parent_port = b->parent_port;
  out_desc->child_port = b->child_port;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_exit(const HIRGraph *graph, HIRExitId exit_id,
                         HIRExitDesc *out_desc) {
  const HIRExit *e;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (exit_id >= graph->exit_count)
    return HIR_GRAPH_STATUS_RANGE;
  e = &graph->exits[exit_id];
  out_desc->region = e->region;
  out_desc->role = e->role;
  out_desc->first_port = e->first_port;
  out_desc->port_count = e->port_count;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_attribute(const HIRGraph *graph, HIRAttributeId attribute,
                              HIRAttributeDesc *out_desc) {
  const HIRAttribute *a;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (attribute >= graph->attribute_count)
    return HIR_GRAPH_STATUS_RANGE;
  a = &graph->attributes[attribute];
  if (a->data_offset > graph->blob_size ||
      a->data_size > graph->blob_size - a->data_offset)
    return HIR_GRAPH_STATUS_VERIFY_FAILED;
  out_desc->node = a->node;
  out_desc->key = a->key;
  out_desc->data = a->data_size ? graph->blob + a->data_offset : NULL;
  out_desc->size = a->data_size;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_proof(const HIRGraph *graph, HIRProofId proof,
                          HIRProofDesc *out_desc) {
  const HIRProofObject *p;
  if (!graph || !out_desc)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (proof >= graph->proof_count)
    return HIR_GRAPH_STATUS_RANGE;
  p = &graph->proofs[proof];
  if (p->data_offset > graph->blob_size ||
      p->data_size > graph->blob_size - p->data_offset)
    return HIR_GRAPH_STATUS_VERIFY_FAILED;
  out_desc->kind = p->kind;
  out_desc->data = p->data_size ? graph->blob + p->data_offset : NULL;
  out_desc->size = p->data_size;
  return HIR_GRAPH_STATUS_OK;
}

bool hir_graph_source_identity(const HIRGraph *graph, HIRNodeId node,
                               HIRSourceIdentity *out_identity) {
  if (!graph || !out_identity || node >= graph->node_count || !graph->sources ||
      !graph->sources[node].present)
    return false;
  *out_identity = graph->sources[node].value;
  return true;
}

HIRStatus hir_graph_input_def(const HIRGraph *graph, HIRPortId input,
                              HIREdgeId *out_edge, HIRPortId *out_source) {
  if (!graph || !out_edge || !out_source)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (input >= graph->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  if (graph->ports[input].polarity != HIR_GRAPH_PORT_IN)
    return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
  bool found = false;
  HIREdgeId found_edge = HIR_GRAPH_EDGE_INVALID;
  HIRPortId found_source = HIR_GRAPH_PORT_INVALID;
  for (uint32_t e = 0; e < graph->edge_count; ++e) {
    const HIREdge *edge = &graph->edges[e];
    if (edge->first_target > graph->edge_target_count ||
        edge->target_count > graph->edge_target_count - edge->first_target)
      return HIR_GRAPH_STATUS_VERIFY_FAILED;
    for (uint32_t i = 0; i < edge->target_count; ++i) {
      if (graph->edge_targets[edge->first_target + i] != input)
        continue;
      if (found)
        return HIR_GRAPH_STATUS_VERIFY_FAILED;
      found = true;
      found_edge = e;
      found_source = edge->source;
    }
  }
  if (!found)
    return HIR_GRAPH_STATUS_NOT_FOUND;
  *out_edge = found_edge;
  *out_source = found_source;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_output_use_count(const HIRGraph *graph, HIRPortId output,
                                     size_t *out_count) {
  if (!graph || !out_count)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (output >= graph->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  if (graph->ports[output].polarity != HIR_GRAPH_PORT_OUT)
    return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
  size_t count = 0u;
  for (uint32_t e = 0; e < graph->edge_count; ++e) {
    const HIREdge *edge = &graph->edges[e];
    if (edge->source != output)
      continue;
    if (edge->first_target > graph->edge_target_count ||
        edge->target_count > graph->edge_target_count - edge->first_target)
      return HIR_GRAPH_STATUS_VERIFY_FAILED;
    if ((size_t)edge->target_count > SIZE_MAX - count)
      return HIR_GRAPH_STATUS_OVERFLOW;
    count += edge->target_count;
  }
  *out_count = count;
  return HIR_GRAPH_STATUS_OK;
}

HIRStatus hir_graph_output_use(const HIRGraph *graph, HIRPortId output,
                               size_t use_index, HIREdgeId *out_edge,
                               HIRPortId *out_target) {
  if (!graph || !out_edge || !out_target)
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (output >= graph->port_count)
    return HIR_GRAPH_STATUS_RANGE;
  if (graph->ports[output].polarity != HIR_GRAPH_PORT_OUT)
    return HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
  size_t cursor = 0u;
  for (uint32_t e = 0; e < graph->edge_count; ++e) {
    const HIREdge *edge = &graph->edges[e];
    if (edge->source != output)
      continue;
    if (edge->first_target > graph->edge_target_count ||
        edge->target_count > graph->edge_target_count - edge->first_target)
      return HIR_GRAPH_STATUS_VERIFY_FAILED;
    for (uint32_t i = 0; i < edge->target_count; ++i, ++cursor) {
      if (cursor != use_index)
        continue;
      *out_edge = e;
      *out_target = graph->edge_targets[edge->first_target + i];
      return HIR_GRAPH_STATUS_OK;
    }
  }
  return HIR_GRAPH_STATUS_RANGE;
}
