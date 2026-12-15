#include "hir_internal.h"
#include "hir_sha256.h"

static void hash_u32(HIRSha256 *h, uint32_t v) {
  uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8),
                  (uint8_t)v};
  hir_graph_sha256_update(h, b, sizeof(b));
}

static void hash_u64(HIRSha256 *h, uint64_t v) {
  uint8_t b[8];
  for (unsigned i = 0; i < 8u; ++i)
    b[i] = (uint8_t)(v >> (56u - 8u * i));
  hir_graph_sha256_update(h, b, sizeof(b));
}

static void hash_bool(HIRSha256 *h, bool v) {
  uint8_t b = v ? 1u : 0u;
  hir_graph_sha256_update(h, &b, 1u);
}

static void hash_bytes(HIRSha256 *h, const void *data, uint32_t size) {
  hash_u32(h, size);
  if (size)
    hir_graph_sha256_update(h, data, size);
}

static void hash_string(HIRSha256 *h, const char *s) {
  size_t n = s ? strlen(s) : 0u;
  if (n > UINT32_MAX)
    n = UINT32_MAX;
  hash_bytes(h, s, (uint32_t)n);
}

static void hash_port_type(HIRSha256 *h, const HIRPortType *t) {
  hash_u32(h, (uint32_t)t->sort);
  hash_u64(h, t->payload);
  hash_u32(h, (uint32_t)t->multiplicity);
  hash_u32(h, (uint32_t)t->phase);
}

void hir_compute_registry_digest(HIRSchemaRegistry *registry) {
  HIRSha256 h;
  static const char domain[] = "Monad.HIRGraph.SchemaRegistry.v0.7";

  hir_graph_sha256_init(&h);
  hir_graph_sha256_update(&h, domain, sizeof(domain) - 1u);
  hash_u32(&h, registry ? registry->count : 0u);
  if (registry) {
    for (uint32_t i = 0; i < registry->count; ++i) {
      const HIRSchemaOwned *s = &registry->schemas[i];
      hash_u32(&h, i);
      hash_string(&h, s->name);
      hash_u32(&h, s->flags);
      hash_u32(&h, s->port_count);
      for (uint32_t p = 0; p < s->port_count; ++p) {
        hash_u32(&h, p);
        hash_string(&h, s->ports[p].name);
        hash_u32(&h, (uint32_t)s->ports[p].polarity);
        hash_port_type(&h, &s->ports[p].type);
        hash_u32(&h, s->ports[p].flags);
        hash_u32(&h, s->ports[p].min_count);
        hash_u32(&h, s->ports[p].max_count);
      }
      hash_u32(&h, s->child_role_count);
      for (uint32_t r = 0; r < s->child_role_count; ++r) {
        hash_u32(&h, r);
        hash_string(&h, s->child_roles[r].name);
        hash_u64(&h, s->child_roles[r].role);
        hash_u32(&h, s->child_roles[r].flags);
      }
    }
  }
  hir_graph_sha256_final(&h, registry->digest);
}

void hir_compute_exact_hash(HIRGraph *graph) {
  HIRSha256 h;
  static const char domain[] = "Monad.HIRGraph.Exact.v0.7";

  hir_graph_sha256_init(&h);
  hir_graph_sha256_update(&h, domain, sizeof(domain) - 1u);
  hir_graph_sha256_update(&h, graph->schema_digest, HIR_GRAPH_SHA256_SIZE);

  hash_u32(&h, graph->region_count);
  for (uint32_t i = 0; i < graph->region_count; ++i) {
    const HIRRegion *r = &graph->regions[i];
    hash_u32(&h, i);
    hash_u32(&h, r->kind);
    hash_u32(&h, r->parent);
    hash_u32(&h, r->owner_node);
    hash_u64(&h, r->owner_role);
  }

  hash_u32(&h, graph->node_count);
  for (uint32_t i = 0; i < graph->node_count; ++i) {
    const HIRNode *n = &graph->nodes[i];
    hash_u32(&h, i);
    hash_u32(&h, n->region);
    hash_u32(&h, n->schema);
    hash_u32(&h, n->first_port);
    hash_u32(&h, n->port_count);
    hash_bool(&h, graph->sources && graph->sources[i].present);
    if (graph->sources && graph->sources[i].present) {
      const HIRSourceIdentity *s = &graph->sources[i].value;
      hash_u64(&h, s->module_fingerprint);
      hash_u64(&h, s->typed_core_fingerprint);
      hash_u32(&h, s->source_begin);
      hash_u32(&h, s->source_end);
    }
  }

  hash_u32(&h, graph->port_count);
  for (uint32_t i = 0; i < graph->port_count; ++i) {
    const HIRPort *p = &graph->ports[i];
    hash_u32(&h, i);
    hash_u32(&h, (uint32_t)p->owner_kind);
    hash_u32(&h, p->owner);
    hash_u32(&h, p->region);
    hash_u32(&h, (uint32_t)p->polarity);
    hash_port_type(&h, &p->type);
    hash_u32(&h, (uint32_t)p->boundary_kind);
    hash_u32(&h, p->exit_id);
    hash_u32(&h, p->ordinal);
    hash_u32(&h, p->schema_port_ordinal);
    hash_u32(&h, p->schema_port_instance);
  }

  hash_u32(&h, graph->edge_count);
  for (uint32_t i = 0; i < graph->edge_count; ++i) {
    const HIREdge *e = &graph->edges[i];
    hash_u32(&h, i);
    hash_u32(&h, e->region);
    hash_u32(&h, e->source);
    hash_u32(&h, e->first_target);
    hash_u32(&h, e->target_count);
    hash_u64(&h, e->role);
  }

  hash_u32(&h, graph->edge_target_count);
  for (uint32_t i = 0; i < graph->edge_target_count; ++i)
    hash_u32(&h, graph->edge_targets[i]);

  hash_u32(&h, graph->binding_count);
  for (uint32_t i = 0; i < graph->binding_count; ++i) {
    const HIRBoundaryBinding *b = &graph->bindings[i];
    hash_u32(&h, i);
    hash_u32(&h, (uint32_t)b->kind);
    hash_u32(&h, b->parent_node);
    hash_u32(&h, b->child_region);
    hash_u64(&h, b->child_role);
    hash_u32(&h, b->parent_port);
    hash_u32(&h, b->child_port);
  }

  hash_u32(&h, graph->exit_count);
  for (uint32_t i = 0; i < graph->exit_count; ++i) {
    const HIRExit *e = &graph->exits[i];
    hash_u32(&h, i);
    hash_u32(&h, e->region);
    hash_u64(&h, e->role);
    hash_u32(&h, e->first_port);
    hash_u32(&h, e->port_count);
  }

  hash_u32(&h, graph->attribute_count);
  for (uint32_t i = 0; i < graph->attribute_count; ++i) {
    const HIRAttribute *a = &graph->attributes[i];
    hash_u32(&h, i);
    hash_u32(&h, a->node);
    hash_u64(&h, a->key);
    hash_u32(&h, a->data_offset);
    hash_bytes(&h, a->data_size ? graph->blob + a->data_offset : NULL,
               a->data_size);
  }

  hash_u32(&h, graph->proof_count);
  for (uint32_t i = 0; i < graph->proof_count; ++i) {
    const HIRProofObject *p = &graph->proofs[i];
    hash_u32(&h, i);
    hash_u64(&h, p->kind);
    hash_u32(&h, p->data_offset);
    hash_bytes(&h, p->data_size ? graph->blob + p->data_offset : NULL,
               p->data_size);
  }

  hir_graph_sha256_final(&h, graph->exact_hash);
}
