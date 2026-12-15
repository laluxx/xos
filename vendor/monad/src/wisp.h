#ifndef WISP_H
#define WISP_H

#include <stdbool.h>
/*
 * wisp — arity and type driven syntax expansion
 *
 * PHILOSOPHY
 * Arity is structure. Indentation only marks where variadic forms end.
 * Fixed-arity forms consume exactly N arguments regardless of whitespace:
 *
 *   DrawFPS       <- arity 2, grabs next 2 tokens unconditionally
 *   600
 *   600
 *
 *   until WindowShouldClose   <- variadic, owns all indented lines below
 *     BeginDrawing
 *     ClearBackground BLACK
 *     DrawFPS                 <- fixed arity 2, reaches past until's indent
 *   600
 *   600
 *     EndDrawing
 *
 * Infix calls still work:  if x `<` 10  ->  (if (< x 10) ...)
 * Normal s-expressions pass through untouched.
 *
 * ARITY SOURCES
 *   1. Frontend/session registrations and source-local definitions
 *   2. Per-compilation host imports supplied to
 * wisp_parse_all_with_arity_lookup Fixed syntax forms are initialized by the
 * shared parser for every caller.
 */

#include "env.h"
#include "reader.h"

ASTList wisp_parse_all(const char *source, const char *filename);
void wisp_register_arity(const char *name, int arity);
void wisp_register_arities_from_env(Env *env);
void wisp_register_arities_from_source(const char *source);
void wisp_clear_arities(void);
typedef struct WispArityScope WispArityScope;
WispArityScope *wisp_arity_scope_push(void);
void wisp_arity_scope_pop(WispArityScope *scope);
void wisp_set_trace(bool enabled);
int wisp_get_arity(const char *name);
/* Look up an arity in the active source's local and imported Wisp context.
 * Returns -2 when parsing has no active Wisp arity table or the name is
 * unknown. */
int wisp_get_active_arity(const char *name);
/* Embedded live evaluators keep Syntax transformers in the persistent image
 * so a macro definition loaded in one form is available to later forms. */
void wisp_set_preserve_macros(bool enabled);

typedef struct WispPersistentState WispPersistentState;
typedef int (*WispArityLookup)(void *context, const char *name);
WispPersistentState *wisp_persistent_state_create(void);
void wisp_persistent_state_destroy(WispPersistentState *state);
bool wisp_persistent_state_enter(WispPersistentState *state);
void wisp_persistent_state_leave(WispPersistentState *state);
ASTList wisp_parse_all_with_arity_lookup(const char *source,
                                         const char *filename,
                                         WispArityLookup lookup, void *context);

typedef enum {
  WISP_INPUT_COMPLETE,
  WISP_INPUT_INCOMPLETE,
  WISP_INPUT_INVALID
} WispInputStatus;

WispInputStatus wisp_classify_input(const char *source,
                                    bool terminated_by_blank_line);

#endif
