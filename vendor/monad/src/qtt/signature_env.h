#ifndef MONAD_QTT_SIGNATURE_ENV_H
#define MONAD_QTT_SIGNATURE_ENV_H

#include "signature.h"

typedef struct {
    uint64_t module_id;
    uint64_t name_hash;
    const char *name;
} QttCallableId;

typedef struct QttSignatureEnv QttSignatureEnv;

typedef enum {
    QTT_SIGNATURE_ENV_OK,
    QTT_SIGNATURE_ENV_OUT_OF_MEMORY,
    QTT_SIGNATURE_ENV_DUPLICATE,
    QTT_SIGNATURE_ENV_STALE_SIGNATURE,
    QTT_SIGNATURE_ENV_NON_CANONICAL,
} QttSignatureEnvError;

QttSignatureEnv *qtt_signature_env_new(QttTypeArena *types);
void qtt_signature_env_free(QttSignatureEnv *env);
size_t qtt_signature_env_count(const QttSignatureEnv *env);

QttSignatureEnvError qtt_signature_env_register(
    QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    QttFunctionSignature *signature,
    QttCallableId *id);
QttSignatureEnvError qtt_signature_env_register_with_hash(
    QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    uint64_t name_hash,
    QttFunctionSignature *signature,
    QttCallableId *id);

QttFunctionSignature *qtt_signature_env_lookup(
    const QttSignatureEnv *env,
    uint64_t module_id,
    const char *name);
QttFunctionSignature *qtt_signature_env_lookup_id(
    const QttSignatureEnv *env,
    QttCallableId id);
bool qtt_signature_env_resolve(
    const QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    QttCallableId *id,
    QttFunctionSignature **signature);
bool qtt_callable_id_equal(QttCallableId left, QttCallableId right);

/* Strict scalar primitives (arithmetic, comparison, logic) are compiler-owned
 * closed callables with no source lambda.  Their canonical ownership contracts
 * are interned into a module's signature environment keyed by the call-site
 * argument shapes, so ownership ANF lowering and independent verification
 * resolve them through the same callable authority as source definitions and
 * verified imports.  Arguments are passed as Core nodes: the checked node
 * type is authoritative, and a numeric literal follows its concrete sibling
 * type (the language unifies literals to the surrounding scalar type, but
 * some legacy inference paths leave them TYPE_UNKNOWN).  A call whose
 * argument shapes are not immediate scalars has no primitive contract and
 * therefore fails closed as unsupported.  Registration is idempotent per
 * (module, name, structural argument types); repeated interning returns the
 * existing authority instead of duplicating it. */
bool qtt_signature_scalar_primitive_known(const char *name);

QttSignatureEnvError qtt_signature_env_intern_scalar_primitive(
    QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    const QttCoreNode *const *argument_nodes,
    size_t argument_count,
    QttCallableId *id,
    QttFunctionSignature **signature);

bool qtt_signature_env_resolve_scalar_primitive(
    const QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    const QttCoreNode *const *argument_nodes,
    size_t argument_count,
    QttCallableId *id,
    QttFunctionSignature **signature);

#endif
