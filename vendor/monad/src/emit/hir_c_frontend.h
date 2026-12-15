/// hir_c_frontend.h — C-source AST to the SAME verified HIR as Monad Lisp
//// First strictly typed and bounded C frontend integration seam
#ifndef MONAD_HIR_C_FRONTEND_H
#define MONAD_HIR_C_FRONTEND_H
#include "hir_c_abi.h"
#include "hir_semantic.h"

/* The input is an already-parsed C expression DAG. This is a frontend
 * adapter, NOT a C parser or a claim of full ISO C compliance. Later parser,
 * declarations, conversions, object lifetime and provenance feed this seam.
 * The accepted subset contains signed 64-bit expressions with no narrowing.
 * As in ISO C, tests of signed arithmetic compare only defined (no overflow)
 * inputs. Unlike a general frontend, unsigned and memory operations are
 * explicitly rejected until corresponding typed HIR semantics are available.
 */
typedef enum {
  HIR_C_AST_PARAMETER, HIR_C_AST_INTEGER,
  HIR_C_AST_ADD, HIR_C_AST_SUB, HIR_C_AST_MUL,
  HIR_C_AST_EQ, HIR_C_AST_LT, HIR_C_AST_CONDITIONAL
} hir_c_ast_kind_t;

typedef struct {
  hir_c_ast_kind_t kind;
  hir_c_scalar_t type;
  int left,right,third;   /* children must precede parents */
  int64_t integer;        /* literal; also index for PARAMETER */
} hir_c_ast_node_t;

typedef struct {
  const char *name;
  hir_c_target_t target;
  const char *const *parameters; /* signed long long only */
  size_t parameter_count;
  const hir_c_ast_node_t *nodes;
  size_t node_count;
  size_t root;
} hir_c_function_t;

/* Destination is empty on entry and unchanged on any failure. Caller owns
 * the resulting HIR function; neither parser nor optimizer state is shared. */
bool hir_c_lower_i64(const hir_c_function_t *source,hir_func_t *destination,
                     char *err,size_t err_len);
#endif
