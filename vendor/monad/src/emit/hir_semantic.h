/// hir_semantic.h — typed, scoped, guarded HIR equations above executable SSA
//// Contract and types
#ifndef MONAD_HIR_SEMANTIC_H
#define MONAD_HIR_SEMANTIC_H
#include "hir.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* This is a semantic source tree; do not confuse it with executable MDIR.
 * It does not grant QTT proof authority. All lowering is reverified by Emit. */
#define HIR_SEM_MAX_NODES 4096u
#define HIR_SEM_MAX_PARAMS 16u
#define HIR_SEM_MAX_DEPTH 96u
#define HIR_SEM_MAX_EXPANSION 32768u

typedef enum {
  HIR_SEM_I64 = 1,
  HIR_SEM_BOOL = 2,
  HIR_SEM_OPTION_I64 = 3,
  HIR_SEM_RESULT_I64 = 4
} hir_sem_type_t;
typedef enum {
  HIR_SEM_LITERAL,
  HIR_SEM_REFERENCE,
  HIR_SEM_ADD,
  HIR_SEM_SUB,
  HIR_SEM_MUL,
  HIR_SEM_DIV,
  HIR_SEM_EQ,
  HIR_SEM_LT,
  HIR_SEM_LE,
  HIR_SEM_GT,
  HIR_SEM_GE,
  HIR_SEM_DEFINE,
  HIR_SEM_GUARD,
  HIR_SEM_SOME,
  HIR_SEM_NONE,
  HIR_SEM_OK,
  HIR_SEM_ERR,
  HIR_SEM_MATCH_OPTION,
  HIR_SEM_MATCH_RESULT,
  HIR_SEM_REGION
} hir_sem_kind_t;
/* Effects are inferred, not trusted annotations. */
enum { HIR_SEM_EFFECT_PURE = 0, HIR_SEM_EFFECT_MAY_TRAP = 1u };

typedef struct {
  hir_sem_kind_t kind;
  hir_sem_type_t type;
  int lhs, rhs, otherwise; /* -1 for unused children; indices precede parent */
  int64_t literal;
  char *name;     /* owned on REFERENCE, DEFINE, MATCH, REGION */
  char *alt_name; /* owned Err payload binder on RESULT match */
} hir_sem_node_t;

typedef struct {
  char *name;
  hir_sem_type_t type;
} hir_sem_param_t;

typedef struct {
  char *equation_name;
  hir_sem_param_t params[HIR_SEM_MAX_PARAMS];
  size_t param_count;
  hir_sem_node_t *nodes;
  size_t count, capacity;
  int root; /* explicit semantic root; must yield i64 */
} hir_sem_tree_t;

/* Builders reject ill-formed names, unsupported types and invalid child IDs;
 * they never take ownership of caller-provided strings. A failed append does
 * not change node count. The verifier additionally enforces lexical scoping. */
/* Initialize zero-initialized storage; free every successfully initialized
 * tree exactly once with hir_sem_free. */
bool hir_sem_init(hir_sem_tree_t *tree, const char *equation_name);
void hir_sem_free(hir_sem_tree_t *tree);
bool hir_sem_param(hir_sem_tree_t *tree, const char *name, hir_sem_type_t type);
int hir_sem_literal(hir_sem_tree_t *tree, int64_t value);
int hir_sem_reference(hir_sem_tree_t *tree, const char *name,
                      hir_sem_type_t type);
int hir_sem_binary(hir_sem_tree_t *tree, hir_sem_kind_t kind, int left,
                   int right);
int hir_sem_define(hir_sem_tree_t *tree, const char *name, int value, int body);
int hir_sem_guard(hir_sem_tree_t *tree, int condition, int then_node,
                  int otherwise_node);
/* Tagged values retain their full i64 payload in a separate SSA register.
 * Option and Result matches are exhaustive; each arm is required and its
 * payload binder exists only within that arm. */
int hir_sem_some(hir_sem_tree_t *tree, int value);
int hir_sem_none(hir_sem_tree_t *tree);
int hir_sem_ok(hir_sem_tree_t *tree, int value);
int hir_sem_err(hir_sem_tree_t *tree, int value);
int hir_sem_match_option(hir_sem_tree_t *tree, int scrutinee,
                         const char *some_binder, int some_arm, int none_arm);
int hir_sem_match_result(hir_sem_tree_t *tree, int scrutinee,
                         const char *ok_binder, int ok_arm,
                         const char *err_binder, int err_arm);
/* Named, typed lexical boundary; it grants no effect or QTT authority. */
int hir_sem_region(hir_sem_tree_t *tree, const char *name, int body);
bool hir_sem_set_root(hir_sem_tree_t *tree, int root);
bool hir_sem_verify(const hir_sem_tree_t *tree, char *err, size_t err_len);
bool hir_sem_effects(const hir_sem_tree_t *tree, unsigned *out, char *err,
                     size_t err_len);
/* Verifier-gated, stable, UTF-8 semantic-tree projection. Does not compile. */
bool hir_sem_print(FILE *out, const hir_sem_tree_t *tree, char *err,
                   size_t err_len);
/* Failure-atomic: requires an empty destination. Each equation is lowered
 * into verified executable HIR/SSA, using real CFG branches and PHI joins.
 * Parameters and return remain scalar i64 ABI values (BOOL is normalized as
 * 0/1); tagged values are supported internally and through scoped bindings. */
bool hir_sem_lower(const hir_sem_tree_t *tree, hir_func_t *empty_destination,
                   char *err, size_t err_len);
#endif
