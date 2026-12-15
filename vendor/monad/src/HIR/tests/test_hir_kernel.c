#include "HIR/graph.h"
#include "hir_internal.h"
#include "hir_sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TYPE_VALUE UINT64_C(0x1001)
#define TYPE_CAP UINT64_C(0x2001)
#define TYPE_PROOF UINT64_C(0x3001)
#define ROLE_BODY UINT64_C(0xB0D1)
#define ROLE_NORMAL UINT64_C(0x4E4F524D)

#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);          \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

typedef struct Fixture {
  HIRSchemaRegistry *registry;
  HIRGraph *graph;
  HIRSchemaId source_schema;
  HIRSchemaId sink_schema;
  HIRSchemaId structured_schema;
  HIRSchemaId identity_schema;
  HIRRegionId root;
  HIRRegionId child;
  HIRNodeId source;
  HIRNodeId structured;
  HIRNodeId sink;
  HIRNodeId identity;
  HIRPortId source_out;
  HIRPortId structured_in;
  HIRPortId structured_out;
  HIRPortId sink_in;
  HIRPortId child_import;
  HIRPortId identity_in;
  HIRPortId identity_out;
  HIRPortId child_exit;
  HIREdgeId root_in_edge;
  HIREdgeId root_out_edge;
  HIREdgeId child_in_edge;
  HIREdgeId child_out_edge;
} Fixture;

static HIRPortType value_type(void) {
  HIRPortType t = {HIR_GRAPH_PORT_VALUE, TYPE_VALUE,
                   HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME};
  return t;
}

static HIRSchemaId add_schema(HIRSchemaRegistry *r, const char *name,
                              uint32_t flags, const HIRSchemaPortDecl *ports,
                              size_t port_count,
                              const HIRSchemaChildRoleDecl *roles,
                              size_t role_count) {
  HIRSchemaDesc desc = {name, flags, ports, port_count, roles, role_count};
  HIRSchemaId id = HIR_GRAPH_SCHEMA_INVALID;
  CHECK(hir_schema_registry_add(r, &desc, &id) == HIR_GRAPH_STATUS_OK);
  return id;
}

static Fixture make_structured_fixture(void) {
  Fixture f;
  HIRBuilder *b;
  HIRPortType vt = value_type();
  HIRSchemaPortDecl source_ports[] = {
      {"value",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl sink_ports[] = {
      {"value",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl structured_ports[] = {
      {"input",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
      {"output",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl identity_ports[] = {
      {"input",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
      {"output",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaChildRoleDecl roles[] = {{"body", ROLE_BODY, 0u}};
  HIRRegionDesc root_desc = {1u, HIR_GRAPH_REGION_INVALID,
                             HIR_GRAPH_NODE_INVALID, 0u};
  HIRRegionDesc child_desc;
  HIRExitId exit_id;
  HIRPortId target;
  HIRBoundaryBindingId binding;

  memset(&f, 0, sizeof(f));
  f.registry = hir_schema_registry_create();
  CHECK(f.registry != NULL);
  f.source_schema = add_schema(f.registry, "test.source", HIR_GRAPH_SCHEMA_PURE,
                               source_ports, 1u, NULL, 0u);
  f.sink_schema = add_schema(f.registry, "test.sink", HIR_GRAPH_SCHEMA_PURE,
                             sink_ports, 1u, NULL, 0u);
  f.structured_schema =
      add_schema(f.registry, "test.structured", HIR_GRAPH_SCHEMA_STRUCTURED,
                 structured_ports, 2u, roles, 1u);
  f.identity_schema =
      add_schema(f.registry, "pure.identity",
                 HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL |
                     HIR_GRAPH_SCHEMA_IDENTITY,
                 identity_ports, 2u, NULL, 0u);
  CHECK(hir_schema_registry_freeze(f.registry) == HIR_GRAPH_STATUS_OK);

  b = hir_builder_create(f.registry);
  CHECK(b != NULL);
  CHECK(hir_builder_add_region(b, &root_desc, &f.root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, f.root, f.source_schema, &f.source) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, f.root, f.structured_schema, &f.structured) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, f.root, f.sink_schema, &f.sink) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, f.source, 0u, &f.source_out) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, f.structured, 0u, &f.structured_in) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, f.structured, 1u, &f.structured_out) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, f.sink, 0u, &f.sink_in) ==
        HIR_GRAPH_STATUS_OK);

  child_desc.kind = 2u;
  child_desc.parent = f.root;
  child_desc.owner_node = f.structured;
  child_desc.owner_role = ROLE_BODY;
  CHECK(hir_builder_add_region(b, &child_desc, &f.child) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_region_import(b, f.child, &vt, &f.child_import) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, f.child, f.identity_schema, &f.identity) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, f.identity, 0u, &f.identity_in) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, f.identity, 1u, &f.identity_out) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_exit(b, f.child, ROLE_NORMAL, &exit_id) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_exit_port(b, exit_id, &vt, &f.child_exit) ==
        HIR_GRAPH_STATUS_OK);

  target = f.structured_in;
  CHECK(hir_builder_add_edge(b, f.root, f.source_out, &target, 1u, 0u,
                             &f.root_in_edge) == HIR_GRAPH_STATUS_OK);
  target = f.sink_in;
  CHECK(hir_builder_add_edge(b, f.root, f.structured_out, &target, 1u, 0u,
                             &f.root_out_edge) == HIR_GRAPH_STATUS_OK);
  target = f.identity_in;
  CHECK(hir_builder_add_edge(b, f.child, f.child_import, &target, 1u, 0u,
                             &f.child_in_edge) == HIR_GRAPH_STATUS_OK);
  target = f.child_exit;
  CHECK(hir_builder_add_edge(b, f.child, f.identity_out, &target, 1u, 0u,
                             &f.child_out_edge) == HIR_GRAPH_STATUS_OK);

  CHECK(hir_builder_add_boundary_binding(
            b, HIR_GRAPH_BIND_IMPORT, f.structured, f.child, ROLE_BODY,
            f.structured_in, f.child_import, &binding) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_boundary_binding(
            b, HIR_GRAPH_BIND_EXPORT, f.structured, f.child, ROLE_BODY,
            f.structured_out, f.child_exit, &binding) == HIR_GRAPH_STATUS_OK);

  CHECK(hir_builder_seal(b, &f.graph) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  return f;
}

static void destroy_fixture(Fixture *f) {
  hir_graph_destroy(f->graph);
  hir_schema_registry_destroy(f->registry);
  memset(f, 0, sizeof(*f));
}

static void expect_verify(Fixture *f, bool expected, HIRVerifyCode code) {
  HIRVerifyError err;
  bool ok = hir_verify(f->graph, f->registry, &err);
  char buf[256];
  if (ok != expected || (!expected && err.code != code)) {
    hir_format_verify_error(&err, buf, sizeof(buf));
    fprintf(stderr, "unexpected verifier result: %s\n", buf);
    exit(1);
  }
}

static void test_sha256(void) {
  HIRSha256 h;
  uint8_t out[32];
  static const uint8_t expected[32] = {
      0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40,
      0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17,
      0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};
  hir_graph_sha256_init(&h);
  hir_graph_sha256_update(&h, "abc", 3u);
  hir_graph_sha256_final(&h, out);
  CHECK(memcmp(out, expected, sizeof(out)) == 0);
}

static void test_valid_structured_graph(void) {
  Fixture f = make_structured_fixture();
  expect_verify(&f, true, HIR_GRAPH_VERIFY_OK);
  CHECK(hir_graph_region_count(f.graph) == 2u);
  CHECK(hir_graph_node_count(f.graph) == 4u);
  CHECK(hir_graph_binding_count(f.graph) == 2u);
  CHECK(hir_graph_exact_hash(f.graph) != NULL);
  destroy_fixture(&f);
}

static void test_exact_hash_deterministic(void) {
  Fixture a = make_structured_fixture();
  Fixture b = make_structured_fixture();
  CHECK(memcmp(hir_graph_exact_hash(a.graph), hir_graph_exact_hash(b.graph),
               HIR_GRAPH_SHA256_SIZE) == 0);
  CHECK(memcmp(hir_schema_registry_digest(a.registry),
               hir_schema_registry_digest(b.registry),
               HIR_GRAPH_SHA256_SIZE) == 0);
  destroy_fixture(&a);
  destroy_fixture(&b);
}

static void test_cross_region_rejected(void) {
  Fixture f = make_structured_fixture();
  f.graph->edge_targets[f.graph->edges[f.root_in_edge].first_target] =
      f.identity_in;
  expect_verify(&f, false, HIR_GRAPH_VERIFY_EDGE_CROSSES_REGION);
  destroy_fixture(&f);
}

static void test_type_mismatch_rejected(void) {
  Fixture f = make_structured_fixture();
  f.graph->ports[f.structured_in].type.payload = TYPE_VALUE + 1u;
  expect_verify(&f, false, HIR_GRAPH_VERIFY_NODE_PORT_SCHEMA_MISMATCH);
  destroy_fixture(&f);
}

static void test_direction_rejected(void) {
  Fixture f = make_structured_fixture();
  f.graph->ports[f.source_out].polarity = HIR_GRAPH_PORT_IN;
  expect_verify(&f, false, HIR_GRAPH_VERIFY_NODE_PORT_SCHEMA_MISMATCH);
  destroy_fixture(&f);
}

static void test_input_without_producer_rejected(void) {
  Fixture f = make_structured_fixture();
  f.graph->edge_targets[f.graph->edges[f.root_in_edge].first_target] =
      f.sink_in;
  /* structured_in now has no producer; sink_in has two. The missing producer
     appears first in port order and must be rejected independently of caches.
   */
  expect_verify(&f, false, HIR_GRAPH_VERIFY_INPUT_PRODUCER_COUNT);
  destroy_fixture(&f);
}

typedef struct LinearFixture {
  HIRSchemaRegistry *registry;
  HIRGraph *graph;
  HIRPortId src0, src1, in0, in1;
  HIREdgeId e0, e1;
} LinearFixture;

static LinearFixture make_linear_fixture(void) {
  LinearFixture f;
  HIRBuilder *b;
  HIRSchemaPortDecl source_ports[] = {
      {"cap",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_CAPABILITY, TYPE_CAP, HIR_GRAPH_MULT_LINEAR,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl sink_ports[] = {
      {"cap",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_CAPABILITY, TYPE_CAP, HIR_GRAPH_MULT_LINEAR,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaId ss, ks;
  HIRRegionId root;
  HIRNodeId s0, s1, k0, k1;
  HIRRegionDesc rd = {1u, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0u};
  HIRPortId target;

  memset(&f, 0, sizeof(f));
  f.registry = hir_schema_registry_create();
  CHECK(f.registry);
  ss = add_schema(f.registry, "linear.source", 0u, source_ports, 1u, NULL, 0u);
  ks = add_schema(f.registry, "linear.sink", 0u, sink_ports, 1u, NULL, 0u);
  CHECK(hir_schema_registry_freeze(f.registry) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(f.registry);
  CHECK(b);
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ss, &s0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ss, &s1) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ks, &k0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ks, &k1) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, s0, 0, &f.src0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, s1, 0, &f.src1) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, k0, 0, &f.in0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, k1, 0, &f.in1) == HIR_GRAPH_STATUS_OK);
  target = f.in0;
  CHECK(hir_builder_add_edge(b, root, f.src0, &target, 1, 0, &f.e0) ==
        HIR_GRAPH_STATUS_OK);
  target = f.in1;
  CHECK(hir_builder_add_edge(b, root, f.src1, &target, 1, 0, &f.e1) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &f.graph) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  return f;
}

static void destroy_linear(LinearFixture *f) {
  hir_graph_destroy(f->graph);
  hir_schema_registry_destroy(f->registry);
}

static void test_linear_duplication_rejected(void) {
  LinearFixture f = make_linear_fixture();
  HIRVerifyError err;
  f.graph->edges[f.e1].source = f.src0;
  CHECK(!hir_verify(f.graph, f.registry, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_LINEAR_CONSUMER_COUNT);
  CHECK(err.object_id == f.src0);
  destroy_linear(&f);
}

static void test_linear_missing_consumer_rejected(void) {
  LinearFixture f = make_linear_fixture();
  HIRVerifyError err;
  f.graph->edges[f.e0].source = f.src1;
  CHECK(!hir_verify(f.graph, f.registry, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_LINEAR_CONSUMER_COUNT);
  CHECK(err.object_id == f.src0);
  destroy_linear(&f);
}

static void test_erasure_escape_rejected(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRBuilder *b;
  HIRSchemaPortDecl s_ports[] = {
      {"proof",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_PROOF, TYPE_PROOF, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_ERASED}}};
  HIRSchemaPortDecl k_ports[] = {
      {"proof",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_PROOF, TYPE_PROOF, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaId ss, ks;
  HIRRegionId root;
  HIRNodeId s, k;
  HIRPortId so, ki, target;
  HIREdgeId edge;
  HIRGraph *g;
  HIRVerifyError err;
  HIRRegionDesc rd = {1u, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0u};
  CHECK(r);
  ss =
      add_schema(r, "proof.source", HIR_GRAPH_SCHEMA_PURE, s_ports, 1, NULL, 0);
  ks = add_schema(r, "proof.runtime-sink", HIR_GRAPH_SCHEMA_PURE, k_ports, 1,
                  NULL, 0);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(r);
  CHECK(b);
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ss, &s) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ks, &k) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, s, 0, &so) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, k, 0, &ki) == HIR_GRAPH_STATUS_OK);
  target = ki;
  CHECK(hir_builder_add_edge(b, root, so, &target, 1, 0, &edge) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_ERASURE_ESCAPE);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_schema_registry_immutable(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRSchemaId id;
  HIRSchemaDesc d = {"empty", 0u, NULL, 0u, NULL, 0u};
  CHECK(r);
  CHECK(hir_schema_registry_add(r, &d, &id) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_add(r, &d, &id) == HIR_GRAPH_STATUS_FROZEN);
  hir_schema_registry_destroy(r);
}

static void test_edge_type_mismatch_rejected(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRBuilder *b;
  HIRGraph *g;
  HIRVerifyError err;
  HIRSchemaPortDecl sp[] = {
      {"out",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl kp[] = {
      {"in",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE + 1u, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaId ss, ks;
  HIRRegionId root;
  HIRNodeId sn, kn;
  HIRPortId so, ki, target;
  HIREdgeId e;
  HIRRegionDesc rd = {1u, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0u};
  CHECK(r);
  ss = add_schema(r, "mismatch.source", 0u, sp, 1, NULL, 0);
  ks = add_schema(r, "mismatch.sink", 0u, kp, 1, NULL, 0);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(r);
  CHECK(b);
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ss, &sn) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ks, &kn) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, sn, 0, &so) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, kn, 0, &ki) == HIR_GRAPH_STATUS_OK);
  target = ki;
  CHECK(hir_builder_add_edge(b, root, so, &target, 1, 0, &e) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_EDGE_TYPE_MISMATCH);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_edge_source_polarity_rejected(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRBuilder *b;
  HIRGraph *g;
  HIRVerifyError err;
  HIRSchemaPortDecl ip[] = {
      {"in",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaId a, bid;
  HIRRegionId root;
  HIRNodeId an, bn;
  HIRPortId ap, bp, target;
  HIREdgeId e;
  HIRRegionDesc rd = {1u, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0u};
  CHECK(r);
  a = add_schema(r, "polarity.a", 0u, ip, 1, NULL, 0);
  bid = add_schema(r, "polarity.b", 0u, ip, 1, NULL, 0);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(r);
  CHECK(b);
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, a, &an) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, bid, &bn) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, an, 0, &ap) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, bn, 0, &bp) == HIR_GRAPH_STATUS_OK);
  target = bp;
  CHECK(hir_builder_add_edge(b, root, ap, &target, 1, 0, &e) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_EDGE_SOURCE_POLARITY);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_affine_fanout_rejected(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRBuilder *b;
  HIRGraph *g;
  HIRVerifyError err;
  HIRSchemaPortDecl sp[] = {{"out",
                             HIR_GRAPH_PORT_OUT,
                             {HIR_GRAPH_PORT_CAPABILITY, TYPE_CAP,
                              HIR_GRAPH_MULT_AFFINE, HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl kp[] = {{"in",
                             HIR_GRAPH_PORT_IN,
                             {HIR_GRAPH_PORT_CAPABILITY, TYPE_CAP,
                              HIR_GRAPH_MULT_AFFINE, HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaId ss, ks;
  HIRRegionId root;
  HIRNodeId sn, k0, k1;
  HIRPortId so, p0, p1, targets[2];
  HIREdgeId e;
  HIRRegionDesc rd = {1u, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0u};
  CHECK(r);
  ss = add_schema(r, "affine.source", 0u, sp, 1, NULL, 0);
  ks = add_schema(r, "affine.sink", 0u, kp, 1, NULL, 0);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(r);
  CHECK(b);
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ss, &sn) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ks, &k0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, ks, &k1) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, sn, 0, &so) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, k0, 0, &p0) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, k1, 0, &p1) == HIR_GRAPH_STATUS_OK);
  targets[0] = p0;
  targets[1] = p1;
  CHECK(hir_builder_add_edge(b, root, so, targets, 2, 0, &e) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_AFFINE_CONSUMER_COUNT);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_schema_digest_mismatch_rejected(void) {
  Fixture f = make_structured_fixture();
  HIRSchemaRegistry *other = hir_schema_registry_create();
  HIRSchemaId id;
  HIRSchemaDesc d = {"different", 0u, NULL, 0u, NULL, 0u};
  HIRVerifyError err;
  CHECK(other);
  CHECK(hir_schema_registry_add(other, &d, &id) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(other) == HIR_GRAPH_STATUS_OK);
  CHECK(!hir_verify(f.graph, other, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_SCHEMA_DIGEST_MISMATCH);
  hir_schema_registry_destroy(other);
  destroy_fixture(&f);
}

static void test_cache_corruption_is_not_trusted(void) {
  Fixture f = make_structured_fixture();
  HIRVerifyError err;
  for (uint32_t i = 0; i < f.graph->port_count; ++i) {
    f.graph->port_producer_count[i] = UINT32_MAX;
    f.graph->port_consumer_count[i] = UINT32_MAX;
  }
  CHECK(hir_verify(f.graph, f.registry, &err));
  destroy_fixture(&f);
}

static void test_zero_root_rejected(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRBuilder *b;
  HIRGraph *g;
  HIRVerifyError err;
  CHECK(r);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  b = hir_builder_create(r);
  CHECK(b);
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_ROOT_REGION_COUNT);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_ssa_topology_queries(void) {
  Fixture f = make_structured_fixture();
  HIREdgeId edge;
  HIRPortId source, target;
  size_t uses = 0;
  CHECK(hir_graph_input_def(f.graph, f.structured_in, &edge, &source) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(edge == f.root_in_edge && source == f.source_out);
  CHECK(hir_graph_output_use_count(f.graph, f.source_out, &uses) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(uses == 1u);
  CHECK(hir_graph_output_use(f.graph, f.source_out, 0u, &edge, &target) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(edge == f.root_in_edge && target == f.structured_in);
  CHECK(hir_graph_output_use(f.graph, f.source_out, 1u, &edge, &target) ==
        HIR_GRAPH_STATUS_RANGE);
  destroy_fixture(&f);
}

static void test_child_role_cardinality_rejected(void) {
  Fixture f = make_structured_fixture();
  HIRVerifyError err;
  /* Reassign the only body region to a different (undeclared) role first;
     owner-role validation fires. Then test a missing required role by
     converting the child into a second root-like ownerless region. */
  f.graph->regions[f.child].owner_node = HIR_GRAPH_NODE_INVALID;
  CHECK(!hir_verify(f.graph, f.registry, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_NONROOT_MISSING_OWNER);
  destroy_fixture(&f);

  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRSchemaChildRoleDecl role[] = {{"body", ROLE_BODY, 0u}};
  HIRSchemaDesc d = {
      "needs.body", HIR_GRAPH_SCHEMA_STRUCTURED, NULL, 0u, role, 1u};
  HIRSchemaId sid;
  CHECK(r && hir_schema_registry_add(r, &d, &sid) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  HIRBuilder *b = hir_builder_create(r);
  CHECK(b);
  HIRRegionDesc rd = {1u, HIR_GRAPH_REGION_INVALID, HIR_GRAPH_NODE_INVALID, 0u};
  HIRRegionId root;
  HIRNodeId node;
  HIRGraph *g;
  CHECK(hir_builder_add_region(b, &rd, &root) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, sid, &node) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_CHILD_ROLE_CARDINALITY);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_uniform_child_interface_rejected(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  CHECK(r != NULL);
  HIRSchemaPortDecl source_ports[] = {
      {"out",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl sink_ports[] = {
      {"in",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl owner_ports[] = {
      {"in",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
      {"out",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
  };
  HIRSchemaPortDecl identity_ports[] = {
      {"in",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
      {"out",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
  };
  HIRSchemaChildRoleDecl roles[] = {
      {"then", UINT64_C(0x111), 0u},
      {"else", UINT64_C(0x222), 0u},
  };
  HIRSchemaId source_schema =
      add_schema(r, "uniform.source", 0u, source_ports, 1u, NULL, 0u);
  HIRSchemaId sink_schema =
      add_schema(r, "uniform.sink", 0u, sink_ports, 1u, NULL, 0u);
  HIRSchemaId owner_schema =
      add_schema(r, "uniform.owner",
                 HIR_GRAPH_SCHEMA_STRUCTURED | HIR_GRAPH_SCHEMA_BRANCH |
                     HIR_GRAPH_SCHEMA_UNIFORM_CHILD_INTERFACE,
                 owner_ports, 2u, roles, 2u);
  HIRSchemaId identity_schema =
      add_schema(r, "uniform.identity", 0u, identity_ports, 2u, NULL, 0u);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);

  HIRBuilder *b = hir_builder_create(r);
  CHECK(b);
  HIRRegionDesc root_desc = {1u, HIR_GRAPH_REGION_INVALID,
                             HIR_GRAPH_NODE_INVALID, 0u};
  HIRRegionId root;
  CHECK(hir_builder_add_region(b, &root_desc, &root) == HIR_GRAPH_STATUS_OK);
  HIRNodeId source, owner, sink;
  CHECK(hir_builder_add_node(b, root, source_schema, &source) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, owner_schema, &owner) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_add_node(b, root, sink_schema, &sink) ==
        HIR_GRAPH_STATUS_OK);
  HIRPortId source_out, owner_in, owner_out, sink_in, target;
  CHECK(hir_builder_node_port(b, source, 0, &source_out) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, owner, 0, &owner_in) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, owner, 1, &owner_out) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_builder_node_port(b, sink, 0, &sink_in) == HIR_GRAPH_STATUS_OK);
  HIREdgeId edge;
  target = owner_in;
  CHECK(hir_builder_add_edge(b, root, source_out, &target, 1u, 0u, &edge) ==
        HIR_GRAPH_STATUS_OK);
  target = sink_in;
  CHECK(hir_builder_add_edge(b, root, owner_out, &target, 1u, 0u, &edge) ==
        HIR_GRAPH_STATUS_OK);

  HIRPortType vt = value_type();
  for (unsigned arm = 0; arm < 2u; ++arm) {
    HIRRoleId role = roles[arm].role;
    HIRRegionDesc child_desc = {2u, root, owner, role};
    HIRRegionId child;
    CHECK(hir_builder_add_region(b, &child_desc, &child) ==
          HIR_GRAPH_STATUS_OK);
    HIRPortId imported, identity_in, identity_out, exit_port;
    HIRNodeId identity;
    HIRExitId exit_id;
    HIRBoundaryBindingId binding;
    CHECK(hir_builder_add_region_import(b, child, &vt, &imported) ==
          HIR_GRAPH_STATUS_OK);
    CHECK(hir_builder_add_node(b, child, identity_schema, &identity) ==
          HIR_GRAPH_STATUS_OK);
    CHECK(hir_builder_node_port(b, identity, 0, &identity_in) ==
          HIR_GRAPH_STATUS_OK);
    CHECK(hir_builder_node_port(b, identity, 1, &identity_out) ==
          HIR_GRAPH_STATUS_OK);
    CHECK(hir_builder_add_exit(b, child, ROLE_NORMAL, &exit_id) ==
          HIR_GRAPH_STATUS_OK);
    CHECK(hir_builder_add_exit_port(b, exit_id, &vt, &exit_port) ==
          HIR_GRAPH_STATUS_OK);
    target = identity_in;
    CHECK(hir_builder_add_edge(b, child, imported, &target, 1u, 0u, &edge) ==
          HIR_GRAPH_STATUS_OK);
    target = exit_port;
    CHECK(hir_builder_add_edge(b, child, identity_out, &target, 1u, 0u,
                               &edge) == HIR_GRAPH_STATUS_OK);
    CHECK(hir_builder_add_boundary_binding(b, HIR_GRAPH_BIND_IMPORT, owner,
                                           child, role, owner_in, imported,
                                           &binding) == HIR_GRAPH_STATUS_OK);
    if (arm == 0u)
      CHECK(hir_builder_add_boundary_binding(b, HIR_GRAPH_BIND_EXPORT, owner,
                                             child, role, owner_out, exit_port,
                                             &binding) == HIR_GRAPH_STATUS_OK);
  }
  HIRGraph *g;
  CHECK(hir_builder_seal(b, &g) == HIR_GRAPH_STATUS_OK);
  hir_builder_destroy(b);
  HIRVerifyError err;
  CHECK(!hir_verify(g, r, &err));
  CHECK(err.code == HIR_GRAPH_VERIFY_CHILD_INTERFACE_MISMATCH);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

int main(void) {
  puts("test_sha256");
  test_sha256();
  puts("test_schema_registry_immutable");
  test_schema_registry_immutable();
  puts("test_valid_structured_graph");
  test_valid_structured_graph();
  puts("test_exact_hash_deterministic");
  test_exact_hash_deterministic();
  puts("test_cross_region_rejected");
  test_cross_region_rejected();
  puts("test_type_mismatch_rejected");
  test_type_mismatch_rejected();
  puts("test_direction_rejected");
  test_direction_rejected();
  puts("test_input_without_producer_rejected");
  test_input_without_producer_rejected();
  puts("test_linear_duplication_rejected");
  test_linear_duplication_rejected();
  puts("test_linear_missing_consumer_rejected");
  test_linear_missing_consumer_rejected();
  puts("test_erasure_escape_rejected");
  test_erasure_escape_rejected();
  puts("test_edge_type_mismatch_rejected");
  test_edge_type_mismatch_rejected();
  puts("test_edge_source_polarity_rejected");
  test_edge_source_polarity_rejected();
  puts("test_affine_fanout_rejected");
  test_affine_fanout_rejected();
  puts("test_schema_digest_mismatch_rejected");
  test_schema_digest_mismatch_rejected();
  puts("test_cache_corruption_is_not_trusted");
  test_cache_corruption_is_not_trusted();
  puts("test_zero_root_rejected");
  test_zero_root_rejected();
  puts("test_ssa_topology_queries");
  test_ssa_topology_queries();
  puts("test_child_role_cardinality_rejected");
  test_child_role_cardinality_rejected();
  puts("test_uniform_child_interface_rejected");
  test_uniform_child_interface_rejected();
  puts("HIR graph v0.7 strict C11 kernel: all tests passed");
  return 0;
}
