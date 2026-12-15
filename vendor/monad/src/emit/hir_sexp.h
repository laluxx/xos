/// hir_sexp.h — canonical Lisp notation for the verified HIR semantic tree
//// Public, bounded and failure-atomic transport
#ifndef MONAD_HIR_SEXP_H
#define MONAD_HIR_SEXP_H
#include "hir_semantic.h"

/* Lisp is syntax for exactly the same typed semantic tree as mathematical
 * Monad notation. This is a version-1 readable *notation*, not a macro
 * evaluator or a new source language. The parser uses the existing HIR
 * constructors and the mandatory scope/type/effect verifier.
 *
 * (equation name (params (x Int) (y Int)) <expression>)
 *
 * Forms: (int signed-decimal), (ref name Type),
 * (add|sub|mul|div|eq|lt|le|gt|ge x y),
 * (def name initializer body), (guard test yes no),
 * (some x), (none), (ok x), (err x),
 * (match-option scrutinee some-name yes none),
 * (match-result scrutinee ok-name yes err-name no),
 * (region name body).
 * Types: Int, Bool, OptionInt, ResultIntInt.
 *
 * The output canonicalizes whitespace and expands sharing in the small,
 * bounded semantic DAG into the structural Lisp tree. Source locations,
 * macros and hygiene remain the responsibility of Monad Core.
 */
#define HIR_SEXP_MAX_BYTES 262144u
bool hir_sem_write_sexp(FILE *out, const hir_sem_tree_t *tree,
                        char *err, size_t err_len);
/* Destination must be zero-initialized. Any parse/verify failure leaves it
 * unchanged. Never grants proof flags or returns unchecked HIR. */
bool hir_sem_parse_sexp(const char *source, hir_sem_tree_t *empty_destination,
                        char *err, size_t err_len);
#endif
