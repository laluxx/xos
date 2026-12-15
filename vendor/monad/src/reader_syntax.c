#include "reader_syntax.h"
#include "compat.h"
#include "reader.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
  RS_BINDER,
  RS_CIRCUMFIX,
  RS_MIXFIX,
  RS_INDEXED,
  RS_PREFIX,
  RS_POSTFIX,
  RS_INFIX,
  RS_TUPLE
} RSRuleKind;

typedef struct {
  RSRuleKind kind;
  char *token;
  char *target;
  char *delimiter;
  char **mixfix_separators;
  size_t mixfix_separator_count;
  int precedence;
  int right_associative;
  char *source_file;
  int source_line;
} RSRule;

static void reader_rule_clear(RSRule *rule) {
  if (!rule)
    return;
  free(rule->token);
  free(rule->target);
  free(rule->delimiter);
  for (size_t i = 0; i < rule->mixfix_separator_count; i++)
    free(rule->mixfix_separators[i]);
  free(rule->mixfix_separators);
  free(rule->source_file);
  memset(rule, 0, sizeof(*rule));
}

typedef struct {
  char *type;
  char *owner_file;
  RSRule *rules;
  size_t rule_count;
  size_t rule_capacity;
} RSReader;

static MONAD_THREAD_LOCAL RSReader *g_readers;
static MONAD_THREAD_LOCAL size_t g_reader_count;
static MONAD_THREAD_LOCAL size_t g_reader_capacity;
static MONAD_THREAD_LOCAL int g_cleanup_registered;

typedef struct {
  char *open;
  char *close;
  char *pattern;
  char *target;
  char *argument_name;
  char *operator_token;
  char *owner_file;
  int source_line;
  bool tuple_pattern;
  bool infix_type;
  int precedence;
} RSTypeRule;

static MONAD_THREAD_LOCAL RSTypeRule *g_type_rules;
static MONAD_THREAD_LOCAL size_t g_type_rule_count;
static MONAD_THREAD_LOCAL size_t g_type_rule_capacity;

typedef struct {
  char *open;
  char *close;
  char *empty_target;
  char *elements_target;
  char *filter_target;
  char *owner_file;
  int source_line;
} RSTermRule;

static MONAD_THREAD_LOCAL RSTermRule *g_term_rules;
static MONAD_THREAD_LOCAL size_t g_term_rule_count;
static MONAD_THREAD_LOCAL size_t g_term_rule_capacity;

typedef struct {
  char *keyword;
  char *target;
  char *owner_file;
  int source_line;
  bool raw_source;
} RSBlockReader;

static MONAD_THREAD_LOCAL RSBlockReader *g_block_readers;
static MONAD_THREAD_LOCAL size_t g_block_reader_count;
static MONAD_THREAD_LOCAL size_t g_block_reader_capacity;
static MONAD_THREAD_LOCAL int g_block_reader_error;
static MONAD_THREAD_LOCAL bool g_reader_syntax_error;

typedef struct RSScope {
  char *owner_file;
  char **allowed_files;
  size_t allowed_count;
  size_t allowed_capacity;
  struct RSScope *previous;
} RSScope;

static MONAD_THREAD_LOCAL RSScope *g_scope;

static int reader_debug(void);
static int line_indent(const char *start, const char *end);

static MONAD_THREAD_LOCAL MonDiagnosticPolicy g_diagnostic_policy;

void reader_syntax_set_diagnostic_policy(const MonDiagnosticPolicy *policy) {
  if (policy)
    g_diagnostic_policy = *policy;
  else
    mon_diag_policy_init(&g_diagnostic_policy);
}

static void reader_syntax_emit(MonDiagnosticId id, const char *filename,
                               int line, int column, const char *format, ...) {
  char message[2048];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  uint32_t start = column > 0 ? (uint32_t)column : 0;
  uint32_t end = start ? start + 1 : 0;
  mon_diag_emit(stderr, &g_diagnostic_policy, id,
                filename ? filename : "<input>", line > 0 ? (uint32_t)line : 0,
                start, line > 0 ? (uint32_t)line : 0, end, message);
}

static char *reader_syntax_absolute_path(const char *path) {
#if defined(_WIN32)
  return _fullpath(NULL, path, 0);
#else
  return realpath(path, NULL);
#endif
}

static char *owner_key(const char *path) {
  if (!path)
    return strdup("<input>");
  char *absolute = reader_syntax_absolute_path(path);
  return absolute ? absolute : strdup(path);
}

void reader_syntax_scope_push(const char *owner_file) {
  RSScope *scope = calloc(1, sizeof(*scope));
  if (!scope)
    return;
  scope->owner_file = owner_key(owner_file);
  scope->previous = g_scope;
  g_scope = scope;
}

void reader_syntax_scope_allow(const char *owner_file) {
  if (!g_scope)
    return;
  char *key = owner_key(owner_file);
  for (size_t i = 0; i < g_scope->allowed_count; i++) {
    if (strcmp(g_scope->allowed_files[i], key) == 0) {
      free(key);
      return;
    }
  }
  if (g_scope->allowed_count == g_scope->allowed_capacity) {
    size_t next_capacity =
        g_scope->allowed_capacity ? g_scope->allowed_capacity * 2 : 8;
    char **next =
        realloc(g_scope->allowed_files, next_capacity * sizeof(*next));
    if (!next) {
      free(key);
      return;
    }
    g_scope->allowed_files = next;
    g_scope->allowed_capacity = next_capacity;
  }
  g_scope->allowed_files[g_scope->allowed_count++] = key;
}

void reader_syntax_scope_pop(void) {
  if (!g_scope)
    return;
  RSScope *scope = g_scope;
  g_scope = scope->previous;
  free(scope->owner_file);
  for (size_t i = 0; i < scope->allowed_count; i++)
    free(scope->allowed_files[i]);
  free(scope->allowed_files);
  free(scope);
}

static int owner_is_active(const char *owner_file) {
  if (!g_scope)
    return 1;
  if (strcmp(g_scope->owner_file, owner_file) == 0)
    return 1;
  for (size_t i = 0; i < g_scope->allowed_count; i++)
    if (strcmp(g_scope->allowed_files[i], owner_file) == 0)
      return 1;
  return 0;
}

static bool type_syntax_identifier_char(char ch) {
  return isalnum((unsigned char)ch) || ch == '_' || ch == '\'';
}

static size_t type_syntax_parameter_occurrences(const char *target,
                                                const char *parameter) {
  size_t count = 0;
  size_t parameter_length = strlen(parameter);
  for (const char *at = target; (at = strstr(at, parameter)) != NULL;
       at += parameter_length) {
    bool left_boundary = at == target || !type_syntax_identifier_char(at[-1]);
    bool right_boundary = !type_syntax_identifier_char(at[parameter_length]);
    if (left_boundary && right_boundary)
      count++;
  }
  return count;
}

static bool type_syntax_append_part(char ***parts, size_t *count,
                                    const char *start, const char *end) {
  while (start < end && isspace((unsigned char)*start))
    start++;
  while (end > start && isspace((unsigned char)end[-1]))
    end--;
  if (start == end)
    return false;
  char *part = strndup(start, (size_t)(end - start));
  if (!part)
    return false;
  char **next = realloc(*parts, (*count + 1) * sizeof(**parts));
  if (!next) {
    free(part);
    return false;
  }
  *parts = next;
  (*parts)[(*count)++] = part;
  return true;
}

static void type_syntax_free_parts(char **parts, size_t count) {
  for (size_t i = 0; i < count; i++)
    free(parts[i]);
  free(parts);
}

static bool type_syntax_split_tuple(const char *text, char ***parts_out,
                                    size_t *count_out) {
  if (!text || !parts_out || !count_out)
    return false;
  *parts_out = NULL;
  *count_out = 0;
  const char *start = text;
  const char *end = text + strlen(text);
  while (start < end && isspace((unsigned char)*start))
    start++;
  while (end > start && isspace((unsigned char)end[-1]))
    end--;
  if (end - start < 3 || *start != '(' || end[-1] != ')')
    return false;

  const char *inner = start + 1;
  const char *inner_end = end - 1;
  const char *part_start = inner;
  int paren_depth = 0;
  int bracket_depth = 0;
  int brace_depth = 0;
  bool in_string = false;
  bool in_char = false;
  bool escaped = false;
  bool has_comma = false;
  char **parts = NULL;
  size_t count = 0;
  for (const char *p = inner; p < inner_end; p++) {
    if (in_string || in_char) {
      if (escaped)
        escaped = false;
      else if (*p == '\\')
        escaped = true;
      else if ((in_string && *p == '"') || (in_char && *p == '\''))
        in_string = in_char = false;
      continue;
    }
    if (*p == '"') {
      in_string = true;
      continue;
    }
    if (*p == '\'') {
      in_char = true;
      continue;
    }
    if (*p == '(')
      paren_depth++;
    else if (*p == ')') {
      if (paren_depth == 0)
        goto invalid;
      paren_depth--;
    } else if (*p == '[')
      bracket_depth++;
    else if (*p == ']') {
      if (bracket_depth == 0)
        goto invalid;
      bracket_depth--;
    } else if (*p == '{')
      brace_depth++;
    else if (*p == '}') {
      if (brace_depth == 0)
        goto invalid;
      brace_depth--;
    } else if (*p == ',' && paren_depth == 0 && bracket_depth == 0 &&
               brace_depth == 0) {
      has_comma = true;
      if (!type_syntax_append_part(&parts, &count, part_start, p))
        goto invalid;
      part_start = p + 1;
    }
  }
  if (!has_comma || in_string || in_char || paren_depth || bracket_depth ||
      brace_depth)
    goto invalid;
  while (part_start < inner_end && isspace((unsigned char)*part_start))
    part_start++;
  if (part_start < inner_end &&
      !type_syntax_append_part(&parts, &count, part_start, inner_end))
    goto invalid;
  if (!count)
    goto invalid;
  *parts_out = parts;
  *count_out = count;
  return true;

invalid:
  type_syntax_free_parts(parts, count);
  return false;
}

static bool type_syntax_capture_name(const char *name) {
  if (!name || !(isalpha((unsigned char)name[0]) || name[0] == '_'))
    return false;
  for (const char *p = name + 1; *p; p++)
    if (!type_syntax_identifier_char(*p))
      return false;
  return true;
}

static bool type_syntax_parse_tuple_pattern(const char *pattern,
                                            char ***captures_out,
                                            size_t *count_out,
                                            bool *variadic_out) {
  char **parts = NULL;
  size_t count = 0;
  if (!type_syntax_split_tuple(pattern, &parts, &count))
    return false;
  char **captures = calloc(count, sizeof(*captures));
  if (!captures) {
    type_syntax_free_parts(parts, count);
    return false;
  }
  bool variadic = false;
  for (size_t i = 0; i < count; i++) {
    const char *name = parts[i];
    if (strncmp(name, "...", 3) == 0) {
      name += 3;
      if (i + 1 != count || !type_syntax_capture_name(name)) {
        type_syntax_free_parts(parts, count);
        type_syntax_free_parts(captures, i);
        return false;
      }
      variadic = true;
    } else if (!type_syntax_capture_name(name)) {
      type_syntax_free_parts(parts, count);
      type_syntax_free_parts(captures, i);
      return false;
    }
    for (size_t prior = 0; prior < i; prior++) {
      if (strcmp(captures[prior], name) == 0) {
        type_syntax_free_parts(parts, count);
        type_syntax_free_parts(captures, i);
        return false;
      }
    }
    captures[i] = strdup(name);
    if (!captures[i]) {
      type_syntax_free_parts(parts, count);
      type_syntax_free_parts(captures, i);
      return false;
    }
  }
  type_syntax_free_parts(parts, count);
  *captures_out = captures;
  *count_out = count;
  *variadic_out = variadic;
  return true;
}

static char *type_syntax_join_parts(char **parts, size_t start, size_t count) {
  size_t length = 1;
  for (size_t i = start; i < count; i++)
    length += strlen(parts[i]) + (i + 1 < count ? 2 : 0);
  char *joined = malloc(length);
  if (!joined)
    return NULL;
  char *out = joined;
  for (size_t i = start; i < count; i++) {
    if (i > start) {
      *out++ = ',';
      *out++ = ' ';
    }
    size_t part_length = strlen(parts[i]);
    memcpy(out, parts[i], part_length);
    out += part_length;
  }
  *out = '\0';
  return joined;
}

static size_t type_syntax_capture_index(const char *name, size_t length,
                                        char **captures, size_t count) {
  for (size_t i = 0; i < count; i++)
    if (strlen(captures[i]) == length && memcmp(captures[i], name, length) == 0)
      return i;
  return count;
}

static bool type_syntax_has_top_level_comma(const char *open,
                                            const char *close) {
  int depth = 0;
  for (const char *at = open + 1; at < close; at++) {
    if (*at == '(')
      depth++;
    else if (*at == ')')
      depth--;
    else if (*at == ',' && depth == 0)
      return true;
  }
  return false;
}

static char *type_syntax_expand_nested(const char *text) {
  for (const char *open = strchr(text, '('); open;
       open = strchr(open + 1, '(')) {
    int depth = 1;
    const char *close = open + 1;
    for (; *close && depth; close++) {
      if (*close == '(')
        depth++;
      else if (*close == ')')
        depth--;
    }
    if (depth != 0)
      continue;
    close--;
    if (open == text && close[1] == '\0')
      continue;
    if (!type_syntax_has_top_level_comma(open, close))
      continue;

    char *group = strndup(open, (size_t)(close - open + 1));
    char *expanded_group = group ? reader_type_syntax_expand(group) : NULL;
    free(group);
    if (!expanded_group)
      continue;
    char *expanded_suffix = type_syntax_expand_nested(close + 1);
    if (!expanded_suffix)
      expanded_suffix = strdup(close + 1);
    if (!expanded_suffix) {
      free(expanded_group);
      return NULL;
    }

    size_t prefix_length = (size_t)(open - text);
    size_t group_length = strlen(expanded_group);
    size_t suffix_length = strlen(expanded_suffix);
    char *result = malloc(prefix_length + group_length + suffix_length + 1);
    if (result) {
      memcpy(result, text, prefix_length);
      memcpy(result + prefix_length, expanded_group, group_length);
      memcpy(result + prefix_length + group_length, expanded_suffix,
             suffix_length + 1);
    }
    free(expanded_group);
    free(expanded_suffix);
    return result;
  }
  return NULL;
}

static char *type_syntax_expand_tuple_rule(const RSTypeRule *rule,
                                           const char *tuple_text) {
  char **captures = NULL;
  size_t capture_count = 0;
  bool variadic = false;
  char **parts = NULL;
  size_t part_count = 0;
  if (!type_syntax_parse_tuple_pattern(rule->pattern, &captures, &capture_count,
                                       &variadic) ||
      !type_syntax_split_tuple(tuple_text, &parts, &part_count)) {
    type_syntax_free_parts(captures, capture_count);
    type_syntax_free_parts(parts, part_count);
    return NULL;
  }
  size_t fixed_count = capture_count - (variadic ? 1 : 0);
  if ((!variadic && part_count != fixed_count) ||
      (variadic && part_count < fixed_count + 1)) {
    type_syntax_free_parts(captures, capture_count);
    type_syntax_free_parts(parts, part_count);
    return NULL;
  }

  char **values = calloc(capture_count, sizeof(*values));
  if (!values) {
    type_syntax_free_parts(captures, capture_count);
    type_syntax_free_parts(parts, part_count);
    return NULL;
  }
  for (size_t i = 0; i < fixed_count; i++)
    values[i] = parts[i];
  if (variadic)
    values[capture_count - 1] =
        type_syntax_join_parts(parts, fixed_count, part_count);
  if (variadic && !values[capture_count - 1]) {
    free(values);
    type_syntax_free_parts(captures, capture_count);
    type_syntax_free_parts(parts, part_count);
    return NULL;
  }

  size_t capacity = strlen(rule->target) + 1;
  for (size_t i = 0; i < capture_count; i++)
    capacity += strlen(values[i]) + 2;
  char *expanded = malloc(capacity);
  if (!expanded) {
    if (variadic)
      free(values[capture_count - 1]);
    free(values);
    type_syntax_free_parts(captures, capture_count);
    type_syntax_free_parts(parts, part_count);
    return NULL;
  }

  char *out = expanded;
  const char *p = rule->target;
  while (*p) {
    const char *name_start = p;
    if (variadic && strncmp(p, "...", 3) == 0)
      name_start = p + 3;
    if (type_syntax_identifier_char(*name_start)) {
      const char *name_end = name_start + 1;
      while (type_syntax_identifier_char(*name_end))
        name_end++;
      size_t index = type_syntax_capture_index(
          name_start, (size_t)(name_end - name_start), captures, capture_count);
      if (index < capture_count) {
        size_t value_length = strlen(values[index]);
        *out++ = '(';
        memcpy(out, values[index], value_length);
        out += value_length;
        *out++ = ')';
        p = name_end;
        continue;
      }
    }
    *out++ = *p++;
  }
  *out = '\0';

  if (variadic)
    free(values[capture_count - 1]);
  free(values);
  type_syntax_free_parts(captures, capture_count);
  type_syntax_free_parts(parts, part_count);
  return expanded;
}

static int register_type_syntax(const char *pattern, const char *target,
                                const char *filename, int source_line) {
  const char *hole = strchr(pattern, '_');
  const char *argument_name = NULL;
  const char *argument_start = strchr(pattern, '[');
  const char *argument_end =
      argument_start ? strchr(argument_start + 1, ']') : NULL;
  char *open = NULL;
  char *close = NULL;
  char *argument_name_copy = NULL;
  char **tuple_captures = NULL;
  size_t tuple_capture_count = 0;
  bool tuple_variadic = false;
  bool tuple_pattern = false;

  if (hole) {
    if (strchr(hole + 1, '_') || hole == pattern || !hole[1])
      goto invalid_pattern;
    open = strndup(pattern, (size_t)(hole - pattern));
    close = strdup(hole + 1);
  } else if (type_syntax_parse_tuple_pattern(pattern, &tuple_captures,
                                             &tuple_capture_count,
                                             &tuple_variadic)) {
    for (size_t i = 0; i < tuple_capture_count; i++)
      if (type_syntax_parameter_occurrences(target, tuple_captures[i]) != 1)
        goto invalid_pattern;
    if (tuple_variadic) {
      const char *sequence_marker = strstr(target, "...");
      if (!sequence_marker ||
          type_syntax_parameter_occurrences(
              target, tuple_captures[tuple_capture_count - 1]) != 1)
        goto invalid_pattern;
    }
    open = strdup("(");
    close = strdup(")");
    tuple_pattern = true;
  } else if (argument_start && argument_end && argument_end[1] == '\0' &&
             argument_end > argument_start + 1) {
    bool valid_name =
        isalpha((unsigned char)argument_start[1]) || argument_start[1] == '_';
    for (const char *ch = argument_start + 2; ch < argument_end; ch++)
      valid_name = valid_name &&
                   (isalnum((unsigned char)*ch) || *ch == '_' || *ch == '\'');
    if (!valid_name)
      goto invalid_pattern;
    argument_name_copy = strndup(argument_start + 1,
                                 (size_t)(argument_end - argument_start - 1));
    if (!argument_name_copy ||
        type_syntax_parameter_occurrences(target, argument_name_copy) != 1)
      goto invalid_pattern;
    argument_name = argument_name_copy;
    open = strndup(pattern, (size_t)(argument_start - pattern + 1));
    close = strdup(argument_end);
  } else {
    goto invalid_pattern;
  }
  type_syntax_free_parts(tuple_captures, tuple_capture_count);
  tuple_captures = NULL;

  if (!open || !close) {
    free(open);
    free(close);
    free(argument_name_copy);
    return 0;
  }

  char *owner = owner_key(filename);
  if (!owner) {
    free(open);
    free(close);
    free(argument_name_copy);
    return 0;
  }
  for (size_t i = 0; i < g_type_rule_count; i++) {
    RSTypeRule *prior = &g_type_rules[i];
    if (prior->infix_type)
      continue;
    if (strcmp(prior->open, open) || strcmp(prior->close, close) ||
        strcmp(prior->owner_file, owner))
      continue;
    if (prior->tuple_pattern && tuple_pattern &&
        strcmp(prior->pattern, pattern) != 0)
      continue;
    if (!strcmp(prior->pattern, pattern) && !strcmp(prior->target, target) &&
        ((!prior->argument_name && !argument_name) ||
         (prior->argument_name && argument_name &&
          !strcmp(prior->argument_name, argument_name)))) {
      free(open);
      free(close);
      free(argument_name_copy);
      free(owner);
      return 1;
    }
    reader_syntax_emit(
        MON_DIAG_CONFLICTING_TYPE_SYNTAX, filename, source_line, 1,
        "conflicting type-syntax '%s'; previous declaration: %s:%d", pattern,
        prior->owner_file, prior->source_line);
    g_reader_syntax_error = true;
    free(open);
    free(close);
    free(argument_name_copy);
    free(owner);
    return -1;
  }
  if (g_type_rule_count == g_type_rule_capacity) {
    size_t capacity = g_type_rule_capacity ? g_type_rule_capacity * 2 : 8;
    RSTypeRule *next = realloc(g_type_rules, capacity * sizeof(*next));
    if (!next) {
      free(open);
      free(close);
      free(argument_name_copy);
      free(owner);
      return 0;
    }
    g_type_rules = next;
    g_type_rule_capacity = capacity;
  }
  RSTypeRule *rule = &g_type_rules[g_type_rule_count++];
  rule->open = open;
  rule->close = close;
  rule->pattern = strdup(pattern);
  rule->target = strdup(target);
  rule->argument_name = argument_name_copy;
  rule->operator_token = NULL;
  rule->owner_file = owner;
  rule->source_line = source_line;
  rule->tuple_pattern = tuple_pattern;
  rule->infix_type = false;
  rule->precedence = 0;
  if (!rule->pattern || !rule->target) {
    g_type_rule_count--;
    free(rule->open);
    free(rule->close);
    free(rule->pattern);
    free(rule->target);
    free(rule->argument_name);
    free(rule->owner_file);
    return 0;
  }
  return 1;

invalid_pattern:
  type_syntax_free_parts(tuple_captures, tuple_capture_count);
  free(argument_name_copy);
  reader_syntax_emit(
      MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, filename, source_line, 1,
      "invalid type-syntax pattern '%s'; expected OPEN[_] TARGET or OPEN[T] "
      "TARGET with T occurring once in TARGET",
      pattern);
  g_reader_syntax_error = true;
  return -1;
}

static bool type_operator_pattern(const char *pattern, const char **token,
                                  size_t *token_length) {
  if (!pattern)
    return false;
  size_t length = strlen(pattern);
  if (length < 3 || pattern[0] != '_' || pattern[length - 1] != '_')
    return false;
  for (size_t i = 1; i + 1 < length; i++)
    if (pattern[i] == '_')
      return false;
  *token = pattern + 1;
  *token_length = length - 2;
  return true;
}

static int register_type_operator(const char *type_name, int precedence,
                                  const char *pattern, const char *filename,
                                  int source_line) {
  const char *token = NULL;
  size_t token_length = 0;
  if (!type_name || !type_name[0] || precedence < 0 || precedence > 100 ||
      !type_operator_pattern(pattern, &token, &token_length)) {
    reader_syntax_emit(
        MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, filename, source_line, 1,
        "inline type operator must use a valid precedence and a two-hole "
        "name such as _↣_");
    g_reader_syntax_error = true;
    return -1;
  }

  char *operator_token = strndup(token, token_length);
  char *owner = owner_key(filename);
  if (!operator_token || !owner) {
    free(operator_token);
    free(owner);
    return 0;
  }
  for (size_t i = 0; i < g_type_rule_count; i++) {
    RSTypeRule *prior = &g_type_rules[i];
    if (!prior->infix_type ||
        strcmp(prior->operator_token, operator_token) != 0 ||
        strcmp(prior->owner_file, owner) != 0)
      continue;
    if (strcmp(prior->target, type_name) == 0 &&
        prior->precedence == precedence) {
      free(operator_token);
      free(owner);
      return 1;
    }
    reader_syntax_emit(
        MON_DIAG_CONFLICTING_TYPE_SYNTAX, filename, source_line, 1,
        "conflicting inline type operator '%s'; previous declaration: %s:%d",
        operator_token, prior->owner_file, prior->source_line);
    g_reader_syntax_error = true;
    free(operator_token);
    free(owner);
    return -1;
  }
  if (g_type_rule_count == g_type_rule_capacity) {
    size_t capacity = g_type_rule_capacity ? g_type_rule_capacity * 2 : 8;
    RSTypeRule *next = realloc(g_type_rules, capacity * sizeof(*next));
    if (!next) {
      free(operator_token);
      free(owner);
      return 0;
    }
    g_type_rules = next;
    g_type_rule_capacity = capacity;
  }
  RSTypeRule *rule = &g_type_rules[g_type_rule_count++];
  memset(rule, 0, sizeof(*rule));
  rule->open = strdup("");
  rule->close = strdup("");
  rule->pattern = strdup(pattern);
  rule->target = strdup(type_name);
  rule->operator_token = operator_token;
  rule->owner_file = owner;
  rule->source_line = source_line;
  rule->infix_type = true;
  rule->precedence = precedence;
  if (!rule->open || !rule->close || !rule->pattern || !rule->target) {
    g_type_rule_count--;
    free(rule->open);
    free(rule->close);
    free(rule->pattern);
    free(rule->target);
    free(rule->operator_token);
    free(rule->owner_file);
    memset(rule, 0, sizeof(*rule));
    return 0;
  }
  return 1;
}

static const char *type_syntax_find_infix_operator(const char *start,
                                                   const char *end,
                                                   const char *operator_token,
                                                   size_t *match_count) {
  size_t operator_length = strlen(operator_token);
  int depth = 0;
  const char *found = NULL;
  *match_count = 0;
  for (const char *at = start; at < end; at++) {
    if (*at == '(' || *at == '[' || *at == '{') {
      depth++;
      continue;
    }
    if (*at == ')' || *at == ']' || *at == '}') {
      if (depth > 0)
        depth--;
      continue;
    }
    if (depth == 0 && (size_t)(end - at) >= operator_length &&
        memcmp(at, operator_token, operator_length) == 0) {
      found = at;
      (*match_count)++;
      at += operator_length - 1;
    }
  }
  return found;
}

static const char *type_syntax_find_top_level_arrow(const char *start,
                                                    const char *end,
                                                    size_t *arrow_length) {
  int depth = 0;
  for (const char *at = start; at < end; at++) {
    if (*at == '(' || *at == '[' || *at == '{') {
      depth++;
      continue;
    }
    if (*at == ')' || *at == ']' || *at == '}') {
      if (depth > 0)
        depth--;
      continue;
    }
    if (depth != 0)
      continue;
    if ((size_t)(end - at) >= strlen("→") &&
        memcmp(at, "→", strlen("→")) == 0) {
      *arrow_length = strlen("→");
      return at;
    }
    if (at[0] != '-')
      continue;
    if (at + 1 < end && at[1] == '>') {
      *arrow_length = 2;
      return at;
    }
    for (const char *scan = at + 1;
         scan + 1 < end && !isspace((unsigned char)*scan) && *scan != '(' &&
         *scan != ')' && *scan != '[' && *scan != ']' && *scan != '{' &&
         *scan != '}';
         scan++) {
      if (scan[0] == '-' && scan[1] == '>') {
        *arrow_length = (size_t)(scan + 2 - at);
        return at;
      }
    }
  }
  return NULL;
}

static bool type_syntax_has_top_level_arrow(const char *start,
                                            const char *end) {
  size_t arrow_length = 0;
  return type_syntax_find_top_level_arrow(start, end, &arrow_length) != NULL;
}

static char *type_syntax_expand_fragment(const char *start, const char *end,
                                         bool *changed) {
  while (start < end && isspace((unsigned char)*start))
    start++;
  while (end > start && isspace((unsigned char)end[-1]))
    end--;
  char *source = strndup(start, (size_t)(end - start));
  if (!source)
    return NULL;
  char *expanded = reader_type_syntax_expand(source);
  if (expanded) {
    free(source);
    if (changed)
      *changed = true;
    return expanded;
  }
  if (changed)
    *changed = false;
  return source;
}

static char *type_syntax_expand_arrow(const char *start, const char *end,
                                      const char *arrow_at,
                                      size_t arrow_length) {
  bool left_changed = false;
  bool right_changed = false;
  char *left = type_syntax_expand_fragment(start, arrow_at, &left_changed);
  char *right =
      type_syntax_expand_fragment(arrow_at + arrow_length, end, &right_changed);
  if (!left || !right || (!left_changed && !right_changed)) {
    free(left);
    free(right);
    return NULL;
  }

  size_t size = strlen(left) + arrow_length + strlen(right) + 3;
  char *expanded = malloc(size);
  if (expanded) {
    snprintf(expanded, size, "%s %.*s %s", left, (int)arrow_length, arrow_at,
             right);
  }
  free(left);
  free(right);
  return expanded;
}

static bool type_syntax_outer_parentheses(const char *start, const char *end) {
  if (end - start < 2 || start[0] != '(' || end[-1] != ')')
    return false;
  int depth = 0;
  for (const char *at = start; at < end; at++) {
    if (*at == '(')
      depth++;
    else if (*at == ')') {
      depth--;
      if (depth == 0 && at + 1 != end)
        return false;
    }
  }
  return depth == 0;
}

static bool type_syntax_operand_needs_parentheses(const char *type) {
  size_t length = strlen(type);
  if (type_syntax_outer_parentheses(type, type + length))
    return false;
  for (const char *at = type; *at; at++) {
    if (isspace((unsigned char)*at) || *at == ',')
      return true;
  }
  return false;
}

static char *type_syntax_expand_infix(const RSTypeRule *rule, const char *start,
                                      const char *end,
                                      const char *operator_at) {
  size_t operator_length = strlen(rule->operator_token);
  const char *left_start = start;
  const char *left_end = operator_at;
  const char *right_start = operator_at + operator_length;
  const char *right_end = end;
  while (left_start < left_end && isspace((unsigned char)*left_start))
    left_start++;
  while (left_end > left_start && isspace((unsigned char)left_end[-1]))
    left_end--;
  while (right_start < right_end && isspace((unsigned char)*right_start))
    right_start++;
  while (right_end > right_start && isspace((unsigned char)right_end[-1]))
    right_end--;
  if (left_start == left_end || right_start == right_end)
    return NULL;

  char *left = type_syntax_expand_fragment(left_start, left_end, NULL);
  char *right = type_syntax_expand_fragment(right_start, right_end, NULL);
  if (!left || !right) {
    free(left);
    free(right);
    return NULL;
  }
  bool group_left = type_syntax_operand_needs_parentheses(left);
  bool group_right = type_syntax_operand_needs_parentheses(right);
  size_t size = strlen(rule->target) + strlen(left) + strlen(right) +
                (group_left ? 2 : 0) + (group_right ? 2 : 0) + 4;
  char *expanded = malloc(size);
  if (!expanded) {
    free(left);
    free(right);
    return NULL;
  }
  snprintf(expanded, size, "%s %s%s%s %s%s%s", rule->target,
           group_left ? "(" : "", left, group_left ? ")" : "",
           group_right ? "(" : "", right, group_right ? ")" : "");
  free(left);
  free(right);
  return expanded;
}

static int register_inline_type_operator(const char *line, const char *end,
                                         const char *filename,
                                         int source_line) {
  if (line_indent(line, end) != 0 || (size_t)(end - line) < 5 ||
      memcmp(line, "data ", 5) != 0)
    return 1;
  char *declaration = strndup(line, (size_t)(end - line));
  if (!declaration)
    return 0;
  char type_name[128] = {0};
  char precedence_text[32] = {0};
  char pattern[128] = {0};
  int fields = sscanf(declaration, "data %127s %31s %127s", type_name,
                      precedence_text, pattern);
  bool has_kind_separator = false;
  if (fields == 3) {
    const char *pattern_end = strstr(declaration, pattern);
    const char *at = pattern_end ? pattern_end + strlen(pattern) : NULL;
    int paren_depth = 0;
    int bracket_depth = 0;
    int brace_depth = 0;
    for (; at && *at; at++) {
      if (*at == '(')
        paren_depth++;
      else if (*at == ')' && paren_depth > 0)
        paren_depth--;
      else if (*at == '[')
        bracket_depth++;
      else if (*at == ']' && bracket_depth > 0)
        bracket_depth--;
      else if (*at == '{')
        brace_depth++;
      else if (*at == '}' && brace_depth > 0)
        brace_depth--;
      else if (*at == ':' && at[1] == ':' && paren_depth == 0 &&
               bracket_depth == 0 && brace_depth == 0) {
        has_kind_separator = true;
        break;
      }
    }
  }
  free(declaration);
  if (fields != 3 || !has_kind_separator)
    return 1;
  const char *operator_token = NULL;
  size_t operator_length = 0;
  if (!type_operator_pattern(pattern, &operator_token, &operator_length))
    return 1;
  char *number_end = NULL;
  long precedence = strtol(precedence_text, &number_end, 10);
  if (!precedence_text[0] || !number_end || *number_end || precedence < 0 ||
      precedence > 100)
    return 1;
  return register_type_operator(type_name, (int)precedence, pattern, filename,
                                source_line);
}

static bool type_syntax_wrapper_encloses(const char *start, const char *end,
                                         const char *open, const char *close) {
  size_t open_length = strlen(open);
  size_t close_length = strlen(close);
  char opener = open[open_length - 1];
  char closer = close[0];
  if (!((opener == '(' && closer == ')') || (opener == '[' && closer == ']') ||
        (opener == '{' && closer == '}') || (opener == '<' && closer == '>')))
    return true;

  int depth = 1;
  for (const char *at = start + open_length; at < end - close_length; at++) {
    if (*at == opener) {
      depth++;
    } else if (*at == closer && --depth == 0) {
      return false;
    }
  }
  return depth == 1;
}

char *reader_type_syntax_expand(const char *type_text) {
  if (!type_text)
    return NULL;
  if (current_filename)
    reader_syntax_scope_allow(current_filename);
  const char *start = type_text;
  while (*start && isspace((unsigned char)*start))
    start++;
  const char *end = type_text + strlen(type_text);
  while (end > start && isspace((unsigned char)end[-1]))
    end--;
  if (!type_syntax_has_top_level_arrow(start, end)) {
    const RSTypeRule *selected = NULL;
    const char *selected_at = NULL;
    bool ambiguous = false;
    for (size_t i = 0; i < g_type_rule_count; i++) {
      RSTypeRule *rule = &g_type_rules[i];
      bool active = owner_is_active(rule->owner_file);
      if (!rule->infix_type || !active)
        continue;
      size_t matches = 0;
      const char *operator_at = type_syntax_find_infix_operator(
          start, end, rule->operator_token, &matches);
      if (matches > 1) {
        ambiguous = true;
        break;
      }
      if (matches != 1)
        continue;
      if (!selected || rule->precedence < selected->precedence) {
        selected = rule;
        selected_at = operator_at;
        ambiguous = false;
      } else if (rule->precedence == selected->precedence) {
        ambiguous = true;
      }
    }
    if (ambiguous) {
      reader_syntax_emit(
          MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, current_filename, 1, 1,
          "non-associative inline type operators require explicit "
          "parentheses");
      g_reader_syntax_error = true;
      return NULL;
    }
    if (selected)
      return type_syntax_expand_infix(selected, start, end, selected_at);
  }
  for (size_t i = 0; i < g_type_rule_count; i++) {
    RSTypeRule *rule = &g_type_rules[i];
    if (rule->infix_type)
      continue;
    if (!owner_is_active(rule->owner_file))
      continue;
    size_t open_len = strlen(rule->open);
    size_t close_len = strlen(rule->close);
    if ((size_t)(end - start) <= open_len + close_len ||
        memcmp(start, rule->open, open_len) ||
        memcmp(end - close_len, rule->close, close_len) ||
        !type_syntax_wrapper_encloses(start, end, rule->open, rule->close))
      continue;
    const char *inner = start + open_len;
    const char *inner_end = end - close_len;
    while (inner < inner_end && isspace((unsigned char)*inner))
      inner++;
    while (inner_end > inner && isspace((unsigned char)inner_end[-1]))
      inner_end--;
    if (rule->tuple_pattern) {
      char *tuple_text = strndup(start, (size_t)(end - start));
      char *expanded =
          tuple_text ? type_syntax_expand_tuple_rule(rule, tuple_text) : NULL;
      free(tuple_text);
      if (expanded) {
        char *recursive = type_syntax_expand_nested(expanded);
        if (recursive) {
          free(expanded);
          expanded = recursive;
        }
        return expanded;
      }
      continue;
    }
    if (rule->argument_name) {
      size_t argument_length = strlen(rule->argument_name);
      size_t inner_length = (size_t)(inner_end - inner);
      size_t target_length = strlen(rule->target);
      size_t output_length = target_length - argument_length + inner_length;
      char *expanded = malloc(output_length + 1);
      if (!expanded)
        return NULL;
      char *out = expanded;
      const char *at = rule->target;
      const char *occurrence = NULL;
      while ((occurrence = strstr(at, rule->argument_name)) != NULL) {
        bool left_boundary = occurrence == rule->target ||
                             !type_syntax_identifier_char(occurrence[-1]);
        bool right_boundary =
            !type_syntax_identifier_char(occurrence[argument_length]);
        if (left_boundary && right_boundary)
          break;
        at = occurrence + argument_length;
      }
      if (!occurrence) {
        free(expanded);
        return NULL;
      }
      size_t prefix_length = (size_t)(occurrence - rule->target);
      memcpy(out, rule->target, prefix_length);
      out += prefix_length;
      memcpy(out, inner, inner_length);
      out += inner_length;
      strcpy(out, occurrence + argument_length);
      return expanded;
    }
    size_t size = strlen(rule->target) + 1 + (size_t)(inner_end - inner) + 1;
    char *expanded = malloc(size);
    if (!expanded)
      return NULL;
    snprintf(expanded, size, "%s %.*s", rule->target, (int)(inner_end - inner),
             inner);
    return expanded;
  }

  size_t arrow_length = 0;
  const char *arrow_at =
      type_syntax_find_top_level_arrow(start, end, &arrow_length);
  if (arrow_at) {
    char *expanded =
        type_syntax_expand_arrow(start, end, arrow_at, arrow_length);
    if (expanded)
      return expanded;
  }

  if (type_syntax_outer_parentheses(start, end)) {
    char *tuple_text = strndup(start, (size_t)(end - start));
    char **parts = NULL;
    size_t part_count = 0;
    if (tuple_text &&
        type_syntax_split_tuple(tuple_text, &parts, &part_count)) {
      bool changed = false;
      bool size_valid = true;
      size_t expanded_length = 2;
      for (size_t i = 0; i < part_count; i++) {
        char *expanded_part = reader_type_syntax_expand(parts[i]);
        if (expanded_part) {
          changed = changed || strcmp(expanded_part, parts[i]) != 0;
          free(parts[i]);
          parts[i] = expanded_part;
        }
        size_t part_length = strlen(parts[i]);
        size_t separator_length = i == 0 ? 0 : 2;
        if (part_length > SIZE_MAX - separator_length ||
            expanded_length > SIZE_MAX - separator_length - part_length) {
          size_valid = false;
          break;
        }
        expanded_length += separator_length + part_length;
      }
      char *expanded_tuple = NULL;
      if (changed && size_valid && expanded_length < SIZE_MAX) {
        expanded_tuple = malloc(expanded_length + 1);
        if (expanded_tuple) {
          char *out = expanded_tuple;
          *out++ = '(';
          for (size_t i = 0; i < part_count; i++) {
            if (i) {
              *out++ = ',';
              *out++ = ' ';
            }
            size_t part_length = strlen(parts[i]);
            memcpy(out, parts[i], part_length);
            out += part_length;
          }
          *out++ = ')';
          *out = '\0';
        }
      }
      type_syntax_free_parts(parts, part_count);
      free(tuple_text);
      if (expanded_tuple)
        return expanded_tuple;
    } else {
      type_syntax_free_parts(parts, part_count);
      free(tuple_text);
    }

    bool inner_changed = false;
    char *inner =
        type_syntax_expand_fragment(start + 1, end - 1, &inner_changed);
    if (inner && inner_changed) {
      size_t size = strlen(inner) + 3;
      char *expanded = malloc(size);
      if (expanded)
        snprintf(expanded, size, "(%s)", inner);
      free(inner);
      return expanded;
    }
    free(inner);
  }
  return type_syntax_expand_nested(type_text);
}

int reader_type_syntax_is_active(const char *open, const char *close) {
  if (!open || !close)
    return 0;
  if (current_filename)
    reader_syntax_scope_allow(current_filename);
  for (size_t i = 0; i < g_type_rule_count; i++) {
    RSTypeRule *rule = &g_type_rules[i];
    if (!rule->infix_type && owner_is_active(rule->owner_file) &&
        !strcmp(rule->open, open) && !strcmp(rule->close, close))
      return 1;
  }
  return 0;
}

static int register_term_syntax(const char *pattern, const char *empty_target,
                                const char *elements_target,
                                const char *filter_target, const char *filename,
                                int source_line) {
  const char *hole = strchr(pattern, '_');
  if (!hole || strchr(hole + 1, '_') || hole == pattern || !hole[1])
    return -1;
  if (g_term_rule_count == g_term_rule_capacity) {
    size_t capacity = g_term_rule_capacity ? g_term_rule_capacity * 2 : 8;
    RSTermRule *next = realloc(g_term_rules, capacity * sizeof(*next));
    if (!next)
      return 0;
    g_term_rules = next;
    g_term_rule_capacity = capacity;
  }
  RSTermRule *rule = &g_term_rules[g_term_rule_count++];
  rule->open = strndup(pattern, (size_t)(hole - pattern));
  rule->close = strdup(hole + 1);
  rule->empty_target = strdup(empty_target);
  rule->elements_target = strdup(elements_target);
  rule->filter_target = strdup(filter_target);
  rule->owner_file = owner_key(filename);
  rule->source_line = source_line;
  return rule->open && rule->close && rule->empty_target &&
         rule->elements_target && rule->filter_target && rule->owner_file;
}

int reader_term_syntax_lookup(const char *open, const char *close,
                              const char **empty_target,
                              const char **elements_target,
                              const char **filter_target) {
  if (current_filename)
    reader_syntax_scope_allow(current_filename);
  for (size_t i = 0; i < g_term_rule_count; i++) {
    RSTermRule *rule = &g_term_rules[i];
    if (!owner_is_active(rule->owner_file) || strcmp(rule->open, open) ||
        strcmp(rule->close, close))
      continue;
    if (empty_target)
      *empty_target = rule->empty_target;
    if (elements_target)
      *elements_target = rule->elements_target;
    if (filter_target)
      *filter_target = rule->filter_target;
    return 1;
  }
  return 0;
}

static RSBlockReader *find_block_reader(const char *keyword) {
  RSBlockReader *found = NULL;
  for (size_t i = 0; i < g_block_reader_count; i++) {
    RSBlockReader *candidate = &g_block_readers[i];
    if (strcmp(candidate->keyword, keyword) != 0 ||
        !owner_is_active(candidate->owner_file))
      continue;
    if (found && strcmp(found->owner_file, candidate->owner_file) != 0) {
      reader_syntax_emit(MON_DIAG_AMBIGUOUS_READER_BLOCK,
                         g_scope ? g_scope->owner_file : "<input>", 1, 1,
                         "ambiguous reader-block '%s' imported from %s and %s",
                         keyword, found->owner_file, candidate->owner_file);
      g_block_reader_error = 1;
      g_reader_syntax_error = true;
      return NULL;
    }
    found = candidate;
  }
  return found;
}

static int register_block_reader(const char *pattern, const char *target,
                                 const char *filename, int source_line,
                                 bool raw_source) {
  size_t pattern_length = strlen(pattern);
  if (pattern_length < 2 || pattern[pattern_length - 1] != '_' ||
      strchr(pattern, '_') != pattern + pattern_length - 1) {
    reader_syntax_emit(
        MON_DIAG_INVALID_READER_BLOCK_PATTERN, filename, source_line, 1,
        "invalid reader-block pattern '%s'; expected: KEYWORD_ TARGET",
        pattern);
    g_reader_syntax_error = true;
    return -1;
  }
  char *keyword = strndup(pattern, pattern_length - 1);
  char *owner = owner_key(filename);
  for (size_t i = 0; i < g_block_reader_count; i++) {
    RSBlockReader *prior = &g_block_readers[i];
    if (strcmp(prior->keyword, keyword) != 0 ||
        strcmp(prior->owner_file, owner) != 0)
      continue;
    if (strcmp(prior->target, target) == 0 && prior->raw_source == raw_source) {
      free(keyword);
      free(owner);
      return 1;
    }
    reader_syntax_emit(
        MON_DIAG_CONFLICTING_READER_BLOCK, filename, source_line, 1,
        "conflicting reader-block '%s'; previous declaration: %s:%d", keyword,
        prior->owner_file, prior->source_line);
    g_reader_syntax_error = true;
    free(keyword);
    free(owner);
    return -1;
  }
  if (g_block_reader_count == g_block_reader_capacity) {
    size_t next_capacity =
        g_block_reader_capacity ? g_block_reader_capacity * 2 : 8;
    RSBlockReader *next =
        realloc(g_block_readers, next_capacity * sizeof(*next));
    if (!next) {
      free(keyword);
      free(owner);
      return 0;
    }
    g_block_readers = next;
    g_block_reader_capacity = next_capacity;
  }
  char *target_copy = strdup(target);
  if (!target_copy) {
    free(keyword);
    free(owner);
    return 0;
  }
  RSBlockReader *reader = &g_block_readers[g_block_reader_count++];
  reader->keyword = keyword;
  reader->target = target_copy;
  reader->owner_file = owner;
  reader->source_line = source_line;
  reader->raw_source = raw_source;
  if (reader_debug())
    fprintf(stderr, "[%s] %s -> %s\n",
            raw_source ? "reader-raw-block" : "reader-block", keyword, target);
  return 1;
}

static int reader_debug(void) {
  if (g_diagnostic_policy.format == MON_DIAGNOSTIC_FORMAT_JSON)
    return 0;
  const char *value = getenv("MONAD_READER_DEBUG");
  return value && value[0] && strcmp(value, "0") != 0;
}

typedef struct {
  const char *cursor;
  const char *end;
  RSReader *reader;
  const char *filename;
  int line;
  char error[256];
} RSParser;

static char *slice_dup(const char *start, const char *end) {
  size_t n = (size_t)(end - start);
  char *s = malloc(n + 1);
  if (!s)
    return NULL;
  memcpy(s, start, n);
  s[n] = '\0';
  return s;
}

static void skip_space(RSParser *p) {
  while (p->cursor < p->end && (*p->cursor == ' ' || *p->cursor == '\t'))
    p->cursor++;
}

static RSReader *find_reader(const char *type) {
  RSReader *found = NULL;
  for (size_t i = 0; i < g_reader_count; i++) {
    RSReader *candidate = &g_readers[i];
    if (strcmp(candidate->type, type) != 0 ||
        !owner_is_active(candidate->owner_file))
      continue;
    if (found && strcmp(found->owner_file, candidate->owner_file) != 0) {
      reader_syntax_emit(MON_DIAG_AMBIGUOUS_READER_SYNTAX,
                         g_scope ? g_scope->owner_file : "<input>", 1, 1,
                         "ambiguous reader-syntax %s imported from %s and %s",
                         type, found->owner_file, candidate->owner_file);
      g_reader_syntax_error = true;
      return NULL;
    }
    found = candidate;
  }
  return found;
}

static RSReader *ensure_reader(const char *type, const char *owner_file) {
  char *key = owner_key(owner_file);
  for (size_t i = 0; i < g_reader_count; i++) {
    if (strcmp(g_readers[i].type, type) == 0 &&
        strcmp(g_readers[i].owner_file, key) == 0) {
      free(key);
      return &g_readers[i];
    }
  }
  if (g_reader_count == g_reader_capacity) {
    size_t next_capacity = g_reader_capacity ? g_reader_capacity * 2 : 8;
    RSReader *next = realloc(g_readers, next_capacity * sizeof(*next));
    if (!next)
      return NULL;
    g_readers = next;
    g_reader_capacity = next_capacity;
  }
  RSReader *r = &g_readers[g_reader_count++];
  memset(r, 0, sizeof(*r));
  r->type = strdup(type);
  r->owner_file = key;
  if (!r->type || !r->owner_file) {
    free(r->type);
    free(r->owner_file);
    g_reader_count--;
    return NULL;
  }
  return r;
}

int reader_prefix_syntax_lookup(const char *reader_type, const char *text,
                                const char **target, size_t *token_length) {
  if (!reader_type || !text)
    return 0;
  if (current_filename)
    reader_syntax_scope_allow(current_filename);
  RSReader *reader = find_reader(reader_type);
  if (!reader)
    return 0;

  RSRule *found = NULL;
  size_t found_length = 0;
  for (size_t i = 0; i < reader->rule_count; i++) {
    RSRule *rule = &reader->rules[i];
    size_t length = strlen(rule->token);
    if (rule->kind != RS_PREFIX || length <= found_length ||
        strncmp(text, rule->token, length) != 0)
      continue;
    bool ends_as_identifier = isalnum((unsigned char)rule->token[length - 1]) ||
                              rule->token[length - 1] == '_';
    bool continues_identifier =
        strlen(text) > length &&
        (isalnum((unsigned char)text[length]) || text[length] == '_');
    if (ends_as_identifier && continues_identifier)
      continue;
    found = rule;
    found_length = length;
  }
  if (!found)
    return 0;
  if (target)
    *target = found->target;
  if (token_length)
    *token_length = found_length;
  return 1;
}

int reader_tuple_syntax_lookup(const char *reader_type, size_t arity,
                               const char **target) {
  if (!reader_type)
    return 0;
  if (current_filename)
    reader_syntax_scope_allow(current_filename);
  RSReader *reader = find_reader(reader_type);
  if (!reader)
    return 0;
  RSRule *found = NULL;
  for (size_t i = 0; i < reader->rule_count; i++) {
    RSRule *rule = &reader->rules[i];
    if (rule->kind != RS_TUPLE)
      continue;
    char **captures = NULL;
    size_t capture_count = 0;
    bool variadic = false;
    if (!type_syntax_parse_tuple_pattern(rule->token, &captures, &capture_count,
                                         &variadic))
      continue;
    size_t fixed_count = capture_count - (variadic ? 1 : 0);
    bool matches = variadic ? arity >= fixed_count + 1 : arity == fixed_count;
    type_syntax_free_parts(captures, capture_count);
    if (!matches)
      continue;
    if (found)
      return -1;
    found = rule;
  }
  if (!found)
    return 0;
  if (target)
    *target = found->target;
  return 1;
}

static RSRule *match_rule(RSParser *p, RSRuleKind kind) {
  RSRule *best = NULL;
  size_t best_len = 0;
  for (size_t i = 0; i < p->reader->rule_count; i++) {
    RSRule *r = &p->reader->rules[i];
    size_t n = strlen(r->token);
    int ends_as_identifier = n && (isalnum((unsigned char)r->token[n - 1]) ||
                                   r->token[n - 1] == '_');
    int continues_identifier =
        (size_t)(p->end - p->cursor) > n &&
        (isalnum((unsigned char)p->cursor[n]) || p->cursor[n] == '_');
    if (r->kind == kind && n > best_len && (size_t)(p->end - p->cursor) >= n &&
        memcmp(p->cursor, r->token, n) == 0 &&
        !(ends_as_identifier && continues_identifier)) {
      best = r;
      best_len = n;
    }
  }
  return best;
}

static void trim_text(const char **start, const char **end);

static const char *find_top_level_text(const char *start, const char *end,
                                       const char *text) {
  size_t length = strlen(text);
  if (!length)
    return NULL;

  int paren_depth = 0;
  int bracket_depth = 0;
  int brace_depth = 0;
  int in_string = 0;
  int escaped = 0;
  for (const char *cursor = start; cursor < end; cursor++) {
    if (in_string) {
      if (escaped)
        escaped = 0;
      else if (*cursor == '\\')
        escaped = 1;
      else if (*cursor == '"')
        in_string = 0;
      continue;
    }
    if (*cursor == '"') {
      in_string = 1;
      continue;
    }
    if (!paren_depth && !bracket_depth && !brace_depth &&
        (size_t)(end - cursor) >= length && memcmp(cursor, text, length) == 0)
      return cursor;

    switch (*cursor) {
    case '(':
      paren_depth++;
      break;
    case ')':
      if (paren_depth > 0)
        paren_depth--;
      break;
    case '[':
      bracket_depth++;
      break;
    case ']':
      if (bracket_depth > 0)
        bracket_depth--;
      break;
    case '{':
      brace_depth++;
      break;
    case '}':
      if (brace_depth > 0)
        brace_depth--;
      break;
    }
  }
  return NULL;
}

static char *parse_mixfix_primary(RSParser *p, RSRule *rule) {
  const char *content = p->cursor + strlen(rule->token);
  const char *close = find_top_level_text(content, p->end, rule->delimiter);
  if (!close) {
    snprintf(p->error, sizeof(p->error),
             "mixfix reader '%s' requires closing '%s'", rule->token,
             rule->delimiter);
    return NULL;
  }

  size_t capture_count = rule->mixfix_separator_count + 1;
  char **captures = calloc(capture_count, sizeof(*captures));
  if (!captures) {
    snprintf(p->error, sizeof(p->error),
             "unable to expand mixfix reader expression");
    return NULL;
  }

  const char *segment = content;
  for (size_t i = 0; i < rule->mixfix_separator_count; i++) {
    const char *separator =
        find_top_level_text(segment, close, rule->mixfix_separators[i]);
    if (!separator) {
      snprintf(p->error, sizeof(p->error),
               "mixfix reader '%s' requires separator '%s'", rule->token,
               rule->mixfix_separators[i]);
      goto fail;
    }
    const char *capture_start = segment;
    const char *capture_end = separator;
    trim_text(&capture_start, &capture_end);
    if (capture_start == capture_end) {
      snprintf(p->error, sizeof(p->error),
               "mixfix reader arguments cannot be empty");
      goto fail;
    }
    captures[i] = slice_dup(capture_start, capture_end);
    if (!captures[i]) {
      snprintf(p->error, sizeof(p->error),
               "unable to expand mixfix reader expression");
      goto fail;
    }
    segment = separator + strlen(rule->mixfix_separators[i]);
  }

  {
    const char *capture_start = segment;
    const char *capture_end = close;
    trim_text(&capture_start, &capture_end);
    if (capture_start == capture_end) {
      snprintf(p->error, sizeof(p->error),
               "mixfix reader arguments cannot be empty");
      goto fail;
    }
    captures[capture_count - 1] = slice_dup(capture_start, capture_end);
    if (!captures[capture_count - 1]) {
      snprintf(p->error, sizeof(p->error),
               "unable to expand mixfix reader expression");
      goto fail;
    }
  }

  size_t output_size = strlen(rule->target) + 3;
  for (size_t i = 0; i < capture_count; i++)
    output_size += strlen(captures[i]) + 3;
  char *output = malloc(output_size);
  if (!output) {
    snprintf(p->error, sizeof(p->error),
             "unable to expand mixfix reader expression");
    goto fail;
  }
  size_t used = (size_t)snprintf(output, output_size, "(%s", rule->target);
  for (size_t i = 0; i < capture_count; i++)
    used += (size_t)snprintf(output + used, output_size - used, " (%s)",
                             captures[i]);
  snprintf(output + used, output_size - used, ")");
  p->cursor = close + strlen(rule->delimiter);
  for (size_t i = 0; i < capture_count; i++)
    free(captures[i]);
  free(captures);
  return output;

fail:
  for (size_t i = 0; i < capture_count; i++)
    free(captures[i]);
  free(captures);
  return NULL;
}

static int canonical_target_call(RSReader *reader, const char *start,
                                 const char *end) {
  while (start < end && isspace((unsigned char)*start))
    start++;
  if (start >= end || *start != '(')
    return 0;
  start++;
  while (start < end && isspace((unsigned char)*start))
    start++;
  const char *head = start;
  while (start < end && !isspace((unsigned char)*start) && *start != ')')
    start++;
  size_t head_length = (size_t)(start - head);
  if (!head_length)
    return 0;
  for (size_t i = 0; i < reader->rule_count; i++) {
    const char *target = reader->rules[i].target;
    if (strlen(target) == head_length && memcmp(target, head, head_length) == 0)
      return 1;
  }
  return 0;
}

static char *parse_expression(RSParser *p, int minimum_precedence);

static const char *find_text(const char *start, const char *end,
                             const char *text) {
  size_t length = strlen(text);
  size_t remaining = (size_t)(end - start);
  if (!length || length > remaining)
    return NULL;
  for (const char *cursor = start; (size_t)(end - cursor) >= length; cursor++) {
    if (memcmp(cursor, text, length) == 0)
      return cursor;
  }
  return NULL;
}

static void trim_text(const char **start, const char **end) {
  while (*start < *end && isspace((unsigned char)**start))
    (*start)++;
  while (*end > *start && isspace((unsigned char)(*end)[-1]))
    (*end)--;
}

static char *parse_reader_slice(RSParser *p, const char *start,
                                const char *end) {
  trim_text(&start, &end);
  if (start == end) {
    snprintf(p->error, sizeof(p->error),
             "indexed reader arguments cannot be empty");
    return NULL;
  }
  RSParser inner = *p;
  inner.cursor = start;
  inner.end = end;
  inner.error[0] = '\0';
  char *expression = parse_expression(&inner, 0);
  skip_space(&inner);
  if (!expression || inner.cursor != inner.end) {
    if (inner.error[0])
      snprintf(p->error, sizeof(p->error), "%s", inner.error);
    else
      snprintf(p->error, sizeof(p->error),
               "unexpected trailing input in indexed reader argument");
    free(expression);
    return NULL;
  }
  return expression;
}

static const char *reader_syntax_group_end(const RSParser *p) {
  if (!p || p->cursor >= p->end || *p->cursor != '(')
    return NULL;
  int depth = 0;
  bool in_string = false;
  bool in_char = false;
  bool escaped = false;
  for (const char *cursor = p->cursor; cursor < p->end; cursor++) {
    if (in_string || in_char) {
      if (escaped)
        escaped = false;
      else if (*cursor == '\\')
        escaped = true;
      else if ((in_string && *cursor == '"') || (in_char && *cursor == '\''))
        in_string = in_char = false;
      continue;
    }
    if (*cursor == '"') {
      in_string = true;
      continue;
    }
    if (*cursor == '\'') {
      in_char = true;
      continue;
    }
    if (*cursor == '(')
      depth++;
    else if (*cursor == ')' && --depth == 0)
      return cursor;
  }
  return NULL;
}

static bool reader_tuple_rule_matches(const RSRule *rule,
                                      const char *tuple_text,
                                      size_t component_count) {
  char **captures = NULL;
  size_t capture_count = 0;
  bool variadic = false;
  if (!type_syntax_parse_tuple_pattern(rule->token, &captures, &capture_count,
                                       &variadic))
    return false;
  size_t fixed_count = capture_count - (variadic ? 1 : 0);
  bool matches = variadic ? component_count >= fixed_count + 1
                          : component_count == fixed_count;
  (void)tuple_text;
  type_syntax_free_parts(captures, capture_count);
  return matches;
}

static char *reader_tuple_right_fold(RSParser *p, char **expressions,
                                     size_t count) {
  const char *pair_target = NULL;
  for (size_t i = 0; i < p->reader->rule_count; i++) {
    RSRule *rule = &p->reader->rules[i];
    if (rule->kind != RS_TUPLE || strcmp(rule->target, "tuple-right-fold") == 0)
      continue;
    char **captures = NULL;
    size_t capture_count = 0;
    bool variadic = false;
    bool is_binary = type_syntax_parse_tuple_pattern(
                         rule->token, &captures, &capture_count, &variadic) &&
                     capture_count == 2 && !variadic;
    type_syntax_free_parts(captures, capture_count);
    if (is_binary) {
      pair_target = rule->target;
      break;
    }
  }
  if (!pair_target) {
    snprintf(p->error, sizeof(p->error),
             "tuple-right-fold requires a binary tuple rule");
    return NULL;
  }
  char *folded = strdup(expressions[count - 1]);
  if (!folded)
    return NULL;
  for (size_t i = count - 1; i > 0; i--) {
    size_t size =
        strlen(pair_target) + strlen(expressions[i - 1]) + strlen(folded) + 7;
    char *next = malloc(size);
    if (!next) {
      free(folded);
      return NULL;
    }
    snprintf(next, size, "(%s %s %s)", pair_target, expressions[i - 1], folded);
    free(folded);
    folded = next;
  }
  return folded;
}

static char *parse_tuple_reader_primary(RSParser *p, int *matched) {
  *matched = 0;
  const char *close = reader_syntax_group_end(p);
  if (!close)
    return NULL;
  char *tuple_text = strndup(p->cursor, (size_t)(close - p->cursor + 1));
  char **parts = NULL;
  size_t part_count = 0;
  if (!tuple_text ||
      !type_syntax_split_tuple(tuple_text, &parts, &part_count)) {
    free(tuple_text);
    return NULL;
  }

  RSRule *selected = NULL;
  for (size_t i = 0; i < p->reader->rule_count; i++) {
    RSRule *rule = &p->reader->rules[i];
    if (rule->kind != RS_TUPLE ||
        !reader_tuple_rule_matches(rule, tuple_text, part_count))
      continue;
    if (selected) {
      *matched = 1;
      snprintf(p->error, sizeof(p->error),
               "ambiguous tuple reader rules for this arity");
      type_syntax_free_parts(parts, part_count);
      free(tuple_text);
      return NULL;
    }
    selected = rule;
  }
  if (!selected) {
    type_syntax_free_parts(parts, part_count);
    free(tuple_text);
    return NULL;
  }

  *matched = 1;
  char **expressions = calloc(part_count, sizeof(*expressions));
  if (!expressions) {
    snprintf(p->error, sizeof(p->error),
             "unable to allocate tuple reader components");
    type_syntax_free_parts(parts, part_count);
    free(tuple_text);
    return NULL;
  }
  for (size_t i = 0; i < part_count; i++) {
    expressions[i] =
        parse_reader_slice(p, parts[i], parts[i] + strlen(parts[i]));
    if (!expressions[i]) {
      for (size_t j = 0; j < i; j++)
        free(expressions[j]);
      free(expressions);
      type_syntax_free_parts(parts, part_count);
      free(tuple_text);
      return NULL;
    }
  }

  char *expanded = NULL;
  if (strcmp(selected->target, "tuple-right-fold") == 0)
    expanded = reader_tuple_right_fold(p, expressions, part_count);
  else {
    size_t size = strlen(selected->target) + 3;
    for (size_t i = 0; i < part_count; i++)
      size += strlen(expressions[i]) + 1;
    expanded = malloc(size);
    if (expanded) {
      char *out = expanded;
      *out++ = '(';
      size_t target_length = strlen(selected->target);
      memcpy(out, selected->target, target_length);
      out += target_length;
      for (size_t i = 0; i < part_count; i++) {
        *out++ = ' ';
        size_t expression_length = strlen(expressions[i]);
        memcpy(out, expressions[i], expression_length);
        out += expression_length;
      }
      *out++ = ')';
      *out = '\0';
    }
  }
  if (!expanded && !p->error[0])
    snprintf(p->error, sizeof(p->error), "unable to expand tuple reader form");
  for (size_t i = 0; i < part_count; i++)
    free(expressions[i]);
  free(expressions);
  type_syntax_free_parts(parts, part_count);
  free(tuple_text);
  if (expanded)
    p->cursor = close + 1;
  return expanded;
}

static char *parse_indexed_primary(RSParser *p, RSRule *rule, int *matched) {
  *matched = 0;
  const char *content = p->cursor + strlen(rule->token);
  const char *outer_close = find_text(content, p->end, rule->delimiter);
  if (!outer_close) {
    *matched = 1;
    snprintf(p->error, sizeof(p->error),
             "indexed reader '%s' requires closing '%s'", rule->token,
             rule->delimiter);
    return NULL;
  }

  const char *bracket = memchr(content, '[', (size_t)(outer_close - content));
  if (!bracket)
    return NULL;
  *matched = 1;

  const char *matrix_start = content;
  const char *matrix_end = bracket;
  trim_text(&matrix_start, &matrix_end);
  if (matrix_start == matrix_end) {
    snprintf(p->error, sizeof(p->error),
             "indexed reader requires a value before '['");
    return NULL;
  }

  const char *comma = NULL;
  const char *closing_bracket = NULL;
  int bracket_depth = 1;
  int parenthesis_depth = 0;
  for (const char *cursor = bracket + 1; cursor < outer_close; cursor++) {
    if (*cursor == '(') {
      parenthesis_depth++;
    } else if (*cursor == ')') {
      if (parenthesis_depth > 0)
        parenthesis_depth--;
    } else if (*cursor == '[') {
      bracket_depth++;
    } else if (*cursor == ']') {
      bracket_depth--;
      if (bracket_depth == 0) {
        closing_bracket = cursor;
        break;
      }
    } else if (*cursor == ',' && bracket_depth == 1 && parenthesis_depth == 0) {
      if (comma) {
        snprintf(p->error, sizeof(p->error),
                 "indexed reader accepts exactly two indices");
        return NULL;
      }
      comma = cursor;
    }
  }
  if (!comma || !closing_bracket || comma >= closing_bracket) {
    snprintf(p->error, sizeof(p->error),
             "indexed reader requires two comma-separated indices");
    return NULL;
  }
  const char *after_bracket = closing_bracket + 1;
  while (after_bracket < outer_close && isspace((unsigned char)*after_bracket))
    after_bracket++;
  if (after_bracket != outer_close) {
    snprintf(p->error, sizeof(p->error),
             "unexpected input after indexed reader indices");
    return NULL;
  }

  char *matrix = parse_reader_slice(p, matrix_start, matrix_end);
  char *row = matrix ? parse_reader_slice(p, bracket + 1, comma) : NULL;
  char *column = row ? parse_reader_slice(p, comma + 1, closing_bracket) : NULL;
  if (!matrix || !row || !column) {
    free(matrix);
    free(row);
    free(column);
    return NULL;
  }

  size_t output_size =
      strlen(rule->target) + strlen(matrix) + strlen(row) + strlen(column) + 6;
  char *output = malloc(output_size);
  if (!output) {
    free(matrix);
    free(row);
    free(column);
    snprintf(p->error, sizeof(p->error),
             "unable to expand indexed reader expression");
    return NULL;
  }
  snprintf(output, output_size, "(%s %s %s %s)", rule->target, matrix, row,
           column);
  p->cursor = outer_close + strlen(rule->delimiter);
  free(matrix);
  free(row);
  free(column);
  return output;
}

static char *parse_primary(RSParser *p) {
  skip_space(p);
  if (p->cursor >= p->end) {
    snprintf(p->error, sizeof(p->error), "expected an expression");
    return NULL;
  }

  RSRule *indexed = match_rule(p, RS_INDEXED);
  if (indexed) {
    int matched = 0;
    char *expression = parse_indexed_primary(p, indexed, &matched);
    if (matched)
      return expression;
  }

  RSRule *mixfix = match_rule(p, RS_MIXFIX);
  if (mixfix)
    return parse_mixfix_primary(p, mixfix);

  RSRule *circumfix = match_rule(p, RS_CIRCUMFIX);
  if (circumfix) {
    p->cursor += strlen(circumfix->token);
    const char *close = strstr(p->cursor, circumfix->delimiter);
    if (!close || close > p->end) {
      snprintf(p->error, sizeof(p->error),
               "circumfix '%s' requires closing '%s'", circumfix->token,
               circumfix->delimiter);
      return NULL;
    }
    RSParser inner = *p;
    inner.end = close;
    char *operand = parse_expression(&inner, 0);
    skip_space(&inner);
    if (!operand || inner.cursor != inner.end) {
      free(operand);
      snprintf(p->error, sizeof(p->error), "%s",
               inner.error[0]
                   ? inner.error
                   : "unexpected trailing input in circumfix expression");
      return NULL;
    }
    p->cursor = close + strlen(circumfix->delimiter);
    size_t size = strlen(circumfix->target) + strlen(operand) + 4;
    char *out = malloc(size);
    snprintf(out, size, "(%s %s)", circumfix->target, operand);
    free(operand);
    return out;
  }

  RSRule *binder = match_rule(p, RS_BINDER);
  if (binder) {
    p->cursor += strlen(binder->token);
    const char *name_start = p->cursor;
    while (p->cursor < p->end &&
           (isalnum((unsigned char)*p->cursor) || *p->cursor == '_'))
      p->cursor++;
    const char *delimiter = binder->delimiter ? binder->delimiter : ".";
    size_t delimiter_length = strlen(delimiter);
    if (p->cursor == name_start ||
        (size_t)(p->end - p->cursor) < delimiter_length ||
        memcmp(p->cursor, delimiter, delimiter_length) != 0) {
      snprintf(p->error, sizeof(p->error),
               "binder '%s' requires a name followed by '%s'", binder->token,
               delimiter);
      return NULL;
    }
    char *name = slice_dup(name_start, p->cursor);
    p->cursor += delimiter_length;
    char *body = parse_expression(p, binder->precedence);
    if (!body) {
      free(name);
      return NULL;
    }
    size_t size = strlen(binder->target) + strlen(name) + strlen(body) + 8;
    char *out = malloc(size);
    snprintf(out, size, "(%s \"%s\" %s)", binder->target, name, body);
    free(name);
    free(body);
    return out;
  }

  RSRule *prefix = match_rule(p, RS_PREFIX);
  if (prefix) {
    if (reader_debug())
      fprintf(stderr, "[reader-syntax] prefix %s -> %s\n", prefix->token,
              prefix->target);
    p->cursor += strlen(prefix->token);
    char *operand = parse_primary(p);
    if (!operand)
      return NULL;
    size_t size = strlen(prefix->target) + strlen(operand) + 4;
    char *out = malloc(size);
    snprintf(out, size, "(%s %s)", prefix->target, operand);
    free(operand);
    return out;
  }

  if (*p->cursor == '(') {
    int tuple_matched = 0;
    char *tuple = parse_tuple_reader_primary(p, &tuple_matched);
    if (tuple_matched)
      return tuple;
    p->cursor++;
    char *inside = parse_expression(p, 0);
    skip_space(p);
    if (!inside || p->cursor >= p->end || *p->cursor != ')') {
      free(inside);
      snprintf(p->error, sizeof(p->error), "unclosed parenthesized expression");
      return NULL;
    }
    p->cursor++;
    return inside;
  }

  const char *start = p->cursor;
  while (p->cursor < p->end && !isspace((unsigned char)*p->cursor) &&
         *p->cursor != '(' && *p->cursor != ')') {
    int is_operator = 0;
    for (size_t i = 0; i < p->reader->rule_count; i++) {
      RSRule *r = &p->reader->rules[i];
      size_t n = strlen(r->token);
      if ((r->kind == RS_PREFIX || r->kind == RS_POSTFIX ||
           r->kind == RS_INFIX || r->kind == RS_BINDER ||
           r->kind == RS_CIRCUMFIX || r->kind == RS_MIXFIX) &&
          p->cursor > start && (size_t)(p->end - p->cursor) >= n &&
          memcmp(p->cursor, r->token, n) == 0) {
        is_operator = 1;
        break;
      }
    }
    if (is_operator)
      break;
    p->cursor++;
  }
  if (p->cursor == start) {
    snprintf(p->error, sizeof(p->error), "unexpected token near '%.*s'", 12,
             p->cursor);
    return NULL;
  }
  return slice_dup(start, p->cursor);
}

static char *parse_expression(RSParser *p, int minimum_precedence) {
  char *left = parse_primary(p);
  if (!left)
    return NULL;
  for (;;) {
    skip_space(p);
    RSRule *postfix = match_rule(p, RS_POSTFIX);
    if (postfix) {
      p->cursor += strlen(postfix->token);
      size_t size = strlen(postfix->target) + strlen(left) + 4;
      char *combined = malloc(size);
      snprintf(combined, size, "(%s %s)", postfix->target, left);
      free(left);
      left = combined;
      continue;
    }
    RSRule *op = match_rule(p, RS_INFIX);
    if (!op || op->precedence < minimum_precedence)
      break;
    p->cursor += strlen(op->token);
    int next_min = op->right_associative ? op->precedence : op->precedence + 1;
    char *right = parse_expression(p, next_min);
    if (!right) {
      free(left);
      return NULL;
    }
    size_t size = strlen(op->target) + strlen(left) + strlen(right) + 5;
    char *combined = malloc(size);
    snprintf(combined, size, "(%s %s %s)", op->target, left, right);
    free(left);
    free(right);
    left = combined;
  }
  return left;
}

static int line_indent(const char *start, const char *end) {
  int n = 0;
  while (start < end && (*start == ' ' || *start == '\t')) {
    n += *start++ == '\t' ? 8 : 1;
  }
  return n;
}

static const char *rule_kind_name(RSRuleKind kind) {
  switch (kind) {
  case RS_BINDER:
    return "binder";
  case RS_CIRCUMFIX:
    return "circumfix";
  case RS_MIXFIX:
    return "mixfix";
  case RS_INDEXED:
    return "indexed";
  case RS_PREFIX:
    return "prefix";
  case RS_POSTFIX:
    return "postfix";
  case RS_INFIX:
    return "infix";
  case RS_TUPLE:
    return "tuple";
  }
  return "reader";
}

static int optional_text_equal(const char *left, const char *right) {
  if (!left || !right)
    return left == right;
  return strcmp(left, right) == 0;
}

static int mixfix_separators_equal(const RSRule *left, const RSRule *right) {
  if (left->mixfix_separator_count != right->mixfix_separator_count)
    return 0;
  for (size_t i = 0; i < left->mixfix_separator_count; i++) {
    if (strcmp(left->mixfix_separators[i], right->mixfix_separators[i]) != 0)
      return 0;
  }
  return 1;
}

static int reader_identifier(const char *start, const char *end) {
  if (start >= end || !(isalpha((unsigned char)*start) || *start == '_'))
    return 0;
  for (const char *cursor = start + 1; cursor < end; cursor++) {
    if (!(isalnum((unsigned char)*cursor) || *cursor == '_'))
      return 0;
  }
  return 1;
}

static int indexed_access_pattern(const char *pattern, char **open,
                                  char **close) {
  size_t length = strlen(pattern);
  if (length < 8 || pattern[0] != '|' || pattern[length - 1] != '|')
    return 0;

  const char *content = pattern + 1;
  const char *content_end = pattern + length - 1;
  const char *bracket = memchr(content, '[', (size_t)(content_end - content));
  if (!bracket || content_end <= bracket + 1 || content_end[-1] != ']')
    return 0;
  const char *comma =
      memchr(bracket + 1, ',', (size_t)(content_end - bracket - 2));
  if (!comma)
    return 0;
  const char *closing_bracket = content_end - 1;
  if (memchr(comma + 1, ',', (size_t)(closing_bracket - comma - 1)))
    return 0;
  if (!reader_identifier(content, bracket) ||
      !reader_identifier(bracket + 1, comma) ||
      !reader_identifier(comma + 1, closing_bracket))
    return 0;

  *open = strdup("|");
  *close = strdup("|");
  return *open && *close;
}

static int mixfix_template_separators(char **words, size_t pattern_word_count,
                                      char ***separators,
                                      size_t *separator_count) {
  if (pattern_word_count < 3 || pattern_word_count % 2 == 0)
    return 0;
  size_t first_length = strlen(words[0]);
  size_t last_length = strlen(words[pattern_word_count - 1]);
  if (first_length < 2 || words[0][0] != '|' || last_length < 2 ||
      words[pattern_word_count - 1][last_length - 1] != '|')
    return 0;
  if (first_length == 1 || last_length == 1)
    return 0;
  for (size_t i = 1; i < pattern_word_count - 1; i++) {
    if (!words[i][0])
      return 0;
  }

  size_t count = (pattern_word_count - 1) / 2;
  char **parts = calloc(count, sizeof(*parts));
  if (!parts)
    return -1;
  for (size_t i = 0; i < count; i++) {
    parts[i] = strdup(words[i * 2 + 1]);
    if (!parts[i]) {
      for (size_t j = 0; j < i; j++)
        free(parts[j]);
      free(parts);
      return -1;
    }
  }
  *separators = parts;
  *separator_count = count;
  return 1;
}

static int parse_declaration_line(RSReader *reader, const char *start,
                                  const char *end, const char *filename,
                                  int line_number) {
  char *line = slice_dup(start, end);
  char *original = strdup(line);
  char *words[32] = {0};
  size_t word_count = 0;
  int too_many_words = 0;
  char *save = NULL;
  /* Source files checked out with CRLF retain the carriage return because
   * declaration slices end at '\n'.  Treat it as horizontal whitespace so
   * the final precedence/associativity word has identical semantics on
   * every host. */
  for (char *word = strtok_r(line, " \t\r", &save); word;
       word = strtok_r(NULL, " \t\r", &save)) {
    if (word_count == sizeof(words) / sizeof(words[0])) {
      too_many_words = 1;
      break;
    }
    words[word_count++] = word;
  }

  RSRuleKind parsed_kind = RS_PREFIX;
  char *surface = NULL;
  char *delimiter = NULL;
  char **mixfix_separators = NULL;
  size_t mixfix_separator_count = 0;
  const char *target = NULL;
  const char *assoc = "left";
  int precedence = 0;
  int valid = 0;

  if (!too_many_words && word_count >= 4) {
    int mixfix_result = mixfix_template_separators(
        words, word_count - 1, &mixfix_separators, &mixfix_separator_count);
    if (mixfix_result < 0) {
      free(line);
      free(original);
      return 0;
    }
    if (mixfix_result > 0) {
      parsed_kind = RS_MIXFIX;
      surface = strdup("|");
      delimiter = strdup("|");
      target = words[word_count - 1];
      valid = surface && delimiter;
    }
  }

  if (!valid && !too_many_words && word_count >= 2) {
    const char *pattern = words[0];
    size_t pattern_length = strlen(pattern);
    const char *first_hole = strchr(pattern, '_');
    const char *second_hole = first_hole ? strchr(first_hole + 1, '_') : NULL;
    const char *third_hole = second_hole ? strchr(second_hole + 1, '_') : NULL;
    const char *value_hole = strchr(pattern, '$');
    target = words[1];

    /* '$' is the explicit expression placeholder.  In particular,
     * OPEN$CLOSE is circumfix notation; '_' remains reserved for the
     * operator-spacing roles used by prefix/postfix/infix declarations. */
    if (word_count == 2 && pattern_length >= 5 && pattern[0] == '|' &&
        pattern[1] == '(' && pattern[pattern_length - 2] == ')' &&
        pattern[pattern_length - 1] == '|') {
      surface = strndup(pattern + 1, pattern_length - 2);
      char **captures = NULL;
      size_t capture_count = 0;
      bool variadic = false;
      valid = surface && type_syntax_parse_tuple_pattern(
                             surface, &captures, &capture_count, &variadic);
      type_syntax_free_parts(captures, capture_count);
      (void)variadic;
      if (valid)
        parsed_kind = RS_TUPLE;
    } else if (word_count == 2 &&
               indexed_access_pattern(pattern, &surface, &delimiter)) {
      parsed_kind = RS_INDEXED;
      valid = 1;
    } else if (value_hole && !strchr(value_hole + 1, '$') && !first_hole &&
               word_count == 2 && value_hole != pattern &&
               value_hole != pattern + pattern_length - 1) {
      parsed_kind = RS_CIRCUMFIX;
      surface = strndup(pattern, (size_t)(value_hole - pattern));
      delimiter = strdup(value_hole + 1);
      valid = surface && surface[0] && delimiter && delimiter[0];
    } else if (!value_hole && first_hole && !third_hole) {
      if (!second_hole && word_count == 2 &&
          first_hole == pattern + pattern_length - 1 && first_hole != pattern) {
        parsed_kind = RS_PREFIX;
        surface = strndup(pattern, (size_t)(first_hole - pattern));
        valid = surface && surface[0];
      } else if (!second_hole && word_count == 2 && first_hole == pattern &&
                 pattern_length > 1) {
        parsed_kind = RS_POSTFIX;
        surface = strdup(pattern + 1);
        valid = surface && surface[0];
      } else if (second_hole && first_hole == pattern &&
                 second_hole == pattern + pattern_length - 1 &&
                 word_count == 4) {
        char *power_end = NULL;
        long power = strtol(words[2], &power_end, 10);
        if (power_end && !*power_end && power >= 0 && power <= 2147483647L &&
            (strcmp(words[3], "left") == 0 || strcmp(words[3], "right") == 0)) {
          parsed_kind = RS_INFIX;
          surface =
              strndup(first_hole + 1, (size_t)(second_hole - first_hole - 1));
          precedence = (int)power;
          assoc = words[3];
          valid = surface && surface[0];
        }
      } else if (second_hole && first_hole != pattern &&
                 second_hole == pattern + pattern_length - 1 &&
                 word_count == 3) {
        char *power_end = NULL;
        long power = strtol(words[2], &power_end, 10);
        if (power_end && !*power_end && power >= 0 && power <= 2147483647L) {
          parsed_kind = RS_BINDER;
          surface = strndup(pattern, (size_t)(first_hole - pattern));
          delimiter =
              strndup(first_hole + 1, (size_t)(second_hole - first_hole - 1));
          precedence = (int)power;
          valid = surface && surface[0] && delimiter && delimiter[0];
        }
      }
    } else if (!first_hole) {
      /* Backward-compatible spelling for existing source during migration. */
      if (word_count == 3 && strcmp(words[0], "prefix") == 0) {
        parsed_kind = RS_PREFIX;
        surface = strdup(words[1]);
        target = words[2];
        valid = 1;
      } else if (word_count == 4 && strcmp(words[0], "binder") == 0) {
        char *power_end = NULL;
        long power = strtol(words[3], &power_end, 10);
        if (power_end && !*power_end && power >= 0 && power <= 2147483647L) {
          parsed_kind = RS_BINDER;
          surface = strdup(words[1]);
          target = words[2];
          delimiter = strdup(".");
          precedence = (int)power;
          valid = 1;
        }
      } else if (word_count == 5 && strcmp(words[0], "infix") == 0) {
        char *power_end = NULL;
        long power = strtol(words[3], &power_end, 10);
        if (power_end && !*power_end && power >= 0 && power <= 2147483647L &&
            (strcmp(words[4], "left") == 0 || strcmp(words[4], "right") == 0)) {
          parsed_kind = RS_INFIX;
          surface = strdup(words[1]);
          target = words[2];
          precedence = (int)power;
          assoc = words[4];
          valid = 1;
        }
      }
    }
  }
  if (!valid) {
    reader_syntax_emit(
        MON_DIAG_INVALID_READER_SYNTAX_RULE, filename, line_number, 3,
        "invalid reader-syntax rule '%s'; expected: OP_ TARGET, _OP TARGET, "
        "OPEN$CLOSE TARGET, |CAPTURE SEPARATOR CAPTURE| TARGET, _OP_ "
        "TARGET BINDING-POWER (left|right), or BINDER_DELIMITER_ TARGET "
        "BINDING-POWER",
        original);
    g_reader_syntax_error = true;
    free(surface);
    free(delimiter);
    for (size_t i = 0; i < mixfix_separator_count; i++)
      free(mixfix_separators[i]);
    free(mixfix_separators);
    free(original);
    free(line);
    return -1;
  }
  free(original);
  RSRule candidate = {0};
  candidate.kind = parsed_kind;
  candidate.token = surface;
  candidate.target = strdup(target);
  candidate.delimiter = delimiter;
  candidate.mixfix_separators = mixfix_separators;
  candidate.mixfix_separator_count = mixfix_separator_count;
  candidate.precedence = precedence;
  candidate.right_associative = strcmp(assoc, "right") == 0;
  candidate.source_file = strdup(filename ? filename : "<input>");
  candidate.source_line = line_number;
  if (!candidate.token || !candidate.target || !candidate.source_file) {
    reader_rule_clear(&candidate);
    free(line);
    return 0;
  }
  free(line);

  for (size_t i = 0; i < reader->rule_count; i++) {
    RSRule *prior = &reader->rules[i];
    if (prior->kind != candidate.kind ||
        strcmp(prior->token, candidate.token) != 0)
      continue;
    if (strcmp(prior->target, candidate.target) == 0 &&
        optional_text_equal(prior->delimiter, candidate.delimiter) &&
        mixfix_separators_equal(prior, &candidate) &&
        prior->precedence == candidate.precedence &&
        prior->right_associative == candidate.right_associative) {
      reader_rule_clear(&candidate);
      return 1;
    }
    reader_syntax_emit(
        MON_DIAG_CONFLICTING_READER_SYNTAX_RULE, candidate.source_file,
        candidate.source_line, 3,
        "conflicting %s rule '%s' for reader %s; previous declaration: %s:%d",
        rule_kind_name(candidate.kind), candidate.token, reader->type,
        prior->source_file, prior->source_line);
    g_reader_syntax_error = true;
    reader_rule_clear(&candidate);
    return -1;
  }

  if (reader->rule_count == reader->rule_capacity) {
    size_t next_capacity =
        reader->rule_capacity ? reader->rule_capacity * 2 : 8;
    RSRule *next = realloc(reader->rules, next_capacity * sizeof(*next));
    if (!next) {
      reader_rule_clear(&candidate);
      return 0;
    }
    reader->rules = next;
    reader->rule_capacity = next_capacity;
  }
  RSRule *rule = &reader->rules[reader->rule_count];
  *rule = candidate;
  reader->rule_count++;
  if (reader_debug())
    fprintf(stderr, "[reader-syntax] rule %s %s -> %s\n",
            rule_kind_name(rule->kind), rule->token, rule->target);
  return 1;
}

static char *scan_declarations(const char *source, const char *filename) {
  char *out = strdup(source);
  char *line = out;
  int line_number = 1;
  while (*line) {
    char *end = strchr(line, '\n');
    if (!end)
      end = line + strlen(line);
    int operator_registered =
        register_inline_type_operator(line, end, filename, line_number);
    if (operator_registered <= 0) {
      free(out);
      return NULL;
    }
    const char type_syntax_prefix[] = "type-syntax";
    bool type_syntax_line =
        line_indent(line, end) == 0 &&
        (size_t)(end - line) > sizeof(type_syntax_prefix) - 1 &&
        memcmp(line, type_syntax_prefix, sizeof(type_syntax_prefix) - 1) == 0 &&
        isspace((unsigned char)line[sizeof(type_syntax_prefix) - 1]);
    if (type_syntax_line) {
      const char *pattern_start = line + sizeof(type_syntax_prefix) - 1;
      while (pattern_start < end && isspace((unsigned char)*pattern_start))
        pattern_start++;
      const char *pattern_end = pattern_start;
      while (pattern_end < end && !isspace((unsigned char)*pattern_end))
        pattern_end++;
      const char *target_start = pattern_end;
      while (target_start < end && isspace((unsigned char)*target_start))
        target_start++;
      const char *target_end = end;
      while (target_end > target_start &&
             isspace((unsigned char)target_end[-1]))
        target_end--;
      if (pattern_start == pattern_end || target_start == target_end) {
        reader_syntax_emit(
            MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, filename, line_number, 1,
            "type-syntax declaration requires a pattern and a target");
        g_reader_syntax_error = true;
        free(out);
        return NULL;
      }
      char *type_pattern =
          strndup(pattern_start, (size_t)(pattern_end - pattern_start));
      char *type_target =
          strndup(target_start, (size_t)(target_end - target_start));
      if (!type_pattern || !type_target) {
        free(type_pattern);
        free(type_target);
        free(out);
        return NULL;
      }
      int registered = register_type_syntax(type_pattern, type_target, filename,
                                            line_number);
      free(type_pattern);
      free(type_target);
      if (registered <= 0) {
        free(out);
        return NULL;
      }
      memset(line, ' ', (size_t)(end - line));
      line = *end ? end + 1 : end;
      line_number++;
      continue;
    }
    char term_pattern[128], term_empty[128], term_elements[128];
    char term_filter[128], term_extra[2];
    char *term_declaration = slice_dup(line, end);
    if (!term_declaration) {
      free(out);
      return NULL;
    }
    int term_fields = sscanf(
        term_declaration, "term-syntax %127s %127s %127s %127s %1s",
        term_pattern, term_empty, term_elements, term_filter, term_extra);
    free(term_declaration);
    if (term_fields == 4 && line_indent(line, end) == 0) {
      int registered =
          register_term_syntax(term_pattern, term_empty, term_elements,
                               term_filter, filename, line_number);
      if (registered <= 0) {
        free(out);
        return NULL;
      }
      memset(line, ' ', (size_t)(end - line));
      line = *end ? end + 1 : end;
      line_number++;
      continue;
    }
    char block_pattern[128];
    char block_target[128];
    char block_extra[2];
    char *block_declaration = slice_dup(line, end);
    if (!block_declaration) {
      free(out);
      return NULL;
    }
    bool raw_source = strncmp(block_declaration, "reader-raw-block ", 17) == 0;
    int block_fields =
        raw_source
            ? sscanf(block_declaration, "reader-raw-block %127s %127s %1s",
                     block_pattern, block_target, block_extra)
            : sscanf(block_declaration, "reader-block %127s %127s %1s",
                     block_pattern, block_target, block_extra);
    free(block_declaration);
    if (block_fields == 2 && line_indent(line, end) == 0) {
      int registered = register_block_reader(block_pattern, block_target,
                                             filename, line_number, raw_source);
      if (registered <= 0) {
        free(out);
        return NULL;
      }
      memset(line, ' ', (size_t)(end - line));
      line = *end ? end + 1 : end;
      line_number++;
      continue;
    }
    char type[64];
    if (sscanf(line, "reader-syntax %63s", type) == 1 &&
        line_indent(line, end) == 0) {
      RSReader *reader = ensure_reader(type, filename);
      if (reader_debug())
        fprintf(stderr, "[reader-syntax] register %s\n", type);
      memset(line, ' ', (size_t)(end - line));
      char *next = *end ? end + 1 : end;
      while (*next) {
        char *next_end = strchr(next, '\n');
        if (!next_end)
          next_end = next + strlen(next);
        if (line_indent(next, next_end) == 0)
          break;
        int parsed = reader ? parse_declaration_line(reader, next, next_end,
                                                     filename, line_number + 1)
                            : 0;
        if (parsed < 0) {
          free(out);
          return NULL;
        }
        memset(next, ' ', (size_t)(next_end - next));
        next = *next_end ? next_end + 1 : next_end;
        line_number++;
      }
      line = next;
      continue;
    }
    line = *end ? end + 1 : end;
    line_number++;
  }
  return out;
}

typedef struct {
  char *data;
  size_t length;
  size_t capacity;
} RSBuffer;

static int rs_buffer_reserve(RSBuffer *buffer, size_t extra) {
  size_t required = buffer->length + extra + 1;
  if (required <= buffer->capacity)
    return 1;
  size_t capacity = buffer->capacity ? buffer->capacity : 256;
  while (capacity < required)
    capacity *= 2;
  char *next = realloc(buffer->data, capacity);
  if (!next)
    return 0;
  buffer->data = next;
  buffer->capacity = capacity;
  return 1;
}

static int rs_buffer_append(RSBuffer *buffer, const char *text, size_t length) {
  if (!rs_buffer_reserve(buffer, length))
    return 0;
  memcpy(buffer->data + buffer->length, text, length);
  buffer->length += length;
  buffer->data[buffer->length] = '\0';
  return 1;
}

static int rs_buffer_text(RSBuffer *buffer, const char *text) {
  return rs_buffer_append(buffer, text, strlen(text));
}

static int rs_buffer_string_literal(RSBuffer *buffer, const char *text,
                                    size_t length) {
  if (!rs_buffer_text(buffer, "\""))
    return 0;
  for (size_t i = 0; i < length; i++) {
    char c = text[i];
    if (c == '\\' || c == '"') {
      if (!rs_buffer_text(buffer, "\\"))
        return 0;
    }
    if (c == '\n') {
      if (!rs_buffer_text(buffer, "\\n"))
        return 0;
    } else if (c == '\r') {
      if (!rs_buffer_text(buffer, "\\r"))
        return 0;
    } else if (!rs_buffer_append(buffer, &c, 1)) {
      return 0;
    }
  }
  return rs_buffer_text(buffer, "\"");
}

static int blank_line(const char *start, const char *end) {
  while (start < end && (*start == ' ' || *start == '\t' || *start == '\r'))
    start++;
  return start == end;
}

static RSBlockReader *block_reader_at_line(const char *start, const char *end,
                                           const char **header) {
  int indent = line_indent(start, end);
  const char *content = start + indent;
  const char *word_end = content;
  while (word_end < end && !isspace((unsigned char)*word_end))
    word_end++;
  if (word_end == content)
    return NULL;
  char *keyword = slice_dup(content, word_end);
  RSBlockReader *reader = find_block_reader(keyword);
  free(keyword);
  if (!reader)
    return NULL;
  const char *rest = word_end;
  while (rest < end && (*rest == ' ' || *rest == '\t'))
    rest++;
  if (rest == end)
    return NULL;
  *header = rest;
  return reader;
}

/* Lower a claimed indentation block to a neutral Syntax-shaped call. The
 * compiler groups lines and records their relative indentation; the target
 * transformer, written in Monad, owns every domain-specific interpretation.
 * Ordinary blocks carry parsed reader-line syntax. Raw blocks carry escaped
 * reader-source-line text and source coordinates for a Monad-owned lexer.
 *
 *   decree answer              (expand-decree answer
 *     42              =>         (reader-block (reader-line 2 42)))
 *   agda proof                 (expand-agda proof
 *     skip = ...     =>          (reader-source-block
 *                                   (reader-source-line 2 18 "skip = ...")))
 */
static char *expand_block_readers(const char *source, const char *filename) {
  RSBuffer output = {0};
  const char *line = source;
  int line_number = 1;
  while (*line) {
    const char *end = strchr(line, '\n');
    if (!end)
      end = line + strlen(line);
    const char *header = NULL;
    RSBlockReader *reader = block_reader_at_line(line, end, &header);
    if (g_block_reader_error) {
      free(output.data);
      return NULL;
    }
    if (!reader) {
      if (!rs_buffer_append(&output, line, (size_t)(end - line)) ||
          (*end && !rs_buffer_text(&output, "\n")))
        goto allocation_failure;
      line = *end ? end + 1 : end;
      line_number++;
      continue;
    }

    int base_indent = line_indent(line, end);
    const char *scan = *end ? end + 1 : end;
    const char *block_end = scan;
    size_t body_lines = 0;
    while (*scan) {
      const char *scan_end = strchr(scan, '\n');
      if (!scan_end)
        scan_end = scan + strlen(scan);
      if (!blank_line(scan, scan_end) &&
          line_indent(scan, scan_end) <= base_indent)
        break;
      block_end = *scan_end ? scan_end + 1 : scan_end;
      body_lines++;
      scan = block_end;
    }
    if (!body_lines) {
      reader_syntax_emit(
          MON_DIAG_READER_BLOCK_MISSING_BODY, filename, line_number, 1,
          "reader-block '%s' requires an indented body", reader->keyword);
      g_reader_syntax_error = true;
      free(output.data);
      return NULL;
    }

    if (!rs_buffer_append(&output, line, (size_t)base_indent) ||
        !rs_buffer_text(&output, "(") ||
        !rs_buffer_text(&output, reader->target) ||
        !rs_buffer_text(&output, " ") ||
        !rs_buffer_append(&output, header, (size_t)(end - header)) ||
        !rs_buffer_text(&output, reader->raw_source ? " (reader-source-block"
                                                    : " (reader-block"))
      goto allocation_failure;

    const char *body = *end ? end + 1 : end;
    int body_source_line = line_number + 1;
    while (body < block_end) {
      const char *body_end = strchr(body, '\n');
      if (!body_end || body_end > block_end)
        body_end = block_end;
      /* Keep the synthetic reader-block payload inside one explicit
       * list.  Feeding layout-significant newlines back through the
       * Wisp pass lets it close `(reader-block ...)` after the head and
       * turns every reader-line into an extra macro argument.  Source
       * coordinates already live in each reader-line node. */
      if (!rs_buffer_text(&output, " "))
        goto allocation_failure;
      int indent = line_indent(body, body_end);
      int relative_indent = indent > base_indent ? indent - base_indent : 0;
      const char *content = body + indent;
      char indentation[32];
      snprintf(indentation, sizeof(indentation), "%d", relative_indent);
      for (int i = 0; i < relative_indent; i++)
        if (!rs_buffer_text(&output, " "))
          goto allocation_failure;
      if (reader->raw_source) {
        char source_line_text[32];
        snprintf(source_line_text, sizeof(source_line_text), "%d",
                 body_source_line);
        if (!rs_buffer_text(&output, "(reader-source-line ") ||
            !rs_buffer_text(&output, indentation) ||
            !rs_buffer_text(&output, " ") ||
            !rs_buffer_text(&output, source_line_text) ||
            !rs_buffer_text(&output, " ") ||
            !rs_buffer_string_literal(&output, content,
                                      (size_t)(body_end - content)) ||
            !rs_buffer_text(&output, ")"))
          goto allocation_failure;
      } else if (blank_line(body, body_end)) {
        if (!rs_buffer_text(&output, "(reader-blank ") ||
            !rs_buffer_text(&output, indentation) ||
            !rs_buffer_text(&output, ")"))
          goto allocation_failure;
      } else if ((size_t)(body_end - content) >= 2 && content[0] == ';' &&
                 content[1] == ';') {
        if (!rs_buffer_text(&output, "(reader-comment ") ||
            !rs_buffer_text(&output, indentation) ||
            !rs_buffer_text(&output, " ") ||
            !rs_buffer_string_literal(&output, content,
                                      (size_t)(body_end - content)) ||
            !rs_buffer_text(&output, ")"))
          goto allocation_failure;
      } else if (!rs_buffer_text(&output, "(reader-line ") ||
                 !rs_buffer_text(&output, indentation) ||
                 !rs_buffer_text(&output, " ") ||
                 !rs_buffer_append(&output, content,
                                   (size_t)(body_end - content)) ||
                 !rs_buffer_text(&output, ")")) {
        goto allocation_failure;
      }
      body = body_end < block_end && *body_end ? body_end + 1 : body_end;
      body_source_line++;
    }
    if (!rs_buffer_text(&output, "))\n"))
      goto allocation_failure;
    line = block_end;
    line_number += (int)body_lines + 1;
  }
  if (!output.data)
    return strdup("");
  return output.data;

allocation_failure:
  free(output.data);
  return NULL;
}

static char *normalize_source_newlines(const char *source) {
  size_t length = strlen(source);
  char *normalized = malloc(length + 1);
  if (!normalized)
    return NULL;
  size_t write = 0;
  for (size_t read = 0; read < length; read++) {
    if (source[read] == '\r' && read + 1 < length && source[read + 1] == '\n')
      continue;
    normalized[write++] = source[read];
  }
  normalized[write] = '\0';
  return normalized;
}

bool reader_syntax_register_declarations(const char *source,
                                         const char *filename) {
  if (!source)
    return false;
  g_reader_syntax_error = false;
  if (!g_cleanup_registered) {
    atexit(reader_syntax_clear);
    g_cleanup_registered = 1;
  }
  reader_syntax_scope_allow(filename);
  char *normalized = normalize_source_newlines(source);
  if (!normalized)
    return false;
  char *scanned = scan_declarations(normalized, filename);
  free(normalized);
  if (!scanned)
    return false;
  free(scanned);
  return !g_reader_syntax_error;
}

char *reader_syntax_expand(const char *source, const char *filename) {
  g_reader_syntax_error = false;
  if (!g_cleanup_registered) {
    atexit(reader_syntax_clear);
    g_cleanup_registered = 1;
  }
  /* Dependency parsing can run under the importer's syntax scope. The source
   * currently being expanded must still be able to use its own declarations. */
  reader_syntax_scope_allow(filename);
  /* The reader owns the first source-to-source pass, so normalize CRLF once
   * at its boundary.  This keeps declaration tokens, expression extents,
   * and the Wisp source returned to later compiler stages byte-consistent. */
  char *normalized = normalize_source_newlines(source);
  if (!normalized)
    return NULL;
  char *out = scan_declarations(normalized, filename);
  free(normalized);
  if (!out)
    return NULL;
  char *block_expanded = expand_block_readers(out, filename);
  free(out);
  out = block_expanded;
  if (!out)
    return NULL;
  char *line = out;
  int line_number = 1;
  while (*line) {
    char *end = strchr(line, '\n');
    if (!end)
      end = line + strlen(line);
    char name[128], type[64], extra[2];
    char *header = slice_dup(line, end);
    if (!header) {
      free(out);
      return NULL;
    }
    int fields = sscanf(header, " define %127s :: %63s %1s", name, type, extra);
    bool method_definition = false;
    if (fields != 2) {
      fields = sscanf(header, " method %127s :: %63s %1s", name, type, extra);
      method_definition = fields == 2;
    }
    free(header);
    RSReader *reader = fields == 2 ? find_reader(type) : NULL;
    if (reader_debug() && fields >= 2)
      fprintf(stderr, "[reader-syntax] expected %s reader=%s\n", type,
              reader ? "yes" : "no");
    if (reader && *end) {
      char *body = end + 1;
      char *body_end = strchr(body, '\n');
      if (!body_end)
        body_end = body + strlen(body);
      char *body_content_end = body_end;
      if (body_content_end > body && body_content_end[-1] == '\r')
        body_content_end--;
      int header_indent = line_indent(line, end);
      int body_indent = line_indent(body, body_content_end);
      if (body_indent > header_indent) {
        if (canonical_target_call(reader, body + body_indent,
                                  body_content_end)) {
          if (method_definition)
            goto next_line;
          const char *expression = body + body_indent;
          size_t expression_length = (size_t)(body_content_end - expression);
          size_t old_len = strlen(out);
          size_t before = (size_t)(line - out);
          size_t after = old_len - (size_t)(body_end - out);
          size_t header_len = (size_t)(end - line);
          size_t replacement =
              header_len + 1 + expression_length + 1 + (size_t)body_indent;
          char *next_out = malloc(before + replacement + after + 1);
          memcpy(next_out, out, before);
          memcpy(next_out + before, line, header_len);
          next_out[before + header_len] = ' ';
          memcpy(next_out + before + header_len + 1, expression,
                 expression_length);
          next_out[before + header_len + 1 + expression_length] = '\n';
          memset(next_out + before + header_len + 2 + expression_length, ' ',
                 (size_t)body_indent);
          memcpy(next_out + before + replacement, body_end, after + 1);
          free(out);
          out = next_out;
          line = out + before + replacement;
          end = line;
          goto next_line;
        }
        RSParser parser = {0};
        parser.cursor = body + body_indent;
        parser.end = body_content_end;
        parser.reader = reader;
        parser.filename = filename;
        parser.line = line_number + 1;
        char *expanded = parse_expression(&parser, 0);
        skip_space(&parser);
        if (!expanded || parser.cursor != parser.end) {
          if (reader_debug() && expanded)
            fprintf(stderr, "[reader-syntax] trailing: '%.*s'\n",
                    (int)(parser.end - parser.cursor), parser.cursor);
          reader_syntax_emit(
              MON_DIAG_INVALID_READER_SYNTAX_EXPRESSION, filename,
              line_number + 1, body_indent + 1, "reader-syntax %s: %s", type,
              parser.error[0] ? parser.error : "unexpected trailing input");
          g_reader_syntax_error = true;
          free(expanded);
          free(out);
          return NULL;
        }
        size_t old_len = strlen(out);
        size_t before = (size_t)((method_definition ? body : line) - out);
        size_t after = old_len - (size_t)(body_end - out);
        size_t replacement;
        char *next_out;
        if (method_definition) {
          replacement = (size_t)body_indent + strlen(expanded);
          next_out = malloc(before + replacement + after + 1);
          memcpy(next_out, out, before);
          memset(next_out + before, ' ', (size_t)body_indent);
          memcpy(next_out + before + body_indent, expanded, strlen(expanded));
          memcpy(next_out + before + replacement, body_end, after + 1);
        } else {
          size_t header_len = (size_t)(end - line);
          replacement =
              header_len + 1 + strlen(expanded) + 1 + (size_t)body_indent;
          next_out = malloc(before + replacement + after + 1);
          memcpy(next_out, out, before);
          memcpy(next_out + before, line, header_len);
          next_out[before + header_len] = ' ';
          memcpy(next_out + before + header_len + 1, expanded,
                 strlen(expanded));
          next_out[before + header_len + 1 + strlen(expanded)] = '\n';
          memset(next_out + before + header_len + 2 + strlen(expanded), ' ',
                 (size_t)body_indent);
          memcpy(next_out + before + replacement, body_end, after + 1);
        }
        if (reader_debug())
          fprintf(stderr, "[reader-syntax] expanded %s at %s:%d => %s\n", type,
                  filename ? filename : "<input>", line_number + 1, expanded);
        free(expanded);
        free(out);
        out = next_out;
        line = out + before + replacement;
        end = line;
      }
    }
  next_line:
    line = *end ? end + 1 : end;
    line_number++;
  }
  return out;
}

bool reader_syntax_had_error(void) { return g_reader_syntax_error; }

void reader_syntax_clear(void) {
  for (size_t i = 0; i < g_reader_count; i++) {
    RSReader *reader = &g_readers[i];
    for (size_t j = 0; j < reader->rule_count; j++)
      reader_rule_clear(&reader->rules[j]);
    free(reader->rules);
    free(reader->type);
    free(reader->owner_file);
  }
  free(g_readers);
  g_readers = NULL;
  g_reader_count = 0;
  g_reader_capacity = 0;
  for (size_t i = 0; i < g_type_rule_count; i++) {
    free(g_type_rules[i].open);
    free(g_type_rules[i].close);
    free(g_type_rules[i].pattern);
    free(g_type_rules[i].target);
    free(g_type_rules[i].argument_name);
    free(g_type_rules[i].operator_token);
    free(g_type_rules[i].owner_file);
  }
  free(g_type_rules);
  g_type_rules = NULL;
  g_type_rule_count = 0;
  g_type_rule_capacity = 0;
  for (size_t i = 0; i < g_term_rule_count; i++) {
    free(g_term_rules[i].open);
    free(g_term_rules[i].close);
    free(g_term_rules[i].empty_target);
    free(g_term_rules[i].elements_target);
    free(g_term_rules[i].filter_target);
    free(g_term_rules[i].owner_file);
  }
  free(g_term_rules);
  g_term_rules = NULL;
  g_term_rule_count = 0;
  g_term_rule_capacity = 0;
  for (size_t i = 0; i < g_block_reader_count; i++) {
    free(g_block_readers[i].keyword);
    free(g_block_readers[i].target);
    free(g_block_readers[i].owner_file);
  }
  free(g_block_readers);
  g_block_readers = NULL;
  g_block_reader_count = 0;
  g_block_reader_capacity = 0;
  g_block_reader_error = 0;
  g_reader_syntax_error = false;
  while (g_scope)
    reader_syntax_scope_pop();
}

static int reader_owner_is_core(const char *owner, const char *core_prefix) {
  if (!owner || !core_prefix)
    return 0;
  size_t n = strlen(core_prefix);
  while (n > 0 && (core_prefix[n - 1] == '/' || core_prefix[n - 1] == '\\'))
    n--;
  if (n == 0 || strncmp(owner, core_prefix, n) != 0)
    return 0;
  return owner[n] == '\0' || owner[n] == '/' || owner[n] == '\\';
}

void reader_syntax_clear_noncore(const char *core_dir) {
  char *absolute = core_dir ? reader_syntax_absolute_path(core_dir) : NULL;
  const char *prefix = absolute ? absolute : core_dir;
  if (!prefix || !*prefix) {
    reader_syntax_clear();
    free(absolute);
    return;
  }

  size_t reader_kept = 0;
  for (size_t i = 0, out = 0; i < g_reader_count; i++) {
    RSReader *reader = &g_readers[i];
    if (reader_owner_is_core(reader->owner_file, prefix)) {
      if (out != i)
        g_readers[out] = g_readers[i];
      out++;
      reader_kept++;
      continue;
    }
    for (size_t j = 0; j < reader->rule_count; j++)
      reader_rule_clear(&reader->rules[j]);
    free(reader->rules);
    free(reader->type);
    free(reader->owner_file);
  }
  /* Compacting structs with owned pointers is safe after the pass above;
   * retained entries were copied byte-for-byte and now occupy the prefix. */
  g_reader_count = reader_kept;
  if (g_reader_count == 0) {
    free(g_readers);
    g_readers = NULL;
    g_reader_capacity = 0;
  } else if (g_reader_capacity > g_reader_count * 2) {
    RSReader *shrunk = realloc(g_readers, g_reader_count * sizeof(*g_readers));
    if (shrunk) {
      g_readers = shrunk;
      g_reader_capacity = g_reader_count;
    }
  }

  for (size_t i = 0, out = 0; i < g_type_rule_count; i++) {
    RSTypeRule *rule = &g_type_rules[i];
    if (reader_owner_is_core(rule->owner_file, prefix)) {
      if (out != i)
        g_type_rules[out] = g_type_rules[i];
      out++;
      continue;
    }
    free(rule->open);
    free(rule->close);
    free(rule->pattern);
    free(rule->target);
    free(rule->argument_name);
    free(rule->operator_token);
    free(rule->owner_file);
  }
  /* The loop's output index is intentionally recomputed to avoid exposing
   * the private temporary variable outside its scope. */
  {
    size_t kept = 0;
    while (kept < g_type_rule_count &&
           reader_owner_is_core(g_type_rules[kept].owner_file, prefix))
      kept++;
    g_type_rule_count = kept;
    if (g_type_rule_count == 0) {
      free(g_type_rules);
      g_type_rules = NULL;
      g_type_rule_capacity = 0;
    } else if (g_type_rule_capacity > g_type_rule_count * 2) {
      RSTypeRule *shrunk =
          realloc(g_type_rules, g_type_rule_count * sizeof(*g_type_rules));
      if (shrunk) {
        g_type_rules = shrunk;
        g_type_rule_capacity = g_type_rule_count;
      }
    }
  }

  for (size_t i = 0, out = 0; i < g_term_rule_count; i++) {
    RSTermRule *rule = &g_term_rules[i];
    if (reader_owner_is_core(rule->owner_file, prefix)) {
      if (out != i)
        g_term_rules[out] = g_term_rules[i];
      out++;
      continue;
    }
    free(rule->open);
    free(rule->close);
    free(rule->empty_target);
    free(rule->elements_target);
    free(rule->filter_target);
    free(rule->owner_file);
  }
  {
    size_t kept = 0;
    while (kept < g_term_rule_count &&
           reader_owner_is_core(g_term_rules[kept].owner_file, prefix))
      kept++;
    g_term_rule_count = kept;
    if (g_term_rule_count == 0) {
      free(g_term_rules);
      g_term_rules = NULL;
      g_term_rule_capacity = 0;
    } else if (g_term_rule_capacity > g_term_rule_count * 2) {
      RSTermRule *shrunk =
          realloc(g_term_rules, g_term_rule_count * sizeof(*g_term_rules));
      if (shrunk) {
        g_term_rules = shrunk;
        g_term_rule_capacity = g_term_rule_count;
      }
    }
  }

  for (size_t i = 0, out = 0; i < g_block_reader_count; i++) {
    RSBlockReader *reader = &g_block_readers[i];
    if (reader_owner_is_core(reader->owner_file, prefix)) {
      if (out != i)
        g_block_readers[out] = g_block_readers[i];
      out++;
      continue;
    }
    free(reader->keyword);
    free(reader->target);
    free(reader->owner_file);
  }
  {
    size_t kept = 0;
    while (kept < g_block_reader_count &&
           reader_owner_is_core(g_block_readers[kept].owner_file, prefix))
      kept++;
    g_block_reader_count = kept;
    if (g_block_reader_count == 0) {
      free(g_block_readers);
      g_block_readers = NULL;
      g_block_reader_capacity = 0;
    } else if (g_block_reader_capacity > g_block_reader_count * 2) {
      RSBlockReader *shrunk = realloc(
          g_block_readers, g_block_reader_count * sizeof(*g_block_readers));
      if (shrunk) {
        g_block_readers = shrunk;
        g_block_reader_capacity = g_block_reader_count;
      }
    }
  }
  g_block_reader_error = 0;
  while (g_scope)
    reader_syntax_scope_pop();
  free(absolute);
}
