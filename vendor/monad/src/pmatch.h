#ifndef PMATCH_H
#define PMATCH_H

#include "reader.h"

/// Pattern Match Parser
//
// Parses `pattern -> expr` clauses from the token stream inside a
// function body that does NOT start with `(`.
//
// Called from the define/lambda parsing path in reader.c after the
// optional docstring has been consumed, when the next token is not
// TOK_LPAREN.

/// Pattern Parser

// Parse a single ASTPattern from the current token stream.
// Handles: _ (wildcard), variables, numeric literals, list patterns [...]
ASTPattern parse_pattern(Parser *p);

// Parse all `pattern -> expr` clauses until TOK_RPAREN or TOK_EOF.
// param_count tells us how many patterns to expect per clause.
// Returns an AST_PMATCH node owning all parsed clauses.
AST *parse_pmatch_clauses(Parser *p, int param_count);
AST *parse_match_clauses(Parser *p, int param_count);

ASTPattern parse_single_pattern(Parser *p);
bool pmatch_register_pattern_alias(const char *name,
                                   const char *const *parameters,
                                   size_t parameter_count,
                                   const char *target_pattern);
// Query the current alias scope without consuming a source pattern.
bool pmatch_is_pattern_alias(const char *name);
void pmatch_clear_pattern_aliases(void);
typedef struct PmatchPatternAliasScope PmatchPatternAliasScope;
PmatchPatternAliasScope *pmatch_pattern_alias_scope_push(void);
void pmatch_pattern_alias_scope_pop(PmatchPatternAliasScope *scope);

// Look ahead without consuming input to test whether the next clause uses
// this many source patterns.
bool pmatch_first_clause_matches_arity(Parser *p, int pattern_count);

/// Desugarer

void pmatch_rename_anon_params(AST *pm, ASTParam *params, int param_count);

// Enforce `_` in a function signature as an ignored-argument contract.
// Any parameter whose type_name is "_" must be matched with `_` in every
// pmatch clause, so it cannot later be renamed or used as a binder.
void pmatch_validate_ignored_signature_params(AST *pm, ASTParam *params,
                                              int param_count);

// Transform an AST_PMATCH node into an equivalent conditional AST
// given the function's parameter list.
//
// Discrete constructor and integer-literal clauses are emitted as
// same-selector equality chains.  codegen.c recognizes that shape and
// lowers it with LLVMBuildSwitch, giving pmatch-backed constructor
// dispatch the same jump-table-friendly IR as explicit switch forms.
// Guarded clauses and structural/list/string matches keep conditional
// lowering because their predicates are not single-tag dispatch.
// The returned AST is freshly allocated and owned by the caller.
// Called from codegen before the lambda body is compiled.
AST *pmatch_desugar(AST *pmatch_node, ASTParam *params, int param_count);

/// Utilities

// Free a single ASTPattern and all its children.
// Thin wrapper around ast_pattern_free for stack-allocated patterns.
void pattern_free(ASTPattern *p);

void pmatch_field_accessor_name(char *buffer, size_t capacity,
                                const char *constructor, int field_index);

#endif
