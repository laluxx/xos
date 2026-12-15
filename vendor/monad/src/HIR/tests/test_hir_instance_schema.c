#include "HIR/graph.h"
#include "hir_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(e)                                                               \
  do {                                                                         \
    if (!(e)) {                                                                \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #e);             \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

static HIRPortType value(uint64_t type) {
  return (HIRPortType){HIR_GRAPH_PORT_VALUE, type, HIR_GRAPH_MULT_UNRESTRICTED,
                       HIR_GRAPH_PHASE_RUNTIME};
}

static void test_polymorphic_variadic_instance(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  CHECK(r);
  HIRSchemaPortGroupDecl ports[] = {
      {.port = {"operand",
                HIR_GRAPH_PORT_IN,
                {HIR_GRAPH_PORT_VALUE, HIR_GRAPH_TYPE_INVALID,
                 HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME}},
       .flags = HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD |
                HIR_GRAPH_SCHEMA_PORT_VARIADIC,
       .min_count = 1,
       .max_count = HIR_GRAPH_SCHEMA_PORT_UNBOUNDED},
      {.port = {"result",
                HIR_GRAPH_PORT_OUT,
                {HIR_GRAPH_PORT_VALUE, HIR_GRAPH_TYPE_INVALID,
                 HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME}},
       .flags = HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD},
  };
  HIRSchemaInstanceDesc sd = {
      "test.poly", HIR_GRAPH_SCHEMA_PURE, ports, 2, NULL, 0};
  HIRSchemaId schema;
  CHECK(hir_schema_registry_add_instance_schema(r, &sd, &schema) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_port_group_count(r, schema) == 2);
  HIRSchemaPortGroupDecl query;
  CHECK(hir_schema_registry_port_group(r, schema, 0, &query) ==
        HIR_GRAPH_STATUS_OK);
  CHECK((query.flags & HIR_GRAPH_SCHEMA_PORT_VARIADIC) != 0);
  CHECK(query.min_count == 1 &&
        query.max_count == HIR_GRAPH_SCHEMA_PORT_UNBOUNDED);

  HIRBuilder *b = hir_builder_create(r);
  CHECK(b);
  HIRRegionId root;
  HIRRegionDesc rd = {1, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0};
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  HIRPortType operands[] = {value(10), value(20), value(30)};
  HIRPortType result = value(40);
  HIRNodePortGroup groups[] = {{operands, 3}, {&result, 1}};
  HIRNodeId node;
  CHECK(hir_builder_add_node_instance(b, root, schema, groups, 2, &node) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, schema, &node) ==
        HIR_GRAPH_STATUS_UNSUPPORTED);
  HIRPortId p0, p2, pr;
  CHECK(hir_builder_node_port_instance(b, 0, 0, 0, &p0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port_instance(b, 0, 0, 2, &p2) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port_instance(b, 0, 1, 0, &pr) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, 0, 0, &p0) == HIR_GRAPH_STATUS_UNSUPPORTED);

  /* Inputs still need producers. Create exact-typed source schemas dynamically.
   */
  HIRGraph *g = NULL;
  /* We intentionally cannot seal a valid isolated input node; this checks the
     materialized shape through the immutable read API after sealing, while
     verifier failure confirms producer completeness remains independent. */
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  HIRNodeDesc nd;
  CHECK(hir_graph_node(g, 0, &nd) == HIR_GRAPH_STATUS_OK);
  CHECK(nd.port_count == 4);
  HIRPortDesc pd;
  CHECK(hir_graph_port(g, p2, &pd) == HIR_GRAPH_STATUS_OK);
  CHECK(pd.schema_port_ordinal == 0 && pd.schema_port_instance == 2);
  CHECK(pd.type.payload == 30);
  CHECK(hir_graph_port(g, pr, &pd) == HIR_GRAPH_STATUS_OK);
  CHECK(pd.schema_port_ordinal == 1 && pd.schema_port_instance == 0);
  CHECK(pd.type.payload == 40);
  HIRVerifyError err;
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_INPUT_PRODUCER_COUNT);
  hir_graph_destroy(g);
  hir_builder_destroy(b);
  hir_schema_registry_destroy(r);
}

static void test_verifier_rechecks_group_shape(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  CHECK(r);
  HIRSchemaPortGroupDecl port = {
      .port = {"result",
               HIR_GRAPH_PORT_OUT,
               {HIR_GRAPH_PORT_VALUE, HIR_GRAPH_TYPE_INVALID,
                HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME}},
      .flags = HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD |
               HIR_GRAPH_SCHEMA_PORT_VARIADIC,
      .min_count = 2,
      .max_count = 3,
  };
  HIRSchemaInstanceDesc sd = {
      "test.outputs", HIR_GRAPH_SCHEMA_PURE, &port, 1, NULL, 0};
  HIRSchemaId schema;
  CHECK(hir_schema_registry_add_instance_schema(r, &sd, &schema) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  HIRBuilder *b = hir_builder_create(r);
  CHECK(b);
  HIRRegionDesc rd = {1, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0};
  HIRRegionId root;
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  HIRPortType outs[] = {value(1), value(2)};
  HIRNodePortGroup group = {outs, 2};
  HIRNodeId n;
  CHECK(hir_builder_add_node_instance(b, root, schema, &group, 1, &n) ==
        HIR_GRAPH_STATUS_OK);
  HIRGraph *g;
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  HIRVerifyError err;
  CHECK(hir_verify(g, r, &err));
  g->ports[g->nodes[n].first_port + 1].schema_port_instance = 7;
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_NODE_PORT_SCHEMA_MISMATCH);
  hir_graph_destroy(g);
  hir_builder_destroy(b);
  hir_schema_registry_destroy(r);
}

int main(void) {
  test_polymorphic_variadic_instance();
  test_verifier_rechecks_group_shape();
  puts("test_instance_schema: ok");
  return 0;
}
