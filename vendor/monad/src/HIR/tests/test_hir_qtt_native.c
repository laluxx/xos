#include "HIR/qtt_native.h"
#include "hir_internal.h"
#include "qtt/semantic_ir.h"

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

struct QttSemanticFunction {
  const QttCoreNode *source;
  QttSemanticNode *nodes;
  size_t node_count;
  uint64_t module_id;
  QttSemanticIrValidation validation;
  QttSemanticEffectJudgment effect;
  QttResourceBlock *resources;
  QttSemanticCapabilityTransition *transitions;
  size_t transition_count;
  QttSemanticCapabilityEdge *edges;
  size_t edge_count;
};

QttSemanticIrValidation qtt_semantic_ir_verify(const QttSemanticFunction *f,
                                               const QttCoreNode *core) {
  return f && core == f->source ? f->validation
                                : QTT_SEMANTIC_IR_SOURCE_MISMATCH;
}
size_t qtt_semantic_ir_node_count(const QttSemanticFunction *f) {
  return f->node_count;
}
QttSemanticNode *qtt_semantic_ir_nodes(QttSemanticFunction *f) {
  return f->nodes;
}
size_t qtt_semantic_ir_evidence_count(const QttSemanticFunction *f) {
  (void)f;
  return 0;
}
QttSemanticGradeEvidence *qtt_semantic_ir_evidence(QttSemanticFunction *f) {
  (void)f;
  return NULL;
}
size_t qtt_semantic_ir_destructor_count(const QttSemanticFunction *f) {
  (void)f;
  return 0;
}
QttSemanticDestructorEvidence *
qtt_semantic_ir_destructors(QttSemanticFunction *f) {
  (void)f;
  return NULL;
}
size_t qtt_semantic_ir_transition_count(const QttSemanticFunction *f) {
  return f->transition_count;
}
QttSemanticCapabilityTransition *
qtt_semantic_ir_transitions(QttSemanticFunction *f) {
  return f->transitions;
}
size_t qtt_semantic_ir_edge_count(const QttSemanticFunction *f) {
  return f->edge_count;
}
QttSemanticCapabilityEdge *qtt_semantic_ir_edges(QttSemanticFunction *f) {
  return f->edges;
}
size_t qtt_semantic_ir_call_count(const QttSemanticFunction *f) {
  (void)f;
  return 0;
}
QttSemanticCallEvidence *qtt_semantic_ir_calls(QttSemanticFunction *f) {
  (void)f;
  return NULL;
}
size_t qtt_semantic_ir_closure_field_count(const QttSemanticFunction *f) {
  (void)f;
  return 0;
}
QttSemanticClosureFieldEvidence *
qtt_semantic_ir_closure_fields(QttSemanticFunction *f) {
  (void)f;
  return NULL;
}
bool qtt_semantic_ir_solved_usage_for(QttSemanticFunction *f, QttCoreVar v,
                                      QttQuantity *q) {
  (void)f;
  (void)v;
  (void)q;
  return false;
}
const QttCoreNode *qtt_semantic_ir_source(const QttSemanticFunction *f) {
  return f->source;
}
uint64_t qtt_semantic_ir_module_id(const QttSemanticFunction *f) {
  return f->module_id;
}
const QttSemanticEffectJudgment *
qtt_semantic_ir_effect_judgment(const QttSemanticFunction *f) {
  return &f->effect;
}
QttResourceBlock *qtt_semantic_ir_resources(QttSemanticFunction *f) {
  return f->resources;
}
QttCoreEffectRuntimePolicy
qtt_core_effect_runtime_policy(const QttCoreNode *handle) {
  if (!handle || handle->kind != QTT_CORE_HANDLE)
    return QTT_CORE_EFFECT_RUNTIME_INVALID;
  switch (handle->handle.resumption_class) {
  case QTT_CORE_RESUMPTION_ABORTIVE:
    return QTT_CORE_EFFECT_RUNTIME_ABORTIVE_DIRECT;
  case QTT_CORE_RESUMPTION_ONE_SHOT:
    return QTT_CORE_EFFECT_RUNTIME_ONE_SHOT_LINEAR;
  case QTT_CORE_RESUMPTION_MULTI_SHOT:
  case QTT_CORE_RESUMPTION_UNRESTRICTED:
    return QTT_CORE_EFFECT_RUNTIME_UNSUPPORTED_MULTI_SHOT;
  }
  return QTT_CORE_EFFECT_RUNTIME_INVALID;
}

static QttSemanticNode sem_node(QttCoreKind kind, const QttCoreNode *source,
                                uint64_t type_id) {
  QttSemanticNode n;
  memset(&n, 0, sizeof(n));
  n.kind = kind;
  n.source = source;
  n.type_id.value = type_id;
  n.representation = QTT_REP_IMMEDIATE;
  n.capability = QTT_SEMANTIC_CAPABILITY_NONE;
  n.grade_role = QTT_SEMANTIC_GRADE_RESULT_DEMAND;
  return n;
}

bool hir_qtt_test_make_valid_let_artifact(HIRQttNativeArtifact **out_artifact) {
  if (!out_artifact)
    return false;
  *out_artifact = NULL;

  QttCoreVar x = {7, 11};
  QttCoreNode literal, var, let;
  memset(&literal, 0, sizeof(literal));
  memset(&var, 0, sizeof(var));
  memset(&let, 0, sizeof(let));
  literal.kind = QTT_CORE_LITERAL;
  literal.line = 1;
  literal.column = 9;
  var.kind = QTT_CORE_VAR;
  var.var = x;
  var.line = 1;
  var.column = 20;
  let.kind = QTT_CORE_LET;
  let.let.binding = x;
  let.let.value = &literal;
  let.let.body = &var;
  let.line = 1;
  let.column = 1;

  QttSemanticNode nodes[3];
  nodes[0] = sem_node(QTT_CORE_LET, &let, 42);
  nodes[0].subtree_size = 3;
  nodes[1] = sem_node(QTT_CORE_LITERAL, &literal, 42);
  nodes[1].subtree_size = 1;
  nodes[2] = sem_node(QTT_CORE_VAR, &var, 42);
  nodes[2].subtree_size = 1;
  nodes[2].var = x;

  QttSemanticFunction f = {.source = &let,
                           .nodes = nodes,
                           .node_count = 3,
                           .module_id = 7,
                           .validation = QTT_SEMANTIC_IR_VALID};
  HIRQttNativeError err;
  return hir_qtt_native_lower(&f, out_artifact, &err);
}

static void test_verified_let_lowering(void) {
  HIRQttNativeArtifact *artifact = NULL;
  CHECK(hir_qtt_test_make_valid_let_artifact(&artifact));
  CHECK(artifact != NULL);
  CHECK(hir_graph_region_count(artifact->graph) == 2);
  CHECK(hir_graph_node_count(artifact->graph) == 4);
  CHECK(hir_graph_edge_count(artifact->graph) == 4);
  CHECK(hir_graph_binding_count(artifact->graph) == 2);
  CHECK(hir_graph_exit_count(artifact->graph) == 2);
  CHECK(hir_graph_attribute_count(artifact->graph) > 0);

  HIRVerifyError verr;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  HIRNodeId let_node, literal_node, var_node;
  CHECK(hir_qtt_native_semantic_node(artifact, 0, &let_node));
  CHECK(hir_qtt_native_semantic_node(artifact, 1, &literal_node));
  CHECK(hir_qtt_native_semantic_node(artifact, 2, &var_node));
  CHECK(let_node != literal_node && literal_node != var_node);

  HIRNodeDesc nd;
  CHECK(hir_graph_node(artifact->graph, let_node, &nd) == HIR_GRAPH_STATUS_OK);
  CHECK(strcmp(hir_schema_registry_name(artifact->registry, nd.schema),
               "qtt.let") == 0);
  CHECK(nd.port_count == 2); /* value + result; no outer captures */

  HIRPortDesc pd;
  CHECK(hir_graph_port(artifact->graph, nd.first_port, &pd) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(pd.schema_port_ordinal == 0 && pd.schema_port_instance == 0);
  CHECK(pd.type.payload == 42);

  hir_qtt_native_artifact_destroy(artifact);
}

static void test_qtt_rejection_is_fail_closed(void) {
  QttCoreNode literal;
  memset(&literal, 0, sizeof(literal));
  literal.kind = QTT_CORE_LITERAL;
  QttSemanticNode node = sem_node(QTT_CORE_LITERAL, &literal, 1);
  QttSemanticFunction f = {.source = &literal,
                           .nodes = &node,
                           .node_count = 1,
                           .module_id = 1,
                           .validation = QTT_SEMANTIC_IR_TYPE_MISMATCH};
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(!hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(artifact == NULL);
  CHECK(err.code == HIR_GRAPH_QTT_NATIVE_QTT_REJECTED);
  CHECK(err.qtt_validation == QTT_SEMANTIC_IR_TYPE_MISMATCH);
}

static size_t count_schema(const HIRQttNativeArtifact *artifact,
                           const char *name) {
  size_t count = 0u;
  for (HIRNodeId n = 0; n < hir_graph_node_count(artifact->graph); ++n) {
    HIRNodeDesc desc;
    CHECK(hir_graph_node(artifact->graph, n, &desc) == HIR_GRAPH_STATUS_OK);
    const char *actual =
        hir_schema_registry_name(artifact->registry, desc.schema);
    if (actual && strcmp(actual, name) == 0)
      ++count;
  }
  return count;
}

static QttSemanticCapabilityTransition
transition_for(size_t ordinal, const QttResourceOp *op,
               QttSemanticCapability before, QttSemanticCapability after,
               QttSemanticCapability target_after, QttControlPathStep *path,
               size_t path_count) {
  QttSemanticCapabilityTransition t;
  memset(&t, 0, sizeof(t));
  t.ordinal = ordinal;
  t.kind = op->kind;
  t.var = op->var;
  t.target = op->target;
  t.place = op->place;
  t.representation = op->representation;
  t.loan_kind = op->loan_kind;
  t.before = before;
  t.after = after;
  t.target_after = target_after;
  t.control_path = path;
  t.control_path_count = path_count;
  return t;
}

static uint64_t edge_fingerprint_one(QttCoreVar var) {
  uint64_t item = var.module_id * UINT64_C(0x9e3779b185ebca87);
  item ^= var.binder_id * UINT64_C(0xc2b2ae3d27d4eb4f);
  uint64_t sum = (UINT64_C(0x9e3779b97f4a7c15) ^ UINT64_C(1)) + item;
  uint64_t product = UINT64_C(1099511628211) * (item | UINT64_C(1));
  return sum ^ product;
}

static void test_resource_protocol_is_executable(void) {
  QttCoreNode literal;
  memset(&literal, 0, sizeof(literal));
  literal.kind = QTT_CORE_LITERAL;
  QttSemanticNode semantic = sem_node(QTT_CORE_LITERAL, &literal, 17);
  semantic.subtree_size = 1;

  QttCoreVar x = {9, 41};
  QttResourceOp ops[2];
  memset(ops, 0, sizeof(ops));
  ops[0].kind = QTT_RESOURCE_ALLOC;
  ops[0].var = x;
  ops[0].representation = QTT_REP_OWNED_HEAP;
  ops[0].loan_kind = QTT_LOAN_SHARED;
  ops[1].kind = QTT_RESOURCE_DROP;
  ops[1].var = x;
  ops[1].representation = QTT_REP_OWNED_HEAP;
  ops[1].loan_kind = QTT_LOAN_SHARED;
  QttResourceBlock block = {ops, 2};

  QttSemanticCapabilityTransition transitions[2];
  transitions[0] = transition_for(0, &ops[0], QTT_SEMANTIC_CAPABILITY_NONE,
                                  QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_NONE, NULL, 0);
  transitions[1] = transition_for(1, &ops[1], QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_NONE,
                                  QTT_SEMANTIC_CAPABILITY_NONE, NULL, 0);

  QttSemanticFunction f = {
      .source = &literal,
      .nodes = &semantic,
      .node_count = 1,
      .module_id = 9,
      .validation = QTT_SEMANTIC_IR_VALID,
      .resources = &block,
      .transitions = transitions,
      .transition_count = 2,
  };
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(artifact->transition_node_count == 2);
  CHECK(artifact->authority_count == 1);
  HIRQttNativeAuthority authority;
  CHECK(hir_qtt_native_authority(artifact, 0, &authority));
  CHECK(authority.module_id == 9 && authority.binder_id == 41);
  HIRNodeId alloc, drop;
  CHECK(hir_qtt_native_transition_node(artifact, 0, &alloc));
  CHECK(hir_qtt_native_transition_node(artifact, 1, &drop));
  CHECK(alloc != drop);
  CHECK(count_schema(artifact, "qtt.resource.alloc") == 1);
  CHECK(count_schema(artifact, "qtt.resource.drop") == 1);
  HIRVerifyError verr;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  hir_qtt_native_artifact_destroy(artifact);
}

static void test_resource_branch_replays_edge_certificate(void) {
  QttCoreNode literal;
  memset(&literal, 0, sizeof(literal));
  literal.kind = QTT_CORE_LITERAL;
  QttSemanticNode semantic = sem_node(QTT_CORE_LITERAL, &literal, 19);
  semantic.subtree_size = 1;
  QttCoreVar x = {12, 7};

  QttResourceOp then_op, else_op;
  memset(&then_op, 0, sizeof(then_op));
  memset(&else_op, 0, sizeof(else_op));
  then_op.kind = else_op.kind = QTT_RESOURCE_BORROW;
  then_op.var = else_op.var = x;
  then_op.representation = else_op.representation = QTT_REP_OWNED_HEAP;
  then_op.loan_kind = else_op.loan_kind = QTT_LOAN_SHARED;
  QttResourceBlock then_block = {&then_op, 1};
  QttResourceBlock else_block = {&else_op, 1};

  QttResourceOp ops[3];
  memset(ops, 0, sizeof(ops));
  ops[0].kind = QTT_RESOURCE_ALLOC;
  ops[0].var = x;
  ops[0].representation = QTT_REP_OWNED_HEAP;
  ops[0].loan_kind = QTT_LOAN_SHARED;
  ops[1].kind = QTT_RESOURCE_BRANCH;
  ops[1].branch.then_block = &then_block;
  ops[1].branch.else_block = &else_block;
  ops[2].kind = QTT_RESOURCE_DROP;
  ops[2].var = x;
  ops[2].representation = QTT_REP_OWNED_HEAP;
  ops[2].loan_kind = QTT_LOAN_SHARED;
  QttResourceBlock block = {ops, 3};

  QttControlPathStep then_path[] = {{0, false}};
  QttControlPathStep else_path[] = {{0, true}};
  QttSemanticCapabilityTransition transitions[4];
  transitions[0] = transition_for(0, &ops[0], QTT_SEMANTIC_CAPABILITY_NONE,
                                  QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_NONE, NULL, 0);
  transitions[1] = transition_for(1, &then_op, QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_NONE, then_path, 1);
  transitions[2] = transition_for(2, &else_op, QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_NONE, else_path, 1);
  transitions[3] = transition_for(3, &ops[2], QTT_SEMANTIC_CAPABILITY_OWNED,
                                  QTT_SEMANTIC_CAPABILITY_NONE,
                                  QTT_SEMANTIC_CAPABILITY_NONE, NULL, 0);
  uint64_t fp = edge_fingerprint_one(x);
  QttSemanticCapabilityEdge edges[2] = {
      {.branch_ordinal = 0,
       .arm = QTT_SEMANTIC_EDGE_THEN,
       .transition_offset = 1,
       .transition_count = 1,
       .entry_live_count = 1,
       .exit_live_count = 1,
       .entry_context_fingerprint = fp,
       .exit_context_fingerprint = fp},
      {.branch_ordinal = 0,
       .arm = QTT_SEMANTIC_EDGE_ELSE,
       .transition_offset = 2,
       .transition_count = 1,
       .entry_live_count = 1,
       .exit_live_count = 1,
       .entry_context_fingerprint = fp,
       .exit_context_fingerprint = fp},
  };
  QttSemanticFunction f = {
      .source = &literal,
      .nodes = &semantic,
      .node_count = 1,
      .module_id = 12,
      .validation = QTT_SEMANTIC_IR_VALID,
      .resources = &block,
      .transitions = transitions,
      .transition_count = 4,
      .edges = edges,
      .edge_count = 2,
  };
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(artifact->branch_node_count == 1);
  HIRNodeId branch;
  CHECK(hir_qtt_native_branch_node(artifact, 0, &branch));
  CHECK(count_schema(artifact, "qtt.resource.branch") == 1);
  CHECK(hir_graph_binding_count(artifact->graph) >= 4);
  HIRVerifyError verr;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  hir_qtt_native_artifact_destroy(artifact);
}

static void test_effect_perform_threads_linear_authority(void) {
  QttCoreNode argument, perform;
  memset(&argument, 0, sizeof(argument));
  memset(&perform, 0, sizeof(perform));
  argument.kind = QTT_CORE_LITERAL;
  perform.kind = QTT_CORE_PERFORM;
  perform.perform.capability_id = 0xabc;
  perform.perform.constructor_id = 0xdef;
  perform.perform.argument = &argument;
  QttSemanticNode nodes[2];
  nodes[0] = sem_node(QTT_CORE_PERFORM, &perform, 22);
  nodes[0].subtree_size = 2;
  nodes[1] = sem_node(QTT_CORE_LITERAL, &argument, 21);
  nodes[1].subtree_size = 1;
  QttSemanticFunction f = {
      .source = &perform,
      .nodes = nodes,
      .node_count = 2,
      .module_id = 3,
      .validation = QTT_SEMANTIC_IR_VALID,
  };
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(count_schema(artifact, "qtt.effect.seed") == 1);
  CHECK(count_schema(artifact, "qtt.effect.perform") == 1);
  CHECK(count_schema(artifact, "qtt.effect.finish") == 1);
  HIRNodeId effect_node;
  CHECK(hir_qtt_native_effect_node(artifact, 0, &effect_node));
  HIRNodeDesc effect_desc;
  CHECK(hir_graph_node(artifact->graph, effect_node, &effect_desc) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(strcmp(hir_schema_registry_name(artifact->registry, effect_desc.schema),
               "qtt.effect.perform") == 0);
  HIRVerifyError verr;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  CHECK(hir_qtt_native_verify_artifact(artifact, &err));

  /* Hostile dialect-only mutation: keep the graph structurally well typed by
   * changing both ends of one edge, but break the effect step's authority
   * identity. The generic kernel must still accept the topology while the
   * QTT dialect verifier rejects the semantic protocol. */
  HIRPortId effect_out = HIR_GRAPH_PORT_INVALID;
  for (uint32_t i = 0; i < effect_desc.port_count; ++i) {
    HIRPortId port_id = effect_desc.first_port + i;
    HIRPortDesc port;
    CHECK(hir_graph_port(artifact->graph, port_id, &port) ==
          HIR_GRAPH_STATUS_OK);
    if (port.schema_port_ordinal == 1u && port.schema_port_instance == 0u)
      effect_out = port_id;
  }
  CHECK(effect_out != HIR_GRAPH_PORT_INVALID);
  size_t use_count = 0u;
  CHECK(hir_graph_output_use_count(artifact->graph, effect_out, &use_count) ==
        HIR_GRAPH_STATUS_OK);
  CHECK(use_count == 1u);
  HIREdgeId edge;
  HIRPortId finish_in;
  CHECK(hir_graph_output_use(artifact->graph, effect_out, 0u, &edge,
                             &finish_in) == HIR_GRAPH_STATUS_OK);
  (void)edge;
  artifact->graph->ports[effect_out].type.payload ^= UINT64_C(0x10000);
  artifact->graph->ports[finish_in].type.payload =
      artifact->graph->ports[effect_out].type.payload;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  CHECK(!hir_qtt_native_verify_artifact(artifact, &err));
  CHECK(err.code == HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH);
  hir_qtt_native_artifact_destroy(artifact);
}

static void test_effect_branch_has_uniform_authority_interface(void) {
  QttCoreNode condition, then_arg, else_arg, then_perform, else_perform, branch;
  memset(&condition, 0, sizeof(condition));
  memset(&then_arg, 0, sizeof(then_arg));
  memset(&else_arg, 0, sizeof(else_arg));
  memset(&then_perform, 0, sizeof(then_perform));
  memset(&else_perform, 0, sizeof(else_perform));
  memset(&branch, 0, sizeof(branch));
  condition.kind = then_arg.kind = else_arg.kind = QTT_CORE_LITERAL;
  then_perform.kind = else_perform.kind = QTT_CORE_PERFORM;
  then_perform.perform.capability_id = else_perform.perform.capability_id =
      0x5151;
  then_perform.perform.constructor_id = 0x10;
  else_perform.perform.constructor_id = 0x11;
  then_perform.perform.argument = &then_arg;
  else_perform.perform.argument = &else_arg;
  branch.kind = QTT_CORE_IF;
  branch.conditional.condition = &condition;
  branch.conditional.then_branch = &then_perform;
  branch.conditional.else_branch = &else_perform;

  QttSemanticNode nodes[6];
  nodes[0] = sem_node(QTT_CORE_IF, &branch, 60);
  nodes[0].subtree_size = 6;
  nodes[1] = sem_node(QTT_CORE_LITERAL, &condition, 1);
  nodes[1].subtree_size = 1;
  nodes[2] = sem_node(QTT_CORE_PERFORM, &then_perform, 60);
  nodes[2].subtree_size = 2;
  nodes[3] = sem_node(QTT_CORE_LITERAL, &then_arg, 59);
  nodes[3].subtree_size = 1;
  nodes[4] = sem_node(QTT_CORE_PERFORM, &else_perform, 60);
  nodes[4].subtree_size = 2;
  nodes[5] = sem_node(QTT_CORE_LITERAL, &else_arg, 59);
  nodes[5].subtree_size = 1;
  QttSemanticFunction f = {.source = &branch,
                           .nodes = nodes,
                           .node_count = 6,
                           .module_id = 6,
                           .validation = QTT_SEMANTIC_IR_VALID};
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(count_schema(artifact, "qtt.effect.branch") == 1);
  CHECK(count_schema(artifact, "qtt.effect.perform") == 2);
  HIRNodeId effect_branch, then_effect, else_effect;
  CHECK(hir_qtt_native_effect_node(artifact, 0, &effect_branch));
  CHECK(hir_qtt_native_effect_node(artifact, 2, &then_effect));
  CHECK(hir_qtt_native_effect_node(artifact, 4, &else_effect));
  CHECK(effect_branch != then_effect && effect_branch != else_effect);
  HIRVerifyError verr;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  hir_qtt_native_artifact_destroy(artifact);
}

static void test_one_shot_handler_has_scoped_resumption(void) {
  QttCoreNode argument, perform, clause, handle;
  memset(&argument, 0, sizeof(argument));
  memset(&perform, 0, sizeof(perform));
  memset(&clause, 0, sizeof(clause));
  memset(&handle, 0, sizeof(handle));
  argument.kind = QTT_CORE_LITERAL;
  perform.kind = QTT_CORE_PERFORM;
  perform.perform.capability_id = 0x111;
  perform.perform.constructor_id = 0x222;
  perform.perform.argument = &argument;
  clause.kind = QTT_CORE_LITERAL;
  handle.kind = QTT_CORE_HANDLE;
  handle.handle.capability_id = 0x111;
  handle.handle.resumption_class = QTT_CORE_RESUMPTION_ONE_SHOT;
  handle.handle.deep = true;
  handle.handle.selected_operation = &perform;
  handle.handle.computation = &perform;
  handle.handle.clause = &clause;

  QttSemanticNode nodes[4];
  nodes[0] = sem_node(QTT_CORE_HANDLE, &handle, 31);
  nodes[0].subtree_size = 4;
  nodes[1] = sem_node(QTT_CORE_PERFORM, &perform, 31);
  nodes[1].subtree_size = 2;
  nodes[2] = sem_node(QTT_CORE_LITERAL, &argument, 30);
  nodes[2].subtree_size = 1;
  nodes[3] = sem_node(QTT_CORE_LITERAL, &clause, 31);
  nodes[3].subtree_size = 1;
  QttSemanticFunction f = {
      .source = &handle,
      .nodes = nodes,
      .node_count = 4,
      .module_id = 4,
      .validation = QTT_SEMANTIC_IR_VALID,
  };
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(count_schema(artifact, "qtt.effect.handle") == 1);
  CHECK(count_schema(artifact, "qtt.effect.resumption_contract") == 1);
  CHECK(count_schema(artifact, "qtt.effect.resumption_end") == 1);
  HIRNodeId handler_protocol, perform_protocol;
  CHECK(hir_qtt_native_effect_node(artifact, 0, &handler_protocol));
  CHECK(hir_qtt_native_effect_node(artifact, 1, &perform_protocol));
  CHECK(handler_protocol != perform_protocol);
  HIRVerifyError verr;
  CHECK(hir_verify(artifact->graph, artifact->registry, &verr));
  hir_qtt_native_artifact_destroy(artifact);
}

static void test_multishot_handler_fails_closed(void) {
  QttCoreNode argument, perform, clause, handle;
  memset(&argument, 0, sizeof(argument));
  memset(&perform, 0, sizeof(perform));
  memset(&clause, 0, sizeof(clause));
  memset(&handle, 0, sizeof(handle));
  argument.kind = QTT_CORE_LITERAL;
  perform.kind = QTT_CORE_PERFORM;
  perform.perform.capability_id = 77;
  perform.perform.constructor_id = 88;
  perform.perform.argument = &argument;
  clause.kind = QTT_CORE_LITERAL;
  handle.kind = QTT_CORE_HANDLE;
  handle.handle.capability_id = 77;
  handle.handle.resumption_class = QTT_CORE_RESUMPTION_MULTI_SHOT;
  handle.handle.deep = true;
  handle.handle.selected_operation = &perform;
  handle.handle.computation = &perform;
  handle.handle.clause = &clause;
  QttSemanticNode nodes[4];
  nodes[0] = sem_node(QTT_CORE_HANDLE, &handle, 1);
  nodes[0].subtree_size = 4;
  nodes[1] = sem_node(QTT_CORE_PERFORM, &perform, 1);
  nodes[1].subtree_size = 2;
  nodes[2] = sem_node(QTT_CORE_LITERAL, &argument, 1);
  nodes[2].subtree_size = 1;
  nodes[3] = sem_node(QTT_CORE_LITERAL, &clause, 1);
  nodes[3].subtree_size = 1;
  QttSemanticFunction f = {.source = &handle,
                           .nodes = nodes,
                           .node_count = 4,
                           .module_id = 5,
                           .validation = QTT_SEMANTIC_IR_VALID};
  HIRQttNativeArtifact *artifact = NULL;
  HIRQttNativeError err;
  CHECK(!hir_qtt_native_lower(&f, &artifact, &err));
  CHECK(artifact == NULL);
  CHECK(err.code == HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH);
}

int main(void) {
  test_verified_let_lowering();
  test_qtt_rejection_is_fail_closed();
  test_resource_protocol_is_executable();
  test_resource_branch_replays_edge_certificate();
  test_effect_perform_threads_linear_authority();
  test_effect_branch_has_uniform_authority_interface();
  test_one_shot_handler_has_scoped_resumption();
  test_multishot_handler_fails_closed();
  puts("test_qtt_native: ok");
  return 0;
}
