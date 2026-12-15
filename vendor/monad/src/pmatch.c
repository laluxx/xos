#include "pmatch.h"
#include "reader.h"
#include "reader_syntax.h"
#include "types.h"
#include "wisp.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/// TODO [0/2]
// - [ ] First optimize the normal path, then
// - [ ] pmatch should always produce jump tables when appropriate

extern const char *layout_get_field_name(const char *layout_name, int index);

typedef struct PmatchPatternAlias {
  char *name;
  char **parameters;
  size_t parameter_count;
  ASTPattern target;
  struct PmatchPatternAlias *next;
} PmatchPatternAlias;

struct PmatchPatternAliasScope {
  PmatchPatternAlias *saved;
  struct PmatchPatternAliasScope *previous;
};

static MONAD_THREAD_LOCAL PmatchPatternAlias *g_pattern_aliases;
static MONAD_THREAD_LOCAL PmatchPatternAliasScope *g_pattern_alias_scopes;

static char *my_strdup(const char *s) {
  char *r = malloc(strlen(s) + 1);
  strcpy(r, s);
  return r;
}

void pmatch_field_accessor_name(char *buffer, size_t capacity,
                                const char *constructor, int field_index) {
  size_t at = 0;
  int written = snprintf(buffer, capacity, "__field_");
  if (written < 0 || capacity == 0)
    return;
  at = (size_t)written < capacity ? (size_t)written : capacity - 1;
  for (const unsigned char *p = (const unsigned char *)constructor;
       *p && at + 1 < capacity; p++) {
    if (isalnum(*p) || *p == '_') {
      buffer[at++] = (char)*p;
      buffer[at] = '\0';
    } else {
      written = snprintf(buffer + at, capacity - at, "_x%02x", *p);
      if (written < 0)
        break;
      size_t room = capacity - at;
      at += (size_t)written < room ? (size_t)written : room - 1;
    }
  }
  if (at < capacity)
    snprintf(buffer + at, capacity - at, "_%d", field_index);
}

/// Pattern Parser

static Token parser_advance(Parser *p) {
  Token t = p->current;
  p->current = lexer_next_token(p->lexer);
  return t;
}

static bool parser_at(Parser *p, TokenType t) { return p->current.type == t; }

static void pmatch_pattern_alias_free(PmatchPatternAlias *alias) {
  if (!alias)
    return;
  free(alias->name);
  for (size_t i = 0; i < alias->parameter_count; i++)
    free(alias->parameters[i]);
  free(alias->parameters);
  ast_pattern_free(&alias->target);
  free(alias);
}

void pmatch_clear_pattern_aliases(void) {
  while (g_pattern_aliases) {
    PmatchPatternAlias *next = g_pattern_aliases->next;
    pmatch_pattern_alias_free(g_pattern_aliases);
    g_pattern_aliases = next;
  }
}

PmatchPatternAliasScope *pmatch_pattern_alias_scope_push(void) {
  PmatchPatternAliasScope *scope = calloc(1, sizeof(*scope));
  if (!scope)
    return NULL;
  scope->saved = g_pattern_aliases;
  scope->previous = g_pattern_alias_scopes;
  g_pattern_aliases = NULL;
  g_pattern_alias_scopes = scope;
  return scope;
}

void pmatch_pattern_alias_scope_pop(PmatchPatternAliasScope *scope) {
  if (!scope || scope != g_pattern_alias_scopes)
    return;
  pmatch_clear_pattern_aliases();
  g_pattern_aliases = scope->saved;
  g_pattern_alias_scopes = scope->previous;
  free(scope);
}

static PmatchPatternAlias *pmatch_pattern_alias_find(const char *name) {
  if (!name)
    return NULL;
  for (PmatchPatternAlias *alias = g_pattern_aliases; alias;
       alias = alias->next)
    if (strcmp(alias->name, name) == 0)
      return alias;
  return NULL;
}

bool pmatch_is_pattern_alias(const char *name) {
  return pmatch_pattern_alias_find(name) != NULL;
}

static ASTPattern pmatch_pattern_copy_substituting(
    const ASTPattern *source, const char *const *parameters,
    const ASTPattern *arguments, size_t parameter_count) {
  ASTPattern copy = {0};
  if (!source)
    return copy;
  if (source->kind == PAT_VAR && source->var_name) {
    for (size_t i = 0; i < parameter_count; i++)
      if (strcmp(source->var_name, parameters[i]) == 0)
        return pmatch_pattern_copy_substituting(&arguments[i], NULL, NULL, 0);
  }

  copy = *source;
  copy.var_name = source->var_name ? my_strdup(source->var_name) : NULL;
  copy.elements = NULL;
  copy.tail = NULL;
  copy.ctor_fields = NULL;
  copy.value_expr = ast_clone(source->value_expr);
  if (source->element_count > 0) {
    copy.elements =
        calloc((size_t)source->element_count, sizeof(*copy.elements));
    if (!copy.elements)
      goto allocation_failure;
    for (int i = 0; i < source->element_count; i++)
      copy.elements[i] = pmatch_pattern_copy_substituting(
          &source->elements[i], parameters, arguments, parameter_count);
  }
  if (source->tail) {
    copy.tail = calloc(1, sizeof(*copy.tail));
    if (!copy.tail)
      goto allocation_failure;
    *copy.tail = pmatch_pattern_copy_substituting(source->tail, parameters,
                                                  arguments, parameter_count);
  }
  if (source->ctor_field_count > 0) {
    copy.ctor_fields =
        calloc((size_t)source->ctor_field_count, sizeof(*copy.ctor_fields));
    if (!copy.ctor_fields)
      goto allocation_failure;
    for (int i = 0; i < source->ctor_field_count; i++)
      copy.ctor_fields[i] = pmatch_pattern_copy_substituting(
          &source->ctor_fields[i], parameters, arguments, parameter_count);
  }
  return copy;

allocation_failure:
  ast_pattern_free(&copy);
  READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                  "out of memory expanding pattern synonym");
}

bool pmatch_register_pattern_alias(const char *name,
                                   const char *const *parameters,
                                   size_t parameter_count,
                                   const char *target_pattern) {
  if (!name || !name[0] || !target_pattern || (parameter_count && !parameters))
    return false;

  size_t target_length = strlen(target_pattern);
  bool grouped = target_length > 0 &&
                 (target_pattern[0] == '(' || target_pattern[0] == '[' ||
                  target_pattern[0] == '{');
  bool has_top_level_space = false;
  int depth = 0;
  for (const char *at = target_pattern; *at; at++) {
    if (*at == '(' || *at == '[' || *at == '{')
      depth++;
    else if (*at == ')' || *at == ']' || *at == '}') {
      if (depth > 0)
        depth--;
    } else if (depth == 0 && isspace((unsigned char)*at)) {
      has_top_level_space = true;
    }
  }
  char *pattern_source = NULL;
  if (!grouped && has_top_level_space) {
    pattern_source = malloc(target_length + 3);
    if (pattern_source)
      snprintf(pattern_source, target_length + 3, "(%s)", target_pattern);
  } else {
    pattern_source = strdup(target_pattern);
  }
  if (!pattern_source)
    return false;

  Lexer lexer;
  lexer_init(&lexer, pattern_source);
  Parser parser = {0};
  parser.lexer = &lexer;
  parser.current = lexer_next_token(&lexer);
  ASTPattern target = parse_single_pattern(&parser);
  bool valid = parser.current.type == TOK_EOF;
  free(parser.current.value);
  free(pattern_source);
  if (!valid) {
    ast_pattern_free(&target);
    return false;
  }

  PmatchPatternAlias *alias = calloc(1, sizeof(*alias));
  if (!alias) {
    ast_pattern_free(&target);
    return false;
  }
  alias->name = strdup(name);
  alias->parameters = parameter_count
                          ? calloc(parameter_count, sizeof(*alias->parameters))
                          : NULL;
  alias->parameter_count = parameter_count;
  alias->target = target;
  if (!alias->name || (parameter_count && !alias->parameters)) {
    pmatch_pattern_alias_free(alias);
    return false;
  }
  for (size_t i = 0; i < parameter_count; i++) {
    alias->parameters[i] = strdup(parameters[i]);
    if (!alias->parameters[i]) {
      pmatch_pattern_alias_free(alias);
      return false;
    }
  }

  PmatchPatternAlias **link = &g_pattern_aliases;
  while (*link && strcmp((*link)->name, name) != 0)
    link = &(*link)->next;
  if (*link) {
    PmatchPatternAlias *previous = *link;
    alias->next = previous->next;
    *link = alias;
    pmatch_pattern_alias_free(previous);
  } else {
    alias->next = g_pattern_aliases;
    g_pattern_aliases = alias;
  }
  return true;
}

static PmatchPatternAlias *pmatch_infix_pattern_alias_find(const char *op);

static bool pmatch_alias_application_ahead(Parser *p, bool parenthesized) {
  if (!p)
    return false;
  if (parenthesized) {
    if (!parser_at(p, TOK_LPAREN))
      return false;
    Lexer lookahead = *p->lexer;
    Token first = lexer_next_token(&lookahead);
    bool found = first.type == TOK_SYMBOL && first.value &&
                 (pmatch_pattern_alias_find(first.value) != NULL ||
                  pmatch_infix_pattern_alias_find(first.value) != NULL);
    free(first.value);
    return found;
  }
  return parser_at(p, TOK_SYMBOL) && p->current.value &&
         (pmatch_pattern_alias_find(p->current.value) != NULL ||
          pmatch_infix_pattern_alias_find(p->current.value) != NULL);
}

static PmatchPatternAlias *pmatch_infix_pattern_alias_find(const char *op) {
  if (!op)
    return NULL;
  size_t op_length = strlen(op);
  for (PmatchPatternAlias *alias = g_pattern_aliases; alias;
       alias = alias->next) {
    size_t name_length = strlen(alias->name);
    if (name_length == op_length + 2 && alias->name[0] == '_' &&
        alias->name[name_length - 1] == '_' &&
        memcmp(alias->name + 1, op, op_length) == 0)
      return alias;
  }
  return NULL;
}

static PmatchPatternAlias *pmatch_infix_pattern_alias_ahead(Parser *p) {
  if (!p || !parser_at(p, TOK_LPAREN))
    return NULL;
  Lexer lookahead = *p->lexer;
  int depth = 0;
  bool has_lhs = false;
  bool has_operator = false;
  bool has_rhs = false;
  bool has_close = false;
  PmatchPatternAlias *alias = NULL;
  Token token = lexer_next_token(&lookahead);
  while (token.type != TOK_EOF) {
    if (token.type == TOK_RPAREN && depth == 0) {
      has_close = true;
      free(token.value);
      break;
    }
    if (token.type == TOK_LPAREN || token.type == TOK_LBRACKET ||
        token.type == TOK_LBRACE) {
      depth++;
    } else if (token.type == TOK_RPAREN || token.type == TOK_RBRACKET ||
               token.type == TOK_RBRACE) {
      if (depth == 0) {
        free(token.value);
        break;
      }
      depth--;
    }

    if (depth == 0 && !has_operator && has_lhs && token.type == TOK_SYMBOL &&
        token.value) {
      alias = pmatch_infix_pattern_alias_find(token.value);
      if (alias) {
        has_operator = true;
        free(token.value);
        token = lexer_next_token(&lookahead);
        continue;
      }
    }

    if (has_operator)
      has_rhs = true;
    else
      has_lhs = true;
    free(token.value);
    token = lexer_next_token(&lookahead);
  }
  if (token.type == TOK_EOF)
    free(token.value);
  return has_close && has_operator && has_rhs ? alias : NULL;
}

static PmatchPatternAlias *pmatch_infix_pattern_alias_from_here(Parser *p) {
  if (!p)
    return NULL;

  Lexer lookahead = *p->lexer;
  Token token = p->current;
  bool token_owned = false;
  bool has_lhs = false;
  int depth = 0;
  PmatchPatternAlias *alias = NULL;
  while (token.type != TOK_EOF) {
    if (token.type == TOK_RPAREN && depth == 0) {
      if (token_owned)
        free(token.value);
      break;
    }
    if (depth == 0 && has_lhs && token.type == TOK_SYMBOL && token.value) {
      alias = pmatch_infix_pattern_alias_find(token.value);
      if (alias) {
        if (token_owned)
          free(token.value);
        break;
      }
    }

    if (token.type == TOK_LPAREN || token.type == TOK_LBRACKET ||
        token.type == TOK_LBRACE) {
      depth++;
    } else if (token.type == TOK_RPAREN || token.type == TOK_RBRACKET ||
               token.type == TOK_RBRACE) {
      if (depth > 0)
        depth--;
      if (depth == 0)
        has_lhs = true;
    } else if (depth == 0) {
      has_lhs = true;
    }

    if (token_owned)
      free(token.value);
    token_owned = true;
    token = lexer_next_token(&lookahead);
  }
  if (token.type == TOK_EOF && token_owned)
    free(token.value);
  return alias;
}

static ASTPattern pmatch_parse_pattern_alias(Parser *p, bool parenthesized) {
  ASTPattern invalid = {0};
  if (parenthesized)
    parser_advance(p);
  if (!parser_at(p, TOK_SYMBOL) || !p->current.value)
    return invalid;
  PmatchPatternAlias *alias = pmatch_pattern_alias_find(p->current.value);
  if (!alias)
    alias = pmatch_infix_pattern_alias_find(p->current.value);
  if (!alias)
    return invalid;
  parser_advance(p);

  ASTPattern *arguments =
      alias->parameter_count
          ? calloc(alias->parameter_count, sizeof(*arguments))
          : NULL;
  if (alias->parameter_count && !arguments)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                    p->current.column,
                    "out of memory instantiating pattern synonym");
  bool complete = true;
  for (size_t i = 0; i < alias->parameter_count; i++) {
    if (parser_at(p, TOK_ARROW) || parser_at(p, TOK_PIPE) ||
        parser_at(p, TOK_RPAREN) || parser_at(p, TOK_EOF)) {
      complete = false;
      break;
    }
    arguments[i] = parse_single_pattern(p);
  }
  if (parenthesized) {
    if (!parser_at(p, TOK_RPAREN))
      complete = false;
    else
      parser_advance(p);
  }

  ASTPattern result = {0};
  if (complete)
    result = pmatch_pattern_copy_substituting(
        &alias->target, (const char *const *)alias->parameters, arguments,
        alias->parameter_count);
  else
    result.kind = PAT_WILDCARD;
  for (size_t i = 0; i < alias->parameter_count; i++)
    ast_pattern_free(&arguments[i]);
  free(arguments);
  return result;
}

static bool parser_paren_has_top_level_comma(Parser *p) {
  if (!p || !parser_at(p, TOK_LPAREN))
    return false;
  Lexer probe = *p->lexer;
  int depth = 0;
  Token token = lexer_next_token(&probe);
  while (token.type != TOK_EOF) {
    if (token.type == TOK_RPAREN && depth == 0) {
      free(token.value);
      return false;
    }
    if (token.type == TOK_SYMBOL && token.value &&
        strcmp(token.value, ",") == 0 && depth == 0) {
      free(token.value);
      return true;
    }
    if (token.type == TOK_LPAREN || token.type == TOK_LBRACKET ||
        token.type == TOK_LBRACE)
      depth++;
    else if (token.type == TOK_RPAREN || token.type == TOK_RBRACKET ||
             token.type == TOK_RBRACE) {
      if (depth > 0)
        depth--;
    }
    free(token.value);
    token = lexer_next_token(&probe);
  }
  free(token.value);
  return false;
}

static bool parser_at_cons_separator(Parser *p) {
  return parser_at(p, TOK_SYMBOL) && p->current.value &&
         (strcmp(p->current.value, "∷") == 0 ||
          strcmp(p->current.value, "::") == 0);
}

static ASTPattern pmatch_parse_infix_pattern_lhs(Parser *p) {
  if (!parser_at(p, TOK_SYMBOL) || !p->current.value ||
      p->current.value[0] < 'A' || p->current.value[0] > 'Z')
    return parse_single_pattern(p);

  ASTPattern pattern = {0};
  pattern.kind = PAT_CONSTRUCTOR;
  pattern.var_name = my_strdup(p->current.value);
  parser_advance(p);

  int field_capacity = 0;
  while (!parser_at(p, TOK_RPAREN) && !parser_at(p, TOK_RBRACKET) &&
         !parser_at(p, TOK_EOF) && !parser_at_cons_separator(p) &&
         !(parser_at(p, TOK_SYMBOL) && p->current.value &&
           pmatch_infix_pattern_alias_find(p->current.value))) {
    if (parser_at(p, TOK_SYMBOL) && p->current.value &&
        strcmp(p->current.value, ",") == 0)
      break;
    if (pattern.ctor_field_count >= field_capacity) {
      int capacity = field_capacity == 0 ? 4 : field_capacity * 2;
      ASTPattern *fields =
          realloc(pattern.ctor_fields, sizeof(*fields) * (size_t)capacity);
      if (!fields) {
        ast_pattern_free(&pattern);
        READER_ERROR_ID(
            MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line, p->current.column,
            "out of memory while parsing infix constructor pattern");
      }
      pattern.ctor_fields = fields;
      field_capacity = capacity;
    }
    pattern.ctor_fields[pattern.ctor_field_count++] = parse_single_pattern(p);
  }
  return pattern;
}

static ASTPattern pmatch_parse_infix_pattern_tail(Parser *p) {
  PmatchPatternAlias *alias = pmatch_infix_pattern_alias_from_here(p);
  if (!alias)
    return pmatch_parse_infix_pattern_lhs(p);

  ASTPattern arguments[2] = {pmatch_parse_infix_pattern_lhs(p), {0}};
  parser_advance(p); /* infix operator */
  arguments[1] = pmatch_parse_infix_pattern_tail(p);
  ASTPattern result = pmatch_pattern_copy_substituting(
      &alias->target, (const char *const *)alias->parameters, arguments, 2);
  ast_pattern_free(&arguments[0]);
  ast_pattern_free(&arguments[1]);
  return result;
}

// Parse a single pattern element — used both at top level and inside [...]
ASTPattern parse_single_pattern(Parser *p) {
  ASTPattern pat = {0};
  PmatchPatternAlias *infix_alias = pmatch_infix_pattern_alias_ahead(p);
  if (infix_alias && infix_alias->parameter_count == 2) {
    parser_advance(p); /* opening parenthesis */
    ASTPattern arguments[2] = {pmatch_parse_infix_pattern_lhs(p), {0}};
    parser_advance(p); /* infix operator */
    arguments[1] = pmatch_parse_infix_pattern_tail(p);
    if (parser_at(p, TOK_RPAREN))
      parser_advance(p);
    else {
      ast_pattern_free(&arguments[0]);
      ast_pattern_free(&arguments[1]);
      READER_ERROR_ID(MON_DIAG_PATTERN_PARSER_RECOVERY, p->current.line,
                      p->current.column,
                      "expected closing parenthesis after infix pattern");
    }
    ASTPattern result = pmatch_pattern_copy_substituting(
        &infix_alias->target, (const char *const *)infix_alias->parameters,
        arguments, 2);
    ast_pattern_free(&arguments[0]);
    ast_pattern_free(&arguments[1]);
    return result;
  }

  bool lowercase_constructor_application = false;
  if (parser_at(p, TOK_LPAREN)) {
    Lexer probe = *p->lexer;
    Token head = lexer_next_token(&probe);
    Token argument = lexer_next_token(&probe);
    lowercase_constructor_application =
        head.type == TOK_SYMBOL && head.value && head.value[0] &&
        islower((unsigned char)head.value[0]) && argument.type != TOK_RPAREN &&
        argument.type != TOK_EOF &&
        !(argument.type == TOK_SYMBOL && argument.value &&
          (strcmp(argument.value, ",") == 0 ||
           strcmp(argument.value, "∷") == 0 ||
           strcmp(argument.value, "::") == 0));
    free(head.value);
    free(argument.value);
  }
  if (pmatch_alias_application_ahead(p, true))
    return pmatch_parse_pattern_alias(p, true);
  if (pmatch_alias_application_ahead(p, false))
    return pmatch_parse_pattern_alias(p, false);

  // Wildcard
  if (parser_at(p, TOK_SYMBOL) && strcmp(p->current.value, "_") == 0) {
    parser_advance(p);
    pat.kind = PAT_WILDCARD;
    return pat;
  }

  if (parser_at(p, TOK_SYMBOL) && strcmp(p->current.value, "nil") == 0) {
    parser_advance(p);
    pat.kind = PAT_LITERAL_NIL;
    return pat;
  }

  if (parser_at(p, TOK_SYMBOL) && strcmp(p->current.value, ",") == 0) {
    parser_advance(p);
    pat.kind = PAT_WILDCARD;
    return pat;
  }

  /* Agda-style inaccessible patterns name the term whose value is fixed by
   * the constructor indices. Keep the expression in the AST so dependent
   * checking can validate it and the ordinary matcher can enforce it. */
  if (parser_at(p, TOK_DOT) && p->current.value && p->current.value[0]) {
    pat.kind = PAT_VALUE_EXPR;
    pat.value_expr = ast_new_symbol(p->current.value);
    pat.value_expr->line = p->current.line;
    pat.value_expr->column = p->current.column;
    parser_advance(p);
    return pat;
  }

  // Numeric literal (positive)
  if (parser_at(p, TOK_NUMBER)) {
    const char *val = p->current.value;
    bool is_float = (strchr(val, '.') || strchr(val, 'e') || strchr(val, 'E'));
    pat.lit_value = atof(val);
    pat.kind = is_float ? PAT_LITERAL_FLOAT : PAT_LITERAL_INT;
    parser_advance(p);

    if (!is_float && parser_at(p, TOK_DOTDOT)) {
      parser_advance(p);
      if (parser_at(p, TOK_NUMBER)) {
        const char *end = p->current.value;
        bool end_is_float =
            strchr(end, '.') || strchr(end, 'e') || strchr(end, 'E');
        if (!end_is_float) {
          pat.kind = PAT_RANGE_INT;
          pat.range_end = atof(end);
          parser_advance(p);
        }
      }
    }
    return pat;
  }

  // Character literal — treat as integer (ASCII value)
  if (parser_at(p, TOK_CHAR)) {
    pat.kind = PAT_LITERAL_INT;
    pat.lit_value = (double)(unsigned char)p->current.value[0];
    parser_advance(p);
    return pat;
  }

  // String literal
  if (parser_at(p, TOK_STRING)) {
    pat.kind = PAT_LITERAL_STRING;
    pat.var_name = my_strdup(p->current.value);
    parser_advance(p);
    return pat;
  }

  // Negative number literal: symbol "-" followed by number
  if (parser_at(p, TOK_SYMBOL) && strcmp(p->current.value, "-") == 0) {
    parser_advance(p);
    if (parser_at(p, TOK_NUMBER)) {
      const char *val = p->current.value;
      bool is_float =
          (strchr(val, '.') || strchr(val, 'e') || strchr(val, 'E'));
      pat.lit_value = -atof(val);
      pat.kind = is_float ? PAT_LITERAL_FLOAT : PAT_LITERAL_INT;
      parser_advance(p);
      return pat;
    }
    // not a number after -, treat "-" as variable name
    pat.kind = PAT_VAR;
    pat.var_name = my_strdup("-");
    return pat;
  }

  if (parser_at(p, TOK_LPAREN) && parser_paren_has_top_level_comma(p)) {
    parser_advance(p);
    ASTPattern *fields = NULL;
    int field_count = 0;
    int field_capacity = 0;
    while (!parser_at(p, TOK_RPAREN) && !parser_at(p, TOK_EOF)) {
      if (parser_at(p, TOK_SYMBOL) && p->current.value &&
          strcmp(p->current.value, ",") == 0) {
        parser_advance(p);
        continue;
      }
      ASTPattern field = parse_single_pattern(p);
      if (field.kind == PAT_CONSTRUCTOR && field.var_name &&
          strcmp(field.var_name, "__tuple") != 0) {
        while (!(parser_at(p, TOK_SYMBOL) && p->current.value &&
                 strcmp(p->current.value, ",") == 0) &&
               !parser_at(p, TOK_RPAREN) && !parser_at(p, TOK_EOF)) {
          ASTPattern argument = parse_single_pattern(p);
          ASTPattern *fields = realloc(
              field.ctor_fields,
              sizeof(ASTPattern) * (size_t)(field.ctor_field_count + 1));
          if (!fields) {
            ast_pattern_free(&argument);
            ast_pattern_free(&field);
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                            p->current.column,
                            "out of memory while parsing tuple pattern");
          }
          field.ctor_fields = fields;
          field.ctor_fields[field.ctor_field_count++] = argument;
        }
      }
      if (field_count >= field_capacity) {
        field_capacity = field_capacity == 0 ? 4 : field_capacity * 2;
        fields = realloc(fields, sizeof(ASTPattern) * field_capacity);
      }
      fields[field_count++] = field;
    }
    if (parser_at(p, TOK_RPAREN))
      parser_advance(p);
    else
      reader_emit_warning_at_id(
          MON_DIAG_PATTERN_PARSER_RECOVERY, parser_get_filename(),
          p->current.line, p->current.column,
          "expected closing parenthesis to close tuple pattern");
    pat.kind = PAT_CONSTRUCTOR;
    const char *unary_target = NULL;
    const char *tuple_target = NULL;
    if (field_count == 1 &&
        reader_tuple_syntax_lookup("Solo", 1, &unary_target) == 1) {
      pat.var_name = my_strdup(unary_target);
    } else if (field_count >= 2 &&
               reader_tuple_syntax_lookup("Product", (size_t)field_count,
                                          &tuple_target) == 1) {
      ASTPattern tail = fields[field_count - 1];
      for (int i = field_count - 2; i >= 1; i--) {
        ASTPattern *nested_fields = malloc(sizeof(*nested_fields) * 2);
        if (!nested_fields)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                          p->current.column,
                          "out of memory lowering tuple pattern");
        nested_fields[0] = fields[i];
        nested_fields[1] = tail;
        tail.kind = PAT_CONSTRUCTOR;
        tail.var_name = my_strdup("Product");
        tail.ctor_fields = nested_fields;
        tail.ctor_field_count = 2;
      }
      ASTPattern *outer_fields = malloc(sizeof(*outer_fields) * 2);
      if (!outer_fields)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                        p->current.column,
                        "out of memory lowering tuple pattern");
      outer_fields[0] = fields[0];
      outer_fields[1] = tail;
      free(fields);
      pat.var_name = my_strdup("Product");
      pat.ctor_fields = outer_fields;
      pat.ctor_field_count = 2;
      return pat;
    } else {
      pat.var_name = my_strdup("__tuple");
    }
    pat.ctor_fields = fields;
    pat.ctor_field_count = field_count;
    return pat;
  }

  /* A parenthesized operator expression is a value pattern, not a list
   * pattern. It matches when evaluating the expression yields the scrutinee.
   * Grouping keeps this distinct from constructor/list patterns such as
   * (Circle radius) and from Wisp's ungrouped expression continuations. */
  if (parser_at(p, TOK_LPAREN)) {
    Lexer look = *p->lexer;
    Token first = lexer_next_token(&look);
    bool operator_head = first.type == TOK_SYMBOL && first.value &&
                         first.value[0] &&
                         strchr("+-*/%=<>!&|^~", first.value[0]) != NULL;
    free(first.value);
    if (operator_head) {
      pat.value_expr = parse_expr(p);
      pat.kind = PAT_VALUE_EXPR;
      return pat;
    }
  }

  // ADT constructor pattern (uppercase symbol = constructor name)

  // Handles both bare `Red` and destructuring `(Circle r)` / `(Rectangle w h)`
  if (parser_at(p, TOK_SYMBOL) && p->current.value[0] >= 'A' &&
      p->current.value[0] <= 'Z') {
    pat.kind = PAT_CONSTRUCTOR;
    pat.var_name = my_strdup(p->current.value);
    parser_advance(p);
    return pat;
  }

  // [Constructor field1 field2 ...] — destructuring constructor pattern
  if (parser_at(p, TOK_LBRACKET) || parser_at(p, TOK_LPAREN)) {
    TokenType close_tok =
        parser_at(p, TOK_LBRACKET) ? TOK_RBRACKET : TOK_RPAREN;
    parser_advance(p); // consume '[' or '('

    // Uppercase and declared symbolic constructors share the same pattern form.
    bool symbolic_dot = parser_at(p, TOK_DOT);
    if ((parser_at(p, TOK_SYMBOL) && p->current.value[0] &&
         ((p->current.value[0] >= 'A' && p->current.value[0] <= 'Z') ||
          lowercase_constructor_application)) ||
        symbolic_dot) {
      pat.kind = PAT_CONSTRUCTOR;
      pat.var_name = my_strdup(symbolic_dot ? "." : p->current.value);
      parser_advance(p);

      // Parse field patterns until ']' or ')'
      ASTPattern *fields = NULL;
      int fcount = 0;
      int fcap = 0;
      ASTPattern *tail = NULL;
      while (!parser_at(p, close_tok) && !parser_at(p, TOK_PIPE) &&
             !(parser_at(p, TOK_SYMBOL) && p->current.value &&
               strcmp(p->current.value, "|") == 0) &&
             !parser_at_cons_separator(p) &&
             !(parser_at(p, TOK_SYMBOL) && p->current.value &&
               strchr(p->current.value, '|')) &&
             !parser_at(p, TOK_EOF)) {
        ASTPattern fp = parse_single_pattern(p);
        if (fcount >= fcap) {
          fcap = fcap == 0 ? 4 : fcap * 2;
          fields = realloc(fields, sizeof(ASTPattern) * fcap);
        }
        fields[fcount++] = fp;
      }
      if (parser_at(p, TOK_SYMBOL) && p->current.value &&
          strchr(p->current.value, '|')) {
        char *pipe = strchr(p->current.value, '|');
        size_t prefix_length = (size_t)(pipe - p->current.value);
        char *suffix = strdup(pipe + 1);
        if (prefix_length > 0) {
          char *prefix = strndup(p->current.value, prefix_length);
          free(p->current.value);
          p->current.value = prefix;
          ASTPattern fp = parse_single_pattern(p);
          if (fcount >= fcap) {
            fcap = fcap == 0 ? 4 : fcap * 2;
            fields = realloc(fields, sizeof(ASTPattern) * fcap);
          }
          fields[fcount++] = fp;
        } else {
          parser_advance(p);
        }
        tail = calloc(1, sizeof(ASTPattern));
        if (suffix[0] == '\0') {
          *tail = parse_single_pattern(p);
        } else if (strcmp(suffix, "_") == 0) {
          tail->kind = PAT_WILDCARD;
        } else {
          tail->kind = PAT_VAR;
          tail->var_name = my_strdup(suffix);
        }
        free(suffix);
      } else if (parser_at(p, TOK_PIPE) ||
                 (parser_at(p, TOK_SYMBOL) && p->current.value &&
                  strcmp(p->current.value, "|") == 0)) {
        parser_advance(p);
        tail = calloc(1, sizeof(ASTPattern));
        *tail = parse_single_pattern(p);
        if (tail->kind != PAT_VAR && tail->kind != PAT_WILDCARD) {
          reader_emit_warning_at_id(MON_DIAG_PATTERN_PARSER_RECOVERY,
                                    parser_get_filename(), p->current.line,
                                    p->current.column,
                                    "tail after | must be a variable or _");
          ast_pattern_free(tail);
          memset(tail, 0, sizeof(*tail));
          tail->kind = PAT_WILDCARD;
        }
      } else if (parser_at_cons_separator(p)) {
        parser_advance(p);
        tail = calloc(1, sizeof(ASTPattern));
        if (!tail)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                          p->current.column,
                          "out of memory while parsing cons pattern");
        *tail = parse_single_pattern(p);
      }
      if (!parser_at(p, close_tok)) {
        reader_emit_warning_at_id(
            MON_DIAG_PATTERN_PARSER_RECOVERY, parser_get_filename(),
            p->current.line, p->current.column,
            "expected closing bracket/paren to close constructor pattern");
      } else {
        parser_advance(p); // consume closing token
      }
      pat.ctor_fields = fields;
      pat.ctor_field_count = fcount;
      if (tail) {
        ASTPattern *elements = malloc(sizeof(*elements));
        elements[0] = pat;
        ASTPattern list_pattern = {0};
        list_pattern.kind = PAT_LIST;
        list_pattern.elements = elements;
        list_pattern.element_count = 1;
        list_pattern.tail = tail;
        return list_pattern;
      }
      return pat;
    }
    /* Not a constructor pattern — fall through to existing list pattern
     * handling by re-entering the list pattern code. But we already
     * consumed '[', so handle as empty or non-constructor list pattern. */
    if (parser_at(p, close_tok)) {
      parser_advance(p);
      pat.kind = PAT_LIST_EMPTY;
      return pat;
    }

    /* Non-uppercase after '[' — treat as regular list pattern */
    ASTPattern *elems = NULL;
    int count = 0, cap = 0;
    ASTPattern *tail = NULL;

    while (!parser_at(p, close_tok) && !parser_at(p, TOK_PIPE) &&
           !(parser_at(p, TOK_SYMBOL) && p->current.value &&
             strcmp(p->current.value, "|") == 0) &&
           !parser_at_cons_separator(p) && !parser_at(p, TOK_EOF)) {
      if (parser_at(p, TOK_SYMBOL) && p->current.value &&
          strcmp(p->current.value, ",") == 0) {
        parser_advance(p);
        continue;
      }
      /* Detect fused token like "_|xs" or "x|xs" — symbol containing '|' */
      if (p->current.type == TOK_SYMBOL && p->current.value) {
        const char *pipe = strchr(p->current.value, '|');
        if (pipe) {
          /* Split: part before '|' is an element pattern */
          size_t before_len = (size_t)(pipe - p->current.value);
          if (before_len > 0) {
            char *before = my_strdup(p->current.value);
            before[before_len] = '\0';
            ASTPattern elem = {0};
            if (strcmp(before, "_") == 0) {
              elem.kind = PAT_WILDCARD;
            } else {
              elem.kind = PAT_VAR;
              elem.var_name = my_strdup(before);
            }
            free(before);
            if (count >= cap) {
              cap = cap == 0 ? 4 : cap * 2;
              elems = realloc(elems, sizeof(ASTPattern) * cap);
            }
            elems[count++] = elem;
          }
          /* Part after '|' is the tail */
          const char *tail_name = pipe + 1;
          tail = calloc(1, sizeof(ASTPattern));
          if (strcmp(tail_name, "_") == 0 || tail_name[0] == '\0') {
            tail->kind = PAT_WILDCARD;
          } else {
            tail->kind = PAT_VAR;
            tail->var_name = my_strdup(tail_name);
          }
          parser_advance(p);
          break; /* tail ends the element list */
        }
      }
      ASTPattern elem = parse_single_pattern(p);
      if (count >= cap) {
        cap = cap == 0 ? 4 : cap * 2;
        elems = realloc(elems, sizeof(ASTPattern) * cap);
      }
      elems[count++] = elem;
    }

    if (parser_at_cons_separator(p)) {
      parser_advance(p);
      tail = calloc(1, sizeof(ASTPattern));
      if (!tail)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                        p->current.column,
                        "out of memory while parsing cons pattern");
      *tail = parse_single_pattern(p);
    } else if (parser_at(p, TOK_PIPE) ||
               (parser_at(p, TOK_SYMBOL) && p->current.value &&
                strcmp(p->current.value, "|") == 0)) {
      parser_advance(p);
      tail = calloc(1, sizeof(ASTPattern));
      *tail = parse_single_pattern(p);
      if (tail->kind != PAT_VAR && tail->kind != PAT_WILDCARD) {
        reader_emit_warning_at_id(MON_DIAG_PATTERN_PARSER_RECOVERY,
                                  parser_get_filename(), p->current.line,
                                  p->current.column,
                                  "tail after | must be a variable or _");
        tail->kind = PAT_WILDCARD;
      }
    }
    if (!parser_at(p, close_tok)) {
      reader_emit_warning_at_id(
          MON_DIAG_PATTERN_PARSER_RECOVERY, parser_get_filename(),
          p->current.line, p->current.column,
          "expected closing bracket/paren to close list pattern");
    } else {
      parser_advance(p);
    }
    if (!tail && count > 0 && elems[0].kind == PAT_VAR && elems[0].var_name &&
        strcmp(elems[0].var_name, ".") == 0) {
      free(elems[0].var_name);
      pat.kind = PAT_CONSTRUCTOR;
      pat.var_name = my_strdup(".");
      pat.ctor_field_count = count - 1;
      if (count > 1) {
        pat.ctor_fields = malloc(sizeof(ASTPattern) * (size_t)(count - 1));
        memcpy(pat.ctor_fields, elems + 1,
               sizeof(ASTPattern) * (size_t)(count - 1));
      }
      free(elems);
      return pat;
    }
    /* Binary symbolic constructors use ordinary infix spelling inside
     * patterns too: [x . xs] is the pattern form of [x . xs] as an
     * expression, and is equivalent to the prefix pattern [. x xs]. */
    if (!tail && count == 3 && elems[1].kind == PAT_VAR && elems[1].var_name &&
        strcmp(elems[1].var_name, ".") == 0) {
      free(elems[1].var_name);
      pat.kind = PAT_CONSTRUCTOR;
      pat.var_name = my_strdup(".");
      pat.ctor_field_count = 2;
      pat.ctor_fields = malloc(sizeof(ASTPattern) * 2);
      pat.ctor_fields[0] = elems[0];
      pat.ctor_fields[1] = elems[2];
      free(elems);
      return pat;
    }
    pat.kind = PAT_LIST;
    pat.elements = elems;
    pat.element_count = count;
    pat.tail = tail;
    return pat;
  }

  // Variable binding (lowercase symbol)
  if (parser_at(p, TOK_SYMBOL)) {
    Token sym_tok = p->current;
    char *vname = my_strdup(p->current.value);
    parser_advance(p);

    // If a bracket immediately follows (no space), it's an as-pattern! e.g. v[x
    // y z]
    if (parser_at(p, TOK_LBRACKET) &&
        p->current.column == sym_tok.column + (int)strlen(vname)) {
      pat = parse_single_pattern(p);
      // Attach the variable name to the list pattern so pmatch binds it
      if (pat.kind == PAT_LIST || pat.kind == PAT_LIST_EMPTY) {
        pat.var_name = vname;
      } else {
        free(vname);
      }
      return pat;
    }

    pat.kind = PAT_VAR;
    pat.var_name = vname;
    return pat;
  }

  // Fallback: wildcard
  char message[192];
  snprintf(message, sizeof(message),
           "unexpected token '%s' in pattern; treating as wildcard",
           p->current.value ? p->current.value : "?");
  reader_emit_warning_at_id(MON_DIAG_PATTERN_PARSER_RECOVERY,
                            parser_get_filename(), p->current.line,
                            p->current.column, message);
  parser_advance(p);
  pat.kind = PAT_WILDCARD;
  return pat;
}

ASTPattern parse_pattern(Parser *p) { return parse_single_pattern(p); }

static bool is_pmatch_definition_boundary(Parser *p) {
  if (!p)
    return false;

  static const char *forms[] = {
      "define",   "data",   "layout",  "module", "import", "tests", "class",
      "instance", "effect", "handler", "macro",  "method", "#line"};
  const char *candidate = NULL;
  Token peek = {0};
  if (p->current.type == TOK_SYMBOL && p->current.value) {
    candidate = p->current.value;
  } else if (p->current.type == TOK_LPAREN) {
    Lexer lookahead = *p->lexer;
    peek = lexer_next_token(&lookahead);
    if (peek.type == TOK_SYMBOL)
      candidate = peek.value;
  }

  bool boundary = false;
  for (size_t i = 0; candidate && i < sizeof(forms) / sizeof(forms[0]); i++)
    if (strcmp(candidate, forms[i]) == 0) {
      boundary = true;
      break;
    }
  free(peek.value);
  return boundary;
}

static bool pmatch_constructor_accepts_field(const char *name) {
  /* A nullary constructor followed by a grouped pattern starts the next
   * argument, e.g. `Z (S n)`. Unknown constructors retain the legacy reader
   * spelling so forward declarations do not require a Wisp prescan. */
  return name && name[0] >= 'A' && name[0] <= 'Z' && wisp_get_arity(name) != 0;
}

static bool is_at_pmatch_clause(Parser *p, int expected_patterns) {
  /* Wisp top-level forms are layout-delimited rather than wrapped in an
   * extra reader list.  A following `define ... -> ...` therefore contains
   * an arrow in the token stream, but it is a declaration boundary, not
   * another clause of the current function. */
  if (is_pmatch_definition_boundary(p))
    return false;
  /* A typed top-level declaration begins with `name :` (or `name ::`).
   * Its arrows describe the type, not additional patterns in the previous
   * function.  Without this check, parse_clause_body can absorb a following
   * declaration as a clause whenever its type happens to have the same
   * apparent arity. */
  if (p->current.type == TOK_SYMBOL && p->current.value) {
    Lexer signature_look = *p->lexer;
    Token separator = lexer_next_token(&signature_look);
    bool is_signature = separator.type == TOK_COLON ||
                        (separator.type == TOK_SYMBOL && separator.value &&
                         strcmp(separator.value, "::") == 0);
    free(separator.value);
    if (is_signature)
      return false;
  }

  Lexer peek_lex = *p->lexer;
  Token peek_cur = p->current;
  /* Do not free peek_cur.value on the very first token since it belongs to
   * p->current! */
  bool has_arrow = (peek_cur.type == TOK_ARROW);
  bool has_pipe = (peek_cur.type == TOK_PIPE ||
                   (peek_cur.type == TOK_SYMBOL && peek_cur.value &&
                    strcmp(peek_cur.value, "|") == 0));
  int depth = 0;
  int patterns = 0;
  bool range_bound = false;
  bool constructor_head = false;
  bool is_first = true;
  while (!has_arrow && !has_pipe &&
         !(peek_cur.type == TOK_RPAREN && depth == 0) &&
         peek_cur.type != TOK_EOF && peek_cur.type != TOK_KEYWORD) {
    if (peek_cur.type == TOK_ARROW && depth == 0) {
      has_arrow = true;
      break;
    }
    if (peek_cur.type == TOK_PIPE && depth == 0) {
      has_pipe = true;
      break;
    }
    if (peek_cur.type == TOK_SYMBOL && peek_cur.value &&
        strcmp(peek_cur.value, "|") == 0 && depth == 0) {
      has_pipe = true;
      break;
    }
    if (peek_cur.type == TOK_LPAREN || peek_cur.type == TOK_LBRACKET) {
      if (depth == 0 && !constructor_head)
        patterns++;
      depth++;
      constructor_head = false;
    } else if ((peek_cur.type == TOK_RPAREN || peek_cur.type == TOK_RBRACKET) &&
               depth > 0) {
      depth--;
    } else if (depth == 0 && peek_cur.type == TOK_DOTDOT) {
      /* `lower..upper` is one pattern.  The lookahead counts lexical
       * pattern heads only; do not mistake the upper bound for a
       * second function argument. */
      range_bound = true;
    } else if (depth == 0 && range_bound) {
      range_bound = false;
    } else if (depth == 0) {
      patterns++;
      constructor_head = peek_cur.type == TOK_SYMBOL &&
                         pmatch_constructor_accepts_field(peek_cur.value);
    }
    if (!is_first && peek_cur.value)
      free(peek_cur.value);
    is_first = false;
    peek_cur = lexer_next_token(&peek_lex);
  }
  if (!is_first && peek_cur.value)
    free(peek_cur.value);
  return (has_arrow || has_pipe) &&
         (has_pipe && patterns == 0 ? true : patterns == expected_patterns);
}

bool pmatch_first_clause_matches_arity(Parser *p, int pattern_count) {
  return p && pattern_count >= 0 && is_at_pmatch_clause(p, pattern_count);
}

static AST *finish_expr_sequence(AST **exprs, int count, bool body_context) {
  AST *result;

  if (count == 0) {
    return body_context ? ast_new_symbol("undefined") : ast_new_symbol("True");
  }

  if (count == 1) {
    result = exprs[0];
    free(exprs);
    return result;
  }

  bool same_line = true;
  int first_line = exprs[0]->line;
  for (int i = 1; i < count; i++) {
    if (exprs[i]->line != first_line) {
      same_line = false;
      break;
    }
  }

  if (same_line) {
    result = ast_new_list();
    for (int i = 0; i < count; i++)
      ast_list_append(result, exprs[i]);
  } else if (body_context) {
    result = ast_new_list();
    ast_list_append(result, ast_new_symbol("begin"));
    for (int i = 0; i < count; i++)
      ast_list_append(result, exprs[i]);
  } else {
    result = ast_new_list();
    ast_list_append(result, ast_new_symbol("and"));
    for (int i = 0; i < count; i++)
      ast_list_append(result, exprs[i]);
  }

  free(exprs);
  return result;
}

static AST *parse_guard_expr(Parser *p) {
  AST **exprs = NULL;
  int count = 0;
  int cap = 0;

  while (!parser_at(p, TOK_ARROW) && !parser_at(p, TOK_RPAREN) &&
         !parser_at(p, TOK_EOF) && !parser_at(p, TOK_KEYWORD)) {
    AST *expr = parse_expr(p);
    if (count >= cap) {
      cap = cap == 0 ? 4 : cap * 2;
      exprs = realloc(exprs, sizeof(AST *) * cap);
    }
    exprs[count++] = expr;
  }

  return finish_expr_sequence(exprs, count, false);
}

static bool parser_at_pipe_clause(Parser *p) {
  return parser_at(p, TOK_PIPE) ||
         (parser_at(p, TOK_SYMBOL) && p->current.value &&
          strcmp(p->current.value, "|") == 0);
}

static AST *parse_clause_body(Parser *p, int param_count, bool explicit_match) {
  AST **body_exprs = NULL;
  int body_count = 0;
  int body_cap = 0;

  while (!parser_at(p, TOK_RPAREN) && !parser_at(p, TOK_EOF) &&
         !parser_at(p, TOK_KEYWORD)) {
    if (body_count > 0 && is_pmatch_definition_boundary(p))
      break;
    if (body_count > 0) {
      bool grouped_application_argument =
          explicit_match && parser_at(p, TOK_LPAREN) &&
          body_exprs[body_count - 1]->type == AST_SYMBOL;
      if (parser_at_pipe_clause(p) || (!grouped_application_argument &&
                                       is_at_pmatch_clause(p, param_count)))
        break;
    }

    /* Skip #line directive nodes */
    if (p->current.type == TOK_LPAREN) {
      Lexer saved_lex = *p->lexer;
      Token saved_cur = p->current;
      Token peek = lexer_next_token(p->lexer);
      if (peek.type == TOK_SYMBOL && peek.value &&
          strcmp(peek.value, "#line") == 0) {
        free(peek.value);
        while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
          if (p->current.value)
            free(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_RPAREN) {
          if (p->current.value)
            free(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
        continue;
      } else {
        free(peek.value);
        *p->lexer = saved_lex;
        p->current = saved_cur;
      }
    }

    AST *expr = parse_expr(p);
    if (body_count >= body_cap) {
      body_cap = body_cap == 0 ? 4 : body_cap * 2;
      body_exprs = realloc(body_exprs, sizeof(AST *) * body_cap);
    }
    body_exprs[body_count++] = expr;
  }

  return finish_expr_sequence(body_exprs, body_count, true);
}

// Parse one full clause: pattern... -> expr
// Reads patterns dynamically until it hits an arrow or guard
static ASTPMatchClause parse_one_clause(Parser *p, int param_count,
                                        bool explicit_match) {
  ASTPMatchClause clause = {0};
  (void)param_count;

  ASTPattern *patterns = NULL;
  int act_count = 0;
  int cap = 0;

  bool leading_pipe =
      parser_at(p, TOK_PIPE) || (parser_at(p, TOK_SYMBOL) && p->current.value &&
                                 strcmp(p->current.value, "|") == 0);
  if (leading_pipe) {
    parser_advance(p);
  }

  /* A Wisp definition writes point-free guards as `| predicate args ->
   * body`.  A grouped first token, by contrast, is ordinarily a pattern
   * branch in an embedded match (`| (Left error) -> ...`).  Keep that
   * distinction here so the guard shorthand does not consume pattern
   * variables from unrelated nested matches. */
  bool pointfree_guard = param_count == 0;
  if (!pointfree_guard && leading_pipe && parser_at(p, TOK_SYMBOL) &&
      p->current.value && p->current.value[0] >= 'a' &&
      p->current.value[0] <= 'z' &&
      !pmatch_pattern_alias_find(p->current.value)) {
    Lexer look = *p->lexer;
    Token next = lexer_next_token(&look);
    bool next_is_pipe =
        next.type == TOK_PIPE ||
        (next.type == TOK_SYMBOL && next.value && strcmp(next.value, "|") == 0);
    pointfree_guard = next.type != TOK_ARROW && !next_is_pipe &&
                      next.type != TOK_RPAREN && next.type != TOK_EOF;
    free(next.value);
  }
  if (!pointfree_guard && leading_pipe && parser_at(p, TOK_LPAREN) &&
      !parser_paren_has_top_level_comma(p)) {
    /* Wisp's expression normalizer groups a guard call as
     * `(predicate args)`.  Treat only a lowercase-headed group as a call;
     * `(Left value)` and similar uppercase-headed groups remain ordinary
     * constructor patterns. */
    Lexer look = *p->lexer;
    Token first = lexer_next_token(&look);
    pointfree_guard = first.type == TOK_SYMBOL && first.value &&
                      first.value[0] >= 'a' && first.value[0] <= 'z' &&
                      !pmatch_pattern_alias_find(first.value);
    free(first.value);
  }
  if (pointfree_guard && leading_pipe) {
    AST *cond = parse_guard_expr(p);
    if (!parser_at(p, TOK_ARROW)) {
      char message[192];
      snprintf(message, sizeof(message),
               "expected '->' after nullary guard condition, got type=%d "
               "value='%s'",
               p->current.type, p->current.value ? p->current.value : "NULL");
      reader_emit_warning_at_id(MON_DIAG_PATTERN_PARSER_RECOVERY,
                                parser_get_filename(), p->current.line,
                                p->current.column, message);
    } else {
      parser_advance(p);
    }
    AST *body = parse_clause_body(p, param_count, explicit_match);
    clause.patterns = NULL;
    clause.pattern_count = 0;
    clause.body = NULL;
    clause.guard_conds = malloc(sizeof(AST *));
    clause.guard_bodies = malloc(sizeof(AST *));
    clause.guard_conds[0] = cond;
    clause.guard_bodies[0] = body;
    clause.guard_count = 1;
    return clause;
  }

  while (!parser_at(p, TOK_ARROW) && !parser_at(p, TOK_PIPE) &&
         !(parser_at(p, TOK_SYMBOL) && p->current.value &&
           strcmp(p->current.value, "|") == 0) &&
         !parser_at(p, TOK_EOF)) {
    if (act_count >= cap) {
      cap = cap == 0 ? 4 : cap * 2;
      patterns = realloc(patterns, sizeof(ASTPattern) * cap);
    }
    bool bare_constructor = parser_at(p, TOK_SYMBOL) &&
                            pmatch_constructor_accepts_field(p->current.value);
    ASTPattern pattern = parse_single_pattern(p);
    if (bare_constructor && pattern.kind == PAT_CONSTRUCTOR &&
        pattern.var_name && strcmp(pattern.var_name, "__tuple") != 0 &&
        (parser_at(p, TOK_LPAREN) || parser_at(p, TOK_LBRACKET))) {
      ASTPattern argument = parse_single_pattern(p);
      ASTPattern *fields =
          realloc(pattern.ctor_fields,
                  sizeof(ASTPattern) * (size_t)(pattern.ctor_field_count + 1));
      if (!fields) {
        ast_pattern_free(&argument);
        ast_pattern_free(&pattern);
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                        p->current.column,
                        "out of memory while parsing constructor pattern");
      }
      pattern.ctor_fields = fields;
      pattern.ctor_fields[pattern.ctor_field_count++] = argument;
    }
    patterns[act_count++] = pattern;
  }

  // Check for guards: '|' means guarded clause, no '->' expected at top level
  if (parser_at(p, TOK_PIPE) || (parser_at(p, TOK_SYMBOL) && p->current.value &&
                                 strcmp(p->current.value, "|") == 0)) {

    AST **guard_conds = NULL;
    AST **guard_bodies = NULL;
    int guard_count = 0;
    int guard_cap = 0;

    while (parser_at(p, TOK_PIPE) ||
           (parser_at(p, TOK_SYMBOL) && p->current.value &&
            strcmp(p->current.value, "|") == 0)) {
      parser_advance(p); // consume '|'

      AST *cond = parse_guard_expr(p);

      if (!parser_at(p, TOK_ARROW)) {
        char message[192];
        snprintf(message, sizeof(message),
                 "expected '->' after guard condition, got type=%d "
                 "value='%s'",
                 p->current.type, p->current.value ? p->current.value : "NULL");
        reader_emit_warning_at_id(MON_DIAG_PATTERN_PARSER_RECOVERY,
                                  parser_get_filename(), p->current.line,
                                  p->current.column, message);
      } else {
        parser_advance(p);
      }

      AST *body = parse_clause_body(p, param_count, explicit_match);

      if (guard_count >= guard_cap) {
        guard_cap = guard_cap == 0 ? 4 : guard_cap * 2;
        guard_conds = realloc(guard_conds, sizeof(AST *) * guard_cap);
        guard_bodies = realloc(guard_bodies, sizeof(AST *) * guard_cap);
      }
      guard_conds[guard_count] = cond;
      guard_bodies[guard_count] = body;
      guard_count++;
    }

    clause.patterns = patterns;
    clause.pattern_count = act_count;
    clause.body = NULL;
    clause.guard_conds = guard_conds;
    clause.guard_bodies = guard_bodies;
    clause.guard_count = guard_count;
    return clause;
  }

  // No guards — consume -> and parse single body
  if (!parser_at(p, TOK_ARROW)) {
    char message[192];
    snprintf(message, sizeof(message),
             "expected '->' after pattern, got token type=%d value='%s'",
             p->current.type, p->current.value ? p->current.value : "NULL");
    reader_emit_warning_at_id(MON_DIAG_PATTERN_PARSER_RECOVERY,
                              parser_get_filename(), p->current.line,
                              p->current.column, message);
  } else {
    parser_advance(p);
  }

  AST *body = parse_clause_body(p, param_count, explicit_match);

  clause.patterns = patterns;
  clause.pattern_count = act_count;
  clause.body = body;
  clause.guard_conds = NULL;
  clause.guard_bodies = NULL;
  clause.guard_count = 0;
  return clause;
}

static AST *parse_pmatch_clauses_mode(Parser *p, int param_count,
                                      bool explicit_match) {
  ASTPMatchClause *clauses = NULL;
  int count = 0;
  int cap = 0;

  // Keep parsing clauses until we hit ) or EOF or a keyword (metadata)
  while (!parser_at(p, TOK_RPAREN) && !parser_at(p, TOK_EOF) &&
         !parser_at(p, TOK_KEYWORD)) {

    if (!is_at_pmatch_clause(p, param_count)) {
      break;
    }

    ASTPMatchClause clause = parse_one_clause(p, param_count, explicit_match);
    if (count >= cap) {
      cap = cap == 0 ? 4 : cap * 2;
      clauses = realloc(clauses, sizeof(ASTPMatchClause) * cap);
    }
    clauses[count++] = clause;
  }

  return ast_new_pmatch(clauses, count);
}

AST *parse_pmatch_clauses(Parser *p, int param_count) {
  return parse_pmatch_clauses_mode(p, param_count, false);
}

AST *parse_match_clauses(Parser *p, int param_count) {
  return parse_pmatch_clauses_mode(p, param_count, true);
}

/// Desugarer
//
// Transforms AST_PMATCH into a cond AST that codegen already knows how
// to handle. All generated AST nodes are heap-allocated and owned by
// the returned tree.

// Helper: make a symbol AST node
static AST *sym(const char *name) { return ast_new_symbol(name); }

// Helper: make a list AST (a function call / special form)
static AST *make_list(AST **items, int count) {
  AST *list = ast_new_list();
  for (int i = 0; i < count; i++)
    ast_list_append(list, items[i]);
  return list;
}

// Helper: (= expr number)
static AST *make_eq_int(AST *expr, long long n) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%lld", n);
  AST *items[] = {sym("="), expr, ast_new_number((double)n, buf)};
  return make_list(items, 3);
}

// Helper: (= expr float)
static AST *make_eq_float(AST *expr, double f) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%g", f);
  AST *items[] = {sym("="), expr, ast_new_number(f, buf)};
  return make_list(items, 3);
}

static AST *make_nil_test(AST *expr) {
  AST *items[] = {sym("__is-nil"), expr};
  return make_list(items, 2);
}

static bool finite_pattern_ordinal(const FiniteTypeSetEntry *finite,
                                   const ASTPattern *pat, size_t *ordinal) {
  if (!finite || !pat)
    return false;
  for (size_t i = 0; i < finite->member_count; i++) {
    const FiniteTypeMember *member = &finite->members[i];
    bool matches = false;
    if (pat->kind == PAT_CONSTRUCTOR && member->kind == FINITE_MEMBER_SYMBOL)
      matches = strcmp(pat->var_name, member->spelling) == 0;
    else if ((pat->kind == PAT_LITERAL_INT || pat->kind == PAT_LITERAL_FLOAT) &&
             member->kind == FINITE_MEMBER_NUMBER)
      matches = pat->lit_value == member->number;
    else if (pat->kind == PAT_LITERAL_INT && member->kind == FINITE_MEMBER_CHAR)
      matches =
          (unsigned int)(unsigned char)pat->lit_value == member->character;
    else if (pat->kind == PAT_LITERAL_STRING &&
             member->kind == FINITE_MEMBER_STRING)
      matches = strcmp(pat->var_name, member->spelling) == 0;
    if (matches) {
      if (ordinal)
        *ordinal = i;
      return true;
    }
  }
  return false;
}

static AST *finite_member_ast(const FiniteTypeMember *member) {
  switch (member->kind) {
  case FINITE_MEMBER_SYMBOL:
    return ast_new_symbol(member->spelling);
  case FINITE_MEMBER_NUMBER:
    return ast_new_number(member->number, member->spelling);
  case FINITE_MEMBER_STRING:
    return ast_new_string(member->spelling);
  case FINITE_MEMBER_CHAR:
    return ast_new_char((char)member->character);
  case FINITE_MEMBER_KEYWORD:
    return ast_new_keyword(member->spelling);
  }
  return ast_new_symbol("undefined");
}

static AST *make_eq_finite_member(const char *param_name,
                                  const FiniteTypeSetEntry *finite,
                                  size_t ordinal) {
  AST *items[] = {sym("="), sym(param_name),
                  finite_member_ast(&finite->members[ordinal])};
  return make_list(items, 3);
}

// Helper: True literal
static AST *make_true(void) { return sym("True"); }

// Helper: (__rt_count param)
static AST *make_count(const char *param_name) {
  /* Pattern lowering is compiler-internal and must not depend on the
   * user-facing `count` binding being imported into a REPL session. */
  AST *items[] = {sym("__rt_count"), sym(param_name)};
  return make_list(items, 2);
}

// Helper: (rt_coll_is_empty param) -- O(1), safe for lazy/infinite lists
static AST *make_coll_is_empty(const char *param_name) {
  AST *items[] = {sym("rt_coll_is_empty"), sym(param_name)};
  AST *call = make_list(items, 2);
  /* wrap in (not ...) -- rt_coll_is_empty returns 1 when empty,
   * but PAT_LIST_EMPTY guard needs truthy-when-empty */
  /* Actually return directly -- caller uses it as a truthy guard */
  return call;
}

// Helper: collection has at least n elements.
// This avoids generating user-level overloaded >= in compiler-created
// pattern guards. For n == 1, this is just not empty. For n > 1,
// drop n - 1 elements and test whether the result is non-empty.
static AST *make_coll_has_at_least(const char *param_name, int n) {
  if (n <= 0) {
    return make_true();
  }

  AST *probe;
  if (n == 1) {
    probe = sym(param_name);
  } else {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", n - 1);
    AST *items[] = {sym("rt_coll_drop"), sym(param_name),
                    ast_new_number((double)(n - 1), buf)};
    probe = make_list(items, 3);
  }

  AST *empty_items[] = {sym("rt_coll_is_empty"), probe};
  AST *is_empty = make_list(empty_items, 2);

  AST *if_items[] = {sym("if"), is_empty, sym("False"), sym("True")};
  return make_list(if_items, 4);
}

static bool pmatch_type_name_is_collection(const char *tn) {
  if (!tn)
    return false;

  while (*tn == ' ' || *tn == '\t' || *tn == '\n' || *tn == '\r') {
    tn++;
  }

  while (*tn == '(') {
    tn++;
    while (*tn == ' ' || *tn == '\t' || *tn == '\n' || *tn == '\r') {
      tn++;
    }
  }

  if (*tn == '[')
    return true;

  if (strncmp(tn, "Coll", 4) == 0 &&
      (tn[4] == '\0' || tn[4] == ' ' || tn[4] == '\t' || tn[4] == ':' ||
       tn[4] == ')')) {
    return true;
  }

  if (strncmp(tn, "Arr", 3) == 0 &&
      (tn[3] == '\0' || tn[3] == ' ' || tn[3] == '\t' || tn[3] == ':' ||
       tn[3] == ')')) {
    return true;
  }

  if (strncmp(tn, "List", 4) == 0 &&
      (tn[4] == '\0' || tn[4] == ' ' || tn[4] == '\t' || tn[4] == ':' ||
       tn[4] == ')')) {
    return true;
  }

  if (strncmp(tn, "String", 6) == 0 &&
      (tn[6] == '\0' || tn[6] == ' ' || tn[6] == '\t' || tn[6] == ':' ||
       tn[6] == ')')) {
    return true;
  }

  return false;
}

static const char *pmatch_pick_collection_param(ASTPMatchClause *cl,
                                                ASTParam *params,
                                                int param_count) {
  if (cl && params) {
    int n = cl->pattern_count < param_count ? cl->pattern_count : param_count;
    for (int i = 0; i < n; i++) {
      if ((cl->patterns[i].kind == PAT_LIST ||
           cl->patterns[i].kind == PAT_LIST_EMPTY) &&
          params[i].name) {
        return params[i].name;
      }
    }
  }

  if (params) {
    for (int i = 0; i < param_count; i++) {
      if (params[i].name &&
          pmatch_type_name_is_collection(params[i].type_name)) {
        return params[i].name;
      }
    }
  }

  return NULL;
}

// Helper: (= (count param) n)
static AST *make_count_eq(const char *param_name, int n) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%d", n);
  AST *cnt = make_count(param_name);
  AST *items[] = {sym("="), cnt, ast_new_number((double)n, buf)};
  return make_list(items, 3);
}

// Helper: element access for collection patterns.
static AST *make_index_access(const char *param_name, int idx) {
  AST *coll = sym(param_name);

  if (idx > 0) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", idx);
    AST *drop_items[] = {sym("rt_coll_drop"), coll,
                         ast_new_number((double)idx, buf)};
    coll = make_list(drop_items, 3);
  }

  AST *items[] = {sym("rt_coll_head"), coll};
  return make_list(items, 2);
}

// Helper: (and expr expr ...)
static AST *make_and(AST **exprs, int count) {
  if (count == 1)
    return exprs[0];
  AST *list = ast_new_list();
  ast_list_append(list, sym("and"));
  for (int i = 0; i < count; i++)
    ast_list_append(list, exprs[i]);
  return list;
}

// Inclusive Enum range guard:
//   fromEnum low <= fromEnum value && fromEnum value <= fromEnum high
// Integer pattern endpoints are already their canonical Enum representations.
static AST *make_enum_range_guard(AST *value, long long low, long long high) {
  AST *from_call = ast_new_list();
  ast_list_append(from_call, sym("fromEnum"));
  ast_list_append(from_call, value);

  char low_buf[32];
  char high_buf[32];
  snprintf(low_buf, sizeof(low_buf), "%lld", low);
  snprintf(high_buf, sizeof(high_buf), "%lld", high);

  AST *lower_items[] = {sym(">="), ast_clone(from_call),
                        ast_new_number((double)low, low_buf)};
  AST *upper_items[] = {sym("<="), from_call,
                        ast_new_number((double)high, high_buf)};
  AST *parts[] = {make_list(lower_items, 3), make_list(upper_items, 3)};
  return make_and(parts, 2);
}

static const char *ast_define_binding_name(const AST *node) {
  if (!node || node->type != AST_LIST || node->list.count < 2)
    return NULL;
  AST *head = node->list.items[0];
  if (!head || head->type != AST_SYMBOL || !head->symbol ||
      (strcmp(head->symbol, "define") != 0 && strcmp(head->symbol, "def") != 0))
    return NULL;

  AST *name = node->list.items[1];
  if (name->type == AST_SYMBOL)
    return name->symbol;
  if (name->type == AST_LIST && name->list.count > 0 &&
      name->list.items[0]->type == AST_SYMBOL)
    return name->list.items[0]->symbol;
  return NULL;
}

// Substitute all occurrences of names[i] with exprs[i] in body.
// Returns a new AST with substitutions applied (deep clone with replacements).
static AST *ast_substitute(AST *node, const char **names, AST **exprs,
                           int count, ASTParam *params, int param_count,
                           bool preserve_shadowed_parameters) {
  if (!node)
    return NULL;

  // Check if this node is a symbol that should be substituted
  if (node->type == AST_SYMBOL) {
    if (!node->symbol)
      return ast_clone(node);
    for (int i = 0; i < count; i++) {
      if (!names[i])
        continue;
      if (preserve_shadowed_parameters) {
        bool shadows_parameter = false;
        for (int j = 0; j < param_count; j++) {
          if (params[j].name && strcmp(params[j].name, names[i]) == 0) {
            shadows_parameter = true;
            break;
          }
        }
        if (shadows_parameter)
          continue;
      }
      if (strcmp(node->symbol, names[i]) == 0)
        return ast_clone(exprs[i]);

      size_t nlen = strlen(names[i]);
      if (strncmp(node->symbol, names[i], nlen) == 0 &&
          node->symbol[nlen] == '.') {
        if (exprs[i]->type == AST_SYMBOL) {
          char new_sym[512];
          snprintf(new_sym, sizeof(new_sym), "%s%s", exprs[i]->symbol,
                   node->symbol + nlen);
          AST *ns = ast_new_symbol(new_sym);
          ns->line = node->line;
          ns->column = node->column;
          ns->end_column = node->end_column;
          return ns;
        } else {
          AST *dot_node = ast_new_list();
          ast_list_append(dot_node, ast_new_symbol("dot"));
          ast_list_append(dot_node, ast_clone(exprs[i]));
          ast_list_append(dot_node, ast_new_symbol(node->symbol + nlen + 1));
          dot_node->line = node->line;
          dot_node->column = node->column;
          dot_node->end_column = node->end_column;
          return dot_node;
        }
      }
    }
    return ast_clone(node);
  }

  // For lists, recurse into each item
  if (node->type == AST_LIST) {
    const char *binding_name = ast_define_binding_name(node);
    if (binding_name) {
      /* Pattern bindings substitute value references, never a local
       * definition's binding slot or its recursive self-reference. */
      const char **value_names = malloc(sizeof(char *) * (size_t)count);
      AST **value_exprs = malloc(sizeof(AST *) * (size_t)count);
      int value_count = 0;
      for (int i = 0; i < count; i++) {
        if (!names[i] || strcmp(names[i], binding_name) != 0) {
          value_names[value_count] = names[i];
          value_exprs[value_count] = exprs[i];
          value_count++;
        }
      }

      AST *result = ast_new_list();
      result->line = node->line;
      result->column = node->column;
      result->end_column = node->end_column;
      ast_list_append(result, ast_clone(node->list.items[0]));
      ast_list_append(result, ast_clone(node->list.items[1]));
      for (size_t i = 2; i < node->list.count; i++) {
        AST *item =
            i == 2 ? ast_substitute(node->list.items[i], value_names,
                                    value_exprs, value_count, params,
                                    param_count, preserve_shadowed_parameters)
                   : ast_clone(node->list.items[i]);
        ast_list_append(result, item);
      }
      free(value_names);
      free(value_exprs);
      return result;
    }

    AST *result = ast_new_list();
    result->line = node->line;
    result->column = node->column;
    for (size_t i = 0; i < node->list.count; i++)
      ast_list_append(result, ast_substitute(node->list.items[i], names, exprs,
                                             count, params, param_count,
                                             preserve_shadowed_parameters));
    return result;
  }

  // For arrays, recurse into each element — pure substitution only,
  // no rt_coll_wrap emission here (that happens in pmatch_desugar where
  // the collection param name is known).
  if (node->type == AST_ARRAY) {
    AST *cloned = ast_clone(node);
    for (size_t i = 0; i < cloned->array.element_count; i++) {
      AST *new_elem =
          ast_substitute(cloned->array.elements[i], names, exprs, count, params,
                         param_count, preserve_shadowed_parameters);
      ast_free(cloned->array.elements[i]);
      cloned->array.elements[i] = new_elem;
    }
    return cloned;
  }

  // For lambdas, substitute in body but not in params (they shadow)
  if (node->type == AST_LAMBDA) {
    // Build reduced substitution list excluding shadowed names
    const char **filtered_names = malloc(sizeof(char *) * count);
    AST **filtered_exprs = malloc(sizeof(AST *) * count);
    int filtered_count = 0;
    for (int i = 0; i < count; i++) {
      bool shadowed = false;
      for (int j = 0; j < node->lambda.param_count; j++) {
        if (node->lambda.params[j].name && names[i] &&
            strcmp(node->lambda.params[j].name, names[i]) == 0) {
          shadowed = true;
          break;
        }
      }
      if (!shadowed) {
        filtered_names[filtered_count] = names[i];
        filtered_exprs[filtered_count] = exprs[i];
        filtered_count++;
      }
    }
    AST *cloned = ast_clone(node);
    if (filtered_count > 0) {
      // Substitute in each body expression
      for (int i = 0; i < cloned->lambda.body_count; i++) {
        AST *new_body = ast_substitute(
            cloned->lambda.body_exprs[i], filtered_names, filtered_exprs,
            filtered_count, params, param_count, preserve_shadowed_parameters);
        ast_free(cloned->lambda.body_exprs[i]);
        cloned->lambda.body_exprs[i] = new_body;
      }
      cloned->lambda.body =
          cloned->lambda.body_exprs[cloned->lambda.body_count - 1];
    }
    free(filtered_names);
    free(filtered_exprs);
    return cloned;
  }

  // Everything else: just clone
  return ast_clone(node);
}

static AST *make_let(const char **names, AST **exprs, int count,
                     ASTParam *params, int param_count, AST *body) {
  /* First, substitute earlier bindings into later binding expressions
   * so that chained bindings like:
   *   __nested_Point_0 = (__adt_field __p_0 0)
   *   x1               = (__adt_field __nested_Point_0 0)
   * correctly resolve to:
   *   x1               = (__adt_field (__adt_field __p_0 0) 0)
   * before substituting into the body.                              */
  AST **resolved = malloc(sizeof(AST *) * count);
  for (int i = 0; i < count; i++) {
    /* Substitute all previous bindings into this expression */
    resolved[i] = ast_substitute(exprs[i], (const char **)names, resolved,
                                 i /* only previous bindings */, params,
                                 param_count, true);
  }
  /* Now substitute all resolved bindings into the body */
  AST *result =
      ast_substitute(body, names, resolved, count, params, param_count, false);
  for (int i = 0; i < count; i++)
    ast_free(resolved[i]);
  free(resolved);
  return result;
}

/* Pattern bindings are in scope for clause bodies and user-written guards,
 * but they must not rewrite the compiler-generated conditions which decide
 * whether the pattern matched.  In particular, a conventional clause such
 * as
 *
 *     xs | [x|xs] -> ...
 *
 * binds the tail with the same name as the scrutinee parameter.  Substituting
 * that binding into the generated non-empty test changes it from a test of
 * `xs` into a test of `drop xs 1`, incorrectly rejecting singleton lists.
 *
 * Nested-pattern conditions do depend on compiler-created extraction
 * bindings, so retain substitutions whose names do not shadow parameters. */
static AST *bind_pattern_guard(const char **names, AST **exprs, int count,
                               ASTParam *params, int param_count, AST *guard) {
  const char **guard_names = malloc(sizeof(char *) * (size_t)count);
  AST **guard_exprs = malloc(sizeof(AST *) * (size_t)count);
  int guard_bind_count = 0;

  for (int i = 0; i < count; i++) {
    bool shadows_parameter = false;
    for (int pi = 0; pi < param_count; pi++) {
      if (names[i] && params[pi].name &&
          strcmp(names[i], params[pi].name) == 0) {
        shadows_parameter = true;
        break;
      }
    }
    if (!shadows_parameter) {
      guard_names[guard_bind_count] = names[i];
      guard_exprs[guard_bind_count] = exprs[i];
      guard_bind_count++;
    }
  }

  AST *result = guard_bind_count > 0
                    ? make_let(guard_names, guard_exprs, guard_bind_count,
                               params, param_count, guard)
                    : guard;
  free(guard_names);
  free(guard_exprs);
  return result;
}

// Build guard + bindings for one pattern applied to one parameter.
// guard_parts: accumulated AND conditions (caller appends to this array)
// bind_names/bind_exprs: accumulated let bindings
// Returns false if the pattern is irrefutable (wildcard/var — no guard needed).
static void build_pattern_conditions(
    ASTPattern *pat, const char *param_name,
    const char *elem_type_name, // type of list elements, NULL if unknown
    AST ***guard_parts, int *guard_count, const char ***bind_names,
    AST ***bind_exprs, int *bind_count, int *bind_cap, char ***owned_names,
    int *owned_name_count, int *owned_name_cap) {

// Helper to append a guard condition
#define PUSH_GUARD(g)                                                          \
  do {                                                                         \
    *guard_parts = realloc(*guard_parts, sizeof(AST *) * (*guard_count + 1));  \
    (*guard_parts)[(*guard_count)++] = (g);                                    \
  } while (0)

// Helper to append a let binding
#define PUSH_BIND(n, e)                                                        \
  do {                                                                         \
    if (*bind_count >= *bind_cap) {                                            \
      *bind_cap = *bind_cap == 0 ? 4 : *bind_cap * 2;                          \
      *bind_names = realloc(*bind_names, sizeof(char *) * *bind_cap);          \
      *bind_exprs = realloc(*bind_exprs, sizeof(AST *) * *bind_cap);           \
    }                                                                          \
    (*bind_names)[*bind_count] = (n);                                          \
    (*bind_exprs)[*bind_count] = (e);                                          \
    (*bind_count)++;                                                           \
  } while (0)

  switch (pat->kind) {

  case PAT_WILDCARD:
    // No guard, no binding
    break;

  case PAT_VAR:
    // No guard, just bind name = param directly.
    // Never wrap in a type cast — the param already has the correct
    // type from the function signature. Casting causes bugs e.g.
    // (String x) on a String param goes through sprintf instead of
    // returning the string itself.
    PUSH_BIND(pat->var_name, sym(param_name));
    break;

  case PAT_LITERAL_INT: {
    const FiniteTypeSetEntry *finite = finite_type_set_lookup(elem_type_name);
    size_t ordinal = 0;
    if (finite_pattern_ordinal(finite, pat, &ordinal))
      PUSH_GUARD(make_eq_finite_member(param_name, finite, ordinal));
    else
      PUSH_GUARD(make_eq_int(sym(param_name), (long long)pat->lit_value));
  } break;

  case PAT_LITERAL_NIL:
    PUSH_GUARD(make_nil_test(sym(param_name)));
    break;

  case PAT_RANGE_INT:
    PUSH_GUARD(make_enum_range_guard(sym(param_name), (long long)pat->lit_value,
                                     (long long)pat->range_end));
    break;

  case PAT_LITERAL_FLOAT: {
    const FiniteTypeSetEntry *finite = finite_type_set_lookup(elem_type_name);
    size_t ordinal = 0;
    if (finite_pattern_ordinal(finite, pat, &ordinal))
      PUSH_GUARD(make_eq_finite_member(param_name, finite, ordinal));
    else
      PUSH_GUARD(make_eq_float(sym(param_name), pat->lit_value));
  } break;

  case PAT_LITERAL_STRING: {
    const FiniteTypeSetEntry *finite = finite_type_set_lookup(elem_type_name);
    size_t ordinal = 0;
    if (finite_pattern_ordinal(finite, pat, &ordinal)) {
      PUSH_GUARD(make_eq_finite_member(param_name, finite, ordinal));
    } else {
      AST *items[] = {sym("="), sym(param_name), ast_new_string(pat->var_name)};
      PUSH_GUARD(make_list(items, 3));
    }
    break;
  }

  case PAT_VALUE_EXPR:
    if (pat->value_expr) {
      AST *items[] = {sym("="), sym(param_name), ast_clone(pat->value_expr)};
      PUSH_GUARD(make_list(items, 3));
    }
    break;

  case PAT_LIST_EMPTY:
    if (pat->var_name) {
      PUSH_BIND(pat->var_name, sym(param_name));
    }
    PUSH_GUARD(make_coll_is_empty(param_name));
    break;

  case PAT_CONSTRUCTOR: {
    if (pat->var_name && strcmp(pat->var_name, "__tuple") == 0) {
      for (int fi = 0; fi < pat->ctor_field_count; fi++) {
        ASTPattern *field_pattern = &pat->ctor_fields[fi];
        if (field_pattern->kind == PAT_WILDCARD)
          continue;

        char field_name[80];
        snprintf(field_name, sizeof(field_name), "__pmatch_tuple_field_%d_%d",
                 *bind_count, fi);
        char *owned_name = my_strdup(field_name);
        if (*owned_name_count >= *owned_name_cap) {
          *owned_name_cap = *owned_name_cap == 0 ? 4 : *owned_name_cap * 2;
          *owned_names =
              realloc(*owned_names, sizeof(char *) * *owned_name_cap);
        }
        (*owned_names)[(*owned_name_count)++] = owned_name;

        char index_buf[32];
        snprintf(index_buf, sizeof(index_buf), "%d", fi);
        AST *index_items[] = {sym("__index"), sym(param_name),
                              ast_new_number((double)fi, index_buf)};
        PUSH_BIND(owned_name, make_list(index_items, 3));
        build_pattern_conditions(field_pattern, owned_name, NULL, guard_parts,
                                 guard_count, bind_names, bind_exprs,
                                 bind_count, bind_cap, owned_names,
                                 owned_name_count, owned_name_cap);
      }
      break;
    }

    const FiniteTypeSetEntry *finite = finite_type_set_lookup(elem_type_name);
    size_t ordinal = 0;
    if (!finite && pat->ctor_field_count == 0 &&
        finite_type_set_member_type_count(pat->var_name) == 1)
      finite = finite_type_set_lookup_member(pat->var_name, &ordinal);
    if (pat->ctor_field_count == 0 &&
        finite_pattern_ordinal(finite, pat, &ordinal)) {
      PUSH_GUARD(make_eq_finite_member(param_name, finite, ordinal));
      break;
    }
    /* Guard on the runtime ADT tag. Use __adt_tag rather than field syntax
     * so the scrutinee may be an arbitrary expression, including a tuple
     * projection produced by tuple-pattern lowering. */
    char tag_sym[256];
    snprintf(tag_sym, sizeof(tag_sym), "__adt_tag_%s", pat->var_name);
    AST *tag_call_items[] = {sym("__adt_tag"), sym(param_name)};
    AST *tag_items[] = {sym("="), make_list(tag_call_items, 2), sym(tag_sym)};
    PUSH_GUARD(make_list(tag_items, 3));

    /* For each field sub-pattern, extract via __adt_field and bind/guard */
    for (int fi = 0; fi < pat->ctor_field_count; fi++) {
      ASTPattern *fp = &pat->ctor_fields[fi];

      /* Use typed accessor __field_CtorName_fi instead of generic __adt_field
       */
      char acc_sym[256];
      pmatch_field_accessor_name(acc_sym, sizeof(acc_sym), pat->var_name, fi);
      AST *field_call = ast_new_list();
      ast_list_append(field_call, sym(acc_sym));
      ast_list_append(field_call, sym(param_name));

      switch (fp->kind) {
      case PAT_WILDCARD:
        break;

      case PAT_VAR:
        PUSH_BIND(fp->var_name, field_call);
        break;

      case PAT_LITERAL_INT:
        PUSH_GUARD(make_eq_int(field_call, (long long)fp->lit_value));
        break;

      case PAT_LITERAL_NIL:
        PUSH_GUARD(make_nil_test(field_call));
        break;

      case PAT_LITERAL_FLOAT:
        PUSH_GUARD(make_eq_float(field_call, fp->lit_value));
        break;

      case PAT_LITERAL_STRING: {
        AST *items[] = {sym("="), field_call, ast_new_string(fp->var_name)};
        PUSH_GUARD(make_list(items, 3));
        break;
      }

      case PAT_VALUE_EXPR: {
        AST *items[] = {sym("="), field_call, ast_clone(fp->value_expr)};
        PUSH_GUARD(make_list(items, 3));
        break;
      }

      case PAT_CONSTRUCTOR: {
        char nested_name[256];
        snprintf(nested_name, sizeof(nested_name), "__nested_%s_%d_%d",
                 fp->var_name ? fp->var_name : "pattern", fi, *bind_count);
        char *nested_param = my_strdup(nested_name);
        if (*owned_name_count >= *owned_name_cap) {
          *owned_name_cap = *owned_name_cap == 0 ? 4 : *owned_name_cap * 2;
          *owned_names =
              realloc(*owned_names, sizeof(char *) * *owned_name_cap);
        }
        (*owned_names)[(*owned_name_count)++] = nested_param;
        PUSH_BIND(nested_param, field_call);
        build_pattern_conditions(fp, nested_param, NULL, guard_parts,
                                 guard_count, bind_names, bind_exprs,
                                 bind_count, bind_cap, owned_names,
                                 owned_name_count, owned_name_cap);
        break;
      }

      case PAT_LIST:
      case PAT_LIST_EMPTY: {
        /* A constructor field may itself be structurally matched,
         * e.g. [SetValue [first|rest]].  Name the projected field and
         * feed that name back through the ordinary pattern compiler
         * so nested lists bind variables and contribute their length
         * guards just like top-level list patterns. */
        char *nested_list = malloc(256);
        snprintf(nested_list, 256, "__nested_list_%s_%d", pat->var_name, fi);
        PUSH_BIND(nested_list, field_call);
        build_pattern_conditions(fp, nested_list, NULL, guard_parts,
                                 guard_count, bind_names, bind_exprs,
                                 bind_count, bind_cap, owned_names,
                                 owned_name_count, owned_name_cap);
        break;
      }

      default:
        break;
      }
    }
    break;
  }

  case PAT_LIST: {
    if (pat->var_name) {
      PUSH_BIND(pat->var_name, sym(param_name));
    }
    int n = pat->element_count;
    bool has_tail = (pat->tail != NULL);

    /* Type-aware destructuring: if we know the exact ADT/Layout type,
     * destructure it as a zero-overhead struct instead of a dynamic list. */
    bool is_layout = false;
    if (elem_type_name) {
      const char *f0 = layout_get_field_name(elem_type_name, 0);
      if (f0 != NULL)
        is_layout = true;
    }

    if (is_layout) {
      for (int i = 0; i < n; i++) {
        ASTPattern *ep = &pat->elements[i];
        const char *fname = layout_get_field_name(elem_type_name, i);
        if (!fname)
          break; /* Ignore extra elements safely */

        char acc_sym[256];
        snprintf(acc_sym, sizeof(acc_sym), "%s.%s", param_name, fname);
        AST *elem_expr = sym(acc_sym);

        switch (ep->kind) {
        case PAT_WILDCARD:
          break;
        case PAT_VAR:
          PUSH_BIND(ep->var_name, elem_expr);
          break;
        case PAT_LITERAL_INT:
          PUSH_GUARD(make_eq_int(elem_expr, (long long)ep->lit_value));
          break;
        case PAT_LITERAL_NIL:
          PUSH_GUARD(make_nil_test(elem_expr));
          break;
        case PAT_LITERAL_FLOAT:
          PUSH_GUARD(make_eq_float(elem_expr, ep->lit_value));
          break;
        case PAT_LITERAL_STRING: {
          AST *items[] = {sym("="), elem_expr, ast_new_string(ep->var_name)};
          PUSH_GUARD(make_list(items, 3));
          break;
        }
        case PAT_VALUE_EXPR: {
          AST *items[] = {sym("="), elem_expr, ast_clone(ep->value_expr)};
          PUSH_GUARD(make_list(items, 3));
          break;
        }
        default:
          break;
        }
      }
      break;
    }

    if (has_tail && pat->tail->kind != PAT_LIST_EMPTY) {
      if (n > 0) {
        PUSH_GUARD(make_coll_has_at_least(param_name, n));
      }
    } else {
      PUSH_GUARD(make_count_eq(param_name, n));
    }

    // Per-element conditions and bindings
    for (int i = 0; i < n; i++) {
      ASTPattern *ep = &pat->elements[i];
      AST *elem_expr = make_index_access(param_name, i); // Unified

      switch (ep->kind) {
      case PAT_WILDCARD:
        break;
      case PAT_VAR:
        /* x is always a raw element — never pre-wrap.
         * The ++ operator handles wrapping at the call site. */
        PUSH_BIND(ep->var_name, elem_expr);
        break;
      case PAT_LITERAL_INT:
        PUSH_GUARD(make_eq_int(elem_expr, (long long)ep->lit_value));
        break;
      case PAT_LITERAL_NIL:
        PUSH_GUARD(make_nil_test(elem_expr));
        break;
      case PAT_LITERAL_FLOAT:
        PUSH_GUARD(make_eq_float(elem_expr, ep->lit_value));
        break;
      case PAT_LITERAL_STRING: {
        AST *items[] = {sym("="), elem_expr, ast_new_string(ep->var_name)};
        PUSH_GUARD(make_list(items, 3));
        break;
      }
      case PAT_VALUE_EXPR: {
        AST *items[] = {sym("="), elem_expr, ast_clone(ep->value_expr)};
        PUSH_GUARD(make_list(items, 3));
        break;
      }
      case PAT_CONSTRUCTOR: {
        char nested_name[96];
        snprintf(nested_name, sizeof(nested_name),
                 "__nested_list_constructor_%d_%d", *bind_count, i);
        char *owned_name = my_strdup(nested_name);
        if (*owned_name_count >= *owned_name_cap) {
          *owned_name_cap = *owned_name_cap == 0 ? 4 : *owned_name_cap * 2;
          *owned_names =
              realloc(*owned_names, sizeof(char *) * *owned_name_cap);
        }
        (*owned_names)[(*owned_name_count)++] = owned_name;
        PUSH_BIND(owned_name, elem_expr);
        build_pattern_conditions(ep, owned_name, NULL, guard_parts, guard_count,
                                 bind_names, bind_exprs, bind_count, bind_cap,
                                 owned_names, owned_name_count, owned_name_cap);
        break;
      }
      case PAT_LIST: {
        int nn = ep->element_count;
        if (!ep->tail) {
          char buf[32];
          snprintf(buf, sizeof(buf), "%d", nn);
          AST *cnt_items[] = {sym("__rt_count"), ast_clone(elem_expr)};
          AST *cnt = make_list(cnt_items, 2);
          AST *eq_items[] = {sym("="), cnt, ast_new_number((double)nn, buf)};
          PUSH_GUARD(make_list(eq_items, 3));
        }

        for (int ni = 0; ni < nn; ni++) {
          ASTPattern *np = &ep->elements[ni];
          char idx_buf[32];
          snprintf(idx_buf, sizeof(idx_buf), "%d", ni);
          AST *idx_items[] = {ast_clone(elem_expr),
                              ast_new_number((double)ni, idx_buf)};
          AST *sub_expr = make_list(idx_items, 2);

          switch (np->kind) {
          case PAT_WILDCARD:
            ast_free(sub_expr);
            break;
          case PAT_VAR:
            PUSH_BIND(np->var_name, sub_expr);
            break;
          case PAT_LITERAL_INT:
            PUSH_GUARD(make_eq_int(sub_expr, (long long)np->lit_value));
            break;
          case PAT_LITERAL_NIL:
            PUSH_GUARD(make_nil_test(sub_expr));
            break;
          case PAT_LITERAL_FLOAT:
            PUSH_GUARD(make_eq_float(sub_expr, np->lit_value));
            break;
          case PAT_LITERAL_STRING: {
            AST *items[] = {sym("="), sub_expr, ast_new_string(np->var_name)};
            PUSH_GUARD(make_list(items, 3));
            break;
          }
          case PAT_VALUE_EXPR: {
            AST *items[] = {sym("="), sub_expr, ast_clone(np->value_expr)};
            PUSH_GUARD(make_list(items, 3));
            break;
          }
          default:
            ast_free(sub_expr);
            break;
          }
        }

        if (ep->tail && ep->tail->kind == PAT_VAR) {
          int drop_n = nn;
          char drop_buf[32];
          snprintf(drop_buf, sizeof(drop_buf), "%d", drop_n);
          AST *drop_items[] = {sym("rt_coll_drop"), ast_clone(elem_expr),
                               ast_new_number((double)drop_n, drop_buf)};
          PUSH_BIND(ep->tail->var_name, make_list(drop_items, 3));
        }
        ast_free(elem_expr);
        break;
      }
      default:
        ast_free(elem_expr);
        break;
      }
    }

    // Tail binding: xs = (drop n param)
    // Always use the C runtime directly — never the user-defined drop —
    // to avoid infinite recursion when drop itself uses [x|xs] patterns.
    // rt_coll_drop signature: (RuntimeValue* coll, int64_t n)
    // n is the number of elements before the tail — drop exactly n.
    if (has_tail && pat->tail->kind == PAT_VAR) {
      int drop_n = n;
      char buf[32];
      snprintf(buf, sizeof(buf), "%d", drop_n);
      AST *drop_args[] = {sym("rt_coll_drop"), sym(param_name),
                          ast_new_number((double)drop_n, buf)};
      PUSH_BIND(pat->tail->var_name, make_list(drop_args, 3));
    } else if (has_tail && pat->tail->kind == PAT_LIST) {
      char tail_name[96];
      snprintf(tail_name, sizeof(tail_name), "__nested_list_tail_%d",
               *bind_count);
      char *owned_tail_name = my_strdup(tail_name);
      if (*owned_name_count >= *owned_name_cap) {
        *owned_name_cap = *owned_name_cap == 0 ? 4 : *owned_name_cap * 2;
        *owned_names = realloc(*owned_names, sizeof(char *) * *owned_name_cap);
      }
      (*owned_names)[(*owned_name_count)++] = owned_tail_name;

      char drop_buf[32];
      snprintf(drop_buf, sizeof(drop_buf), "%d", n);
      AST *drop_args[] = {sym("rt_coll_drop"), sym(param_name),
                          ast_new_number((double)n, drop_buf)};
      PUSH_BIND(owned_tail_name, make_list(drop_args, 3));
      build_pattern_conditions(pat->tail, owned_tail_name, elem_type_name,
                               guard_parts, guard_count, bind_names, bind_exprs,
                               bind_count, bind_cap, owned_names,
                               owned_name_count, owned_name_cap);
    }
    break;
  }
  }

#undef PUSH_GUARD
#undef PUSH_BIND
}

// Rewrite single-element array literals [x] -> (rt_coll_wrap coll_param x)
// in a body AST, now that we know the collection param name.
static AST *rewrite_array_literals(AST *node, const char *coll_param) {
  if (!node)
    return node;
  if (node->type == AST_ARRAY) {
    if (node->array.element_count == 1) {
      // [x] -> (rt_coll_wrap coll_param x)
      // Do NOT recurse into the element — it is a plain value, not
      // a nested array literal. Recursing would double-wrap it.
      AST *elem = node->array.elements[0];
      node->array.elements[0] = NULL;
      AST *call = ast_new_list();
      ast_list_append(call, ast_new_symbol("rt_coll_wrap"));
      ast_list_append(call, ast_new_symbol(coll_param));
      ast_list_append(call, elem);
      ast_free(node);
      return call;
    }
    // zero-element array [] in body position is already handled by
    // the rt_coll_empty branch above; if we see it here, leave it alone.
    return node;
  }
  if (node->type == AST_LIST) {
    for (size_t i = 0; i < node->list.count; i++) {
      node->list.items[i] =
          rewrite_array_literals(node->list.items[i], coll_param);
    }
    return node;
  }
  return node;
}

// Propagate PAT_VAR names from the first pmatch clause back into params.
// When a signature uses type-only anonymous params (is_anon=true, name=__p_0),
// and the first clause binds them with user names (fd, buf, len),
// rename the param in-place so the rest of the pipeline sees the real name.
void pmatch_rename_anon_params(AST *pm, ASTParam *params, int param_count) {
  if (!pm || pm->type != AST_PMATCH || pm->pmatch.clause_count == 0)
    return;
  ASTPMatchClause *cl = &pm->pmatch.clauses[0];
  int n = cl->pattern_count < param_count ? cl->pattern_count : param_count;
  for (int i = 0; i < n; i++) {
    if (params[i].is_anon && cl->patterns[i].kind == PAT_VAR &&
        cl->patterns[i].var_name) {
      free(params[i].name);
      params[i].name = my_strdup(cl->patterns[i].var_name);
      params[i].is_anon = false;
    }
  }
}

void pmatch_validate_ignored_signature_params(AST *pm, ASTParam *params,
                                              int param_count) {
  if (!pm || pm->type != AST_PMATCH || !params)
    return;

  for (int pi = 0; pi < param_count; pi++) {
    if (!params[pi].type_name || strcmp(params[pi].type_name, "_") != 0)
      continue;

    for (int ci = 0; ci < pm->pmatch.clause_count; ci++) {
      ASTPMatchClause *cl = &pm->pmatch.clauses[ci];
      if (pi >= cl->pattern_count || cl->patterns[pi].kind != PAT_WILDCARD) {
        READER_ERROR_ID(
            MON_DIAG_IGNORED_SIGNATURE_PARAMETER_NOT_WILDCARD,
            pm->line > 0 ? pm->line : 1, pm->column > 0 ? pm->column : 1,
            "ignored signature parameter %d must use '_' in every clause",
            pi + 1);
      }
    }
    free(params[pi].type_name);
    params[pi].type_name = NULL;
  }
}

AST *pmatch_desugar(AST *node, ASTParam *params, int param_count) {
  if (!node || node->type != AST_PMATCH)
    return node;

  /* Empty brackets are overloaded between the collection literal and a
   * nullary `[]` ADT constructor.  A nominally typed pattern parameter is
   * authoritative: lower it with constructor tags, not collection length.
   * The dependent coverage pass independently validates that `[]` belongs
   * to the indexed family and is possible at the scrutinee index. */
  for (int ci = 0; ci < node->pmatch.clause_count; ci++) {
    ASTPMatchClause *cl = &node->pmatch.clauses[ci];
    bool has_nominal_scrutinee = false;
    int count =
        cl->pattern_count < param_count ? cl->pattern_count : param_count;
    for (int pi = 0; pi < count; pi++) {
      ASTPattern *pattern = &cl->patterns[pi];
      const char *annotation =
          params && params[pi].type_name ? params[pi].type_name : NULL;
      /* Rest parameters are represented internally as lists even when
       * the surface annotation is the element type (`. Int`).  Do not
       * reinterpret their empty-list clause as a nominal ADT
       * constructor; that would try to read `__pm_args.__tag` from the
       * scalar element annotation. */
      if (pattern->kind != PAT_LIST_EMPTY || !annotation ||
          (params && params[pi].is_rest) ||
          pmatch_type_name_is_collection(annotation))
        continue;
      const char *head = annotation;
      while (*head == '(' || *head == ' ' || *head == '\t')
        head++;
      if (*head < 'A' || *head > 'Z')
        continue;
      has_nominal_scrutinee = true;
      pattern->kind = PAT_CONSTRUCTOR;
      free(pattern->var_name);
      pattern->var_name = my_strdup("[]");
    }
    if (has_nominal_scrutinee && cl->body && cl->body->type == AST_ARRAY &&
        cl->body->array.element_count == 0) {
      ast_free(cl->body);
      cl->body = ast_new_symbol("[]");
    }
  }

  // Build (cond [guard body] ... [else (undefined)]) then desugar
  // into if-chains via desugar_cond_ast. make_let already calls
  // desugar_let_ast so bindings are handled correctly.
  AST *cond_list = ast_new_list();
  ast_list_append(cond_list, sym("cond"));

  for (int i = 0; i < node->pmatch.clause_count; i++) {
    ASTPMatchClause *cl = &node->pmatch.clauses[i];

    AST **guard_parts = NULL;
    int guard_count = 0;
    const char **bind_names = NULL;
    AST **bind_exprs = NULL;
    int bind_count = 0;
    int bind_cap = 0;
    char **owned_names = NULL;
    int owned_name_count = 0;
    int owned_name_cap = 0;

    for (int j = 0; j < cl->pattern_count && j < param_count; j++) {
      const char *elem_type = params[j].type_name;

      build_pattern_conditions(
          &cl->patterns[j], params[j].name, elem_type, &guard_parts,
          &guard_count, &bind_names, &bind_exprs, &bind_count, &bind_cap,
          &owned_names, &owned_name_count, &owned_name_cap);
    }

    if (cl->guard_count > 0) {
      // Guarded clause: pattern conditions are shared across all guards.
      // Build the pattern guard once, then AND it with each guard cond.
      AST *pattern_guard =
          (guard_count == 0) ? NULL : make_and(guard_parts, guard_count);
      if (pattern_guard && bind_count > 0)
        pattern_guard = bind_pattern_guard(bind_names, bind_exprs, bind_count,
                                           params, param_count, pattern_guard);

      for (int gi = 0; gi < cl->guard_count; gi++) {
        AST *gcond = ast_clone(cl->guard_conds[gi]);
        AST *gbody = ast_clone(cl->guard_bodies[gi]);
        bool is_otherwise = (gcond->type == AST_SYMBOL &&
                             strcmp(gcond->symbol, "otherwise") == 0);

        if (bind_count > 0) {
          /* `otherwise` is the fallback marker, not an expression
           * that needs field bindings in scope. Detect it before
           * wrapping ordinary guards in a let; otherwise the marker
           * becomes a let expression and the generated constructor
           * test can be inverted in the cond chain. */
          if (!is_otherwise)
            gcond = make_let(bind_names, bind_exprs, bind_count, params,
                             param_count, gcond);
          gbody = make_let(bind_names, bind_exprs, bind_count, params,
                           param_count, gbody);
        }

        AST *combined;
        if (is_otherwise) {
          ast_free(gcond);
          combined = pattern_guard ? ast_clone(pattern_guard) : sym("else");
        } else if (pattern_guard) {
          AST *parts[2] = {ast_clone(pattern_guard), gcond};
          combined = make_and(parts, 2);
        } else {
          combined = gcond;
        }

        /* Polymorphic empty collection in guard body: [] -> (rt_coll_empty
         * __p_N) */
        if (gbody->type == AST_ARRAY && gbody->array.element_count == 0) {
          ast_free(gbody);
          const char *coll_param =
              pmatch_pick_collection_param(cl, params, param_count);
          if (coll_param) {
            gbody = ast_new_list();
            ast_list_append(gbody, sym("rt_coll_empty"));
            ast_list_append(gbody, sym(coll_param));
          } else {
            gbody = ast_new_array();
          }
        }

        if (cl->pattern_count > 0 && cl->pattern_count < param_count) {
          AST *app = ast_new_list();
          ast_list_append(app, gbody);
          for (int k = cl->pattern_count; k < param_count; k++) {
            ast_list_append(app, sym(params[k].name));
          }
          gbody = app;
        }

        AST *branch = ast_new_list();
        ast_list_append(branch, combined);
        ast_list_append(branch, gbody);
        ast_list_append(cond_list, branch);
      }
      if (pattern_guard)
        ast_free(pattern_guard);
    } else {
      AST *guard =
          (guard_count == 0) ? sym("else") : make_and(guard_parts, guard_count);
      if (guard_count > 0 && bind_count > 0)
        guard = bind_pattern_guard(bind_names, bind_exprs, bind_count, params,
                                   param_count, guard);

      AST *body = ast_clone(cl->body);

      /* Polymorphic empty collection: if body is exactly [], desugar to
       * (rt_coll_empty __p_N) where __p_N is the first collection param. */
      if (body->type == AST_ARRAY && body->array.element_count == 0) {
        ast_free(body);
        const char *coll_param =
            pmatch_pick_collection_param(cl, params, param_count);
        if (coll_param) {
          body = ast_new_list();
          ast_list_append(body, sym("rt_coll_empty"));
          ast_list_append(body, sym(coll_param));
        } else {
          body = ast_new_array();
        }
      }

      if (bind_count > 0)
        body = make_let(bind_names, bind_exprs, bind_count, params, param_count,
                        body);

      {
        const char *coll_param =
            pmatch_pick_collection_param(cl, params, param_count);
        if (coll_param) {
          body = rewrite_array_literals(body, coll_param);
        }
      }

      if (cl->pattern_count < param_count) {
        /* If body is a letrec/let result: ((lambda ([binding]) ... sym) init)
         * we must push the remaining-param application INSIDE the lambda body
         * rather than outside, otherwise the type checker sees an extra
         * function arrow wrapping the whole letrec expression. Detect: body is
         * AST_LIST, items[0] is AST_LIST (the lambda call), items[0].items[0]
         * is AST_LAMBDA — this is build_let's output.       */
        bool pushed_inside = false;
        if (body->type == AST_LIST && body->list.count >= 1 &&
            body->list.items[0]->type == AST_LAMBDA) {
          /* body is ((lambda ([go]) ... final_expr) init)
           * Find the last body expression of the lambda and wrap it. */
          AST *lam = body->list.items[0];
          if (lam->lambda.body_count > 0) {
            AST *last = lam->lambda.body_exprs[lam->lambda.body_count - 1];
            AST *app = ast_new_list();
            ast_list_append(app, last);
            for (int k = cl->pattern_count; k < param_count; k++) {
              ast_list_append(app, sym(params[k].name));
            }
            lam->lambda.body_exprs[lam->lambda.body_count - 1] = app;
            lam->lambda.body = app;
            pushed_inside = true;
          }
        }
        if (!pushed_inside) {
          AST *app = ast_new_list();
          ast_list_append(app, body);
          for (int k = cl->pattern_count; k < param_count; k++) {
            ast_list_append(app, sym(params[k].name));
          }
          body = app;
        }
      }

      AST *clause = ast_new_list();
      ast_list_append(clause, guard);
      ast_list_append(clause, body);
      ast_list_append(cond_list, clause);
    }

    free(guard_parts);
    free(bind_names);
    free(bind_exprs);
    for (int owned = 0; owned < owned_name_count; owned++)
      free(owned_names[owned]);
    free(owned_names);
  }

  // Fallthrough: non-exhaustive pattern match
  // Only add if the last clause wasn't already a wildcard (else)
  bool has_else = false;
  if (cond_list->list.count > 1) {
    AST *last_clause = cond_list->list.items[cond_list->list.count - 1];
    if (last_clause && last_clause->type == AST_LIST &&
        last_clause->list.count > 0) {
      AST *last_guard = last_clause->list.items[0];
      if (last_guard && last_guard->type == AST_SYMBOL && last_guard->symbol) {
        has_else = (strcmp(last_guard->symbol, "else") == 0);
      }
    }
  }
  if (!has_else) {
    AST *undef_call = ast_new_list();
    ast_list_append(undef_call, sym("undefined"));
    AST *else_clause = ast_new_list();
    ast_list_append(else_clause, sym("else"));
    ast_list_append(else_clause, undef_call);
    ast_list_append(cond_list, else_clause);
  }

  return desugar_cond_ast(cond_list);
}

void pattern_free(ASTPattern *p) { ast_pattern_free(p); }
