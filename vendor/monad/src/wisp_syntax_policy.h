#ifndef WISP_SYNTAX_POLICY_H
#define WISP_SYNTAX_POLICY_H

#include <stdbool.h>

/*
 * Pure surface-syntax policy.  These queries classify already grouped text;
 * they do not inspect arities, mutate token streams, or perform expansion.
 */
int wisp_syntax_operator_precedence(const char *name);
const char *wisp_syntax_canonical_operator(const char *name);
bool wisp_syntax_register_fixity(const char *name, int precedence,
                                 bool right_associative);
void wisp_syntax_clear_registered_fixities(void);
bool wisp_syntax_token_can_call_group(const char *text);
bool wisp_syntax_group_contains_quote(const char *text);
bool wisp_syntax_is_infix_operator(const char *text);
bool wisp_syntax_is_right_associative(const char *text);

#endif
