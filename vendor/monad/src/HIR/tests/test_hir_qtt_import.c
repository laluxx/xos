#include "HIR/qtt_import.h"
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

#define TYPE_VALUE UINT64_C(100)
#define ROLE_BODY UINT64_C(77)
#define ROLE_NORMAL UINT64_C(88)
#define FACET_KEY UINT64_C(0x1001)
#define PROOF_KEY UINT64_C(0x1002)

static HIRSchemaRegistry *make_registry(void) {
  HIRSchemaRegistry *r = hir_schema_registry_create();
  HIRSchemaId ignored;
  HIRSchemaPortDecl source_ports[] = {
      {"value",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl structured_ports[] = {
      {"input",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
      {"result",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaChildRoleDecl body_role[] = {{"body", ROLE_BODY, 0u}};
  HIRSchemaPortDecl identity_ports[] = {
      {"input",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}},
      {"result",
       HIR_GRAPH_PORT_OUT,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaPortDecl sink_ports[] = {
      {"input",
       HIR_GRAPH_PORT_IN,
       {HIR_GRAPH_PORT_VALUE, TYPE_VALUE, HIR_GRAPH_MULT_UNRESTRICTED,
        HIR_GRAPH_PHASE_RUNTIME}}};
  HIRSchemaDesc d;
  CHECK(r);

  d = (HIRSchemaDesc){
      "const.value", HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL,
      source_ports,  1u,
      NULL,          0u};
  CHECK(hir_schema_registry_add(r, &d, &ignored) == HIR_GRAPH_STATUS_OK);
  d = (HIRSchemaDesc){"structured.identity",
                      HIR_GRAPH_SCHEMA_STRUCTURED,
                      structured_ports,
                      2u,
                      body_role,
                      1u};
  CHECK(hir_schema_registry_add(r, &d, &ignored) == HIR_GRAPH_STATUS_OK);
  d = (HIRSchemaDesc){"pure.identity",
                      HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_IDENTITY,
                      identity_ports,
                      2u,
                      NULL,
                      0u};
  CHECK(hir_schema_registry_add(r, &d, &ignored) == HIR_GRAPH_STATUS_OK);
  d = (HIRSchemaDesc){"sink", 0u, sink_ports, 1u, NULL, 0u};
  CHECK(hir_schema_registry_add(r, &d, &ignored) == HIR_GRAPH_STATUS_OK);
  CHECK(hir_schema_registry_freeze(r) == HIR_GRAPH_STATUS_OK);
  return r;
}

typedef struct FixtureView {
  HIRQttRegionRecord regions[2];
  HIRQttNodeRecord nodes[4];
  HIRQttRegionImportRecord imports[1];
  HIRQttExitRecord exits[1];
  HIRQttExitPortRecord exit_ports[1];
  HIRQttEndpoint targets[4][1];
  HIRQttEdgeRecord edges[4];
  HIRQttBindingRecord bindings[2];
  HIRQttFacetRecord facets[1];
  HIRQttProofRecord proofs[1];
  uint64_t facet_payload;
  uint64_t proof_payload;
  HIRQttFunctionView view;
} FixtureView;

static HIRQttEndpoint node_port(HIRQttId node, const char *name) {
  HIRQttEndpoint ep;
  ep.kind = HIR_GRAPH_QTT_ENDPOINT_NODE_PORT;
  ep.object = node;
  ep.port_name = name;
  return ep;
}

static HIRQttEndpoint region_import(HIRQttId id) {
  HIRQttEndpoint ep;
  ep.kind = HIR_GRAPH_QTT_ENDPOINT_REGION_IMPORT;
  ep.object = id;
  ep.port_name = NULL;
  return ep;
}

static HIRQttEndpoint exit_port(HIRQttId id) {
  HIRQttEndpoint ep;
  ep.kind = HIR_GRAPH_QTT_ENDPOINT_EXIT_PORT;
  ep.object = id;
  ep.port_name = NULL;
  return ep;
}

static void make_view(FixtureView *fp) {
  FixtureView *f = fp;
  HIRPortType value_type = {HIR_GRAPH_PORT_VALUE, TYPE_VALUE,
                            HIR_GRAPH_MULT_UNRESTRICTED,
                            HIR_GRAPH_PHASE_RUNTIME};
  memset(f, 0, sizeof(*f));

  /* Deliberately child-first to ensure source ordering is not semantic. */
  f->regions[0] = (HIRQttRegionRecord){11u, 2u, 10u, 101u, ROLE_BODY};
  f->regions[1] = (HIRQttRegionRecord){10u, 1u, HIR_GRAPH_QTT_ID_INVALID,
                                       HIR_GRAPH_QTT_ID_INVALID, 0u};

  f->nodes[0] = (HIRQttNodeRecord){
      102u, 11u, "pure.identity", true, {1u, 102u, 20u, 30u}};
  f->nodes[1] = (HIRQttNodeRecord){
      101u, 10u, "structured.identity", true, {1u, 101u, 10u, 20u}};
  f->nodes[2] =
      (HIRQttNodeRecord){100u, 10u, "const.value", true, {1u, 100u, 0u, 10u}};
  f->nodes[3] =
      (HIRQttNodeRecord){103u, 10u, "sink", true, {1u, 103u, 30u, 40u}};

  f->imports[0] = (HIRQttRegionImportRecord){200u, 11u, value_type};
  f->exits[0] = (HIRQttExitRecord){300u, 11u, ROLE_NORMAL};
  f->exit_ports[0] = (HIRQttExitPortRecord){301u, 300u, value_type};

  f->targets[0][0] = node_port(101u, "input");
  f->edges[0] = (HIRQttEdgeRecord){400u,          10u, node_port(100u, "value"),
                                   f->targets[0], 1u,  0u};
  f->targets[1][0] = node_port(102u, "input");
  f->edges[1] =
      (HIRQttEdgeRecord){401u, 11u, region_import(200u), f->targets[1], 1u, 0u};
  f->targets[2][0] = exit_port(301u);
  f->edges[2] = (HIRQttEdgeRecord){
      402u, 11u, node_port(102u, "result"), f->targets[2], 1u, 0u};
  f->targets[3][0] = node_port(103u, "input");
  f->edges[3] = (HIRQttEdgeRecord){
      403u, 10u, node_port(101u, "result"), f->targets[3], 1u, 0u};

  f->bindings[0] =
      (HIRQttBindingRecord){500u,
                            HIR_GRAPH_BIND_IMPORT,
                            101u,
                            11u,
                            ROLE_BODY,
                            {HIR_GRAPH_QTT_ENDPOINT_NODE_PORT, 101u, "input"},
                            {HIR_GRAPH_QTT_ENDPOINT_REGION_IMPORT, 200u, NULL}};
  f->bindings[1] =
      (HIRQttBindingRecord){501u,
                            HIR_GRAPH_BIND_EXPORT,
                            101u,
                            11u,
                            ROLE_BODY,
                            {HIR_GRAPH_QTT_ENDPOINT_NODE_PORT, 101u, "result"},
                            {HIR_GRAPH_QTT_ENDPOINT_EXIT_PORT, 301u, NULL}};

  f->facet_payload = UINT64_C(0xfeedface);
  f->facets[0] = (HIRQttFacetRecord){600u, 101u, FACET_KEY, &f->facet_payload,
                                     sizeof(f->facet_payload)};
  f->proof_payload = UINT64_C(0x0123456789abcdef);
  f->proofs[0] = (HIRQttProofRecord){
      700u, 42u, &f->proof_payload, sizeof(f->proof_payload), 101u, PROOF_KEY};

  f->view.function_id = 1u;
  f->view.flags = HIR_GRAPH_QTT_VIEW_COMPLETE;
  f->view.regions = f->regions;
  f->view.region_count = 2u;
  f->view.nodes = f->nodes;
  f->view.node_count = 4u;
  f->view.region_imports = f->imports;
  f->view.region_import_count = 1u;
  f->view.exits = f->exits;
  f->view.exit_count = 1u;
  f->view.exit_ports = f->exit_ports;
  f->view.exit_port_count = 1u;
  f->view.edges = f->edges;
  f->view.edge_count = 4u;
  f->view.bindings = f->bindings;
  f->view.binding_count = 2u;
  f->view.facets = f->facets;
  f->view.facet_count = 1u;
  f->view.proofs = f->proofs;
  f->view.proof_count = 1u;
  return;
}

static void test_valid_import(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  HIRObjectKind kind;
  uint32_t id;
  HIRVerifyError verr;

  if (!hir_qtt_import_function(r, &f.view, &g, &corr, &err)) {
    fprintf(stderr, "import failed: %s kind=%d id=%llu hir=%d verify=%s\n",
            hir_qtt_import_code_name(err.code), (int)err.source_kind,
            (unsigned long long)err.source_id, (int)err.hir_status,
            hir_verify_code_name(err.verify_error.code));
    exit(1);
  }
  CHECK(g != NULL && corr != NULL);
  CHECK(hir_verify(g, r, &verr));
  CHECK(hir_graph_region_count(g) == 2u);
  CHECK(hir_graph_node_count(g) == 4u);
  CHECK(hir_graph_edge_count(g) == 4u);
  CHECK(hir_graph_binding_count(g) == 2u);
  CHECK(hir_qtt_correspondence_count(corr) == 18u);
  CHECK(hir_qtt_correspondence_lookup(corr, HIR_GRAPH_QTT_SOURCE_NODE, 101u,
                                      &kind, &id));
  CHECK(kind == HIR_GRAPH_OBJECT_NODE);
  CHECK(id < g->node_count);
  CHECK(g->sources[id].present);
  CHECK(g->sources[id].value.typed_core_fingerprint == 101u);
  CHECK(g->attribute_count == 2u); /* explicit facet + proof-facet reference */
  CHECK(g->proof_count == 1u);

  hir_qtt_correspondence_destroy(corr);
  hir_graph_destroy(g);
  hir_schema_registry_destroy(r);
}

static void test_incomplete_fails_closed(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  f.view.flags = 0u;
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_INCOMPLETE_VIEW);
  CHECK(g == NULL && corr == NULL);
  hir_schema_registry_destroy(r);
}

static void test_unsupported_fails_closed(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRQttUnsupportedRecord unsupported = {900u, 55u};
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  f.view.unsupported = &unsupported;
  f.view.unsupported_count = 1u;
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_UNSUPPORTED_IMPORT);
  CHECK(err.source_id == 900u);
  hir_schema_registry_destroy(r);
}

static void test_duplicate_source_id_rejected(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  f.nodes[3].id = f.nodes[2].id;
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_DUPLICATE_SOURCE_ID);
  CHECK(err.source_kind == HIR_GRAPH_QTT_SOURCE_NODE);
  hir_schema_registry_destroy(r);
}

static void test_unknown_schema_rejected(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  f.nodes[0].schema_name = "does.not.exist";
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA);
  CHECK(err.source_id == 102u);
  hir_schema_registry_destroy(r);
}

static void test_unknown_port_rejected(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  f.edges[0].source.port_name = "missing";
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_UNKNOWN_SCHEMA_PORT);
  CHECK(err.source_id == 400u);
  hir_schema_registry_destroy(r);
}

static void test_missing_reference_rejected(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  f.nodes[3].region = 99999u;
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_MISSING_SOURCE_REFERENCE);
  CHECK(err.source_kind == HIR_GRAPH_QTT_SOURCE_NODE);
  hir_schema_registry_destroy(r);
}

static void test_dependency_cycle_rejected(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  /* Make the root depend on the child; child already depends on the root. */
  f.regions[1].parent_region = 11u;
  f.regions[1].owner_node = 102u;
  f.regions[1].owner_role = ROLE_BODY;
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_DEPENDENCY_CYCLE);
  hir_schema_registry_destroy(r);
}

static void test_verifier_rejection_does_not_escape_graph(void) {
  HIRSchemaRegistry *r = make_registry();
  FixtureView f;
  make_view(&f);
  HIRGraph *g = NULL;
  HIRQttCorrespondence *corr = NULL;
  HIRQttImportError err;
  /* Legal builder input, semantically wrong region for this edge. */
  f.edges[0].region = 11u;
  CHECK(!hir_qtt_import_function(r, &f.view, &g, &corr, &err));
  CHECK(err.code == HIR_GRAPH_QTT_IMPORT_VERIFY_FAILURE);
  CHECK(err.verify_error.code == HIR_GRAPH_VERIFY_EDGE_CROSSES_REGION);
  CHECK(g == NULL && corr == NULL);
  hir_schema_registry_destroy(r);
}

int main(void) {
  puts("test_valid_import");
  test_valid_import();
  puts("test_incomplete_fails_closed");
  test_incomplete_fails_closed();
  puts("test_unsupported_fails_closed");
  test_unsupported_fails_closed();
  puts("test_duplicate_source_id_rejected");
  test_duplicate_source_id_rejected();
  puts("test_unknown_schema_rejected");
  test_unknown_schema_rejected();
  puts("test_unknown_port_rejected");
  test_unknown_port_rejected();
  puts("test_missing_reference_rejected");
  test_missing_reference_rejected();
  puts("test_dependency_cycle_rejected");
  test_dependency_cycle_rejected();
  puts("test_verifier_rejection_does_not_escape_graph");
  test_verifier_rejection_does_not_escape_graph();
  puts("HIR graph v0.7 QTT importer: all tests passed");
  return 0;
}
