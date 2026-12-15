#include "typeclass.h"
#include "codegen.h"
#include "compat.h"
#include "env.h"
#include "infer.h"
#include "types.h"
#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool tc_debug_enabled(const CodegenContext *ctx,
                             const char *environment_variable) {
  if (ctx && ctx->diagnostic_policy.format == MON_DIAGNOSTIC_FORMAT_JSON)
    return false;
  const char *value = getenv(environment_variable);
  return value && value[0] && strcmp(value, "0") != 0;
}

static void tc_codegen_error(CodegenContext *ctx, MonDiagnosticId id,
                             const AST *ast, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(ctx->error_msg, sizeof(ctx->error_msg), fmt, args);
  va_end(args);

  uint32_t line = ast && ast->line > 0 ? (uint32_t)ast->line : 0;
  uint32_t column = ast && ast->column > 0 ? (uint32_t)ast->column : 0;
  uint32_t end_column =
      ast && ast->end_column > 0 ? (uint32_t)ast->end_column : 0;
  if (mon_diag_emit(stderr, &ctx->diagnostic_policy, id, parser_get_filename(),
                    line, column, line, end_column, ctx->error_msg) &&
      ctx->diagnostic_failed)
    *ctx->diagnostic_failed = true;

  if (ctx->error_jmp_set) {
    ctx->error_jmp_set = false;
    longjmp(ctx->error_jmp, 1);
  }
  exit(1);
}

/// Lifecycle

TypeClassRegistry *tc_registry_create(void) {
  TypeClassRegistry *reg = calloc(1, sizeof(TypeClassRegistry));
  if (!reg)
    return NULL;
  reg->class_cap = 8;
  reg->instance_cap = 16;
  reg->classes = malloc(sizeof(TCClass) * reg->class_cap);
  reg->instances = malloc(sizeof(TCInstance) * reg->instance_cap);
  if (!reg->classes || !reg->instances) {
    free(reg->classes);
    free(reg->instances);
    free(reg);
    return NULL;
  }
  return reg;
}

void tc_registry_free(TypeClassRegistry *reg) {
  if (!reg)
    return;

  for (int i = 0; i < reg->class_count; i++) {
    TCClass *c = &reg->classes[i];
    free(c->name);
    free(c->type_var);
    for (int j = 0; j < c->superclass_count; j++) {
      free(c->superclass_names[j]);
      free(c->superclass_type_vars[j]);
    }
    free(c->superclass_names);
    free(c->superclass_type_vars);
    for (int j = 0; j < c->assoc_count; j++) {
      free(c->assoc_types[j]);
      free(c->assoc_kinds ? c->assoc_kinds[j] : NULL);
    }
    if (c->assoc_types)
      free(c->assoc_types);
    free(c->assoc_kinds);
    for (int j = 0; j < c->method_count; j++) {
      free(c->methods[j].name);
      free(c->methods[j].type_str);
    }
    free(c->methods);
    for (int j = 0; j < c->default_count; j++) {
      free(c->default_names[j]);
      ast_free(c->default_bodies[j]);
    }
    free(c->default_names);
    free(c->default_bodies);
    for (int j = 0; j < c->law_count; j++) {
      free(c->law_names[j]);
      free(c->law_types[j]);
      ast_free(c->law_bodies[j]);
    }
    free(c->law_names);
    free(c->law_types);
    free(c->law_bodies);
  }
  free(reg->classes);

  for (int i = 0; i < reg->instance_count; i++) {
    TCInstance *inst = &reg->instances[i];
    free(inst->class_name);
    free(inst->type_name);
    for (int j = 0; j < inst->assoc_count; j++) {
      free(inst->assoc_names[j]);
      free(inst->assoc_values[j]);
    }
    if (inst->assoc_names)
      free(inst->assoc_names);
    if (inst->assoc_values)
      free(inst->assoc_values);
    for (int j = 0; j < inst->method_count; j++)
      free(inst->method_names[j]);
    for (int j = 0; j < inst->method_count; j++)
      free(inst->method_symbols[j]);
    free(inst->method_names);
    free(inst->method_funcs);
    free(inst->method_symbols);
    ast_free(inst->source_ast);
  }
  free(reg->instances);
  free(reg);
}

static void tc_registry_ensure_class_cap(TypeClassRegistry *reg) {
  if (reg->class_count < reg->class_cap)
    return;
  reg->class_cap *= 2;
  reg->classes = realloc(reg->classes, sizeof(TCClass) * reg->class_cap);
}

static void tc_registry_ensure_instance_cap(TypeClassRegistry *reg) {
  if (reg->instance_count < reg->instance_cap)
    return;
  reg->instance_cap *= 2;
  reg->instances =
      realloc(reg->instances, sizeof(TCInstance) * reg->instance_cap);
}

static void tc_copy_class_into(TypeClassRegistry *dst, const TCClass *src) {
  if (tc_find_class(dst, src->name))
    return;

  tc_registry_ensure_class_cap(dst);
  TCClass *c = &dst->classes[dst->class_count++];
  memset(c, 0, sizeof(*c));

  c->name = src->name ? strdup(src->name) : NULL;
  c->type_var = src->type_var ? strdup(src->type_var) : NULL;

  c->superclass_count = src->superclass_count;
  c->superclass_names = malloc(
      sizeof(char *) * (src->superclass_count ? src->superclass_count : 1));
  c->superclass_type_vars = malloc(
      sizeof(char *) * (src->superclass_count ? src->superclass_count : 1));
  for (int i = 0; i < src->superclass_count; i++) {
    c->superclass_names[i] =
        src->superclass_names[i] ? strdup(src->superclass_names[i]) : NULL;
    c->superclass_type_vars[i] = src->superclass_type_vars[i]
                                     ? strdup(src->superclass_type_vars[i])
                                     : NULL;
  }

  c->assoc_count = src->assoc_count;
  c->assoc_types =
      malloc(sizeof(char *) * (src->assoc_count ? src->assoc_count : 1));
  c->assoc_kinds =
      malloc(sizeof(char *) * (src->assoc_count ? src->assoc_count : 1));
  for (int i = 0; i < src->assoc_count; i++)
    c->assoc_types[i] =
        src->assoc_types[i] ? strdup(src->assoc_types[i]) : NULL;
  for (int i = 0; i < src->assoc_count; i++)
    c->assoc_kinds[i] = src->assoc_kinds && src->assoc_kinds[i]
                            ? strdup(src->assoc_kinds[i])
                            : NULL;

  c->method_count = src->method_count;
  c->methods =
      malloc(sizeof(TCMethod) * (src->method_count ? src->method_count : 1));
  for (int i = 0; i < src->method_count; i++) {
    c->methods[i].name =
        src->methods[i].name ? strdup(src->methods[i].name) : NULL;
    c->methods[i].type_str =
        src->methods[i].type_str ? strdup(src->methods[i].type_str) : NULL;
  }

  c->default_count = src->default_count;
  c->default_names =
      malloc(sizeof(char *) * (src->default_count ? src->default_count : 1));
  c->default_bodies =
      malloc(sizeof(AST *) * (src->default_count ? src->default_count : 1));
  for (int i = 0; i < src->default_count; i++) {
    c->default_names[i] =
        src->default_names[i] ? strdup(src->default_names[i]) : NULL;
    c->default_bodies[i] = ast_clone(src->default_bodies[i]);
  }

  c->law_count = src->law_count;
  c->law_names = malloc(sizeof(char *) * (src->law_count ? src->law_count : 1));
  c->law_types = malloc(sizeof(char *) * (src->law_count ? src->law_count : 1));
  c->law_bodies = malloc(sizeof(AST *) * (src->law_count ? src->law_count : 1));
  for (int i = 0; i < src->law_count; i++) {
    c->law_names[i] = src->law_names[i] ? strdup(src->law_names[i]) : NULL;
    c->law_types[i] = src->law_types[i] ? strdup(src->law_types[i]) : NULL;
    c->law_bodies[i] = ast_clone(src->law_bodies[i]);
  }
}

static void tc_copy_instance_into(TypeClassRegistry *dst,
                                  const TCInstance *src) {
  if (tc_find_instance(dst, src->class_name, src->type_name))
    return;

  tc_registry_ensure_instance_cap(dst);
  TCInstance *inst = &dst->instances[dst->instance_count++];
  memset(inst, 0, sizeof(*inst));

  inst->class_name = src->class_name ? strdup(src->class_name) : NULL;
  inst->type_name = src->type_name ? strdup(src->type_name) : NULL;
  inst->dict_global = src->dict_global;
  inst->is_template = src->is_template;
  inst->is_predeclared = src->is_predeclared;
  inst->source_ast = ast_clone(src->source_ast);

  inst->assoc_count = src->assoc_count;
  inst->assoc_names =
      malloc(sizeof(char *) * (src->assoc_count ? src->assoc_count : 1));
  inst->assoc_values =
      malloc(sizeof(char *) * (src->assoc_count ? src->assoc_count : 1));
  for (int i = 0; i < src->assoc_count; i++) {
    inst->assoc_names[i] =
        src->assoc_names[i] ? strdup(src->assoc_names[i]) : NULL;
    inst->assoc_values[i] =
        src->assoc_values[i] ? strdup(src->assoc_values[i]) : NULL;
  }

  inst->method_count = src->method_count;
  inst->method_names =
      malloc(sizeof(char *) * (src->method_count ? src->method_count : 1));
  inst->method_funcs = malloc(sizeof(LLVMValueRef) *
                              (src->method_count ? src->method_count : 1));
  inst->method_symbols =
      malloc(sizeof(char *) * (src->method_count ? src->method_count : 1));
  for (int i = 0; i < src->method_count; i++) {
    inst->method_names[i] =
        src->method_names[i] ? strdup(src->method_names[i]) : NULL;
    inst->method_funcs[i] = NULL;
    const char *live_name =
        src->method_funcs[i] ? LLVMGetValueName(src->method_funcs[i]) : NULL;
    inst->method_symbols[i] =
        live_name && live_name[0]
            ? strdup(live_name)
            : (src->method_symbols[i] ? strdup(src->method_symbols[i]) : NULL);
  }
}

TypeClassRegistry *tc_registry_clone(TypeClassRegistry *reg) {
  TypeClassRegistry *copy = tc_registry_create();
  tc_registry_merge(copy, reg);
  return copy;
}

void tc_registry_merge(TypeClassRegistry *dst, TypeClassRegistry *src) {
  if (!dst || !src)
    return;

  for (int i = 0; i < src->class_count; i++)
    tc_copy_class_into(dst, &src->classes[i]);

  for (int i = 0; i < src->instance_count; i++)
    tc_copy_instance_into(dst, &src->instances[i]);
}

/// Name helpers

static void tc_append_symbol_component(char *out, size_t out_size,
                                       const char *component) {
  size_t used = strlen(out);
  for (const unsigned char *p = (const unsigned char *)component;
       *p && used + 1 < out_size; p++) {
    if (isalnum(*p) || *p == '_') {
      out[used++] = (char)*p;
      out[used] = '\0';
    } else {
      int written = snprintf(out + used, out_size - used, "_x%02x", *p);
      if (written < 0)
        return;
      size_t room = out_size - used;
      used += (size_t)written < room ? (size_t)written : room - 1;
    }
  }
}

void tc_dict_name(const char *class_name, const char *type_name, char *out,
                  size_t out_size) {
  snprintf(out, out_size, "__dict_");
  tc_append_symbol_component(out, out_size, class_name);
  strncat(out, "_", out_size - strlen(out) - 1);
  tc_append_symbol_component(out, out_size, type_name);
}

void tc_method_name(const char *class_name, const char *type_name,
                    const char *method_name, char *out, size_t out_size) {
  snprintf(out, out_size, "__impl_");
  tc_append_symbol_component(out, out_size, class_name);
  strncat(out, "_", out_size - strlen(out) - 1);
  tc_append_symbol_component(out, out_size, type_name);
  strncat(out, "_", out_size - strlen(out) - 1);
  tc_append_symbol_component(out, out_size, method_name);
}

/// Lookup

TCClass *tc_find_class(TypeClassRegistry *reg, const char *class_name) {
  if (!reg || !class_name)
    return NULL;

  for (int i = 0; i < reg->class_count; i++)
    if (strcmp(reg->classes[i].name, class_name) == 0)
      return &reg->classes[i];
  return NULL;
}

static const char *tc_type_name_head(const char *type_name, size_t *head_length,
                                     const char **after_head) {
  if (!type_name)
    return NULL;
  const char *start = type_name;
  while (isspace((unsigned char)*start))
    start++;
  const char *end = start + strlen(start);
  while (start < end && *start == '(') {
    int depth = 0;
    bool wraps_all = true;
    for (const char *at = start; at < end; at++) {
      if (*at == '(')
        depth++;
      else if (*at == ')')
        depth--;
      if (depth == 0 && at + 1 < end) {
        wraps_all = false;
        break;
      }
    }
    if (!wraps_all || depth != 0)
      break;
    start++;
    end--;
    while (start < end && isspace((unsigned char)*start))
      start++;
    while (end > start && isspace((unsigned char)end[-1]))
      end--;
  }
  if (start < end && *start == '{' && end[-1] == '}') {
    if (head_length)
      *head_length = 3;
    if (after_head)
      *after_head = start + 1;
    return "Set";
  }
  const char *head_end = start;
  while (head_end < end &&
         (isalnum((unsigned char)*head_end) || *head_end == '_' ||
          *head_end == '?' || *head_end == '!'))
    head_end++;
  if (head_end == start)
    return NULL;
  if (head_length)
    *head_length = (size_t)(head_end - start);
  if (after_head)
    *after_head = head_end;
  return start;
}

static bool tc_instance_head_is_generic(const char *type_name) {
  const char *after_head = NULL;
  if (!tc_type_name_head(type_name, NULL, &after_head))
    return false;
  for (const char *at = after_head; *at;) {
    if (!isalpha((unsigned char)*at)) {
      at++;
      continue;
    }
    const char *token = at++;
    while (isalnum((unsigned char)*at) || *at == '_')
      at++;
    size_t length = (size_t)(at - token);
    if ((*token >= 'a' && *token <= 'z') ||
        (length == 1 && *token >= 'A' && *token <= 'Z'))
      return true;
  }
  return false;
}

static bool tc_type_names_have_same_head(const char *left, const char *right) {
  size_t left_length = 0;
  size_t right_length = 0;
  const char *left_head = tc_type_name_head(left, &left_length, NULL);
  const char *right_head = tc_type_name_head(right, &right_length, NULL);
  return left_head && right_head && left_length == right_length &&
         strncmp(left_head, right_head, left_length) == 0;
}

static bool tc_tuple_type_pattern_matches(const char *actual,
                                          const char *pattern) {
  if (!actual || !pattern || actual[0] != '(' || pattern[0] != '(')
    return false;

  const char *actual_end = actual + strlen(actual);
  const char *pattern_end = pattern + strlen(pattern);
  while (actual_end > actual && isspace((unsigned char)actual_end[-1]))
    actual_end--;
  while (pattern_end > pattern && isspace((unsigned char)pattern_end[-1]))
    pattern_end--;
  if (actual_end <= actual + 1 || actual_end[-1] != ')' ||
      pattern_end <= pattern + 1 || pattern_end[-1] != ')')
    return false;

  const char *actual_part = actual + 1;
  const char *pattern_part = pattern + 1;
  const char *actual_limit = actual_end - 1;
  const char *pattern_limit = pattern_end - 1;
  while (actual_part < actual_limit || pattern_part < pattern_limit) {
    const char *actual_comma = actual_part;
    const char *pattern_comma = pattern_part;
    int actual_depth = 0;
    int pattern_depth = 0;
    while (actual_comma < actual_limit) {
      if (*actual_comma == '(')
        actual_depth++;
      else if (*actual_comma == ')')
        actual_depth--;
      else if (*actual_comma == ',' && actual_depth == 0)
        break;
      actual_comma++;
    }
    while (pattern_comma < pattern_limit) {
      if (*pattern_comma == '(')
        pattern_depth++;
      else if (*pattern_comma == ')')
        pattern_depth--;
      else if (*pattern_comma == ',' && pattern_depth == 0)
        break;
      pattern_comma++;
    }

    const char *actual_start = actual_part;
    const char *actual_stop = actual_comma;
    const char *pattern_start = pattern_part;
    const char *pattern_stop = pattern_comma;
    while (actual_start < actual_stop && isspace((unsigned char)*actual_start))
      actual_start++;
    while (actual_stop > actual_start &&
           isspace((unsigned char)actual_stop[-1]))
      actual_stop--;
    while (pattern_start < pattern_stop &&
           isspace((unsigned char)*pattern_start))
      pattern_start++;
    while (pattern_stop > pattern_start &&
           isspace((unsigned char)pattern_stop[-1]))
      pattern_stop--;

    if (actual_start == actual_stop || pattern_start == pattern_stop)
      return false;
    bool pattern_variable = isalpha((unsigned char)*pattern_start) &&
                            islower((unsigned char)*pattern_start);
    for (const char *at = pattern_start; pattern_variable && at < pattern_stop;
         at++)
      if (!isalnum((unsigned char)*at) && *at != '_')
        pattern_variable = false;
    if (!pattern_variable) {
      size_t actual_length = (size_t)(actual_stop - actual_start);
      size_t pattern_length = (size_t)(pattern_stop - pattern_start);
      if (actual_length != pattern_length ||
          strncmp(actual_start, pattern_start, actual_length) != 0)
        return false;
    }

    bool actual_done = actual_comma == actual_limit;
    bool pattern_done = pattern_comma == pattern_limit;
    if (actual_done != pattern_done)
      return false;
    if (actual_done)
      return true;
    actual_part = actual_comma + 1;
    pattern_part = pattern_comma + 1;
  }
  return actual_part == actual_limit && pattern_part == pattern_limit;
}

TCInstance *tc_find_instance(TypeClassRegistry *reg, const char *class_name,
                             const char *type_name) {
  if (!reg || !class_name || !type_name)
    return NULL;

  TCInstance *subtype_match = NULL;
  TCInstance *generic_head_match = NULL;
  for (int i = 0; i < reg->instance_count; i++) {
    TCInstance *inst = &reg->instances[i];
    if (strcmp(inst->class_name, class_name) == 0 &&
        strcmp(inst->type_name, type_name) == 0)
      return inst;
    if (!subtype_match && strcmp(inst->class_name, class_name) == 0 &&
        type_name_is_subtype(type_name, inst->type_name))
      subtype_match = inst;
    if (!subtype_match && inst->is_template &&
        strcmp(inst->class_name, class_name) == 0 &&
        tc_tuple_type_pattern_matches(type_name, inst->type_name))
      subtype_match = inst;
    if (!generic_head_match && strcmp(inst->class_name, class_name) == 0 &&
        tc_instance_head_is_generic(inst->type_name) &&
        tc_type_names_have_same_head(type_name, inst->type_name))
      generic_head_match = inst;
  }
  return subtype_match ? subtype_match : generic_head_match;
}

static bool tc_has_matching_template(TypeClassRegistry *reg,
                                     const char *class_name,
                                     const char *type_name) {
  if (!reg || !class_name || !type_name)
    return false;
  const char *actual = type_name;
  while (*actual == '(' || isspace((unsigned char)*actual))
    actual++;
  size_t actual_head = strcspn(actual, " )\t");
  for (int i = 0; i < reg->instance_count; i++) {
    TCInstance *inst = &reg->instances[i];
    if (!inst->is_template || strcmp(inst->class_name, class_name) != 0)
      continue;
    const char *pattern = inst->type_name;
    while (*pattern == '(' || isspace((unsigned char)*pattern))
      pattern++;
    size_t pattern_head = strcspn(pattern, " )\t");
    if (actual_head == pattern_head &&
        strncmp(actual, pattern, actual_head) == 0)
      return true;
  }
  return false;
}

bool tc_is_method(TypeClassRegistry *reg, const char *method_name) {
  return reg && method_name && tc_method_class(reg, method_name) != NULL;
}

const char *tc_method_class(TypeClassRegistry *reg, const char *method_name) {
  if (!reg || !method_name)
    return NULL;

  for (int i = 0; i < reg->class_count; i++) {
    TCClass *c = &reg->classes[i];
    for (int j = 0; j < c->method_count; j++)
      if (strcmp(c->methods[j].name, method_name) == 0)
        return c->name;
  }
  return NULL;
}

/// Dictionary LLVM type
//
// The dictionary for a class is a struct of function pointers, one per method.
// e.g. Eq -> { ptr, ptr }  (one for =, one for !=)
// We cache it as an LLVM named struct "dict.Eq".
//
LLVMTypeRef tc_dict_type(TypeClassRegistry *reg, const char *class_name,
                         CodegenContext *ctx) {
  char struct_name[256];
  snprintf(struct_name, sizeof(struct_name), "dict.%s", class_name);

  LLVMTypeRef existing = LLVMGetTypeByName2(ctx->context, struct_name);
  if (existing)
    return existing;

  TCClass *c = tc_find_class(reg, class_name);
  if (!c)
    return NULL;

  /* All method slots are ptr (function pointer, erased type) */
  LLVMTypeRef ptr_t = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
  LLVMTypeRef *fields = malloc(sizeof(LLVMTypeRef) * c->method_count);
  for (int i = 0; i < c->method_count; i++)
    fields[i] = ptr_t;

  LLVMTypeRef dict_t = LLVMStructCreateNamed(ctx->context, struct_name);
  LLVMStructSetBody(dict_t, fields, c->method_count, 0);
  free(fields);
  return dict_t;
}

/// Class registration
//
// Records the class declaration in the registry and registers each method
// in the HM type environment so inference knows about them.
//
//
static bool tc_is_associated_application(const char *expression,
                                         const char *name,
                                         const char *parameter) {
  char application[512];
  int length =
      snprintf(application, sizeof(application), "(%s %s)", name, parameter);
  return length >= 0 && (size_t)length < sizeof(application) &&
         strcmp(expression, application) == 0;
}

static bool tc_type_identifier_char(char c) {
  return isalnum((unsigned char)c) || c == '_' || c == '.' || c == '-';
}

/* Replace one type application only at identifier boundaries. A substring
 * rewrite turns `TailElement s` into `TailInt` when reducing `Element s`. */
static bool tc_replace_type_application(char *signature, size_t capacity,
                                        const char *family,
                                        const char *parameter,
                                        const char *replacement,
                                        bool *changed) {
  char target[256];
  int target_length =
      snprintf(target, sizeof(target), "%s %s", family, parameter);
  if (target_length < 0 || (size_t)target_length >= sizeof(target))
    return false;

  char *search = signature;
  while ((search = strstr(search, target)) != NULL) {
    char before = search == signature ? '\0' : search[-1];
    char after = search[target_length];
    if ((before && tc_type_identifier_char(before)) ||
        (after && tc_type_identifier_char(after))) {
      search++;
      continue;
    }
    size_t prefix = (size_t)(search - signature);
    size_t replacement_length = strlen(replacement);
    size_t suffix_length = strlen(search + target_length);
    if (prefix + replacement_length + suffix_length + 1 > capacity)
      return false;
    memmove(search + replacement_length, search + target_length,
            suffix_length + 1);
    memcpy(search, replacement, replacement_length);
    search += replacement_length;
    if (changed)
      *changed = true;
  }
  return true;
}

static bool tc_replace_type_identifier(char *expression, size_t capacity,
                                       const char *identifier,
                                       const char *replacement) {
  size_t identifier_length = strlen(identifier);
  char *search = expression;
  while ((search = strstr(search, identifier)) != NULL) {
    char before = search == expression ? '\0' : search[-1];
    char after = search[identifier_length];
    if ((before && tc_type_identifier_char(before)) ||
        (after && tc_type_identifier_char(after))) {
      search++;
      continue;
    }
    size_t prefix = (size_t)(search - expression);
    size_t replacement_length = strlen(replacement);
    size_t suffix_length = strlen(search + identifier_length);
    if (prefix + replacement_length + suffix_length + 1 > capacity)
      return false;
    memmove(search + replacement_length, search + identifier_length,
            suffix_length + 1);
    memcpy(search, replacement, replacement_length);
    search += replacement_length;
  }
  return true;
}

static bool tc_parse_associated_equation_name(const char *equation,
                                              char **family,
                                              char **parameters) {
  if (!equation || !family || !parameters)
    return false;
  while (isspace((unsigned char)*equation))
    equation++;
  const char *family_end = equation;
  while (*family_end && !isspace((unsigned char)*family_end))
    family_end++;
  if (family_end == equation)
    return false;
  const char *parameter_start = family_end;
  while (isspace((unsigned char)*parameter_start))
    parameter_start++;
  const char *parameter_end = equation + strlen(equation);
  while (parameter_end > parameter_start &&
         isspace((unsigned char)parameter_end[-1]))
    parameter_end--;
  *family = strndup(equation, (size_t)(family_end - equation));
  *parameters =
      parameter_start < parameter_end
          ? strndup(parameter_start, (size_t)(parameter_end - parameter_start))
          : strdup("");
  if (!*family || !*parameters) {
    free(*family);
    free(*parameters);
    *family = NULL;
    *parameters = NULL;
    return false;
  }
  return true;
}

static const char *tc_find_associated_equation_value(char **assoc_names,
                                                     char **assoc_values,
                                                     int assoc_count,
                                                     const char *family) {
  for (int i = 0; i < assoc_count; i++) {
    char *candidate_family = NULL;
    char *parameters = NULL;
    bool parsed = tc_parse_associated_equation_name(
        assoc_names[i], &candidate_family, &parameters);
    bool matches = parsed && strcmp(candidate_family, family) == 0;
    free(candidate_family);
    free(parameters);
    if (matches)
      return assoc_values[i];
  }
  return NULL;
}

static bool tc_replace_associated_family_application(
    char *signature, size_t capacity, const char *family,
    const char *parameters, const char *replacement, bool *changed) {
  if (!signature || !family || !parameters || !*parameters || !replacement)
    return false;

  char *parameter = strdup(parameters);
  if (!parameter)
    return false;
  char *separator = strpbrk(parameter, " \t");
  if (separator) {
    *separator++ = '\0';
    while (isspace((unsigned char)*separator))
      separator++;
    if (*separator) {
      free(parameter);
      return false;
    }
  }
  bool wildcard = strcmp(parameter, "_") == 0;
  char *search = signature;
  size_t family_length = strlen(family);
  while ((search = strstr(search, family)) != NULL) {
    char before = search == signature ? '\0' : search[-1];
    char after = search[family_length];
    if ((before && tc_type_identifier_char(before)) ||
        (after && tc_type_identifier_char(after))) {
      search++;
      continue;
    }
    char *argument_start = search + family_length;
    while (*argument_start == ' ' || *argument_start == '\t')
      argument_start++;
    if (!*argument_start || *argument_start == ')' || *argument_start == ']' ||
        *argument_start == ',') {
      search += family_length;
      continue;
    }
    char *argument_end = argument_start;
    if (*argument_start == '(' || *argument_start == '[') {
      char open = *argument_start;
      char close = open == '(' ? ')' : ']';
      int depth = 0;
      do {
        if (*argument_end == open)
          depth++;
        else if (*argument_end == close)
          depth--;
        if (!*argument_end)
          break;
        argument_end++;
      } while (depth > 0);
      if (depth != 0) {
        free(parameter);
        return false;
      }
    } else {
      while (*argument_end && !isspace((unsigned char)*argument_end) &&
             *argument_end != ')' && *argument_end != ']' &&
             *argument_end != ',' && *argument_end != '-' &&
             *argument_end != '>')
        argument_end++;
    }
    if (argument_end == argument_start) {
      search += family_length;
      continue;
    }

    char *value = strdup(replacement);
    char *argument =
        strndup(argument_start, (size_t)(argument_end - argument_start));
    if (!value || !argument) {
      free(value);
      free(argument);
      free(parameter);
      return false;
    }
    if (!wildcard &&
        !tc_replace_type_identifier(value, 512, parameter, argument)) {
      free(value);
      free(argument);
      free(parameter);
      return false;
    }

    size_t prefix_length = (size_t)(search - signature);
    size_t value_length = strlen(value);
    size_t suffix_length = strlen(argument_end);
    if (prefix_length + value_length + suffix_length + 1 > capacity) {
      free(value);
      free(argument);
      free(parameter);
      return false;
    }
    memmove(search + value_length, argument_end, suffix_length + 1);
    memcpy(search, value, value_length);
    search += value_length;
    if (changed)
      *changed = true;
    free(value);
    free(argument);
  }
  free(parameter);
  return true;
}

static char *tc_normalize_parenthesized_atom(const char *expression) {
  if (!expression)
    return NULL;
  while (isspace((unsigned char)*expression))
    expression++;
  size_t length = strlen(expression);
  while (length && isspace((unsigned char)expression[length - 1]))
    length--;
  if (length >= 3 && expression[0] == '(' && expression[length - 1] == ')') {
    bool atom = true;
    for (size_t i = 1; i + 1 < length; i++)
      if (isspace((unsigned char)expression[i]) || expression[i] == '(' ||
          expression[i] == ')' || expression[i] == '[' ||
          expression[i] == ']') {
        atom = false;
        break;
      }
    if (atom)
      return strndup(expression + 1, length - 2);
  }
  return strndup(expression, length);
}

static char *tc_specialize_instance_equations(
    const char *class_type_var, const char *instance_type, char **assoc_names,
    char **assoc_values, int assoc_count, const char *expression) {
  if (!class_type_var || !instance_type || !expression ||
      strlen(expression) >= 512)
    return NULL;
  char specialized[512];
  strcpy(specialized, expression);
  for (int pass = 0; pass <= assoc_count; pass++) {
    bool changed = false;
    for (int i = 0; i < assoc_count; i++) {
      char *family = NULL;
      char *parameters = NULL;
      if (!tc_parse_associated_equation_name(assoc_names[i], &family,
                                             &parameters))
        return NULL;
      bool valid = *parameters ? tc_replace_associated_family_application(
                                     specialized, sizeof(specialized), family,
                                     parameters, assoc_values[i], &changed)
                               : tc_replace_type_application(
                                     specialized, sizeof(specialized), family,
                                     class_type_var, assoc_values[i], &changed);
      free(family);
      free(parameters);
      if (!valid)
        return NULL;
    }
    if (!changed)
      break;
  }

  const char *replacement = instance_type;
  size_t instance_length = strlen(instance_type);
  char *ungrouped_instance = NULL;
  if (instance_length >= 2 && instance_type[0] == '(' &&
      instance_type[instance_length - 1] == ')') {
    ungrouped_instance = strndup(instance_type + 1, instance_length - 2);
    replacement = ungrouped_instance;
  }
  bool replaced = tc_replace_type_identifier(specialized, sizeof(specialized),
                                             class_type_var, replacement);
  free(ungrouped_instance);
  return replaced ? strdup(specialized) : NULL;
}

char *tc_specialize_type_expression(TypeClassRegistry *reg,
                                    const char *class_name,
                                    const char *instance_type,
                                    const char *expression) {
  if (!reg || !class_name || !instance_type || !expression)
    return NULL;
  TCClass *class_decl = tc_find_class(reg, class_name);
  TCInstance *instance = tc_find_instance(reg, class_name, instance_type);
  if (!class_decl || !instance)
    return NULL;
  return tc_specialize_instance_equations(
      class_decl->type_var, instance_type, instance->assoc_names,
      instance->assoc_values, instance->assoc_count, expression);
}

void tc_register_class(TypeClassRegistry *reg, AST *ast, CodegenContext *ctx) {
  if (!ast || ast->type != AST_CLASS)
    return;

  for (int si = 0; si < ast->class_decl.superclass_count; si++) {
    const char *super_name = ast->class_decl.superclass_names[si];
    const char *super_var = ast->class_decl.superclass_type_vars[si];
    if (!tc_find_class(reg, super_name)) {
      tc_codegen_error(ctx, MON_DIAG_UNKNOWN_TYPECLASS_SUPERCLASS, ast,
                       "unknown superclass '%s' for class '%s'", super_name,
                       ast->class_decl.name);
    }
    bool supported = strcmp(super_var, ast->class_decl.type_var) == 0;
    for (int ai = 0; ai < ast->class_decl.assoc_count; ai++)
      supported |= tc_is_associated_application(
          super_var, ast->class_decl.assoc_types[ai], ast->class_decl.type_var);
    if (!supported) {
      tc_codegen_error(
          ctx, MON_DIAG_UNSUPPORTED_SUPERCLASS_CONSTRAINT, ast,
          "unsupported superclass constraint '%s %s' for class '%s %s'; "
          "expected the head type variable or an owned associated type "
          "applied to it",
          super_name, super_var, ast->class_decl.name,
          ast->class_decl.type_var);
    }
  }

  /* A user module may intentionally redeclare a class name that Core
   * preloaded.  Replace the declaration in place so deriving and method
   * lookup use the user's method vocabulary (not the stale Core contract). */
  TCClass *replacement = tc_find_class(reg, ast->class_decl.name);
  if (replacement) {
    free(replacement->name);
    free(replacement->type_var);
    for (int i = 0; i < replacement->superclass_count; i++) {
      free(replacement->superclass_names[i]);
      free(replacement->superclass_type_vars[i]);
    }
    free(replacement->superclass_names);
    free(replacement->superclass_type_vars);
    for (int i = 0; i < replacement->assoc_count; i++) {
      free(replacement->assoc_types[i]);
      free(replacement->assoc_kinds ? replacement->assoc_kinds[i] : NULL);
    }
    free(replacement->assoc_types);
    free(replacement->assoc_kinds);
    for (int i = 0; i < replacement->method_count; i++) {
      free(replacement->methods[i].name);
      free(replacement->methods[i].type_str);
    }
    free(replacement->methods);
    for (int i = 0; i < replacement->default_count; i++) {
      free(replacement->default_names[i]);
      ast_free(replacement->default_bodies[i]);
    }
    free(replacement->default_names);
    free(replacement->default_bodies);
    for (int i = 0; i < replacement->law_count; i++) {
      free(replacement->law_names[i]);
      free(replacement->law_types[i]);
      ast_free(replacement->law_bodies[i]);
    }
    free(replacement->law_names);
    free(replacement->law_types);
    free(replacement->law_bodies);
  }

  /* Grow registry if needed */
  if (!replacement && reg->class_count >= reg->class_cap) {
    reg->class_cap *= 2;
    reg->classes = realloc(reg->classes, sizeof(TCClass) * reg->class_cap);
  }

  TCClass *c = replacement ? replacement : &reg->classes[reg->class_count++];
  c->name = strdup(ast->class_decl.name);
  c->type_var = strdup(ast->class_decl.type_var);

  c->superclass_count = ast->class_decl.superclass_count;
  c->superclass_names =
      malloc(sizeof(char *) * (c->superclass_count ? c->superclass_count : 1));
  c->superclass_type_vars =
      malloc(sizeof(char *) * (c->superclass_count ? c->superclass_count : 1));
  for (int i = 0; i < c->superclass_count; i++) {
    c->superclass_names[i] = strdup(ast->class_decl.superclass_names[i]);
    c->superclass_type_vars[i] =
        strdup(ast->class_decl.superclass_type_vars[i]);
  }

  /* Connect associated types */
  c->assoc_count = ast->class_decl.assoc_count;
  c->assoc_types =
      malloc(sizeof(char *) * (c->assoc_count ? c->assoc_count : 1));
  c->assoc_kinds =
      malloc(sizeof(char *) * (c->assoc_count ? c->assoc_count : 1));
  for (int i = 0; i < c->assoc_count; i++) {
    c->assoc_types[i] = strdup(ast->class_decl.assoc_types[i]);
    c->assoc_kinds[i] =
        ast->class_decl.assoc_kinds && ast->class_decl.assoc_kinds[i]
            ? strdup(ast->class_decl.assoc_kinds[i])
            : NULL;
  }

  /* Copy method signatures */
  c->method_count = ast->class_decl.method_count;
  c->methods =
      malloc(sizeof(TCMethod) * (c->method_count ? c->method_count : 1));
  for (int i = 0; i < c->method_count; i++) {
    c->methods[i].name = strdup(ast->class_decl.method_names[i]);
    c->methods[i].type_str = strdup(ast->class_decl.method_types[i]);
  }

  /* Copy default implementations */
  c->default_count = ast->class_decl.default_count;
  c->default_names =
      malloc(sizeof(char *) * (c->default_count ? c->default_count : 1));
  c->default_bodies =
      malloc(sizeof(AST *) * (c->default_count ? c->default_count : 1));
  for (int i = 0; i < c->default_count; i++) {
    c->default_names[i] = strdup(ast->class_decl.default_names[i]);
    c->default_bodies[i] = ast_clone(ast->class_decl.default_bodies[i]);
  }

  /* Laws are copied into reflection/checking metadata.  They deliberately
   * remain outside methods so an instance dictionary has zero law cost. */
  c->law_count = ast->class_decl.law_count;
  c->law_names = malloc(sizeof(char *) * (c->law_count ? c->law_count : 1));
  c->law_types = malloc(sizeof(char *) * (c->law_count ? c->law_count : 1));
  c->law_bodies = malloc(sizeof(AST *) * (c->law_count ? c->law_count : 1));
  for (int i = 0; i < c->law_count; i++) {
    c->law_names[i] = strdup(ast->class_decl.law_names[i]);
    c->law_types[i] = strdup(ast->class_decl.law_types[i]);
    c->law_bodies[i] = ast_clone(ast->class_decl.law_bodies[i]);
  }

  if (tc_debug_enabled(ctx, "MONAD_TYPECLASS_DEBUG")) {
    printf("Class: %s %s (%d methods, %d defaults, %d laws)\n", c->name,
           c->type_var, c->method_count, c->default_count, c->law_count);
    for (int i = 0; i < c->superclass_count; i++)
      printf("  superclass: %s %s\n", c->superclass_names[i],
             c->superclass_type_vars[i]);
    for (int i = 0; i < c->method_count; i++)
      printf("  method: %s :: %s\n", c->methods[i].name,
             c->methods[i].type_str);
    for (int i = 0; i < c->default_count; i++)
      printf("  default: %s\n", c->default_names[i]);
    for (int i = 0; i < c->law_count; i++)
      printf("  law: %s :: %s\n", c->law_names[i], c->law_types[i]);
  }
}

static bool my_type_outer_parentheses_bind_name(const char *sig) {
  if (!sig || sig[0] != '(')
    return false;
  size_t len = strlen(sig);
  if (len < 4 || sig[len - 1] != ')')
    return false;

  int depth = 1;
  const char *colon = NULL;
  for (const char *at = sig + 1; at < sig + len - 1; at++) {
    if (*at == '(' || *at == '[' || *at == '{')
      depth++;
    else if (*at == ')' || *at == ']' || *at == '}')
      depth--;
    else if (*at == ':' && depth == 1) {
      colon = at;
      break;
    }
  }
  if (!colon || colon == sig + 1 || colon[1] == ':')
    return false;

  const char *start = sig + 1;
  while (start < colon && isspace((unsigned char)*start))
    start++;
  if (start == colon || (!islower((unsigned char)*start) && *start != '_'))
    return false;
  for (const char *at = start; at < colon; at++)
    if (!(isalnum((unsigned char)*at) || *at == '_' || *at == '-' ||
          *at == '?' || *at == '!' || isspace((unsigned char)*at)))
      return false;

  return true;
}

static Type *my_type_parse_fn_arrow(const char *sig) {
  while (*sig == ' ')
    sig++;
  if (strncmp(sig, "Fn :: ", 6) == 0)
    sig += 6;
  while (*sig == ' ')
    sig++;

  int depth = 0;
  const char *arrow = NULL;
  for (const char *p = sig; *p; p++) {
    if (*p == '(' || *p == '[')
      depth++;
    else if (*p == ')' || *p == ']')
      depth--;
    else if (depth == 0 && *p == '-' && *(p + 1) == '>') {
      arrow = p;
      break;
    }
  }

  if (arrow) {
    char lhs_str[256] = {0};
    strncpy(lhs_str, sig, arrow - sig);
    char *lhs_start = lhs_str;
    while (*lhs_start == ' ')
      lhs_start++;
    for (int i = strlen(lhs_start) - 1; i >= 0 && lhs_start[i] == ' '; i--)
      lhs_start[i] = '\0';

    if (lhs_start[0] == '(' && lhs_start[strlen(lhs_start) - 1] == ')' &&
        !my_type_outer_parentheses_bind_name(lhs_start)) {
      lhs_start[strlen(lhs_start) - 1] = '\0';
      lhs_start++;
    }

    Type *param = my_type_parse_fn_arrow(lhs_start);

    const char *rhs_start = arrow + 2;
    Type *ret = my_type_parse_fn_arrow(rhs_start);

    return type_arrow(param, ret);
  }

  char base[256] = {0};
  strncpy(base, sig, 255);
  char *start = base;
  while (*start == ' ')
    start++;
  for (int i = strlen(start) - 1; i >= 0 && start[i] == ' '; i--)
    start[i] = '\0';

  /* Class signatures are token-joined with spaces, so postfix optional
   * syntax may arrive as `(a, E s) ?`.  Parse the postfix here before
   * delegating the base expression; otherwise `?` can be mistaken for an
   * additional type-application argument. */
  size_t start_len = strlen(start);
  if (start_len > 0 && start[start_len - 1] == '?') {
    start[--start_len] = '\0';
    while (start_len > 0 && start[start_len - 1] == ' ')
      start[--start_len] = '\0';
    return type_optional(my_type_parse_fn_arrow(start));
  }

  if (start[0] == '(' && start[strlen(start) - 1] == ')' &&
      !my_type_outer_parentheses_bind_name(start)) {
    start[strlen(start) - 1] = '\0';
    start++;
    return my_type_parse_fn_arrow(start);
  }

  /* Preserve type application arguments (for example `Box a`).
   * type_from_name owns parsing compound types; truncating at whitespace
   * silently collapsed higher-kinded instance methods to bare constructors. */
  Type *t = type_from_name(start);
  /* User ADTs are registered in the compilation environment rather than the
   * builtin type-name table.  A specialized instance signature such as
   * `Dial -> Dial` must retain pointer/layout ABI instead of degrading to
   * TYPE_UNKNOWN (which lowers as an integer). */
  if (!t && start[0] && !strchr(start, ' ') && isupper((unsigned char)start[0]))
    t = type_layout_ref(start);
  if (!t)
    return type_unknown();
  return t;
}

void tc_predeclare_source_metadata(TypeClassRegistry *reg, CodegenContext *ctx,
                                   AST **exprs, size_t count,
                                   size_t first_code) {
  if (!reg || !ctx || !exprs)
    return;

  /* Class metadata must be available before instance equations and method
   * signatures are used by HM inference. The normal codegen visit replaces
   * these records with the same complete declarations. */
  for (size_t i = first_code; i < count; i++)
    if (exprs[i] && exprs[i]->type == AST_CLASS)
      tc_register_class(reg, exprs[i], ctx);

  for (size_t i = first_code; i < count; i++) {
    AST *ast = exprs[i];
    if (!ast || ast->type != AST_INSTANCE ||
        ast->instance_decl.constraint_count != 0 ||
        tc_find_instance(reg, ast->instance_decl.class_name,
                         ast->instance_decl.type_name))
      continue;

    TCClass *class_decl = tc_find_class(reg, ast->instance_decl.class_name);
    if (!class_decl)
      continue; /* The ordinary codegen pass reports the source error. */

    tc_registry_ensure_instance_cap(reg);
    TCInstance *instance = &reg->instances[reg->instance_count++];
    memset(instance, 0, sizeof(*instance));
    instance->class_name = strdup(ast->instance_decl.class_name);
    instance->type_name = strdup(ast->instance_decl.type_name);
    instance->assoc_count = ast->instance_decl.assoc_count;
    instance->assoc_names =
        calloc((size_t)(instance->assoc_count ? instance->assoc_count : 1),
               sizeof(*instance->assoc_names));
    instance->assoc_values =
        calloc((size_t)(instance->assoc_count ? instance->assoc_count : 1),
               sizeof(*instance->assoc_values));
    for (int ai = 0; ai < instance->assoc_count; ai++) {
      instance->assoc_names[ai] = strdup(ast->instance_decl.assoc_names[ai]);
      instance->assoc_values[ai] = strdup(ast->instance_decl.assoc_values[ai]);
    }
    instance->is_predeclared = true;
  }
}

Type *tc_method_result_type(TypeClassRegistry *reg, const char *class_name,
                            const char *method_name) {
  TCClass *class_decl = tc_find_class(reg, class_name);
  if (!class_decl)
    return NULL;

  for (int i = 0; i < class_decl->method_count; i++) {
    TCMethod *method = &class_decl->methods[i];
    if (!method->name || !method->type_str ||
        strcmp(method->name, method_name) != 0)
      continue;

    Type *signature = my_type_parse_fn_arrow(method->type_str);
    Type *result = signature;
    while (result && result->kind == TYPE_ARROW)
      result = result->arrow_ret;
    Type *owned_result = NULL;
    /* The instance signature parser deliberately keeps builtin type
     * applications out of the nominal TYPE_APP path.  Preserve Coll's
     * erased runtime representation here instead of letting the recovery
     * path misclassify `Coll b` as an FFI layout. */
    if (result && result->kind == TYPE_LAYOUT && result->layout_name &&
        strncmp(result->layout_name, "Coll ", 5) == 0) {
      owned_result = type_coll();
      owned_result->element_type = type_from_name(result->layout_name + 5);
      if (!owned_result->element_type)
        owned_result->element_type = type_unknown();
    } else {
      owned_result = result ? type_clone(result) : NULL;
    }
    type_free(signature);
    return owned_result;
  }
  return NULL;
}

Type *tc_instance_method_result_type(TypeClassRegistry *reg,
                                     const char *class_name,
                                     const char *instance_type,
                                     const char *method_name) {
  TCClass *class_decl = tc_find_class(reg, class_name);
  if (!class_decl || !tc_find_instance(reg, class_name, instance_type))
    return NULL;
  for (int i = 0; i < class_decl->method_count; i++) {
    TCMethod *method = &class_decl->methods[i];
    if (!method->name || !method->type_str ||
        strcmp(method->name, method_name) != 0)
      continue;
    char *specialized = tc_specialize_type_expression(
        reg, class_name, instance_type, method->type_str);
    if (!specialized)
      return NULL;
    Type *signature = my_type_parse_fn_arrow(specialized);
    free(specialized);
    Type *result = signature;
    while (result && result->kind == TYPE_ARROW)
      result = result->arrow_ret;
    Type *owned_result = NULL;
    if (result && result->kind == TYPE_LAYOUT && result->layout_name &&
        strncmp(result->layout_name, "Coll ", 5) == 0) {
      owned_result = type_coll();
      owned_result->element_type = type_from_name(result->layout_name + 5);
      if (!owned_result->element_type)
        owned_result->element_type = type_unknown();
    } else {
      owned_result = result ? type_clone(result) : NULL;
    }
    type_free(signature);
    return owned_result;
  }
  return NULL;
}

Type *tc_instance_method_type(TypeClassRegistry *reg, const char *class_name,
                              const char *instance_type,
                              const char *method_name) {
  TCClass *class_decl = tc_find_class(reg, class_name);
  if (!class_decl || !tc_find_instance(reg, class_name, instance_type))
    return NULL;
  for (int i = 0; i < class_decl->method_count; i++) {
    TCMethod *method = &class_decl->methods[i];
    if (!method->name || !method->type_str ||
        strcmp(method->name, method_name) != 0)
      continue;
    char *specialized = tc_specialize_type_expression(
        reg, class_name, instance_type, method->type_str);
    if (!specialized)
      return NULL;
    Type *signature = my_type_parse_fn_arrow(specialized);
    free(specialized);
    if (!signature)
      return NULL;
    if (signature->kind != TYPE_ARROW) {
      Type *nullary = type_arrow(type_unit(), signature);
      nullary->arrow_is_nullary = true;
      return nullary;
    }
    return signature;
  }
  return NULL;
}

int tc_method_arity(TypeClassRegistry *reg, const char *class_name,
                    const char *method_name) {
  TCClass *class_decl = tc_find_class(reg, class_name);
  if (!class_decl)
    return -1;
  for (int i = 0; i < class_decl->method_count; i++) {
    TCMethod *method = &class_decl->methods[i];
    if (!method->name || !method->type_str ||
        strcmp(method->name, method_name) != 0)
      continue;
    Type *signature = my_type_parse_fn_arrow(method->type_str);
    int arity = 0;
    for (Type *cursor = signature; cursor && cursor->kind == TYPE_ARROW;
         cursor = cursor->arrow_ret)
      arity++;
    type_free(signature);
    return arity;
  }
  return -1;
}

static bool tc_type_expression_mentions(const char *expression,
                                        const char *identifier) {
  size_t length = strlen(identifier);
  for (const char *at = expression; (at = strstr(at, identifier)) != NULL;
       at++) {
    char before = at == expression ? '\0' : at[-1];
    char after = at[length];
    if ((!before || !tc_type_identifier_char(before)) &&
        (!after || !tc_type_identifier_char(after)))
      return true;
  }
  return false;
}

int tc_method_class_argument_index(TypeClassRegistry *reg,
                                   const char *class_name,
                                   const char *method_name) {
  TCClass *class_decl = tc_find_class(reg, class_name);
  if (!class_decl || !class_decl->type_var)
    return -1;
  TCMethod *method = NULL;
  for (int i = 0; i < class_decl->method_count; i++)
    if (class_decl->methods[i].name && class_decl->methods[i].type_str &&
        strcmp(class_decl->methods[i].name, method_name) == 0) {
      method = &class_decl->methods[i];
      break;
    }
  if (!method)
    return -1;

  const char *start = method->type_str;
  int depth = 0;
  int argument_index = 0;
  for (const char *cursor = start;; cursor++) {
    if (*cursor == '(' || *cursor == '[')
      depth++;
    else if (*cursor == ')' || *cursor == ']')
      depth--;
    if (!*cursor)
      break;
    if (depth == 0 && cursor[0] == '-' && cursor[1] == '>') {
      size_t length = (size_t)(cursor - start);
      char *argument = strndup(start, length);
      if (!argument)
        return -1;
      bool mentions_class =
          tc_type_expression_mentions(argument, class_decl->type_var);
      free(argument);
      if (mentions_class)
        return argument_index;
      argument_index++;
      cursor++;
      start = cursor + 1;
    }
  }
  return -1;
}

/// Instance registration
//
// For each method in the instance:
//   1. Compile the lambda body into an LLVM function named
//   __impl_Class_Type_method
//   2. Fill the default implementations for any missing methods
//   3. Build the dictionary struct global __dict_Class_Type and initialize it
//      with pointers to the method functions
//   4. Register each method in the env so (= x y) can be dispatched
//
void tc_register_instance(TypeClassRegistry *reg, AST *ast,
                          CodegenContext *ctx) {
  if (!ast || ast->type != AST_INSTANCE)
    return;

  const char *class_name = ast->instance_decl.class_name;
  const char *type_name = ast->instance_decl.type_name;

  TCClass *c = tc_find_class(reg, class_name);
  if (!c) {
    tc_codegen_error(ctx, MON_DIAG_UNKNOWN_TYPECLASS_INSTANCE, ast,
                     "instance declaration names unknown class '%s'",
                     class_name);
  }

  Type *instance_head = type_from_name(type_name);
  size_t head_var_capacity = strlen(type_name) + 1;
  if (head_var_capacity > INT_MAX)
    tc_codegen_error(ctx, MON_DIAG_TYPECLASS_ALLOCATION_FAILED, ast,
                     "instance type head is too large to inspect");
  int *head_vars = calloc(head_var_capacity, sizeof(*head_vars));
  if (!head_vars) {
    type_free(instance_head);
    tc_codegen_error(ctx, MON_DIAG_TYPECLASS_ALLOCATION_FAILED, ast,
                     "could not inspect instance type variables");
  }
  Substitution *empty_substitution = subst_create();
  if (!empty_substitution) {
    free(head_vars);
    type_free(instance_head);
    tc_codegen_error(ctx, MON_DIAG_TYPECLASS_ALLOCATION_FAILED, ast,
                     "could not allocate instance type-variable analysis");
  }
  int head_var_count = 0;
  infer_free_vars_type(empty_substitution, instance_head, head_vars,
                       &head_var_count, (int)head_var_capacity);
  subst_free(empty_substitution);
  free(head_vars);
  type_free(instance_head);
  bool generic_head = head_var_count > 0;

  /* A batch transaction may preload the same concrete instance from Core
   * before compiling the user's module.  Re-emitting its ABI symbols would
   * produce duplicate linker definitions (and cannot replace the already
   * linked dictionary safely).  Keep the first coherent instance. */
  TCInstance *predeclared = NULL;
  for (int i = 0; i < reg->instance_count; i++) {
    TCInstance *candidate = &reg->instances[i];
    if (!candidate->is_template &&
        strcmp(candidate->class_name, class_name) == 0 &&
        strcmp(candidate->type_name, type_name) == 0) {
      predeclared = candidate;
      break;
    }
  }
  if (predeclared && !predeclared->is_predeclared) {
    if (tc_debug_enabled(ctx, "MONAD_DEBUG_TYPECLASS"))
      fprintf(stderr, "instance %s %s: already registered, reusing it\n",
              class_name, type_name);
    return;
  }

  /* Equations belong to this class, and each family has one definition.
   * Validate before superclass lookup or signature specialization so those
   * consumers cannot disagree about which duplicate equation to use. */
  for (int ai = 0; ai < ast->instance_decl.assoc_count; ai++) {
    const char *name = ast->instance_decl.assoc_names[ai];
    char *family = NULL;
    char *parameters = NULL;
    if (!tc_parse_associated_equation_name(name, &family, &parameters))
      tc_codegen_error(ctx, MON_DIAG_TYPECLASS_ALLOCATION_FAILED, ast,
                       "could not parse associated type equation '%s'", name);
    bool owned = false;
    for (int ci = 0; ci < c->assoc_count; ci++)
      owned |= strcmp(family, c->assoc_types[ci]) == 0;
    if (!owned)
      tc_codegen_error(ctx, MON_DIAG_UNKNOWN_ASSOCIATED_TYPE, ast,
                       "unknown associated type '%s' in instance '%s %s'",
                       family, class_name, type_name);
    for (int previous = 0; previous < ai; previous++) {
      char *previous_family = NULL;
      char *previous_parameters = NULL;
      bool previous_parsed = tc_parse_associated_equation_name(
          ast->instance_decl.assoc_names[previous], &previous_family,
          &previous_parameters);
      bool duplicate = previous_parsed && strcmp(family, previous_family) == 0;
      free(previous_family);
      free(previous_parameters);
      if (duplicate)
        tc_codegen_error(ctx, MON_DIAG_DUPLICATE_ASSOCIATED_TYPE_EQUATION, ast,
                         "duplicate associated type '%s' in instance '%s %s'",
                         family, class_name, type_name);
    }
    free(family);
    free(parameters);
  }

  for (int si = 0; si < c->superclass_count; si++) {
    const char *super_name = c->superclass_names[si];
    const char *argument = c->superclass_type_vars[si];
    const char *super_type = argument;
    const char *associated = NULL;
    char *specialized_super_type = NULL;
    if (strcmp(argument, c->type_var) == 0) {
      super_type = type_name;
    } else {
      for (int ai = 0; ai < c->assoc_count; ai++) {
        if (!tc_is_associated_application(argument, c->assoc_types[ai],
                                          c->type_var))
          continue;
        associated = c->assoc_types[ai];
        super_type = tc_find_associated_equation_value(
            ast->instance_decl.assoc_names, ast->instance_decl.assoc_values,
            ast->instance_decl.assoc_count, associated);
        if (!super_type)
          tc_codegen_error(ctx, MON_DIAG_MISSING_ASSOCIATED_TYPE_EQUATION, ast,
                           "associated type '%s' requires an equation in "
                           "instance '%s %s'",
                           associated, class_name, type_name);
        specialized_super_type = tc_specialize_instance_equations(
            c->type_var, type_name, ast->instance_decl.assoc_names,
            ast->instance_decl.assoc_values, ast->instance_decl.assoc_count,
            super_type);
        if (!specialized_super_type)
          tc_codegen_error(
              ctx, MON_DIAG_UNREDUCIBLE_ASSOCIATED_SUPERCLASS_TYPE, ast,
              "cannot reduce associated superclass type '%s' in instance "
              "'%s %s'",
              super_type, class_name, type_name);
        char *normalized_super_type =
            tc_normalize_parenthesized_atom(specialized_super_type);
        free(specialized_super_type);
        if (!normalized_super_type)
          tc_codegen_error(
              ctx, MON_DIAG_TYPECLASS_ALLOCATION_FAILED, ast,
              "out of memory reducing associated superclass type in '%s %s'",
              class_name, type_name);
        specialized_super_type = normalized_super_type;
        super_type = specialized_super_type;
        break;
      }
    }
    bool supplied_by_context = false;
    for (int ci = 0; ci < ast->instance_decl.constraint_count; ci++) {
      char *specialized_context_type = tc_specialize_instance_equations(
          c->type_var, type_name, ast->instance_decl.assoc_names,
          ast->instance_decl.assoc_values, ast->instance_decl.assoc_count,
          ast->instance_decl.constraint_type_vars[ci]);
      const char *context_type =
          specialized_context_type
              ? specialized_context_type
              : ast->instance_decl.constraint_type_vars[ci];
      char *normalized_context_type =
          tc_normalize_parenthesized_atom(context_type);
      bool matches =
          strcmp(ast->instance_decl.constraint_names[ci], super_name) == 0 &&
          normalized_context_type &&
          strcmp(normalized_context_type, super_type) == 0;
      free(normalized_context_type);
      free(specialized_context_type);
      if (matches) {
        supplied_by_context = true;
        break;
      }
    }
    if (!supplied_by_context &&
        !tc_find_instance(reg, super_name, super_type) &&
        !tc_has_matching_template(reg, super_name, super_type)) {
      tc_codegen_error(ctx, MON_DIAG_MISSING_SUPERCLASS_INSTANCE, ast,
                       "superclass constraint requires instance '%s %s' "
                       "before '%s %s'%s%s",
                       super_name, super_type, class_name, type_name,
                       associated ? "; associated type " : "",
                       associated ? associated : "");
    }
    free(specialized_super_type);
  }

  /* Grow instance registry if needed */
  if (!predeclared && reg->instance_count >= reg->instance_cap) {
    reg->instance_cap *= 2;
    reg->instances =
        realloc(reg->instances, sizeof(TCInstance) * reg->instance_cap);
  }

  TCInstance *inst =
      predeclared ? predeclared : &reg->instances[reg->instance_count++];
  if (predeclared) {
    for (int i = 0; i < inst->assoc_count; i++) {
      free(inst->assoc_names[i]);
      free(inst->assoc_values[i]);
    }
    free(inst->assoc_names);
    free(inst->assoc_values);
  }
  memset(inst, 0, sizeof(*inst));
  inst->class_name = strdup(class_name);
  inst->type_name = strdup(type_name);

  /* Connect associated values */
  inst->assoc_count = ast->instance_decl.assoc_count;
  inst->assoc_names =
      malloc(sizeof(char *) * (inst->assoc_count ? inst->assoc_count : 1));
  inst->assoc_values =
      malloc(sizeof(char *) * (inst->assoc_count ? inst->assoc_count : 1));
  for (int i = 0; i < inst->assoc_count; i++) {
    inst->assoc_names[i] = strdup(ast->instance_decl.assoc_names[i]);
    inst->assoc_values[i] = strdup(ast->instance_decl.assoc_values[i]);
  }
  inst->is_predeclared = false;

  inst->method_count = c->method_count; /* all methods, including defaults */
  inst->method_names = malloc(sizeof(char *) * c->method_count);
  inst->method_funcs = malloc(sizeof(LLVMValueRef) * c->method_count);
  inst->method_symbols = malloc(sizeof(char *) * c->method_count);

  LLVMTypeRef ptr_t = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);

  /* ── Step 0: initialize method name slots only ──────────────────────── */
  for (int mi = 0; mi < c->method_count; mi++) {
    inst->method_names[mi] = strdup(c->methods[mi].name);
    inst->method_funcs[mi] = NULL;
    inst->method_symbols[mi] = NULL;
  }

  /* Constrained instances are dictionary templates and cannot be emitted
   * without their evidence. A constraint-free polymorphic head also retains
   * its source for concrete specialization, but keeps a generic implementation
   * as the fallback when an instance argument is still unresolved. */
  inst->is_template = ast->instance_decl.constraint_count > 0 || generic_head;
  inst->source_ast = inst->is_template ? ast_clone(ast) : NULL;
  if (ast->instance_decl.constraint_count > 0) {
    if (tc_debug_enabled(ctx, "MONAD_DEBUG_TYPECLASS"))
      fprintf(stderr, "Instance template: %s %s (%d constraints, %s head)\n",
              class_name, type_name, ast->instance_decl.constraint_count,
              generic_head ? "polymorphic" : "concrete");
    return;
  }

  /* ── Step 1: compile each explicitly provided method ───────────────── */
  for (int mi = 0; mi < c->method_count; mi++) {
    const char *mname = c->methods[mi].name;

    /* Find this method in the instance declaration */
    AST *body_lam = NULL;
    bool uses_default = false;
    for (int ji = 0; ji < ast->instance_decl.method_count; ji++) {
      if (!ast->instance_decl.method_names[ji])
        continue;
      if (strcmp(ast->instance_decl.method_names[ji], mname) == 0) {
        body_lam = ast->instance_decl.method_bodies[ji];
        break;
      }
    }

    /* Fall back to default implementation if not provided */
    if (!body_lam) {
      for (int di = 0; di < c->default_count; di++) {
        if (strcmp(c->default_names[di], mname) == 0) {
          body_lam = c->default_bodies[di];
          uses_default = true;
          break;
        }
      }
    }

    if (!body_lam) {
      if (tc_debug_enabled(ctx, "MONAD_DEBUG_TYPECLASS"))
        fprintf(stderr,
                "instance %s %s: no implementation for method '%s' "
                "and no default\n",
                class_name, type_name, mname);
      continue;
    }

    /* Build LLVM function name */
    char fn_name[256];
    tc_method_name(class_name, type_name, mname, fn_name, sizeof(fn_name));

    /* Clone the lambda and annotate each param with the concrete
     * instance type so codegen uses typed ABI instead of poly stub */
    AST *typed_lam = ast_clone(body_lam);
    if (uses_default) {
      free(typed_lam->lambda.docstring);
      typed_lam->lambda.docstring = strdup("__monad_typeclass_default__");
    }
    char sig_buf[512];
    snprintf(sig_buf, sizeof(sig_buf), "Fn :: %s", c->methods[mi].type_str);

    /* Apply the exact same rewriting to the implementation signature */
    char *specialized =
        tc_specialize_type_expression(reg, class_name, type_name, sig_buf);
    if (!specialized)
      tc_codegen_error(ctx, MON_DIAG_METHOD_SIGNATURE_SPECIALIZATION_FAILED,
                       ast,
                       "cannot specialize method signature in instance "
                       "'%s %s'",
                       class_name, type_name);
    strcpy(sig_buf, specialized);
    free(specialized);
    if (tc_debug_enabled(ctx, "MONAD_DEBUG_TYPECLASS"))
      fprintf(stderr, "specialized %s %s.%s :: %s\n", class_name, type_name,
              mname, sig_buf);

    /* `Fn ::` is metadata syntax, not part of the arrow grammar.  Strip
     * it before specializing parameter annotations; otherwise the first
     * parameter remains the instance head type even for methods such as
     * showsPrec :: Int -> a -> String -> String. */
    const char *arrow_sig = strstr(sig_buf, "::");
    if (arrow_sig) {
      arrow_sig += 2;
      while (*arrow_sig == ' ' || *arrow_sig == '\t')
        arrow_sig++;
    } else {
      arrow_sig = sig_buf;
    }
    const char *context_arrow = strstr(arrow_sig, "=>");
    if (context_arrow) {
      arrow_sig = context_arrow + 2;
      while (*arrow_sig == ' ' || *arrow_sig == '\t')
        arrow_sig++;
    }
    Type *method_sig = my_type_parse_fn_arrow(arrow_sig);
    Type *t_iter = method_sig;

    for (int pi = 0; pi < typed_lam->lambda.param_count; pi++) {
      /* The specialized class contract is authoritative. The reader's
       * instance lowering may seed every parameter with the head type
       * (`Box`), which is wrong for higher-order parameters such as the
       * mapping function in `(a -> b) -> Box a -> Box b`. */
      if (t_iter && t_iter->kind == TYPE_ARROW) {
        if (t_iter->arrow_param && t_iter->arrow_param->kind != TYPE_UNKNOWN) {
          const char *param_type = type_to_string(t_iter->arrow_param);
          free(typed_lam->lambda.params[pi].type_name);
          if (t_iter->arrow_param->kind == TYPE_ARROW ||
              (t_iter->arrow_param->kind == TYPE_LIST &&
               t_iter->arrow_param->list_count > 1)) {
            char grouped[512];
            snprintf(grouped, sizeof(grouped), "(%s)", param_type);
            typed_lam->lambda.params[pi].type_name = strdup(grouped);
          } else {
            typed_lam->lambda.params[pi].type_name = strdup(param_type);
          }
        }
      } else if (t_iter && t_iter->kind != TYPE_UNKNOWN) {
        free(typed_lam->lambda.params[pi].type_name);
        typed_lam->lambda.params[pi].type_name = strdup(type_to_string(t_iter));
      }
      if (t_iter && t_iter->kind == TYPE_ARROW) {
        t_iter = t_iter->arrow_ret;
      } else {
        t_iter = NULL;
      }
    }
    if (t_iter && t_iter->kind != TYPE_UNKNOWN) {
      free(typed_lam->lambda.return_type);
      const char *return_name = type_to_string(t_iter);
      typed_lam->lambda.return_type =
          t_iter->kind == TYPE_LAYOUT && return_name &&
                  strncmp(return_name, "Coll ", 5) == 0
              ? strdup("Coll")
              : strdup(return_name);
    }

    if (method_sig)
      type_free(method_sig);

    AST *define_node = ast_new_list();

    ast_list_append(define_node, ast_new_symbol("define"));
    ast_list_append(define_node, ast_new_symbol(fn_name));
    ast_list_append(define_node, typed_lam);

    codegen_expr(ctx, define_node);
    ast_free(define_node);

    /* Look up the compiled function */
    LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, fn_name);
    if (!fn) {
      /* Try env lookup — define may have stored it under original name */
      EnvEntry *e = env_lookup(ctx->env, fn_name);
      if (e)
        fn = e->func_ref ? e->func_ref : e->value;
    }
    inst->method_funcs[mi] = fn;
    inst->method_symbols[mi] = strdup(fn_name);

    if (tc_debug_enabled(ctx, "MONAD_TYPECLASS_DEBUG"))
      printf("  compiled method: %s -> %s\n", mname, fn_name);
  }

  /* ── Step 2: build the dictionary global ───────────────────────────── */
  //
  // The dictionary is a global struct of ptr-typed function pointers.
  // Layout matches the order of methods in the class declaration.
  //
  LLVMTypeRef dict_t = tc_dict_type(reg, class_name, ctx);
  if (!dict_t) {
    tc_codegen_error(ctx, MON_DIAG_TYPECLASS_ALLOCATION_FAILED, ast,
                     "out of memory constructing the '%s' instance dictionary",
                     class_name);
  }

  char dict_gname[256];
  tc_dict_name(class_name, type_name, dict_gname, sizeof(dict_gname));

  LLVMValueRef dict_global = LLVMGetNamedGlobal(ctx->module, dict_gname);
  if (!dict_global) {
    dict_global = LLVMAddGlobal(ctx->module, dict_t, dict_gname);
    LLVMSetLinkage(dict_global, LLVMExternalLinkage);
    LLVMSetInitializer(dict_global, LLVMConstNull(dict_t));
  }
  inst->dict_global = dict_global;

  /* Store each method function pointer into the dict struct */
  LLVMTypeRef i32 = LLVMInt32TypeInContext(ctx->context);
  for (int mi = 0; mi < c->method_count; mi++) {
    if (!inst->method_funcs[mi]) {
      if (tc_debug_enabled(ctx, "MONAD_DEBUG_TYPECLASS"))
        fprintf(stderr,
                "instance %s %s: method '%s' has no LLVM function, skipping "
                "dict slot\n",
                class_name, type_name,
                inst->method_names[mi] ? inst->method_names[mi] : "?");
      continue;
    }

    LLVMValueRef fn_ptr =
        LLVMBuildBitCast(ctx->builder, inst->method_funcs[mi], ptr_t, "mptr");
    LLVMValueRef zero = LLVMConstInt(i32, 0, 0);
    LLVMValueRef idx = LLVMConstInt(i32, mi, 0);
    LLVMValueRef idxs[] = {zero, idx};
    LLVMValueRef slot =
        LLVMBuildGEP2(ctx->builder, dict_t, dict_global, idxs, 2, "dict_slot");
    LLVMBuildStore(ctx->builder, fn_ptr, slot);
  }

  /* ── Step 3: register methods in the env ──────────────────────────── */
  //
  // For each method, register it in the env under its plain name (e.g. "=")
  // pointing to the instance's method function. This enables direct dispatch
  // when the type is known at compile time — the most common case.
  //
  // When the type is not known statically (polymorphic call sites), the
  // dictionary must be passed explicitly — that's the next step.
  //
  for (int mi = 0; mi < c->method_count; mi++) {
    if (!inst->method_funcs[mi])
      continue;
    const char *mname = inst->method_names[mi];

    /* Register as ENV_FUNC so direct typed calls work */
    EnvEntry *existing = env_lookup(ctx->env, mname);
    bool is_local_definition =
        existing && existing->source_ast && !existing->module_name;
    bool replace_dispatch_entry =
        existing && tc_is_method(reg, mname) && !is_local_definition;
    if (replace_dispatch_entry) {
      /* Replace the generic inference placeholder (or a previous
       * instance's dispatch trigger) with this implementation's real
       * arity. A user/core definition already occupying the plain name
       * remains lexically authoritative. */
      env_remove(ctx->env, mname);
      existing = NULL;
    }
    if (!existing) {
      int param_count = (int)LLVMCountParams(inst->method_funcs[mi]);
      EnvParam *params =
          malloc(sizeof(EnvParam) * (param_count ? param_count : 1));
      for (int pi = 0; pi < param_count; pi++) {
        params[pi].name = strdup("__arg");
        params[pi].type = type_unknown();
      }
      Type *return_type =
          tc_instance_method_result_type(reg, c->name, type_name, mname);
      if (!return_type)
        return_type = type_unknown();
      env_insert_func(ctx->env, mname, params, param_count, return_type,
                      inst->method_funcs[mi], NULL, NULL);
      EnvEntry *e = env_lookup(ctx->env, mname);
      if (e) {
        e->is_closure_abi = false;
        e->lifted_count = 0;
      }
    }
  }

  if (tc_debug_enabled(ctx, "MONAD_TYPECLASS_DEBUG"))
    printf("Instance: %s %s -> dict %s\n", class_name, type_name, dict_gname);
}

/// Method dispatch
//
// Returns the LLVM function for a specific method in a specific instance.
// Used when the type is known statically at the call site.
//
LLVMValueRef tc_get_method(TypeClassRegistry *reg, const char *class_name,
                           const char *type_name, const char *method_name,
                           CodegenContext *ctx) {
  (void)ctx;
  TCInstance *inst = tc_find_instance(reg, class_name, type_name);
  if (!inst)
    return NULL;

  for (int i = 0; i < inst->method_count; i++) {
    if (strcmp(inst->method_names[i], method_name) == 0)
      return inst->method_funcs[i];
  }
  return NULL;
}

const char *tc_type_name_from_llvm(LLVMValueRef val) {
  if (!val)
    return NULL;
  LLVMTypeRef t = LLVMTypeOf(val);
  LLVMTypeKind k = LLVMGetTypeKind(t);
  if (k == LLVMDoubleTypeKind)
    return "Float";
  if (k == LLVMFloatTypeKind)
    return "Float";
  if (k == LLVMIntegerTypeKind) {
    unsigned w = LLVMGetIntTypeWidth(t);
    if (w == 1)
      return "Bool";
    if (w == 64)
      return "Int";
    if (w == 32)
      return "Int";
  }
  if (k == LLVMPointerTypeKind)
    return NULL; /* could be Vec3 or anything heap-allocated */
  return NULL;
}

LLVMValueRef tc_get_dict(TypeClassRegistry *reg, const char *class_name,
                         const char *type_name, CodegenContext *ctx) {
  TCInstance *inst = tc_find_instance(reg, class_name, type_name);
  if (!inst)
    return NULL;

  /* Re-declare in current module if needed (REPL cross-module) */
  LLVMTypeRef dict_t = tc_dict_type(reg, class_name, ctx);
  if (!dict_t)
    return NULL;

  char dict_gname[256];
  tc_dict_name(class_name, type_name, dict_gname, sizeof(dict_gname));

  LLVMValueRef gv = LLVMGetNamedGlobal(ctx->module, dict_gname);
  if (!gv) {
    gv = LLVMAddGlobal(ctx->module, dict_t, dict_gname);
    LLVMSetLinkage(gv, LLVMExternalLinkage);
  }
  return gv;
}
