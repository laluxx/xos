#include "HIR/render.h"
#include "hir_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #x, __FILE__, __LINE__);   \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

#define TYPE_VALUE UINT64_C(9001)

typedef struct Buffer {
  char *data;
  size_t size;
  size_t capacity;
} Buffer;

static HIRStatus buffer_write(void *context, const char *bytes, size_t size) {
  Buffer *b = (Buffer *)context;
  size_t needed;
  size_t cap;
  char *next;
  if (!b || (!bytes && size != 0u))
    return HIR_GRAPH_STATUS_INVALID_ARGUMENT;
  if (b->size > SIZE_MAX - size - 1u)
    return HIR_GRAPH_STATUS_OVERFLOW;
  needed = b->size + size + 1u;
  if (needed > b->capacity) {
    cap = b->capacity ? b->capacity : 128u;
    while (cap < needed) {
      if (cap > SIZE_MAX / 2u)
        return HIR_GRAPH_STATUS_OVERFLOW;
      cap *= 2u;
    }
    next = (char *)realloc(b->data, cap);
    if (!next)
      return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
    b->data = next;
    b->capacity = cap;
  }
  if (size)
    memcpy(b->data + b->size, bytes, size);
  b->size += size;
  b->data[b->size] = '\0';
  return HIR_GRAPH_STATUS_OK;
}

static HIRStatus failing_write(void *context, const char *bytes, size_t size) {
  (void)context;
  (void)bytes;
  (void)size;
  return HIR_GRAPH_STATUS_OUT_OF_MEMORY;
}

typedef struct RenderFixture {
  HIRSchemaRegistry *registry;
  HIRGraph *graph;
} RenderFixture;

static RenderFixture make_fixture(void) {
  RenderFixture f;
  HIRSchemaPortDecl source_ports[] = {
      {"value",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl sink_ports[] = {
      {"input",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaDesc source_desc = {
      "const.value", HIR_GRAPH_SCHEMA_PURE, source_ports, 1u, NULL, 0u};
  HIRSchemaDesc sink_desc = {"sink", 0u, sink_ports, 1u, NULL, 0u};
  HIRSchemaId source_schema, sink_schema;
  HIRBuilder *b;
  HIRRegionDesc root_desc = {1u, HIR_GRAPH_REGION_INVALID,
                             HIR_GRAPH_NODE_INVALID, 0u};
  HIRRegionId root;
  HIRNodeId source, sink;
  HIRPortId source_port, sink_port;
  HIREdgeId edge;
  HIRPortId targets[1];
  HIRVerifyError err;

  memset(&f, 0, sizeof(f));
  f.registry = hir_schema_registry_create();
  CHECK(f.registry);
  CHECK(hir_schema_registry_add(f.registry, &source_desc, &source_schema) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_add(f.registry, &sink_desc, &sink_schema) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(f.registry) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(f.registry);
  CHECK(b);
  CHECK(hir_builder_add_region(b, &root_desc, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, source_schema, &source) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, sink_schema, &sink) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, source, 0u, &source_port) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, sink, 0u, &sink_port) == HIR_GRAPH_STATUS_OK);
  targets[0] = sink_port;
  CHECK(hir_builder_add_edge(b, root, source_port, targets, 1u, 0u, &edge) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &f.graph) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(hir_verify(f.graph, f.registry, &err));
  return f;
}

static void destroy_fixture(RenderFixture *f) {
  hir_graph_destroy(f->graph);
  hir_schema_registry_destroy(f->registry);
  memset(f, 0, sizeof(*f));
}

static void test_text_is_deterministic(void) {
  RenderFixture f = make_fixture();
  Buffer a = {0}, b = {0};
  HIRRenderWriter wa = {&a, buffer_write};
  HIRRenderWriter wb = {&b, buffer_write};
  HIRVerifyError err;
  CHECK(hir_render_text(f.graph, f.registry, &wa, &err) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_render_text(f.graph, f.registry, &wb, &err) == HIR_GRAPH_STATUS_OK);
  CHECK(a.size == b.size);
  CHECK(memcmp(a.data, b.data, a.size) == 0);
  CHECK(strstr(a.data, "hir-graph-v0.7 exact=") != NULL);
  CHECK(strstr(a.data, "node n0 schema=const.value") != NULL);
  CHECK(strstr(a.data, "edge e0") != NULL);
  free(a.data);
  free(b.data);
  destroy_fixture(&f);
}

static void test_dot_is_topology_derived(void) {
  RenderFixture f = make_fixture();
  Buffer b = {0};
  HIRRenderWriter w = {&b, buffer_write};
  HIRVerifyError err;
  CHECK(hir_render_dot(f.graph, f.registry, &w, &err) == HIR_GRAPH_STATUS_OK);
  CHECK(strstr(b.data, "digraph HIRGraph") != NULL);
  CHECK(strstr(b.data, "const.value") != NULL);
  CHECK(strstr(b.data, "n0 -> n1") != NULL);
  CHECK(strstr(b.data, "value -> input") != NULL);
  free(b.data);
  destroy_fixture(&f);
}

static void test_invalid_graph_is_not_rendered(void) {
  RenderFixture f = make_fixture();
  Buffer b = {0};
  HIRRenderWriter w = {&b, buffer_write};
  HIRVerifyError err;
  f.graph->edges[0].region = 999u;
  CHECK(hir_render_text(f.graph, f.registry, &w, &err) ==
        HIR_GRAPH_STATUS_VERIFY_FAILED);
  CHECK(err.code == HIR_GRAPH_VERIFY_EDGE_REGION_RANGE);
  CHECK(b.size == 0u);
  free(b.data);
  destroy_fixture(&f);
}

static void test_writer_failure_propagates(void) {
  RenderFixture f = make_fixture();
  HIRRenderWriter w = {NULL, failing_write};
  HIRVerifyError err;
  CHECK(hir_render_text(f.graph, f.registry, &w, &err) ==
        HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  destroy_fixture(&f);
}

static void test_cache_corruption_does_not_change_text(void) {
  RenderFixture f = make_fixture();
  Buffer before = {0}, after = {0};
  HIRRenderWriter wb = {&before, buffer_write};
  HIRRenderWriter wa = {&after, buffer_write};
  HIRVerifyError err;
  CHECK(hir_render_text(f.graph, f.registry, &wb, &err) == HIR_GRAPH_STATUS_OK);
  if (f.graph->port_count) {
    for (uint32_t i = 0; i < f.graph->port_count; ++i) {
      f.graph->port_producer_count[i] = UINT32_MAX;
      f.graph->port_consumer_count[i] = UINT32_MAX;
    }
  }
  if (f.graph->region_count) {
    for (uint32_t i = 0; i <= f.graph->region_count; ++i) {
      f.graph->region_node_offsets[i] = 0u;
      f.graph->region_port_offsets[i] = 0u;
      f.graph->region_edge_offsets[i] = 0u;
    }
  }
  CHECK(hir_render_text(f.graph, f.registry, &wa, &err) == HIR_GRAPH_STATUS_OK);
  CHECK(before.size == after.size);
  CHECK(memcmp(before.data, after.data, before.size) == 0);
  free(before.data);
  free(after.data);
  destroy_fixture(&f);
}
int main(void) {
  puts("test_text_is_deterministic");
  test_text_is_deterministic();
  puts("test_dot_is_topology_derived");
  test_dot_is_topology_derived();
  puts("test_invalid_graph_is_not_rendered");
  test_invalid_graph_is_not_rendered();
  puts("test_writer_failure_propagates");
  test_writer_failure_propagates();
  puts("test_cache_corruption_does_not_change_text");
  test_cache_corruption_does_not_change_text();
  puts("HIR graph v0.7 renderer: all tests passed");
  return 0;
}
