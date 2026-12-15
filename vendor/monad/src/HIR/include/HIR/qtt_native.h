#ifndef HIR_QTT_NATIVE_H
#define HIR_QTT_NATIVE_H

#include "HIR/graph.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Native Monad QTT -> HIR graph bridge.
 *
 * This header deliberately forward-declares QttSemanticFunction so the HIR
 * graph kernel remains QTT-independent. `integration/hir_qtt_native.c` is
 * compiled inside the Monad compiler (or with QTT_ROOT supplied to the
 * standalone check) and includes qtt/semantic_ir.h directly.
 */
typedef struct QttSemanticFunction QttSemanticFunction;

#define HIR_GRAPH_QTT_ROLE_BODY UINT64_C(0x71d4607f3d69fd5d)
#define HIR_GRAPH_QTT_ROLE_THEN UINT64_C(0x3f3b918737c88996)
#define HIR_GRAPH_QTT_ROLE_ELSE UINT64_C(0xd8e94d65d06a3cab)
#define HIR_GRAPH_QTT_ROLE_COMPUTATION UINT64_C(0xc41cadb30ae13f72)
#define HIR_GRAPH_QTT_ROLE_CLAUSE UINT64_C(0xcbd8537de49cb7a5)
#define HIR_GRAPH_QTT_ROLE_NORMAL_EXIT UINT64_C(0x9ae61bb7f41a09e8)
#define HIR_GRAPH_QTT_ROLE_VALUE_EDGE UINT64_C(0x9dd754906f64dd70)
#define HIR_GRAPH_QTT_ROLE_RESOURCE UINT64_C(0x86498a46f06b94d1)
#define HIR_GRAPH_QTT_ROLE_EFFECT UINT64_C(0x4b9a2192a62e7551)
#define HIR_GRAPH_QTT_ROLE_PROTOCOL_EDGE UINT64_C(0x89d8af6d0f08c7f4)

/* Stable proof-object kinds used by the native bridge. */
#define HIR_GRAPH_QTT_PROOF_GRADE UINT64_C(0x8a9390ee2d752bb7)
#define HIR_GRAPH_QTT_PROOF_DESTRUCTOR UINT64_C(0xb9db68c6dd7741b1)
#define HIR_GRAPH_QTT_PROOF_TRANSITION UINT64_C(0xa7da285349043ccb)
#define HIR_GRAPH_QTT_PROOF_BRANCH_EDGE UINT64_C(0x4a77ed8a085999c8)
#define HIR_GRAPH_QTT_PROOF_CALL UINT64_C(0xa3b1bb79f372a04f)
#define HIR_GRAPH_QTT_PROOF_CLOSURE UINT64_C(0xe254fc94b36a7f1e)
#define HIR_GRAPH_QTT_PROOF_EFFECT_ROOT UINT64_C(0x296e42423f0363ba)

/* Stable attribute keys. Scalar payloads are canonical big-endian bytes. */
#define HIR_GRAPH_QTT_ATTR_SEMANTIC_INDEX UINT64_C(0x8ee40419809813d8)
#define HIR_GRAPH_QTT_ATTR_CORE_KIND UINT64_C(0x23c5c52eac4881e0)
#define HIR_GRAPH_QTT_ATTR_REPRESENTATION UINT64_C(0xe48864599238e37d)
#define HIR_GRAPH_QTT_ATTR_CAPABILITY UINT64_C(0xccb0ddb42bc2ed2f)
#define HIR_GRAPH_QTT_ATTR_GRADE_ROLE UINT64_C(0xe1d67fd77cba303e)
#define HIR_GRAPH_QTT_ATTR_MODULE_ID UINT64_C(0x209c014fabfe8a31)
#define HIR_GRAPH_QTT_ATTR_BINDER_ID UINT64_C(0xc722773e754b534b)
#define HIR_GRAPH_QTT_ATTR_LINE UINT64_C(0x994f6768c36ab76d)
#define HIR_GRAPH_QTT_ATTR_COLUMN UINT64_C(0x4ae41ca3ee9568a8)
#define HIR_GRAPH_QTT_ATTR_EFFECT_CONSTRUCTOR UINT64_C(0x5f3b1aa30ec7ba6d)
#define HIR_GRAPH_QTT_ATTR_EFFECT_CAPABILITY UINT64_C(0x3034959ca8e44021)
#define HIR_GRAPH_QTT_ATTR_CLOSURE_ID UINT64_C(0x56aaacfd13ad33b9)
#define HIR_GRAPH_QTT_ATTR_INSTANCE_ID UINT64_C(0xb6b24a0c9d0fd614)
#define HIR_GRAPH_QTT_ATTR_PROOF_REF UINT64_C(0x1d57aaf75899ec46)
#define HIR_GRAPH_QTT_ATTR_RESOURCE_KIND UINT64_C(0xc66354084dcb0ce1)
#define HIR_GRAPH_QTT_ATTR_TRANSITION_ORDINAL UINT64_C(0xbe619428c7777ef0)
#define HIR_GRAPH_QTT_ATTR_BRANCH_ORDINAL UINT64_C(0x04d4cf7f2e5b9cb1)
#define HIR_GRAPH_QTT_ATTR_LOAN_KIND UINT64_C(0x2f2804081115703a)
#define HIR_GRAPH_QTT_ATTR_AUTHORITY_PAYLOAD UINT64_C(0xa96c1e238210dd31)
#define HIR_GRAPH_QTT_ATTR_RESUMPTION_CLASS UINT64_C(0xb21fcf41b4db75d4)
#define HIR_GRAPH_QTT_ATTR_EFFECT_RUNTIME_POLICY UINT64_C(0xa7f45d0763b581ee)
#define HIR_GRAPH_QTT_ATTR_TARGET_MODULE_ID UINT64_C(0xda0f0dd36e2aaaab)
#define HIR_GRAPH_QTT_ATTR_TARGET_BINDER_ID UINT64_C(0x0f126d2473c8e215)
#define HIR_GRAPH_QTT_ATTR_TARGET_AUTHORITY_PAYLOAD UINT64_C(0x0f0cd22738177cb1)
#define HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_MODULE_ID UINT64_C(0x92dd12a36fc1162e)
#define HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_BINDER_ID UINT64_C(0x3317a3b07b3d937c)
#define HIR_GRAPH_QTT_ATTR_PARENT_ALIAS_AUTHORITY_PAYLOAD                      \
  UINT64_C(0x9243a749b8353033)
#define HIR_GRAPH_QTT_ATTR_PLACE UINT64_C(0x479104998a30e647)

typedef enum HIRQttNativeCode {
  HIR_GRAPH_QTT_NATIVE_OK = 0,
  HIR_GRAPH_QTT_NATIVE_INVALID_ARGUMENT,
  HIR_GRAPH_QTT_NATIVE_QTT_REJECTED,
  HIR_GRAPH_QTT_NATIVE_SOURCE_MISMATCH,
  HIR_GRAPH_QTT_NATIVE_UNSUPPORTED_CORE,
  HIR_GRAPH_QTT_NATIVE_MISSING_BINDING,
  HIR_GRAPH_QTT_NATIVE_RESOURCE_PROTOCOL_MISMATCH,
  HIR_GRAPH_QTT_NATIVE_EFFECT_PROTOCOL_MISMATCH,
  HIR_GRAPH_QTT_NATIVE_ALLOCATION_FAILURE,
  HIR_GRAPH_QTT_NATIVE_GRAPH_FAILURE,
  HIR_GRAPH_QTT_NATIVE_VERIFY_FAILURE
} HIRQttNativeCode;

typedef struct HIRQttNativeError {
  HIRQttNativeCode code;
  size_t semantic_node_index;
  uint32_t qtt_validation;
  HIRStatus hir_status;
  HIRVerifyError verify_error;
} HIRQttNativeError;

typedef struct HIRQttNativeAuthority {
  uint64_t module_id;
  uint64_t binder_id;
  HIRTypeId payload;
} HIRQttNativeAuthority;

typedef struct HIRQttNativeArtifact {
  HIRSchemaRegistry *registry;
  HIRGraph *graph;
  HIRNodeId function_node;
  HIRNodeId *semantic_nodes;
  size_t semantic_node_count;
  HIRNodeId *effect_nodes;
  size_t effect_node_count;
  HIRNodeId *transition_nodes;
  size_t transition_node_count;
  HIRNodeId *branch_nodes;
  size_t branch_node_count;
  HIRQttNativeAuthority *authorities;
  size_t authority_count;
} HIRQttNativeArtifact;

bool hir_qtt_native_lower(QttSemanticFunction *function,
                          HIRQttNativeArtifact **out_artifact,
                          HIRQttNativeError *error);
void hir_qtt_native_artifact_destroy(HIRQttNativeArtifact *artifact);

/* Re-check a sealed native artifact using both the generic HIR graph kernel and
 * QTT-dialect protocol invariants. This does not consult QTT source state. */
bool hir_qtt_native_verify_artifact(const HIRQttNativeArtifact *artifact,
                                    HIRQttNativeError *error);

bool hir_qtt_native_semantic_node(const HIRQttNativeArtifact *artifact,
                                  size_t semantic_node_index,
                                  HIRNodeId *out_node);
bool hir_qtt_native_effect_node(const HIRQttNativeArtifact *artifact,
                                size_t semantic_node_index,
                                HIRNodeId *out_node);
bool hir_qtt_native_transition_node(const HIRQttNativeArtifact *artifact,
                                    size_t transition_index,
                                    HIRNodeId *out_node);
bool hir_qtt_native_branch_node(const HIRQttNativeArtifact *artifact,
                                size_t branch_ordinal, HIRNodeId *out_node);
size_t hir_qtt_native_authority_count(const HIRQttNativeArtifact *artifact);
bool hir_qtt_native_authority(const HIRQttNativeArtifact *artifact,
                              size_t authority_index,
                              HIRQttNativeAuthority *out_authority);

const char *hir_qtt_native_code_name(HIRQttNativeCode code);
size_t hir_format_qtt_native_error(const HIRQttNativeError *error, char *buffer,
                                   size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* HIR_QTT_NATIVE_H */
