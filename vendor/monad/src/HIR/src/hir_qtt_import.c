#include "HIR/qtt_import.h"
#include "hir_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct QttIdMapEntry {
  HIRQttId key;
  uint32_t value;
  bool used;
} QttIdMapEntry;

typedef struct QttIdMap {
  QttIdMapEntry *entries;
  size_t capacity;
  size_t count;
} QttIdMap;

typedef struct HIRQttCorrespondenceEntry {
  HIRQttSourceKind source_kind;
  HIRQttId source_id;
  HIRObjectKind object_kind;
  uint32_t object_id;
} HIRQttCorrespondenceEntry;

struct HIRQttCorrespondence {
  HIRQttCorrespondenceEntry *entries;
  uint32_t count;
  uint32_t capacity;
};

typedef struct ImportContext {
  const HIRSchemaRegistry *registry;
  const HIRQttFunctionView *view;
  HIRBuilder *builder;
  HIRQttCorrespondence *corr;
  HIRQttImportError *error;

  QttIdMap region_index;
  QttIdMap node_index;
  QttIdMap region_import_index;
  QttIdMap exit_index;
  QttIdMap exit_port_index;
  QttIdMap edge_index;
  QttIdMap binding_index;
  QttIdMap facet_index;
  QttIdMap proof_index;

  QttIdMap region_object;
  QttIdMap node_object;
  QttIdMap region_import_object;
  QttIdMap exit_object;
  QttIdMap exit_port_object;

  uint8_t *region_state;
  uint8_t *node_state;
} ImportContext;

static uint64_t qtt_hash64(uint64_t x) {
  x ^= x >> 30;
  x *= UINT64_C(0xbf58476d1ce4e5b9);
  x ^= x >> 27;
  x *= UINT64_C(0x94d049bb133111eb);
  x ^= x >> 31;
  return x;
}

static bool qtt_next_pow2(size_t n, size_t *out) {
  size_t v = 8u;
  if (!out)
    return false;
  while (v < n) {
    if (v > SIZE_MAX / 2u)
      return false;
    v *= 2u;
  }
  *out = v;
  return true;
}

static bool qtt_id_map_init(QttIdMap *map, size_t expected) {
  size_t needed;
  if (!map)
    return false;
  memset(map, 0, sizeof(*map));
  if (expected == 0u)
    return true;
  if (expected > SIZE_MAX / 2u)
    return false;
  needed = expected * 2u;
  if (!qtt_next_pow2(needed, &map->capacity))
    return false;
  map->entries = (QttIdMapEntry *)calloc(map->capacity, sizeof(*map->entries));
  return map->entries != NULL;
}

static void qtt_id_map_destroy(QttIdMap *map) {
  if (!map)
    return;
  free(map->entries);
  memset(map, 0, sizeof(*map));
}

static bool qtt_id_map_insert(QttIdMap *map, HIRQttId key, uint32_t value) {
  size_t mask;
  size_t slot;
  if (!map || key == HIR_GRAPH_QTT_ID_INVALID || map->capacity == 0u)
    return false;
  mask = map->capacity - 1u;
  slot = (size_t)qtt_hash64(key) & mask;
  for (size_t probe = 0; probe < map->capacity; ++probe) {
    QttIdMapEntry *entry = &map->entries[slot];
    if (!entry->used) {
      entry->used = true;
      entry->key = key;
      entry->value = value;
      ++map->count;
      return true;
    }
    if (entry->key == key)
      return false;
    slot = (slot + 1u) & mask;
  }
  return false;
}

static bool qtt_id_map_get(const QttIdMap *map, HIRQttId key, uint32_t *out) {
  size_t mask;
  size_t slot;
  if (!map || !out || key == HIR_GRAPH_QTT_ID_INVALID || map->capacity == 0u)
    return false;
  mask = map->capacity - 1u;
  slot = (size_t)qtt_hash64(key) & mask;
  for (size_t probe = 0; probe < map->capacity; ++probe) {
    const QttIdMapEntry *entry = &map->entries[slot];
    if (!entry->used)
      return false;
    if (entry->key == key) {
      *out = entry->value;
      return true;
    }
    slot = (slot + 1u) & mask;
  }
  return false;
}

static void import_error_clear(HIRQttImportError *error) {
  if (!error)
    return;
  memset(error, 0, sizeof(*error));
  error->code = HIR_GRAPH_QTT_IMPORT_OK;
  error->source_kind = HIR_GRAPH_QTT_SOURCE_FUNCTION;
  error->source_id = HIR_GRAPH_QTT_ID_INVALID;
  error->hir_status = HIR_GRAPH_STATUS_OK;
}

static bool import_fail(ImportContext *ctx, HIRQttImportCode code,
                        HIRQttSourceKind kind, HIRQttId id, HIRStatus status) {
  if (ctx && ctx->error) {
    ctx->error->code = code;
    ctx->error->source_kind = kind;
    ctx->error->source_id = id;
    ctx->error->hir_status = status;
  }
  return false;
}

static HIRQttCorrespondence *corr_create(void) {
  return (HIRQttCorrespondence *)calloc(1u, sizeof(HIRQttCorrespondence));
}

static int corr_entry_compare(const void *lhs, const void *rhs) {
  const HIRQttCorrespondenceEntry *a = (const HIRQttCorrespondenceEntry *)lhs;
  const HIRQttCorrespondenceEntry *b = (const HIRQttCorrespondenceEntry *)rhs;
  if (a->source_kind < b->source_kind)
    return -1;
  if (a->source_kind > b->source_kind)
    return 1;
  if (a->source_id < b->source_id)
    return -1;
  if (a->source_id > b->source_id)
    return 1;
  return 0;
}

static void corr_finalize(HIRQttCorrespondence *corr) {
  if (!corr || corr->count < 2u)
    return;
  qsort(corr->entries, corr->count, sizeof(*corr->entries), corr_entry_compare);
}

static bool corr_add(ImportContext *ctx, HIRQttSourceKind source_kind,
                     HIRQttId source_id, HIRObjectKind object_kind,
                     uint32_t object_id) {
  HIRStatus st;
  HIRQttCorrespondenceEntry *entry;
  if (!ctx || !ctx->corr)
    return false;
  if (ctx->corr->count == UINT32_MAX)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                       source_kind, source_id, HIR_GRAPH_STATUS_OVERFLOW);
  st = hir_grow_array((void **)&ctx->corr->entries, &ctx->corr->capacity,
                      ctx->corr->count + 1u, sizeof(*ctx->corr->entries));
  if (st != HIR_GRAPH_STATUS_OK)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                       source_kind, source_id, st);
  entry = &ctx->corr->entries[ctx->corr->count++];
  entry->source_kind = source_kind;
  entry->source_id = source_id;
  entry->object_kind = object_kind;
  entry->object_id = object_id;
  return true;
}

void hir_qtt_correspondence_destroy(HIRQttCorrespondence *correspondence) {
  if (!correspondence)
    return;
  free(correspondence->entries);
  memset(correspondence, 0, sizeof(*correspondence));
  free(correspondence);
}

size_t
hir_qtt_correspondence_count(const HIRQttCorrespondence *correspondence) {
  return correspondence ? correspondence->count : 0u;
}

bool hir_qtt_correspondence_lookup(const HIRQttCorrespondence *correspondence,
                                   HIRQttSourceKind source_kind,
                                   HIRQttId source_id, HIRObjectKind *out_kind,
                                   uint32_t *out_id) {
  size_t lo = 0u;
  size_t hi;
  if (!correspondence || !out_kind || !out_id)
    return false;
  hi = correspondence->count;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2u;
    const HIRQttCorrespondenceEntry *entry = &correspondence->entries[mid];
    if (entry->source_kind < source_kind ||
        (entry->source_kind == source_kind && entry->source_id < source_id)) {
      lo = mid + 1u;
    } else {
      hi = mid;
    }
  }
  if (lo >= correspondence->count)
    return false;
  if (correspondence->entries[lo].source_kind != source_kind ||
      correspondence->entries[lo].source_id != source_id)
    return false;
  *out_kind = correspondence->entries[lo].object_kind;
  *out_id = correspondence->entries[lo].object_id;
  return true;
}

static bool array_ok(const void *ptr, size_t count) {
  return count == 0u || ptr != NULL;
}

static bool size_fits_u32(size_t n) { return n <= (size_t)UINT32_MAX; }

static bool init_source_map(ImportContext *ctx, QttIdMap *map, size_t count,
                            HIRQttSourceKind kind) {
  if (!qtt_id_map_init(map, count))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE, kind,
                       HIR_GRAPH_QTT_ID_INVALID,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  return true;
}

static bool insert_source_id(ImportContext *ctx, QttIdMap *map, HIRQttId id,
                             uint32_t index, HIRQttSourceKind kind) {
  if (id == HIR_GRAPH_QTT_ID_INVALID)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT, kind, id,
                       HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  if (!qtt_id_map_insert(map, id, index))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID, kind, id,
                       HIR_GRAPH_STATUS_OK);
  return true;
}

static bool prepare_source_maps(ImportContext *ctx) {
  const HIRQttFunctionView *v = ctx->view;

  if (!init_source_map(ctx, &ctx->region_index, v->region_count,
                       HIR_GRAPH_QTT_SOURCE_REGION) ||
      !init_source_map(ctx, &ctx->node_index, v->node_count,
                       HIR_GRAPH_QTT_SOURCE_NODE) ||
      !init_source_map(ctx, &ctx->region_import_index, v->region_import_count,
                       HIR_GRAPH_QTT_SOURCE_REGION_IMPORT) ||
      !init_source_map(ctx, &ctx->exit_index, v->exit_count,
                       HIR_GRAPH_QTT_SOURCE_EXIT) ||
      !init_source_map(ctx, &ctx->exit_port_index, v->exit_port_count,
                       HIR_GRAPH_QTT_SOURCE_EXIT_PORT) ||
      !init_source_map(ctx, &ctx->edge_index, v->edge_count,
                       HIR_GRAPH_QTT_SOURCE_EDGE) ||
      !init_source_map(ctx, &ctx->binding_index, v->binding_count,
                       HIR_GRAPH_QTT_SOURCE_BINDING) ||
      !init_source_map(ctx, &ctx->facet_index, v->facet_count,
                       HIR_GRAPH_QTT_SOURCE_FACET) ||
      !init_source_map(ctx, &ctx->proof_index, v->proof_count,
                       HIR_GRAPH_QTT_SOURCE_PROOF) ||
      !qtt_id_map_init(&ctx->region_object, v->region_count) ||
      !qtt_id_map_init(&ctx->node_object, v->node_count) ||
      !qtt_id_map_init(&ctx->region_import_object, v->region_import_count) ||
      !qtt_id_map_init(&ctx->exit_object, v->exit_count) ||
      !qtt_id_map_init(&ctx->exit_port_object, v->exit_port_count)) {
    if (ctx->error && ctx->error->code == HIR_GRAPH_QTT_IMPORT_OK)
      import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                  HIR_GRAPH_QTT_SOURCE_FUNCTION, v->function_id,
                  HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    return false;
  }

  for (uint32_t i = 0; i < (uint32_t)v->region_count; ++i)
    if (!insert_source_id(ctx, &ctx->region_index, v->regions[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_REGION))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->node_count; ++i)
    if (!insert_source_id(ctx, &ctx->node_index, v->nodes[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_NODE))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->region_import_count; ++i)
    if (!insert_source_id(ctx, &ctx->region_import_index,
                          v->region_imports[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_REGION_IMPORT))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->exit_count; ++i)
    if (!insert_source_id(ctx, &ctx->exit_index, v->exits[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_EXIT))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->exit_port_count; ++i)
    if (!insert_source_id(ctx, &ctx->exit_port_index, v->exit_ports[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_EXIT_PORT))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->edge_count; ++i)
    if (!insert_source_id(ctx, &ctx->edge_index, v->edges[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_EDGE))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->binding_count; ++i)
    if (!insert_source_id(ctx, &ctx->binding_index, v->bindings[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_BINDING))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->facet_count; ++i)
    if (!insert_source_id(ctx, &ctx->facet_index, v->facets[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_FACET))
      return false;
  for (uint32_t i = 0; i < (uint32_t)v->proof_count; ++i)
    if (!insert_source_id(ctx, &ctx->proof_index, v->proofs[i].id, i,
                          HIR_GRAPH_QTT_SOURCE_PROOF))
      return false;
  return true;
}

static bool create_region(ImportContext *ctx, uint32_t index);

static bool create_node(ImportContext *ctx, uint32_t index) {
  const HIRQttNodeRecord *src;
  uint32_t region_index;
  uint32_t existing;
  HIRRegionId region;
  HIRSchemaId schema;
  HIRNodeId node;
  HIRStatus st;

  if (index >= ctx->view->node_count)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                       HIR_GRAPH_QTT_SOURCE_NODE, HIR_GRAPH_QTT_ID_INVALID,
                       HIR_GRAPH_STATUS_RANGE);
  if (ctx->node_state[index] == 2u)
    return true;
  src = &ctx->view->nodes[index];
  if (ctx->node_state[index] == 1u)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DEPENDENCY_CYCLE,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id, HIR_GRAPH_STATUS_OK);
  ctx->node_state[index] = 1u;

  if (!src->schema_name || !src->schema_name[0])
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id,
                       HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  if (!qtt_id_map_get(&ctx->region_index, src->region, &region_index))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id,
                       HIR_GRAPH_STATUS_NOT_FOUND);
  if (!create_region(ctx, region_index))
    return false;
  if (!qtt_id_map_get(&ctx->region_object, src->region, &existing))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id,
                       HIR_GRAPH_STATUS_NOT_FOUND);
  region = (HIRRegionId)existing;

  st = hir_schema_registry_find(ctx->registry, src->schema_name, &schema);
  if (st != HIR_GRAPH_STATUS_OK)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id, st);
  st = hir_builder_add_node(ctx->builder, region, schema, &node);
  if (st != HIR_GRAPH_STATUS_OK)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id, st);
  if (src->has_source_identity) {
    st = hir_builder_set_source_identity(ctx->builder, node,
                                         &src->source_identity);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_NODE, src->id, st);
  }
  if (!qtt_id_map_insert(&ctx->node_object, src->id, node))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID,
                       HIR_GRAPH_QTT_SOURCE_NODE, src->id, HIR_GRAPH_STATUS_OK);
  if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_NODE, src->id, HIR_GRAPH_OBJECT_NODE,
                node))
    return false;
  ctx->node_state[index] = 2u;
  return true;
}

static bool create_region(ImportContext *ctx, uint32_t index) {
  const HIRQttRegionRecord *src;
  HIRRegionDesc desc;
  uint32_t ref_index;
  uint32_t object;
  HIRRegionId region;
  HIRStatus st;

  if (index >= ctx->view->region_count)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                       HIR_GRAPH_QTT_SOURCE_REGION, HIR_GRAPH_QTT_ID_INVALID,
                       HIR_GRAPH_STATUS_RANGE);
  if (ctx->region_state[index] == 2u)
    return true;
  src = &ctx->view->regions[index];
  if (ctx->region_state[index] == 1u)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DEPENDENCY_CYCLE,
                       HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                       HIR_GRAPH_STATUS_OK);
  ctx->region_state[index] = 1u;

  memset(&desc, 0, sizeof(desc));
  desc.kind = src->kind;
  desc.parent = HIR_GRAPH_REGION_INVALID;
  desc.owner_node = HIR_GRAPH_NODE_INVALID;
  desc.owner_role = src->owner_role;

  if (src->parent_region == HIR_GRAPH_QTT_ID_INVALID) {
    if (src->owner_node != HIR_GRAPH_QTT_ID_INVALID)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
                         HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                         HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  } else {
    if (src->owner_node == HIR_GRAPH_QTT_ID_INVALID)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
                         HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                         HIR_GRAPH_STATUS_INVALID_ARGUMENT);
    if (!qtt_id_map_get(&ctx->region_index, src->parent_region, &ref_index))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    if (!create_region(ctx, ref_index))
      return false;
    if (!qtt_id_map_get(&ctx->region_object, src->parent_region, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    desc.parent = (HIRRegionId)object;

    if (!qtt_id_map_get(&ctx->node_index, src->owner_node, &ref_index))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    if (!create_node(ctx, ref_index))
      return false;
    if (!qtt_id_map_get(&ctx->node_object, src->owner_node, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    desc.owner_node = (HIRNodeId)object;
  }

  st = hir_builder_add_region(ctx->builder, &desc, &region);
  if (st != HIR_GRAPH_STATUS_OK)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                       HIR_GRAPH_QTT_SOURCE_REGION, src->id, st);
  if (!qtt_id_map_insert(&ctx->region_object, src->id, region))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID,
                       HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                       HIR_GRAPH_STATUS_OK);
  if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_REGION, src->id,
                HIR_GRAPH_OBJECT_REGION, region))
    return false;
  ctx->region_state[index] = 2u;
  return true;
}

static bool resolve_endpoint(ImportContext *ctx, const HIRQttEndpoint *endpoint,
                             HIRQttSourceKind caller_kind, HIRQttId caller_id,
                             HIRPortId *out_port) {
  uint32_t object;
  HIRStatus st;
  if (!endpoint || !out_port)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT, caller_kind,
                       caller_id, HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  switch (endpoint->kind) {
  case HIR_GRAPH_QTT_ENDPOINT_NODE_PORT: {
    HIRNodeId node;
    HIRSchemaId schema;
    uint32_t ordinal;
    if (!endpoint->port_name || !endpoint->port_name[0])
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA_PORT,
                         caller_kind, caller_id,
                         HIR_GRAPH_STATUS_INVALID_ARGUMENT);
    if (!qtt_id_map_get(&ctx->node_object, endpoint->object, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         caller_kind, caller_id, HIR_GRAPH_STATUS_NOT_FOUND);
    node = (HIRNodeId)object;
    if (node >= ctx->builder->node_count)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         caller_kind, caller_id, HIR_GRAPH_STATUS_RANGE);
    schema = ctx->builder->nodes[node].schema;
    st = hir_schema_registry_find_port(ctx->registry, schema,
                                       endpoint->port_name, &ordinal);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA_PORT,
                         caller_kind, caller_id, st);
    st = hir_builder_node_port(ctx->builder, node, ordinal, out_port);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE, caller_kind,
                         caller_id, st);
    return true;
  }
  case HIR_GRAPH_QTT_ENDPOINT_REGION_IMPORT:
    if (!qtt_id_map_get(&ctx->region_import_object, endpoint->object, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         caller_kind, caller_id, HIR_GRAPH_STATUS_NOT_FOUND);
    *out_port = (HIRPortId)object;
    return true;
  case HIR_GRAPH_QTT_ENDPOINT_EXIT_PORT:
    if (!qtt_id_map_get(&ctx->exit_port_object, endpoint->object, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         caller_kind, caller_id, HIR_GRAPH_STATUS_NOT_FOUND);
    *out_port = (HIRPortId)object;
    return true;
  }
  return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT, caller_kind,
                     caller_id, HIR_GRAPH_STATUS_INVALID_ARGUMENT);
}

static bool import_regions_and_nodes(ImportContext *ctx) {
  size_t state_bytes;
  if (!hir_checked_mul_size(ctx->view->region_count, sizeof(*ctx->region_state),
                            &state_bytes))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, ctx->view->function_id,
                       HIR_GRAPH_STATUS_OVERFLOW);
  ctx->region_state = (uint8_t *)calloc(state_bytes ? state_bytes : 1u, 1u);
  if (!ctx->region_state)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, ctx->view->function_id,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  if (!hir_checked_mul_size(ctx->view->node_count, sizeof(*ctx->node_state),
                            &state_bytes))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, ctx->view->function_id,
                       HIR_GRAPH_STATUS_OVERFLOW);
  ctx->node_state = (uint8_t *)calloc(state_bytes ? state_bytes : 1u, 1u);
  if (!ctx->node_state)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, ctx->view->function_id,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);

  for (uint32_t i = 0; i < (uint32_t)ctx->view->region_count; ++i)
    if (!create_region(ctx, i))
      return false;
  for (uint32_t i = 0; i < (uint32_t)ctx->view->node_count; ++i)
    if (!create_node(ctx, i))
      return false;
  return true;
}

static bool import_boundary_ports(ImportContext *ctx) {
  const HIRQttFunctionView *v = ctx->view;
  uint32_t object;
  HIRStatus st;

  for (uint32_t i = 0; i < (uint32_t)v->region_import_count; ++i) {
    const HIRQttRegionImportRecord *src = &v->region_imports[i];
    HIRPortId port;
    if (!qtt_id_map_get(&ctx->region_object, src->region, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_REGION_IMPORT, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    st = hir_builder_add_region_import(ctx->builder, (HIRRegionId)object,
                                       &src->type, &port);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_REGION_IMPORT, src->id, st);
    if (!qtt_id_map_insert(&ctx->region_import_object, src->id, port))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID,
                         HIR_GRAPH_QTT_SOURCE_REGION_IMPORT, src->id,
                         HIR_GRAPH_STATUS_OK);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_REGION_IMPORT, src->id,
                  HIR_GRAPH_OBJECT_PORT, port))
      return false;
  }

  for (uint32_t i = 0; i < (uint32_t)v->exit_count; ++i) {
    const HIRQttExitRecord *src = &v->exits[i];
    HIRExitId exit_id;
    if (!qtt_id_map_get(&ctx->region_object, src->region, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_EXIT, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    st = hir_builder_add_exit(ctx->builder, (HIRRegionId)object, src->role,
                              &exit_id);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_EXIT, src->id, st);
    if (!qtt_id_map_insert(&ctx->exit_object, src->id, exit_id))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID,
                         HIR_GRAPH_QTT_SOURCE_EXIT, src->id,
                         HIR_GRAPH_STATUS_OK);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_EXIT, src->id,
                  HIR_GRAPH_OBJECT_EXIT, exit_id))
      return false;
  }

  for (uint32_t i = 0; i < (uint32_t)v->exit_port_count; ++i) {
    const HIRQttExitPortRecord *src = &v->exit_ports[i];
    HIRPortId port;
    if (!qtt_id_map_get(&ctx->exit_object, src->exit_id, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_EXIT_PORT, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    st = hir_builder_add_exit_port(ctx->builder, (HIRExitId)object, &src->type,
                                   &port);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_EXIT_PORT, src->id, st);
    if (!qtt_id_map_insert(&ctx->exit_port_object, src->id, port))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID,
                         HIR_GRAPH_QTT_SOURCE_EXIT_PORT, src->id,
                         HIR_GRAPH_STATUS_OK);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_EXIT_PORT, src->id,
                  HIR_GRAPH_OBJECT_PORT, port))
      return false;
  }
  return true;
}

static bool import_facets_and_proofs(ImportContext *ctx) {
  const HIRQttFunctionView *v = ctx->view;
  uint32_t object;
  HIRStatus st;

  for (uint32_t i = 0; i < (uint32_t)v->facet_count; ++i) {
    const HIRQttFacetRecord *src = &v->facets[i];
    HIRAttributeId attr;
    if (!qtt_id_map_get(&ctx->node_object, src->node, &object))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_FACET, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    st = hir_builder_add_attribute(ctx->builder, (HIRNodeId)object, src->key,
                                   src->data, src->size, &attr);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_FACET, src->id, st);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_FACET, src->id,
                  HIR_GRAPH_OBJECT_ATTRIBUTE, attr))
      return false;
  }

  for (uint32_t i = 0; i < (uint32_t)v->proof_count; ++i) {
    const HIRQttProofRecord *src = &v->proofs[i];
    HIRProofId proof;
    st = hir_builder_add_proof_object(ctx->builder, src->kind, src->data,
                                      src->size, &proof);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_PROOF, src->id, st);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_PROOF, src->id,
                  HIR_GRAPH_OBJECT_PROOF, proof))
      return false;
    if (src->subject_node != HIR_GRAPH_QTT_ID_INVALID) {
      HIRAttributeId ignored;
      if (!qtt_id_map_get(&ctx->node_object, src->subject_node, &object))
        return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                           HIR_GRAPH_QTT_SOURCE_PROOF, src->id,
                           HIR_GRAPH_STATUS_NOT_FOUND);
      uint8_t proof_ref[4] = {(uint8_t)(proof >> 24), (uint8_t)(proof >> 16),
                              (uint8_t)(proof >> 8), (uint8_t)proof};
      st = hir_builder_add_attribute(ctx->builder, (HIRNodeId)object,
                                     src->facet_key, proof_ref,
                                     sizeof(proof_ref), &ignored);
      if (st != HIR_GRAPH_STATUS_OK)
        return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                           HIR_GRAPH_QTT_SOURCE_PROOF, src->id, st);
    }
  }
  return true;
}

static bool import_edges(ImportContext *ctx) {
  const HIRQttFunctionView *v = ctx->view;
  uint32_t region_obj;
  for (uint32_t i = 0; i < (uint32_t)v->edge_count; ++i) {
    const HIRQttEdgeRecord *src = &v->edges[i];
    HIRPortId source;
    HIRPortId *targets;
    HIREdgeId edge;
    HIRStatus st;
    size_t bytes;

    if (!src->targets || src->target_count == 0u)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
                         HIR_GRAPH_QTT_SOURCE_EDGE, src->id,
                         HIR_GRAPH_STATUS_INVALID_ARGUMENT);
    if (!qtt_id_map_get(&ctx->region_object, src->region, &region_obj))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_EDGE, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    if (!resolve_endpoint(ctx, &src->source, HIR_GRAPH_QTT_SOURCE_EDGE, src->id,
                          &source))
      return false;
    if (!hir_checked_mul_size(src->target_count, sizeof(*targets), &bytes) ||
        src->target_count > UINT32_MAX)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_EDGE, src->id,
                         HIR_GRAPH_STATUS_OVERFLOW);
    targets = (HIRPortId *)malloc(bytes);
    if (!targets)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_EDGE, src->id,
                         HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    for (size_t t = 0; t < src->target_count; ++t) {
      if (!resolve_endpoint(ctx, &src->targets[t], HIR_GRAPH_QTT_SOURCE_EDGE,
                            src->id, &targets[t])) {
        free(targets);
        return false;
      }
    }
    st = hir_builder_add_edge(ctx->builder, (HIRRegionId)region_obj, source,
                              targets, src->target_count, src->role, &edge);
    free(targets);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_EDGE, src->id, st);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_EDGE, src->id,
                  HIR_GRAPH_OBJECT_EDGE, edge))
      return false;
  }
  return true;
}

static bool import_bindings(ImportContext *ctx) {
  const HIRQttFunctionView *v = ctx->view;
  uint32_t parent_obj;
  uint32_t child_obj;
  for (uint32_t i = 0; i < (uint32_t)v->binding_count; ++i) {
    const HIRQttBindingRecord *src = &v->bindings[i];
    HIRPortId parent_port;
    HIRPortId child_port;
    HIRBoundaryBindingId binding;
    HIRStatus st;
    if (!qtt_id_map_get(&ctx->node_object, src->parent_node, &parent_obj) ||
        !qtt_id_map_get(&ctx->region_object, src->child_region, &child_obj))
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE,
                         HIR_GRAPH_QTT_SOURCE_BINDING, src->id,
                         HIR_GRAPH_STATUS_NOT_FOUND);
    if (!resolve_endpoint(ctx, &src->parent_port, HIR_GRAPH_QTT_SOURCE_BINDING,
                          src->id, &parent_port) ||
        !resolve_endpoint(ctx, &src->child_port, HIR_GRAPH_QTT_SOURCE_BINDING,
                          src->id, &child_port))
      return false;
    st = hir_builder_add_boundary_binding(
        ctx->builder, src->kind, (HIRNodeId)parent_obj, (HIRRegionId)child_obj,
        src->child_role, parent_port, child_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                         HIR_GRAPH_QTT_SOURCE_BINDING, src->id, st);
    if (!corr_add(ctx, HIR_GRAPH_QTT_SOURCE_BINDING, src->id,
                  HIR_GRAPH_OBJECT_BOUNDARY_BINDING, binding))
      return false;
  }
  return true;
}

static void import_context_destroy(ImportContext *ctx) {
  if (!ctx)
    return;
  qtt_id_map_destroy(&ctx->region_index);
  qtt_id_map_destroy(&ctx->node_index);
  qtt_id_map_destroy(&ctx->region_import_index);
  qtt_id_map_destroy(&ctx->exit_index);
  qtt_id_map_destroy(&ctx->exit_port_index);
  qtt_id_map_destroy(&ctx->edge_index);
  qtt_id_map_destroy(&ctx->binding_index);
  qtt_id_map_destroy(&ctx->facet_index);
  qtt_id_map_destroy(&ctx->proof_index);
  qtt_id_map_destroy(&ctx->region_object);
  qtt_id_map_destroy(&ctx->node_object);
  qtt_id_map_destroy(&ctx->region_import_object);
  qtt_id_map_destroy(&ctx->exit_object);
  qtt_id_map_destroy(&ctx->exit_port_object);
  free(ctx->region_state);
  free(ctx->node_state);
  ctx->region_state = NULL;
  ctx->node_state = NULL;
}

static bool validate_view_shape(ImportContext *ctx) {
  const HIRQttFunctionView *v = ctx->view;
  if (!(v->flags & HIR_GRAPH_QTT_VIEW_COMPLETE))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INCOMPLETE_VIEW,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, v->function_id,
                       HIR_GRAPH_STATUS_OK);
  if (v->function_id == HIR_GRAPH_QTT_ID_INVALID)
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, v->function_id,
                       HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  if (!array_ok(v->regions, v->region_count) ||
      !array_ok(v->nodes, v->node_count) ||
      !array_ok(v->region_imports, v->region_import_count) ||
      !array_ok(v->exits, v->exit_count) ||
      !array_ok(v->exit_ports, v->exit_port_count) ||
      !array_ok(v->edges, v->edge_count) ||
      !array_ok(v->bindings, v->binding_count) ||
      !array_ok(v->facets, v->facet_count) ||
      !array_ok(v->proofs, v->proof_count) ||
      !array_ok(v->unsupported, v->unsupported_count))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, v->function_id,
                       HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  if (!size_fits_u32(v->region_count) || !size_fits_u32(v->node_count) ||
      !size_fits_u32(v->region_import_count) || !size_fits_u32(v->exit_count) ||
      !size_fits_u32(v->exit_port_count) || !size_fits_u32(v->edge_count) ||
      !size_fits_u32(v->binding_count) || !size_fits_u32(v->facet_count) ||
      !size_fits_u32(v->proof_count))
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT,
                       HIR_GRAPH_QTT_SOURCE_FUNCTION, v->function_id,
                       HIR_GRAPH_STATUS_OVERFLOW);
  if (v->unsupported_count != 0u) {
    const HIRQttUnsupportedRecord *u = &v->unsupported[0];
    return import_fail(ctx, HIR_GRAPH_QTT_IMPORT_UNSUPPORTED_IMPORT,
                       HIR_GRAPH_QTT_SOURCE_UNSUPPORTED, u->id,
                       HIR_GRAPH_STATUS_UNSUPPORTED);
  }
  return true;
}

bool hir_qtt_import_function(const HIRSchemaRegistry *registry,
                             const HIRQttFunctionView *view,
                             HIRGraph **out_graph,
                             HIRQttCorrespondence **out_correspondence,
                             HIRQttImportError *error) {
  ImportContext ctx;
  HIRGraph *graph = NULL;
  HIRStatus st;
  HIRVerifyError verify_error;
  bool ok = false;

  import_error_clear(error);
  if (out_graph)
    *out_graph = NULL;
  if (out_correspondence)
    *out_correspondence = NULL;
  if (!registry || !view || !out_graph || !out_correspondence ||
      !hir_schema_registry_is_frozen(registry)) {
    if (error) {
      error->code = HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT;
      error->source_kind = HIR_GRAPH_QTT_SOURCE_FUNCTION;
      error->source_id = view ? view->function_id : HIR_GRAPH_QTT_ID_INVALID;
      error->hir_status = registry && !hir_schema_registry_is_frozen(registry)
                              ? HIR_GRAPH_STATUS_NOT_FROZEN
                              : HIR_GRAPH_STATUS_INVALID_ARGUMENT;
    }
    return false;
  }

  memset(&ctx, 0, sizeof(ctx));
  ctx.registry = registry;
  ctx.view = view;
  ctx.error = error;

  if (!validate_view_shape(&ctx))
    goto done;
  ctx.corr = corr_create();
  if (!ctx.corr) {
    import_fail(&ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                HIR_GRAPH_QTT_SOURCE_FUNCTION, view->function_id,
                HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    goto done;
  }
  if (!corr_add(&ctx, HIR_GRAPH_QTT_SOURCE_FUNCTION, view->function_id,
                HIR_GRAPH_OBJECT_GRAPH, 0u))
    goto done;
  if (!prepare_source_maps(&ctx))
    goto done;

  ctx.builder = hir_builder_create(registry);
  if (!ctx.builder) {
    import_fail(&ctx, HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE,
                HIR_GRAPH_QTT_SOURCE_FUNCTION, view->function_id,
                HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    goto done;
  }

  if (!import_regions_and_nodes(&ctx) || !import_boundary_ports(&ctx) ||
      !import_facets_and_proofs(&ctx) || !import_edges(&ctx) ||
      !import_bindings(&ctx))
    goto done;

  st = hir_builder_seal(ctx.builder, &graph);
  if (st != HIR_GRAPH_STATUS_OK) {
    import_fail(&ctx, HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE,
                HIR_GRAPH_QTT_SOURCE_FUNCTION, view->function_id, st);
    goto done;
  }
  memset(&verify_error, 0, sizeof(verify_error));
  if (!hir_verify(graph, registry, &verify_error)) {
    if (error) {
      error->code = HIR_GRAPH_QTT_IMPORT_VERIFY_FAILURE;
      error->source_kind = HIR_GRAPH_QTT_SOURCE_FUNCTION;
      error->source_id = view->function_id;
      error->hir_status = HIR_GRAPH_STATUS_OK;
      error->verify_error = verify_error;
    }
    goto done;
  }

  corr_finalize(ctx.corr);
  *out_graph = graph;
  graph = NULL;
  *out_correspondence = ctx.corr;
  ctx.corr = NULL;
  ok = true;

done:
  hir_graph_destroy(graph);
  hir_builder_destroy(ctx.builder);
  hir_qtt_correspondence_destroy(ctx.corr);
  import_context_destroy(&ctx);
  return ok;
}

const char *hir_qtt_import_code_name(HIRQttImportCode code) {
  switch (code) {
  case HIR_GRAPH_QTT_IMPORT_OK:
    return "ok";
  case HIR_GRAPH_QTT_IMPORT_INVALID_ARGUMENT:
    return "invalid-argument";
  case HIR_GRAPH_QTT_IMPORT_INCOMPLETE_VIEW:
    return "incomplete-view";
  case HIR_GRAPH_QTT_IMPORT_UNSUPPORTED_IMPORT:
    return "unsupported-import";
  case HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID:
    return "duplicate-source-id";
  case HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE:
    return "missing-source-reference";
  case HIR_GRAPH_QTT_IMPORT_DEPENDENCY_CYCLE:
    return "dependency-cycle";
  case HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA:
    return "unknown-schema";
  case HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA_PORT:
    return "unknown-schema-port";
  case HIR_GRAPH_QTT_IMPORT_ALLOCATION_FAILURE:
    return "allocation-failure";
  case HIR_GRAPH_QTT_IMPORT_BUILDER_FAILURE:
    return "builder-failure";
  case HIR_GRAPH_QTT_IMPORT_VERIFY_FAILURE:
    return "verify-failure";
  }
  return "unknown";
}

size_t hir_format_qtt_import_error(const HIRQttImportError *error, char *buffer,
                                   size_t buffer_size) {
  int n;
  if (!error)
    return 0u;
  if (error->code == HIR_GRAPH_QTT_IMPORT_VERIFY_FAILURE) {
    n = snprintf(buffer, buffer_size,
                 "HIR QTT import: %s source=%d:%llu verifier=%s object=%u:%u",
                 hir_qtt_import_code_name(error->code), (int)error->source_kind,
                 (unsigned long long)error->source_id,
                 hir_verify_code_name(error->verify_error.code),
                 (unsigned)error->verify_error.object_kind,
                 (unsigned)error->verify_error.object_id);
  } else {
    n = snprintf(buffer, buffer_size,
                 "HIR QTT import: %s source=%d:%llu hir-status=%d",
                 hir_qtt_import_code_name(error->code), (int)error->source_kind,
                 (unsigned long long)error->source_id, (int)error->hir_status);
  }
  return n < 0 ? 0u : (size_t)n;
}
