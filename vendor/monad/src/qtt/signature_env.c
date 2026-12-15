#include "signature_env.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    QttCallableId id;
    QttFunctionSignature *signature;
} QttSignatureEntry;

struct QttSignatureEnv {
    QttTypeArena *types;
    QttSignatureEntry *entries;
    size_t count;
    size_t capacity;
};

static char *copy_text(const char *text) {
    if (!text) return NULL;
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

static uint64_t name_fingerprint(const char *name) {
    uint64_t hash = UINT64_C(1469598103934665603);
    if (!name) return 0;
    for (; *name; name++) {
        hash ^= (unsigned char)*name;
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

bool qtt_callable_id_equal(QttCallableId left, QttCallableId right) {
    return left.module_id == right.module_id &&
           left.name_hash == right.name_hash &&
           left.name && right.name &&
           strcmp(left.name, right.name) == 0;
}

QttSignatureEnv *qtt_signature_env_new(QttTypeArena *types) {
    if (!types) return NULL;
    QttSignatureEnv *env = calloc(1, sizeof(*env));
    if (env) env->types = types;
    return env;
}

void qtt_signature_env_free(QttSignatureEnv *env) {
    if (!env) return;
    for (size_t i = 0; i < env->count; i++)
        free((char *)env->entries[i].id.name);
    free(env->entries);
    free(env);
}

size_t qtt_signature_env_count(const QttSignatureEnv *env) {
    return env ? env->count : 0;
}

static bool canonical_signature(const QttSignatureEnv *env,
                                const QttFunctionSignature *signature) {
    if (!signature || !signature->result.type_id.value ||
        !qtt_type_lookup(env->types, signature->result.type_id))
        return false;
    for (size_t i = 0; i < signature->parameter_count; i++)
        if (!signature->parameters[i].type_id.value ||
            !qtt_type_lookup(env->types, signature->parameters[i].type_id))
            return false;
    if (signature->source &&
        qtt_signature_validate_grades(signature, env->types) !=
            QTT_GRADED_PROOF_VALID)
        return false;
    return true;
}

QttSignatureEnvError qtt_signature_env_register_with_hash(
    QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    uint64_t name_hash,
    QttFunctionSignature *signature,
    QttCallableId *id) {
    if (!env || !name || !signature)
        return QTT_SIGNATURE_ENV_NON_CANONICAL;
    if (signature->source &&
        qtt_signature_validate(signature, signature->source) !=
            QTT_SIGNATURE_VALID)
        return QTT_SIGNATURE_ENV_STALE_SIGNATURE;
    if (!canonical_signature(env, signature))
        return QTT_SIGNATURE_ENV_NON_CANONICAL;
    if (qtt_signature_env_lookup(env, module_id, name))
        return QTT_SIGNATURE_ENV_DUPLICATE;
    if (env->count == env->capacity) {
        size_t next = env->capacity ? env->capacity * 2 : 16;
        QttSignatureEntry *grown =
            realloc(env->entries, next * sizeof(*grown));
        if (!grown) return QTT_SIGNATURE_ENV_OUT_OF_MEMORY;
        env->entries = grown;
        env->capacity = next;
    }
    char *owned_name = copy_text(name);
    if (!owned_name) return QTT_SIGNATURE_ENV_OUT_OF_MEMORY;
    QttCallableId stored = {
        .module_id = module_id,
        .name_hash = name_hash,
        .name = owned_name,
    };
    env->entries[env->count++] =
        (QttSignatureEntry){stored, signature};
    if (id) *id = stored;
    return QTT_SIGNATURE_ENV_OK;
}

QttSignatureEnvError qtt_signature_env_register(
    QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    QttFunctionSignature *signature,
    QttCallableId *id) {
    return qtt_signature_env_register_with_hash(
        env, module_id, name, name_fingerprint(name), signature, id);
}

QttFunctionSignature *qtt_signature_env_lookup(
    const QttSignatureEnv *env,
    uint64_t module_id,
    const char *name) {
    if (!env || !name) return NULL;
    for (size_t i = 0; i < env->count; i++)
        if (env->entries[i].id.module_id == module_id &&
            strcmp(env->entries[i].id.name, name) == 0)
            return env->entries[i].signature;
    return NULL;
}

QttFunctionSignature *qtt_signature_env_lookup_id(
    const QttSignatureEnv *env,
    QttCallableId id) {
    if (!env) return NULL;
    for (size_t i = 0; i < env->count; i++)
        if (qtt_callable_id_equal(env->entries[i].id, id))
            return env->entries[i].signature;
    return NULL;
}

bool qtt_signature_env_resolve(
    const QttSignatureEnv *env, uint64_t module_id, const char *name,
    QttCallableId *id, QttFunctionSignature **signature) {
    if (!env || !name) return false;
    for (size_t i = 0; i < env->count; i++) {
        if (env->entries[i].id.module_id != module_id ||
            strcmp(env->entries[i].id.name, name) != 0)
            continue;
        if (id) *id = env->entries[i].id;
        if (signature) *signature = env->entries[i].signature;
        return true;
    }
    return false;
}

/* One closed trusted set.  Membership matches the strict-linear primitive
 * classifier used by source demand derivation, restricted to names the
 * compiler actually registers as builtin callables.  Everything here is
 * pure arithmetic, comparison, or logic over immediates; effectful or
 * heap-producing builtins stay outside and remain unsupported. */
bool qtt_signature_scalar_primitive_known(const char *name) {
    if (!name) return false;
    static const char *const names[] = {
        "+", "-", "*", "/", "=",
        "!=", "<", "<=", ">", ">=",
        "and", "or", "not",
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (strcmp(name, names[i]) == 0) return true;
    return false;
}

/* Closed result rule per primitive.  Arithmetic returns its first argument's
 * type; comparisons and logic return Bool.  Deriving the result this way
 * avoids depending on the application head arrow, which legacy double
 * instantiation can leave with unresolved domain variables. */
typedef enum {
    QTT_PRIMITIVE_RESULT_FIRST_ARGUMENT,
    QTT_PRIMITIVE_RESULT_BOOL,
} QttPrimitiveResultRule;

static QttPrimitiveResultRule primitive_result_rule(const char *name) {
    if (!name) return QTT_PRIMITIVE_RESULT_BOOL;
    if (strcmp(name, "+") == 0 || strcmp(name, "-") == 0 ||
        strcmp(name, "*") == 0 || strcmp(name, "/") == 0)
        return QTT_PRIMITIVE_RESULT_FIRST_ARGUMENT;
    return QTT_PRIMITIVE_RESULT_BOOL;
}

/* A numeric literal's contract type follows its concrete sibling: the
 * language unifies literals to the surrounding scalar type, but legacy
 * inference paths can leave a literal TYPE_UNKNOWN.  Everything else must
 * already be a concrete immediate scalar. */
static const Type *primitive_argument_type(
    const QttCoreNode *node, const Type *anchor) {
    const Type *checked = node ? node->type : NULL;
    if (checked && qtt_resource_classify_type(checked) == QTT_REP_IMMEDIATE)
        return checked;
    if (anchor && node && node->kind == QTT_CORE_LITERAL &&
        node->literal.source && node->literal.source->type == AST_NUMBER)
        return anchor;
    return NULL;
}

/* The interning key derives from the coerced call-site argument types so one
 * module can carry distinct contracts for, say, Int and Float uses of the
 * same primitive name.  Structural fingerprints make the key stable across
 * independent Core lowerings of the same source. */
static bool scalar_primitive_key(
    const char *name, const Type *const *argument_types,
    size_t argument_count, char *buffer, size_t buffer_size) {
    if (!name || !argument_types || argument_count > 64) return false;
    uint64_t hash = UINT64_C(1469598103934665603);
    for (const char *p = name; *p; p++) {
        hash ^= (unsigned char)*p;
        hash *= UINT64_C(1099511628211);
    }
    hash = hash * UINT64_C(1099511628211) ^
           (uint64_t)(argument_count + 1);
    for (size_t i = 0; i < argument_count; i++) {
        uint64_t fingerprint =
            argument_types[i] ? qtt_type_fingerprint(argument_types[i]) : 0;
        if (!fingerprint) return false;
        hash ^= fingerprint;
        hash *= UINT64_C(1099511628211);
    }
    if (!hash) return false;
    int written = snprintf(buffer, buffer_size, "%s@scalar:%016llx",
                           name, (unsigned long long)hash);
    return written > 0 && (size_t)written < buffer_size;
}

static QttFunctionSignature *primitive_signature_from_arguments(
    QttSignatureEnv *env, const char *name,
    const Type *const *argument_types, size_t argument_count) {
    if (!env || !name || !argument_types || !argument_count ||
        argument_count > 64)
        return NULL;
    for (size_t i = 0; i < argument_count; i++)
        if (!argument_types[i] ||
            qtt_resource_classify_type(argument_types[i]) !=
                QTT_REP_IMMEDIATE)
            return NULL;
    const Type *result_type = NULL;
    switch (primitive_result_rule(name)) {
    case QTT_PRIMITIVE_RESULT_FIRST_ARGUMENT:
        result_type = argument_types[0];
        break;
    case QTT_PRIMITIVE_RESULT_BOOL:
        result_type = type_bool();
        break;
    }
    if (!result_type ||
        qtt_resource_classify_type(result_type) != QTT_REP_IMMEDIATE)
        return NULL;

    QttFunctionSignature *signature = calloc(1, sizeof(*signature));
    if (!signature) return NULL;
    signature->parameters =
        calloc(argument_count, sizeof(*signature->parameters));
    if (!signature->parameters) {
        free(signature);
        return NULL;
    }
    signature->parameter_count = argument_count;
    for (size_t i = 0; i < argument_count; i++) {
        QttTypeIdentityError identity_error = QTT_TYPE_IDENTITY_OK;
        QttTypeId type_id =
            qtt_type_intern(env->types, argument_types[i], &identity_error);
        if (!type_id.value) goto primitive_signature_failed;
        signature->parameters[i] = (QttParameterContract){
            .type = argument_types[i],
            .type_id = type_id,
            .representation = QTT_REP_IMMEDIATE,
            .mode = QTT_OWNERSHIP_ERASED,
        };
    }
    QttTypeIdentityError result_error = QTT_TYPE_IDENTITY_OK;
    QttTypeId result_id =
        qtt_type_intern(env->types, result_type, &result_error);
    if (!result_id.value) goto primitive_signature_failed;
    signature->result_type = result_type;
    signature->result = (QttResultContract){
        .mode = QTT_RESULT_IMMEDIATE,
        .origin = QTT_RESULT_ORIGIN_IMMEDIATE,
        .type = result_type,
        .type_id = result_id,
        .representation = QTT_REP_IMMEDIATE,
    };
    signature->contract_fingerprint =
        qtt_signature_contract_fingerprint(signature);
    return signature;

primitive_signature_failed:
    free(signature->parameters);
    free(signature);
    return NULL;
}

static bool primitive_argument_shapes(
    const QttCoreNode *const *argument_nodes, size_t argument_count,
    const Type *coerced[64]) {
    if (!argument_nodes || !argument_count || argument_count > 64)
        return false;
    const Type *anchor = NULL;
    for (size_t i = 0; i < argument_count && !anchor; i++) {
        const Type *checked =
            argument_nodes[i] ? argument_nodes[i]->type : NULL;
        if (checked &&
            qtt_resource_classify_type(checked) == QTT_REP_IMMEDIATE)
            anchor = checked;
    }
    for (size_t i = 0; i < argument_count; i++) {
        coerced[i] = primitive_argument_type(argument_nodes[i], anchor);
        if (!coerced[i]) return false;
    }
    return true;
}

QttSignatureEnvError qtt_signature_env_intern_scalar_primitive(
    QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    const QttCoreNode *const *argument_nodes,
    size_t argument_count,
    QttCallableId *id,
    QttFunctionSignature **signature) {
    if (signature) *signature = NULL;
    if (id) memset(id, 0, sizeof(*id));
    if (!env || !name || !argument_nodes || !argument_count ||
        !qtt_signature_scalar_primitive_known(name))
        return QTT_SIGNATURE_ENV_NON_CANONICAL;
    const Type *argument_types[64] = {0};
    if (!primitive_argument_shapes(argument_nodes, argument_count,
                                   argument_types))
        return QTT_SIGNATURE_ENV_NON_CANONICAL;
    char key[256];
    if (!scalar_primitive_key(
            name, argument_types, argument_count, key, sizeof(key)))
        return QTT_SIGNATURE_ENV_NON_CANONICAL;
    QttFunctionSignature *existing = NULL;
    if (qtt_signature_env_resolve(env, module_id, key, id, &existing)) {
        if (signature) *signature = existing;
        return QTT_SIGNATURE_ENV_OK;
    }
    QttFunctionSignature *primitive = primitive_signature_from_arguments(
        env, name, argument_types, argument_count);
    if (!primitive) return QTT_SIGNATURE_ENV_NON_CANONICAL;
    QttSignatureEnvError registered = qtt_signature_env_register_with_hash(
        env, module_id, key, name_fingerprint(key), primitive, id);
    if (registered != QTT_SIGNATURE_ENV_OK) {
        qtt_signature_free(primitive);
        return registered;
    }
    if (signature) *signature = primitive;
    return QTT_SIGNATURE_ENV_OK;
}

bool qtt_signature_env_resolve_scalar_primitive(
    const QttSignatureEnv *env,
    uint64_t module_id,
    const char *name,
    const QttCoreNode *const *argument_nodes,
    size_t argument_count,
    QttCallableId *id,
    QttFunctionSignature **signature) {
    if (signature) *signature = NULL;
    if (id) memset(id, 0, sizeof(*id));
    if (!env || !name || !argument_nodes || !argument_count ||
        !qtt_signature_scalar_primitive_known(name))
        return false;
    const Type *argument_types[64] = {0};
    if (!primitive_argument_shapes(argument_nodes, argument_count,
                                   argument_types))
        return false;
    char key[256];
    if (!scalar_primitive_key(
            name, argument_types, argument_count, key, sizeof(key)))
        return false;
    return qtt_signature_env_resolve(
        env, module_id, key, id, signature);
}
