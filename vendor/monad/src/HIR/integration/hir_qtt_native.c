#include "HIR/qtt_native.h"
#include "qtt/semantic_ir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * The bridge is deliberately outside libmonad_hir_graph.a: QTT is an untrusted
 * producer. It may use QTT's rich structures, but the only artifact that
 * escapes is a sealed graph accepted by hir_verify().
 */

enum {
  HIR_GRAPH_QTT_REGION_ROOT = 0,
  HIR_GRAPH_QTT_REGION_LEXICAL = 1,
  HIR_GRAPH_QTT_REGION_BRANCH = 2,
  HIR_GRAPH_QTT_REGION_CLOSURE = 3,
  HIR_GRAPH_QTT_REGION_HANDLER = 4,
  HIR_GRAPH_QTT_REGION_LOAN = 5,
};

typedef struct ProofBuffer {
  uint8_t *data;
  size_t size;
  size_t capacity;
} ProofBuffer;

typedef struct ValueRef {
  HIRPortId port;
  HIRPortType type;
} ValueRef;

typedef struct Binding {
  QttCoreVar var;
  ValueRef value;
  HIRRegionId region;
  bool formal;
} Binding;

typedef struct BindingEnv {
  Binding *items;
  size_t count;
  size_t capacity;
} BindingEnv;

typedef struct VarType {
  QttCoreVar var;
  HIRTypeId type;
} VarType;

typedef struct VarTypes {
  VarType *items;
  size_t count;
  size_t capacity;
} VarTypes;

typedef struct VarList {
  QttCoreVar *items;
  size_t count;
  size_t capacity;
} VarList;

typedef struct DialectSchemas {
  HIRSchemaId function;
  HIRSchemaId literal;
  HIRSchemaId global;
  HIRSchemaId var;
  HIRSchemaId lambda;
  HIRSchemaId apply;
  HIRSchemaId let;
  HIRSchemaId conditional;
  HIRSchemaId sequence;
  HIRSchemaId place;
  HIRSchemaId write;
  HIRSchemaId borrow;
  HIRSchemaId perform;
  HIRSchemaId handle;
  HIRSchemaId quote;

  HIRSchemaId resource_alloc;
  HIRSchemaId resource_borrow;
  HIRSchemaId resource_alias;
  HIRSchemaId resource_end_alias;
  HIRSchemaId resource_move;
  HIRSchemaId resource_move_place;
  HIRSchemaId resource_move_alias;
  HIRSchemaId resource_write_alias;
  HIRSchemaId resource_drop;
  HIRSchemaId resource_dup;
  HIRSchemaId resource_rehome;
  HIRSchemaId resource_replace;
  HIRSchemaId resource_branch;

  HIRSchemaId effect_seed;
  HIRSchemaId effect_perform;
  HIRSchemaId effect_handle;
  HIRSchemaId effect_branch;
  HIRSchemaId effect_finish;
  HIRSchemaId resumption_contract;
  HIRSchemaId resumption_end;
} DialectSchemas;

typedef struct AuthorityTable {
  HIRQttNativeAuthority *items;
  size_t count;
  size_t capacity;
} AuthorityTable;

typedef struct ProtocolCapability {
  QttCoreVar var;
  ValueRef token;
} ProtocolCapability;

typedef struct ProtocolLoan {
  QttCoreVar alias;
  QttCoreVar target;
  QttCoreVar parent_alias;
  QttPlace place;
  QttLoanKind kind;
  bool active;
  bool suspends_parent;
  ValueRef token;
} ProtocolLoan;

typedef struct ProtocolState {
  ProtocolCapability *capabilities;
  size_t capability_count;
  size_t capability_capacity;
  ProtocolLoan *loans;
  size_t loan_count;
  size_t loan_capacity;
} ProtocolState;

typedef struct ControlPath {
  QttControlPathStep *items;
  size_t count;
  size_t capacity;
} ControlPath;

typedef struct EffectToken {
  uint64_t capability_id;
  ValueRef token;
} EffectToken;

typedef struct EffectState {
  EffectToken *items;
  size_t count;
  size_t capacity;
} EffectState;

typedef struct LowerContext {
  QttSemanticFunction *function;
  const QttCoreNode *source;
  QttSemanticNode *semantic;
  size_t semantic_count;
  size_t semantic_cursor;

  HIRSchemaRegistry *registry;
  HIRBuilder *builder;
  DialectSchemas schemas;
  HIRNodeId function_node;
  HIRNodeId *node_map;
  HIRNodeId *effect_node_map;

  BindingEnv env;
  VarTypes var_types;

  AuthorityTable authorities;
  HIRNodeId *transition_nodes;
  size_t transition_count;
  size_t transition_cursor;
  HIRNodeId *branch_nodes;
  size_t branch_count;
  size_t branch_cursor;

  HIRQttNativeError *error;
} LowerContext;

static void clear_error(HIRQttNativeError *error) {
  if (!error)
    return;
  memset(error, 0, sizeof(*error));
  error->code = HIR_GRAPH_QTT_NATIVE_OK;
  error->semantic_node_index = SIZE_MAX;
  error->hir_status = HIR_GRAPH_STATUS_OK;
  error->verify_error.code = HIR_GRAPH_VERIFY_OK;
  error->verify_error.object_kind = HIR_GRAPH_OBJECT_NONE;
  error->verify_error.related_kind = HIR_GRAPH_OBJECT_NONE;
  error->verify_error.object_id = HIR_GRAPH_INVALID_ID;
  error->verify_error.related_id = HIR_GRAPH_INVALID_ID;
}

static bool fail_native(LowerContext *ctx, HIRQttNativeCode code,
                        size_t semantic_index, HIRStatus status) {
  if (ctx && ctx->error) {
    ctx->error->code = code;
    ctx->error->semantic_node_index = semantic_index;
    ctx->error->hir_status = status;
  }
  return false;
}

static bool var_equal(QttCoreVar a, QttCoreVar b) {
  return a.module_id == b.module_id && a.binder_id == b.binder_id;
}

static bool var_valid(QttCoreVar var) {
  return var.module_id != 0u && var.binder_id != 0u;
}

static bool reserve_bytes(void **ptr, size_t *capacity, size_t needed,
                          size_t elem_size) {
  if (needed <= *capacity)
    return true;
  size_t next = *capacity ? *capacity : 8u;
  while (next < needed) {
    if (next > SIZE_MAX / 2u) {
      next = needed;
      break;
    }
    next *= 2u;
  }
  if (elem_size != 0u && next > SIZE_MAX / elem_size)
    return false;
  void *grown = realloc(*ptr, next * elem_size);
  if (!grown)
    return false;
  *ptr = grown;
  *capacity = next;
  return true;
}

static bool proof_reserve(ProofBuffer *buffer, size_t extra) {
  if (!buffer || extra > SIZE_MAX - buffer->size)
    return false;
  return reserve_bytes((void **)&buffer->data, &buffer->capacity,
                       buffer->size + extra, 1u);
}

static bool proof_u8(ProofBuffer *buffer, uint8_t value) {
  if (!proof_reserve(buffer, 1u))
    return false;
  buffer->data[buffer->size++] = value;
  return true;
}

static bool proof_u32(ProofBuffer *buffer, uint32_t value) {
  if (!proof_reserve(buffer, 4u))
    return false;
  for (unsigned i = 0; i < 4u; ++i)
    buffer->data[buffer->size++] = (uint8_t)(value >> (24u - i * 8u));
  return true;
}

static bool proof_u64(ProofBuffer *buffer, uint64_t value) {
  if (!proof_reserve(buffer, 8u))
    return false;
  for (unsigned i = 0; i < 8u; ++i)
    buffer->data[buffer->size++] = (uint8_t)(value >> (56u - i * 8u));
  return true;
}

static bool proof_size(ProofBuffer *buffer, size_t value) {
  return proof_u64(buffer, (uint64_t)value);
}

static void proof_free(ProofBuffer *buffer) {
  if (!buffer)
    return;
  free(buffer->data);
  memset(buffer, 0, sizeof(*buffer));
}

static bool attr_bytes(LowerContext *ctx, HIRNodeId node, uint64_t key,
                       const void *data, size_t size) {
  HIRAttributeId ignored;
  HIRStatus st =
      hir_builder_add_attribute(ctx->builder, node, key, data, size, &ignored);
  return st == HIR_GRAPH_STATUS_OK ||
         fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                     ctx->semantic_cursor, st);
}

static bool attr_u32(LowerContext *ctx, HIRNodeId node, uint64_t key,
                     uint32_t value) {
  uint8_t data[4];
  for (unsigned i = 0; i < 4u; ++i)
    data[i] = (uint8_t)(value >> (24u - i * 8u));
  return attr_bytes(ctx, node, key, data, sizeof(data));
}

static bool attr_u64(LowerContext *ctx, HIRNodeId node, uint64_t key,
                     uint64_t value) {
  uint8_t data[8];
  for (unsigned i = 0; i < 8u; ++i)
    data[i] = (uint8_t)(value >> (56u - i * 8u));
  return attr_bytes(ctx, node, key, data, sizeof(data));
}

static bool attach_proof(LowerContext *ctx, HIRNodeId node, uint64_t kind,
                         const ProofBuffer *buffer) {
  HIRProofId proof;
  HIRStatus st = hir_builder_add_proof_object(
      ctx->builder, kind, buffer ? buffer->data : NULL,
      buffer ? buffer->size : 0u, &proof);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_PROOF_REF, proof);
}

static bool evidence_failure(LowerContext *ctx, size_t semantic_index) {
  /* Serialization allocation failures have not populated the native error.
   * Builder/attribute failures already have: preserve the more precise cause.
   */
  if (ctx && ctx->error && ctx->error->code != HIR_GRAPH_QTT_NATIVE_OK)
    return false;
  return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                     semantic_index, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
}

static HIRPortType value_type(HIRTypeId payload) {
  return (HIRPortType){
      .sort = HIR_GRAPH_PORT_VALUE,
      .payload = payload,
      .multiplicity = HIR_GRAPH_MULT_UNRESTRICTED,
      .phase = HIR_GRAPH_PHASE_RUNTIME,
  };
}

static HIRPortType protocol_type(HIRPortSort sort, HIRTypeId payload) {
  return (HIRPortType){
      .sort = sort,
      .payload = payload,
      .multiplicity = HIR_GRAPH_MULT_LINEAR,
      .phase = HIR_GRAPH_PHASE_ERASED,
  };
}

static HIRPortType resumption_type(HIRTypeId payload,
                                   HIRMultiplicity multiplicity) {
  return (HIRPortType){
      .sort = HIR_GRAPH_PORT_RESUMPTION,
      .payload = payload,
      .multiplicity = multiplicity,
      .phase = HIR_GRAPH_PHASE_ERASED,
  };
}

static ptrdiff_t authority_find(const AuthorityTable *table, QttCoreVar var) {
  if (!table)
    return -1;
  for (size_t i = 0; i < table->count; ++i)
    if (table->items[i].module_id == var.module_id &&
        table->items[i].binder_id == var.binder_id)
      return (ptrdiff_t)i;
  return -1;
}

static bool authority_payload(LowerContext *ctx, QttCoreVar var,
                              HIRTypeId *out_payload) {
  if (!ctx || !out_payload || !var_valid(var))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx ? ctx->semantic_cursor : SIZE_MAX,
                       HIR_GRAPH_STATUS_INVALID_ARGUMENT);
  ptrdiff_t found = authority_find(&ctx->authorities, var);
  if (found >= 0) {
    *out_payload = ctx->authorities.items[(size_t)found].payload;
    return true;
  }
  if (!reserve_bytes((void **)&ctx->authorities.items,
                     &ctx->authorities.capacity, ctx->authorities.count + 1u,
                     sizeof(*ctx->authorities.items)))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                       ctx->semantic_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  if (ctx->authorities.count >= UINT64_MAX - 1u)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                       ctx->semantic_cursor, HIR_GRAPH_STATUS_OVERFLOW);
  /* Protocol payload ids are bridge-local symbols, not QTT TypeIds.  Keep
   * them in the high half of the 64-bit space and publish the exact
   * (module,binder) table in the artifact so identity is never inferred from
   * a lossy hash. */
  HIRTypeId payload =
      UINT64_C(0x8000000000000000) | (HIRTypeId)(ctx->authorities.count + 1u);
  ctx->authorities.items[ctx->authorities.count++] =
      (HIRQttNativeAuthority){var.module_id, var.binder_id, payload};
  *out_payload = payload;
  return true;
}

static bool qtt_place_equal_native(QttPlace a, QttPlace b) {
  if (!var_equal(a.root, b.root) || a.projection_id != b.projection_id ||
      a.projection_depth != b.projection_depth)
    return false;
  for (uint8_t i = 0; i < a.projection_depth; ++i)
    if (a.projection_path[i] != b.projection_path[i])
      return false;
  return true;
}

static ptrdiff_t protocol_cap_find(const ProtocolState *state, QttCoreVar var) {
  if (!state)
    return -1;
  for (size_t i = 0; i < state->capability_count; ++i)
    if (var_equal(state->capabilities[i].var, var))
      return (ptrdiff_t)i;
  return -1;
}

static ptrdiff_t protocol_loan_find(const ProtocolState *state,
                                    QttCoreVar alias) {
  if (!state)
    return -1;
  for (size_t i = 0; i < state->loan_count; ++i)
    if (var_equal(state->loans[i].alias, alias))
      return (ptrdiff_t)i;
  return -1;
}

static bool protocol_cap_add(ProtocolState *state, QttCoreVar var,
                             ValueRef token) {
  if (protocol_cap_find(state, var) >= 0)
    return false;
  if (!reserve_bytes((void **)&state->capabilities, &state->capability_capacity,
                     state->capability_count + 1u,
                     sizeof(*state->capabilities)))
    return false;
  state->capabilities[state->capability_count++] =
      (ProtocolCapability){var, token};
  return true;
}

static bool protocol_cap_remove(ProtocolState *state, QttCoreVar var,
                                ProtocolCapability *out) {
  ptrdiff_t found = protocol_cap_find(state, var);
  if (found < 0)
    return false;
  size_t i = (size_t)found;
  if (out)
    *out = state->capabilities[i];
  if (i + 1u < state->capability_count)
    memmove(&state->capabilities[i], &state->capabilities[i + 1u],
            (state->capability_count - i - 1u) * sizeof(*state->capabilities));
  --state->capability_count;
  return true;
}

static bool protocol_loan_add(ProtocolState *state, ProtocolLoan loan) {
  if (protocol_loan_find(state, loan.alias) >= 0)
    return false;
  if (!reserve_bytes((void **)&state->loans, &state->loan_capacity,
                     state->loan_count + 1u, sizeof(*state->loans)))
    return false;
  state->loans[state->loan_count++] = loan;
  return true;
}

static bool protocol_loan_remove(ProtocolState *state, QttCoreVar alias,
                                 ProtocolLoan *out) {
  ptrdiff_t found = protocol_loan_find(state, alias);
  if (found < 0)
    return false;
  size_t i = (size_t)found;
  if (out)
    *out = state->loans[i];
  if (i + 1u < state->loan_count)
    memmove(&state->loans[i], &state->loans[i + 1u],
            (state->loan_count - i - 1u) * sizeof(*state->loans));
  --state->loan_count;
  return true;
}

static void protocol_state_dispose(ProtocolState *state) {
  if (!state)
    return;
  free(state->capabilities);
  free(state->loans);
  memset(state, 0, sizeof(*state));
}

static bool protocol_state_clone(const ProtocolState *source,
                                 ProtocolState *destination) {
  memset(destination, 0, sizeof(*destination));
  if (source->capability_count) {
    destination->capabilities =
        malloc(source->capability_count * sizeof(*destination->capabilities));
    if (!destination->capabilities)
      return false;
    memcpy(destination->capabilities, source->capabilities,
           source->capability_count * sizeof(*destination->capabilities));
    destination->capability_count = source->capability_count;
    destination->capability_capacity = source->capability_count;
  }
  if (source->loan_count) {
    destination->loans =
        malloc(source->loan_count * sizeof(*destination->loans));
    if (!destination->loans) {
      protocol_state_dispose(destination);
      return false;
    }
    memcpy(destination->loans, source->loans,
           source->loan_count * sizeof(*destination->loans));
    destination->loan_count = source->loan_count;
    destination->loan_capacity = source->loan_count;
  }
  return true;
}

static bool protocol_state_same_shape(const ProtocolState *a,
                                      const ProtocolState *b) {
  if (a->capability_count != b->capability_count ||
      a->loan_count != b->loan_count)
    return false;
  for (size_t i = 0; i < a->capability_count; ++i)
    if (protocol_cap_find(b, a->capabilities[i].var) < 0)
      return false;
  for (size_t i = 0; i < a->loan_count; ++i) {
    ptrdiff_t found = protocol_loan_find(b, a->loans[i].alias);
    if (found < 0)
      return false;
    const ProtocolLoan *x = &a->loans[i];
    const ProtocolLoan *y = &b->loans[(size_t)found];
    if (!var_equal(x->target, y->target) ||
        !var_equal(x->parent_alias, y->parent_alias) ||
        !qtt_place_equal_native(x->place, y->place) || x->kind != y->kind ||
        x->active != y->active || x->suspends_parent != y->suspends_parent)
      return false;
  }
  return true;
}

static uint64_t protocol_context_fingerprint(const ProtocolState *state) {
  uint64_t sum = UINT64_C(0x9e3779b97f4a7c15) ^ state->capability_count;
  uint64_t product = UINT64_C(1099511628211);
  for (size_t i = 0; i < state->capability_count; ++i) {
    QttCoreVar var = state->capabilities[i].var;
    uint64_t item = var.module_id * UINT64_C(0x9e3779b185ebca87);
    item ^= var.binder_id * UINT64_C(0xc2b2ae3d27d4eb4f);
    sum += item;
    product *= item | UINT64_C(1);
  }
  return sum ^ product;
}

static bool control_path_push(ControlPath *path, size_t branch_ordinal,
                              bool else_arm) {
  if (!reserve_bytes((void **)&path->items, &path->capacity, path->count + 1u,
                     sizeof(*path->items)))
    return false;
  path->items[path->count++] = (QttControlPathStep){branch_ordinal, else_arm};
  return true;
}

static bool control_path_equal_native(const QttControlPathStep *a, size_t ac,
                                      const QttControlPathStep *b, size_t bc) {
  if (ac != bc)
    return false;
  for (size_t i = 0; i < ac; ++i)
    if (a[i].branch_ordinal != b[i].branch_ordinal ||
        a[i].else_arm != b[i].else_arm)
      return false;
  return true;
}

static ptrdiff_t effect_state_find(const EffectState *state,
                                   uint64_t capability_id) {
  if (!state)
    return -1;
  for (size_t i = 0; i < state->count; ++i)
    if (state->items[i].capability_id == capability_id)
      return (ptrdiff_t)i;
  return -1;
}

static bool effect_state_add(EffectState *state, uint64_t capability_id,
                             ValueRef token) {
  if (effect_state_find(state, capability_id) >= 0)
    return true;
  if (!reserve_bytes((void **)&state->items, &state->capacity,
                     state->count + 1u, sizeof(*state->items)))
    return false;
  state->items[state->count++] = (EffectToken){capability_id, token};
  return true;
}

static void effect_state_dispose(EffectState *state) {
  if (!state)
    return;
  free(state->items);
  memset(state, 0, sizeof(*state));
}

static bool effect_state_clone(const EffectState *source, EffectState *target) {
  if (!source || !target)
    return false;
  memset(target, 0, sizeof(*target));
  if (!source->count)
    return true;
  target->items = malloc(source->count * sizeof(*target->items));
  if (!target->items)
    return false;
  memcpy(target->items, source->items, source->count * sizeof(*target->items));
  target->count = source->count;
  target->capacity = source->count;
  return true;
}

static bool effect_state_same_shape(const EffectState *left,
                                    const EffectState *right) {
  if (!left || !right || left->count != right->count)
    return false;
  for (size_t i = 0; i < left->count; ++i) {
    if (left->items[i].capability_id != right->items[i].capability_id)
      return false;
    const HIRPortType *a = &left->items[i].token.type;
    const HIRPortType *b = &right->items[i].token.type;
    if (a->sort != b->sort || a->payload != b->payload ||
        a->multiplicity != b->multiplicity || a->phase != b->phase)
      return false;
  }
  return true;
}

static bool env_push(BindingEnv *env, Binding binding) {
  if (!reserve_bytes((void **)&env->items, &env->capacity, env->count + 1u,
                     sizeof(*env->items)))
    return false;
  env->items[env->count++] = binding;
  return true;
}

static Binding *env_lookup(BindingEnv *env, QttCoreVar var) {
  if (!env || !var_valid(var))
    return NULL;
  for (size_t i = env->count; i > 0u; --i)
    if (var_equal(env->items[i - 1u].var, var))
      return &env->items[i - 1u];
  return NULL;
}

static bool var_types_add(VarTypes *types, QttCoreVar var, HIRTypeId type) {
  if (!var_valid(var) || type == HIR_GRAPH_TYPE_INVALID || type == 0u)
    return true;
  for (size_t i = 0; i < types->count; ++i) {
    if (var_equal(types->items[i].var, var)) {
      if (types->items[i].type == type)
        return true;
      /* A single binder must not acquire two canonical QTT TypeIds. */
      return false;
    }
  }
  if (!reserve_bytes((void **)&types->items, &types->capacity,
                     types->count + 1u, sizeof(*types->items)))
    return false;
  types->items[types->count++] = (VarType){var, type};
  return true;
}

static HIRTypeId var_type_lookup(const VarTypes *types, QttCoreVar var) {
  if (!types)
    return HIR_GRAPH_TYPE_INVALID;
  for (size_t i = 0; i < types->count; ++i)
    if (var_equal(types->items[i].var, var))
      return types->items[i].type;
  return HIR_GRAPH_TYPE_INVALID;
}

static bool var_list_add(VarList *list, QttCoreVar var) {
  if (!var_valid(var))
    return true;
  for (size_t i = 0; i < list->count; ++i)
    if (var_equal(list->items[i], var))
      return true;
  if (!reserve_bytes((void **)&list->items, &list->capacity, list->count + 1u,
                     sizeof(*list->items)))
    return false;
  list->items[list->count++] = var;
  return true;
}

static size_t core_child_count(const QttCoreNode *node) {
  if (!node)
    return 0u;
  switch (node->kind) {
  case QTT_CORE_LAMBDA:
    return 1u;
  case QTT_CORE_APPLY:
    return 1u + node->apply.argument_count;
  case QTT_CORE_LET:
    return 2u;
  case QTT_CORE_IF:
    return 3u;
  case QTT_CORE_SEQUENCE:
    return node->sequence.count;
  case QTT_CORE_WRITE:
    return 1u;
  case QTT_CORE_BORROW:
    return 1u;
  case QTT_CORE_PERFORM:
    return 1u;
  case QTT_CORE_HANDLE:
    return 2u;
  default:
    return 0u;
  }
}

static const QttCoreNode *core_child_at(const QttCoreNode *node, size_t index) {
  if (!node)
    return NULL;
  switch (node->kind) {
  case QTT_CORE_LAMBDA:
    return index == 0u ? node->lambda.body : NULL;
  case QTT_CORE_APPLY:
    if (index == 0u)
      return node->apply.callee;
    return index <= node->apply.argument_count
               ? node->apply.arguments[index - 1u]
               : NULL;
  case QTT_CORE_LET:
    return index == 0u ? node->let.value : index == 1u ? node->let.body : NULL;
  case QTT_CORE_IF:
    return index == 0u   ? node->conditional.condition
           : index == 1u ? node->conditional.then_branch
           : index == 2u ? node->conditional.else_branch
                         : NULL;
  case QTT_CORE_SEQUENCE:
    return index < node->sequence.count ? node->sequence.items[index] : NULL;
  case QTT_CORE_WRITE:
    return index == 0u ? node->write.value : NULL;
  case QTT_CORE_BORROW:
    return index == 0u ? node->borrow.body : NULL;
  case QTT_CORE_PERFORM:
    return index == 0u ? node->perform.argument : NULL;
  case QTT_CORE_HANDLE:
    return index == 0u   ? node->handle.computation
           : index == 1u ? node->handle.clause
                         : NULL;
  default:
    return NULL;
  }
}

static bool collect_outer_refs(const QttCoreNode *node, BindingEnv *outer,
                               VarList *refs) {
  if (!node)
    return true;
  QttCoreVar candidates[3];
  size_t candidate_count = 0u;
  switch (node->kind) {
  case QTT_CORE_VAR:
    candidates[candidate_count++] = node->var;
    break;
  case QTT_CORE_PLACE:
    candidates[candidate_count++] = node->place.root;
    break;
  case QTT_CORE_WRITE:
    candidates[candidate_count++] = node->write.place.root;
    break;
  case QTT_CORE_BORROW:
    candidates[candidate_count++] = node->borrow.place.root;
    if (var_valid(node->borrow.parent))
      candidates[candidate_count++] = node->borrow.parent;
    break;
  default:
    break;
  }
  for (size_t i = 0; i < candidate_count; ++i)
    if (env_lookup(outer, candidates[i]) && !var_list_add(refs, candidates[i]))
      return false;
  for (size_t i = 0, n = core_child_count(node); i < n; ++i)
    if (!collect_outer_refs(core_child_at(node, i), outer, refs))
      return false;
  return true;
}

static bool ensure_binding_port(LowerContext *ctx, Binding *binding) {
  if (!binding)
    return false;
  if (binding->value.port != HIR_GRAPH_PORT_INVALID)
    return true;
  if (!binding->formal || binding->value.type.payload == HIR_GRAPH_TYPE_INVALID)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING,
                       ctx->semantic_cursor, HIR_GRAPH_STATUS_NOT_FOUND);
  HIRStatus st =
      hir_builder_add_region_import(ctx->builder, binding->region,
                                    &binding->value.type, &binding->value.port);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool connect_value(LowerContext *ctx, HIRRegionId region,
                          ValueRef source, HIRPortId target) {
  HIREdgeId edge;
  HIRStatus st =
      hir_builder_add_edge(ctx->builder, region, source.port, &target, 1u,
                           HIR_GRAPH_QTT_ROLE_VALUE_EDGE, &edge);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool make_schema(LowerContext *ctx, const char *name, uint32_t flags,
                        const HIRSchemaPortGroupDecl *ports, size_t port_count,
                        const HIRSchemaChildRoleDecl *roles, size_t role_count,
                        HIRSchemaId *out) {
  HIRSchemaInstanceDesc desc = {
      .name = name,
      .flags = flags,
      .ports = ports,
      .port_count = port_count,
      .child_roles = roles,
      .child_role_count = role_count,
  };
  HIRStatus st =
      hir_schema_registry_add_instance_schema(ctx->registry, &desc, out);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
  return true;
}

#define DYN_VALUE_PORT(n, pol)                                                 \
  {.port = {(n),                                                               \
            (pol),                                                             \
            {HIR_GRAPH_PORT_VALUE, HIR_GRAPH_TYPE_INVALID,                     \
             HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME}},           \
   .flags = HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD,                             \
   .min_count = 0u,                                                            \
   .max_count = 0u}
#define VAR_VALUE_PORT(n, pol, minc, maxc)                                     \
  {.port = {(n),                                                               \
            (pol),                                                             \
            {HIR_GRAPH_PORT_VALUE, HIR_GRAPH_TYPE_INVALID,                     \
             HIR_GRAPH_MULT_UNRESTRICTED, HIR_GRAPH_PHASE_RUNTIME}},           \
   .flags =                                                                    \
       HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD | HIR_GRAPH_SCHEMA_PORT_VARIADIC, \
   .min_count = (minc),                                                        \
   .max_count = (maxc)}
#define DYN_PROTOCOL_PORT(n, pol, srt)                                         \
  {.port = {(n),                                                               \
            (pol),                                                             \
            {(srt), HIR_GRAPH_TYPE_INVALID, HIR_GRAPH_MULT_LINEAR,             \
             HIR_GRAPH_PHASE_ERASED}},                                         \
   .flags = HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD,                             \
   .min_count = 0u,                                                            \
   .max_count = 0u}
#define VAR_PROTOCOL_PORT(n, pol, srt, minc, maxc)                             \
  {.port = {(n),                                                               \
            (pol),                                                             \
            {(srt), HIR_GRAPH_TYPE_INVALID, HIR_GRAPH_MULT_LINEAR,             \
             HIR_GRAPH_PHASE_ERASED}},                                         \
   .flags =                                                                    \
       HIR_GRAPH_SCHEMA_PORT_DYNAMIC_PAYLOAD | HIR_GRAPH_SCHEMA_PORT_VARIADIC, \
   .min_count = (minc),                                                        \
   .max_count = (maxc)}

static bool build_qtt_dialect(LowerContext *ctx) {
  static const HIRSchemaPortGroupDecl one_result[] = {
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl var_ports[] = {
      DYN_VALUE_PORT("source", HIR_GRAPH_PORT_IN),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl lambda_ports[] = {
      VAR_VALUE_PORT("capture", HIR_GRAPH_PORT_IN, 0u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl apply_ports[] = {
      VAR_VALUE_PORT("operand", HIR_GRAPH_PORT_IN, 1u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl let_ports[] = {
      DYN_VALUE_PORT("value", HIR_GRAPH_PORT_IN),
      VAR_VALUE_PORT("capture", HIR_GRAPH_PORT_IN, 0u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl if_ports[] = {
      DYN_VALUE_PORT("condition", HIR_GRAPH_PORT_IN),
      VAR_VALUE_PORT("capture", HIR_GRAPH_PORT_IN, 0u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl sequence_ports[] = {
      VAR_VALUE_PORT("item", HIR_GRAPH_PORT_IN, 0u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl place_ports[] = {
      DYN_VALUE_PORT("base", HIR_GRAPH_PORT_IN),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl write_ports[] = {
      DYN_VALUE_PORT("base", HIR_GRAPH_PORT_IN),
      DYN_VALUE_PORT("value", HIR_GRAPH_PORT_IN),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl borrow_ports[] = {
      DYN_VALUE_PORT("base", HIR_GRAPH_PORT_IN),
      VAR_VALUE_PORT("capture", HIR_GRAPH_PORT_IN, 0u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl perform_ports[] = {
      DYN_VALUE_PORT("argument", HIR_GRAPH_PORT_IN),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaPortGroupDecl handle_ports[] = {
      VAR_VALUE_PORT("capture", HIR_GRAPH_PORT_IN, 0u,
                     HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      DYN_VALUE_PORT("result", HIR_GRAPH_PORT_OUT),
  };
  static const HIRSchemaChildRoleDecl body_role[] = {
      {"body", HIR_GRAPH_QTT_ROLE_BODY, 0u},
  };
  static const HIRSchemaChildRoleDecl branch_roles[] = {
      {"then", HIR_GRAPH_QTT_ROLE_THEN, 0u},
      {"else", HIR_GRAPH_QTT_ROLE_ELSE, 0u},
  };
  static const HIRSchemaChildRoleDecl handler_roles[] = {
      {"computation", HIR_GRAPH_QTT_ROLE_COMPUTATION, 0u},
      {"clause", HIR_GRAPH_QTT_ROLE_CLAUSE, 0u},
  };

  static const HIRSchemaChildRoleDecl function_roles[] = {
      {"resource", HIR_GRAPH_QTT_ROLE_RESOURCE, HIR_GRAPH_CHILD_ROLE_OPTIONAL},
      {"effect", HIR_GRAPH_QTT_ROLE_EFFECT, HIR_GRAPH_CHILD_ROLE_OPTIONAL},
  };
  static const HIRSchemaPortGroupDecl cap_out[] = {
      DYN_PROTOCOL_PORT("capability", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
  };
  static const HIRSchemaPortGroupDecl cap_in[] = {
      DYN_PROTOCOL_PORT("capability", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY),
  };
  static const HIRSchemaPortGroupDecl cap_in_out[] = {
      DYN_PROTOCOL_PORT("capability.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("capability.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
  };
  static const HIRSchemaPortGroupDecl alias_ports[] = {
      VAR_PROTOCOL_PORT("parent-loan", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_LOAN,
                        0u, 1u),
      DYN_PROTOCOL_PORT("capability.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("capability.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("loan", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_LOAN),
  };
  static const HIRSchemaPortGroupDecl end_alias_ports[] = {
      DYN_PROTOCOL_PORT("loan", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_LOAN),
      VAR_PROTOCOL_PORT("capability.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY, 0u, 1u),
      VAR_PROTOCOL_PORT("capability.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY, 0u, 1u),
      VAR_PROTOCOL_PORT("parent-loan", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_LOAN,
                        0u, 1u),
  };
  static const HIRSchemaPortGroupDecl move_alias_ports[] = {
      DYN_PROTOCOL_PORT("loan.in", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_LOAN),
      DYN_PROTOCOL_PORT("loan.out", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_LOAN),
      DYN_PROTOCOL_PORT("capability.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY),
      VAR_PROTOCOL_PORT("capability.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY, 0u, 1u),
  };
  static const HIRSchemaPortGroupDecl write_alias_ports[] = {
      DYN_PROTOCOL_PORT("loan.in", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_LOAN),
      DYN_PROTOCOL_PORT("loan.out", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_LOAN),
      DYN_PROTOCOL_PORT("capability.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("capability.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
  };
  static const HIRSchemaPortGroupDecl dup_ports[] = {
      DYN_PROTOCOL_PORT("source.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("source.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("target.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
  };
  static const HIRSchemaPortGroupDecl rehome_ports[] = {
      DYN_PROTOCOL_PORT("source", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_CAPABILITY),
      DYN_PROTOCOL_PORT("target", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY),
  };
  static const HIRSchemaPortGroupDecl branch_protocol_ports[] = {
      VAR_PROTOCOL_PORT("capability.in", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_CAPABILITY, 0u,
                        HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      VAR_PROTOCOL_PORT("loan.in", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_LOAN, 0u,
                        HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      VAR_PROTOCOL_PORT("capability.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_CAPABILITY, 0u,
                        HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      VAR_PROTOCOL_PORT("loan.out", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_LOAN, 0u,
                        HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
  };
  static const HIRSchemaPortGroupDecl effect_seed_ports[] = {
      DYN_PROTOCOL_PORT("effect", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_EFFECT),
  };
  static const HIRSchemaPortGroupDecl effect_step_ports[] = {
      DYN_PROTOCOL_PORT("effect.in", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_EFFECT),
      DYN_PROTOCOL_PORT("effect.out", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_EFFECT),
  };
  static const HIRSchemaPortGroupDecl effect_boundary_ports[] = {
      VAR_PROTOCOL_PORT("effect.in", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_EFFECT,
                        0u, HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
      VAR_PROTOCOL_PORT("effect.out", HIR_GRAPH_PORT_OUT, HIR_GRAPH_PORT_EFFECT,
                        0u, HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
  };
  static const HIRSchemaPortGroupDecl effect_finish_ports[] = {
      VAR_PROTOCOL_PORT("effect", HIR_GRAPH_PORT_IN, HIR_GRAPH_PORT_EFFECT, 0u,
                        HIR_GRAPH_SCHEMA_PORT_UNBOUNDED),
  };
  static const HIRSchemaPortGroupDecl resumption_contract_ports[] = {
      DYN_PROTOCOL_PORT("resumption", HIR_GRAPH_PORT_OUT,
                        HIR_GRAPH_PORT_RESUMPTION),
  };
  static const HIRSchemaPortGroupDecl resumption_end_ports[] = {
      DYN_PROTOCOL_PORT("resumption", HIR_GRAPH_PORT_IN,
                        HIR_GRAPH_PORT_RESUMPTION),
  };

  if (!make_schema(ctx, "qtt.function",
                   HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_STRUCTURED, NULL,
                   0u, function_roles, 2u, &ctx->schemas.function) ||
      !make_schema(ctx, "qtt.literal",
                   HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL, one_result,
                   1u, NULL, 0u, &ctx->schemas.literal) ||
      !make_schema(ctx, "qtt.global",
                   HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL, one_result,
                   1u, NULL, 0u, &ctx->schemas.global) ||
      !make_schema(ctx, "qtt.var",
                   HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL |
                       HIR_GRAPH_SCHEMA_IDENTITY,
                   var_ports, 2u, NULL, 0u, &ctx->schemas.var) ||
      !make_schema(ctx, "qtt.lambda", HIR_GRAPH_SCHEMA_STRUCTURED, lambda_ports,
                   2u, body_role, 1u, &ctx->schemas.lambda) ||
      !make_schema(ctx, "qtt.apply", HIR_GRAPH_SCHEMA_NONE, apply_ports, 2u,
                   NULL, 0u, &ctx->schemas.apply) ||
      !make_schema(ctx, "qtt.let", HIR_GRAPH_SCHEMA_STRUCTURED, let_ports, 3u,
                   body_role, 1u, &ctx->schemas.let) ||
      !make_schema(ctx, "qtt.if",
                   HIR_GRAPH_SCHEMA_STRUCTURED | HIR_GRAPH_SCHEMA_BRANCH,
                   if_ports, 3u, branch_roles, 2u, &ctx->schemas.conditional) ||
      !make_schema(ctx, "qtt.sequence", HIR_GRAPH_SCHEMA_NONE, sequence_ports,
                   2u, NULL, 0u, &ctx->schemas.sequence) ||
      !make_schema(ctx, "qtt.place", HIR_GRAPH_SCHEMA_PURE, place_ports, 2u,
                   NULL, 0u, &ctx->schemas.place) ||
      !make_schema(ctx, "qtt.write", HIR_GRAPH_SCHEMA_NONE, write_ports, 3u,
                   NULL, 0u, &ctx->schemas.write) ||
      !make_schema(ctx, "qtt.borrow", HIR_GRAPH_SCHEMA_STRUCTURED, borrow_ports,
                   3u, body_role, 1u, &ctx->schemas.borrow) ||
      !make_schema(ctx, "qtt.perform", HIR_GRAPH_SCHEMA_NONE, perform_ports, 2u,
                   NULL, 0u, &ctx->schemas.perform) ||
      !make_schema(ctx, "qtt.handle", HIR_GRAPH_SCHEMA_STRUCTURED, handle_ports,
                   2u, handler_roles, 2u, &ctx->schemas.handle) ||
      !make_schema(ctx, "qtt.quote",
                   HIR_GRAPH_SCHEMA_PURE | HIR_GRAPH_SCHEMA_TOTAL, one_result,
                   1u, NULL, 0u, &ctx->schemas.quote) ||
      !make_schema(ctx, "qtt.resource.alloc", HIR_GRAPH_SCHEMA_NONE, cap_out,
                   1u, NULL, 0u, &ctx->schemas.resource_alloc) ||
      !make_schema(ctx, "qtt.resource.borrow", HIR_GRAPH_SCHEMA_NONE,
                   cap_in_out, 2u, NULL, 0u, &ctx->schemas.resource_borrow) ||
      !make_schema(ctx, "qtt.resource.alias", HIR_GRAPH_SCHEMA_NONE,
                   alias_ports, 4u, NULL, 0u, &ctx->schemas.resource_alias) ||
      !make_schema(ctx, "qtt.resource.end_alias", HIR_GRAPH_SCHEMA_NONE,
                   end_alias_ports, 4u, NULL, 0u,
                   &ctx->schemas.resource_end_alias) ||
      !make_schema(ctx, "qtt.resource.move", HIR_GRAPH_SCHEMA_NONE, cap_in, 1u,
                   NULL, 0u, &ctx->schemas.resource_move) ||
      !make_schema(ctx, "qtt.resource.move_place", HIR_GRAPH_SCHEMA_NONE,
                   cap_in_out, 2u, NULL, 0u,
                   &ctx->schemas.resource_move_place) ||
      !make_schema(ctx, "qtt.resource.move_alias", HIR_GRAPH_SCHEMA_NONE,
                   move_alias_ports, 4u, NULL, 0u,
                   &ctx->schemas.resource_move_alias) ||
      !make_schema(ctx, "qtt.resource.write_alias", HIR_GRAPH_SCHEMA_NONE,
                   write_alias_ports, 4u, NULL, 0u,
                   &ctx->schemas.resource_write_alias) ||
      !make_schema(ctx, "qtt.resource.drop", HIR_GRAPH_SCHEMA_NONE, cap_in, 1u,
                   NULL, 0u, &ctx->schemas.resource_drop) ||
      !make_schema(ctx, "qtt.resource.dup", HIR_GRAPH_SCHEMA_NONE, dup_ports,
                   3u, NULL, 0u, &ctx->schemas.resource_dup) ||
      !make_schema(ctx, "qtt.resource.rehome", HIR_GRAPH_SCHEMA_NONE,
                   rehome_ports, 2u, NULL, 0u, &ctx->schemas.resource_rehome) ||
      !make_schema(ctx, "qtt.resource.replace", HIR_GRAPH_SCHEMA_NONE,
                   cap_in_out, 2u, NULL, 0u, &ctx->schemas.resource_replace) ||
      !make_schema(ctx, "qtt.resource.branch",
                   HIR_GRAPH_SCHEMA_STRUCTURED | HIR_GRAPH_SCHEMA_BRANCH |
                       HIR_GRAPH_SCHEMA_UNIFORM_CHILD_INTERFACE,
                   branch_protocol_ports, 4u, branch_roles, 2u,
                   &ctx->schemas.resource_branch) ||
      !make_schema(ctx, "qtt.effect.seed", HIR_GRAPH_SCHEMA_NONE,
                   effect_seed_ports, 1u, NULL, 0u,
                   &ctx->schemas.effect_seed) ||
      !make_schema(ctx, "qtt.effect.perform", HIR_GRAPH_SCHEMA_NONE,
                   effect_step_ports, 2u, NULL, 0u,
                   &ctx->schemas.effect_perform) ||
      !make_schema(ctx, "qtt.effect.handle",
                   HIR_GRAPH_SCHEMA_STRUCTURED |
                       HIR_GRAPH_SCHEMA_UNIFORM_CHILD_INTERFACE,
                   effect_boundary_ports, 2u, handler_roles, 2u,
                   &ctx->schemas.effect_handle) ||
      !make_schema(ctx, "qtt.effect.branch",
                   HIR_GRAPH_SCHEMA_STRUCTURED | HIR_GRAPH_SCHEMA_BRANCH |
                       HIR_GRAPH_SCHEMA_UNIFORM_CHILD_INTERFACE,
                   effect_boundary_ports, 2u, branch_roles, 2u,
                   &ctx->schemas.effect_branch) ||
      !make_schema(ctx, "qtt.effect.finish", HIR_GRAPH_SCHEMA_NONE,
                   effect_finish_ports, 1u, NULL, 0u,
                   &ctx->schemas.effect_finish) ||
      !make_schema(ctx, "qtt.effect.resumption_contract", HIR_GRAPH_SCHEMA_NONE,
                   resumption_contract_ports, 1u, NULL, 0u,
                   &ctx->schemas.resumption_contract) ||
      !make_schema(ctx, "qtt.effect.resumption_end", HIR_GRAPH_SCHEMA_NONE,
                   resumption_end_ports, 1u, NULL, 0u,
                   &ctx->schemas.resumption_end))
    return false;
  HIRStatus st = hir_schema_registry_freeze(ctx->registry);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
  return true;
}

#undef DYN_VALUE_PORT
#undef VAR_VALUE_PORT
#undef DYN_PROTOCOL_PORT
#undef VAR_PROTOCOL_PORT

static bool add_node_instance(LowerContext *ctx, HIRRegionId region,
                              HIRSchemaId schema,
                              const HIRNodePortGroup *groups,
                              size_t group_count, size_t semantic_index,
                              HIRNodeId *out_node) {
  HIRStatus st = hir_builder_add_node_instance(ctx->builder, region, schema,
                                               groups, group_count, out_node);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, semantic_index,
                       st);
  if (semantic_index < ctx->semantic_count)
    ctx->node_map[semantic_index] = *out_node;
  return true;
}

static bool node_port(LowerContext *ctx, HIRNodeId node, uint32_t group,
                      uint32_t instance, HIRPortId *out_port) {
  HIRStatus st = hir_builder_node_port_instance(ctx->builder, node, group,
                                                instance, out_port);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool annotate_semantic_node(LowerContext *ctx, size_t index,
                                   HIRNodeId node) {
  const QttSemanticNode *sem = &ctx->semantic[index];
  const QttCoreNode *core = sem->source;
  if (!attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_SEMANTIC_INDEX, index) ||
      !attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_CORE_KIND, (uint32_t)sem->kind) ||
      !attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_REPRESENTATION,
                (uint32_t)sem->representation) ||
      !attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_CAPABILITY,
                (uint32_t)sem->capability) ||
      !attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_GRADE_ROLE,
                (uint32_t)sem->grade_role) ||
      !attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_EFFECT_CONSTRUCTOR,
                sem->effect_constructor_id) ||
      !attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY,
                sem->effect_capability_id) ||
      !attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_CLOSURE_ID, sem->closure_id) ||
      !attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_INSTANCE_ID, sem->instance_id))
    return false;
  if (var_valid(sem->var)) {
    if (!attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_MODULE_ID,
                  sem->var.module_id) ||
        !attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_BINDER_ID, sem->var.binder_id))
      return false;
  } else if (qtt_semantic_ir_module_id(ctx->function) != 0u) {
    if (!attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_MODULE_ID,
                  qtt_semantic_ir_module_id(ctx->function)))
      return false;
  }
  if (core) {
    if (!attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_LINE,
                  core->line > 0 ? (uint32_t)core->line : 0u) ||
        !attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_COLUMN,
                  core->column > 0 ? (uint32_t)core->column : 0u))
      return false;
  }
  return true;
}

static bool begin_semantic_node(LowerContext *ctx, const QttCoreNode *source,
                                size_t *out_index, QttSemanticNode **out_sem) {
  if (!ctx || !source || ctx->semantic_cursor >= ctx->semantic_count)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH,
                       ctx ? ctx->semantic_cursor : SIZE_MAX,
                       HIR_GRAPH_STATUS_RANGE);
  size_t index = ctx->semantic_cursor++;
  QttSemanticNode *sem = &ctx->semantic[index];
  if (sem->source != source || sem->kind != source->kind)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, index,
                       HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  if (sem->type_id.value == 0u || sem->type_id.value == HIR_GRAPH_TYPE_INVALID)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, index,
                       HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  *out_index = index;
  *out_sem = sem;
  return true;
}

static bool collect_capture_bindings(LowerContext *ctx,
                                     const QttCoreNode *subtree,
                                     VarList *captures) {
  if (!collect_outer_refs(subtree, &ctx->env, captures))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                       ctx->semantic_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  return true;
}

static bool capture_types(LowerContext *ctx, const VarList *captures,
                          HIRPortType **out_types) {
  *out_types = NULL;
  if (!captures->count)
    return true;
  HIRPortType *types = calloc(captures->count, sizeof(*types));
  if (!types)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                       ctx->semantic_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  for (size_t i = 0; i < captures->count; ++i) {
    Binding *binding = env_lookup(&ctx->env, captures->items[i]);
    if (!binding) {
      free(types);
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING,
                         ctx->semantic_cursor, HIR_GRAPH_STATUS_NOT_FOUND);
    }
    if (binding->value.type.payload == HIR_GRAPH_TYPE_INVALID) {
      HIRTypeId type = var_type_lookup(&ctx->var_types, binding->var);
      if (type == HIR_GRAPH_TYPE_INVALID) {
        free(types);
        return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING,
                           ctx->semantic_cursor, HIR_GRAPH_STATUS_NOT_FOUND);
      }
      binding->value.type = value_type(type);
    }
    if (!ensure_binding_port(ctx, binding)) {
      free(types);
      return false;
    }
    types[i] = binding->value.type;
  }
  *out_types = types;
  return true;
}

static bool wire_owner_captures(LowerContext *ctx, HIRRegionId region,
                                HIRNodeId owner, uint32_t capture_group,
                                const VarList *captures) {
  for (uint32_t i = 0; i < (uint32_t)captures->count; ++i) {
    Binding *binding = env_lookup(&ctx->env, captures->items[i]);
    HIRPortId input;
    if (!binding || !ensure_binding_port(ctx, binding) ||
        !node_port(ctx, owner, capture_group, i, &input) ||
        !connect_value(ctx, region, binding->value, input))
      return false;
  }
  return true;
}

static bool create_child_region(LowerContext *ctx, HIRRegionId parent,
                                HIRNodeId owner, HIRRoleId role, uint32_t kind,
                                HIRRegionId *out_region) {
  HIRRegionDesc desc = {
      .kind = kind,
      .parent = parent,
      .owner_node = owner,
      .owner_role = role,
  };
  HIRStatus st = hir_builder_add_region(ctx->builder, &desc, out_region);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool import_captures_into_child(LowerContext *ctx, HIRNodeId owner,
                                       HIRRegionId child, HIRRoleId role,
                                       uint32_t capture_group,
                                       const VarList *captures) {
  for (uint32_t i = 0; i < (uint32_t)captures->count; ++i) {
    Binding *outer = env_lookup(&ctx->env, captures->items[i]);
    HIRPortId parent_port, child_port;
    HIRBoundaryBindingId ignored;
    if (!outer || !node_port(ctx, owner, capture_group, i, &parent_port))
      return false;
    HIRStatus st = hir_builder_add_region_import(
        ctx->builder, child, &outer->value.type, &child_port);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                         ctx->semantic_cursor, st);
    st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_IMPORT,
                                          owner, child, role, parent_port,
                                          child_port, &ignored);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                         ctx->semantic_cursor, st);
    if (!env_push(&ctx->env, (Binding){
                                 .var = captures->items[i],
                                 .value = {child_port, outer->value.type},
                                 .region = child,
                                 .formal = false,
                             }))
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                         ctx->semantic_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  return true;
}

static bool export_child_result(LowerContext *ctx, HIRNodeId owner,
                                HIRRegionId child, HIRRoleId role,
                                ValueRef child_result,
                                HIRPortId parent_output) {
  HIRExitId exit_id;
  HIRPortId exit_port;
  HIREdgeId edge;
  HIRBoundaryBindingId binding;
  HIRStatus st = hir_builder_add_exit(ctx->builder, child,
                                      HIR_GRAPH_QTT_ROLE_NORMAL_EXIT, &exit_id);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  st = hir_builder_add_exit_port(ctx->builder, exit_id, &child_result.type,
                                 &exit_port);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  st = hir_builder_add_edge(ctx->builder, child, child_result.port, &exit_port,
                            1u, HIR_GRAPH_QTT_ROLE_VALUE_EDGE, &edge);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_EXPORT,
                                        owner, child, role, parent_output,
                                        exit_port, &binding);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool add_unbound_child_exit(LowerContext *ctx, HIRRegionId child,
                                   ValueRef result) {
  HIRExitId exit_id;
  HIRPortId exit_port;
  HIREdgeId edge;
  HIRStatus st = hir_builder_add_exit(ctx->builder, child,
                                      HIR_GRAPH_QTT_ROLE_NORMAL_EXIT, &exit_id);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  st = hir_builder_add_exit_port(ctx->builder, exit_id, &result.type,
                                 &exit_port);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  st = hir_builder_add_edge(ctx->builder, child, result.port, &exit_port, 1u,
                            HIR_GRAPH_QTT_ROLE_VALUE_EDGE, &edge);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool lower_expr(LowerContext *ctx, const QttCoreNode *source,
                       HIRRegionId region, ValueRef *out);

static bool lower_leaf(LowerContext *ctx, const QttCoreNode *source,
                       HIRRegionId region, size_t index, QttSemanticNode *sem,
                       HIRSchemaId schema, ValueRef *out) {
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {{&result_type, 1u}};
  HIRNodeId node;
  HIRPortId result;
  if (!add_node_instance(ctx, region, schema, groups, 1u, index, &node) ||
      !node_port(ctx, node, 0u, 0u, &result) ||
      !annotate_semantic_node(ctx, index, node))
    return false;
  *out = (ValueRef){result, result_type};
  (void)source;
  return true;
}

static bool native_port_type_equal(const HIRPortType *left,
                                   const HIRPortType *right) {
  return left && right && left->sort == right->sort &&
         left->multiplicity == right->multiplicity &&
         left->phase == right->phase && left->payload == right->payload;
}

static bool lower_var(LowerContext *ctx, const QttCoreNode *source,
                      HIRRegionId region, size_t index, QttSemanticNode *sem,
                      ValueRef *out) {
  Binding *binding = env_lookup(&ctx->env, source->var);
  if (!binding)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING, index,
                       HIR_GRAPH_STATUS_NOT_FOUND);
  HIRPortType type = value_type(sem->type_id.value);
  if (binding->value.type.payload == HIR_GRAPH_TYPE_INVALID)
    binding->value.type = type;
  if (!native_port_type_equal(&binding->value.type, &type) ||
      !ensure_binding_port(ctx, binding))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, index,
                       HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  HIRNodePortGroup groups[] = {{&type, 1u}, {&type, 1u}};
  HIRNodeId node;
  HIRPortId input, result;
  if (!add_node_instance(ctx, region, ctx->schemas.var, groups, 2u, index,
                         &node) ||
      !node_port(ctx, node, 0u, 0u, &input) ||
      !node_port(ctx, node, 1u, 0u, &result) ||
      !connect_value(ctx, region, binding->value, input) ||
      !annotate_semantic_node(ctx, index, node))
    return false;
  *out = (ValueRef){result, type};
  return true;
}

static bool lower_apply(LowerContext *ctx, const QttCoreNode *source,
                        HIRRegionId region, size_t index, QttSemanticNode *sem,
                        ValueRef *out) {
  size_t operand_count = 1u + source->apply.argument_count;
  ValueRef *operands = calloc(operand_count, sizeof(*operands));
  HIRPortType *types = calloc(operand_count, sizeof(*types));
  if (!operands || !types) {
    free(operands);
    free(types);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, index,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  bool ok = lower_expr(ctx, source->apply.callee, region, &operands[0]);
  for (size_t i = 0; ok && i < source->apply.argument_count; ++i)
    ok = lower_expr(ctx, source->apply.arguments[i], region, &operands[i + 1u]);
  if (!ok) {
    free(operands);
    free(types);
    return false;
  }
  for (size_t i = 0; i < operand_count; ++i)
    types[i] = operands[i].type;
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {types, operand_count},
      {&result_type, 1u},
  };
  HIRNodeId node;
  if (!add_node_instance(ctx, region, ctx->schemas.apply, groups, 2u, index,
                         &node)) {
    free(operands);
    free(types);
    return false;
  }
  for (uint32_t i = 0; i < (uint32_t)operand_count; ++i) {
    HIRPortId input;
    if (!node_port(ctx, node, 0u, i, &input) ||
        !connect_value(ctx, region, operands[i], input)) {
      free(operands);
      free(types);
      return false;
    }
  }
  HIRPortId result;
  ok = node_port(ctx, node, 1u, 0u, &result) &&
       annotate_semantic_node(ctx, index, node);
  free(operands);
  free(types);
  if (!ok)
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_sequence(LowerContext *ctx, const QttCoreNode *source,
                           HIRRegionId region, size_t index,
                           QttSemanticNode *sem, ValueRef *out) {
  size_t count = source->sequence.count;
  ValueRef *items = count ? calloc(count, sizeof(*items)) : NULL;
  HIRPortType *types = count ? calloc(count, sizeof(*types)) : NULL;
  if (count && (!items || !types)) {
    free(items);
    free(types);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, index,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  for (size_t i = 0; i < count; ++i) {
    if (!lower_expr(ctx, source->sequence.items[i], region, &items[i])) {
      free(items);
      free(types);
      return false;
    }
    types[i] = items[i].type;
  }
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {{types, count}, {&result_type, 1u}};
  HIRNodeId node;
  if (!add_node_instance(ctx, region, ctx->schemas.sequence, groups, 2u, index,
                         &node)) {
    free(items);
    free(types);
    return false;
  }
  for (uint32_t i = 0; i < (uint32_t)count; ++i) {
    HIRPortId input;
    if (!node_port(ctx, node, 0u, i, &input) ||
        !connect_value(ctx, region, items[i], input)) {
      free(items);
      free(types);
      return false;
    }
  }
  HIRPortId result;
  bool ok = node_port(ctx, node, 1u, 0u, &result) &&
            annotate_semantic_node(ctx, index, node);
  free(items);
  free(types);
  if (!ok)
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_place(LowerContext *ctx, const QttCoreNode *source,
                        HIRRegionId region, size_t index, QttSemanticNode *sem,
                        ValueRef *out) {
  Binding *binding = env_lookup(&ctx->env, source->place.root);
  if (!binding || !ensure_binding_port(ctx, binding))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING, index,
                       HIR_GRAPH_STATUS_NOT_FOUND);
  HIRPortType base_type = binding->value.type;
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {{&base_type, 1u}, {&result_type, 1u}};
  HIRNodeId node;
  HIRPortId base, result;
  if (!add_node_instance(ctx, region, ctx->schemas.place, groups, 2u, index,
                         &node) ||
      !node_port(ctx, node, 0u, 0u, &base) ||
      !node_port(ctx, node, 1u, 0u, &result) ||
      !connect_value(ctx, region, binding->value, base) ||
      !annotate_semantic_node(ctx, index, node))
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_write(LowerContext *ctx, const QttCoreNode *source,
                        HIRRegionId region, size_t index, QttSemanticNode *sem,
                        ValueRef *out) {
  Binding *binding = env_lookup(&ctx->env, source->write.place.root);
  if (!binding || !ensure_binding_port(ctx, binding))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING, index,
                       HIR_GRAPH_STATUS_NOT_FOUND);
  ValueRef value;
  if (!lower_expr(ctx, source->write.value, region, &value))
    return false;
  HIRPortType base_type = binding->value.type;
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {&base_type, 1u},
      {&value.type, 1u},
      {&result_type, 1u},
  };
  HIRNodeId node;
  HIRPortId base_in, value_in, result;
  if (!add_node_instance(ctx, region, ctx->schemas.write, groups, 3u, index,
                         &node) ||
      !node_port(ctx, node, 0u, 0u, &base_in) ||
      !node_port(ctx, node, 1u, 0u, &value_in) ||
      !node_port(ctx, node, 2u, 0u, &result) ||
      !connect_value(ctx, region, binding->value, base_in) ||
      !connect_value(ctx, region, value, value_in) ||
      !annotate_semantic_node(ctx, index, node))
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_perform(LowerContext *ctx, const QttCoreNode *source,
                          HIRRegionId region, size_t index,
                          QttSemanticNode *sem, ValueRef *out) {
  ValueRef argument;
  if (!lower_expr(ctx, source->perform.argument, region, &argument))
    return false;
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {{&argument.type, 1u}, {&result_type, 1u}};
  HIRNodeId node;
  HIRPortId input, result;
  if (!add_node_instance(ctx, region, ctx->schemas.perform, groups, 2u, index,
                         &node) ||
      !node_port(ctx, node, 0u, 0u, &input) ||
      !node_port(ctx, node, 1u, 0u, &result) ||
      !connect_value(ctx, region, argument, input) ||
      !annotate_semantic_node(ctx, index, node))
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_let(LowerContext *ctx, const QttCoreNode *source,
                      HIRRegionId region, size_t index, QttSemanticNode *sem,
                      ValueRef *out) {
  ValueRef value;
  if (!lower_expr(ctx, source->let.value, region, &value))
    return false;
  VarList captures = {0};
  if (!collect_capture_bindings(ctx, source->let.body, &captures)) {
    free(captures.items);
    return false;
  }
  /* The new let binder is supplied by the value input, not captured. */
  for (size_t i = 0; i < captures.count;) {
    if (var_equal(captures.items[i], source->let.binding)) {
      memmove(&captures.items[i], &captures.items[i + 1u],
              (captures.count - i - 1u) * sizeof(*captures.items));
      --captures.count;
    } else
      ++i;
  }
  HIRPortType *capture_types_array = NULL;
  if (!capture_types(ctx, &captures, &capture_types_array)) {
    free(captures.items);
    return false;
  }
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {&value.type, 1u},
      {capture_types_array, captures.count},
      {&result_type, 1u},
  };
  HIRNodeId node;
  HIRPortId value_input, result;
  bool ok = add_node_instance(ctx, region, ctx->schemas.let, groups, 3u, index,
                              &node) &&
            node_port(ctx, node, 0u, 0u, &value_input) &&
            node_port(ctx, node, 2u, 0u, &result) &&
            connect_value(ctx, region, value, value_input) &&
            wire_owner_captures(ctx, region, node, 1u, &captures) &&
            annotate_semantic_node(ctx, index, node);
  if (!ok) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }

  HIRRegionId child;
  if (!create_child_region(ctx, region, node, HIR_GRAPH_QTT_ROLE_BODY,
                           HIR_GRAPH_QTT_REGION_LEXICAL, &child)) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  size_t saved = ctx->env.count;
  if (!import_captures_into_child(ctx, node, child, HIR_GRAPH_QTT_ROLE_BODY, 1u,
                                  &captures)) {
    ctx->env.count = saved;
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  HIRPortId binding_port;
  HIRBoundaryBindingId binding_edge;
  HIRStatus st = hir_builder_add_region_import(ctx->builder, child, &value.type,
                                               &binding_port);
  if (st == HIR_GRAPH_STATUS_OK)
    st = hir_builder_add_boundary_binding(
        ctx->builder, HIR_GRAPH_BIND_IMPORT, node, child,
        HIR_GRAPH_QTT_ROLE_BODY, value_input, binding_port, &binding_edge);
  if (st != HIR_GRAPH_STATUS_OK ||
      !env_push(&ctx->env, (Binding){
                               .var = source->let.binding,
                               .value = {binding_port, value.type},
                               .region = child,
                               .formal = false,
                           })) {
    ctx->env.count = saved;
    free(capture_types_array);
    free(captures.items);
    return fail_native(
        ctx,
        st == HIR_GRAPH_STATUS_OK ? HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE
                                  : HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
        index, st == HIR_GRAPH_STATUS_OK ? HIR_GRAPH_STATUS_OUT_OF_MEMORY : st);
  }
  ValueRef body;
  ok = lower_expr(ctx, source->let.body, child, &body) &&
       export_child_result(ctx, node, child, HIR_GRAPH_QTT_ROLE_BODY, body,
                           result);
  ctx->env.count = saved;
  free(capture_types_array);
  free(captures.items);
  if (!ok)
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_borrow(LowerContext *ctx, const QttCoreNode *source,
                         HIRRegionId region, size_t index, QttSemanticNode *sem,
                         ValueRef *out) {
  Binding *base_binding = env_lookup(&ctx->env, source->borrow.place.root);
  if (!base_binding || !ensure_binding_port(ctx, base_binding))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_MISSING_BINDING, index,
                       HIR_GRAPH_STATUS_NOT_FOUND);
  ValueRef base = base_binding->value;
  VarList captures = {0};
  if (!collect_capture_bindings(ctx, source->borrow.body, &captures)) {
    free(captures.items);
    return false;
  }
  for (size_t i = 0; i < captures.count;) {
    if (var_equal(captures.items[i], source->borrow.binding)) {
      memmove(&captures.items[i], &captures.items[i + 1u],
              (captures.count - i - 1u) * sizeof(*captures.items));
      --captures.count;
    } else
      ++i;
  }
  HIRPortType *capture_types_array = NULL;
  if (!capture_types(ctx, &captures, &capture_types_array)) {
    free(captures.items);
    return false;
  }
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {&base.type, 1u},
      {capture_types_array, captures.count},
      {&result_type, 1u},
  };
  HIRNodeId node;
  HIRPortId base_input, result;
  bool ok = add_node_instance(ctx, region, ctx->schemas.borrow, groups, 3u,
                              index, &node) &&
            node_port(ctx, node, 0u, 0u, &base_input) &&
            node_port(ctx, node, 2u, 0u, &result) &&
            connect_value(ctx, region, base, base_input) &&
            wire_owner_captures(ctx, region, node, 1u, &captures) &&
            annotate_semantic_node(ctx, index, node);
  if (!ok) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  HIRRegionId child;
  if (!create_child_region(ctx, region, node, HIR_GRAPH_QTT_ROLE_BODY,
                           HIR_GRAPH_QTT_REGION_LOAN, &child)) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  size_t saved = ctx->env.count;
  if (!import_captures_into_child(ctx, node, child, HIR_GRAPH_QTT_ROLE_BODY, 1u,
                                  &captures)) {
    ctx->env.count = saved;
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  HIRPortId loan_port;
  HIRBoundaryBindingId binding_edge;
  HIRStatus st = hir_builder_add_region_import(ctx->builder, child, &base.type,
                                               &loan_port);
  if (st == HIR_GRAPH_STATUS_OK)
    st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_IMPORT,
                                          node, child, HIR_GRAPH_QTT_ROLE_BODY,
                                          base_input, loan_port, &binding_edge);
  if (st != HIR_GRAPH_STATUS_OK ||
      !env_push(&ctx->env, (Binding){
                               .var = source->borrow.binding,
                               .value = {loan_port, base.type},
                               .region = child,
                               .formal = false,
                           })) {
    ctx->env.count = saved;
    free(capture_types_array);
    free(captures.items);
    return fail_native(
        ctx,
        st == HIR_GRAPH_STATUS_OK ? HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE
                                  : HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
        index, st == HIR_GRAPH_STATUS_OK ? HIR_GRAPH_STATUS_OUT_OF_MEMORY : st);
  }
  ValueRef body;
  ok = lower_expr(ctx, source->borrow.body, child, &body) &&
       export_child_result(ctx, node, child, HIR_GRAPH_QTT_ROLE_BODY, body,
                           result);
  ctx->env.count = saved;
  free(capture_types_array);
  free(captures.items);
  if (!ok)
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_if(LowerContext *ctx, const QttCoreNode *source,
                     HIRRegionId region, size_t index, QttSemanticNode *sem,
                     ValueRef *out) {
  ValueRef condition;
  if (!lower_expr(ctx, source->conditional.condition, region, &condition))
    return false;
  VarList captures = {0};
  if (!collect_capture_bindings(ctx, source->conditional.then_branch,
                                &captures) ||
      !collect_outer_refs(source->conditional.else_branch, &ctx->env,
                          &captures)) {
    free(captures.items);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, index,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  HIRPortType *capture_types_array = NULL;
  if (!capture_types(ctx, &captures, &capture_types_array)) {
    free(captures.items);
    return false;
  }
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {&condition.type, 1u},
      {capture_types_array, captures.count},
      {&result_type, 1u},
  };
  HIRNodeId node;
  HIRPortId condition_input, result;
  bool ok = add_node_instance(ctx, region, ctx->schemas.conditional, groups, 3u,
                              index, &node) &&
            node_port(ctx, node, 0u, 0u, &condition_input) &&
            node_port(ctx, node, 2u, 0u, &result) &&
            connect_value(ctx, region, condition, condition_input) &&
            wire_owner_captures(ctx, region, node, 1u, &captures) &&
            annotate_semantic_node(ctx, index, node);
  if (!ok) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }

  const QttCoreNode *branches[2] = {
      source->conditional.then_branch,
      source->conditional.else_branch,
  };
  const HIRRoleId roles[2] = {HIR_GRAPH_QTT_ROLE_THEN, HIR_GRAPH_QTT_ROLE_ELSE};
  for (unsigned arm = 0; arm < 2u; ++arm) {
    HIRRegionId child;
    if (!create_child_region(ctx, region, node, roles[arm],
                             HIR_GRAPH_QTT_REGION_BRANCH, &child)) {
      free(capture_types_array);
      free(captures.items);
      return false;
    }
    size_t saved = ctx->env.count;
    if (!import_captures_into_child(ctx, node, child, roles[arm], 1u,
                                    &captures)) {
      ctx->env.count = saved;
      free(capture_types_array);
      free(captures.items);
      return false;
    }
    ValueRef branch_result;
    ok = lower_expr(ctx, branches[arm], child, &branch_result) &&
         export_child_result(ctx, node, child, roles[arm], branch_result,
                             result);
    ctx->env.count = saved;
    if (!ok) {
      free(capture_types_array);
      free(captures.items);
      return false;
    }
  }
  free(capture_types_array);
  free(captures.items);
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_lambda(LowerContext *ctx, const QttCoreNode *source,
                         HIRRegionId region, size_t index, QttSemanticNode *sem,
                         ValueRef *out) {
  VarList captures = {0};
  if (!collect_capture_bindings(ctx, source->lambda.body, &captures)) {
    free(captures.items);
    return false;
  }
  for (size_t p = 0; p < source->lambda.param_count; ++p) {
    for (size_t i = 0; i < captures.count;) {
      if (var_equal(captures.items[i], source->lambda.params[p])) {
        memmove(&captures.items[i], &captures.items[i + 1u],
                (captures.count - i - 1u) * sizeof(*captures.items));
        --captures.count;
      } else
        ++i;
    }
  }
  HIRPortType *capture_types_array = NULL;
  if (!capture_types(ctx, &captures, &capture_types_array)) {
    free(captures.items);
    return false;
  }
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {capture_types_array, captures.count},
      {&result_type, 1u},
  };
  HIRNodeId node;
  HIRPortId result;
  bool ok = add_node_instance(ctx, region, ctx->schemas.lambda, groups, 2u,
                              index, &node) &&
            node_port(ctx, node, 1u, 0u, &result) &&
            wire_owner_captures(ctx, region, node, 0u, &captures) &&
            annotate_semantic_node(ctx, index, node);
  if (!ok) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  HIRRegionId child;
  if (!create_child_region(ctx, region, node, HIR_GRAPH_QTT_ROLE_BODY,
                           HIR_GRAPH_QTT_REGION_CLOSURE, &child)) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  size_t saved = ctx->env.count;
  if (!import_captures_into_child(ctx, node, child, HIR_GRAPH_QTT_ROLE_BODY, 0u,
                                  &captures)) {
    ctx->env.count = saved;
    free(capture_types_array);
    free(captures.items);
    return false;
  }
  for (size_t p = 0; p < source->lambda.param_count; ++p) {
    HIRTypeId type_id =
        var_type_lookup(&ctx->var_types, source->lambda.params[p]);
    Binding formal = {
        .var = source->lambda.params[p],
        .value = {HIR_GRAPH_PORT_INVALID,
                  type_id == HIR_GRAPH_TYPE_INVALID
                      ? (HIRPortType){HIR_GRAPH_PORT_VALUE,
                                      HIR_GRAPH_TYPE_INVALID,
                                      HIR_GRAPH_MULT_UNRESTRICTED,
                                      HIR_GRAPH_PHASE_RUNTIME}
                      : value_type(type_id)},
        .region = child,
        .formal = true,
    };
    if (!env_push(&ctx->env, formal)) {
      ctx->env.count = saved;
      free(capture_types_array);
      free(captures.items);
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, index,
                         HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    }
  }
  ValueRef body;
  ok = lower_expr(ctx, source->lambda.body, child, &body) &&
       add_unbound_child_exit(ctx, child, body);
  ctx->env.count = saved;
  free(capture_types_array);
  free(captures.items);
  if (!ok)
    return false;
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_handle(LowerContext *ctx, const QttCoreNode *source,
                         HIRRegionId region, size_t index, QttSemanticNode *sem,
                         ValueRef *out) {
  VarList captures = {0};
  if (!collect_capture_bindings(ctx, source->handle.computation, &captures) ||
      !collect_outer_refs(source->handle.clause, &ctx->env, &captures)) {
    free(captures.items);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, index,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  HIRPortType *capture_types_array = NULL;
  if (!capture_types(ctx, &captures, &capture_types_array)) {
    free(captures.items);
    return false;
  }
  HIRPortType result_type = value_type(sem->type_id.value);
  HIRNodePortGroup groups[] = {
      {capture_types_array, captures.count},
      {&result_type, 1u},
  };
  HIRNodeId node;
  HIRPortId result;
  bool ok = add_node_instance(ctx, region, ctx->schemas.handle, groups, 2u,
                              index, &node) &&
            node_port(ctx, node, 1u, 0u, &result) &&
            wire_owner_captures(ctx, region, node, 0u, &captures) &&
            annotate_semantic_node(ctx, index, node);
  if (!ok) {
    free(capture_types_array);
    free(captures.items);
    return false;
  }

  const QttCoreNode *children[2] = {
      source->handle.computation,
      source->handle.clause,
  };
  const HIRRoleId roles[2] = {
      HIR_GRAPH_QTT_ROLE_COMPUTATION,
      HIR_GRAPH_QTT_ROLE_CLAUSE,
  };
  for (unsigned i = 0; i < 2u; ++i) {
    HIRRegionId child;
    if (!create_child_region(ctx, region, node, roles[i],
                             HIR_GRAPH_QTT_REGION_HANDLER, &child)) {
      free(capture_types_array);
      free(captures.items);
      return false;
    }
    size_t saved = ctx->env.count;
    if (!import_captures_into_child(ctx, node, child, roles[i], 0u,
                                    &captures)) {
      ctx->env.count = saved;
      free(capture_types_array);
      free(captures.items);
      return false;
    }
    ValueRef child_result;
    ok = lower_expr(ctx, children[i], child, &child_result) &&
         export_child_result(ctx, node, child, roles[i], child_result, result);
    ctx->env.count = saved;
    if (!ok) {
      free(capture_types_array);
      free(captures.items);
      return false;
    }
  }
  free(capture_types_array);
  free(captures.items);
  *out = (ValueRef){result, result_type};
  return true;
}

static bool lower_expr(LowerContext *ctx, const QttCoreNode *source,
                       HIRRegionId region, ValueRef *out) {
  size_t index = SIZE_MAX;
  QttSemanticNode *sem = NULL;
  if (!begin_semantic_node(ctx, source, &index, &sem))
    return false;
  if (!sem || index == SIZE_MAX)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, index,
                       HIR_GRAPH_STATUS_RANGE);
  switch (source->kind) {
  case QTT_CORE_LITERAL:
    return lower_leaf(ctx, source, region, index, sem, ctx->schemas.literal,
                      out);
  case QTT_CORE_GLOBAL:
    return lower_leaf(ctx, source, region, index, sem, ctx->schemas.global,
                      out);
  case QTT_CORE_VAR:
    return lower_var(ctx, source, region, index, sem, out);
  case QTT_CORE_LAMBDA:
    return lower_lambda(ctx, source, region, index, sem, out);
  case QTT_CORE_APPLY:
    return lower_apply(ctx, source, region, index, sem, out);
  case QTT_CORE_LET:
    return lower_let(ctx, source, region, index, sem, out);
  case QTT_CORE_IF:
    return lower_if(ctx, source, region, index, sem, out);
  case QTT_CORE_SEQUENCE:
    return lower_sequence(ctx, source, region, index, sem, out);
  case QTT_CORE_PLACE:
    return lower_place(ctx, source, region, index, sem, out);
  case QTT_CORE_WRITE:
    return lower_write(ctx, source, region, index, sem, out);
  case QTT_CORE_BORROW:
    return lower_borrow(ctx, source, region, index, sem, out);
  case QTT_CORE_PERFORM:
    return lower_perform(ctx, source, region, index, sem, out);
  case QTT_CORE_HANDLE:
    return lower_handle(ctx, source, region, index, sem, out);
  case QTT_CORE_QUOTE:
    return lower_leaf(ctx, source, region, index, sem, ctx->schemas.quote, out);
  }
  return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_UNSUPPORTED_CORE, index,
                     HIR_GRAPH_STATUS_UNSUPPORTED);
}

static bool connect_protocol(LowerContext *ctx, HIRRegionId region,
                             ValueRef source, HIRPortId target) {
  HIREdgeId edge;
  HIRStatus st =
      hir_builder_add_edge(ctx->builder, region, source.port, &target, 1u,
                           HIR_GRAPH_QTT_ROLE_PROTOCOL_EDGE, &edge);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->semantic_cursor, st);
  return true;
}

static bool expected_transition_capabilities(
    QttResourceOpKind kind, QttSemanticCapability *before,
    QttSemanticCapability *after, QttSemanticCapability *target_after) {
  if (!before || !after || !target_after)
    return false;
  *target_after = QTT_SEMANTIC_CAPABILITY_NONE;
  switch (kind) {
  case QTT_RESOURCE_ALLOC:
    *before = QTT_SEMANTIC_CAPABILITY_NONE;
    *after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_BORROW:
    *before = QTT_SEMANTIC_CAPABILITY_OWNED;
    *after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_ALIAS:
    *before = QTT_SEMANTIC_CAPABILITY_NONE;
    *after = QTT_SEMANTIC_CAPABILITY_BORROWED;
    *target_after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_END_ALIAS:
    *before = QTT_SEMANTIC_CAPABILITY_BORROWED;
    *after = QTT_SEMANTIC_CAPABILITY_NONE;
    *target_after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_MOVE:
  case QTT_RESOURCE_DROP:
    *before = QTT_SEMANTIC_CAPABILITY_OWNED;
    *after = QTT_SEMANTIC_CAPABILITY_NONE;
    return true;
  case QTT_RESOURCE_MOVE_PLACE:
    *before = QTT_SEMANTIC_CAPABILITY_OWNED;
    *after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_MOVE_ALIAS:
    *before = QTT_SEMANTIC_CAPABILITY_BORROWED;
    *after = QTT_SEMANTIC_CAPABILITY_NONE;
    *target_after = QTT_SEMANTIC_CAPABILITY_NONE;
    return true;
  case QTT_RESOURCE_WRITE_ALIAS:
    *before = QTT_SEMANTIC_CAPABILITY_BORROWED;
    *after = QTT_SEMANTIC_CAPABILITY_BORROWED;
    *target_after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_REHOME:
    *before = QTT_SEMANTIC_CAPABILITY_OWNED;
    *after = QTT_SEMANTIC_CAPABILITY_NONE;
    *target_after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_REPLACE:
    *before = QTT_SEMANTIC_CAPABILITY_OWNED;
    *after = QTT_SEMANTIC_CAPABILITY_OWNED;
    return true;
  case QTT_RESOURCE_DUP:
    *before = QTT_SEMANTIC_CAPABILITY_OWNED;
    *after = QTT_SEMANTIC_CAPABILITY_SHARED;
    *target_after = QTT_SEMANTIC_CAPABILITY_SHARED;
    return true;
  case QTT_RESOURCE_BRANCH:
    *before = QTT_SEMANTIC_CAPABILITY_NONE;
    *after = QTT_SEMANTIC_CAPABILITY_NONE;
    return true;
  }
  return false;
}

static bool transition_matches_resource_op(
    LowerContext *ctx, const QttResourceOp *op, const ControlPath *path,
    QttSemanticCapabilityTransition **out_transition) {
  if (!ctx || !op || op->kind == QTT_RESOURCE_BRANCH ||
      ctx->transition_cursor >= ctx->transition_count)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx ? ctx->transition_cursor : SIZE_MAX,
                       HIR_GRAPH_STATUS_RANGE);
  QttSemanticCapabilityTransition *transitions =
      qtt_semantic_ir_transitions(ctx->function);
  if (!transitions)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx->transition_cursor, HIR_GRAPH_STATUS_NOT_FOUND);
  QttSemanticCapabilityTransition *actual =
      &transitions[ctx->transition_cursor];
  QttSemanticCapability before, after, target_after;
  if (!expected_transition_capabilities(op->kind, &before, &after,
                                        &target_after) ||
      actual->ordinal != ctx->transition_cursor || actual->kind != op->kind ||
      !var_equal(actual->var, op->var) ||
      !var_equal(actual->target, op->target) ||
      !qtt_place_equal_native(actual->place, op->place) ||
      actual->representation != op->representation ||
      actual->loan_kind != op->loan_kind || actual->before != before ||
      actual->after != after || actual->target_after != target_after ||
      !control_path_equal_native(
          actual->control_path, actual->control_path_count,
          path ? path->items : NULL, path ? path->count : 0u))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx->transition_cursor,
                       HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  if (out_transition)
    *out_transition = actual;
  return true;
}

static const QttSemanticCapabilityEdge *
find_capability_edge(LowerContext *ctx, size_t branch_ordinal,
                     QttSemanticEdgeArm arm) {
  size_t count = qtt_semantic_ir_edge_count(ctx->function);
  QttSemanticCapabilityEdge *edges = qtt_semantic_ir_edges(ctx->function);
  for (size_t i = 0; i < count; ++i)
    if (edges[i].branch_ordinal == branch_ordinal && edges[i].arm == arm)
      return &edges[i];
  return NULL;
}

static bool verify_capability_edge_summary(
    LowerContext *ctx, size_t branch_ordinal, QttSemanticEdgeArm arm,
    size_t transition_offset, size_t transition_count,
    const ProtocolState *entry, const ProtocolState *exit) {
  const QttSemanticCapabilityEdge *edge =
      find_capability_edge(ctx, branch_ordinal, arm);
  if (!edge || edge->transition_offset != transition_offset ||
      edge->transition_count != transition_count ||
      edge->entry_live_count != entry->capability_count ||
      edge->exit_live_count != exit->capability_count ||
      edge->entry_context_fingerprint != protocol_context_fingerprint(entry) ||
      edge->exit_context_fingerprint != protocol_context_fingerprint(exit))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       transition_offset, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  return true;
}

static bool simulate_resource_block(const QttResourceBlock *block,
                                    ProtocolState *state) {
  if (!block || !state)
    return block == NULL;
  for (size_t i = 0; i < block->count; ++i) {
    const QttResourceOp *op = &block->ops[i];
    switch (op->kind) {
    case QTT_RESOURCE_ALLOC:
      if (!protocol_cap_add(
              state, op->var,
              (ValueRef){HIR_GRAPH_PORT_INVALID,
                         {HIR_GRAPH_PORT_CAPABILITY, HIR_GRAPH_TYPE_INVALID,
                          HIR_GRAPH_MULT_LINEAR, HIR_GRAPH_PHASE_ERASED}}))
        return false;
      break;
    case QTT_RESOURCE_BORROW:
    case QTT_RESOURCE_MOVE_PLACE:
    case QTT_RESOURCE_REPLACE:
      if (protocol_cap_find(state, op->var) < 0)
        return false;
      break;
    case QTT_RESOURCE_ALIAS: {
      if (protocol_cap_find(state, op->target) < 0 ||
          protocol_loan_find(state, op->var) >= 0)
        return false;
      bool has_parent = var_valid(op->parent_alias);
      bool suspends_parent = false;
      if (has_parent) {
        ptrdiff_t parent = protocol_loan_find(state, op->parent_alias);
        if (parent < 0 || !state->loans)
          return false;
        ProtocolLoan *parent_loan = &state->loans[(size_t)parent];
        if (!parent_loan->active)
          return false;
        suspends_parent = parent_loan->kind == QTT_LOAN_EXCLUSIVE;
        if (suspends_parent)
          parent_loan->active = false;
      }
      if (!protocol_loan_add(
              state,
              (ProtocolLoan){
                  .alias = op->var,
                  .target = op->target,
                  .parent_alias = op->parent_alias,
                  .place = op->place,
                  .kind = op->loan_kind,
                  .active = true,
                  .suspends_parent = suspends_parent,
                  .token = {HIR_GRAPH_PORT_INVALID,
                            {HIR_GRAPH_PORT_LOAN, HIR_GRAPH_TYPE_INVALID,
                             HIR_GRAPH_MULT_LINEAR, HIR_GRAPH_PHASE_ERASED}},
              }))
        return false;
      break;
    }
    case QTT_RESOURCE_END_ALIAS: {
      ProtocolLoan loan;
      if (!protocol_loan_remove(state, op->var, &loan) ||
          !var_equal(loan.target, op->target) ||
          !qtt_place_equal_native(loan.place, op->place) ||
          loan.kind != op->loan_kind)
        return false;
      if (loan.suspends_parent) {
        ptrdiff_t parent = protocol_loan_find(state, loan.parent_alias);
        if (parent < 0 || state->loans[(size_t)parent].active)
          return false;
        state->loans[(size_t)parent].active = true;
      }
      break;
    }
    case QTT_RESOURCE_MOVE:
    case QTT_RESOURCE_DROP:
      if (!protocol_cap_remove(state, op->var, NULL))
        return false;
      break;
    case QTT_RESOURCE_MOVE_ALIAS:
      if (protocol_loan_find(state, op->var) < 0 ||
          protocol_cap_find(state, op->target) < 0)
        return false;
      if (op->place.projection_depth == 0 &&
          !protocol_cap_remove(state, op->target, NULL))
        return false;
      break;
    case QTT_RESOURCE_WRITE_ALIAS:
      if (protocol_loan_find(state, op->var) < 0 ||
          protocol_cap_find(state, op->target) < 0)
        return false;
      break;
    case QTT_RESOURCE_DUP: {
      ptrdiff_t source = protocol_cap_find(state, op->var);
      if (source < 0 || !state->capabilities ||
          protocol_cap_find(state, op->target) >= 0)
        return false;
      ProtocolCapability *source_cap = &state->capabilities[(size_t)source];
      if (!protocol_cap_add(state, op->target, source_cap->token))
        return false;
      break;
    }
    case QTT_RESOURCE_REHOME: {
      ptrdiff_t source = protocol_cap_find(state, op->var);
      if (source < 0 || !state->capabilities ||
          protocol_cap_find(state, op->target) >= 0)
        return false;
      state->capabilities[(size_t)source].var = op->target;
      break;
    }
    case QTT_RESOURCE_BRANCH: {
      ProtocolState then_state, else_state;
      if (!protocol_state_clone(state, &then_state) ||
          !protocol_state_clone(state, &else_state)) {
        protocol_state_dispose(&then_state);
        protocol_state_dispose(&else_state);
        return false;
      }
      bool ok = simulate_resource_block(op->branch.then_block, &then_state) &&
                simulate_resource_block(op->branch.else_block, &else_state) &&
                protocol_state_same_shape(&then_state, &else_state);
      if (!ok) {
        protocol_state_dispose(&then_state);
        protocol_state_dispose(&else_state);
        return false;
      }
      protocol_state_dispose(state);
      *state = then_state;
      protocol_state_dispose(&else_state);
      break;
    }
    }
  }
  return true;
}

static bool resource_place_attr(LowerContext *ctx, HIRNodeId node,
                                QttPlace place) {
  if (place.projection_depth > QTT_PLACE_MAX_DEPTH)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx->transition_cursor, HIR_GRAPH_STATUS_RANGE);
  ProofBuffer encoded = {0};
  bool ok = proof_u64(&encoded, place.root.module_id) &&
            proof_u64(&encoded, place.root.binder_id) &&
            proof_u64(&encoded, place.projection_id) &&
            proof_u8(&encoded, place.projection_depth);
  for (uint8_t i = 0; ok && i < place.projection_depth; ++i)
    ok = proof_u32(&encoded, place.projection_path[i]);
  if (ok)
    ok = attr_bytes(ctx, node, HIR_GRAPH_QTT_ATTR_PLACE, encoded.data,
                    encoded.size);
  proof_free(&encoded);
  if (!ok && ctx->error && ctx->error->code == HIR_GRAPH_QTT_NATIVE_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                       ctx->transition_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  return ok;
}

static bool resource_authority_attrs(LowerContext *ctx, HIRNodeId node,
                                     QttCoreVar var, uint64_t module_key,
                                     uint64_t binder_key,
                                     uint64_t payload_key) {
  if (!var_valid(var))
    return true;
  HIRTypeId payload = 0u;
  return authority_payload(ctx, var, &payload) &&
         attr_u64(ctx, node, module_key, var.module_id) &&
         attr_u64(ctx, node, binder_key, var.binder_id) &&
         attr_u64(ctx, node, payload_key, payload);
}

static bool protocol_node_common_attrs(LowerContext *ctx, HIRNodeId node,
                                       const QttResourceOp *op,
                                       size_t ordinal) {
  if (!ctx || !op)
    return false;
  return attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_RESOURCE_KIND,
                  (uint32_t)op->kind) &&
         attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_TRANSITION_ORDINAL, ordinal) &&
         attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_REPRESENTATION,
                  (uint32_t)op->representation) &&
         attr_u32(ctx, node, HIR_GRAPH_QTT_ATTR_LOAN_KIND,
                  (uint32_t)op->loan_kind) &&
         resource_authority_attrs(ctx, node, op->var,
                                  HIR_GRAPH_QTT_ATTR_MODULE_ID,
                                  HIR_GRAPH_QTT_ATTR_BINDER_ID,
                                  HIR_GRAPH_QTT_ATTR_AUTHORITY_PAYLOAD) &&
         resource_authority_attrs(
             ctx, node, op->target, HIR_GRAPH_QTT_ATTR_TARGET_MODULE_ID,
             HIR_GRAPH_QTT_ATTR_TARGET_BINDER_ID,
             HIR_GRAPH_QTT_ATTR_TARGET_AUTHORITY_PAYLOAD) &&
         resource_authority_attrs(
             ctx, node, op->parent_alias,
             HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_MODULE_ID,
             HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_BINDER_ID,
             HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_AUTHORITY_PAYLOAD) &&
         resource_place_attr(ctx, node, op->place);
}

static bool add_transition_node(LowerContext *ctx, HIRRegionId region,
                                HIRSchemaId schema,
                                const HIRNodePortGroup *groups,
                                size_t group_count, const QttResourceOp *op,
                                HIRNodeId *out_node) {
  size_t ordinal = ctx->transition_cursor;
  if (!add_node_instance(ctx, region, schema, groups, group_count, SIZE_MAX,
                         out_node) ||
      !protocol_node_common_attrs(ctx, *out_node, op, ordinal))
    return false;
  if (ordinal >= ctx->transition_count || !ctx->transition_nodes)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ordinal, HIR_GRAPH_STATUS_RANGE);
  ctx->transition_nodes[ordinal] = *out_node;
  return true;
}

static bool lower_resource_op(LowerContext *ctx, HIRRegionId region,
                              const QttResourceOp *op, ProtocolState *state,
                              ControlPath *path) {
  QttSemanticCapabilityTransition *transition = NULL;
  if (!transition_matches_resource_op(ctx, op, path, &transition))
    return false;
  (void)transition;
  HIRTypeId var_payload = 0u, target_payload = 0u;
  if (var_valid(op->var) && !authority_payload(ctx, op->var, &var_payload))
    return false;
  if (var_valid(op->target) &&
      !authority_payload(ctx, op->target, &target_payload))
    return false;

  HIRNodeId node;
  switch (op->kind) {
  case QTT_RESOURCE_ALLOC: {
    if (protocol_cap_find(state, op->var) >= 0)
      goto mismatch;
    HIRPortType out_type =
        protocol_type(HIR_GRAPH_PORT_CAPABILITY, var_payload);
    HIRNodePortGroup groups[] = {{&out_type, 1u}};
    HIRPortId out_port;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_alloc, groups,
                             1u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &out_port) ||
        !protocol_cap_add(state, op->var, (ValueRef){out_port, out_type}))
      return false;
    break;
  }
  case QTT_RESOURCE_BORROW:
  case QTT_RESOURCE_MOVE_PLACE:
  case QTT_RESOURCE_REPLACE: {
    ptrdiff_t found = protocol_cap_find(state, op->var);
    if (found < 0)
      goto mismatch;
    ProtocolCapability *cap = &state->capabilities[(size_t)found];
    HIRPortType type = cap->token.type;
    HIRNodePortGroup groups[] = {{&type, 1u}, {&type, 1u}};
    HIRSchemaId schema =
        op->kind == QTT_RESOURCE_BORROW       ? ctx->schemas.resource_borrow
        : op->kind == QTT_RESOURCE_MOVE_PLACE ? ctx->schemas.resource_move_place
                                              : ctx->schemas.resource_replace;
    HIRPortId in_port, out_port;
    if (!add_transition_node(ctx, region, schema, groups, 2u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &in_port) ||
        !node_port(ctx, node, 1u, 0u, &out_port) ||
        !connect_protocol(ctx, region, cap->token, in_port))
      return false;
    cap->token = (ValueRef){out_port, type};
    break;
  }
  case QTT_RESOURCE_ALIAS: {
    ptrdiff_t cap_index = protocol_cap_find(state, op->target);
    if (cap_index < 0 || protocol_loan_find(state, op->var) >= 0)
      goto mismatch;
    ProtocolCapability *cap = &state->capabilities[(size_t)cap_index];
    ProtocolLoan *parent = NULL;
    HIRPortType parent_type;
    size_t parent_count = 0u;
    bool suspends_parent = false;
    if (var_valid(op->parent_alias)) {
      ptrdiff_t pi = protocol_loan_find(state, op->parent_alias);
      if (pi < 0 || !state->loans[(size_t)pi].active)
        goto mismatch;
      parent = &state->loans[(size_t)pi];
      if (parent->kind == QTT_LOAN_EXCLUSIVE) {
        parent_type = parent->token.type;
        parent_count = 1u;
        suspends_parent = true;
      }
    }
    HIRPortType cap_type = cap->token.type;
    HIRPortType loan_type = protocol_type(HIR_GRAPH_PORT_LOAN, var_payload);
    HIRNodePortGroup groups[] = {
        {parent_count ? &parent_type : NULL, parent_count},
        {&cap_type, 1u},
        {&cap_type, 1u},
        {&loan_type, 1u},
    };
    HIRPortId parent_in = HIR_GRAPH_PORT_INVALID, cap_in, cap_out, loan_out;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_alias, groups,
                             4u, op, &node) ||
        (parent_count && !node_port(ctx, node, 0u, 0u, &parent_in)) ||
        !node_port(ctx, node, 1u, 0u, &cap_in) ||
        !node_port(ctx, node, 2u, 0u, &cap_out) ||
        !node_port(ctx, node, 3u, 0u, &loan_out) ||
        (parent_count &&
         !connect_protocol(ctx, region, parent->token, parent_in)) ||
        !connect_protocol(ctx, region, cap->token, cap_in))
      return false;
    if (suspends_parent) {
      parent->active = false;
      parent->token.port = HIR_GRAPH_PORT_INVALID;
    }
    cap->token = (ValueRef){cap_out, cap_type};
    if (!protocol_loan_add(state, (ProtocolLoan){
                                      .alias = op->var,
                                      .target = op->target,
                                      .parent_alias = op->parent_alias,
                                      .place = op->place,
                                      .kind = op->loan_kind,
                                      .active = true,
                                      .suspends_parent = suspends_parent,
                                      .token = {loan_out, loan_type},
                                  }))
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                         ctx->transition_cursor,
                         HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    break;
  }
  case QTT_RESOURCE_END_ALIAS: {
    ptrdiff_t li = protocol_loan_find(state, op->var);
    if (li < 0 || !state->loans[(size_t)li].active)
      goto mismatch;
    ProtocolLoan loan = state->loans[(size_t)li];
    if (!var_equal(loan.target, op->target) ||
        !qtt_place_equal_native(loan.place, op->place) ||
        loan.kind != op->loan_kind)
      goto mismatch;
    ptrdiff_t ci = protocol_cap_find(state, op->target);
    ProtocolCapability *cap = ci >= 0 ? &state->capabilities[(size_t)ci] : NULL;
    HIRPortType cap_type;
    size_t cap_count = 0u;
    if (cap) {
      cap_type = cap->token.type;
      cap_count = 1u;
    }
    HIRPortType parent_type;
    size_t parent_count = 0u;
    ProtocolLoan *parent = NULL;
    if (loan.suspends_parent) {
      ptrdiff_t pi = protocol_loan_find(state, loan.parent_alias);
      if (pi < 0 || state->loans[(size_t)pi].active)
        goto mismatch;
      parent = &state->loans[(size_t)pi];
      HIRTypeId parent_payload;
      if (!authority_payload(ctx, parent->alias, &parent_payload))
        return false;
      parent_type = protocol_type(HIR_GRAPH_PORT_LOAN, parent_payload);
      parent_count = 1u;
    }
    HIRPortType loan_type = loan.token.type;
    HIRNodePortGroup groups[] = {
        {&loan_type, 1u},
        {cap_count ? &cap_type : NULL, cap_count},
        {cap_count ? &cap_type : NULL, cap_count},
        {parent_count ? &parent_type : NULL, parent_count},
    };
    HIRPortId loan_in, cap_in = HIR_GRAPH_PORT_INVALID,
                       cap_out = HIR_GRAPH_PORT_INVALID,
                       parent_out = HIR_GRAPH_PORT_INVALID;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_end_alias,
                             groups, 4u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &loan_in) ||
        (cap_count && !node_port(ctx, node, 1u, 0u, &cap_in)) ||
        (cap_count && !node_port(ctx, node, 2u, 0u, &cap_out)) ||
        (parent_count && !node_port(ctx, node, 3u, 0u, &parent_out)) ||
        !connect_protocol(ctx, region, loan.token, loan_in) ||
        (cap_count && !connect_protocol(ctx, region, cap->token, cap_in)))
      return false;
    if (cap_count)
      cap->token = (ValueRef){cap_out, cap_type};
    if (!protocol_loan_remove(state, op->var, NULL))
      goto mismatch;
    if (parent_count) {
      parent =
          &state->loans[(size_t)protocol_loan_find(state, loan.parent_alias)];
      parent->active = true;
      parent->token = (ValueRef){parent_out, parent_type};
    }
    break;
  }
  case QTT_RESOURCE_MOVE:
  case QTT_RESOURCE_DROP: {
    ptrdiff_t ci = protocol_cap_find(state, op->var);
    if (ci < 0)
      goto mismatch;
    ProtocolCapability cap = state->capabilities[(size_t)ci];
    HIRNodePortGroup groups[] = {{&cap.token.type, 1u}};
    HIRPortId in_port;
    HIRSchemaId schema = op->kind == QTT_RESOURCE_MOVE
                             ? ctx->schemas.resource_move
                             : ctx->schemas.resource_drop;
    if (!add_transition_node(ctx, region, schema, groups, 1u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &in_port) ||
        !connect_protocol(ctx, region, cap.token, in_port) ||
        !protocol_cap_remove(state, op->var, NULL))
      return false;
    break;
  }
  case QTT_RESOURCE_MOVE_ALIAS: {
    ptrdiff_t li = protocol_loan_find(state, op->var);
    ptrdiff_t ci = protocol_cap_find(state, op->target);
    if (li < 0 || ci < 0 || !state->loans[(size_t)li].active)
      goto mismatch;
    ProtocolLoan *loan = &state->loans[(size_t)li];
    ProtocolCapability *cap = &state->capabilities[(size_t)ci];
    bool keeps_cap = op->place.projection_depth != 0u;
    HIRPortType loan_type = loan->token.type, cap_type = cap->token.type;
    HIRNodePortGroup groups[] = {
        {&loan_type, 1u},
        {&loan_type, 1u},
        {&cap_type, 1u},
        {keeps_cap ? &cap_type : NULL, keeps_cap ? 1u : 0u},
    };
    HIRPortId loan_in, loan_out, cap_in, cap_out = HIR_GRAPH_PORT_INVALID;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_move_alias,
                             groups, 4u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &loan_in) ||
        !node_port(ctx, node, 1u, 0u, &loan_out) ||
        !node_port(ctx, node, 2u, 0u, &cap_in) ||
        (keeps_cap && !node_port(ctx, node, 3u, 0u, &cap_out)) ||
        !connect_protocol(ctx, region, loan->token, loan_in) ||
        !connect_protocol(ctx, region, cap->token, cap_in))
      return false;
    loan->token = (ValueRef){loan_out, loan_type};
    if (keeps_cap)
      cap->token = (ValueRef){cap_out, cap_type};
    else if (!protocol_cap_remove(state, op->target, NULL))
      goto mismatch;
    break;
  }
  case QTT_RESOURCE_WRITE_ALIAS: {
    ptrdiff_t li = protocol_loan_find(state, op->var);
    ptrdiff_t ci = protocol_cap_find(state, op->target);
    if (li < 0 || ci < 0 || !state->loans[(size_t)li].active)
      goto mismatch;
    ProtocolLoan *loan = &state->loans[(size_t)li];
    ProtocolCapability *cap = &state->capabilities[(size_t)ci];
    HIRPortType loan_type = loan->token.type, cap_type = cap->token.type;
    HIRNodePortGroup groups[] = {
        {&loan_type, 1u},
        {&loan_type, 1u},
        {&cap_type, 1u},
        {&cap_type, 1u},
    };
    HIRPortId loan_in, loan_out, cap_in, cap_out;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_write_alias,
                             groups, 4u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &loan_in) ||
        !node_port(ctx, node, 1u, 0u, &loan_out) ||
        !node_port(ctx, node, 2u, 0u, &cap_in) ||
        !node_port(ctx, node, 3u, 0u, &cap_out) ||
        !connect_protocol(ctx, region, loan->token, loan_in) ||
        !connect_protocol(ctx, region, cap->token, cap_in))
      return false;
    loan->token = (ValueRef){loan_out, loan_type};
    cap->token = (ValueRef){cap_out, cap_type};
    break;
  }
  case QTT_RESOURCE_DUP: {
    ptrdiff_t ci = protocol_cap_find(state, op->var);
    if (ci < 0 || protocol_cap_find(state, op->target) >= 0)
      goto mismatch;
    ProtocolCapability *source = &state->capabilities[(size_t)ci];
    HIRPortType source_type = source->token.type;
    HIRPortType target_type =
        protocol_type(HIR_GRAPH_PORT_CAPABILITY, target_payload);
    HIRNodePortGroup groups[] = {
        {&source_type, 1u},
        {&source_type, 1u},
        {&target_type, 1u},
    };
    HIRPortId in_port, source_out, target_out;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_dup, groups, 3u,
                             op, &node) ||
        !node_port(ctx, node, 0u, 0u, &in_port) ||
        !node_port(ctx, node, 1u, 0u, &source_out) ||
        !node_port(ctx, node, 2u, 0u, &target_out) ||
        !connect_protocol(ctx, region, source->token, in_port))
      return false;
    source->token = (ValueRef){source_out, source_type};
    if (!protocol_cap_add(state, op->target,
                          (ValueRef){target_out, target_type}))
      return false;
    break;
  }
  case QTT_RESOURCE_REHOME: {
    ptrdiff_t ci = protocol_cap_find(state, op->var);
    if (ci < 0 || protocol_cap_find(state, op->target) >= 0)
      goto mismatch;
    ProtocolCapability *source = &state->capabilities[(size_t)ci];
    HIRPortType source_type = source->token.type;
    HIRPortType target_type =
        protocol_type(HIR_GRAPH_PORT_CAPABILITY, target_payload);
    HIRNodePortGroup groups[] = {{&source_type, 1u}, {&target_type, 1u}};
    HIRPortId in_port, out_port;
    if (!add_transition_node(ctx, region, ctx->schemas.resource_rehome, groups,
                             2u, op, &node) ||
        !node_port(ctx, node, 0u, 0u, &in_port) ||
        !node_port(ctx, node, 1u, 0u, &out_port) ||
        !connect_protocol(ctx, region, source->token, in_port))
      return false;
    source->var = op->target;
    source->token = (ValueRef){out_port, target_type};
    break;
  }
  case QTT_RESOURCE_BRANCH:
    goto mismatch;
  }
  ++ctx->transition_cursor;
  return true;

mismatch:
  return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                     ctx->transition_cursor, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
}

static bool branch_active_loan_count(const ProtocolState *state,
                                     size_t *out_count) {
  if (!state || !out_count)
    return false;
  size_t count = 0u;
  for (size_t i = 0; i < state->loan_count; ++i)
    if (state->loans[i].active)
      ++count;
  *out_count = count;
  return true;
}

static bool protocol_state_types(LowerContext *ctx, const ProtocolState *state,
                                 HIRPortType **out_caps, size_t *out_cap_count,
                                 HIRPortType **out_loans,
                                 size_t *out_loan_count) {
  *out_caps = NULL;
  *out_loans = NULL;
  *out_cap_count = state->capability_count;
  size_t loan_count = 0u;
  branch_active_loan_count(state, &loan_count);
  *out_loan_count = loan_count;
  if (state->capability_count) {
    *out_caps = calloc(state->capability_count, sizeof(**out_caps));
    if (!*out_caps)
      goto oom;
    for (size_t i = 0; i < state->capability_count; ++i) {
      HIRTypeId payload;
      if (!authority_payload(ctx, state->capabilities[i].var, &payload))
        goto fail;
      (*out_caps)[i] = protocol_type(HIR_GRAPH_PORT_CAPABILITY, payload);
    }
  }
  if (loan_count) {
    *out_loans = calloc(loan_count, sizeof(**out_loans));
    if (!*out_loans)
      goto oom;
    size_t cursor = 0u;
    for (size_t i = 0; i < state->loan_count; ++i) {
      if (!state->loans[i].active)
        continue;
      HIRTypeId payload;
      if (!authority_payload(ctx, state->loans[i].alias, &payload))
        goto fail;
      (*out_loans)[cursor++] = protocol_type(HIR_GRAPH_PORT_LOAN, payload);
    }
  }
  return true;
oom:
  fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
              ctx->transition_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
fail:
  free(*out_caps);
  free(*out_loans);
  *out_caps = NULL;
  *out_loans = NULL;
  return false;
}

static bool bind_branch_child_inputs(LowerContext *ctx, HIRNodeId branch_node,
                                     HIRRegionId child, HIRRoleId role,
                                     ProtocolState *state) {
  for (uint32_t i = 0; i < (uint32_t)state->capability_count; ++i) {
    HIRPortId parent_port, child_port;
    HIRBoundaryBindingId binding;
    if (!node_port(ctx, branch_node, 0u, i, &parent_port))
      return false;
    HIRPortType type = state->capabilities[i].token.type;
    HIRStatus st =
        hir_builder_add_region_import(ctx->builder, child, &type, &child_port);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_IMPORT,
                                            branch_node, child, role,
                                            parent_port, child_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                         ctx->transition_cursor, st);
    state->capabilities[i].token = (ValueRef){child_port, type};
  }
  uint32_t active = 0u;
  for (size_t i = 0; i < state->loan_count; ++i) {
    if (!state->loans[i].active) {
      state->loans[i].token.port = HIR_GRAPH_PORT_INVALID;
      continue;
    }
    HIRPortId parent_port, child_port;
    HIRBoundaryBindingId binding;
    if (!node_port(ctx, branch_node, 1u, active++, &parent_port))
      return false;
    HIRPortType type = state->loans[i].token.type;
    HIRStatus st =
        hir_builder_add_region_import(ctx->builder, child, &type, &child_port);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_IMPORT,
                                            branch_node, child, role,
                                            parent_port, child_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                         ctx->transition_cursor, st);
    state->loans[i].token = (ValueRef){child_port, type};
  }
  return true;
}

static bool export_branch_child_state(LowerContext *ctx, HIRNodeId branch_node,
                                      HIRRegionId child, HIRRoleId role,
                                      const ProtocolState *state,
                                      const ProtocolState *exit_shape) {
  HIRExitId exit_id;
  HIRStatus st = hir_builder_add_exit(ctx->builder, child,
                                      HIR_GRAPH_QTT_ROLE_NORMAL_EXIT, &exit_id);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                       ctx->transition_cursor, st);
  for (uint32_t i = 0; i < (uint32_t)exit_shape->capability_count; ++i) {
    QttCoreVar var = exit_shape->capabilities[i].var;
    ptrdiff_t found = protocol_cap_find(state, var);
    if (found < 0)
      goto mismatch;
    ValueRef token = state->capabilities[(size_t)found].token;
    HIRPortId parent_port, exit_port;
    HIREdgeId edge;
    HIRBoundaryBindingId binding;
    if (!node_port(ctx, branch_node, 2u, i, &parent_port))
      return false;
    st = hir_builder_add_exit_port(ctx->builder, exit_id, &token.type,
                                   &exit_port);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_edge(ctx->builder, child, token.port, &exit_port, 1u,
                                HIR_GRAPH_QTT_ROLE_PROTOCOL_EDGE, &edge);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_EXPORT,
                                            branch_node, child, role,
                                            parent_port, exit_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                         ctx->transition_cursor, st);
  }
  uint32_t out_index = 0u;
  for (size_t i = 0; i < exit_shape->loan_count; ++i) {
    if (!exit_shape->loans[i].active)
      continue;
    ptrdiff_t found = protocol_loan_find(state, exit_shape->loans[i].alias);
    if (found < 0 || !state->loans[(size_t)found].active)
      goto mismatch;
    ValueRef token = state->loans[(size_t)found].token;
    HIRPortId parent_port, exit_port;
    HIREdgeId edge;
    HIRBoundaryBindingId binding;
    if (!node_port(ctx, branch_node, 3u, out_index++, &parent_port))
      return false;
    st = hir_builder_add_exit_port(ctx->builder, exit_id, &token.type,
                                   &exit_port);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_edge(ctx->builder, child, token.port, &exit_port, 1u,
                                HIR_GRAPH_QTT_ROLE_PROTOCOL_EDGE, &edge);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_EXPORT,
                                            branch_node, child, role,
                                            parent_port, exit_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
                         ctx->transition_cursor, st);
  }
  return true;
mismatch:
  return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                     ctx->transition_cursor, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
}

static bool lower_resource_block(LowerContext *ctx,
                                 const QttResourceBlock *block,
                                 HIRRegionId region, ProtocolState *state,
                                 ControlPath *path);

static bool lower_resource_branch(LowerContext *ctx, const QttResourceOp *op,
                                  HIRRegionId region, ProtocolState *state,
                                  ControlPath *path) {
  const size_t branch_ordinal = ctx->branch_cursor++;
  if (branch_ordinal >= ctx->branch_count || !ctx->branch_nodes)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx->transition_cursor, HIR_GRAPH_STATUS_RANGE);

  ProtocolState planned_then = {0}, planned_else = {0};
  if (!protocol_state_clone(state, &planned_then) ||
      !protocol_state_clone(state, &planned_else)) {
    protocol_state_dispose(&planned_then);
    protocol_state_dispose(&planned_else);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
                       ctx->transition_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  if (!simulate_resource_block(op->branch.then_block, &planned_then) ||
      !simulate_resource_block(op->branch.else_block, &planned_else) ||
      !protocol_state_same_shape(&planned_then, &planned_else)) {
    protocol_state_dispose(&planned_then);
    protocol_state_dispose(&planned_else);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                       ctx->transition_cursor,
                       HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  }

  HIRPortType *in_caps = NULL, *in_loans = NULL, *out_caps = NULL,
              *out_loans = NULL;
  size_t in_cap_count = 0u, in_loan_count = 0u, out_cap_count = 0u,
         out_loan_count = 0u;
  if (!protocol_state_types(ctx, state, &in_caps, &in_cap_count, &in_loans,
                            &in_loan_count) ||
      !protocol_state_types(ctx, &planned_then, &out_caps, &out_cap_count,
                            &out_loans, &out_loan_count))
    goto fail;
  HIRNodePortGroup groups[] = {
      {in_caps, in_cap_count},
      {in_loans, in_loan_count},
      {out_caps, out_cap_count},
      {out_loans, out_loan_count},
  };
  HIRNodeId branch_node;
  if (!add_node_instance(ctx, region, ctx->schemas.resource_branch, groups, 4u,
                         SIZE_MAX, &branch_node) ||
      !attr_u64(ctx, branch_node, HIR_GRAPH_QTT_ATTR_BRANCH_ORDINAL,
                branch_ordinal))
    goto fail;
  ctx->branch_nodes[branch_ordinal] = branch_node;

  for (uint32_t i = 0; i < (uint32_t)state->capability_count; ++i) {
    HIRPortId input;
    if (!node_port(ctx, branch_node, 0u, i, &input) ||
        !connect_protocol(ctx, region, state->capabilities[i].token, input))
      goto fail;
  }
  uint32_t active = 0u;
  for (size_t i = 0; i < state->loan_count; ++i) {
    if (!state->loans[i].active)
      continue;
    HIRPortId input;
    if (!node_port(ctx, branch_node, 1u, active++, &input) ||
        !connect_protocol(ctx, region, state->loans[i].token, input))
      goto fail;
  }

  const ProtocolState entry_snapshot = *state;
  ProtocolState arm_states[2] = {{0}, {0}};
  const QttResourceBlock *blocks[2] = {
      op->branch.then_block,
      op->branch.else_block,
  };
  const HIRRoleId roles[2] = {HIR_GRAPH_QTT_ROLE_THEN, HIR_GRAPH_QTT_ROLE_ELSE};
  const QttSemanticEdgeArm arms[2] = {
      QTT_SEMANTIC_EDGE_THEN,
      QTT_SEMANTIC_EDGE_ELSE,
  };

  for (size_t arm = 0; arm < 2u; ++arm) {
    if (!protocol_state_clone(state, &arm_states[arm]))
      goto fail_arms;
    HIRRegionId child;
    if (!create_child_region(ctx, region, branch_node, roles[arm],
                             HIR_GRAPH_QTT_REGION_BRANCH, &child) ||
        !bind_branch_child_inputs(ctx, branch_node, child, roles[arm],
                                  &arm_states[arm]))
      goto fail_arms;
    size_t transition_start = ctx->transition_cursor;
    size_t path_saved = path->count;
    if (!control_path_push(path, branch_ordinal, arm == 1u))
      goto oom_arms;
    bool lowered =
        lower_resource_block(ctx, blocks[arm], child, &arm_states[arm], path);
    path->count = path_saved;
    if (!lowered ||
        !verify_capability_edge_summary(
            ctx, branch_ordinal, arms[arm], transition_start,
            ctx->transition_cursor - transition_start, &entry_snapshot,
            &arm_states[arm]) ||
        !protocol_state_same_shape(&arm_states[arm], &planned_then) ||
        !export_branch_child_state(ctx, branch_node, child, roles[arm],
                                   &arm_states[arm], &planned_then))
      goto fail_arms;
  }

  protocol_state_dispose(state);
  *state = planned_then;
  memset(&planned_then, 0, sizeof(planned_then));
  for (uint32_t i = 0; i < (uint32_t)state->capability_count; ++i) {
    HIRPortId output;
    if (!node_port(ctx, branch_node, 2u, i, &output))
      goto fail_arms;
    state->capabilities[i].token = (ValueRef){output, out_caps[i]};
  }
  active = 0u;
  for (size_t i = 0; i < state->loan_count; ++i) {
    if (!state->loans[i].active) {
      state->loans[i].token.port = HIR_GRAPH_PORT_INVALID;
      continue;
    }
    HIRPortId output;
    if (!node_port(ctx, branch_node, 3u, active, &output))
      goto fail_arms;
    state->loans[i].token = (ValueRef){output, out_loans[active]};
    ++active;
  }

  protocol_state_dispose(&arm_states[0]);
  protocol_state_dispose(&arm_states[1]);
  protocol_state_dispose(&planned_else);
  free(in_caps);
  free(in_loans);
  free(out_caps);
  free(out_loans);
  return true;

oom_arms:
  fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
              ctx->transition_cursor, HIR_GRAPH_STATUS_OUT_OF_MEMORY);
fail_arms:
  protocol_state_dispose(&arm_states[0]);
  protocol_state_dispose(&arm_states[1]);
fail:
  protocol_state_dispose(&planned_then);
  protocol_state_dispose(&planned_else);
  free(in_caps);
  free(in_loans);
  free(out_caps);
  free(out_loans);
  return false;
}

static bool lower_resource_block(LowerContext *ctx,
                                 const QttResourceBlock *block,
                                 HIRRegionId region, ProtocolState *state,
                                 ControlPath *path) {
  if (!block)
    return true;
  for (size_t i = 0; i < block->count; ++i) {
    const QttResourceOp *op = &block->ops[i];
    if (op->kind == QTT_RESOURCE_BRANCH) {
      if (!lower_resource_branch(ctx, op, region, state, path))
        return false;
    } else if (!lower_resource_op(ctx, region, op, state, path)) {
      return false;
    }
  }
  return true;
}

static bool prepare_resource_maps(LowerContext *ctx) {
  ctx->transition_count = qtt_semantic_ir_transition_count(ctx->function);
  if (ctx->transition_count) {
    ctx->transition_nodes =
        malloc(ctx->transition_count * sizeof(*ctx->transition_nodes));
    if (!ctx->transition_nodes)
      return false;
    for (size_t i = 0; i < ctx->transition_count; ++i)
      ctx->transition_nodes[i] = HIR_GRAPH_NODE_INVALID;
  }
  size_t edge_count = qtt_semantic_ir_edge_count(ctx->function);
  QttSemanticCapabilityEdge *edges = qtt_semantic_ir_edges(ctx->function);
  size_t branch_count = 0u;
  for (size_t i = 0; i < edge_count; ++i)
    if (edges[i].branch_ordinal >= branch_count)
      branch_count = edges[i].branch_ordinal + 1u;
  for (size_t b = 0; b < branch_count; ++b) {
    unsigned seen_then = 0u, seen_else = 0u;
    for (size_t i = 0; i < edge_count; ++i) {
      if (edges[i].branch_ordinal != b)
        continue;
      if (edges[i].arm == QTT_SEMANTIC_EDGE_THEN)
        ++seen_then;
      else if (edges[i].arm == QTT_SEMANTIC_EDGE_ELSE)
        ++seen_else;
    }
    if (seen_then != 1u || seen_else != 1u)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                         SIZE_MAX, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  }
  ctx->branch_count = branch_count;
  if (branch_count) {
    ctx->branch_nodes = malloc(branch_count * sizeof(*ctx->branch_nodes));
    if (!ctx->branch_nodes)
      return false;
    for (size_t i = 0; i < branch_count; ++i)
      ctx->branch_nodes[i] = HIR_GRAPH_NODE_INVALID;
  }
  return true;
}

static bool lower_resource_protocol(LowerContext *ctx, HIRRegionId root) {
  if (!prepare_resource_maps(ctx)) {
    if (ctx->error && ctx->error->code == HIR_GRAPH_QTT_NATIVE_OK)
      fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                  HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    return false;
  }
  QttResourceBlock *resources = qtt_semantic_ir_resources(ctx->function);
  if (!resources) {
    if (ctx->transition_count || ctx->branch_count)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                         SIZE_MAX, HIR_GRAPH_STATUS_NOT_FOUND);
    return true;
  }
  HIRRegionId region;
  if (!create_child_region(ctx, root, ctx->function_node,
                           HIR_GRAPH_QTT_ROLE_RESOURCE,
                           HIR_GRAPH_QTT_REGION_LEXICAL, &region))
    return false;
  ProtocolState state = {0};
  ControlPath path = {0};
  bool ok = lower_resource_block(ctx, resources, region, &state, &path) &&
            ctx->transition_cursor == ctx->transition_count &&
            ctx->branch_cursor == ctx->branch_count &&
            state.capability_count == 0u && state.loan_count == 0u;
  if (!ok && ctx->error && ctx->error->code == HIR_GRAPH_QTT_NATIVE_OK)
    fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                ctx->transition_cursor, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  free(path.items);
  protocol_state_dispose(&state);
  return ok;
}

static bool record_effect_node(LowerContext *ctx, const QttCoreNode *source,
                               HIRNodeId node) {
  if (!ctx || !source || !ctx->effect_node_map)
    return false;
  for (size_t i = 0; i < ctx->semantic_count; ++i) {
    if (ctx->semantic[i].source != source)
      continue;
    if (ctx->semantic[i].kind != source->kind ||
        ctx->effect_node_map[i] != HIR_GRAPH_NODE_INVALID)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH, i,
                         HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
    ctx->effect_node_map[i] = node;
    return attr_u64(ctx, node, HIR_GRAPH_QTT_ATTR_SEMANTIC_INDEX, i);
  }
  return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, SIZE_MAX,
                     HIR_GRAPH_STATUS_NOT_FOUND);
}

/* ------------------------------------------------------------------------- */
/* Executable effect protocol                                                */
/* ------------------------------------------------------------------------- */

/*
 * Effect rows remain QTT's source-level theory, but capability authority is
 * executable in the HIR graph. A capability id owns exactly one linear, erased
 * EFFECT token.  perform threads that token; control-flow and handlers move
 * the complete token interface through structured regions.  Consequently a
 * malformed lowering cannot duplicate, drop, or merge effect authority
 * without being rejected by the ordinary HIR graph linearity/boundary verifier.
 */
static bool collect_effect_capabilities(const QttCoreNode *node,
                                        EffectState *catalog) {
  if (!node)
    return true;
  switch (node->kind) {
  case QTT_CORE_LITERAL:
  case QTT_CORE_GLOBAL:
  case QTT_CORE_VAR:
  case QTT_CORE_PLACE:
  case QTT_CORE_QUOTE:
    return true;
  case QTT_CORE_LAMBDA:
    /* The lambda body is latent code, not an execution path of this
     * function invocation.  Closure-local effect protocols are a
     * separate lowering boundary rather than authority borrowed here. */
    return true;
  case QTT_CORE_APPLY:
    if (!collect_effect_capabilities(node->apply.callee, catalog))
      return false;
    for (size_t i = 0; i < node->apply.argument_count; ++i)
      if (!collect_effect_capabilities(node->apply.arguments[i], catalog))
        return false;
    return true;
  case QTT_CORE_LET:
    return collect_effect_capabilities(node->let.value, catalog) &&
           collect_effect_capabilities(node->let.body, catalog);
  case QTT_CORE_IF:
    return collect_effect_capabilities(node->conditional.condition, catalog) &&
           collect_effect_capabilities(node->conditional.then_branch,
                                       catalog) &&
           collect_effect_capabilities(node->conditional.else_branch, catalog);
  case QTT_CORE_SEQUENCE:
    for (size_t i = 0; i < node->sequence.count; ++i)
      if (!collect_effect_capabilities(node->sequence.items[i], catalog))
        return false;
    return true;
  case QTT_CORE_WRITE:
    return collect_effect_capabilities(node->write.value, catalog);
  case QTT_CORE_BORROW:
    return collect_effect_capabilities(node->borrow.body, catalog);
  case QTT_CORE_PERFORM:
    if (node->perform.capability_id == 0u ||
        !effect_state_add(
            catalog, node->perform.capability_id,
            (ValueRef){HIR_GRAPH_PORT_INVALID,
                       protocol_type(HIR_GRAPH_PORT_EFFECT,
                                     node->perform.capability_id)}))
      return false;
    return collect_effect_capabilities(node->perform.argument, catalog);
  case QTT_CORE_HANDLE:
    if (node->handle.capability_id == 0u ||
        !effect_state_add(
            catalog, node->handle.capability_id,
            (ValueRef){HIR_GRAPH_PORT_INVALID,
                       protocol_type(HIR_GRAPH_PORT_EFFECT,
                                     node->handle.capability_id)}))
      return false;
    return collect_effect_capabilities(node->handle.computation, catalog) &&
           collect_effect_capabilities(node->handle.clause, catalog);
  }
  return false;
}

static bool effect_state_types(const EffectState *state,
                               HIRPortType **out_types) {
  if (!state || !out_types)
    return false;
  *out_types = NULL;
  if (!state->count)
    return true;
  HIRPortType *types = malloc(state->count * sizeof(*types));
  if (!types)
    return false;
  for (size_t i = 0; i < state->count; ++i)
    types[i] = state->items[i].token.type;
  *out_types = types;
  return true;
}

static bool bind_effect_child_inputs(LowerContext *ctx, HIRNodeId owner,
                                     HIRRegionId child, HIRRoleId role,
                                     EffectState *state) {
  if (!ctx || !state)
    return false;
  for (uint32_t i = 0; i < (uint32_t)state->count; ++i) {
    HIRPortId parent_port, child_port;
    HIRBoundaryBindingId binding;
    HIRPortType type = state->items[i].token.type;
    if (!node_port(ctx, owner, 0u, i, &parent_port))
      return false;
    HIRStatus st =
        hir_builder_add_region_import(ctx->builder, child, &type, &child_port);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_IMPORT,
                                            owner, child, role, parent_port,
                                            child_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
    state->items[i].token = (ValueRef){child_port, type};
  }
  return true;
}

static bool export_effect_child_state(LowerContext *ctx, HIRNodeId owner,
                                      HIRRegionId child, HIRRoleId role,
                                      const EffectState *state) {
  if (!ctx || !state)
    return false;
  HIRExitId exit_id;
  HIRStatus st = hir_builder_add_exit(ctx->builder, child,
                                      HIR_GRAPH_QTT_ROLE_NORMAL_EXIT, &exit_id);
  if (st != HIR_GRAPH_STATUS_OK)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
  for (uint32_t i = 0; i < (uint32_t)state->count; ++i) {
    HIRPortId parent_port, exit_port;
    HIREdgeId edge;
    HIRBoundaryBindingId binding;
    const ValueRef token = state->items[i].token;
    if (!node_port(ctx, owner, 1u, i, &parent_port))
      return false;
    st = hir_builder_add_exit_port(ctx->builder, exit_id, &token.type,
                                   &exit_port);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_edge(ctx->builder, child, token.port, &exit_port, 1u,
                                HIR_GRAPH_QTT_ROLE_PROTOCOL_EDGE, &edge);
    if (st == HIR_GRAPH_STATUS_OK)
      st = hir_builder_add_boundary_binding(ctx->builder, HIR_GRAPH_BIND_EXPORT,
                                            owner, child, role, parent_port,
                                            exit_port, &binding);
    if (st != HIR_GRAPH_STATUS_OK)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
  }
  return true;
}

static bool set_effect_parent_outputs(LowerContext *ctx, HIRNodeId owner,
                                      EffectState *state) {
  for (uint32_t i = 0; i < (uint32_t)state->count; ++i) {
    HIRPortId port;
    if (!node_port(ctx, owner, 1u, i, &port))
      return false;
    state->items[i].token.port = port;
  }
  return true;
}

static bool connect_effect_boundary_inputs(LowerContext *ctx,
                                           HIRRegionId region, HIRNodeId owner,
                                           const EffectState *state) {
  for (uint32_t i = 0; i < (uint32_t)state->count; ++i) {
    HIRPortId port;
    if (!node_port(ctx, owner, 0u, i, &port) ||
        !connect_protocol(ctx, region, state->items[i].token, port))
      return false;
  }
  return true;
}

static bool lower_effect_expr(LowerContext *ctx, const QttCoreNode *node,
                              HIRRegionId region, EffectState *state);

static bool lower_effect_branch(LowerContext *ctx, const QttCoreNode *node,
                                HIRRegionId region, EffectState *state) {
  HIRPortType *types = NULL;
  if (!effect_state_types(state, &types))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  HIRNodePortGroup groups[] = {
      {types, state->count},
      {types, state->count},
  };
  HIRNodeId branch;
  if (!add_node_instance(ctx, region, ctx->schemas.effect_branch, groups, 2u,
                         SIZE_MAX, &branch) ||
      !record_effect_node(ctx, node, branch) ||
      !connect_effect_boundary_inputs(ctx, region, branch, state)) {
    free(types);
    return false;
  }

  const QttCoreNode *arms[2] = {
      node->conditional.then_branch,
      node->conditional.else_branch,
  };
  const HIRRoleId roles[2] = {HIR_GRAPH_QTT_ROLE_THEN, HIR_GRAPH_QTT_ROLE_ELSE};
  EffectState lowered[2] = {{0}, {0}};
  bool ok = true;
  for (unsigned arm = 0; arm < 2u && ok; ++arm) {
    HIRRegionId child;
    if (!effect_state_clone(state, &lowered[arm])) {
      ok = fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
      break;
    }
    ok = create_child_region(ctx, region, branch, roles[arm],
                             HIR_GRAPH_QTT_REGION_BRANCH, &child) &&
         bind_effect_child_inputs(ctx, branch, child, roles[arm],
                                  &lowered[arm]) &&
         lower_effect_expr(ctx, arms[arm], child, &lowered[arm]) &&
         effect_state_same_shape(state, &lowered[arm]) &&
         export_effect_child_state(ctx, branch, child, roles[arm],
                                   &lowered[arm]);
    if (!ok && ctx->error && ctx->error->code == HIR_GRAPH_QTT_NATIVE_OK)
      fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH, SIZE_MAX,
                  HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  }
  if (ok && !effect_state_same_shape(&lowered[0], &lowered[1]))
    ok = fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                     SIZE_MAX, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  if (ok)
    ok = set_effect_parent_outputs(ctx, branch, state);
  effect_state_dispose(&lowered[0]);
  effect_state_dispose(&lowered[1]);
  free(types);
  return ok;
}

static bool add_resumption_scope(LowerContext *ctx, const QttCoreNode *handle,
                                 HIRRegionId clause_region) {
  QttCoreEffectRuntimePolicy policy = qtt_core_effect_runtime_policy(handle);
  if (policy == QTT_CORE_EFFECT_RUNTIME_ABORTIVE_DIRECT)
    return handle->handle.resumption_class == QTT_CORE_RESUMPTION_ABORTIVE;
  if (policy != QTT_CORE_EFFECT_RUNTIME_ONE_SHOT_LINEAR ||
      handle->handle.resumption_class != QTT_CORE_RESUMPTION_ONE_SHOT)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                       SIZE_MAX, HIR_GRAPH_STATUS_UNSUPPORTED);

  HIRPortType type =
      resumption_type(handle->handle.capability_id, HIR_GRAPH_MULT_LINEAR);
  HIRNodePortGroup source_groups[] = {{&type, 1u}};
  HIRNodePortGroup end_groups[] = {{&type, 1u}};
  HIRNodeId source, end;
  HIRPortId source_port, end_port;
  if (!add_node_instance(ctx, clause_region, ctx->schemas.resumption_contract,
                         source_groups, 1u, SIZE_MAX, &source) ||
      !node_port(ctx, source, 0u, 0u, &source_port) ||
      !attr_u32(ctx, source, HIR_GRAPH_QTT_ATTR_RESUMPTION_CLASS,
                (uint32_t)handle->handle.resumption_class) ||
      !attr_u32(ctx, source, HIR_GRAPH_QTT_ATTR_EFFECT_RUNTIME_POLICY,
                (uint32_t)policy) ||
      !attr_u64(ctx, source, HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY,
                handle->handle.capability_id) ||
      !add_node_instance(ctx, clause_region, ctx->schemas.resumption_end,
                         end_groups, 1u, SIZE_MAX, &end) ||
      !node_port(ctx, end, 0u, 0u, &end_port) ||
      !connect_protocol(ctx, clause_region, (ValueRef){source_port, type},
                        end_port))
    return false;
  return true;
}

static bool lower_effect_handle(LowerContext *ctx, const QttCoreNode *node,
                                HIRRegionId region, EffectState *state) {
  if (!node->handle.deep || !node->handle.selected_operation ||
      node->handle.selected_operation->kind != QTT_CORE_PERFORM ||
      node->handle.capability_id == 0u ||
      node->handle.selected_operation->perform.capability_id !=
          node->handle.capability_id ||
      effect_state_find(state, node->handle.capability_id) < 0)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                       SIZE_MAX, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);

  QttCoreEffectRuntimePolicy policy = qtt_core_effect_runtime_policy(node);
  if (policy != QTT_CORE_EFFECT_RUNTIME_ABORTIVE_DIRECT &&
      policy != QTT_CORE_EFFECT_RUNTIME_ONE_SHOT_LINEAR)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                       SIZE_MAX, HIR_GRAPH_STATUS_UNSUPPORTED);

  HIRPortType *types = NULL;
  if (!effect_state_types(state, &types))
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  HIRNodePortGroup groups[] = {
      {types, state->count},
      {types, state->count},
  };
  HIRNodeId handler;
  if (!add_node_instance(ctx, region, ctx->schemas.effect_handle, groups, 2u,
                         SIZE_MAX, &handler) ||
      !record_effect_node(ctx, node, handler) ||
      !attr_u64(ctx, handler, HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY,
                node->handle.capability_id) ||
      !attr_u64(ctx, handler, HIR_GRAPH_QTT_ATTR_EFFECT_CONSTRUCTOR,
                node->handle.selected_operation->perform.constructor_id) ||
      !attr_u32(ctx, handler, HIR_GRAPH_QTT_ATTR_RESUMPTION_CLASS,
                (uint32_t)node->handle.resumption_class) ||
      !attr_u32(ctx, handler, HIR_GRAPH_QTT_ATTR_EFFECT_RUNTIME_POLICY,
                (uint32_t)policy) ||
      !connect_effect_boundary_inputs(ctx, region, handler, state)) {
    free(types);
    return false;
  }

  const QttCoreNode *children[2] = {
      node->handle.computation,
      node->handle.clause,
  };
  const HIRRoleId roles[2] = {
      HIR_GRAPH_QTT_ROLE_COMPUTATION,
      HIR_GRAPH_QTT_ROLE_CLAUSE,
  };
  EffectState lowered[2] = {{0}, {0}};
  bool ok = true;
  for (unsigned arm = 0; arm < 2u && ok; ++arm) {
    HIRRegionId child;
    if (!effect_state_clone(state, &lowered[arm])) {
      ok = fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
      break;
    }
    ok = create_child_region(ctx, region, handler, roles[arm],
                             HIR_GRAPH_QTT_REGION_HANDLER, &child) &&
         bind_effect_child_inputs(ctx, handler, child, roles[arm],
                                  &lowered[arm]);
    if (ok && arm == 1u)
      ok = add_resumption_scope(ctx, node, child);
    if (ok)
      ok = lower_effect_expr(ctx, children[arm], child, &lowered[arm]) &&
           effect_state_same_shape(state, &lowered[arm]) &&
           export_effect_child_state(ctx, handler, child, roles[arm],
                                     &lowered[arm]);
    if (!ok && ctx->error && ctx->error->code == HIR_GRAPH_QTT_NATIVE_OK)
      fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH, SIZE_MAX,
                  HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  }
  if (ok && !effect_state_same_shape(&lowered[0], &lowered[1]))
    ok = fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                     SIZE_MAX, HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
  if (ok)
    ok = set_effect_parent_outputs(ctx, handler, state);
  effect_state_dispose(&lowered[0]);
  effect_state_dispose(&lowered[1]);
  free(types);
  return ok;
}

static bool lower_effect_perform(LowerContext *ctx, const QttCoreNode *node,
                                 HIRRegionId region, EffectState *state) {
  if (!lower_effect_expr(ctx, node->perform.argument, region, state))
    return false;
  ptrdiff_t found = effect_state_find(state, node->perform.capability_id);
  if (found < 0)
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                       SIZE_MAX, HIR_GRAPH_STATUS_NOT_FOUND);
  EffectToken *effect = &state->items[(size_t)found];
  HIRPortType type = effect->token.type;
  HIRNodePortGroup groups[] = {{&type, 1u}, {&type, 1u}};
  HIRNodeId perform;
  HIRPortId input, output;
  if (!add_node_instance(ctx, region, ctx->schemas.effect_perform, groups, 2u,
                         SIZE_MAX, &perform) ||
      !record_effect_node(ctx, node, perform) ||
      !node_port(ctx, perform, 0u, 0u, &input) ||
      !node_port(ctx, perform, 1u, 0u, &output) ||
      !attr_u64(ctx, perform, HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY,
                node->perform.capability_id) ||
      !attr_u64(ctx, perform, HIR_GRAPH_QTT_ATTR_EFFECT_CONSTRUCTOR,
                node->perform.constructor_id) ||
      !connect_protocol(ctx, region, effect->token, input))
    return false;
  effect->token = (ValueRef){output, type};
  return true;
}

static bool lower_effect_expr(LowerContext *ctx, const QttCoreNode *node,
                              HIRRegionId region, EffectState *state) {
  if (!node)
    return true;
  switch (node->kind) {
  case QTT_CORE_LITERAL:
  case QTT_CORE_GLOBAL:
  case QTT_CORE_VAR:
  case QTT_CORE_PLACE:
  case QTT_CORE_QUOTE:
  case QTT_CORE_LAMBDA:
    return true;
  case QTT_CORE_APPLY:
    if (!lower_effect_expr(ctx, node->apply.callee, region, state))
      return false;
    for (size_t i = 0; i < node->apply.argument_count; ++i)
      if (!lower_effect_expr(ctx, node->apply.arguments[i], region, state))
        return false;
    return true;
  case QTT_CORE_LET:
    return lower_effect_expr(ctx, node->let.value, region, state) &&
           lower_effect_expr(ctx, node->let.body, region, state);
  case QTT_CORE_IF:
    return lower_effect_expr(ctx, node->conditional.condition, region, state) &&
           lower_effect_branch(ctx, node, region, state);
  case QTT_CORE_SEQUENCE:
    for (size_t i = 0; i < node->sequence.count; ++i)
      if (!lower_effect_expr(ctx, node->sequence.items[i], region, state))
        return false;
    return true;
  case QTT_CORE_WRITE:
    return lower_effect_expr(ctx, node->write.value, region, state);
  case QTT_CORE_BORROW:
    return lower_effect_expr(ctx, node->borrow.body, region, state);
  case QTT_CORE_PERFORM:
    return lower_effect_perform(ctx, node, region, state);
  case QTT_CORE_HANDLE:
    return lower_effect_handle(ctx, node, region, state);
  }
  return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
                     SIZE_MAX, HIR_GRAPH_STATUS_UNSUPPORTED);
}

static bool lower_effect_protocol(LowerContext *ctx, HIRRegionId root) {
  EffectState state = {0};
  if (!collect_effect_capabilities(ctx->source, &state)) {
    effect_state_dispose(&state);
    if (ctx->error && ctx->error->code == HIR_GRAPH_QTT_NATIVE_OK)
      fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                  HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    return false;
  }
  if (!state.count) {
    effect_state_dispose(&state);
    return true;
  }

  HIRRegionId region;
  if (!create_child_region(ctx, root, ctx->function_node,
                           HIR_GRAPH_QTT_ROLE_EFFECT,
                           HIR_GRAPH_QTT_REGION_HANDLER, &region)) {
    effect_state_dispose(&state);
    return false;
  }

  for (size_t i = 0; i < state.count; ++i) {
    HIRPortType type =
        protocol_type(HIR_GRAPH_PORT_EFFECT, state.items[i].capability_id);
    HIRNodePortGroup groups[] = {{&type, 1u}};
    HIRNodeId seed;
    HIRPortId output;
    if (!add_node_instance(ctx, region, ctx->schemas.effect_seed, groups, 1u,
                           SIZE_MAX, &seed) ||
        !node_port(ctx, seed, 0u, 0u, &output) ||
        !attr_u64(ctx, seed, HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY,
                  state.items[i].capability_id)) {
      effect_state_dispose(&state);
      return false;
    }
    state.items[i].token = (ValueRef){output, type};
  }

  if (!lower_effect_expr(ctx, ctx->source, region, &state)) {
    effect_state_dispose(&state);
    return false;
  }

  HIRPortType *types = NULL;
  if (!effect_state_types(&state, &types)) {
    effect_state_dispose(&state);
    return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                       HIR_GRAPH_STATUS_OUT_OF_MEMORY);
  }
  HIRNodePortGroup groups[] = {{types, state.count}};
  HIRNodeId finish;
  bool ok = add_node_instance(ctx, region, ctx->schemas.effect_finish, groups,
                              1u, SIZE_MAX, &finish);
  for (uint32_t i = 0; ok && i < (uint32_t)state.count; ++i) {
    HIRPortId input;
    ok = node_port(ctx, finish, 0u, i, &input) &&
         connect_protocol(ctx, region, state.items[i].token, input);
  }
  free(types);
  effect_state_dispose(&state);
  return ok;
}

static bool proof_control_path(ProofBuffer *buffer,
                               const QttControlPathStep *path, size_t count) {
  if (!proof_size(buffer, count))
    return false;
  for (size_t i = 0; i < count; ++i)
    if (!proof_size(buffer, path[i].branch_ordinal) ||
        !proof_u8(buffer, path[i].else_arm ? 1u : 0u))
      return false;
  return true;
}

static bool proof_var(ProofBuffer *buffer, QttCoreVar var) {
  return proof_u64(buffer, var.module_id) && proof_u64(buffer, var.binder_id);
}

static bool proof_place(ProofBuffer *buffer, QttPlace place) {
  if (!proof_var(buffer, place.root) ||
      !proof_u64(buffer, place.projection_id) ||
      !proof_u8(buffer, place.projection_depth))
    return false;
  for (uint8_t i = 0; i < place.projection_depth; ++i)
    if (!proof_u32(buffer, place.projection_path[i]))
      return false;
  return true;
}

static bool import_grade_proofs(LowerContext *ctx) {
  size_t count = qtt_semantic_ir_evidence_count(ctx->function);
  QttSemanticGradeEvidence *items = qtt_semantic_ir_evidence(ctx->function);
  for (size_t i = 0; i < count; ++i) {
    QttSemanticGradeEvidence *e = &items[i];
    if (e->node_index >= ctx->semantic_count)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH,
                         e->node_index, HIR_GRAPH_STATUS_RANGE);
    QttQuantity solved = {0};
    bool has_solution = qtt_semantic_ir_solved_usage_for(
        ctx->function, (QttCoreVar){e->module_id, e->binder_id}, &solved);
    ProofBuffer b = {0};
    bool ok = proof_u32(&b, 1u) && proof_size(&b, e->node_index) &&
              proof_u64(&b, e->module_id) && proof_u64(&b, e->binder_id) &&
              proof_u32(&b, (uint32_t)e->role) &&
              proof_u8(&b, has_solution ? 1u : 0u) &&
              (!has_solution || (proof_u64(&b, solved.finite) &&
                                 proof_u8(&b, solved.is_omega ? 1u : 0u)));
    if (ok)
      ok = attach_proof(ctx, ctx->node_map[e->node_index],
                        HIR_GRAPH_QTT_PROOF_GRADE, &b);
    proof_free(&b);
    if (!ok)
      return evidence_failure(ctx, e->node_index);
  }
  return true;
}

static bool import_destructor_proofs(LowerContext *ctx) {
  size_t count = qtt_semantic_ir_destructor_count(ctx->function);
  QttSemanticDestructorEvidence *items =
      qtt_semantic_ir_destructors(ctx->function);
  for (size_t i = 0; i < count; ++i) {
    QttSemanticDestructorEvidence *e = &items[i];
    ProofBuffer b = {0};
    bool ok = proof_u32(&b, 1u) && proof_var(&b, e->var) &&
              proof_u64(&b, e->type_id.value) &&
              proof_u8(&b, e->descriptor ? 1u : 0u);
    if (ok && e->descriptor)
      ok = proof_u64(&b, e->descriptor->id.type_fingerprint) &&
           proof_u64(&b, e->descriptor->id.plan_fingerprint);
    if (ok)
      ok = proof_u8(&b, e->mask ? 1u : 0u);
    if (ok && e->mask) {
      ok = proof_u64(&b, e->mask->destructor.type_fingerprint) &&
           proof_u64(&b, e->mask->destructor.plan_fingerprint) &&
           proof_place(&b, e->mask->root) &&
           proof_size(&b, e->mask->evacuated_count);
      for (size_t j = 0; ok && j < e->mask->evacuated_count; ++j)
        ok = proof_place(&b, e->mask->evacuated[j]);
      if (ok)
        ok = proof_u64(&b, e->mask->certificate_fingerprint);
    }
    if (ok)
      ok = attach_proof(ctx, ctx->function_node, HIR_GRAPH_QTT_PROOF_DESTRUCTOR,
                        &b);
    proof_free(&b);
    if (!ok)
      return evidence_failure(ctx, SIZE_MAX);
  }
  return true;
}

static bool import_transition_proofs(LowerContext *ctx) {
  size_t count = qtt_semantic_ir_transition_count(ctx->function);
  QttSemanticCapabilityTransition *items =
      qtt_semantic_ir_transitions(ctx->function);
  for (size_t i = 0; i < count; ++i) {
    QttSemanticCapabilityTransition *e = &items[i];
    ProofBuffer b = {0};
    bool ok = proof_u32(&b, 1u) && proof_size(&b, e->ordinal) &&
              proof_u32(&b, (uint32_t)e->kind) && proof_var(&b, e->var) &&
              proof_var(&b, e->target) && proof_place(&b, e->place) &&
              proof_u32(&b, (uint32_t)e->representation) &&
              proof_u32(&b, (uint32_t)e->loan_kind) &&
              proof_u32(&b, (uint32_t)e->before) &&
              proof_u32(&b, (uint32_t)e->after) &&
              proof_u32(&b, (uint32_t)e->target_after) &&
              proof_control_path(&b, e->control_path, e->control_path_count);
    if (ok) {
      if (e->ordinal >= ctx->transition_count || !ctx->transition_nodes ||
          ctx->transition_nodes[e->ordinal] == HIR_GRAPH_NODE_INVALID)
        ok = fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                         e->ordinal, HIR_GRAPH_STATUS_NOT_FOUND);
      else
        ok = attach_proof(ctx, ctx->transition_nodes[e->ordinal],
                          HIR_GRAPH_QTT_PROOF_TRANSITION, &b);
    }
    proof_free(&b);
    if (!ok)
      return evidence_failure(ctx, SIZE_MAX);
  }
  return true;
}

static bool import_branch_edge_proofs(LowerContext *ctx) {
  size_t count = qtt_semantic_ir_edge_count(ctx->function);
  QttSemanticCapabilityEdge *items = qtt_semantic_ir_edges(ctx->function);
  for (size_t i = 0; i < count; ++i) {
    QttSemanticCapabilityEdge *e = &items[i];
    ProofBuffer b = {0};
    bool ok = proof_u32(&b, 1u) && proof_size(&b, e->branch_ordinal) &&
              proof_u32(&b, (uint32_t)e->arm) &&
              proof_size(&b, e->transition_offset) &&
              proof_size(&b, e->transition_count) &&
              proof_size(&b, e->entry_live_count) &&
              proof_size(&b, e->exit_live_count) &&
              proof_u64(&b, e->entry_context_fingerprint) &&
              proof_u64(&b, e->exit_context_fingerprint);
    if (ok) {
      if (e->branch_ordinal >= ctx->branch_count || !ctx->branch_nodes ||
          ctx->branch_nodes[e->branch_ordinal] == HIR_GRAPH_NODE_INVALID)
        ok = fail_native(ctx, HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
                         SIZE_MAX, HIR_GRAPH_STATUS_NOT_FOUND);
      else
        ok = attach_proof(ctx, ctx->branch_nodes[e->branch_ordinal],
                          HIR_GRAPH_QTT_PROOF_BRANCH_EDGE, &b);
    }
    proof_free(&b);
    if (!ok)
      return evidence_failure(ctx, SIZE_MAX);
  }
  return true;
}

static bool import_call_proofs(LowerContext *ctx) {
  size_t count = qtt_semantic_ir_call_count(ctx->function);
  QttSemanticCallEvidence *items = qtt_semantic_ir_calls(ctx->function);
  for (size_t i = 0; i < count; ++i) {
    QttSemanticCallEvidence *e = &items[i];
    if (e->node_index >= ctx->semantic_count)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH,
                         e->node_index, HIR_GRAPH_STATUS_RANGE);
    ProofBuffer b = {0};
    bool ok = proof_u32(&b, 1u) && proof_size(&b, e->node_index) &&
              proof_size(&b, e->call_ordinal) &&
              proof_u64(&b, e->callable.module_id) &&
              proof_u64(&b, e->callable.name_hash) &&
              proof_u64(&b, e->contract_fingerprint) &&
              proof_size(&b, e->argument_count);
    for (size_t a = 0; ok && a < e->argument_count; ++a) {
      ok = proof_u32(&b, (uint32_t)e->argument_transfers[a]) &&
           proof_u32(&b, (uint32_t)e->argument_representations[a]) &&
           proof_u64(&b, e->argument_type_ids[a].value) &&
           proof_u64(&b, e->argument_nominal_authorities[a].domain) &&
           proof_u64(&b, e->argument_nominal_authorities[a].identity) &&
           proof_var(&b, e->source_vars[a]);
    }
    if (ok) {
      ok = proof_u32(&b, (uint32_t)e->result.mode) &&
           proof_u32(&b, (uint32_t)e->result.origin) &&
           proof_u64(&b, e->result.type_id.value) &&
           proof_u32(&b, (uint32_t)e->result.representation) &&
           proof_u64(&b, e->result.nominal_authority.domain) &&
           proof_u64(&b, e->result.nominal_authority.identity) &&
           proof_var(&b, e->result_resource) &&
           proof_control_path(&b, e->control_path, e->control_path_count);
    }
    if (ok)
      ok = attach_proof(ctx, ctx->node_map[e->node_index],
                        HIR_GRAPH_QTT_PROOF_CALL, &b);
    proof_free(&b);
    if (!ok)
      return evidence_failure(ctx, e->node_index);
  }
  return true;
}

static bool import_closure_proofs(LowerContext *ctx) {
  size_t count = qtt_semantic_ir_closure_field_count(ctx->function);
  QttSemanticClosureFieldEvidence *items =
      qtt_semantic_ir_closure_fields(ctx->function);
  for (size_t i = 0; i < count; ++i) {
    QttSemanticClosureFieldEvidence *e = &items[i];
    if (e->node_index >= ctx->semantic_count)
      return fail_native(ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH,
                         e->node_index, HIR_GRAPH_STATUS_RANGE);
    ProofBuffer b = {0};
    bool ok = proof_u32(&b, 1u) && proof_size(&b, e->node_index) &&
              proof_u64(&b, e->closure_id) && proof_size(&b, e->ordinal) &&
              proof_var(&b, e->source) && proof_u64(&b, e->type_id.value) &&
              proof_u32(&b, (uint32_t)e->representation) &&
              proof_u32(&b, (uint32_t)e->storage) &&
              proof_u32(&b, (uint32_t)e->exit) &&
              proof_u8(&b, e->descriptor ? 1u : 0u);
    if (ok && e->descriptor)
      ok = proof_u64(&b, e->descriptor->id.type_fingerprint) &&
           proof_u64(&b, e->descriptor->id.plan_fingerprint);
    if (ok)
      ok = attach_proof(ctx, ctx->node_map[e->node_index],
                        HIR_GRAPH_QTT_PROOF_CLOSURE, &b);
    proof_free(&b);
    if (!ok)
      return evidence_failure(ctx, e->node_index);
  }
  return true;
}

static bool import_effect_root_proof(LowerContext *ctx) {
  const QttSemanticEffectJudgment *e =
      qtt_semantic_ir_effect_judgment(ctx->function);
  if (!e || !e->present)
    return true;
  ProofBuffer b = {0};
  bool ok = proof_u32(&b, 1u) && proof_u64(&b, e->authority_fingerprint) &&
            proof_u64(&b, e->row_fingerprint) &&
            proof_u64(&b, e->constraint_fingerprint) &&
            proof_size(&b, e->constraint_count) &&
            proof_u32(&b, (uint32_t)e->constraint_result);
  if (ok)
    ok = attach_proof(ctx, ctx->function_node, HIR_GRAPH_QTT_PROOF_EFFECT_ROOT,
                      &b);
  proof_free(&b);
  return ok || evidence_failure(ctx, SIZE_MAX);
}

static bool import_all_evidence(LowerContext *ctx) {
  return import_grade_proofs(ctx) && import_destructor_proofs(ctx) &&
         import_transition_proofs(ctx) && import_branch_edge_proofs(ctx) &&
         import_call_proofs(ctx) && import_closure_proofs(ctx) &&
         import_effect_root_proof(ctx);
}

static void lower_context_dispose(LowerContext *ctx) {
  if (!ctx)
    return;
  free(ctx->env.items);
  free(ctx->var_types.items);
  free(ctx->effect_node_map);
  free(ctx->authorities.items);
  free(ctx->transition_nodes);
  free(ctx->branch_nodes);
}

bool hir_qtt_native_lower(QttSemanticFunction *function,
                          HIRQttNativeArtifact **out_artifact,
                          HIRQttNativeError *error) {
  clear_error(error);
  if (out_artifact)
    *out_artifact = NULL;
  if (!function || !out_artifact) {
    if (error)
      error->code = HIR_GRAPH_QTT_NATIVE_INVALID_ARGUMENT;
    return false;
  }
  const QttCoreNode *source = qtt_semantic_ir_source(function);
  if (!source) {
    if (error)
      error->code = HIR_GRAPH_QTT_NATIVE_INVALID_ARGUMENT;
    return false;
  }
  QttSemanticIrValidation qtt_validation =
      qtt_semantic_ir_verify(function, source);
  if (qtt_validation != QTT_SEMANTIC_IR_VALID) {
    if (error) {
      error->code = HIR_GRAPH_QTT_NATIVE_QTT_REJECTED;
      error->qtt_validation = (uint32_t)qtt_validation;
    }
    return false;
  }

  LowerContext ctx;
  memset(&ctx, 0, sizeof(ctx));
  ctx.function = function;
  ctx.source = source;
  ctx.semantic_count = qtt_semantic_ir_node_count(function);
  ctx.semantic = qtt_semantic_ir_nodes(function);
  ctx.error = error;
  ctx.registry = hir_schema_registry_create();
  if (!ctx.registry) {
    if (error)
      error->code = HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE;
    return false;
  }
  if (!build_qtt_dialect(&ctx))
    goto fail;
  ctx.builder = hir_builder_create(ctx.registry);
  if (!ctx.builder) {
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    goto fail;
  }
  if (ctx.semantic_count) {
    ctx.node_map = malloc(ctx.semantic_count * sizeof(*ctx.node_map));
    ctx.effect_node_map =
        malloc(ctx.semantic_count * sizeof(*ctx.effect_node_map));
    if (!ctx.node_map || !ctx.effect_node_map) {
      fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                  HIR_GRAPH_STATUS_OUT_OF_MEMORY);
      goto fail;
    }
    for (size_t i = 0; i < ctx.semantic_count; ++i) {
      ctx.node_map[i] = HIR_GRAPH_NODE_INVALID;
      ctx.effect_node_map[i] = HIR_GRAPH_NODE_INVALID;
    }
  }
  for (size_t i = 0; i < ctx.semantic_count; ++i) {
    if (ctx.semantic[i].kind == QTT_CORE_VAR &&
        !var_types_add(&ctx.var_types, ctx.semantic[i].var,
                       ctx.semantic[i].type_id.value)) {
      fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, i,
                  HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
      goto fail;
    }
  }

  HIRRegionId root;
  HIRRegionDesc root_desc = {
      .kind = HIR_GRAPH_QTT_REGION_ROOT,
      .parent = HIR_GRAPH_REGION_INVALID,
      .owner_node = HIR_GRAPH_NODE_INVALID,
      .owner_role = 0u,
  };
  HIRStatus st = hir_builder_add_region(ctx.builder, &root_desc, &root);
  if (st != HIR_GRAPH_STATUS_OK) {
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
    goto fail;
  }
  st = hir_builder_add_node(ctx.builder, root, ctx.schemas.function,
                            &ctx.function_node);
  if (st != HIR_GRAPH_STATUS_OK) {
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
    goto fail;
  }
  if (!attr_u64(&ctx, ctx.function_node, HIR_GRAPH_QTT_ATTR_MODULE_ID,
                qtt_semantic_ir_module_id(function)))
    goto fail;

  ValueRef result;
  if (!lower_expr(&ctx, source, root, &result))
    goto fail;
  if (ctx.semantic_cursor != ctx.semantic_count) {
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH, ctx.semantic_cursor,
                HIR_GRAPH_STATUS_SCHEMA_MISMATCH);
    goto fail;
  }
  HIRExitId root_exit;
  HIRPortId root_exit_port;
  HIREdgeId root_edge;
  st = hir_builder_add_exit(ctx.builder, root, HIR_GRAPH_QTT_ROLE_NORMAL_EXIT,
                            &root_exit);
  if (st == HIR_GRAPH_STATUS_OK)
    st = hir_builder_add_exit_port(ctx.builder, root_exit, &result.type,
                                   &root_exit_port);
  if (st == HIR_GRAPH_STATUS_OK)
    st = hir_builder_add_edge(ctx.builder, root, result.port, &root_exit_port,
                              1u, HIR_GRAPH_QTT_ROLE_VALUE_EDGE, &root_edge);
  if (st != HIR_GRAPH_STATUS_OK) {
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
    goto fail;
  }
  if (!lower_resource_protocol(&ctx, root))
    goto fail;
  if (!lower_effect_protocol(&ctx, root))
    goto fail;
  if (!import_all_evidence(&ctx))
    goto fail;

  HIRGraph *graph = NULL;
  st = hir_builder_seal(ctx.builder, &graph);
  if (st != HIR_GRAPH_STATUS_OK) {
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE, SIZE_MAX, st);
    goto fail;
  }
  HIRVerifyError verify_error;
  if (!hir_verify(graph, ctx.registry, &verify_error)) {
    hir_graph_destroy(graph);
    if (error) {
      error->code = HIR_GRAPH_QTT_NATIVE_VERIFY_FAILURE;
      error->verify_error = verify_error;
    }
    goto fail;
  }

  HIRQttNativeArtifact candidate = {
      .registry = ctx.registry,
      .graph = graph,
      .function_node = ctx.function_node,
      .semantic_nodes = ctx.node_map,
      .semantic_node_count = ctx.semantic_count,
      .effect_nodes = ctx.effect_node_map,
      .effect_node_count = ctx.semantic_count,
      .transition_nodes = ctx.transition_nodes,
      .transition_node_count = ctx.transition_count,
      .branch_nodes = ctx.branch_nodes,
      .branch_node_count = ctx.branch_count,
      .authorities = ctx.authorities.items,
      .authority_count = ctx.authorities.count,
  };
  HIRQttNativeError dialect_error;
  if (!hir_qtt_native_verify_artifact(&candidate, &dialect_error)) {
    hir_graph_destroy(graph);
    if (error)
      *error = dialect_error;
    goto fail;
  }

  HIRQttNativeArtifact *artifact = calloc(1u, sizeof(*artifact));
  if (!artifact) {
    hir_graph_destroy(graph);
    fail_native(&ctx, HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE, SIZE_MAX,
                HIR_GRAPH_STATUS_OUT_OF_MEMORY);
    goto fail;
  }
  artifact->registry = ctx.registry;
  artifact->graph = graph;
  artifact->function_node = ctx.function_node;
  artifact->semantic_nodes = ctx.node_map;
  artifact->semantic_node_count = ctx.semantic_count;
  artifact->effect_nodes = ctx.effect_node_map;
  artifact->effect_node_count = ctx.semantic_count;
  artifact->transition_nodes = ctx.transition_nodes;
  artifact->transition_node_count = ctx.transition_count;
  artifact->branch_nodes = ctx.branch_nodes;
  artifact->branch_node_count = ctx.branch_count;
  artifact->authorities = ctx.authorities.items;
  artifact->authority_count = ctx.authorities.count;
  ctx.registry = NULL;
  ctx.node_map = NULL;
  ctx.effect_node_map = NULL;
  ctx.transition_nodes = NULL;
  ctx.branch_nodes = NULL;
  ctx.authorities.items = NULL;
  ctx.authorities.count = 0u;
  ctx.authorities.capacity = 0u;
  hir_builder_destroy(ctx.builder);
  ctx.builder = NULL;
  lower_context_dispose(&ctx);
  *out_artifact = artifact;
  return true;

fail:
  hir_builder_destroy(ctx.builder);
  hir_schema_registry_destroy(ctx.registry);
  free(ctx.node_map);
  lower_context_dispose(&ctx);
  return false;
}

static bool graph_attr_find(const HIRGraph *graph, HIRNodeId node, uint64_t key,
                            HIRAttributeDesc *out_attr) {
  if (!graph || !out_attr)
    return false;
  bool found = false;
  HIRAttributeDesc match = {0};
  for (HIRAttributeId i = 0;
       i < (HIRAttributeId)hir_graph_attribute_count(graph); ++i) {
    HIRAttributeDesc attr;
    if (hir_graph_attribute(graph, i, &attr) != HIR_GRAPH_STATUS_OK)
      return false;
    if (attr.node != node || attr.key != key)
      continue;
    /* Dialect attributes are single-valued. Duplicate keys are ambiguous
     * even if their byte payload happens to be identical. */
    if (found)
      return false;
    match = attr;
    found = true;
  }
  if (!found)
    return false;
  *out_attr = match;
  return true;
}

static bool graph_attr_u64(const HIRGraph *graph, HIRNodeId node, uint64_t key,
                           uint64_t *out_value) {
  HIRAttributeDesc attr;
  if (!out_value || !graph_attr_find(graph, node, key, &attr) ||
      attr.size != 8u || !attr.data)
    return false;
  const uint8_t *p = attr.data;
  uint64_t value = 0u;
  for (unsigned b = 0; b < 8u; ++b)
    value = (value << 8u) | p[b];
  *out_value = value;
  return true;
}

static bool graph_attr_u32(const HIRGraph *graph, HIRNodeId node, uint64_t key,
                           uint32_t *out_value) {
  HIRAttributeDesc attr;
  if (!out_value || !graph_attr_find(graph, node, key, &attr) ||
      attr.size != 4u || !attr.data)
    return false;
  const uint8_t *p = attr.data;
  uint32_t value = 0u;
  for (unsigned b = 0; b < 4u; ++b)
    value = (value << 8u) | p[b];
  *out_value = value;
  return true;
}

static bool port_type_equal_native(HIRPortType a, HIRPortType b) {
  return a.sort == b.sort && a.payload == b.payload &&
         a.multiplicity == b.multiplicity && a.phase == b.phase;
}

static bool node_group_port(const HIRQttNativeArtifact *artifact,
                            HIRNodeId node, uint32_t group, uint32_t instance,
                            HIRPortDesc *out_port) {
  HIRNodeDesc desc;
  if (!artifact || !out_port ||
      hir_graph_node(artifact->graph, node, &desc) != HIR_GRAPH_STATUS_OK)
    return false;
  for (uint32_t i = 0; i < desc.port_count; ++i) {
    HIRPortDesc port;
    if (hir_graph_port(artifact->graph, desc.first_port + i, &port) !=
        HIR_GRAPH_STATUS_OK)
      return false;
    if (port.schema_port_ordinal == group &&
        port.schema_port_instance == instance) {
      *out_port = port;
      return true;
    }
  }
  return false;
}

static size_t node_group_count(const HIRQttNativeArtifact *artifact,
                               HIRNodeId node, uint32_t group) {
  HIRNodeDesc desc;
  if (!artifact ||
      hir_graph_node(artifact->graph, node, &desc) != HIR_GRAPH_STATUS_OK)
    return SIZE_MAX;
  size_t count = 0u;
  for (uint32_t i = 0; i < desc.port_count; ++i) {
    HIRPortDesc port;
    if (hir_graph_port(artifact->graph, desc.first_port + i, &port) !=
        HIR_GRAPH_STATUS_OK)
      return SIZE_MAX;
    if (port.schema_port_ordinal == group)
      ++count;
  }
  return count;
}

static const char *
artifact_node_schema_name(const HIRQttNativeArtifact *artifact,
                          HIRNodeId node) {
  HIRNodeDesc desc;
  if (!artifact ||
      hir_graph_node(artifact->graph, node, &desc) != HIR_GRAPH_STATUS_OK)
    return NULL;
  return hir_schema_registry_name(artifact->registry, desc.schema);
}

static bool verify_group_pair(const HIRQttNativeArtifact *artifact,
                              HIRNodeId node, uint32_t left_group,
                              uint32_t right_group, bool require_same_count) {
  size_t left = node_group_count(artifact, node, left_group);
  size_t right = node_group_count(artifact, node, right_group);
  if (left == SIZE_MAX || right == SIZE_MAX)
    return false;
  if (require_same_count && left != right)
    return false;
  size_t count = left < right ? left : right;
  for (uint32_t i = 0; i < (uint32_t)count; ++i) {
    HIRPortDesc a, b;
    if (!node_group_port(artifact, node, left_group, i, &a) ||
        !node_group_port(artifact, node, right_group, i, &b) ||
        !port_type_equal_native(a.type, b.type))
      return false;
  }
  return true;
}

static bool artifact_authority_matches(const HIRQttNativeArtifact *artifact,
                                       uint64_t module_id, uint64_t binder_id,
                                       HIRTypeId payload) {
  if (!artifact || !module_id || !binder_id || !payload)
    return false;
  for (size_t i = 0; i < artifact->authority_count; ++i) {
    const HIRQttNativeAuthority *authority = &artifact->authorities[i];
    if (authority->module_id == module_id &&
        authority->binder_id == binder_id && authority->payload == payload)
      return true;
  }
  return false;
}

static bool verify_authority_attrs(const HIRQttNativeArtifact *artifact,
                                   HIRNodeId node, uint64_t module_key,
                                   uint64_t binder_key, uint64_t payload_key,
                                   bool required, HIRTypeId *out_payload) {
  uint64_t module_id = 0u, binder_id = 0u, payload = 0u;
  bool has_module =
      graph_attr_u64(artifact->graph, node, module_key, &module_id);
  bool has_binder =
      graph_attr_u64(artifact->graph, node, binder_key, &binder_id);
  bool has_payload =
      graph_attr_u64(artifact->graph, node, payload_key, &payload);
  if (!has_module && !has_binder && !has_payload)
    return !required;
  if (!has_module || !has_binder || !has_payload ||
      !artifact_authority_matches(artifact, module_id, binder_id, payload))
    return false;
  if (out_payload)
    *out_payload = payload;
  return true;
}

static bool verify_group_payload(const HIRQttNativeArtifact *artifact,
                                 HIRNodeId node, uint32_t group,
                                 HIRTypeId payload) {
  size_t count = node_group_count(artifact, node, group);
  if (count == SIZE_MAX)
    return false;
  for (uint32_t i = 0; i < (uint32_t)count; ++i) {
    HIRPortDesc port;
    if (!node_group_port(artifact, node, group, i, &port) ||
        port.type.payload != payload)
      return false;
  }
  return true;
}

static bool verify_place_attr(const HIRQttNativeArtifact *artifact,
                              HIRNodeId node) {
  HIRAttributeDesc attr;
  if (!graph_attr_find(artifact->graph, node, HIR_GRAPH_QTT_ATTR_PLACE,
                       &attr) ||
      !attr.data || attr.size < 25u)
    return false;
  const uint8_t *p = attr.data;
  uint64_t module_id = 0u, binder_id = 0u;
  for (unsigned i = 0; i < 8u; ++i)
    module_id = (module_id << 8u) | p[i];
  for (unsigned i = 0; i < 8u; ++i)
    binder_id = (binder_id << 8u) | p[8u + i];
  uint8_t depth = p[24u];
  if (depth > QTT_PLACE_MAX_DEPTH || attr.size != 25u + (size_t)depth * 4u)
    return false;
  if ((module_id == 0u) != (binder_id == 0u))
    return false;
  if (module_id && binder_id) {
    bool known = false;
    for (size_t i = 0; i < artifact->authority_count; ++i)
      if (artifact->authorities[i].module_id == module_id &&
          artifact->authorities[i].binder_id == binder_id) {
        known = true;
        break;
      }
    if (!known)
      return false;
  }
  return true;
}

static bool resource_schema_kind(const char *name, uint32_t *out_kind) {
  if (!name || !out_kind)
    return false;
#define RESOURCE_KIND(schema_name, enum_value)                                 \
  if (strcmp(name, schema_name) == 0) {                                        \
    *out_kind = (uint32_t)(enum_value);                                        \
    return true;                                                               \
  }
  RESOURCE_KIND("qtt.resource.alloc", QTT_RESOURCE_ALLOC)
  RESOURCE_KIND("qtt.resource.borrow", QTT_RESOURCE_BORROW)
  RESOURCE_KIND("qtt.resource.alias", QTT_RESOURCE_ALIAS)
  RESOURCE_KIND("qtt.resource.end_alias", QTT_RESOURCE_END_ALIAS)
  RESOURCE_KIND("qtt.resource.move", QTT_RESOURCE_MOVE)
  RESOURCE_KIND("qtt.resource.move_place", QTT_RESOURCE_MOVE_PLACE)
  RESOURCE_KIND("qtt.resource.move_alias", QTT_RESOURCE_MOVE_ALIAS)
  RESOURCE_KIND("qtt.resource.write_alias", QTT_RESOURCE_WRITE_ALIAS)
  RESOURCE_KIND("qtt.resource.drop", QTT_RESOURCE_DROP)
  RESOURCE_KIND("qtt.resource.dup", QTT_RESOURCE_DUP)
  RESOURCE_KIND("qtt.resource.rehome", QTT_RESOURCE_REHOME)
  RESOURCE_KIND("qtt.resource.replace", QTT_RESOURCE_REPLACE)
#undef RESOURCE_KIND
  return false;
}

static bool verify_resource_node_identity(const HIRQttNativeArtifact *artifact,
                                          HIRNodeId node, const char *name) {
  uint32_t expected_kind = 0u, actual_kind = 0u;
  HIRTypeId source = 0u, target = 0u, parent = 0u;
  if (!resource_schema_kind(name, &expected_kind) ||
      !graph_attr_u32(artifact->graph, node, HIR_GRAPH_QTT_ATTR_RESOURCE_KIND,
                      &actual_kind) ||
      actual_kind != expected_kind ||
      !verify_authority_attrs(artifact, node, HIR_GRAPH_QTT_ATTR_MODULE_ID,
                              HIR_GRAPH_QTT_ATTR_BINDER_ID,
                              HIR_GRAPH_QTT_ATTR_AUTHORITY_PAYLOAD, true,
                              &source) ||
      !verify_place_attr(artifact, node))
    return false;

  bool target_required = expected_kind == QTT_RESOURCE_ALIAS ||
                         expected_kind == QTT_RESOURCE_END_ALIAS ||
                         expected_kind == QTT_RESOURCE_MOVE_ALIAS ||
                         expected_kind == QTT_RESOURCE_WRITE_ALIAS ||
                         expected_kind == QTT_RESOURCE_DUP ||
                         expected_kind == QTT_RESOURCE_REHOME;
  if (!verify_authority_attrs(artifact, node,
                              HIR_GRAPH_QTT_ATTR_TARGET_MODULE_ID,
                              HIR_GRAPH_QTT_ATTR_TARGET_BINDER_ID,
                              HIR_GRAPH_QTT_ATTR_TARGET_AUTHORITY_PAYLOAD,
                              target_required, &target) ||
      !verify_authority_attrs(
          artifact, node, HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_MODULE_ID,
          HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_BINDER_ID,
          HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_AUTHORITY_PAYLOAD, false, &parent))
    return false;

  if (expected_kind == QTT_RESOURCE_ALLOC ||
      expected_kind == QTT_RESOURCE_MOVE || expected_kind == QTT_RESOURCE_DROP)
    return verify_group_payload(artifact, node, 0u, source);
  if (expected_kind == QTT_RESOURCE_BORROW ||
      expected_kind == QTT_RESOURCE_MOVE_PLACE ||
      expected_kind == QTT_RESOURCE_REPLACE)
    return verify_group_payload(artifact, node, 0u, source) &&
           verify_group_payload(artifact, node, 1u, source);
  if (expected_kind == QTT_RESOURCE_ALIAS)
    return verify_group_payload(artifact, node, 1u, target) &&
           verify_group_payload(artifact, node, 2u, target) &&
           verify_group_payload(artifact, node, 3u, source) &&
           (!parent || verify_group_payload(artifact, node, 0u, parent));
  if (expected_kind == QTT_RESOURCE_END_ALIAS)
    return verify_group_payload(artifact, node, 0u, source) &&
           verify_group_payload(artifact, node, 1u, target) &&
           verify_group_payload(artifact, node, 2u, target) &&
           (!parent || verify_group_payload(artifact, node, 3u, parent));
  if (expected_kind == QTT_RESOURCE_MOVE_ALIAS ||
      expected_kind == QTT_RESOURCE_WRITE_ALIAS)
    return verify_group_payload(artifact, node, 0u, source) &&
           verify_group_payload(artifact, node, 1u, source) &&
           verify_group_payload(artifact, node, 2u, target) &&
           verify_group_payload(artifact, node, 3u, target);
  if (expected_kind == QTT_RESOURCE_DUP)
    return verify_group_payload(artifact, node, 0u, source) &&
           verify_group_payload(artifact, node, 1u, source) &&
           verify_group_payload(artifact, node, 2u, target);
  if (expected_kind == QTT_RESOURCE_REHOME)
    return verify_group_payload(artifact, node, 0u, source) &&
           verify_group_payload(artifact, node, 1u, target);
  return false;
}

static bool verify_resource_node_protocol(const HIRQttNativeArtifact *artifact,
                                          HIRNodeId node, const char *name) {
  if (!name)
    return false;
  if (strcmp(name, "qtt.resource.borrow") == 0 ||
      strcmp(name, "qtt.resource.move_place") == 0 ||
      strcmp(name, "qtt.resource.replace") == 0)
    return verify_group_pair(artifact, node, 0u, 1u, true);
  if (strcmp(name, "qtt.resource.alias") == 0)
    return verify_group_pair(artifact, node, 1u, 2u, true);
  if (strcmp(name, "qtt.resource.end_alias") == 0) {
    if (!verify_group_pair(artifact, node, 1u, 2u, true))
      return false;
    size_t parent_in = node_group_count(artifact, node, 0u);
    size_t parent_out = node_group_count(artifact, node, 3u);
    if (parent_in == SIZE_MAX || parent_out == SIZE_MAX ||
        parent_in != parent_out)
      return false;
    return parent_in == 0u || verify_group_pair(artifact, node, 0u, 3u, true);
  }
  if (strcmp(name, "qtt.resource.move_alias") == 0) {
    if (!verify_group_pair(artifact, node, 0u, 1u, true))
      return false;
    size_t out = node_group_count(artifact, node, 3u);
    if (out == SIZE_MAX || out > 1u)
      return false;
    return out == 0u || verify_group_pair(artifact, node, 2u, 3u, true);
  }
  if (strcmp(name, "qtt.resource.write_alias") == 0)
    return verify_group_pair(artifact, node, 0u, 1u, true) &&
           verify_group_pair(artifact, node, 2u, 3u, true);
  if (strcmp(name, "qtt.resource.dup") == 0)
    return verify_group_pair(artifact, node, 0u, 1u, true);
  return true; /* alloc/drop/rehome/branch encode a deliberate identity change.
                */
}

static bool
verify_effect_boundary_protocol(const HIRQttNativeArtifact *artifact,
                                HIRNodeId node) {
  return verify_group_pair(artifact, node, 0u, 1u, true);
}

static bool verify_resumption_scope(const HIRQttNativeArtifact *artifact,
                                    HIRNodeId node) {
  HIRPortDesc out;
  if (!node_group_port(artifact, node, 0u, 0u, &out))
    return false;
  HIREdgeId edge;
  HIRPortId target;
  /* Recover the concrete port id from the node span rather than relying on
   * group order in future schema revisions. */
  HIRNodeDesc nd;
  if (hir_graph_node(artifact->graph, node, &nd) != HIR_GRAPH_STATUS_OK)
    return false;
  HIRPortId source_port = HIR_GRAPH_PORT_INVALID;
  for (uint32_t i = 0; i < nd.port_count; ++i) {
    HIRPortDesc candidate;
    HIRPortId id = nd.first_port + i;
    if (hir_graph_port(artifact->graph, id, &candidate) != HIR_GRAPH_STATUS_OK)
      return false;
    if (candidate.schema_port_ordinal == 0u &&
        candidate.schema_port_instance == 0u) {
      source_port = id;
      break;
    }
  }
  size_t uses = 0u;
  if (source_port == HIR_GRAPH_PORT_INVALID ||
      hir_graph_output_use_count(artifact->graph, source_port, &uses) !=
          HIR_GRAPH_STATUS_OK ||
      uses != 1u ||
      hir_graph_output_use(artifact->graph, source_port, 0u, &edge, &target) !=
          HIR_GRAPH_STATUS_OK)
    return false;
  HIRPortDesc target_desc;
  if (hir_graph_port(artifact->graph, target, &target_desc) !=
          HIR_GRAPH_STATUS_OK ||
      target_desc.owner_kind != HIR_GRAPH_OWNER_NODE)
    return false;
  const char *target_name =
      artifact_node_schema_name(artifact, (HIRNodeId)target_desc.owner);
  return target_name && strcmp(target_name, "qtt.effect.resumption_end") == 0;
}

bool hir_qtt_native_verify_artifact(const HIRQttNativeArtifact *artifact,
                                    HIRQttNativeError *error) {
  clear_error(error);
  if (!artifact || !artifact->graph || !artifact->registry) {
    if (error)
      error->code = HIR_GRAPH_QTT_NATIVE_INVALID_ARGUMENT;
    return false;
  }
  HIRVerifyError verify_error;
  if (!hir_verify(artifact->graph, artifact->registry, &verify_error)) {
    if (error) {
      error->code = HIR_GRAPH_QTT_NATIVE_VERIFY_FAILURE;
      error->verify_error = verify_error;
    }
    return false;
  }

  for (size_t i = 0; i < artifact->transition_node_count; ++i) {
    HIRNodeId node;
    uint64_t ordinal;
    if (!hir_qtt_native_transition_node(artifact, i, &node) ||
        !graph_attr_u64(artifact->graph, node,
                        HIR_GRAPH_QTT_ATTR_TRANSITION_ORDINAL, &ordinal) ||
        ordinal != i ||
        !verify_resource_node_protocol(
            artifact, node, artifact_node_schema_name(artifact, node)) ||
        !verify_resource_node_identity(
            artifact, node, artifact_node_schema_name(artifact, node))) {
      if (error) {
        error->code = HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH;
        error->semantic_node_index = i;
        error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
      }
      return false;
    }
  }
  for (size_t i = 0; i < artifact->branch_node_count; ++i) {
    HIRNodeId node;
    uint64_t ordinal;
    const char *name;
    if (!hir_qtt_native_branch_node(artifact, i, &node) ||
        !(name = artifact_node_schema_name(artifact, node)) ||
        strcmp(name, "qtt.resource.branch") != 0 ||
        !graph_attr_u64(artifact->graph, node,
                        HIR_GRAPH_QTT_ATTR_BRANCH_ORDINAL, &ordinal) ||
        ordinal != i) {
      if (error) {
        error->code = HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH;
        error->semantic_node_index = i;
        error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
      }
      return false;
    }
  }

  for (size_t i = 0; i < artifact->authority_count; ++i) {
    const HIRQttNativeAuthority *a = &artifact->authorities[i];
    if (!a->module_id || !a->binder_id || !a->payload ||
        !(a->payload & UINT64_C(0x8000000000000000))) {
      if (error) {
        error->code = HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH;
        error->semantic_node_index = i;
        error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
      }
      return false;
    }
    for (size_t j = i + 1u; j < artifact->authority_count; ++j)
      if (a->payload == artifact->authorities[j].payload ||
          (a->module_id == artifact->authorities[j].module_id &&
           a->binder_id == artifact->authorities[j].binder_id)) {
        if (error) {
          error->code = HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH;
          error->semantic_node_index = i;
          error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
        }
        return false;
      }
  }

  for (size_t i = 0; i < artifact->effect_node_count; ++i) {
    if (!artifact->effect_nodes ||
        artifact->effect_nodes[i] == HIR_GRAPH_NODE_INVALID)
      continue;
    HIRNodeId node = artifact->effect_nodes[i];
    const char *name = artifact_node_schema_name(artifact, node);
    uint64_t semantic_index;
    bool kind_ok = name && (strcmp(name, "qtt.effect.perform") == 0 ||
                            strcmp(name, "qtt.effect.branch") == 0 ||
                            strcmp(name, "qtt.effect.handle") == 0);
    if (!kind_ok ||
        !graph_attr_u64(artifact->graph, node,
                        HIR_GRAPH_QTT_ATTR_SEMANTIC_INDEX, &semantic_index) ||
        semantic_index != i ||
        !verify_effect_boundary_protocol(artifact, node)) {
      if (error) {
        error->code = HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH;
        error->semantic_node_index = i;
        error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
      }
      return false;
    }
    if ((strcmp(name, "qtt.effect.perform") == 0 ||
         strcmp(name, "qtt.effect.handle") == 0)) {
      uint64_t capability;
      if (!graph_attr_u64(artifact->graph, node,
                          HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY, &capability) ||
          !capability) {
        if (error) {
          error->code = HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH;
          error->semantic_node_index = i;
          error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
        }
        return false;
      }
    }
  }

  for (HIRNodeId node = 0;
       node < (HIRNodeId)hir_graph_node_count(artifact->graph); ++node) {
    const char *name = artifact_node_schema_name(artifact, node);
    if (!name) {
      if (error)
        error->code = HIR_GRAPH_QTT_NATIVE_VERIFY_FAILURE;
      return false;
    }
    if (strcmp(name, "qtt.effect.resumption_contract") == 0 &&
        !verify_resumption_scope(artifact, node)) {
      if (error) {
        error->code = HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH;
        error->hir_status = HIR_GRAPH_STATUS_SCHEMA_MISMATCH;
      }
      return false;
    }
  }
  return true;
}

void hir_qtt_native_artifact_destroy(HIRQttNativeArtifact *artifact) {
  if (!artifact)
    return;
  hir_graph_destroy(artifact->graph);
  hir_schema_registry_destroy(artifact->registry);
  free(artifact->semantic_nodes);
  free(artifact->effect_nodes);
  free(artifact->transition_nodes);
  free(artifact->branch_nodes);
  free(artifact->authorities);
  memset(artifact, 0, sizeof(*artifact));
  free(artifact);
}

bool hir_qtt_native_semantic_node(const HIRQttNativeArtifact *artifact,
                                  size_t semantic_node_index,
                                  HIRNodeId *out_node) {
  if (!artifact || !out_node ||
      semantic_node_index >= artifact->semantic_node_count)
    return false;
  *out_node = artifact->semantic_nodes[semantic_node_index];
  return *out_node != HIR_GRAPH_NODE_INVALID;
}

bool hir_qtt_native_effect_node(const HIRQttNativeArtifact *artifact,
                                size_t semantic_node_index,
                                HIRNodeId *out_node) {
  if (!artifact || !out_node ||
      semantic_node_index >= artifact->effect_node_count ||
      !artifact->effect_nodes ||
      artifact->effect_nodes[semantic_node_index] == HIR_GRAPH_NODE_INVALID)
    return false;
  *out_node = artifact->effect_nodes[semantic_node_index];
  return true;
}

bool hir_qtt_native_transition_node(const HIRQttNativeArtifact *artifact,
                                    size_t transition_index,
                                    HIRNodeId *out_node) {
  if (!artifact || !out_node ||
      transition_index >= artifact->transition_node_count)
    return false;
  *out_node = artifact->transition_nodes[transition_index];
  return *out_node != HIR_GRAPH_NODE_INVALID;
}

bool hir_qtt_native_branch_node(const HIRQttNativeArtifact *artifact,
                                size_t branch_ordinal, HIRNodeId *out_node) {
  if (!artifact || !out_node || branch_ordinal >= artifact->branch_node_count)
    return false;
  *out_node = artifact->branch_nodes[branch_ordinal];
  return *out_node != HIR_GRAPH_NODE_INVALID;
}

size_t hir_qtt_native_authority_count(const HIRQttNativeArtifact *artifact) {
  return artifact ? artifact->authority_count : 0u;
}

bool hir_qtt_native_authority(const HIRQttNativeArtifact *artifact,
                              size_t authority_index,
                              HIRQttNativeAuthority *out_authority) {
  if (!artifact || !out_authority ||
      authority_index >= artifact->authority_count)
    return false;
  *out_authority = artifact->authorities[authority_index];
  return true;
}

const char *hir_qtt_native_code_name(HIRQttNativeCode code) {
  switch (code) {
  case HIR_GRAPH_QTT_NATIVE_OK:
    return "ok";
  case HIR_GRAPH_QTT_NATIVE_INVALID_ARGUMENT:
    return "invalid-argument";
  case HIR_GRAPH_QTT_NATIVE_QTT_REJECTED:
    return "qtt-rejected";
  case HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH:
    return "source-mismatch";
  case HIR_GRAPH_QTT_NATIVE_UNSUPPORTED_CORE:
    return "unsupported-core";
  case HIR_GRAPH_QTT_NATIVE_MISSING_BINDING:
    return "missing-binding";
  case HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH:
    return "resource-protocol-mismatch";
  case HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH:
    return "effect-protocol-mismatch";
  case HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE:
    return "allocation-failure";
  case HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE:
    return "graph-failure";
  case HIR_GRAPH_QTT_NATIVE_VERIFY_FAILURE:
    return "verify-failure";
  }
  return "unknown";
}

size_t hir_format_qtt_native_error(const HIRQttNativeError *error, char *buffer,
                                   size_t buffer_size) {
  if (!error)
    return 0u;
  int n = snprintf(
      buffer, buffer_size,
      "HIR QTT native bridge: %s semantic-node=%zu qtt-validation=%u "
      "hir-status=%u verify=%s",
      hir_qtt_native_code_name(error->code), error->semantic_node_index,
      error->qtt_validation, (unsigned)error->hir_status,
      hir_verify_code_name(error->verify_error.code));
  return n < 0 ? 0u : (size_t)n;
}
