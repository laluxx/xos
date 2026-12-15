/// hir_semantic.c — typed guarded equations -> verified SSA and semantic
/// projection
//// Implementation
#include "hir_semantic.h"
#include <inttypes.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static bool errf(char *err, size_t cap, const char *fmt, ...) {
  if (err && cap) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, cap, fmt, ap);
    va_end(ap);
  }
  return false;
}
static bool valid_name(const char *name) {
  if (!name || !*name)
    return false;
  size_t n = 0;
  for (const unsigned char *p = (const unsigned char *)name; *p; p++) {
    unsigned char c = *p;
    if (++n > 127 || !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                       (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                       c == '?' || c == '!'))
      return false;
  }
  return true;
}
static char *copy_name(const char *s) {
  size_t size = strlen(s) + 1;
  char *copy = malloc(size);
  if (copy)
    memcpy(copy, s, size);
  return copy;
}
static bool type_ok(hir_sem_type_t t) {
  return t >= HIR_SEM_I64 && t <= HIR_SEM_RESULT_I64;
}
static bool abi_type_ok(hir_sem_type_t t) {
  return t == HIR_SEM_I64 || t == HIR_SEM_BOOL;
}
static const char *type_name(hir_sem_type_t t) {
  switch (t) {
  case HIR_SEM_I64:
    return "Int";
  case HIR_SEM_BOOL:
    return "Bool";
  case HIR_SEM_OPTION_I64:
    return "Option Int";
  case HIR_SEM_RESULT_I64:
    return "Result Int Int";
  }
  return "?";
}
static bool tree_storage_is_zeroed(const hir_sem_tree_t *tree) {
  if (tree->equation_name || tree->nodes || tree->count || tree->capacity ||
      tree->param_count || tree->root)
    return false;
  for (size_t i = 0; i < HIR_SEM_MAX_PARAMS; i++)
    if (tree->params[i].name || tree->params[i].type != 0)
      return false;
  return true;
}
static bool func_is_empty(const hir_func_t *func) {
  return func && !func->data && func->len == 0 && func->cap == 0 &&
         func->next_value == 0 && func->vectorize_attempted_loops == 0 &&
         func->vectorize_rejected_loops == 0 && func->vectorized_loops == 0 &&
         !func->param_types && func->param_count == 0 && !func->owned_symbols &&
         func->owned_symbols_len == 0 && func->owned_symbols_cap == 0;
}
bool hir_sem_init(hir_sem_tree_t *tree, const char *name) {
  if (!tree || !valid_name(name) || !tree_storage_is_zeroed(tree))
    return false;
  char *s = copy_name(name);
  if (!s)
    return false;
  tree->equation_name = s;
  tree->root = -1;
  return true;
}
void hir_sem_free(hir_sem_tree_t *tree) {
  if (!tree)
    return;
  free(tree->equation_name);
  for (size_t i = 0; i < tree->param_count; i++)
    free(tree->params[i].name);
  for (size_t i = 0; i < tree->count; i++) {
    free(tree->nodes[i].name);
    free(tree->nodes[i].alt_name);
  }
  free(tree->nodes);
  memset(tree, 0, sizeof(*tree));
}
bool hir_sem_param(hir_sem_tree_t *tree, const char *name,
                   hir_sem_type_t type) {
  if (!tree || !tree->equation_name || !valid_name(name) ||
      !abi_type_ok(type) || tree->param_count >= HIR_SEM_MAX_PARAMS)
    return false;
  for (size_t i = 0; i < tree->param_count; i++)
    if (!strcmp(name, tree->params[i].name))
      return false;
  char *owned = copy_name(name);
  if (!owned)
    return false;
  tree->params[tree->param_count++] = (hir_sem_param_t){owned, type};
  return true;
}
static bool child_ok(const hir_sem_tree_t *t, int id) {
  return id >= 0 && (size_t)id < t->count;
}
static int append(hir_sem_tree_t *t, hir_sem_node_t node) {
  if (!t || !t->equation_name || t->count >= HIR_SEM_MAX_NODES ||
      t->count > t->capacity || t->capacity > HIR_SEM_MAX_NODES ||
      (t->capacity && !t->nodes) || (t->nodes && !t->capacity)) {
    free(node.name);
    free(node.alt_name);
    return -1;
  }
  if (t->count == t->capacity) {
    size_t next = t->capacity ? 2 * t->capacity : 32;
    if (next > HIR_SEM_MAX_NODES)
      next = HIR_SEM_MAX_NODES;
    hir_sem_node_t *new_nodes = realloc(t->nodes, next * sizeof(*new_nodes));
    if (!new_nodes) {
      free(node.name);
      free(node.alt_name);
      return -1;
    }
    t->nodes = new_nodes;
    t->capacity = next;
  }
  t->nodes[t->count] = node;
  return (int)t->count++;
}
int hir_sem_literal(hir_sem_tree_t *t, int64_t value) {
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_LITERAL,
                                    .type = HIR_SEM_I64,
                                    .lhs = -1,
                                    .rhs = -1,
                                    .otherwise = -1,
                                    .literal = value});
}
int hir_sem_reference(hir_sem_tree_t *t, const char *name,
                      hir_sem_type_t type) {
  if (!valid_name(name) || !type_ok(type))
    return -1;
  char *owned = copy_name(name);
  if (!owned)
    return -1;
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_REFERENCE,
                                    .type = type,
                                    .lhs = -1,
                                    .rhs = -1,
                                    .otherwise = -1,
                                    .name = owned});
}
int hir_sem_binary(hir_sem_tree_t *t, hir_sem_kind_t kind, int a, int b) {
  if (!t || !child_ok(t, a) || !child_ok(t, b) || kind < HIR_SEM_ADD ||
      kind > HIR_SEM_GE)
    return -1;
  hir_sem_type_t at = t->nodes[a].type, bt = t->nodes[b].type;
  bool comparison = kind >= HIR_SEM_EQ;
  if (comparison) {
    if (at != bt || !abi_type_ok(at) ||
        (at != HIR_SEM_I64 && kind != HIR_SEM_EQ))
      return -1;
  } else if (at != HIR_SEM_I64 || bt != HIR_SEM_I64)
    return -1;
  return append(
      t, (hir_sem_node_t){.kind = kind,
                          .type = comparison ? HIR_SEM_BOOL : HIR_SEM_I64,
                          .lhs = a,
                          .rhs = b,
                          .otherwise = -1});
}
int hir_sem_define(hir_sem_tree_t *t, const char *name, int value, int body) {
  if (!t || !valid_name(name) || !child_ok(t, value) || !child_ok(t, body))
    return -1;
  char *owned = copy_name(name);
  if (!owned)
    return -1;
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_DEFINE,
                                    .type = t->nodes[body].type,
                                    .lhs = value,
                                    .rhs = body,
                                    .otherwise = -1,
                                    .name = owned});
}
int hir_sem_guard(hir_sem_tree_t *t, int condition, int yes, int no) {
  if (!t || !child_ok(t, condition) || !child_ok(t, yes) || !child_ok(t, no) ||
      t->nodes[condition].type != HIR_SEM_BOOL ||
      t->nodes[yes].type != t->nodes[no].type)
    return -1;
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_GUARD,
                                    .type = t->nodes[yes].type,
                                    .lhs = condition,
                                    .rhs = yes,
                                    .otherwise = no});
}
static int tagged(hir_sem_tree_t *t, hir_sem_kind_t kind, int payload,
                  hir_sem_type_t type) {
  if (!t || (payload >= 0 &&
             (!child_ok(t, payload) || t->nodes[payload].type != HIR_SEM_I64)))
    return -1;
  if (kind != HIR_SEM_NONE && payload < 0)
    return -1;
  return append(t, (hir_sem_node_t){.kind = kind,
                                    .type = type,
                                    .lhs = payload,
                                    .rhs = -1,
                                    .otherwise = -1});
}
int hir_sem_some(hir_sem_tree_t *t, int payload) {
  return tagged(t, HIR_SEM_SOME, payload, HIR_SEM_OPTION_I64);
}
int hir_sem_none(hir_sem_tree_t *t) {
  return tagged(t, HIR_SEM_NONE, -1, HIR_SEM_OPTION_I64);
}
int hir_sem_ok(hir_sem_tree_t *t, int payload) {
  return tagged(t, HIR_SEM_OK, payload, HIR_SEM_RESULT_I64);
}
int hir_sem_err(hir_sem_tree_t *t, int payload) {
  return tagged(t, HIR_SEM_ERR, payload, HIR_SEM_RESULT_I64);
}
int hir_sem_match_option(hir_sem_tree_t *t, int value, const char *binder,
                         int yes, int no) {
  if (!t || !child_ok(t, value) || !child_ok(t, yes) || !child_ok(t, no) ||
      t->nodes[value].type != HIR_SEM_OPTION_I64 || !valid_name(binder) ||
      t->nodes[yes].type != t->nodes[no].type)
    return -1;
  char *owned = copy_name(binder);
  if (!owned)
    return -1;
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_MATCH_OPTION,
                                    .type = t->nodes[yes].type,
                                    .lhs = value,
                                    .rhs = yes,
                                    .otherwise = no,
                                    .name = owned});
}
int hir_sem_match_result(hir_sem_tree_t *t, int value, const char *ok_name,
                         int ok_arm, const char *err_name, int err_arm) {
  if (!t || !child_ok(t, value) || !child_ok(t, ok_arm) ||
      !child_ok(t, err_arm) || t->nodes[value].type != HIR_SEM_RESULT_I64 ||
      !valid_name(ok_name) || !valid_name(err_name) ||
      t->nodes[ok_arm].type != t->nodes[err_arm].type)
    return -1;
  char *owned = copy_name(ok_name);
  if (!owned)
    return -1;
  char *other = copy_name(err_name);
  if (!other) {
    free(owned);
    return -1;
  }
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_MATCH_RESULT,
                                    .type = t->nodes[ok_arm].type,
                                    .lhs = value,
                                    .rhs = ok_arm,
                                    .otherwise = err_arm,
                                    .name = owned,
                                    .alt_name = other});
}
int hir_sem_region(hir_sem_tree_t *t, const char *name, int body) {
  if (!t || !valid_name(name) || !child_ok(t, body))
    return -1;
  char *owned = copy_name(name);
  if (!owned)
    return -1;
  return append(t, (hir_sem_node_t){.kind = HIR_SEM_REGION,
                                    .type = t->nodes[body].type,
                                    .lhs = body,
                                    .rhs = -1,
                                    .otherwise = -1,
                                    .name = owned});
}
bool hir_sem_set_root(hir_sem_tree_t *t, int root) {
  if (!t || !child_ok(t, root) || t->nodes[root].type != HIR_SEM_I64)
    return false;
  t->root = root;
  return true;
}
typedef struct {
  const char *name;
  hir_sem_type_t type;
  int value;
} binding_t;
typedef struct {
  binding_t entries[HIR_SEM_MAX_DEPTH + HIR_SEM_MAX_PARAMS];
  size_t count;
} env_t;
static bool env_has_name(const env_t *env, const char *name) {
  for (size_t i = 0; i < env->count; i++)
    if (!strcmp(name, env->entries[i].name))
      return true;
  return false;
}
static bool resolve(const env_t *env, const char *name, hir_sem_type_t type,
                    int *value) {
  for (size_t i = env->count; i > 0; i--)
    if (!strcmp(env->entries[i - 1].name, name)) {
      if (env->entries[i - 1].type != type)
        return false;
      if (value)
        *value = env->entries[i - 1].value;
      return true;
    }
  return false;
}
static bool visit(const hir_sem_tree_t *t, int id, env_t *env, size_t depth,
                  size_t *budget, unsigned *effects, char *err, size_t cap) {
  if (!*budget)
    return errf(err, cap, "HIR equation expansion budget exhausted");
  --*budget;
  if (depth >= HIR_SEM_MAX_DEPTH)
    return errf(err, cap, "HIR semantic nesting exceeds %u", HIR_SEM_MAX_DEPTH);
  if (!child_ok(t, id))
    return errf(err, cap, "invalid HIR semantic node");
  const hir_sem_node_t *n = &t->nodes[id];
  switch (n->kind) {
  case HIR_SEM_SOME:
  case HIR_SEM_NONE:
  case HIR_SEM_OK:
  case HIR_SEM_ERR: {
    bool option = n->kind == HIR_SEM_SOME || n->kind == HIR_SEM_NONE;
    hir_sem_type_t expected = option ? HIR_SEM_OPTION_I64 : HIR_SEM_RESULT_I64;
    if (n->type != expected || n->rhs != -1 || n->otherwise != -1 || n->name ||
        n->alt_name)
      return errf(err, cap, "ill-typed or malformed tagged HIR value");
    if (n->kind == HIR_SEM_NONE)
      return n->lhs == -1 || errf(err, cap, "None has a payload");
    if (!child_ok(t, n->lhs) || t->nodes[n->lhs].type != HIR_SEM_I64)
      return errf(err, cap, "tag payload must be Int");
    return visit(t, n->lhs, env, depth + 1, budget, effects, err, cap);
  }
  case HIR_SEM_REGION:
    if (!valid_name(n->name) || !child_ok(t, n->lhs) || n->rhs != -1 ||
        n->otherwise != -1 || n->alt_name || n->type != t->nodes[n->lhs].type)
      return errf(err, cap, "ill-formed HIR region");
    return visit(t, n->lhs, env, depth + 1, budget, effects, err, cap);
  case HIR_SEM_MATCH_OPTION:
  case HIR_SEM_MATCH_RESULT: {
    bool result = n->kind == HIR_SEM_MATCH_RESULT;
    hir_sem_type_t scrutinee_type =
        result ? HIR_SEM_RESULT_I64 : HIR_SEM_OPTION_I64;
    if (!child_ok(t, n->lhs) || !child_ok(t, n->rhs) ||
        !child_ok(t, n->otherwise) || !valid_name(n->name) ||
        (!result && n->alt_name) || (result && !valid_name(n->alt_name)) ||
        t->nodes[n->lhs].type != scrutinee_type ||
        n->type != t->nodes[n->rhs].type ||
        n->type != t->nodes[n->otherwise].type)
      return errf(err, cap, "nonexhaustive or ill-typed HIR match");
    if (!visit(t, n->lhs, env, depth + 1, budget, effects, err, cap))
      return false;
    if (env->count >= HIR_SEM_MAX_DEPTH + HIR_SEM_MAX_PARAMS)
      return errf(err, cap, "HIR match binding depth exceeded");
    env->entries[env->count++] = (binding_t){n->name, HIR_SEM_I64, -1};
    bool some_or_ok =
        visit(t, n->rhs, env, depth + 1, budget, effects, err, cap);
    --env->count;
    if (!some_or_ok)
      return false;
    if (result) {
      env->entries[env->count++] = (binding_t){n->alt_name, HIR_SEM_I64, -1};
    }
    bool none_or_err =
        visit(t, n->otherwise, env, depth + 1, budget, effects, err, cap);
    if (result)
      --env->count;
    return none_or_err;
  }
  case HIR_SEM_LITERAL:
    if (n->type != HIR_SEM_I64 || n->name || n->alt_name || n->lhs != -1 ||
        n->rhs != -1 || n->otherwise != -1)
      return errf(err, cap, "invalid HIR literal");
    return true;
  case HIR_SEM_REFERENCE:
    if (!valid_name(n->name) || n->alt_name || n->lhs != -1 || n->rhs != -1 ||
        n->otherwise != -1 || !resolve(env, n->name, n->type, NULL))
      return errf(err, cap, "unbound or mistyped HIR name: %s",
                  n->name ? n->name : "(null)");
    return true;
  case HIR_SEM_ADD:
  case HIR_SEM_SUB:
  case HIR_SEM_MUL:
  case HIR_SEM_DIV:
  case HIR_SEM_EQ:
  case HIR_SEM_LT:
  case HIR_SEM_LE:
  case HIR_SEM_GT:
  case HIR_SEM_GE: {
    if (n->name || n->alt_name || n->otherwise != -1 || !child_ok(t, n->lhs) ||
        !child_ok(t, n->rhs))
      return errf(err, cap, "invalid binary operand");
    hir_sem_type_t a = t->nodes[n->lhs].type, b = t->nodes[n->rhs].type;
    bool cmp = n->kind >= HIR_SEM_EQ;
    if ((cmp && (a != b || !abi_type_ok(a) ||
                 (a != HIR_SEM_I64 && n->kind != HIR_SEM_EQ))) ||
        (!cmp && (a != HIR_SEM_I64 || b != HIR_SEM_I64)) ||
        n->type != (cmp ? HIR_SEM_BOOL : HIR_SEM_I64))
      return errf(err, cap, "ill-typed HIR binary operation");
    if (!visit(t, n->lhs, env, depth + 1, budget, effects, err, cap) ||
        !visit(t, n->rhs, env, depth + 1, budget, effects, err, cap))
      return false;
    if (n->kind == HIR_SEM_DIV)
      *effects |= HIR_SEM_EFFECT_MAY_TRAP;
    return true;
  }
  case HIR_SEM_DEFINE: {
    if (!valid_name(n->name) || n->alt_name || n->otherwise != -1 ||
        !child_ok(t, n->lhs) || !child_ok(t, n->rhs) ||
        n->type != t->nodes[n->rhs].type)
      return errf(err, cap, "invalid HIR definition");
    if (!visit(t, n->lhs, env, depth + 1, budget, effects, err, cap))
      return false;
    if (env->count >= HIR_SEM_MAX_DEPTH + HIR_SEM_MAX_PARAMS)
      return errf(err, cap, "too many nested HIR bindings");
    env->entries[env->count++] =
        (binding_t){n->name, t->nodes[n->lhs].type, -1};
    bool ok = visit(t, n->rhs, env, depth + 1, budget, effects, err, cap);
    env->count--;
    return ok;
  }
  case HIR_SEM_GUARD:
    if (n->name || n->alt_name || !child_ok(t, n->lhs) ||
        !child_ok(t, n->rhs) || !child_ok(t, n->otherwise) ||
        t->nodes[n->lhs].type != HIR_SEM_BOOL ||
        n->type != t->nodes[n->rhs].type ||
        n->type != t->nodes[n->otherwise].type)
      return errf(err, cap, "ill-typed HIR guard");
    return visit(t, n->lhs, env, depth + 1, budget, effects, err, cap) &&
           visit(t, n->rhs, env, depth + 1, budget, effects, err, cap) &&
           visit(t, n->otherwise, env, depth + 1, budget, effects, err, cap);
  }
  return errf(err, cap, "unknown HIR semantic kind");
}
static bool verify_inner(const hir_sem_tree_t *t, unsigned *effects, char *err,
                         size_t cap) {
  if (!t || !valid_name(t->equation_name) ||
      t->param_count > HIR_SEM_MAX_PARAMS || t->count > HIR_SEM_MAX_NODES ||
      t->capacity > HIR_SEM_MAX_NODES || t->count > t->capacity ||
      (t->capacity && !t->nodes) || (t->nodes && !t->capacity) ||
      !child_ok(t, t->root) || t->nodes[t->root].type != HIR_SEM_I64)
    return errf(err, cap, "invalid HIR semantic tree or root");
  env_t env = {0};
  for (size_t i = 0; i < t->param_count; i++) {
    if (!valid_name(t->params[i].name) || !abi_type_ok(t->params[i].type))
      return errf(err, cap, "invalid HIR parameter");
    if (env_has_name(&env, t->params[i].name))
      return errf(err, cap, "duplicate HIR parameter");
    env.entries[env.count++] =
        (binding_t){t->params[i].name, t->params[i].type, (int)i};
  }
  for (size_t i = 0; i < t->count; i++) {
    const hir_sem_node_t *n = &t->nodes[i];
    if (!type_ok(n->type))
      return errf(err, cap, "unknown HIR node type");
    if (n->lhs < -1 || n->rhs < -1 || n->otherwise < -1 ||
        (n->lhs >= 0 && (size_t)n->lhs >= i) ||
        (n->rhs >= 0 && (size_t)n->rhs >= i) ||
        (n->otherwise >= 0 && (size_t)n->otherwise >= i))
      return errf(err, cap, "HIR node edges must point backward");
  }
  *effects = 0;
  size_t budget = HIR_SEM_MAX_EXPANSION;
  return visit(t, t->root, &env, 0, &budget, effects, err, cap);
}
bool hir_sem_verify(const hir_sem_tree_t *t, char *err, size_t cap) {
  unsigned effects = 0;
  return verify_inner(t, &effects, err, cap);
}
bool hir_sem_effects(const hir_sem_tree_t *t, unsigned *effects, char *err,
                     size_t cap) {
  if (!effects)
    return errf(err, cap, "null HIR effects destination");
  unsigned tmp = 0;
  if (!verify_inner(t, &tmp, err, cap))
    return false;
  *effects = tmp;
  return true;
}
static const char *op_name(hir_sem_kind_t k) {
  switch (k) {
  case HIR_SEM_ADD:
    return "+";
  case HIR_SEM_SUB:
    return "-";
  case HIR_SEM_MUL:
    return "*";
  case HIR_SEM_DIV:
    return "/";
  case HIR_SEM_EQ:
    return "==";
  case HIR_SEM_LT:
    return "<";
  case HIR_SEM_LE:
    return "<=";
  case HIR_SEM_GT:
    return ">";
  case HIR_SEM_GE:
    return ">=";
  default:
    return "?";
  }
}
static void expression(FILE *out, const hir_sem_tree_t *t, int id,
                       size_t depth) {
  const hir_sem_node_t *n = &t->nodes[id];
  if (depth >= HIR_SEM_MAX_DEPTH) {
    fputs("...", out);
    return;
  }
  switch (n->kind) {
  case HIR_SEM_LITERAL:
    fprintf(out, "%" PRId64, n->literal);
    break;
  case HIR_SEM_REFERENCE:
    fputs(n->name, out);
    break;
  case HIR_SEM_DEFINE:
    fputs("def ", out);
    fputs(n->name, out);
    break;
  case HIR_SEM_GUARD:
    fputs("guard ", out);
    expression(out, t, n->lhs, depth + 1);
    break;
  case HIR_SEM_SOME:
    fputs("Some ", out);
    expression(out, t, n->lhs, depth + 1);
    break;
  case HIR_SEM_NONE:
    fputs("nil", out);
    break;
  case HIR_SEM_OK:
    fputs("Ok ", out);
    expression(out, t, n->lhs, depth + 1);
    break;
  case HIR_SEM_ERR:
    fputs("Err ", out);
    expression(out, t, n->lhs, depth + 1);
    break;
  case HIR_SEM_MATCH_OPTION:
    fputs("match Option", out);
    break;
  case HIR_SEM_MATCH_RESULT:
    fputs("match Result", out);
    break;
  case HIR_SEM_REGION:
    fprintf(out, "region %s", n->name);
    break;
  default:
    fputc('(', out);
    expression(out, t, n->lhs, depth + 1);
    fprintf(out, " %s ", op_name(n->kind));
    expression(out, t, n->rhs, depth + 1);
    fputc(')', out);
  }
}
#define HIR_SEM_PROJECTION_PREFIX_CAP (HIR_SEM_MAX_DEPTH * 8u + 16u)
static bool prefix_extend(char *out, size_t cap, const char *prefix,
                          size_t prefix_len, const char *suffix) {
  size_t suffix_len = strlen(suffix);
  if (prefix_len >= cap || suffix_len >= cap - prefix_len)
    return false;
  memcpy(out, prefix, prefix_len);
  memcpy(out + prefix_len, suffix, suffix_len + 1);
  return true;
}
static void project(FILE *out, const hir_sem_tree_t *t, int id,
                    const char *prefix, bool last, size_t depth) {
  if (depth >= HIR_SEM_MAX_DEPTH) {
    fprintf(out, "%s%s...\n", prefix, last ? "└─ " : "├─ ");
    return;
  }
  const hir_sem_node_t *n = &t->nodes[id];
  fprintf(out, "%s%s", prefix, last ? "└─ " : "├─ ");
  if (n->kind == HIR_SEM_DEFINE) {
    fprintf(out, "def %s : %s = ", n->name, type_name(t->nodes[n->lhs].type));
    expression(out, t, n->lhs, 0);
    fputc('\n', out);
  } else if (n->kind == HIR_SEM_GUARD) {
    fputs("guard ", out);
    expression(out, t, n->lhs, 0);
    fprintf(out, " : %s\n", type_name(n->type));
  } else if (n->kind == HIR_SEM_MATCH_OPTION ||
             n->kind == HIR_SEM_MATCH_RESULT) {
    fputs("match ", out);
    expression(out, t, n->lhs, 0);
    fprintf(out, " : %s\n", type_name(n->type));
  } else if (n->kind == HIR_SEM_REGION) {
    fprintf(out, "region %s : %s\n", n->name, type_name(n->type));
  } else {
    expression(out, t, id, 0);
    fputc('\n', out);
  }
  if (n->kind != HIR_SEM_DEFINE && n->kind != HIR_SEM_GUARD &&
      n->kind != HIR_SEM_MATCH_OPTION && n->kind != HIR_SEM_MATCH_RESULT &&
      n->kind != HIR_SEM_REGION)
    return;
  char sub[HIR_SEM_PROJECTION_PREFIX_CAP];
  size_t prefix_len = strlen(prefix);
  const char *continuation = last ? "   " : "│  ";
  if (!prefix_extend(sub, sizeof(sub), prefix, prefix_len, continuation))
    return;
  size_t sub_len = strlen(sub);
  if (n->kind == HIR_SEM_DEFINE)
    project(out, t, n->rhs, sub, true, depth + 1);
  else if (n->kind == HIR_SEM_REGION)
    project(out, t, n->lhs, sub, true, depth + 1);
  else {
    if (n->kind == HIR_SEM_GUARD)
      fprintf(out, "%s├─ then\n", sub);
    else if (n->kind == HIR_SEM_MATCH_OPTION)
      fprintf(out, "%s├─ Some %s\n", sub, n->name);
    else if (n->kind == HIR_SEM_MATCH_RESULT)
      fprintf(out, "%s├─ Ok %s\n", sub, n->name);
    char inner[HIR_SEM_PROJECTION_PREFIX_CAP];
    if (!prefix_extend(inner, sizeof(inner), sub, sub_len, "│  "))
      return;
    project(out, t, n->rhs, inner, true, depth + 1);
    if (n->kind == HIR_SEM_GUARD)
      fprintf(out, "%s└─ otherwise\n", sub);
    else if (n->kind == HIR_SEM_MATCH_OPTION)
      fprintf(out, "%s└─ nil\n", sub);
    else if (n->kind == HIR_SEM_MATCH_RESULT)
      fprintf(out, "%s└─ Err %s\n", sub, n->alt_name);
    if (!prefix_extend(inner, sizeof(inner), sub, sub_len, "   "))
      return;
    project(out, t, n->otherwise, inner, true, depth + 1);
  }
}
bool hir_sem_print(FILE *out, const hir_sem_tree_t *t, char *err, size_t cap) {
  if (!out)
    return errf(err, cap, "null HIR semantic printer");
  if (!hir_sem_verify(t, err, cap))
    return false;
  fprintf(out, "◇ %s\n└─ equation (", t->equation_name);
  for (size_t i = 0; i < t->param_count; i++) {
    if (i)
      fputs(", ", out);
    fprintf(out, "%s: %s", t->params[i].name, type_name(t->params[i].type));
  }
  fprintf(out, "): %s\n", type_name(t->nodes[t->root].type));
  project(out, t, t->root, "   ", true, 0);
  return !ferror(out) || errf(err, cap, "HIR semantic write failed");
}

typedef struct {
  hir_sem_type_t type;
  int payload;
  int tag; /* -1 for scalars; otherwise 1 = Some/Ok, 0 = nil/Err */
} sem_value_t;
typedef struct {
  const char *name;
  hir_sem_type_t type;
  sem_value_t value;
} lower_binding_t;
typedef struct {
  hir_func_t *func;
  lower_binding_t entries[HIR_SEM_MAX_DEPTH + HIR_SEM_MAX_PARAMS];
  size_t count;
  int next_label;
  int current_label;
  size_t budget;
} lower_ctx_t;
static sem_value_t invalid_value(void) {
  return (sem_value_t){.payload = -1, .tag = -1};
}
static bool value_ok(sem_value_t value) {
  if (value.payload < 0)
    return false;
  if (value.type == HIR_SEM_I64 || value.type == HIR_SEM_BOOL)
    return value.tag == -1;
  if (value.type == HIR_SEM_OPTION_I64 || value.type == HIR_SEM_RESULT_I64)
    return value.tag >= 0;
  return false;
}
static bool lookup_value(const lower_ctx_t *c, const char *name,
                         hir_sem_type_t type, sem_value_t *out) {
  for (size_t i = c->count; i > 0; i--) {
    const lower_binding_t *binding = &c->entries[i - 1];
    if (!strcmp(binding->name, name)) {
      if (binding->type != type)
        return false;
      *out = binding->value;
      return true;
    }
  }
  return false;
}
static bool push_value(lower_ctx_t *c, const char *name, sem_value_t value) {
  if (c->count >= HIR_SEM_MAX_DEPTH + HIR_SEM_MAX_PARAMS)
    return false;
  c->entries[c->count++] =
      (lower_binding_t){.name = name, .type = value.type, .value = value};
  return true;
}
static hir_inst_t instruction(ir_op_t code) {
  hir_inst_t in = {0};
  in.op = code;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}
static bool emit_nonvalue(lower_ctx_t *c, hir_inst_t in) {
  size_t before = c->func->len;
  (void)ir_emit(c->func, in);
  return c->func->len == before + 1;
}
static bool emit_label(lower_ctx_t *c, int label) {
  hir_inst_t i = instruction(IR_LABEL);
  i.imm = label;
  if (!emit_nonvalue(c, i))
    return false;
  c->current_label = label;
  return true;
}
static bool emit_branch(lower_ctx_t *c, ir_op_t kind, int test, int target) {
  hir_inst_t i = instruction(kind);
  i.a = test;
  i.imm = target;
  return emit_nonvalue(c, i);
}
static int emit_i64(lower_ctx_t *c, int64_t value) {
  hir_inst_t in = instruction(IR_CONST_I64);
  in.imm = value;
  return ir_emit(c->func, in);
}
static int emit_phi_pair(lower_ctx_t *c, int pred0, int value0, int pred1,
                         int value1) {
  hir_inst_t phi = instruction(IR_PHI);
  phi.phi_incoming = malloc(2 * sizeof(*phi.phi_incoming));
  if (!phi.phi_incoming)
    return -1;
  phi.phi_incoming_len = 2;
  phi.phi_incoming[0] = (ir_phi_incoming_t){pred0, value0};
  phi.phi_incoming[1] = (ir_phi_incoming_t){pred1, value1};
  int result = ir_emit(c->func, phi);
  if (result < 0)
    free(phi.phi_incoming);
  return result;
}
static sem_value_t emit_join(lower_ctx_t *c, hir_sem_type_t type, int pred0,
                             sem_value_t value0, int pred1,
                             sem_value_t value1) {
  sem_value_t result = invalid_value();
  result.type = type;
  if (!value_ok(value0) || !value_ok(value1) || value0.type != type ||
      value1.type != type)
    return result;
  result.payload =
      emit_phi_pair(c, pred0, value0.payload, pred1, value1.payload);
  if (result.payload < 0)
    return invalid_value();
  if (type == HIR_SEM_OPTION_I64 || type == HIR_SEM_RESULT_I64) {
    result.tag = emit_phi_pair(c, pred0, value0.tag, pred1, value1.tag);
    if (result.tag < 0)
      return invalid_value();
  }
  return result;
}
static sem_value_t lower_expr(const hir_sem_tree_t *t, int id, lower_ctx_t *c,
                              size_t depth);
static sem_value_t lower_expr(const hir_sem_tree_t *t, int id, lower_ctx_t *c,
                              size_t depth) {
  sem_value_t bad = invalid_value();
  if (depth >= HIR_SEM_MAX_DEPTH || !c->budget)
    return bad;
  --c->budget;
  const hir_sem_node_t *n = &t->nodes[id];
  if (n->kind == HIR_SEM_REFERENCE) {
    sem_value_t value = bad;
    return lookup_value(c, n->name, n->type, &value) ? value : bad;
  }
  if (n->kind == HIR_SEM_LITERAL) {
    int value = emit_i64(c, n->literal);
    return value < 0 ? bad : (sem_value_t){HIR_SEM_I64, value, -1};
  }
  if (n->kind == HIR_SEM_REGION)
    return lower_expr(t, n->lhs, c, depth + 1);
  if (n->kind == HIR_SEM_SOME || n->kind == HIR_SEM_NONE ||
      n->kind == HIR_SEM_OK || n->kind == HIR_SEM_ERR) {
    sem_value_t payload;
    if (n->kind == HIR_SEM_NONE) {
      int zero = emit_i64(c, 0);
      if (zero < 0)
        return bad;
      payload = (sem_value_t){HIR_SEM_I64, zero, -1};
    } else {
      payload = lower_expr(t, n->lhs, c, depth + 1);
      if (!value_ok(payload) || payload.type != HIR_SEM_I64)
        return bad;
    }
    int tag =
        emit_i64(c, (n->kind == HIR_SEM_SOME || n->kind == HIR_SEM_OK) ? 1 : 0);
    if (tag < 0)
      return bad;
    return (sem_value_t){n->type, payload.payload, tag};
  }
  if (n->kind == HIR_SEM_DEFINE) {
    sem_value_t bound = lower_expr(t, n->lhs, c, depth + 1);
    if (!value_ok(bound) || !push_value(c, n->name, bound))
      return bad;
    sem_value_t result = lower_expr(t, n->rhs, c, depth + 1);
    --c->count;
    return result;
  }
  if (n->kind == HIR_SEM_GUARD || n->kind == HIR_SEM_MATCH_OPTION ||
      n->kind == HIR_SEM_MATCH_RESULT) {
    sem_value_t scrutinee = lower_expr(t, n->lhs, c, depth + 1);
    if (!value_ok(scrutinee))
      return bad;
    bool match = n->kind != HIR_SEM_GUARD;
    int condition = match ? scrutinee.tag : scrutinee.payload;
    int yes_label = c->next_label++;
    int no_label = c->next_label++;
    int join_label = c->next_label++;
    if (!emit_branch(c, IR_BR_IF, condition, yes_label) ||
        !emit_label(c, no_label))
      return bad;
    bool result_match = n->kind == HIR_SEM_MATCH_RESULT;
    if (result_match &&
        !push_value(c, n->alt_name,
                    (sem_value_t){HIR_SEM_I64, scrutinee.payload, -1}))
      return bad;
    sem_value_t no = lower_expr(t, n->otherwise, c, depth + 1);
    if (result_match)
      --c->count;
    if (!value_ok(no))
      return bad;
    int no_pred = c->current_label;
    if (!emit_branch(c, IR_BR, -1, join_label) || !emit_label(c, yes_label))
      return bad;
    if (match && !push_value(c, n->name,
                             (sem_value_t){HIR_SEM_I64, scrutinee.payload, -1}))
      return bad;
    sem_value_t yes = lower_expr(t, n->rhs, c, depth + 1);
    if (match)
      --c->count;
    if (!value_ok(yes))
      return bad;
    int yes_pred = c->current_label;
    if (!emit_branch(c, IR_BR, -1, join_label) || !emit_label(c, join_label))
      return bad;
    return emit_join(c, n->type, no_pred, no, yes_pred, yes);
  }
  sem_value_t left = lower_expr(t, n->lhs, c, depth + 1);
  if (!value_ok(left))
    return bad;
  sem_value_t right = lower_expr(t, n->rhs, c, depth + 1);
  if (!value_ok(right))
    return bad;
  hir_inst_t inst = instruction(IR_NOP);
  inst.a = left.payload;
  inst.b = right.payload;
  switch (n->kind) {
  case HIR_SEM_ADD:
    inst.op = IR_ADD_I64;
    break;
  case HIR_SEM_SUB:
    inst.op = IR_SUB_I64;
    break;
  case HIR_SEM_MUL:
    inst.op = IR_MUL_I64;
    break;
  case HIR_SEM_DIV:
    inst.op = IR_DIV_I64;
    break;
  case HIR_SEM_EQ:
    inst.op = IR_CMP_I64;
    inst.cmp = IR_CMP_EQ;
    break;
  case HIR_SEM_LT:
    inst.op = IR_CMP_I64;
    inst.cmp = IR_CMP_LT;
    break;
  case HIR_SEM_LE:
    inst.op = IR_CMP_I64;
    inst.cmp = IR_CMP_LE;
    break;
  case HIR_SEM_GT:
    inst.op = IR_CMP_I64;
    inst.cmp = IR_CMP_GT;
    break;
  case HIR_SEM_GE:
    inst.op = IR_CMP_I64;
    inst.cmp = IR_CMP_GE;
    break;
  default:
    return bad;
  }
  int result = ir_emit(c->func, inst);
  return result < 0 ? bad : (sem_value_t){n->type, result, -1};
}
bool hir_sem_lower(const hir_sem_tree_t *t, hir_func_t *dst, char *err,
                   size_t cap) {
  if (!func_is_empty(dst))
    return errf(err, cap, "HIR lowering requires empty destination");
  if (!hir_sem_verify(t, err, cap))
    return false;
  hir_func_t tmp = {0};
  lower_ctx_t c = {
      .func = &tmp, .next_label = 1, .budget = HIR_SEM_MAX_EXPANSION};
  tmp.param_count = t->param_count;
  if (tmp.param_count) {
    tmp.param_types = calloc(tmp.param_count, sizeof(*tmp.param_types));
    if (!tmp.param_types)
      return errf(err, cap, "HIR ABI parameter allocation failed");
  }
  if (!emit_label(&c, 0))
    goto fail;
  for (size_t i = 0; i < t->param_count; i++) {
    hir_inst_t in = instruction(IR_LOAD_LOCAL);
    in.imm = (int64_t)i;
    int id = ir_emit(&tmp, in);
    if (id < 0)
      goto fail;
    if (t->params[i].type == HIR_SEM_BOOL) {
      hir_inst_t zero = instruction(IR_CONST_I64);
      int zero_id = ir_emit(&tmp, zero);
      if (zero_id < 0)
        goto fail;
      hir_inst_t normalize = instruction(IR_CMP_I64);
      normalize.a = id;
      normalize.b = zero_id;
      normalize.cmp = IR_CMP_NE;
      id = ir_emit(&tmp, normalize);
      if (id < 0)
        goto fail;
    }
    c.entries[c.count++] =
        (lower_binding_t){.name = t->params[i].name,
                          .type = t->params[i].type,
                          .value = {t->params[i].type, id, -1}};
  }
  sem_value_t value = lower_expr(t, t->root, &c, 0);
  if (!value_ok(value) || value.type != HIR_SEM_I64)
    goto fail;
  hir_inst_t ret = instruction(IR_RET);
  ret.a = value.payload;
  if (!emit_nonvalue(&c, ret))
    goto fail;
  if (!ir_verify(&tmp, err, cap))
    goto fail;
  *dst = tmp;
  return true;
fail:
  ir_func_free(&tmp);
  if (err && cap && !err[0])
    snprintf(err, cap, "failed lowering HIR semantic equation");
  return false;
}
