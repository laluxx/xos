#ifndef READER_SYNTAX_H
#define READER_SYNTAX_H

#include "compiler_diagnostic.h"
#include <stdbool.h>
#include <stddef.h>

/* Language-declared, scoped expression and indentation-block readers. */
void reader_syntax_set_diagnostic_policy(const MonDiagnosticPolicy *policy);
char *reader_syntax_expand(const char *source, const char *filename);
/* True after expansion emitted a syntax diagnostic; lets the caller avoid
 * relabeling a declaration error as an allocation failure. */
bool reader_syntax_had_error(void);
/* Register a module's syntax declarations before recursively compiling its
 * imports. This makes direct syntax imports available across dependency
 * cycles; the normal expansion pass deduplicates the declarations. */
bool reader_syntax_register_declarations(const char *source,
                                         const char *filename);
/* Expand a declared one-hole type notation, returning a newly allocated
 * canonical type spelling, or NULL when no active notation matches. */
char *reader_type_syntax_expand(const char *type_text);
int reader_type_syntax_is_active(const char *open, const char *close);
/* Resolve one active tuple-form rule for a reader and component count.
 * Returns 1 on a unique match, 0 when none matches, and -1 on ambiguity. */
int reader_tuple_syntax_lookup(const char *reader_type, size_t arity,
                               const char **target);
/* Resolve the longest active prefix rule matching the start of text for a
 * reader type. Returns 1 on a match or 0 when none matches; ambiguous readers
 * emit the reader's usual diagnostic. */
int reader_prefix_syntax_lookup(const char *reader_type, const char *text,
                                const char **target, size_t *token_length);
/* A collection notation can independently declare its value constructors and
 * bounded-comprehension eliminator.  This keeps brace syntax generic: the
 * reader only elaborates to the functions named by the active module. */
int reader_term_syntax_lookup(const char *open, const char *close,
                              const char **empty_target,
                              const char **elements_target,
                              const char **filter_target);
void reader_syntax_scope_push(const char *owner_file);
void reader_syntax_scope_allow(const char *owner_file);
void reader_syntax_scope_pop(void);
void reader_syntax_clear(void);
/* Batch workers retain Core reader declarations while dropping registrations
 * owned by ordinary test/user modules. */
void reader_syntax_clear_noncore(const char *core_dir);

#endif
