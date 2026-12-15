#include "types.h"
#include "compat.h"
#include "reader.h"
#include "reader_syntax.h"
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Type *make_type(TypeKind kind);
static int binding_type_compare(const void *left, const void *right);

static const char *type_find_top_level_union(const char *name) {
  int depth = 0;
  for (const char *p = name; p && *p; p++) {
    if (*p == '(' || *p == '[' || *p == '{') {
      depth++;
    } else if (*p == ')' || *p == ']' || *p == '}') {
      if (depth > 0)
        depth--;
    } else if (*p == '|' && depth == 0) {
      return p;
    }
  }
  return NULL;
}

/* Parametric `|` operands denote tagged Either values; concrete unions retain
 * TYPE_UNION semantics for refinements and narrowing. */
static bool type_is_parametric_sum_member(const Type *type) {
  if (!type)
    return false;
  if (type->kind == TYPE_VAR)
    return true;
  if (type->kind == TYPE_LIST) {
    if (type->list_count <= 0)
      return false;
    for (int i = 0; i < type->list_count; i++)
      if (!type_is_parametric_sum_member(type->list_types[i]))
        return false;
    return true;
  }
  if (type->kind == TYPE_APP)
    return type_is_parametric_sum_member(type->app_arg);
  return false;
}

static const char *type_find_top_level_intersection(const char *name) {
  int depth = 0;
  for (const char *p = name; p && *p; p++) {
    if (*p == '(' || *p == '[' || *p == '{') {
      depth++;
    } else if (*p == ')' || *p == ']' || *p == '}') {
      if (depth > 0)
        depth--;
    } else if (*p == '&' && depth == 0) {
      return p;
    }
  }
  return NULL;
}

static char *type_trim_copy(const char *s) {
  if (!s)
    return strdup("");
  while (*s == ' ' || *s == '\t')
    s++;
  const char *end = s + strlen(s);
  while (end > s && (end[-1] == ' ' || end[-1] == '\t'))
    end--;
  return strndup(s, (size_t)(end - s));
}

static const char *type_find_top_level_arrow(const char *s, const char **after,
                                             char **effect_name) {
  if (after)
    *after = NULL;
  if (effect_name)
    *effect_name = NULL;
  int depth = 0;
  for (const char *p = s; p && *p; p++) {
    if (*p == '(' || *p == '[' || *p == '{') {
      depth++;
    } else if (*p == ')' || *p == ']' || *p == '}') {
      if (depth > 0)
        depth--;
    } else if (depth == 0 && p[0] == '-' && p[1] == '>') {
      if (after)
        *after = p + 2;
      return p;
    } else if (depth == 0 && p[0] == '-') {
      const char *end = strstr(p + 1, "->");
      if (!end || end == p + 1)
        continue;
      bool valid = true;
      for (const char *q = p + 1; q < end; q++)
        if (!(isalnum((unsigned char)*q) || *q == '_' || *q == '.' ||
              *q == '-')) {
          valid = false;
          break;
        }
      if (!valid)
        continue;
      if (effect_name)
        *effect_name = strndup(p + 1, (size_t)(end - p - 1));
      if (after)
        *after = end + 2;
      return p;
    }
  }
  return NULL;
}

static Type *type_parse_arrow_chain(const char *name) {
  const char *after = NULL;
  char *effect_name = NULL;
  const char *arrow = type_find_top_level_arrow(name, &after, &effect_name);
  if (!arrow)
    return NULL;

  char *left_s = strndup(name, (size_t)(arrow - name));
  char *left = type_trim_copy(left_s);
  free(left_s);
  char *right = type_trim_copy(after);

  Type *ret = type_from_name(right);
  free(right);
  if (!ret)
    ret = type_unknown();

  Type *param = type_from_name(left);
  free(left);
  bool nullary = !param;
  if (!param)
    param = type_unknown();

  Type *result = type_arrow(param, ret);
  result->arrow_is_nullary = nullary;
  result->arrow_effect_name = effect_name;
  return result;
}

static Type *type_parse_braced_relation(const char *name) {
  if (!name)
    return NULL;
  char *trimmed = type_trim_copy(name);
  size_t len = strlen(trimmed);
  if (len < 5 || trimmed[0] != '{' || trimmed[len - 1] != '}') {
    free(trimmed);
    return NULL;
  }

  const char *body = trimmed + 1;
  const char *end = trimmed + len - 1;
  const char *arrow = NULL;
  int depth = 0;
  for (const char *p = body; p + 1 < end; p++) {
    if (*p == '(' || *p == '[' || *p == '{')
      depth++;
    else if (*p == ')' || *p == ']' || *p == '}') {
      if (depth > 0)
        depth--;
    } else if (depth == 0 && p[0] == '-' && p[1] == '>') {
      if (arrow) {
        free(trimmed);
        return NULL;
      }
      arrow = p;
      p++;
    }
  }
  if (!arrow) {
    free(trimmed);
    return NULL;
  }

  char *left_raw = strndup(body, (size_t)(arrow - body));
  char *right_raw = strndup(arrow + 2, (size_t)(end - arrow - 2));
  char *left_name = type_trim_copy(left_raw);
  char *right_name = type_trim_copy(right_raw);
  free(left_raw);
  free(right_raw);
  Type *left = type_from_name(left_name);
  Type *right = type_from_name(right_name);
  free(left_name);
  free(right_name);
  free(trimmed);
  if (!left || !right) {
    type_free(left);
    type_free(right);
    return NULL;
  }
  Type *endpoints[] = {left, right};
  Type *relation = type_app("Relation", type_list(endpoints, 2));
  type_free(left);
  type_free(right);
  return relation;
}

static bool type_has_top_level_comma(const char *name) {
  int depth = 0;

  for (const char *p = name; p && *p; p++) {
    if (*p == '(' || *p == '[' || *p == '{') {
      depth++;
      continue;
    }

    if (*p == ')' || *p == ']' || *p == '}') {
      if (depth > 0)
        depth--;
      continue;
    }

    if (depth == 0 && *p == ',')
      return true;
  }

  return false;
}

static Type *type_parse_comma_tuple(const char *name) {
  if (!name || !type_has_top_level_comma(name))
    return NULL;

  Type *t = make_type(TYPE_LIST);
  t->list_count = 0;
  t->list_types = NULL;

  const char *seg_start = name;
  int depth = 0;

  for (const char *p = name;; p++) {
    bool at_end = (*p == '\0');
    bool at_split = false;

    if (!at_end) {
      if (*p == '(' || *p == '[' || *p == '{') {
        depth++;
      } else if (*p == ')' || *p == ']' || *p == '}') {
        if (depth > 0)
          depth--;
      } else if (depth == 0 && *p == ',') {
        at_split = true;
      }
    }

    if (at_end || at_split) {
      char *raw = strndup(seg_start, (size_t)(p - seg_start));
      char *part = type_trim_copy(raw);
      free(raw);

      if (part[0]) {
        Type *elem = type_from_name(part);
        if (!elem)
          elem = type_unknown();

        t->list_count++;
        t->list_types = realloc(t->list_types, sizeof(Type *) * t->list_count);
        t->list_types[t->list_count - 1] = elem;
      }

      free(part);

      if (at_end)
        break;

      seg_start = p + 1;
    }
  }

  if (t->list_count < 2) {
    type_free(t);
    return NULL;
  }

  return t;
}

static bool type_name_is_builtin_constructor(const char *name) {
  return strcmp(name, "Int") == 0 || strcmp(name, "Float") == 0 ||
         strcmp(name, "Char") == 0 || strcmp(name, "Byte") == 0 ||
         strcmp(name, "String") == 0 || strcmp(name, "Hex") == 0 ||
         strcmp(name, "Bin") == 0 || strcmp(name, "Oct") == 0 ||
         strcmp(name, "Keyword") == 0 || strcmp(name, "Symbol") == 0 ||
         strcmp(name, "Ratio") == 0 || strcmp(name, "List") == 0 ||
         strcmp(name, "Arr") == 0 || strcmp(name, "Set") == 0 ||
         strcmp(name, "Map") == 0 || strcmp(name, "Coll") == 0 ||
         strcmp(name, "Fn") == 0 || strcmp(name, "Pointer") == 0 ||
         strcmp(name, "Path") == 0 || strcmp(name, "Escape") == 0 ||
         strcmp(name, "Unit") == 0 || strcmp(name, "Heap") == 0 ||
         strcmp(name, "Any") == 0 || strcmp(name, "Never") == 0;
}

static bool type_alias_target_is_builtin_representation(const char *name) {
  if (!name || type_name_is_builtin_constructor(name))
    return name != NULL;
  static const char *const fixed_width_types[] = {
      "F32", "F64", "F80", "I8",  "U8",   "I16",  "U16",
      "I32", "U32", "I64", "U64", "I128", "U128",
  };
  for (size_t i = 0;
       i < sizeof(fixed_width_types) / sizeof(fixed_width_types[0]); i++)
    if (strcmp(name, fixed_width_types[i]) == 0)
      return true;
  char integer_base[16];
  int integer_policy = INTEGER_OVERFLOW_TRAP;
  return integer_policy_name_parse(name, integer_base, sizeof(integer_base),
                                   &integer_policy);
}

static char **type_split_top_level_space(const char *name, int *out_count) {
  *out_count = 0;
  char **parts = NULL;
  const char *p = name;

  while (p && *p) {
    while (*p == ' ' || *p == '\t')
      p++;
    if (!*p)
      break;

    const char *start = p;
    int depth = 0;
    while (*p) {
      if (*p == '(' || *p == '[' || *p == '{') {
        depth++;
      } else if (*p == ')' || *p == ']' || *p == '}') {
        if (depth > 0)
          depth--;
      } else if (depth == 0 && (*p == ' ' || *p == '\t')) {
        break;
      }
      p++;
    }

    char *raw = strndup(start, (size_t)(p - start));
    if (!raw)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while splitting type application");
    char *part = type_trim_copy(raw);
    free(raw);
    if (!part)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while splitting type application");
    if (part[0]) {
      char **grown = realloc(parts, sizeof(char *) * ((size_t)*out_count + 1));
      if (!grown) {
        free(part);
        for (int i = 0; i < *out_count; i++)
          free(parts[i]);
        free(parts);
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                        "out of memory while splitting type application");
      }
      parts = grown;
      parts[*out_count] = part;
      (*out_count)++;
    } else {
      free(part);
    }
  }

  return parts;
}

static void type_free_split_parts(char **parts, int count) {
  for (int i = 0; i < count; i++)
    free(parts[i]);
  free(parts);
}

static bool type_is_postfix_constructor_name(const char *name) {
  if (!name || !name[0])
    return false;
  return isupper((unsigned char)name[0]) ||
         (islower((unsigned char)name[0]) && name[1] != '\0');
}

static char *type_join_split_parts(char **parts, int count) {
  size_t length = count > 0 ? (size_t)(count - 1) : 0;
  for (int i = 0; i < count; i++)
    length += strlen(parts[i]);
  char *joined = malloc(length + 1);
  if (!joined)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while joining type application");

  char *cursor = joined;
  for (int i = 0; i < count; i++) {
    if (i > 0)
      *cursor++ = ' ';
    size_t part_len = strlen(parts[i]);
    memcpy(cursor, parts[i], part_len);
    cursor += part_len;
  }
  *cursor = '\0';
  return joined;
}

static Type *type_apply_postfix_constructor(const char *constructor,
                                            Type *argument) {
  if (strcmp(constructor, "List") == 0 || strcmp(constructor, "list") == 0) {
    Type *items[] = {argument};
    Type *list = type_list(items, 1);
    type_free(argument);
    return list;
  }
  if (strcmp(constructor, "Arr") == 0 || strcmp(constructor, "array") == 0 ||
      strcmp(constructor, "Array") == 0)
    return type_arr_fat(argument);
  return type_app(constructor, argument);
}

static Type *type_parse_postfix_type_application_parts(char **parts,
                                                       int count) {
  if (count < 2)
    return NULL;

  const char *argument_head = parts[0];
  size_t argument_head_len = strlen(argument_head);
  bool first_is_type_variable = argument_head_len == 1 &&
                                argument_head[0] >= 'a' &&
                                argument_head[0] <= 'z';
  bool first_is_grouped_type = argument_head_len > 2 &&
                               argument_head[0] == '(' &&
                               argument_head[argument_head_len - 1] == ')';
  if (!(first_is_type_variable || first_is_grouped_type) ||
      !type_is_postfix_constructor_name(parts[count - 1]))
    return NULL;

  Type *argument = NULL;
  if (count == 2) {
    argument = type_from_name(parts[0]);
  } else {
    char *argument_name = type_join_split_parts(parts, count - 1);
    argument = type_from_name(argument_name);
    free(argument_name);
  }
  if (!argument)
    argument = type_unknown();
  return type_apply_postfix_constructor(parts[count - 1], argument);
}

static Type *type_parse_postfix_type_application(const char *name) {
  if (type_find_top_level_arrow(name, NULL, NULL))
    return NULL;
  int count = 0;
  char **parts = type_split_top_level_space(name, &count);
  Type *application = type_parse_postfix_type_application_parts(parts, count);
  type_free_split_parts(parts, count);
  return application;
}

static Type *type_parse_type_application(const char *name) {
  int count = 0;
  char **parts = type_split_top_level_space(name, &count);
  if (count < 2) {
    type_free_split_parts(parts, count);
    return NULL;
  }

  Type *postfix_application =
      type_parse_postfix_type_application_parts(parts, count);
  if (postfix_application) {
    type_free_split_parts(parts, count);
    return postfix_application;
  }

  const char *constructor = parts[0];
  size_t constructor_len = strlen(constructor);

  if (constructor_len > 2 && constructor[0] == '(' &&
      constructor[constructor_len - 1] == ')') {
    size_t total = constructor_len;
    for (int i = 1; i < count; i++)
      total += strlen(parts[i]) + 1;
    char *flattened = malloc(total + 1);
    memcpy(flattened, constructor + 1, constructor_len - 2);
    size_t at = constructor_len - 2;
    for (int i = 1; i < count; i++) {
      flattened[at++] = ' ';
      size_t part_len = strlen(parts[i]);
      memcpy(flattened + at, parts[i], part_len);
      at += part_len;
    }
    flattened[at] = '\0';
    Type *applied = type_from_name(flattened);
    free(flattened);
    type_free_split_parts(parts, count);
    return applied;
  }
  if (strcmp(constructor, "Map") == 0 && count == 3) {
    Type *key = type_from_name(parts[1]);
    Type *value = type_from_name(parts[2]);
    Type *map =
        type_map_of(key ? key : type_unknown(), value ? value : type_unknown());
    type_free(key);
    type_free(value);
    type_free_split_parts(parts, count);
    return map;
  }
  bool constructor_variable =
      constructor[0] >= 'a' && constructor[0] <= 'z' && constructor[1] == '\0';
  if (!(constructor[0] >= 'A' && constructor[0] <= 'Z') &&
      !constructor_variable) {
    type_free_split_parts(parts, count);
    return NULL;
  }
  if (!constructor_variable && type_name_is_builtin_constructor(constructor) &&
      !type_nominal_is_registered(constructor)) {
    type_free_split_parts(parts, count);
    return NULL;
  }

  Type *arg = NULL;
  if (count == 2) {
    arg = type_from_name(parts[1]);
    if (!arg)
      arg = type_unknown();
  } else {
    arg = make_type(TYPE_LIST);
    arg->list_count = 0;
    arg->list_types = NULL;
    for (int i = 1; i < count; i++) {
      Type *elem = type_from_name(parts[i]);
      if (!elem)
        elem = type_unknown();
      arg->list_count++;
      arg->list_types =
          realloc(arg->list_types, sizeof(Type *) * arg->list_count);
      arg->list_types[arg->list_count - 1] = elem;
    }
  }

  if (strcmp(constructor, "Bindings") == 0 &&
      (!arg || arg->kind != TYPE_LIST)) {
    Type *single = arg;
    arg = type_list(single ? &single : NULL, single ? 1 : 0);
    type_free(single);
  }
  if (strcmp(constructor, "Bindings") == 0 && arg && arg->kind == TYPE_LIST &&
      arg->list_count > 1) {
    for (int i = 0; i < arg->list_count; i++)
      if (!arg->list_types[i] || arg->list_types[i]->kind != TYPE_APP ||
          !arg->list_types[i]->app_constructor)
        READER_ERROR_ID(MON_DIAG_INTERNAL_INVALID_BINDING_TELESCOPE, 1, 1,
                        "Invalid binding telescope field");
    qsort(arg->list_types, (size_t)arg->list_count, sizeof(Type *),
          binding_type_compare);
  }
  Type *app = type_app(constructor, arg);
  type_free_split_parts(parts, count);
  return app;
}

/// Type alias

MONAD_THREAD_LOCAL TypeAlias *g_aliases;
MONAD_THREAD_LOCAL RefinementEntry *g_refinements;
MONAD_THREAD_LOCAL FiniteTypeSetEntry *g_finite_type_sets;

typedef struct TypeFamilyMember {
  char *base_name;
  char *member_name;
  struct TypeFamilyMember *next;
} TypeFamilyMember;

static MONAD_THREAD_LOCAL char **g_nominal_type_names;
static MONAD_THREAD_LOCAL size_t g_nominal_type_capacity;
static MONAD_THREAD_LOCAL size_t g_nominal_type_count;
/* Builtin.Int explicitly declares a mathematical integer. Merely importing
 * the machine Int namespace must not select that nominal representation. */
static MONAD_THREAD_LOCAL bool g_declared_integer_nominal;
static MONAD_THREAD_LOCAL TypeFamilyMember *g_type_family_members;

/* One state owns one compilation unit's semantic type vocabulary. This is the
 * same isolation principle as LLVMContext, without exposing LLVM or adding a
 * lookup wrapper to code generation:
 * https://llvm.org/doxygen/classllvm_1_1LLVMContext.html
 */
struct TypesPersistentState {
  char **nominals;
  size_t nominal_capacity;
  size_t nominal_count;
  bool declared_integer_nominal;
  TypeFamilyMember *family_members;
  TypeAlias *aliases;
  RefinementEntry *refinements;
  FiniteTypeSetEntry *finite_type_sets;
};
static MONAD_THREAD_LOCAL TypesPersistentState *g_bound_types_state;
static MONAD_THREAD_LOCAL char **g_saved_nominal_type_names;
static MONAD_THREAD_LOCAL size_t g_saved_nominal_type_capacity;
static MONAD_THREAD_LOCAL size_t g_saved_nominal_type_count;
static MONAD_THREAD_LOCAL bool g_saved_declared_integer_nominal;
static MONAD_THREAD_LOCAL TypeFamilyMember *g_saved_type_family_members;
static MONAD_THREAD_LOCAL TypeAlias *g_saved_aliases;
static MONAD_THREAD_LOCAL RefinementEntry *g_saved_refinements;
static MONAD_THREAD_LOCAL FiniteTypeSetEntry *g_saved_finite_type_sets;

TypesPersistentState *types_persistent_state_create(void) {
  return calloc(1, sizeof(TypesPersistentState));
}

void types_persistent_state_destroy(TypesPersistentState *state) {
  if (!state || state == g_bound_types_state)
    return;
  if (!types_persistent_state_enter(state))
    return;
  type_alias_free_all();
  refinement_free_all();
  finite_type_set_free_all();
  types_persistent_state_leave(state);
  free(state);
}

bool types_persistent_state_enter(TypesPersistentState *state) {
  if (!state || g_bound_types_state)
    return false;
  g_saved_nominal_type_names = g_nominal_type_names;
  g_saved_nominal_type_capacity = g_nominal_type_capacity;
  g_saved_nominal_type_count = g_nominal_type_count;
  g_saved_declared_integer_nominal = g_declared_integer_nominal;
  g_saved_type_family_members = g_type_family_members;
  g_saved_aliases = g_aliases;
  g_saved_refinements = g_refinements;
  g_saved_finite_type_sets = g_finite_type_sets;
  g_nominal_type_names = state->nominals;
  g_nominal_type_capacity = state->nominal_capacity;
  g_nominal_type_count = state->nominal_count;
  g_declared_integer_nominal = state->declared_integer_nominal;
  g_type_family_members = state->family_members;
  g_aliases = state->aliases;
  g_refinements = state->refinements;
  g_finite_type_sets = state->finite_type_sets;
  state->nominals = NULL;
  state->nominal_capacity = 0;
  state->nominal_count = 0;
  state->declared_integer_nominal = 0;
  state->family_members = NULL;
  state->aliases = NULL;
  state->refinements = NULL;
  state->finite_type_sets = NULL;
  g_bound_types_state = state;
  return true;
}

void types_persistent_state_leave(TypesPersistentState *state) {
  if (!state || g_bound_types_state != state)
    return;
  state->nominals = g_nominal_type_names;
  state->nominal_capacity = g_nominal_type_capacity;
  state->nominal_count = g_nominal_type_count;
  state->declared_integer_nominal = g_declared_integer_nominal;
  state->family_members = g_type_family_members;
  state->aliases = g_aliases;
  state->refinements = g_refinements;
  state->finite_type_sets = g_finite_type_sets;
  g_nominal_type_names = g_saved_nominal_type_names;
  g_nominal_type_capacity = g_saved_nominal_type_capacity;
  g_nominal_type_count = g_saved_nominal_type_count;
  g_declared_integer_nominal = g_saved_declared_integer_nominal;
  g_type_family_members = g_saved_type_family_members;
  g_aliases = g_saved_aliases;
  g_refinements = g_saved_refinements;
  g_finite_type_sets = g_saved_finite_type_sets;
  g_saved_nominal_type_names = NULL;
  g_saved_nominal_type_capacity = 0;
  g_saved_nominal_type_count = 0;
  g_saved_declared_integer_nominal = 0;
  g_saved_type_family_members = NULL;
  g_saved_aliases = NULL;
  g_saved_refinements = NULL;
  g_saved_finite_type_sets = NULL;
  g_bound_types_state = NULL;
}

static uint32_t nominal_type_hash(const char *name) {
  uint32_t hash = UINT32_C(2166136261);
  for (const unsigned char *byte = (const unsigned char *)name; *byte; byte++) {
    hash ^= *byte;
    hash *= UINT32_C(16777619);
  }
  return hash;
}

static bool nominal_type_index_grow(void) {
  size_t capacity = g_nominal_type_capacity ? g_nominal_type_capacity * 2 : 64;
  if (capacity < g_nominal_type_capacity ||
      capacity > SIZE_MAX / sizeof(*g_nominal_type_names))
    return false;

  char **names = calloc(capacity, sizeof(*names));
  if (!names)
    return false;
  for (size_t i = 0; i < g_nominal_type_capacity; i++) {
    char *name = g_nominal_type_names[i];
    if (!name)
      continue;
    size_t index = nominal_type_hash(name) & (capacity - 1);
    while (names[index])
      index = (index + 1) & (capacity - 1);
    names[index] = name;
  }
  free(g_nominal_type_names);
  g_nominal_type_names = names;
  g_nominal_type_capacity = capacity;
  return true;
}

static size_t nominal_type_index(const char *name, uint32_t hash) {
  size_t index = hash & (g_nominal_type_capacity - 1);
  while (g_nominal_type_names[index] &&
         strcmp(g_nominal_type_names[index], name) != 0)
    index = (index + 1) & (g_nominal_type_capacity - 1);
  return index;
}

bool type_nominal_register(const char *name) {
  if (!name || name[0] < 'A' || name[0] > 'Z')
    return false;
  if (!g_nominal_type_capacity && !nominal_type_index_grow())
    return false;

  uint32_t hash = nominal_type_hash(name);
  size_t index = nominal_type_index(name, hash);
  if (g_nominal_type_names[index])
    return true;

  if (g_nominal_type_count + 1 >
      g_nominal_type_capacity - g_nominal_type_capacity / 4) {
    if (!nominal_type_index_grow())
      return false;
    index = nominal_type_index(name, hash);
  }

  char *copy = strdup(name);
  if (!copy)
    return false;
  g_nominal_type_names[index] = copy;
  g_nominal_type_count++;
  return true;
}

bool type_nominal_declare(const char *name) {
  if (!type_nominal_register(name))
    return false;
  if (strcmp(name, "Int") == 0)
    g_declared_integer_nominal = true;
  return true;
}

bool type_nominal_is_registered(const char *name) {
  if (!name || !g_nominal_type_capacity)
    return false;
  size_t index = nominal_type_index(name, nominal_type_hash(name));
  return g_nominal_type_names[index] != NULL;
}

bool type_family_member_register(const char *base_name,
                                 const char *member_name) {
  if (!base_name || !*base_name || !member_name || !*member_name)
    return false;
  if (strcmp(base_name, member_name) == 0)
    return true;
  if (type_name_is_subtype(member_name, base_name))
    return true;
  if (type_name_is_subtype(base_name, member_name))
    return false;
  for (TypeFamilyMember *member = g_type_family_members; member;
       member = member->next)
    if (strcmp(member->base_name, base_name) == 0 &&
        strcmp(member->member_name, member_name) == 0)
      return true;
  TypeFamilyMember *member = calloc(1, sizeof(*member));
  if (!member)
    return false;
  member->base_name = strdup(base_name);
  member->member_name = strdup(member_name);
  if (!member->base_name || !member->member_name) {
    free(member->base_name);
    free(member->member_name);
    free(member);
    return false;
  }
  member->next = g_type_family_members;
  g_type_family_members = member;
  type_nominal_register(base_name);
  return true;
}

const char *type_family_member_at(const char *base_name, size_t index) {
  if (!base_name)
    return NULL;
  for (TypeFamilyMember *member = g_type_family_members; member;
       member = member->next) {
    if (strcmp(member->base_name, base_name) == 0) {
      if (index == 0)
        return member->member_name;
      index--;
    }
  }
  return NULL;
}

static void type_alias_parameters_free(TypeAlias *alias) {
  if (!alias)
    return;
  for (size_t i = 0; i < alias->parameter_count; i++)
    free(alias->parameters[i]);
  free(alias->parameters);
  alias->parameters = NULL;
  alias->parameter_count = 0;
}

void type_alias_register_parameterized(const char *alias_name,
                                       const char *const *parameters,
                                       size_t parameter_count,
                                       const char *target_name) {
  if (!alias_name || !target_name || (parameter_count && !parameters))
    return;

  TypeAlias *alias = NULL;
  for (TypeAlias *a = g_aliases; a; a = a->next) {
    if (strcmp(a->alias_name, alias_name) == 0) {
      alias = a;
      break;
    }
  }
  if (!alias) {
    alias = calloc(1, sizeof(*alias));
    if (!alias)
      return;
    alias->alias_name = strdup(alias_name);
    if (!alias->alias_name) {
      free(alias);
      return;
    }
    alias->next = g_aliases;
    g_aliases = alias;
  }

  char *target_copy = strdup(target_name);
  char **parameter_copies =
      parameter_count ? calloc(parameter_count, sizeof(*parameter_copies))
                      : NULL;
  if (!target_copy || (parameter_count && !parameter_copies)) {
    free(target_copy);
    free(parameter_copies);
    return;
  }
  for (size_t i = 0; i < parameter_count; i++) {
    parameter_copies[i] = strdup(parameters[i]);
    if (!parameter_copies[i]) {
      for (size_t j = 0; j < i; j++)
        free(parameter_copies[j]);
      free(parameter_copies);
      free(target_copy);
      return;
    }
  }

  free(alias->target_name);
  type_alias_parameters_free(alias);
  alias->target_name = target_copy;
  alias->parameters = parameter_copies;
  alias->parameter_count = parameter_count;
  alias->transparent = false;
}

void type_alias_register(const char *alias_name, const char *target_name) {
  type_alias_register_parameterized(alias_name, NULL, 0, target_name);
}

static bool type_alias_identifier_byte(unsigned char byte) {
  return byte >= 0x80 || isalnum(byte) || byte == '_' || byte == '\'' ||
         byte == '?' || byte == '!' || byte == '-';
}

static int type_alias_parameter_index(const TypeAlias *alias, const char *start,
                                      size_t length) {
  if (!alias)
    return -1;
  for (size_t i = 0; i < alias->parameter_count; i++)
    if (strlen(alias->parameters[i]) == length &&
        memcmp(alias->parameters[i], start, length) == 0)
      return (int)i;
  return -1;
}

static bool type_alias_argument_needs_grouping(const char *argument) {
  int depth = 0;
  for (const char *at = argument; at && *at; at++) {
    if (*at == '(' || *at == '[' || *at == '{')
      depth++;
    else if (*at == ')' || *at == ']' || *at == '}') {
      if (depth > 0)
        depth--;
    } else if (depth == 0 && isspace((unsigned char)*at)) {
      return true;
    }
  }
  return false;
}

char *type_alias_expand_application(const char *type_expression) {
  if (!type_expression)
    return NULL;

  int part_count = 0;
  char **parts = type_split_top_level_space(type_expression, &part_count);
  if (part_count < 2) {
    type_free_split_parts(parts, part_count);
    return NULL;
  }

  TypeAlias *alias = NULL;
  for (TypeAlias *candidate = g_aliases; candidate;
       candidate = candidate->next) {
    if (candidate->parameter_count &&
        strcmp(candidate->alias_name, parts[0]) == 0 &&
        candidate->parameter_count == (size_t)(part_count - 1)) {
      alias = candidate;
      break;
    }
  }
  if (!alias) {
    type_free_split_parts(parts, part_count);
    return NULL;
  }

  size_t capacity = strlen(alias->target_name) + 1;
  for (size_t i = 0; i < alias->parameter_count; i++) {
    size_t argument_len = strlen(parts[i + 1]);
    size_t occurrences = 0;
    const char *at = alias->target_name;
    while (*at) {
      if (type_alias_identifier_byte((unsigned char)*at)) {
        const char *start = at++;
        while (*at && type_alias_identifier_byte((unsigned char)*at))
          at++;
        if (type_alias_parameter_index(alias, start, (size_t)(at - start)) ==
            (int)i)
          occurrences++;
      } else {
        at++;
      }
    }
    if (occurrences > (SIZE_MAX - capacity) / (argument_len + 2)) {
      type_free_split_parts(parts, part_count);
      return NULL;
    }
    capacity += occurrences * (argument_len + 2);
  }

  char *expanded = malloc(capacity);
  if (!expanded) {
    type_free_split_parts(parts, part_count);
    return NULL;
  }
  size_t used = 0;
  const char *at = alias->target_name;
  while (*at) {
    if (type_alias_identifier_byte((unsigned char)*at)) {
      const char *start = at++;
      while (*at && type_alias_identifier_byte((unsigned char)*at))
        at++;
      int index =
          type_alias_parameter_index(alias, start, (size_t)(at - start));
      if (index >= 0) {
        const char *argument = parts[index + 1];
        size_t argument_len = strlen(argument);
        bool grouped = type_alias_argument_needs_grouping(argument);
        if (grouped)
          expanded[used++] = '(';
        memcpy(expanded + used, argument, argument_len);
        used += argument_len;
        if (grouped)
          expanded[used++] = ')';
      } else {
        size_t token_len = (size_t)(at - start);
        memcpy(expanded + used, start, token_len);
        used += token_len;
      }
    } else {
      expanded[used++] = *at++;
    }
  }
  expanded[used] = '\0';
  type_free_split_parts(parts, part_count);
  return expanded;
}

void type_alias_free_all(void) {
  TypeAlias *a = g_aliases;
  while (a) {
    TypeAlias *next = a->next;
    free(a->alias_name);
    free(a->target_name);
    type_alias_parameters_free(a);
    free(a);
    a = next;
  }
  g_aliases = NULL;
  while (g_type_family_members) {
    TypeFamilyMember *next = g_type_family_members->next;
    free(g_type_family_members->base_name);
    free(g_type_family_members->member_name);
    free(g_type_family_members);
    g_type_family_members = next;
  }
  for (size_t i = 0; i < g_nominal_type_capacity; i++)
    free(g_nominal_type_names[i]);
  free(g_nominal_type_names);
  g_nominal_type_names = NULL;
  g_nominal_type_capacity = 0;
  g_nominal_type_count = 0;
  g_declared_integer_nominal = 0;
}

bool integer_policy_name_parse(const char *name, char *base_name,
                               size_t base_name_size, int *overflow_policy) {
  static const char *bases[] = {"U8",  "I8",  "U16",  "I16",  "U32", "I32",
                                "U64", "I64", "U128", "I128", NULL};
  if (!name || !base_name || base_name_size == 0)
    return false;
  for (size_t i = 0; bases[i]; i++) {
    size_t n = strlen(bases[i]);
    if (strncmp(name, bases[i], n) != 0)
      continue;
    const char *suffix = name + n;
    int policy;
    if (*suffix == '\0')
      policy = INTEGER_OVERFLOW_TRAP;
    else if (strcmp(suffix, "Wrap") == 0)
      policy = INTEGER_OVERFLOW_WRAP;
    else if (strcmp(suffix, "Sat") == 0)
      policy = INTEGER_OVERFLOW_SATURATE;
    else if (strcmp(suffix, "Check") == 0)
      policy = INTEGER_OVERFLOW_CHECKED;
    else
      continue;
    snprintf(base_name, base_name_size, "%s", bases[i]);
    if (overflow_policy)
      *overflow_policy = policy;
    return true;
  }
  return false;
}

/// Refinement type

static bool finite_member_from_ast(const AST *ast, FiniteTypeMember *out) {
  memset(out, 0, sizeof(*out));
  if (!ast)
    return false;
  switch (ast->type) {
  case AST_SYMBOL:
    out->kind = FINITE_MEMBER_SYMBOL;
    out->spelling = strdup(ast->symbol);
    return true;
  case AST_NUMBER:
    out->kind = FINITE_MEMBER_NUMBER;
    out->number = ast->number;
    out->spelling = strdup(ast->literal_str ? ast->literal_str : "0");
    return true;
  case AST_STRING:
    out->kind = FINITE_MEMBER_STRING;
    out->spelling = strdup(ast->string ? ast->string : "");
    return true;
  case AST_CHAR: {
    out->kind = FINITE_MEMBER_CHAR;
    out->character = (unsigned int)(unsigned char)ast->character;
    char buf[32];
    snprintf(buf, sizeof(buf), "'%c'", ast->character);
    out->spelling = strdup(buf);
    return true;
  }
  case AST_KEYWORD:
    out->kind = FINITE_MEMBER_KEYWORD;
    out->spelling = strdup(ast->keyword);
    return true;
  default:
    return false;
  }
}

static bool finite_members_equal(const FiniteTypeMember *a,
                                 const FiniteTypeMember *b) {
  if (a->kind != b->kind)
    return false;
  if (a->kind == FINITE_MEMBER_NUMBER)
    return a->number == b->number;
  if (a->kind == FINITE_MEMBER_CHAR)
    return a->character == b->character;
  return strcmp(a->spelling, b->spelling) == 0;
}

static bool finite_type_set_register_members(const char *name,
                                             FiniteTypeMember *members,
                                             size_t member_count) {
  if (!name || !members || member_count == 0)
    return false;
  for (size_t i = 0; i < member_count; i++)
    for (size_t j = 0; j < i; j++)
      if (finite_members_equal(&members[i], &members[j]))
        return false;

  for (FiniteTypeSetEntry *existing = g_finite_type_sets; existing;
       existing = existing->next) {
    if (strcmp(existing->name, name) == 0) {
      if (existing->member_count != member_count)
        return false;
      for (size_t i = 0; i < member_count; i++)
        if (!finite_members_equal(&existing->members[i], &members[i]))
          return false;
      return true;
    }
  }

  FiniteTypeSetEntry *e = calloc(1, sizeof(*e));
  e->name = strdup(name);
  e->members = calloc(member_count, sizeof(*e->members));
  e->member_count = member_count;
  for (size_t i = 0; i < member_count; i++) {
    e->members[i] = members[i];
    e->members[i].spelling = strdup(members[i].spelling);
  }
  e->next = g_finite_type_sets;
  g_finite_type_sets = e;
  return true;
}

bool finite_type_set_register(const char *name, const char **members,
                              size_t member_count) {
  FiniteTypeMember *converted = calloc(member_count, sizeof(*converted));
  for (size_t i = 0; i < member_count; i++) {
    converted[i].kind = FINITE_MEMBER_SYMBOL;
    converted[i].spelling = (char *)members[i];
  }
  bool ok = finite_type_set_register_members(name, converted, member_count);
  free(converted);
  return ok;
}

bool finite_type_set_register_ast(const char *name, AST **members,
                                  size_t member_count) {
  FiniteTypeMember *converted = calloc(member_count, sizeof(*converted));
  bool valid = member_count > 0;
  for (size_t i = 0; valid && i < member_count; i++)
    valid = finite_member_from_ast(members[i], &converted[i]);
  bool ok =
      valid && finite_type_set_register_members(name, converted, member_count);
  for (size_t i = 0; i < member_count; i++)
    free(converted[i].spelling);
  free(converted);
  return ok;
}

const FiniteTypeSetEntry *finite_type_set_lookup(const char *name) {
  if (!name)
    return NULL;
  for (FiniteTypeSetEntry *e = g_finite_type_sets; e; e = e->next)
    if (strcmp(e->name, name) == 0)
      return e;
  return NULL;
}

bool finite_type_set_is_integer_family(const FiniteTypeSetEntry *entry) {
  if (!entry || entry->member_count == 0)
    return false;
  for (size_t i = 0; i < entry->member_count; i++) {
    const char *member = entry->members[i].spelling;
    int width = 0;
    bool is_signed = false;
    if (!member || (strcmp(member, "Int") != 0 &&
                    !parse_int_type(member, 0, 0, &width, &is_signed)))
      return false;
  }
  return true;
}

const FiniteTypeSetEntry *finite_type_set_lookup_member(const char *member,
                                                        size_t *ordinal) {
  if (!member)
    return NULL;
  for (FiniteTypeSetEntry *e = g_finite_type_sets; e; e = e->next)
    for (size_t i = 0; i < e->member_count; i++)
      if (e->members[i].kind == FINITE_MEMBER_SYMBOL &&
          strcmp(e->members[i].spelling, member) == 0) {
        if (ordinal)
          *ordinal = i;
        return e;
      }
  return NULL;
}

size_t finite_type_set_member_type_count(const char *member) {
  if (!member)
    return 0;
  size_t count = 0;
  for (FiniteTypeSetEntry *e = g_finite_type_sets; e; e = e->next)
    for (size_t i = 0; i < e->member_count; i++)
      if (e->members[i].kind == FINITE_MEMBER_SYMBOL &&
          strcmp(e->members[i].spelling, member) == 0) {
        count++;
        break;
      }
  return count;
}

bool finite_type_set_contains_symbol(const char *name, const char *member,
                                     size_t *ordinal) {
  const FiniteTypeSetEntry *finite = finite_type_set_lookup(name);
  if (!finite || !member)
    return false;
  for (size_t i = 0; i < finite->member_count; i++) {
    if (finite->members[i].kind == FINITE_MEMBER_SYMBOL &&
        strcmp(finite->members[i].spelling, member) == 0) {
      if (ordinal)
        *ordinal = i;
      return true;
    }
  }
  return false;
}

const FiniteTypeSetEntry *finite_type_set_lookup_literal(const AST *member,
                                                         size_t *ordinal) {
  FiniteTypeMember needle;
  if (!finite_member_from_ast(member, &needle))
    return NULL;
  for (FiniteTypeSetEntry *e = g_finite_type_sets; e; e = e->next)
    for (size_t i = 0; i < e->member_count; i++)
      if (finite_members_equal(&e->members[i], &needle)) {
        if (ordinal)
          *ordinal = i;
        free(needle.spelling);
        return e;
      }
  free(needle.spelling);
  return NULL;
}

bool finite_type_set_contains_literal(const char *name, const AST *member,
                                      size_t *ordinal) {
  const FiniteTypeSetEntry *finite = finite_type_set_lookup(name);
  FiniteTypeMember needle;
  if (!finite || !finite_member_from_ast(member, &needle))
    return false;
  for (size_t i = 0; i < finite->member_count; i++) {
    if (finite_members_equal(&finite->members[i], &needle)) {
      if (ordinal)
        *ordinal = i;
      free(needle.spelling);
      return true;
    }
  }
  free(needle.spelling);
  return false;
}

void finite_type_set_free_all(void) {
  FiniteTypeSetEntry *e = g_finite_type_sets;
  while (e) {
    FiniteTypeSetEntry *next = e->next;
    for (size_t i = 0; i < e->member_count; i++)
      free(e->members[i].spelling);
    free(e->members);
    free(e->name);
    free(e);
    e = next;
  }
  g_finite_type_sets = NULL;
}

void refinement_register(const char *name, const char *pred_name,
                         const char *base_type, void *pred_ast,
                         const char *var) {
  RefinementEntry *e = malloc(sizeof(RefinementEntry));
  e->name = strdup(name);
  e->pred_name = strdup(pred_name);
  e->base_type = strdup(base_type);
  e->predicate_ast = pred_ast ? ast_clone((AST *)pred_ast) : NULL;
  e->var = var ? strdup(var) : NULL;
  e->next = g_refinements;
  g_refinements = e;
}

const char *refinement_pred_name(const char *type_name) {
  for (RefinementEntry *e = g_refinements; e; e = e->next)
    if (strcmp(e->name, type_name) == 0)
      return e->pred_name;
  return NULL;
}

static const char *type_alias_target_name(const char *type_name) {
  if (!type_name)
    return NULL;
  for (TypeAlias *a = g_aliases; a; a = a->next)
    if (a->alias_name && strcmp(a->alias_name, type_name) == 0)
      return a->target_name;
  return NULL;
}

bool type_alias_is_registered(const char *type_name) {
  return type_alias_target_name(type_name) != NULL;
}

bool type_alias_is_parameterized(const char *type_name) {
  if (!type_name)
    return false;
  for (TypeAlias *alias = g_aliases; alias; alias = alias->next)
    if (alias->alias_name && strcmp(alias->alias_name, type_name) == 0)
      return alias->parameter_count > 0;
  return false;
}

void type_alias_mark_transparent(const char *alias_name) {
  if (!alias_name)
    return;
  for (TypeAlias *alias = g_aliases; alias; alias = alias->next) {
    if (alias->alias_name && strcmp(alias->alias_name, alias_name) == 0) {
      if (alias->parameter_count == 0)
        alias->transparent = true;
      return;
    }
  }
}

bool type_alias_is_transparent(const char *alias_name) {
  if (!alias_name)
    return false;
  for (TypeAlias *alias = g_aliases; alias; alias = alias->next)
    if (alias->alias_name && strcmp(alias->alias_name, alias_name) == 0)
      return alias->transparent && alias->parameter_count == 0;
  return false;
}

bool type_alias_target_head_matches(const char *alias_name,
                                    const char *target_name) {
  if (!alias_name || !target_name)
    return false;
  for (TypeAlias *alias = g_aliases; alias; alias = alias->next) {
    if (!alias->alias_name || strcmp(alias->alias_name, alias_name) != 0 ||
        !alias->target_name)
      continue;
    const char *head_end = alias->target_name;
    while (*head_end && !isspace((unsigned char)*head_end) &&
           *head_end != '(' && *head_end != ')' && *head_end != '[' &&
           *head_end != ']' && *head_end != '{' && *head_end != '}' &&
           *head_end != ',')
      head_end++;
    size_t head_length = (size_t)(head_end - alias->target_name);
    return strlen(target_name) == head_length &&
           memcmp(alias->target_name, target_name, head_length) == 0;
  }
  return false;
}

static const char *refinement_base_name(const char *type_name) {
  if (!type_name)
    return NULL;
  for (RefinementEntry *e = g_refinements; e; e = e->next)
    if (e->name && strcmp(e->name, type_name) == 0)
      return e->base_type;
  return NULL;
}

static bool numeric_type_info(const char *name, bool *is_int, bool *is_unsigned,
                              int *width, bool *is_float) {
  if (!name)
    return false;
  *is_int = false;
  *is_unsigned = false;
  *width = 0;
  *is_float = false;

  if (strcmp(name, "Int") == 0) {
    *is_int = true;
    *width = 64;
    return true;
  }
  if (strcmp(name, "Byte") == 0 || strcmp(name, "U8") == 0) {
    *is_int = true;
    *is_unsigned = true;
    *width = 8;
    return true;
  }
  if (strcmp(name, "Hex") == 0 || strcmp(name, "Bin") == 0 ||
      strcmp(name, "Oct") == 0) {
    *is_int = true;
    *width = 64;
    return true;
  }
  if ((name[0] == 'U' || name[0] == 'I') && name[1] >= '1' && name[1] <= '9') {
    char *end = NULL;
    long parsed = strtol(name + 1, &end, 10);
    if (end && *end == '\0' && parsed > 0 && parsed <= 128) {
      *is_int = true;
      *is_unsigned = name[0] == 'U';
      *width = (int)parsed;
      return true;
    }
  }
  if (strcmp(name, "Float") == 0) {
    *is_float = true;
    *width = 64;
    return true;
  }
  if (strcmp(name, "F32") == 0) {
    *is_float = true;
    *width = 32;
    return true;
  }
  if (strcmp(name, "F80") == 0) {
    *is_float = true;
    *width = 80;
    return true;
  }

  return false;
}

bool type_name_is_subtype(const char *sub_name, const char *sup_name) {
  if (!sub_name || !sup_name)
    return false;
  if (strcmp(sub_name, "Never") == 0 || strcmp(sup_name, "Any") == 0)
    return true;
  if (strcmp(sub_name, "Any") == 0 || strcmp(sup_name, "Never") == 0)
    return false;
  if (strcmp(sub_name, sup_name) == 0)
    return true;

  const char *base = refinement_base_name(sub_name);
  if (base && type_name_is_subtype(base, sup_name))
    return true;

  const char *alias = type_alias_target_name(sub_name);
  if (alias && strcmp(alias, sub_name) != 0 &&
      type_name_is_subtype(alias, sup_name))
    return true;
  for (TypeFamilyMember *member = g_type_family_members; member;
       member = member->next)
    if (strcmp(member->member_name, sub_name) == 0 &&
        type_name_is_subtype(member->base_name, sup_name))
      return true;

  bool sub_int, sub_unsigned, sub_float;
  bool sup_int, sup_unsigned, sup_float;
  int sub_width, sup_width;
  if (numeric_type_info(sub_name, &sub_int, &sub_unsigned, &sub_width,
                        &sub_float) &&
      numeric_type_info(sup_name, &sup_int, &sup_unsigned, &sup_width,
                        &sup_float)) {
    if (sub_float || sup_float) {
      if (sub_float && sup_float)
        return sub_width <= sup_width || strcmp(sup_name, "Float") == 0;
      return false;
    }
    if (sub_int && sup_int) {
      if (strcmp(sup_name, "Int") == 0)
        return true;
      if (sub_unsigned == sup_unsigned)
        return sub_width <= sup_width;
    }
  }

  return false;
}

bool type_is_subtype(Type *sub, Type *sup) {
  if (!sub || !sup)
    return false;
  if (types_equal(sub, sup))
    return true;
  if (sub->kind == TYPE_NEVER || sup->kind == TYPE_ANY)
    return true;
  if (sub->kind == TYPE_ANY || sup->kind == TYPE_NEVER)
    return false;
  if (sup->kind == TYPE_INTERSECTION) {
    for (int i = 0; i < sup->list_count; i++)
      if (!type_is_subtype(sub, sup->list_types[i]))
        return false;
    return true;
  }
  if (sub->kind == TYPE_INTERSECTION) {
    for (int i = 0; i < sub->list_count; i++)
      if (type_is_subtype(sub->list_types[i], sup))
        return true;
    return false;
  }
  if (sup->kind == TYPE_OPTIONAL) {
    if (sub->kind == TYPE_NIL)
      return true;
    if (sub->kind == TYPE_OPTIONAL)
      return type_is_subtype(sub->element_type, sup->element_type);
    return type_is_subtype(sub, sup->element_type);
  }
  if (sup->kind == TYPE_UNION) {
    if (sub->kind == TYPE_OPTIONAL) {
      Type nil_type = {.kind = TYPE_NIL};
      bool covered = type_is_subtype(sub->element_type, sup) &&
                     type_is_subtype(&nil_type, sup);
      return covered;
    }
    if (sub->kind == TYPE_UNION) {
      for (int i = 0; i < sub->list_count; i++) {
        bool covered = false;
        for (int j = 0; j < sup->list_count; j++)
          if (type_is_subtype(sub->list_types[i], sup->list_types[j])) {
            covered = true;
            break;
          }
        if (!covered)
          return false;
      }
      return true;
    }
    for (int i = 0; i < sup->list_count; i++)
      if (type_is_subtype(sub, sup->list_types[i]))
        return true;
    return false;
  }
  if (sub->kind == TYPE_OPTIONAL)
    return false;
  if (sub->kind == TYPE_UNION) {
    for (int i = 0; i < sub->list_count; i++)
      if (!type_is_subtype(sub->list_types[i], sup))
        return false;
    return true;
  }
  return type_name_is_subtype(type_to_string(sub), type_to_string(sup));
}

void refinement_free_all(void) {
  RefinementEntry *e = g_refinements;
  while (e) {
    RefinementEntry *n = e->next;
    free(e->name);
    free(e->pred_name);
    free(e->base_type);
    free(e->var);
    ast_free(e->predicate_ast);
    free(e);
    e = n;
  }
  g_refinements = NULL;
}

/* Statically evaluate a simple predicate AST against a numeric constant.
 * Returns 1 (true), 0 (false), or -1 (cannot evaluate statically).     */
static int static_eval_pred(AST *pred, const char *var, double val) {
  if (!pred)
    return -1;

  /* (op lhs rhs) */
  if (pred->type == AST_LIST && pred->list.count == 3 &&
      pred->list.items[0]->type == AST_SYMBOL) {
    const char *op = pred->list.items[0]->symbol;
    AST *lhs = pred->list.items[1];
    AST *rhs = pred->list.items[2];

    double lv, rv;

    /* Evaluate lhs */
    if (lhs->type == AST_NUMBER) {
      lv = lhs->number;
    } else if (lhs->type == AST_SYMBOL && strcmp(lhs->symbol, var) == 0) {
      lv = val;
    } else if (lhs->type == AST_LIST) {
      /* nested expression like (% x 2) */
      int r = static_eval_pred(lhs, var, val);
      if (r == -1)
        return -1;
      lv = (double)r;
    } else
      return -1;

    /* Evaluate rhs */
    if (rhs->type == AST_NUMBER) {
      rv = rhs->number;
    } else if (rhs->type == AST_SYMBOL && strcmp(rhs->symbol, var) == 0) {
      rv = val;
    } else if (rhs->type == AST_LIST) {
      int r = static_eval_pred(rhs, var, val);
      if (r == -1)
        return -1;
      rv = (double)r;
    } else
      return -1;

    /* For arithmetic ops, return the value not bool */
    if (strcmp(op, "%") == 0 || strcmp(op, "mod") == 0)
      return (int)((long long)lv % (long long)rv);
    if (strcmp(op, "+") == 0)
      return (int)(lv + rv);
    if (strcmp(op, "-") == 0)
      return (int)(lv - rv);
    if (strcmp(op, "*") == 0)
      return (int)(lv * rv);

    /* Comparison ops return 0 or 1 */
    if (strcmp(op, "=") == 0)
      return lv == rv ? 1 : 0;
    if (strcmp(op, "!=") == 0)
      return lv != rv ? 1 : 0;
    if (strcmp(op, ">") == 0)
      return lv > rv ? 1 : 0;
    if (strcmp(op, ">=") == 0)
      return lv >= rv ? 1 : 0;
    if (strcmp(op, "<") == 0)
      return lv < rv ? 1 : 0;
    if (strcmp(op, "<=") == 0)
      return lv <= rv ? 1 : 0;

    /* Logical ops */
    if (strcmp(op, "and") == 0) {
      int lr = static_eval_pred(lhs, var, val);
      int rr = static_eval_pred(rhs, var, val);
      if (lr == -1 || rr == -1)
        return -1;
      return (lr && rr) ? 1 : 0;
    }
    if (strcmp(op, "or") == 0) {
      int lr = static_eval_pred(lhs, var, val);
      int rr = static_eval_pred(rhs, var, val);
      if (lr == -1 || rr == -1)
        return -1;
      return (lr || rr) ? 1 : 0;
    }
    return -1;
  }

  /* (not expr) */
  if (pred->type == AST_LIST && pred->list.count == 2 &&
      pred->list.items[0]->type == AST_SYMBOL &&
      strcmp(pred->list.items[0]->symbol, "not") == 0) {
    int r = static_eval_pred(pred->list.items[1], var, val);
    if (r == -1)
      return -1;
    return r ? 0 : 1;
  }

  /* bare variable */
  if (pred->type == AST_SYMBOL && strcmp(pred->symbol, var) == 0)
    return val != 0 ? 1 : 0;

  /* bare number */
  if (pred->type == AST_NUMBER)
    return pred->number != 0 ? 1 : 0;

  /* function call: (Name? arg) — look up refinement predicate recursively */
  if (pred->type == AST_LIST && pred->list.count == 2 &&
      pred->list.items[0]->type == AST_SYMBOL) {
    const char *fname = pred->list.items[0]->symbol;
    AST *arg = pred->list.items[1];

    /* Evaluate the argument */
    double arg_val;
    if (arg->type == AST_NUMBER) {
      arg_val = arg->number;
    } else if (arg->type == AST_SYMBOL && strcmp(arg->symbol, var) == 0) {
      arg_val = val;
    } else {
      int r = static_eval_pred(arg, var, val);
      if (r == -1)
        return -1;
      arg_val = (double)r;
    }

    /* Strip trailing '?' to get refinement name: "Even?" -> "Even" */
    size_t flen = strlen(fname);
    if (flen > 1 && fname[flen - 1] == '?') {
      char rname[256];
      size_t copy_len = flen - 1;
      if (copy_len >= sizeof(rname))
        copy_len = sizeof(rname) - 1;
      memcpy(rname, fname, copy_len);
      rname[copy_len] = '\0';
      /* Look up in refinement registry */
      int r = refinement_check_literal(rname, arg_val, NULL);
      if (r != -1)
        return r;
    }
    return -1;
  }

  return -1; /* cannot evaluate statically */
}

int refinement_check_literal(const char *type_name, double val,
                             const char **out_pred_src) {
  /* Walk alias chain, stopping as soon as we hit a refinement entry */
  const char *name = type_name;
  char buf[256];
  for (int depth = 0; depth < 32; depth++) {
    /* Direct refinement lookup */
    for (RefinementEntry *e = g_refinements; e; e = e->next) {
      if (strcmp(e->name, name) == 0) {
        if (out_pred_src)
          *out_pred_src = e->pred_name;
        if (!e->predicate_ast)
          return -1;
        return static_eval_pred(e->predicate_ast, e->var, val);
      }
    }
    /* Not a refinement — try one alias step */
    bool stepped = false;
    for (TypeAlias *a = g_aliases; a; a = a->next) {
      if (strcmp(a->alias_name, name) == 0) {
        strncpy(buf, a->target_name, sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';
        name = buf;
        stepped = true;
        break;
      }
    }
    if (!stepped)
      break;
  }
  return -1;
}

typedef struct {
  int64_t minimum;
  int64_t maximum;
} TypeArrayDimension;

static Type *type_array_dimension(Type *element, TypeArrayDimension dimension) {
  if (dimension.maximum == dimension.minimum)
    return type_arr(element, dimension.minimum);

  Type *array = type_arr_fat(element);
  array->arr_min_size = dimension.minimum;
  array->arr_max_size = dimension.maximum;
  return array;
}

// Resolve a name to a Type*, checking aliases after builtins.
// Always returns a fresh allocation (or NULL if unknown).
static Type *type_parse_fixed_shape(const char *name) {
  if (!name)
    return NULL;

  char *trimmed = type_trim_copy(name);
  if (!trimmed)
    return NULL;
  size_t len = strlen(trimmed);
  if (len > 1 && trimmed[len - 1] == '?') {
    char *inner_name = strndup(trimmed, len - 1);
    Type *inner = inner_name ? type_parse_fixed_shape(inner_name) : NULL;
    free(inner_name);
    if (inner) {
      free(trimmed);
      return type_optional(inner);
    }
  }
  if (len < 4) {
    free(trimmed);
    return NULL;
  }

  bool legacy_brackets = trimmed[0] == '[' && trimmed[len - 1] == ']';
  if (legacy_brackets && strchr(trimmed + 1, '[')) {
    free(trimmed);
    return NULL;
  }
  const char *shape_start = trimmed;
  const char *shape_end = NULL;
  const char *element_start = NULL;
  const char *element_end = NULL;

  if (legacy_brackets) {
    shape_start++;
    shape_end = trimmed + len - 1;
    element_start = shape_end;
  } else {
    const char *open = strchr(trimmed, '[');
    if (!open || trimmed[len - 1] != ']' || open == trimmed) {
      free(trimmed);
      return NULL;
    }
    shape_end = open;
    element_start = open + 1;
    element_end = trimmed + len - 1;
  }

  /* Hex literals such as 0x4 remain ordinary type names, not dimensions. */
  if (shape_end - shape_start >= 2 && shape_start[0] == '0' &&
      (shape_start[1] == 'x' || shape_start[1] == 'X')) {
    free(trimmed);
    return NULL;
  }

  size_t max_dims = (size_t)(shape_end - shape_start) / 2 + 1;
  TypeArrayDimension *dims = malloc(max_dims * sizeof(*dims));
  if (!dims) {
    free(trimmed);
    return NULL;
  }

  size_t dim_count = 0;
  const char *p = shape_start;
  while (p < shape_end && (*p == ' ' || *p == '\t'))
    p++;
  while (p < shape_end) {
    TypeArrayDimension dimension = {0, -1};
    if (*p == '?') {
      p++;
    } else if (shape_end - p >= 2 && p[0] == '.' && p[1] == '.') {
      p += 2;
      if (p < shape_end && *p >= '0' && *p <= '9') {
        errno = 0;
        char *after = NULL;
        long long maximum = strtoll(p, &after, 10);
        if (errno || after == p || maximum < 0)
          goto invalid;
        dimension.maximum = (int64_t)maximum;
        p = after;
      }
    } else if (*p >= '0' && *p <= '9') {
      errno = 0;
      char *after = NULL;
      long long minimum = strtoll(p, &after, 10);
      if (errno || after == p || minimum < 0)
        goto invalid;
      dimension.minimum = (int64_t)minimum;
      dimension.maximum = dimension.minimum;
      p = after;
      if (shape_end - p >= 2 && p[0] == '.' && p[1] == '.') {
        p += 2;
        dimension.maximum = -1;
        if (p < shape_end && *p >= '0' && *p <= '9') {
          errno = 0;
          long long maximum = strtoll(p, &after, 10);
          if (errno || after == p || maximum < dimension.minimum)
            goto invalid;
          dimension.maximum = (int64_t)maximum;
          p = after;
        }
      } else if (minimum == 0) {
        goto invalid;
      }
    } else {
      goto invalid;
    }

    if (dim_count == max_dims)
      goto invalid;
    dims[dim_count++] = dimension;

    while (p < shape_end && (*p == ' ' || *p == '\t'))
      p++;
    if (p < shape_end && *p == 'x') {
      p++;
      while (p < shape_end && (*p == ' ' || *p == '\t'))
        p++;
      if (p == shape_end)
        goto invalid;
      continue;
    }
    if (p == shape_end) {
      if (legacy_brackets)
        goto invalid;
      break;
    }
    if (legacy_brackets) {
      element_start = p;
      element_end = shape_end;
      break;
    }
    goto invalid;
  }

  if (dim_count == 0 || (p < shape_end && element_start == shape_end))
    goto invalid;

  if (legacy_brackets && (!element_start || element_start == shape_end)) {
    while (p < shape_end && (*p == ' ' || *p == '\t'))
      p++;
    element_start = p;
    element_end = shape_end;
  }
  if (!element_start || !element_end || element_start >= element_end)
    goto invalid;

  char *element_name =
      strndup(element_start, (size_t)(element_end - element_start));
  if (!element_name)
    goto invalid;
  char *element_trimmed = type_trim_copy(element_name);
  free(element_name);
  Type *element = element_trimmed ? type_from_name(element_trimmed) : NULL;
  free(element_trimmed);
  if (!element)
    goto invalid;

  for (size_t i = dim_count; i > 0; i--)
    element = type_array_dimension(element, dims[i - 1]);
  if (dim_count > 1) {
    for (Type *axis = element; axis && axis->kind == TYPE_ARR;
         axis = axis->arr_element_type)
      axis->arr_is_matrix = true;
  }
  free(dims);
  free(trimmed);
  return element;

invalid:
  free(dims);
  free(trimmed);
  return NULL;
}

static Type *type_parse_bounded_array(const char *name) {
  if (!name)
    return NULL;
  char *trimmed = type_trim_copy(name);
  if (!trimmed)
    return NULL;

  const char *p = trimmed;
  int64_t minimum = 0;
  int64_t maximum = -1;
  bool dynamic_sugar = *p == '?';
  if (dynamic_sugar) {
    p++;
  } else if (p[0] == '.' && p[1] == '.') {
    p += 2;
  } else {
    if (*p < '0' || *p > '9') {
      free(trimmed);
      return NULL;
    }
    errno = 0;
    char *after = NULL;
    long long parsed = strtoll(p, &after, 10);
    if (errno || after == p || parsed < 0) {
      free(trimmed);
      return NULL;
    }
    minimum = (int64_t)parsed;
    p = after;
    if (p[0] != '.' || p[1] != '.') {
      free(trimmed);
      return NULL;
    }
    p += 2;
  }
  while (*p == ' ' || *p == '\t')
    p++;

  if (!dynamic_sugar && *p >= '0' && *p <= '9') {
    errno = 0;
    char *after = NULL;
    long long parsed = strtoll(p, &after, 10);
    if (errno || after == p || parsed < minimum) {
      free(trimmed);
      return NULL;
    }
    maximum = (int64_t)parsed;
    p = after;
    while (*p == ' ' || *p == '\t')
      p++;
  }

  if (*p != '[') {
    free(trimmed);
    return NULL;
  }
  const char *element_start = p + 1;
  const char *end = trimmed + strlen(trimmed);
  if (end == element_start || end[-1] != ']') {
    free(trimmed);
    return NULL;
  }
  const char *element_end = end - 1;
  char *element_name =
      strndup(element_start, (size_t)(element_end - element_start));
  char *element_trimmed = element_name ? type_trim_copy(element_name) : NULL;
  free(element_name);
  Type *element = element_trimmed ? type_from_name(element_trimmed) : NULL;
  free(element_trimmed);
  free(trimmed);
  if (!element)
    return NULL;

  if (maximum == minimum)
    return type_arr(element, minimum);
  Type *array = type_arr_fat(element);
  array->arr_min_size = minimum;
  array->arr_max_size = maximum;
  return array;
}

Type *type_from_name(const char *name) {
  if (!name)
    return NULL;

  Type *bounded_array = type_parse_bounded_array(name);
  if (bounded_array)
    return bounded_array;

  Type *fixed_shape = type_parse_fixed_shape(name);
  if (fixed_shape)
    return fixed_shape;

  /* `IO T` is surface syntax for the latent IO arrow `-io-> T`.
   * Keep this as a type-level desugaring, before ordinary type application
   * parsing, so inference, effect validation, and code generation all see
   * the canonical arrow representation.  In particular, `IO ()` means the
   * same thing as `-io-> ()`, not an application of a type constructor named
   * IO. */
  const char *io_payload = name;
  while (*io_payload == ' ' || *io_payload == '\t')
    io_payload++;
  if (strncmp(io_payload, "IO", 2) == 0 &&
      (io_payload[2] == ' ' || io_payload[2] == '\t')) {
    io_payload += 2;
    while (*io_payload == ' ' || *io_payload == '\t')
      io_payload++;
    if (*io_payload) {
      size_t payload_len = strlen(io_payload);
      char *canonical = malloc(payload_len + 8);
      if (!canonical)
        return NULL;
      snprintf(canonical, payload_len + 8, "-io-> %s", io_payload);
      Type *io_type = type_from_name(canonical);
      free(canonical);
      return io_type;
    }
  }

  /* Braced relation notation is structural language syntax.  Recognize it
   * before user-extensible type-syntax expansion, whose brace handlers are
   * intended for finite/range notations and must not capture `a -> b`. */
  Type *relation_type = type_parse_braced_relation(name);
  if (relation_type)
    return relation_type;

  char integer_base[16];
  int integer_policy = INTEGER_OVERFLOW_TRAP;
  if (integer_policy_name_parse(name, integer_base, sizeof(integer_base),
                                &integer_policy) &&
      strcmp(name, integer_base) != 0) {
    Type *base = type_from_name(integer_base);
    if (!base)
      return NULL;
    base->integer_overflow = integer_policy;
    if (integer_policy == INTEGER_OVERFLOW_CHECKED)
      return type_optional(base);
    return base;
  }

  char *notation_expansion = reader_type_syntax_expand(name);
  if (notation_expansion) {
    Type *expanded = type_from_name(notation_expansion);
    free(notation_expansion);
    return expanded;
  }

  char *trimmed_name = type_trim_copy(name);
  if (!trimmed_name)
    return NULL;
  if (trimmed_name[0] == '\0') {
    free(trimmed_name);
    return NULL;
  }
  if (strcmp(trimmed_name, name) != 0) {
    Type *t = type_from_name(trimmed_name);
    free(trimmed_name);
    return t;
  }
  free(trimmed_name);

  char *parameterized_alias = type_alias_expand_application(name);
  if (parameterized_alias) {
    if (strcmp(parameterized_alias, name) != 0) {
      Type *expanded = type_from_name(parameterized_alias);
      free(parameterized_alias);
      return expanded;
    }
    /* Module qualification can reduce an imported type alias to its own
     * short application (for example, Maybe A -> Maybe A). That is the
     * nominal application already in scope, not a rewrite step. Let the
     * ordinary application parser resolve it instead of recursing forever. */
    free(parameterized_alias);
  }

  /* `List a` is the prefix spelling of the same collection type accepted by
   * `[a]`. The shipped List module normally supplies a definitional alias,
   * but core signatures may use List without importing that presentation
   * module. Keep the builtin spelling structural rather than parsing the
   * tokens as a tuple such as `((), a)`. */
  if (strncmp(name, "List ", 5) == 0) {
    Type *element = type_from_name(name + 5);
    if (!element)
      return NULL;
    Type *list = type_coll();
    list->element_type = element;
    return list;
  }
  if (strncmp(name, "Coll ", 5) == 0 && strncmp(name, "Coll :: ", 8) != 0) {
    Type *element = type_from_name(name + 5);
    if (!element)
      return NULL;
    Type *collection = type_coll();
    collection->element_type = element;
    return collection;
  }

  const char *constraint_arrow = strstr(name, "=>");
  if (constraint_arrow) {
    Type *t = type_from_name(constraint_arrow + 2);
    if (t)
      return t;
  }

  size_t len = strlen(name);

  bool spaced_unit = len >= 2 && name[0] == '(' && name[len - 1] == ')';
  for (size_t i = 1; spaced_unit && i + 1 < len; i++)
    spaced_unit = name[i] == ' ' || name[i] == '\t';
  if (strcmp(name, "()") == 0 || strcmp(name, "Unit") == 0 || spaced_unit)
    return type_unit();

  /* Postfix optionality binds to the complete preceding type expression.
   * Recognize it before application parsing so `(a, e s) ?` does not become
   * a strict tuple whose final application argument happens to be `?`. */
  if (len > 1 && name[len - 1] == '?') {
    char *inner_name = strndup(name, len - 1);
    char *trimmed_inner = type_trim_copy(inner_name);
    Type *inner = type_from_name(trimmed_inner);
    free(trimmed_inner);
    free(inner_name);
    if (inner)
      return type_optional(inner);
  }

  /* Relation braces contain an arrow, but it is an endpoint separator,
   * not a callable arrow.  This must precede ordinary arrow parsing so
   * every annotation path agrees with the reader's {a -> b} syntax. */
  Type *arrow_type = type_parse_arrow_chain(name);
  if (arrow_type)
    return arrow_type;

  /* A named dependent parameter is still an ordinary value parameter to HM.
   * Retain its domain and erase only the binder name: parsing `(gamma : Scope)`
   * as a tuple invents extra constructor arguments and gives callbacks the
   * wrong type. The dependent checker retains the binding and its indices. */
  if (len > 2 && name[0] == '(' && name[len - 1] == ')') {
    const char *colon = NULL;
    int depth = 0;
    bool multiple_colons = false;
    for (const char *at = name + 1; at < name + len - 1; at++) {
      if (*at == '(' || *at == '[' || *at == '{')
        depth++;
      else if (*at == ')' || *at == ']' || *at == '}')
        depth--;
      else if (*at == ':' && depth == 0) {
        if (colon) {
          multiple_colons = true;
          break;
        }
        colon = at;
      }
    }
    if (colon && !multiple_colons && colon + 1 < name + len - 1 &&
        colon[1] != ':') {
      const char *binder_start = name + 1;
      const char *binder_end = colon;
      while (binder_start < binder_end && isspace((unsigned char)*binder_start))
        binder_start++;
      while (binder_end > binder_start &&
             isspace((unsigned char)binder_end[-1]))
        binder_end--;
      bool valid_binder =
          binder_start < binder_end &&
          (islower((unsigned char)*binder_start) || *binder_start == '_');
      for (const char *at = binder_start; valid_binder && at < binder_end; at++)
        if (!(isalnum((unsigned char)*at) || *at == '_' || *at == '-' ||
              *at == '?' || *at == '!'))
          valid_binder = false;
      if (valid_binder) {
        const char *type_start = colon + 1;
        const char *type_end = name + len - 1;
        while (type_start < type_end && isspace((unsigned char)*type_start))
          type_start++;
        while (type_end > type_start && isspace((unsigned char)type_end[-1]))
          type_end--;
        char *type_name = strndup(type_start, (size_t)(type_end - type_start));
        Type *parameter_type = type_name ? type_from_name(type_name) : NULL;
        free(type_name);
        if (parameter_type)
          return parameter_type;
      }
    }
  }

  if (len > 2 && name[0] == '(' && name[len - 1] == ')') {
    int depth = 0;
    bool wraps_all = true;
    for (size_t i = 0; i < len; i++) {
      if (name[i] == '(')
        depth++;
      else if (name[i] == ')') {
        depth--;
        if (depth == 0 && i + 1 < len) {
          wraps_all = false;
          break;
        }
      }
    }
    if (wraps_all) {
      char *inner = strndup(name + 1, len - 2);
      Type *grouped = inner ? type_from_name(inner) : NULL;
      free(inner);
      bool grouped_either = grouped && grouped->kind == TYPE_APP &&
                            grouped->app_constructor &&
                            strcmp(grouped->app_constructor, "Either") == 0;
      if (grouped &&
          (grouped->kind == TYPE_UNION || grouped->kind == TYPE_INTERSECTION))
        return grouped;
      if (grouped_either)
        return grouped;
      type_free(grouped);
    }
  }

  const char *union_separator = type_find_top_level_union(name);
  if (union_separator) {
    Type **members = NULL;
    int member_count = 0;
    bool parametric_sum = true;
    const char *start = name;
    int depth = 0;
    for (const char *p = name;; p++) {
      bool at_end = *p == '\0';
      bool at_separator = !at_end && *p == '|' && depth == 0;
      if (!at_end && !at_separator) {
        if (*p == '(' || *p == '[' || *p == '{')
          depth++;
        else if (*p == ')' || *p == ']' || *p == '}') {
          if (depth > 0)
            depth--;
        }
      }
      if (at_end || at_separator) {
        char *raw = strndup(start, (size_t)(p - start));
        char *part = raw ? type_trim_copy(raw) : NULL;
        free(raw);
        Type *member = part && *part ? type_from_name(part) : NULL;
        free(part);
        if (!member) {
          for (int i = 0; i < member_count; i++)
            type_free(members[i]);
          free(members);
          return NULL;
        }
        if (!type_is_parametric_sum_member(member))
          parametric_sum = false;
        Type **grown =
            realloc(members, (size_t)(member_count + 1) * sizeof(*members));
        if (!grown) {
          type_free(member);
          for (int i = 0; i < member_count; i++)
            type_free(members[i]);
          free(members);
          return NULL;
        }
        members = grown;
        members[member_count++] = member;
        if (at_end)
          break;
        start = p + 1;
      }
    }
    if (member_count == 2 && parametric_sum) {
      Type *arguments = make_type(TYPE_LIST);
      if (!arguments) {
        for (int i = 0; i < member_count; i++)
          type_free(members[i]);
        free(members);
        return NULL;
      }
      arguments->list_types = members;
      arguments->list_count = member_count;
      return type_app("Either", arguments);
    }
    Type *result = type_union(members, member_count);
    for (int i = 0; i < member_count; i++)
      type_free(members[i]);
    free(members);
    return result;
  }

  const char *intersection_separator = type_find_top_level_intersection(name);
  if (intersection_separator) {
    Type **members = NULL;
    int member_count = 0;
    const char *start = name;
    int depth = 0;
    for (const char *p = name;; p++) {
      bool at_end = *p == '\0';
      bool at_separator = !at_end && *p == '&' && depth == 0;
      if (!at_end && !at_separator) {
        if (*p == '(' || *p == '[' || *p == '{')
          depth++;
        else if (*p == ')' || *p == ']' || *p == '}') {
          if (depth > 0)
            depth--;
        }
      }
      if (at_end || at_separator) {
        char *raw = strndup(start, (size_t)(p - start));
        char *part = raw ? type_trim_copy(raw) : NULL;
        free(raw);
        Type *member = part && *part ? type_from_name(part) : NULL;
        free(part);
        if (!member) {
          for (int i = 0; i < member_count; i++)
            type_free(members[i]);
          free(members);
          return NULL;
        }
        Type **grown =
            realloc(members, (size_t)(member_count + 1) * sizeof(*members));
        if (!grown) {
          type_free(member);
          for (int i = 0; i < member_count; i++)
            type_free(members[i]);
          free(members);
          return NULL;
        }
        members = grown;
        members[member_count++] = member;
        if (at_end)
          break;
        start = p + 1;
      }
    }
    Type *result = type_intersection(members, member_count);
    for (int i = 0; i < member_count; i++)
      type_free(members[i]);
    free(members);
    return result;
  }

  Type *comma_tuple = type_parse_comma_tuple(name);
  if (comma_tuple)
    return comma_tuple;

  Type *parsed_app = type_parse_type_application(name);
  if (parsed_app)
    return parsed_app;

  if (len > 1 && name[0] == '*') {
    const char *inner_name = name + 1;
    Type *inner_type = type_from_name(inner_name);
    if (!inner_type) {
      inner_type = type_layout_ref(inner_name);
    }
    return type_ptr(inner_type);
  }

  if (len == 1 && name[0] >= 'a' && name[0] <= 'z') {
    return type_var(2000 + (name[0] - 'a'));
  }

  /* Parenthesized type application: (Maybe a) is grouping, not the
   * list/tuple spelling below. Wisp/desugar can preserve ADT applications
   * with these parens in lambda annotations. */
  if (len > 2 && name[0] == '(' && name[len - 1] == ')') {
    const char *inner_start = name + 1;
    size_t inner_len = len - 2;
    while (inner_len > 0 && (*inner_start == ' ' || *inner_start == '\t')) {
      inner_start++;
      inner_len--;
    }
    while (inner_len > 0 && (inner_start[inner_len - 1] == ' ' ||
                             inner_start[inner_len - 1] == '\t')) {
      inner_len--;
    }

    char *inner_name = strndup(inner_start, inner_len);
    char *trimmed_inner = type_trim_copy(inner_name);
    free(inner_name);
    Type *inner_application =
        type_parse_postfix_type_application(trimmed_inner);
    if (inner_application) {
      free(trimmed_inner);
      return inner_application;
    }
    Type *inner_arrow = type_parse_arrow_chain(trimmed_inner);
    free(trimmed_inner);
    if (inner_arrow)
      return inner_arrow;

    if (inner_len > 0 && inner_start[0] >= 'A' && inner_start[0] <= 'Z') {
      int depth = 0;
      bool has_top_level_space = false;
      for (size_t i = 0; i < inner_len; i++) {
        char c = inner_start[i];
        if (c == '(' || c == '[' || c == '{')
          depth++;
        else if (c == ')' || c == ']' || c == '}')
          depth--;
        else if ((c == ' ' || c == '\t') && depth == 0) {
          has_top_level_space = true;
          break;
        }
      }
      if (has_top_level_space) {
        char *inner_name = strndup(inner_start, inner_len);
        Type *inner_type = type_from_name(inner_name);
        free(inner_name);
        if (inner_type)
          return inner_type;
      }
    }
  }

  // Parenthesized product: (T1 T2 ...) or comma tuple spelling.
  // A single parenthesized type (T) is grouping, not a unary product.
  if (len > 1 && name[0] == '(' && name[len - 1] == ')') {
    char *inner_name = strndup(name + 1, len - 2);
    Type *t = make_type(TYPE_LIST);
    t->list_count = 0;
    t->list_types = NULL;

    bool has_top_level_comma = false;
    int scan_depth = 0;
    for (char *q = inner_name; *q; q++) {
      if (*q == '(' || *q == '[' || *q == '{')
        scan_depth++;
      else if (*q == ')' || *q == ']' || *q == '}')
        scan_depth--;
      else if (*q == ',' && scan_depth == 0) {
        has_top_level_comma = true;
        break;
      }
    }

    char *p = inner_name;
    while (*p) {
      while (*p == ' ' || *p == '\t' || (has_top_level_comma && *p == ','))
        p++;
      if (!*p)
        break;

      char *start = p;
      int depth = 0;
      while (*p) {
        if (*p == '(' || *p == '[' || *p == '{')
          depth++;
        if (*p == ')' || *p == ']' || *p == '}')
          depth--;
        if (depth == 0) {
          if (has_top_level_comma && *p == ',')
            break;
          if (!has_top_level_comma && (*p == ' ' || *p == '\t'))
            break;
        }
        p++;
      }
      char *end = p;
      while (end > start && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
      char *elem_str = strndup(start, end - start);
      Type *elem_t = type_from_name(elem_str);
      if (!elem_t)
        elem_t = type_unknown();
      free(elem_str);

      t->list_count++;
      t->list_types = realloc(t->list_types, t->list_count * sizeof(Type *));
      t->list_types[t->list_count - 1] = elem_t;
      if (has_top_level_comma && *p == ',')
        p++;
    }
    free(inner_name);

    if (t->list_count == 1) {
      Type *only = t->list_types[0];
      free(t->list_types);
      free(t);
      return only;
    }

    return t;
  }

  // Bracketed type syntax:
  //   [T] = abstract collection of T in type annotations.
  // Fixed dimensions use [N T] / [NxM T] or N[T] / NxM[T], parsed above
  // into nested TYPE_ARR nodes. Unshaped arrays may use Arr annotations.
  if (len > 2 && name[0] == '[' && name[len - 1] == ']') {
    char *inner_name = strndup(name + 1, len - 2);
    char *trimmed_inner = type_trim_copy(inner_name);
    free(inner_name);

    Type *inner = type_from_name(trimmed_inner);
    free(trimmed_inner);

    Type *t = type_coll();
    t->element_type = inner ? inner : type_unknown();
    return t;
  }

  // Compound types (parsed dynamically from string annotations)
  if (strncmp(name, "Fn :: ", 6) == 0) {
    /* Fn :: (Int -> Int) — parse and return the full arrow type chain.
     * Codegen treats TYPE_ARROW params the same as TYPE_FN for closures. */
    Type *arrow = type_parse_fn_arrow(name);
    return arrow ? arrow : type_fn(NULL, 0, NULL);
  }
  if (strncmp(name, "Pointer :: ", 11) == 0) {
    const char *inner_name = name + 11;
    Type *inner_type = type_from_name(inner_name);
    if (!inner_type) {
      /* Treat undefined inner types as opaque C structs for FFI */
      inner_type = type_layout_ref(inner_name);
    }
    return type_ptr(inner_type);
  }

  if (strncmp(name, "Coll :: ", 8) == 0) {
    const char *inner_name = name + 8;
    Type *inner_type = type_from_name(inner_name);
    Type *t = type_coll();
    t->element_type = inner_type ? inner_type : type_unknown();
    return t;
  }

  /* Mat is the source-level family for compiler-owned shaped values.
   * Its scalar parameter is shared with the uppercase T spelling used by
   * Mat's generic method signatures; concrete extents remain array evidence. */
  if (strcmp(name, "Mat") == 0) {
    Type *mat = type_layout_ref("Mat");
    mat->element_type = type_from_name("t");
    return mat;
  }

  /* Reader brace sugar elaborates `{a}`/`{Key}` to `Set a`/`Set Key`.
   * Keep that canonical spelling as a first-class type application instead
   * of letting effectful HM signatures fall back to an unknown parameter. */
  if (strncmp(name, "Set ", 4) == 0) {
    const char *inner_name = name + 4;
    Type *inner_type = type_from_name(inner_name);
    Type *t = type_set_of(inner_type ? inner_type : type_unknown());
    return t;
  }

  if (strncmp(name, "Arr :: ", 7) == 0) {
    char buf[256];
    strncpy(buf, name + 7, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *delim = strstr(buf, " :: ");
    if (delim) {
      *delim = '\0';
      Type *elem_type = type_from_name(buf);
      int64_t size = (int64_t)strtoll(delim + 4, NULL, 10);
      return type_arr(elem_type, size);
    } else {
      Type *elem_type = type_from_name(buf);
      return type_arr_fat(elem_type);
    }
  }

  if (strcmp(name, "Any") == 0)
    return make_type(TYPE_ANY);
  if (strcmp(name, "Never") == 0)
    return make_type(TYPE_NEVER);

  const FiniteTypeSetEntry *finite = finite_type_set_lookup(name);
  if (finite) {
    /* A set whose inhabitants are integer representation types is a
     * compile-time union constraint.  It shares Int's calling convention;
     * concrete widths are retained at construction and coerced at calls. */
    if (finite_type_set_is_integer_family(finite))
      return type_int();
    return type_finite_set(finite->name, finite->member_count);
  }

  /*
   * Refinement annotations use their representation type during HM
   * inference. Bootstrap types such as String and Coll keep their concrete
   * runtime representation even when core supplies a refinement predicate
   * for the public type.
   */
  const char *transparent_alias_target =
      type_alias_is_transparent(name) ? type_alias_target_name(name) : NULL;
  bool transparent_builtin_alias =
      transparent_alias_target &&
      !type_alias_target_is_builtin_representation(transparent_alias_target);
  if (!type_name_is_builtin_constructor(name) || transparent_builtin_alias) {
    const char *refinement_base = refinement_base_name(name);
    if (refinement_base && strcmp(refinement_base, name) != 0)
      return type_from_name(refinement_base);

    for (TypeAlias *a = g_aliases; a; a = a->next) {
      if (a->parameter_count == 0 && strcmp(a->alias_name, name) == 0) {
        static int alias_resolution_depth = 0;
        if (alias_resolution_depth >= 32)
          return NULL;
        alias_resolution_depth++;
        Type *t = type_from_name(a->target_name);
        alias_resolution_depth--;
        if (t)
          return t;
        break;
      }
    }
  }

  /* Namespace publication preserves builtin representations. Builtin.Int's
   * explicitly declared pos/negsuc family is a nominal pointer, never I64.
   * Set/Map retain their canonical collection ABI even when core declares
   * a type-constructor placeholder for their source-level vocabulary. */
  if (type_nominal_is_registered(name) &&
      (!type_name_is_builtin_constructor(name) ||
       (g_declared_integer_nominal && strcmp(name, "Int") == 0)))
    return type_layout_ref(name);

  /* `Nat` is part of the compiler's core type vocabulary. Some foundational
   * modules refer to it without importing the surface alias module; retain
   * that nominal name until an imported definitional alias can resolve it. */
  if (strcmp(name, "Nat") == 0)
    return type_layout_ref(name);

  /* A single uppercase source variable is the capitalized spelling of the
   * corresponding HM variable. Registered nominal names were handled above,
   * so this does not turn declared one-letter types into variables. */
  if (name[0] >= 'A' && name[0] <= 'Z' && name[1] == '\0') {
    char variable[2] = {(char)(name[0] - 'A' + 'a'), '\0'};
    return type_from_name(variable);
  }

  // Built-in types first
  if (strcmp(name, "Int") == 0)
    return type_int();
  if (strcmp(name, "Float") == 0)
    return type_float();
  if (strcmp(name, "Char") == 0)
    return type_char();
  if (strcmp(name, "Byte") == 0)
    return type_byte();
  if (strcmp(name, "String") == 0)
    return type_string();
  if (strcmp(name, "Hex") == 0)
    return type_hex();
  if (strcmp(name, "Bin") == 0)
    return type_bin();
  if (strcmp(name, "Oct") == 0)
    return type_oct();
  if (strcmp(name, "Keyword") == 0)
    return type_keyword();
  if (strcmp(name, "Symbol") == 0)
    return type_symbol();
  if (strcmp(name, "Ratio") == 0)
    return type_ratio();
  if (strcmp(name, "List") == 0)
    return type_list(NULL, 0);
  if (strcmp(name, "Arr") == 0)
    return type_arr_fat(NULL);
  if (strcmp(name, "Set") == 0)
    return type_set();
  if (strcmp(name, "Map") == 0)
    return type_map();
  if (strcmp(name, "Coll") == 0)
    return type_coll();
  if (strcmp(name, "F32") == 0)
    return type_f32();
  if (strcmp(name, "I8") == 0)
    return type_i8();
  if (strcmp(name, "U8") == 0)
    return type_u8();
  if (strcmp(name, "I16") == 0)
    return type_i16();
  if (strcmp(name, "U16") == 0)
    return type_u16();
  if (strcmp(name, "I32") == 0)
    return type_i32();
  if (strcmp(name, "U32") == 0)
    return type_u32();
  if (strcmp(name, "I64") == 0)
    return type_i64();
  if (strcmp(name, "U64") == 0)
    return type_u64();
  if (strcmp(name, "I128") == 0)
    return type_i128();
  if (strcmp(name, "U128") == 0)
    return type_u128();
  if (strcmp(name, "Fn") == 0)
    return type_fn(NULL, 0, NULL);
  if (strcmp(name, "Pointer") == 0)
    return type_ptr(NULL);
  if (strcmp(name, "F80") == 0)
    return type_f80();
  if (strcmp(name, "Path") == 0)
    return type_path();
  if (strcmp(name, "Escape") == 0)
    return type_escape();
  if (strcmp(name, "Unit") == 0)
    return type_unit();
  if (strcmp(name, "Nil") == 0 || strcmp(name, "nil") == 0)
    return type_nil();
  if (strcmp(name, "Heap") == 0)
    return type_arr_heap(NULL);
  /* Proof is the public existential view of an indexed kernel derivation.
   * A judgment expression refines its hidden index to the exact checked
   * conclusion, while an annotation `Proof` accepts any such index. */
  if (strcmp(name, "Proof") == 0)
    return type_app("Proof", type_unknown());
  if (strcmp(name, "Bindings") == 0)
    return type_app("Bindings", type_unknown());

  /* ADT declarations are parsed before their function signatures but their
   * concrete LLVM layouts are emitted later. Preserve the nominal identity
   * during HM/QTT elaboration instead of degrading it to TYPE_UNKNOWN. */
  /* Arbitrary-width integers: I<n> and U<n> */
  {
    int width = 0;
    bool is_signed = false;
    if (parse_int_type(name, 0, 0, &width, &is_signed))
      return type_int_arbitrary(width, is_signed);
  }

  return NULL; // unknown type
}

/// Simple constructors

static Type *make_type(TypeKind kind) {
  Type *t = calloc(1, sizeof(Type));
  if (!t)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while allocating type");
  t->kind = kind;
  t->arr_size = -1; // default for non-array types
  t->arr_max_size = -1;
  return t;
}

Type *type_unknown(void) { return make_type(TYPE_UNKNOWN); }
Type *type_int(void) { return make_type(TYPE_INT); }
Type *type_float(void) { return make_type(TYPE_FLOAT); }
Type *type_char(void) { return make_type(TYPE_CHAR); }
Type *type_byte(void) { return make_type(TYPE_BYTE); }
Type *type_string(void) { return make_type(TYPE_STRING); }
Type *type_symbol(void) { return make_type(TYPE_SYMBOL); }
Type *type_bool(void) {
  /* Internal truth values keep their optimized machine representation.
   * Source annotations named Bool resolve through the finite-set registry;
   * type_is_bool is the sole bridge between these layers. */
  return make_type(TYPE_BOOL);
}

bool type_is_bool(const Type *type) {
  return type && (type->kind == TYPE_BOOL ||
                  (type->kind == TYPE_FINITE_SET && type->finite_name &&
                   strcmp(type->finite_name, "Bool") == 0));
}

Type *type_finite_set(const char *name, size_t member_count) {
  Type *t = make_type(TYPE_FINITE_SET);
  t->finite_name = name ? strdup(name) : NULL;
  t->finite_member_count = member_count;
  return t;
}
Type *type_hex(void) { return make_type(TYPE_HEX); }
Type *type_bin(void) { return make_type(TYPE_BIN); }
Type *type_oct(void) { return make_type(TYPE_OCT); }
Type *type_keyword(void) { return make_type(TYPE_KEYWORD); }
Type *type_ratio(void) { return make_type(TYPE_RATIO); }
Type *type_set_of(Type *element_type) {
  Type *t = make_type(TYPE_SET);
  t->element_type = element_type;
  return t;
}
Type *type_set(void) { return type_set_of(NULL); }
Type *type_map_of(Type *key_type, Type *value_type) {
  Type *t = make_type(TYPE_MAP);
  t->map_key_type = key_type ? type_clone(key_type) : NULL;
  t->map_value_type = value_type ? type_clone(value_type) : NULL;
  return t;
}
Type *type_map(void) { return type_map_of(NULL, NULL); }
Type *type_coll(void) { return make_type(TYPE_COLL); }
Type *type_f32(void) { return make_type(TYPE_F32); }
Type *type_i8(void) { return make_type(TYPE_I8); }
Type *type_u8(void) { return make_type(TYPE_U8); }
Type *type_i16(void) { return make_type(TYPE_I16); }
Type *type_u16(void) { return make_type(TYPE_U16); }
Type *type_i32(void) { return make_type(TYPE_I32); }
Type *type_u32(void) { return make_type(TYPE_U32); }
Type *type_i64(void) { return make_type(TYPE_I64); }
Type *type_u64(void) { return make_type(TYPE_U64); }
Type *type_i128(void) { return make_type(TYPE_I128); }
Type *type_u128(void) { return make_type(TYPE_U128); }
Type *type_f80(void) { return make_type(TYPE_F80); }
Type *type_path(void) { return make_type(TYPE_PATH); }
Type *type_escape(void) { return make_type(TYPE_ESCAPE); }
Type *type_unit(void) { return make_type(TYPE_UNIT); }

Type *type_arr_heap(Type *element_type) {
  Type *t = make_type(TYPE_ARR);
  t->arr_element_type = element_type;
  t->arr_size = -1;
  t->arr_is_fat = false;
  t->arr_is_heap = true;
  return t;
}

Type *type_int_arbitrary(int width, bool is_signed) {
  Type *t = make_type(TYPE_INT_ARBITRARY);
  t->numeric_width = width;
  t->numeric_signed = is_signed;
  return t;
}

Type *type_nil(void) { return make_type(TYPE_NIL); }

Type *type_app(const char *constructor, Type *arg) {
  Type *t = make_type(TYPE_APP);
  t->app_constructor = constructor ? strdup(constructor) : NULL;
  t->app_arg = arg;
  return t;
}

bool type_is_bindings(const Type *type) {
  return type && type->kind == TYPE_APP && type->app_constructor &&
         strcmp(type->app_constructor, "Bindings") == 0 && type->app_arg &&
         (type->app_arg->kind == TYPE_LIST ||
          type->app_arg->kind == TYPE_UNKNOWN);
}

Type *type_binding_field(const Type *type, const char *name) {
  if (!type_is_bindings(type) || type->app_arg->kind != TYPE_LIST || !name)
    return NULL;
  for (int i = 0; i < type->app_arg->list_count; i++) {
    Type *field = type->app_arg->list_types[i];
    if (field && field->kind == TYPE_APP && field->app_constructor &&
        strncmp(field->app_constructor, "Binding_", 8) == 0 &&
        strcmp(field->app_constructor + 8, name) == 0)
      return field->app_arg;
  }
  return NULL;
}

static int binding_type_compare(const void *left, const void *right) {
  const Type *a = *(Type *const *)left;
  const Type *b = *(Type *const *)right;
  return strcmp(a->app_constructor, b->app_constructor);
}

Type *type_bindings(const FnParam *fields, int count) {
  Type *schema = type_list(NULL, 0);
  schema->list_types = count ? calloc((size_t)count, sizeof(Type *)) : NULL;
  if (count && !schema->list_types)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while creating binding telescope");
  schema->list_count = count;
  for (int i = 0; i < count; i++) {
    size_t length = strlen(fields[i].name) + 9;
    char *constructor = malloc(length);
    if (!constructor)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while naming binding");
    snprintf(constructor, length, "Binding_%s", fields[i].name);
    schema->list_types[i] = type_app(constructor, type_clone(fields[i].type));
    free(constructor);
  }
  if (count > 1)
    qsort(schema->list_types, (size_t)count, sizeof(Type *),
          binding_type_compare);
  return type_app("Bindings", schema);
}

Type *type_optional(Type *inner) {
  Type *t = make_type(TYPE_OPTIONAL);
  t->element_type = inner;
  return t;
}

static int union_member_compare(const void *left, const void *right) {
  const Type *a = *(Type *const *)left;
  const Type *b = *(Type *const *)right;
  return strcmp(type_to_string((Type *)a), type_to_string((Type *)b));
}

Type *type_union(Type **members, int count) {
  if (count <= 0 || !members)
    return NULL;
  size_t capacity = (size_t)count;
  Type **flat = calloc(capacity, sizeof(*flat));
  if (!flat)
    return NULL;
  size_t flat_count = 0;
  for (int i = 0; i < count; i++) {
    Type *member = members[i];
    if (!member)
      continue;
    if (member->kind == TYPE_UNION || member->kind == TYPE_OPTIONAL) {
      size_t member_count =
          member->kind == TYPE_UNION ? (size_t)member->list_count : 2;
      size_t needed = flat_count + member_count;
      if (needed > capacity) {
        Type **grown = realloc(flat, needed * sizeof(*flat));
        if (!grown) {
          for (size_t j = 0; j < flat_count; j++)
            type_free(flat[j]);
          free(flat);
          return NULL;
        }
        flat = grown;
        capacity = needed;
      }
      if (member->kind == TYPE_UNION) {
        for (int j = 0; j < member->list_count; j++)
          flat[flat_count++] = type_clone(member->list_types[j]);
      } else {
        flat[flat_count++] = type_clone(member->element_type);
        flat[flat_count++] = type_nil();
      }
    } else {
      if (flat_count == capacity) {
        size_t next = capacity ? capacity * 2 : 1;
        Type **grown = realloc(flat, next * sizeof(*flat));
        if (!grown) {
          for (size_t j = 0; j < flat_count; j++)
            type_free(flat[j]);
          free(flat);
          return NULL;
        }
        flat = grown;
        capacity = next;
      }
      flat[flat_count++] = type_clone(member);
    }
  }
  if (flat_count == 0) {
    free(flat);
    return NULL;
  }
  if (flat_count > 1)
    qsort(flat, flat_count, sizeof(*flat), union_member_compare);

  size_t unique_count = 0;
  for (size_t i = 0; i < flat_count; i++) {
    if (unique_count && types_equal(flat[unique_count - 1], flat[i])) {
      type_free(flat[i]);
      continue;
    }
    flat[unique_count++] = flat[i];
  }
  bool has_any = false;
  size_t without_bottom = 0;
  for (size_t i = 0; i < unique_count; i++) {
    if (flat[i]->kind == TYPE_ANY)
      has_any = true;
    if (flat[i]->kind == TYPE_NEVER) {
      type_free(flat[i]);
      continue;
    }
    flat[without_bottom++] = flat[i];
  }
  unique_count = without_bottom;
  if (has_any || unique_count == 0) {
    for (size_t i = 0; i < unique_count; i++)
      type_free(flat[i]);
    free(flat);
    return make_type(has_any ? TYPE_ANY : TYPE_NEVER);
  }
  if (unique_count == 1) {
    Type *only = flat[0];
    free(flat);
    return only;
  }
  size_t absorbed_count = 0;
  for (size_t i = 0; i < unique_count; i++) {
    bool absorbed = false;
    for (size_t j = 0; j < unique_count; j++) {
      if (i != j && type_is_subtype(flat[i], flat[j]) &&
          !type_is_subtype(flat[j], flat[i])) {
        absorbed = true;
        break;
      }
    }
    if (absorbed) {
      type_free(flat[i]);
      continue;
    }
    flat[absorbed_count++] = flat[i];
  }
  unique_count = absorbed_count;
  if (unique_count == 1) {
    Type *only = flat[0];
    free(flat);
    return only;
  }

  size_t nil_index = unique_count;
  size_t non_nil_count = 0;
  size_t non_nil_index = 0;
  for (size_t i = 0; i < unique_count; i++) {
    if (flat[i]->kind == TYPE_NIL)
      nil_index = i;
    else {
      non_nil_count++;
      non_nil_index = i;
    }
  }
  if (nil_index < unique_count && non_nil_count == 1) {
    Type *inner = type_clone(flat[non_nil_index]);
    for (size_t i = 0; i < unique_count; i++)
      type_free(flat[i]);
    free(flat);
    return type_optional(inner);
  }

  Type *result = make_type(TYPE_UNION);
  result->list_types = flat;
  result->list_count = (int)unique_count;
  return result;
}

Type *type_intersection(Type **members, int count) {
  if (count <= 0 || !members)
    return NULL;
  size_t capacity = (size_t)count;
  Type **flat = calloc(capacity, sizeof(*flat));
  if (!flat)
    return NULL;
  size_t flat_count = 0;
  for (int i = 0; i < count; i++) {
    Type *member = members[i];
    if (!member)
      continue;
    if (member->kind == TYPE_NEVER) {
      for (size_t j = 0; j < flat_count; j++)
        type_free(flat[j]);
      free(flat);
      return make_type(TYPE_NEVER);
    }
    if (member->kind == TYPE_ANY)
      continue;
    if (member->kind == TYPE_INTERSECTION) {
      size_t needed = flat_count + (size_t)member->list_count;
      if (needed > capacity) {
        Type **grown = realloc(flat, needed * sizeof(*flat));
        if (!grown) {
          for (size_t j = 0; j < flat_count; j++)
            type_free(flat[j]);
          free(flat);
          return NULL;
        }
        flat = grown;
        capacity = needed;
      }
      for (int j = 0; j < member->list_count; j++)
        flat[flat_count++] = type_clone(member->list_types[j]);
      continue;
    }
    if (flat_count == capacity) {
      size_t next = capacity ? capacity * 2 : 1;
      Type **grown = realloc(flat, next * sizeof(*flat));
      if (!grown) {
        for (size_t j = 0; j < flat_count; j++)
          type_free(flat[j]);
        free(flat);
        return NULL;
      }
      flat = grown;
      capacity = next;
    }
    flat[flat_count++] = type_clone(member);
  }
  if (flat_count == 0) {
    free(flat);
    return make_type(TYPE_ANY);
  }
  if (flat_count > 1)
    qsort(flat, flat_count, sizeof(*flat), union_member_compare);

  size_t unique_count = 0;
  for (size_t i = 0; i < flat_count; i++) {
    if (unique_count && types_equal(flat[unique_count - 1], flat[i])) {
      type_free(flat[i]);
      continue;
    }
    flat[unique_count++] = flat[i];
  }

  size_t specific_count = 0;
  for (size_t i = 0; i < unique_count; i++) {
    bool redundant = false;
    for (size_t j = 0; j < unique_count; j++) {
      if (i != j && type_is_subtype(flat[j], flat[i]) &&
          !type_is_subtype(flat[i], flat[j])) {
        redundant = true;
        break;
      }
    }
    if (redundant) {
      type_free(flat[i]);
      continue;
    }
    flat[specific_count++] = flat[i];
  }
  if (specific_count == 1) {
    Type *only = flat[0];
    free(flat);
    return only;
  }

  Type *result = make_type(TYPE_INTERSECTION);
  result->list_types = flat;
  result->list_count = (int)specific_count;
  return result;
}

Type *type_list(Type **types, int count) {
  Type *t = make_type(TYPE_LIST);
  t->list_types = NULL;
  if (count > 0 && types) {
    t->list_types = malloc(count * sizeof(Type *));
    if (!t->list_types)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while allocating list type");
    for (int i = 0; i < count; i++) {
      t->list_types[i] = types[i] ? type_clone(types[i]) : type_unknown();
    }
    if (count == 1)
      t->list_elem = types[0] ? type_clone(types[0]) : type_unknown();
  }
  t->list_count = count;
  return t;
}

Type *type_arr(Type *element_type, int64_t size) {
  Type *t = make_type(TYPE_ARR);
  t->arr_element_type = element_type;
  t->arr_size = size;
  if (size >= 0) {
    t->arr_min_size = size;
    t->arr_max_size = size;
  }
  t->arr_is_fat = false;
  return t;
}

Type *type_arr_fat(Type *element_type) {
  Type *t = make_type(TYPE_ARR);
  t->arr_element_type = element_type;
  t->arr_size = -1;
  t->arr_is_fat = true;
  return t;
}

bool type_array_extent(const Type *type, size_t axis, int64_t *extent) {
  for (size_t current = 0; current <= axis; current++) {
    if (!type || type->kind != TYPE_ARR || type->arr_size < 0 ||
        !type->arr_element_type)
      return false;
    if (current == axis) {
      if (extent)
        *extent = type->arr_size;
      return true;
    }
    type = type->arr_element_type;
  }
  return false;
}

Type *type_layout(const char *name, LayoutField *fields, int field_count,
                  int total_size, bool packed, int align) {
  Type *t = make_type(TYPE_LAYOUT);
  t->layout_name = strdup(name);
  t->layout_fields = fields;
  t->layout_field_count = field_count;
  t->layout_total_size = total_size;
  t->layout_packed = packed;
  t->layout_align = align;
  return t;
}

Type *type_ptr(Type *pointee) {
  Type *t = make_type(TYPE_PTR);
  t->element_type = pointee; // reuse element_type field for pointee
  return t;
}

Type *type_layout_ref(const char *name) {
  Type *t = calloc(1, sizeof(Type));
  t->kind = TYPE_LAYOUT;
  t->layout_name = strdup(name);
  t->layout_fields = NULL;
  t->layout_field_count = 0;
  t->layout_total_size = 0;
  t->layout_packed = false;
  t->layout_align = 0;
  t->arr_size = -1;
  return t;
}

Type *type_fn(FnParam *params, int param_count, Type *return_type) {
  Type *t = make_type(TYPE_FN);
  t->params = params;
  t->param_count = param_count;
  t->return_type = return_type;
  return t;
}

Type *type_var(int id) {
  Type *t = make_type(TYPE_VAR);
  t->var_id = id;
  return t;
}

Type *type_arrow(Type *param, Type *ret) {
  Type *t = make_type(TYPE_ARROW);
  t->arrow_param = param;
  t->arrow_ret = ret;
  return t;
}

bool types_equal(const Type *a, const Type *b) {
  if (!a && !b)
    return true;
  if (!a || !b)
    return false;

  if ((a->kind == TYPE_BYTE && b->kind == TYPE_CHAR) ||
      (a->kind == TYPE_CHAR && b->kind == TYPE_BYTE))
    return true;

  /* TYPE_BOOL exists only during compiler bootstrap.  Once Data.Bool is
   * loaded, Bool is the core-owned finite set; the two representations must
   * remain compatible while bootstrap-created signatures are still live. */
  if (type_is_bool(a) && type_is_bool(b))
    return true;

  if (a->kind != b->kind)
    return false;
  switch (a->kind) {
  case TYPE_FINITE_SET:
    return a->finite_name && b->finite_name &&
           strcmp(a->finite_name, b->finite_name) == 0;
  case TYPE_VAR:
    return a->var_id == b->var_id;
  case TYPE_ARROW:
    return a->arrow_is_nullary == b->arrow_is_nullary &&
           a->arrow_effect_complete == b->arrow_effect_complete &&
           ((!a->arrow_effect_name && !b->arrow_effect_name) ||
            (a->arrow_effect_name && b->arrow_effect_name &&
             strcmp(a->arrow_effect_name, b->arrow_effect_name) == 0)) &&
           ((!a->arrow_effect_scheme && !b->arrow_effect_scheme) ||
            (a->arrow_effect_scheme && b->arrow_effect_scheme &&
             strcmp(a->arrow_effect_scheme, b->arrow_effect_scheme) == 0)) &&
           types_equal(a->arrow_param, b->arrow_param) &&
           types_equal(a->arrow_ret, b->arrow_ret);
  case TYPE_LIST:
  case TYPE_UNION:
  case TYPE_INTERSECTION:
    if (a->list_count != b->list_count)
      return false;
    for (int i = 0; i < a->list_count; i++) {
      if (!types_equal(a->list_types[i], b->list_types[i]))
        return false;
    }
    return true;
  case TYPE_OPTIONAL:
  case TYPE_PTR:
  case TYPE_COLL:
  case TYPE_SET:
    return types_equal(a->element_type, b->element_type);
  case TYPE_ARR:
    return a->arr_size == b->arr_size && a->arr_min_size == b->arr_min_size &&
           a->arr_max_size == b->arr_max_size &&
           types_equal(a->arr_element_type, b->arr_element_type);
  default:
    return true; /* ground types with equal kinds are equal */
  }
}

Type *type_fn_builtin(int min_args, int opt_args, bool variadic) {
  int total = min_args + (opt_args > 0 ? opt_args : 0) + (variadic ? 1 : 0);
  FnParam *params = total > 0 ? calloc(total, sizeof(FnParam)) : NULL;
  int idx = 0;

  for (int i = 0; i < min_args; i++) {
    params[idx].name = NULL;
    params[idx].type = NULL;
    params[idx].optional = false;
    params[idx].rest = false;
    idx++;
  }
  for (int i = 0; i < opt_args; i++) {
    params[idx].name = NULL;
    params[idx].type = NULL;
    params[idx].optional = true;
    params[idx].rest = false;
    idx++;
  }
  if (variadic) {
    params[idx].name = NULL;
    params[idx].type = NULL;
    params[idx].optional = false;
    params[idx].rest = true;
  }

  return type_fn(params, total, NULL);
}

/* Parse "Fn :: (Int -> Int)" into a TYPE_ARROW chain for HM checking.
 * Returns NULL if the name is not a Fn :: (...) annotation.
 * Caller owns the returned type.                                        */
Type *type_parse_fn_arrow(const char *name) {
  if (!name || strncmp(name, "Fn :: ", 6) != 0)
    return NULL;
  const char *inner = name + 6;
  if (inner[0] == '(')
    inner++;
  char buf[512];
  strncpy(buf, inner, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  size_t blen = strlen(buf);
  if (blen > 0 && buf[blen - 1] == ')')
    buf[--blen] = '\0';
  const char *parts[16];
  int nparts = 0;
  char *p2 = buf;
  while (p2 && nparts < 16) {
    parts[nparts++] = p2;
    char *arrow_pos = strstr(p2, " -> ");
    if (!arrow_pos)
      break;
    *arrow_pos = '\0';
    p2 = arrow_pos + 4;
  }
  if (nparts < 2)
    return NULL;
  Type *result = NULL;
  {
    char *trimmed = type_trim_copy(parts[nparts - 1]);
    result = type_from_name(trimmed);
    free(trimmed);
  }
  if (!result)
    result = type_unknown();
  for (int _i = nparts - 2; _i >= 0; _i--) {
    char *trimmed = type_trim_copy(parts[_i]);
    Type *param_t = type_from_name(trimmed);
    free(trimmed);
    if (!param_t)
      param_t = type_unknown();
    result = type_arrow(param_t, result);
  }
  return result;
}

Type *type_clone(Type *t) {
  if (!t)
    return NULL;
  switch (t->kind) {
  case TYPE_INT:
    return type_int();
  case TYPE_FLOAT:
    return type_float();
  case TYPE_CHAR:
    return type_char();
  case TYPE_BYTE:
    return type_byte();
  case TYPE_STRING:
    return type_string();
  case TYPE_SYMBOL:
    return type_symbol();
  case TYPE_BOOL:
    return type_bool();
  case TYPE_HEX:
    return type_hex();
  case TYPE_BIN:
    return type_bin();
  case TYPE_OCT:
    return type_oct();
  case TYPE_KEYWORD:
    return type_keyword();
  case TYPE_RATIO:
    return type_ratio();
  case TYPE_LIST: {
    Type *c = type_list(NULL, 0);
    c->list_count = t->list_count;
    if (t->list_count > 0) {
      c->list_types = malloc(t->list_count * sizeof(Type *));
      for (int i = 0; i < t->list_count; i++) {
        c->list_types[i] = type_clone(t->list_types[i]);
      }
    }
    if (t->list_elem)
      c->list_elem = type_clone(t->list_elem);
    return c;
  }
  case TYPE_UNION: {
    Type *c = make_type(TYPE_UNION);
    c->list_count = t->list_count;
    c->list_types = c->list_count
                        ? calloc((size_t)c->list_count, sizeof(*c->list_types))
                        : NULL;
    if (c->list_count && !c->list_types) {
      free(c);
      return NULL;
    }
    for (int i = 0; i < c->list_count; i++)
      c->list_types[i] = type_clone(t->list_types[i]);
    return c;
  }
  case TYPE_INTERSECTION: {
    Type *c = make_type(TYPE_INTERSECTION);
    c->list_count = t->list_count;
    c->list_types = c->list_count
                        ? calloc((size_t)c->list_count, sizeof(*c->list_types))
                        : NULL;
    if (c->list_count && !c->list_types) {
      free(c);
      return NULL;
    }
    for (int i = 0; i < c->list_count; i++)
      c->list_types[i] = type_clone(t->list_types[i]);
    return c;
  }
  case TYPE_COLL: {
    Type *c = type_coll();
    c->element_type = type_clone(t->element_type);
    return c;
  }
  case TYPE_SET:
    return type_set_of(type_clone(t->element_type));
  case TYPE_MAP:
    return type_map_of(t->map_key_type, t->map_value_type);
  case TYPE_F32:
    return type_f32();
  case TYPE_I8: {
    Type *c = type_i8();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_U8: {
    Type *c = type_u8();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_I16: {
    Type *c = type_i16();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_U16: {
    Type *c = type_u16();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_I32: {
    Type *c = type_i32();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_U32: {
    Type *c = type_u32();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_I64: {
    Type *c = type_i64();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_U64: {
    Type *c = type_u64();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_I128: {
    Type *c = type_i128();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_U128: {
    Type *c = type_u128();
    c->integer_overflow = t->integer_overflow;
    return c;
  }
  case TYPE_ARR: {
    Type *c = type_arr(type_clone(t->arr_element_type), t->arr_size);
    c->arr_is_fat = t->arr_is_fat;
    c->arr_is_heap = t->arr_is_heap;
    c->arr_is_matrix = t->arr_is_matrix;
    c->arr_min_size = t->arr_min_size;
    c->arr_max_size = t->arr_max_size;
    return c;
  }
  case TYPE_PTR:
    return type_ptr(type_clone(t->element_type));
  case TYPE_OPTIONAL:
    return type_optional(type_clone(t->element_type));
  case TYPE_UNIT:
    return type_unit();
  case TYPE_FINITE_SET:
    return type_finite_set(t->finite_name, t->finite_member_count);
  case TYPE_ESCAPE:
    return type_escape();
  case TYPE_APP:
    return type_app(t->app_constructor, type_clone(t->app_arg));
  case TYPE_F80:
    return type_f80();
  case TYPE_INT_ARBITRARY:
    return type_int_arbitrary(t->numeric_width, t->numeric_signed);
  case TYPE_VAR:
    return type_var(t->var_id);
  case TYPE_FN: {
    FnParam *params = t->param_count > 0
                          ? calloc((size_t)t->param_count, sizeof(*params))
                          : NULL;
    if (t->param_count > 0 && !params)
      return NULL;
    for (int i = 0; i < t->param_count; ++i) {
      params[i].name = t->params[i].name ? strdup(t->params[i].name) : NULL;
      params[i].optional = t->params[i].optional;
      params[i].rest = t->params[i].rest;
      params[i].type = type_clone(t->params[i].type);
    }
    Type *c = type_fn(params, t->param_count, type_clone(t->return_type));
    return c;
  }
  case TYPE_ARROW: {
    Type *c = type_arrow(type_clone(t->arrow_param), type_clone(t->arrow_ret));
    c->arrow_is_nullary = t->arrow_is_nullary;
    c->arrow_effect_complete = t->arrow_effect_complete;
    if (t->arrow_effect_scheme) {
      c->arrow_effect_scheme = strdup(t->arrow_effect_scheme);
      c->arrow_effect_scheme_owned = c->arrow_effect_scheme != NULL;
    }
    c->arrow_effect_name =
        t->arrow_effect_name ? strdup(t->arrow_effect_name) : NULL;
    return c;
  }
  case TYPE_LAYOUT: {
    Type *c = calloc(1, sizeof(Type));
    c->kind = TYPE_LAYOUT;
    c->layout_name = t->layout_name ? strdup(t->layout_name) : NULL;
    c->element_type = t->layout_name && strcmp(t->layout_name, "Mat") == 0
                          ? type_clone(t->element_type)
                          : NULL;
    c->layout_fields = t->layout_fields; // shared, not deep-copied
    c->layout_field_count = t->layout_field_count;
    c->layout_total_size = t->layout_total_size;
    c->layout_packed = t->layout_packed;
    c->layout_align = t->layout_align;
    c->layout_is_inline = t->layout_is_inline;
    return c;
  }

  default:
    return make_type(t->kind);
  }
}

void type_free(Type *t) {
  if (!t)
    return;
  if (t->kind == TYPE_FN) {
    if (t->params) {
      for (int i = 0; i < t->param_count; i++) {
        free(t->params[i].name);
        type_free(t->params[i].type);
      }
      free(t->params);
    }
    type_free(t->return_type);
  }
  if (t->kind == TYPE_LIST || t->kind == TYPE_UNION ||
      t->kind == TYPE_INTERSECTION) {
    for (int i = 0; i < t->list_count; i++) {
      type_free(t->list_types[i]);
    }
    free(t->list_types);
    type_free(t->list_elem);
  }
  if (t->kind == TYPE_PTR || t->kind == TYPE_OPTIONAL || t->kind == TYPE_COLL ||
      t->kind == TYPE_SET) {
    type_free(t->element_type);
  }
  if (t->kind == TYPE_ARR) {
    type_free(t->arr_element_type);
  }
  if (t->kind == TYPE_MAP) {
    type_free(t->map_key_type);
    type_free(t->map_value_type);
  }
  if (t->kind == TYPE_LAYOUT) {
    if (t->layout_name && strcmp(t->layout_name, "Mat") == 0)
      type_free(t->element_type);
    free(t->layout_name);
    // layout_fields is shared with the registry — do not free it
  }
  if (t->kind == TYPE_FINITE_SET)
    free(t->finite_name);
  if (t->kind == TYPE_ARROW) {
    type_free(t->arrow_param);
    type_free(t->arrow_ret);
    if (t->arrow_effect_scheme_owned)
      free(t->arrow_effect_scheme);
    free(t->arrow_effect_name);
  }
  if (t->kind == TYPE_APP) {
    free(t->app_constructor);
    type_free(t->app_arg);
  }
  if (t->kind == TYPE_VAR) {
  }
  free(t);
}

// Returns a pointer to a static or thread-local buffer — caller must not free.
const char *type_to_string(Type *t) {
  if (!t)
    return "?";

  static char bufs[32][512];
  static int buf_idx = 0;
  char *buf = bufs[buf_idx];
  buf_idx = (buf_idx + 1) % 32;

  switch (t->kind) {
  case TYPE_INT:
    return "Int";
  case TYPE_FLOAT:
    return "Float";
  case TYPE_CHAR:
    return "Char";
  case TYPE_BYTE:
    return "Byte";
  case TYPE_STRING:
    return "String";
  case TYPE_SYMBOL:
    return "Symbol";
  case TYPE_BOOL:
    return "Bool";
  case TYPE_HEX:
    return "Hex";
  case TYPE_BIN:
    return "Bin";
  case TYPE_OCT:
    return "Oct";
  case TYPE_KEYWORD:
    return "Keyword";
  case TYPE_RATIO:
    return "Ratio";
  case TYPE_SET:
    if (t->element_type)
      snprintf(buf, 512, "{%s}", type_to_string(t->element_type));
    else
      snprintf(buf, 512, "Set");
    return buf;
  case TYPE_MAP:
    if (t->map_key_type && t->map_value_type) {
      snprintf(buf, 512, "Map %s %s", type_to_string(t->map_key_type),
               type_to_string(t->map_value_type));
      return buf;
    }
    return "Map";
  case TYPE_F32:
    return "F32";
  case TYPE_I8:
    return "I8";
  case TYPE_U8:
    return "U8";
  case TYPE_I16:
    return "I16";
  case TYPE_U16:
    return "U16";
  case TYPE_I32:
    return "I32";
  case TYPE_U32:
    return "U32";
  case TYPE_I64:
    return "I64";
  case TYPE_U64:
    return "U64";
  case TYPE_I128:
    return "I128";
  case TYPE_U128:
    return "U128";
  case TYPE_UNKNOWN:
    return "?";
  case TYPE_NIL:
    return "Nil";
  case TYPE_ANY:
    return "Any";
  case TYPE_NEVER:
    return "Never";
  case TYPE_UNIT:
    return "()";
  case TYPE_FINITE_SET:
    return t->finite_name ? t->finite_name : "{?}";
  case TYPE_APP:
    if (type_is_bindings(t) && t->app_arg->kind == TYPE_UNKNOWN)
      return "Bindings";
    if (type_is_bindings(t)) {
      size_t used = (size_t)snprintf(buf, 512, "Bindings (");
      for (int i = 0; i < t->app_arg->list_count; i++) {
        Type *field = t->app_arg->list_types[i];
        int written =
            snprintf(buf + used, 512 - used, "%s(%s (%s))", i ? ", " : "",
                     field->app_constructor, type_to_string(field->app_arg));
        if (written < 0 || (size_t)written >= 512 - used - 1)
          READER_ERROR_ID(MON_DIAG_TYPE_RENDER_LIMIT_EXCEEDED, 1, 1,
                          "Binding type is too large to render");
        used += (size_t)written;
      }
      buf[used++] = ')';
      buf[used] = '\0';
      return buf;
    }
    if (t->app_constructor && t->app_arg) {
      const char *arg = type_to_string(t->app_arg);
      if (t->app_arg->kind == TYPE_ARROW || t->app_arg->kind == TYPE_FN)
        snprintf(buf, 512, "%s (%s)", t->app_constructor, arg);
      else
        snprintf(buf, 512, "%s %s", t->app_constructor, arg);
      return buf;
    }
    return t->app_constructor ? t->app_constructor : "?";
  case TYPE_F80:
    return "F80";
  case TYPE_INT_ARBITRARY:
    snprintf(buf, 512, "%c%d", t->numeric_signed ? 'I' : 'U', t->numeric_width);
    return buf;
  case TYPE_PTR:
    snprintf(buf, 512, "Pointer :: %s", type_to_string(t->element_type));
    return buf;
  case TYPE_OPTIONAL:
    snprintf(buf, 512, "%s?", type_to_string(t->element_type));
    return buf;
  case TYPE_VAR:
    if (t->var_id >= 2000 && t->var_id < 2026) {
      snprintf(buf, 512, "%c", 'a' + (t->var_id - 2000));
      return buf;
    }
    snprintf(buf, 512, "%c", 'a' + (t->var_id % 26));
    return buf;
  case TYPE_ARROW:
    if (t->arrow_is_nullary && t->arrow_effect_name)
      snprintf(buf, 512, "-%s-> %s", t->arrow_effect_name,
               type_to_string(t->arrow_ret));
    else if (t->arrow_is_nullary)
      snprintf(buf, 512, "-> %s", type_to_string(t->arrow_ret));
    else if (t->arrow_effect_name)
      snprintf(buf, 512, "%s -%s-> %s", type_to_string(t->arrow_param),
               t->arrow_effect_name, type_to_string(t->arrow_ret));
    else
      snprintf(buf, 512, "%s -> %s", type_to_string(t->arrow_param),
               type_to_string(t->arrow_ret));
    return buf;
  case TYPE_LIST: {
    if (t->list_count == 0) {
      snprintf(buf, 512, "()");
      return buf;
    }

    int offset = snprintf(buf, 512, "(");
    for (int i = 0; i < t->list_count; i++) {
      if (i > 0)
        offset += snprintf(buf + offset, 512 - offset, ", ");
      offset += snprintf(buf + offset, 512 - offset, "%s",
                         type_to_string(t->list_types[i]));
    }
    snprintf(buf + offset, 512 - offset, ")");
    return buf;
  }
  case TYPE_UNION: {
    size_t offset = 0;
    for (int i = 0; i < t->list_count; i++) {
      char member[512];
      Type *item = t->list_types[i];
      const char *rendered = type_to_string(item);
      snprintf(member, sizeof(member), "%s%s%s",
               item->kind == TYPE_ARROW || item->kind == TYPE_FN ||
                       item->kind == TYPE_UNION
                   ? "("
                   : "",
               rendered,
               item->kind == TYPE_ARROW || item->kind == TYPE_FN ||
                       item->kind == TYPE_UNION
                   ? ")"
                   : "");
      int written = snprintf(buf + offset, sizeof(bufs[0]) - offset, "%s%s",
                             i ? " | " : "", member);
      if (written < 0 || (size_t)written >= sizeof(bufs[0]) - offset)
        READER_ERROR_ID(MON_DIAG_TYPE_RENDER_LIMIT_EXCEEDED, 1, 1,
                        "Union type is too large to render");
      offset += (size_t)written;
    }
    return buf;
  }
  case TYPE_INTERSECTION: {
    size_t offset = 0;
    for (int i = 0; i < t->list_count; i++) {
      char member[512];
      Type *item = t->list_types[i];
      const char *rendered = type_to_string(item);
      snprintf(member, sizeof(member), "%s%s%s",
               item->kind == TYPE_ARROW || item->kind == TYPE_FN ||
                       item->kind == TYPE_UNION
                   ? "("
                   : "",
               rendered,
               item->kind == TYPE_ARROW || item->kind == TYPE_FN ||
                       item->kind == TYPE_UNION
                   ? ")"
                   : "");
      int written = snprintf(buf + offset, sizeof(bufs[0]) - offset, "%s%s",
                             i ? " & " : "", member);
      if (written < 0 || (size_t)written >= sizeof(bufs[0]) - offset)
        READER_ERROR_ID(MON_DIAG_TYPE_RENDER_LIMIT_EXCEEDED, 1, 1,
                        "Intersection type is too large to render");
      offset += (size_t)written;
    }
    return buf;
  }
  case TYPE_COLL:
    if (t->element_type)
      snprintf(buf, 512, "Coll :: %s", type_to_string(t->element_type));
    else
      snprintf(buf, 512, "Coll");
    return buf;
  case TYPE_VARIADIC:
    if (t->element_type)
      snprintf(buf, 512, "Variadic :: %s", type_to_string(t->element_type));
    else
      snprintf(buf, 512, "Variadic");
    return buf;
  case TYPE_PATH:
    return "Path";
  case TYPE_ESCAPE:
    return "Escape";
  case TYPE_ARR:
    if (t->arr_max_size >= 0 || t->arr_min_size > 0) {
      if (t->arr_min_size == 0)
        snprintf(buf, 512, "..%lld[%s]", (long long)t->arr_max_size,
                 type_to_string(t->arr_element_type));
      else if (t->arr_max_size < 0)
        snprintf(buf, 512, "%lld..[%s]", (long long)t->arr_min_size,
                 type_to_string(t->arr_element_type));
      else
        snprintf(buf, 512, "%lld..%lld[%s]", (long long)t->arr_min_size,
                 (long long)t->arr_max_size,
                 type_to_string(t->arr_element_type));
      return buf;
    }
    if (t->arr_is_heap) {
      if (t->arr_element_type)
        snprintf(buf, 512, "Heap :: %s", type_to_string(t->arr_element_type));
      else
        snprintf(buf, 512, "Heap");
      return buf;
    }
    if (t->arr_is_fat && t->arr_min_size == 0 && t->arr_max_size < 0) {
      snprintf(buf, 512, "?[%s]",
               t->arr_element_type ? type_to_string(t->arr_element_type) : "?");
      return buf;
    }
    if (t->arr_element_type && t->arr_size >= 0) {
      snprintf(buf, 512, "Arr :: %s :: %lld",
               type_to_string(t->arr_element_type), (long long)t->arr_size);
    } else if (t->arr_element_type) {
      snprintf(buf, 512, "[%s]", type_to_string(t->arr_element_type));
    } else if (t->arr_size >= 0) {
      snprintf(buf, 512, "Arr :: ? :: %lld", (long long)t->arr_size);
    } else {
      snprintf(buf, 512, "Arr");
    }
    return buf;
  case TYPE_LAYOUT:
    return t->layout_name ? t->layout_name : "<layout>";
  case TYPE_FN: {
    if (t->param_count == 0) {
      snprintf(buf, 512, "Fn");
      return buf;
    }
    char sig[400] = {0};
    bool first_opt_seen = false;
    for (int i = 0; i < t->param_count; i++) {
      FnParam *p = &t->params[i];
      if (p->rest) {
        if (i > 0)
          strcat(sig, " ");
        strcat(sig, ". _");
      } else {
        if (p->optional && !first_opt_seen) {
          if (i > 0)
            strcat(sig, " ");
          strcat(sig, "#:optional");
          first_opt_seen = true;
        }
        if (i > 0 || first_opt_seen)
          strcat(sig, " ");
        strcat(sig, "_");
      }
    }
    snprintf(buf, 512, "Fn (%s)", sig);
    return buf;
  }
  }
  return "?";
}

Type *infer_literal_type(double value, const char *literal_str) {
  if (!literal_str) {
    // No string: check if value is integer
    if (value == (long long)value)
      return type_int();
    return type_float();
  }

  // Ratio: contains '/' but not in hex/bin/oct context
  // Must check this BEFORE other checks
  const char *slash = strchr(literal_str, '/');
  if (slash && slash > literal_str && *(slash + 1) != '\0') {
    // Make sure it's not a comment or something else
    // Check that there are digits on both sides
    bool has_digit_before = false;
    bool has_digit_after = false;

    for (const char *p = literal_str; p < slash; p++) {
      if (*p >= '0' && *p <= '9')
        has_digit_before = true;
    }
    for (const char *p = slash + 1; *p; p++) {
      if (*p >= '0' && *p <= '9')
        has_digit_after = true;
    }

    if (has_digit_before && has_digit_after) {
      return type_ratio();
    }
  }

  // Byte / Hex
  if (literal_str[0] == '0' &&
      (literal_str[1] == 'x' || literal_str[1] == 'X')) {
    int hex_digits = 0;
    unsigned long long hex_value_acc = 0;

    for (const char *p = literal_str + 2; *p; p++) {
      unsigned char ch = (unsigned char)*p;
      int digit = -1;

      if (ch == '_')
        continue;

      if (ch >= '0' && ch <= '9')
        digit = ch - '0';
      else if (ch >= 'a' && ch <= 'f')
        digit = ch - 'a' + 10;
      else if (ch >= 'A' && ch <= 'F')
        digit = ch - 'A' + 10;
      else
        break;

      hex_digits++;
      hex_value_acc = (hex_value_acc << 4) | (unsigned long long)digit;
    }

    if (hex_digits > 0 && hex_digits <= 2 && hex_value_acc <= 0xff)
      return type_byte();

    return type_hex();
  }

  // Binary
  if (literal_str[0] == '0' && (literal_str[1] == 'b' || literal_str[1] == 'B'))
    return type_bin();

  // Octal
  if (literal_str[0] == '0' && (literal_str[1] == 'o' || literal_str[1] == 'O'))
    return type_oct();

  // Float: contains '.' or 'e'/'E'
  for (const char *p = literal_str; *p; p++) {
    if (*p == '.' || *p == 'e' || *p == 'E')
      return type_float();
  }

  return type_int();
}

static void append_type_node(char *buf, size_t cap, struct AST *node) {
  size_t off = strlen(buf);
  if (!node || off + 1 >= cap)
    return;

  switch (node->type) {
  case AST_SYMBOL:
    snprintf(buf + off, cap - off, "%s", node->symbol);
    break;
  case AST_STRING:
    snprintf(buf + off, cap - off, "%s", node->string ? node->string : "");
    break;
  case AST_NUMBER:
    snprintf(buf + off, cap - off, "%.0f", node->number);
    break;
  case AST_ARRAY:
    snprintf(buf + off, cap - off, "[");
    for (size_t i = 0; i < node->array.element_count; i++) {
      if (i > 0)
        strncat(buf, " ", cap - strlen(buf) - 1);
      append_type_node(buf, cap, node->array.elements[i]);
    }
    strncat(buf, "]", cap - strlen(buf) - 1);
    break;
  case AST_LIST:
    snprintf(buf + off, cap - off, "(");
    for (size_t i = 0; i < node->list.count; i++) {
      if (i > 0)
        strncat(buf, " ", cap - strlen(buf) - 1);
      append_type_node(buf, cap, node->list.items[i]);
    }
    strncat(buf, ")", cap - strlen(buf) - 1);
    break;
  default:
    snprintf(buf + off, cap - off, "?");
    break;
  }
}

static Type *parse_type_slice(struct AST **items, size_t start, size_t count) {
  char buf[512] = {0};
  for (size_t i = start; i < count; i++) {
    if (i > start)
      strncat(buf, " ", sizeof(buf) - strlen(buf) - 1);
    append_type_node(buf, sizeof(buf), items[i]);
  }
  Type *t = type_from_name(buf);
  return t ? t : type_unknown();
}

static Type *parse_type_node(struct AST *node) {
  if (!node)
    return NULL;
  if (node->type == AST_ARRAY) {
    char buf[512] = {0};
    append_type_node(buf, sizeof(buf), node);
    Type *t = type_from_name(buf);
    return t ? t : type_unknown();
  }

  if (node->type == AST_LIST) {
    if (node->list.count == 0)
      return type_unit();

    Type **elems = malloc(sizeof(Type *) * node->list.count);
    for (size_t j = 0; j < node->list.count; j++) {
      elems[j] = parse_type_node(node->list.items[j]);
    }
    Type *t = type_list(elems, node->list.count);
    free(elems);
    return t;
  }
  if (node->type == AST_SYMBOL) {
    Type *g = type_from_name(node->symbol);
    if (!g)
      g = type_unknown();
    return g;
  }
  if (node->type == AST_STRING) {
    Type *g = type_from_name(node->string ? node->string : "");
    if (!g)
      g = type_unknown();
    return g;
  }
  return type_unknown();
}

// Parse type annotation [name :: TypeName] or [name :: Arr :: Int :: 3]
Type *parse_type_annotation(struct AST *ast) {
  if (!ast)
    return NULL;
  size_t count;
  struct AST **items;

  if (ast->type == AST_LIST) {
    count = ast->list.count;
    items = ast->list.items;
  } else if (ast->type == AST_ARRAY) {
    count = ast->array.element_count;
    items = ast->array.elements;
  } else {
    return NULL;
  }

  for (size_t i = 0; i < count; i++) {
    bool is_colon =
        items[i]->type == AST_SYMBOL && strcmp(items[i]->symbol, "::") == 0;
    bool is_arrow =
        items[i]->type == AST_SYMBOL && strcmp(items[i]->symbol, "->") == 0;

    if (!is_colon && !is_arrow)
      continue;
    if (i + 1 >= count)
      return NULL;

    /* [name -> T] is sugar for [name :: Pointer :: T] */
    if (is_arrow) {
      struct AST *inner_node = items[i + 1];
      Type *inner = NULL;

      // Support array syntax in arrow shorthand
      if (inner_node->type == AST_ARRAY) {
        inner = parse_type_node(inner_node);
      } else if (inner_node->type == AST_SYMBOL) {
        inner = type_from_name(inner_node->symbol);
        if (!inner)
          inner = type_layout_ref(inner_node->symbol);
      }

      if (!inner)
        return NULL;
      return type_ptr(inner);
    }

    struct AST *type_node = items[i + 1];

    if (type_node->type == AST_SYMBOL) {
      const char *tn = type_node->symbol;
      if (strcmp(tn, "Arr") == 0) {
        Type *elem_type = NULL;
        int64_t size = -1;
        /* Support both orderings:
         *   Arr :: ElemType :: Size  (e.g. Arr :: U8 :: 256)
         *   Arr :: Size :: ElemType  (e.g. Arr :: 256 :: U8) */
        if (i + 2 < count && items[i + 2]->type == AST_SYMBOL &&
            strcmp(items[i + 2]->symbol, "::") == 0 && i + 3 < count) {
          struct AST *a = items[i + 3];
          if (a->type == AST_NUMBER) {
            /* Arr :: Size :: ElemType */
            size = (int64_t)a->number;
            if (i + 4 < count && items[i + 4]->type == AST_SYMBOL &&
                strcmp(items[i + 4]->symbol, "::") == 0 && i + 5 < count &&
                items[i + 5]->type == AST_SYMBOL) {
              elem_type = type_from_name(items[i + 5]->symbol);
              if (!elem_type)
                elem_type = type_layout_ref(items[i + 5]->symbol);
            }
          } else if (a->type == AST_SYMBOL) {
            /* Arr :: ElemType :: Size */
            elem_type = type_from_name(a->symbol);
            if (!elem_type)
              elem_type = type_layout_ref(a->symbol);
            if (i + 4 < count && items[i + 4]->type == AST_SYMBOL &&
                strcmp(items[i + 4]->symbol, "::") == 0 && i + 5 < count &&
                items[i + 5]->type == AST_NUMBER) {
              size = (int64_t)items[i + 5]->number;
            }
          }
        }
        return type_arr(elem_type, size);
      }
      if (strcmp(tn, "Pointer") == 0) {
        if (i + 2 < count && items[i + 2]->type == AST_SYMBOL &&
            strcmp(items[i + 2]->symbol, "::") == 0 && i + 3 < count &&
            items[i + 3]->type == AST_SYMBOL) {
          Type *inner = type_from_name(items[i + 3]->symbol);
          if (!inner)
            inner = type_layout_ref(items[i + 3]->symbol);
          return type_ptr(inner);
        }
        return type_ptr(NULL);
      }
    }

    return parse_type_slice(items, i + 1, count);
  }
  return NULL;
}

// Compute field sizes and offsets, respecting packed/align.
// Returns the total struct size.
// elem_size_fn: callback that returns byte size for a type name.
int layout_compute_offsets(LayoutField *fields, int count, bool packed,
                           int (*elem_size_fn)(const char *type_name)) {
  int offset = 0;
  for (int i = 0; i < count; i++) {
    // If size is already filled (codegen path), use it directly.
    // If not and elem_size_fn is provided, use it.
    int sz = fields[i].size;
    if (sz <= 0 && elem_size_fn)
      sz = elem_size_fn(fields[i].name);
    if (sz <= 0)
      sz = 8; // fallback

    if (!packed && sz > 1) {
      int align = sz < 8 ? sz : 8;
      offset = (offset + align - 1) & ~(align - 1);
    }
    fields[i].offset = offset;
    fields[i].size = sz;
    offset += sz;
  }
  return offset;
}
