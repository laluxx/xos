#ifndef HIR_GRAPH_TEST_QTT_SEMANTIC_IR_H
#define HIR_GRAPH_TEST_QTT_SEMANTIC_IR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct Type Type;
typedef struct AST AST;
typedef struct QttGradeExpr QttGradeExpr;
typedef struct QttEffectRow QttEffectRow;
typedef struct QttUsageContext QttUsageContext;
typedef struct QttSignatureEnv QttSignatureEnv;

typedef struct { uint64_t module_id, binder_id; } QttCoreVar;
#define QTT_PLACE_MAX_DEPTH 8
typedef struct {
    QttCoreVar root;
    uint64_t projection_id;
    uint32_t projection_path[QTT_PLACE_MAX_DEPTH];
    uint8_t projection_depth;
} QttPlace;

typedef enum { QTT_LOAN_SHARED, QTT_LOAN_EXCLUSIVE } QttLoanKind;
typedef enum {
    QTT_CORE_RESUMPTION_ABORTIVE, QTT_CORE_RESUMPTION_ONE_SHOT,
    QTT_CORE_RESUMPTION_MULTI_SHOT, QTT_CORE_RESUMPTION_UNRESTRICTED,
} QttCoreResumptionClass;
typedef enum {
    QTT_CORE_LITERAL, QTT_CORE_GLOBAL, QTT_CORE_VAR, QTT_CORE_LAMBDA,
    QTT_CORE_APPLY, QTT_CORE_LET, QTT_CORE_IF, QTT_CORE_SEQUENCE,
    QTT_CORE_PLACE, QTT_CORE_WRITE, QTT_CORE_BORROW, QTT_CORE_PERFORM,
    QTT_CORE_HANDLE, QTT_CORE_QUOTE,
} QttCoreKind;

typedef struct QttCoreNode QttCoreNode;
struct QttCoreNode {
    QttCoreKind kind;
    const Type *type;
    const AST *source;
    int line, column;
    union {
        QttCoreVar var;
        struct { const char *name; } global;
        struct { QttCoreVar *params; const Type **param_types; size_t param_count; QttCoreNode *body; } lambda;
        struct { QttCoreNode *callee; QttCoreNode **arguments; size_t argument_count; } apply;
        struct { QttCoreVar binding; QttCoreNode *value; QttCoreNode *body; } let;
        struct { QttCoreNode *condition; QttCoreNode *then_branch; QttCoreNode *else_branch; } conditional;
        struct { QttCoreNode **items; size_t count; } sequence;
        QttPlace place;
        struct { QttPlace place; QttCoreNode *value; } write;
        struct { QttCoreVar binding; QttCoreVar parent; QttPlace place; QttLoanKind loan_kind; QttCoreNode *body; } borrow;
        struct { const char *effect_name; uint64_t capability_id; uint64_t constructor_id; struct { uint64_t finite; bool is_omega; } resumption; bool scoped; QttCoreNode *argument; } perform;
        struct { const char *profile_name; uint64_t capability_id; QttCoreResumptionClass resumption_class; bool deep; char *portable_proof; QttCoreNode *selected_operation; bool abortive_context_safe; QttCoreNode *computation; QttCoreNode *clause; } handle;
    };
};

typedef struct { uint64_t value; } QttTypeId;
typedef struct { uint64_t finite; bool is_omega; } QttQuantity;

typedef enum { QTT_REP_IMMEDIATE, QTT_REP_INLINE, QTT_REP_OWNED_HEAP, QTT_REP_FOREIGN, QTT_REP_UNKNOWN } QttRepresentation;
typedef enum { QTT_SEMANTIC_CAPABILITY_NONE, QTT_SEMANTIC_CAPABILITY_OWNED, QTT_SEMANTIC_CAPABILITY_BORROWED, QTT_SEMANTIC_CAPABILITY_SHARED, QTT_SEMANTIC_CAPABILITY_ERASED, QTT_SEMANTIC_CAPABILITY_UNKNOWN } QttSemanticCapability;
typedef enum { QTT_SEMANTIC_GRADE_RESULT_DEMAND, QTT_SEMANTIC_GRADE_ALIAS_TRANSFER, QTT_SEMANTIC_GRADE_CONSTRUCTION, QTT_SEMANTIC_GRADE_INVOCATION } QttSemanticGradeRole;
typedef enum { QTT_CLOSURE_STORAGE_UNKNOWN, QTT_CLOSURE_STORAGE_UNIQUE, QTT_CLOSURE_STORAGE_SHARED } QttClosureStorage;
typedef enum { QTT_CLOSURE_FIELD_RELEASE, QTT_CLOSURE_FIELD_MOVE_OUT, QTT_CLOSURE_FIELD_EXIT_UNSUPPORTED } QttClosureFieldExit;
typedef enum { QTT_RESOURCE_ALLOC, QTT_RESOURCE_BORROW, QTT_RESOURCE_ALIAS, QTT_RESOURCE_END_ALIAS, QTT_RESOURCE_MOVE, QTT_RESOURCE_MOVE_PLACE, QTT_RESOURCE_MOVE_ALIAS, QTT_RESOURCE_WRITE_ALIAS, QTT_RESOURCE_DROP, QTT_RESOURCE_DUP, QTT_RESOURCE_REHOME, QTT_RESOURCE_REPLACE, QTT_RESOURCE_BRANCH } QttResourceOpKind;
typedef struct QttResourceBlock QttResourceBlock;
typedef struct {
    QttResourceOpKind kind; QttCoreVar var, target, parent_alias; QttPlace place;
    QttRepresentation representation; QttLoanKind loan_kind;
    struct { QttResourceBlock *then_block; QttResourceBlock *else_block; } branch;
} QttResourceOp;
struct QttResourceBlock { QttResourceOp *ops; size_t count; };
typedef enum { QTT_CALL_VALUE, QTT_CALL_BORROW, QTT_CALL_MOVE } QttCallTransfer;
typedef enum { QTT_SEMANTIC_EDGE_THEN, QTT_SEMANTIC_EDGE_ELSE } QttSemanticEdgeArm;
typedef enum { QTT_EFFECT_CONSTRAINT_VALID = 0 } QttEffectConstraintResult;
typedef enum {
    QTT_CORE_EFFECT_RUNTIME_INVALID,
    QTT_CORE_EFFECT_RUNTIME_ABORTIVE_DIRECT,
    QTT_CORE_EFFECT_RUNTIME_ONE_SHOT_LINEAR,
    QTT_CORE_EFFECT_RUNTIME_UNSUPPORTED_MULTI_SHOT,
} QttCoreEffectRuntimePolicy;
QttCoreEffectRuntimePolicy qtt_core_effect_runtime_policy(const QttCoreNode *handle);

typedef struct { size_t branch_ordinal; bool else_arm; } QttControlPathStep;
typedef struct { uint64_t domain, identity; } QttNominalAuthority;
typedef struct { uint64_t module_id, name_hash; const char *name; } QttCallableId;
typedef struct { int mode, origin; QttTypeId type_id; QttRepresentation representation; QttNominalAuthority nominal_authority; } QttResultContract;
typedef struct { uint64_t type_fingerprint, plan_fingerprint; } QttDestructorId;
typedef struct { QttDestructorId id; void *plan; } QttDestructorDescriptor;
typedef struct { QttDestructorId destructor; QttPlace root; QttPlace *evacuated; size_t evacuated_count; uint64_t certificate_fingerprint; } QttDropMaskCertificate;
typedef struct { QttClosureStorage storage; int reason; size_t occurrence_count, direct_callee_count, external_capture_use_count, live_after_capture_use_count, released_capture_count, moved_out_capture_count, unsupported_exit_capture_count; } QttClosurePolicyEvidence;

typedef struct {
    size_t node_index; uint64_t module_id, binder_id; QttSemanticGradeRole role; QttGradeExpr *expression;
} QttSemanticGradeEvidence;
typedef struct { QttCoreVar var; QttTypeId type_id; QttDestructorDescriptor *descriptor; QttDropMaskCertificate *mask; } QttSemanticDestructorEvidence;
typedef struct {
    size_t node_index; uint64_t closure_id; size_t ordinal; QttCoreVar source; QttTypeId type_id; const Type *type;
    QttRepresentation representation; QttClosureStorage storage; QttClosureFieldExit exit; QttDestructorDescriptor *descriptor;
} QttSemanticClosureFieldEvidence;
typedef struct {
    size_t ordinal; QttResourceOpKind kind; QttCoreVar var, target; QttPlace place; QttRepresentation representation;
    QttLoanKind loan_kind; QttSemanticCapability before, after, target_after; QttControlPathStep *control_path; size_t control_path_count;
} QttSemanticCapabilityTransition;
typedef struct {
    size_t branch_ordinal; QttSemanticEdgeArm arm; size_t transition_offset, transition_count, entry_live_count, exit_live_count;
    uint64_t entry_context_fingerprint, exit_context_fingerprint;
} QttSemanticCapabilityEdge;
typedef struct {
    size_t node_index, call_ordinal; QttCallableId callable; uint64_t contract_fingerprint; QttCallTransfer *argument_transfers;
    QttRepresentation *argument_representations; QttTypeId *argument_type_ids; QttNominalAuthority *argument_nominal_authorities;
    QttCoreVar *source_vars; size_t argument_count; QttResultContract result; QttCoreVar result_resource;
    QttControlPathStep *control_path; size_t control_path_count;
} QttSemanticCallEvidence;

typedef struct {
    QttCoreKind kind; const QttCoreNode *source; size_t subtree_size; QttCoreVar var; QttCoreVar parent_loan; QttPlace place;
    QttLoanKind loan_kind; QttTypeId type_id; QttSemanticGradeRole grade_role; QttEffectRow *effects; QttRepresentation representation;
    QttSemanticCapability capability; uint64_t effect_constructor_id, effect_capability_id; size_t grade_offset, grade_count;
    uint64_t closure_id; QttClosurePolicyEvidence closure_policy; uint64_t instance_id, callee_closure_id; size_t domain_count;
} QttSemanticNode;

typedef struct {
    bool present; uint64_t authority_fingerprint, row_fingerprint, constraint_fingerprint; size_t constraint_count;
    QttEffectConstraintResult constraint_result;
} QttSemanticEffectJudgment;

typedef enum {
    QTT_SEMANTIC_IR_VALID, QTT_SEMANTIC_IR_SOURCE_MISMATCH, QTT_SEMANTIC_IR_SHAPE_MISMATCH,
    QTT_SEMANTIC_IR_KIND_MISMATCH, QTT_SEMANTIC_IR_PROVENANCE_MISMATCH, QTT_SEMANTIC_IR_TYPE_MISMATCH,
    QTT_SEMANTIC_IR_GRADE_ROLE_MISMATCH, QTT_SEMANTIC_IR_EFFECT_MISMATCH, QTT_SEMANTIC_IR_EFFECT_AUTHORITY_MISMATCH,
    QTT_SEMANTIC_IR_GRADE_EVIDENCE_MISMATCH, QTT_SEMANTIC_IR_CALL_EVIDENCE_MISMATCH,
    QTT_SEMANTIC_IR_REPRESENTATION_MISMATCH, QTT_SEMANTIC_IR_CAPABILITY_MISMATCH,
    QTT_SEMANTIC_IR_RESOURCE_EVIDENCE_MISMATCH, QTT_SEMANTIC_IR_DESTRUCTOR_EVIDENCE_MISMATCH,
    QTT_SEMANTIC_IR_CAPABILITY_TRANSITION_MISMATCH, QTT_SEMANTIC_IR_CAPABILITY_EDGE_MISMATCH,
    QTT_SEMANTIC_IR_CLOSURE_POLICY_MISMATCH, QTT_SEMANTIC_IR_CLOSURE_FIELD_MISMATCH,
} QttSemanticIrValidation;

typedef struct QttSemanticFunction QttSemanticFunction;

QttSemanticIrValidation qtt_semantic_ir_verify(const QttSemanticFunction *, const QttCoreNode *);
size_t qtt_semantic_ir_node_count(const QttSemanticFunction *);
QttSemanticNode *qtt_semantic_ir_nodes(QttSemanticFunction *);
size_t qtt_semantic_ir_evidence_count(const QttSemanticFunction *);
QttSemanticGradeEvidence *qtt_semantic_ir_evidence(QttSemanticFunction *);
QttResourceBlock *qtt_semantic_ir_resources(QttSemanticFunction *);
size_t qtt_semantic_ir_destructor_count(const QttSemanticFunction *);
QttSemanticDestructorEvidence *qtt_semantic_ir_destructors(QttSemanticFunction *);
size_t qtt_semantic_ir_transition_count(const QttSemanticFunction *);
QttSemanticCapabilityTransition *qtt_semantic_ir_transitions(QttSemanticFunction *);
size_t qtt_semantic_ir_edge_count(const QttSemanticFunction *);
QttSemanticCapabilityEdge *qtt_semantic_ir_edges(QttSemanticFunction *);
size_t qtt_semantic_ir_call_count(const QttSemanticFunction *);
QttSemanticCallEvidence *qtt_semantic_ir_calls(QttSemanticFunction *);
size_t qtt_semantic_ir_closure_field_count(const QttSemanticFunction *);
QttSemanticClosureFieldEvidence *qtt_semantic_ir_closure_fields(QttSemanticFunction *);
bool qtt_semantic_ir_solved_usage_for(QttSemanticFunction *, QttCoreVar, QttQuantity *);
const QttCoreNode *qtt_semantic_ir_source(const QttSemanticFunction *);
uint64_t qtt_semantic_ir_module_id(const QttSemanticFunction *);
const QttSemanticEffectJudgment *qtt_semantic_ir_effect_judgment(const QttSemanticFunction *);

#endif
