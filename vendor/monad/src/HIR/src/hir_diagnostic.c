#include "HIR/graph.h"

#include <stdio.h>

const char *hir_verify_code_name(HIRVerifyCode code) {
  switch (code) {
  case HIR_GRAPH_VERIFY_OK:
    return "ok";
  case HIR_GRAPH_VERIFY_ALLOCATION_FAILURE:
    return "allocation-failure";
  case HIR_GRAPH_VERIFY_SCHEMA_REGISTRY_NOT_FROZEN:
    return "schema-registry-not-frozen";
  case HIR_GRAPH_VERIFY_SCHEMA_DIGEST_MISMATCH:
    return "schema-digest-mismatch";
  case HIR_GRAPH_VERIFY_HANDLE_RANGE:
    return "handle-range";
  case HIR_GRAPH_VERIFY_ROOT_REGION_COUNT:
    return "root-region-count";
  case HIR_GRAPH_VERIFY_ROOT_HAS_PARENT:
    return "root-has-parent";
  case HIR_GRAPH_VERIFY_ROOT_HAS_OWNER:
    return "root-has-owner";
  case HIR_GRAPH_VERIFY_NONROOT_MISSING_PARENT:
    return "nonroot-missing-parent";
  case HIR_GRAPH_VERIFY_NONROOT_MISSING_OWNER:
    return "nonroot-missing-owner";
  case HIR_GRAPH_VERIFY_REGION_OWNER_MISMATCH:
    return "region-owner-mismatch";
  case HIR_GRAPH_VERIFY_CHILD_ROLE_CARDINALITY:
    return "child-role-cardinality";
  case HIR_GRAPH_VERIFY_NODE_REGION_MISMATCH:
    return "node-region-mismatch";
  case HIR_GRAPH_VERIFY_NODE_SCHEMA_RANGE:
    return "node-schema-range";
  case HIR_GRAPH_VERIFY_NODE_PORT_COUNT:
    return "node-port-count";
  case HIR_GRAPH_VERIFY_NODE_PORT_SCHEMA_MISMATCH:
    return "node-port-schema-mismatch";
  case HIR_GRAPH_VERIFY_PORT_OWNER_RANGE:
    return "port-owner-range";
  case HIR_GRAPH_VERIFY_PORT_OWNER_REGION_MISMATCH:
    return "port-owner-region-mismatch";
  case HIR_GRAPH_VERIFY_REGION_IMPORT_POLARITY:
    return "region-import-polarity";
  case HIR_GRAPH_VERIFY_REGION_EXIT_POLARITY:
    return "region-exit-polarity";
  case HIR_GRAPH_VERIFY_EDGE_REGION_RANGE:
    return "edge-region-range";
  case HIR_GRAPH_VERIFY_EDGE_SOURCE_RANGE:
    return "edge-source-range";
  case HIR_GRAPH_VERIFY_EDGE_TARGET_RANGE:
    return "edge-target-range";
  case HIR_GRAPH_VERIFY_EDGE_SOURCE_POLARITY:
    return "edge-source-polarity";
  case HIR_GRAPH_VERIFY_EDGE_TARGET_POLARITY:
    return "edge-target-polarity";
  case HIR_GRAPH_VERIFY_EDGE_TYPE_MISMATCH:
    return "edge-type-mismatch";
  case HIR_GRAPH_VERIFY_EDGE_CROSSES_REGION:
    return "edge-crosses-region";
  case HIR_GRAPH_VERIFY_INPUT_PRODUCER_COUNT:
    return "input-producer-count";
  case HIR_GRAPH_VERIFY_LINEAR_CONSUMER_COUNT:
    return "linear-consumer-count";
  case HIR_GRAPH_VERIFY_AFFINE_CONSUMER_COUNT:
    return "affine-consumer-count";
  case HIR_GRAPH_VERIFY_ERASURE_ESCAPE:
    return "erasure-escape";
  case HIR_GRAPH_VERIFY_EXIT_REGION_RANGE:
    return "exit-region-range";
  case HIR_GRAPH_VERIFY_EXIT_PORT_MISMATCH:
    return "exit-port-mismatch";
  case HIR_GRAPH_VERIFY_BINDING_RANGE:
    return "binding-range";
  case HIR_GRAPH_VERIFY_BINDING_OWNER_MISMATCH:
    return "binding-owner-mismatch";
  case HIR_GRAPH_VERIFY_BINDING_ROLE_MISMATCH:
    return "binding-role-mismatch";
  case HIR_GRAPH_VERIFY_BINDING_DIRECTION:
    return "binding-direction";
  case HIR_GRAPH_VERIFY_BINDING_TYPE_MISMATCH:
    return "binding-type-mismatch";
  case HIR_GRAPH_VERIFY_CHILD_INTERFACE_DUPLICATE:
    return "child-interface-duplicate";
  case HIR_GRAPH_VERIFY_CHILD_INTERFACE_MISMATCH:
    return "child-interface-mismatch";
  case HIR_GRAPH_VERIFY_INTERNAL_INCONSISTENCY:
    return "internal-inconsistency";
  }
  return "unknown";
}

size_t hir_format_verify_error(const HIRVerifyError *error, char *buffer,
                               size_t buffer_size) {
  int n;
  if (!error)
    return 0u;
  n = snprintf(
      buffer, buffer_size,
      "HIR verifier: %s object=%u:%u related=%u:%u expected=%llu actual=%llu",
      hir_verify_code_name(error->code), (unsigned)error->object_kind,
      (unsigned)error->object_id, (unsigned)error->related_kind,
      (unsigned)error->related_id, (unsigned long long)error->expected,
      (unsigned long long)error->actual);
  if (n < 0)
    return 0u;
  return (size_t)n;
}
