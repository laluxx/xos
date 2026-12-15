/// test_emit_hir_graph.c — QTT-shaped HIR graph through Emit's native backend
//// Integration regression
/*
 * End-to-end test for the HIR graph -> emitter IR bridge
 * (integration/hir_graph_emit.c).
 *
 * Builds a QTT-function-shaped sealed graph by hand (mirroring the topology
 * integration/hir_qtt_native.c produces), seals + verifies it, lowers it
 * through the bridge into emitter IR, verifies the emitter IR, executes it on
 * the emitter debug VM, and checks the result.
 *
 * The bridge reads schema *names*, so the dialect registered here matches the
 * qtt.function/qtt.literal/... declarations used by the real native bridge.
 * Literal payloads follow the mock convention: the value lives in the type
 * payload, which is exactly what the empty constant resolver falls back to.
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "HIR/emit.h"
#include "HIR/graph.h"
#include "HIR/qtt_native.h"
#include "hir.h"
#include "ir.h"
#include "machine.h"

#define CHECK(cond, ...)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);                     \
      fprintf(stderr, __VA_ARGS__);                                            \
      fprintf(stderr, "\n");                                                   \
      goto fail;                                                               \
    }                                                                          \
  } while (0)

#define CHECK_OK(st, ...) CHECK((st) == HIR_GRAPH_STATUS_OK, __VA_ARGS__)

/* ------------------------------------------------------------------ */
/* Dialect catalog: the schemas the bridge understands                 */
/* ------------------------------------------------------------------ */

typedef struct {
  HIRSchemaId function;
  HIRSchemaId literal;
  HIRSchemaId global;
  HIRSchemaId var;
  HIRSchemaId lambda;
  HIRSchemaId apply;
  HIRSchemaId let;
  HIRSchemaId if_node;
  HIRSchemaId sequence;
  HIRSchemaId place;
  HIRSchemaId write;
  HIRSchemaId borrow;
  HIRSchemaId effect_perform;
} Catalog;

#define HIR_GRAPH_ROLE_BODY ((HIRRoleId)HIR_GRAPH_QTT_ROLE_BODY)
#define HIR_GRAPH_ROLE_THEN ((HIRRoleId)HIR_GRAPH_QTT_ROLE_THEN)
#define HIR_GRAPH_ROLE_ELSE ((HIRRoleId)HIR_GRAPH_QTT_ROLE_ELSE)
#define HIR_GRAPH_ROLE_NORMAL_EXIT ((HIRRoleId)HIR_GRAPH_QTT_ROLE_NORMAL_EXIT)
#define HIR_GRAPH_ROLE_VALUE_EDGE ((HIRRoleId)HIR_GRAPH_QTT_ROLE_VALUE_EDGE)

static HIRPortType value_type(void) {
  return (HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                       HIR_GRAPH_PHASE_RUNTIME};
}

static HIRPortType int_value_type(HIRTypeId payload) {
  return (HIRPortType){HIR_GRAPH_PORT_VALUE, payload,
                       HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME};
}

#define GROUP1(n, pol)                                                         \
  {{(n),                                                                       \
    (pol),                                                                     \
    {HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,                   \
     HIR_GRAPH_PHASE_RUNTIME}},                                                \
   HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD,                                      \
   0u,                                                                         \
   0u}
#define GROUP_VAR(n, pol)                                                      \
  {{(n),                                                                       \
    (pol),                                                                     \
    {HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,                   \
     HIR_GRAPH_PHASE_RUNTIME}},                                                \
   HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD | HIR_GRAPH_SCHEMA_PORT_VARIADIC,     \
   0u,                                                                         \
   HIR_GRAPH_SCHEMA_PORT_UNBOUNDED}

static bool make_instance_schema(HIRSchemaRegistry *registry, const char *name,
                                 uint32_t flags,
                                 const HIRSchemaPortGroupDecl *ports,
                                 size_t port_count,
                                 const HIRSchemaChildRoleDecl *roles,
                                 size_t role_count, HIRSchemaId *out) {
  HIRSchemaInstanceDesc desc = {
      .name = name,
      .flags = flags,
      .ports = ports,
      .port_count = port_count,
      .child_roles = roles,
      .child_role_count = role_count,
  };
  return hir_schema_registry_add_instance_schema(registry, &desc, out) ==
         HIR_GRAPH_STATUS_OK;
}

static bool register_dialect(HIRSchemaRegistry *registry, Catalog *out) {
  static const HIRSchemaPortGroupDecl one_result[] = {
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl var_ports[] = {
      GROUP1("source", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl lambda_ports[] = {
      GROUP_VAR("capture", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl apply_ports[] = {
      GROUP_VAR("operand", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl let_ports[] = {
      GROUP1("value", HIR_GRAPH_PORT_IN),
      GROUP_VAR("capture", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl if_ports[] = {
      GROUP1("condition", HIR_GRAPH_PORT_IN),
      GROUP_VAR("capture", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl sequence_ports[] = {
      GROUP_VAR("item", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl place_ports[] = {
      GROUP1("base", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl write_ports[] = {
      GROUP1("base", HIR_GRAPH_PORT_IN),
      GROUP1("value", HIR_GRAPH_PORT_IN),
      GROUP1("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaChildRoleDecl body_role[] = {
      {"body", HIR_GRAPH_ROLE_BODY, 0u},
  };
  static const HIRSchemaChildRoleDecl branch_roles[] = {
      {"then", HIR_GRAPH_ROLE_THEN, 0u},
      {"else", HIR_GRAPH_ROLE_ELSE, 0u},
  };
  static const HIRSchemaChildRoleDecl function_roles[] = {
      {"resource", (HIRRoleId)HIR_GRAPH_QTT_ROLE_RESOURCE,
       HIR_GRAPH_CHILD_ROLE_OPTIONAL},
      {"effect", (HIRRoleId)HIR_GRAPH_QTT_ROLE_EFFECT,
       HIR_GRAPH_CHILD_ROLE_OPTIONAL},
  };

  return make_instance_schema(registry, "qtt.function",
                              HIR_GRAPH_SCHEMA_PURE |
                                  HIR_GRAPH_SCHEMA_STRUCTURED,
                              NULL, 0u, function_roles, 2u, &out->function) &&
         make_instance_schema(registry, "qtt.literal",
                              HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL,
                              one_result, 1u, NULL, 0u, &out->literal) &&
         make_instance_schema(registry, "qtt.global",
                              HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL,
                              one_result, 1u, NULL, 0u, &out->global) &&
         make_instance_schema(registry, "qtt.var",
                              HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL |
                                  HIR_GRAPH_SCHEMA_IDENTITY,
                              var_ports, 2u, NULL, 0u, &out->var) &&
         make_instance_schema(registry, "qtt.lambda",
                              HIR_GRAPH_SCHEMA_STRUCTURED, lambda_ports, 2u,
                              body_role, 1u, &out->lambda) &&
         make_instance_schema(registry, "qtt.apply", HIR_GRAPH_SCHEMA_NONE,
                              apply_ports, 2u, NULL, 0u, &out->apply) &&
         make_instance_schema(registry, "qtt.let", HIR_GRAPH_SCHEMA_STRUCTURED,
                              let_ports, 3u, body_role, 1u, &out->let) &&
         make_instance_schema(registry, "qtt.if",
                              HIR_GRAPH_SCHEMA_STRUCTURED |
                                  HIR_GRAPH_SCHEMA_BRANCH,
                              if_ports, 3u, branch_roles, 2u, &out->if_node) &&
         make_instance_schema(registry, "qtt.sequence", HIR_GRAPH_SCHEMA_NONE,
                              sequence_ports, 2u, NULL, 0u, &out->sequence) &&
         make_instance_schema(registry, "qtt.place", HIR_GRAPH_SCHEMA_PURE,
                              place_ports, 2u, NULL, 0u, &out->place) &&
         make_instance_schema(registry, "qtt.write", HIR_GRAPH_SCHEMA_NONE,
                              write_ports, 3u, NULL, 0u, &out->write) &&
         make_instance_schema(registry, "qtt.borrow",
                              HIR_GRAPH_SCHEMA_STRUCTURED, place_ports, 2u,
                              body_role, 1u, &out->borrow) &&
         make_instance_schema(registry, "qtt.effect.perform",
                              HIR_GRAPH_SCHEMA_NONE, NULL, 0u, NULL, 0u,
                              &out->effect_perform);
}

/* ------------------------------------------------------------------ */
/* Builder plumbing                                                    */
/* ------------------------------------------------------------------ */

static HIRStatus add_node_instance(HIRBuilder *builder, HIRRegionId region,
                                   HIRSchemaId schema,
                                   const HIRNodePortGroup *groups,
                                   size_t group_count, HIRNodeId *out) {
  return hir_builder_add_node_instance(builder, region, schema, groups,
                                       group_count, out);
}

static HIRStatus node_port(HIRBuilder *builder, HIRNodeId node,
                           uint32_t ordinal, uint32_t instance,
                           HIRPortId *out_port) {
  return hir_builder_node_port_instance(builder, node, ordinal, instance,
                                        out_port);
}

static bool add_edge(HIRBuilder *builder, HIRRegionId region, HIRPortId source,
                     HIRPortId target) {
  HIREdgeId edge;
  return hir_builder_add_edge(builder, region, source, &target, 1u,
                              HIR_GRAPH_ROLE_VALUE_EDGE,
                              &edge) == HIR_GRAPH_STATUS_OK;
}

static bool add_import(HIRBuilder *builder, HIRRegionId region,
                       const HIRPortType *type, HIRPortId *out) {
  return hir_builder_add_region_import(builder, region, type, out) ==
         HIR_GRAPH_STATUS_OK;
}

static bool add_bind(HIRBuilder *builder, HIRNodeId parent, HIRRegionId child,
                     HIRRoleId role, HIRPortId parent_port,
                     HIRPortId child_port) {
  HIRBoundaryBindingId out;
  return hir_builder_add_boundary_binding(
             builder, HIR_GRAPH_BIND_IMPORT, parent, child, role, parent_port,
             child_port, &out) == HIR_GRAPH_STATUS_OK;
}

static bool add_result_exit(HIRBuilder *builder, HIRRegionId region,
                            HIRPortId result, HIRPortId *exit_port) {
  HIRExitId exit_id;
  HIRPortId dummy;
  if (hir_builder_add_exit(builder, region, HIR_GRAPH_ROLE_NORMAL_EXIT,
                           &exit_id) != HIR_GRAPH_STATUS_OK)
    return false;
  HIRPortType type = value_type();
  if (hir_builder_add_exit_port(builder, exit_id, &type, &dummy) !=
      HIR_GRAPH_STATUS_OK)
    return false;
  if (exit_port)
    *exit_port = dummy;
  return add_edge(builder, region, result, dummy);
}

static bool set_source_identity(HIRBuilder *builder, HIRNodeId node) {
  HIRSourceIdentity identity = {
      .module_fingerprint = 0x1122334455667788ULL,
      .typed_core_fingerprint = 0x99aabbccddeeff00ULL,
      .source_begin = 1,
      .source_end = 80,
  };
  return hir_builder_set_source_identity(builder, node, &identity) ==
         HIR_GRAPH_STATUS_OK;
}

static bool set_global_identity(HIRBuilder *builder, HIRNodeId node,
                                uint64_t module_id, uint64_t binder_id) {
  HIRAttributeId attr;
  uint8_t bytes[8];
  uint64_t v = module_id;
  for (int i = 7; i >= 0; --i) {
    bytes[i] = (uint8_t)(v & 0xffu);
    v >>= 8;
  }
  if (hir_builder_add_attribute(builder, node, HIR_GRAPH_QTT_ATTR_MODULE_ID,
                                bytes, 8u, &attr) != HIR_GRAPH_STATUS_OK)
    return false;
  v = binder_id;
  for (int i = 7; i >= 0; --i) {
    bytes[i] = (uint8_t)(v & 0xffu);
    v >>= 8;
  }
  return hir_builder_add_attribute(builder, node, HIR_GRAPH_QTT_ATTR_BINDER_ID,
                                   bytes, 8u, &attr) == HIR_GRAPH_STATUS_OK;
}

/* ------------------------------------------------------------------ */
/* VM symbol/constant resolvers                                        */
/* ------------------------------------------------------------------ */

/* Synthetic fixture only: type handles 0,1,3,4 denote matching test
 * constants. Production must look up actual source literals independently. */
static bool fixture_constant(void *ctx, HIRNodeId node, uint32_t port,
                             HIRTypeId payload, int64_t *out_value) {
  (void)ctx;
  (void)node;
  (void)port;
  if (!out_value)
    return false;
  *out_value = (int64_t)payload;
  return true;
}

static bool resolve_symbol(void *ctx, uint64_t module_id, uint64_t binder_id,
                           char *symbol, size_t symbol_cap) {
  (void)ctx;
  if (module_id == 0x4141u && binder_id == 1u) {
    snprintf(symbol, symbol_cap, "add");
    return true;
  }
  if (module_id == 0x4141u && binder_id == 2u) {
    snprintf(symbol, symbol_cap, "ge");
    return true;
  }
  return false;
}

static bool vm_call(void *ctx, const char *symbol, const int64_t *args,
                    size_t arg_count, int64_t *result, char *err,
                    size_t err_len) {
  (void)err;
  (void)err_len;
  if (arg_count != 2u)
    return false;
  if (strcmp(symbol, "add") == 0) {
    *result = args[0] + args[1];
    return true;
  }
  if (strcmp(symbol, "ge") == 0) {
    /* Independently execute both arms of the same lowered CFG. */
    *result = (ctx && *(const bool *)ctx) ? 0 : (args[0] >= args[1] ? 1 : 0);
    return true;
  }
  return false;
}

/* Drag extern references into the test archive. */
static void keep_symbols(void) {
  (void)vm_call;
  (void)resolve_symbol;
}

/* Protocol nodes outside the value dependency graph must still prevent an
 * incomplete backend from publishing an artifact that silently erases them. */
static bool test_detached_effect_rejection(const HIRSchemaRegistry *registry,
                                           const Catalog *catalog) {
  HIRBuilder *builder = hir_builder_create(registry);
  if (!builder)
    return false;
  HIRRegionId root = HIR_GRAPH_REGION_INVALID;
  HIRNodeId function = HIR_GRAPH_NODE_INVALID;
  HIRNodeId literal = HIR_GRAPH_NODE_INVALID;
  HIRNodeId perform = HIR_GRAPH_NODE_INVALID;
  HIRGraph *graph = NULL;
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  HIRPortType value = value_type();
  HIRNodePortGroup groups[] = {{&value, 1u}};
  bool ok =
      hir_builder_add_region(
          builder,
          &(HIRRegionDesc){.kind = 0u,
                           .parent = HIR_GRAPH_REGION_INVALID,
                           .owner_node = HIR_GRAPH_NODE_INVALID},
          &root) == HIR_GRAPH_STATUS_OK &&
      hir_builder_add_node(builder, root, catalog->function, &function) ==
          HIR_GRAPH_STATUS_OK &&
      set_source_identity(builder, function) &&
      add_node_instance(builder, root, catalog->literal, groups, 1u,
                        &literal) == HIR_GRAPH_STATUS_OK &&
      node_port(builder, literal, 0u, 0u, &result) == HIR_GRAPH_STATUS_OK &&
      hir_builder_add_node(builder, root, catalog->effect_perform, &perform) ==
          HIR_GRAPH_STATUS_OK &&
      add_result_exit(builder, root, result, NULL) &&
      hir_builder_seal(builder, &graph) == HIR_GRAPH_STATUS_OK;
  hir_builder_destroy(builder);
  if (ok) {
    HIRVerifyError diagnostic = {0};
    ok = hir_verify(graph, registry, &diagnostic);
    if (ok) {
      HIREmitFunction *output = (HIREmitFunction *)(uintptr_t)1u;
      HIREmitError emit_error = {0};
      ok = !hir_emit_lower(graph, registry, function, NULL, NULL, NULL, NULL,
                           &output, &emit_error) &&
           output == NULL &&
           emit_error.code == HIR_GRAPH_EMIT_UNSUPPORTED_CORE &&
           emit_error.node == perform;
    }
  }
  hir_graph_destroy(graph);
  return ok;
}

static bool test_zero_parameter_lambda(const HIRSchemaRegistry *registry,
                                       const Catalog *catalog) {
  HIRBuilder *builder = hir_builder_create(registry);
  HIRGraph *graph = NULL;
  HIREmitFunction *emitted = NULL;
  ir_eval_result_t result = {0};
  bool have_result = false;
  bool ok = false;
  if (!builder)
    return false;

  HIRRegionId root = HIR_GRAPH_REGION_INVALID;
  HIRRegionId body = HIR_GRAPH_REGION_INVALID;
  HIRNodeId function = HIR_GRAPH_NODE_INVALID;
  HIRNodeId lambda = HIR_GRAPH_NODE_INVALID;
  HIRNodeId literal = HIR_GRAPH_NODE_INVALID;
  HIRNodeId apply = HIR_GRAPH_NODE_INVALID;
  HIRPortId lambda_result = HIR_GRAPH_PORT_INVALID;
  HIRPortId literal_result = HIR_GRAPH_PORT_INVALID;
  HIRPortId callee = HIR_GRAPH_PORT_INVALID;
  HIRPortId apply_result = HIR_GRAPH_PORT_INVALID;
  HIRPortType value = value_type();
  HIRPortType literal_type = value_type();
  HIRNodePortGroup lambda_groups[] = {{NULL, 0u}, {&value, 1u}};
  HIRNodePortGroup literal_groups[] = {{&literal_type, 1u}};
  HIRPortType apply_operands[] = {value_type()};
  HIRNodePortGroup apply_groups[] = {
      {apply_operands, 1u},
      {(HIRPortType[]){value_type()}, 1u},
  };
  HIREmitError emit_error = {0};
  char verify_error[256] = {0};
  char eval_error[256] = {0};

  if (hir_builder_add_region(
          builder,
          &(HIRRegionDesc){.kind = 0u,
                           .parent = HIR_GRAPH_REGION_INVALID,
                           .owner_node = HIR_GRAPH_NODE_INVALID},
          &root) != HIR_GRAPH_STATUS_OK ||
      hir_builder_add_node(builder, root, catalog->function, &function) !=
          HIR_GRAPH_STATUS_OK ||
      !set_source_identity(builder, function) ||
      add_node_instance(builder, root, catalog->lambda, lambda_groups, 2u,
                        &lambda) != HIR_GRAPH_STATUS_OK ||
      node_port(builder, lambda, 1u, 0u, &lambda_result) !=
          HIR_GRAPH_STATUS_OK ||
      hir_builder_add_region(
          builder,
          &(HIRRegionDesc){.kind = 1u,
                           .parent = root,
                           .owner_node = lambda,
                           .owner_role = HIR_GRAPH_ROLE_BODY},
          &body) != HIR_GRAPH_STATUS_OK ||
      add_node_instance(builder, body, catalog->literal, literal_groups, 1u,
                        &literal) != HIR_GRAPH_STATUS_OK ||
      node_port(builder, literal, 0u, 0u, &literal_result) !=
          HIR_GRAPH_STATUS_OK ||
      !add_result_exit(builder, body, literal_result, NULL) ||
      add_node_instance(builder, root, catalog->apply, apply_groups, 2u,
                        &apply) != HIR_GRAPH_STATUS_OK ||
      node_port(builder, apply, 0u, 0u, &callee) != HIR_GRAPH_STATUS_OK ||
      node_port(builder, apply, 1u, 0u, &apply_result) != HIR_GRAPH_STATUS_OK ||
      !add_edge(builder, root, lambda_result, callee) ||
      !add_result_exit(builder, root, apply_result, NULL) ||
      hir_builder_seal(builder, &graph) != HIR_GRAPH_STATUS_OK) {
    fprintf(stderr, "FAIL: build zero-parameter lambda graph\n");
    goto done;
  }
  hir_builder_destroy(builder);
  builder = NULL;

  HIRVerifyError graph_error = {0};
  if (!hir_verify(graph, registry, &graph_error)) {
    fprintf(stderr, "FAIL: zero-parameter lambda graph verify: %s\n",
            hir_verify_code_name(graph_error.code));
    goto done;
  }
  if (!hir_emit_lower(graph, registry, function, fixture_constant, NULL,
                      resolve_symbol, NULL, &emitted, &emit_error)) {
    fprintf(stderr, "FAIL: zero-parameter lambda lowering: %s\n",
            emit_error.detail);
    goto done;
  }
  if (!ir_verify((ir_func_t *)emitted, verify_error, sizeof(verify_error))) {
    fprintf(stderr, "FAIL: zero-parameter lambda IR verify: %s\n",
            verify_error);
    goto done;
  }
  if (!ir_eval_with_calls((ir_func_t *)emitted, NULL, 0u, 100000u, &result,
                          vm_call, NULL, eval_error, sizeof(eval_error))) {
    fprintf(stderr, "FAIL: zero-parameter lambda execution: %s\n", eval_error);
    goto done;
  }
  have_result = true;
  if (!result.returned || result.result != 42) {
    fprintf(stderr, "FAIL: zero-parameter lambda returned %" PRId64 "\n",
            (int64_t)result.result);
    goto done;
  }
  ok = true;
  printf("zero-parameter lambda: graph -> Emit -> VM returned 42\n");

done:
  if (have_result)
    ir_eval_result_free(&result);
  ir_func_free((ir_func_t *)emitted);
  hir_graph_destroy(graph);
  hir_builder_destroy(builder);
  return ok;
}

/* ------------------------------------------------------------------ */
/* Test                                                                */
/* ------------------------------------------------------------------ */

int main(void) {
  Catalog catalog;
  HIRSchemaRegistry *registry = hir_schema_registry_create();
  CHECK(registry, "registry alloc");
  CHECK(register_dialect(registry, &catalog), "dialect registration");
  CHECK(hir_schema_registry_freeze(registry) == HIR_GRAPH_STATUS_OK,
        "dialect freeze");
  CHECK(test_zero_parameter_lambda(registry, &catalog),
        "zero-parameter lambda integration");

  HIRBuilder *builder = hir_builder_create(registry);
  CHECK(builder, "builder alloc");

  HIRRegionId root;
  CHECK(hir_builder_add_region(
            builder,
            &(HIRRegionDesc){.kind = 0,
                             .parent = HIR_GRAPH_REGION_INVALID,
                             .owner_node = HIR_GRAPH_NODE_INVALID,
                             .owner_role = 0u},
            &root) == HIR_GRAPH_STATUS_OK,
        "root region");

  HIRNodeId function_node;
  CHECK(hir_builder_add_node(builder, root, catalog.function, &function_node) ==
            HIR_GRAPH_STATUS_OK,
        "function node");
  CHECK(set_source_identity(builder, function_node), "function identity");

  /* fn(inbuf) -- inbuf is a place (caller frame slot). */
  HIRPortId param_inbuf;
  CHECK(add_import(builder, root,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &param_inbuf),
        "param import");

  /* global_add via call -> let t = add(4, 3) */
  HIRNodeId g_add;
  HIRPortId g_add_result;
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, root, catalog.global, groups, 1u,
                            &g_add) == HIR_GRAPH_STATUS_OK,
          "global add node");
    CHECK(node_port(builder, g_add, 0u, 0u, &g_add_result) ==
              HIR_GRAPH_STATUS_OK,
          "global add result");
    CHECK(set_global_identity(builder, g_add, 0x4141u, 1u),
          "global add identity");
  }
  HIRNodeId lit4;
  HIRPortId lit4_result;
  HIRNodeId lit3;
  HIRPortId lit3_result;
  {
    HIRPortType t4 = int_value_type(4u);
    HIRNodePortGroup groups[] = {{&t4, 1u}};
    CHECK(add_node_instance(builder, root, catalog.literal, groups, 1u,
                            &lit4) == HIR_GRAPH_STATUS_OK,
          "literal 4");
    CHECK(node_port(builder, lit4, 0u, 0u, &lit4_result) == HIR_GRAPH_STATUS_OK,
          "literal 4 result");
    HIRPortType t3 = int_value_type(3u);
    groups[0].types = &t3;
    CHECK(add_node_instance(builder, root, catalog.literal, groups, 1u,
                            &lit3) == HIR_GRAPH_STATUS_OK,
          "literal 3");
    CHECK(node_port(builder, lit3, 0u, 0u, &lit3_result) == HIR_GRAPH_STATUS_OK,
          "literal 3 result");
  }
  HIRNodeId apply_add;
  HIRPortId apply_add_result;
  {
    HIRPortType operand_types[3] = {value_type(), int_value_type(4u),
                                    int_value_type(3u)};
    HIRNodePortGroup groups[] = {{operand_types, 3u},
                                 {(HIRPortType[]){value_type()}, 1u}};
    CHECK(add_node_instance(builder, root, catalog.apply, groups, 2u,
                            &apply_add) == HIR_GRAPH_STATUS_OK,
          "apply add");
    HIRPortId operand0, operand1, operand2, result;
    CHECK(node_port(builder, apply_add, 0u, 0u, &operand0) ==
              HIR_GRAPH_STATUS_OK,
          "apply add operand0");
    CHECK(node_port(builder, apply_add, 0u, 1u, &operand1) ==
              HIR_GRAPH_STATUS_OK,
          "apply add operand1");
    CHECK(node_port(builder, apply_add, 0u, 2u, &operand2) ==
              HIR_GRAPH_STATUS_OK,
          "apply add operand2");
    CHECK(node_port(builder, apply_add, 1u, 0u, &result) == HIR_GRAPH_STATUS_OK,
          "apply add result");
    CHECK(add_edge(builder, root, g_add_result, operand0) &&
              add_edge(builder, root, lit4_result, operand1) &&
              add_edge(builder, root, lit3_result, operand2),
          "apply add operands");
    apply_add_result = result;
  }

  HIRNodeId let_node;
  HIRPortId let_value_in, let_capture_in, let_result;
  {
    HIRPortType capture_types[] = {value_type()};
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {capture_types, 1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, root, catalog.let, groups, 3u,
                            &let_node) == HIR_GRAPH_STATUS_OK,
          "let node");
    CHECK(node_port(builder, let_node, 0u, 0u, &let_value_in) ==
              HIR_GRAPH_STATUS_OK,
          "let value input");
    CHECK(node_port(builder, let_node, 1u, 0u, &let_capture_in) ==
              HIR_GRAPH_STATUS_OK,
          "let capture input");
    CHECK(node_port(builder, let_node, 2u, 0u, &let_result) ==
              HIR_GRAPH_STATUS_OK,
          "let result");
    CHECK(add_edge(builder, root, apply_add_result, let_value_in) &&
              add_edge(builder, root, param_inbuf, let_capture_in),
          "let value + capture");
  }

  HIRRegionId let_body;
  HIRPortId body_inbuf, body_t;
  CHECK(hir_builder_add_region(
            builder,
            &(HIRRegionDesc){.kind = 1,
                             .parent = root,
                             .owner_node = let_node,
                             .owner_role = HIR_GRAPH_ROLE_BODY},
            &let_body) == HIR_GRAPH_STATUS_OK,
        "let body region");
  CHECK(add_import(builder, let_body,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &body_inbuf) &&
            add_bind(builder, let_node, let_body, HIR_GRAPH_ROLE_BODY,
                     let_capture_in, body_inbuf),
        "let body inbuf import + bind");
  CHECK(add_import(builder, let_body,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &body_t) &&
            add_bind(builder, let_node, let_body, HIR_GRAPH_ROLE_BODY,
                     let_value_in, body_t),
        "let body binder import + bind");

  HIRPortId ge_result;
  {
    HIRNodeId g_ge;
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, let_body, catalog.global, groups, 1u,
                            &g_ge) == HIR_GRAPH_STATUS_OK,
          "global ge node");
    CHECK(node_port(builder, g_ge, 0u, 0u, &ge_result) == HIR_GRAPH_STATUS_OK,
          "global ge result");
    CHECK(set_global_identity(builder, g_ge, 0x4141u, 2u),
          "global ge identity");
  }
  HIRPortId lit0_result;
  {
    HIRPortType t0 = int_value_type(0u);
    HIRNodePortGroup groups[] = {{&t0, 1u}};
    HIRNodeId lit0;
    CHECK(add_node_instance(builder, let_body, catalog.literal, groups, 1u,
                            &lit0) == HIR_GRAPH_STATUS_OK,
          "literal 0");
    CHECK(node_port(builder, lit0, 0u, 0u, &lit0_result) == HIR_GRAPH_STATUS_OK,
          "literal 0 result");
  }
  HIRNodeId var_t1, var_t2;
  HIRPortId var_t1_result, var_t2_result;
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, let_body, catalog.var, groups, 2u,
                            &var_t1) == HIR_GRAPH_STATUS_OK,
          "var t1");
    HIRPortId source, result;
    CHECK(node_port(builder, var_t1, 0u, 0u, &source) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, var_t1, 1u, 0u, &result) ==
                  HIR_GRAPH_STATUS_OK,
          "var t1 ports");
    CHECK(add_edge(builder, let_body, body_t, source), "var t1 source");
    var_t1_result = result;
  }
  HIRNodeId apply_ge;
  HIRPortId apply_ge_result;
  {
    HIRPortType operand_types[3] = {value_type(), value_type(),
                                    int_value_type(0u)};
    HIRNodePortGroup groups[] = {{operand_types, 3u},
                                 {(HIRPortType[]){value_type()}, 1u}};
    CHECK(add_node_instance(builder, let_body, catalog.apply, groups, 2u,
                            &apply_ge) == HIR_GRAPH_STATUS_OK,
          "apply ge");
    HIRPortId o0, o1, o2, result;
    CHECK(
        node_port(builder, apply_ge, 0u, 0u, &o0) == HIR_GRAPH_STATUS_OK &&
            node_port(builder, apply_ge, 0u, 1u, &o1) == HIR_GRAPH_STATUS_OK &&
            node_port(builder, apply_ge, 0u, 2u, &o2) == HIR_GRAPH_STATUS_OK &&
            node_port(builder, apply_ge, 1u, 0u, &result) ==
                HIR_GRAPH_STATUS_OK,
        "apply ge ports");
    CHECK(add_edge(builder, let_body, ge_result, o0) &&
              add_edge(builder, let_body, var_t1_result, o1) &&
              add_edge(builder, let_body, lit0_result, o2),
          "apply ge operands");
    apply_ge_result = result;
  }

  /* var t2 (the value stored by the write). */
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, let_body, catalog.var, groups, 2u,
                            &var_t2) == HIR_GRAPH_STATUS_OK,
          "var t2 node");
    HIRPortId s1, r1;
    CHECK(node_port(builder, var_t2, 0u, 0u, &s1) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, var_t2, 1u, 0u, &r1) == HIR_GRAPH_STATUS_OK,
          "var t2 ports");
    CHECK(add_edge(builder, let_body, body_t, s1), "var t2 source");
    var_t2_result = r1;
  }

  HIRNodeId write_node;
  HIRPortId write_result;
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, let_body, catalog.write, groups, 3u,
                            &write_node) == HIR_GRAPH_STATUS_OK,
          "write node");
    HIRPortId base, value_in, result;
    CHECK(node_port(builder, write_node, 0u, 0u, &base) ==
                  HIR_GRAPH_STATUS_OK &&
              node_port(builder, write_node, 1u, 0u, &value_in) ==
                  HIR_GRAPH_STATUS_OK &&
              node_port(builder, write_node, 2u, 0u, &result) ==
                  HIR_GRAPH_STATUS_OK,
          "write ports");
    CHECK(add_edge(builder, let_body, body_inbuf, base) &&
              add_edge(builder, let_body, var_t2_result, value_in),
          "write operands");
    write_result = result;
  }

  HIRNodeId if_node;
  HIRPortId if_capture0, if_capture1;
  {
    HIRPortType capture_types[] = {value_type(), value_type()};
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {capture_types, 2u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, let_body, catalog.if_node, groups, 3u,
                            &if_node) == HIR_GRAPH_STATUS_OK,
          "if node");
    HIRPortId condition, result;
    CHECK(node_port(builder, if_node, 0u, 0u, &condition) ==
                  HIR_GRAPH_STATUS_OK &&
              node_port(builder, if_node, 1u, 0u, &if_capture0) ==
                  HIR_GRAPH_STATUS_OK &&
              node_port(builder, if_node, 1u, 1u, &if_capture1) ==
                  HIR_GRAPH_STATUS_OK &&
              node_port(builder, if_node, 2u, 0u, &result) ==
                  HIR_GRAPH_STATUS_OK,
          "if ports");
    CHECK(add_edge(builder, let_body, apply_ge_result, condition) &&
              add_edge(builder, let_body, body_inbuf, if_capture0) &&
              add_edge(builder, let_body, body_t, if_capture1),
          "if operands");
  }

  /* THEN branch: returns var inbuf (reload of the stored place). */
  HIRRegionId then_region;
  HIRPortId then_inbuf, then_t, then_exit;
  CHECK(hir_builder_add_region(
            builder,
            &(HIRRegionDesc){.kind = 2,
                             .parent = let_body,
                             .owner_node = if_node,
                             .owner_role = HIR_GRAPH_ROLE_THEN},
            &then_region) == HIR_GRAPH_STATUS_OK,
        "then region");
  CHECK(add_import(builder, then_region,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &then_inbuf) &&
            add_bind(builder, if_node, then_region, HIR_GRAPH_ROLE_THEN,
                     if_capture0, then_inbuf),
        "then inbuf import");
  CHECK(add_import(builder, then_region,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &then_t) &&
            add_bind(builder, if_node, then_region, HIR_GRAPH_ROLE_THEN,
                     if_capture1, then_t),
        "then t import");
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    HIRNodeId var;
    HIRPortId source, result;
    CHECK(add_node_instance(builder, then_region, catalog.var, groups, 2u,
                            &var) == HIR_GRAPH_STATUS_OK,
          "then var node");
    CHECK(node_port(builder, var, 0u, 0u, &source) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, var, 1u, 0u, &result) == HIR_GRAPH_STATUS_OK,
          "then var ports");
    CHECK(add_edge(builder, then_region, then_inbuf, source),
          "then var source");
    CHECK(add_result_exit(builder, then_region, result, &then_exit),
          "then exit");
  }

  /* ELSE branch: inline lambda u -> add(u, 1), applied to t. The lambda has
   * no captures; its only body import is the parameter u. */
  HIRRegionId else_region;
  HIRPortId else_t, else_exit;
  CHECK(hir_builder_add_region(
            builder,
            &(HIRRegionDesc){.kind = 2,
                             .parent = let_body,
                             .owner_node = if_node,
                             .owner_role = HIR_GRAPH_ROLE_ELSE},
            &else_region) == HIR_GRAPH_STATUS_OK,
        "else region");
  CHECK(add_import(builder, else_region,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &else_t) &&
            add_bind(builder, if_node, else_region, HIR_GRAPH_ROLE_ELSE,
                     if_capture1, else_t),
        "else t import");

  HIRNodeId lambda;
  HIRPortId lambda_result;
  {
    HIRNodePortGroup groups[] = {
        {NULL, 0u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, else_region, catalog.lambda, groups, 2u,
                            &lambda) == HIR_GRAPH_STATUS_OK,
          "lambda node");
    CHECK(node_port(builder, lambda, 1u, 0u, &lambda_result) ==
              HIR_GRAPH_STATUS_OK,
          "lambda result port");
  }
  HIRRegionId lambda_body;
  HIRPortId param_import;
  CHECK(hir_builder_add_region(
            builder,
            &(HIRRegionDesc){.kind = 3,
                             .parent = else_region,
                             .owner_node = lambda,
                             .owner_role = HIR_GRAPH_ROLE_BODY},
            &lambda_body) == HIR_GRAPH_STATUS_OK,
        "lambda body region");
  CHECK(add_import(builder, lambda_body,
                   &(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u,
                                  HIR_GRAPH_MULT_UNRESTRICTED,
                                  HIR_GRAPH_PHASE_RUNTIME},
                   &param_import),
        "lambda param import (unbound)");
  HIRNodeId g_add2;
  HIRPortId g_add2_result;
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, lambda_body, catalog.global, groups, 1u,
                            &g_add2) == HIR_GRAPH_STATUS_OK,
          "lambda global add");
    CHECK(node_port(builder, g_add2, 0u, 0u, &g_add2_result) ==
              HIR_GRAPH_STATUS_OK,
          "lambda global add result");
    CHECK(set_global_identity(builder, g_add2, 0x4141u, 1u),
          "lambda global add identity");
  }
  HIRNodeId var_u;
  HIRPortId var_u_result;
  {
    HIRNodePortGroup groups[] = {
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u},
        {&(HIRPortType){HIR_GRAPH_PORT_VALUE, 42u, HIR_GRAPH_MULT_UNRESTRICTED,
                        HIR_GRAPH_PHASE_RUNTIME},
         1u}};
    CHECK(add_node_instance(builder, lambda_body, catalog.var, groups, 2u,
                            &var_u) == HIR_GRAPH_STATUS_OK,
          "lambda var u");
    HIRPortId source, result;
    CHECK(node_port(builder, var_u, 0u, 0u, &source) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, var_u, 1u, 0u, &result) == HIR_GRAPH_STATUS_OK,
          "lambda var u ports");
    CHECK(add_edge(builder, lambda_body, param_import, source),
          "lambda var u source");
    var_u_result = result;
  }
  HIRPortId lit1_result;
  {
    HIRPortType t1 = int_value_type(1u);
    HIRNodePortGroup groups[] = {{&t1, 1u}};
    HIRNodeId lit1;
    CHECK(add_node_instance(builder, lambda_body, catalog.literal, groups, 1u,
                            &lit1) == HIR_GRAPH_STATUS_OK,
          "lambda literal 1");
    CHECK(node_port(builder, lit1, 0u, 0u, &lit1_result) == HIR_GRAPH_STATUS_OK,
          "lambda literal 1 result");
  }
  HIRPortType add2_operand_types[3] = {value_type(), value_type(),
                                       int_value_type(1u)};
  HIRNodePortGroup apply_groups[] = {{add2_operand_types, 3u},
                                     {(HIRPortType[]){value_type()}, 1u}};
  HIRNodeId apply_b;
  HIRPortId apply_b_result;
  CHECK(add_node_instance(builder, lambda_body, catalog.apply, apply_groups, 2u,
                          &apply_b) == HIR_GRAPH_STATUS_OK,
        "lambda apply add");
  HIRPortId o0, o1, o2;
  CHECK(node_port(builder, apply_b, 0u, 0u, &o0) == HIR_GRAPH_STATUS_OK &&
            node_port(builder, apply_b, 0u, 1u, &o1) == HIR_GRAPH_STATUS_OK &&
            node_port(builder, apply_b, 0u, 2u, &o2) == HIR_GRAPH_STATUS_OK &&
            node_port(builder, apply_b, 1u, 0u, &apply_b_result) ==
                HIR_GRAPH_STATUS_OK,
        "lambda apply ports");
  CHECK(add_edge(builder, lambda_body, g_add2_result, o0) &&
            add_edge(builder, lambda_body, var_u_result, o1) &&
            add_edge(builder, lambda_body, lit1_result, o2),
        "lambda apply operands");
  CHECK(add_result_exit(builder, lambda_body, apply_b_result, NULL),
        "lambda exit");

  /* Apply the lambda: apply(lambda.result, t). */
  {
    HIRPortType l_operand_types[2] = {value_type(), value_type()};
    HIRNodePortGroup groups[] = {{l_operand_types, 2u},
                                 {(HIRPortType[]){value_type()}, 1u}};
    HIRNodeId apply_l;
    HIRPortId o0, o1, result;
    CHECK(add_node_instance(builder, else_region, catalog.apply, groups, 2u,
                            &apply_l) == HIR_GRAPH_STATUS_OK,
          "else apply lambda");
    CHECK(node_port(builder, apply_l, 0u, 0u, &o0) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, apply_l, 0u, 1u, &o1) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, apply_l, 1u, 0u, &result) ==
                  HIR_GRAPH_STATUS_OK,
          "else apply ports");
    CHECK(add_edge(builder, else_region, lambda_result, o0) &&
              add_edge(builder, else_region, else_t, o1),
          "else apply operands");
    CHECK(add_result_exit(builder, else_region, result, &else_exit),
          "else exit");
  }

  /* Sequence: write; if. */
  HIRNodeId seq;
  {
    HIRPortType item_types[2] = {value_type(), value_type()};
    HIRNodePortGroup groups[] = {{item_types, 2u},
                                 {(HIRPortType[]){value_type()}, 1u}};
    CHECK(add_node_instance(builder, let_body, catalog.sequence, groups, 2u,
                            &seq) == HIR_GRAPH_STATUS_OK,
          "sequence node");
    HIRPortId i0, i1, result;
    CHECK(node_port(builder, seq, 0u, 0u, &i0) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, seq, 0u, 1u, &i1) == HIR_GRAPH_STATUS_OK &&
              node_port(builder, seq, 1u, 0u, &result) == HIR_GRAPH_STATUS_OK,
          "sequence ports");
    HIRPortId if_result;
    CHECK(node_port(builder, if_node, 2u, 0u, &if_result) ==
              HIR_GRAPH_STATUS_OK,
          "if result port");
    CHECK(add_edge(builder, let_body, write_result, i0) &&
              add_edge(builder, let_body, if_result, i1),
          "sequence operands");
    CHECK(add_result_exit(builder, let_body, result, NULL), "body exit");
  }

  /* Root exit: let.result. */
  {
    HIRPortId root_exit_port;
    HIRExitId exit_id;
    HIRPortType type = value_type();
    CHECK(hir_builder_add_exit(builder, root, HIR_GRAPH_ROLE_NORMAL_EXIT,
                               &exit_id) == HIR_GRAPH_STATUS_OK,
          "root exit");
    CHECK(hir_builder_add_exit_port(builder, exit_id, &type, &root_exit_port) ==
              HIR_GRAPH_STATUS_OK,
          "root exit port");
    CHECK(add_edge(builder, root, let_result, root_exit_port),
          "root exit edge");
  }

  HIRGraph *graph = NULL;
  HIRStatus st = hir_builder_seal(builder, &graph);
  CHECK_OK(st, "seal");
  hir_builder_destroy(builder);

  HIRVerifyError verify_error;
  CHECK(hir_verify(graph, registry, &verify_error), "HIR graph verify: %s",
        hir_verify_code_name(verify_error.code));

  /* Missing source literal authority is a hard semantic failure. */
  HIREmitFunction *emitted = (HIREmitFunction *)(uintptr_t)1u;
  HIREmitError emit_error = {0};
  CHECK(!hir_emit_lower(graph, registry, function_node, NULL, NULL,
                        resolve_symbol, NULL, &emitted, &emit_error) &&
            emitted == NULL &&
            emit_error.code == HIR_GRAPH_EMIT_UNSUPPORTED_CORE,
        "type identity was incorrectly used as a literal value");
  CHECK(hir_emit_lower(graph, registry, function_node, fixture_constant, NULL,
                       resolve_symbol, NULL, &emitted, &emit_error),
        "hir_emit_lower: %s", emit_error.detail);
  CHECK(emitted != NULL, "no emitter function");

  ir_func_t *f = (ir_func_t *)emitted;
  char verify_buf[256];
  CHECK(ir_verify(f, verify_buf, sizeof(verify_buf)), "ir_verify: %s",
        verify_buf);

  /* The first real compiler boundary is verified IR -> verified MIR.
   * Testing only the debug VM cannot establish that the backend accepts
   * the produced control-flow and memory topology. */
  mach_func_t mir = {0};
  char machine_error[512] = {0};
  CHECK(mach_lower_ir(f, &mir, 0u, machine_error, sizeof(machine_error)),
        "machine lowering: %s", machine_error);
  CHECK(mach_verify(&mir, 0u, machine_error, sizeof(machine_error)),
        "machine verifier: %s", machine_error);
  CHECK(mir.block_len >= 3u && mir.inst_len != 0u,
        "machine lowering discarded structured control flow");
  mach_func_free(&mir);

  ir_dump(stdout, f, "hir_emit_fn");

  /* Execute on the emitter debug VM: locals[0] = &scratch (inbuf place). */
  int64_t scratch = 0;
  int64_t locals[4] = {0};
  locals[0] = (int64_t)(uintptr_t)&scratch;
  ir_eval_result_t result;
  char eval_buf[256];
  CHECK(ir_eval_with_calls(f, locals, 1u, 100000u, &result, vm_call, NULL,
                           eval_buf, sizeof(eval_buf)),
        "ir_eval: %s", eval_buf);
  CHECK(result.returned, "VM did not return");
  fprintf(stdout, "result=%" PRId64 " scratch=%" PRId64 "\n",
          (int64_t)result.result, scratch);
  CHECK((int64_t)result.result == 7, "unexpected result %" PRId64,
        (int64_t)result.result);
  CHECK(scratch == 7, "unexpected scratch store %" PRId64, (int64_t)scratch);

  ir_eval_result_free(&result);
  bool force_else = true;
  scratch = 0;
  CHECK(ir_eval_with_calls(f, locals, 1u, 100000u, &result, vm_call,
                           &force_else, eval_buf, sizeof(eval_buf)),
        "ir_eval else arm: %s", eval_buf);
  CHECK(result.returned && result.result == 8 && scratch == 7,
        "else arm was not preserved (result=%" PRId64 ", scratch=%" PRId64 ")",
        (int64_t)result.result, scratch);
  ir_eval_result_free(&result);

  /* The graph adapter must enter Emit's normal module, optimization and
   * object-emission path, not stop at verified instruction IR or MIR. */
  const char *build_dir = getenv("MONAD_EMIT_BUILD_DIR");
  if (!build_dir || !build_dir[0])
    build_dir = "build";
  char object_path[1024];
  char optimized_object_path[1024];
  int object_path_len = snprintf(object_path, sizeof(object_path),
                                 "%s/hir_graph_entry.o", build_dir);
  int optimized_path_len =
      snprintf(optimized_object_path, sizeof(optimized_object_path),
               "%s/hir_graph_entry_o2.o", build_dir);
  CHECK(object_path_len >= 0 && (size_t)object_path_len < sizeof(object_path) &&
            optimized_path_len >= 0 &&
            (size_t)optimized_path_len < sizeof(optimized_object_path),
        "native object path overflow");

  hir_module_t module = {0};
  char module_error[512] = {0};
  CHECK(hir_module_add(&module, "hir_graph_entry", f, module_error,
                       sizeof(module_error)),
        "HIR module add: %s", module_error);
  CHECK(hir_module_set_entry(&module, "hir_graph_entry", module_error,
                             sizeof(module_error)),
        "HIR module entry: %s", module_error);
  CHECK(hir_module_verify(&module, module_error, sizeof(module_error)),
        "HIR module verify: %s", module_error);
  native_target_request_t target_request = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV,
  };
  native_target_info_t target = {0};
  CHECK(native_target_info_init(&target, &target_request),
        "native target initialization");
  CHECK(hir_module_emit_object(&module, &target, object_path, module_error,
                               sizeof(module_error)),
        "HIR graph native object: %s", module_error);
  CHECK(hir_module_optimize(&module, 2, module_error, sizeof(module_error)),
        "HIR graph module optimization: %s", module_error);
  CHECK(hir_module_verify(&module, module_error, sizeof(module_error)),
        "optimized HIR module verify: %s", module_error);
  CHECK(hir_module_emit_object(&module, &target, optimized_object_path,
                               module_error, sizeof(module_error)),
        "optimized HIR graph native object: %s", module_error);
  hir_module_free(&module);

  /* Public entry points must reject invalid references and leave no
   * published output, including when the caller passes non-NULL garbage. */
  HIREmitFunction *invalid = (HIREmitFunction *)(uintptr_t)1u;
  CHECK(!hir_emit_lower(graph, registry, HIR_GRAPH_NODE_INVALID, NULL, NULL,
                        NULL, NULL, &invalid, &emit_error) &&
            invalid == NULL &&
            emit_error.code == HIR_GRAPH_EMIT_INVALID_ARGUMENT,
        "invalid entry node was published");
  invalid = (HIREmitFunction *)(uintptr_t)1u;
  CHECK(!hir_emit_lower(graph, NULL, function_node, NULL, NULL, NULL, NULL,
                        &invalid, &emit_error) &&
            invalid == NULL &&
            emit_error.code == HIR_GRAPH_EMIT_INVALID_ARGUMENT,
        "unverified registry was published");
  HIRSchemaRegistry *wrong_registry = hir_schema_registry_create();
  CHECK(wrong_registry != NULL &&
            hir_schema_registry_freeze(wrong_registry) == HIR_GRAPH_STATUS_OK,
        "wrong registry fixture");
  invalid = (HIREmitFunction *)(uintptr_t)1u;
  CHECK(!hir_emit_lower(graph, wrong_registry, function_node, NULL, NULL, NULL,
                        NULL, &invalid, &emit_error) &&
            invalid == NULL &&
            emit_error.code == HIR_GRAPH_EMIT_VERIFICATION_FAILED,
        "mismatched schema digest was not rejected");
  hir_schema_registry_destroy(wrong_registry);
  CHECK(test_detached_effect_rejection(registry, &catalog),
        "detached effect passed through value-only runtime projection");
  ir_func_free(f);
  hir_graph_destroy(graph);
  hir_schema_registry_destroy(registry);
  keep_symbols();
  printf("PASS\n");
  return 0;

fail:
  return 1;
}
