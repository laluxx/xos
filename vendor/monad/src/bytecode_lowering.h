#ifndef BYTECODE_LOWERING_H
#define BYTECODE_LOWERING_H

#include "bytecode.h"

#ifdef __cplusplus
extern "C" {
#endif

struct AST;

/* Eligibility is a deterministic property of the fully inferred AST. A false
   result means callers must use the existing compiler path; reason, when
   non-NULL, points to a static explanation string. */
bool bc_ast_bytecode_eligible(const struct AST *ast, const char **reason);

/* Lower an eligible scalar expression into program. program must be an
   initialized BcProgram. On failure it is unchanged; on success its old
   contents are replaced with the verified program. Supported forms are
   integer/Float/Bool literals, unary negation/not, binary arithmetic and
   comparisons, and if expressions with matching scalar branch types. The
   source_file string must outlive the program when debug spans are enabled. */
bool bc_ast_lower(const struct AST *ast, const char *source_file,
                  BcProgram *program, BcError *error);

#ifdef __cplusplus
}
#endif
#endif
