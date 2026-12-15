/// hir_graph_emit.c — verified HIR graph runtime projection into Monad Emit IR
//// Implementation
#include "HIR/emit.h"

#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "HIR/qtt_native.h"
#include "ir.h"

/*
 * HIR graph -> emitter IR lowering.
 *
 * The sealed, verified HIR graph is the executable specification. This
 * module walks the value subgraph (HIR_GRAPH_PORT_VALUE +
 * HIR_GRAPH_PHASE_RUNTIME); protocol ports
 * (capability/loan/effect/resumption/proof, all erased phase) carry no runtime
 * representation and are skipped. Emitted functions are ordinary emitter IR and
 * flow through the trusted emitter pipeline.
 *
 * Mapping conventions:
 *   - Function parameters are root-region IMPORTS; each becomes a caller frame
 *     slot loaded by IR_LOAD_LOCAL (the parameter carries a pointer-to-place;
 *     `var` dereferences it, while `place`/`write` use the pointer itself).
 *     The source type/ABI must establish the pointer contract before lowering.
 *   - qtt.var        -> IR_LOAD_I64 when the source is an address, alias else.
 *   - qtt.place      -> identity (result is the base address).
 *   - qtt.write      -> IR_STORE_I64 (base address, stored value).
 *   - qtt.literal    -> IR_CONST_I64 (payload resolved by the adapter).
 *   - qtt.global     -> IR_ADDR_SYMBOL + IR_LOAD_I64 when used as data, or a
 *                       direct IR_CALL symbol when it is a function callee.
 *   - qtt.apply      -> IR_CALL (direct symbol) or lambda inlining.
 *   - qtt.let/borrow -> inline the BODY child region, binding imports.
 *   - qtt.if         -> IR_BR_IF/IR_LABEL/IR_BR/IR_PHI.
 *   - qtt.sequence   -> straight-line production of the item chain.
 *
 * IR_PHI incoming labels follow the physical layout: the label of the block
 * that terminates in the incoming branch, tracked through nested control flow.
 */

#define HIR_GRAPH_EMIT_VALUE_EDGE_ROLE                                         \
  ((HIRRoleId)HIR_GRAPH_QTT_ROLE_VALUE_EDGE)
#define HIR_GRAPH_EMIT_NORMAL_EXIT_ROLE                                        \
  ((HIRRoleId)HIR_GRAPH_QTT_ROLE_NORMAL_EXIT)
#define HIR_GRAPH_EMIT_BODY_ROLE ((HIRRoleId)HIR_GRAPH_QTT_ROLE_BODY)
#define HIR_GRAPH_EMIT_THEN_ROLE ((HIRRoleId)HIR_GRAPH_QTT_ROLE_THEN)
#define HIR_GRAPH_EMIT_ELSE_ROLE ((HIRRoleId)HIR_GRAPH_QTT_ROLE_ELSE)

#define HIR_GRAPH_EMIT_KIND_NONE 0u
#define HIR_GRAPH_EMIT_KIND_VALUE 1u
#define HIR_GRAPH_EMIT_KIND_ADDRESS 2u

typedef struct {
  int value;
  uint32_t kind;
} HIREmitValue;

typedef struct Lower {
  const HIRGraph *graph;
  const HIRSchemaRegistry *registry;
  ir_func_t *fn;
  HIREmitError *err;
  HIREmitConstantResolver resolve_constant;
  void *constant_ctx;
  HIREmitSymbolResolver resolve_symbol;
  void *symbol_ctx;

  int64_t next_label;
  /* 0 = unseen, 1 = visiting, 2 = lowered; detect producer cycles. */
  uint8_t *produced;
  int *port_value;
  uint8_t *port_kind;
} Lower;

static bool fail(Lower *L, HIREmitCode code, HIRNodeId node, uint32_t port,
                 const char *fmt, ...);

/* ------------------------------------------------------------------ */
/* Basic graph helpers                                                */
/* ------------------------------------------------------------------ */

static const char *schema_name_of(Lower *L, HIRNodeId node) {
  HIRNodeDesc node_desc;
  if (hir_graph_node(L->graph, node, &node_desc) != HIR_GRAPH_STATUS_OK)
    return NULL;
  return hir_schema_registry_name(L->registry, node_desc.schema);
}

static const char *port_owner_schema_name(Lower *L, HIRPortId port) {
  HIRPortDesc port_desc;
  if (hir_graph_port(L->graph, port, &port_desc) != HIR_GRAPH_STATUS_OK)
    return NULL;
  if (port_desc.owner_kind != HIR_GRAPH_OWNER_NODE)
    return NULL;
  return schema_name_of(L, port_desc.owner);
}

static bool port_desc(Lower *L, HIRPortId port, HIRPortDesc *out,
                      HIRNodeId *out_owner) {
  if (hir_graph_port(L->graph, port, out) != HIR_GRAPH_STATUS_OK)
    return false;
  if (out_owner)
    *out_owner = out->owner_kind == HIR_GRAPH_OWNER_NODE
                     ? (HIRNodeId)out->owner
                     : HIR_GRAPH_NODE_INVALID;
  return true;
}

/* Scalar attributes are canonical big-endian bytes. */
static bool attr_u64(Lower *L, HIRNodeId node, uint64_t key, uint64_t *out) {
  size_t count = hir_graph_attribute_count(L->graph);
  for (HIRAttributeId id = 0; id < (HIRAttributeId)count; ++id) {
    HIRAttributeDesc desc;
    if (hir_graph_attribute(L->graph, id, &desc) != HIR_GRAPH_STATUS_OK)
      continue;
    if (desc.node != node || desc.key != key || desc.size != 8u)
      continue;
    const uint8_t *b = (const uint8_t *)desc.data;
    *out = ((uint64_t)b[0] << 56) | ((uint64_t)b[1] << 48) |
           ((uint64_t)b[2] << 40) | ((uint64_t)b[3] << 32) |
           ((uint64_t)b[4] << 24) | ((uint64_t)b[5] << 16) |
           ((uint64_t)b[6] << 8) | (uint64_t)b[7];
    return true;
  }
  return false;
}

/* Root region of a sealed function graph: the single region without owner. */
static bool find_root_region(Lower *L, HIRRegionId *out) {
  size_t count = hir_graph_region_count(L->graph);
  for (HIRRegionId id = 0; id < (HIRRegionId)count; ++id) {
    HIRRegionDesc desc;
    if (hir_graph_region(L->graph, id, &desc) != HIR_GRAPH_STATUS_OK)
      continue;
    if (desc.owner_node == HIR_GRAPH_NODE_INVALID) {
      *out = id;
      return true;
    }
  }
  return false;
}

static bool find_child_region(Lower *L, HIRNodeId owner, HIRRoleId role,
                              HIRRegionId *out) {
  size_t count = hir_graph_region_count(L->graph);
  for (HIRRegionId id = 0; id < (HIRRegionId)count; ++id) {
    HIRRegionDesc desc;
    if (hir_graph_region(L->graph, id, &desc) != HIR_GRAPH_STATUS_OK)
      continue;
    if (desc.owner_node == owner && desc.owner_role == role) {
      *out = id;
      return true;
    }
  }
  return false;
}

static bool find_exit_port(Lower *L, HIRRegionId region, HIRRoleId role,
                           HIRPortId *out) {
  size_t count = hir_graph_exit_count(L->graph);
  for (HIRExitId id = 0; id < (HIRExitId)count; ++id) {
    HIRExitDesc desc;
    if (hir_graph_exit(L->graph, id, &desc) != HIR_GRAPH_STATUS_OK)
      continue;
    if (desc.region == region && desc.role == role && desc.port_count > 0u) {
      *out = desc.first_port;
      return true;
    }
  }
  return false;
}

static bool node_port_by_ordinal(Lower *L, HIRNodeId node, uint32_t ordinal,
                                 uint32_t instance, HIRPortId *out) {
  HIRNodeDesc desc;
  if (hir_graph_node(L->graph, node, &desc) != HIR_GRAPH_STATUS_OK)
    return false;
  for (uint32_t i = 0; i < desc.port_count; ++i) {
    HIRPortId port = desc.first_port + i;
    HIRPortDesc p;
    if (!port_desc(L, port, &p, NULL))
      continue;
    if (p.schema_port_ordinal == ordinal &&
        p.schema_port_instance == instance) {
      *out = port;
      return true;
    }
  }
  return false;
}

/* Count of instances materialized for a variadic port group (ordinal). */
static size_t node_port_group_count(Lower *L, HIRNodeId node,
                                    uint32_t ordinal) {
  HIRNodeDesc desc;
  if (hir_graph_node(L->graph, node, &desc) != HIR_GRAPH_STATUS_OK)
    return 0;
  size_t count = 0;
  for (uint32_t i = 0; i < desc.port_count; ++i) {
    HIRPortDesc p;
    if (!port_desc(L, desc.first_port + i, &p, NULL))
      continue;
    if (p.schema_port_ordinal == ordinal)
      ++count;
  }
  return count;
}

/* Single value OUT port of a dialect node (the "result"). */
static bool node_result_port(Lower *L, HIRNodeId node, HIRPortId *out) {
  HIRNodeDesc desc;
  if (hir_graph_node(L->graph, node, &desc) != HIR_GRAPH_STATUS_OK)
    return false;
  for (uint32_t i = 0; i < desc.port_count; ++i) {
    HIRPortId port = desc.first_port + i;
    HIRPortDesc p;
    if (!port_desc(L, port, &p, NULL))
      continue;
    if (p.polarity == HIR_GRAPH_PORT_OUT &&
        p.type.sort == HIR_GRAPH_PORT_VALUE &&
        p.type.phase == HIR_GRAPH_PHASE_RUNTIME) {
      *out = port;
      return true;
    }
  }
  return false;
}

static bool emit_ir(Lower *L, ir_inst_t inst, HIRNodeId node, uint32_t port,
                    int *dst_out) {
  switch (inst.op) {
  case IR_LABEL:
  case IR_BR:
  case IR_BR_IF:
  case IR_RET:
  case IR_STORE_LOCAL:
  case IR_NOP:
    /* ir_inst_t's zero initializer is NOT a valid destination for a
     * terminator. Every destination-free instruction must carry -1. */
    inst.dst = -1;
    if (ir_emit(L->fn, inst) < -1)
      return fail(L, HIR_GRAPH_EMIT_IR_ERROR, node, port,
                  "emitter IR rejected instruction");
    return true;
  default:
    break;
  }
  inst.dst = -1;
  int dst = ir_emit(L->fn, inst);
  if (dst < 0)
    return fail(L, HIR_GRAPH_EMIT_IR_ERROR, node, port,
                "emitter IR rejected instruction");
  if (dst_out)
    *dst_out = dst;
  return true;
}

static int64_t new_label(Lower *L) { return L->next_label++; }

static int new_address_value(Lower *L, int64_t slot) {
  ir_inst_t inst = {0};
  /* Import slots hold pointer arguments, not local frame addresses. */
  inst.op = IR_LOAD_LOCAL;
  inst.imm = slot;
  inst.dst = -1;
  return ir_emit(L->fn, inst);
}

/* ------------------------------------------------------------------ */
/* Value resolution                                                    */
/* ------------------------------------------------------------------ */

static bool value_of_producer(Lower *L, HIRPortId source_port,
                              HIREmitValue *out);
static bool lower_node(Lower *L, HIRNodeId node);
static bool lower_root_region(Lower *L, HIRRegionId root,
                              HIRNodeId function_node);
static int64_t current_block_label(Lower *L);

/*
 * Resolve the runtime value carried by an input port of a node: the single
 * producer edge's source value. Lowered work is cached per port. `consumer` is
 * used only for diagnostics.
 */
static bool value_of_input(Lower *L, HIRNodeId consumer, HIRPortId input,
                           HIREmitValue *out) {
  if (L->port_value[input] >= 0) {
    out->value = L->port_value[input];
    out->kind = L->port_kind[input];
    return true;
  }
  HIREdgeId edge;
  HIRPortId source;
  if (hir_graph_input_def(L->graph, input, &edge, &source) !=
      HIR_GRAPH_STATUS_OK)
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, consumer, input,
                "value input has no producer edge");
  if (source == HIR_GRAPH_PORT_INVALID)
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, consumer, input,
                "value input has no producer");
  if (L->port_value[source] < 0 && !value_of_producer(L, source, out))
    return false;
  out->value = L->port_value[source];
  out->kind = L->port_kind[source];
  L->port_value[input] = out->value;
  L->port_kind[input] = (uint8_t)out->kind;
  return true;
}

/* Resolve the value produced by a port: node OUT port or region import. */
static bool value_of_producer(Lower *L, HIRPortId source_port,
                              HIREmitValue *out) {
  HIRPortDesc desc;
  if (!port_desc(L, source_port, &desc, NULL))
    return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, HIR_GRAPH_NODE_INVALID,
                source_port, "producer port query failed");
  HIRNodeId owner = desc.owner_kind == HIR_GRAPH_OWNER_NODE
                        ? (HIRNodeId)desc.owner
                        : HIR_GRAPH_NODE_INVALID;
  if (L->port_value[source_port] >= 0) {
    out->value = L->port_value[source_port];
    out->kind = L->port_kind[source_port];
    return true;
  }
  if (desc.owner_kind == HIR_GRAPH_OWNER_NODE) {
    if (L->produced[owner] == 1u)
      return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, owner, source_port,
                  "cyclic runtime producer dependency");
    if (L->produced[owner] == 0u) {
      L->produced[owner] = 1u;
      if (!lower_node(L, owner)) {
        L->produced[owner] = 0u;
        return false;
      }
      L->produced[owner] = 2u;
    }
  }
  if (L->port_value[source_port] < 0)
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, owner, source_port,
                "runtime producer did not produce a value");
  out->value = L->port_value[source_port];
  out->kind = L->port_kind[source_port];
  return true;
}

static void record_result(Lower *L, HIRNodeId node, const HIREmitValue *v) {
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  if (!node_result_port(L, node, &result) || result == HIR_GRAPH_PORT_INVALID)
    return;
  L->port_value[result] = v->value;
  L->port_kind[result] = (uint8_t)v->kind;
}

/* ------------------------------------------------------------------ */
/* Global symbols                                                      */
/* ------------------------------------------------------------------ */

static bool global_symbol_of(Lower *L, HIRNodeId node, char *symbol,
                             size_t symbol_cap) {
  uint64_t module_id = UINT64_MAX;
  uint64_t binder_id = UINT64_MAX;
  if (!attr_u64(L, node, HIR_GRAPH_QTT_ATTR_MODULE_ID, &module_id) ||
      !attr_u64(L, node, HIR_GRAPH_QTT_ATTR_BINDER_ID, &binder_id))
    return false;
  if (L->resolve_symbol && L->resolve_symbol(L->symbol_ctx, module_id,
                                             binder_id, symbol, symbol_cap))
    return true;
  snprintf(symbol, symbol_cap, "g_%016" PRIX64 "_%016" PRIX64, module_id,
           binder_id);
  return true;
}

/* True when every use of the node's result feeds apply operand[0] (callee). */
static bool global_used_only_as_callee(Lower *L, HIRPortId result_port) {
  size_t use_count = 0;
  if (hir_graph_output_use_count(L->graph, result_port, &use_count) !=
      HIR_GRAPH_STATUS_OK)
    return false;
  if (use_count == 0)
    return false;
  for (size_t i = 0; i < use_count; ++i) {
    HIREdgeId edge;
    HIRPortId target;
    if (hir_graph_output_use(L->graph, result_port, i, &edge, &target) !=
        HIR_GRAPH_STATUS_OK)
      return false;
    HIRPortDesc target_desc;
    if (!port_desc(L, target, &target_desc, NULL))
      return false;
    if (target_desc.owner_kind != HIR_GRAPH_OWNER_NODE ||
        target_desc.schema_port_ordinal != 0u ||
        target_desc.schema_port_instance != 0u)
      return false;
    const char *name = port_owner_schema_name(L, target);
    if (!name || strcmp(name, "qtt.apply") != 0)
      return false;
    HIRNodeId owner = (HIRNodeId)target_desc.owner;
    (void)owner;
  }
  return true;
}

/* ------------------------------------------------------------------ */
/* Node lowering                                                       */
/* ------------------------------------------------------------------ */

static bool lower_literal(Lower *L, HIRNodeId node) {
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  if (!node_result_port(L, node, &result))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "literal has no result port");
  HIRPortDesc desc;
  if (!port_desc(L, result, &desc, NULL))
    return false;
  /* An HIR port's TypeId is NOT the source literal's numeric value.
   * Lowering without source-owned constant evidence would turn a type handle
   * into executable data and silently change program meaning. */
  if (!L->resolve_constant)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, result,
                "literal requires a source-owned constant resolver");
  int64_t value = 0;
  if (!L->resolve_constant(L->constant_ctx, node, result, desc.type.payload,
                           &value))
    return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, node, result,
                "constant resolver rejected literal");
  ir_inst_t inst = {0};
  inst.op = IR_CONST_I64;
  inst.imm = value;
  int dst = 0;
  if (!emit_ir(L, inst, node, result, &dst))
    return false;
  L->port_value[result] = dst;
  L->port_kind[result] = HIR_GRAPH_EMIT_KIND_VALUE;
  return true;
}

static bool lower_var(Lower *L, HIRNodeId node) {
  HIRPortId source = HIR_GRAPH_PORT_INVALID;
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  if (!node_port_by_ordinal(L, node, 0u, 0u, &source) ||
      !node_port_by_ordinal(L, node, 1u, 0u, &result))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "var node port shape mismatch");
  HIREmitValue v = {0};
  if (!value_of_input(L, node, source, &v))
    return false;
  if (v.kind == HIR_GRAPH_EMIT_KIND_ADDRESS) {
    ir_inst_t inst = {0};
    inst.op = IR_LOAD_I64;
    inst.a = v.value;
    int dst = 0;
    if (!emit_ir(L, inst, node, source, &dst))
      return false;
    v.value = dst;
  }
  v.kind = HIR_GRAPH_EMIT_KIND_VALUE;
  L->port_value[result] = v.value;
  L->port_kind[result] = (uint8_t)v.kind;
  return true;
}

static bool lower_place(Lower *L, HIRNodeId node) {
  HIRPortId base = HIR_GRAPH_PORT_INVALID;
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  if (!node_port_by_ordinal(L, node, 0u, 0u, &base) ||
      !node_port_by_ordinal(L, node, 1u, 0u, &result))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "place node port shape mismatch");
  HIREmitValue v = {0};
  if (!value_of_input(L, node, base, &v))
    return false;
  if (v.kind == HIR_GRAPH_EMIT_KIND_VALUE)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, base,
                "place of a pure value is not representable");
  L->port_value[result] = v.value;
  L->port_kind[result] = HIR_GRAPH_EMIT_KIND_ADDRESS;
  return true;
}

static bool lower_write(Lower *L, HIRNodeId node) {
  HIRPortId base = HIR_GRAPH_PORT_INVALID;
  HIRPortId value_in = HIR_GRAPH_PORT_INVALID;
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  if (!node_port_by_ordinal(L, node, 0u, 0u, &base) ||
      !node_port_by_ordinal(L, node, 1u, 0u, &value_in) ||
      !node_port_by_ordinal(L, node, 2u, 0u, &result))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "write node port shape mismatch");
  HIREmitValue addr = {0};
  HIREmitValue value = {0};
  if (!value_of_input(L, node, base, &addr) ||
      !value_of_input(L, node, value_in, &value))
    return false;
  if (addr.kind == HIR_GRAPH_EMIT_KIND_VALUE)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, base,
                "write through a pure value is not representable");
  ir_inst_t inst = {0};
  inst.op = IR_STORE_I64;
  inst.a = addr.value;
  inst.c = value.value;
  if (!emit_ir(L, inst, node, base, NULL))
    return false;
  L->port_value[result] = addr.value;
  L->port_kind[result] = HIR_GRAPH_EMIT_KIND_ADDRESS;
  return true;
}

static bool lower_global(Lower *L, HIRNodeId node) {
  HIRPortId result = HIR_GRAPH_PORT_INVALID;
  if (!node_result_port(L, node, &result))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "global has no result port");
  if (global_used_only_as_callee(L, result))
    return true;
  char symbol[64];
  if (!global_symbol_of(L, node, symbol, sizeof(symbol)))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, result,
                "global node lacks module/binder identity");
  ir_inst_t addr_inst = {0};
  addr_inst.op = IR_ADDR_SYMBOL;
  addr_inst.symbol = symbol;
  int addr = 0;
  if (!emit_ir(L, addr_inst, node, result, &addr))
    return false;
  ir_inst_t load = {0};
  load.op = IR_LOAD_I64;
  load.a = addr;
  int loaded = 0;
  if (!emit_ir(L, load, node, result, &loaded))
    return false;
  L->port_value[result] = loaded;
  L->port_kind[result] = HIR_GRAPH_EMIT_KIND_VALUE;
  return true;
}

static bool lower_call(Lower *L, HIRNodeId node, const char *symbol,
                       size_t arg_count, const int *args, HIREmitValue *out) {
  if (arg_count > IR_CALL_MAX_ARGS)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, 0u,
                "call arity exceeds emitter ABI cap");
  ir_inst_t inst = {0};
  inst.op = IR_CALL;
  inst.symbol = symbol;
  inst.imm = (int64_t)arg_count;
  size_t direct = arg_count > 6u ? 6u : arg_count;
  int *a = &inst.a;
  for (size_t i = 0; i < direct; ++i)
    a[i] = args[i];
  if (arg_count > 6u) {
    inst.extra_args =
        (int *)malloc((arg_count - 6u) * sizeof(*inst.extra_args));
    if (!inst.extra_args)
      return fail(L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, node, 0u,
                  "call argument vector allocation failed");
    for (size_t i = 6u; i < arg_count; ++i)
      inst.extra_args[i - 6u] = args[i];
    inst.extra_args_len = arg_count - 6u;
  }
  int dst = 0;
  if (!emit_ir(L, inst, node, 0u, &dst))
    return false;
  out->value = dst;
  out->kind = HIR_GRAPH_EMIT_KIND_VALUE;
  return true;
}

/* Map child-region imports through BIND_IMPORT bindings to parent port
 * values. Every import of a value-level child must be bound. */
static bool map_child_imports(Lower *L, HIRRegionId child, HIRNodeId parent) {
  size_t count = hir_graph_binding_count(L->graph);
  for (HIRBoundaryBindingId id = 0; id < (HIRBoundaryBindingId)count; ++id) {
    HIRBoundaryBindingDesc desc;
    if (hir_graph_binding(L->graph, id, &desc) != HIR_GRAPH_STATUS_OK)
      continue;
    if (desc.kind != HIR_GRAPH_BIND_IMPORT || desc.child_region != child)
      continue;
    HIREmitValue v = {0};
    if (!value_of_input(L, parent, desc.parent_port, &v))
      return false;
    L->port_value[desc.child_port] = v.value;
    L->port_kind[desc.child_port] = (uint8_t)v.kind;
  }
  return true;
}

/* Lower a value child region: bind imports, then drive the DFS from the
 * region normal exit. */
static bool lower_child_region(Lower *L, HIRRegionId child, HIRNodeId parent,
                               HIREmitValue *out) {
  if (!map_child_imports(L, child, parent))
    return false;
  HIRPortId exit_port = HIR_GRAPH_PORT_INVALID;
  if (!find_exit_port(L, child, HIR_GRAPH_EMIT_NORMAL_EXIT_ROLE, &exit_port))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, parent, 0u,
                "child region lacks a normal exit");
  return value_of_input(L, parent, exit_port, out);
}

static bool lower_let_like(Lower *L, HIRNodeId node) {
  HIRRegionId body = HIR_GRAPH_REGION_INVALID;
  if (!find_child_region(L, node, HIR_GRAPH_EMIT_BODY_ROLE, &body))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "let/borrow lacks a body region");
  HIREmitValue v = {0};
  if (!lower_child_region(L, body, node, &v))
    return false;
  record_result(L, node, &v);
  return true;
}

static bool lower_sequence(Lower *L, HIRNodeId node) {
  size_t count = node_port_group_count(L, node, 0u);
  HIREmitValue last = {0};
  if (count == 0) {
    ir_inst_t inst = {0};
    inst.op = IR_CONST_I64;
    int dst = 0;
    if (!emit_ir(L, inst, node, 0u, &dst))
      return false;
    last.value = dst;
    last.kind = HIR_GRAPH_EMIT_KIND_VALUE;
  }
  for (size_t i = 0; i < count; ++i) {
    HIRPortId item = HIR_GRAPH_PORT_INVALID;
    if (!node_port_by_ordinal(L, node, 0u, (uint32_t)i, &item))
      return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                  "sequence item missing");
    if (!value_of_input(L, node, item, &last))
      return false;
  }
  record_result(L, node, &last);
  return true;
}

static bool lower_if(Lower *L, HIRNodeId node) {
  HIRPortId condition = HIR_GRAPH_PORT_INVALID;
  if (!node_port_by_ordinal(L, node, 0u, 0u, &condition))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "if node lacks a condition port");
  HIREmitValue cond = {0};
  if (!value_of_input(L, node, condition, &cond))
    return false;

  HIRRegionId then_region = HIR_GRAPH_REGION_INVALID;
  HIRRegionId else_region = HIR_GRAPH_REGION_INVALID;
  if (!find_child_region(L, node, HIR_GRAPH_EMIT_THEN_ROLE, &then_region) ||
      !find_child_region(L, node, HIR_GRAPH_EMIT_ELSE_ROLE, &else_region))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "if node lacks branch regions");

  int64_t label_else = new_label(L);
  int64_t label_then = new_label(L);
  int64_t label_join = new_label(L);

  /* Taken when cond != 0, so the true branch is the explicit target and the
   * else branch is the physical fallthrough block. */
  ir_inst_t br_inst = {0};
  br_inst.op = IR_BR_IF;
  br_inst.a = cond.value;
  br_inst.imm = label_then;
  if (!emit_ir(L, br_inst, node, condition, NULL))
    return false;

  ir_inst_t label_inst = {0};
  label_inst.op = IR_LABEL;
  label_inst.imm = label_else;
  if (!emit_ir(L, label_inst, node, 0u, NULL))
    return false;

  HIREmitValue else_value = {0};
  if (!lower_child_region(L, else_region, node, &else_value))
    return false;

  ir_inst_t br_else = {0};
  br_else.op = IR_BR;
  br_else.imm = label_join;
  if (!emit_ir(L, br_else, node, 0u, NULL))
    return false;
  int64_t else_pred = current_block_label(L);

  label_inst.imm = label_then;
  if (!emit_ir(L, label_inst, node, 0u, NULL))
    return false;

  HIREmitValue then_value = {0};
  if (!lower_child_region(L, then_region, node, &then_value))
    return false;

  ir_inst_t br_then = {0};
  br_then.op = IR_BR;
  br_then.imm = label_join;
  if (!emit_ir(L, br_then, node, 0u, NULL))
    return false;
  int64_t then_pred = current_block_label(L);

  label_inst.imm = label_join;
  if (!emit_ir(L, label_inst, node, 0u, NULL))
    return false;

  ir_inst_t phi = {0};
  phi.op = IR_PHI;
  phi.phi_incoming =
      (ir_phi_incoming_t *)malloc(2u * sizeof(*phi.phi_incoming));
  if (!phi.phi_incoming)
    return fail(L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, node, 0u,
                "phi incoming allocation failed");
  phi.phi_incoming[0].predecessor_label = else_pred;
  phi.phi_incoming[0].value = else_value.value;
  phi.phi_incoming[1].predecessor_label = then_pred;
  phi.phi_incoming[1].value = then_value.value;
  phi.phi_incoming_len = 2u;
  int dst = 0;
  if (!emit_ir(L, phi, node, 0u, &dst)) {
    free(phi.phi_incoming);
    return false;
  }
  HIREmitValue result = {dst, then_value.kind};
  record_result(L, node, &result);
  return true;
}

/* Inline a single-use qtt.lambda at its apply site. */
static bool lower_lambda_inline(Lower *L, HIRNodeId lambda,
                                HIRPortId lambda_result,
                                const HIREmitValue *args, size_t arg_count,
                                HIREmitValue *out) {
  size_t use_count = 0;
  if (hir_graph_output_use_count(L->graph, lambda_result, &use_count) !=
          HIR_GRAPH_STATUS_OK ||
      use_count != 1u)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, lambda, lambda_result,
                "lambda inlining requires a single call site");
  HIRRegionId body = HIR_GRAPH_REGION_INVALID;
  if (!find_child_region(L, lambda, HIR_GRAPH_EMIT_BODY_ROLE, &body))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, lambda, 0u,
                "lambda lacks a body region");

  /* Bind captures through BIND_IMPORT; remaining imports are parameters,
   * bound to the call arguments in import ordinal order. */
  if (!map_child_imports(L, body, lambda))
    return false;

  size_t binding_count = hir_graph_binding_count(L->graph);
  size_t param_index = 0;
  size_t port_count = hir_graph_port_count(L->graph);
  size_t import_count = 0;
  for (HIRPortId p = 0; p < (HIRPortId)port_count; ++p) {
    HIRPortDesc pd;
    if (hir_graph_port(L->graph, p, &pd) != HIR_GRAPH_STATUS_OK)
      continue;
    if (pd.owner_kind != HIR_GRAPH_OWNER_REGION || pd.owner != (uint32_t)body ||
        pd.polarity != HIR_GRAPH_PORT_OUT ||
        pd.boundary_kind != HIR_GRAPH_BOUNDARY_IMPORT ||
        pd.type.sort != HIR_GRAPH_PORT_VALUE ||
        pd.type.phase != HIR_GRAPH_PHASE_RUNTIME)
      continue;
    ++import_count;
  }
  HIRPortId *imports =
      import_count ? (HIRPortId *)malloc(import_count * sizeof(*imports))
                   : NULL;
  HIRPortId *param_imports =
      import_count ? (HIRPortId *)malloc(import_count * sizeof(*param_imports))
                   : NULL;
  if (import_count && (!imports || !param_imports)) {
    free(imports);
    free(param_imports);
    return fail(L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, lambda, 0u,
                "lambda inlining allocation failed");
  }
  size_t idx = 0;
  size_t param_count = 0;
  for (HIRPortId p = 0; p < (HIRPortId)port_count; ++p) {
    HIRPortDesc pd;
    if (hir_graph_port(L->graph, p, &pd) != HIR_GRAPH_STATUS_OK)
      continue;
    if (pd.owner_kind != HIR_GRAPH_OWNER_REGION || pd.owner != (uint32_t)body ||
        pd.polarity != HIR_GRAPH_PORT_OUT ||
        pd.boundary_kind != HIR_GRAPH_BOUNDARY_IMPORT ||
        pd.type.sort != HIR_GRAPH_PORT_VALUE ||
        pd.type.phase != HIR_GRAPH_PHASE_RUNTIME)
      continue;
    if (idx >= import_count) {
      free(imports);
      free(param_imports);
      return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, lambda, p,
                  "lambda import count changed during lowering");
    }
    imports[idx++] = p;
  }
  if (idx != import_count) {
    free(imports);
    free(param_imports);
    return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, lambda, 0u,
                "lambda import count changed during lowering");
  }
  for (size_t i = 0; i < import_count; ++i) {
    bool bound = false;
    for (HIRBoundaryBindingId b = 0; b < (HIRBoundaryBindingId)binding_count;
         ++b) {
      HIRBoundaryBindingDesc bd;
      if (hir_graph_binding(L->graph, b, &bd) != HIR_GRAPH_STATUS_OK)
        continue;
      if (bd.kind == HIR_GRAPH_BIND_IMPORT && bd.child_region == body &&
          bd.child_port == imports[i]) {
        bound = true;
        break;
      }
    }
    if (!bound)
      param_imports[param_count++] = imports[i];
  }
  free(imports);
  for (size_t i = 0; i < param_count; ++i) {
    if (param_index >= arg_count) {
      free(param_imports);
      return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, lambda, 0u,
                  "lambda inlining parameter count exceeds apply arity");
    }
    L->port_value[param_imports[i]] = args[param_index].value;
    L->port_kind[param_imports[i]] = (uint8_t)args[param_index].kind;
    ++param_index;
  }
  free(param_imports);
  if (param_index != arg_count)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, lambda, 0u,
                "lambda inlining apply arity exceeds parameter count");
  HIRPortId exit_port = HIR_GRAPH_PORT_INVALID;
  if (!find_exit_port(L, body, HIR_GRAPH_EMIT_NORMAL_EXIT_ROLE, &exit_port))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, lambda, 0u,
                "lambda body lacks a normal exit");
  return value_of_input(L, lambda, exit_port, out);
}

static bool lower_apply(Lower *L, HIRNodeId node) {
  size_t operand_count = node_port_group_count(L, node, 0u);
  if (operand_count < 1u)
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "apply lacks operands");
  HIRPortId callee_port = HIR_GRAPH_PORT_INVALID;
  if (!node_port_by_ordinal(L, node, 0u, 0u, &callee_port))
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, 0u,
                "apply callee port missing");

  /* Detect the callee producer node directly; the callee operand carries a
   * closure/function value, not a scalar. */
  HIREdgeId edge;
  HIRPortId callee_source;
  if (hir_graph_input_def(L->graph, callee_port, &edge, &callee_source) !=
      HIR_GRAPH_STATUS_OK)
    return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, node, callee_port,
                "apply callee has no producer");
  HIRPortDesc callee_desc;
  if (!port_desc(L, callee_source, &callee_desc, NULL))
    return false;
  HIRNodeId callee = (HIRNodeId)callee_desc.owner;
  const char *callee_schema = port_owner_schema_name(L, callee_source);
  if (!callee_schema)
    return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, callee_port,
                "indirect callee is not representable");

  size_t arg_count = operand_count - 1u;
  HIREmitValue *args = NULL;
  if (arg_count) {
    args = (HIREmitValue *)calloc(arg_count, sizeof(*args));
    if (!args)
      return fail(L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, node, 0u,
                  "apply argument vector allocation failed");
    for (size_t i = 0; i < arg_count; ++i) {
      HIRPortId arg_port = HIR_GRAPH_PORT_INVALID;
      if (!node_port_by_ordinal(L, node, 0u, (uint32_t)i + 1u, &arg_port) ||
          !value_of_input(L, node, arg_port, &args[i])) {
        free(args);
        return false;
      }
    }
  }

  HIREmitValue result = {0};
  bool ok = false;
  if (strcmp(callee_schema, "qtt.global") == 0) {
    char symbol[64];
    if (!global_symbol_of(L, callee, symbol, sizeof(symbol))) {
      free(args);
      return fail(L, HIR_GRAPH_EMIT_MISSING_OPERAND, callee, 0u,
                  "callee global lacks module/binder identity");
    }
    int *arg_values = NULL;
    if (arg_count) {
      arg_values = (int *)malloc(arg_count * sizeof(*arg_values));
      if (!arg_values) {
        free(args);
        return fail(L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, node, 0u,
                    "callee argument allocation failed");
      }
      for (size_t i = 0; i < arg_count; ++i)
        arg_values[i] = args[i].value;
    }
    ok = lower_call(L, node, symbol, arg_count, arg_values, &result);
    free(arg_values);
  } else if (strcmp(callee_schema, "qtt.lambda") == 0) {
    ok =
        lower_lambda_inline(L, callee, callee_source, args, arg_count, &result);
  } else {
    ok = fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, callee_port,
              "unsupported callee core '%s'", callee_schema);
  }
  free(args);
  if (!ok)
    return false;
  record_result(L, node, &result);
  return true;
}

static bool lower_function_node(Lower *L, HIRNodeId node) {
  (void)L;
  (void)node;
  return true; /* qtt.function is the region marker; no runtime op. */
}

static bool lower_node(Lower *L, HIRNodeId node) {
  const char *name = schema_name_of(L, node);
  if (!name)
    return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, node, 0u,
                "node schema query failed");
  if (strcmp(name, "qtt.function") == 0)
    return lower_function_node(L, node);
  if (strcmp(name, "qtt.literal") == 0)
    return lower_literal(L, node);
  if (strcmp(name, "qtt.var") == 0)
    return lower_var(L, node);
  if (strcmp(name, "qtt.place") == 0)
    return lower_place(L, node);
  if (strcmp(name, "qtt.write") == 0)
    return lower_write(L, node);
  if (strcmp(name, "qtt.global") == 0)
    return lower_global(L, node);
  if (strcmp(name, "qtt.apply") == 0)
    return lower_apply(L, node);
  if (strcmp(name, "qtt.sequence") == 0)
    return lower_sequence(L, node);
  if (strcmp(name, "qtt.let") == 0 || strcmp(name, "qtt.borrow") == 0)
    return lower_let_like(L, node);
  if (strcmp(name, "qtt.if") == 0)
    return lower_if(L, node);
  /* Semantic authority was filtered at the whole-graph admission gate.
   * Reaching an unsupported node here remains a hard failure. */
  return fail(L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, node, 0u,
              "unsupported core schema '%s'", name);
}

/* ------------------------------------------------------------------ */
/* Root function lowering                                              */
/* ------------------------------------------------------------------ */

/* Root imports are pointer-valued function parameters. */
static bool lower_root_imports(Lower *L, HIRRegionId root,
                               HIRNodeId function_node) {
  size_t port_count = hir_graph_port_count(L->graph);
  size_t param_count = 0;
  for (HIRPortId p = 0; p < (HIRPortId)port_count; ++p) {
    HIRPortDesc pd;
    if (hir_graph_port(L->graph, p, &pd) != HIR_GRAPH_STATUS_OK)
      continue;
    if (pd.owner_kind == HIR_GRAPH_OWNER_REGION && pd.owner == (uint32_t)root &&
        pd.polarity == HIR_GRAPH_PORT_OUT &&
        pd.boundary_kind == HIR_GRAPH_BOUNDARY_IMPORT &&
        pd.type.sort == HIR_GRAPH_PORT_VALUE &&
        pd.type.phase == HIR_GRAPH_PHASE_RUNTIME)
      ++param_count;
  }
  if (param_count) {
    L->fn->param_count = param_count;
    L->fn->param_types =
        (ir_param_type_t *)calloc(param_count, sizeof(*L->fn->param_types));
    if (!L->fn->param_types)
      return fail(L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, function_node, 0u,
                  "parameter type vector allocation failed");
    size_t slot = 0;
    for (HIRPortId p = 0; p < (HIRPortId)port_count; ++p) {
      HIRPortDesc pd;
      if (hir_graph_port(L->graph, p, &pd) != HIR_GRAPH_STATUS_OK)
        continue;
      if (pd.owner_kind != HIR_GRAPH_OWNER_REGION ||
          pd.owner != (uint32_t)root || pd.polarity != HIR_GRAPH_PORT_OUT ||
          pd.boundary_kind != HIR_GRAPH_BOUNDARY_IMPORT ||
          pd.type.sort != HIR_GRAPH_PORT_VALUE ||
          pd.type.phase != HIR_GRAPH_PHASE_RUNTIME)
        continue;
      int addr = new_address_value(L, (int64_t)slot);
      if (addr < 0)
        return fail(L, HIR_GRAPH_EMIT_IR_ERROR, function_node, p,
                    "parameter slot address rejected");
      L->port_value[p] = addr;
      L->port_kind[p] = HIR_GRAPH_EMIT_KIND_ADDRESS;
      ++slot;
    }
  }
  return true;
}

static bool lower_root_region(Lower *L, HIRRegionId root,
                              HIRNodeId function_node) {
  HIRPortId exit_port = HIR_GRAPH_PORT_INVALID;
  if (!find_exit_port(L, root, HIR_GRAPH_EMIT_NORMAL_EXIT_ROLE, &exit_port))
    return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, function_node, 0u,
                "function root region lacks a normal exit");
  HIREmitValue result = {0};
  if (!value_of_input(L, function_node, exit_port, &result))
    return false;
  ir_inst_t ret = {0};
  ret.op = IR_RET;
  ret.a = result.value;
  return emit_ir(L, ret, function_node, exit_port, NULL);
}

static bool lower_function(Lower *L, HIRNodeId function_node) {
  HIRRegionId root = HIR_GRAPH_REGION_INVALID;
  if (!find_root_region(L, &root))
    return fail(L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, function_node, 0u,
                "function graph lacks a root region");
  if (!lower_root_imports(L, root, function_node) ||
      !lower_root_region(L, root, function_node))
    return false;
  ir_refresh_metadata(L->fn);
  return true;
}

/* ------------------------------------------------------------------ */
/* Emitter function top-level                                          */
/* ------------------------------------------------------------------ */

static int64_t current_block_label(Lower *L) {
  for (size_t i = L->fn->len; i > 0; --i) {
    const ir_inst_t *in = &L->fn->data[i - 1u];
    if (in->op == IR_LABEL)
      return in->imm;
  }
  return 0;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

bool hir_emit_lower(const HIRGraph *graph, const HIRSchemaRegistry *registry,
                    HIRNodeId function_node,
                    HIREmitConstantResolver resolve_constant,
                    void *constant_ctx, HIREmitSymbolResolver resolve_symbol,
                    void *symbol_ctx, HIREmitFunction **out_function,
                    HIREmitError *error) {
  if (out_function)
    *out_function = NULL;
  Lower L = {0};
  L.err = error;
  if (!graph || !registry || !out_function)
    return fail(&L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, HIR_GRAPH_NODE_INVALID, 0u,
                "invalid hir_emit_lower argument");

  /* An artifact's existence is not verification evidence: check the sealed
   * graph against its registry at every public runtime-projection boundary. */
  HIRVerifyError hir_error = {0};
  if (!hir_verify(graph, registry, &hir_error))
    return fail(&L, HIR_GRAPH_EMIT_VERIFICATION_FAILED, function_node, 0u,
                "HIR verifier rejected graph (%s)",
                hir_verify_code_name(hir_error.code));
  /* A value-only DFS cannot execute detached resource/effect protocol
   * transitions, effect handlers or quote staging. Reject the WHOLE graph,
   * including protocol nodes not reachable by a runtime value edge, rather
   * than silently erasing an observable source operation. */
  for (size_t node = 0; node < hir_graph_node_count(graph); ++node) {
    HIRNodeDesc description;
    if (hir_graph_node(graph, (HIRNodeId)node, &description) !=
        HIR_GRAPH_STATUS_OK)
      return fail(&L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, (HIRNodeId)node, 0u,
                  "graph node descriptor unavailable");
    const char *name = hir_schema_registry_name(registry, description.schema);
    if (!name)
      return fail(&L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, (HIRNodeId)node, 0u,
                  "graph node schema unavailable");
    if (strncmp(name, "qtt.resource.", 13u) == 0 ||
        strncmp(name, "qtt.effect.", 11u) == 0 ||
        strncmp(name, "qtt.resumption.", 15u) == 0 ||
        strcmp(name, "qtt.perform") == 0 || strcmp(name, "qtt.handle") == 0 ||
        strcmp(name, "qtt.quote") == 0)
      return fail(&L, HIR_GRAPH_EMIT_UNSUPPORTED_CORE, (HIRNodeId)node, 0u,
                  "runtime semantics for '%s' not lowered", name);
  }
  HIRNodeDesc function_desc;
  if (hir_graph_node(graph, function_node, &function_desc) !=
          HIR_GRAPH_STATUS_OK ||
      !hir_schema_registry_name(registry, function_desc.schema) ||
      strcmp(hir_schema_registry_name(registry, function_desc.schema),
             "qtt.function") != 0)
    return fail(&L, HIR_GRAPH_EMIT_INVALID_ARGUMENT, function_node, 0u,
                "entry node must be qtt.function");

  L.graph = graph;
  L.registry = registry;
  L.err = error;
  L.resolve_constant = resolve_constant;
  L.constant_ctx = constant_ctx;
  L.resolve_symbol = resolve_symbol;
  L.symbol_ctx = symbol_ctx;
  L.next_label = 1;

  size_t port_count = hir_graph_port_count(graph);
  size_t node_count = hir_graph_node_count(graph);
  if (port_count > SIZE_MAX / sizeof(*L.port_value) ||
      port_count > (SIZE_MAX - port_count * sizeof(*L.port_value)) /
                       sizeof(*L.port_kind) ||
      node_count > SIZE_MAX - port_count * (sizeof(*L.port_value) +
                                            sizeof(*L.port_kind)))
    return fail(&L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, function_node, 0u,
                "lowering state size overflow");
  L.port_value = (int *)malloc(port_count * sizeof(*L.port_value) +
                               port_count * sizeof(*L.port_kind) +
                               node_count * sizeof(*L.produced));
  if (!L.port_value) {
    bool ok =
        fail(&L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, HIR_GRAPH_NODE_INVALID, 0u,
             "lowering state allocation failed");
    return ok;
  }
  uint8_t *base = (uint8_t *)L.port_value;
  L.port_kind = (uint8_t *)(base + port_count * sizeof(*L.port_value));
  L.produced = L.port_kind + port_count;
  for (size_t i = 0; i < port_count; ++i) {
    L.port_value[i] = -1;
    L.port_kind[i] = HIR_GRAPH_EMIT_KIND_NONE;
  }
  memset(L.produced, 0, node_count * sizeof(*L.produced));

  L.fn = (ir_func_t *)calloc(1, sizeof(*L.fn));
  if (!L.fn) {
    free(L.port_value);
    return fail(&L, HIR_GRAPH_EMIT_ALLOCATION_FAILURE, HIR_GRAPH_NODE_INVALID,
                0u, "emitter function allocation failed");
  }

  if (!lower_function(&L, function_node)) {
    ir_func_free(L.fn);
    free(L.port_value);
    return false;
  }
  char ir_error[256] = {0};
  if (!ir_verify(L.fn, ir_error, sizeof(ir_error))) {
    ir_func_free(L.fn);
    free(L.port_value);
    return fail(&L, HIR_GRAPH_EMIT_IR_ERROR, function_node, 0u,
                "output IR verifier rejected lowering: %.120s", ir_error);
  }

  if (L.err)
    L.err->code = HIR_GRAPH_EMIT_OK;
  free(L.port_value);
  *out_function = (HIREmitFunction *)L.fn;
  return true;
}

const char *hir_emit_code_name(HIREmitCode code) {
  switch (code) {
  case HIR_GRAPH_EMIT_OK:
    return "ok";
  case HIR_GRAPH_EMIT_INVALID_ARGUMENT:
    return "invalid argument";
  case HIR_GRAPH_EMIT_UNSUPPORTED_CORE:
    return "unsupported core";
  case HIR_GRAPH_EMIT_MISSING_OPERAND:
    return "missing operand";
  case HIR_GRAPH_EMIT_IR_ERROR:
    return "IR error";
  case HIR_GRAPH_EMIT_ALLOCATION_FAILURE:
    return "allocation failure";
  case HIR_GRAPH_EMIT_VERIFICATION_FAILED:
    return "verification failed";
  }
  return "unknown";
}

size_t hir_format_emit_error(const HIREmitError *error, char *buffer,
                             size_t buffer_size) {
  if (!buffer || buffer_size == 0)
    return 0;
  if (!error) {
    snprintf(buffer, buffer_size, "no error");
    return strlen(buffer);
  }
  if (error->port != 0 || error->node != HIR_GRAPH_NODE_INVALID) {
    snprintf(buffer, buffer_size, "HIR emit %s (node %u port %u): %s",
             hir_emit_code_name(error->code), (unsigned)(uint32_t)error->node,
             (unsigned)error->port, error->detail);
  } else {
    snprintf(buffer, buffer_size, "HIR emit %s: %s",
             hir_emit_code_name(error->code), error->detail);
  }
  return strlen(buffer);
}

static bool fail(Lower *L, HIREmitCode code, HIRNodeId node, uint32_t port,
                 const char *fmt, ...) {
  if (!L || !L->err) {
    if (!L)
      return false;
    return false;
  }
  L->err->code = code;
  L->err->node = node;
  L->err->port = port;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(L->err->detail, sizeof(L->err->detail), fmt, ap);
  va_end(ap);
  return false;
}
