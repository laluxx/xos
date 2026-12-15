#include "reader.h"
#include "features.h"
#include "pmatch.h"
#include "reader_syntax.h"
#include "types.h"
#include "wisp.h"
#include "wisp_syntax_policy.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DA_PUSH(array, count, capacity, item)                                  \
  do {                                                                         \
    if ((count) >= (capacity)) {                                               \
      int _new_capacity = (capacity) == 0 ? 8 : (capacity) * 2;                \
      void *_grown =                                                           \
          realloc((array), sizeof(*(array)) * (size_t)_new_capacity);          \
      if (!_grown)                                                             \
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,                 \
                        "out of memory while growing parser list");            \
      (array) = _grown;                                                        \
      (capacity) = _new_capacity;                                              \
    }                                                                          \
    (array)[(count)++] = (item);                                               \
  } while (0)

MONAD_THREAD_LOCAL jmp_buf g_reader_escape;
MONAD_THREAD_LOCAL bool g_reader_escape_set = false;
MONAD_THREAD_LOCAL char g_reader_error_msg[4096];
static MONAD_THREAD_LOCAL MonDiagnosticPolicy g_reader_diagnostic_policy = {
    .warning_groups = MON_WARNING_GROUP_DEFAULT,
    .format = MON_DIAGNOSTIC_FORMAT_HUMAN,
};

static void reader_warning_with_id(MonDiagnosticId id, const char *filename,
                                   int line, int column, const char *format,
                                   ...);
static AST *parse_expr_base(Parser *p);
static int split_layout_method_signature(char *signature, char **parts,
                                         int part_capacity);

typedef enum {
  STRUCTURAL_TYPE_VARIABLE,
  STRUCTURAL_TYPE_UNIT,
  STRUCTURAL_TYPE_PRODUCT,
  STRUCTURAL_TYPE_SOLO
} ReaderStructuralTypeKind;

typedef struct ReaderStructuralType {
  ReaderStructuralTypeKind kind;
  char *name;
  struct ReaderStructuralType *left;
  struct ReaderStructuralType *right;
} ReaderStructuralType;

typedef struct {
  char *name;
  char *type_name;
} ReaderStructuralLeaf;

static void reader_structural_type_free(ReaderStructuralType *type);
static ReaderStructuralType *reader_structural_type_parse(const char *text);
static AST *reader_synthesize_structural_method(const char *signature,
                                                const char *return_type,
                                                ASTParam *params,
                                                int param_count,
                                                AST **pattern_match);

MONAD_THREAD_LOCAL int g_quote_depth = 0;
MONAD_THREAD_LOCAL int g_srcmap_line_bias = 0;
MONAD_THREAD_LOCAL int g_srcmap_col_bias = 0;
MONAD_THREAD_LOCAL int g_srcmap_abs_line = 0;
MONAD_THREAD_LOCAL int g_scope_depth = 0;

MONAD_THREAD_LOCAL int (*g_param_kind_is_func)(const char *func_name,
                                               int arg_index) = NULL;
MONAD_THREAD_LOCAL int (*g_is_known_function)(const char *name) = NULL;

/* Pending defines emitted by layout where blocks */
static MONAD_THREAD_LOCAL AST **g_pending_defines = NULL;
static MONAD_THREAD_LOCAL int g_pending_define_count = 0;
static MONAD_THREAD_LOCAL unsigned long g_tuple_def_counter = 0;
static MONAD_THREAD_LOCAL unsigned long g_match_target_counter = 0;

/// Layout Registry for Pattern Matching

typedef struct {
  char *name;
  char **fields;
  int field_count;
} LayoutRegistryEntry;

static MONAD_THREAD_LOCAL LayoutRegistryEntry *g_layouts = NULL;
static MONAD_THREAD_LOCAL int g_layout_count = 0;
static MONAD_THREAD_LOCAL int g_layout_cap = 0;

typedef struct {
  char *name;
  int nat_parameter_count;
} ReaderNatTypeArity;

static MONAD_THREAD_LOCAL ReaderNatTypeArity *g_nat_type_arities = NULL;
static MONAD_THREAD_LOCAL int g_nat_type_arity_count = 0;
static MONAD_THREAD_LOCAL int g_nat_type_arity_capacity = 0;

static int reader_registered_nat_type_arity(const char *name, size_t length) {
  for (int i = 0; i < g_nat_type_arity_count; i++) {
    if (strlen(g_nat_type_arities[i].name) == length &&
        memcmp(g_nat_type_arities[i].name, name, length) == 0)
      return g_nat_type_arities[i].nat_parameter_count;
  }
  return 0;
}

static int reader_kind_leading_nat_parameters(const char *kind_signature) {
  int count = 0;
  const char *scan = kind_signature;
  while (scan) {
    while (isspace((unsigned char)*scan))
      scan++;
    if (strncmp(scan, "Nat", 3) != 0 || isalnum((unsigned char)scan[3]) ||
        scan[3] == '_')
      break;
    scan += 3;
    while (isspace((unsigned char)*scan))
      scan++;
    if (scan[0] == '-' && scan[1] == '>')
      scan += 2;
    else if (strncmp(scan, "→", strlen("→")) == 0)
      scan += strlen("→");
    else
      break;
    count++;
  }
  return count;
}

static bool reader_register_nat_type_arity(const char *name,
                                           const char *kind_signature) {
  int count = reader_kind_leading_nat_parameters(kind_signature);
  if (!name || count <= 0)
    return true;
  for (int i = 0; i < g_nat_type_arity_count; i++) {
    if (strcmp(g_nat_type_arities[i].name, name) == 0) {
      g_nat_type_arities[i].nat_parameter_count = count;
      return true;
    }
  }
  if (g_nat_type_arity_count == g_nat_type_arity_capacity) {
    int capacity =
        g_nat_type_arity_capacity ? g_nat_type_arity_capacity * 2 : 8;
    ReaderNatTypeArity *grown =
        realloc(g_nat_type_arities, sizeof(*grown) * (size_t)capacity);
    if (!grown)
      return false;
    g_nat_type_arities = grown;
    g_nat_type_arity_capacity = capacity;
  }
  char *copy = strdup(name);
  if (!copy)
    return false;
  g_nat_type_arities[g_nat_type_arity_count++] =
      (ReaderNatTypeArity){copy, count};
  return true;
}

static void reader_clear_nat_type_arities(void) {
  for (int i = 0; i < g_nat_type_arity_count; i++)
    free(g_nat_type_arities[i].name);
  free(g_nat_type_arities);
  g_nat_type_arities = NULL;
  g_nat_type_arity_count = 0;
  g_nat_type_arity_capacity = 0;
}

void register_layout_fields(const char *name, ASTLayoutField *fields,
                            int count) {
  if (g_layout_count >= g_layout_cap) {
    g_layout_cap = g_layout_cap == 0 ? 8 : g_layout_cap * 2;
    g_layouts = realloc(g_layouts, sizeof(LayoutRegistryEntry) * g_layout_cap);
  }
  g_layouts[g_layout_count].name = strdup(name);
  g_layouts[g_layout_count].fields = malloc(sizeof(char *) * count);
  for (int i = 0; i < count; i++) {
    g_layouts[g_layout_count].fields[i] = strdup(fields[i].name);
  }
  g_layouts[g_layout_count].field_count = count;
  g_layout_count++;
}

const char *layout_get_field_name(const char *layout_name, int index) {
  if (!layout_name)
    return NULL;
  for (int i = 0; i < g_layout_count; i++) {
    if (strcmp(g_layouts[i].name, layout_name) == 0) {
      if (index >= 0 && index < g_layouts[i].field_count)
        return g_layouts[i].fields[index];
      return NULL;
    }
  }
  return NULL;
}

static int reader_layout_constructor_arity(const char *layout_name) {
  if (!layout_name)
    return 0;
  for (int i = 0; i < g_layout_count; i++)
    if (strcmp(g_layouts[i].name, layout_name) == 0)
      return g_layouts[i].field_count;
  return 0;
}

static void reader_collect_nat_index_names(const char *expression,
                                           size_t length, char **names,
                                           int *name_count, int capacity) {
  for (size_t i = 0; i < length && *name_count < capacity;) {
    if (!islower((unsigned char)expression[i])) {
      i++;
      continue;
    }
    size_t start = i++;
    while (i < length &&
           (isalnum((unsigned char)expression[i]) || expression[i] == '_'))
      i++;
    size_t name_length = i - start;
    bool hyphenated = (i < length && expression[i] == '-') ||
                      (start > 0 && expression[start - 1] == '-');
    if (hyphenated || name_length == 0)
      continue;
    char *name = strndup(expression + start, name_length);
    if (!name)
      return;
    bool duplicate = false;
    for (int j = 0; j < *name_count; j++)
      duplicate |= strcmp(names[j], name) == 0;
    if (duplicate) {
      free(name);
      continue;
    }
    names[(*name_count)++] = name;
  }
}

static int reader_signature_nat_index_names(const char *signature, char **names,
                                            int capacity) {
  int count = 0;
  if (!signature || !names || capacity <= 0)
    return 0;
  for (const char *scan = signature; *scan && count < capacity;) {
    if (!isalpha((unsigned char)*scan) && *scan != '_') {
      scan++;
      continue;
    }
    const char *token_start = scan++;
    while (isalnum((unsigned char)*scan) || *scan == '_')
      scan++;
    size_t token_length = (size_t)(scan - token_start);
    int dimension_count =
        reader_registered_nat_type_arity(token_start, token_length);
    if (dimension_count == 0)
      dimension_count =
          token_length == 3 && memcmp(token_start, "Mat", 3) == 0   ? 2
          : token_length == 3 && memcmp(token_start, "Vec", 3) == 0 ? 1
          : token_length == 3 && memcmp(token_start, "Fin", 3) == 0 ? 1
                                                                    : 0;
    if (!dimension_count ||
        (token_start > signature &&
         (isalnum((unsigned char)token_start[-1]) || token_start[-1] == '_')))
      continue;

    const char *argument = scan;
    for (int dimension = 0; dimension < dimension_count; dimension++) {
      while (isspace((unsigned char)*argument))
        argument++;
      if (!*argument || *argument == '-' || *argument == '>' ||
          *argument == '?' || *argument == ',')
        break;
      const char *argument_end = argument;
      if (*argument == '(') {
        int depth = 0;
        do {
          if (*argument_end == '(')
            depth++;
          else if (*argument_end == ')')
            depth--;
          argument_end++;
        } while (*argument_end && depth > 0);
      } else {
        while (*argument_end && !isspace((unsigned char)*argument_end) &&
               *argument_end != ')' && *argument_end != ']' &&
               *argument_end != ',' &&
               !(*argument_end == '-' && argument_end[1] == '>'))
          argument_end++;
      }
      reader_collect_nat_index_names(
          argument, (size_t)(argument_end - argument), names, &count, capacity);
      argument = argument_end;
    }
    scan = argument;
  }
  return count;
}

static int reader_append_hidden_nat_indices(ASTParam **params, int *param_count,
                                            const char *signature) {
  char *indices[32] = {0};
  int index_count = reader_signature_nat_index_names(signature, indices, 32);
  int append_count = 0;
  for (int i = 0; i < index_count; i++) {
    bool already_bound = false;
    for (int j = 0; j < *param_count; j++)
      already_bound |=
          (*params)[j].name && strcmp((*params)[j].name, indices[i]) == 0;
    if (already_bound) {
      free(indices[i]);
      indices[i] = NULL;
      continue;
    }
    append_count++;
  }
  if (!append_count) {
    return 0;
  }
  ASTParam *grown = realloc(*params, sizeof(**params) *
                                         (size_t)(*param_count + append_count));
  if (!grown) {
    for (int i = 0; i < index_count; i++)
      free(indices[i]);
    return -1;
  }
  *params = grown;
  memmove(*params + append_count, *params,
          sizeof(**params) * (size_t)*param_count);
  int out = 0;
  int hidden_count = 0;
  for (int i = 0; i < index_count; i++) {
    if (!indices[i])
      continue;
    ASTParam *parameter = &(*params)[out++];
    memset(parameter, 0, sizeof(*parameter));
    parameter->name = indices[i];
    parameter->type_name = strdup("Nat");
    if (!parameter->type_name) {
      for (int j = i + 1; j < index_count; j++)
        free(indices[j]);
      return -1;
    }
    parameter->is_anon = false;
    hidden_count++;
  }
  *param_count += hidden_count;
  return hidden_count;
}

static char *reader_function_shape_signature(const ASTParam *params,
                                             int param_count,
                                             const char *return_type) {
  size_t capacity = 1;
  for (int i = 0; i < param_count; i++) {
    size_t length = params[i].type_name ? strlen(params[i].type_name) : 0;
    if (length > SIZE_MAX - capacity - 1)
      return NULL;
    capacity += length + 1;
  }
  if (return_type) {
    size_t length = strlen(return_type);
    if (length > SIZE_MAX - capacity - 1)
      return NULL;
    capacity += length + 1;
  }
  char *signature = malloc(capacity);
  if (!signature)
    return NULL;
  char *write = signature;
  for (int i = 0; i < param_count; i++) {
    if (!params[i].type_name)
      continue;
    if (write != signature)
      *write++ = ' ';
    size_t length = strlen(params[i].type_name);
    memcpy(write, params[i].type_name, length);
    write += length;
  }
  if (return_type) {
    if (write != signature)
      *write++ = ' ';
    size_t length = strlen(return_type);
    memcpy(write, return_type, length);
    write += length;
  }
  *write = '\0';
  return signature;
}

static bool reader_type_allows_ragged_axes(const AST *type_syntax) {
  if (!type_syntax)
    return false;
  if (type_syntax->type == AST_SYMBOL && type_syntax->symbol &&
      (strstr(type_syntax->symbol, "..") != NULL ||
       strchr(type_syntax->symbol, '?') != NULL))
    return true;
  if (type_syntax->type == AST_LIST) {
    for (size_t i = 0; i < type_syntax->list.count; i++)
      if (reader_type_allows_ragged_axes(type_syntax->list.items[i]))
        return true;
  }
  return false;
}

bool layout_registry_has_field(const char *layout_name,
                               const char *field_name) {
  if (!layout_name || !field_name)
    return false;
  for (int i = 0; i < g_layout_count; i++) {
    if (strcmp(g_layouts[i].name, layout_name) != 0)
      continue;
    for (int j = 0; j < g_layouts[i].field_count; j++)
      if (strcmp(g_layouts[i].fields[j], field_name) == 0)
        return true;
  }
  return false;
}

typedef struct {
  char *layout_name;
  char *field_name;
  char *docstring;
} LayoutFieldDocEntry;

static MONAD_THREAD_LOCAL LayoutFieldDocEntry *g_layout_field_docs = NULL;
static MONAD_THREAD_LOCAL int g_layout_field_doc_count = 0;
static MONAD_THREAD_LOCAL int g_layout_field_doc_cap = 0;

struct ReaderPersistentState {
  LayoutRegistryEntry *layouts;
  int layout_count;
  int layout_cap;
  LayoutFieldDocEntry *docs;
  int doc_count;
  int doc_cap;
};

static MONAD_THREAD_LOCAL ReaderPersistentState *g_bound_reader_state;
static MONAD_THREAD_LOCAL ReaderPersistentState g_saved_reader_state;

ReaderPersistentState *reader_persistent_state_create(void) {
  return calloc(1, sizeof(ReaderPersistentState));
}

static void reader_persistent_state_clear(ReaderPersistentState *state) {
  for (int i = 0; i < state->layout_count; i++) {
    free(state->layouts[i].name);
    for (int j = 0; j < state->layouts[i].field_count; j++)
      free(state->layouts[i].fields[j]);
    free(state->layouts[i].fields);
  }
  free(state->layouts);
  for (int i = 0; i < state->doc_count; i++) {
    free(state->docs[i].layout_name);
    free(state->docs[i].field_name);
    free(state->docs[i].docstring);
  }
  free(state->docs);
  memset(state, 0, sizeof(*state));
}

void reader_persistent_state_destroy(ReaderPersistentState *state) {
  if (!state || state == g_bound_reader_state)
    return;
  reader_persistent_state_clear(state);
  free(state);
}

bool reader_persistent_state_enter(ReaderPersistentState *state) {
  if (!state || g_bound_reader_state)
    return false;
  g_saved_reader_state = (ReaderPersistentState){
      g_layouts,           g_layout_count,           g_layout_cap,
      g_layout_field_docs, g_layout_field_doc_count, g_layout_field_doc_cap};
  g_layouts = state->layouts;
  g_layout_count = state->layout_count;
  g_layout_cap = state->layout_cap;
  g_layout_field_docs = state->docs;
  g_layout_field_doc_count = state->doc_count;
  g_layout_field_doc_cap = state->doc_cap;
  memset(state, 0, sizeof(*state));
  g_bound_reader_state = state;
  return true;
}

void reader_persistent_state_leave(ReaderPersistentState *state) {
  if (!state || g_bound_reader_state != state)
    return;
  *state = (ReaderPersistentState){
      g_layouts,           g_layout_count,           g_layout_cap,
      g_layout_field_docs, g_layout_field_doc_count, g_layout_field_doc_cap};
  g_layouts = g_saved_reader_state.layouts;
  g_layout_count = g_saved_reader_state.layout_count;
  g_layout_cap = g_saved_reader_state.layout_cap;
  g_layout_field_docs = g_saved_reader_state.docs;
  g_layout_field_doc_count = g_saved_reader_state.doc_count;
  g_layout_field_doc_cap = g_saved_reader_state.doc_cap;
  memset(&g_saved_reader_state, 0, sizeof(g_saved_reader_state));
  g_bound_reader_state = NULL;
}

static void register_layout_field_docstring(const char *layout_name,
                                            const char *field_name,
                                            const char *docstring) {
  if (!layout_name || !field_name || !docstring || !docstring[0])
    return;

  for (int i = 0; i < g_layout_field_doc_count; i++) {
    if (strcmp(g_layout_field_docs[i].layout_name, layout_name) == 0 &&
        strcmp(g_layout_field_docs[i].field_name, field_name) == 0) {
      free(g_layout_field_docs[i].docstring);
      g_layout_field_docs[i].docstring = strdup(docstring);
      return;
    }
  }

  if (g_layout_field_doc_count >= g_layout_field_doc_cap) {
    g_layout_field_doc_cap =
        g_layout_field_doc_cap == 0 ? 8 : g_layout_field_doc_cap * 2;
    g_layout_field_docs =
        realloc(g_layout_field_docs,
                sizeof(LayoutFieldDocEntry) * g_layout_field_doc_cap);
  }

  g_layout_field_docs[g_layout_field_doc_count].layout_name =
      strdup(layout_name);
  g_layout_field_docs[g_layout_field_doc_count].field_name = strdup(field_name);
  g_layout_field_docs[g_layout_field_doc_count].docstring = strdup(docstring);
  g_layout_field_doc_count++;
}

const char *layout_get_field_docstring(const char *layout_name,
                                       const char *field_name) {
  if (!layout_name || !field_name)
    return NULL;

  for (int i = 0; i < g_layout_field_doc_count; i++) {
    if (strcmp(g_layout_field_docs[i].layout_name, layout_name) == 0 &&
        strcmp(g_layout_field_docs[i].field_name, field_name) == 0)
      return g_layout_field_docs[i].docstring;
  }

  return NULL;
}

/// Local function tracking for the parser

typedef struct {
  char *name;
  int arity;
} LocalFuncEntry;

typedef struct {
  char *alias;
  char *target;
  int arity;
  int declared_arity;
  bool valid;
} FunctionArityAlias;

static MONAD_THREAD_LOCAL LocalFuncEntry *g_local_funcs = NULL;
static MONAD_THREAD_LOCAL int g_local_func_count = 0;
static MONAD_THREAD_LOCAL int g_local_func_cap = 0;
static MONAD_THREAD_LOCAL FunctionArityAlias *g_function_aliases = NULL;
static MONAD_THREAD_LOCAL size_t g_function_alias_count = 0;
static MONAD_THREAD_LOCAL size_t g_function_alias_capacity = 0;

static void register_local_func_arity(const char *name, int arity) {
  if (!name)
    return;
  for (int i = 0; i < g_local_func_count; i++) {
    if (strcmp(g_local_funcs[i].name, name) == 0) {
      if (arity > g_local_funcs[i].arity)
        g_local_funcs[i].arity = arity;
      return;
    }
  }
  if (g_local_func_count >= g_local_func_cap) {
    int capacity = g_local_func_cap == 0 ? 8 : g_local_func_cap * 2;
    LocalFuncEntry *grown =
        realloc(g_local_funcs, sizeof(LocalFuncEntry) * (size_t)capacity);
    if (!grown)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while tracking local functions");
    g_local_funcs = grown;
    g_local_func_cap = capacity;
  }
  g_local_funcs[g_local_func_count].name = malloc(strlen(name) + 1);
  if (!g_local_funcs[g_local_func_count].name)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while tracking local functions");
  strcpy(g_local_funcs[g_local_func_count].name, name);
  g_local_funcs[g_local_func_count].arity = arity;
  g_local_func_count++;
}

static bool is_local_callable(const char *name) {
  if (!name)
    return false;
  for (int i = 0; i < g_local_func_count; i++) {
    if (strcmp(g_local_funcs[i].name, name) == 0)
      return g_local_funcs[i].arity > 0;
  }
  return false;
}

static int function_name_suffix(const char *name, char **base_out) {
  if (!name || !base_out)
    return -1;
  *base_out = NULL;

  const char *digits = NULL;
  const char *slash = strrchr(name, '/');
  if (slash && slash[1]) {
    digits = slash + 1;
    for (const char *p = digits; *p; p++)
      if (*p < '0' || *p > '9')
        digits = NULL;
    if (digits)
      *base_out = strndup(name, (size_t)(slash - name));
  } else {
    const char *p = name + strlen(name);
    while (p > name && p[-1] >= '0' && p[-1] <= '9')
      p--;
    if (p < name + strlen(name)) {
      digits = p;
      *base_out = strndup(name, (size_t)(p - name));
    }
  }

  if (!digits || !*base_out || !(*base_out)[0]) {
    free(*base_out);
    *base_out = NULL;
    return -1;
  }
  errno = 0;
  char *end = NULL;
  long parsed = strtol(digits, &end, 10);
  if (errno || !end || *end || parsed > INT_MAX) {
    free(*base_out);
    *base_out = NULL;
    return -1;
  }
  return (int)parsed;
}

static bool function_alias_add(const char *alias, const char *target, int arity,
                               int declared_arity, bool valid) {
  if (!alias || !target || !strcmp(alias, target))
    return true;
  for (size_t i = 0; i < g_function_alias_count; i++) {
    FunctionArityAlias *entry = &g_function_aliases[i];
    if (strcmp(entry->alias, alias) == 0)
      return strcmp(entry->target, target) == 0 && entry->valid == valid &&
             entry->declared_arity == declared_arity;
  }
  if (g_function_alias_count == g_function_alias_capacity) {
    size_t next = g_function_alias_capacity ? g_function_alias_capacity * 2 : 8;
    FunctionArityAlias *grown =
        realloc(g_function_aliases, next * sizeof(*g_function_aliases));
    if (!grown)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while registering function aliases");
    g_function_aliases = grown;
    g_function_alias_capacity = next;
  }
  FunctionArityAlias *entry = &g_function_aliases[g_function_alias_count++];
  entry->alias = strdup(alias);
  entry->target = strdup(target);
  entry->arity = arity;
  entry->declared_arity = declared_arity;
  entry->valid = valid;
  if (!entry->alias || !entry->target)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while registering function aliases");
  return true;
}

static const FunctionArityAlias *function_alias_find(const char *name) {
  for (size_t i = 0; name && i < g_function_alias_count; i++)
    if (strcmp(g_function_aliases[i].alias, name) == 0)
      return &g_function_aliases[i];
  return NULL;
}

static bool reader_is_known_callable_name(const char *name) {
  if (!name)
    return false;
  if (g_is_known_function && g_is_known_function(name))
    return true;
  return is_local_callable(name);
}

/// Multiline -| comments |-

MONAD_THREAD_LOCAL CommentSpan *g_comment_spans = NULL;
MONAD_THREAD_LOCAL int g_comment_count = 0;
MONAD_THREAD_LOCAL int g_comment_cap = 0;

MONAD_THREAD_LOCAL DrawerSpan *g_drawer_spans = NULL;
MONAD_THREAD_LOCAL int g_drawer_count = 0;
MONAD_THREAD_LOCAL int g_drawer_cap = 0;

static void comment_map_free(void) {
  free(g_comment_spans);
  g_comment_spans = NULL;
  g_comment_count = 0;
  g_comment_cap = 0;
}

static void comment_map_add(int open_pos, int close_pos, int para_end) {
  if (g_comment_count >= g_comment_cap) {
    g_comment_cap = g_comment_cap == 0 ? 8 : g_comment_cap * 2;
    g_comment_spans =
        realloc(g_comment_spans, sizeof(CommentSpan) * g_comment_cap);
  }
  g_comment_spans[g_comment_count].open_pos = open_pos;
  g_comment_spans[g_comment_count].close_pos = close_pos;
  g_comment_spans[g_comment_count].para_end = para_end;
  g_comment_count++;
}

static int line_comment_marker_len_at(const char *s) {
  const unsigned char *p = (const unsigned char *)s;
  if (p[0] == ';')
    return 1;
  if (p[0] == 0xE2 && p[1] == 0x80 && p[2] == 0xA2)
    return 3; /* • */
  if (p[0] == 0xE2 && p[1] == 0x95 && p[2] == 0xAD)
    return 3;
  if (p[0] == 0xE2 && p[1] == 0x95 && p[2] == 0xAE)
    return 3;
  if (p[0] == 0xE2 && p[1] == 0x95 && p[2] == 0xAF)
    return 3;
  if (p[0] == 0xE2 && p[1] == 0x95 && p[2] == 0xB0)
    return 3;
  return 0;
}

static void drawer_map_free(void) {
  free(g_drawer_spans);
  g_drawer_spans = NULL;
  g_drawer_count = 0;
  g_drawer_cap = 0;
}

static void drawer_map_add(int open_pos, int close_end) {
  if (g_drawer_count >= g_drawer_cap) {
    g_drawer_cap = g_drawer_cap == 0 ? 8 : g_drawer_cap * 2;
    g_drawer_spans = realloc(g_drawer_spans, sizeof(DrawerSpan) * g_drawer_cap);
  }
  g_drawer_spans[g_drawer_count].open_pos = open_pos;
  g_drawer_spans[g_drawer_count].close_end = close_end;
  g_drawer_count++;
}

static bool drawer_name_char(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
         (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '?' ||
         c == '!' || c == ' ' || c > 127;
}

static bool drawer_marker_at_line(const char *source, int line_start,
                                  int line_end, int *marker_pos,
                                  char **name_out) {
  int p = line_start;
  while (p < line_end && (source[p] == ' ' || source[p] == '\t'))
    p++;

  if (p >= line_end || source[p] != ':')
    return false;

  int name_start = p + 1;
  int q = name_start;
  while (q < line_end && source[q] != ':') {
    if (!drawer_name_char((unsigned char)source[q]))
      return false;
    q++;
  }

  if (q >= line_end || q == name_start)
    return false;

  int r = q + 1;
  while (r < line_end && (source[r] == ' ' || source[r] == '\t'))
    r++;
  if (r != line_end)
    return false;

  size_t name_len = (size_t)(q - name_start);
  char *name = malloc(name_len + 1);
  if (!name)
    return false;
  memcpy(name, source + name_start, name_len);
  name[name_len] = '\0';

  *marker_pos = p;
  *name_out = name;
  return true;
}

void drawer_map_build(const char *source) {
  drawer_map_free();
  if (!source)
    return;

  int len = (int)strlen(source);
  int line_start = 0;
  while (line_start < len) {
    int line_end = line_start;
    while (line_end < len && source[line_end] != '\n')
      line_end++;

    int marker_pos = -1;
    char *name = NULL;
    if (!drawer_marker_at_line(source, line_start, line_end, &marker_pos,
                               &name)) {
      line_start = line_end < len ? line_end + 1 : line_end;
      continue;
    }

    int scan_start = line_end < len ? line_end + 1 : line_end;
    int close_end = -1;
    int scan_line = scan_start;
    while (scan_line < len) {
      int scan_line_end = scan_line;
      while (scan_line_end < len && source[scan_line_end] != '\n')
        scan_line_end++;

      int close_marker_pos = -1;
      char *close_name = NULL;
      if (drawer_marker_at_line(source, scan_line, scan_line_end,
                                &close_marker_pos, &close_name)) {
        bool same = strcmp(name, close_name) == 0;
        free(close_name);
        if (same) {
          close_end = scan_line_end < len ? scan_line_end + 1 : scan_line_end;
          break;
        }
      }

      scan_line = scan_line_end < len ? scan_line_end + 1 : scan_line_end;
    }

    free(name);

    if (close_end >= 0) {
      drawer_map_add(marker_pos, close_end);
      line_start = close_end;
    } else {
      line_start = scan_start;
    }
  }
}

static DrawerSpan *drawer_map_lookup(int pos) {
  for (int i = 0; i < g_drawer_count; i++)
    if (g_drawer_spans[i].open_pos == pos)
      return &g_drawer_spans[i];
  return NULL;
}

/* Pre-scan the entire source once, building the comment map.
 * For each -| found:
 *   - scan forward for |-
 *   - if found: block comment, record open/close positions
 *   - if EOF first: paragraph comment, end = first blank line after open
 */
void comment_map_build(const char *source) {
  comment_map_free();
  int len = (int)strlen(source);
  int i = 0;
  while (i < len - 1) {
    /* Skip line comments so we do not find -| inside them. */
    if (line_comment_marker_len_at(source + i) > 0) {
      while (i < len && source[i] != '\n')
        i++;
      continue;
    }
    /* Skip string literals */
    if (source[i] == '"') {
      i++;
      while (i < len && source[i] != '"') {
        if (source[i] == '\\')
          i++;
        i++;
      }
      if (i < len)
        i++; /* skip closing " */
      continue;
    }
    /* Detect -| */
    if (source[i] == '-' && source[i + 1] == '|') {
      int open_pos = i;
      i += 2; /* skip past -| */

      /* Scan forward for |-
       * If we hit another -| before finding |-, the original -| is a
       * paragraph comment. Reset i to the new -| so the outer loop
       * processes it next.                                             */
      int close_pos = -1;
      while (i < len - 1) {
        if (source[i] == '|' && source[i + 1] == '-') {
          close_pos = i;
          i += 2;
          break;
        }
        if (source[i] == '-' && source[i + 1] == '|') {
          /* found another -| before |- : original is paragraph comment */
          /* leave i here so outer loop picks up this new -| next */
          break;
        }
        i++;
      }

      if (close_pos >= 0) {
        /* Block comment — open_pos to close_pos+2 */
        comment_map_add(open_pos, close_pos, -1);
      } else {
        /* No |- found — paragraph comment.
         * End = position after first blank line following open_pos.
         * A blank line = \n\n or \n followed by whitespace-only line. */
        int para_end = len; /* default: to EOF */
        int j = open_pos + 2;
        while (j < len) {
          if (source[j] == '\n') {
            /* Check if next line is blank (empty or whitespace only) */
            int k = j + 1;
            while ((k < len && source[k] == ' ') ||
                   (k < len && source[k] == '\t'))
              k++;
            if (k >= len || source[k] == '\n') {
              /* blank line found — paragraph ends here */
              para_end = j;
              break;
            }
          }
          j++;
        }
        comment_map_add(open_pos, -1, para_end);
      }
      continue;
    }
    i++;
  }
}

/* Look up position in comment map — returns the CommentSpan if pos
 * is at an open_pos, NULL otherwise. */
static CommentSpan *comment_map_lookup(int pos) {
  for (int i = 0; i < g_comment_count; i++)
    if (g_comment_spans[i].open_pos == pos)
      return &g_comment_spans[i];
  return NULL;
}

/// Error reporting context

MONAD_THREAD_LOCAL const char *current_filename = NULL;
MONAD_THREAD_LOCAL const char *current_source = NULL;
static MONAD_THREAD_LOCAL char g_reader_self_type_name[256];
static MONAD_THREAD_LOCAL char g_reader_module_name[512];
static MONAD_THREAD_LOCAL char **g_reader_self_type_members = NULL;
static MONAD_THREAD_LOCAL size_t g_reader_self_type_member_count = 0;

MONAD_THREAD_LOCAL const char *original_source = NULL;
static MONAD_THREAD_LOCAL bool g_allow_bounded_ragged_matrix = false;

void parser_set_original_source(const char *orig_source) {
  original_source = orig_source;
  if (orig_source)
    comment_map_build(orig_source);
}

void parser_set_context(const char *filename, const char *source) {
  current_filename = filename;
  current_source = source;
  reader_clear_nat_type_arities();
  g_reader_self_type_name[0] = '\0';
  g_reader_module_name[0] = '\0';
  for (size_t i = 0; i < g_reader_self_type_member_count; i++)
    free(g_reader_self_type_members[i]);
  free(g_reader_self_type_members);
  g_reader_self_type_members = NULL;
  g_reader_self_type_member_count = 0;
  original_source = NULL;
  /* Parsing is a fresh top-level unit.  A syntax error can escape from
   * nested lambda/define parsing before its normal scope-depth decrement;
   * carrying that depth into the next form makes every later top-level
   * `define' look like an illegal local binding. */
  g_scope_depth = 0;
  g_quote_depth = 0;
  g_srcmap_line_bias = 0;
  g_srcmap_col_bias = 0;
  g_srcmap_abs_line = 0;
  if (g_local_funcs) {
    for (int i = 0; i < g_local_func_count; i++)
      free(g_local_funcs[i].name);
    g_local_func_count = 0;
  }
  for (size_t i = 0; i < g_function_alias_count; i++) {
    free(g_function_aliases[i].alias);
    free(g_function_aliases[i].target);
  }
  g_function_alias_count = 0;
  if (source) {
    comment_map_build(source);
    drawer_map_build(source);
  }
}

const char *parser_get_filename(void) {
  return current_filename ? current_filename : "<input>";
}

static bool reader_source_type_name(char *name, size_t capacity) {
  if (!name || capacity < 2 || !current_filename || !current_filename[0])
    return false;
  const char *base = current_filename;
  const char *sep = strrchr(base, '/');
  const char *backslash = strrchr(base, '\\');
  if (!sep || (backslash && backslash > sep))
    sep = backslash;
  if (sep)
    base = sep + 1;
  const char *dot = strrchr(base, '.');
  size_t length = dot ? (size_t)(dot - base) : strlen(base);
  const char *candidate = base;
  if (length == 0 || length >= capacity || base[0] < 'A' || base[0] > 'Z') {
    candidate = g_reader_module_name;
    const char *module_leaf = strrchr(candidate, '.');
    if (module_leaf)
      candidate = module_leaf + 1;
    length = strlen(candidate);
    if (length == 0 || length >= capacity || candidate[0] < 'A' ||
        candidate[0] > 'Z')
      return false;
  }
  memcpy(name, candidate, length);
  name[length] = '\0';
  return true;
}

static bool reader_self_family_name(char *name, size_t capacity,
                                    const AST *members) {
  if (reader_source_type_name(name, capacity))
    return true;
  if (!name || capacity < 2 || !members || members->type != AST_SET ||
      members->set.element_count != 1 || !members->set.elements[0] ||
      members->set.elements[0]->type != AST_SYMBOL ||
      !members->set.elements[0]->symbol)
    return false;
  const char *member = members->set.elements[0]->symbol;
  size_t length = strlen(member);
  if (length == 0 || length >= capacity || member[0] < 'A' || member[0] > 'Z')
    return false;
  memcpy(name, member, length + 1);
  return true;
}

typedef struct {
  AST *definition;
  const char *name;
  int arity;
} FunctionArityDeclaration;

static bool function_name_is_declared(const FunctionArityDeclaration *decls,
                                      size_t count, const char *name) {
  for (size_t i = 0; i < count; i++)
    if (strcmp(decls[i].name, name) == 0)
      return true;
  return false;
}

static void
collect_function_arity_declarations(AST *node, FunctionArityDeclaration **decls,
                                    size_t *count, size_t *capacity) {
  if (!node || node->type != AST_LIST)
    return;
  AST *head = node->list.count ? node->list.items[0] : NULL;
  if (head && head->type == AST_SYMBOL && head->symbol &&
      strcmp(head->symbol, "define") == 0 && node->list.count >= 3) {
    AST *name = node->list.items[1];
    AST *value = node->list.items[2];
    if (name && name->type == AST_SYMBOL && name->symbol && value &&
        value->type == AST_LAMBDA) {
      if (*count == *capacity) {
        size_t next = *capacity ? *capacity * 2 : 8;
        FunctionArityDeclaration *grown =
            realloc(*decls, next * sizeof(**decls));
        if (!grown)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, node->line,
                          node->column,
                          "out of memory while validating function arities");
        *decls = grown;
        *capacity = next;
      }
      (*decls)[(*count)++] = (FunctionArityDeclaration){
          .definition = node,
          .name = name->symbol,
          .arity = value->lambda.param_count,
      };
      return;
    }
  }

  if (head && head->type == AST_SYMBOL && head->symbol &&
      (strcmp(head->symbol, "begin") == 0 ||
       strcmp(head->symbol, "export") == 0)) {
    for (size_t i = 1; i < node->list.count; i++)
      collect_function_arity_declarations(node->list.items[i], decls, count,
                                          capacity);
  }
}

static void register_function_arities_and_aliases(AST **expressions,
                                                  size_t expression_count) {
  FunctionArityDeclaration *decls = NULL;
  size_t count = 0, capacity = 0;
  for (size_t i = 0; i < expression_count; i++)
    collect_function_arity_declarations(expressions[i], &decls, &count,
                                        &capacity);

  for (size_t i = 0; i < count; i++) {
    FunctionArityDeclaration *decl = &decls[i];
    char *base = NULL;
    int encoded_arity = function_name_suffix(decl->name, &base);
    const char *short_alias = base ? base : decl->name;
    size_t alias_capacity = strlen(short_alias) + 32;
    char *numeric_alias = malloc(alias_capacity);
    char *slash_alias = malloc(alias_capacity);
    if (!numeric_alias || !slash_alias)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, decl->definition->line,
                      decl->definition->column,
                      "out of memory while formatting arity aliases");
    snprintf(numeric_alias, alias_capacity, "%s%d", short_alias, decl->arity);
    snprintf(slash_alias, alias_capacity, "%s/%d", short_alias, decl->arity);

    if (encoded_arity >= 0 && encoded_arity != decl->arity) {
      snprintf(slash_alias, alias_capacity, "%s/%d", short_alias,
               encoded_arity);
      const char *invalid_candidates[] = {short_alias, slash_alias};
      for (size_t j = 0;
           j < sizeof(invalid_candidates) / sizeof(invalid_candidates[0]);
           j++) {
        const char *alias = invalid_candidates[j];
        if (!function_name_is_declared(decls, count, alias))
          function_alias_add(alias, decl->name, encoded_arity, decl->arity,
                             false);
      }
      free(numeric_alias);
      free(slash_alias);
      free(base);
      continue;
    }

    const char *candidates[] = {short_alias, numeric_alias, slash_alias};
    for (size_t j = 0; j < sizeof(candidates) / sizeof(candidates[0]); j++) {
      const char *alias = candidates[j];
      if (!strcmp(alias, decl->name) ||
          function_name_is_declared(decls, count, alias))
        continue;
      if (!function_alias_add(alias, decl->name, decl->arity, decl->arity,
                              true))
        reader_warning_with_id(
            MON_DIAG_CONFLICTING_ARITY_ALIAS, parser_get_filename(),
            decl->definition->line, decl->definition->column,
            "arity alias '%s' for '%s' conflicts with another function alias",
            alias, decl->name);
    }
    free(numeric_alias);
    free(slash_alias);
    free(base);
  }
  free(decls);
}

static void rewrite_function_alias_calls(AST *node) {
  if (!node)
    return;
  switch (node->type) {
  case AST_LIST:
    if (node->list.count == 0)
      return;
    {
      AST *head = node->list.items[0];
      bool is_define = head && head->type == AST_SYMBOL && head->symbol &&
                       strcmp(head->symbol, "define") == 0;
      if (!is_define && head && head->type == AST_SYMBOL && head->symbol &&
          !head->literal_str) {
        const FunctionArityAlias *alias = function_alias_find(head->symbol);
        if (alias) {
          if (alias->valid) {
            char *canonical = strdup(alias->target);
            if (!canonical)
              READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, node->line,
                              node->column,
                              "out of memory while resolving function alias");
            free(head->symbol);
            head->symbol = canonical;
          } else {
            reader_warning_with_id(
                MON_DIAG_ARITY_ALIAS_ARITY_MISMATCH, parser_get_filename(),
                node->line, node->column,
                "function '%s' encodes arity %d but declares %d parameters; "
                "alias '%s' is not registered",
                alias->target, alias->arity, alias->declared_arity,
                head->symbol);
          }
        }
      }
      if (head && head->type == AST_SYMBOL && head->symbol &&
          strcmp(head->symbol, "quote") == 0)
        return;
      for (size_t i = 0; i < node->list.count; i++)
        rewrite_function_alias_calls(node->list.items[i]);
    }
    break;
  case AST_ARRAY:
    for (size_t i = 0; i < node->array.element_count; i++)
      rewrite_function_alias_calls(node->array.elements[i]);
    break;
  case AST_LAMBDA:
    for (int i = 0; i < node->lambda.body_count; i++)
      rewrite_function_alias_calls(node->lambda.body_exprs[i]);
    break;
  case AST_RANGE:
    rewrite_function_alias_calls(node->range.start);
    rewrite_function_alias_calls(node->range.step);
    rewrite_function_alias_calls(node->range.end);
    break;
  case AST_SET:
    for (size_t i = 0; i < node->set.element_count; i++)
      rewrite_function_alias_calls(node->set.elements[i]);
    break;
  case AST_MAP:
    for (size_t i = 0; i < node->map.count; i++) {
      rewrite_function_alias_calls(node->map.keys[i]);
      rewrite_function_alias_calls(node->map.vals[i]);
    }
    break;
  case AST_JUDGMENT:
    rewrite_function_alias_calls(node->judgment.context);
    rewrite_function_alias_calls(node->judgment.expression);
    rewrite_function_alias_calls(node->judgment.equal_to);
    rewrite_function_alias_calls(node->judgment.claimed_type);
    break;
  case AST_TESTS:
    for (int i = 0; i < node->tests.count; i++)
      rewrite_function_alias_calls(node->tests.assertions[i]);
    break;
  case AST_REFINEMENT:
    rewrite_function_alias_calls(node->refinement.predicate);
    break;
  case AST_PMATCH:
    for (int i = 0; i < node->pmatch.clause_count; i++) {
      ASTPMatchClause *clause = &node->pmatch.clauses[i];
      for (int j = 0; j < clause->pattern_count; j++)
        rewrite_function_alias_calls(clause->patterns[j].value_expr);
      rewrite_function_alias_calls(clause->body);
      for (int j = 0; j < clause->guard_count; j++) {
        rewrite_function_alias_calls(clause->guard_conds[j]);
        rewrite_function_alias_calls(clause->guard_bodies[j]);
      }
    }
    break;
  default:
    break;
  }
}

typedef struct {
  const char *name;
  char *qualified_name;
} ReaderModuleMethod;

typedef struct ReaderModuleMethodScope {
  const struct ReaderModuleMethodScope *parent;
  const char **names;
  size_t count;
} ReaderModuleMethodScope;

static bool reader_method_scope_contains(const ReaderModuleMethodScope *scope,
                                         const char *name) {
  for (const ReaderModuleMethodScope *current = scope; current;
       current = current->parent) {
    for (size_t i = 0; i < current->count; i++)
      if (current->names[i] && strcmp(current->names[i], name) == 0)
        return true;
  }
  return false;
}

static const char *reader_module_method_name(const ReaderModuleMethod *methods,
                                             size_t method_count,
                                             const char *name) {
  for (size_t i = 0; i < method_count; i++)
    if (strcmp(methods[i].name, name) == 0)
      return methods[i].qualified_name;
  return NULL;
}

static void reader_method_scope_add(const char ***names, size_t *count,
                                    size_t *capacity, const char *name,
                                    AST *at) {
  if (!name)
    return;
  for (size_t i = 0; i < *count; i++)
    if (strcmp((*names)[i], name) == 0)
      return;
  if (*count == *capacity) {
    size_t next_capacity = *capacity ? *capacity * 2 : 8;
    const char **grown =
        realloc((void *)*names, sizeof(*grown) * next_capacity);
    if (!grown)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, at ? at->line : 1,
                      at ? at->column : 1,
                      "out of memory resolving module method references");
    *names = grown;
    *capacity = next_capacity;
  }
  (*names)[(*count)++] = name;
}

static void reader_collect_pattern_names(const ASTPattern *pattern,
                                         const char ***names, size_t *count,
                                         size_t *capacity, AST *at) {
  if (!pattern)
    return;
  if (pattern->kind == PAT_VAR)
    reader_method_scope_add(names, count, capacity, pattern->var_name, at);
  for (int i = 0; i < pattern->element_count; i++)
    reader_collect_pattern_names(&pattern->elements[i], names, count, capacity,
                                 at);
  reader_collect_pattern_names(pattern->tail, names, count, capacity, at);
  for (int i = 0; i < pattern->ctor_field_count; i++)
    reader_collect_pattern_names(&pattern->ctor_fields[i], names, count,
                                 capacity, at);
}

static void reader_collect_begin_definition_names(AST *begin,
                                                  const char ***names,
                                                  size_t *count,
                                                  size_t *capacity) {
  if (!begin || begin->type != AST_LIST || begin->list.count == 0 ||
      !begin->list.items[0] || begin->list.items[0]->type != AST_SYMBOL ||
      strcmp(begin->list.items[0]->symbol, "begin") != 0)
    return;
  for (size_t i = 1; i < begin->list.count; i++) {
    AST *form = begin->list.items[i];
    if (!form || form->type != AST_LIST || form->list.count < 3 ||
        !form->list.items[0] || form->list.items[0]->type != AST_SYMBOL)
      continue;
    if (strcmp(form->list.items[0]->symbol, "define") == 0 &&
        form->list.items[1] && form->list.items[1]->type == AST_SYMBOL) {
      reader_method_scope_add(names, count, capacity,
                              form->list.items[1]->symbol, form);
    } else if (strcmp(form->list.items[0]->symbol, "begin") == 0) {
      reader_collect_begin_definition_names(form, names, count, capacity);
    }
  }
}

static void reader_qualify_module_method_references(
    AST *node, const ReaderModuleMethod *methods, size_t method_count,
    const ReaderModuleMethodScope *scope) {
  if (!node)
    return;
  switch (node->type) {
  case AST_SYMBOL: {
    const char *qualified =
        node->symbol
            ? reader_module_method_name(methods, method_count, node->symbol)
            : NULL;
    if (qualified && !reader_method_scope_contains(scope, node->symbol)) {
      char *replacement = strdup(qualified);
      if (!replacement)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, node->line,
                        node->column,
                        "out of memory qualifying module method reference");
      free(node->symbol);
      node->symbol = replacement;
    }
    break;
  }
  case AST_LIST: {
    if (!node->list.count)
      break;
    AST *head = node->list.items[0];
    bool is_define = head && head->type == AST_SYMBOL && head->symbol &&
                     strcmp(head->symbol, "define") == 0;
    bool is_quote = head && head->type == AST_SYMBOL && head->symbol &&
                    strcmp(head->symbol, "quote") == 0;
    bool is_begin = head && head->type == AST_SYMBOL && head->symbol &&
                    strcmp(head->symbol, "begin") == 0;
    if (is_quote)
      break;
    if (is_begin) {
      const char **local_names = NULL;
      size_t local_count = 0;
      size_t local_capacity = 0;
      ReaderModuleMethodScope local_scope = {
          .parent = scope, .names = NULL, .count = 0};
      for (size_t i = 1; i < node->list.count; i++) {
        AST *form = node->list.items[i];
        if (form && form->type == AST_LIST && form->list.count >= 3 &&
            form->list.items[0] && form->list.items[0]->type == AST_SYMBOL &&
            strcmp(form->list.items[0]->symbol, "define") == 0 &&
            form->list.items[1] && form->list.items[1]->type == AST_SYMBOL) {
          reader_method_scope_add(&local_names, &local_count, &local_capacity,
                                  form->list.items[1]->symbol, form);
          local_scope.names = local_names;
          local_scope.count = local_count;
          for (size_t j = 2; j < form->list.count; j++)
            reader_qualify_module_method_references(
                form->list.items[j], methods, method_count, &local_scope);
        } else {
          local_scope.names = local_names;
          local_scope.count = local_count;
          reader_qualify_module_method_references(form, methods, method_count,
                                                  &local_scope);
          if (form && form->type == AST_LIST && form->list.count > 0 &&
              form->list.items[0] && form->list.items[0]->type == AST_SYMBOL &&
              strcmp(form->list.items[0]->symbol, "begin") == 0) {
            reader_collect_begin_definition_names(
                form, &local_names, &local_count, &local_capacity);
            local_scope.names = local_names;
            local_scope.count = local_count;
          }
        }
      }
      free((void *)local_names);
      break;
    }
    if (!is_define && head && head->type == AST_SYMBOL && head->symbol) {
      const char *qualified =
          reader_module_method_name(methods, method_count, head->symbol);
      if (qualified && !reader_method_scope_contains(scope, head->symbol)) {
        char *replacement = strdup(qualified);
        if (!replacement)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, head->line,
                          head->column,
                          "out of memory qualifying module method call");
        free(head->symbol);
        head->symbol = replacement;
      }
    }
    size_t first_child =
        is_define ? 2 : (head && head->type == AST_SYMBOL ? 1 : 0);
    for (size_t i = first_child; i < node->list.count; i++)
      reader_qualify_module_method_references(node->list.items[i], methods,
                                              method_count, scope);
    break;
  }
  case AST_LAMBDA: {
    const char **names = NULL;
    size_t name_count = 0;
    size_t name_capacity = 0;
    for (int i = 0; i < node->lambda.param_count; i++)
      reader_method_scope_add(&names, &name_count, &name_capacity,
                              node->lambda.params[i].name, node);
    if (node->lambda.pattern_match &&
        node->lambda.pattern_match->type == AST_PMATCH) {
      AST *patterns = node->lambda.pattern_match;
      for (int i = 0; i < patterns->pmatch.clause_count; i++)
        for (int j = 0; j < patterns->pmatch.clauses[i].pattern_count; j++)
          reader_collect_pattern_names(&patterns->pmatch.clauses[i].patterns[j],
                                       &names, &name_count, &name_capacity,
                                       node);
    }
    ReaderModuleMethodScope lambda_scope = {
        .parent = scope, .names = names, .count = name_count};
    reader_qualify_module_method_references(node->lambda.pattern_match, methods,
                                            method_count, &lambda_scope);
    for (int i = 0; i < node->lambda.body_count; i++)
      reader_qualify_module_method_references(
          node->lambda.body_exprs[i], methods, method_count, &lambda_scope);
    free((void *)names);
    break;
  }
  case AST_ARRAY:
    for (size_t i = 0; i < node->array.element_count; i++)
      reader_qualify_module_method_references(node->array.elements[i], methods,
                                              method_count, scope);
    break;
  case AST_RANGE:
    reader_qualify_module_method_references(node->range.start, methods,
                                            method_count, scope);
    reader_qualify_module_method_references(node->range.step, methods,
                                            method_count, scope);
    reader_qualify_module_method_references(node->range.end, methods,
                                            method_count, scope);
    break;
  case AST_SET:
    for (size_t i = 0; i < node->set.element_count; i++)
      reader_qualify_module_method_references(node->set.elements[i], methods,
                                              method_count, scope);
    break;
  case AST_MAP:
    for (size_t i = 0; i < node->map.count; i++) {
      reader_qualify_module_method_references(node->map.keys[i], methods,
                                              method_count, scope);
      reader_qualify_module_method_references(node->map.vals[i], methods,
                                              method_count, scope);
    }
    break;
  case AST_TESTS:
    for (int i = 0; i < node->tests.count; i++)
      reader_qualify_module_method_references(node->tests.assertions[i],
                                              methods, method_count, scope);
    break;
  case AST_REFINEMENT:
    reader_qualify_module_method_references(node->refinement.predicate, methods,
                                            method_count, scope);
    break;
  case AST_PMATCH:
    for (int i = 0; i < node->pmatch.clause_count; i++) {
      ASTPMatchClause *clause = &node->pmatch.clauses[i];
      const char **names = NULL;
      size_t name_count = 0;
      size_t name_capacity = 0;
      for (int j = 0; j < clause->pattern_count; j++)
        reader_collect_pattern_names(&clause->patterns[j], &names, &name_count,
                                     &name_capacity, node);
      ReaderModuleMethodScope clause_scope = {
          .parent = scope, .names = names, .count = name_count};
      for (int j = 0; j < clause->pattern_count; j++)
        reader_qualify_module_method_references(clause->patterns[j].value_expr,
                                                methods, method_count,
                                                &clause_scope);
      reader_qualify_module_method_references(clause->body, methods,
                                              method_count, &clause_scope);
      for (int j = 0; j < clause->guard_count; j++) {
        reader_qualify_module_method_references(clause->guard_conds[j], methods,
                                                method_count, &clause_scope);
        reader_qualify_module_method_references(
            clause->guard_bodies[j], methods, method_count, &clause_scope);
      }
      free((void *)names);
    }
    break;
  case AST_JUDGMENT:
    reader_qualify_module_method_references(node->judgment.context, methods,
                                            method_count, scope);
    reader_qualify_module_method_references(node->judgment.expression, methods,
                                            method_count, scope);
    reader_qualify_module_method_references(node->judgment.equal_to, methods,
                                            method_count, scope);
    reader_qualify_module_method_references(node->judgment.claimed_type,
                                            methods, method_count, scope);
    break;
  default:
    break;
  }
}

static bool reader_module_has_direct_definition(AST **expressions,
                                                size_t expression_count,
                                                const char *name) {
  for (size_t i = 0; i < expression_count; i++) {
    AST *expr = expressions[i];
    if (!expr || expr->type != AST_LIST || expr->list.count < 2 ||
        !expr->list.items[0] || expr->list.items[0]->type != AST_SYMBOL ||
        strcmp(expr->list.items[0]->symbol, "define") != 0 ||
        !expr->list.items[1] || expr->list.items[1]->type != AST_SYMBOL)
      continue;
    if (strcmp(expr->list.items[1]->symbol, name) == 0)
      return true;
  }
  return false;
}

static void reader_qualify_module_methods(AST **expressions,
                                          size_t expression_count) {
  if (!g_reader_module_name[0])
    return;
  size_t prefix_length = strlen(g_reader_module_name);
  char *prefix = malloc(prefix_length + 2);
  if (!prefix)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory resolving module methods");
  snprintf(prefix, prefix_length + 2, "%s.", g_reader_module_name);

  ReaderModuleMethod *methods = NULL;
  size_t method_count = 0;
  for (size_t i = 0; i < expression_count; i++) {
    AST *expr = expressions[i];
    if (!expr || expr->type != AST_LIST || expr->list.count < 3 ||
        !expr->list.items[0] || expr->list.items[0]->type != AST_SYMBOL ||
        strcmp(expr->list.items[0]->symbol, "define") != 0 ||
        !expr->list.items[1] || expr->list.items[1]->type != AST_SYMBOL ||
        !expr->list.items[1]->symbol ||
        strncmp(expr->list.items[1]->symbol, prefix, prefix_length + 1) != 0)
      continue;
    const char *name = expr->list.items[1]->symbol + prefix_length + 1;
    if (!name[0] || reader_module_has_direct_definition(expressions,
                                                        expression_count, name))
      continue;
    bool duplicate = false;
    for (size_t j = 0; j < method_count; j++)
      if (strcmp(methods[j].name, name) == 0)
        duplicate = true;
    if (duplicate)
      continue;
    ReaderModuleMethod *grown =
        realloc(methods, sizeof(*grown) * (method_count + 1));
    if (!grown)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, expr->line, expr->column,
                      "out of memory collecting module methods");
    methods = grown;
    methods[method_count].name = name;
    methods[method_count].qualified_name = strdup(expr->list.items[1]->symbol);
    if (!methods[method_count].qualified_name)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, expr->line, expr->column,
                      "out of memory collecting module method names");
    method_count++;
  }
  free(prefix);

  if (method_count) {
    ReaderModuleMethodScope root = {0};
    for (size_t i = 0; i < expression_count; i++)
      reader_qualify_module_method_references(expressions[i], methods,
                                              method_count, &root);
  }
  for (size_t i = 0; i < method_count; i++)
    free(methods[i].qualified_name);
  free(methods);
}

static __attribute__((noreturn)) void
compiler_error_message(MonDiagnosticId id, int line, int column, int end_column,
                       const char *message) {
  const char *source = original_source ? original_source : current_source;
  reader_diagnostic_raise_id(id, current_filename, line, column, end_column,
                             message, NULL);
  uint32_t start = column > 0 ? (uint32_t)column : 0;
  uint32_t end = end_column > 0 ? (uint32_t)end_column : 0;
  (void)mon_diag_emit_source(stderr, &g_reader_diagnostic_policy, id,
                             current_filename ? current_filename : "<input>",
                             line > 0 ? (uint32_t)line : 0, start,
                             line > 0 ? (uint32_t)line : 0, end, message,
                             source);

  if (g_reader_escape_set) {
    g_reader_escape_set = false;
    longjmp(g_reader_escape, 1);
  }
  exit(1);
}

static __attribute__((noreturn)) void
compiler_error_range_id(MonDiagnosticId id, int line, int column,
                        int end_column, const char *format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(g_reader_error_msg, sizeof(g_reader_error_msg), format, args);
  va_end(args);
  compiler_error_message(id, line, column, end_column, g_reader_error_msg);
}

static __attribute__((noreturn)) void compiler_error_id(MonDiagnosticId id,
                                                        int line, int column,
                                                        const char *format,
                                                        ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(g_reader_error_msg, sizeof(g_reader_error_msg), format, args);
  va_end(args);
  compiler_error_message(id, line, column, column, g_reader_error_msg);
}

void reader_set_diagnostic_policy(const MonDiagnosticPolicy *policy) {
  if (policy)
    g_reader_diagnostic_policy = *policy;
  else
    mon_diag_policy_init(&g_reader_diagnostic_policy);
}

bool reader_diagnostic_json_enabled(void) {
  return g_reader_diagnostic_policy.format == MON_DIAGNOSTIC_FORMAT_JSON;
}

void reader_emit_diagnostic_at_id(MonDiagnosticId id, const char *filename,
                                  int line, int column, int end_column,
                                  const char *message, const char *hint) {
  reader_diagnostic_raise_id(id, filename, line, column, end_column, message,
                             hint);
  uint32_t start = column > 0 ? (uint32_t)column : 0;
  uint32_t end = end_column > 0 ? (uint32_t)end_column : 0;
  (void)mon_diag_emit_with_help(
      stderr, &g_reader_diagnostic_policy, id, filename ? filename : "<input>",
      line > 0 ? (uint32_t)line : 0, start, line > 0 ? (uint32_t)line : 0, end,
      message, hint);
}

void reader_error_at_id(MonDiagnosticId id, int line, int column,
                        int end_column, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(g_reader_error_msg, sizeof(g_reader_error_msg), fmt, args);
  va_end(args);

  reader_emit_diagnostic_at_id(id, current_filename, line, column, end_column,
                               g_reader_error_msg, NULL);
  if (g_reader_escape_set) {
    g_reader_escape_set = false;
    longjmp(g_reader_escape, 1);
  }
  exit(1);
}

static void reader_warning_with_id(MonDiagnosticId id, const char *filename,
                                   int line, int column, const char *format,
                                   ...) {
  char message[2048];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  uint32_t start = column > 0 ? (uint32_t)column : 0;
  uint32_t end = start ? start + 1 : 0;
  (void)mon_diag_emit(stderr, &g_reader_diagnostic_policy, id,
                      filename ? filename : "<input>",
                      line > 0 ? (uint32_t)line : 0, start,
                      line > 0 ? (uint32_t)line : 0, end, message);
}

void reader_emit_warning_at_id(MonDiagnosticId id, const char *filename,
                               int line, int column, const char *message) {
  reader_warning_with_id(id, filename, line, column, "%s",
                         message ? message : "");
}

/// Helpers

static char *my_strndup(const char *s, size_t n) {
  char *r = malloc(n + 1);
  if (!r) {
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while copying parser text");
    return NULL;
  }
  memcpy(r, s, n);
  r[n] = '\0';
  return r;
}

static char *my_strdup(const char *s) { return my_strndup(s, strlen(s)); }

#if defined(_MSC_VER)
#define MONAD_READER_THREAD_LOCAL __declspec(thread)
#else
#define MONAD_READER_THREAD_LOCAL __thread
#endif

static MONAD_READER_THREAD_LOCAL ReaderAstLedger *current_ast_ledger;

void reader_ast_ledger_begin(ReaderAstLedger *ledger) {
  if (!ledger)
    return;
  ledger->nodes = NULL;
  ledger->count = 0;
  ledger->capacity = 0;
  ledger->previous = current_ast_ledger;
  ledger->aborting = false;
  current_ast_ledger = ledger;
}

static bool reader_ast_ledger_unregister(AST *ast) {
  ReaderAstLedger *ledger = current_ast_ledger;
  if (!ledger || !ast)
    return false;
  for (size_t i = 0; i < ledger->count; i++) {
    if (ledger->nodes[i] != ast)
      continue;
    ledger->nodes[i] = ledger->nodes[--ledger->count];
    return true;
  }
  return false;
}

AST *ast_allocate(void) {
  AST *ast = calloc(1, sizeof(*ast));
  ReaderAstLedger *ledger = current_ast_ledger;
  if (!ast) {
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while allocating syntax tree");
    return NULL;
  }
  if (!ledger)
    return ast;
  if (ledger->count == ledger->capacity) {
    size_t capacity = ledger->capacity ? ledger->capacity * 2 : 32;
    AST **nodes = realloc(ledger->nodes, capacity * sizeof(*nodes));
    if (!nodes) {
      free(ast);
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while tracking syntax tree");
      return NULL;
    }
    ledger->nodes = nodes;
    ledger->capacity = capacity;
  }
  ledger->nodes[ledger->count++] = ast;
  return ast;
}

void reader_ast_ledger_commit(ReaderAstLedger *ledger) {
  if (!ledger || current_ast_ledger != ledger)
    return;
  current_ast_ledger = ledger->previous;
  free(ledger->nodes);
  ledger->nodes = NULL;
  ledger->count = 0;
  ledger->capacity = 0;
  ledger->previous = NULL;
  ledger->aborting = false;
}

void reader_ast_ledger_abort(void *state) {
  ReaderAstLedger *ledger = state;
  if (!ledger || current_ast_ledger != ledger)
    return;
  ledger->aborting = true;
  while (ledger->count)
    ast_free(ledger->nodes[ledger->count - 1]);
  reader_ast_ledger_commit(ledger);
}

size_t reader_ast_ledger_live_count(const ReaderAstLedger *ledger) {
  return ledger ? ledger->count : 0;
}

/* Expand pointer-type sugar: *U8 -> "Pointer :: U8", **U8 -> "Pointer ::
 * Pointer :: U8" Returns a newly malloc'd string. If no expansion needed,
 * returns my_strdup(s). */
static char *expand_ptr_type(const char *s) {
  if (!s || s[0] != '*')
    return my_strdup(s);
  /* Count leading '*' */
  int stars = 0;
  while (s[stars] == '*')
    stars++;
  /* Build "Pointer :: Pointer :: ... Base" */
  const char *base = s + stars;
  char buf[512];
  buf[0] = '\0';
  for (int i = 0; i < stars; i++) {
    if (i > 0)
      strncat(buf, " :: ", sizeof(buf) - strlen(buf) - 1);
    strncat(buf, "Pointer", sizeof(buf) - strlen(buf) - 1);
  }
  if (base[0]) {
    strncat(buf, " :: ", sizeof(buf) - strlen(buf) - 1);
    strncat(buf, base, sizeof(buf) - strlen(buf) - 1);
  }
  return my_strdup(buf);
}

/// AST constructors

AST *ast_new_number(double value, const char *literal) {
  AST *a = ast_allocate();
  a->type = AST_NUMBER;
  a->number = value;
  a->literal_str = literal ? my_strdup(literal) : NULL;
  return a;
}

AST *ast_new_symbol(const char *name) {
  AST *a = ast_allocate();
  a->type = AST_SYMBOL;
  /* ++ is surface syntax for the core-owned Semigroup.append method.
   * Canonicalize before inference/codegen so the compiler does not acquire
   * a second, untyped definition of append semantics. */
  const char *canonical = strcmp(name, "++") == 0 ? "append" : name;
  a->symbol = my_strdup(canonical);
  return a;
}

AST *ast_new_string(const char *value) {
  AST *a = ast_allocate();
  a->type = AST_STRING;
  a->string = my_strdup(value);
  return a;
}

AST *ast_new_char(char value) {
  AST *a = ast_allocate();
  a->type = AST_CHAR;
  a->character = value;
  return a;
}

AST *ast_new_list(void) {
  AST *a = ast_allocate();
  a->type = AST_LIST;
  a->list.capacity = 4;
  a->list.items = malloc(sizeof(AST *) * 4);
  if (!a->list.items)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while allocating syntax list");
  return a;
}

static char *reader_resolve_self_type_annotation(const char *type_name) {
  if (!type_name || !g_reader_self_type_name[0] || !strstr(type_name, "◯"))
    return NULL;

  size_t replacement_len = strlen(g_reader_self_type_name);
  size_t source_len = strlen(type_name);
  size_t occurrences = 0;
  for (const char *scan = type_name; (scan = strstr(scan, "◯")) != NULL;
       scan += strlen("◯"))
    occurrences++;
  size_t capacity = source_len + occurrences * replacement_len + 1;
  char *resolved = malloc(capacity);
  if (!resolved)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while resolving Self type");

  const char *cursor = type_name;
  char *output = resolved;
  const char *self;
  while ((self = strstr(cursor, "◯")) != NULL) {
    size_t prefix_len = (size_t)(self - cursor);
    memcpy(output, cursor, prefix_len);
    output += prefix_len;
    memcpy(output, g_reader_self_type_name, replacement_len);
    output += replacement_len;
    cursor = self + strlen("◯");
  }
  strcpy(output, cursor);
  return resolved;
}

static bool reader_is_type_name_character(char value) {
  return isalnum((unsigned char)value) || value == '_' || value == '.' ||
         value == '\'';
}

static char *reader_replace_type_name(const char *text, const char *from,
                                      const char *to) {
  if (!text || !from || !*from || !to)
    return NULL;
  size_t from_len = strlen(from);
  size_t to_len = strlen(to);
  size_t occurrences = 0;
  for (const char *scan = text; (scan = strstr(scan, from)) != NULL;
       scan += from_len) {
    bool left_boundary =
        scan == text || !reader_is_type_name_character(scan[-1]);
    bool right_boundary = !reader_is_type_name_character(scan[from_len]);
    if (left_boundary && right_boundary)
      occurrences++;
  }
  if (occurrences == 0)
    return NULL;

  size_t capacity = strlen(text) + occurrences * to_len + 1;
  char *replaced = malloc(capacity);
  if (!replaced)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while specializing Self method");

  const char *cursor = text;
  char *output = replaced;
  const char *match;
  while ((match = strstr(cursor, from)) != NULL) {
    bool left_boundary =
        match == text || !reader_is_type_name_character(match[-1]);
    bool right_boundary = !reader_is_type_name_character(match[from_len]);
    if (!left_boundary || !right_boundary) {
      size_t prefix_len = (size_t)(match - cursor) + from_len;
      memcpy(output, cursor, prefix_len);
      output += prefix_len;
      cursor = match + from_len;
      continue;
    }
    size_t prefix_len = (size_t)(match - cursor);
    memcpy(output, cursor, prefix_len);
    output += prefix_len;
    memcpy(output, to, to_len);
    output += to_len;
    cursor = match + from_len;
  }
  strcpy(output, cursor);
  return replaced;
}

static void reader_specialize_ast_type_annotations(AST *node, const char *from,
                                                   const char *to) {
  if (!node)
    return;
  switch (node->type) {
  case AST_LIST:
    for (size_t i = 0; i < node->list.count; i++)
      reader_specialize_ast_type_annotations(node->list.items[i], from, to);
    break;
  case AST_ARRAY:
    for (size_t i = 0; i < node->array.element_count; i++)
      reader_specialize_ast_type_annotations(node->array.elements[i], from, to);
    break;
  case AST_LAMBDA:
  case TOK_LAMBDA_LIT:
    for (int i = 0; i < node->lambda.param_count; i++) {
      char *replacement =
          reader_replace_type_name(node->lambda.params[i].type_name, from, to);
      if (replacement) {
        free(node->lambda.params[i].type_name);
        node->lambda.params[i].type_name = replacement;
      }
    }
    {
      char *replacement =
          reader_replace_type_name(node->lambda.return_type, from, to);
      if (replacement) {
        free(node->lambda.return_type);
        node->lambda.return_type = replacement;
      }
    }
    for (int i = 0; i < node->lambda.body_count; i++)
      reader_specialize_ast_type_annotations(node->lambda.body_exprs[i], from,
                                             to);
    reader_specialize_ast_type_annotations(node->lambda.pattern_match, from,
                                           to);
    break;
  case AST_SET:
    for (size_t i = 0; i < node->set.element_count; i++)
      reader_specialize_ast_type_annotations(node->set.elements[i], from, to);
    break;
  case AST_MAP:
    for (size_t i = 0; i < node->map.count; i++) {
      reader_specialize_ast_type_annotations(node->map.keys[i], from, to);
      reader_specialize_ast_type_annotations(node->map.vals[i], from, to);
    }
    break;
  case AST_RANGE:
    reader_specialize_ast_type_annotations(node->range.start, from, to);
    reader_specialize_ast_type_annotations(node->range.step, from, to);
    reader_specialize_ast_type_annotations(node->range.end, from, to);
    break;
  case AST_PMATCH:
    for (int i = 0; i < node->pmatch.clause_count; i++) {
      ASTPMatchClause *clause = &node->pmatch.clauses[i];
      for (int j = 0; j < clause->pattern_count; j++)
        reader_specialize_ast_type_annotations(clause->patterns[j].value_expr,
                                               from, to);
      reader_specialize_ast_type_annotations(clause->body, from, to);
      for (int j = 0; j < clause->guard_count; j++) {
        reader_specialize_ast_type_annotations(clause->guard_conds[j], from,
                                               to);
        reader_specialize_ast_type_annotations(clause->guard_bodies[j], from,
                                               to);
      }
    }
    break;
  case AST_TESTS:
    for (int i = 0; i < node->tests.count; i++)
      reader_specialize_ast_type_annotations(node->tests.assertions[i], from,
                                             to);
    break;
  case AST_JUDGMENT:
    reader_specialize_ast_type_annotations(node->judgment.context, from, to);
    reader_specialize_ast_type_annotations(node->judgment.expression, from, to);
    reader_specialize_ast_type_annotations(node->judgment.equal_to, from, to);
    reader_specialize_ast_type_annotations(node->judgment.claimed_type, from,
                                           to);
    break;
  case AST_REFINEMENT:
    if (node->refinement.base_type) {
      char *replacement =
          reader_replace_type_name(node->refinement.base_type, from, to);
      if (replacement) {
        free(node->refinement.base_type);
        node->refinement.base_type = replacement;
      }
    }
    reader_specialize_ast_type_annotations(node->refinement.predicate, from,
                                           to);
    break;
  default:
    break;
  }
}

static AST *reader_specialize_type_method(const AST *definition,
                                          const char *module_type,
                                          const char *member_type,
                                          const char *method_name) {
  if (!definition || definition->type != AST_LIST ||
      definition->list.count < 3 || !module_type || !member_type ||
      !method_name)
    return NULL;
  AST *specialized = ast_clone((AST *)definition);
  if (!specialized)
    return NULL;

  char qualified_name[512];
  int written = snprintf(qualified_name, sizeof(qualified_name), "%s.%s",
                         member_type, method_name);
  if (written < 0 || (size_t)written >= sizeof(qualified_name)) {
    ast_free(specialized);
    return NULL;
  }

  AST *name = specialized->list.items[1];
  if (!name || name->type != AST_SYMBOL) {
    ast_free(specialized);
    return NULL;
  }
  free(name->symbol);
  name->symbol = my_strdup(qualified_name);

  if (!specialized->list.items[2] ||
      specialized->list.items[2]->type != AST_LAMBDA) {
    ast_free(specialized);
    return NULL;
  }
  reader_specialize_ast_type_annotations(specialized, module_type, member_type);
  return specialized;
}

AST *ast_new_lambda(ASTParam *params, int param_count, const char *return_type,
                    const char *docstring, const char *alias_name, bool naked,
                    AST *body, AST **body_exprs, int body_count) {
  AST *a = ast_allocate();
  a->type = AST_LAMBDA;
  a->lambda.params = params;
  a->lambda.param_count = param_count;
  for (int i = 0; i < param_count; i++) {
    if (params[i].type_name) {
      char *resolved = reader_resolve_self_type_annotation(params[i].type_name);
      if (resolved) {
        free(params[i].type_name);
        params[i].type_name = resolved;
      }
    }
  }
  char *resolved_return = reader_resolve_self_type_annotation(return_type);
  const char *final_return = resolved_return ? resolved_return : return_type;
  a->lambda.return_type = final_return ? my_strdup(final_return) : NULL;
  free(resolved_return);
  a->lambda.docstring = docstring ? my_strdup(docstring) : NULL;
  a->lambda.alias_name = alias_name ? my_strdup(alias_name) : NULL;
  a->lambda.naked = naked;
  a->lambda.body = body;             // points to body_exprs[body_count-1]
  a->lambda.body_exprs = body_exprs; // owned array
  a->lambda.body_count = body_count;
  /* A context parameter is one first-class value. Open its telescope using
   * ordinary lexical lambda application, not a parallel scope mechanism. */
  for (int i = 0; i < param_count; i++) {
    if (!params[i].type_name ||
        strncmp(params[i].type_name, "Bindings ", 9) != 0 ||
        strncmp(params[i].name, "__binding_context_", 18) != 0)
      continue;
    Type *context_type = type_from_name(params[i].type_name);
    if (!type_is_bindings(context_type))
      READER_ERROR_ID(MON_DIAG_INTERNAL_INVALID_BINDING_TELESCOPE, 1, 1,
                      "Invalid binding context type");
    Type *schema = context_type->app_arg;
    int field_count = schema->list_count;
    ASTParam *fields = calloc((size_t)field_count, sizeof(*fields));
    AST *call = ast_new_list();
    for (int j = 0; j < field_count; j++) {
      Type *field = schema->list_types[j];
      if (!field || field->kind != TYPE_APP || !field->app_constructor ||
          strncmp(field->app_constructor, "Binding_", 8) != 0)
        READER_ERROR_ID(MON_DIAG_INTERNAL_INVALID_BINDING_TELESCOPE, 1, 1,
                        "Invalid binding context field");
      fields[j].name = my_strdup(field->app_constructor + 8);
      fields[j].type_name = my_strdup(type_to_string(field->app_arg));
    }
    AST *scope = ast_new_lambda(fields, field_count, NULL, NULL, NULL, false,
                                a->lambda.body, a->lambda.body_exprs,
                                a->lambda.body_count);
    ast_list_append(call, scope);
    for (int j = 0; j < field_count; j++) {
      AST *get = ast_new_list();
      ast_list_append(get, ast_new_symbol("__binding_get"));
      ast_list_append(get, ast_new_symbol(params[i].name));
      ast_list_append(get, ast_new_string(fields[j].name));
      ast_list_append(call, get);
    }
    a->lambda.body_exprs = malloc(sizeof(AST *));
    if (!a->lambda.body_exprs)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while opening binding context");
    a->lambda.body_exprs[0] = call;
    a->lambda.body = call;
    a->lambda.body_count = 1;
    type_free(context_type);
  }
  return a;
}

AST *ast_new_asm(AST **instructions, size_t instruction_count) {
  AST *a = ast_allocate();
  a->type = AST_ASM;
  a->asm_block.instructions = instructions;
  a->asm_block.instruction_count = instruction_count;
  return a;
}

AST *ast_new_keyword(const char *name) {
  AST *a = ast_allocate();
  a->type = AST_KEYWORD;
  a->keyword = my_strdup(name);
  return a;
}

AST *ast_new_path(const char *value) {
  AST *a = ast_allocate();
  a->type = AST_PATH;
  a->string = my_strdup(value); // reuse string field — same semantics
  return a;
}

AST *ast_new_ratio(long long numerator, long long denominator) {
  AST *a = ast_allocate();
  a->type = AST_RATIO;
  a->ratio.numerator = numerator;
  a->ratio.denominator = denominator;
  return a;
}

AST *ast_new_array(void) {
  AST *a = ast_allocate();
  a->type = AST_ARRAY;
  a->array.element_capacity = 4;
  a->array.elements = malloc(sizeof(AST *) * 4);
  a->array.element_count = 0;
  return a;
}

AST *ast_new_refinement(const char *name, const char *var,
                        const char *base_type, AST *predicate,
                        const char *docstring, const char *alias_name) {
  AST *a = ast_allocate();
  a->type = AST_REFINEMENT;
  a->refinement.name = name ? my_strdup(name) : NULL;
  a->refinement.var = var ? my_strdup(var) : NULL;
  a->refinement.base_type = base_type ? my_strdup(base_type) : NULL;
  a->refinement.predicate = predicate;
  a->refinement.docstring = docstring ? my_strdup(docstring) : NULL;
  a->refinement.alias_name = alias_name ? my_strdup(alias_name) : NULL;
  return a;
}

AST *ast_new_address_of(AST *operand) {
  AST *a = ast_allocate();
  a->type = AST_ADDRESS_OF;
  a->list.items = malloc(sizeof(AST *) * 1);
  a->list.items[0] = operand;
  a->list.count = 1;
  a->list.capacity = 1;
  return a;
}

AST *ast_new_range(AST *start, AST *step, AST *end, bool is_array) {
  AST *a = ast_allocate();
  a->type = AST_RANGE;
  a->range.start = start;
  a->range.step = step;
  a->range.end = end;
  a->range.is_array = is_array;
  return a;
}

AST *ast_new_layout(const char *name, ASTLayoutField *fields, int field_count,
                    bool packed, int align) {
  AST *a = ast_allocate();
  a->type = AST_LAYOUT;
  a->layout.name = my_strdup(name);
  a->layout.fields = fields;
  a->layout.field_count = field_count;
  a->layout.packed = packed;
  a->layout.align = align;
  return a;
}

AST *ast_new_set(void) {
  AST *a = ast_allocate();
  a->type = AST_SET;
  a->set.element_capacity = 4;
  a->set.elements = malloc(sizeof(AST *) * 4);
  a->set.element_count = 0;
  return a;
}

AST *ast_new_type_set(const char *name, AST **members, size_t member_count) {
  AST *a = ast_allocate();
  a->type = AST_TYPE_SET;
  a->type_set.name = my_strdup(name);
  a->type_set.members = members;
  a->type_set.member_count = member_count;
  return a;
}

AST *ast_new_judgment(AST *context, AST *expression, AST *equal_to,
                      AST *claimed_type) {
  AST *a = ast_allocate();
  a->type = AST_JUDGMENT;
  a->judgment.context = context;
  a->judgment.expression = expression;
  a->judgment.equal_to = equal_to;
  a->judgment.claimed_type = claimed_type;
  return a;
}

AST *ast_new_map(void) {
  AST *a = ast_allocate();
  a->type = AST_MAP;
  a->map.capacity = 4;
  a->map.keys = malloc(sizeof(AST *) * 4);
  a->map.vals = malloc(sizeof(AST *) * 4);
  a->map.count = 0;
  return a;
}

void ast_pattern_free(ASTPattern *p) {
  if (!p)
    return;
  free(p->var_name);
  ast_free(p->value_expr);
  if (p->elements) {
    for (int i = 0; i < p->element_count; i++)
      ast_pattern_free(&p->elements[i]);
    free(p->elements);
  }
  if (p->tail) {
    ast_pattern_free(p->tail);
    free(p->tail);
  }
  if (p->ctor_fields) {
    for (int i = 0; i < p->ctor_field_count; i++)
      ast_pattern_free(&p->ctor_fields[i]);
    free(p->ctor_fields);
  }
}

static ASTPattern ast_pattern_clone(const ASTPattern *p) {
  ASTPattern c = *p;
  c.var_name = p->var_name ? strdup(p->var_name) : NULL;
  c.value_expr = ast_clone(p->value_expr);
  c.elements = NULL;
  c.tail = NULL;
  c.ctor_fields = NULL;

  if (p->element_count > 0 && p->elements) {
    c.elements = malloc(sizeof(ASTPattern) * p->element_count);
    for (int i = 0; i < p->element_count; i++)
      c.elements[i] = ast_pattern_clone(&p->elements[i]);
  }

  if (p->tail) {
    c.tail = malloc(sizeof(ASTPattern));
    *c.tail = ast_pattern_clone(p->tail);
  }

  if (p->ctor_field_count > 0 && p->ctor_fields) {
    c.ctor_fields = malloc(sizeof(ASTPattern) * p->ctor_field_count);
    for (int i = 0; i < p->ctor_field_count; i++)
      c.ctor_fields[i] = ast_pattern_clone(&p->ctor_fields[i]);
  }

  return c;
}

AST *ast_new_data(const char *name, const char *kind_signature,
                  ASTDataParameter *parameters, int parameter_count,
                  char **type_params, int type_param_count,
                  ASTDataConstructor *constructors, int constructor_count,
                  char **deriving, int deriving_count) {
  AST *a = ast_allocate();
  a->type = AST_DATA;
  a->data.name = my_strdup(name);
  a->data.kind_signature = kind_signature ? my_strdup(kind_signature) : NULL;
  a->data.parameters = parameters;
  a->data.parameter_count = parameter_count;
  a->data.type_params = type_params;
  a->data.type_param_count = type_param_count;
  a->data.constructors = constructors;
  a->data.constructor_count = constructor_count;
  a->data.deriving = deriving;
  a->data.deriving_count = deriving_count;
  return a;
}

AST *ast_new_class(const char *name, const char *type_var,
                   char **superclass_names, char **superclass_type_vars,
                   int superclass_count, char **assoc_types, char **assoc_kinds,
                   int assoc_count, char **method_names, char **method_types,
                   int method_count, char **default_names, AST **default_bodies,
                   int default_count, char **law_names, char **law_types,
                   AST **law_bodies, int law_count) {
  AST *a = ast_allocate();
  a->type = AST_CLASS;
  a->class_decl.name = my_strdup(name);
  a->class_decl.type_var = my_strdup(type_var);
  a->class_decl.superclass_names = superclass_names;
  a->class_decl.superclass_type_vars = superclass_type_vars;
  a->class_decl.superclass_count = superclass_count;
  a->class_decl.assoc_types = assoc_types;
  a->class_decl.assoc_kinds = assoc_kinds;
  a->class_decl.assoc_count = assoc_count;
  a->class_decl.method_names = method_names;
  a->class_decl.method_types = method_types;
  a->class_decl.method_count = method_count;
  a->class_decl.default_names = default_names;
  a->class_decl.default_bodies = default_bodies;
  a->class_decl.default_count = default_count;
  a->class_decl.law_names = law_names;
  a->class_decl.law_types = law_types;
  a->class_decl.law_bodies = law_bodies;
  a->class_decl.law_count = law_count;
  return a;
}

AST *ast_new_instance(const char *class_name, const char *type_name,
                      char **assoc_names, char **assoc_values, int assoc_count,
                      char **method_names, AST **method_bodies,
                      int method_count) {
  AST *a = ast_allocate();
  a->type = AST_INSTANCE;
  a->instance_decl.class_name = my_strdup(class_name);
  a->instance_decl.type_name = my_strdup(type_name);
  a->instance_decl.assoc_names = assoc_names;
  a->instance_decl.assoc_values = assoc_values;
  a->instance_decl.assoc_count = assoc_count;
  a->instance_decl.method_names = method_names;
  a->instance_decl.method_bodies = method_bodies;
  a->instance_decl.method_count = method_count;
  return a;
}

AST *ast_new_pmatch(ASTPMatchClause *clauses, int clause_count) {
  AST *a = ast_allocate();
  a->type = AST_PMATCH;
  a->pmatch.clauses = clauses;
  a->pmatch.clause_count = clause_count;
  return a;
}

static bool reader_identifier_char(unsigned char character) {
  return isalnum(character) || character == '_' || character == '-' ||
         character == '?' || character == '!';
}

static bool reader_type_mentions_name(const char *type_name, const char *name) {
  if (!type_name || !name || !*name)
    return false;

  size_t name_length = strlen(name);
  const char *match = type_name;
  while ((match = strstr(match, name)) != NULL) {
    bool left_boundary =
        match == type_name || !reader_identifier_char((unsigned char)match[-1]);
    unsigned char following = (unsigned char)match[name_length];
    bool right_boundary =
        following == '\0' || !reader_identifier_char(following);
    if (left_boundary && right_boundary)
      return true;
    match += name_length;
  }
  return false;
}

static bool reader_pattern_binds_name(const ASTPattern *pattern,
                                      const char *name) {
  if (!pattern || !name)
    return false;
  if (pattern->kind == PAT_VAR && pattern->var_name &&
      strcmp(pattern->var_name, name) == 0)
    return true;
  for (int i = 0; i < pattern->element_count; i++)
    if (reader_pattern_binds_name(&pattern->elements[i], name))
      return true;
  if (reader_pattern_binds_name(pattern->tail, name))
    return true;
  for (int i = 0; i < pattern->ctor_field_count; i++)
    if (reader_pattern_binds_name(&pattern->ctor_fields[i], name))
      return true;
  return false;
}

static bool reader_ast_mentions_name(const AST *ast, const char *name);

static bool reader_ast_array_mentions_name(AST *const *items, size_t count,
                                           const char *name) {
  for (size_t i = 0; i < count; i++)
    if (reader_ast_mentions_name(items[i], name))
      return true;
  return false;
}

static bool reader_ast_mentions_name(const AST *ast, const char *name) {
  if (!ast || !name)
    return false;

  switch (ast->type) {
  case AST_SYMBOL:
    return ast->symbol && strcmp(ast->symbol, name) == 0;
  case AST_LIST:
  case AST_ADDRESS_OF:
  case TOK_LAMBDA_LIT:
    if (ast->type == AST_LIST && ast->list.count > 0 && ast->list.items[0] &&
        ast->list.items[0]->type == AST_SYMBOL && ast->list.items[0]->symbol &&
        strcmp(ast->list.items[0]->symbol, "quote") == 0)
      return false;
    return reader_ast_array_mentions_name(ast->list.items, ast->list.count,
                                          name);
  case AST_ARRAY:
    return reader_ast_array_mentions_name(ast->array.elements,
                                          ast->array.element_count, name);
  case AST_LAMBDA:
    for (int i = 0; i < ast->lambda.param_count; i++)
      if (ast->lambda.params[i].name &&
          strcmp(ast->lambda.params[i].name, name) == 0)
        return true;
    return reader_ast_mentions_name(ast->lambda.body, name) ||
           reader_ast_array_mentions_name(
               ast->lambda.body_exprs, (size_t)ast->lambda.body_count, name) ||
           reader_ast_mentions_name(ast->lambda.pattern_match, name);
  case AST_ASM:
    return reader_ast_array_mentions_name(
        ast->asm_block.instructions, ast->asm_block.instruction_count, name);
  case AST_REFINEMENT:
    return reader_ast_mentions_name(ast->refinement.predicate, name);
  case AST_TYPE_SET:
    return reader_ast_array_mentions_name(ast->type_set.members,
                                          ast->type_set.member_count, name);
  case AST_JUDGMENT:
    return reader_ast_mentions_name(ast->judgment.context, name) ||
           reader_ast_mentions_name(ast->judgment.expression, name) ||
           reader_ast_mentions_name(ast->judgment.equal_to, name) ||
           reader_ast_mentions_name(ast->judgment.claimed_type, name);
  case AST_TESTS:
    return reader_ast_array_mentions_name(ast->tests.assertions,
                                          (size_t)ast->tests.count, name);
  case AST_RANGE:
    return reader_ast_mentions_name(ast->range.start, name) ||
           reader_ast_mentions_name(ast->range.step, name) ||
           reader_ast_mentions_name(ast->range.end, name);
  case AST_SET:
    return reader_ast_array_mentions_name(ast->set.elements,
                                          ast->set.element_count, name);
  case AST_MAP:
    return reader_ast_array_mentions_name(ast->map.keys, ast->map.count,
                                          name) ||
           reader_ast_array_mentions_name(ast->map.vals, ast->map.count, name);
  case AST_PMATCH:
    for (int i = 0; i < ast->pmatch.clause_count; i++) {
      const ASTPMatchClause *clause = &ast->pmatch.clauses[i];
      bool binds_name = false;
      for (int j = 0; j < clause->pattern_count; j++) {
        const ASTPattern *pattern = &clause->patterns[j];
        if (reader_ast_mentions_name(pattern->value_expr, name))
          return true;
        if (reader_pattern_binds_name(pattern, name))
          binds_name = true;
      }
      if (binds_name)
        continue;
      if (reader_ast_mentions_name(clause->body, name) ||
          reader_ast_array_mentions_name(clause->guard_conds,
                                         (size_t)clause->guard_count, name) ||
          reader_ast_array_mentions_name(clause->guard_bodies,
                                         (size_t)clause->guard_count, name))
        return true;
    }
    return false;
  case AST_CLASS:
    return reader_ast_array_mentions_name(ast->class_decl.default_bodies,
                                          (size_t)ast->class_decl.default_count,
                                          name) ||
           reader_ast_array_mentions_name(ast->class_decl.law_bodies,
                                          (size_t)ast->class_decl.law_count,
                                          name);
  case AST_INSTANCE:
    return reader_ast_array_mentions_name(
        ast->instance_decl.method_bodies,
        (size_t)ast->instance_decl.method_count, name);
  default:
    return false;
  }
}

static void reader_remove_unused_named_indices(ASTParam *params,
                                               int *param_count,
                                               const bool *source_params,
                                               int compiler_hidden_count,
                                               const char *return_type,
                                               AST *body, AST *pattern_match) {
  if (!params || !param_count || !source_params || !pattern_match ||
      pattern_match->type != AST_PMATCH || *param_count <= 0 ||
      compiler_hidden_count != 0 || *param_count > 64)
    return;

  bool remove[64] = {false};
  int original_count = *param_count;
  for (int i = 0; i < original_count; i++) {
    ASTParam *parameter = &params[i];
    if (source_params[i] || parameter->is_anon || !parameter->name ||
        reader_ast_mentions_name(body, parameter->name) ||
        reader_ast_mentions_name(pattern_match, parameter->name))
      break;

    bool dependent = reader_type_mentions_name(return_type, parameter->name);
    for (int j = i + 1; !dependent && j < original_count; j++)
      dependent =
          reader_type_mentions_name(params[j].type_name, parameter->name);
    if (!dependent)
      break;
    remove[i] = true;
  }

  int kept_count = 0;
  for (int i = 0; i < original_count; i++) {
    if (remove[i]) {
      free(params[i].name);
      free(params[i].type_name);
      free(params[i].effect_name);
      memset(&params[i], 0, sizeof(params[i]));
      continue;
    }
    if (kept_count != i) {
      params[kept_count] = params[i];
      memset(&params[i], 0, sizeof(params[i]));
    }
    kept_count++;
  }

  *param_count = kept_count;
}

void ast_array_append(AST *array, AST *item) {
  if (array->array.element_count >= array->array.element_capacity) {
    array->array.element_capacity *= 2;
    array->array.elements = realloc(
        array->array.elements, sizeof(AST *) * array->array.element_capacity);
  }
  array->array.elements[array->array.element_count++] = item;
}

void ast_list_append(AST *list, AST *item) {
  if (list->list.count >= list->list.capacity) {
    list->list.capacity *= 2;
    list->list.items =
        realloc(list->list.items, sizeof(AST *) * list->list.capacity);
  }
  list->list.items[list->list.count++] = item;
}

AST *ast_clone(AST *ast) {
  if (!ast)
    return NULL;
  AST *c = ast_allocate();
  *c = *ast; /* shallow copy all fields */
  c->syntax_context = ast->syntax_context ? strdup(ast->syntax_context) : NULL;
  c->syntax_original_symbol =
      ast->syntax_original_symbol ? strdup(ast->syntax_original_symbol) : NULL;
  c->literal_str = NULL;
  if ((ast->type == AST_NUMBER || ast->type == AST_SYMBOL) &&
      ast->literal_str) {
    c->literal_str = strdup(ast->literal_str);
  }

  switch (ast->type) {
  case AST_SYMBOL:
    c->symbol = ast->symbol ? strdup(ast->symbol) : NULL;
    break;
  case AST_STRING:
    c->string = ast->string ? strdup(ast->string) : NULL;
    break;
  case AST_PATH:
    c->string = ast->string ? strdup(ast->string) : NULL;
    break;
  case AST_KEYWORD:
    c->keyword = ast->keyword ? strdup(ast->keyword) : NULL;
    break;
  case AST_LIST: {
    c->list.items =
        malloc(sizeof(AST *) * (ast->list.capacity ? ast->list.capacity : 1));
    c->list.count = ast->list.count;
    c->list.capacity = ast->list.capacity;
    if (!c->list.items)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line, ast->column,
                      "out of memory while cloning list elements");
    for (size_t i = 0; i < ast->list.count; i++)
      c->list.items[i] = ast_clone(ast->list.items[i]);
    break;
  }
  case AST_LAMBDA: {
    c->lambda.hidden_index_count = ast->lambda.hidden_index_count;
    c->lambda.erased_hidden_index_count = ast->lambda.erased_hidden_index_count;
    c->lambda.dependent_signature_validated =
        ast->lambda.dependent_signature_validated;
    c->lambda.params =
        malloc(sizeof(ASTParam) *
               (ast->lambda.param_count ? ast->lambda.param_count : 1));
    if (!c->lambda.params)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line, ast->column,
                      "out of memory while cloning lambda parameters");
    for (int i = 0; i < ast->lambda.param_count; i++) {
      c->lambda.params[i].name = ast->lambda.params[i].name
                                     ? strdup(ast->lambda.params[i].name)
                                     : NULL;
      c->lambda.params[i].type_name =
          ast->lambda.params[i].type_name
              ? strdup(ast->lambda.params[i].type_name)
              : NULL;
      c->lambda.params[i].effect_name =
          ast->lambda.has_effect_arrows && ast->lambda.params[i].effect_name
              ? strdup(ast->lambda.params[i].effect_name)
              : NULL;
      c->lambda.params[i].is_rest = ast->lambda.params[i].is_rest;
      c->lambda.params[i].is_anon = ast->lambda.params[i].is_anon;
      c->lambda.params[i].is_implicit = ast->lambda.params[i].is_implicit;
      c->lambda.params[i].binder_id = ast->lambda.params[i].binder_id;
    }
    c->lambda.class_context =
        ast->lambda.class_context ? strdup(ast->lambda.class_context) : NULL;
    c->lambda.return_type =
        ast->lambda.return_type ? strdup(ast->lambda.return_type) : NULL;
    c->lambda.has_effect_arrows = ast->lambda.has_effect_arrows;
    c->lambda.effect_qualifier_count = ast->lambda.effect_qualifier_count;
    c->lambda.effect_qualifier_rows =
        ast->lambda.effect_qualifier_count
            ? calloc(ast->lambda.effect_qualifier_count,
                     sizeof(*c->lambda.effect_qualifier_rows))
            : NULL;
    c->lambda.effect_qualifier_traits =
        ast->lambda.effect_qualifier_count
            ? calloc(ast->lambda.effect_qualifier_count,
                     sizeof(*c->lambda.effect_qualifier_traits))
            : NULL;
    for (size_t i = 0; i < ast->lambda.effect_qualifier_count; i++) {
      c->lambda.effect_qualifier_rows[i] =
          strdup(ast->lambda.effect_qualifier_rows[i]);
      c->lambda.effect_qualifier_traits[i] =
          strdup(ast->lambda.effect_qualifier_traits[i]);
    }
    c->lambda.docstring =
        ast->lambda.docstring ? strdup(ast->lambda.docstring) : NULL;
    c->lambda.alias_name =
        ast->lambda.alias_name ? strdup(ast->lambda.alias_name) : NULL;
    c->lambda.body_exprs = malloc(
        sizeof(AST *) * (ast->lambda.body_count ? ast->lambda.body_count : 1));
    if (!c->lambda.body_exprs)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line, ast->column,
                      "out of memory while cloning lambda body");
    for (int i = 0; i < ast->lambda.body_count; i++)
      c->lambda.body_exprs[i] = ast_clone(ast->lambda.body_exprs[i]);
    c->lambda.pattern_match = ast_clone(ast->lambda.pattern_match);
    c->lambda.pattern_match_expression = ast->lambda.pattern_match_expression;
    c->lambda.body = c->lambda.body_exprs[c->lambda.body_count - 1];
    break;
  }
  case AST_ASM: {
    c->asm_block.instructions =
        malloc(sizeof(AST *) * (ast->asm_block.instruction_count
                                    ? ast->asm_block.instruction_count
                                    : 1));
    c->asm_block.instruction_count = ast->asm_block.instruction_count;
    for (size_t i = 0; i < ast->asm_block.instruction_count; i++)
      c->asm_block.instructions[i] = ast_clone(ast->asm_block.instructions[i]);
    break;
  }
  case AST_ARRAY: {
    c->array.elements =
        malloc(sizeof(AST *) *
               (ast->array.element_capacity ? ast->array.element_capacity : 1));
    c->array.element_count = ast->array.element_count;
    c->array.element_capacity = ast->array.element_capacity;
    c->array.is_heap = ast->array.is_heap;
    c->array.is_matrix = ast->array.is_matrix;
    c->array.is_vector = ast->array.is_vector;
    for (size_t i = 0; i < ast->array.element_count; i++)
      c->array.elements[i] = ast_clone(ast->array.elements[i]);
    break;
  }
  case AST_SET: {
    c->set.elements =
        malloc(sizeof(AST *) *
               (ast->set.element_capacity ? ast->set.element_capacity : 1));
    c->set.element_count = ast->set.element_count;
    c->set.element_capacity = ast->set.element_capacity;
    for (size_t i = 0; i < ast->set.element_count; i++)
      c->set.elements[i] = ast_clone(ast->set.elements[i]);
    break;
  }
  case AST_TYPE_SET: {
    c->type_set.name = ast->type_set.name ? strdup(ast->type_set.name) : NULL;
    c->type_set.member_count = ast->type_set.member_count;
    c->type_set.members =
        malloc(sizeof(AST *) *
               (ast->type_set.member_count ? ast->type_set.member_count : 1));
    for (size_t i = 0; i < ast->type_set.member_count; i++)
      c->type_set.members[i] = ast_clone(ast->type_set.members[i]);
    break;
  }
  case AST_JUDGMENT:
    c->judgment.context = ast_clone(ast->judgment.context);
    c->judgment.expression = ast_clone(ast->judgment.expression);
    c->judgment.equal_to = ast_clone(ast->judgment.equal_to);
    c->judgment.claimed_type = ast_clone(ast->judgment.claimed_type);
    break;
  case AST_MAP: {
    c->map.keys =
        malloc(sizeof(AST *) * (ast->map.capacity ? ast->map.capacity : 1));
    c->map.vals =
        malloc(sizeof(AST *) * (ast->map.capacity ? ast->map.capacity : 1));
    c->map.count = ast->map.count;
    c->map.capacity = ast->map.capacity;
    for (size_t i = 0; i < ast->map.count; i++) {
      c->map.keys[i] = ast_clone(ast->map.keys[i]);
      c->map.vals[i] = ast_clone(ast->map.vals[i]);
    }
    break;
  }
  case AST_RANGE:
    c->range.start = ast_clone(ast->range.start);
    c->range.step = ast_clone(ast->range.step);
    c->range.end = ast_clone(ast->range.end);
    break;

  case AST_REFINEMENT:
    c->refinement.name =
        ast->refinement.name ? strdup(ast->refinement.name) : NULL;
    c->refinement.var =
        ast->refinement.var ? strdup(ast->refinement.var) : NULL;
    c->refinement.base_type =
        ast->refinement.base_type ? strdup(ast->refinement.base_type) : NULL;
    c->refinement.predicate = ast_clone(ast->refinement.predicate);
    c->refinement.docstring =
        ast->refinement.docstring ? strdup(ast->refinement.docstring) : NULL;
    c->refinement.alias_name =
        ast->refinement.alias_name ? strdup(ast->refinement.alias_name) : NULL;
    if (ast->refinement.type_parameter_count > 0) {
      c->refinement.type_parameters =
          calloc(ast->refinement.type_parameter_count,
                 sizeof(*c->refinement.type_parameters));
      c->refinement.type_parameter_count = ast->refinement.type_parameter_count;
      if (c->refinement.type_parameters)
        for (size_t i = 0; i < ast->refinement.type_parameter_count; i++)
          c->refinement.type_parameters[i] =
              strdup(ast->refinement.type_parameters[i]);
    }
    break;

  case AST_TESTS:
    c->tests.assertions =
        malloc(sizeof(AST *) * (ast->tests.count ? ast->tests.count : 1));
    c->tests.count = ast->tests.count;
    for (int i = 0; i < ast->tests.count; i++)
      c->tests.assertions[i] = ast_clone(ast->tests.assertions[i]);
    break;

  case AST_ADDRESS_OF:
    c->list.items = malloc(sizeof(AST *));
    c->list.count = ast->list.count;
    c->list.capacity = ast->list.capacity ? ast->list.capacity : 1;
    if (ast->list.count > 0)
      c->list.items[0] = ast_clone(ast->list.items[0]);
    break;

  case AST_LAYOUT:
    c->layout.name = ast->layout.name ? strdup(ast->layout.name) : NULL;
    c->layout.fields =
        malloc(sizeof(ASTLayoutField) *
               (ast->layout.field_count ? ast->layout.field_count : 1));
    c->layout.field_count = ast->layout.field_count;
    c->layout.packed = ast->layout.packed;
    c->layout.align = ast->layout.align;
    for (int i = 0; i < ast->layout.field_count; i++) {
      c->layout.fields[i] = ast->layout.fields[i];
      c->layout.fields[i].name = ast->layout.fields[i].name
                                     ? strdup(ast->layout.fields[i].name)
                                     : NULL;
      c->layout.fields[i].type_name =
          ast->layout.fields[i].type_name
              ? strdup(ast->layout.fields[i].type_name)
              : NULL;
      c->layout.fields[i].array_elem =
          ast->layout.fields[i].array_elem
              ? strdup(ast->layout.fields[i].array_elem)
              : NULL;
    }
    break;

  case AST_PMATCH:
    c->pmatch.clauses =
        malloc(sizeof(ASTPMatchClause) *
               (ast->pmatch.clause_count ? ast->pmatch.clause_count : 1));
    c->pmatch.clause_count = ast->pmatch.clause_count;
    for (int i = 0; i < ast->pmatch.clause_count; i++) {
      ASTPMatchClause *dst = &c->pmatch.clauses[i];
      ASTPMatchClause *src = &ast->pmatch.clauses[i];
      dst->pattern_count = src->pattern_count;
      dst->patterns = malloc(sizeof(ASTPattern) *
                             (src->pattern_count ? src->pattern_count : 1));
      for (int j = 0; j < src->pattern_count; j++)
        dst->patterns[j] = ast_pattern_clone(&src->patterns[j]);
      dst->body = ast_clone(src->body);
      dst->guard_count = src->guard_count;
      dst->guard_conds =
          malloc(sizeof(AST *) * (src->guard_count ? src->guard_count : 1));
      dst->guard_bodies =
          malloc(sizeof(AST *) * (src->guard_count ? src->guard_count : 1));
      for (int j = 0; j < src->guard_count; j++) {
        dst->guard_conds[j] = ast_clone(src->guard_conds[j]);
        dst->guard_bodies[j] = ast_clone(src->guard_bodies[j]);
      }
    }
    break;

  case AST_DATA:
    c->data.name = ast->data.name ? strdup(ast->data.name) : NULL;
    c->data.kind_signature =
        ast->data.kind_signature ? strdup(ast->data.kind_signature) : NULL;
    c->data.type_operator_name = ast->data.type_operator_name
                                     ? strdup(ast->data.type_operator_name)
                                     : NULL;
    c->data.parameters =
        malloc(sizeof(ASTDataParameter) *
               (ast->data.parameter_count ? ast->data.parameter_count : 1));
    c->data.parameter_count = ast->data.parameter_count;
    for (int i = 0; i < ast->data.parameter_count; i++) {
      c->data.parameters[i].name = ast->data.parameters[i].name
                                       ? strdup(ast->data.parameters[i].name)
                                       : NULL;
      c->data.parameters[i].type_name =
          ast->data.parameters[i].type_name
              ? strdup(ast->data.parameters[i].type_name)
              : NULL;
      c->data.parameters[i].is_implicit = ast->data.parameters[i].is_implicit;
    }
    c->data.type_params =
        malloc(sizeof(char *) *
               (ast->data.type_param_count ? ast->data.type_param_count : 1));
    c->data.type_param_count = ast->data.type_param_count;
    for (int i = 0; i < ast->data.type_param_count; i++)
      c->data.type_params[i] =
          ast->data.type_params[i] ? strdup(ast->data.type_params[i]) : NULL;
    c->data.constructors =
        malloc(sizeof(ASTDataConstructor) *
               (ast->data.constructor_count ? ast->data.constructor_count : 1));
    c->data.constructor_count = ast->data.constructor_count;
    for (int i = 0; i < ast->data.constructor_count; i++) {
      c->data.constructors[i].name =
          ast->data.constructors[i].name
              ? strdup(ast->data.constructors[i].name)
              : NULL;
      c->data.constructors[i].type_signature =
          ast->data.constructors[i].type_signature
              ? strdup(ast->data.constructors[i].type_signature)
              : NULL;
      c->data.constructors[i].result_type =
          ast->data.constructors[i].result_type
              ? strdup(ast->data.constructors[i].result_type)
              : NULL;
      c->data.constructors[i].field_count =
          ast->data.constructors[i].field_count;
      c->data.constructors[i].field_types =
          malloc(sizeof(char *) * (ast->data.constructors[i].field_count
                                       ? ast->data.constructors[i].field_count
                                       : 1));
      for (int j = 0; j < ast->data.constructors[i].field_count; j++)
        c->data.constructors[i].field_types[j] =
            ast->data.constructors[i].field_types[j]
                ? strdup(ast->data.constructors[i].field_types[j])
                : NULL;
    }
    c->data.deriving =
        malloc(sizeof(char *) *
               (ast->data.deriving_count ? ast->data.deriving_count : 1));
    c->data.deriving_count = ast->data.deriving_count;
    for (int i = 0; i < ast->data.deriving_count; i++)
      c->data.deriving[i] =
          ast->data.deriving[i] ? strdup(ast->data.deriving[i]) : NULL;
    break;

  case AST_CLASS:
    c->class_decl.name =
        ast->class_decl.name ? strdup(ast->class_decl.name) : NULL;
    c->class_decl.type_var =
        ast->class_decl.type_var ? strdup(ast->class_decl.type_var) : NULL;
    c->class_decl.superclass_names =
        malloc(sizeof(char *) * (ast->class_decl.superclass_count
                                     ? ast->class_decl.superclass_count
                                     : 1));
    c->class_decl.superclass_type_vars =
        malloc(sizeof(char *) * (ast->class_decl.superclass_count
                                     ? ast->class_decl.superclass_count
                                     : 1));
    for (int i = 0; i < ast->class_decl.superclass_count; i++) {
      c->class_decl.superclass_names[i] =
          ast->class_decl.superclass_names[i]
              ? strdup(ast->class_decl.superclass_names[i])
              : NULL;
      c->class_decl.superclass_type_vars[i] =
          ast->class_decl.superclass_type_vars[i]
              ? strdup(ast->class_decl.superclass_type_vars[i])
              : NULL;
    }
    c->class_decl.assoc_types =
        malloc(sizeof(char *) *
               (ast->class_decl.assoc_count ? ast->class_decl.assoc_count : 1));
    c->class_decl.assoc_kinds =
        malloc(sizeof(char *) *
               (ast->class_decl.assoc_count ? ast->class_decl.assoc_count : 1));
    for (int i = 0; i < ast->class_decl.assoc_count; i++)
      c->class_decl.assoc_types[i] =
          ast->class_decl.assoc_types[i]
              ? strdup(ast->class_decl.assoc_types[i])
              : NULL;
    for (int i = 0; i < ast->class_decl.assoc_count; i++)
      c->class_decl.assoc_kinds[i] =
          ast->class_decl.assoc_kinds && ast->class_decl.assoc_kinds[i]
              ? strdup(ast->class_decl.assoc_kinds[i])
              : NULL;
    c->class_decl.method_names = malloc(
        sizeof(char *) *
        (ast->class_decl.method_count ? ast->class_decl.method_count : 1));
    c->class_decl.method_types = malloc(
        sizeof(char *) *
        (ast->class_decl.method_count ? ast->class_decl.method_count : 1));
    for (int i = 0; i < ast->class_decl.method_count; i++) {
      c->class_decl.method_names[i] =
          ast->class_decl.method_names[i]
              ? strdup(ast->class_decl.method_names[i])
              : NULL;
      c->class_decl.method_types[i] =
          ast->class_decl.method_types[i]
              ? strdup(ast->class_decl.method_types[i])
              : NULL;
    }
    c->class_decl.default_names = malloc(
        sizeof(char *) *
        (ast->class_decl.default_count ? ast->class_decl.default_count : 1));
    c->class_decl.default_bodies = malloc(
        sizeof(AST *) *
        (ast->class_decl.default_count ? ast->class_decl.default_count : 1));
    for (int i = 0; i < ast->class_decl.default_count; i++) {
      c->class_decl.default_names[i] =
          ast->class_decl.default_names[i]
              ? strdup(ast->class_decl.default_names[i])
              : NULL;
      c->class_decl.default_bodies[i] =
          ast_clone(ast->class_decl.default_bodies[i]);
    }
    c->class_decl.law_names =
        malloc(sizeof(char *) *
               (ast->class_decl.law_count ? ast->class_decl.law_count : 1));
    c->class_decl.law_types =
        malloc(sizeof(char *) *
               (ast->class_decl.law_count ? ast->class_decl.law_count : 1));
    c->class_decl.law_bodies =
        malloc(sizeof(AST *) *
               (ast->class_decl.law_count ? ast->class_decl.law_count : 1));
    for (int i = 0; i < ast->class_decl.law_count; i++) {
      c->class_decl.law_names[i] = ast->class_decl.law_names[i]
                                       ? strdup(ast->class_decl.law_names[i])
                                       : NULL;
      c->class_decl.law_types[i] = ast->class_decl.law_types[i]
                                       ? strdup(ast->class_decl.law_types[i])
                                       : NULL;
      c->class_decl.law_bodies[i] = ast_clone(ast->class_decl.law_bodies[i]);
    }
    break;

  case AST_INSTANCE:
    c->instance_decl.class_name = ast->instance_decl.class_name
                                      ? strdup(ast->instance_decl.class_name)
                                      : NULL;
    c->instance_decl.type_name = ast->instance_decl.type_name
                                     ? strdup(ast->instance_decl.type_name)
                                     : NULL;
    c->instance_decl.constraint_count = ast->instance_decl.constraint_count;
    c->instance_decl.constraint_names =
        malloc(sizeof(char *) * (ast->instance_decl.constraint_count
                                     ? ast->instance_decl.constraint_count
                                     : 1));
    c->instance_decl.constraint_type_vars =
        malloc(sizeof(char *) * (ast->instance_decl.constraint_count
                                     ? ast->instance_decl.constraint_count
                                     : 1));
    for (int i = 0; i < ast->instance_decl.constraint_count; i++) {
      c->instance_decl.constraint_names[i] =
          strdup(ast->instance_decl.constraint_names[i]);
      c->instance_decl.constraint_type_vars[i] =
          strdup(ast->instance_decl.constraint_type_vars[i]);
    }
    c->instance_decl.assoc_names = malloc(
        sizeof(char *) *
        (ast->instance_decl.assoc_count ? ast->instance_decl.assoc_count : 1));
    c->instance_decl.assoc_values = malloc(
        sizeof(char *) *
        (ast->instance_decl.assoc_count ? ast->instance_decl.assoc_count : 1));
    c->instance_decl.assoc_count = ast->instance_decl.assoc_count;
    for (int i = 0; i < ast->instance_decl.assoc_count; i++) {
      c->instance_decl.assoc_names[i] =
          ast->instance_decl.assoc_names[i]
              ? strdup(ast->instance_decl.assoc_names[i])
              : NULL;
      c->instance_decl.assoc_values[i] =
          ast->instance_decl.assoc_values[i]
              ? strdup(ast->instance_decl.assoc_values[i])
              : NULL;
    }
    c->instance_decl.method_names =
        malloc(sizeof(char *) * (ast->instance_decl.method_count
                                     ? ast->instance_decl.method_count
                                     : 1));
    c->instance_decl.method_bodies =
        malloc(sizeof(AST *) * (ast->instance_decl.method_count
                                    ? ast->instance_decl.method_count
                                    : 1));
    c->instance_decl.method_count = ast->instance_decl.method_count;
    for (int i = 0; i < ast->instance_decl.method_count; i++) {
      c->instance_decl.method_names[i] =
          ast->instance_decl.method_names[i]
              ? strdup(ast->instance_decl.method_names[i])
              : NULL;
      c->instance_decl.method_bodies[i] =
          ast_clone(ast->instance_decl.method_bodies[i]);
    }
    break;

  default:
    break;
  }

  return c;
}

void ast_free(AST *ast) {
  if (!ast)
    return;
  bool registered = reader_ast_ledger_unregister(ast);
  if (current_ast_ledger && current_ast_ledger->aborting && !registered)
    return;
  switch (ast->type) {
  case AST_SYMBOL:
    free(ast->symbol);
    break;

  case AST_STRING:
    free(ast->string);
    break;

  case AST_PATH:
    free(ast->string);
    break;

  case AST_LIST:
    for (size_t i = 0; i < ast->list.count; i++)
      ast_free(ast->list.items[i]);
    free(ast->list.items);
    break;

  case AST_RATIO:
    // No dynamic memory to free
    break;

  case AST_ARRAY:
    for (size_t i = 0; i < ast->array.element_count; i++)
      ast_free(ast->array.elements[i]);
    free(ast->array.elements);
    break;

  case AST_LAMBDA:
    if (ast->lambda.params) {
      for (int i = 0; i < ast->lambda.param_count; i++) {
        free(ast->lambda.params[i].name);
        free(ast->lambda.params[i].type_name);
        if (ast->lambda.has_effect_arrows)
          free(ast->lambda.params[i].effect_name);
      }
      free(ast->lambda.params);
    }
    free(ast->lambda.return_type);
    free(ast->lambda.class_context);
    for (size_t i = 0; i < ast->lambda.effect_qualifier_count; i++) {
      free(ast->lambda.effect_qualifier_rows[i]);
      free(ast->lambda.effect_qualifier_traits[i]);
    }
    free(ast->lambda.effect_qualifier_rows);
    free(ast->lambda.effect_qualifier_traits);
    free(ast->lambda.docstring);
    free(ast->lambda.alias_name);
    // Free each body expression individually
    if (ast->lambda.body_exprs) {
      for (int i = 0; i < ast->lambda.body_count; i++)
        ast_free(ast->lambda.body_exprs[i]);
      free(ast->lambda.body_exprs);
    }
    ast_free(ast->lambda.pattern_match);
    // body points into body_exprs so do NOT free it separately
    break;

  case AST_ASM:
    if (ast->asm_block.instructions) {
      for (size_t i = 0; i < ast->asm_block.instruction_count; i++) {
        ast_free(ast->asm_block.instructions[i]);
      }
      free(ast->asm_block.instructions);
    }
    break;

  case AST_KEYWORD:
    free(ast->keyword);
    break;

  case AST_REFINEMENT:
    free(ast->refinement.name);
    free(ast->refinement.var);
    free(ast->refinement.base_type);
    ast_free(ast->refinement.predicate);
    free(ast->refinement.docstring);
    free(ast->refinement.alias_name);
    for (size_t i = 0; i < ast->refinement.type_parameter_count; i++)
      free(ast->refinement.type_parameters[i]);
    free(ast->refinement.type_parameters);
    break;

  case AST_TYPE_SET:
    free(ast->type_set.name);
    for (size_t i = 0; i < ast->type_set.member_count; i++)
      ast_free(ast->type_set.members[i]);
    free(ast->type_set.members);
    break;

  case AST_JUDGMENT:
    ast_free(ast->judgment.context);
    ast_free(ast->judgment.expression);
    ast_free(ast->judgment.equal_to);
    ast_free(ast->judgment.claimed_type);
    break;

  case AST_TESTS:
    for (int i = 0; i < ast->tests.count; i++)
      ast_free(ast->tests.assertions[i]);
    free(ast->tests.assertions);
    break;

  case AST_ADDRESS_OF:
    ast_free(ast->list.items[0]);
    free(ast->list.items);
    break;

  case AST_RANGE:
    ast_free(ast->range.start);
    ast_free(ast->range.step);
    ast_free(ast->range.end);
    break;

  case AST_LAYOUT:
    free(ast->layout.name);
    for (int i = 0; i < ast->layout.field_count; i++) {
      free(ast->layout.fields[i].name);
      free(ast->layout.fields[i].type_name);
      free(ast->layout.fields[i].array_elem);
    }
    free(ast->layout.fields);
    break;

  case AST_SET:
    for (size_t i = 0; i < ast->set.element_count; i++)
      ast_free(ast->set.elements[i]);
    free(ast->set.elements);
    break;

  case AST_MAP:
    for (size_t i = 0; i < ast->map.count; i++) {
      ast_free(ast->map.keys[i]);
      ast_free(ast->map.vals[i]);
    }
    free(ast->map.keys);
    free(ast->map.vals);
    break;

  case AST_CLASS:
    free(ast->class_decl.name);
    free(ast->class_decl.type_var);
    for (int i = 0; i < ast->class_decl.superclass_count; i++) {
      free(ast->class_decl.superclass_names[i]);
      free(ast->class_decl.superclass_type_vars[i]);
    }
    free(ast->class_decl.superclass_names);
    free(ast->class_decl.superclass_type_vars);
    for (int i = 0; i < ast->class_decl.assoc_count; i++)
      free(ast->class_decl.assoc_types[i]);
    free(ast->class_decl.assoc_types);
    for (int i = 0; i < ast->class_decl.assoc_count; i++)
      free(ast->class_decl.assoc_kinds ? ast->class_decl.assoc_kinds[i] : NULL);
    free(ast->class_decl.assoc_kinds);
    for (int i = 0; i < ast->class_decl.method_count; i++) {
      free(ast->class_decl.method_names[i]);
      free(ast->class_decl.method_types[i]);
    }
    free(ast->class_decl.method_names);
    free(ast->class_decl.method_types);
    for (int i = 0; i < ast->class_decl.default_count; i++) {
      free(ast->class_decl.default_names[i]);
      ast_free(ast->class_decl.default_bodies[i]);
    }
    free(ast->class_decl.default_names);
    free(ast->class_decl.default_bodies);
    for (int i = 0; i < ast->class_decl.law_count; i++) {
      free(ast->class_decl.law_names[i]);
      free(ast->class_decl.law_types[i]);
      ast_free(ast->class_decl.law_bodies[i]);
    }
    free(ast->class_decl.law_names);
    free(ast->class_decl.law_types);
    free(ast->class_decl.law_bodies);
    break;

  case AST_INSTANCE:
    free(ast->instance_decl.class_name);
    free(ast->instance_decl.type_name);
    for (int i = 0; i < ast->instance_decl.constraint_count; i++) {
      free(ast->instance_decl.constraint_names[i]);
      free(ast->instance_decl.constraint_type_vars[i]);
    }
    free(ast->instance_decl.constraint_names);
    free(ast->instance_decl.constraint_type_vars);
    for (int i = 0; i < ast->instance_decl.assoc_count; i++) {
      free(ast->instance_decl.assoc_names[i]);
      free(ast->instance_decl.assoc_values[i]);
    }
    free(ast->instance_decl.assoc_names);
    free(ast->instance_decl.assoc_values);
    for (int i = 0; i < ast->instance_decl.method_count; i++) {
      free(ast->instance_decl.method_names[i]);
      ast_free(ast->instance_decl.method_bodies[i]);
    }
    free(ast->instance_decl.method_names);
    free(ast->instance_decl.method_bodies);
    break;

  case AST_DATA:
    free(ast->data.name);
    free(ast->data.kind_signature);
    free(ast->data.type_operator_name);
    for (int i = 0; i < ast->data.parameter_count; i++) {
      free(ast->data.parameters[i].name);
      free(ast->data.parameters[i].type_name);
    }
    free(ast->data.parameters);
    for (int i = 0; i < ast->data.type_param_count; i++)
      free(ast->data.type_params[i]);
    free(ast->data.type_params);
    for (int i = 0; i < ast->data.constructor_count; i++) {
      free(ast->data.constructors[i].name);
      free(ast->data.constructors[i].type_signature);
      free(ast->data.constructors[i].result_type);
      for (int j = 0; j < ast->data.constructors[i].field_count; j++)
        free(ast->data.constructors[i].field_types[j]);
      free(ast->data.constructors[i].field_types);
    }
    free(ast->data.constructors);
    for (int i = 0; i < ast->data.deriving_count; i++)
      free(ast->data.deriving[i]);
    free(ast->data.deriving);
    break;

  case AST_PMATCH:
    for (int i = 0; i < ast->pmatch.clause_count; i++) {
      ASTPMatchClause *cl = &ast->pmatch.clauses[i];
      for (int j = 0; j < cl->pattern_count; j++)
        ast_pattern_free(&cl->patterns[j]);
      free(cl->patterns);
      ast_free(cl->body);
      for (int j = 0; j < cl->guard_count; j++) {
        ast_free(cl->guard_conds[j]);
        ast_free(cl->guard_bodies[j]);
      }
      free(cl->guard_conds);
      free(cl->guard_bodies);
    }
    free(ast->pmatch.clauses);
    break;

  default:
    break;
  }
  if (ast->type == AST_NUMBER || ast->type == AST_SYMBOL)
    free(ast->literal_str);
  free(ast->syntax_context);
  free(ast->syntax_original_symbol);
  free(ast);
}

static void ast_free_shell(AST *ast) {
  if (!ast)
    return;
  reader_ast_ledger_unregister(ast);
  free(ast);
}

static void ast_print_char_literal(unsigned char ch) {
  if (ch < 0x20) {
    printf("'^%c'", (char)(ch + '@'));
    return;
  }

  if (ch == 0x7F) {
    printf("'^?'");
    return;
  }

  if (ch == '\'') {
    printf("'\\''");
    return;
  }

  if (ch == '\\') {
    printf("'\\\\'");
    return;
  }

  printf("'%c'", ch);
}

void ast_print(AST *ast) {
  if (!ast) {
    printf("nil");
    return;
  }
  switch (ast->type) {
  case AST_NUMBER:
    if (ast->has_raw_int && ast->literal_str)
      printf("%s", ast->literal_str);
    else
      printf("%g", ast->number);
    break;
  case AST_SYMBOL:
    printf("%s", ast->symbol);
    break;
  case AST_STRING:
    printf("\"%s\"", ast->string);
    break;
  case AST_PATH:
    printf("%s", ast->string ? ast->string : "");
    break;
  case AST_CHAR:
    ast_print_char_literal((unsigned char)ast->character);
    break;
  case AST_LIST:
    printf("(");
    for (size_t i = 0; i < ast->list.count; i++) {
      if (i > 0)
        printf(" ");
      ast_print(ast->list.items[i]);
    }
    printf(")");
    break;

  case AST_RATIO:
    printf("%lld/%lld", ast->ratio.numerator, ast->ratio.denominator);
    break;

  case AST_ARRAY:
    printf(ast->array.is_vector ? "#[" : "[");
    for (size_t i = 0; i < ast->array.element_count; i++) {
      if (i > 0)
        printf(" ");
      ast_print(ast->array.elements[i]);
    }
    printf("]");
    break;

  case AST_LAMBDA:
  case TOK_LAMBDA_LIT:
    printf("(lambda (");
    for (int i = 0; i < ast->lambda.param_count; i++) {
      if (i > 0)
        printf(" ");
      printf("[%s", ast->lambda.params[i].name);
      if (ast->lambda.params[i].type_name)
        printf(" :: %s", ast->lambda.params[i].type_name);
      if (ast->lambda.has_effect_arrows && ast->lambda.params[i].effect_name)
        printf(" -%s->", ast->lambda.params[i].effect_name);
      printf("]");
    }
    if (ast->lambda.return_type)
      printf(" -> %s", ast->lambda.return_type);
    if (ast->lambda.effect_qualifier_count) {
      printf(" where ");
      for (size_t i = 0; i < ast->lambda.effect_qualifier_count; i++) {
        if (i)
          printf(", ");
        printf("%s has %s", ast->lambda.effect_qualifier_rows[i],
               ast->lambda.effect_qualifier_traits[i]);
      }
    }
    printf(")");
    if (ast->lambda.docstring)
      printf(" \"%s\"", ast->lambda.docstring);
    for (int i = 0; i < ast->lambda.body_count; i++) {
      printf(" ");
      ast_print(ast->lambda.body_exprs[i]);
    }
    printf(")");
    break;

  case AST_JUDGMENT:
    if (ast->judgment.context && ast->judgment.context->type == AST_SET &&
        ast->judgment.context->set.element_count) {
      ast_print(ast->judgment.context);
      printf(" ⊢ ");
    }
    ast_print(ast->judgment.expression);
    if (ast->judgment.equal_to) {
      printf(" ≡ ");
      ast_print(ast->judgment.equal_to);
    }
    printf(" : ");
    ast_print(ast->judgment.claimed_type);
    break;

  case AST_TESTS:
    printf("(tests");
    for (int i = 0; i < ast->tests.count; i++) {
      printf(" ");
      ast_print(ast->tests.assertions[i]);
    }
    printf(")");
    break;

  case AST_ASM:
    printf("(asm");
    for (size_t i = 0; i < ast->asm_block.instruction_count; i++) {
      printf(" ");
      ast_print(ast->asm_block.instructions[i]);
    }
    printf(")");
    break;
  case AST_KEYWORD:
    printf(":%s", ast->keyword);
    break;
  case AST_ADDRESS_OF:
    printf("&");
    ast_print(ast->list.items[0]);
    break;
  case AST_RANGE:
    printf(ast->range.is_array ? "[" : "(");
    ast_print(ast->range.start);
    if (ast->range.step) {
      printf(",");
      ast_print(ast->range.step);
    }
    printf("..");
    if (ast->range.end)
      ast_print(ast->range.end);
    printf(ast->range.is_array ? "]" : ")");
    break;
  case AST_PMATCH:
    for (int i = 0; i < ast->pmatch.clause_count; i++) {
      ASTPMatchClause *cl = &ast->pmatch.clauses[i];
      if (i > 0)
        printf("\n  ");
      for (int j = 0; j < cl->pattern_count; j++) {
        if (j > 0)
          printf(" ");
        ASTPattern *pat = &cl->patterns[j];
        switch (pat->kind) {
        case PAT_WILDCARD:
          printf("_");
          break;
        case PAT_VAR:
          printf("%s", pat->var_name);
          break;
        case PAT_LITERAL_INT:
          printf("%lld", (long long)pat->lit_value);
          break;
        case PAT_LITERAL_NIL:
          printf("nil");
          break;
        case PAT_RANGE_INT:
          printf("%lld..%lld", (long long)pat->lit_value,
                 (long long)pat->range_end);
          break;
        case PAT_LITERAL_FLOAT:
          printf("%g", pat->lit_value);
          break;
        case PAT_VALUE_EXPR:
          printf("(");
          ast_print(pat->value_expr);
          printf(")");
          break;
        case PAT_LIST_EMPTY:
          printf("[]");
          break;
        case PAT_LIST:
          printf("[");
          for (int k = 0; k < pat->element_count; k++) {
            if (k > 0)
              printf(" ");
            ASTPattern *ep = &pat->elements[k];
            switch (ep->kind) {
            case PAT_WILDCARD:
              printf("_");
              break;
            case PAT_VAR:
              printf("%s", ep->var_name);
              break;
            case PAT_LITERAL_INT:
              printf("%lld", (long long)ep->lit_value);
              break;
            case PAT_LITERAL_NIL:
              printf("nil");
              break;
            case PAT_LITERAL_FLOAT:
              printf("%g", ep->lit_value);
              break;
            default:
              printf("_");
              break;
            }
          }
          if (pat->tail) {
            printf("|");
            if (pat->tail->kind == PAT_VAR)
              printf("%s", pat->tail->var_name);
            else
              printf("_");
          }
          printf("]");
          break;
        case PAT_LITERAL_STRING:
          printf("\"%s\"", pat->var_name ? pat->var_name : "");
          break;
        case PAT_CONSTRUCTOR:
          printf("%s", pat->var_name ? pat->var_name : "?");
          for (int k = 0; k < pat->ctor_field_count; k++) {
            ASTPattern *fp = &pat->ctor_fields[k];
            printf(" ");
            switch (fp->kind) {
            case PAT_WILDCARD:
              printf("_");
              break;
            case PAT_VAR:
              printf("%s", fp->var_name);
              break;
            case PAT_LITERAL_INT:
              printf("%lld", (long long)fp->lit_value);
              break;
            case PAT_LITERAL_NIL:
              printf("nil");
              break;
            case PAT_LITERAL_FLOAT:
              printf("%g", fp->lit_value);
              break;
            default:
              printf("_");
              break;
            }
          }
          break;
        }
      }
      printf(" -> ");
      ast_print(cl->body);
    }
    break;
  case AST_LAYOUT:
    printf("(layout %s", ast->layout.name);
    for (int i = 0; i < ast->layout.field_count; i++) {
      ASTLayoutField *f = &ast->layout.fields[i];
      if (f->is_array)
        printf(" [%s :: [%s %d]]", f->name, f->array_elem ? f->array_elem : "?",
               f->array_size);
      else
        printf(" [%s :: %s]", f->name, f->type_name ? f->type_name : "?");
    }
    if (ast->layout.packed)
      printf(" :packed True");
    if (ast->layout.align)
      printf(" :align %d", ast->layout.align);
    printf(")");
    break;

  case AST_SET:
    printf("{");
    for (size_t i = 0; i < ast->set.element_count; i++) {
      if (i > 0)
        printf(" ");
      ast_print(ast->set.elements[i]);
    }
    printf("}");
    break;

  case AST_TYPE_SET:
    printf("(type %s {", ast->type_set.name ? ast->type_set.name : "?");
    for (size_t i = 0; i < ast->type_set.member_count; i++) {
      if (i > 0)
        printf(" ");
      ast_print(ast->type_set.members[i]);
    }
    printf("})");
    break;

  case AST_MAP:
    printf("{");
    for (size_t i = 0; i < ast->map.count; i++) {
      if (i > 0)
        printf(" ");
      ast_print(ast->map.keys[i]);
      printf(" -> ");
      ast_print(ast->map.vals[i]);
    }
    printf("}");
    break;

  case AST_DATA:
    printf("(data %s", ast->data.name);
    for (int i = 0; i < ast->data.parameter_count; i++) {
      ASTDataParameter *parameter = &ast->data.parameters[i];
      printf(" %c%s : %s%c", parameter->is_implicit ? '{' : '(',
             parameter->name ? parameter->name : "_",
             parameter->type_name ? parameter->type_name : "?",
             parameter->is_implicit ? '}' : ')');
    }
    if (ast->data.kind_signature)
      printf(" :: %s", ast->data.kind_signature);
    for (int i = 0; i < ast->data.constructor_count; i++) {
      if (i > 0)
        printf(" |");
      printf(" %s", ast->data.constructors[i].name);
      for (int j = 0; j < ast->data.constructors[i].field_count; j++)
        printf(" %s", ast->data.constructors[i].field_types[j]);
    }
    if (ast->data.deriving_count > 0) {
      printf(" deriving [");
      for (int i = 0; i < ast->data.deriving_count; i++) {
        if (i > 0)
          printf(" ");
        printf("%s", ast->data.deriving[i]);
      }
      printf("]");
    }
    printf(")");
    break;

  case AST_REFINEMENT:
    if (ast->refinement.name)
      printf("(type %s { %s ∈ %s | ", ast->refinement.name,
             ast->refinement.var ? ast->refinement.var : "?",
             ast->refinement.base_type ? ast->refinement.base_type : "?");
    else
      printf("{ %s ∈ %s | ", ast->refinement.var ? ast->refinement.var : "?",
             ast->refinement.base_type ? ast->refinement.base_type : "?");
    ast_print(ast->refinement.predicate);
    if (ast->refinement.name) {
      printf(" }");
      if (ast->refinement.docstring)
        printf(" \"%s\"", ast->refinement.docstring);
      if (ast->refinement.alias_name)
        printf(" :alias %s", ast->refinement.alias_name);
      printf(")");
    } else {
      printf(" }");
    }
    break;

  case AST_CLASS:
    printf("(class ");
    for (int i = 0; i < ast->class_decl.superclass_count; i++) {
      if (i)
        printf(", ");
      printf("%s %s",
             ast->class_decl.superclass_names[i]
                 ? ast->class_decl.superclass_names[i]
                 : "?",
             ast->class_decl.superclass_type_vars[i]
                 ? ast->class_decl.superclass_type_vars[i]
                 : "?");
    }
    if (ast->class_decl.superclass_count > 0)
      printf(" => ");
    printf("%s %s where", ast->class_decl.name ? ast->class_decl.name : "?",
           ast->class_decl.type_var ? ast->class_decl.type_var : "?");
    for (int i = 0; i < ast->class_decl.method_count; i++)
      printf(" (%s) :: %s",
             ast->class_decl.method_names[i] ? ast->class_decl.method_names[i]
                                             : "?",
             ast->class_decl.method_types[i] ? ast->class_decl.method_types[i]
                                             : "?");
    printf(")");
    break;

  case AST_INSTANCE:
    printf("(instance %s %s where",
           ast->instance_decl.class_name ? ast->instance_decl.class_name : "?",
           ast->instance_decl.type_name ? ast->instance_decl.type_name : "?");
    for (int i = 0; i < ast->instance_decl.method_count; i++) {
      printf("\n  (%s", ast->instance_decl.method_names[i]
                            ? ast->instance_decl.method_names[i]
                            : "?");
      if (ast->instance_decl.method_bodies[i]) {
        printf(" = ");
        ast_print(ast->instance_decl.method_bodies[i]);
      }
      printf(")");
    }
    printf(")");
    break;
  }
}

/// Arbitrary-width integer type parsing

bool parse_int_type(const char *name, int line, int col, int *out_width,
                    bool *out_signed) {
  if (!name)
    return false;
  char prefix = name[0];
  if (prefix != 'I' && prefix != 'U')
    return false;

  const char *digits = name + 1;
  if (!digits[0])
    return false;
  for (const char *p = digits; *p; p++)
    if (*p < '0' || *p > '9')
      return false;
  if (digits[0] == '0' && digits[1] != '\0')
    return false;

  int width = atoi(digits);
  if (width < 1) {
    READER_ERROR_ID(MON_DIAG_INVALID_INTEGER_TYPE_WIDTH, line, col,
                    "invalid integer type '%s': bit-width must be at least 1",
                    name);
  } else if (width >= 65 && width <= 127) {
    READER_ERROR_ID(
        MON_DIAG_INVALID_INTEGER_TYPE_WIDTH, line, col,
        "invalid integer type '%s': bit-widths 65–127 are not supported; "
        "valid widths are 1–64 and 128",
        name);
  } else if (width > 128) {
    READER_ERROR_ID(
        MON_DIAG_INVALID_INTEGER_TYPE_WIDTH, line, col,
        "invalid integer type '%s': bit-width %d exceeds the maximum of 128",
        name, width);
  }
  *out_width = width;
  *out_signed = (prefix == 'I');
  return true;
}

/// Lexer

void lexer_init(Lexer *lex, const char *source) {
  lex->source = source;
  lex->pos = 0;
  lex->line = 1;
  lex->column = 1;
}

static char peek(Lexer *lex) { return lex->source[lex->pos]; }

static char peek_ahead(Lexer *lex, int offset) {
  return lex->source[lex->pos + offset];
}

static char advance(Lexer *lex) {
  char c = lex->source[lex->pos++];
  if (c == '\n') {
    lex->line++;
    lex->column = 1;
  } else
    lex->column++;
  return c;
}

static void skip_whitespace(Lexer *lex) {
  while (peek(lex) == ' ' || peek(lex) == '\t' || peek(lex) == '\n' ||
         peek(lex) == '\r')
    advance(lex);
}

static void skip_line_comment(Lexer *lex) {
  while (peek(lex) != '\n' && peek(lex) != '\0')
    advance(lex);
}

static bool reader_lambda_is_pattern_name(const Lexer *lex) {
  size_t next = lex->pos + 2;
  while (lex->source[next] == ' ' || lex->source[next] == '\t' ||
         lex->source[next] == '\n' || lex->source[next] == '\r')
    next++;
  if (lex->source[next] == '(')
    return true;

  size_t line_start = lex->pos;
  while (line_start > 0 && lex->source[line_start - 1] != '\n')
    line_start--;

  for (size_t i = line_start; i + 7 <= lex->pos; i++) {
    if (memcmp(lex->source + i, "pattern", 7) != 0)
      continue;
    bool left_boundary =
        i == line_start || !(isalnum((unsigned char)lex->source[i - 1]) ||
                             lex->source[i - 1] == '_');
    size_t after = i + 7;
    bool right_boundary =
        after == lex->pos || !(isalnum((unsigned char)lex->source[after]) ||
                               lex->source[after] == '_');
    if (!left_boundary || !right_boundary)
      continue;
    bool definition_body_started = false;
    for (size_t j = after; j < lex->pos; j++)
      if (lex->source[j] == '=') {
        definition_body_started = true;
        break;
      }
    if (!definition_body_started)
      return true;
  }

  size_t scan = lex->pos + 2;
  int delimiter_depth = 0;
  for (size_t scanned = 0; lex->source[scan] && scanned < 512;
       scan++, scanned++) {
    char current = lex->source[scan];
    if (current == '\n' || current == '\r')
      return true;
    if (current == '(' || current == '[' || current == '{') {
      delimiter_depth++;
      continue;
    }
    if ((current == ')' || current == ']' || current == '}') &&
        delimiter_depth > 0) {
      delimiter_depth--;
      continue;
    }
    if ((current == ')' || current == ']' || current == '}') &&
        delimiter_depth == 0)
      return true;
    if (delimiter_depth != 0)
      continue;
    if (current == '.' || (current == '-' && lex->source[scan + 1] == '>') ||
        strncmp(lex->source + scan, "→", 3) == 0)
      return false;
    if (current == '=')
      return true;
  }

  if (line_start == 0)
    return false;
  size_t previous_end = line_start - 1;
  while (previous_end > 0 && (lex->source[previous_end - 1] == ' ' ||
                              lex->source[previous_end - 1] == '\t' ||
                              lex->source[previous_end - 1] == '\r'))
    previous_end--;
  size_t previous_start = previous_end;
  while (previous_start > 0 && lex->source[previous_start - 1] != '\n')
    previous_start--;
  while (previous_start < previous_end && (lex->source[previous_start] == ' ' ||
                                           lex->source[previous_start] == '\t'))
    previous_start++;
  return previous_end - previous_start == 9 &&
         memcmp(lex->source + previous_start, ":patterns", 9) == 0;
}

static bool reader_is_unicode_arrow_at(const char *source) {
  return strncmp(source, "→", 3) == 0;
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

static bool reader_is_subscript_digit(const char *source) {
  const unsigned char *bytes = (const unsigned char *)source;
  return bytes[0] == 0xE2 && bytes[1] == 0x82 && bytes[2] >= 0x80 &&
         bytes[2] <= 0x89;
}

static uint32_t reader_utf8_codepoint(const char *source, size_t *byte_count) {
  const unsigned char *bytes = (const unsigned char *)source;
  if (bytes[0] < 0x80) {
    *byte_count = 1;
    return bytes[0];
  }
  if ((bytes[0] & 0xE0) == 0xC0 && bytes[1] != '\0') {
    *byte_count = 2;
    return ((uint32_t)(bytes[0] & 0x1F) << 6) | (bytes[1] & 0x3F);
  }
  if ((bytes[0] & 0xF0) == 0xE0 && bytes[1] != '\0' && bytes[2] != '\0') {
    *byte_count = 3;
    return ((uint32_t)(bytes[0] & 0x0F) << 12) |
           ((uint32_t)(bytes[1] & 0x3F) << 6) | (bytes[2] & 0x3F);
  }
  if ((bytes[0] & 0xF8) == 0xF0 && bytes[1] != '\0' && bytes[2] != '\0' &&
      bytes[3] != '\0') {
    *byte_count = 4;
    return ((uint32_t)(bytes[0] & 0x07) << 18) |
           ((uint32_t)(bytes[1] & 0x3F) << 12) |
           ((uint32_t)(bytes[2] & 0x3F) << 6) | (bytes[3] & 0x3F);
  }
  *byte_count = 0;
  return 0;
}

static bool reader_is_unicode_operator_modifier(const char *source,
                                                size_t *byte_count) {
  uint32_t codepoint = reader_utf8_codepoint(source, byte_count);
  return (codepoint >= 0x02B0 && codepoint <= 0x02FF) ||
         (codepoint >= 0x1D2C && codepoint <= 0x1D6A) || codepoint == 0x1D78 ||
         (codepoint >= 0x1D9B && codepoint <= 0x1DBF) ||
         (codepoint >= 0x2070 && codepoint <= 0x209F);
}

static bool reader_is_unicode_superscript_digit(const char *source) {
  size_t byte_count = 0;
  uint32_t codepoint = reader_utf8_codepoint(source, &byte_count);
  return byte_count > 0 &&
         (codepoint == 0x2070 || (codepoint >= 0x2074 && codepoint <= 0x2079));
}

static bool reader_symbol_starts_operator(const char *source) {
  unsigned char first = (unsigned char)source[0];
  if (first < 0x80)
    return first > 0x20 && !isalnum(first) && first != '_' && first != '.';

  size_t byte_count = 0;
  uint32_t codepoint = reader_utf8_codepoint(source, &byte_count);
  return byte_count > 0 && ((codepoint >= 0x2190 && codepoint <= 0x22FF) ||
                            (codepoint >= 0x27C0 && codepoint <= 0x27EF) ||
                            (codepoint >= 0x2A00 && codepoint <= 0x2AFF) ||
                            (codepoint >= 0x2B00 && codepoint <= 0x2BFF));
}

static bool reader_unicode_identifier_continuation(const char *source,
                                                   size_t *byte_count) {
  if (!source || !byte_count)
    return false;
  uint32_t codepoint = reader_utf8_codepoint(source, byte_count);
  if (*byte_count == 0 || codepoint < 0x80 ||
      reader_symbol_starts_operator(source))
    return false;

  /* Keep Unicode operators, common separators, and punctuation token
   * boundaries. Letters and combining marks from scripts such as Greek
   * remain part of the preceding identifier; superscript and subscript
   * syntax is handled separately by the lexer below. */
  if ((codepoint >= 0x0080 && codepoint <= 0x009F) || codepoint == 0x00A0 ||
      codepoint == 0x1680 ||
      (codepoint >= 0x2000 && codepoint <= 0x206F && codepoint != 0x200C &&
       codepoint != 0x200D) ||
      (codepoint >= 0x2E00 && codepoint <= 0x2E7F) ||
      (codepoint >= 0x3000 && codepoint <= 0x303F) ||
      (codepoint >= 0x1F000 && codepoint <= 0x1FAFF) || codepoint == 0x00D7 ||
      codepoint == 0x00F7)
    return false;

  return true;
}

static bool reader_unicode_predicate_identifier_suffix(const char *source,
                                                       size_t *byte_count) {
  uint32_t codepoint = reader_utf8_codepoint(source, byte_count);
  return *byte_count > 0 && codepoint >= 0x2200 && codepoint <= 0x22FF &&
         source[*byte_count] == '?';
}

/* Strip underscores from a number string (digit grouping).
 * Returns a newly malloc'd string — caller must free. */
static char *strip_underscores(const char *s, size_t len) {
  char *out = malloc(len + 1);
  size_t j = 0;
  for (size_t i = 0; i < len; i++)
    if (s[i] != '_')
      out[j++] = s[i];
  out[j] = '\0';
  return out;
}

static bool is_hex_digit(char c) {
  return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int hex_value(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return 0;
}

static int control_caret_value(unsigned char c) {
  if (c >= 'a' && c <= 'z')
    c = (unsigned char)(c - 'a' + 'A');

  if (c >= '@' && c <= '_')
    return (int)(c - '@');

  if (c == '?')
    return 127;

  return -1;
}

static bool is_bare_control_literal_byte(unsigned char c) {
  if (c == '\0' || c == '\n' || c == '\r' || c == '\t')
    return false;

  return c < 0x20 || c == 0x7F;
}

static char *decode_string_literal(const char *start, size_t len) {
  char *out = malloc(len + 1);
  size_t w = 0;
  for (size_t r = 0; r < len; r++) {
    if (start[r] != '\\' || r + 1 >= len) {
      out[w++] = start[r];
      continue;
    }

    char esc = start[++r];
    switch (esc) {
    case 'n':
      out[w++] = '\n';
      break;
    case 't':
      out[w++] = '\t';
      break;
    case 'r':
      out[w++] = '\r';
      break;
    case '\\':
      out[w++] = '\\';
      break;
    case '"':
      out[w++] = '"';
      break;
    case '\'':
      out[w++] = '\'';
      break;
    case '0':
      out[w++] = '\0';
      break;
    case 'x':
      if (r + 2 < len && is_hex_digit(start[r + 1]) &&
          is_hex_digit(start[r + 2])) {
        out[w++] =
            (char)((hex_value(start[r + 1]) << 4) | hex_value(start[r + 2]));
        r += 2;
      } else {
        out[w++] = '\\';
        out[w++] = esc;
      }
      break;
    default:
      out[w++] = esc;
      break;
    }
  }
  out[w] = '\0';
  return out;
}

/* A '.' is allowed INSIDE a symbol (for module-qualified access like M.phi
   or multi-part module names like Std.Math) but only when it is followed by
   a letter or digit – this prevents it from being mistaken for a decimal
   point in numeric literals, which are handled before symbols anyway. */

/* When we are inside a symbol and see '.', only consume it if the next
   character is also a valid symbol character (letter/digit).  This avoids
   eating the '.' that belongs to ratio denominators or trailing punctuation. */
static bool is_symbol_dot_continuation(Lexer *lex) {
  unsigned char next = (unsigned char)lex->source[lex->pos + 1];
  return (next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z') ||
         (next >= '0' && next <= '9') || next == '_' || next > 127;
}

static bool reader_elisp_source_p(const Lexer *lex) {
  if (!lex || !current_source || lex->source != current_source ||
      !current_filename)
    return false;
  size_t length = strlen(current_filename);
  return length >= 3 && strcmp(current_filename + length - 3, ".el") == 0;
}

Token lexer_next_token(Lexer *lex) {
  Token tok = {0};

  skip_whitespace(lex);
  while (true) {
    /* A top-level `| ...` line is documentation/comment prose.  Keep
     * indented `|` tokens available for pattern guards. */
    if ((lex->pos == 0 || lex->source[lex->pos - 1] == '\n') &&
        peek(lex) == '|' &&
        (peek_ahead(lex, 1) == ' ' || peek_ahead(lex, 1) == '\t' ||
         peek_ahead(lex, 1) == '\r' || peek_ahead(lex, 1) == '\n' ||
         peek_ahead(lex, 1) == '\0')) {
      skip_line_comment(lex);
      skip_whitespace(lex);
      continue;
    }
    while (line_comment_marker_len_at(lex->source + lex->pos) > 0) {
      skip_line_comment(lex);
      skip_whitespace(lex);
    }

    DrawerSpan *drawer = drawer_map_lookup((int)lex->pos);
    if (!drawer)
      break;

    while ((int)lex->pos < drawer->close_end && peek(lex) != '\0')
      advance(lex);
    skip_whitespace(lex);
  }

  tok.line = g_srcmap_abs_line > 0 ? g_srcmap_abs_line
                                   : lex->line + g_srcmap_line_bias;
  tok.column = lex->column + g_srcmap_col_bias;

  char c = peek(lex);
  unsigned char uc = (unsigned char)c;

  if (c == '\0') {
    tok.type = TOK_EOF;
    return tok;
  }

  if (is_bare_control_literal_byte(uc)) {
    advance(lex);
    tok.value = malloc(2);
    tok.value[0] = (char)uc;
    tok.value[1] = '\0';
    tok.type = TOK_CHAR;
    return tok;
  }

  // #line N COL directive (emitted by wisp, maps transformed pos back to
  // original)
  if (c == '(' && peek_ahead(lex, 1) == '#' && peek_ahead(lex, 2) == 'l' &&
      peek_ahead(lex, 3) == 'i' && peek_ahead(lex, 4) == 'n' &&
      peek_ahead(lex, 5) == 'e' && peek_ahead(lex, 6) == ' ') {
    advance(lex);
    advance(lex); // skip '(' '#'
    /* skip "line " */
    while (peek(lex) != ' ' && peek(lex) != '\0')
      advance(lex);
    advance(lex); // skip space
    /* read line number */
    size_t nstart = lex->pos;
    while (is_digit(peek(lex)))
      advance(lex);
    /* This directive is on the parser's OOM-sensitive path.  Parse the
     * decimal digits in place instead of allocating a temporary string;
     * otherwise an injected allocation failure reaches atoi(NULL). */
    int orig_line = 0;
    for (size_t i = nstart; i < lex->pos; i++) {
      int digit = lex->source[i] - '0';
      if (orig_line > (INT32_MAX - digit) / 10) {
        orig_line = INT32_MAX;
        break;
      }
      orig_line = orig_line * 10 + digit;
    }
    /* read col (currently unused but consumed) */
    advance(lex); // skip space
    while (is_digit(peek(lex)))
      advance(lex);
    /* consume closing ')' */
    while (peek(lex) != ')' && peek(lex) != '\0')
      advance(lex);
    if (peek(lex) == ')')
      advance(lex);
    /* Map this transformed line while preserving real line increments after
     * it. A sticky absolute line collapses multiline literal rows together. */
    g_srcmap_abs_line = 0;
    g_srcmap_line_bias = orig_line - lex->line;
    return lexer_next_token(lex);
  }

  // Feature directives: #+ and #---
  if (c == '#') {
    if (peek_ahead(lex, 1) == '\'') {
      advance(lex);
      advance(lex);
      tok.type = TOK_FUNCTION_QUOTE;
      return tok;
    }
    /* Preserve the conventional Scheme boolean spellings alongside
     * Monad's `True`/`False` literals. */
    if ((peek_ahead(lex, 1) == 't' || peek_ahead(lex, 1) == 'f') &&
        !is_symbol_char(peek_ahead(lex, 2))) {
      bool truth = peek_ahead(lex, 1) == 't';
      advance(lex);
      advance(lex);
      tok.type = TOK_SYMBOL;
      tok.value = my_strdup(truth ? "True" : "False");
      return tok;
    }
    /* Scheme/Guile-compatible character literals.  The migrated Glemax
     * sources and tests use both #\a and named controls such as
     * #\space/#\newline; keep these as native AST_CHAR values so they
     * retain Monad's Char type instead of becoming symbols. */
    if (peek_ahead(lex, 1) == '\\') {
      advance(lex);
      advance(lex);
      size_t start = lex->pos;
      while (is_symbol_char(peek(lex)))
        advance(lex);
      size_t length = lex->pos - start;
      char name[32] = {0};
      if (length >= sizeof(name))
        length = sizeof(name) - 1;
      memcpy(name, lex->source + start, length);
      unsigned char value = 0;
      if (length == 1)
        value = (unsigned char)name[0];
      else if (strcmp(name, "space") == 0)
        value = ' ';
      else if (strcmp(name, "newline") == 0)
        value = '\n';
      else if (strcmp(name, "tab") == 0)
        value = '\t';
      else if (strcmp(name, "return") == 0)
        value = '\r';
      else if (strcmp(name, "backspace") == 0)
        value = '\b';
      else if (strcmp(name, "escape") == 0)
        value = 27;
      else {
        READER_ERROR_ID(MON_DIAG_INVALID_CHARACTER_LITERAL, tok.line,
                        tok.column, "invalid character literal #\\%s", name);
        value = 0;
      }
      tok.value = malloc(2);
      tok.value[0] = (char)value;
      tok.value[1] = '\0';
      tok.type = TOK_CHAR;
      return tok;
    }
    if (peek_ahead(lex, 1) == '+') {
      advance(lex); // skip '#'
      advance(lex); // skip '+'
      tok.type = TOK_FEATURE_BEGIN;
      return tok;
    }
    if (peek_ahead(lex, 1) == '-' && peek_ahead(lex, 2) == '-' &&
        peek_ahead(lex, 3) == '-') {
      advance(lex); // skip '#'
      advance(lex); // skip '-'
      advance(lex); // skip '-'
      advance(lex); // skip '-'
      tok.type = TOK_FEATURE_END;
      return tok;
    }
  }

  // -| comment
  if (c == '-' && peek_ahead(lex, 1) == '|') {
    int cur_pos = (int)lex->pos;
    CommentSpan *span = comment_map_lookup(cur_pos);
    if (span) {
      if (span->close_pos >= 0) {
        /* Block comment — skip to after |- */
        while ((int)lex->pos < span->close_pos + 2)
          advance(lex);
      } else {
        /* Paragraph comment — skip to para_end */
        while ((int)lex->pos < span->para_end)
          advance(lex);
      }
      /* Tail-recurse: get next real token */
      return lexer_next_token(lex);
    }
  }

  // Arrow  ->
  if (c == '-' && peek_ahead(lex, 1) == '>') {
    advance(lex);
    advance(lex);
    tok.type = TOK_ARROW;
    tok.value = my_strdup("->");
    return tok;
  }

  if (strncmp(lex->source + lex->pos, "→", strlen("→")) == 0) {
    advance(lex);
    advance(lex);
    advance(lex);
    tok.type = TOK_ARROW;
    tok.value = my_strdup("->");
    return tok;
  }

  // Compact effect arrow: -e->, -io.read->. The token stores only the
  // label; the surrounding punctuation is syntax, not effect identity.
  if (c == '-') {
    size_t start = lex->pos + 1;
    size_t at = start;
    while (lex->source[at] &&
           !(lex->source[at] == '-' && lex->source[at + 1] == '>') &&
           (isalnum((unsigned char)lex->source[at]) || lex->source[at] == '_' ||
            lex->source[at] == '.' || lex->source[at] == '-'))
      at++;
    if (at > start && lex->source[at] == '-' && lex->source[at + 1] == '>') {
      advance(lex);
      while (lex->pos < at)
        advance(lex);
      tok.value = my_strndup(lex->source + start, at - start);
      size_t effect_len = strlen(tok.value);
      if (effect_len > 1 && tok.value[effect_len - 1] == 'e' &&
          strchr(tok.value, '.') != NULL)
        tok.value[effect_len - 1] = '\0';
      advance(lex);
      advance(lex);
      tok.type = TOK_EFFECT_ARROW;
      return tok;
    }
  }

  // Keyword :name  (colon NOT followed by another colon)
  if (c == ':' && peek_ahead(lex, 1) != ':' && peek_ahead(lex, 1) != '\0' &&
      is_symbol_start(peek_ahead(lex, 1))) {

    advance(lex); // skip ':'
    size_t start = lex->pos;
    while (is_symbol_char(peek(lex)))
      advance(lex);
    tok.value = my_strndup(lex->source + start, lex->pos - start);
    tok.type = TOK_KEYWORD;
    return tok;
  }

  // Bare single colon — used as a type separator.  Accept adjacent spelling
  // (`x: Bool`) as well as the spaced form (`x : Bool`); only `::` remains
  // part of a signature token and keyword forms such as `:doc` are handled
  // above.
  if (c == ':' && peek_ahead(lex, 1) != ':') {
    advance(lex);
    tok.type = TOK_COLON;
    tok.value = my_strdup(":");
    return tok;
  }

  if (c == '(') {
    advance(lex);
    tok.type = TOK_LPAREN;
    return tok;
  }
  if (c == '`') {
    advance(lex);
    tok.type = TOK_BACKTICK;
    return tok;
  }
  if (c == ')') {
    advance(lex);
    tok.type = TOK_RPAREN;
    return tok;
  }
  if (c == '[') {
    advance(lex);
    tok.type = TOK_LBRACKET;
    return tok;
  }
  if (c == ']') {
    advance(lex);
    tok.type = TOK_RBRACKET;
    return tok;
  }
  if (c == '#' && peek_ahead(lex, 1) == '[') {
    advance(lex);
    advance(lex);
    tok.type = TOK_LBRACKET;
    tok.is_vector_literal = true;
    return tok;
  }
  if (c == '#' && peek_ahead(lex, 1) == '{') {
    advance(lex);
    advance(lex);
    tok.type = TOK_HASH_LBRACE;
    return tok;
  }
  if (c == '{') {
    advance(lex);
    tok.type = TOK_LBRACE;
    return tok;
  }
  if (c == '}') {
    advance(lex);
    tok.type = TOK_RBRACE;
    return tok;
  }
  if (c == ',') {
    advance(lex);
    tok.type = TOK_SYMBOL;
    tok.value = my_strdup(",");
    return tok;
  }
  if (c == '|' && peek_ahead(lex, 1) == '-') {
    /* Stray |- closer — already consumed as part of a comment span,
     * but if we somehow reach it, skip it silently */
    advance(lex);
    advance(lex);
    return lexer_next_token(lex);
  }

  /* Elisp character syntax: ?a, ?\n, ?\C-a, ?\x41, and the common named
   * control escapes. The AST currently stores Char as one byte, so reject
   * code points outside that representation instead of silently truncating. */
  if (reader_elisp_source_p(lex) && c == '?' && peek_ahead(lex, 1) != '\0' &&
      !isspace((unsigned char)peek_ahead(lex, 1)) &&
      peek_ahead(lex, 1) != ')' && peek_ahead(lex, 1) != ']' &&
      peek_ahead(lex, 1) != '}' && peek_ahead(lex, 1) != ',') {
    const unsigned char *source = (const unsigned char *)lex->source;
    size_t start = lex->pos;
    size_t length = strlen(lex->source);
    size_t consumed = 2;
    unsigned int value = 0;

    if (start + 1 >= length || source[start + 1] == '\n' ||
        source[start + 1] == '\r') {
      READER_ERROR_ID(MON_DIAG_ELISP_CHARACTER_MISSING, lex->line, lex->column,
                      "Elisp character literal requires a character after '?'");
    }

    if (source[start + 1] != '\\') {
      value = source[start + 1];
    } else {
      if (start + 2 >= length)
        READER_ERROR_ID(MON_DIAG_INCOMPLETE_ELISP_ESCAPE, lex->line,
                        lex->column, "incomplete Elisp character escape");
      unsigned char escape = source[start + 2];
      consumed = 3;
      switch (escape) {
      case 'n':
        value = '\n';
        break;
      case 't':
        value = '\t';
        break;
      case 'r':
        value = '\r';
        break;
      case 'b':
        value = '\b';
        break;
      case 'f':
        value = '\f';
        break;
      case 'v':
        value = '\v';
        break;
      case 'e':
        value = 27;
        break;
      case 's':
        value = ' ';
        break;
      case '\\':
        value = '\\';
        break;
      case '?':
        value = '?';
        break;
      case '\'':
        value = '\'';
        break;
      case '^':
        if (start + 3 >= length)
          READER_ERROR_ID(MON_DIAG_INCOMPLETE_ELISP_ESCAPE, lex->line,
                          lex->column,
                          "incomplete Elisp control character escape");
        value = (unsigned int)control_caret_value(source[start + 3]);
        if ((int)value < 0)
          READER_ERROR_ID(MON_DIAG_INVALID_ELISP_CONTROL_ESCAPE, lex->line,
                          lex->column,
                          "invalid Elisp control character escape");
        consumed = 4;
        break;
      case 'C':
        if (start + 4 >= length || source[start + 3] != '-')
          READER_ERROR_ID(MON_DIAG_MALFORMED_ELISP_CONTROL_ESCAPE, lex->line,
                          lex->column, "Elisp control escape must use ?\\C-x");
        {
          int control = control_caret_value(source[start + 4]);
          if (control < 0)
            READER_ERROR_ID(MON_DIAG_INVALID_ELISP_CONTROL_ESCAPE, lex->line,
                            lex->column,
                            "invalid Elisp control character escape");
          value = (unsigned int)control;
        }
        consumed = 5;
        break;
      case 'x': {
        size_t at = start + 3;
        unsigned int parsed = 0;
        size_t digits = 0;
        while (at < length && is_hex_digit((char)source[at])) {
          parsed = (parsed << 4) | (unsigned int)hex_value((char)source[at]);
          at++;
          digits++;
          if (parsed > 255)
            READER_ERROR_ID(MON_DIAG_ELISP_CHARACTER_CODE_TOO_LARGE, lex->line,
                            lex->column,
                            "Elisp character code exceeds Monad's byte Char");
        }
        if (digits == 0)
          READER_ERROR_ID(MON_DIAG_EMPTY_HEX_CHARACTER_ESCAPE, lex->line,
                          lex->column,
                          "Elisp hex character escape requires digits");
        if (at < length && source[at] == ';')
          at++;
        consumed = at - start;
        value = parsed;
        break;
      }
      default:
        if (escape >= '0' && escape <= '7') {
          size_t at = start + 2;
          unsigned int parsed = 0;
          size_t digits = 0;
          while (at < length && digits < 3 && source[at] >= '0' &&
                 source[at] <= '7') {
            parsed = (parsed << 3) | (unsigned int)(source[at] - '0');
            at++;
            digits++;
          }
          if (parsed > 255)
            READER_ERROR_ID(MON_DIAG_ELISP_CHARACTER_CODE_TOO_LARGE, lex->line,
                            lex->column,
                            "Elisp character code exceeds Monad's byte Char");
          consumed = at - start;
          value = parsed;
        } else {
          value = escape;
        }
        break;
      }
    }

    for (size_t i = 0; i < consumed; i++)
      advance(lex);
    tok.value = malloc(2);
    if (!tok.value)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, tok.line, tok.column,
                      "out of memory while reading Elisp character literal");
    tok.value[0] = (char)value;
    tok.value[1] = '\0';
    tok.type = TOK_CHAR;
    return tok;
  }

  ///// Character literal or quote

  if (c == '\'') {
    size_t src_len = strlen(lex->source);
    size_t lit_pos = lex->pos + 1;
    unsigned char ch = 0;
    size_t close_pos = 0;
    bool is_char_literal = false;

    if (lit_pos < src_len) {
      unsigned char next = (unsigned char)lex->source[lit_pos];

      if (next == '\\') {
        size_t esc_pos = lit_pos + 1;
        if (esc_pos < src_len && lex->source[esc_pos] == 'x') {
          if (esc_pos + 3 < src_len && is_hex_digit(lex->source[esc_pos + 1]) &&
              is_hex_digit(lex->source[esc_pos + 2]) &&
              lex->source[esc_pos + 3] == '\'') {
            ch = (unsigned char)((hex_value(lex->source[esc_pos + 1]) << 4) |
                                 hex_value(lex->source[esc_pos + 2]));
            close_pos = esc_pos + 3;
            is_char_literal = true;
          } else {
            READER_ERROR_ID(MON_DIAG_INVALID_HEX_CHARACTER_LITERAL, lex->line,
                            lex->column, "invalid hex character literal");
          }
        } else if (esc_pos + 1 < src_len && lex->source[esc_pos + 1] == '\'') {
          ch = (unsigned char)lex->source[esc_pos];
          switch (ch) {
          case 'n':
            ch = '\n';
            break;
          case 't':
            ch = '\t';
            break;
          case 'r':
            ch = '\r';
            break;
          case 'v':
            ch = '\v';
            break;
          case 'f':
            ch = '\f';
            break;
          case '\\':
            ch = '\\';
            break;
          case '\'':
            ch = '\'';
            break;
          case '0':
            ch = '\0';
            break;
          default:
            break;
          }
          close_pos = esc_pos + 1;
          is_char_literal = true;
        } else {
          READER_ERROR_ID(MON_DIAG_INVALID_CHARACTER_ESCAPE, lex->line,
                          lex->column, "invalid character escape");
        }
      } else if (next == '^' && lit_pos + 2 < src_len &&
                 lex->source[lit_pos + 2] == '\'') {
        int cv = control_caret_value((unsigned char)lex->source[lit_pos + 1]);
        if (cv < 0) {
          READER_ERROR_ID(MON_DIAG_INVALID_CARET_CONTROL_LITERAL, lex->line,
                          lex->column,
                          "invalid caret control character literal");
        }
        ch = (unsigned char)cv;
        close_pos = lit_pos + 2;
        is_char_literal = true;
      } else if (next == '^' && lit_pos + 2 < src_len &&
                 lex->source[lit_pos + 2] == '\'') {
        int cv = control_caret_value((unsigned char)lex->source[lit_pos + 1]);
        if (cv < 0) {
          READER_ERROR_ID(MON_DIAG_INVALID_CARET_CONTROL_LITERAL, lex->line,
                          lex->column,
                          "invalid caret control character literal");
        }
        ch = (unsigned char)cv;
        close_pos = lit_pos + 2;
        is_char_literal = true;
      } else if (next != '\'' && next != '\0' && next != '\n' && next != '\r' &&
                 lit_pos + 1 < src_len && lex->source[lit_pos + 1] == '\'') {
        ch = next;
        close_pos = lit_pos + 1;
        is_char_literal = true;
      }
    }

    if (is_char_literal) {
      while (lex->pos <= close_pos)
        advance(lex);
      tok.value = malloc(2);
      tok.value[0] = (char)ch;
      tok.value[1] = '\0';
      tok.type = TOK_CHAR;
      return tok;
    }

    advance(lex);
    tok.type = TOK_QUOTE;
    return tok;
  }

  // String
  if (c == '"') {
    int string_line = lex->line;
    int string_column = lex->column;
    advance(lex);
    size_t start = lex->pos;
    while (peek(lex) != '"' && peek(lex) != '\0') {
      if (peek(lex) == '\\')
        advance(lex);
      advance(lex);
    }
    if (peek(lex) == '\0') {
      READER_ERROR_ID(
          MON_DIAG_UNTERMINATED_STRING_LITERAL, string_line, string_column,
          "unterminated string literal\n"
          "  - Hint: close the string with a double quote before the end of "
          "the file");
    }
    tok.value = decode_string_literal(lex->source + start, lex->pos - start);
    advance(lex);
    tok.type = TOK_STRING;
    return tok;
  }

  // Hex / Binary / Octal
  if (c == '0' && (peek_ahead(lex, 1) == 'x' || peek_ahead(lex, 1) == 'X')) {
    size_t start = lex->pos;
    advance(lex);
    advance(lex);
    while (is_hex_digit(peek(lex)))
      advance(lex);
    tok.value = my_strndup(lex->source + start, lex->pos - start);
    tok.type = TOK_NUMBER;
    return tok;
  }
  if (c == '0' && (peek_ahead(lex, 1) == 'b' || peek_ahead(lex, 1) == 'B')) {
    size_t start = lex->pos;
    advance(lex);
    advance(lex);
    while (peek(lex) == '0' || peek(lex) == '1')
      advance(lex);
    tok.value = my_strndup(lex->source + start, lex->pos - start);
    tok.type = TOK_NUMBER;
    return tok;
  }
  if (c == '0' && (peek_ahead(lex, 1) == 'o' || peek_ahead(lex, 1) == 'O')) {
    size_t start = lex->pos;
    advance(lex);
    advance(lex);
    while (peek(lex) >= '0' && peek(lex) <= '7')
      advance(lex);
    tok.value = my_strndup(lex->source + start, lex->pos - start);
    tok.type = TOK_NUMBER;
    return tok;
  }

  // Negative number  (but not standalone '-' which is a symbol)
  if (c == '-' && is_digit(peek_ahead(lex, 1))) {
    size_t start = lex->pos;
    advance(lex);
    while (is_digit(peek(lex)) || peek(lex) == '_' ||
           (peek(lex) == '.' && peek_ahead(lex, 1) != '.'))
      advance(lex);
    if (peek(lex) == 'e' &&
        (is_digit(peek_ahead(lex, 1)) || peek_ahead(lex, 1) == '+' ||
         peek_ahead(lex, 1) == '-')) {
      advance(lex); // consume 'e'
      if (peek(lex) == '+' || peek(lex) == '-')
        advance(lex);
      while (is_digit(peek(lex)) || peek(lex) == '_')
        advance(lex);
    }
    /* Percentage sugar: -33% -> -33/100 */
    if (peek(lex) == '%') {
      advance(lex); // consume '%'
      char *raw = my_strndup(lex->source + start, lex->pos - 1 - start);
      char *clean = strip_underscores(raw, strlen(raw));
      free(raw);
      char buf[128];
      snprintf(buf, sizeof(buf), "%s/100", clean);
      free(clean);
      tok.value = my_strdup(buf);
      tok.type = TOK_NUMBER;
      return tok;
    }
    char *raw = my_strndup(lex->source + start, lex->pos - start);
    tok.value = strip_underscores(raw, strlen(raw));
    free(raw);
    tok.type = TOK_NUMBER;
    return tok;
  }

  // .. range operator, must be checked before '.' in numbers
  if (c == '.' && peek_ahead(lex, 1) == '.') {
    advance(lex);
    advance(lex);
    tok.type = TOK_DOTDOT;
    tok.value = my_strdup("..");
    return tok;
  }

  // Standalone . for rest params and plain doc punctuation.
  if (c == '.' && (peek_ahead(lex, 1) == ' ' || peek_ahead(lex, 1) == '\t' ||
                   peek_ahead(lex, 1) == '\n' || peek_ahead(lex, 1) == '\r' ||
                   peek_ahead(lex, 1) == '\0' || peek_ahead(lex, 1) == ')' ||
                   peek_ahead(lex, 1) == ']' || peek_ahead(lex, 1) == '}')) {
    advance(lex);
    tok.type = TOK_SYMBOL;
    tok.value = my_strdup(".");
    return tok;
  }

  // Postfix dot access: .fieldname (after a closing paren or bracket)
  if (c == '.') {
    char after = peek_ahead(lex, 1);
    if ((after >= 'a' && after <= 'z') || (after >= 'A' && after <= 'Z') ||
        after == '_') {
      advance(lex); // consume '.'
      size_t start = lex->pos;
      while (true) {
        char nc = peek(lex);
        if (nc == '\0' || nc == '.')
          break;
        if (is_symbol_char(nc)) {
          advance(lex);
        } else
          break;
      }
      tok.type = TOK_DOT;
      tok.value = my_strndup(lex->source + start, lex->pos - start);
      return tok;
    }
  }

  // Decimal number  (also handles NrDIGITS radix literals and _ grouping)
  if (is_digit(c)) {
    size_t start = lex->pos;
    while (is_digit(peek(lex)) || peek(lex) == '_')
      advance(lex);

    /* Radix literal: <base>r<digits>  e.g. 16rFF  2r1010  8r77 */
    if (peek(lex) == 'r') {
      /* extract base string, strip underscores */
      char *base_raw = my_strndup(lex->source + start, lex->pos - start);
      char *base_clean = strip_underscores(base_raw, strlen(base_raw));
      free(base_raw);
      int radix = atoi(base_clean);
      free(base_clean);
      if (radix < 2 || radix > 36)
        READER_ERROR_ID(MON_DIAG_NUMERIC_RADIX_OUT_OF_RANGE, lex->line,
                        lex->column, "radix %d out of range (must be 2–36)",
                        radix);
      advance(lex); /* consume 'r' */
      size_t digit_start = lex->pos;
      while (is_hex_digit(peek(lex)) || peek(lex) == '_')
        advance(lex);
      if (lex->pos == digit_start)
        READER_ERROR_ID(MON_DIAG_MISSING_RADIX_DIGITS, lex->line, lex->column,
                        "expected digits after radix prefix '%dr'", radix);
      char *digits_raw =
          my_strndup(lex->source + digit_start, lex->pos - digit_start);
      char *digits = strip_underscores(digits_raw, strlen(digits_raw));
      free(digits_raw);
      /* convert to decimal string for the rest of the pipeline */
      uint64_t val = strtoull(digits, NULL, radix);
      free(digits);
      char buf[32];
      snprintf(buf, sizeof(buf), "%llu", (unsigned long long)val);
      /* store original notation as literal_str via tok.value;
       * parse_number_str will see a plain decimal and work correctly.
       * We embed the original as a comment prefix so set_raw_int works. */
      tok.value = my_strdup(buf);
      tok.type = TOK_NUMBER;
      return tok;
    }

    /* Floating point / ratio / plain integer */
    if (peek(lex) == '.' && peek_ahead(lex, 1) != '.') {
      advance(lex); /* consume '.' */
      while (is_digit(peek(lex)) || peek(lex) == '_')
        advance(lex);

      /* Periodic decimal sugar: A.B(C) -> ratio at compile time
       * Formula: numerator   = ABC - AB  (digits without dot, minus
       * non-repeating part) denominator = 999...000  (len(C) nines, len(B)
       * zeros) Examples: 0.(3) -> 1/3,  1.08(3) -> 13/120,  0.(142857) -> 1/7
       */
      if (peek(lex) == '(') {
        /* Extract the digits we have so far (the A.B part) */
        char *raw_so_far = my_strndup(lex->source + start, lex->pos - start);
        char *clean_so_far = strip_underscores(raw_so_far, strlen(raw_so_far));
        free(raw_so_far);

        /* Find the dot to split A and B */
        char *dot_pos = strchr(clean_so_far, '.');
        char *int_part_str; /* A */
        char *dec_part_str; /* B (non-repeating decimal digits) */
        if (dot_pos) {
          int_part_str = my_strndup(clean_so_far, dot_pos - clean_so_far);
          dec_part_str = my_strdup(dot_pos + 1);
        } else {
          int_part_str = my_strdup(clean_so_far);
          dec_part_str = my_strdup("");
        }
        free(clean_so_far);

        advance(lex); /* consume '(' */

        /* Collect repeating block digits until ')' */
        size_t rep_start = lex->pos;
        while (is_digit(peek(lex)) || peek(lex) == '_')
          advance(lex);
        if (peek(lex) != ')') {
          free(int_part_str);
          free(dec_part_str);
          READER_ERROR_ID(
              MON_DIAG_PERIODIC_DECIMAL_MISSING_CLOSE, lex->line, lex->column,
              "Expected ')' to close periodic decimal repeating block");
        }
        char *rep_raw =
            my_strndup(lex->source + rep_start, lex->pos - rep_start);
        char *rep_str = strip_underscores(rep_raw, strlen(rep_raw));
        free(rep_raw);
        advance(lex); /* consume ')' */

        if (rep_str[0] == '\0') {
          free(int_part_str);
          free(dec_part_str);
          free(rep_str);
          READER_ERROR_ID(MON_DIAG_EMPTY_PERIODIC_DECIMAL_REPEAT, lex->line,
                          lex->column,
                          "Periodic decimal repeating block cannot be empty");
        }

        /* Build AB string (integer digits + non-repeating decimals, no dot) */
        char ab_str[256];
        snprintf(ab_str, sizeof(ab_str), "%s%s", int_part_str, dec_part_str);

        /* Build ABC string (AB + repeating block) */
        char abc_str[512];
        snprintf(abc_str, sizeof(abc_str), "%s%s", ab_str, rep_str);

        long long ab = atoll(ab_str);
        long long abc = atoll(abc_str);

        int len_b = (int)strlen(dec_part_str);
        int len_c = (int)strlen(rep_str);

        free(int_part_str);
        free(dec_part_str);
        free(rep_str);

        /* denominator = 10^len_b * (10^len_c - 1)
         * = len_c nines followed by len_b zeros              */
        long long nines = 0;
        for (int _i = 0; _i < len_c; _i++)
          nines = nines * 10 + 9;
        long long zeros = 1;
        for (int _i = 0; _i < len_b; _i++)
          zeros *= 10;

        long long numerator = abc - ab;
        long long denominator = nines * zeros;

        /* Build ratio string for the normal ratio parser path below */
        char ratio_buf[128];
        snprintf(ratio_buf, sizeof(ratio_buf), "%lld/%lld", numerator,
                 denominator);
        tok.value = my_strdup(ratio_buf);
        tok.type = TOK_NUMBER;
        return tok;
      }
    }
    if (peek(lex) == '/') {
      advance(lex); /* consume '/' */
      if (!is_digit(peek(lex))) {
        READER_ERROR_ID(MON_DIAG_RATIO_MISSING_DENOMINATOR, lex->line,
                        lex->column, "Invalid ratio: missing denominator");
      }
      while (is_digit(peek(lex)) || peek(lex) == '_')
        advance(lex);
    } else if (peek(lex) == 'e' &&
               (is_digit(peek_ahead(lex, 1)) || peek_ahead(lex, 1) == '+' ||
                peek_ahead(lex, 1) == '-')) {
      advance(lex); /* consume 'e' */
      if (peek(lex) == '+' || peek(lex) == '-')
        advance(lex);
      while (is_digit(peek(lex)) || peek(lex) == '_')
        advance(lex);
    }
    /* Percentage sugar: 33% -> 33/100, 12.5% -> 125/1000 */
    if (peek(lex) == '%') {
      advance(lex); // consume '%'
      char *raw = my_strndup(lex->source + start, lex->pos - 1 - start);
      char *clean = strip_underscores(raw, strlen(raw));
      free(raw);
      /* If it contains a decimal point, convert to integer ratio.
       * e.g. 12.5% -> 125/1000, 0.5% -> 5/1000               */
      char *dot = strchr(clean, '.');
      if (dot) {
        int decimal_places = (int)strlen(dot + 1);
        /* Build denominator: 100 * 10^decimal_places         */
        long long denom = 100;
        for (int _i = 0; _i < decimal_places; _i++)
          denom *= 10;
        /* Build numerator: digits without the dot            */
        char nodot[128];
        size_t pre = dot - clean;
        memcpy(nodot, clean, pre);
        strcpy(nodot + pre, dot + 1);
        long long numer = atoll(nodot);
        char buf[128];
        snprintf(buf, sizeof(buf), "%lld/%lld", numer, denom);
        free(clean);
        tok.value = my_strdup(buf);
      } else {
        char buf[128];
        snprintf(buf, sizeof(buf), "%s/100", clean);
        free(clean);
        tok.value = my_strdup(buf);
      }
      tok.type = TOK_NUMBER;
      return tok;
    }
    char *raw = my_strndup(lex->source + start, lex->pos - start);
    tok.value = strip_underscores(raw, strlen(raw));
    free(raw);
    tok.type = TOK_NUMBER;
    return tok;
  }

  // && — surface alias for Core's short-circuit `and`. Keep single &
  // available for address-of and bitwise-and handling below.
  if (c == '&' && peek_ahead(lex, 1) == '&') {
    advance(lex);
    advance(lex);
    tok.type = TOK_SYMBOL;
    tok.value = my_strdup("and");
    return tok;
  }

  // & prefix — address-of reader macro
  if (c == '&') {
    advance(lex);
    tok.type = TOK_SYMBOL;
    tok.value = my_strdup("&");
    return tok;
  }

  // λ (or ASCII \) — pure lambda calculus literal.
  // Syntax: λx.body / λx -> body, with identical parsing thereafter.
  bool unicode_lambda = (unsigned char)c == 0xCE &&
                        (unsigned char)lex->source[lex->pos + 1] == 0xBB;
  if (c == '\\' || (unicode_lambda && !reader_lambda_is_pattern_name(lex))) {
    bool ascii_lambda = c == '\\';
    advance(lex);
    if (!ascii_lambda)
      advance(lex); // consume λ's second UTF-8 byte

    skip_whitespace(lex);

    if (!is_symbol_start((unsigned char)peek(lex))) {
      READER_ERROR_ID(MON_DIAG_LAMBDA_PARAMETER_NAME_REQUIRED, lex->line,
                      lex->column, "expected parameter name after λ");
    }

    // Collect up to 32 space-separated param names
    char *param_names[32];
    int param_count = 0;
    while (param_count < 32) {
      size_t start = lex->pos;
      while (peek(lex) != '.' && peek(lex) != ' ' && peek(lex) != '\t' &&
             peek(lex) != '\n' && peek(lex) != '\0' &&
             !(peek(lex) == '-' && lex->source[lex->pos + 1] == '>') &&
             !reader_is_unicode_arrow_at(lex->source + lex->pos) &&
             is_symbol_char((unsigned char)peek(lex)))
        advance(lex);
      param_names[param_count] =
          my_strndup(lex->source + start, lex->pos - start);
      param_count++;

      skip_whitespace(lex);

      /* Typed abstraction sugar: λx : T. body. Keep the annotation in
       * the token payload; parse_expr_base installs it on ASTParam. */
      if (peek(lex) == ':') {
        advance(lex);
        skip_whitespace(lex);
        size_t type_start = lex->pos;
        while (peek(lex) != '.' && peek(lex) != ' ' && peek(lex) != '\t' &&
               peek(lex) != '\n' && peek(lex) != '\0' &&
               !(peek(lex) == '-' && lex->source[lex->pos + 1] == '>') &&
               !reader_is_unicode_arrow_at(lex->source + lex->pos) &&
               is_symbol_char((unsigned char)peek(lex)))
          advance(lex);
        if (lex->pos == type_start) {
          for (int i = 0; i < param_count; i++)
            free(param_names[i]);
          READER_ERROR_ID(MON_DIAG_LAMBDA_PARAMETER_TYPE_REQUIRED, lex->line,
                          lex->column,
                          "expected type after ':' in λ parameter");
        }
        char *type_name =
            my_strndup(lex->source + type_start, lex->pos - type_start);
        size_t combined_len =
            strlen(param_names[param_count - 1]) + strlen(type_name) + 2;
        char *combined = malloc(combined_len);
        snprintf(combined, combined_len, "%s:%s", param_names[param_count - 1],
                 type_name);
        free(param_names[param_count - 1]);
        free(type_name);
        param_names[param_count - 1] = combined;
        skip_whitespace(lex);
        if (peek(lex) != '.' &&
            !(peek(lex) == '-' && lex->source[lex->pos + 1] == '>') &&
            !reader_is_unicode_arrow_at(lex->source + lex->pos)) {
          for (int i = 0; i < param_count; i++)
            free(param_names[i]);
          READER_ERROR_ID(MON_DIAG_LAMBDA_PARAMETER_DOT_REQUIRED, lex->line,
                          lex->column, "expected '.' after typed λ parameter");
        }
        break;
      }

      // Skip wisp #line directives that may appear between λ params
      while (peek(lex) == '(' &&
             strncmp(lex->source + lex->pos, "(#line", 6) == 0) {
        while (peek(lex) != ')' && peek(lex) != '\0')
          advance(lex);
        if (peek(lex) == ')')
          advance(lex);
        skip_whitespace(lex);
      }

      // Also skip line comments between lambda parameters.
      while (line_comment_marker_len_at(lex->source + lex->pos) > 0) {
        skip_line_comment(lex);
        skip_whitespace(lex);
        while (peek(lex) == '(' &&
               strncmp(lex->source + lex->pos, "(#line", 6) == 0) {
          while (peek(lex) != ')' && peek(lex) != '\0')
            advance(lex);
          if (peek(lex) == ')')
            advance(lex);
          skip_whitespace(lex);
        }
      }

      if (peek(lex) == '.' ||
          (peek(lex) == '-' && lex->source[lex->pos + 1] == '>') ||
          reader_is_unicode_arrow_at(lex->source + lex->pos))
        break;

      if (!is_symbol_start((unsigned char)peek(lex))) {
        for (int i = 0; i < param_count; i++)
          free(param_names[i]);
        READER_ERROR_ID(
            MON_DIAG_LAMBDA_PARAMETER_SEPARATOR_REQUIRED, lex->line,
            lex->column,
            "expected '.', '->', or another parameter after λ parameter name");
      }
    }
    if (peek(lex) == '.') {
      advance(lex);
    } else if (peek(lex) == '-' && lex->source[lex->pos + 1] == '>') {
      advance(lex);
      advance(lex);
    } else if (reader_is_unicode_arrow_at(lex->source + lex->pos)) {
      advance(lex);
      advance(lex);
      advance(lex);
    } else {
      for (int i = 0; i < param_count; i++)
        free(param_names[i]);
      READER_ERROR_ID(MON_DIAG_LAMBDA_PARAMETER_DOT_REQUIRED, lex->line,
                      lex->column, "expected '.' or '->' after λ parameters");
    }

    // Join param names with space separator
    size_t total = 0;
    for (int i = 0; i < param_count; i++)
      total += strlen(param_names[i]) + 1;
    char *joined = malloc(total ? total : 1);
    joined[0] = '\0';
    for (int i = 0; i < param_count; i++) {
      if (i > 0)
        strcat(joined, " ");
      strcat(joined, param_names[i]);
      free(param_names[i]);
    }

    tok.type = (TokenType)TOK_LAMBDA_LIT;
    tok.value = joined;
    return tok;
  }

  // Corner-bracket quasiquote sugar
  // U+231C  ⌜  E2 8C 9C  -> TOK_QUASI_OPEN
  // U+231D  ⌝  E2 8C 9D  -> TOK_QUASI_CLOSE
  // U+231E  ⌞  E2 8C 9E  -> TOK_UNQUOTE_OPEN
  // U+231F  ⌟  E2 8C 9F  -> TOK_UNQUOTE_CLOSE
  if ((unsigned char)c == 0xE2 &&
      (unsigned char)lex->source[lex->pos + 1] == 0x8C) {
    unsigned char third = (unsigned char)lex->source[lex->pos + 2];
    if (third == 0x9C || third == 0x9D || third == 0x9E || third == 0x9F) {
      advance(lex);
      advance(lex);
      advance(lex);
      if (third == 0x9C)
        tok.type = TOK_QUASI_OPEN;
      else if (third == 0x9D)
        tok.type = TOK_QUASI_CLOSE;
      else if (third == 0x9E)
        tok.type = TOK_UNQUOTE_OPEN;
      else
        tok.type = TOK_UNQUOTE_CLOSE;
      return tok;
    }
  }

  // Path literal  — /abs/path  ~/home/path  ./rel  ../parent/path
  // Detected before the symbol branch so the lexer consumes the full path.
  // Rules:
  //   /X    — absolute path: '/' followed by letter, digit, '_', or '.'
  //   ~/    — home-relative path
  //   ./    — current-directory-relative path
  //   ../   — parent-directory-relative path
  // We do NOT treat bare '/' as a path (it's the division operator).
  {
    bool is_path = false;
    if (c == '/' && (is_digit((unsigned char)peek_ahead(lex, 1)) ||
                     ((unsigned char)peek_ahead(lex, 1) >= 'a' &&
                      (unsigned char)peek_ahead(lex, 1) <= 'z') ||
                     ((unsigned char)peek_ahead(lex, 1) >= 'A' &&
                      (unsigned char)peek_ahead(lex, 1) <= 'Z') ||
                     peek_ahead(lex, 1) == '_' || peek_ahead(lex, 1) == '.')) {
      is_path = true;
    }
    if (c == '~' && peek_ahead(lex, 1) == '/') {
      is_path = true;
    }
    if (c == '.' && peek_ahead(lex, 1) == '/') {
      is_path = true;
    }
    if (c == '.' && peek_ahead(lex, 1) == '.' && peek_ahead(lex, 2) == '/') {
      is_path = true;
    }
    if (is_path) {
      size_t start = lex->pos;
      // Consume all valid path characters:
      // alpha, digit, '/', '.', '-', '_', '~', '+', '@', '%', '=', ':'
      while (true) {
        char nc = peek(lex);
        if (nc == '\0' || nc == ' ' || nc == '\t' || nc == '\n' || nc == '\r' ||
            nc == ')' || nc == '(' || nc == ']' || nc == '[' || nc == '}' ||
            nc == '{' || nc == '"' || nc == ';')
          break;
        // Allow only path-legal characters
        if ((nc >= 'a' && nc <= 'z') || (nc >= 'A' && nc <= 'Z') ||
            (nc >= '0' && nc <= '9') || nc == '/' || nc == '.' || nc == '-' ||
            nc == '_' || nc == '~' || nc == '+' || nc == '@' || nc == '%' ||
            nc == '=' || nc == ':') {
          advance(lex);
        } else {
          break;
        }
      }
      tok.value = my_strndup(lex->source + start, lex->pos - start);
      tok.type = TOK_PATH;
      return tok;
    }
  }

  /* A cons delimiter is punctuation even without surrounding whitespace.
   * Keep the two existing multi-character pipe operators intact. */
  if (c == '|' && peek_ahead(lex, 1) != '|' && peek_ahead(lex, 1) != '>') {
    advance(lex);
    tok.type = TOK_SYMBOL;
    tok.value = my_strdup("|");
    return tok;
  }

  // Symbol  (letters, operator chars, digits mid-token, and '.' mid-token)
  if (is_symbol_start((unsigned char)c)) {
    size_t start = lex->pos;
    bool operator_symbol = reader_symbol_starts_operator(lex->source + start);
    advance(lex); // consume the first character

    /* If it's a multi-byte char, consume the remaining bytes of this
       codepoint, then fall through to the main loop so ASCII
       continuations (e.g., π/2) are part of the same symbol.  The main
       loop stops at the next multi-byte char (e.g., ² after x), so
       superscript handling is preserved. */
    if ((unsigned char)c > 127) {
      if (((unsigned char)c & 0xE0) == 0xC0) {
        advance(lex);
      } else if (((unsigned char)c & 0xF0) == 0xE0) {
        advance(lex);
        advance(lex);
      } else if (((unsigned char)c & 0xF8) == 0xF0) {
        advance(lex);
        advance(lex);
        advance(lex);
      }
    }

    /* Continue consuming symbol characters.  For '.', only consume it
       when it is followed by a letter/digit (module-access dot), not
       when it might be trailing punctuation. */
    while (true) {
      char nc = peek(lex);
      if (nc == '\0')
        break;
      if (nc == '|' && c != '|') {
        /* A pipe normally terminates a symbol because it is the list-spine
         * separator. Preserve it inside underscore-delimited mixfix names
         * such as `_|_`; a list pattern like `[x|xs]` reaches this branch
         * with a non-underscore token start and still splits at the pipe. */
        if (lex->source[start] != '_' || peek_ahead(lex, 1) != '_')
          break;
        advance(lex);
        continue;
      }

      /* Unicode subscript digits are identifier continuations: Set₀ and
       * Set₁ must remain single names. Other multibyte characters continue
       * to be lexed as standalone symbols (like superscripts). */
      if ((unsigned char)nc > 127) {
        /* Underscore-delimited mixfix names are a single identifier,
         * including their Unicode operator spelling (`_≡ᵇ_`, `_⊔_`).
         * Ordinary adjacent superscripts retain their reader-macro path. */
        if (c == '_') {
          advance(lex);
          continue;
        }
        size_t modifier_bytes = 0;
        if (reader_is_unicode_operator_modifier(lex->source + lex->pos,
                                                &modifier_bytes) &&
            (operator_symbol ||
             !reader_is_unicode_superscript_digit(lex->source + lex->pos))) {
          for (size_t i = 0; i < modifier_bytes; i++)
            advance(lex);
          continue;
        }
        if (reader_is_subscript_digit(lex->source + lex->pos)) {
          advance(lex);
          advance(lex);
          advance(lex);
          continue;
        }
        size_t predicate_bytes = 0;
        if (!operator_symbol && reader_unicode_predicate_identifier_suffix(
                                    lex->source + lex->pos, &predicate_bytes)) {
          for (size_t i = 0; i < predicate_bytes; i++)
            advance(lex);
          continue;
        }
        size_t identifier_bytes = 0;
        if (reader_unicode_identifier_continuation(lex->source + lex->pos,
                                                   &identifier_bytes)) {
          for (size_t i = 0; i < identifier_bytes; i++)
            advance(lex);
          continue;
        }
        break;
      }

      if (nc == '.') {
        if (is_symbol_dot_continuation(lex)) {
          advance(lex);
          continue;
        }
        break;
      }

      if (is_symbol_char(nc)) {
        advance(lex);
      } else {
        break;
      }
    }

    tok.value = my_strndup(lex->source + start, lex->pos - start);
    tok.type = TOK_SYMBOL;
    return tok;
  }

  READER_ERROR_ID(MON_DIAG_UNEXPECTED_SOURCE_CHARACTER, lex->line, lex->column,
                  "unexpected character '%c'", c);
}

/// Parser

static void parser_init(Parser *p, Lexer *lex) {
  p->lexer = lex;
  p->current = lexer_next_token(lex);
}

static bool parser_current_is_line_directive(Parser *p) {
  if (!p || p->current.type != TOK_LPAREN)
    return false;

  Lexer peek = *p->lexer;
  Token tok = lexer_next_token(&peek);
  bool result =
      tok.type == TOK_SYMBOL && tok.value && strcmp(tok.value, "#line") == 0;

  free(tok.value);
  return result;
}

static void parser_skip_line_directive(Parser *p) {
  if (!p || p->current.type != TOK_LPAREN)
    return;

  int depth = 1;
  p->current = lexer_next_token(p->lexer);

  while (depth > 0 && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_LPAREN)
      depth++;
    else if (p->current.type == TOK_RPAREN)
      depth--;

    p->current = lexer_next_token(p->lexer);
  }
}

static bool parser_layout_current_is_boundary(Parser *p) {
  if (!p)
    return true;

  while (parser_current_is_line_directive(p))
    parser_skip_line_directive(p);

  if (p->current.type == TOK_EOF || p->current.type == TOK_RPAREN ||
      p->current.type == TOK_KEYWORD)
    return true;

  if (p->current.type == TOK_SYMBOL && p->current.value &&
      strcmp(p->current.value, "where") == 0)
    return true;

  /* A bracket starts a field declaration even when its separator is
   * malformed.  Treat it as a boundary so the layout parser can issue the
   * precise field diagnostic instead of skipping the whole bracket as
   * documentation. */
  if (p->current.type == TOK_LBRACKET)
    return true;

  return false;
}

static void parser_skip_layout_item(Parser *p) {
  if (!p || p->current.type == TOK_EOF)
    return;

  if (parser_current_is_line_directive(p)) {
    parser_skip_line_directive(p);
    return;
  }

  if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
      p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE) {
    int depth = 1;
    p->current = lexer_next_token(p->lexer);

    while (depth > 0 && p->current.type != TOK_EOF) {
      if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
          p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE) {
        depth++;
      } else if (p->current.type == TOK_RPAREN ||
                 p->current.type == TOK_RBRACKET ||
                 p->current.type == TOK_RBRACE) {
        depth--;
      }

      p->current = lexer_next_token(p->lexer);
    }

    return;
  }

  p->current = lexer_next_token(p->lexer);
}

static void parser_skip_layout_until_boundary(Parser *p) {
  while (!parser_layout_current_is_boundary(p))
    parser_skip_layout_item(p);
}

static const char *parser_layout_doc_token_fragment(Token *tok) {
  if (!tok)
    return NULL;
  if (tok->value)
    return tok->value;

  switch (tok->type) {
  case TOK_ARROW:
    return "->";
  case TOK_LPAREN:
    return "(";
  case TOK_RPAREN:
    return ")";
  case TOK_LBRACKET:
    return "[";
  case TOK_RBRACKET:
    return "]";
  case TOK_LBRACE:
    return "{";
  case TOK_RBRACE:
    return "}";
  case TOK_COLON:
    return ":";
  case TOK_PIPE:
    return "|";
  case TOK_DOTDOT:
    return "..";
  default:
    return NULL;
  }
}

static void parser_layout_doc_append(char *buf, size_t size, const char *frag) {
  if (!buf || size == 0 || !frag || !frag[0])
    return;

  size_t cur_len = strlen(buf);
  size_t frag_len = strlen(frag);
  bool is_punct =
      frag_len == 1 &&
      (frag[0] == '.' || frag[0] == ',' || frag[0] == ';' || frag[0] == ':' ||
       frag[0] == ')' || frag[0] == ']' || frag[0] == '}');
  bool prev_open =
      cur_len > 0 && (buf[cur_len - 1] == '(' || buf[cur_len - 1] == '[' ||
                      buf[cur_len - 1] == '{');

  if (cur_len > 0 && !is_punct && !prev_open) {
    if (cur_len + 1 >= size)
      return;
    buf[cur_len++] = ' ';
    buf[cur_len] = '\0';
  }

  if (cur_len + frag_len < size)
    memcpy(buf + cur_len, frag, frag_len + 1);
}

static char *parser_collect_layout_docstring(Parser *p) {
  char buf[2048];
  buf[0] = '\0';

  while (!parser_layout_current_is_boundary(p)) {
    if (parser_current_is_line_directive(p)) {
      parser_skip_line_directive(p);
      continue;
    }

    const char *frag = parser_layout_doc_token_fragment(&p->current);
    parser_layout_doc_append(buf, sizeof(buf), frag);
    parser_skip_layout_item(p);
  }

  return buf[0] ? my_strdup(buf) : NULL;
}

static const char *type_token_fragment(const Token *tok) {
  if (!tok)
    return NULL;
  if (tok->value)
    return tok->value;
  switch (tok->type) {
  case TOK_ARROW:
    return "->";
  case TOK_LPAREN:
    return "(";
  case TOK_RPAREN:
    return ")";
  case TOK_LBRACKET:
    return "[";
  case TOK_RBRACKET:
    return "]";
  case TOK_LBRACE:
    return "{";
  case TOK_RBRACE:
    return "}";
  case TOK_COLON:
    return ":";
  default:
    return NULL;
  }
}

static void type_buf_append(char *buf, size_t size, const char *frag) {
  if (!buf || size == 0 || !frag || !*frag)
    return;
  size_t cur_len = strlen(buf);
  size_t frag_len = strlen(frag);
  bool is_close = (frag[0] == ')' || frag[0] == ']' || frag[0] == '}');
  bool prev_open =
      cur_len > 0 && (buf[cur_len - 1] == '(' || buf[cur_len - 1] == '[' ||
                      buf[cur_len - 1] == '{');
  if (cur_len > 0 && !is_close && !prev_open) {
    if (cur_len + 1 >= size)
      return;
    buf[cur_len++] = ' ';
    buf[cur_len] = '\0';
  }
  if (cur_len + frag_len < size)
    memcpy(buf + cur_len, frag, frag_len + 1);
}

/* Class arguments and associated equations share type atoms. Preserve grouping
 * and reject mismatched delimiters before instance-directed reduction. */
static char *parse_class_constraint_type(Parser *p) {
  if (p->current.type == TOK_SYMBOL) {
    char *result = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer);
    return result;
  }
  if (p->current.type != TOK_LPAREN && p->current.type != TOK_LBRACKET)
    READER_ERROR_ID(MON_DIAG_CLASS_CONSTRAINT_TYPE_REQUIRED, p->current.line,
                    p->current.column,
                    "Expected type argument after class name");
  char buf[512] = {0};
  TokenType closing[512];
  int depth = 0;
  do {
    if (p->current.type == TOK_EOF)
      READER_ERROR_ID(MON_DIAG_UNTERMINATED_CLASS_CONSTRAINT_TYPE,
                      p->current.line, p->current.column,
                      "Unterminated class constraint type");
    const char *piece = type_token_fragment(&p->current);
    if (!piece || strlen(buf) + strlen(piece) + 2 >= sizeof(buf))
      READER_ERROR_ID(MON_DIAG_INVALID_CLASS_CONSTRAINT_TYPE, p->current.line,
                      p->current.column,
                      "Invalid or oversized class constraint type");
    type_buf_append(buf, sizeof(buf), piece);
    if (p->current.type == TOK_LPAREN)
      closing[depth++] = TOK_RPAREN;
    else if (p->current.type == TOK_LBRACKET)
      closing[depth++] = TOK_RBRACKET;
    else if (p->current.type == TOK_RPAREN || p->current.type == TOK_RBRACKET) {
      if (depth == 0 || closing[depth - 1] != p->current.type)
        READER_ERROR_ID(MON_DIAG_MISMATCHED_CLASS_TYPE_DELIMITER,
                        p->current.line, p->current.column,
                        "Mismatched delimiter in class type");
      depth--;
    }
    p->current = lexer_next_token(p->lexer);
  } while (depth > 0);
  return my_strdup(buf);
}

static bool reader_is_associated_equation_parameter(const char *name) {
  if (!name || !name[0])
    return false;
  if (strcmp(name, "_") == 0)
    return true;
  if (!islower((unsigned char)name[0]))
    return false;
  for (const unsigned char *cursor = (const unsigned char *)name + 1; *cursor;
       cursor++)
    if (!isalnum(*cursor) && *cursor != '_' && *cursor != '?' && *cursor != '!')
      return false;
  return true;
}

static char *reader_append_associated_equation_parameter(const char *name,
                                                         const char *param) {
  if (!name || !param)
    return NULL;
  size_t name_length = strlen(name);
  size_t param_length = strlen(param);
  char *equation = malloc(name_length + param_length + 2);
  if (!equation)
    return NULL;
  memcpy(equation, name, name_length);
  equation[name_length] = ' ';
  memcpy(equation + name_length + 1, param, param_length + 1);
  return equation;
}

static const char *law_unconstrained_type(const char *type_str) {
  const char *constraint = strstr(type_str, "=>");
  return constraint ? constraint + 2 : type_str;
}

static int law_signature_arity(const char *type_str) {
  const char *p = law_unconstrained_type(type_str);
  int arity = 0;
  int paren_depth = 0, bracket_depth = 0, brace_depth = 0;
  for (; *p; p++) {
    if (*p == '(')
      paren_depth++;
    else if (*p == ')' && paren_depth > 0)
      paren_depth--;
    else if (*p == '[')
      bracket_depth++;
    else if (*p == ']' && bracket_depth > 0)
      bracket_depth--;
    else if (*p == '{')
      brace_depth++;
    else if (*p == '}' && brace_depth > 0)
      brace_depth--;
    else if (*p == '-' && p[1] == '>' && paren_depth == 0 &&
             bracket_depth == 0 && brace_depth == 0) {
      arity++;
      p++;
    }
  }
  return arity;
}

static bool law_signature_returns_bool(const char *type_str) {
  const char *p = law_unconstrained_type(type_str);
  const char *last_arrow = NULL;
  int paren_depth = 0, bracket_depth = 0, brace_depth = 0;
  for (const char *scan = p; *scan; scan++) {
    if (*scan == '(')
      paren_depth++;
    else if (*scan == ')' && paren_depth > 0)
      paren_depth--;
    else if (*scan == '[')
      bracket_depth++;
    else if (*scan == ']' && bracket_depth > 0)
      bracket_depth--;
    else if (*scan == '{')
      brace_depth++;
    else if (*scan == '}' && brace_depth > 0)
      brace_depth--;
    else if (*scan == '-' && scan[1] == '>' && paren_depth == 0 &&
             bracket_depth == 0 && brace_depth == 0) {
      last_arrow = scan;
      scan++;
    }
  }
  const char *result = last_arrow ? last_arrow + 2 : p;
  while (*result == ' ' || *result == '\t')
    result++;
  const char *end = result + strlen(result);
  while (end > result && (end[-1] == ' ' || end[-1] == '\t'))
    end--;
  return (size_t)(end - result) == 4 && strncmp(result, "Bool", 4) == 0;
}

static bool reader_law_type_binder_ahead(Parser *p) {
  if (!p || p->current.type != TOK_LPAREN)
    return false;
  Lexer lookahead = *p->lexer;
  Token name = lexer_next_token(&lookahead);
  Token colon = lexer_next_token(&lookahead);
  bool is_binder =
      name.type == TOK_SYMBOL &&
      (colon.type == TOK_COLON || (colon.type == TOK_SYMBOL && colon.value &&
                                   strcmp(colon.value, ":") == 0));
  free(name.value);
  free(colon.value);
  return is_binder;
}

static bool reader_law_type_application_ahead(Parser *p) {
  if (!p || p->current.type != TOK_LPAREN)
    return false;
  Lexer lookahead = *p->lexer;
  Token head = lexer_next_token(&lookahead);
  Token argument = lexer_next_token(&lookahead);
  bool is_application =
      head.type == TOK_SYMBOL &&
      (argument.type == TOK_SYMBOL || argument.type == TOK_LPAREN);
  if (head.type == TOK_SYMBOL && argument.type == TOK_RPAREN) {
    Token continuation = lexer_next_token(&lookahead);
    is_application = continuation.type == TOK_ARROW ||
                     continuation.type == TOK_LPAREN ||
                     (continuation.type == TOK_SYMBOL && continuation.value &&
                      strcmp(continuation.value, "=>") != 0);
    free(continuation.value);
  }
  free(head.value);
  free(argument.value);
  return is_application;
}

static bool reader_law_parenthesized_type_continues(Parser *p) {
  if (!p || p->current.type != TOK_LPAREN)
    return false;
  Lexer lookahead = *p->lexer;
  int depth = 1;
  while (depth > 0) {
    Token token = lexer_next_token(&lookahead);
    if (token.type == TOK_EOF) {
      free(token.value);
      return false;
    }
    if (token.type == TOK_LPAREN)
      depth++;
    else if (token.type == TOK_RPAREN)
      depth--;
    free(token.value);
  }
  Token continuation = lexer_next_token(&lookahead);
  bool continues = continuation.type == TOK_ARROW;
  free(continuation.value);
  return continues;
}

static ASTParam *law_signature_binders(const char *type_str, int *count_out) {
  const char *p = law_unconstrained_type(type_str);
  ASTParam *params = NULL;
  int count = 0;
  int paren_depth = 0, bracket_depth = 0, brace_depth = 0;

  for (; *p; p++) {
    if (*p == '(') {
      if (paren_depth == 0 && bracket_depth == 0 && brace_depth == 0) {
        const char *name = p + 1;
        while (*name == ' ' || *name == '\t')
          name++;
        const char *end = name;
        while (isalnum((unsigned char)*end) || *end == '_' || *end == '?' ||
               *end == '\'')
          end++;
        const char *colon = end;
        while (*colon == ' ' || *colon == '\t')
          colon++;
        if (end > name && *colon == ':') {
          ASTParam *grown =
              realloc(params, sizeof(*params) * (size_t)(count + 1));
          if (!grown)
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                            "out of memory reading class law binders");
          params = grown;
          size_t name_len = (size_t)(end - name);
          params[count].name = malloc(name_len + 1);
          if (!params[count].name)
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                            "out of memory reading class law binders");
          memcpy(params[count].name, name, name_len);
          params[count].name[name_len] = '\0';
          params[count].type_name = NULL;
          params[count].is_rest = false;
          params[count].is_anon = false;
          params[count].is_implicit = false;
          count++;
        }
      }
      paren_depth++;
    } else if (*p == ')' && paren_depth > 0) {
      paren_depth--;
    } else if (*p == '[') {
      bracket_depth++;
    } else if (*p == ']' && bracket_depth > 0) {
      bracket_depth--;
    } else if (*p == '{') {
      brace_depth++;
    } else if (*p == '}' && brace_depth > 0) {
      brace_depth--;
    }
  }

  *count_out = count;
  return params;
}

static char *parse_anonymous_finite_type(Parser *p);

/* A braced annotation with one type expression is the set/collection
 * spelling used by Core (`{a}`, `{Key}`).  Anonymous finite unions retain
 * their comma-separated spelling (`{Red, Amber, Green}`).  Keep this
 * distinction at the reader boundary so typed Wisp parameters and ordinary
 * signatures agree on the same collection type. */
static char *reader_normalize_braced_collection_type(char *type_name) {
  if (!type_name)
    return NULL;
  size_t len = strlen(type_name);
  if (len < 3 || type_name[0] != '{' || type_name[len - 1] != '}' ||
      strchr(type_name, ',') || strstr(type_name, "->"))
    return type_name;

  char *inner = strndup(type_name + 1, len - 2);
  char *trimmed = inner;
  while (*trimmed == ' ' || *trimmed == '\t')
    trimmed++;
  char *trim_end = trimmed + strlen(trimmed);
  while (trim_end > trimmed && (trim_end[-1] == ' ' || trim_end[-1] == '\t'))
    trim_end--;
  char *trimmed_copy = strndup(trimmed, (size_t)(trim_end - trimmed));
  free(inner);
  trimmed = trimmed_copy;
  if (!trimmed || !*trimmed) {
    free(trimmed);
    return type_name;
  }

  size_t out_len = strlen(trimmed) + 3;
  char *normalized = malloc(out_len);
  snprintf(normalized, out_len, "[%s]", trimmed);
  free(trimmed);
  free(type_name);
  return normalized;
}

static bool reader_brace_has_type_binder(Parser *p) {
  if (!p || p->current.type != TOK_LBRACE)
    return false;

  Lexer probe = *p->lexer;
  int nested = 0;
  while (true) {
    Token token = lexer_next_token(&probe);
    bool binder_separator =
        token.type == TOK_COLON || (token.type == TOK_SYMBOL && token.value &&
                                    strcmp(token.value, "::") == 0);
    if (binder_separator) {
      free(token.value);
      return true;
    }
    if (token.type == TOK_RBRACE && nested == 0) {
      free(token.value);
      return false;
    }
    if (token.type == TOK_LBRACE || token.type == TOK_HASH_LBRACE)
      nested++;
    else if (token.type == TOK_RBRACE && nested > 0)
      nested--;
    if (token.type == TOK_EOF) {
      free(token.value);
      return false;
    }
    free(token.value);
  }
}

static char *reader_normalize_shape_parameter_type(const char *source) {
  if (!source)
    return NULL;
  while (*source == ' ' || *source == '\t')
    source++;
  const char *first_bracket = strchr(source, '[');
  bool begins_with_extent = *source >= '0' && *source <= '9';
  if (!strchr(source, '(') && first_bracket && begins_with_extent) {
    size_t length = strlen(source);
    char *compact = malloc(length + 1);
    if (!compact)
      return NULL;
    size_t output = 0;
    for (size_t i = 0; i < length; i++) {
      if (source[i] == ' ' || source[i] == '\t') {
        char previous = output ? compact[output - 1] : '\0';
        size_t next = i + 1;
        while (source[next] == ' ' || source[next] == '\t')
          next++;
        char following = source[next];
        if (previous == 'x' || previous == '[' || following == 'x' ||
            following == '[' || following == ']')
          continue;
      }
      if ((source[i] == 'x' || source[i] == '[' || source[i] == ']') &&
          output && (compact[output - 1] == ' ' || compact[output - 1] == '\t'))
        output--;
      compact[output++] = source[i];
    }
    compact[output] = '\0';
    return compact;
  }
  const char *dimensions = source;
  while (*source >= '0' && *source <= '9')
    source++;
  if (source == dimensions)
    return NULL;
  size_t dimension_length = (size_t)(source - dimensions);
  while (*source == ' ' || *source == '\t')
    source++;
  if (*source != '(')
    return NULL;
  source++;
  while (*source == ' ' || *source == '\t')
    source++;
  const char *axes = source;
  if (*source != 'x')
    return NULL;
  while (*source && *source != ')' && *source != ' ' && *source != '\t')
    source++;
  size_t axes_length = (size_t)(source - axes);
  while (*source == ' ' || *source == '\t')
    source++;
  const char *element = source;
  int depth = 0;
  while (*source) {
    if (*source == '(')
      depth++;
    else if (*source == ')') {
      if (depth == 0)
        break;
      depth--;
    }
    source++;
  }
  const char *element_end = source;
  while (element_end > element &&
         (element_end[-1] == ' ' || element_end[-1] == '\t'))
    element_end--;
  if (element_end == element)
    return NULL;

  char *element_type = strndup(element, (size_t)(element_end - element));
  if (!element_type)
    return NULL;
  char *nested_shape = reader_normalize_shape_parameter_type(element_type);
  if (!nested_shape && element_type[0] == '(') {
    size_t element_length = strlen(element_type);
    if (element_length > 2 && element_type[element_length - 1] == ')') {
      char *ungrouped = strndup(element_type + 1, element_length - 2);
      nested_shape =
          ungrouped ? reader_normalize_shape_parameter_type(ungrouped) : NULL;
      free(ungrouped);
    }
  }
  if (nested_shape) {
    free(element_type);
    element_type = nested_shape;
  }

  size_t result_size =
      dimension_length + axes_length + strlen(element_type) + 4;
  char *normalized = malloc(result_size);
  if (normalized)
    snprintf(normalized, result_size, "%.*s%.*s[%s]", (int)dimension_length,
             dimensions, (int)axes_length, axes, element_type);
  free(element_type);
  return normalized;
}

static ASTParam parse_one_param(Parser *p, TokenType closing, bool bare) {
  ASTParam param = {
      .name = NULL,
      .type_name = NULL,
      .is_rest = false,
      .is_anon = false,
      .binder_id = 0,
  };

  if (p->current.type == TOK_SYMBOL) {
    param.name = my_strdup(p->current.value);
    char *inline_colon = strchr(param.name, ':');
    if (inline_colon && inline_colon != param.name && inline_colon[1]) {
      *inline_colon = '\0';
      param.type_name = my_strdup(inline_colon + 1);
      p->current = lexer_next_token(p->lexer);
      return param;
    }
    bool trailing_colon =
        inline_colon && inline_colon != param.name && inline_colon[1] == '\0';
    if (trailing_colon)
      *inline_colon = '\0';
    p->current = lexer_next_token(p->lexer);

    bool is_double_colon = p->current.type == TOK_SYMBOL && p->current.value &&
                           strcmp(p->current.value, "::") == 0;
    bool is_adjacent_bracket = p->current.type == TOK_LBRACKET;
    bool is_spaced_type =
        trailing_colon ||
        (!bare && p->current.type != closing && p->current.type != TOK_EOF &&
         !is_double_colon && p->current.type != TOK_COLON &&
         p->current.type != TOK_ARROW);
    bool is_colon = p->current.type == TOK_COLON || is_double_colon;
    bool is_arrow = (p->current.type == TOK_ARROW);

    if (is_colon || is_arrow || is_adjacent_bracket || is_spaced_type) {
      if (is_colon || is_arrow || (bare && is_adjacent_bracket))
        p->current = lexer_next_token(p->lexer);
      if (bare && is_adjacent_bracket)
        closing = TOK_RBRACKET;

      if (is_colon && p->current.type == TOK_LBRACE &&
          !reader_brace_has_type_binder(p)) {
        param.type_name = reader_normalize_braced_collection_type(
            parse_anonymous_finite_type(p));
        return param;
      }

      char type_buf[512] = {0};

      /* [name -> T]  is sugar for  [name :: Pointer :: T] */
      if (is_arrow) {
        strncat(type_buf,
                "Pointer ::", sizeof(type_buf) - strlen(type_buf) - 1);
      }

      int type_depth = 0;
      while (!(p->current.type == closing && type_depth == 0) &&
             !(bare && !is_adjacent_bracket && type_depth == 0 &&
               (p->current.type == TOK_ARROW ||
                p->current.type == TOK_EFFECT_ARROW ||
                (p->current.type == TOK_SYMBOL && p->current.value &&
                 strcmp(p->current.value, ",") == 0))) &&
             p->current.type != TOK_EOF) {
        if (bare && !is_adjacent_bracket && type_depth == 0 && type_buf[0] &&
            p->current.type == TOK_SYMBOL) {
          Lexer probe = *p->lexer;
          Token next = lexer_next_token(&probe);
          bool next_binding = next.type == TOK_COLON;
          free(next.value);
          if (next_binding)
            break;
        }
        const char *tok_str = p->current.value
                                  ? p->current.value
                                  : (p->current.type == TOK_ARROW      ? "->"
                                     : p->current.type == TOK_LPAREN   ? "("
                                     : p->current.type == TOK_RPAREN   ? ")"
                                     : p->current.type == TOK_LBRACKET ? "["
                                     : p->current.type == TOK_RBRACKET ? "]"
                                     : p->current.type == TOK_LBRACE   ? "{"
                                     : p->current.type == TOK_RBRACE   ? "}"
                                                                       : NULL);
        if (tok_str) {
          size_t cur_len = strlen(type_buf);
          size_t tok_len = strlen(tok_str);
          if (cur_len > 0 && cur_len + 1 < sizeof(type_buf)) {
            type_buf[cur_len++] = ' ';
            type_buf[cur_len] = '\0';
          }
          if (cur_len + tok_len >= sizeof(type_buf)) {
            READER_ERROR_ID(MON_DIAG_TYPE_ANNOTATION_TOO_LONG, p->current.line,
                            p->current.column,
                            "Parameter type annotation is too long");
          }
          memcpy(type_buf + cur_len, tok_str, tok_len + 1);
        }
        if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
            p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE)
          type_depth++;
        else if ((p->current.type == TOK_RPAREN ||
                  p->current.type == TOK_RBRACKET ||
                  p->current.type == TOK_RBRACE) &&
                 type_depth > 0)
          type_depth--;
        p->current = lexer_next_token(p->lexer);
      }
      if (!type_buf[0])
        READER_ERROR_ID(MON_DIAG_BINDING_TYPE_REQUIRED, p->current.line,
                        p->current.column,
                        "Binding requires a type annotation");
      if (bare && is_adjacent_bracket) {
        if (p->current.type != TOK_RBRACKET)
          READER_ERROR_ID(MON_DIAG_PARAMETER_TYPE_DELIMITER_MISSING,
                          p->current.line, p->current.column,
                          "Expected ']' after parameter type");
        p->current = lexer_next_token(p->lexer);
      }
      if (type_buf[0]) {
        const char *shape_start = type_buf;
        while (*shape_start == ' ' || *shape_start == '\t')
          shape_start++;
        bool shape_annotation = *shape_start >= '0' && *shape_start <= '9' &&
                                strchr(shape_start, '[') != NULL &&
                                strchr(shape_start, 'x') != NULL;
        char *normalized_shape =
            reader_normalize_shape_parameter_type(type_buf);
        if (normalized_shape) {
          param.type_name = normalized_shape;
          return param;
        }
        if (shape_annotation) {
          char compact[512];
          size_t compact_len = 0;
          for (const char *cursor = shape_start; *cursor; cursor++) {
            if (*cursor != ' ' && *cursor != '\t') {
              if (compact_len + 1 >= sizeof(compact))
                break;
              compact[compact_len++] = *cursor;
              continue;
            }

            const char *previous = cursor;
            while (previous > shape_start &&
                   (previous[-1] == ' ' || previous[-1] == '\t'))
              previous--;
            const char *next = cursor + 1;
            while (*next == ' ' || *next == '\t')
              next++;
            char before = previous > shape_start ? previous[-1] : '\0';
            char after = *next;
            bool separator_space = before == 'x' || after == 'x' ||
                                   before == '[' || after == '[' ||
                                   before == ']' || after == ']';
            if (!separator_space) {
              if (compact_len + 1 >= sizeof(compact))
                break;
              compact[compact_len++] = ' ';
            }
          }
          compact[compact_len] = '\0';
          param.type_name = my_strdup(compact);
          return param;
        }

        /* Only wrap in parens when the type is compound (contains
         * spaces), e.g. "Pointer :: T" -> "(Pointer :: T)".
         * Simple types like "Vec3" or "Float" are stored as-is so
         * that type_from_name / codegen see the bare name without
         * spurious parentheses causing lookup failures.           */
        size_t type_len = strlen(type_buf);
        bool already_grouped =
            type_buf[0] == '(' && type_len > 1 &&
            (type_buf[type_len - 1] == ')' || type_buf[type_len - 1] == '?');
        if (strchr(type_buf, ' ') && !already_grouped) {
          char wrapped[560];
          snprintf(wrapped, sizeof(wrapped), "(%s)", type_buf);
          param.type_name = my_strdup(wrapped);
        } else {
          param.type_name = my_strdup(type_buf);
        }
      }
    }
  }
  return param;
}

static MONAD_THREAD_LOCAL int g_typevar_counter = 0;

static char *parse_anonymous_finite_type(Parser *p) {
  /* A brace type containing a top-level arrow denotes a binary relation,
   * not an anonymous finite union.  Keep this recognition in the reader;
   * Relation's representation and algebra remain ordinary Core code. */
  {
    Lexer probe = *p->lexer;
    int depth = 1;
    bool relation = false;
    Token token;
    while (depth > 0) {
      token = lexer_next_token(&probe);
      if (token.type == TOK_EOF) {
        free(token.value);
        break;
      }
      if (token.type == TOK_LBRACE)
        depth++;
      else if (token.type == TOK_RBRACE)
        depth--;
      else if (depth == 1 && token.type == TOK_ARROW)
        relation = true;
      free(token.value);
    }
    if (relation) {
      char left[224] = {0};
      char right[224] = {0};
      char *side = left;
      p->current = lexer_next_token(p->lexer); /* skip '{' */
      while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_ARROW) {
          if (side == right)
            READER_ERROR_ID(
                MON_DIAG_RELATION_TYPE_DUPLICATE_ARROW, p->current.line,
                p->current.column,
                "relation type requires exactly one top-level '->'");
          side = right;
          p->current = lexer_next_token(p->lexer);
          continue;
        }
        if (p->current.type == TOK_QUOTE) {
          p->current = lexer_next_token(p->lexer);
          if (p->current.type != TOK_SYMBOL || !p->current.value ||
              !p->current.value[0])
            READER_ERROR_ID(MON_DIAG_INVALID_RELATION_ROLE_NOTATION,
                            p->current.line, p->current.column,
                            "symbolic relation roles use 'name notation");
          /* 'a and 'b name symbolic roles. Until role-indexed Sym
           * kinds land, their erased endpoint kind is Symbol. */
          type_buf_append(side, 224, "Symbol");
          p->current = lexer_next_token(p->lexer);
          continue;
        }
        const char *piece = type_token_fragment(&p->current);
        if (!piece)
          READER_ERROR_ID(MON_DIAG_INVALID_RELATION_ENDPOINT_TYPE,
                          p->current.line, p->current.column,
                          "invalid relation endpoint type");
        type_buf_append(side, 224, piece);
        p->current = lexer_next_token(p->lexer);
      }
      if (p->current.type != TOK_RBRACE || !left[0] || !right[0])
        READER_ERROR_ID(MON_DIAG_INVALID_RELATION_TYPE_SYNTAX, p->current.line,
                        p->current.column,
                        "relation type must be written {a -> b}");
      p->current = lexer_next_token(p->lexer);
      char result[512];
      snprintf(result, sizeof(result), "Relation %s %s", left, right);
      return my_strdup(result);
    }
  }

  if (reader_type_syntax_is_active("{", "}")) {
    char type_buf[512] = "{";
    int depth = 1;
    p->current = lexer_next_token(p->lexer); /* skip outer '{' */
    while (depth > 0 && p->current.type != TOK_EOF) {
      const char *text = p->current.value;
      if (p->current.type == TOK_LBRACE) {
        text = "{";
        depth++;
      } else if (p->current.type == TOK_RBRACE) {
        text = "}";
        depth--;
      } else if (p->current.type == TOK_ARROW) {
        text = "->";
      } else if (p->current.type == TOK_LPAREN) {
        text = "(";
      } else if (p->current.type == TOK_RPAREN) {
        text = ")";
      } else if (p->current.type == TOK_LBRACKET) {
        text = "[";
      } else if (p->current.type == TOK_RBRACKET) {
        text = "]";
      }
      if (text) {
        if (strlen(type_buf) > 1 && type_buf[strlen(type_buf) - 1] != '{' &&
            strcmp(text, "}") != 0)
          strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
        strncat(type_buf, text, sizeof(type_buf) - strlen(type_buf) - 1);
      }
      p->current = lexer_next_token(p->lexer);
    }
    if (depth != 0)
      READER_ERROR_ID(MON_DIAG_UNCLOSED_DECLARED_TYPE_NOTATION, p->current.line,
                      p->current.column, "unclosed declared type notation");
    char *expanded = reader_type_syntax_expand(type_buf);
    if (!expanded)
      READER_ERROR_ID(MON_DIAG_DECLARED_TYPE_NOTATION_EXPANSION_FAILED,
                      p->current.line, p->current.column,
                      "declared type notation did not elaborate");
    return expanded;
  }

  const char **members = NULL;
  size_t member_count = 0;
  size_t member_cap = 0;
  char type_buf[512] = "{";

  p->current = lexer_next_token(p->lexer); /* skip '{' */
  while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, ",") != 0) {
      if (member_count == member_cap) {
        member_cap = member_cap ? member_cap * 2 : 4;
        members = realloc(members, member_cap * sizeof(*members));
      }
      members[member_count++] = my_strdup(p->current.value);
      if (member_count > 1)
        strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
      strncat(type_buf, p->current.value,
              sizeof(type_buf) - strlen(type_buf) - 1);
    } else if (!(p->current.type == TOK_SYMBOL && p->current.value &&
                 strcmp(p->current.value, ",") == 0)) {
      READER_ERROR_ID(
          MON_DIAG_INVALID_ANONYMOUS_FINITE_TYPE_MEMBER, p->current.line,
          p->current.column,
          "anonymous finite type members must be symbolic singletons");
    }
    p->current = lexer_next_token(p->lexer);
  }

  if (p->current.type != TOK_RBRACE || member_count == 0) {
    READER_ERROR_ID(MON_DIAG_EMPTY_ANONYMOUS_FINITE_TYPE, p->current.line,
                    p->current.column,
                    "anonymous finite type must contain at least one member");
  }
  p->current = lexer_next_token(p->lexer); /* skip '}' */
  strncat(type_buf, "}", sizeof(type_buf) - strlen(type_buf) - 1);

  if (!finite_type_set_register(type_buf, members, member_count)) {
    READER_ERROR_ID(MON_DIAG_DUPLICATE_ANONYMOUS_FINITE_TYPE_MEMBER,
                    p->current.line, p->current.column,
                    "anonymous finite type contains duplicate members");
  }
  for (size_t i = 0; i < member_count; i++)
    free((char *)members[i]);
  free(members);
  return my_strdup(type_buf);
}

static bool reader_brace_is_binding_context(Parser *p) {
  Lexer probe = *p->lexer;
  Token name = lexer_next_token(&probe);
  Token separator = lexer_next_token(&probe);
  bool binding = name.type == TOK_SYMBOL && name.value &&
                 (strchr(name.value, ':') || separator.type == TOK_COLON ||
                  (separator.type == TOK_SYMBOL && separator.value &&
                   strcmp(separator.value, "::") == 0));
  free(name.value);
  free(separator.value);
  return binding;
}

static bool reader_brace_is_implicit_type_binder(Parser *p) {
  Lexer probe = *p->lexer;
  Token token = lexer_next_token(&probe);
  bool has_name = false;
  while (token.type != TOK_EOF) {
    if (token.type == TOK_COLON || (token.type == TOK_SYMBOL && token.value &&
                                    strcmp(token.value, "::") == 0)) {
      free(token.value);
      return has_name;
    }
    if (token.type != TOK_SYMBOL || !token.value || strchr(token.value, ':')) {
      free(token.value);
      return false;
    }
    has_name = true;
    free(token.value);
    token = lexer_next_token(&probe);
  }
  free(token.value);
  return false;
}

static const char *reader_signature_token_text(const Token *token) {
  if (token->value)
    return token->value;
  switch (token->type) {
  case TOK_ARROW:
    return "->";
  case TOK_LPAREN:
    return "(";
  case TOK_RPAREN:
    return ")";
  case TOK_LBRACKET:
    return "[";
  case TOK_RBRACKET:
    return "]";
  case TOK_LBRACE:
    return "{";
  case TOK_RBRACE:
    return "}";
  case TOK_HASH_LBRACE:
    return "#{";
  case TOK_PIPE:
    return "|";
  case TOK_COLON:
    return ":";
  default:
    return NULL;
  }
}

static int reader_parse_implicit_type_binder_group(Parser *p, ASTParam **params,
                                                   int *count, int *capacity) {
  int line = p->current.line;
  int column = p->current.column;
  char **names = NULL;
  size_t name_count = 0;
  size_t name_capacity = 0;
  p->current = lexer_next_token(p->lexer);

  while (p->current.type == TOK_SYMBOL && p->current.value &&
         strcmp(p->current.value, "::") != 0) {
    if (name_count == name_capacity) {
      size_t next = name_capacity ? name_capacity * 2 : 4;
      char **grown = realloc(names, next * sizeof(*names));
      if (!grown)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, line, column,
                        "out of memory parsing implicit type binders");
      names = grown;
      name_capacity = next;
    }
    names[name_count] = strdup(p->current.value);
    if (!names[name_count])
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, line, column,
                      "out of memory parsing implicit type binders");
    name_count++;
    p->current = lexer_next_token(p->lexer);
    if (p->current.type == TOK_COLON ||
        (p->current.type == TOK_SYMBOL && p->current.value &&
         strcmp(p->current.value, "::") == 0))
      break;
  }
  if (name_count == 0 || (p->current.type != TOK_COLON &&
                          !(p->current.type == TOK_SYMBOL && p->current.value &&
                            strcmp(p->current.value, "::") == 0))) {
    for (size_t i = 0; i < name_count; i++)
      free(names[i]);
    free(names);
    READER_ERROR_ID(MON_DIAG_INVALID_FUNCTION_SIGNATURE_PARAMETER, line, column,
                    "implicit binder requires names followed by ': Type'");
  }
  p->current = lexer_next_token(p->lexer);

  SB type;
  sb_init(&type);
  int depth = 0;
  while (p->current.type != TOK_EOF) {
    if (p->current.type == TOK_RBRACE && depth == 0)
      break;
    if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
        p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE)
      depth++;
    else if ((p->current.type == TOK_RPAREN ||
              p->current.type == TOK_RBRACKET ||
              p->current.type == TOK_RBRACE) &&
             depth > 0)
      depth--;
    const char *text = reader_signature_token_text(&p->current);
    if (text) {
      if (type.data && type.data[0])
        sb_putc(&type, ' ');
      sb_puts(&type, text);
    }
    p->current = lexer_next_token(p->lexer);
  }
  if (p->current.type != TOK_RBRACE || !type.data || !type.data[0]) {
    sb_free(&type);
    for (size_t i = 0; i < name_count; i++)
      free(names[i]);
    free(names);
    READER_ERROR_ID(MON_DIAG_INVALID_FUNCTION_SIGNATURE_PARAMETER, line, column,
                    "implicit binder requires a nonempty type");
  }
  char *type_name = sb_take(&type);
  p->current = lexer_next_token(p->lexer);
  for (size_t i = 0; i < name_count; i++) {
    if (*count >= *capacity) {
      int next = *capacity ? *capacity * 2 : 4;
      ASTParam *grown = realloc(*params, sizeof(**params) * (size_t)next);
      if (!grown)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, line, column,
                        "out of memory adding implicit type binders");
      *params = grown;
      *capacity = next;
    }
    ASTParam param = {0};
    param.name = names[i];
    param.type_name = strdup(type_name);
    if (!param.type_name)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, line, column,
                      "out of memory adding implicit type binders");
    param.is_implicit = true;
    (*params)[(*count)++] = param;
  }
  free(type_name);
  free(names);
  return (int)name_count;
}

static ASTParam parse_binding_context_param(Parser *p, int index) {
  int line = p->current.line;
  int column = p->current.column;
  p->current = lexer_next_token(p->lexer);
  char annotation[4096] = "Bindings";
  size_t used = strlen(annotation);
  while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, ",") == 0) {
      p->current = lexer_next_token(p->lexer);
      continue;
    }
    ASTParam field = parse_one_param(p, TOK_RBRACE, true);
    if (!field.name || !field.type_name)
      READER_ERROR_ID(MON_DIAG_INVALID_BINDING_CONTEXT_SYNTAX, line, column,
                      "Binding context requires name : Type entries");
    Type *type = type_from_name(field.type_name);
    if (!type)
      READER_ERROR_ID(MON_DIAG_INVALID_BINDING_CONTEXT_TYPE, line, column,
                      "Binding '%s' requires an actual type, got '%s'",
                      field.name, field.type_name);
    type_free(type);
    int written = snprintf(annotation + used, sizeof(annotation) - used,
                           " (Binding_%s (%s))", field.name, field.type_name);
    if (written < 0 || (size_t)written >= sizeof(annotation) - used)
      READER_ERROR_ID(MON_DIAG_BINDING_CONTEXT_ANNOTATION_TOO_LONG, line,
                      column, "Binding context annotation is too long");
    used += (size_t)written;
    free(field.name);
    free(field.type_name);
  }
  if (p->current.type != TOK_RBRACE)
    READER_ERROR_ID(MON_DIAG_BINDING_CONTEXT_CLOSE_MISSING, line, column,
                    "Expected '}' after binding context");
  p->current = lexer_next_token(p->lexer);
  if (used + 1 > sizeof(annotation))
    READER_ERROR_ID(MON_DIAG_BINDING_CONTEXT_ANNOTATION_TOO_LONG, line, column,
                    "Binding context annotation is too long");
  annotation[used] = '\0';
  char name[64];
  snprintf(name, sizeof(name), "__binding_context_%d", index);
  ASTParam param = {0};
  param.name = my_strdup(name);
  param.type_name = my_strdup(annotation);
  return param;
}

static void
parse_fn_signature(Parser *p, ASTParam **out_params, int *out_count,
                   char **out_return_type, bool *out_has_effect_arrows,
                   char **out_class_context, char ***out_qualifier_rows,
                   char ***out_qualifier_traits, size_t *out_qualifier_count,
                   int *out_implicit_count) {
  ASTParam *params = calloc(64, sizeof(*params));
  int count = 0;
  int capacity = params ? 64 : 0;
  int implicit_count = 0;
  char *ret_type = NULL;
  bool has_effect_arrows = false;
  char *nullary_effect_name = NULL;
  /* Reset type variable counter per function so each function's
   * unannotated params get fresh 'a', 'b', 'c' from the start. */
  g_typevar_counter = 0;

  bool is_arrow_sig = false;
  {
    Lexer peek_lex = *p->lexer;
    Token peek_tok = p->current;
    if (peek_tok.value)
      peek_tok.value = my_strdup(peek_tok.value);
    int depth = 0;
    while (peek_tok.type != TOK_EOF) {
      /* An arrow inside a grouped type is not the function
       * signature's arrow.  In particular, {a -> b} is the
       * canonical Relation type and must reach
       * parse_anonymous_finite_type intact. */
      if (peek_tok.type == TOK_LPAREN || peek_tok.type == TOK_LBRACKET ||
          peek_tok.type == TOK_LBRACE) {
        depth++;
      } else if (peek_tok.type == TOK_RPAREN || peek_tok.type == TOK_RBRACKET ||
                 peek_tok.type == TOK_RBRACE) {
        if (depth > 0) {
          depth--;
        } else if (peek_tok.type == TOK_RPAREN) {
          break;
        }
      }
      if (depth == 0 &&
          (peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW)) {
        is_arrow_sig = true;
        free(peek_tok.value);
        break;
      }
      free(peek_tok.value);
      peek_tok = lexer_next_token(&peek_lex);
    }
    if (!is_arrow_sig)
      free(peek_tok.value);
  }

  if (is_arrow_sig) {
    Lexer peek_lex = *p->lexer;
    Token peek_tok = p->current;
    if (peek_tok.value)
      peek_tok.value = my_strdup(peek_tok.value);
    int depth = 0;
    bool has_constraint = false;
    while (peek_tok.type != TOK_EOF) {
      if (peek_tok.type == TOK_LPAREN || peek_tok.type == TOK_LBRACKET) {
        depth++;
      } else if (peek_tok.type == TOK_RPAREN || peek_tok.type == TOK_RBRACKET) {
        if (depth > 0)
          depth--;
        else
          break;
      }
      if (depth == 0 && peek_tok.type == TOK_SYMBOL && peek_tok.value &&
          strcmp(peek_tok.value, "=>") == 0) {
        has_constraint = true;
        free(peek_tok.value);
        break;
      }
      if (depth == 0 &&
          (peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW)) {
        free(peek_tok.value);
        break;
      }
      free(peek_tok.value);
      peek_tok = lexer_next_token(&peek_lex);
    }
    if (has_constraint) {
      /* Preserve the source predicate context.  It is part of the type even
       * when its class has no executable dictionary fields. */
      size_t context_start = p->lexer->pos;
      while (context_start > 0 && p->lexer->source[context_start - 1] != '\n' &&
             (int)(p->lexer->pos - context_start) < p->current.column - 1)
        context_start--;
      /* Token columns are relative to the line; locate the exact first token
       * rather than reconstructing nested application syntax. */
      const char *line_start = p->lexer->source + context_start;
      while (line_start > p->lexer->source && line_start[-1] != '\n')
        line_start--;
      const char *context_begin = line_start + p->current.column - 1;
      while (p->current.type != TOK_EOF) {
        bool is_constraint_arrow = p->current.type == TOK_SYMBOL &&
                                   p->current.value &&
                                   strcmp(p->current.value, "=>") == 0;
        if (is_constraint_arrow && out_class_context) {
          const char *context_end = p->lexer->source + p->lexer->pos - 2;
          *out_class_context =
              strndup(context_begin, (size_t)(context_end - context_begin));
        }
        p->current = lexer_next_token(p->lexer);
        if (is_constraint_arrow)
          break;
      }
    }
  }

  while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, "where") == 0)
      break;
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, ",") == 0) {
      p->current = lexer_next_token(p->lexer);
      continue;
    }
    // Rest parameter: . args  or  . [args :: Type]
    if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, ".") == 0) {
      p->current = lexer_next_token(p->lexer);

      if (count >= capacity) {
        capacity = capacity == 0 ? 4 : capacity * 2;
        params = realloc(params, sizeof(ASTParam) * capacity);
      }

      if (p->current.type == TOK_LBRACKET) {
        // Typed rest: . [args :: Type]
        p->current = lexer_next_token(p->lexer); // consume '['
        ASTParam param = parse_one_param(p, TOK_RBRACKET, false);
        if (p->current.type != TOK_RBRACKET)
          READER_ERROR_ID(MON_DIAG_PARAMETER_TYPE_DELIMITER_MISSING,
                          p->current.line, p->current.column,
                          "Expected ']' after typed rest parameter");
        p->current = lexer_next_token(p->lexer); // consume ']'
        param.is_rest = true;
        param.is_anon = false;
        params[count++] = param;
      } else if (p->current.type == TOK_ARROW ||
                 p->current.type == TOK_RPAREN) {
        /* Bare `.` with no name and no type — anonymous untyped rest */
        params[count].name = my_strdup("__pm_args");
        params[count].type_name = NULL;
        params[count].is_rest = true;
        params[count].is_anon = true;
        count++;
        /* Do NOT advance — let the arrow/rparen be consumed normally */
      } else if (p->current.type == TOK_SYMBOL) {
        bool rest_type_only =
            (p->current.value[0] >= 'A' && p->current.value[0] <= 'Z') ||
            (p->current.value[1] == '\0' && p->current.value[0] >= 'a' &&
             p->current.value[0] <= 'z');
        if (rest_type_only) {
          /* Anonymous typed rest: . Int */
          char gen_name[32];
          snprintf(gen_name, sizeof(gen_name), "__pm_args");
          params[count].name = my_strdup(gen_name);
          params[count].type_name = my_strdup(p->current.value);
          params[count].is_rest = true;
          params[count].is_anon = true;
        } else {
          /* Bare named rest: . args */
          params[count].name = my_strdup(p->current.value);
          params[count].type_name = NULL;
          params[count].is_rest = true;
          params[count].is_anon = false;
        }
        count++;
        p->current = lexer_next_token(p->lexer);
      } else if (p->current.type == TOK_LPAREN) {
        /* Anonymous parenthesized typed rest: . (a -> Bool) */
        Lexer peek_lex = *p->lexer;
        Token peek_tok = lexer_next_token(&peek_lex);
        bool has_arrow_inside = false;
        int peek_depth = 0;
        while (peek_tok.type != TOK_RPAREN && peek_tok.type != TOK_EOF) {
          if (peek_tok.type == TOK_LPAREN)
            peek_depth++;
          if (peek_tok.type == TOK_RPAREN && peek_depth > 0)
            peek_depth--;
          if (peek_tok.type == TOK_ARROW && peek_depth == 0) {
            has_arrow_inside = true;
            free(peek_tok.value);
            break;
          }
          free(peek_tok.value);
          peek_tok = lexer_next_token(&peek_lex);
        }
        if (!has_arrow_inside)
          free(peek_tok.value);

        p->current = lexer_next_token(p->lexer); /* skip '(' */
        char type_buf[512] = {0};
        int depth = 0;
        while (!(p->current.type == TOK_RPAREN && depth == 0) &&
               p->current.type != TOK_EOF) {
          if (p->current.type == TOK_LPAREN)
            depth++;
          if (p->current.type == TOK_RPAREN)
            depth--;
          const char *tok_str = p->current.value
                                    ? p->current.value
                                    : (p->current.type == TOK_ARROW      ? "->"
                                       : p->current.type == TOK_LPAREN   ? "("
                                       : p->current.type == TOK_RPAREN   ? ")"
                                       : p->current.type == TOK_LBRACKET ? "["
                                       : p->current.type == TOK_RBRACKET ? "]"
                                       : p->current.type == TOK_LBRACE   ? "{"
                                       : p->current.type == TOK_RBRACE ? "}"
                                                                       : NULL);
          if (tok_str) {
            if (type_buf[0])
              strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
            strncat(type_buf, tok_str, sizeof(type_buf) - strlen(type_buf) - 1);
          }
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_RPAREN)
          p->current = lexer_next_token(p->lexer); /* skip ')' */

        char fn_type_buf[560];
        if (has_arrow_inside) {
          snprintf(fn_type_buf, sizeof(fn_type_buf), "[Fn :: (%s)]", type_buf);
          params[count].type_name = my_strdup(fn_type_buf);
        } else {
          snprintf(fn_type_buf, sizeof(fn_type_buf), "[%s]", type_buf);
          params[count].type_name = my_strdup(fn_type_buf);
        }
        params[count].name = my_strdup("__pm_args");
        params[count].is_rest = true;
        params[count].is_anon = true;
        count++;
      } else {
        READER_ERROR_ID(
            MON_DIAG_INVALID_FUNCTION_SIGNATURE_PARAMETER, p->current.line,
            p->current.column,
            "Expected parameter name or '[name :: Type]' after '.'");
      }
      // Rest param must be last — skip to closing paren
      break;
    }
    if (p->current.type == TOK_LBRACE && is_arrow_sig &&
        reader_brace_is_implicit_type_binder(p)) {
      bool extends_implicit_prefix = count == implicit_count;
      int parsed_count = reader_parse_implicit_type_binder_group(
          p, &params, &count, &capacity);
      if (extends_implicit_prefix)
        implicit_count += parsed_count;
    } else if (p->current.type == TOK_LBRACE &&
               reader_brace_is_binding_context(p)) {
      if (count >= capacity) {
        capacity = capacity == 0 ? 4 : capacity * 2;
        params = realloc(params, sizeof(ASTParam) * capacity);
      }
      params[count] = parse_binding_context_param(p, count);
      count++;
    } else if (p->current.type == TOK_LBRACE) {
      char *brace_type = reader_normalize_braced_collection_type(
          parse_anonymous_finite_type(p));
      if (!is_arrow_sig) {
        /* A complete brace expression with no outer arrow is the
         * return/value annotation itself.  Treating it as an
         * anonymous parameter turned `x :: {a -> b}` into a
         * one-argument function and erased Relation call/query
         * semantics. */
        free(ret_type);
        ret_type = brace_type;
      } else {
        if (count >= capacity) {
          capacity = capacity == 0 ? 4 : capacity * 2;
          params = realloc(params, sizeof(ASTParam) * capacity);
        }
        char gen_name[32];
        snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
        params[count].name = my_strdup(gen_name);
        params[count].type_name = brace_type;
        params[count].is_rest = false;
        params[count].is_anon = true;
        count++;
      }
    } else if (p->current.type == TOK_LBRACKET) {
      /* Typed or annotated parameter: [name] or [name :: Type] */
      p->current = lexer_next_token(p->lexer);
      /* `[] -> Result` is the canonical explicit nullary signature.
       * It is an arity marker, not an anonymous collection parameter. */
      if (p->current.type == TOK_RBRACKET) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type != TOK_ARROW && p->current.type != TOK_EFFECT_ARROW)
          READER_ERROR_ID(
              MON_DIAG_EMPTY_FUNCTION_SIGNATURE_REQUIRES_ARROW, p->current.line,
              p->current.column,
              "Empty parameter list must be followed by a return arrow");
        continue;
      }
      ASTParam param = parse_one_param(p, TOK_RBRACKET, false);
      if (p->current.type != TOK_RBRACKET)
        READER_ERROR_ID(MON_DIAG_PARAMETER_TYPE_DELIMITER_MISSING,
                        p->current.line, p->current.column,
                        "Expected ']' after parameter");
      p->current = lexer_next_token(p->lexer);
      if (count >= capacity) {
        capacity = capacity == 0 ? 4 : capacity * 2;
        params = realloc(params, sizeof(ASTParam) * capacity);
      }

      if (param.type_name == NULL) {
        /* [name] with no type annotation — keep the name as-is,
         * treat as an untyped named parameter, NOT anonymous.
         * Anonymous params only arise from truly typeless bracket
         * groups like [Int] where Int is a type, not a name.
         * Special case: [*U8] means pointer type — treat as
         * anonymous param of type "Pointer :: U8".              */
        bool name_is_ptr_type = (param.name && param.name[0] == '*' &&
                                 param.name[1] >= 'A' && param.name[1] <= 'Z');
        if (name_is_ptr_type) {
          /* *U8 -> anonymous param with type "Pointer :: U8" */
          char gen_name[32];
          snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
          char tbuf[128];
          snprintf(tbuf, sizeof(tbuf), "Pointer :: %s", param.name + 1);
          free(param.name);
          param.name = my_strdup(gen_name);
          param.type_name = my_strdup(tbuf);
          param.is_anon = true;
        } else {
          bool name_is_lowercase =
              (param.name && param.name[0] >= 'a' && param.name[0] <= 'z');
          if (name_is_lowercase) {

            /* Named untyped param: [x] -> assign fresh type var 'a', 'b', etc.
             * This makes every bare parameter genuinely polymorphic so the
             * dep checker sees ∀a. and doesn't freeze the type on first use. */
            char tvar[8];
            snprintf(tvar, sizeof(tvar), "%c",
                     'a' + (g_typevar_counter++ % 26));
            param.type_name = my_strdup(tvar);
            param.is_anon = false;
          } else {
            /* Uppercase or operator: treat as anonymous typed param */
            char gen_name[32];
            snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
            char tbuf[64];
            snprintf(tbuf, sizeof(tbuf), "[%s]", param.name);
            free(param.name);
            param.name = my_strdup(gen_name);
            param.type_name = my_strdup(tbuf);
            param.is_anon = true;
          }
        } /* close name_is_ptr_type else */
      } else {
        param.is_anon = false;
      }

      params[count++] = param;

    } else if (p->current.type == TOK_LPAREN) {
      /* Could be:
       *   (name :: Type)  — named typed param
       *   (a)             — anonymous collection param
       *   (Int -> Int)    — parenthesized arrow type, anonymous Fn param */

      /* Peek inside to detect arrow type: scan for '->' before ')' */
      Lexer peek_lex = *p->lexer;
      Token peek_tok = lexer_next_token(&peek_lex); /* first token inside '(' */
      bool has_arrow_inside = false;
      int peek_depth = 0;
      while (peek_tok.type != TOK_RPAREN && peek_tok.type != TOK_EOF) {
        if (peek_tok.type == TOK_LPAREN)
          peek_depth++;
        if (peek_tok.type == TOK_RPAREN && peek_depth > 0)
          peek_depth--;
        if (peek_tok.type == TOK_ARROW && peek_depth == 0) {
          has_arrow_inside = true;
          free(peek_tok.value);
          break;
        }
        free(peek_tok.value);
        peek_tok = lexer_next_token(&peek_lex);
      }
      if (!has_arrow_inside)
        free(peek_tok.value);

      bool is_type_only = false;
      if (!has_arrow_inside) {
        Lexer tmp_lex2 = *p->lexer;
        Token tmp_tok2 = lexer_next_token(&tmp_lex2);
        if (tmp_tok2.type == TOK_SYMBOL && tmp_tok2.value &&
            ((tmp_tok2.value[0] >= 'A' && tmp_tok2.value[0] <= 'Z') ||
             (tmp_tok2.value[1] == '\0' && tmp_tok2.value[0] >= 'a' &&
              tmp_tok2.value[0] <= 'z'))) {
          Lexer scan_lex = tmp_lex2;
          Token scan_tok = lexer_next_token(&scan_lex);
          bool has_colon = false;
          int sdepth = 0;
          while (!(scan_tok.type == TOK_RPAREN && sdepth == 0) &&
                 scan_tok.type != TOK_EOF) {
            if (scan_tok.type == TOK_LPAREN)
              sdepth++;
            if (scan_tok.type == TOK_RPAREN)
              sdepth--;
            if (scan_tok.type == TOK_COLON ||
                (scan_tok.type == TOK_SYMBOL && scan_tok.value &&
                 strcmp(scan_tok.value, "::") == 0))
              has_colon = true;
            free(scan_tok.value);
            scan_tok = lexer_next_token(&scan_lex);
          }
          free(scan_tok.value);
          if (!has_colon)
            is_type_only = true;
        }
        free(tmp_tok2.value);
      }

      if (has_arrow_inside || is_type_only) {
        /* Parenthesized arrow type e.g. (Int -> Int) or tuple type e.g. (Int
         * Int) Consume the whole (...) and build a type string from its
         * contents. */
        p->current = lexer_next_token(p->lexer); /* skip '(' */
        char type_buf[512] = {0};
        int depth = 0;
        while (!(p->current.type == TOK_RPAREN && depth == 0) &&
               p->current.type != TOK_EOF) {
          if (p->current.type == TOK_LPAREN)
            depth++;
          if (p->current.type == TOK_RPAREN)
            depth--;
          const char *tok_str =
              p->current.value ? p->current.value
                               : (p->current.type == TOK_ARROW ? "->" : NULL);
          if (tok_str) {
            if (type_buf[0])
              strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
            strncat(type_buf, tok_str, sizeof(type_buf) - strlen(type_buf) - 1);
          }
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_RPAREN)
          p->current = lexer_next_token(p->lexer); /* skip ')' */

        if (count >= capacity) {
          capacity = capacity == 0 ? 4 : capacity * 2;
          params = realloc(params, sizeof(ASTParam) * capacity);
        }
        char gen_name[32];
        snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
        char fn_type_buf[560];
        if (has_arrow_inside) {
          snprintf(fn_type_buf, sizeof(fn_type_buf), "Fn :: (%s)", type_buf);
        } else {
          snprintf(fn_type_buf, sizeof(fn_type_buf), "(%s)", type_buf);
        }
        params[count].name = my_strdup(gen_name);
        params[count].type_name = my_strdup(fn_type_buf);
        params[count].is_rest = false;
        params[count].is_anon = true;
        count++;
      } else {
        /* (name) or (name :: Type) — existing behaviour */
        p->current = lexer_next_token(p->lexer);
        ASTParam param = parse_one_param(p, TOK_RPAREN, false);
        if (p->current.type != TOK_RPAREN)
          READER_ERROR_ID(MON_DIAG_FUNCTION_SIGNATURE_CLOSE_MISSING,
                          p->current.line, p->current.column,
                          "Expected ')' after parameter");
        p->current = lexer_next_token(p->lexer);
        if (count >= capacity) {
          capacity = capacity == 0 ? 4 : capacity * 2;
          params = realloc(params, sizeof(ASTParam) * capacity);
        }

        if (param.type_name == NULL) {
          char gen_name[32];
          snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
          char tbuf[64];
          snprintf(tbuf, sizeof(tbuf), "(%s)", param.name);
          free(param.name);
          param.name = my_strdup(gen_name);
          param.type_name = my_strdup(tbuf);
          param.is_anon = true;
        } else {
          param.is_anon = false;
        }

        params[count++] = param;
      }
    } else if (p->current.type == TOK_ARROW ||
               p->current.type == TOK_EFFECT_ARROW) {
      if (p->current.type == TOK_EFFECT_ARROW) {
        has_effect_arrows = true;
        if (count > 0) {
          free(params[count - 1].effect_name);
          params[count - 1].effect_name = my_strdup(p->current.value);
        } else {
          free(nullary_effect_name);
          nullary_effect_name = my_strdup(p->current.value);
        }
      }
      p->current = lexer_next_token(p->lexer);

      if (p->current.type == TOK_SYMBOL) {
        /* Peek ahead to see if another '->' follows before ')' */
        Lexer peek_lex = *p->lexer;
        Token peek_tok = lexer_next_token(&peek_lex);
        bool has_more_arrow =
            (peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW);
        bool is_explicit_param =
            (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
             strcmp(peek_tok.value, "::") == 0);
        free(peek_tok.value);

        if (is_explicit_param) {
          continue;
        }

        if (has_more_arrow) {
          /* Not the final return type — treat as param.
           * Lowercase = named param with inferred type (e.g. val).
           * Uppercase = anonymous typed param (e.g. Int).        */
          if (count >= capacity) {
            capacity = capacity == 0 ? 4 : capacity * 2;
            params = realloc(params, sizeof(ASTParam) * capacity);
          }
          /* Single lowercase letter (a, b, c) = type variable → anonymous.
           * Multi-char lowercase (val, xs, acc) = parameter name → named. */
          bool is_type_only =
              (p->current.value[0] >= 'A' && p->current.value[0] <= 'Z') ||
              (p->current.value[0] == '*') || (p->current.value[1] == '\0');
          if (is_type_only) {
            char gen_name[32];
            snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
            params[count].name = my_strdup(gen_name);
            params[count].type_name = expand_ptr_type(p->current.value);
            params[count].is_anon = true;
          } else {
            params[count].name = my_strdup(p->current.value);
            params[count].type_name = NULL;
            params[count].is_anon = false;
          }
          params[count].is_rest = false;
          count++;
          p->current = lexer_next_token(p->lexer);
        } else {
          /* Final return type. Consume one complete type expression.
           * Bracketed collection types are valid inside return types,
           * for example: Maybe [a]. */
          char type_buf[512] = {0};
          int paren_depth = 0;
          int bracket_depth = 0;
          while (p->current.type != TOK_EOF) {
            if (paren_depth == 0 && bracket_depth == 0 &&
                (p->current.type == TOK_RPAREN ||
                 p->current.type == TOK_ARROW ||
                 p->current.type == TOK_EFFECT_ARROW ||
                 (p->current.type == TOK_SYMBOL && p->current.value &&
                  strcmp(p->current.value, "where") == 0))) {
              break;
            }

            const char *tok_str =
                p->current.value ? p->current.value
                                 : (p->current.type == TOK_ARROW      ? "->"
                                    : p->current.type == TOK_LPAREN   ? "("
                                    : p->current.type == TOK_RPAREN   ? ")"
                                    : p->current.type == TOK_LBRACKET ? "["
                                    : p->current.type == TOK_RBRACKET ? "]"
                                    : p->current.type == TOK_LBRACE   ? "{"
                                    : p->current.type == TOK_RBRACE   ? "}"
                                                                      : NULL);
            if (tok_str) {
              bool no_space_before = (p->current.type == TOK_RBRACKET ||
                                      p->current.type == TOK_RPAREN);
              bool no_space_after_prev = false;
              size_t cur_len = strlen(type_buf);
              if (cur_len > 0) {
                char prev = type_buf[cur_len - 1];
                no_space_after_prev = (prev == '[' || prev == '(');
              }
              if (type_buf[0] && !no_space_before && !no_space_after_prev) {
                strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
              }
              strncat(type_buf, tok_str,
                      sizeof(type_buf) - strlen(type_buf) - 1);
            }

            if (p->current.type == TOK_LPAREN) {
              paren_depth++;
            } else if (p->current.type == TOK_RPAREN && paren_depth > 0) {
              paren_depth--;
            } else if (p->current.type == TOK_LBRACKET) {
              bracket_depth++;
            } else if (p->current.type == TOK_RBRACKET && bracket_depth > 0) {
              bracket_depth--;
            }

            p->current = lexer_next_token(p->lexer);
          }
          free(ret_type);
          ret_type = my_strdup(type_buf);
        }
      } else if (p->current.type == TOK_LBRACE) {
        /* Anonymous finite type in a signature: {Red, Amber, Green}.
         * Its canonical spelling is also its structural registry key,
         * so equal set expressions share one type without inventing a
         * nominal compiler-owned declaration. */
        free(ret_type);
        ret_type = parse_anonymous_finite_type(p);
      } else if (p->current.type == TOK_STRING) {
        /* A quoted type literal carries the type expression in its contents:
         * `"a"` is the same type variable as `a`, and `"Int"` is `Int`. */
        Lexer peek_lex = *p->lexer;
        Token peek_tok = lexer_next_token(&peek_lex);
        bool has_more_arrow =
            peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW;
        free(peek_tok.value);
        if (has_more_arrow) {
          if (count >= capacity) {
            capacity = capacity == 0 ? 4 : capacity * 2;
            params = realloc(params, sizeof(ASTParam) * capacity);
          }
          char gen_name[32];
          snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
          params[count].name = my_strdup(gen_name);
          params[count].type_name =
              my_strdup(p->current.value ? p->current.value : "");
          params[count].is_rest = false;
          params[count].is_anon = true;
          count++;
        } else {
          free(ret_type);
          ret_type = my_strdup(p->current.value ? p->current.value : "");
        }
        p->current = lexer_next_token(p->lexer);
      } else if (p->current.type == TOK_LBRACKET) {
        /* Type is [a] or [Int] etc. — peek past the [...] to check
         * if another '->' follows, determining param vs return type. */
        Lexer peek_lex = *p->lexer;
        Token peek_tok = p->current; /* current is '[' */
        /* Skip past the bracketed type to find the next '->' */
        peek_tok = lexer_next_token(&peek_lex); /* 'a' or type inside */

        bool is_explicit_param = false;
        if (peek_tok.type == TOK_SYMBOL) {
          Lexer tmp_lex = peek_lex;
          Token tmp_tok = lexer_next_token(&tmp_lex);
          if ((tmp_tok.type == TOK_SYMBOL && tmp_tok.value &&
               strcmp(tmp_tok.value, "::") == 0) ||
              tmp_tok.type == TOK_COLON)
            is_explicit_param = true;
          if (tmp_tok.type == TOK_ARROW || tmp_tok.type == TOK_EFFECT_ARROW)
            is_explicit_param = true;
          free(tmp_tok.value);
        }

        int peek_bracket_depth = 1;
        while (peek_tok.type != TOK_EOF && peek_bracket_depth > 0) {
          if (peek_tok.type == TOK_LBRACKET)
            peek_bracket_depth++;
          else if (peek_tok.type == TOK_RBRACKET)
            peek_bracket_depth--;
          if (peek_bracket_depth == 0)
            break;
          free(peek_tok.value);
          peek_tok = lexer_next_token(&peek_lex);
        }
        free(peek_tok.value);                   /* consume ']' */
        peek_tok = lexer_next_token(&peek_lex); /* token after ']' */
        bool has_more_arrow =
            (peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW);
        free(peek_tok.value);

        if (has_more_arrow && is_explicit_param) {
          continue;
        }

        char type_buf[512] = {0};
        p->current = lexer_next_token(p->lexer); /* skip '[' */
        int bracket_depth = 0;
        while (!(p->current.type == TOK_RBRACKET && bracket_depth == 0) &&
               p->current.type != TOK_EOF) {
          if (p->current.type == TOK_LBRACKET)
            bracket_depth++;
          else if (p->current.type == TOK_RBRACKET && bracket_depth > 0)
            bracket_depth--;
          const char *tok_str = p->current.value
                                    ? p->current.value
                                    : (p->current.type == TOK_ARROW      ? "->"
                                       : p->current.type == TOK_LPAREN   ? "("
                                       : p->current.type == TOK_RPAREN   ? ")"
                                       : p->current.type == TOK_LBRACKET ? "["
                                       : p->current.type == TOK_RBRACKET ? "]"
                                       : p->current.type == TOK_LBRACE   ? "{"
                                       : p->current.type == TOK_RBRACE ? "}"
                                                                       : NULL);
          if (tok_str) {
            if (type_buf[0])
              strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
            strncat(type_buf, tok_str, sizeof(type_buf) - strlen(type_buf) - 1);
          }
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_RBRACKET) {
          p->current = lexer_next_token(p->lexer); /* skip ']' */
        }
        char arr_type_buf[560];
        snprintf(arr_type_buf, sizeof(arr_type_buf), "[%s]", type_buf);

        if (has_more_arrow) {
          if (count >= capacity) {
            capacity = capacity == 0 ? 4 : capacity * 2;
            params = realloc(params, sizeof(ASTParam) * capacity);
          }
          char gen_name[32];
          snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
          params[count].name = my_strdup(gen_name);
          params[count].type_name = my_strdup(arr_type_buf);
          params[count].is_rest = false;
          params[count].is_anon = true;
          count++;
        } else {
          free(ret_type);
          ret_type = my_strdup(arr_type_buf);
        }
      } else if (p->current.type == TOK_LPAREN) {
        /* Type is (a) or (Int) etc. — peek past the (...) to check
         * if another '->' follows, determining param vs return type. */
        Lexer peek_lex = *p->lexer;
        Token peek_tok = p->current; /* current is '(' */

        bool has_arrow_inside = false;
        int peek_depth = 0;
        while (peek_tok.type != TOK_EOF) {
          if (peek_tok.type == TOK_LPAREN)
            peek_depth++;
          if (peek_tok.type == TOK_RPAREN)
            peek_depth--;
          if ((peek_tok.type == TOK_ARROW ||
               peek_tok.type == TOK_EFFECT_ARROW) &&
              peek_depth == 1)
            has_arrow_inside = true;
          if (peek_depth == 0 && peek_tok.type != TOK_LPAREN)
            break;
          free(peek_tok.value);
          peek_tok = lexer_next_token(&peek_lex);
        }
        free(peek_tok.value);                   /* consume ')' */
        peek_tok = lexer_next_token(&peek_lex); /* token after ')' */
        bool has_postfix_optional = peek_tok.type == TOK_SYMBOL &&
                                    peek_tok.value &&
                                    strcmp(peek_tok.value, "?") == 0;
        if (has_postfix_optional) {
          free(peek_tok.value);
          peek_tok = lexer_next_token(&peek_lex);
        }
        bool has_more_arrow =
            (peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW);
        free(peek_tok.value);

        bool is_explicit_param = false;
        Lexer tmp_lex = *p->lexer;
        Token tmp_tok = lexer_next_token(&tmp_lex);
        if (tmp_tok.type == TOK_SYMBOL) {
          Token tmp_tok2 = lexer_next_token(&tmp_lex);
          if ((tmp_tok2.type == TOK_SYMBOL && tmp_tok2.value &&
               strcmp(tmp_tok2.value, "::") == 0) ||
              tmp_tok2.type == TOK_COLON)
            is_explicit_param = true;
          if (tmp_tok2.type == TOK_ARROW || tmp_tok2.type == TOK_EFFECT_ARROW)
            is_explicit_param = true;
          free(tmp_tok2.value);
        }
        free(tmp_tok.value);

        if (has_more_arrow && is_explicit_param) {
          continue;
        }

        p->current = lexer_next_token(p->lexer); /* skip '(' */
        char type_buf[512] = {0};
        int depth = 0;
        while (!(p->current.type == TOK_RPAREN && depth == 0) &&
               p->current.type != TOK_EOF) {
          if (p->current.type == TOK_LPAREN)
            depth++;
          if (p->current.type == TOK_RPAREN)
            depth--;
          const char *tok_str = p->current.value
                                    ? p->current.value
                                    : (p->current.type == TOK_ARROW      ? "->"
                                       : p->current.type == TOK_LPAREN   ? "("
                                       : p->current.type == TOK_RPAREN   ? ")"
                                       : p->current.type == TOK_LBRACKET ? "["
                                       : p->current.type == TOK_RBRACKET ? "]"
                                       : p->current.type == TOK_LBRACE   ? "{"
                                       : p->current.type == TOK_RBRACE ? "}"
                                                                       : NULL);
          if (tok_str) {
            if (type_buf[0])
              strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
            strncat(type_buf, tok_str, sizeof(type_buf) - strlen(type_buf) - 1);
          }
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_RPAREN)
          p->current = lexer_next_token(p->lexer); /* skip ')' */

        if (has_postfix_optional && p->current.type == TOK_SYMBOL &&
            p->current.value && strcmp(p->current.value, "?") == 0)
          p->current = lexer_next_token(p->lexer);

        if (has_more_arrow) {
          if (count >= capacity) {
            capacity = capacity == 0 ? 4 : capacity * 2;
            params = realloc(params, sizeof(ASTParam) * capacity);
          }
          char gen_name[32];
          snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
          params[count].name = my_strdup(gen_name);
          if (has_arrow_inside) {
            char fn_type_buf[560];
            snprintf(fn_type_buf, sizeof(fn_type_buf), "Fn :: (%s)", type_buf);
            params[count].type_name = my_strdup(fn_type_buf);
          } else {
            if (has_postfix_optional) {
              char optional_buf[560];
              snprintf(optional_buf, sizeof(optional_buf), "(%s)?", type_buf);
              params[count].type_name = my_strdup(optional_buf);
            } else {
              params[count].type_name = my_strdup(type_buf);
            }
          }
          params[count].is_rest = false;
          params[count].is_anon = true;
          count++;
        } else {
          free(ret_type);
          if (has_arrow_inside) {
            char fn_type_buf[560];
            snprintf(fn_type_buf, sizeof(fn_type_buf), "Fn :: (%s)", type_buf);
            ret_type = my_strdup(fn_type_buf);
          } else {
            char tup_type_buf[560];
            snprintf(tup_type_buf, sizeof(tup_type_buf), "(%s)", type_buf);
            ret_type = my_strdup(tup_type_buf);
          }
          if (has_postfix_optional) {
            size_t n = strlen(ret_type);
            ret_type = realloc(ret_type, n + 2);
            ret_type[n] = '?';
            ret_type[n + 1] = '\0';
          }
          /* Postfix optionality belongs to the parenthesized return
           * type.  Leaving `?` in the token stream makes the outer
           * signature loop manufacture an extra anonymous
           * parameter instead: `A -> (B, C)?` became
           * `A -> (B, C) -> ?`. */
          if (!has_postfix_optional && p->current.type == TOK_SYMBOL &&
              p->current.value && strcmp(p->current.value, "?") == 0) {
            size_t n = strlen(ret_type);
            char *optional = malloc(n + 2);
            memcpy(optional, ret_type, n);
            optional[n] = '?';
            optional[n + 1] = '\0';
            free(ret_type);
            ret_type = optional;
            p->current = lexer_next_token(p->lexer);
          }
        }
      }
    } else if (p->current.type == TOK_STRING) {
      /* Quoted type literals use the same type-name grammar as symbols, but
       * retain their complete contents instead of the one-character type-var
       * heuristic used for bare names. */
      Lexer peek_lex = *p->lexer;
      Token peek_tok = lexer_next_token(&peek_lex);
      bool has_more_arrow =
          peek_tok.type == TOK_ARROW || peek_tok.type == TOK_EFFECT_ARROW;
      free(peek_tok.value);
      if (has_more_arrow) {
        if (count >= capacity) {
          capacity = capacity == 0 ? 4 : capacity * 2;
          params = realloc(params, sizeof(ASTParam) * capacity);
        }
        char gen_name[32];
        snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
        params[count].name = my_strdup(gen_name);
        params[count].type_name =
            my_strdup(p->current.value ? p->current.value : "");
        params[count].is_rest = false;
        params[count].is_anon = true;
        count++;
      } else {
        free(ret_type);
        ret_type = my_strdup(p->current.value ? p->current.value : "");
      }
      p->current = lexer_next_token(p->lexer);

    } else if (p->current.type == TOK_SYMBOL) {

      Lexer annotation_lookahead = *p->lexer;
      Token annotation_token = lexer_next_token(&annotation_lookahead);
      bool has_named_annotation =
          annotation_token.type == TOK_COLON ||
          annotation_token.type == TOK_LBRACKET ||
          (p->current.value && strchr(p->current.value, ':') != NULL) ||
          (annotation_token.type == TOK_SYMBOL && annotation_token.value &&
           strcmp(annotation_token.value, "::") == 0);
      free(annotation_token.value);
      if (has_named_annotation) {
        if (count >= capacity) {
          capacity = capacity == 0 ? 4 : capacity * 2;
          params = realloc(params, sizeof(ASTParam) * capacity);
        }
        params[count++] = parse_one_param(p, TOK_RPAREN, true);
        continue;
      }

      /* Bare symbol NOT after -> — could be a named param or an
       * anonymous typed param (uppercase = type only, e.g. Int).  */
      char *sym = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
      if (count >= capacity) {
        capacity = capacity == 0 ? 4 : capacity * 2;
        params = realloc(params, sizeof(ASTParam) * capacity);
      }
      /* Heuristic: starts with uppercase -> type-only anonymous param */
      bool is_type_only = is_arrow_sig || (sym[0] >= 'A' && sym[0] <= 'Z');
      if (is_type_only) {
        char gen_name[32];
        snprintf(gen_name, sizeof(gen_name), "__p_%d", count);
        params[count].name = my_strdup(gen_name);
        params[count].type_name = expand_ptr_type(sym);
        free(sym);
        params[count].is_rest = false;
        params[count].is_anon = true;
      } else {
        params[count].name = sym;
        /* Bare lowercase param — assign fresh type variable */
        char tvar[8];
        snprintf(tvar, sizeof(tvar), "%c", 'a' + (g_typevar_counter++ % 26));
        params[count].type_name = my_strdup(tvar);
        params[count].is_rest = false;
        params[count].is_anon = false;
      }
      count++;

    } else {
      READER_ERROR_ID(MON_DIAG_INVALID_FUNCTION_SIGNATURE_PARAMETER,
                      p->current.line, p->current.column,
                      "Unexpected token in function signature");
    }
  }

  // Consume optional `-> ReturnType` that follows the last parameter
  // (common when the last param is a rest param and the loop broke early)
  if (p->current.type == TOK_ARROW || p->current.type == TOK_EFFECT_ARROW) {
    if (p->current.type == TOK_EFFECT_ARROW) {
      has_effect_arrows = true;
      if (count > 0) {
        free(params[count - 1].effect_name);
        params[count - 1].effect_name = my_strdup(p->current.value);
      } else {
        free(nullary_effect_name);
        nullary_effect_name = my_strdup(p->current.value);
      }
    }
    p->current = lexer_next_token(p->lexer);

    bool has_arrow_inside = false;
    bool is_parenthesized = false;

    if (p->current.type == TOK_LPAREN) {
      is_parenthesized = true;
      Lexer peek_lex = *p->lexer;
      Token peek_tok = lexer_next_token(&peek_lex);
      int peek_depth = 0;
      while (peek_tok.type != TOK_RPAREN && peek_tok.type != TOK_EOF) {
        if (peek_tok.type == TOK_LPAREN)
          peek_depth++;
        if (peek_tok.type == TOK_RPAREN && peek_depth > 0)
          peek_depth--;
        if (peek_tok.type == TOK_ARROW && peek_depth == 0) {
          has_arrow_inside = true;
          free(peek_tok.value);
          break;
        }
        free(peek_tok.value);
        peek_tok = lexer_next_token(&peek_lex);
      }
      if (!has_arrow_inside)
        free(peek_tok.value);
    }

    if (is_parenthesized) {
      p->current = lexer_next_token(p->lexer); /* skip '(' */
      char type_buf[512] = {0};
      int depth = 0;
      while (!(p->current.type == TOK_RPAREN && depth == 0) &&
             p->current.type != TOK_EOF) {
        if (p->current.type == TOK_LPAREN)
          depth++;
        if (p->current.type == TOK_RPAREN)
          depth--;
        const char *tok_str =
            p->current.value ? p->current.value
                             : (p->current.type == TOK_ARROW ? "->" : NULL);
        if (tok_str) {
          size_t cur_len = strlen(type_buf);
          size_t tok_len = strlen(tok_str);
          if (cur_len > 0 && cur_len + 1 < sizeof(type_buf)) {
            type_buf[cur_len++] = ' ';
            type_buf[cur_len] = '\0';
          }
          if (cur_len + tok_len < sizeof(type_buf)) {
            memcpy(type_buf + cur_len, tok_str, tok_len + 1);
          }
        }
        p->current = lexer_next_token(p->lexer);
      }
      if (p->current.type == TOK_RPAREN) {
        p->current = lexer_next_token(p->lexer); /* skip ')' */
      }
      free(ret_type);
      char wrapped[560];
      snprintf(wrapped, sizeof(wrapped), "(%s)", type_buf);
      ret_type = my_strdup(wrapped);
    } else {
      char type_buf[512] = {0};
      int depth = 0;
      while (p->current.type != TOK_EOF) {
        if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
            p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE)
          depth++;
        if ((p->current.type == TOK_RPAREN || p->current.type == TOK_RBRACKET ||
             p->current.type == TOK_RBRACE) &&
            depth > 0)
          depth--;

        if (depth == 0 &&
            (p->current.type == TOK_RPAREN || p->current.type == TOK_ARROW ||
             (p->current.type == TOK_SYMBOL && p->current.value &&
              strcmp(p->current.value, "where") == 0)))
          break;

        const char *tok_str =
            p->current.value ? p->current.value
                             : (p->current.type == TOK_ARROW ? "->" : NULL);
        if (tok_str) {
          if (type_buf[0])
            strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
          strncat(type_buf, tok_str, sizeof(type_buf) - strlen(type_buf) - 1);
        }
        p->current = lexer_next_token(p->lexer);
      }
      free(ret_type);
      if (type_buf[0] != '\0') {
        ret_type = my_strdup(type_buf);
      }
    }
  }

  char **qualifier_rows = NULL;
  char **qualifier_traits = NULL;
  size_t qualifier_count = 0;
  if (p->current.type == TOK_SYMBOL && p->current.value &&
      strcmp(p->current.value, "where") == 0) {
    p->current = lexer_next_token(p->lexer);
    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
      if (p->current.type != TOK_SYMBOL || !p->current.value ||
          strcmp(p->current.value, ",") == 0 ||
          strcmp(p->current.value, "and") == 0)
        READER_ERROR_ID(MON_DIAG_EFFECT_ROW_NAME_REQUIRED, p->current.line,
                        p->current.column,
                        "expected effect row name after 'where'");
      char *row = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
      if (p->current.type != TOK_SYMBOL || !p->current.value ||
          strcmp(p->current.value, "has") != 0)
        READER_ERROR_ID(MON_DIAG_EFFECT_ROW_HAS_REQUIRED, p->current.line,
                        p->current.column,
                        "expected 'has' after effect row '%s'", row);
      p->current = lexer_next_token(p->lexer);
      if (p->current.type != TOK_SYMBOL || !p->current.value)
        READER_ERROR_ID(MON_DIAG_EFFECT_TRAIT_NAME_REQUIRED, p->current.line,
                        p->current.column, "expected trait name after '%s has'",
                        row);
      char *trait = my_strdup(p->current.value);
      char **grown_rows = realloc(qualifier_rows, (qualifier_count + 1) *
                                                      sizeof(*qualifier_rows));
      char **grown_traits = realloc(
          qualifier_traits, (qualifier_count + 1) * sizeof(*qualifier_traits));
      if (!row || !trait || !grown_rows || !grown_traits)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                        p->current.column,
                        "out of memory while parsing effect qualification");
      qualifier_rows = grown_rows;
      qualifier_traits = grown_traits;
      qualifier_rows[qualifier_count] = row;
      qualifier_traits[qualifier_count] = trait;
      qualifier_count++;
      p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_SYMBOL && p->current.value &&
          (strcmp(p->current.value, ",") == 0 ||
           strcmp(p->current.value, "and") == 0)) {
        p->current = lexer_next_token(p->lexer);
        continue;
      }
      break;
    }
  }

  if (p->current.type != TOK_RPAREN)
    READER_ERROR_ID(MON_DIAG_FUNCTION_SIGNATURE_CLOSE_MISSING, p->current.line,
                    p->current.column,
                    "Expected ')' to close function signature");
  p->current = lexer_next_token(p->lexer);

  /* Preserve the effect on a zero-argument signature in the return-type
   * spelling consumed by HM/codegen.  `[] -io-> T` therefore elaborates to
   * the same semantic type as the surface `IO T` sugar, without creating a
   * value parameter. */
  if (count == 0 && nullary_effect_name && ret_type) {
    size_t effect_len = strlen(nullary_effect_name);
    size_t ret_len = strlen(ret_type);
    char *effect_ret = malloc(effect_len + ret_len + 5);
    if (!effect_ret)
      reader_error_at_id(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                         p->current.column, p->current.column,
                         "out of memory while parsing effect signature");
    snprintf(effect_ret, effect_len + ret_len + 5, "-%s-> %s",
             nullary_effect_name, ret_type);
    free(ret_type);
    ret_type = effect_ret;
  }
  free(nullary_effect_name);

  /* Elaborate scoped type syntax while the declaration's source scope is
   * active. Inference may happen after that reader scope has been popped. */
  for (int i = 0; i < count; ++i) {
    if (!params[i].type_name)
      continue;
    char *expanded = reader_type_syntax_expand(params[i].type_name);
    if (expanded) {
      free(params[i].type_name);
      params[i].type_name = expanded;
    }
  }
  if (ret_type) {
    char *expanded = reader_type_syntax_expand(ret_type);
    if (expanded) {
      free(ret_type);
      ret_type = expanded;
    }
  }

  *out_params = params;
  *out_count = count;
  *out_return_type = ret_type;
  if (out_implicit_count)
    *out_implicit_count = implicit_count;
  if (out_has_effect_arrows)
    *out_has_effect_arrows = has_effect_arrows;
  *out_qualifier_rows = qualifier_rows;
  *out_qualifier_traits = qualifier_traits;
  *out_qualifier_count = qualifier_count;
}

static void reader_structural_type_free(ReaderStructuralType *type) {
  if (!type)
    return;
  free(type->name);
  reader_structural_type_free(type->left);
  reader_structural_type_free(type->right);
  free(type);
}

static void reader_structural_skip_space(const char **cursor) {
  while (**cursor == ' ' || **cursor == '\t' || **cursor == '\n')
    (*cursor)++;
}

static ReaderStructuralType *reader_structural_parse_type(const char **cursor) {
  reader_structural_skip_space(cursor);
  if (**cursor == '(') {
    (*cursor)++;
    reader_structural_skip_space(cursor);
    if (**cursor == ')') {
      (*cursor)++;
      ReaderStructuralType *unit = calloc(1, sizeof(*unit));
      if (unit)
        unit->kind = STRUCTURAL_TYPE_UNIT;
      return unit;
    }
    ReaderStructuralType *grouped = reader_structural_parse_type(cursor);
    reader_structural_skip_space(cursor);
    if (**cursor != ')') {
      reader_structural_type_free(grouped);
      return NULL;
    }
    (*cursor)++;
    return grouped;
  }

  const char *start = *cursor;
  while ((**cursor >= 'a' && **cursor <= 'z') ||
         (**cursor >= 'A' && **cursor <= 'Z') ||
         (**cursor >= '0' && **cursor <= '9') || **cursor == '_' ||
         **cursor == '\'' || **cursor == '-') {
    (*cursor)++;
  }
  if (*cursor == start)
    return NULL;
  size_t length = (size_t)(*cursor - start);
  ReaderStructuralType *type = calloc(1, sizeof(*type));
  if (!type)
    return NULL;

  if (length == 7 && strncmp(start, "Product", length) == 0) {
    type->kind = STRUCTURAL_TYPE_PRODUCT;
    type->left = reader_structural_parse_type(cursor);
    type->right = type->left ? reader_structural_parse_type(cursor) : NULL;
    if (!type->left || !type->right) {
      reader_structural_type_free(type);
      return NULL;
    }
  } else if (length == 4 && strncmp(start, "Solo", length) == 0) {
    type->kind = STRUCTURAL_TYPE_SOLO;
    type->left = reader_structural_parse_type(cursor);
    if (!type->left) {
      reader_structural_type_free(type);
      return NULL;
    }
  } else if (length == 4 && strncmp(start, "Unit", length) == 0) {
    type->kind = STRUCTURAL_TYPE_UNIT;
  } else if (start[0] >= 'a' && start[0] <= 'z') {
    type->kind = STRUCTURAL_TYPE_VARIABLE;
    type->name = strndup(start, length);
    if (!type->name) {
      free(type);
      return NULL;
    }
  } else {
    free(type);
    return NULL;
  }
  return type;
}

static ReaderStructuralType *reader_structural_type_parse(const char *text) {
  if (!text || !*text)
    return NULL;
  const char *cursor = text;
  ReaderStructuralType *type = reader_structural_parse_type(&cursor);
  reader_structural_skip_space(&cursor);
  if (*cursor) {
    reader_structural_type_free(type);
    return NULL;
  }
  return type;
}

static bool reader_structural_collect_leaves(const ReaderStructuralType *type,
                                             ReaderStructuralLeaf **leaves,
                                             size_t *leaf_count,
                                             size_t *leaf_capacity) {
  if (type->kind == STRUCTURAL_TYPE_UNIT)
    return true;
  if (type->kind == STRUCTURAL_TYPE_PRODUCT)
    return reader_structural_collect_leaves(type->left, leaves, leaf_count,
                                            leaf_capacity) &&
           reader_structural_collect_leaves(type->right, leaves, leaf_count,
                                            leaf_capacity);
  if (type->kind == STRUCTURAL_TYPE_SOLO)
    return reader_structural_collect_leaves(type->left, leaves, leaf_count,
                                            leaf_capacity);
  if (*leaf_count == *leaf_capacity) {
    size_t capacity = *leaf_capacity ? *leaf_capacity * 2 : 8;
    ReaderStructuralLeaf *grown = realloc(*leaves, capacity * sizeof(*grown));
    if (!grown)
      return false;
    *leaves = grown;
    *leaf_capacity = capacity;
  }
  char name[64];
  snprintf(name, sizeof(name), "__tuple_synth_%zu", *leaf_count);
  ReaderStructuralLeaf *leaf = &(*leaves)[(*leaf_count)++];
  leaf->name = strdup(name);
  leaf->type_name = strdup(type->name);
  return leaf->name && leaf->type_name;
}

static ASTPattern reader_structural_pattern(const ReaderStructuralType *type,
                                            size_t *leaf_count) {
  ASTPattern pattern = {0};
  if (type->kind == STRUCTURAL_TYPE_UNIT) {
    pattern.kind = PAT_WILDCARD;
  } else if (type->kind == STRUCTURAL_TYPE_VARIABLE) {
    pattern.kind = PAT_VAR;
    char name[64];
    snprintf(name, sizeof(name), "__tuple_synth_%zu", (*leaf_count)++);
    pattern.var_name = strdup(name);
  } else {
    pattern.kind = PAT_CONSTRUCTOR;
    pattern.var_name =
        strdup(type->kind == STRUCTURAL_TYPE_PRODUCT ? "Product" : "SoloValue");
    pattern.ctor_field_count = type->kind == STRUCTURAL_TYPE_PRODUCT ? 2 : 1;
    pattern.ctor_fields =
        calloc((size_t)pattern.ctor_field_count, sizeof(*pattern.ctor_fields));
    if (pattern.ctor_fields) {
      pattern.ctor_fields[0] =
          reader_structural_pattern(type->left, leaf_count);
      if (pattern.ctor_field_count == 2)
        pattern.ctor_fields[1] =
            reader_structural_pattern(type->right, leaf_count);
    }
  }
  return pattern;
}

static bool reader_structural_pattern_valid(const ASTPattern *pattern) {
  if (!pattern)
    return false;
  if (pattern->kind == PAT_WILDCARD)
    return true;
  if (pattern->kind == PAT_VAR)
    return pattern->var_name != NULL;
  if (pattern->kind != PAT_CONSTRUCTOR || !pattern->var_name ||
      pattern->ctor_field_count < 1 || !pattern->ctor_fields)
    return false;
  for (int i = 0; i < pattern->ctor_field_count; i++)
    if (!reader_structural_pattern_valid(&pattern->ctor_fields[i]))
      return false;
  return true;
}

static AST *reader_structural_build_term(const ReaderStructuralType *type,
                                         ReaderStructuralLeaf *leaves,
                                         size_t leaf_count, bool *valid) {
  if (type->kind == STRUCTURAL_TYPE_UNIT)
    return ast_new_list();
  if (type->kind == STRUCTURAL_TYPE_VARIABLE) {
    size_t match = 0;
    size_t matched_index = 0;
    for (size_t i = 0; i < leaf_count; i++) {
      if (strcmp(type->name, leaves[i].type_name) == 0) {
        match++;
        matched_index = i;
      }
    }
    if (match != 1) {
      *valid = false;
      return NULL;
    }
    return ast_new_symbol(leaves[matched_index].name);
  }

  AST *term = ast_new_list();
  ast_list_append(term, ast_new_symbol(type->kind == STRUCTURAL_TYPE_PRODUCT
                                           ? "Product"
                                           : "SoloValue"));
  AST *left =
      reader_structural_build_term(type->left, leaves, leaf_count, valid);
  if (!left) {
    ast_free(term);
    return NULL;
  }
  ast_list_append(term, left);
  if (type->kind == STRUCTURAL_TYPE_PRODUCT) {
    AST *right =
        reader_structural_build_term(type->right, leaves, leaf_count, valid);
    if (!right) {
      ast_free(term);
      return NULL;
    }
    ast_list_append(term, right);
  }
  return term;
}

static AST *reader_synthesize_structural_method(const char *signature,
                                                const char *return_type,
                                                ASTParam *params,
                                                int param_count,
                                                AST **pattern_match) {
  if (!signature || !return_type || strstr(signature, "=>") ||
      param_count < 1 || !pattern_match)
    return NULL;
  *pattern_match = NULL;

  ReaderStructuralType **input_types =
      calloc((size_t)param_count, sizeof(*input_types));
  ASTPattern *patterns = calloc((size_t)param_count, sizeof(*patterns));
  ReaderStructuralLeaf *leaves = NULL;
  size_t leaf_count = 0, leaf_capacity = 0;
  ReaderStructuralType *result_type = NULL;
  AST *result = NULL;
  AST *pm = NULL;
  bool valid = input_types && patterns;

  for (int i = 0; valid && i < param_count; i++) {
    input_types[i] = reader_structural_type_parse(params[i].type_name);
    valid = input_types[i] &&
            reader_structural_collect_leaves(input_types[i], &leaves,
                                             &leaf_count, &leaf_capacity);
  }
  if (valid)
    result_type = reader_structural_type_parse(return_type);
  valid = valid && result_type;
  size_t pattern_leaf_count = 0;
  for (int i = 0; valid && i < param_count; i++) {
    patterns[i] =
        reader_structural_pattern(input_types[i], &pattern_leaf_count);
    valid = reader_structural_pattern_valid(&patterns[i]);
  }
  if (valid)
    result =
        reader_structural_build_term(result_type, leaves, leaf_count, &valid);

  if (valid) {
    ASTPMatchClause *clauses = calloc(1, sizeof(*clauses));
    if (!clauses) {
      valid = false;
    } else {
      clauses[0].patterns = patterns;
      clauses[0].pattern_count = param_count;
      clauses[0].body = result;
      pm = ast_new_pmatch(clauses, 1);
      *pattern_match = ast_clone(pm);
      result = pmatch_desugar(pm, params, param_count);
    }
  }

  if (pm)
    ast_free(pm);
  else {
    for (int i = 0; i < param_count; i++)
      ast_pattern_free(&patterns[i]);
    free(patterns);
    ast_free(result);
  }
  for (int i = 0; i < param_count; i++)
    reader_structural_type_free(input_types ? input_types[i] : NULL);
  reader_structural_type_free(result_type);
  for (size_t i = 0; i < leaf_count; i++) {
    free(leaves[i].name);
    free(leaves[i].type_name);
  }
  free(leaves);
  free(input_types);
  if (!valid) {
    ast_free(result);
    return NULL;
  }
  return result;
}

static int reader_explicit_source_param_count(const ASTParam *params,
                                              int param_count,
                                              int hidden_prefix_count) {
  int explicit_count = 0;
  for (int i = 0; i < param_count; i++)
    if (i >= hidden_prefix_count && !params[i].is_implicit)
      explicit_count++;
  return explicit_count;
}

static bool reader_pad_implicit_pmatch_patterns(AST *pmatch,
                                                const ASTParam *params,
                                                int param_count,
                                                int hidden_prefix_count) {
  if (!pmatch || pmatch->type != AST_PMATCH || !params || param_count < 0)
    return false;
  for (int clause_index = 0; clause_index < pmatch->pmatch.clause_count;
       clause_index++) {
    ASTPMatchClause *clause = &pmatch->pmatch.clauses[clause_index];
    ASTPattern *patterns = calloc((size_t)param_count, sizeof(*patterns));
    if (!patterns)
      return false;
    int source_index = 0;
    for (int parameter = 0; parameter < param_count; parameter++) {
      if (parameter < hidden_prefix_count || params[parameter].is_implicit) {
        patterns[parameter].kind = PAT_WILDCARD;
      } else if (source_index < clause->pattern_count) {
        patterns[parameter] = clause->patterns[source_index++];
      }
    }
    free(clause->patterns);
    clause->patterns = patterns;
    clause->pattern_count = param_count;
  }
  return true;
}

static AST *parse_lambda(Parser *p) {
  if (p->current.type != TOK_LPAREN) {
    READER_ERROR_ID(MON_DIAG_LAMBDA_PARAMETER_LIST_REQUIRED, p->current.line,
                    p->current.column, "Expected '(' after 'lambda'");
  }
  p->current = lexer_next_token(p->lexer);

  ASTParam *params = NULL;
  int count = 0;
  char *ret_type = NULL;
  bool has_effect_arrows = false;
  char **qualifier_rows = NULL;
  char **qualifier_traits = NULL;
  size_t qualifier_count = 0;
  char *class_context = NULL;
  int implicit_count = 0;
  parse_fn_signature(p, &params, &count, &ret_type, &has_effect_arrows,
                     &class_context, &qualifier_rows, &qualifier_traits,
                     &qualifier_count, &implicit_count);

  char *docstring = NULL;
  if (p->current.type == TOK_STRING) {
    bool has_pmatch = false;
    Lexer peek_lex = *p->lexer;
    Token peek_tok = lexer_next_token(&peek_lex);
    bool has_body = peek_tok.type != TOK_RPAREN && peek_tok.type != TOK_EOF;
    int depth = 0;
    while (!(peek_tok.type == TOK_RPAREN && depth == 0) &&
           peek_tok.type != TOK_EOF && peek_tok.type != TOK_KEYWORD) {
      if (peek_tok.type == TOK_LPAREN || peek_tok.type == TOK_LBRACKET)
        depth++;
      if ((peek_tok.type == TOK_RPAREN || peek_tok.type == TOK_RBRACKET) &&
          depth > 0)
        depth--;
      if (depth == 0 &&
          (peek_tok.type == TOK_ARROW || peek_tok.type == TOK_PIPE ||
           (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
            strcmp(peek_tok.value, "|") == 0))) {
        has_pmatch = true;
        free(peek_tok.value);
        break;
      }
      free(peek_tok.value);
      peek_tok = lexer_next_token(&peek_lex);
    }
    if (!has_pmatch)
      free(peek_tok.value);

    if (!has_pmatch && has_body) {
      docstring = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
    }
  }

  // Collect multiple body expressions — last one is the return value.
  // If the body starts with pmatch clauses (arrow at depth 0 before ')')
  // desugar them into a single if-chain body expression.
  AST **body_exprs = NULL;
  int body_count = 0;
  AST *pattern_match = NULL;

  // Peek ahead to detect pmatch body: look for '->' at depth 0 before ')'
  bool lambda_has_pmatch = false;
  if (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_ARROW) {
      lambda_has_pmatch = true;
    } else {
      /* scan forward from current token */
      int depth = 0;
      /* We need to scan starting from p->current without consuming it.
       * Clone the lexer and scan from there. */
      Lexer scan_lex = *p->lexer;
      Token scan_tok = p->current;
      if (scan_tok.value)
        scan_tok.value = my_strdup(scan_tok.value);
      while (!(scan_tok.type == TOK_RPAREN && depth == 0) &&
             scan_tok.type != TOK_EOF && scan_tok.type != TOK_KEYWORD) {
        if (scan_tok.type == TOK_LPAREN || scan_tok.type == TOK_LBRACKET)
          depth++;
        if ((scan_tok.type == TOK_RPAREN || scan_tok.type == TOK_RBRACKET) &&
            depth > 0)
          depth--;
        if (scan_tok.type == TOK_ARROW && depth == 0) {
          lambda_has_pmatch = true;
          free(scan_tok.value);
          break;
        }
        if ((scan_tok.type == TOK_PIPE ||
             (scan_tok.type == TOK_SYMBOL && scan_tok.value &&
              strcmp(scan_tok.value, "|") == 0)) &&
            depth == 0) {
          lambda_has_pmatch = true;
          free(scan_tok.value);
          break;
        }
        free(scan_tok.value);
        scan_tok = lexer_next_token(&scan_lex);
      }
      if (!lambda_has_pmatch)
        free(scan_tok.value);
    }
  }

  g_scope_depth++;
  int source_param_count = reader_explicit_source_param_count(params, count, 0);
  if (lambda_has_pmatch && source_param_count > 0) {
    /* Clause patterns bind only explicit parameters; prepend erased
     * wildcards for the implicit telescope before lowering the clauses. */
    int pattern_line = p->current.line;
    int pattern_column = p->current.column;
    AST *pm = parse_pmatch_clauses(p, source_param_count);
    pm->line = pattern_line;
    pm->column = pattern_column;
    if (!reader_pad_implicit_pmatch_patterns(pm, params, count, 0))
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, pattern_line,
                      pattern_column,
                      "out of memory padding implicit lambda patterns");
    pmatch_validate_ignored_signature_params(pm, params, count);
    pmatch_rename_anon_params(pm, params, count);
    pattern_match = ast_clone(pm);
    AST *desugared = pmatch_desugar(pm, params, count);
    for (int _i = 0; _i < pm->pmatch.clause_count; _i++) {
      ASTPMatchClause *cl = &pm->pmatch.clauses[_i];
      for (int _j = 0; _j < cl->pattern_count; _j++)
        ast_pattern_free(&cl->patterns[_j]);
      free(cl->patterns);
    }
    free(pm->pmatch.clauses);
    ast_free_shell(pm);
    body_exprs = malloc(sizeof(AST *));
    body_exprs[0] = desugared;
    body_count = 1;
    /* parse_pmatch_clauses stopped at ')' but did NOT consume it.
     * Consume it now — this closes the (lambda ...) form. */
    if (p->current.type == TOK_RPAREN) {
      int close_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      if (desugared)
        desugared->end_column = close_col;
      if (pattern_match)
        pattern_match->end_column = close_col;
    }
  } else {
    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF &&
           p->current.type != TOK_KEYWORD) {
      body_exprs = realloc(body_exprs, sizeof(AST *) * (body_count + 1));
      body_exprs[body_count++] = parse_expr(p);
    }
    /* consume the closing ')' of (lambda ...) */
    int close_col = 0;
    if (p->current.type == TOK_RPAREN) {
      close_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
    }
    if (close_col > 0 && body_count > 0)
      body_exprs[body_count - 1]->end_column = close_col;
  }
  g_scope_depth--;

  if (body_count == 0) {
    READER_ERROR_ID(MON_DIAG_LAMBDA_BODY_REQUIRED, p->current.line,
                    p->current.column, "lambda body cannot be empty");
  }
  AST *body = body_exprs[body_count - 1];

  AST *result = ast_new_lambda(params, count, ret_type, docstring, NULL, false,
                               body, body_exprs, body_count);
  result->lambda.hidden_index_count = implicit_count;
  result->lambda.erased_hidden_index_count = implicit_count;
  result->lambda.has_effect_arrows = has_effect_arrows;
  result->lambda.class_context = class_context;
  result->lambda.effect_qualifier_rows = qualifier_rows;
  result->lambda.effect_qualifier_traits = qualifier_traits;
  result->lambda.effect_qualifier_count = qualifier_count;
  result->lambda.pattern_match = pattern_match;
  if (body && body->end_column > 0)
    result->end_column = body->end_column;
  free(docstring);
  free(ret_type);
  return result;
}

typedef struct {
  char *docstring;
  char *alias_name;
  bool naked;
  bool naked_set;  // whether :naked was explicitly provided
  size_t consumed; // how many items were consumed
} DefineMetadata;

// Scans items[start .. end-1] for optional metadata before the body.
// The LAST item is always the body — we scan everything before it.
/* peek_has_body: scan forward from the current lexer state to decide
 * whether there is a non-metadata, non-closing token before ')'/EOF.
 * Returns true  -> something that looks like a body follows.
 * Returns false -> only metadata keywords / closing paren / EOF follow.
 * Used to distinguish a lone bare string (= body) from a prefix docstring
 * that is followed by a parameter clause or expression body.              */
static bool peek_has_body(Parser *p) {
  Lexer peek_lex = *p->lexer;
  Token peek_tok = p->current;
  if (peek_tok.value)
    peek_tok.value = my_strdup(peek_tok.value);
  int depth = 0;
  while (peek_tok.type != TOK_EOF) {
    if (peek_tok.type == TOK_RPAREN && depth == 0) {
      free(peek_tok.value);
      return false;
    }
    if (peek_tok.type == TOK_LPAREN || peek_tok.type == TOK_LBRACKET ||
        peek_tok.type == TOK_LBRACE || peek_tok.type == TOK_HASH_LBRACE)
      depth++;
    if ((peek_tok.type == TOK_RPAREN || peek_tok.type == TOK_RBRACKET ||
         peek_tok.type == TOK_RBRACE) &&
        depth > 0)
      depth--;
    /* An arrow at depth 0 means a parameter clause or pmatch clause follows */
    if (depth == 0 && peek_tok.type == TOK_ARROW) {
      free(peek_tok.value);
      return true;
    }
    /* A pipe at depth 0 means pmatch clauses follow */
    if (depth == 0 && (peek_tok.type == TOK_PIPE ||
                       (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
                        strcmp(peek_tok.value, "|") == 0))) {
      free(peek_tok.value);
      return true;
    }
    /* A keyword that is NOT a metadata keyword means body follows */
    if (depth == 0 && peek_tok.type == TOK_KEYWORD) {
      bool is_meta = (peek_tok.value && (strcmp(peek_tok.value, "doc") == 0 ||
                                         strcmp(peek_tok.value, "alias") == 0 ||
                                         strcmp(peek_tok.value, "naked") == 0));
      free(peek_tok.value);
      if (!is_meta)
        return true;
      /* skip the metadata keyword and its argument */
      peek_tok = lexer_next_token(&peek_lex);
      if (peek_tok.type == TOK_STRING || peek_tok.type == TOK_SYMBOL) {
        free(peek_tok.value);
        peek_tok = lexer_next_token(&peek_lex);
      }
      continue;
    }
    /* Any non-keyword, non-string, non-closing token at depth 0 is a body */
    if (depth == 0 && peek_tok.type != TOK_STRING &&
        peek_tok.type != TOK_KEYWORD) {
      free(peek_tok.value);
      return true;
    }
    /* A bare string at depth 0 — keep scanning; if only metadata and ')' follow
     * then this string IS the body; if something else follows it is a docstring
     */
    free(peek_tok.value);
    peek_tok = lexer_next_token(&peek_lex);
  }
  free(peek_tok.value);
  return false;
}

static DefineMetadata parse_define_metadata(Parser *p) {
  DefineMetadata m = {NULL, NULL, false, false, 0};

  while (true) {
    /* :doc "string" — explicit docstring keyword, always consumed as metadata
     */
    if (p->current.type == TOK_KEYWORD &&
        strcmp(p->current.value, "doc") == 0) {
      p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_STRING) {
        free(m.docstring);
        m.docstring = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
      }
      m.consumed++;
      continue;
    }

    /* :alias symbol */
    if (p->current.type == TOK_KEYWORD &&
        strcmp(p->current.value, "alias") == 0) {
      p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_SYMBOL) {
        size_t old_len = m.alias_name ? strlen(m.alias_name) : 0;
        size_t add_len = strlen(p->current.value);
        m.alias_name =
            realloc(m.alias_name, old_len + (old_len ? 1 : 0) + add_len + 1);
        if (old_len)
          m.alias_name[old_len++] = '\n';
        memcpy(m.alias_name + old_len, p->current.value, add_len + 1);
        p->current = lexer_next_token(p->lexer);
      }
      m.consumed++;
      continue;
    }

    /* :naked True / :naked False */
    if (p->current.type == TOK_KEYWORD &&
        strcmp(p->current.value, "naked") == 0) {
      p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_SYMBOL) {
        if (strcmp(p->current.value, "True") == 0) {
          m.naked = true;
          m.naked_set = true;
          p->current = lexer_next_token(p->lexer);
        } else if (strcmp(p->current.value, "False") == 0) {
          m.naked = false;
          m.naked_set = true;
          p->current = lexer_next_token(p->lexer);
        } else {
          READER_ERROR_ID(MON_DIAG_NAKED_REQUIRES_BOOLEAN, p->current.line,
                          p->current.column, ":naked requires True or False");
        }
      } else {
        READER_ERROR_ID(MON_DIAG_NAKED_REQUIRES_BOOLEAN, p->current.line,
                        p->current.column, ":naked requires True or False");
      }
      m.consumed++;
      continue;
    }

    /* Bare string — only treat as metadata docstring if something
     * that looks like a body (arrow, pmatch pipe, expression) follows.
     * If the string is the last thing before ')' or EOF it is the body,
     * not a docstring, so we stop and let the caller parse it.         */
    if (p->current.type == TOK_STRING && !m.docstring) {
      Lexer next_lex = *p->lexer;
      Token next_tok = lexer_next_token(&next_lex);
      bool string_is_pattern = next_tok.type == TOK_ARROW;
      free(next_tok.value);
      if (string_is_pattern)
        break;

      Lexer saved_lex = *p->lexer;
      Token saved_cur = p->current;
      char *s = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);

      if (!peek_has_body(p)) {
        /* Nothing body-like follows — restore, this string is the body */
        *p->lexer = saved_lex;
        p->current = saved_cur;
        free(s);
        break;
      }
      m.docstring = s;
      m.consumed++;
      continue;
    }

    break; /* not a metadata token — must be the body */
  }

  return m;
}

static AST *build_let(ASTParam *params, int param_count, AST **inits,
                      AST **body_exprs, int body_count, int line, int col) {
  AST *lam = ast_new_lambda(params, param_count, NULL, NULL, NULL, false,
                            body_exprs[body_count - 1], body_exprs, body_count);
  lam->line = line;
  lam->column = col;

  AST *call = ast_new_list();
  ast_list_append(call, lam);
  for (int i = 0; i < param_count; i++)
    ast_list_append(call, inits[i]);
  call->line = line;
  call->column = col;
  return call;
}

static AST *parse_cond(Parser *p) {

  if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF) {
    READER_ERROR_ID(MON_DIAG_COND_CLAUSE_REQUIRED, p->current.line,
                    p->current.column, "'cond' requires at least one clause");
  }

  if (p->current.type != TOK_LBRACKET && p->current.type != TOK_LPAREN) {
    READER_ERROR_ID(MON_DIAG_INVALID_COND_CLAUSE, p->current.line,
                    p->current.column,
                    "'cond' clause must use [test body...] or (test body...)");
  }

  int clause_line = p->current.line;
  int clause_col = p->current.column;
  TokenType clause_close =
      p->current.type == TOK_LBRACKET ? TOK_RBRACKET : TOK_RPAREN;

  p->current = lexer_next_token(p->lexer); // consume clause opener

  // Check for 'else'
  bool is_else =
      (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "else") == 0);

  if (is_else) {
    p->current = lexer_next_token(p->lexer); // consume 'else'

    AST **body = NULL;
    int body_count = 0;
    int body_cap = 0;
    while (p->current.type != clause_close && p->current.type != TOK_EOF) {
      DA_PUSH(body, body_count, body_cap, parse_expr(p));
    }
    if (p->current.type != clause_close)
      READER_ERROR_ID(MON_DIAG_COND_ELSE_DELIMITER_MISMATCH, p->current.line,
                      p->current.column,
                      "Expected matching delimiter to close 'else' clause");
    p->current = lexer_next_token(p->lexer); // consume clause closer

    if (p->current.type != TOK_RPAREN)
      READER_ERROR_ID(MON_DIAG_COND_ELSE_MUST_BE_LAST, p->current.line,
                      p->current.column,
                      "Expected ')' after 'else' clause — 'else' must be last");
    p->current = lexer_next_token(p->lexer); // consume ')'

    if (body_count == 0)
      READER_ERROR_ID(MON_DIAG_COND_ELSE_BODY_REQUIRED, clause_line, clause_col,
                      "'else' clause requires at least one expression");

    if (body_count == 1) {
      AST *r = body[0];
      free(body);
      return r;
    }

    AST *begin = ast_new_list();
    ast_list_append(begin, ast_new_symbol("begin"));
    for (int i = 0; i < body_count; i++)
      ast_list_append(begin, body[i]);
    free(body);
    begin->line = clause_line;
    begin->column = clause_col;
    return begin;
  }

  // Normal clause: parse test expression
  AST *test = parse_expr(p);

  // Short form: [test] or (test) with no body
  if (p->current.type == clause_close) {
    p->current = lexer_next_token(p->lexer); // consume clause closer

    AST *rest = NULL;
    if (p->current.type != TOK_RPAREN)
      rest = parse_cond(p);
    else
      p->current = lexer_next_token(p->lexer); // consume ')'

    if (!rest)
      return test;

    // (let ([__cond_tmp_N test]) (if __cond_tmp_N __cond_tmp_N rest))
    static int cond_tmp_counter = 0;
    char tmp_name[32];
    snprintf(tmp_name, sizeof(tmp_name), "__cond_tmp_%d", cond_tmp_counter++);

    ASTParam *params = calloc(1, sizeof(ASTParam));
    params[0].name = strdup(tmp_name);
    params[0].type_name = NULL;

    AST *if_node = ast_new_list();
    ast_list_append(if_node, ast_new_symbol("if"));
    ast_list_append(if_node, ast_new_symbol(tmp_name));
    ast_list_append(if_node, ast_new_symbol(tmp_name));
    ast_list_append(if_node, rest);
    if_node->line = clause_line;
    if_node->column = clause_col;

    AST **inits = malloc(sizeof(AST *));
    inits[0] = test;
    AST **body_exprs = malloc(sizeof(AST *));
    body_exprs[0] = if_node;
    return build_let(params, 1, inits, body_exprs, 1, clause_line, clause_col);
  }

  // Check for => operator
  bool is_arrow =
      (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "=>") == 0);

  if (is_arrow) {
    p->current = lexer_next_token(p->lexer); // consume '=>'

    AST *fn = parse_expr(p);

    if (p->current.type != clause_close)
      READER_ERROR_ID(
          MON_DIAG_COND_ARROW_DELIMITER_MISMATCH, p->current.line,
          p->current.column,
          "Expected matching delimiter after function in '=>' clause");
    p->current = lexer_next_token(p->lexer); // consume clause closer

    AST *rest = NULL;
    if (p->current.type != TOK_RPAREN)
      rest = parse_cond(p);
    else
      p->current = lexer_next_token(p->lexer); // consume ')'

    static int arrow_tmp_counter = 0;
    char tmp_name[32];
    snprintf(tmp_name, sizeof(tmp_name), "__cond_arrow_%d",
             arrow_tmp_counter++);

    // (fn __cond_arrow_N)
    AST *call = ast_new_list();
    ast_list_append(call, fn);
    ast_list_append(call, ast_new_symbol(tmp_name));
    call->line = clause_line;
    call->column = clause_col;

    // (if __cond_arrow_N (fn __cond_arrow_N) rest)
    AST *if_node = ast_new_list();
    ast_list_append(if_node, ast_new_symbol("if"));
    ast_list_append(if_node, ast_new_symbol(tmp_name));
    ast_list_append(if_node, call);
    if (rest)
      ast_list_append(if_node, rest);
    if_node->line = clause_line;
    if_node->column = clause_col;

    ASTParam *params = calloc(1, sizeof(ASTParam));
    params[0].name = strdup(tmp_name);
    params[0].type_name = NULL;

    AST **inits = malloc(sizeof(AST *));
    inits[0] = test;
    AST **body_exprs = malloc(sizeof(AST *));
    body_exprs[0] = if_node;
    return build_let(params, 1, inits, body_exprs, 1, clause_line, clause_col);
  }

  // Normal clause: [test body...] or (test body...)
  AST **body = NULL;
  int body_count = 0;
  int body_cap = 0;
  while (p->current.type != clause_close && p->current.type != TOK_EOF) {
    DA_PUSH(body, body_count, body_cap, parse_expr(p));
  }
  if (p->current.type != clause_close)
    READER_ERROR_ID(MON_DIAG_COND_CLAUSE_DELIMITER_MISMATCH, p->current.line,
                    p->current.column,
                    "Expected matching delimiter to close cond clause");
  p->current = lexer_next_token(p->lexer); // consume clause closer

  AST *rest = NULL;
  if (p->current.type != TOK_RPAREN)
    rest = parse_cond(p);
  else
    p->current = lexer_next_token(p->lexer); // consume ')'

  AST *then;
  if (body_count == 0) {
    then = test;
  } else if (body_count == 1) {
    then = body[0];
    free(body);
  } else {
    then = ast_new_list();
    ast_list_append(then, ast_new_symbol("begin"));
    for (int i = 0; i < body_count; i++)
      ast_list_append(then, body[i]);
    free(body);
    then->line = clause_line;
    then->column = clause_col;
  }

  AST *if_node = ast_new_list();
  ast_list_append(if_node, ast_new_symbol("if"));
  ast_list_append(if_node, test);
  ast_list_append(if_node, then);
  if (rest)
    ast_list_append(if_node, rest);
  if_node->line = clause_line;
  if_node->column = clause_col;
  return if_node;
}

static AST *desugar_cond_clauses(AST **clauses, int count, int line, int col) {
  if (count == 0) {
    // No more clauses — return 0 as fallthrough (should be unreachable
    // since pmatch always adds a final wildcard/undefined clause)
    return ast_new_number(0, "0");
  }

  AST *clause = clauses[0];
  if (clause->type != AST_LIST || clause->list.count < 2)
    return desugar_cond_clauses(clauses + 1, count - 1, line, col);

  AST *guard = clause->list.items[0];
  int nbody = (int)clause->list.count - 1;

  // else clause
  if (guard->type == AST_SYMBOL && strcmp(guard->symbol, "else") == 0) {
    if (nbody == 1)
      return ast_clone(clause->list.items[1]);
    AST *begin = ast_new_list();
    ast_list_append(begin, ast_new_symbol("begin"));
    for (int i = 0; i < nbody; i++)
      ast_list_append(begin, ast_clone(clause->list.items[1 + i]));
    return begin;
  }

  AST *then;
  if (nbody == 1) {
    then = ast_clone(clause->list.items[1]);
  } else {
    then = ast_new_list();
    ast_list_append(then, ast_new_symbol("begin"));
    for (int i = 0; i < nbody; i++)
      ast_list_append(then, ast_clone(clause->list.items[1 + i]));
  }

  AST *rest = desugar_cond_clauses(clauses + 1, count - 1, line, col);

  AST *if_node = ast_new_list();
  ast_list_append(if_node, ast_new_symbol("if"));
  ast_list_append(if_node, ast_clone(guard));
  ast_list_append(if_node, then);
  ast_list_append(if_node, rest);
  if_node->line = line;
  if_node->column = col;
  return if_node;
}

AST *desugar_cond_ast(AST *cond_list) {
  if (!cond_list || cond_list->type != AST_LIST || cond_list->list.count < 2)
    return cond_list;
  // items[0] is "cond", items[1..] are clauses
  int nclause = (int)cond_list->list.count - 1;
  AST **clauses = &cond_list->list.items[1];
  return desugar_cond_clauses(clauses, nclause, cond_list->line,
                              cond_list->column);
}

// Desugar a synthetically built (let ([n e]...) body) AST_LIST
// into a build_let lambda-call. The input list owns its children —
// we steal them so do NOT free the input after calling this.
AST *desugar_let_ast(AST *let_list) {
  // let_list->list.items:
  //   [0] = symbol "let"
  //   [1] = list of binding pairs ([name expr]...)
  //   [2..] = body expressions
  if (!let_list || let_list->type != AST_LIST || let_list->list.count < 3)
    return let_list;

  AST *bindings_node = let_list->list.items[1];

  ASTParam *params = NULL;
  int param_count = 0;
  AST **inits = NULL;
  int init_count = 0;

  for (size_t i = 0; i < bindings_node->list.count; i++) {
    AST *pair = bindings_node->list.items[i];
    if (pair->type != AST_LIST || pair->list.count < 2)
      continue;
    char *bname = my_strdup(pair->list.items[0]->symbol);
    AST *init = pair->list.items[1];
    // steal init from pair so it isn't freed with let_list
    pair->list.items[1] = NULL;

    params = realloc(params, sizeof(ASTParam) * (param_count + 1));
    params[param_count].name = bname;
    params[param_count].type_name = NULL;
    params[param_count].is_rest = false;
    params[param_count].is_anon = false;
    params[param_count].is_implicit = false;
    param_count++;

    inits = realloc(inits, sizeof(AST *) * (init_count + 1));
    inits[init_count++] = init;
  }

  int body_count = (int)let_list->list.count - 2;
  AST **body_exprs = malloc(sizeof(AST *) * (body_count ? body_count : 1));
  for (int i = 0; i < body_count; i++) {
    body_exprs[i] = let_list->list.items[2 + i];
    // steal from let_list
    let_list->list.items[2 + i] = NULL;
  }

  int line = let_list->line, col = let_list->column;
  return build_let(params, param_count, inits, body_exprs, body_count, line,
                   col);
}

static bool is_infix_operator_symbol(const char *s) {
  return s && strcmp(s, ",") != 0 && strcmp(s, ".") != 0 &&
         strcmp(s, "<-") != 0 &&
         (wisp_syntax_is_infix_operator(s) || strcmp(s, "*") == 0 ||
          strcmp(s, "/") == 0 || strcmp(s, "%") == 0 || strcmp(s, "+") == 0 ||
          strcmp(s, "++") == 0 || strcmp(s, "-") == 0 || strcmp(s, "=") == 0 ||
          strcmp(s, "!=") == 0 || strcmp(s, "≠") == 0 || strcmp(s, "<") == 0 ||
          strcmp(s, ">") == 0 || strcmp(s, "<=") == 0 || strcmp(s, ">=") == 0 ||
          strcmp(s, "&&") == 0 || strcmp(s, "$") == 0 ||
          strcmp(s, "mod") == 0 || strcmp(s, "and") == 0 ||
          strcmp(s, "or") == 0);
}

static const char *reader_normalize_infix_operator(const char *s) {
  return s && (strcmp(s, "≠") == 0 || strcmp(s, "/=") == 0) ? "!=" : s;
}

static bool reader_is_tuple_separator(Parser *p) {
  return p && p->current.type == TOK_SYMBOL && p->current.value &&
         strcmp(p->current.value, ",") == 0;
}

static bool reader_is_tuple_element_boundary(Parser *p) {
  if (!p)
    return true;

  return reader_is_tuple_separator(p) || p->current.type == TOK_RPAREN ||
         p->current.type == TOK_EOF || p->current.type == TOK_DOTDOT;
}

static bool reader_paren_has_top_level_comma(Parser *p) {
  if (!p || !p->lexer)
    return false;
  /* Wisp lowers a nested tuple argument to prefix form `(, a b)`.  Its
   * leading comma is the tuple constructor, not a separator in the
   * surrounding parentheses. */
  if (p->current.type == TOK_SYMBOL && p->current.value &&
      strcmp(p->current.value, ",") == 0)
    return false;

  Lexer look = *p->lexer;
  Token tok = p->current;
  bool owned = false;
  int depth = 1;
  int previous_line = -1;
  int previous_end_column = -1;
  bool previous_is_underscore = false;

  for (;;) {
    if (tok.type == TOK_EOF) {
      if (owned)
        free(tok.value);
      return false;
    }

    if (depth == 1 && tok.type == TOK_SYMBOL && tok.value &&
        strcmp(tok.value, ",") == 0) {
      Lexer next_look = look;
      Token next = lexer_next_token(&next_look);
      bool mixfix_name = previous_is_underscore && next.type == TOK_SYMBOL &&
                         next.value && strcmp(next.value, "_") == 0 &&
                         previous_line == tok.line && next.line == tok.line &&
                         previous_end_column == tok.column &&
                         next.column == tok.column + 1;
      free(next.value);
      if (!mixfix_name) {
        if (owned)
          free(tok.value);
        return true;
      }
    }

    if (tok.type == TOK_LPAREN || tok.type == TOK_LBRACKET ||
        tok.type == TOK_LBRACE || tok.type == TOK_HASH_LBRACE ||
        tok.type == TOK_QUASI_OPEN || tok.type == TOK_UNQUOTE_OPEN) {
      depth++;
    } else if (tok.type == TOK_RPAREN || tok.type == TOK_RBRACKET ||
               tok.type == TOK_RBRACE || tok.type == TOK_QUASI_CLOSE) {
      depth--;
      if (depth == 0) {
        if (owned)
          free(tok.value);
        return false;
      }
    }

    previous_is_underscore =
        tok.type == TOK_SYMBOL && tok.value && strcmp(tok.value, "_") == 0;
    previous_line = tok.line;
    previous_end_column = tok.column + (tok.value ? (int)strlen(tok.value) : 1);
    if (owned)
      free(tok.value);
    tok = lexer_next_token(&look);
    owned = true;
  }
}

static bool reader_paren_has_top_level_infix(Parser *p) {
  if (!p || !p->lexer)
    return false;

  Lexer look = *p->lexer;
  Token tok = p->current;
  bool owned = false;
  int depth = 1;

  for (;;) {
    if (tok.type == TOK_EOF) {
      if (owned)
        free(tok.value);
      return false;
    }

    if (depth == 1 && tok.type == TOK_SYMBOL && tok.value &&
        is_infix_operator_symbol(tok.value)) {
      if (owned)
        free(tok.value);
      return true;
    }

    if (tok.type == TOK_LPAREN || tok.type == TOK_LBRACKET ||
        tok.type == TOK_LBRACE || tok.type == TOK_HASH_LBRACE ||
        tok.type == TOK_QUASI_OPEN || tok.type == TOK_UNQUOTE_OPEN) {
      depth++;
    } else if (tok.type == TOK_RPAREN || tok.type == TOK_RBRACKET ||
               tok.type == TOK_RBRACE || tok.type == TOK_QUASI_CLOSE) {
      depth--;
      if (depth == 0) {
        if (owned)
          free(tok.value);
        return false;
      }
    }

    if (owned)
      free(tok.value);
    tok = lexer_next_token(&look);
    owned = true;
  }
}

static AST *reader_parse_infix_operand(Parser *p, AST *head) {
  if (!p || !head)
    return head;

  AST *call = NULL;
  while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF &&
         !(p->current.type == TOK_SYMBOL && p->current.value &&
           is_infix_operator_symbol(p->current.value))) {
    AST *argument = parse_expr(p);
    if (!argument)
      break;
    if (!call) {
      call = ast_new_list();
      call->line = head->line;
      call->column = head->column;
      ast_list_append(call, head);
    }
    call->end_column = argument->end_column;
    ast_list_append(call, argument);
  }

  return call ? call : head;
}

static AST *reader_parse_tuple_element(Parser *p) {
  AST *first = parse_expr(p);

  if (reader_is_tuple_element_boundary(p))
    return first;

  AST *call = ast_new_list();
  call->line = first->line;
  call->column = first->column;
  call->end_column = first->end_column;
  ast_list_append(call, first);

  while (!reader_is_tuple_element_boundary(p)) {
    AST *arg = parse_expr(p);
    call->end_column = arg->end_column;
    ast_list_append(call, arg);
  }

  return call;
}

static void reader_error_message_trim_space(SB *out) {
  while (out->len > 0 && out->data[out->len - 1] == ' ')
    out->len--;
  out->data[out->len] = '\0';
}

static void reader_error_message_atom(SB *out, bool *need_space,
                                      const char *text) {
  if (!text || !text[0])
    return;

  if (*need_space && out->len > 0)
    sb_putc(out, ' ');

  sb_puts(out, text);
  *need_space = true;
}

static void reader_error_message_open(SB *out, bool *need_space,
                                      const char *text) {
  if (*need_space && out->len > 0)
    sb_putc(out, ' ');

  sb_puts(out, text);
  *need_space = false;
}

static void reader_error_message_close(SB *out, bool *need_space,
                                       const char *text) {
  reader_error_message_trim_space(out);
  sb_puts(out, text);
  *need_space = true;
}

static void reader_error_message_append_token(SB *out, bool *need_space,
                                              const Token *tok) {
  char tmp[16];

  switch (tok->type) {
  case TOK_LPAREN:
    reader_error_message_open(out, need_space, "(");
    break;
  case TOK_LBRACKET:
    reader_error_message_open(out, need_space, "[");
    break;
  case TOK_LBRACE:
    reader_error_message_open(out, need_space, "{");
    break;
  case TOK_HASH_LBRACE:
    reader_error_message_open(out, need_space, "#{");
    break;
  case TOK_RPAREN:
    reader_error_message_close(out, need_space, ")");
    break;
  case TOK_RBRACKET:
    reader_error_message_close(out, need_space, "]");
    break;
  case TOK_RBRACE:
    reader_error_message_close(out, need_space, "}");
    break;
  case TOK_ARROW:
    reader_error_message_atom(out, need_space, "->");
    break;
  case TOK_DOTDOT:
    reader_error_message_atom(out, need_space, "..");
    break;
  case TOK_DOT:
    reader_error_message_atom(out, need_space, ".");
    sb_puts(out, tok->value);
    break;
  case TOK_COLON:
    reader_error_message_atom(out, need_space, ":");
    break;
  case TOK_KEYWORD:
    if (*need_space && out->len > 0)
      sb_putc(out, ' ');
    sb_putc(out, ':');
    sb_puts(out, tok->value);
    *need_space = true;
    break;
  case TOK_SYMBOL:
    if (tok->value && strcmp(tok->value, ",") == 0) {
      reader_error_message_trim_space(out);
      sb_puts(out, ", ");
      *need_space = false;
    } else {
      reader_error_message_atom(out, need_space, tok->value);
    }
    break;
  case TOK_NUMBER:
  case TOK_STRING:
  case TOK_PATH:
    reader_error_message_atom(out, need_space, tok->value);
    break;
  case TOK_CHAR:
    tmp[0] = '\'';
    tmp[1] = tok->value ? tok->value[0] : '?';
    tmp[2] = '\'';
    tmp[3] = '\0';
    reader_error_message_atom(out, need_space, tmp);
    break;
  case TOK_QUOTE:
    reader_error_message_atom(out, need_space, "'");
    break;
  default:
    if (tok->value)
      reader_error_message_atom(out, need_space, tok->value);
    break;
  }
}

static AST *reader_parse_error_list(Parser *p, int start_line,
                                    int start_column) {
  p->current = lexer_next_token(p->lexer);

  SB message;
  sb_init(&message);
  bool need_space = false;
  int depth = 0;

  while (p->current.type != TOK_EOF) {
    if (p->current.type == TOK_RPAREN && depth == 0)
      break;

    if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
        p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE) {
      depth++;
    } else if (p->current.type == TOK_RPAREN ||
               p->current.type == TOK_RBRACKET ||
               p->current.type == TOK_RBRACE) {
      if (depth > 0)
        depth--;
    }

    reader_error_message_append_token(&message, &need_space, &p->current);
    p->current = lexer_next_token(p->lexer);
  }

  if (p->current.type != TOK_RPAREN) {
    sb_free(&message);
    READER_ERROR_ID(MON_DIAG_ERROR_EXPRESSION_CLOSE_MISSING, p->current.line,
                    p->current.column,
                    "Expected ')' to close error expression");
  }

  reader_error_message_trim_space(&message);
  if (message.len == 0) {
    sb_free(&message);
    READER_ERROR_ID(MON_DIAG_ERROR_EXPRESSION_MESSAGE_REQUIRED, start_line,
                    start_column, "error requires a message");
  }

  int end_column = p->current.column + 1;
  p->current = lexer_next_token(p->lexer);

  AST *call = ast_new_list();
  AST *head = ast_new_symbol("error");
  AST *arg = ast_new_string(message.data);

  head->line = start_line;
  head->column = start_column + 1;
  head->end_column = head->column + 5;
  arg->line = start_line;
  arg->column = head->end_column + 1;
  arg->end_column = end_column - 1;

  ast_list_append(call, head);
  ast_list_append(call, arg);
  call->line = start_line;
  call->column = start_column;
  call->end_column = end_column;

  sb_free(&message);
  return call;
}

static const char *data_type_token_text(const Token *tok) {
  if (tok->type == TOK_ARROW)
    return "->";
  if (tok->value && strcmp(tok->value, "→") == 0)
    return "->";
  if (tok->value)
    return tok->value;
  switch (tok->type) {
  case TOK_LPAREN:
    return "(";
  case TOK_RPAREN:
    return ")";
  case TOK_LBRACKET:
    return "[";
  case TOK_RBRACKET:
    return "]";
  case TOK_LBRACE:
    return "{";
  case TOK_RBRACE:
    return "}";
  case TOK_DOT:
    return ".";
  case TOK_COLON:
    return ":";
  default:
    return "";
  }
}

static void data_type_append(char *buf, size_t cap, const char *text) {
  if (!text || !text[0])
    return;
  size_t len = strlen(buf);
  bool close = strcmp(text, ")") == 0 || strcmp(text, "]") == 0 ||
               strcmp(text, "}") == 0;
  bool open_after = len > 0 && (buf[len - 1] == '(' || buf[len - 1] == '[' ||
                                buf[len - 1] == '{');
  if (len && !close && !open_after)
    strncat(buf, " ", cap - strlen(buf) - 1);
  strncat(buf, text, cap - strlen(buf) - 1);
}

static void data_parse_parameter_group(Parser *p, ASTDataParameter **params,
                                       int *param_count) {
  bool implicit = p->current.type == TOK_LBRACE;
  TokenType closing = implicit ? TOK_RBRACE : TOK_RPAREN;
  p->current = lexer_next_token(p->lexer);

  char **names = NULL;
  int name_count = 0;
  while (p->current.type == TOK_SYMBOL) {
    if (p->current.value && strcmp(p->current.value, ",") == 0) {
      p->current = lexer_next_token(p->lexer);
      continue;
    }
    if (p->current.value && strcmp(p->current.value, ":") == 0)
      break;
    names = realloc(names, sizeof(*names) * (size_t)(name_count + 1));
    if (!names)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                      p->current.column,
                      "out of memory parsing datatype parameters");
    names[name_count++] = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer);
  }
  if (name_count == 0 || p->current.type != TOK_COLON)
    compiler_error_id(MON_DIAG_BINDING_TYPE_REQUIRED, p->current.line,
                      p->current.column,
                      "Datatype parameters require named ': Type' binders");
  p->current = lexer_next_token(p->lexer);

  char type_name[1024] = {0};
  int depth = 0;
  while (p->current.type != TOK_EOF &&
         !(p->current.type == closing && depth == 0)) {
    if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
        p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE)
      depth++;
    else if ((p->current.type == TOK_RPAREN ||
              p->current.type == TOK_RBRACKET ||
              p->current.type == TOK_RBRACE) &&
             depth > 0)
      depth--;
    data_type_append(type_name, sizeof(type_name),
                     data_type_token_text(&p->current));
    p->current = lexer_next_token(p->lexer);
  }
  if (!type_name[0])
    compiler_error_id(MON_DIAG_BINDING_TYPE_REQUIRED, p->current.line,
                      p->current.column,
                      "Datatype parameter binder requires a type");
  if (p->current.type != closing)
    compiler_error_id(MON_DIAG_PARAMETER_TYPE_DELIMITER_MISSING,
                      p->current.line, p->current.column,
                      "Expected closing delimiter after datatype parameters");
  p->current = lexer_next_token(p->lexer);

  ASTDataParameter *expanded =
      realloc(*params, sizeof(**params) * (size_t)(*param_count + name_count));
  if (!expanded)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                    p->current.column,
                    "out of memory storing datatype parameters");
  *params = expanded;
  for (int i = 0; i < name_count; i++) {
    (*params)[*param_count + i].name = names[i];
    (*params)[*param_count + i].type_name = my_strdup(type_name);
    (*params)[*param_count + i].is_implicit = implicit;
  }
  *param_count += name_count;
  free(names);
}

static bool data_is_pipe(const Parser *p) {
  return p && (p->current.type == TOK_PIPE ||
               (p->current.type == TOK_SYMBOL && p->current.value &&
                strcmp(p->current.value, "|") == 0));
}

static bool data_comma_constructor_ahead(Parser *p) {
  if (!p || p->current.type != TOK_SYMBOL || !p->current.value ||
      strcmp(p->current.value, "_") != 0)
    return false;

  Lexer look = *p->lexer;
  Token comma = lexer_next_token(&look);
  Token right_hole = lexer_next_token(&look);
  Token colon = lexer_next_token(&look);
  bool constructor =
      comma.type == TOK_SYMBOL && comma.value &&
      strcmp(comma.value, ",") == 0 && right_hole.type == TOK_SYMBOL &&
      right_hole.value && strcmp(right_hole.value, "_") == 0 &&
      colon.type == TOK_COLON && comma.line == p->current.line &&
      right_hole.line == comma.line && comma.column == p->current.column + 1 &&
      right_hole.column == comma.column + 1;
  free(comma.value);
  free(right_hole.value);
  free(colon.value);
  return constructor;
}

static bool data_pipe_starts_constructor(Parser *p) {
  if (!data_is_pipe(p))
    return false;
  Lexer look = *p->lexer;
  Token name = lexer_next_token(&look);
  bool comma_constructor =
      name.type == TOK_SYMBOL && name.value && strcmp(name.value, "_") == 0 &&
      data_comma_constructor_ahead(&(Parser){.lexer = &look, .current = name});
  Token colon = {0};
  bool constructor = false;
  if (comma_constructor) {
    Token comma = lexer_next_token(&look);
    Token right_hole = lexer_next_token(&look);
    colon = lexer_next_token(&look);
    constructor = colon.type == TOK_COLON;
    free(comma.value);
    free(right_hole.value);
  } else {
    colon = lexer_next_token(&look);
    constructor = (name.type == TOK_SYMBOL || name.type == TOK_DOT) &&
                  colon.type == TOK_COLON;
  }
  free(name.value);
  free(colon.value);
  return constructor;
}

static bool data_pipe_starts_comment(Parser *p) {
  return data_is_pipe(p) && !data_pipe_starts_constructor(p);
}

static void data_skip_pipe_comment_line(Parser *p) {
  int comment_line = p->current.line;
  while (p->current.type != TOK_EOF && p->current.line == comment_line)
    p->current = lexer_next_token(p->lexer);
}

static bool data_at_constructor_signature(Parser *p);

static char *parse_data_type_line(Parser *p) {
  char buf[1024] = {0};
  int depth = 0;
  while (p->current.type != TOK_EOF &&
         !(p->current.type == TOK_RPAREN && depth == 0) &&
         !(depth == 0 && data_pipe_starts_comment(p)) &&
         !(depth == 0 && data_at_constructor_signature(p))) {
    if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
        p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE)
      depth++;
    data_type_append(buf, sizeof(buf), data_type_token_text(&p->current));
    if ((p->current.type == TOK_RPAREN || p->current.type == TOK_RBRACKET ||
         p->current.type == TOK_RBRACE) &&
        depth > 0)
      depth--;
    p->current = lexer_next_token(p->lexer);
  }
  return my_strdup(buf);
}

static bool data_at_constructor_signature(Parser *p) {
  if (!p)
    return false;
  if (data_pipe_starts_constructor(p))
    return true;
  if (data_comma_constructor_ahead(p))
    return true;
  Lexer look = *p->lexer;
  if (p->current.type == TOK_SYMBOL || p->current.type == TOK_DOT) {
    Token next = lexer_next_token(&look);
    bool result = next.type == TOK_COLON;
    free(next.value);
    return result;
  }
  if (p->current.type == TOK_LBRACKET) {
    Token close = lexer_next_token(&look);
    Token colon = lexer_next_token(&look);
    bool result = close.type == TOK_RBRACKET && colon.type == TOK_COLON;
    free(close.value);
    free(colon.value);
    return result;
  }
  return false;
}

static char *parse_data_kind(Parser *p) {
  char buf[1024] = {0};
  int depth = 0;
  while (p->current.type != TOK_EOF &&
         !(p->current.type == TOK_RPAREN && depth == 0) &&
         !(depth == 0 && data_at_constructor_signature(p)) &&
         !(depth == 0 && data_pipe_starts_comment(p))) {
    if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET)
      depth++;
    data_type_append(buf, sizeof(buf), data_type_token_text(&p->current));
    if (p->current.type == TOK_RPAREN || p->current.type == TOK_RBRACKET)
      depth--;
    p->current = lexer_next_token(p->lexer);
  }
  return my_strdup(buf);
}

/* A named binder group contributes one runtime field per name. Keep the
 * original signature intact for dependent elaboration; field_types describes
 * the flattened constructor ABI used by codegen and pattern matching. */
static bool data_constructor_append_field(ASTDataConstructor *ctor,
                                          const char *field, size_t length) {
  while (length && isspace((unsigned char)*field)) {
    field++;
    length--;
  }
  while (length && isspace((unsigned char)field[length - 1]))
    length--;

  const char *domain_start = NULL;
  size_t domain_length = 0;
  size_t binder_count = 0;
  if (length >= 2 && field[0] == '(' && field[length - 1] == ')') {
    const char *inside = field + 1;
    const char *inside_end = field + length - 1;
    int depth = 0;
    const char *colon = NULL;
    for (const char *p = inside; p < inside_end; p++) {
      if (*p == '(' || *p == '[' || *p == '{')
        depth++;
      else if (*p == ')' || *p == ']' || *p == '}')
        depth--;
      else if (*p == ':' && depth == 0) {
        colon = p;
        break;
      }
    }
    if (colon) {
      const char *name = inside;
      while (name < colon) {
        while (name < colon && isspace((unsigned char)*name))
          name++;
        if (name == colon)
          break;
        const char *name_end = name;
        while (name_end < colon && !isspace((unsigned char)*name_end))
          name_end++;
        bool valid_name = name_end > name;
        for (const char *p = name; p < name_end; p++)
          if (!(isalnum((unsigned char)*p) || *p == '_' || *p == '\'' ||
                *p == '-' || (unsigned char)*p >= 0x80)) {
            valid_name = false;
            break;
          }
        if (!valid_name) {
          binder_count = 0;
          break;
        }
        binder_count++;
        name = name_end;
      }

      domain_start = colon + 1;
      const char *domain_end = inside_end;
      while (domain_start < domain_end && isspace((unsigned char)*domain_start))
        domain_start++;
      while (domain_end > domain_start &&
             isspace((unsigned char)domain_end[-1]))
        domain_end--;
      domain_length = (size_t)(domain_end - domain_start);
      if (!domain_length)
        binder_count = 0;
    }
  }

  if (binder_count) {
    for (size_t i = 0; i < binder_count; i++) {
      char **fields =
          realloc(ctor->field_types,
                  sizeof(*ctor->field_types) * (size_t)(ctor->field_count + 1));
      if (!fields)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                        "out of memory while splitting constructor binders");
      ctor->field_types = fields;
      ctor->field_types[ctor->field_count++] =
          my_strndup(domain_start, domain_length);
    }
    return true;
  }

  char **fields =
      realloc(ctor->field_types,
              sizeof(*ctor->field_types) * (size_t)(ctor->field_count + 1));
  if (!fields)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while splitting constructor signature");
  ctor->field_types = fields;
  ctor->field_types[ctor->field_count++] = my_strndup(field, length);
  return false;
}

static bool data_constructor_is_implicit_binder(const char *field,
                                                size_t length) {
  while (length && isspace((unsigned char)*field)) {
    field++;
    length--;
  }
  while (length && isspace((unsigned char)field[length - 1]))
    length--;
  if (length < 2 || field[0] != '{' || field[length - 1] != '}')
    return false;

  int depth = 0;
  for (size_t i = 1; i + 1 < length; i++) {
    char ch = field[i];
    if (ch == '(' || ch == '[' || ch == '{') {
      depth++;
    } else if ((ch == ')' || ch == ']' || ch == '}') && depth > 0) {
      depth--;
    } else if (ch == ':' && depth == 0 && (i == 1 || field[i - 1] != ':') &&
               (i + 1 == length - 1 || field[i + 1] != ':')) {
      return true;
    }
  }
  return false;
}

static bool data_constructor_split_part(ASTDataConstructor *ctor,
                                        const char *sig, size_t len) {
  while (len && *sig == ' ') {
    sig++;
    len--;
  }
  while (len && sig[len - 1] == ' ')
    len--;
  if (len >= 2 && sig[0] == '(' && sig[len - 1] == ')') {
    int outer_depth = 0;
    bool wraps = true;
    for (size_t i = 0; i < len; i++) {
      if (sig[i] == '(')
        outer_depth++;
      else if (sig[i] == ')')
        outer_depth--;
      if (outer_depth == 0 && i + 1 < len) {
        wraps = false;
        break;
      }
    }
    if (wraps) {
      return data_constructor_split_part(ctor, sig + 1, len - 2);
    }
  }
  int depth = 0;
  for (size_t i = 0; i < len; i++) {
    if (sig[i] == '(' || sig[i] == '[' || sig[i] == '{')
      depth++;
    else if (sig[i] == ')' || sig[i] == ']' || sig[i] == '}')
      depth--;
    size_t arrow_end = i;
    if (depth == 0 && i + 3 < len && sig[i] == ' ' && sig[i + 1] == '-' &&
        sig[i + 2] == '>' && sig[i + 3] == ' ') {
      arrow_end = i + 4;
    } else if (depth == 0 && i + 2 < len && (unsigned char)sig[i] == 0xE2 &&
               (unsigned char)sig[i + 1] == 0x86 &&
               (unsigned char)sig[i + 2] == 0x92) {
      arrow_end = i + 3;
      while (arrow_end < len && sig[arrow_end] == ' ')
        arrow_end++;
    }
    bool arrow = arrow_end > i;
    if (arrow) {
      size_t end = i;
      while (end && sig[end - 1] == ' ')
        end--;
      bool grouped_binders =
          data_constructor_is_implicit_binder(sig, end)
              ? true
              : data_constructor_append_field(ctor, sig, end);
      return data_constructor_split_part(ctor, sig + arrow_end,
                                         len - arrow_end) ||
             grouped_binders;
    }
  }
  ctor->result_type = my_strndup(sig, len);
  return false;
}

static void data_constructor_split_signature(ASTDataConstructor *ctor) {
  if (!ctor || !ctor->type_signature)
    return;
  bool has_named_binder_group = data_constructor_split_part(
      ctor, ctor->type_signature, strlen(ctor->type_signature));
  bool expanded_signature = false;
  for (int i = 0; i < ctor->field_count; ++i) {
    char *expanded = reader_type_syntax_expand(ctor->field_types[i]);
    if (expanded) {
      free(ctor->field_types[i]);
      ctor->field_types[i] = expanded;
      expanded_signature = true;
    }
  }
  if (ctor->result_type) {
    char *expanded = reader_type_syntax_expand(ctor->result_type);
    if (expanded) {
      free(ctor->result_type);
      ctor->result_type = expanded;
      expanded_signature = true;
    }
  }
  if (expanded_signature && ctor->result_type && !has_named_binder_group) {
    size_t signature_size = strlen(ctor->result_type) + 1;
    for (int i = 0; i < ctor->field_count; ++i)
      signature_size += strlen(ctor->field_types[i]) + 4;
    char *signature = malloc(signature_size);
    if (signature) {
      char *at = signature;
      for (int i = 0; i < ctor->field_count; ++i) {
        size_t field_length = strlen(ctor->field_types[i]);
        memcpy(at, ctor->field_types[i], field_length);
        at += field_length;
        memcpy(at, " -> ", 4);
        at += 4;
      }
      size_t result_length = strlen(ctor->result_type);
      memcpy(at, ctor->result_type, result_length + 1);
      free(ctor->type_signature);
      ctor->type_signature = signature;
    }
  }
}

static MONAD_THREAD_LOCAL bool g_parsing_explicit_judgment_term = false;

static AST *parse_list(Parser *p) {
  int start_line = p->current.line;
  int start_column = p->current.column;

  AST *list = ast_new_list();

  p->current = lexer_next_token(p->lexer);

  if (p->current.type == TOK_SYMBOL && p->current.value &&
      strcmp(p->current.value, "error") == 0) {
    ast_free(list);
    return reader_parse_error_list(p, start_line, start_column);
  }

  // Detect  (lambda ...)
  if (p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "lambda") == 0) {
    p->current = lexer_next_token(p->lexer);
    AST *lam = parse_lambda(p);

    /* parse_lambda already consumed the closing ')' for both
     * pmatch and normal bodies — do NOT consume it again here. */
    ast_free(list);
    lam->line = start_line;
    lam->column = start_column;
    return lam;
  }

  if (g_quote_depth == 0 && p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "quasiquote") == 0) {
    p->current = lexer_next_token(p->lexer);
    g_quote_depth++;
    AST *quoted = parse_expr(p);
    g_quote_depth--;
    if (p->current.type != TOK_RPAREN) {
      ast_free(quoted);
      READER_ERROR_ID(MON_DIAG_BUILTIN_ARITY_MISMATCH, p->current.line,
                      p->current.column,
                      "'quasiquote' requires exactly 1 argument");
    }
    int end_column = p->current.column + 1;
    p->current = lexer_next_token(p->lexer);
    AST *form = ast_new_list();
    ast_list_append(form, ast_new_symbol("quasiquote"));
    ast_list_append(form, quoted);
    form->line = start_line;
    form->column = start_column;
    form->end_column = end_column;
    ast_free(list);
    return form;
  }

  if (p->current.type == (TokenType)TOK_LAMBDA_LIT) {
    AST *lam = parse_expr(p);
    if (p->current.type == TOK_RPAREN) {
      int end_column = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      ast_free(list);
      lam->line = start_line;
      lam->column = start_column;
      lam->end_column = end_column;
      return lam;
    }
    ast_list_append(list, lam);
  }

  // Detect (cond [clause...] ...)
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "cond") == 0) {
    p->current = lexer_next_token(p->lexer);
    ast_free(list);
    AST *result = parse_cond(p);
    result->line = start_line;
    result->column = start_column;
    return result;
  }

  // Detect (match target with clauses...)
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "match") == 0) {
    p->current = lexer_next_token(p->lexer);

    AST *target = parse_expr(p);

    if (p->current.type != TOK_SYMBOL ||
        strcmp(p->current.value, "with") != 0) {
      READER_ERROR_ID(MON_DIAG_MATCH_WITH_REQUIRED, p->current.line,
                      p->current.column,
                      "Expected 'with' after match expression");
    }
    p->current = lexer_next_token(p->lexer);

    AST *pm = parse_match_clauses(p, 1);
    if (!pm || pm->type != AST_PMATCH || pm->pmatch.clause_count == 0) {
      READER_ERROR_ID(MON_DIAG_MATCH_CLAUSE_REQUIRED, start_line, start_column,
                      "match expression requires at least one clause");
    }

    ASTParam *pm_params = calloc(1, sizeof(ASTParam));
    char match_target_name[64];
    snprintf(match_target_name, sizeof(match_target_name),
             "__monad_match_target_%lu", ++g_match_target_counter);
    pm_params[0].name = my_strdup(match_target_name);
    pm_params[0].type_name = NULL;
    pm_params[0].is_rest = false;
    pm_params[0].is_anon = true;

    AST *desugared = pmatch_desugar(pm, pm_params, 1);

    AST **body_exprs = malloc(sizeof(AST *));
    body_exprs[0] = desugared;
    AST *lam = ast_new_lambda(pm_params, 1, NULL, NULL, NULL, false, desugared,
                              body_exprs, 1);
    lam->lambda.pattern_match = pm;
    lam->lambda.pattern_match_expression = true;

    AST *call = ast_new_list();
    ast_list_append(call, lam);
    ast_list_append(call, target);

    call->line = start_line;
    call->column = start_column;
    call->end_column = desugared->end_column;

    if (p->current.type != TOK_RPAREN) {
      READER_ERROR_ID(MON_DIAG_MATCH_CLOSE_MISSING, p->current.line,
                      p->current.column,
                      "Expected ')' to close match expression");
    }
    p->current = lexer_next_token(p->lexer);

    ast_free(list);
    return call;
  }

  if (p->current.type == TOK_SYMBOL &&
      (strcmp(p->current.value, "let") == 0 ||
       strcmp(p->current.value, "let*") == 0 ||
       strcmp(p->current.value, "letrec") == 0)) {
    bool is_sequential = (strcmp(p->current.value, "let*") == 0);
    bool is_letrec = (strcmp(p->current.value, "letrec") == 0);
    p->current = lexer_next_token(p->lexer);

    // Support (let ([x e] ...) body), (let [x e] body), and the direct
    // single-binding spelling (let x e body).
    bool single_binding = (p->current.type == TOK_LBRACKET);
    bool direct_single_binding =
        !is_sequential && !is_letrec && p->current.type == TOK_SYMBOL;
    if (!single_binding && !direct_single_binding) {
      if (p->current.type != TOK_LPAREN)
        READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                        p->current.column, "Expected '(' or '[' after 'let'");
      p->current = lexer_next_token(p->lexer);
    }

    ASTParam *params = NULL;
    int param_count = 0;
    int param_cap = 0;
    AST **inits = NULL;
    int init_count = 0;
    int init_cap = 0;

    if (direct_single_binding) {
      char *bname = strdup(p->current.value);
      if (!bname)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                        p->current.column,
                        "out of memory while parsing let binding");
      register_local_func_arity(bname, 0);
      p->current = lexer_next_token(p->lexer);
      AST *init_expr = parse_expr(p);
      ASTParam p_item = {
          .name = bname,
          .type_name = NULL,
          .is_rest = false,
          .is_anon = false,
          .binder_id = 0,
      };
      DA_PUSH(params, param_count, param_cap, p_item);
      DA_PUSH(inits, init_count, init_cap, init_expr);
    } else if (single_binding) {
      // (let [x e] body) — single binding, no outer parens
      if (p->current.type != TOK_LBRACKET)
        READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                        p->current.column, "Expected '[' in let binding");
      p->current = lexer_next_token(p->lexer);
      if (p->current.type != TOK_SYMBOL)
        READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                        p->current.column, "Expected symbol in let binding");
      char *bname = strdup(p->current.value);
      register_local_func_arity(bname, 0);
      p->current = lexer_next_token(p->lexer);
      AST *init_expr = parse_expr(p);
      if (p->current.type != TOK_RBRACKET)
        READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                        p->current.column,
                        "Expected ']' after let binding value");
      p->current = lexer_next_token(p->lexer);
      ASTParam p_item = {
          .name = bname,
          .type_name = NULL,
          .is_rest = false,
          .is_anon = false,
          .binder_id = 0,
      };
      DA_PUSH(params, param_count, param_cap, p_item);
      DA_PUSH(inits, init_count, init_cap, init_expr);
    } else {
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        /* Accept Guile/Scheme's parenthesized binding spelling as
         * well as Monad's bracket form: (let ((x expr)) body). */
        TokenType binding_close = TOK_RBRACKET;
        if (p->current.type == TOK_LPAREN)
          binding_close = TOK_RPAREN;
        else if (p->current.type != TOK_LBRACKET)
          READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                          p->current.column,
                          "Expected '[' or '(' in let binding");
        p->current = lexer_next_token(p->lexer);
        if (p->current.type != TOK_SYMBOL)
          READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                          p->current.column, "Expected symbol in let binding");
        char *bname = strdup(p->current.value);
        register_local_func_arity(bname, 0);
        p->current = lexer_next_token(p->lexer);
        AST *init_expr = parse_expr(p);
        if (p->current.type != binding_close)
          READER_ERROR_ID(MON_DIAG_INVALID_LET_BINDING, p->current.line,
                          p->current.column,
                          binding_close == TOK_RPAREN
                              ? "Expected ')' after let binding value"
                              : "Expected ']' after let binding value");
        p->current = lexer_next_token(p->lexer);
        ASTParam p_item = {
            .name = bname,
            .type_name = NULL,
            .is_rest = false,
            .is_anon = false,
            .binder_id = 0,
        };
        DA_PUSH(params, param_count, param_cap, p_item);
        DA_PUSH(inits, init_count, init_cap, init_expr);
      }
      p->current = lexer_next_token(p->lexer); // consume ')'
    }

    AST **body_exprs = NULL;
    int body_count = 0;
    int body_cap = 0;
    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
      DA_PUSH(body_exprs, body_count, body_cap, parse_expr(p));
    }

    if (body_count == 0)
      READER_ERROR_ID(MON_DIAG_LET_BODY_REQUIRED, p->current.line,
                      p->current.column, "let body cannot be empty");
    p->current = lexer_next_token(p->lexer); // consume final ')'

    ast_free(list);
    if (is_letrec) {
      /* letrec: desugar to ((lambda () (begin (def name val) ... body)))
       * This perfectly leverages native recursion in define/def while
       * maintaining strict scoping, avoiding set! and dummy value hacks! */
      AST *begin = ast_new_list();
      ast_list_append(begin, ast_new_symbol("begin"));
      for (int i = 0; i < param_count; i++) {
        AST *defnode = ast_new_list();
        ast_list_append(defnode, ast_new_symbol("def"));
        ast_list_append(defnode, ast_new_symbol(params[i].name));
        ast_list_append(defnode, inits[i]);
        ast_list_append(begin, defnode);
      }
      for (int i = 0; i < body_count; i++)
        ast_list_append(begin, body_exprs[i]);

      AST **lam_body = malloc(sizeof(AST *));
      lam_body[0] = begin;
      AST *lam =
          ast_new_lambda(NULL, 0, NULL, NULL, NULL, false, begin, lam_body, 1);

      AST *call = ast_new_list();
      ast_list_append(call, lam);

      free(body_exprs);
      for (int i = 0; i < param_count; i++)
        free(params[i].name);
      free(params);
      free(inits);

      call->line = start_line;
      call->column = start_column;
      return call;
    }
    if (!is_sequential || param_count <= 1) {
      return build_let(params, param_count, inits, body_exprs, body_count,
                       start_line, start_column);
    }
    /* let* — desugar into nested single-binding lets, right to left.
     * (let* ([a e1] [b e2] [c e3]) body)
     * => (let ([a e1]) (let ([b e2]) (let ([c e3]) body))) */
    AST **inner_body = body_exprs;
    int inner_count = body_count;
    for (int i = param_count - 1; i >= 0; i--) {
      ASTParam *p_single = malloc(sizeof(ASTParam));
      p_single[0] = params[i];
      AST **init_single = malloc(sizeof(AST *));
      init_single[0] = inits[i];
      AST *nested = build_let(p_single, 1, init_single, inner_body, inner_count,
                              start_line, start_column);
      inner_body = malloc(sizeof(AST *));
      inner_body[0] = nested;
      inner_count = 1;
    }
    free(params);
    free(inits);
    return inner_body[0];
  }

  ///// Define

  // Detect (var name value) / (var [name :: Type] value) — mutable
  // top-level or local variable declaration. Mirrors the existing
  // "define name value" / "define [name :: Type] value" value-path
  // below, but is recorded under the head symbol "var" instead of
  // "define" so semantic analysis can tell mutable bindings apart
  // from immutable ones without any new AST struct fields.
  bool mutable_var_form = false;
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "var") == 0) {
    Lexer saved_lexer = *p->lexer;
    Token saved_current = p->current;
    Token after_var = lexer_next_token(p->lexer);
    Token after_name = lexer_next_token(p->lexer);
    mutable_var_form =
        after_var.type == TOK_LBRACKET ||
        (after_var.type == TOK_SYMBOL && after_name.type != TOK_RPAREN &&
         after_name.type != TOK_EOF);
    free(after_var.value);
    free(after_name.value);
    *p->lexer = saved_lexer;
    p->current = saved_current;
  }
  if (mutable_var_form) {
    p->current = lexer_next_token(p->lexer); // consume 'var'

    AST *var_name_ast;

    if (p->current.type == TOK_LBRACKET) {
      int bracket_line = p->current.line;
      int bracket_col = p->current.column;
      p->current = lexer_next_token(p->lexer); // consume '['
      if (p->current.type != TOK_SYMBOL)
        READER_ERROR_ID(MON_DIAG_VARIABLE_BINDING_NAME_REQUIRED,
                        p->current.line, p->current.column,
                        "Expected variable name in typed var binding");
      AST *bracket_list = ast_new_list();
      bracket_list->line = bracket_line;
      bracket_list->column = bracket_col;
      AST *nm = ast_new_symbol(p->current.value);
      nm->line = p->current.line;
      nm->column = p->current.column;
      ast_list_append(bracket_list, nm);
      p->current = lexer_next_token(p->lexer); // consume name

      if ((p->current.type == TOK_SYMBOL &&
           (strcmp(p->current.value, "::") == 0 ||
            strcmp(p->current.value, ":") == 0)) ||
          p->current.type == TOK_ARROW) {
        bool is_arrow = (p->current.type == TOK_ARROW);
        ast_list_append(bracket_list, ast_new_symbol(is_arrow ? "->" : "::"));
        p->current = lexer_next_token(p->lexer); // consume ':', '::', or '->'
        if (is_arrow) {
          while (p->current.type != TOK_RBRACKET &&
                 p->current.type != TOK_EOF) {
            const char *tv = p->current.value
                                 ? p->current.value
                                 : (p->current.type == TOK_ARROW ? "->" : NULL);
            if (tv)
              ast_list_append(bracket_list, ast_new_symbol(tv));
            p->current = lexer_next_token(p->lexer);
          }
        } else {
          while (p->current.type != TOK_RBRACKET &&
                 p->current.type != TOK_EOF) {
            if (p->current.type == TOK_SYMBOL) {
              ast_list_append(bracket_list, ast_new_symbol(p->current.value));
            } else if (p->current.type == TOK_NUMBER) {
              AST *num = ast_new_number(0.0, p->current.value);
              const char *v = p->current.value;
              if (v[0] == '0' && (v[1] == 'x' || v[1] == 'X')) {
                num->raw_int = strtoull(v, NULL, 16);
                num->has_raw_int = true;
                num->number = (double)(uint64_t)num->raw_int;
              } else if (strchr(v, '.') || strchr(v, 'e')) {
                num->number = atof(v);
              } else {
                num->raw_int = strtoull(v, NULL, 10);
                num->has_raw_int = true;
                num->number = (double)num->raw_int;
              }
              ast_list_append(bracket_list, num);
            } else {
              break;
            }
            p->current = lexer_next_token(p->lexer);
            if (p->current.type == TOK_SYMBOL &&
                (strcmp(p->current.value, "::") == 0 ||
                 strcmp(p->current.value, ":") == 0)) {
              ast_list_append(bracket_list, ast_new_symbol("::"));
              p->current = lexer_next_token(p->lexer);
            }
          }
        }
      }
      if (p->current.type != TOK_RBRACKET)
        READER_ERROR_ID(MON_DIAG_PARAMETER_TYPE_DELIMITER_MISSING,
                        p->current.line, p->current.column,
                        "Expected ']' to close typed var binding");
      p->current = lexer_next_token(p->lexer); // consume ']'
      var_name_ast = bracket_list;
    } else if (p->current.type == TOK_SYMBOL) {
      var_name_ast = ast_new_symbol(p->current.value);
      var_name_ast->line = p->current.line;
      var_name_ast->column = p->current.column;
      register_local_func_arity(p->current.value, 0);
      p->current = lexer_next_token(p->lexer);
    } else {
      READER_ERROR_ID(MON_DIAG_VARIABLE_BINDING_NAME_REQUIRED, p->current.line,
                      p->current.column, "Expected variable name after 'var'");
    }

    AST *var_value_ast = parse_expr(p);

    if (p->current.type != TOK_RPAREN) {
      READER_ERROR_ID(MON_DIAG_VARIABLE_BINDING_CLOSE_MISSING, p->current.line,
                      p->current.column, "Expected ')' to close var");
    }
    int var_end_col = p->current.column + 1;
    p->current = lexer_next_token(p->lexer);

    AST *var_result = ast_new_list();
    ast_list_append(var_result, ast_new_symbol("define"));
    ast_list_append(var_result, var_name_ast);
    ast_list_append(var_result, var_value_ast);

    ast_free(list);
    var_result->line = start_line;
    var_result->column = start_column;
    var_result->end_column = var_end_col;
    return var_result;
  }

  // `def` is the source-level definition form in both top-level and local
  // scope. Lower it to the existing `define` AST representation.
  bool _came_from_def = false;
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "def") == 0) {
    _came_from_def = true;
    p->current.value = realloc(p->current.value, 8);
    strcpy(p->current.value, "define");
  }

  // Detect (define (fname params...) body) - short-form function definition
  if (p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "define") == 0) {
    if (g_scope_depth > 0 && !_came_from_def) {
      /* Allow (define [name :: Type] value) inside a function body:
       * this form is produced by wisp-expanding  def name :: [N]
       * (typed local array binding).  The bracket distinguishes it
       * from a bare (define name value) which is always an error here. */
      Lexer peek_lex = *p->lexer;
      Token peek_tok = lexer_next_token(&peek_lex);
      bool is_typed_local = (peek_tok.type == TOK_LBRACKET);
      bool is_tuple_local = false;
      if (peek_tok.type == TOK_LPAREN) {
        Parser tuple_look = *p;
        tuple_look.lexer = &peek_lex;
        tuple_look.current = lexer_next_token(&peek_lex);
        is_tuple_local = reader_paren_has_top_level_comma(&tuple_look);
        free(tuple_look.current.value);
      }
      free(peek_tok.value);
      if (!is_typed_local && !is_tuple_local) {
        READER_ERROR_ID(
            MON_DIAG_DEFINE_NOT_ALLOWED_IN_FUNCTION, p->current.line,
            p->current.column,
            "can't use 'define' inside a function body, use 'def' instead");
      }
      _came_from_def = true;
    }

    // Peek ahead to see if it's (define (fname ...) or (define name ...)
    p->current = lexer_next_token(p->lexer);

    // Check if next token is '[' with no '->' inside — typed variable binding
    // e.g. (define [bufffer :: Arr :: 256 :: U8] [])
    if (p->current.type == TOK_LBRACKET) {
      Lexer peek_lex = *p->lexer;
      Token peek_tok = p->current;
      bool has_arrow = false;
      int peek_depth = 0;
      while (peek_tok.type != TOK_EOF) {
        if (peek_tok.type == TOK_LBRACKET)
          peek_depth++;
        if (peek_tok.type == TOK_RBRACKET) {
          peek_depth--;
          if (peek_depth <= 0)
            break;
        }
        if (peek_tok.type == TOK_ARROW) {
          has_arrow = true;
          break;
        }
        free(peek_tok.value);
        peek_tok = lexer_next_token(&peek_lex);
      }
      free(peek_tok.value);
      if (!has_arrow) {
        /* No arrow — fall through to the existing [name :: Type] variable
         * binding path below which already builds bracket_list correctly
         * and passes the full type annotation to codegen via name_ast.  */
        goto define_value_path;
      }
      /* Has arrow — fall through to function definition parsing below */
    }

    /* A local `def (x, y) value` is a tuple-pattern binding, not a
     * short-form function definition. Bind the value once, then project
     * each named component into the surrounding `begin` scope. */
    bool local_tuple_pattern = false;
    if (_came_from_def && p->current.type == TOK_LPAREN) {
      Lexer saved_lexer = *p->lexer;
      Token saved_current = p->current;
      p->current = lexer_next_token(p->lexer);
      local_tuple_pattern = reader_paren_has_top_level_comma(p);
      free(p->current.value);
      p->current = saved_current;
      *p->lexer = saved_lexer;
    }
    if (local_tuple_pattern) {
      AST **names = NULL;
      size_t name_count = 0;
      size_t name_capacity = 0;
      int tuple_line = p->current.line;
      int tuple_column = p->current.column;
      p->current = lexer_next_token(p->lexer);
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        if (reader_is_tuple_separator(p)) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }
        if (p->current.type != TOK_SYMBOL || !p->current.value) {
          READER_ERROR_ID(MON_DIAG_DEFINE_BINDING_NAME_REQUIRED,
                          p->current.line, p->current.column,
                          "tuple def patterns require symbol components");
        }
        AST *name = ast_new_symbol(p->current.value);
        name->line = p->current.line;
        name->column = p->current.column;
        if (name_count == name_capacity) {
          size_t next_capacity = name_capacity ? name_capacity * 2 : 4;
          AST **grown = realloc(names, next_capacity * sizeof(*names));
          if (!grown)
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                            p->current.column,
                            "out of memory parsing tuple def pattern");
          names = grown;
          name_capacity = next_capacity;
        }
        names[name_count++] = name;
        p->current = lexer_next_token(p->lexer);
      }
      if (p->current.type != TOK_RPAREN)
        READER_ERROR_ID(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                        p->current.line, p->current.column,
                        "Expected ')' to close tuple def pattern");
      p->current = lexer_next_token(p->lexer);

      AST *value = parse_expr(p);
      AST **body = NULL;
      size_t body_count = 0;
      size_t body_capacity = 0;
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        AST *expression = parse_expr(p);
        if (body_count == body_capacity) {
          size_t next_capacity = body_capacity ? body_capacity * 2 : 4;
          AST **grown = realloc(body, next_capacity * sizeof(*body));
          if (!grown)
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                            p->current.column,
                            "out of memory parsing tuple def body");
          body = grown;
          body_capacity = next_capacity;
        }
        body[body_count++] = expression;
      }
      if (p->current.type != TOK_RPAREN)
        READER_ERROR_ID(MON_DIAG_FUNCTION_DEFINITION_CLOSE_MISSING,
                        p->current.line, p->current.column,
                        "Expected ')' after tuple def value");
      int end_column = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);

      char temporary_name[96];
      snprintf(temporary_name, sizeof(temporary_name),
               "__monad_tuple_def_%d_%lu", tuple_line, g_tuple_def_counter++);
      register_local_func_arity(temporary_name, 0);

      AST *begin = ast_new_list();
      ast_list_append(begin, ast_new_symbol("begin"));
      AST *temporary = ast_new_list();
      ast_list_append(temporary, ast_new_symbol("define"));
      ast_list_append(temporary, ast_new_symbol(temporary_name));
      ast_list_append(temporary, value);
      ast_list_append(begin, temporary);

      for (size_t i = 0; i < name_count; i++) {
        AST *name = names[i];
        if (strcmp(name->symbol, "_") == 0) {
          ast_free(name);
          continue;
        }
        register_local_func_arity(name->symbol, 0);
        AST *projection = ast_new_list();
        ast_list_append(projection, ast_new_symbol(temporary_name));
        char index_literal[32];
        snprintf(index_literal, sizeof(index_literal), "%zu", i);
        AST *index = ast_new_number((double)i, index_literal);
        index->has_raw_int = true;
        index->raw_int = i;
        ast_list_append(projection, index);

        AST *binding = ast_new_list();
        ast_list_append(binding, ast_new_symbol("define"));
        ast_list_append(binding, name);
        ast_list_append(binding, projection);
        ast_list_append(begin, binding);
      }
      for (size_t i = 0; i < body_count; i++)
        ast_list_append(begin, body[i]);
      free(body);
      free(names);
      ast_free(list);
      begin->line = start_line;
      begin->column = tuple_column;
      begin->end_column = end_column;
      return begin;
    }

    // Check if next token is '(' (function definition)
    if (p->current.type == TOK_LPAREN) {
      // Parse as (define (fname signature...) metadata? body)
      p->current = lexer_next_token(p->lexer); // consume '('

      // Get function name
      if (p->current.type != TOK_SYMBOL) {
        READER_ERROR_ID(MON_DIAG_FUNCTION_DEFINITION_NAME_REQUIRED,
                        p->current.line, p->current.column,
                        "Expected function name after (define (");
      }
      AST *fname = ast_new_symbol(p->current.value);
      fname->line = p->current.line;
      fname->column = p->current.column;
      fname->end_column = p->current.column + strlen(p->current.value);
      p->current = lexer_next_token(p->lexer);

      // Parse signature
      ASTParam *params = NULL;
      int count = 0;
      char *ret_type = NULL;
      bool has_effect_arrows = false;
      char **qualifier_rows = NULL;
      char **qualifier_traits = NULL;
      size_t qualifier_count = 0;
      char *class_context = NULL;
      int implicit_count = 0;
      parse_fn_signature(p, &params, &count, &ret_type, &has_effect_arrows,
                         &class_context, &qualifier_rows, &qualifier_traits,
                         &qualifier_count, &implicit_count);
      /* Also accept Scheme-style placement of a return annotation after the
       * parameter list: (define (f x) -> Result body).  The signature parser
       * already owns annotations written inside the parameter list. */
      if (!ret_type && p->current.type == TOK_ARROW) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type != TOK_SYMBOL || !p->current.value)
          READER_ERROR_ID(MON_DIAG_FUNCTION_RETURN_TYPE_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected return type after '->'");
        ret_type = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
      }
      int hidden_index_count = 0;
      char *shape_signature =
          reader_function_shape_signature(params, count, ret_type);
      if (!shape_signature)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, fname->line,
                        fname->column,
                        "out of memory building function shape signature");
      int generated_hidden_prefix =
          reader_append_hidden_nat_indices(&params, &count, shape_signature);
      free(shape_signature);
      if (generated_hidden_prefix < 0)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, fname->line,
                        fname->column,
                        "out of memory binding implicit Nat indices");
      hidden_index_count = generated_hidden_prefix;
      hidden_index_count += implicit_count;
      int source_param_count = reader_explicit_source_param_count(
          params, count, generated_hidden_prefix);
      register_local_func_arity(fname->symbol, source_param_count);

      // Parse optional metadata BEFORE body
      // Skip metadata scan when zero params — the next expression
      // is always the body, never a docstring, since there is nothing
      // for a docstring to document before the body in a zero-param form.
      DefineMetadata meta = {NULL, NULL, false, false, 0};
      if (source_param_count > 0) {
        meta = parse_define_metadata(p);
      }
      while (parser_current_is_line_directive(p))
        parser_skip_line_directive(p);

      // Body
      AST **body_exprs = NULL;
      int body_count = 0;
      int body_cap = 0;
      AST *pattern_match = NULL;
      g_scope_depth++;

      // Pattern matching sugar: body does not start with (
      if (ret_type != NULL && p->current.type != TOK_RPAREN &&
          p->current.type != TOK_EOF) {

        /* Peek ahead to confirm '->' exists at depth 0 before
         * entering pmatch mode. A plain expression body (e.g.
         * just `x`) has no '->' and must be parsed normally. */
        bool body_has_arrow =
            (p->current.type == TOK_ARROW || p->current.type == TOK_PIPE ||
             (p->current.type == TOK_SYMBOL && p->current.value &&
              strcmp(p->current.value, "|") == 0));
        {
          Lexer peek_lex = *p->lexer;
          /* Start peeking from NEXT token — do NOT free p->current.value
           * since p->current is still live and will be parsed below. */
          Token peek_cur = lexer_next_token(&peek_lex);
          int depth =
              (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET)
                  ? 1
                  : 0;
          while (!(peek_cur.type == TOK_RPAREN && depth == 0) &&
                 peek_cur.type != TOK_EOF && peek_cur.type != TOK_KEYWORD) {
            /* Skip #line directive tokens transparently:
             * (#line N COL) — the lexer normally handles these but
             * in peek mode we are using a cloned lexer that does NOT
             * call lexer_next_token's #line handler, so the tokens
             * leak through as LPAREN + SYMBOL("#line") + NUMBER + NUMBER +
             * RPAREN. A stray LPAREN from a #line directive inflates depth and
             * hides the '->' tokens we are looking for at depth 0.
             * Detect and skip the entire (#line N COL) sequence here. */
            if (peek_cur.type == TOK_LPAREN) {
              Lexer tmp_lex = peek_lex;
              Token tmp_tok = lexer_next_token(&tmp_lex);
              bool is_line_directive =
                  (tmp_tok.type == TOK_SYMBOL && tmp_tok.value &&
                   strcmp(tmp_tok.value, "#line") == 0);
              free(tmp_tok.value);
              if (is_line_directive) {
                /* consume (#line N COL) entirely in peek_lex */
                free(peek_cur.value);
                peek_cur = lexer_next_token(&peek_lex); /* '#line' */
                free(peek_cur.value);
                peek_cur = lexer_next_token(&peek_lex); /* N */
                free(peek_cur.value);
                peek_cur = lexer_next_token(&peek_lex); /* COL */
                free(peek_cur.value);
                peek_cur = lexer_next_token(&peek_lex); /* ')' */
                free(peek_cur.value);
                peek_cur = lexer_next_token(&peek_lex); /* next real token */
                continue;
              }
            }
            if (peek_cur.type == TOK_LPAREN || peek_cur.type == TOK_LBRACKET)
              depth++;
            if ((peek_cur.type == TOK_RPAREN ||
                 peek_cur.type == TOK_RBRACKET) &&
                depth > 0)
              depth--;
            if (peek_cur.type == TOK_ARROW && depth == 0) {
              body_has_arrow = true;
              free(peek_cur.value);
              break;
            }
            if ((peek_cur.type == TOK_PIPE ||
                 (peek_cur.type == TOK_SYMBOL && peek_cur.value &&
                  strcmp(peek_cur.value, "|") == 0)) &&
                depth == 0) {
              body_has_arrow = true;
              free(peek_cur.value);
              break;
            }
            free(peek_cur.value);
            peek_cur = lexer_next_token(&peek_lex);
          }
          if (!body_has_arrow)
            free(peek_cur.value);
        }
        if (body_has_arrow) {
          AST *pm = parse_pmatch_clauses(p, source_param_count);
          pm->line = fname->line;
          pm->column = fname->column;
          if (!reader_pad_implicit_pmatch_patterns(pm, params, count,
                                                   generated_hidden_prefix))
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, fname->line,
                            fname->column,
                            "out of memory padding implicit function patterns");
          pmatch_validate_ignored_signature_params(pm, params, count);
          pmatch_rename_anon_params(pm, params, count);
          pattern_match = ast_clone(pm);
          ASTParam *pm_params = params;
          AST *desugared = pmatch_desugar(pm, pm_params, count);
          for (int _i = 0; _i < pm->pmatch.clause_count; _i++) {
            ASTPMatchClause *cl = &pm->pmatch.clauses[_i];
            for (int _j = 0; _j < cl->pattern_count; _j++)
              ast_pattern_free(&cl->patterns[_j]);
            free(cl->patterns);
          }
          free(pm->pmatch.clauses);
          ast_free_shell(pm);
          body_cap = 1;
          body_exprs = malloc(sizeof(AST *) * body_cap);
          body_exprs[0] = desugared;
          body_count = 1;
        } else {
          while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF &&
                 p->current.type != TOK_KEYWORD) {
            DA_PUSH(body_exprs, body_count, body_cap, parse_expr(p));
          }
        }
      }
      /* Fall-through: parse remaining body expressions if not already
       * handled by pmatch (body_count == 0 means nothing parsed yet). */
      while (parser_current_is_line_directive(p))
        parser_skip_line_directive(p);
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF &&
             p->current.type != TOK_KEYWORD) {
        AST *e = parse_expr(p);
        /* Skip #line directive nodes that leaked through as AST_LIST
         * with head symbol "#line" — they are location markers only. */
        if (e->type == AST_LIST && e->list.count >= 1 &&
            e->list.items[0]->type == AST_SYMBOL &&
            strcmp(e->list.items[0]->symbol, "#line") == 0) {
          ast_free(e);
          continue;
        }
        DA_PUSH(body_exprs, body_count, body_cap, e);
      }
      g_scope_depth--;
      if (body_count == 0) {
        READER_ERROR_ID(MON_DIAG_FUNCTION_BODY_REQUIRED, p->current.line,
                        p->current.column, "function body cannot be empty");
      }
      AST *body = body_exprs[body_count - 1]; // last expr = return value

      // Parse optional metadata AFTER body
      DefineMetadata meta2 = parse_define_metadata(p);
      if (meta2.docstring) {
        free(meta.docstring);
        meta.docstring = meta2.docstring;
        meta2.docstring = NULL;
      }
      if (meta2.alias_name) {
        free(meta.alias_name);
        meta.alias_name = meta2.alias_name;
        meta2.alias_name = NULL;
      }
      if (meta2.naked_set) {
        meta.naked = meta2.naked;
        meta.naked_set = true;
      }
      free(meta2.docstring);
      free(meta2.alias_name);

      // Expect closing ')' for the define
      if (p->current.type != TOK_RPAREN) {
        READER_ERROR_ID(MON_DIAG_FUNCTION_DEFINITION_CLOSE_MISSING,
                        p->current.line, p->current.column,
                        "Expected ')' after define body");
      }
      int end_column = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);

      // Validate naked functions have at least one (asm ...) block
      if (meta.naked) {
        bool has_asm = false;

        if (body->type == AST_ASM) {
          has_asm = true;
        } else if (body->type == AST_LIST) {
          for (size_t i = 0; i < body->list.count; i++) {
            if (body->list.items[i]->type == AST_ASM) {
              has_asm = true;
              break;
            }
          }
        }

        if (!has_asm) {
          READER_ERROR_ID(
              MON_DIAG_NAKED_FUNCTION_ASSEMBLY_REQUIRED, body->line,
              body->column,
              "naked function '%s' must contain at least one "
              "(asm ...) block to manage the prologue and epilogue manually. ",
              fname->symbol);
        }
      }

      AST *lambda = ast_new_lambda(params, count, ret_type, meta.docstring,
                                   meta.alias_name, meta.naked, body,
                                   body_exprs, body_count);
      lambda->lambda.hidden_index_count = hidden_index_count;
      while (lambda->lambda.erased_hidden_index_count < hidden_index_count) {
        int hidden = lambda->lambda.erased_hidden_index_count;
        const char *name = params[hidden].name;
        bool used = pattern_match
                        ? reader_ast_mentions_name(pattern_match, name)
                        : reader_ast_array_mentions_name(
                              body_exprs, (size_t)body_count, name);
        if (used)
          break;
        lambda->lambda.erased_hidden_index_count++;
      }
      lambda->lambda.has_effect_arrows = has_effect_arrows;
      lambda->lambda.class_context = class_context;
      lambda->lambda.effect_qualifier_rows = qualifier_rows;
      lambda->lambda.pattern_match = pattern_match;

      free(meta.docstring);
      free(meta.alias_name);

      lambda->line = fname->line;
      lambda->column = fname->column;
      lambda->end_column = end_column;

      AST *result = ast_new_list();
      ast_list_append(result, ast_new_symbol("define"));
      ast_list_append(result, fname);
      ast_list_append(result, lambda);

      result->line = start_line;
      result->column = start_column;
      result->end_column = end_column;

      ast_free(list);
      return result;

    } else {
      // (define name value [:doc ""] [:alias sym])
    define_value_path:;
      AST *name_ast;
      char *inline_alias = NULL;

      if (p->current.type == TOK_LBRACKET) {
        int bracket_line = p->current.line;
        int bracket_col = p->current.column;
        p->current = lexer_next_token(p->lexer); // consume '['
        if (p->current.type != TOK_SYMBOL)
          READER_ERROR_ID(MON_DIAG_FUNCTION_DEFINITION_NAME_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected variable name in typed define");
        /* Build a list AST [name :: Type] so parse_type_annotation works */
        AST *bracket_list = ast_new_list();
        bracket_list->line = bracket_line;
        bracket_list->column = bracket_col;
        name_ast = ast_new_symbol(p->current.value);
        name_ast->line = p->current.line;
        name_ast->column = p->current.column;
        ast_list_append(bracket_list, name_ast);
        p->current = lexer_next_token(p->lexer); // consume name
        /* Value bindings may spell an exported alias directly in the
         * bracket form: [ascii-name unicode-alias :: Type].  Keep the
         * alias as define metadata while retaining the canonical
         * binding name in the type annotation list. */
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, ":") != 0 &&
            strcmp(p->current.value, "::") != 0) {
          Lexer saved_lex = *p->lexer;
          Token peek_alias = lexer_next_token(p->lexer);
          bool followed_by_separator =
              peek_alias.type == TOK_COLON || peek_alias.type == TOK_ARROW ||
              (peek_alias.type == TOK_SYMBOL && peek_alias.value &&
               strcmp(peek_alias.value, "::") == 0);
          free(peek_alias.value);
          *p->lexer = saved_lex;
          if (followed_by_separator) {
            inline_alias = my_strdup(p->current.value);
            p->current = lexer_next_token(p->lexer);
          }
        }
        if (p->current.type == TOK_COLON ||
            (p->current.type == TOK_SYMBOL &&
             (strcmp(p->current.value, "::") == 0 ||
              strcmp(p->current.value, ":") == 0)) ||
            p->current.type == TOK_ARROW) {
          bool is_arrow = (p->current.type == TOK_ARROW);
          ast_list_append(bracket_list, ast_new_symbol(is_arrow ? "->" : "::"));
          p->current = lexer_next_token(p->lexer); // consume ':', '::', or '->'
          /* [name -> T] is sugar for [name :: Pointer :: T] */
          if (is_arrow) {
            /* collect all tokens until ']' */
            while (p->current.type != TOK_RBRACKET &&
                   p->current.type != TOK_EOF) {
              const char *tv =
                  p->current.value
                      ? p->current.value
                      : (p->current.type == TOK_ARROW ? "->" : NULL);
              if (tv)
                ast_list_append(bracket_list, ast_new_symbol(tv));
              p->current = lexer_next_token(p->lexer);
            }
          } else {
            /* Collect the full type annotation until the matching
             * typed-binding ']'. Types may contain parentheses,
             * nested brackets, arrows, numbers, and separators:
             *   [x :: (Char)]
             *   [x :: Arr :: 256 :: U8]
             *   [x :: (a -> b)]
             */
            int type_depth = 0;
            while (p->current.type != TOK_EOF) {
              if (p->current.type == TOK_RBRACKET && type_depth == 0) {
                break;
              }

              if (p->current.type == TOK_LPAREN) {
                ast_list_append(bracket_list, ast_new_symbol("("));
                type_depth++;
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_RPAREN) {
                ast_list_append(bracket_list, ast_new_symbol(")"));
                if (type_depth > 0)
                  type_depth--;
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_LBRACKET) {
                ast_list_append(bracket_list, ast_new_symbol("["));
                type_depth++;
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_LBRACE) {
                ast_list_append(bracket_list, ast_new_symbol("{"));
                type_depth++;
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_RBRACKET) {
                ast_list_append(bracket_list, ast_new_symbol("]"));
                if (type_depth > 0)
                  type_depth--;
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_RBRACE) {
                ast_list_append(bracket_list, ast_new_symbol("}"));
                if (type_depth > 0)
                  type_depth--;
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_DOTDOT) {
                ast_list_append(bracket_list, ast_new_symbol(".."));
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_ARROW) {
                ast_list_append(bracket_list, ast_new_symbol("->"));
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_QUOTE && type_depth > 0) {
                p->current = lexer_next_token(p->lexer);
                if (p->current.type != TOK_SYMBOL)
                  compiler_error_id(
                      MON_DIAG_SYMBOLIC_RELATION_ROLE_NAME_REQUIRED,
                      p->current.line, p->current.column,
                      "symbolic relation roles use 'name notation");
                ast_list_append(bracket_list, ast_new_symbol("Symbol"));
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_COLON) {
                /* The lexer may expose the two characters of
                 * `::` as adjacent TOK_COLON tokens.  The
                 * first one was already consumed as the
                 * binding separator; do not manufacture a
                 * second `::` in the canonical AST. */
                bool previous_is_separator =
                    bracket_list->list.count > 0 &&
                    bracket_list->list.items[bracket_list->list.count - 1]
                            ->type == AST_SYMBOL &&
                    strcmp(
                        bracket_list->list.items[bracket_list->list.count - 1]
                            ->symbol,
                        "::") == 0;
                if (!previous_is_separator)
                  ast_list_append(bracket_list, ast_new_symbol("::"));
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_SYMBOL) {
                if (strcmp(p->current.value, ":") == 0 ||
                    strcmp(p->current.value, "::") == 0) {
                  ast_list_append(bracket_list, ast_new_symbol("::"));
                } else {
                  ast_list_append(bracket_list,
                                  ast_new_symbol(p->current.value));
                }
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_NUMBER) {
                AST *num = ast_new_number(0.0, p->current.value);
                const char *v = p->current.value;
                if (v[0] == '0' && (v[1] == 'x' || v[1] == 'X')) {
                  num->raw_int = strtoull(v, NULL, 16);
                  num->has_raw_int = true;
                  num->number = (double)(uint64_t)num->raw_int;
                } else if (strchr(v, '.') || strchr(v, 'e')) {
                  num->number = atof(v);
                } else {
                  num->raw_int = strtoull(v, NULL, 10);
                  num->has_raw_int = true;
                  num->number = (double)num->raw_int;
                }
                ast_list_append(bracket_list, num);
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              if (p->current.type == TOK_STRING) {
                AST *type_literal = ast_new_string(p->current.value);
                type_literal->line = p->current.line;
                type_literal->column = p->current.column;
                ast_list_append(bracket_list, type_literal);
                p->current = lexer_next_token(p->lexer);
                continue;
              }

              break;
            }
          }
        }
        if (p->current.type != TOK_RBRACKET)
          compiler_error_id(MON_DIAG_TYPED_BINDING_CLOSE_MISSING,
                            p->current.line, p->current.column,
                            "Expected ']' to close typed variable binding");
        p->current = lexer_next_token(p->lexer); // consume ']'
        name_ast = bracket_list;
      } else if (p->current.type == TOK_SYMBOL) {
        name_ast = ast_new_symbol(p->current.value);
        name_ast->line = p->current.line;
        name_ast->column = p->current.column;
        register_local_func_arity(p->current.value, 0);
        p->current = lexer_next_token(p->lexer);
      } else {
        compiler_error_id(MON_DIAG_DEFINE_BINDING_NAME_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected variable name after define");
      }

      /* Inline type annotation sugar on value defines:
       *   (define name :: Type value)
       *   (define name :: Pointer :: T value)
       *   (define name -> Type value)
       * Consume and discard the annotation; [name :: T] is canonical.
       * Algorithm: consume the separator (:: or ->) then consume
       * symbol tokens as long as the NEXT token is also :: or ->.
       * Stop when next token is not a type separator — it is the value. */
      if (p->current.type == TOK_ARROW ||
          (p->current.type == TOK_SYMBOL && p->current.value &&
           strcmp(p->current.value, "::") == 0)) {
        p->current = lexer_next_token(p->lexer); /* consume '::' or '->' */
        /* consume type component symbols greedily */
        while (p->current.type == TOK_SYMBOL && p->current.value) {
          /* peek at the token after this symbol */
          Lexer saved_lex = *p->lexer;
          Token peek = lexer_next_token(p->lexer);
          bool peek_is_sep = (peek.type == TOK_ARROW) ||
                             (peek.type == TOK_SYMBOL && peek.value &&
                              strcmp(peek.value, "::") == 0);
          free(peek.value);
          *p->lexer = saved_lex;
          /* consume this type symbol */
          p->current = lexer_next_token(p->lexer);
          if (peek_is_sep) {
            /* consume the separator and continue */
            p->current = lexer_next_token(p->lexer);
          } else {
            /* next is the value expression — stop */
            break;
          }
        }
      }

      // Bounded/dynamic axis annotations describe nested collection shapes;
      // their rows may have different lengths while each axis remains within
      // its declared bounds. Exact matrix annotations retain rectangularity.
      bool allow_bounded_ragged_matrix = g_allow_bounded_ragged_matrix;
      g_allow_bounded_ragged_matrix = allow_bounded_ragged_matrix ||
                                      reader_type_allows_ragged_axes(name_ast);

      // Parse the value FIRST — no pre-value metadata scan
      AST *value_ast = parse_expr(p);
      g_allow_bounded_ragged_matrix = allow_bounded_ragged_matrix;
      AST **local_body = NULL;
      size_t local_body_count = 0;
      size_t local_body_capacity = 0;
      if (_came_from_def) {
        while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
          AST *expression = parse_expr(p);
          if (local_body_count == local_body_capacity) {
            size_t next_capacity =
                local_body_capacity ? local_body_capacity * 2 : 4;
            AST **grown =
                realloc(local_body, next_capacity * sizeof(*local_body));
            if (!grown)
              READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                              p->current.column,
                              "out of memory parsing local definition body");
            local_body = grown;
            local_body_capacity = next_capacity;
          }
          local_body[local_body_count++] = expression;
        }
      }
      /* Wisp's historical colon-section grouping can wrap an
       * expression judgment in a one-element array.  This is grouping,
       * not a collection value: preserve the judgment as the RHS of
       * the definition so `p = e : T` means `p = (e : T)`. */
      if (value_ast && value_ast->type == AST_ARRAY &&
          value_ast->array.element_count == 1 && value_ast->array.elements[0] &&
          value_ast->array.elements[0]->type == AST_JUDGMENT) {
        AST *judgment = value_ast->array.elements[0];
        free(value_ast->array.elements);
        value_ast->array.elements = NULL;
        value_ast->array.element_count = 0;
        value_ast->array.element_capacity = 0;
        ast_free(value_ast);
        value_ast = judgment;
      }

      /* Skip any #line directive nodes that leaked through */
      while (p->current.type == TOK_LPAREN) {
        /* peek: is it a #line node? */
        Lexer saved_lex = *p->lexer;
        Token saved_cur = p->current;
        Token peek = lexer_next_token(p->lexer);
        if (peek.type == TOK_SYMBOL && peek.value &&
            strcmp(peek.value, "#line") == 0) {
          /* consume the whole (#line N COL) */
          free(peek.value);
          while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF)
            p->current = lexer_next_token(p->lexer);
          if (p->current.type == TOK_RPAREN)
            p->current = lexer_next_token(p->lexer);
        } else {
          free(peek.value);
          *p->lexer = saved_lex;
          p->current = saved_cur;
          break;
        }
      }

      // THEN parse metadata after the value
      DefineMetadata meta = parse_define_metadata(p);
      if (!meta.alias_name && inline_alias)
        meta.alias_name = inline_alias;
      else
        free(inline_alias);

      // Also accept a bare string as docstring (wisp style)
      if (!meta.docstring && p->current.type == TOK_STRING) {
        meta.docstring = strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
      }

      if (p->current.type != TOK_RPAREN) {
        READER_ERROR_ID(MON_DIAG_FUNCTION_DEFINITION_CLOSE_MISSING,
                        p->current.line, p->current.column,
                        "Expected ')' to close define");
      }

      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);

      AST *result = ast_new_list();
      ast_list_append(result, ast_new_symbol("define"));
      ast_list_append(result, name_ast);
      ast_list_append(result, value_ast);

      if (meta.docstring || meta.alias_name) {
        ast_list_append(result, meta.docstring ? ast_new_string(meta.docstring)
                                               : ast_new_symbol("__no_doc__"));
        ast_list_append(result, meta.alias_name
                                    ? ast_new_symbol(meta.alias_name)
                                    : ast_new_symbol("__no_alias__"));
      }

      if (local_body_count) {
        AST *begin = ast_new_list();
        ast_list_append(begin, ast_new_symbol("begin"));
        ast_list_append(begin, result);
        for (size_t i = 0; i < local_body_count; i++)
          ast_list_append(begin, local_body[i]);
        begin->line = result->line;
        begin->column = result->column;
        begin->end_column = result->end_column;
        result = begin;
      }
      free(local_body);
      free(meta.docstring);
      free(meta.alias_name);

      ast_free(list);
      result->line = start_line;
      result->column = start_column;
      result->end_column = end_col;
      return result;
    }
  }

  // Detect (asm mnemonic operand1 operand2 ...)
  // Flat syntax: all tokens are part of one instruction line
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "asm") == 0) {

    int asm_start_line = p->current.line;
    int asm_start_column = p->current.column;

    p->current = lexer_next_token(p->lexer);

    // Collect all tokens as a single flat instruction
    AST *inst_list = ast_new_list();

    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {

      AST *token = parse_expr_base(p);
      ast_list_append(inst_list, token);
    }

    if (p->current.type != TOK_RPAREN) {
      compiler_error_id(MON_DIAG_ASM_BLOCK_CLOSE_MISSING, p->current.line,
                        p->current.column, "Expected ')' to close asm block");
    }

    int end_column = p->current.column + 1;
    p->current = lexer_next_token(p->lexer);

    // Wrap the single instruction in an array
    AST **instructions = malloc(sizeof(AST *));
    instructions[0] = inst_list;

    AST *asm_node = ast_new_asm(instructions, 1);
    asm_node->line = asm_start_line;
    asm_node->column = asm_start_column;
    asm_node->end_column = end_column;

    ast_free(list);
    return asm_node;
  }

  // Type alias or refinement type
  // (type Code List)                        — simple alias
  // (type Positive { x ∈ Int | (> x 0) })  — refinement type
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "type") == 0) {

    int tline = p->current.line, tcol = p->current.column;
    p->current = lexer_next_token(p->lexer); // consume 'type'

    if (!p->current.value || p->current.type == TOK_EOF ||
        p->current.type == TOK_RPAREN) {
      compiler_error_id(MON_DIAG_TYPE_DECLARATION_NAME_REQUIRED,
                        p->current.line, p->current.column,
                        "Expected type name after 'type'");
    }
    char *type_name = my_strdup(p->current.value);
    if (type_name[0] >= 'a' && type_name[0] <= 'z')
      reader_warning_with_id(
          MON_DIAG_LOWERCASE_TYPE_NAME, parser_get_filename(), p->current.line,
          p->current.column,
          "type name '%s' should start with a capital letter", type_name);
    p->current = lexer_next_token(p->lexer);
    char **type_parameters = NULL;
    size_t type_parameter_count = 0;
    if (p->current.type == TOK_LPAREN) {
      Lexer probe = *p->lexer;
      size_t parameter_count = 0;
      bool simple_parameter_group = true;
      Token token;
      while ((token = lexer_next_token(&probe)).type != TOK_EOF) {
        if (token.type == TOK_RPAREN) {
          free(token.value);
          break;
        }
        if (token.type == TOK_SYMBOL && token.value &&
            strcmp(token.value, ",") == 0) {
          free(token.value);
          continue;
        }
        if (token.type != TOK_SYMBOL || !token.value ||
            !islower((unsigned char)token.value[0])) {
          simple_parameter_group = false;
          free(token.value);
          break;
        }
        parameter_count++;
        free(token.value);
      }
      Token after_group = lexer_next_token(&probe);
      bool has_parameter_alias_target =
          simple_parameter_group && parameter_count > 0 &&
          ((after_group.type == TOK_SYMBOL && after_group.value &&
            (strcmp(after_group.value, "=") == 0 ||
             strcmp(after_group.value, "::") == 0 ||
             isupper((unsigned char)after_group.value[0]))) ||
           after_group.type == TOK_LPAREN || after_group.type == TOK_LBRACE ||
           after_group.type == TOK_LBRACKET);
      free(after_group.value);
      if (has_parameter_alias_target) {
        type_parameters = calloc(parameter_count, sizeof(*type_parameters));
        if (!type_parameters)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, tline, tcol,
                          "out of memory recording type alias parameters");
        p->current = lexer_next_token(p->lexer);
        while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
          if (p->current.type == TOK_SYMBOL && p->current.value &&
              strcmp(p->current.value, ",") == 0) {
            p->current = lexer_next_token(p->lexer);
            continue;
          }
          if (p->current.type != TOK_SYMBOL || !p->current.value ||
              !islower((unsigned char)p->current.value[0]))
            compiler_error_id(MON_DIAG_TYPE_ALIAS_TARGET_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected a lowercase type parameter");
          type_parameters[type_parameter_count++] = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_RPAREN)
          p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            (strcmp(p->current.value, "=") == 0 ||
             strcmp(p->current.value, "::") == 0))
          p->current = lexer_next_token(p->lexer);
      }
    } else if (p->current.type == TOK_SYMBOL && p->current.value &&
               islower((unsigned char)p->current.value[0])) {
      Lexer probe = *p->lexer;
      size_t parameter_count = 1;
      bool has_parameter_alias_target = false;
      for (;;) {
        Token next = lexer_next_token(&probe);
        if (next.type == TOK_SYMBOL && next.value &&
            (strcmp(next.value, "=") == 0 || strcmp(next.value, "::") == 0)) {
          has_parameter_alias_target = true;
          free(next.value);
          break;
        }
        if (next.type == TOK_SYMBOL && next.value &&
            islower((unsigned char)next.value[0])) {
          parameter_count++;
          free(next.value);
          continue;
        }
        has_parameter_alias_target = next.type == TOK_LPAREN ||
                                     next.type == TOK_LBRACE ||
                                     next.type == TOK_LBRACKET ||
                                     (next.type == TOK_SYMBOL && next.value &&
                                      isupper((unsigned char)next.value[0]));
        {
          free(next.value);
          break;
        }
      }
      if (has_parameter_alias_target) {
        type_parameters = calloc(parameter_count, sizeof(*type_parameters));
        if (!type_parameters)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, tline, tcol,
                          "out of memory recording type alias parameters");
        for (size_t i = 0; i < parameter_count; i++) {
          if (p->current.type != TOK_SYMBOL || !p->current.value ||
              !islower((unsigned char)p->current.value[0]))
            compiler_error_id(MON_DIAG_TYPE_ALIAS_TARGET_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected a lowercase type parameter");
          type_parameters[type_parameter_count++] = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            (strcmp(p->current.value, "=") == 0 ||
             strcmp(p->current.value, "::") == 0))
          p->current = lexer_next_token(p->lexer);
      }
    }
    /* Declaration punctuation is accepted in both mathematical forms:
     * `type T = {...}` and `type T :: {...}`.  It is not part of the
     * represented type and must be consumed before set disambiguation. */
    if (p->current.type == TOK_COLON) {
      p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_COLON)
        p->current = lexer_next_token(p->lexer);
    } else if (p->current.type == TOK_SYMBOL && p->current.value &&
               (strcmp(p->current.value, "=") == 0 ||
                strcmp(p->current.value, "::") == 0)) {
      p->current = lexer_next_token(p->lexer);
    }

    /* Braced type definitions have two deliberately distinct forms:
     *   { x ∈ Base | predicate }  predicate refinement
     *   {Red Green Blue}          finite union of singleton types
     * parse_set performs the syntactic disambiguation. */
    if (p->current.type == TOK_LBRACE) {
      AST *body = parse_expr(p);
      if (!body || (body->type != AST_REFINEMENT && body->type != AST_SET &&
                    body->type != AST_RANGE)) {
        compiler_error_id(MON_DIAG_INVALID_TYPE_DEFINITION_BODY,
                          p->current.line, p->current.column,
                          "Expected finite type set {v1 v2 ...} or "
                          "refinement {x ∈ T | predicate}");
      }

      if (body->type == AST_RANGE) {
        char integer_base[16];
        int integer_policy = INTEGER_OVERFLOW_TRAP;
        bool bounded_integer = integer_policy_name_parse(
            type_name, integer_base, sizeof(integer_base), &integer_policy);
        if (!bounded_integer)
          compiler_error_id(
              MON_DIAG_BOUNDED_RANGE_REQUIRES_INTEGER_REPRESENTATION,
              body->line, body->column,
              "Bare bounded ranges require an integer representation type");
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            (strcmp(p->current.value, "⟲") == 0 ||
             strcmp(p->current.value, "⊓") == 0 ||
             strcmp(p->current.value, "?") == 0))
          p->current = lexer_next_token(p->lexer);
        if (p->current.type != TOK_RPAREN)
          compiler_error_id(
              MON_DIAG_BOUNDED_INTEGER_OVERFLOW_POLICY_REQUIRED,
              p->current.line, p->current.column,
              "Expected overflow policy or ')' after bounded integer type");
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        ast_free(body);
        ast_free(list);
        char hidden_name[64];
        const char *bounded_name = type_name;
        if (strcmp(type_name, integer_base) == 0) {
          snprintf(hidden_name, sizeof(hidden_name), "Builtin%sPolicy",
                   integer_base);
          bounded_name = hidden_name;
        }
        AST *bounded = ast_new_refinement(bounded_name, NULL, integer_base,
                                          NULL, NULL, NULL);
        bounded->line = tline;
        bounded->column = tcol;
        bounded->end_column = end_col;
        free(type_name);
        return bounded;
      }

      if (body->type == AST_SET) {
        /* In a type module, `◯` is Self: the module's own type name. The
         * family members are not aliases for one another. */
        if (strcmp(type_name, "◯") == 0) {
          for (size_t i = 0; i < body->set.element_count; i++) {
            if (body->set.elements[i]->type != AST_SYMBOL)
              compiler_error_id(MON_DIAG_INVALID_SELF_TYPE_SET_MEMBER,
                                body->set.elements[i]->line,
                                body->set.elements[i]->column,
                                "Self type-set members must be named types");
            for (size_t j = 0; j < i; j++)
              if (strcmp(body->set.elements[j]->symbol,
                         body->set.elements[i]->symbol) == 0)
                compiler_error_id(MON_DIAG_DUPLICATE_SELF_TYPE_MEMBER,
                                  body->set.elements[i]->line,
                                  body->set.elements[i]->column,
                                  "Self type set has duplicate member '%s'",
                                  body->set.elements[i]->symbol);
          }
          char self_type[256];
          if (!reader_self_family_name(self_type, sizeof(self_type), body))
            compiler_error_id(MON_DIAG_SELF_TYPE_SOURCE_FILENAME_REQUIRED,
                              tline, tcol,
                              "Self type declaration requires a source file "
                              "named Type.mon");
          memcpy(g_reader_self_type_name, self_type, strlen(self_type) + 1);
          for (size_t i = 0; i < g_reader_self_type_member_count; i++)
            free(g_reader_self_type_members[i]);
          free(g_reader_self_type_members);
          g_reader_self_type_members = calloc(
              body->set.element_count, sizeof(*g_reader_self_type_members));
          if (!g_reader_self_type_members)
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, tline, tcol,
                            "out of memory while recording Self type members");
          g_reader_self_type_member_count = body->set.element_count;
          for (size_t i = 0; i < body->set.element_count; i++) {
            g_reader_self_type_members[i] =
                my_strdup(body->set.elements[i]->symbol);
            if (!type_family_member_register(self_type,
                                             g_reader_self_type_members[i]))
              READER_ERROR_ID(MON_DIAG_SELF_TYPE_MEMBER_REGISTRATION_FAILED,
                              body->set.elements[i]->line,
                              body->set.elements[i]->column,
                              "cannot register self type member '%s' for '%s'",
                              g_reader_self_type_members[i], self_type);
          }

          int end_col = p->current.column + 1;
          if (p->current.type != TOK_RPAREN)
            compiler_error_id(MON_DIAG_SELF_TYPE_SET_CLOSE_MISSING,
                              p->current.line, p->current.column,
                              "Expected ')' after Self type set");
          p->current = lexer_next_token(p->lexer);
          ast_free(body);
          ast_free(list);
          AST *family =
              ast_new_refinement(type_name, NULL, self_type, NULL, NULL, NULL);
          family->line = tline;
          family->column = tcol;
          family->end_column = end_col;
          free(type_name);
          return family;
        }
        /* Policy-marked bounded integer sets are representation
         * declarations, not finite enums.  Keep their native storage
         * type and consume the surface overflow algebra here; later
         * compiler phases attach the constructor policy. */
        char integer_base[16];
        int integer_policy = INTEGER_OVERFLOW_TRAP;
        bool bounded_integer =
            body->set.element_count == 1 &&
            body->set.elements[0]->type == AST_RANGE &&
            integer_policy_name_parse(type_name, integer_base,
                                      sizeof(integer_base), &integer_policy);
        if (bounded_integer) {
          if (p->current.type == TOK_SYMBOL && p->current.value &&
              (strcmp(p->current.value, "⟲") == 0 ||
               strcmp(p->current.value, "⊓") == 0 ||
               strcmp(p->current.value, "?") == 0))
            p->current = lexer_next_token(p->lexer);
          if (p->current.type != TOK_RPAREN)
            compiler_error_id(
                MON_DIAG_BOUNDED_INTEGER_OVERFLOW_POLICY_REQUIRED,
                p->current.line, p->current.column,
                "Expected overflow policy or ')' after bounded integer type");
          int end_col = p->current.column + 1;
          p->current = lexer_next_token(p->lexer);
          ast_free(body);
          ast_free(list);
          char hidden_name[64];
          const char *bounded_name = type_name;
          if (strcmp(type_name, integer_base) == 0) {
            snprintf(hidden_name, sizeof(hidden_name), "Builtin%sPolicy",
                     integer_base);
            bounded_name = hidden_name;
          }
          AST *bounded = ast_new_refinement(bounded_name, NULL, integer_base,
                                            NULL, NULL, NULL);
          bounded->line = tline;
          bounded->column = tcol;
          bounded->end_column = end_col;
          free(type_name);
          return bounded;
        }
        /* A closed integral range denotes the corresponding finite
         * set of singleton types: {m..n} = {m, m+1, ..., n}. */
        if (body->set.element_count == 1 &&
            body->set.elements[0]->type == AST_RANGE) {
          AST *range = body->set.elements[0];
          if (!range->range.start || !range->range.end || range->range.step ||
              range->range.start->type != AST_NUMBER ||
              range->range.end->type != AST_NUMBER ||
              !range->range.start->has_raw_int ||
              !range->range.end->has_raw_int)
            compiler_error_id(
                MON_DIAG_FINITE_TYPE_RANGE_BOUNDS_INVALID, range->line,
                range->column,
                "Finite type ranges require closed integral bounds");
          int64_t lo = (int64_t)range->range.start->raw_int;
          int64_t hi = (int64_t)range->range.end->raw_int;
          if (hi < lo || (uint64_t)(hi - lo) > 65535)
            compiler_error_id(
                MON_DIAG_FINITE_TYPE_RANGE_SIZE_INVALID, range->line,
                range->column,
                "Finite type range must be ascending and contain at "
                "most 65536 members");
          size_t count = (size_t)(hi - lo) + 1;
          AST **expanded = malloc(sizeof(AST *) * count);
          for (size_t i = 0; i < count; i++) {
            int64_t value = lo + (int64_t)i;
            expanded[i] = ast_new_number((double)value, NULL);
            expanded[i]->has_raw_int = true;
            expanded[i]->raw_int = (uint64_t)value;
          }
          ast_free(range);
          free(body->set.elements);
          body->set.elements = expanded;
          body->set.element_count = count;
          body->set.element_capacity = count;
        }
        if (body->set.element_count == 0)
          compiler_error_id(
              MON_DIAG_FINITE_TYPE_SET_EMPTY, tline, tcol,
              "Finite type set '%s' must have at least one member", type_name);
        for (size_t i = 0; i < body->set.element_count; i++) {
          ASTType kind = body->set.elements[i]->type;
          if (kind != AST_SYMBOL && kind != AST_NUMBER && kind != AST_STRING &&
              kind != AST_CHAR && kind != AST_KEYWORD) {
            compiler_error_id(
                MON_DIAG_INVALID_FINITE_TYPE_SET_MEMBER,
                body->set.elements[i]->line, body->set.elements[i]->column,
                "Finite type-set members must be singleton literals");
          }
          if (kind == AST_SYMBOL) {
            for (size_t j = 0; j < i; j++)
              if (body->set.elements[j]->type == AST_SYMBOL &&
                  strcmp(body->set.elements[j]->symbol,
                         body->set.elements[i]->symbol) == 0)
                compiler_error_id(
                    MON_DIAG_DUPLICATE_FINITE_TYPE_SET_MEMBER,
                    body->set.elements[i]->line, body->set.elements[i]->column,
                    "Finite type set '%s' has duplicate member '%s'", type_name,
                    body->set.elements[i]->symbol);
          }
        }

        AST **members = body->set.elements;
        size_t member_count = body->set.element_count;
        body->set.elements = NULL;
        body->set.element_count = 0;
        ast_free(body);

        AST *type_set = ast_new_type_set(type_name, members, member_count);
        /* Make the declaration available to later clauses in this
         * parse unit. dep.c re-registers and validates it as the
         * semantic authority before accepting the program. */
        if (!finite_type_set_register_ast(type_name, members, member_count))
          compiler_error_id(
              MON_DIAG_FINITE_TYPE_SET_CONFLICT, tline, tcol,
              "Finite type set '%s' conflicts with an existing definition",
              type_name);
        free(type_name);
        if (p->current.type != TOK_RPAREN)
          compiler_error_id(MON_DIAG_FINITE_TYPE_SET_CLOSE_MISSING,
                            p->current.line, p->current.column,
                            "Expected ')' to close finite type-set definition");
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        ast_free(list);
        type_set->line = tline;
        type_set->column = tcol;
        type_set->end_column = end_col;
        return type_set;
      }

      AST *ref = body;
      /* set the name on the anonymous refinement */
      free(ref->refinement.name);
      ref->refinement.name = my_strdup(type_name);
      free(type_name);

      /* Optional metadata after {}: docstring and/or keywords */
      char *docstring = NULL;
      char *alias_name = NULL;
      if (p->current.type == TOK_STRING) {
        docstring = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
      }

      while (p->current.type == TOK_KEYWORD) {
        if (strcmp(p->current.value, "doc") == 0) {
          p->current = lexer_next_token(p->lexer);
          if (p->current.type == TOK_STRING) {
            free(docstring);
            docstring = my_strdup(p->current.value);
            p->current = lexer_next_token(p->lexer);
          }
        } else if (strcmp(p->current.value, "alias") == 0) {
          p->current = lexer_next_token(p->lexer);
          if (p->current.type == TOK_SYMBOL) {
            free(alias_name);
            alias_name = my_strdup(p->current.value);
            p->current = lexer_next_token(p->lexer);
          }
        } else
          break;
      }
      ref->refinement.docstring = docstring;
      ref->refinement.alias_name = alias_name;

      if (p->current.type != TOK_RPAREN)
        compiler_error_id(MON_DIAG_TYPE_DEFINITION_CLOSE_MISSING,
                          p->current.line, p->current.column,
                          "Expected ')' to close type definition");
      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);

      ast_free(list);
      ref->line = tline;
      ref->column = tcol;
      ref->end_column = end_col;
      return ref;
    }

    /* Simple alias: (type Code List) — sugar for a refinement with no predicate
     */
    char *target_name = NULL;
    bool implicit_alias_close = false;
    int alias_end_col = tcol;
    if (p->current.type == TOK_LPAREN) {
      Lexer probe = *p->lexer;
      int depth = 1;
      bool has_binder_colon = false;
      while (depth > 0) {
        Token token = lexer_next_token(&probe);
        if (token.type == TOK_EOF) {
          free(token.value);
          break;
        }
        if (token.type == TOK_LPAREN)
          depth++;
        else if (token.type == TOK_RPAREN)
          depth--;
        else if (token.type == TOK_COLON && depth == 1)
          has_binder_colon = true;
        free(token.value);
      }
      if (depth == 0 && has_binder_colon) {
        Token after_binder = lexer_next_token(&probe);
        bool parameterized_alias =
            after_binder.type != TOK_EOF && after_binder.type != TOK_RPAREN;
        free(after_binder.value);
        if (parameterized_alias) {
          int group_depth = 1;
          char *pending_name = NULL;
          p->current = lexer_next_token(p->lexer);
          while (group_depth > 0 && p->current.type != TOK_EOF) {
            if (p->current.type == TOK_RPAREN && group_depth == 1) {
              p->current = lexer_next_token(p->lexer);
              break;
            }
            if (p->current.type == TOK_LPAREN ||
                p->current.type == TOK_LBRACKET ||
                p->current.type == TOK_LBRACE)
              group_depth++;
            else if (p->current.type == TOK_RPAREN ||
                     p->current.type == TOK_RBRACKET ||
                     p->current.type == TOK_RBRACE)
              group_depth--;

            if (group_depth == 1 && p->current.type == TOK_SYMBOL &&
                p->current.value &&
                (!pending_name || strcmp(p->current.value, ",") == 0)) {
              if (strcmp(p->current.value, ",") == 0) {
                free(pending_name);
                pending_name = NULL;
              } else if (!pending_name) {
                pending_name = my_strdup(p->current.value);
              }
            } else if (group_depth == 1 && p->current.type == TOK_COLON) {
              if (pending_name && strcmp(pending_name, "_") != 0) {
                char **grown =
                    realloc(type_parameters, sizeof(*type_parameters) *
                                                 (type_parameter_count + 1));
                if (!grown)
                  READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, tline, tcol,
                                  "out of memory recording type alias "
                                  "parameters");
                type_parameters = grown;
                type_parameters[type_parameter_count++] = pending_name;
                pending_name = NULL;
              }
            } else if (group_depth == 1 && p->current.type == TOK_SYMBOL &&
                       p->current.value && strcmp(p->current.value, ",") == 0) {
              free(pending_name);
              pending_name = NULL;
            }
            p->current = lexer_next_token(p->lexer);
          }
          free(pending_name);
          if (p->current.type == TOK_SYMBOL && p->current.value &&
              (strcmp(p->current.value, "=") == 0 ||
               strcmp(p->current.value, "::") == 0))
            p->current = lexer_next_token(p->lexer);
        }
      }
    }
    if (type_parameter_count > 0) {
      char target_buf[4096] = {0};
      size_t target_len = 0;
      TokenType previous_type = TOK_EOF;
      int target_depth = 0;
      while (p->current.type != TOK_EOF) {
        if (p->current.type == TOK_RPAREN && target_depth == 0)
          break;
        TokenType token_type = p->current.type;
        const char *text = p->current.value;
        char punctuation[2] = {0};
        if (token_type == TOK_LPAREN || token_type == TOK_LBRACKET ||
            token_type == TOK_LBRACE) {
          target_depth++;
          punctuation[0] = token_type == TOK_LPAREN     ? '('
                           : token_type == TOK_LBRACKET ? '['
                                                        : '{';
          text = punctuation;
        } else if (token_type == TOK_RPAREN || token_type == TOK_RBRACKET ||
                   token_type == TOK_RBRACE) {
          target_depth--;
          punctuation[0] = token_type == TOK_RPAREN     ? ')'
                           : token_type == TOK_RBRACKET ? ']'
                                                        : '}';
          text = punctuation;
        } else if (token_type == TOK_PIPE) {
          punctuation[0] = '|';
          text = punctuation;
        } else if (token_type == TOK_COLON) {
          punctuation[0] = ':';
          text = punctuation;
        } else if (token_type == TOK_ARROW) {
          text = "->";
        } else if (!text) {
          break;
        }
        size_t text_len = strlen(text);
        bool previous_open = previous_type == TOK_LPAREN ||
                             previous_type == TOK_LBRACKET ||
                             previous_type == TOK_LBRACE;
        bool current_close =
            token_type == TOK_RBRACKET || token_type == TOK_RBRACE;
        size_t separator_len =
            target_len && !previous_open && !current_close ? 1 : 0;
        if (target_len + separator_len + text_len + 1 >= sizeof(target_buf))
          compiler_error_id(MON_DIAG_TYPE_ALIAS_EXPRESSION_TOO_LONG,
                            p->current.line, p->current.column,
                            "Type alias expression is too long");
        if (separator_len)
          target_buf[target_len++] = ' ';
        memcpy(target_buf + target_len, text, text_len);
        target_len += text_len;
        target_buf[target_len] = '\0';
        alias_end_col = p->current.column + (int)text_len;
        previous_type = token_type;
        p->current = lexer_next_token(p->lexer);
      }
      target_name = my_strdup(target_buf);
      implicit_alias_close = p->current.type != TOK_RPAREN;
    } else if (p->current.type == TOK_LPAREN) {
      char target_buf[4096] = {0};
      size_t target_len = 0;
      int depth = 1;
      TokenType previous_type = TOK_EOF;
      p->current = lexer_next_token(p->lexer);
      while (depth > 0 && p->current.type != TOK_EOF) {
        TokenType token_type = p->current.type;
        const char *text = p->current.value;
        char punctuation[2] = {0};
        if (token_type == TOK_LPAREN) {
          depth++;
          punctuation[0] = '(';
          text = punctuation;
        } else if (token_type == TOK_RPAREN) {
          depth--;
          if (depth == 0) {
            p->current = lexer_next_token(p->lexer);
            break;
          }
          punctuation[0] = ')';
          text = punctuation;
        } else if (token_type == TOK_PIPE) {
          punctuation[0] = '|';
          text = punctuation;
        } else if (token_type == TOK_LBRACKET) {
          punctuation[0] = '[';
          text = punctuation;
        } else if (token_type == TOK_RBRACKET) {
          punctuation[0] = ']';
          text = punctuation;
        } else if (!text) {
          break;
        }
        size_t text_len = strlen(text);
        size_t separator_len =
            previous_type == TOK_SYMBOL && token_type == TOK_SYMBOL ? 1 : 0;
        if (target_len + separator_len + text_len + 1 >= sizeof(target_buf))
          compiler_error_id(MON_DIAG_TYPE_ALIAS_EXPRESSION_TOO_LONG,
                            p->current.line, p->current.column,
                            "Type alias expression is too long");
        if (separator_len)
          target_buf[target_len++] = ' ';
        memcpy(target_buf + target_len, text, text_len);
        target_len += text_len;
        target_buf[target_len] = '\0';
        previous_type = token_type;
        p->current = lexer_next_token(p->lexer);
      }
      if (depth != 0)
        compiler_error_id(MON_DIAG_TYPE_ALIAS_EXPRESSION_CLOSE_MISSING,
                          p->current.line, p->current.column,
                          "Expected ')' to close type alias expression");
      target_name = my_strdup(target_buf);
    } else if (p->current.type == TOK_SYMBOL) {
      Lexer probe = *p->lexer;
      int probe_depth = 0;
      bool has_type_operator = false;
      for (;;) {
        Token token = lexer_next_token(&probe);
        if (token.type == TOK_EOF ||
            (token.type == TOK_RPAREN && probe_depth == 0)) {
          free(token.value);
          break;
        }
        if (probe_depth == 0 && (token.type == TOK_PIPE ||
                                 (token.type == TOK_SYMBOL && token.value &&
                                  (strcmp(token.value, "|") == 0 ||
                                   strcmp(token.value, "&") == 0))))
          has_type_operator = true;
        if (token.type == TOK_LPAREN || token.type == TOK_LBRACKET ||
            token.type == TOK_LBRACE)
          probe_depth++;
        else if ((token.type == TOK_RPAREN || token.type == TOK_RBRACKET ||
                  token.type == TOK_RBRACE) &&
                 probe_depth > 0)
          probe_depth--;
        free(token.value);
      }
      if (!has_type_operator) {
        target_name = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
      } else {
        char target_buf[4096] = {0};
        size_t target_len = 0;
        int target_depth = 0;
        while (p->current.type != TOK_EOF) {
          if (p->current.type == TOK_RPAREN && target_depth == 0)
            break;
          const char *text = p->current.value;
          if (p->current.type == TOK_PIPE) {
            text = "|";
          } else if (p->current.type == TOK_LPAREN ||
                     p->current.type == TOK_LBRACKET ||
                     p->current.type == TOK_LBRACE) {
            text = p->current.type == TOK_LPAREN     ? "("
                   : p->current.type == TOK_LBRACKET ? "["
                                                     : "{";
            target_depth++;
          } else if (p->current.type == TOK_RPAREN ||
                     p->current.type == TOK_RBRACKET ||
                     p->current.type == TOK_RBRACE) {
            text = p->current.type == TOK_RPAREN     ? ")"
                   : p->current.type == TOK_RBRACKET ? "]"
                                                     : "}";
            if (target_depth > 0)
              target_depth--;
          } else if (!text) {
            break;
          }
          size_t text_len = strlen(text);
          if (target_len + text_len + 2 >= sizeof(target_buf))
            compiler_error_id(MON_DIAG_TYPE_ALIAS_EXPRESSION_TOO_LONG,
                              p->current.line, p->current.column,
                              "Type alias expression is too long");
          if (target_len > 0)
            target_buf[target_len++] = ' ';
          memcpy(target_buf + target_len, text, text_len);
          target_len += text_len;
          target_buf[target_len] = '\0';
          alias_end_col = p->current.column + (int)text_len;
          p->current = lexer_next_token(p->lexer);
        }
        if (target_depth != 0)
          compiler_error_id(MON_DIAG_TYPE_ALIAS_EXPRESSION_DELIMITER_UNCLOSED,
                            p->current.line, p->current.column,
                            "Unclosed delimiter in type alias expression");
        implicit_alias_close = p->current.type != TOK_RPAREN;
        target_name = my_strdup(target_buf);
      }
    } else {
      compiler_error_id(MON_DIAG_TYPE_ALIAS_TARGET_REQUIRED, p->current.line,
                        p->current.column,
                        "Expected target type name or '{' after type name");
    }

    /* Consume optional metadata: docstring and/or :doc/:alias */
    char *alias_doc = NULL;
    char *alias_name = NULL;
    if (p->current.type == TOK_STRING) {
      alias_doc = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
    }
    while (p->current.type == TOK_KEYWORD) {
      if (strcmp(p->current.value, "doc") == 0) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_STRING) {
          free(alias_doc);
          alias_doc = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
      } else if (strcmp(p->current.value, "alias") == 0) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_SYMBOL) {
          free(alias_name);
          alias_name = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
      } else
        break;
    }

    int end_col = alias_end_col;
    if (p->current.type == TOK_RPAREN) {
      end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
    } else if (!implicit_alias_close) {
      compiler_error_id(MON_DIAG_TYPE_ALIAS_CLOSE_MISSING, p->current.line,
                        p->current.column, "Expected ')' to close type alias");
    }
    ast_free(list);
    /* Represent as AST_REFINEMENT with NULL predicate = pure alias */
    AST *node = ast_new_refinement(type_name, NULL, target_name, NULL,
                                   alias_doc, alias_name);
    node->refinement.type_parameters = type_parameters;
    node->refinement.type_parameter_count = type_parameter_count;
    free(type_name);
    free(target_name);
    free(alias_doc);
    free(alias_name);
    node->line = tline;
    node->column = tcol;
    node->end_column = end_col;
    return node;
  }

  // (class ClassName typevar where
  //     method :: type
  //     (default x y) => body)
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "class") == 0) {

    int cls_line = p->current.line, cls_col = p->current.column;
    p->current = lexer_next_token(p->lexer); // consume 'class'

    char **superclass_names = NULL;
    char **superclass_type_vars = NULL;
    int superclass_count = 0;

    if (p->current.type == TOK_LPAREN) {
      p->current = lexer_next_token(p->lexer);
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, ",") == 0) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }
        if (p->current.type != TOK_SYMBOL)
          compiler_error_id(MON_DIAG_CLASS_SUPERCLASS_NAME_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected superclass name in class constraint");
        char *super_name = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);

        char *super_type_var = parse_class_constraint_type(p);

        superclass_names =
            realloc(superclass_names, sizeof(char *) * (superclass_count + 1));
        superclass_type_vars = realloc(superclass_type_vars,
                                       sizeof(char *) * (superclass_count + 1));
        superclass_names[superclass_count] = super_name;
        superclass_type_vars[superclass_count] = super_type_var;
        superclass_count++;
      }
      if (p->current.type != TOK_RPAREN)
        compiler_error_id(MON_DIAG_CLASS_SUPERCLASS_CLOSE_MISSING,
                          p->current.line, p->current.column,
                          "Expected ')' after superclass constraints");
      p->current = lexer_next_token(p->lexer);
      if (!(p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, "=>") == 0))
        compiler_error_id(MON_DIAG_CLASS_SUPERCLASS_ARROW_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected '=>' after superclass constraints");
      p->current = lexer_next_token(p->lexer);
    }

    if (p->current.type != TOK_SYMBOL)
      compiler_error_id(MON_DIAG_CLASS_NAME_REQUIRED, p->current.line,
                        p->current.column, "Expected class name after 'class'");
    char *cls_name = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer);

    if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF) {
      compiler_error_id(MON_DIAG_CLASS_TYPE_VARIABLE_REQUIRED, p->current.line,
                        p->current.column,
                        "Expected type variable after class name");
    }

    char *type_var = parse_class_constraint_type(p);

    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, "=>") == 0) {
      superclass_names =
          realloc(superclass_names, sizeof(char *) * (superclass_count + 1));
      superclass_type_vars = realloc(superclass_type_vars,
                                     sizeof(char *) * (superclass_count + 1));
      superclass_names[superclass_count] = cls_name;
      superclass_type_vars[superclass_count] = type_var;
      superclass_count++;
      p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_LPAREN) {
        p->current = lexer_next_token(p->lexer);
      }
      if (p->current.type != TOK_SYMBOL)
        compiler_error_id(MON_DIAG_CLASS_NAME_REQUIRED, p->current.line,
                          p->current.column,
                          "Expected class name after superclass constraint");
      cls_name = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
      if (p->current.type != TOK_SYMBOL)
        compiler_error_id(MON_DIAG_CLASS_TYPE_VARIABLE_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected type variable after class name");
      type_var = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
    }

    /* consume 'where' */
    if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "where") == 0)
      p->current = lexer_next_token(p->lexer);

    char **assoc_types = NULL;
    char **assoc_kinds = NULL;
    int assoc_count = 0;
    char **method_names = NULL;
    char **method_types = NULL;
    int method_count = 0;
    typedef struct {
      char *name;
      ASTPMatchClause *clauses;
      int clause_count;
      int clause_capacity;
    } ClassDefaultMethod;
    ClassDefaultMethod *default_methods = NULL;
    int default_method_count = 0;
    char **law_names = NULL;
    char **law_types = NULL;
    AST **law_bodies = NULL;
    int law_count = 0;

    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
      if (p->current.type == TOK_SYMBOL && p->current.value &&
          strcmp(p->current.value, "|") == 0) {
        int comment_line = p->current.line;
        do {
          p->current = lexer_next_token(p->lexer);
        } while (p->current.type != TOK_EOF && p->current.type != TOK_RPAREN &&
                 p->current.line == comment_line);
        continue;
      }

      /* Executable class law metadata:
       *   (law associativity :: Eq a => a -> a -> a -> Bool
       *     (x y z) => body)
       *
       * Laws are stored separately from methods so they never enlarge
       * instance dictionaries or become implementation obligations. */
      if (p->current.type == TOK_LPAREN) {
        Lexer law_peek_lex = *p->lexer;
        Token law_peek = lexer_next_token(&law_peek_lex);
        bool is_law = law_peek.type == TOK_SYMBOL && law_peek.value &&
                      strcmp(law_peek.value, "law") == 0;
        free(law_peek.value);

        if (is_law) {
          p->current = lexer_next_token(p->lexer); /* consume '(' */
          p->current = lexer_next_token(p->lexer); /* consume law */
          if (p->current.type != TOK_SYMBOL)
            compiler_error_id(MON_DIAG_CLASS_LAW_NAME_REQUIRED, p->current.line,
                              p->current.column,
                              "Expected law name after 'law'");
          char *law_name = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
          if (!(p->current.type == TOK_SYMBOL && p->current.value &&
                strcmp(p->current.value, "::") == 0))
            compiler_error_id(MON_DIAG_CLASS_LAW_SIGNATURE_SEPARATOR_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected '::' after law name");
          p->current = lexer_next_token(p->lexer);

          char type_buf[512] = {0};
          while (p->current.type != TOK_EOF) {
            /* A constrained law can contain an applied constraint,
             * e.g. `Semigroup (c a) => ...`.  The first `(` is then
             * type syntax, not the property parameter list. */
            if (p->current.type == TOK_LPAREN &&
                (reader_law_type_binder_ahead(p) ||
                 reader_law_parenthesized_type_continues(p) ||
                 (law_signature_arity(type_buf) == 0 &&
                  reader_law_type_application_ahead(p)))) {
              int depth = 0;
              do {
                Token cur = p->current;
                if (cur.type == TOK_LPAREN)
                  depth++;
                if (cur.type == TOK_RPAREN)
                  depth--;
                p->current = lexer_next_token(p->lexer);
                type_buf_append(type_buf, sizeof(type_buf),
                                type_token_fragment(&cur));
                free(cur.value);
              } while (depth > 0 && p->current.type != TOK_EOF);
              continue;
            }
            if (p->current.type == TOK_LPAREN)
              break;
            Token cur = p->current;
            p->current = lexer_next_token(p->lexer);
            type_buf_append(type_buf, sizeof(type_buf),
                            type_token_fragment(&cur));
            free(cur.value);
          }
          if (p->current.type != TOK_LPAREN)
            compiler_error_id(MON_DIAG_CLASS_LAW_PARAMETERS_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected law parameter list");
          Lexer law_pattern_look_lexer = *p->lexer;
          Token law_pattern_look = lexer_next_token(&law_pattern_look_lexer);
          Parser law_pattern_probe = *p;
          law_pattern_probe.current = law_pattern_look;
          law_pattern_probe.lexer = &law_pattern_look_lexer;
          bool has_tuple_pattern_comma =
              reader_paren_has_top_level_comma(&law_pattern_probe);
          free(law_pattern_look.value);
          bool law_parameter_list_wrapped = !has_tuple_pattern_comma;
          if (law_parameter_list_wrapped)
            p->current = lexer_next_token(p->lexer);

          ASTParam *params = NULL;
          ASTPattern *law_patterns = NULL;
          int param_count = 0;
          bool law_needs_pattern_match = false;
          while (
              p->current.type != TOK_EOF &&
              !(law_parameter_list_wrapped && p->current.type == TOK_RPAREN) &&
              (law_parameter_list_wrapped ||
               !(p->current.type == TOK_SYMBOL && p->current.value &&
                 strcmp(p->current.value, "=>") == 0))) {
            ASTPattern pattern = parse_single_pattern(p);
            params = realloc(params, sizeof(ASTParam) * (param_count + 1));
            char parameter_name[64];
            bool named_pattern = pattern.kind == PAT_VAR && pattern.var_name;
            if (named_pattern)
              params[param_count].name = my_strdup(pattern.var_name);
            else {
              snprintf(parameter_name, sizeof(parameter_name), "__law_arg_%d",
                       param_count);
              params[param_count].name = my_strdup(parameter_name);
              law_needs_pattern_match = true;
            }
            params[param_count].type_name = NULL;
            params[param_count].is_rest = false;
            params[param_count].is_anon = !named_pattern;
            params[param_count].is_implicit = false;
            law_patterns =
                realloc(law_patterns, sizeof(ASTPattern) * (param_count + 1));
            law_patterns[param_count] = pattern;
            param_count++;
          }
          if (law_parameter_list_wrapped && p->current.type != TOK_RPAREN)
            compiler_error_id(MON_DIAG_CLASS_LAW_PARAMETERS_CLOSE_MISSING,
                              p->current.line, p->current.column,
                              "Expected ')' after law parameters");

          for (int i = 0; i < law_count; i++) {
            if (strcmp(law_names[i], law_name) == 0)
              compiler_error_id(MON_DIAG_DUPLICATE_CLASS_LAW, p->current.line,
                                p->current.column,
                                "duplicate law '%s' in class '%s'", law_name,
                                cls_name);
          }
          if (!law_signature_returns_bool(type_buf))
            compiler_error_id(
                MON_DIAG_CLASS_LAW_MUST_RETURN_BOOL, p->current.line,
                p->current.column,
                "law '%s' must return Bool, but its signature is '%s'",
                law_name, type_buf);
          int declared_arity = law_signature_arity(type_buf);
          /* In a dependent law, the parameter names already appear in its
           * signature. An empty property pattern inherits those binders. */
          if (param_count == 0 && declared_arity > 0) {
            int binder_count = 0;
            ASTParam *signature_params =
                law_signature_binders(type_buf, &binder_count);
            if (binder_count == declared_arity) {
              params = signature_params;
              param_count = binder_count;
            } else {
              for (int i = 0; i < binder_count; i++)
                free(signature_params[i].name);
              free(signature_params);
            }
          } else if (param_count > 0 && declared_arity > param_count) {
            int binder_count = 0;
            ASTParam *signature_params =
                law_signature_binders(type_buf, &binder_count);
            if (binder_count > 0 &&
                param_count + binder_count == declared_arity) {
              ASTParam *combined = malloc(sizeof(*combined) *
                                          (size_t)(binder_count + param_count));
              if (!combined)
                READER_ERROR_ID(
                    MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                    p->current.column,
                    "out of memory inheriting dependent law binders");
              memcpy(combined, signature_params,
                     sizeof(*combined) * (size_t)binder_count);
              memcpy(combined + binder_count, params,
                     sizeof(*combined) * (size_t)param_count);
              ASTPattern *combined_patterns =
                  calloc((size_t)(binder_count + param_count),
                         sizeof(*combined_patterns));
              if (!combined_patterns)
                READER_ERROR_ID(
                    MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                    p->current.column,
                    "out of memory inheriting dependent law patterns");
              for (int i = 0; i < binder_count; i++) {
                combined_patterns[i].kind = PAT_VAR;
                combined_patterns[i].var_name =
                    my_strdup(signature_params[i].name);
              }
              memcpy(combined_patterns + binder_count, law_patterns,
                     sizeof(*combined_patterns) * (size_t)param_count);
              free(law_patterns);
              law_patterns = combined_patterns;
              free(signature_params);
              free(params);
              params = combined;
              param_count += binder_count;
            } else {
              for (int i = 0; i < binder_count; i++)
                free(signature_params[i].name);
              free(signature_params);
            }
          }
          /* Existing law declarations use `_ -> property` as the nullary
           * property-clause spelling. `_` binds no source name, so preserve
           * its intent as a zero-argument constant law. */
          if (declared_arity == 0 && param_count == 1 && law_patterns &&
              law_patterns[0].kind == PAT_WILDCARD) {
            free(params[0].name);
            free(params);
            params = NULL;
            pattern_free(&law_patterns[0]);
            free(law_patterns);
            law_patterns = NULL;
            param_count = 0;
            law_needs_pattern_match = false;
          }
          if (declared_arity != param_count)
            compiler_error_id(MON_DIAG_CLASS_LAW_PARAMETER_ARITY_MISMATCH,
                              p->current.line, p->current.column,
                              "law '%s' declares %d arguments but its property "
                              "clause binds %d",
                              law_name, declared_arity, param_count);

          if (law_parameter_list_wrapped)
            p->current = lexer_next_token(p->lexer);
          if (!(p->current.type == TOK_SYMBOL && p->current.value &&
                strcmp(p->current.value, "=>") == 0))
            compiler_error_id(MON_DIAG_CLASS_LAW_BODY_ARROW_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected '=>' before law body");
          p->current = lexer_next_token(p->lexer);
          AST *body = parse_expr(p);
          if (p->current.type != TOK_RPAREN)
            compiler_error_id(MON_DIAG_CLASS_LAW_CLOSE_MISSING, p->current.line,
                              p->current.column,
                              "Expected ')' to close law declaration");
          p->current = lexer_next_token(p->lexer);

          AST *law_body = body;
          AST *law_pattern_match = NULL;
          if (law_needs_pattern_match) {
            ASTPMatchClause *clauses = calloc(1, sizeof(*clauses));
            if (!clauses)
              READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                              p->current.column,
                              "out of memory lowering law parameter patterns");
            clauses[0].patterns = law_patterns;
            clauses[0].pattern_count = param_count;
            clauses[0].body = body;
            AST *pmatch = ast_new_pmatch(clauses, 1);
            law_pattern_match = ast_clone(pmatch);
            law_body = pmatch_desugar(pmatch, params, param_count);
            ast_free(pmatch);
          } else {
            if (law_patterns)
              for (int i = 0; i < param_count; i++)
                pattern_free(&law_patterns[i]);
            free(law_patterns);
          }
          AST **body_exprs = malloc(sizeof(AST *));
          body_exprs[0] = law_body;
          AST *law_lambda =
              ast_new_lambda(params, param_count, NULL, NULL, NULL, false,
                             law_body, body_exprs, 1);
          law_lambda->lambda.pattern_match = law_pattern_match;
          law_names = realloc(law_names, sizeof(char *) * (law_count + 1));
          law_types = realloc(law_types, sizeof(char *) * (law_count + 1));
          law_bodies = realloc(law_bodies, sizeof(AST *) * (law_count + 1));
          law_names[law_count] = law_name;
          law_types[law_count] = my_strdup(type_buf);
          law_bodies[law_count] = law_lambda;
          law_count++;
          continue;
        }
      }

      /* Wisp method signature: [(<) : a] a -> a -> Bool
       * This is the layout-preserving form produced from:
       *   (<) :: a -> a -> Bool
       */
      if (p->current.type == TOK_LBRACKET) {
        Lexer saved_lex = *p->lexer;
        Token saved_cur = p->current;
        char *mname = NULL;
        char type_buf[512] = {0};

        p->current = lexer_next_token(p->lexer); /* consume '[' */
        if (p->current.type == TOK_LPAREN) {
          p->current = lexer_next_token(p->lexer); /* consume '(' */
          if (p->current.type == TOK_SYMBOL) {
            mname = my_strdup(p->current.value);
            p->current = lexer_next_token(p->lexer);
          }
          if (p->current.type == TOK_RPAREN)
            p->current = lexer_next_token(p->lexer);
        } else if (p->current.type == TOK_SYMBOL) {
          mname = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }

        bool has_type_sep =
            p->current.type == TOK_COLON ||
            (p->current.type == TOK_SYMBOL && p->current.value &&
             strcmp(p->current.value, "::") == 0);
        if (mname && has_type_sep) {
          p->current = lexer_next_token(p->lexer); /* consume ':'/'::' */

          while (p->current.type != TOK_RBRACKET &&
                 p->current.type != TOK_EOF) {
            Token cur = p->current;
            p->current = lexer_next_token(p->lexer);
            type_buf_append(type_buf, sizeof(type_buf),
                            type_token_fragment(&cur));
            if (cur.value)
              free(cur.value);
          }
          if (p->current.type == TOK_RBRACKET)
            p->current = lexer_next_token(p->lexer);

          int depth = 0;
          while (p->current.type != TOK_EOF) {
            if (depth == 0 && (p->current.type == TOK_RPAREN ||
                               p->current.type == TOK_LBRACKET)) {
              break;
            }

            if (depth == 0 && p->current.type == TOK_LPAREN) {
              Lexer law_lex = *p->lexer;
              Token law_tok = lexer_next_token(&law_lex);
              bool next_is_law = law_tok.type == TOK_SYMBOL && law_tok.value &&
                                 strcmp(law_tok.value, "law") == 0;
              free(law_tok.value);
              if (next_is_law)
                break;

              Lexer peek_lex = *p->lexer;
              Token peek_tok = lexer_next_token(&peek_lex);
              int peek_depth = 1;
              while (peek_tok.type != TOK_EOF && peek_depth > 0) {
                if (peek_tok.type == TOK_LPAREN)
                  peek_depth++;
                if (peek_tok.type == TOK_RPAREN)
                  peek_depth--;
                free(peek_tok.value);
                if (peek_depth > 0)
                  peek_tok = lexer_next_token(&peek_lex);
              }
              peek_tok = lexer_next_token(&peek_lex);
              bool is_next_decl =
                  (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
                   (strcmp(peek_tok.value, "::") == 0 ||
                    strcmp(peek_tok.value, "=>") == 0));
              free(peek_tok.value);
              if (is_next_decl)
                break;
            }

            if (depth == 0 && p->current.type == TOK_SYMBOL &&
                p->current.value && strcmp(p->current.value, "class") == 0) {
              break;
            }

            if (p->current.type == TOK_LPAREN)
              depth++;
            if (p->current.type == TOK_RPAREN)
              depth--;

            Token cur = p->current;
            p->current = lexer_next_token(p->lexer);
            type_buf_append(type_buf, sizeof(type_buf),
                            type_token_fragment(&cur));
            if (cur.value)
              free(cur.value);
          }

          method_names =
              realloc(method_names, sizeof(char *) * (method_count + 1));
          method_types =
              realloc(method_types, sizeof(char *) * (method_count + 1));
          method_names[method_count] = mname;
          method_types[method_count] = my_strdup(type_buf);
          register_local_func_arity(mname, 1);
          method_count++;
          continue;
        }

        free(mname);
        *p->lexer = saved_lex;
        p->current = saved_cur;
      }

      /* Associated type declaration: type Result a */
      if (p->current.type == TOK_SYMBOL &&
          strcmp(p->current.value, "type") == 0) {
        p->current = lexer_next_token(p->lexer); // consume 'type'
        if (p->current.type == TOK_SYMBOL) {
          assoc_types =
              realloc(assoc_types, sizeof(char *) * (assoc_count + 1));
          assoc_types[assoc_count++] = my_strdup(p->current.value);
          assoc_kinds =
              realloc(assoc_kinds, sizeof(char *) * (size_t)assoc_count);
          assoc_kinds[assoc_count - 1] = NULL;
          p->current = lexer_next_token(p->lexer); // consume Name

          // optionally consume the type var (e.g. 'a')
          if (p->current.type == TOK_SYMBOL &&
              strcmp(p->current.value, type_var) == 0) {
            p->current = lexer_next_token(p->lexer);
          }

          /* An associated result may itself be higher-kinded:
           *   type Strategy s :: Type -> Type
           * Keep the kind text parallel to assoc_types for dependent kind
           * registration; declarations without an annotation remain Type. */
          if (p->current.type == TOK_SYMBOL && p->current.value &&
              strcmp(p->current.value, "::") == 0) {
            p->current = lexer_next_token(p->lexer);
            char kind_buf[512] = {0};
            while (p->current.type != TOK_EOF &&
                   p->current.type != TOK_RPAREN) {
              if (p->current.type == TOK_SYMBOL && p->current.value) {
                if (strcmp(p->current.value, "type") == 0)
                  break;
                Lexer look_lexer = *p->lexer;
                Token look = lexer_next_token(&look_lexer);
                bool next_signature = look.type == TOK_SYMBOL && look.value &&
                                      strcmp(look.value, "::") == 0;
                free(look.value);
                if (next_signature)
                  break;
              }
              if (p->current.type == TOK_LPAREN)
                break;
              Token kind_token = p->current;
              p->current = lexer_next_token(p->lexer);
              type_buf_append(kind_buf, sizeof(kind_buf),
                              type_token_fragment(&kind_token));
              free(kind_token.value);
            }
            if (kind_buf[0])
              assoc_kinds[assoc_count - 1] = my_strdup(kind_buf);
          }
        }
        continue;
      }

      /* Method signature: (=) :: a -> a -> Bool
       * Must check for (method) :: pattern BEFORE checking
       * for default impls — peek ahead for '::' after the paren group */
      if (p->current.type == TOK_LPAREN) {
        /* Save position to distinguish (method) :: sig from (pat) => body */
        Lexer saved_lex = *p->lexer;
        Token saved_cur = p->current;

        p->current = lexer_next_token(p->lexer); // consume '('
        char *peek_name = NULL;
        if (p->current.type == TOK_SYMBOL) {
          peek_name = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer); // consume name
        }
        bool is_sig = (p->current.type == TOK_RPAREN);
        if (is_sig) {
          p->current = lexer_next_token(p->lexer); // consume ')'
          /* Now check for '::' */
          is_sig = (p->current.type == TOK_SYMBOL &&
                    strcmp(p->current.value, "::") == 0);
        }

        if (is_sig && peek_name) {
          /* It's a method signature: (=) :: type */
          p->current = lexer_next_token(p->lexer); // consume '::'

          char type_buf[512] = {0};
          int depth = 0;
          while (p->current.type != TOK_EOF) {
            if (depth == 0 && p->current.type == TOK_RPAREN)
              break;

            /* Safely peek ahead to see if the NEXT token is '::' */
            if (depth == 0 && p->current.type == TOK_SYMBOL) {
              Lexer peek_lex = *p->lexer;
              Token peek_tok = lexer_next_token(&peek_lex);
              if (peek_tok.type == TOK_SYMBOL &&
                  strcmp(peek_tok.value, "::") == 0) {
                free(peek_tok.value);
                break;
              }
              free(peek_tok.value);
            }

            /* If it's a left paren at depth 0, peek ahead to see if it's the
             * start of the next declaration */
            if (depth == 0 && p->current.type == TOK_LPAREN) {
              Lexer law_lex = *p->lexer;
              Token law_tok = lexer_next_token(&law_lex);
              bool next_is_law = law_tok.type == TOK_SYMBOL && law_tok.value &&
                                 strcmp(law_tok.value, "law") == 0;
              free(law_tok.value);
              if (next_is_law)
                break;

              Lexer peek_lex = *p->lexer;
              Token peek_tok = lexer_next_token(&peek_lex);
              int peek_depth = 1;
              while (peek_tok.type != TOK_EOF && peek_depth > 0) {
                if (peek_tok.type == TOK_LPAREN)
                  peek_depth++;
                if (peek_tok.type == TOK_RPAREN)
                  peek_depth--;
                free(peek_tok.value);
                if (peek_depth > 0)
                  peek_tok = lexer_next_token(&peek_lex);
              }
              peek_tok = lexer_next_token(&peek_lex);
              bool is_next_decl =
                  (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
                   (strcmp(peek_tok.value, "::") == 0 ||
                    strcmp(peek_tok.value, "=>") == 0));
              free(peek_tok.value);
              if (is_next_decl)
                break;
            }

            if (p->current.type == TOK_LPAREN)
              depth++;
            if (p->current.type == TOK_RPAREN)
              depth--;

            Token cur = p->current;
            p->current = lexer_next_token(p->lexer);
            const char *tok_str = cur.value
                                      ? cur.value
                                      : (cur.type == TOK_ARROW      ? "->"
                                         : cur.type == TOK_LPAREN   ? "("
                                         : cur.type == TOK_RPAREN   ? ")"
                                         : cur.type == TOK_LBRACKET ? "["
                                         : cur.type == TOK_RBRACKET ? "]"
                                                                    : NULL);
            if (tok_str) {
              size_t cur_len = strlen(type_buf);
              size_t tok_len = strlen(tok_str);
              bool is_close =
                  (tok_str[0] == ')' || tok_str[0] == ']' || tok_str[0] == '}');
              bool prev_open = cur_len > 0 && (type_buf[cur_len - 1] == '(' ||
                                               type_buf[cur_len - 1] == '[' ||
                                               type_buf[cur_len - 1] == '{');
              if (cur_len > 0 && !is_close && !prev_open) {
                type_buf[cur_len++] = ' ';
                type_buf[cur_len] = '\0';
              }
              if (cur_len + tok_len < sizeof(type_buf))
                memcpy(type_buf + cur_len, tok_str, tok_len + 1);
            }
            if (cur.value)
              free(cur.value);
          }

          method_names =
              realloc(method_names, sizeof(char *) * (method_count + 1));
          method_types =
              realloc(method_types, sizeof(char *) * (method_count + 1));
          method_names[method_count] = peek_name;
          method_types[method_count] = my_strdup(type_buf);
          register_local_func_arity(peek_name, 1);
          method_count++;
          continue;
        }

        /* Not a signature — restore and parse as default impl */
        free(peek_name);
        *p->lexer = saved_lex;
        p->current = saved_cur;
      }

      /* Default implementations share the same pattern-clause semantics as
       * instance methods. Keeping one lambda per equation silently selected
       * only the first clause when typeclass registration found a default. */
      if (p->current.type == TOK_LPAREN) {
        p->current = lexer_next_token(p->lexer); // consume '('
        char *def_method = NULL;
        ASTPattern *patterns = NULL;
        int pat_count = 0;
        Parser pattern_parser = {.lexer = p->lexer, .current = p->current};
        ASTPattern first_pattern = parse_single_pattern(&pattern_parser);
        p->current = pattern_parser.current;

        int prefix_method_index = -1;
        if (first_pattern.kind == PAT_VAR && first_pattern.var_name) {
          for (int mi = 0; mi < method_count; mi++) {
            if (strcmp(method_names[mi], first_pattern.var_name) == 0) {
              prefix_method_index = mi;
              break;
            }
          }
        }

        if (prefix_method_index >= 0) {
          def_method = my_strdup(first_pattern.var_name);
          free(first_pattern.var_name);
          first_pattern = (ASTPattern){0};
          while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
            pattern_parser.current = p->current;
            ASTPattern pattern = parse_single_pattern(&pattern_parser);
            p->current = pattern_parser.current;
            patterns =
                realloc(patterns, sizeof(*patterns) * (size_t)(pat_count + 1));
            patterns[pat_count++] = pattern;
          }
        } else {
          patterns = malloc(sizeof(*patterns));
          patterns[pat_count++] = first_pattern;
          if (p->current.type == TOK_SYMBOL && p->current.value) {
            for (int mi = 0; mi < method_count; mi++) {
              if (strcmp(method_names[mi], p->current.value) == 0) {
                def_method = my_strdup(method_names[mi]);
                p->current = lexer_next_token(p->lexer);
                pattern_parser.current = p->current;
                ASTPattern pattern = parse_single_pattern(&pattern_parser);
                p->current = pattern_parser.current;
                patterns = realloc(patterns,
                                   sizeof(*patterns) * (size_t)(pat_count + 1));
                patterns[pat_count++] = pattern;
                break;
              }
            }
          }
        }

        if (p->current.type == TOK_RPAREN)
          p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, "=>") == 0)
          p->current = lexer_next_token(p->lexer);
        AST *def_body = parse_expr(p);

        if (def_method) {
          int method_index = -1;
          for (int mi = 0; mi < default_method_count; mi++) {
            if (strcmp(default_methods[mi].name, def_method) == 0) {
              method_index = mi;
              break;
            }
          }
          if (method_index < 0) {
            default_methods = realloc(default_methods,
                                      sizeof(*default_methods) *
                                          (size_t)(default_method_count + 1));
            method_index = default_method_count++;
            default_methods[method_index] =
                (ClassDefaultMethod){.name = def_method,
                                     .clauses = NULL,
                                     .clause_count = 0,
                                     .clause_capacity = 0};
          } else {
            free(def_method);
          }
          ClassDefaultMethod *method = &default_methods[method_index];
          if (method->clause_count >= method->clause_capacity) {
            method->clause_capacity =
                method->clause_capacity == 0 ? 4 : method->clause_capacity * 2;
            method->clauses =
                realloc(method->clauses, sizeof(*method->clauses) *
                                             (size_t)method->clause_capacity);
          }
          ASTPMatchClause *clause = &method->clauses[method->clause_count++];
          clause->patterns = patterns;
          clause->pattern_count = pat_count;
          clause->body = def_body;
          clause->guard_conds = NULL;
          clause->guard_bodies = NULL;
          clause->guard_count = 0;
        } else {
          for (int i = 0; i < pat_count; i++)
            ast_pattern_free(&patterns[i]);
          free(patterns);
          ast_free(def_body);
        }
        continue;
      }

      /* Bare symbol method: = :: a -> a -> Bool (without parens) */
      if (p->current.type == TOK_SYMBOL) {
        Lexer saved_lex = *p->lexer;
        Token saved_cur = p->current;

        char *mname = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);

        if (p->current.type == TOK_SYMBOL &&
            strcmp(p->current.value, "::") == 0) {
          p->current = lexer_next_token(p->lexer);

          char type_buf[512] = {0};
          int depth = 0;
          while (p->current.type != TOK_EOF) {
            if (depth == 0 && p->current.type == TOK_RPAREN)
              break;

            /* Safely peek ahead to see if the NEXT token is '::' */
            if (depth == 0 && p->current.type == TOK_SYMBOL) {
              Lexer peek_lex = *p->lexer;
              Token peek_tok = lexer_next_token(&peek_lex);
              if (peek_tok.type == TOK_SYMBOL &&
                  strcmp(peek_tok.value, "::") == 0) {
                free(peek_tok.value);
                break;
              }
              free(peek_tok.value);
            }

            /* If it's a left paren at depth 0, peek ahead to see if it's the
             * start of the next declaration */
            if (depth == 0 && p->current.type == TOK_LPAREN) {
              Lexer law_lex = *p->lexer;
              Token law_tok = lexer_next_token(&law_lex);
              bool next_is_law = law_tok.type == TOK_SYMBOL && law_tok.value &&
                                 strcmp(law_tok.value, "law") == 0;
              free(law_tok.value);
              if (next_is_law)
                break;

              Lexer peek_lex = *p->lexer;
              Token peek_tok = lexer_next_token(&peek_lex);
              int peek_depth = 1;
              while (peek_tok.type != TOK_EOF && peek_depth > 0) {
                if (peek_tok.type == TOK_LPAREN)
                  peek_depth++;
                if (peek_tok.type == TOK_RPAREN)
                  peek_depth--;
                free(peek_tok.value);
                if (peek_depth > 0)
                  peek_tok = lexer_next_token(&peek_lex);
              }
              peek_tok = lexer_next_token(&peek_lex);
              bool is_next_decl =
                  (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
                   (strcmp(peek_tok.value, "::") == 0 ||
                    strcmp(peek_tok.value, "=>") == 0));
              free(peek_tok.value);
              if (is_next_decl)
                break;
            }

            if (p->current.type == TOK_LPAREN)
              depth++;
            if (p->current.type == TOK_RPAREN)
              depth--;

            Token cur = p->current;
            p->current = lexer_next_token(p->lexer);
            const char *tok_str =
                cur.value
                    ? cur.value
                    : (cur.type == TOK_ARROW
                           ? "->"
                           : (cur.type == TOK_LPAREN
                                  ? "("
                                  : (cur.type == TOK_RPAREN
                                         ? ")"
                                         : (cur.type == TOK_LBRACKET
                                                ? "["
                                                : (cur.type == TOK_RBRACKET
                                                       ? "]"
                                                       : NULL)))));
            if (tok_str) {
              size_t cur_len = strlen(type_buf);
              size_t tok_len = strlen(tok_str);
              bool is_close = (tok_str[0] == ')' || tok_str[0] == ']');
              bool prev_open = cur_len > 0 && (type_buf[cur_len - 1] == '(' ||
                                               type_buf[cur_len - 1] == '[');
              if (cur_len > 0 && !is_close && !prev_open) {
                type_buf[cur_len++] = ' ';
                type_buf[cur_len] = '\0';
              }
              if (cur_len + tok_len < sizeof(type_buf))
                memcpy(type_buf + cur_len, tok_str, tok_len + 1);
            }
            if (cur.value)
              free(cur.value);
          }
          method_names =
              realloc(method_names, sizeof(char *) * (method_count + 1));
          method_types =
              realloc(method_types, sizeof(char *) * (method_count + 1));
          method_names[method_count] = mname;
          method_types[method_count] = my_strdup(type_buf);
          method_count++;
          continue;
        } else {
          free(mname);
          *p->lexer = saved_lex;
          p->current = saved_cur;
        }
      }

      /* Skip anything unexpected */
      p->current = lexer_next_token(p->lexer);
    }

    if (p->current.type != TOK_RPAREN)
      compiler_error_id(MON_DIAG_CLASS_CLOSE_MISSING, p->current.line,
                        p->current.column,
                        "Expected ')' to close class definition");
    p->current = lexer_next_token(p->lexer);

    char **default_names =
        calloc((size_t)(default_method_count ? default_method_count : 1),
               sizeof(*default_names));
    AST **default_bodies =
        calloc((size_t)(default_method_count ? default_method_count : 1),
               sizeof(*default_bodies));
    for (int mi = 0; mi < default_method_count; mi++) {
      ClassDefaultMethod *method = &default_methods[mi];
      int param_count =
          method->clause_count > 0 ? method->clauses[0].pattern_count : 0;
      ASTParam *params =
          calloc((size_t)(param_count ? param_count : 1), sizeof(*params));
      for (int pi = 0; pi < param_count; pi++) {
        char name[32];
        snprintf(name, sizeof(name), "__default_p%d", pi);
        params[pi].name = my_strdup(name);
        params[pi].type_name = NULL;
        params[pi].is_rest = false;
        params[pi].is_anon = true;
      }

      AST *pmatch = ast_new_pmatch(method->clauses, method->clause_count);
      pmatch_rename_anon_params(pmatch, params, param_count);
      AST *pattern_match = ast_clone(pmatch);
      AST *body = pmatch_desugar(pmatch, params, param_count);
      ast_free_shell(pmatch);

      AST **body_exprs = malloc(sizeof(*body_exprs));
      body_exprs[0] = body;
      default_names[mi] = my_strdup(method->name);
      default_bodies[mi] = ast_new_lambda(params, param_count, NULL, NULL, NULL,
                                          false, body, body_exprs, 1);
      default_bodies[mi]->lambda.pattern_match = pattern_match;
      free(method->name);
      free(method->clauses);
    }
    free(default_methods);
    int default_count = default_method_count;

    ast_free(list);
    AST *node = ast_new_class(
        cls_name, type_var, superclass_names, superclass_type_vars,
        superclass_count, assoc_types, assoc_kinds, assoc_count, method_names,
        method_types, method_count, default_names, default_bodies,
        default_count, law_names, law_types, law_bodies, law_count);
    free(cls_name);
    free(type_var);
    node->line = cls_line;
    node->column = cls_col;
    return node;
  }

  // (instance ClassName TypeName where
  //     (pattern) => body ...)
  if (p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "instance") == 0) {

    int ins_line = p->current.line, ins_col = p->current.column;
    p->current = lexer_next_token(p->lexer); // consume 'instance'

    char **constraint_names = NULL;
    char **constraint_type_vars = NULL;
    int constraint_count = 0;

    if (p->current.type == TOK_LPAREN) {
      p->current = lexer_next_token(p->lexer);
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, ",") == 0) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }
        if (p->current.type != TOK_SYMBOL)
          compiler_error_id(MON_DIAG_INSTANCE_CONSTRAINT_CLASS_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected class name in instance constraint");
        char *constraint_name = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
        if (p->current.type != TOK_SYMBOL)
          compiler_error_id(MON_DIAG_INSTANCE_CONSTRAINT_TYPE_VARIABLE_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected type variable in instance constraint");
        char *constraint_var = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
        constraint_names =
            realloc(constraint_names, sizeof(char *) * (constraint_count + 1));
        constraint_type_vars = realloc(constraint_type_vars,
                                       sizeof(char *) * (constraint_count + 1));
        constraint_names[constraint_count] = constraint_name;
        constraint_type_vars[constraint_count] = constraint_var;
        constraint_count++;
      }
      if (p->current.type != TOK_RPAREN)
        compiler_error_id(MON_DIAG_INSTANCE_CONSTRAINT_CLOSE_MISSING,
                          p->current.line, p->current.column,
                          "Expected ')' after instance constraints");
      p->current = lexer_next_token(p->lexer);
      if (!(p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, "=>") == 0))
        compiler_error_id(MON_DIAG_INSTANCE_CONSTRAINT_ARROW_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected '=>' after instance constraints");
      p->current = lexer_next_token(p->lexer);
    } else if (p->current.type == TOK_SYMBOL) {
      Lexer lookahead = *p->lexer;
      Token constraint_var = lexer_next_token(&lookahead);
      Token context_arrow = lexer_next_token(&lookahead);
      bool has_context = constraint_var.type == TOK_SYMBOL &&
                         context_arrow.type == TOK_SYMBOL &&
                         context_arrow.value &&
                         strcmp(context_arrow.value, "=>") == 0;
      free(constraint_var.value);
      free(context_arrow.value);
      if (has_context) {
        char *constraint_name = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
        char *constraint_var_name = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer); /* => */
        p->current = lexer_next_token(p->lexer);
        constraint_names = malloc(sizeof(char *));
        constraint_type_vars = malloc(sizeof(char *));
        constraint_names[0] = constraint_name;
        constraint_type_vars[0] = constraint_var_name;
        constraint_count = 1;
      }
    }

    if (p->current.type != TOK_SYMBOL)
      compiler_error_id(MON_DIAG_INSTANCE_CLASS_REQUIRED, p->current.line,
                        p->current.column,
                        "Expected class name after 'instance'");
    char *cls_name = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer);

    char *type_name = NULL;
    if (p->current.type == TOK_SYMBOL) {
      type_name = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
    } else if (p->current.type == TOK_LBRACE &&
               reader_type_syntax_is_active("{", "}")) {
      type_name = parse_anonymous_finite_type(p);
    } else if (p->current.type == TOK_LPAREN ||
               p->current.type == TOK_LBRACKET) {
      type_name = parse_class_constraint_type(p);
    } else {
      compiler_error_id(MON_DIAG_INSTANCE_HEAD_TYPE_REQUIRED, p->current.line,
                        p->current.column,
                        "Expected type name after class name");
    }

    /* consume 'where' */
    if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "where") == 0)
      p->current = lexer_next_token(p->lexer);

    /* Collect all clauses grouped by method name.
     * Each clause: (pat1 `op` pat2) => body
     * or           (ctor `op` ctor2) => body               */

    /* We accumulate clauses per method, then build lambdas  */
    typedef struct {
      char *method;
      ASTPMatchClause *clauses;
      int clause_count;
      int clause_cap;
    } MethodClauses;

    MethodClauses *methods = NULL;
    int nethods = 0;

    char **assoc_names = NULL;
    char **assoc_values = NULL;
    int assoc_count = 0;

    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {

      while (parser_current_is_line_directive(p))
        parser_skip_line_directive(p);
      if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF)
        break;

      /* Associated type value: type Result Vec3 = Float */
      if (p->current.type == TOK_SYMBOL &&
          strcmp(p->current.value, "type") == 0) {
        p->current = lexer_next_token(p->lexer); // consume 'type'
        char *aname = NULL;
        if (p->current.type == TOK_SYMBOL) {
          aname = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }

        if (!aname)
          compiler_error_id(MON_DIAG_ASSOCIATED_TYPE_NAME_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected associated type name");
        /* An optional instance-head atom remains accepted for ordinary
         * associated aliases. Lowercase atoms instead name arguments of an
         * associated type-family equation, e.g. `type Constraint n = Unit`. */
        bool owner_seen = false;
        while (!(p->current.type == TOK_SYMBOL && p->current.value &&
                 strcmp(p->current.value, "=") == 0)) {
          if (p->current.type == TOK_EOF || p->current.type == TOK_RPAREN)
            break;
          char *owner_or_parameter = parse_class_constraint_type(p);
          if (strcmp(owner_or_parameter, type_name) == 0 && !owner_seen) {
            owner_seen = true;
            free(owner_or_parameter);
            continue;
          }
          if (!owner_seen &&
              reader_is_associated_equation_parameter(owner_or_parameter)) {
            char *equation_name = reader_append_associated_equation_parameter(
                aname, owner_or_parameter);
            free(owner_or_parameter);
            free(aname);
            aname = equation_name;
            if (!aname)
              READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                              p->current.column,
                              "out of memory storing associated type equation");
            continue;
          }
          compiler_error_id(
              MON_DIAG_ASSOCIATED_TYPE_HEAD_MISMATCH, p->current.line,
              p->current.column,
              "associated type '%s' must match instance head '%s' or use "
              "lowercase equation parameters",
              aname, type_name);
        }
        if (!(p->current.type == TOK_SYMBOL &&
              strcmp(p->current.value, "=") == 0))
          compiler_error_id(MON_DIAG_ASSOCIATED_TYPE_EQUALS_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected '=' in associated type '%s' equation",
                            aname);
        p->current = lexer_next_token(p->lexer);
        char *avalue = parse_class_constraint_type(p);

        if (aname && avalue) {
          assoc_names =
              realloc(assoc_names, sizeof(char *) * (assoc_count + 1));
          assoc_values =
              realloc(assoc_values, sizeof(char *) * (assoc_count + 1));
          assoc_names[assoc_count] = aname;
          assoc_values[assoc_count] = avalue;
          assoc_count++;
        } else {
          if (aname)
            free(aname);
          if (avalue)
            free(avalue);
        }
        continue;
      }

      if (p->current.type != TOK_LPAREN)
        compiler_error_id(MON_DIAG_INSTANCE_METHOD_CLAUSE_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected '(' to start instance method clause");

      p->current = lexer_next_token(p->lexer); // consume '('

      /* Parse pattern: could be (Pat1 `op` Pat2) or (Pat1 Pat2) */
      /* We need to identify the method name and the patterns      */

      /* Use a mini-parser: collect tokens, find method name       */
      /* Strategy: parse as pmatch pattern using existing machinery */

      /* First: detect method name */
      char *method_name = NULL;
      ASTPattern pat1 = {0}, pat2 = {0};
      bool has_pat1 = true;
      bool has_pat2 = false;
      ASTPattern *extra_pats = NULL;
      int extra_pat_count = 0;

      /* Pattern token 1 */
      /* Re-use parse_single_pattern from pmatch via the Parser    */
      /* We'll build a temporary Parser around the current lexer   */
      Parser pm_parser;
      pm_parser.lexer = p->lexer;
      pm_parser.current = p->current;

      /* Parse first pattern */
      pat1 = parse_single_pattern(&pm_parser);
      p->current = pm_parser.current;

      if (p->current.type == TOK_RPAREN && pat1.kind == PAT_VAR &&
          pat1.var_name) {
        method_name = my_strdup(pat1.var_name);
        free(pat1.var_name);
        pat1 = (ASTPattern){0};
        has_pat1 = false;
      }

      if ((p->current.type == TOK_SYMBOL && p->current.value) ||
          p->current.type == TOK_LBRACKET || p->current.type == TOK_LPAREN ||
          p->current.type == TOK_NUMBER || p->current.type == TOK_STRING ||
          p->current.type == TOK_CHAR) {
        /* Determine prefix vs infix by checking what token follows pat1.
         * If p->current.value is '=>' or ')' then pat1 WAS the method name
         * (prefix with no further args before body).
         * If pat1.var_name matches a known method and p->current is a param,
         * it is prefix: (method param1 param2).
         * If p->current.value matches a known method, it is infix:
         * (param1 method param2).
         * Fallback: operator chars in pat1 = prefix, else infix. */

        bool next_is_arrow = p->current.type == TOK_SYMBOL &&
                             p->current.value &&
                             strcmp(p->current.value, "=>") == 0;
        bool next_is_rparen = (p->current.type == TOK_RPAREN);

        /* Check if the current token (p->current) is a known method */
        bool current_is_method = false;
        for (int _mi = 0; p->current.value && _mi < nethods; _mi++) {
          if (strcmp(methods[_mi].method, p->current.value) == 0) {
            current_is_method = true;
            break;
          }
        }

        /* Check if pat1's name is a known method */
        bool pat1_is_method = false;
        if (pat1.kind == PAT_VAR && pat1.var_name) {
          for (int _mi = 0; _mi < nethods; _mi++) {
            if (strcmp(methods[_mi].method, pat1.var_name) == 0) {
              pat1_is_method = true;
              break;
            }
          }
        }

        bool pat1_is_op = false;
        if (pat1.kind == PAT_VAR && pat1.var_name) {
          char c = pat1.var_name[0];
          if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '_') {
            pat1_is_op = true;
          }
        }

        /* Determine if the CURRENT token (after pat1) looks like an operator.
         * Operators contain non-alpha, non-underscore, non-digit characters.
         * If the token after pat1 is an operator, we are in infix position:
         *   (ma >>= f)  — ma is a value pattern, >>= is the infix method
         * If the token after pat1 is a lowercase word or =>, we are prefix:
         *   (return x)  — return is the method name, x is the pattern arg
         *   (>>= ma f)  — >>= is the method (pat1_is_op catches this) */
        bool next_is_op_symbol = false;
        if (p->current.type == TOK_SYMBOL && p->current.value) {
          const char *sv = p->current.value;
          bool all_word = true;
          for (int _ci = 0; sv[_ci]; _ci++) {
            char _c = sv[_ci];
            if (!((_c >= 'a' && _c <= 'z') || (_c >= 'A' && _c <= 'Z') ||
                  (_c >= '0' && _c <= '9') || _c == '_' || _c == '-')) {
              all_word = false;
              break;
            }
          }
          next_is_op_symbol = !all_word;
        }

        bool is_prefix = pat1_is_op || pat1.kind == PAT_CONSTRUCTOR ||
                         pat1_is_method || next_is_arrow || next_is_rparen ||
                         !next_is_op_symbol;

        /* If current token is explicitly a known method name, force infix */
        if (current_is_method && !pat1_is_op && pat1.kind != PAT_CONSTRUCTOR) {
          is_prefix = false;
        }

        if (is_prefix) {
          /* prefix: (method pat1 pat2) — pat1 was the method name */
          method_name = my_strdup(pat1.var_name ? pat1.var_name : "");
          if (pat1.var_name)
            free(pat1.var_name);
          pat1 = (ASTPattern){0};
          has_pat1 = false;
          if (!next_is_arrow && !next_is_rparen) {
            pm_parser.current = p->current;
            pat1 = parse_single_pattern(&pm_parser);
            has_pat1 = true;
            p->current = pm_parser.current;
            if (p->current.type != TOK_RPAREN &&
                !(p->current.type == TOK_SYMBOL &&
                  strcmp(p->current.value, "=>") == 0)) {
              pm_parser.current = p->current;
              pat2 = parse_single_pattern(&pm_parser);
              p->current = pm_parser.current;
              has_pat2 = true;
            }
            while (p->current.type != TOK_RPAREN &&
                   !(p->current.type == TOK_SYMBOL &&
                     strcmp(p->current.value, "=>") == 0) &&
                   p->current.type != TOK_EOF) {
              pm_parser.current = p->current;
              ASTPattern extra = parse_single_pattern(&pm_parser);
              p->current = pm_parser.current;
              extra_pats = realloc(extra_pats,
                                   sizeof(ASTPattern) * (extra_pat_count + 1));
              extra_pats[extra_pat_count++] = extra;
            }
          }
        } else {
          /* infix: pat1 method pat2 */
          method_name = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer); // consume method
          pm_parser.current = p->current;
          pat2 = parse_single_pattern(&pm_parser);
          p->current = pm_parser.current;
          has_pat2 = true;
        }
      }

      if (p->current.type == TOK_RPAREN)
        p->current = lexer_next_token(p->lexer); // consume ')'

      /* consume '=>' */
      if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "=>") == 0)
        p->current = lexer_next_token(p->lexer);

      AST *body = parse_expr(p);

      if (!method_name) {
        ast_free(body);
        continue;
      }

      /* Find or create method entry */
      int mi = -1;
      for (int i = 0; i < nethods; i++) {
        if (strcmp(methods[i].method, method_name) == 0) {
          mi = i;
          break;
        }
      }
      if (mi < 0) {
        methods = realloc(methods, sizeof(MethodClauses) * (nethods + 1));
        methods[nethods].method = my_strdup(method_name);
        methods[nethods].clauses = NULL;
        methods[nethods].clause_count = 0;
        methods[nethods].clause_cap = 0;
        mi = nethods++;
      }
      free(method_name);

      /* Add clause */
      MethodClauses *mc = &methods[mi];
      if (mc->clause_count >= mc->clause_cap) {
        mc->clause_cap = mc->clause_cap == 0 ? 4 : mc->clause_cap * 2;
        mc->clauses =
            realloc(mc->clauses, sizeof(ASTPMatchClause) * mc->clause_cap);
      }
      ASTPMatchClause *cl = &mc->clauses[mc->clause_count++];
      int npats = (has_pat2 ? 2 : (has_pat1 ? 1 : 0)) + extra_pat_count;
      cl->patterns = malloc(sizeof(ASTPattern) * (npats ? npats : 1));
      if (has_pat1)
        cl->patterns[0] = pat1;
      if (has_pat2)
        cl->patterns[1] = pat2;
      for (int epi = 0; epi < extra_pat_count; epi++) {
        cl->patterns[(has_pat2 ? 2 : (has_pat1 ? 1 : 0)) + epi] =
            extra_pats[epi];
      }
      free(extra_pats);
      cl->pattern_count = npats;
      cl->body = body;
      cl->guard_conds = NULL;
      cl->guard_bodies = NULL;
      cl->guard_count = 0;
    }

    if (p->current.type == TOK_RPAREN)
      p->current = lexer_next_token(p->lexer);

    /* Build method lambdas from collected clauses */
    char **inst_method_names = malloc(sizeof(char *) * (nethods ? nethods : 1));
    AST **inst_method_bodies = malloc(sizeof(AST *) * (nethods ? nethods : 1));

    for (int mi = 0; mi < nethods; mi++) {
      MethodClauses *mc = &methods[mi];
      inst_method_names[mi] = my_strdup(mc->method);

      /* Constructor patterns identify instance-typed parameters without
       * assuming that the class head is the first method argument.
       * Functor.map, for example, receives its function first and the
       * `f a` value second. For variable-only legacy methods retain the
       * first-parameter hint; tc_register_instance later replaces every
       * hint from the specialized class signature. */
      int npats = mc->clauses[0].pattern_count;
      ASTParam *params = calloc((size_t)npats, sizeof(ASTParam));
      bool has_constructor_pattern = false;
      for (int pi = 0; pi < npats; pi++)
        has_constructor_pattern |=
            mc->clauses[0].patterns[pi].kind == PAT_CONSTRUCTOR;
      for (int pi = 0; pi < npats; pi++) {
        char pname[32];
        snprintf(pname, sizeof(pname), "__inst_p%d", pi);
        params[pi].name = my_strdup(pname);
        bool instance_parameter =
            mc->clauses[0].patterns[pi].kind == PAT_CONSTRUCTOR ||
            (!has_constructor_pattern && pi == 0);
        params[pi].type_name = instance_parameter ? my_strdup(type_name) : NULL;
        params[pi].is_rest = false;
        params[pi].is_anon = false;
      }

      /* Desugar pmatch clauses */
      AST *pm = ast_new_pmatch(mc->clauses, mc->clause_count);
      pmatch_rename_anon_params(pm, params, npats);
      AST *desugared = pmatch_desugar(pm, params, npats);
      /* Do NOT ast_free(pm) — pmatch_desugar takes ownership of
       * clause bodies. Just free the container without freeing
       * the clauses themselves.                                  */
      ast_free_shell(pm); /* free only the AST node, not via ast_free */

      /* pmatch_desugar forcefully sets untyped params to "Coll".
       * We must clear this so tc_register_instance can inject the
       * mathematically correct types from the class signature! */
      for (int pi = 0; pi < npats; pi++) {
        if (params[pi].type_name && strcmp(params[pi].type_name, "Coll") == 0) {
          free(params[pi].type_name);
          params[pi].type_name = NULL;
        }
      }

      AST **body_exprs = malloc(sizeof(AST *));
      body_exprs[0] = desugared;
      inst_method_bodies[mi] = ast_new_lambda(params, npats, NULL, NULL, NULL,
                                              false, desugared, body_exprs, 1);
      free(mc->method);
      /* clauses array freed but not the contents — owned by desugared */
      free(mc->clauses);
    }
    free(methods);

    ast_free(list);
    AST *node = ast_new_instance(cls_name, type_name, assoc_names, assoc_values,
                                 assoc_count, inst_method_names,
                                 inst_method_bodies, nethods);
    node->instance_decl.constraint_names = constraint_names;
    node->instance_decl.constraint_type_vars = constraint_type_vars;
    node->instance_decl.constraint_count = constraint_count;
    free(cls_name);
    free(type_name);
    node->line = ins_line;
    node->column = ins_col;
    return node;
  }

  // (data Name Ctor1 Type... | Ctor2 Type... deriving [show eq])
  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "data") == 0) {

    int dat_line = p->current.line, dat_col = p->current.column;
    p->current = lexer_next_token(p->lexer); // consume 'data'

    if (p->current.type != TOK_SYMBOL)
      compiler_error_id(MON_DIAG_DATA_TYPE_NAME_REQUIRED, p->current.line,
                        p->current.column, "Expected type name after ‘data’");
    char *dat_name = my_strdup(p->current.value);
    if (dat_name[0] < 'A' || dat_name[0] > 'Z')
      compiler_error_id(
          MON_DIAG_DATA_TYPE_NAME_UPPERCASE_REQUIRED, p->current.line,
          p->current.column,
          "data type name '%s' must start with an uppercase letter "
          "(e.g. 'data %c%s' instead of 'data %s')",
          dat_name, (char)(dat_name[0] - 32), dat_name + 1, dat_name);
    if (!type_nominal_declare(dat_name))
      READER_ERROR_ID(
          MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line, p->current.column,
          "out of memory while registering data type '%s'", dat_name);
    p->current = lexer_next_token(p->lexer);

    bool inline_type_operator = false;
    char *type_operator_name = NULL;
    /* Inline type fixity presents the same nominal GADT constructor through
     * an infix spelling: data Injection 4 _↣_ :: Set -> Set -> Set. The
     * reader-syntax declaration scanner registers the scoped type alias;
     * consume the fixity and operator here before parsing the kind telescope.
     */
    if (p->current.type == TOK_NUMBER) {
      char *number_end = NULL;
      long precedence =
          p->current.value ? strtol(p->current.value, &number_end, 10) : -1;
      if (!p->current.value || !number_end || *number_end || precedence < 0 ||
          precedence > 100)
        READER_ERROR_ID(MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, p->current.line,
                        p->current.column,
                        "inline type operator precedence must be an integer "
                        "from 0 through 100");
      p->current = lexer_next_token(p->lexer);
      bool operator_pattern = false;
      if (p->current.type == TOK_SYMBOL && p->current.value) {
        size_t token_length = strlen(p->current.value);
        char *last_hole = token_length ? strrchr(p->current.value, '_') : NULL;
        if (token_length >= 3 && p->current.value[0] == '_' &&
            last_hole == p->current.value + token_length - 1 &&
            strchr(p->current.value + 1, '_') == last_hole) {
          operator_pattern = true;
          type_operator_name = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        } else if (strcmp(p->current.value, "_") == 0) {
          p->current = lexer_next_token(p->lexer);
          if (p->current.type == TOK_SYMBOL && p->current.value) {
            token_length = strlen(p->current.value);
            last_hole = token_length ? strrchr(p->current.value, '_') : NULL;
            if (token_length >= 2 &&
                last_hole == p->current.value + token_length - 1 &&
                strchr(p->current.value, '_') == last_hole) {
              operator_pattern = true;
              type_operator_name = malloc(token_length + 2);
              if (type_operator_name) {
                type_operator_name[0] = '_';
                memcpy(type_operator_name + 1, p->current.value,
                       token_length + 1);
              }
              p->current = lexer_next_token(p->lexer);
            }
          }
        }
      }
      if (!operator_pattern)
        READER_ERROR_ID(MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, p->current.line,
                        p->current.column,
                        "inline type operator must have exactly two "
                        "underscored holes, such as _↣_");
      if (!type_operator_name)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, p->current.line,
                        p->current.column,
                        "out of memory storing the inline type operator");
      inline_type_operator = true;
    }

    ASTDataParameter *data_params = NULL;
    int data_param_count = 0;
    while (p->current.type == TOK_LBRACE || p->current.type == TOK_LPAREN)
      data_parse_parameter_group(p, &data_params, &data_param_count);

    /* Indexed/GADT form:
     *   data Vec :: Nat -> Type -> Type
     *     [] : Vec Z t
     *     .  : t -> Vec n t -> Vec (S n) t
     * Wisp's #line directives preserve each constructor's source line,
     * giving this where-free form an unambiguous boundary without pipes. */
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, "::") == 0) {
      int kind_line = p->current.line;
      p->current = lexer_next_token(p->lexer);
      char *kind_signature = parse_data_kind(p);
      if (!reader_register_nat_type_arity(dat_name, kind_signature))
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, kind_line, dat_col,
                        "out of memory registering Nat-indexed type '%s'",
                        dat_name);
      ASTDataConstructor *ctors = NULL;
      int nctors = 0;

      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        if (data_pipe_starts_comment(p)) {
          data_skip_pipe_comment_line(p);
          continue;
        }
        if (data_pipe_starts_constructor(p)) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        ASTDataConstructor ctor = {0};
        int ctor_line = p->current.line;
        if (data_comma_constructor_ahead(p)) {
          ctor.name = my_strdup("_,_");
          p->current = lexer_next_token(p->lexer);
          p->current = lexer_next_token(p->lexer);
          p->current = lexer_next_token(p->lexer);
        } else if (p->current.type == TOK_LBRACKET) {
          p->current = lexer_next_token(p->lexer);
          if (p->current.type != TOK_RBRACKET)
            compiler_error_id(
                MON_DIAG_INDEXED_DATA_CONSTRUCTOR_CLOSE_REQUIRED,
                p->current.line, p->current.column,
                "indexed data constructor '[' must close as '[]'");
          ctor.name = my_strdup("[]");
          p->current = lexer_next_token(p->lexer);
        } else if (p->current.type == TOK_DOT) {
          ctor.name = my_strdup(".");
          p->current = lexer_next_token(p->lexer);
        } else if (p->current.type == TOK_SYMBOL && p->current.value) {
          ctor.name = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        } else {
          compiler_error_id(MON_DIAG_INDEXED_DATA_CONSTRUCTOR_NAME_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected constructor name in indexed data '%s'",
                            dat_name);
        }

        if (p->current.type != TOK_COLON)
          compiler_error_id(
              MON_DIAG_INDEXED_DATA_CONSTRUCTOR_SEPARATOR_REQUIRED,
              p->current.line, p->current.column,
              "Expected ':' after indexed constructor '%s'", ctor.name);
        p->current = lexer_next_token(p->lexer);
        ctor.type_signature = parse_data_type_line(p);
        data_constructor_split_signature(&ctor);
        if (!ctor.result_type || !ctor.result_type[0])
          compiler_error_id(
              MON_DIAG_INDEXED_DATA_CONSTRUCTOR_RESULT_REQUIRED, ctor_line,
              dat_col, "Constructor '%s' requires a result type", ctor.name);
        ctors = realloc(ctors, sizeof(*ctors) * (size_t)(nctors + 1));
        ctors[nctors++] = ctor;
      }

      if (p->current.type != TOK_RPAREN)
        compiler_error_id(MON_DIAG_INDEXED_DATA_CLOSE_MISSING, p->current.line,
                          p->current.column,
                          "Expected ')' to close indexed data '%s'", dat_name);
      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      ast_free(list);
      char **data_type_params = NULL;
      int data_type_param_count = 0;
      for (int i = 0; i < data_param_count; i++) {
        if (strcmp(data_params[i].type_name, "Level") == 0)
          continue;
        data_type_params =
            realloc(data_type_params, sizeof(*data_type_params) *
                                          (size_t)(data_type_param_count + 1));
        data_type_params[data_type_param_count++] =
            my_strdup(data_params[i].name);
      }
      AST *node = ast_new_data(dat_name, kind_signature, data_params,
                               data_param_count, data_type_params,
                               data_type_param_count, ctors, nctors, NULL, 0);
      node->data.type_operator_name = type_operator_name;
      free(kind_signature);
      free(dat_name);
      node->line = dat_line;
      node->column = dat_col;
      node->end_column = end_col;
      return node;
    }

    if (inline_type_operator)
      free(type_operator_name);
    if (inline_type_operator)
      READER_ERROR_ID(MON_DIAG_INVALID_TYPE_SYNTAX_PATTERN, p->current.line,
                      p->current.column,
                      "inline type operator must precede a kind with '::'");
    if (data_param_count > 0) {
      compiler_error_id(MON_DIAG_INDEXED_DATA_CONSTRUCTOR_SEPARATOR_REQUIRED,
                        p->current.line, p->current.column,
                        "typed datatype parameters require a '::' kind");
    }

    /* Collect type parameters: lowercase symbols before '=' or '|' or ')' */
    /* e.g. data Maybe a = ...  or  data Either a b = ... */
    char **type_params = NULL;
    int type_param_count = 0;
    while (p->current.type == TOK_SYMBOL && p->current.value &&
           p->current.value[0] >= 'a' && p->current.value[0] <= 'z') {
      type_params =
          realloc(type_params, sizeof(char *) * (type_param_count + 1));
      type_params[type_param_count++] = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
    }

    /* Consume '=' separator if present: data Maybe a = Nothing | Just a */
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, "=") == 0) {
      p->current = lexer_next_token(p->lexer);
    }

    ASTDataConstructor *ctors = NULL;
    int nctors = 0;
    char **deriving = NULL;
    int nderiving = 0;

    /* Shorthand: data Point Float Float
     * If the first token after the type name is an uppercase known type
     * (Float, Int, Bool, etc.) with no constructor name, treat as single
     * constructor sharing the type name.                                */
    {
      bool is_shorthand = false;
      if (p->current.type == TOK_SYMBOL && p->current.value &&
          p->current.value[0] >= 'A' && p->current.value[0] <= 'Z') {
        /* Peek: if this looks like a type name (known primitive) rather
         * than a constructor name, use shorthand.
         * Heuristic: if it's a known primitive type OR if there's no |
         * separator and all remaining tokens until ) are uppercase,
         * treat as shorthand single-constructor.                      */
        const char *known_types[] = {"Float",  "Int",  "Bool", "Char", "Byte",
                                     "String", "Path", "F32",  "I8",   "U8",
                                     "I16",    "U16",  "I32",  "U32",  "I64",
                                     "U64",    "I128", "U128", NULL};
        for (int _ki = 0; known_types[_ki]; _ki++) {
          if (strcmp(p->current.value, known_types[_ki]) == 0) {
            is_shorthand = true;
            break;
          }
        }
        /* Also shorthand if the first token matches a previously
         * defined data type name (e.g. data Triangle Point Point Point) */
        /* We can't check env here, so use a simpler rule:
         * if no | appears before ) then it's shorthand             */
        if (!is_shorthand) {
          /* Scan ahead for | — if none found, it's shorthand */
          /* We can't easily scan ahead with this lexer, so use
           * the known_types check only for now. User-defined types
           * as fields still need explicit constructor name.
           * TODO: improve with lookahead                          */
        }
      }

      if (is_shorthand) {
        /* Single constructor, same name as type, fields are all remaining
         * tokens */
        ASTDataConstructor ctor = {0};
        ctor.name = my_strdup(dat_name); /* constructor = type name */
        while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF &&
               p->current.type != TOK_PIPE &&
               !(p->current.type == TOK_SYMBOL && p->current.value &&
                 strcmp(p->current.value, "|") == 0)) {
          if (p->current.type == TOK_SYMBOL && p->current.value) {
            ctor.field_types = realloc(ctor.field_types,
                                       sizeof(char *) * (ctor.field_count + 1));
            ctor.field_types[ctor.field_count++] = my_strdup(p->current.value);
          }
          p->current = lexer_next_token(p->lexer);
        }
        ctors = realloc(ctors, sizeof(ASTDataConstructor) * (nctors + 1));
        ctors[nctors++] = ctor;
      }
    }

    /* Parse constructors separated by | */
    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {

      /* skip leading | */
      if (p->current.type == TOK_PIPE ||
          (p->current.type == TOK_SYMBOL && p->current.value &&
           strcmp(p->current.value, "|") == 0)) {
        p->current = lexer_next_token(p->lexer);
        continue;
      }

      /* deriving Eq  or  deriving [Eq Show ...] */
      if (p->current.type == TOK_SYMBOL &&
          strcmp(p->current.value, "deriving") == 0) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_LBRACKET) {
          /* deriving [Eq Show ...] */
          p->current = lexer_next_token(p->lexer); // consume '['
          while (p->current.type != TOK_RBRACKET &&
                 p->current.type != TOK_EOF) {
            if (p->current.type == TOK_SYMBOL && p->current.value) {
              deriving = realloc(deriving, sizeof(char *) * (nderiving + 1));
              deriving[nderiving++] = my_strdup(p->current.value);
            }
            p->current = lexer_next_token(p->lexer);
          }
          if (p->current.type == TOK_RBRACKET)
            p->current = lexer_next_token(p->lexer); // consume ']'
        } else if (p->current.type == TOK_SYMBOL && p->current.value) {
          /* deriving Eq — single, no brackets */
          deriving = realloc(deriving, sizeof(char *) * (nderiving + 1));
          deriving[nderiving++] = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        } else {
          compiler_error_id(MON_DIAG_DATA_DERIVING_CLASS_REQUIRED,
                            p->current.line, p->current.column,
                            "'deriving' requires at least one typeclass — "
                            "use 'deriving Eq' or 'deriving [Eq Show ...]'");
        }
        continue;
      }

      /* Constructor name — must start with uppercase */
      if (p->current.type != TOK_SYMBOL || !p->current.value)
        compiler_error_id(MON_DIAG_DATA_CONSTRUCTOR_NAME_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected constructor name in ‘data %s’", dat_name);
      if (p->current.value[0] < 'A' || p->current.value[0] > 'Z')
        compiler_error_id(
            MON_DIAG_DATA_CONSTRUCTOR_NAME_UPPERCASE_REQUIRED, p->current.line,
            p->current.column,
            "constructor name ‘%s’ in ‘data %s’ must start with "
            "an uppercase letter — did you mean ‘%c%s’?",
            p->current.value, dat_name,
            (char)(p->current.value[0] >= 'a' && p->current.value[0] <= 'z'
                       ? p->current.value[0] - 32
                       : p->current.value[0]),
            p->current.value + 1);

      ASTDataConstructor ctor = {0};
      ctor.name = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);

      /* Collect field types until | or ) or 'deriving' */
      /* Supports both bare types (Just Float) and bracket syntax (Just [value
       * :: Float]) */
      while (p->current.type != TOK_PIPE &&
             !(p->current.type == TOK_SYMBOL && p->current.value &&
               strcmp(p->current.value, "|") == 0) &&
             p->current.type != TOK_RPAREN && p->current.type != TOK_EOF &&
             !(p->current.type == TOK_SYMBOL && p->current.value &&
               strcmp(p->current.value, "deriving") == 0)) {
        if (p->current.type == TOK_SYMBOL && p->current.value) {
          /* Bare type name, including type parameters: Just a, Left a, Right b
           */
          /* If it matches a known type parameter, record it as-is */
          ctor.field_types = realloc(ctor.field_types,
                                     sizeof(char *) * (ctor.field_count + 1));
          ctor.field_types[ctor.field_count++] = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
        } else if (p->current.type == TOK_LBRACKET) {
          /* Either a named field `[name :: Type]` or a collection
           * type `[Type]`. Do not discard collection fields: the
           * token following the first symbol distinguishes the two
           * forms. */
          p->current = lexer_next_token(p->lexer); /* consume '[' */
          char first_token[256] = {0};
          if (p->current.value) {
            snprintf(first_token, sizeof(first_token), "%s", p->current.value);
            p->current = lexer_next_token(p->lexer);
          }
          bool named_field = p->current.type == TOK_SYMBOL &&
                             p->current.value &&
                             strcmp(p->current.value, "::") == 0;
          if (named_field)
            p->current = lexer_next_token(p->lexer);
          /* collect the type tokens until ']' */
          char type_buf[512] = {0};
          if (!named_field) {
            snprintf(type_buf, sizeof(type_buf), "[ %s", first_token);
          }
          int depth = 0;
          while ((p->current.type != TOK_RBRACKET || depth > 0) &&
                 p->current.type != TOK_EOF) {
            if (p->current.type == TOK_LBRACKET)
              depth++;
            if (p->current.type == TOK_RBRACKET && depth > 0)
              depth--;
            if (p->current.type == TOK_RBRACKET && depth == 0)
              break;
            if (p->current.value) {
              if (type_buf[0])
                strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
              strncat(type_buf, p->current.value,
                      sizeof(type_buf) - strlen(type_buf) - 1);
            }
            p->current = lexer_next_token(p->lexer);
          }
          if (p->current.type == TOK_RBRACKET)
            p->current = lexer_next_token(p->lexer); /* consume ']' */
          if (!named_field)
            strncat(type_buf, " ]", sizeof(type_buf) - strlen(type_buf) - 1);
          if (type_buf[0]) {
            ctor.field_types = realloc(ctor.field_types,
                                       sizeof(char *) * (ctor.field_count + 1));
            ctor.field_types[ctor.field_count++] = my_strdup(type_buf);
          }
        } else if (p->current.type == TOK_LPAREN) {
          /* Parenthesized type: (Json) or (String Json) or ((String
           * Json)) Collect the entire (...) including nested parens as
           * a type string
           */
          char type_buf[512] = {0};
          int depth = 0;
          while (p->current.type != TOK_EOF) {
            if (p->current.type == TOK_LPAREN) {
              depth++;
              if (type_buf[0])
                strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
              strncat(type_buf, "(", sizeof(type_buf) - strlen(type_buf) - 1);
              p->current = lexer_next_token(p->lexer);
            } else if (p->current.type == TOK_RPAREN) {
              depth--;
              strncat(type_buf, ")", sizeof(type_buf) - strlen(type_buf) - 1);
              p->current = lexer_next_token(p->lexer);
              if (depth == 0)
                break;
            } else {
              if (type_buf[0] && type_buf[strlen(type_buf) - 1] != '(') {
                strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
              }
              if (p->current.value) {
                strncat(type_buf, p->current.value,
                        sizeof(type_buf) - strlen(type_buf) - 1);
              } else if (p->current.type == TOK_ARROW) {
                strncat(type_buf, "->",
                        sizeof(type_buf) - strlen(type_buf) - 1);
              }
              p->current = lexer_next_token(p->lexer);
            }
          }
          if (type_buf[0]) {
            ctor.field_types = realloc(ctor.field_types,
                                       sizeof(char *) * (ctor.field_count + 1));
            ctor.field_types[ctor.field_count++] = my_strdup(type_buf);
          }
        } else {
          p->current = lexer_next_token(p->lexer);
        }
      }

      ctors = realloc(ctors, sizeof(ASTDataConstructor) * (nctors + 1));
      ctors[nctors++] = ctor;
    }

    if (p->current.type != TOK_RPAREN)
      compiler_error_id(MON_DIAG_DATA_CLOSE_MISSING, p->current.line,
                        p->current.column, "Expected ')' to close data '%s'",
                        dat_name);
    int end_col = p->current.column + 1;
    p->current = lexer_next_token(p->lexer);

    ast_free(list);
    AST *node =
        ast_new_data(dat_name, NULL, NULL, 0, type_params, type_param_count,
                     ctors, nctors, deriving, nderiving);
    free(dat_name);
    node->line = dat_line;
    node->column = dat_col;
    node->end_column = end_col;
    return node;
  }

  // (layout Name [field :: Type] ... :packed True :align 16)
  // Supports a trailing 'where' block for method definitions.
  bool starts_layout_form = p->current.type == TOK_SYMBOL && p->current.value &&
                            strcmp(p->current.value, "layout") == 0;
  bool layout_has_name = false;
  if (starts_layout_form) {
    Lexer layout_name_lookahead = *p->lexer;
    Token layout_name = lexer_next_token(&layout_name_lookahead);
    layout_has_name = layout_name.type == TOK_SYMBOL;
    free(layout_name.value);
  }
  if (starts_layout_form && layout_has_name) {

    int lay_line = p->current.line, lay_col = p->current.column;
    p->current = lexer_next_token(p->lexer); /* consume 'layout' */

    if (p->current.type != TOK_SYMBOL)
      compiler_error_id(MON_DIAG_LAYOUT_NAME_REQUIRED, p->current.line,
                        p->current.column,
                        "Expected layout name after 'layout'");
    char *lay_name = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer);

    ASTLayoutField *fields = NULL;
    int nfields = 0;
    int nfields_cap = 0;
    bool packed = false;
    int align = 0;

    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {

      /* :packed True/False */
      if (p->current.type == TOK_KEYWORD &&
          strcmp(p->current.value, "packed") == 0) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_SYMBOL &&
            strcmp(p->current.value, "True") == 0)
          packed = true;
        p->current = lexer_next_token(p->lexer);
        continue;
      }
      /* :align N */
      if (p->current.type == TOK_KEYWORD &&
          strcmp(p->current.value, "align") == 0) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_NUMBER && p->current.value)
          align = atoi(p->current.value);
        p->current = lexer_next_token(p->lexer);
        continue;
      }

      if (p->current.type == TOK_KEYWORD) {
        p->current = lexer_next_token(p->lexer);
        parser_skip_layout_until_boundary(p);
        continue;
      }

      parser_skip_layout_until_boundary(p);

      if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF)
        break;

      /* 'where' block: method declarations */
      if (p->current.type == TOK_SYMBOL &&
          strcmp(p->current.value, "where") == 0) {
        p->current = lexer_next_token(p->lexer); /* consume 'where' */

        while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {

          while (parser_current_is_line_directive(p))
            parser_skip_line_directive(p);

          bool signature_wrapped = false;
          if (p->current.type == TOK_LBRACKET) {
            signature_wrapped = true;
            p->current = lexer_next_token(p->lexer);
          }

          bool method_wrapped = false;
          if (p->current.type == TOK_LPAREN) {
            Lexer lookahead = *p->lexer;
            Token next = lexer_next_token(&lookahead);
            method_wrapped = next.type == TOK_SYMBOL && next.value &&
                             strcmp(next.value, "method") == 0;
            free(next.value);
            if (method_wrapped)
              p->current = lexer_next_token(p->lexer);
          }

          if (p->current.type != TOK_SYMBOL ||
              strcmp(p->current.value, "method") != 0) {
            compiler_error_id(
                MON_DIAG_LAYOUT_WHERE_METHOD_REQUIRED, p->current.line,
                p->current.column,
                "Expected 'method' in layout where block, got '%s'",
                p->current.value ? p->current.value : "?");
          }
          p->current = lexer_next_token(p->lexer); /* consume 'method' */

          if (p->current.type != TOK_SYMBOL)
            compiler_error_id(MON_DIAG_METHOD_NAME_REQUIRED, p->current.line,
                              p->current.column,
                              "Expected method name after 'method'");
          char *mname = my_strdup(p->current.value);
          int mline = p->current.line;
          int mcol = p->current.column;
          p->current = lexer_next_token(p->lexer);

          if (!(p->current.type == TOK_SYMBOL &&
                strcmp(p->current.value, "::") == 0))
            compiler_error_id(MON_DIAG_LAYOUT_METHOD_SEPARATOR_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected '::' after method name '%s'", mname);
          p->current = lexer_next_token(p->lexer); /* consume '::' */

          /* Collect signature tokens, replacing 'Self' with lay_name,
           * stopping when we detect the start of the body clause. */
          char sig_buf[512] = {0};
          while (p->current.type != TOK_EOF && p->current.type != TOK_RPAREN &&
                 !(signature_wrapped && p->current.type == TOK_RBRACKET) &&
                 p->current.type != TOK_KEYWORD &&
                 !(p->current.type == TOK_SYMBOL &&
                   strcmp(p->current.value, "method") == 0)) {

            const char *tv = NULL;
            if (p->current.type == TOK_SYMBOL && p->current.value) {
              if (strcmp(p->current.value, "Self") == 0 ||
                  strcmp(p->current.value, "◯") == 0)
                tv = lay_name;
              else
                tv = p->current.value;
            } else if (p->current.type == TOK_ARROW) {
              tv = "->";
            }

            /* Stop at body clause: lowercase sym followed by
             * another lowercase sym or '->' after a sig with '->' */
            if (p->current.type == TOK_SYMBOL && p->current.value &&
                p->current.value[0] >= 'a' && p->current.value[0] <= 'z' &&
                strstr(sig_buf, "->")) {
              Lexer peek_lex = *p->lexer;
              Token peek_tok = lexer_next_token(&peek_lex);
              bool next_is_param_or_arrow =
                  (peek_tok.type == TOK_ARROW) ||
                  (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
                   peek_tok.value[0] >= 'a' && peek_tok.value[0] <= 'z');
              free(peek_tok.value);
              if (next_is_param_or_arrow)
                break;
            }

            if (tv) {
              if (sig_buf[0])
                strncat(sig_buf, " ", sizeof(sig_buf) - strlen(sig_buf) - 1);
              strncat(sig_buf, tv, sizeof(sig_buf) - strlen(sig_buf) - 1);
            }
            p->current = lexer_next_token(p->lexer);
          }

          if (signature_wrapped && p->current.type == TOK_RBRACKET)
            p->current = lexer_next_token(p->lexer);

          char *sig_copy = my_strdup(sig_buf);
          char *parts[32];
          int nparts = split_layout_method_signature(sig_copy, parts, 32);
          if (nparts < 0) {
            free(sig_copy);
            compiler_error_id(
                MON_DIAG_TYPE_ANNOTATION_TOO_LONG, mline, mcol,
                "Layout method signature has too many type components");
          }
          int mparam_count = nparts > 0 ? nparts - 1 : 0;

          /* Consume method metadata between the type signature and
           * the body clause. Wisp emits:
           *
           *   (method name :: Type :doc "..." params -> body)
           *
           * Metadata is not part of the type signature and must not
           * be treated as a body expression. */
          while (p->current.type == TOK_KEYWORD) {
            if (strcmp(p->current.value, "doc") == 0 ||
                strcmp(p->current.value, "alias") == 0) {
              p->current = lexer_next_token(p->lexer);

              if (p->current.type == TOK_STRING ||
                  p->current.type == TOK_SYMBOL) {
                p->current = lexer_next_token(p->lexer);
              }
            } else {
              break;
            }
          }

          /* Parse body clause: param_name* -> expr */
          char *pnames[64];
          int actual_params = 0;
          while (p->current.type == TOK_SYMBOL && p->current.value &&
                 p->current.value[0] >= 'a' && p->current.value[0] <= 'z' &&
                 actual_params < mparam_count + 8 && actual_params < 64) {
            Lexer peek_lex = *p->lexer;
            Token peek_tok = lexer_next_token(&peek_lex);
            bool is_param =
                (peek_tok.type == TOK_ARROW) ||
                (peek_tok.type == TOK_SYMBOL && peek_tok.value &&
                 peek_tok.value[0] >= 'a' && peek_tok.value[0] <= 'z');
            free(peek_tok.value);
            if (!is_param)
              break;
            pnames[actual_params++] = my_strdup(p->current.value);
            p->current = lexer_next_token(p->lexer);
          }

          if (p->current.type == TOK_ARROW)
            p->current = lexer_next_token(p->lexer);

          if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF) {
            compiler_error_id(MON_DIAG_LAYOUT_METHOD_BODY_REQUIRED,
                              p->current.line, p->current.column,
                              "Expected method body after '->'");
          }

          AST *body_expr = parse_expr(p);

          ASTParam *mparams = calloc(
              (size_t)(actual_params ? actual_params : 1), sizeof(ASTParam));
          for (int i = 0; i < actual_params; i++) {
            mparams[i].name = my_strdup(pnames[i]);
            if (i < nparts - 1 && parts[i][0]) {
              char pt_buf[4096];
              snprintf(pt_buf, sizeof(pt_buf), "%s", parts[i]);
              char *self_pos;
              while ((self_pos = strstr(pt_buf, "Self")) != NULL) {
                char tmp[4096];
                size_t prefix_len = self_pos - pt_buf;
                snprintf(tmp, sizeof(tmp), "%.*s%s%s", (int)prefix_len, pt_buf,
                         lay_name, self_pos + 4);
                snprintf(pt_buf, sizeof(pt_buf), "%s", tmp);
              }
              char *circle_pos;
              while ((circle_pos = strstr(pt_buf, "◯")) != NULL) {
                char tmp[4096];
                size_t prefix_len = circle_pos - pt_buf;
                snprintf(tmp, sizeof(tmp), "%.*s%s%s", (int)prefix_len, pt_buf,
                         lay_name, circle_pos + strlen("◯"));
                snprintf(pt_buf, sizeof(pt_buf), "%s", tmp);
              }
              mparams[i].type_name = my_strdup(pt_buf);
            } else {
              mparams[i].type_name = NULL;
            }
            mparams[i].is_rest = false;
            mparams[i].is_anon = false;
          }
          for (int i = 0; i < actual_params; i++)
            free(pnames[i]);
          free(sig_copy);

          char *ret_type = (nparts > 0 && parts[nparts - 1][0])
                               ? my_strdup(parts[nparts - 1])
                               : NULL;
          if (ret_type) {
            char rt_buf[4096];
            snprintf(rt_buf, sizeof(rt_buf), "%s", ret_type);
            char *self_pos;
            while ((self_pos = strstr(rt_buf, "Self")) != NULL) {
              char tmp[4096];
              size_t prefix_len = self_pos - rt_buf;
              snprintf(tmp, sizeof(tmp), "%.*s%s%s", (int)prefix_len, rt_buf,
                       lay_name, self_pos + 4);
              snprintf(rt_buf, sizeof(rt_buf), "%s", tmp);
            }
            char *circle_pos;
            while ((circle_pos = strstr(rt_buf, "◯")) != NULL) {
              char tmp[4096];
              size_t prefix_len = circle_pos - rt_buf;
              snprintf(tmp, sizeof(tmp), "%.*s%s%s", (int)prefix_len, rt_buf,
                       lay_name, circle_pos + strlen("◯"));
              snprintf(rt_buf, sizeof(rt_buf), "%s", tmp);
            }
            free(ret_type);
            ret_type = my_strdup(rt_buf);
          }

          AST **body_exprs = malloc(sizeof(AST *));
          body_exprs[0] = body_expr;
          AST *method_lam =
              ast_new_lambda(mparams, actual_params, ret_type, NULL, NULL,
                             false, body_expr, body_exprs, 1);
          method_lam->line = mline;
          method_lam->column = mcol;
          free(ret_type);

          char full_name[512];
          snprintf(full_name, sizeof(full_name), "%s.%s", lay_name, mname);
          free(mname);

          AST *def = ast_new_list();
          ast_list_append(def, ast_new_symbol("define"));
          AST *fname_ast = ast_new_symbol(full_name);
          fname_ast->line = mline;
          fname_ast->column = mcol;
          ast_list_append(def, fname_ast);
          ast_list_append(def, method_lam);
          def->line = mline;
          def->column = mcol;

          g_pending_defines = realloc(
              g_pending_defines, sizeof(AST *) * (g_pending_define_count + 1));
          g_pending_defines[g_pending_define_count++] = def;

          if (method_wrapped && p->current.type == TOK_RPAREN)
            p->current = lexer_next_token(p->lexer);
        }
        break; /* 'where' is always last in a layout block */
      }

      /* [field : Type], [field :: Type], or [field -> Type] */
      if (p->current.type != TOK_LBRACKET) {
        parser_skip_layout_item(p);
        continue;
      }
      p->current = lexer_next_token(p->lexer); /* consume '[' */

      if (p->current.type != TOK_SYMBOL)
        compiler_error_id(MON_DIAG_LAYOUT_FIELD_NAME_REQUIRED, p->current.line,
                          p->current.column, "Expected field name in layout");
      char *fname = my_strdup(p->current.value);
      size_t fname_length = strlen(fname);
      bool has_trailing_colon =
          fname_length > 1 && fname[fname_length - 1] == ':';
      if (has_trailing_colon)
        fname[fname_length - 1] = '\0';
      p->current = lexer_next_token(p->lexer);

      bool is_ptr = false;
      if (!has_trailing_colon && p->current.type == TOK_ARROW) {
        is_ptr = true;
        p->current = lexer_next_token(p->lexer);
      } else if (!has_trailing_colon && p->current.type == TOK_COLON) {
        p->current = lexer_next_token(p->lexer);
      } else if (!has_trailing_colon && p->current.type == TOK_SYMBOL &&
                 (strcmp(p->current.value, "::") == 0 ||
                  strcmp(p->current.value, ":") == 0)) {
        p->current = lexer_next_token(p->lexer);
      } else if (!has_trailing_colon) {
        compiler_error_id(MON_DIAG_LAYOUT_FIELD_TYPE_SEPARATOR_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected '::' or '->' after layout field name '%s'",
                          fname);
      }

      ASTLayoutField field = {0};
      field.name = fname;
      field.is_ptr = is_ptr;

      /* Check for array sugar: [field :: [ElemType Size]] */
      if (p->current.type == TOK_LBRACKET) {
        p->current = lexer_next_token(p->lexer); /* consume '[' */
        if (p->current.type != TOK_SYMBOL)
          compiler_error_id(MON_DIAG_LAYOUT_ARRAY_ELEMENT_TYPE_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected element type in array field");
        field.array_elem = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
        field.array_size = -1;
        if (p->current.type == TOK_NUMBER && p->current.value) {
          field.array_size = atoi(p->current.value);
          p->current = lexer_next_token(p->lexer);
        }
        if (p->current.type != TOK_RBRACKET)
          compiler_error_id(MON_DIAG_LAYOUT_ARRAY_TYPE_CLOSE_MISSING,
                            p->current.line, p->current.column,
                            "Expected ']' to close array field type");
        p->current = lexer_next_token(p->lexer);
        field.is_array = true;
      } else {
        /* Plain type: collect tokens until ']' */
        char type_buf[512] = {0};
        while (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF) {
          const char *tv = p->current.value
                               ? p->current.value
                               : (p->current.type == TOK_ARROW ? "->" : NULL);
          if (tv) {
            if (type_buf[0])
              strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
            strncat(type_buf, tv, sizeof(type_buf) - strlen(type_buf) - 1);
          }
          p->current = lexer_next_token(p->lexer);
        }
        field.type_name = my_strdup(type_buf);
        field.is_array = false;
      }

      if (p->current.type != TOK_RBRACKET)
        compiler_error_id(MON_DIAG_LAYOUT_FIELD_CLOSE_MISSING, p->current.line,
                          p->current.column,
                          "Expected ']' to close layout field");
      p->current = lexer_next_token(p->lexer);

      char *field_docstring = parser_collect_layout_docstring(p);
      if (field_docstring) {
        register_layout_field_docstring(lay_name, field.name, field_docstring);
        free(field_docstring);
      }

      if (nfields >= nfields_cap) {
        nfields_cap = nfields_cap == 0 ? 8 : nfields_cap * 2;
        fields = realloc(fields, sizeof(ASTLayoutField) * nfields_cap);
      }
      fields[nfields++] = field;
    }

    if (p->current.type != TOK_RPAREN)
      compiler_error_id(MON_DIAG_LAYOUT_CLOSE_MISSING, p->current.line,
                        p->current.column, "Expected ')' to close layout '%s'",
                        lay_name);
    int end_col = p->current.column + 1;
    p->current = lexer_next_token(p->lexer);
    ast_free(list);
    AST *node = ast_new_layout(lay_name, fields, nfields, packed, align);
    register_layout_fields(lay_name, fields, nfields);
    free(lay_name);
    node->line = lay_line;
    node->column = lay_col;
    node->end_column = end_col;
    return node;
  }

  /* Top-level method definition for type files (Int.mon, String.mon, etc.).
   * Syntax (from wisp):
   *   method [name : Self : -> :: RetType]
   *     param -> body
   * A declared Self family supplies its owner; otherwise derive the owner
   * from a TypeName.mon filename. Emits:
   * (define TypeName.name (lambda (self ...) body))
   * via g_pending_defines, same as layout where methods.              */
  if (p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "method") == 0) {

    int meth_line = p->current.line;
    int meth_col = p->current.column;
    p->current = lexer_next_token(p->lexer); /* consume 'method' */

    /* Prefer the family declared earlier in this source, then retain the
     * traditional filename-derived owner for standalone type modules. */
    char type_name_buf[256] = {0};
    if (!g_reader_self_type_name[0])
      reader_source_type_name(type_name_buf, sizeof(type_name_buf));
    const char *type_name =
        g_reader_self_type_name[0] ? g_reader_self_type_name : type_name_buf;

    /* Validate: type name must start with uppercase */
    if (!type_name[0] || type_name[0] < 'A' || type_name[0] > 'Z') {
      compiler_error_id(
          MON_DIAG_TOP_LEVEL_METHOD_TYPE_FILE_REQUIRED, meth_line, meth_col,
          "top-level 'method' is only allowed in type files named Type.mon "
          "(e.g. Int.mon, String.mon) — this file ('%s') does not name a type",
          current_filename ? current_filename : "<unknown>");
    }

    const char *lay_name = type_name;

    /* Parse the signature bracket: [name : Self : -> :: RetType]
     * or bare symbol name followed by :: tokens (Lisp mode).
     * We extract: method name, param types, return type.           */
    char mname[256] = {0};
    char sig_buf[512] = {0};

    if (p->current.type == TOK_LBRACKET) {
      /* Wisp mode: [double : Self : -> :: Int]
       * First symbol inside is the method name.
       * Rest (after first colon) is the type signature.
       * We reassemble: strip the name, join remaining tokens
       * replacing ':' with '->' for type reconstruction.         */
      p->current = lexer_next_token(p->lexer); /* consume '[' */

      /* First token = method name */
      if (p->current.type != TOK_SYMBOL)
        compiler_error_id(MON_DIAG_METHOD_NAME_REQUIRED, p->current.line,
                          p->current.column,
                          "Expected method name after 'method'");
      strncpy(mname, p->current.value, sizeof(mname) - 1);
      p->current = lexer_next_token(p->lexer); /* consume name */

      /* Consume leading ':' separator (wisp puts one here) */
      if (p->current.type == TOK_COLON)
        p->current = lexer_next_token(p->lexer);

      /* Now collect remaining tokens until ']' building type sig.
       * Wisp produces:  Self : -> :: Int
       * We want:        Self -> Int
       * Rules:
       *   bare ':'  before '->'  -> skip (it is the wisp separator)
       *   '::'                   -> keep as-is
       *   everything else        -> keep                           */
      while (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF) {

        /* bare colon — wisp separator, skip */
        if (p->current.type == TOK_COLON) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        const char *tv = NULL;
        if (p->current.type == TOK_ARROW)
          tv = "->";
        else if (p->current.type == TOK_SYMBOL)
          tv = p->current.value;

        if (tv) {
          /* Replace either Self spelling with the containing type module. */
          const char *emit =
              (strcmp(tv, "Self") == 0 || strcmp(tv, "◯") == 0) ? lay_name : tv;
          if (sig_buf[0])
            strncat(sig_buf, " ", sizeof(sig_buf) - strlen(sig_buf) - 1);
          strncat(sig_buf, emit, sizeof(sig_buf) - strlen(sig_buf) - 1);
        }
        p->current = lexer_next_token(p->lexer);
      }
      if (p->current.type == TOK_RBRACKET)
        p->current = lexer_next_token(p->lexer); /* consume ']' */

    } else if (p->current.type == TOK_SYMBOL) {
      /* Lisp mode: method name :: Self -> Int */
      strncpy(mname, p->current.value, sizeof(mname) - 1);
      p->current = lexer_next_token(p->lexer); /* consume name */

      /* consume '::' */
      if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "::") == 0)
        p->current = lexer_next_token(p->lexer);

      /* collect type sig until body.
       *
       * Tuple types and function types may contain parentheses inside
       * the method signature, so do not stop on every TOK_RPAREN.
       * Stop on TOK_RPAREN only when it closes the outer method form.
       *
       * Also, lowercase symbols are valid type variables. In:
       *
       *   method fst :: (a, b) -> a pair | True -> ...
       *
       * the first lowercase 'a' after '->' is the return type, and
       * 'pair' is the first body pattern. Therefore do not stop on a
       * lowercase symbol immediately after a signature arrow.
       */
      int sig_depth = 0;
      bool sig_last_was_arrow = false;
      bool has_explicit_clause_boundary = false;
      int signature_line = p->current.line;
      {
        Lexer boundary_lex = *p->lexer;
        Token boundary_tok = p->current;
        if (boundary_tok.value)
          boundary_tok.value = my_strdup(boundary_tok.value);
        int boundary_depth = 0;
        while (boundary_tok.type != TOK_EOF) {
          if (boundary_tok.type == TOK_KEYWORD && boundary_tok.value &&
              strcmp(boundary_tok.value, "clauses") == 0) {
            has_explicit_clause_boundary = true;
            free(boundary_tok.value);
            break;
          }
          if (boundary_tok.type == TOK_LPAREN ||
              boundary_tok.type == TOK_LBRACKET ||
              boundary_tok.type == TOK_LBRACE ||
              boundary_tok.type == TOK_HASH_LBRACE) {
            boundary_depth++;
          } else if (boundary_tok.type == TOK_RPAREN ||
                     boundary_tok.type == TOK_RBRACKET ||
                     boundary_tok.type == TOK_RBRACE) {
            if (boundary_depth == 0) {
              free(boundary_tok.value);
              break;
            }
            boundary_depth--;
          }
          free(boundary_tok.value);
          boundary_tok = lexer_next_token(&boundary_lex);
        }
        if (boundary_tok.type == TOK_EOF) {
          free(boundary_tok.value);
        }
      }

      while (p->current.type != TOK_EOF &&
             !(sig_depth == 0 && p->current.type == TOK_RPAREN) &&
             !(sig_depth == 0 && p->current.type == TOK_KEYWORD)) {
        /* Wisp keeps the signature on the `method` line and starts
         * clauses on the following line.  This is the authoritative
         * boundary for polymorphic applications such as
         * `Either e a -> c` and pattern clauses beginning with `[]`.
         * The older token-shape heuristic remains below for compact
         * one-line Lisp forms. */
        if (sig_depth == 0 && strstr(sig_buf, "->") &&
            p->current.line > signature_line) {
          break;
        }

        if (!has_explicit_clause_boundary && sig_depth == 0 &&
            !sig_last_was_arrow && p->current.type == TOK_SYMBOL &&
            p->current.value && p->current.value[0] >= 'a' &&
            p->current.value[0] <= 'z' && strstr(sig_buf, "->")) {
          Lexer pk = *p->lexer;
          Token pt = lexer_next_token(&pk);
          bool starts_body = (pt.type == TOK_ARROW) || (pt.type == TOK_PIPE) ||
                             (pt.type == TOK_SYMBOL && pt.value &&
                              (strcmp(pt.value, "|") == 0 ||
                               (pt.value[0] >= 'a' && pt.value[0] <= 'z')));
          free(pt.value);
          if (starts_body)
            break;
        }

        const char *tv = NULL;
        char punct[2] = {0, 0};
        bool current_is_arrow = false;

        if (p->current.type == TOK_ARROW) {
          tv = "->";
          current_is_arrow = true;
        } else if (p->current.type == TOK_NUMBER) {
          tv = p->current.value;
        } else if (p->current.type == TOK_COLON) {
          tv = ":";
        } else if (p->current.type == TOK_SYMBOL) {
          /* In method signatures a bare dash is the compact
           * parameter separator: A - B -> C == A -> B -> C. */
          if (sig_depth == 0 && p->current.value &&
              strcmp(p->current.value, "-") == 0) {
            tv = "->";
            current_is_arrow = true;
          } else {
            tv = p->current.value;
          }
        } else if (p->current.type == TOK_LPAREN) {
          punct[0] = '(';
          tv = punct;
          sig_depth++;
        } else if (p->current.type == TOK_LBRACKET) {
          punct[0] = '[';
          tv = punct;
          sig_depth++;
        } else if (p->current.type == TOK_LBRACE ||
                   p->current.type == TOK_HASH_LBRACE) {
          punct[0] = '{';
          tv = punct;
          sig_depth++;
        } else if (p->current.type == TOK_RPAREN) {
          if (sig_depth <= 0)
            break;
          sig_depth--;
          punct[0] = ')';
          tv = punct;
        } else if (p->current.type == TOK_RBRACKET) {
          if (sig_depth > 0)
            sig_depth--;
          punct[0] = ']';
          tv = punct;
        } else if (p->current.type == TOK_RBRACE) {
          if (sig_depth > 0)
            sig_depth--;
          punct[0] = '}';
          tv = punct;
        }

        if (tv) {
          const char *emit =
              (strcmp(tv, "Self") == 0 || strcmp(tv, "◯") == 0) ? lay_name : tv;
          if (sig_buf[0])
            strncat(sig_buf, " ", sizeof(sig_buf) - strlen(sig_buf) - 1);
          strncat(sig_buf, emit, sizeof(sig_buf) - strlen(sig_buf) - 1);
        }

        sig_last_was_arrow = current_is_arrow;
        p->current = lexer_next_token(p->lexer);
      }

    } else {
      compiler_error_id(MON_DIAG_METHOD_NAME_REQUIRED, p->current.line,
                        p->current.column,
                        "Expected method name after 'method'");
    }

    if (!mname[0])
      compiler_error_id(MON_DIAG_METHOD_NAME_REQUIRED, meth_line, meth_col,
                        "method declaration is missing a name");

    /* Split sig_buf by top-level '->' only.
     * Inner arrows inside function parameter types must not count as
     * method parameters, e.g. ((a, b) -> c) -> a -> b -> c. */
    char *sig_copy = my_strdup(sig_buf);
    char *parts[32];
    int nparts = 0;
    char *type_sig = sig_copy;
    {
      int context_depth = 0;
      for (char *scan = sig_copy; scan[0] && scan[1]; scan++) {
        if (*scan == '(' || *scan == '[' || *scan == '{')
          context_depth++;
        else if (*scan == ')' || *scan == ']' || *scan == '}') {
          if (context_depth > 0)
            context_depth--;
        } else if (context_depth == 0 && scan[0] == '=' && scan[1] == '>') {
          type_sig = scan + 2;
          while (*type_sig == ' ' || *type_sig == '\t')
            type_sig++;
          break;
        }
      }
    }
    char *seg_start = type_sig;
    char *q = type_sig;
    int split_depth = 0;

    while (*q && nparts < 31) {
      if (*q == '(' || *q == '[' || *q == '{') {
        split_depth++;
        q++;
        continue;
      }

      if (*q == ')' || *q == ']' || *q == '}') {
        if (split_depth > 0)
          split_depth--;
        q++;
        continue;
      }

      if (split_depth == 0 && q[0] == '-' && q[1] == '>') {
        q[0] = '\0';

        char *s = seg_start;
        while (*s == ' ')
          s++;
        char *e = s + strlen(s);
        while (e > s && *(e - 1) == ' ')
          e--;
        *e = '\0';

        parts[nparts++] = s;

        q += 2;
        seg_start = q;
        continue;
      }

      q++;
    }

    {
      char *s = seg_start;
      while (*s == ' ')
        s++;
      char *e2 = s + strlen(s);
      while (e2 > s && *(e2 - 1) == ' ')
        e2--;
      *e2 = '\0';
      parts[nparts++] = s;
    }

    /* Count params from arrows: N arrows = N params, last part = ret */
    int mparam_count = nparts > 1 ? nparts - 1 : 0;

    /* Build params with types from sig parts. Method clauses are parsed
     * as pmatch clauses, so the lambda argument names must be synthetic;
     * clause names like c are pattern binders, not lambda parameters. */
    ASTParam *mparams =
        calloc((size_t)(mparam_count ? mparam_count : 1), sizeof(ASTParam));
    bool signature_source_param[64] = {false};
    for (int i = 0; i < mparam_count; i++) {
      char pname_buf[64];
      snprintf(pname_buf, sizeof(pname_buf), "__method_arg_%d", i);
      char *parameter_type = parts[i];
      bool implicit_binder = parameter_type[0] == '{';
      char *named_parameter = NULL;
      char *named_parameter_type = NULL;
      size_t parameter_length = strlen(parameter_type);
      while (parameter_length > 0 &&
             (parameter_type[parameter_length - 1] == ' ' ||
              parameter_type[parameter_length - 1] == '\t'))
        parameter_type[--parameter_length] = '\0';
      while (*parameter_type == ' ' || *parameter_type == '\t')
        parameter_type++;
      if ((parameter_type[0] == '(' || parameter_type[0] == '{') &&
          parameter_length > 2) {
        int binder_depth = 0;
        char *binder_close = NULL;
        if (parameter_type[0] == '{') {
          binder_close = strchr(parameter_type + 1, '}');
        } else {
          for (char *scan = parameter_type; *scan; scan++) {
            if (*scan == '(')
              binder_depth++;
            else if (*scan == ')' && --binder_depth == 0) {
              binder_close = scan;
              break;
            }
          }
        }
        char *colon = binder_close
                          ? memchr(parameter_type + 1, ':',
                                   (size_t)(binder_close - parameter_type - 1))
                          : NULL;
        if (colon && colon + 1 < binder_close && colon[1] != ':') {
          char *name_end = colon;
          while (name_end > parameter_type + 1 &&
                 (name_end[-1] == ' ' || name_end[-1] == '\t'))
            name_end--;
          char *name_start = parameter_type + 1;
          while (name_start < name_end &&
                 (*name_start == ' ' || *name_start == '\t'))
            name_start++;
          bool valid_name =
              name_start < name_end &&
              (isalpha((unsigned char)*name_start) || *name_start == '_');
          for (char *name_scan = name_start; valid_name && name_scan < name_end;
               name_scan++) {
            if (!(isalnum((unsigned char)*name_scan) || *name_scan == '_' ||
                  *name_scan == '-' || *name_scan == '?' || *name_scan == '!'))
              valid_name = false;
          }
          if (valid_name) {
            named_parameter = strndup(name_start, name_end - name_start);
            const char *type_start = colon + 1;
            while (type_start < binder_close &&
                   (*type_start == ' ' || *type_start == '\t'))
              type_start++;
            const char *type_end = binder_close;
            while (type_end > type_start &&
                   (type_end[-1] == ' ' || type_end[-1] == '\t'))
              type_end--;
            const char *suffix = binder_close + 1;
            while (*suffix == ' ' || *suffix == '\t')
              suffix++;
            size_t type_size = (size_t)(type_end - type_start);
            size_t suffix_size = strlen(suffix);
            named_parameter_type = malloc(type_size + suffix_size + 1);
            if (named_parameter_type) {
              memcpy(named_parameter_type, type_start, type_size);
              memcpy(named_parameter_type + type_size, suffix, suffix_size);
              named_parameter_type[type_size + suffix_size] = '\0';
              parameter_type = named_parameter_type;
            }
          }
        }
      }
      mparams[i].name =
          named_parameter ? named_parameter : my_strdup(pname_buf);
      mparams[i].is_anon = named_parameter == NULL;
      signature_source_param[i] = mparams[i].is_anon || implicit_binder;
      if (i < nparts - 1 && parts[i][0]) {
        char pt_buf[4096];
        snprintf(pt_buf, sizeof(pt_buf), "%s", parameter_type);
        char *self_pos2;
        while ((self_pos2 = strstr(pt_buf, "Self")) != NULL) {
          char tmp2[4096];
          size_t plen = self_pos2 - pt_buf;
          snprintf(tmp2, sizeof(tmp2), "%.*s%s%s", (int)plen, pt_buf, lay_name,
                   self_pos2 + 4);
          strncpy(pt_buf, tmp2, sizeof(pt_buf) - 1);
          pt_buf[sizeof(pt_buf) - 1] = '\0';
        }
        char *expanded_param = reader_normalize_shape_parameter_type(pt_buf);
        char *notation_param =
            reader_type_syntax_expand(expanded_param ? expanded_param : pt_buf);
        if (notation_param) {
          free(expanded_param);
          expanded_param = notation_param;
        }
        mparams[i].type_name =
            expanded_param ? expanded_param : my_strdup(pt_buf);
      } else {
        mparams[i].type_name = NULL;
      }
      free(named_parameter_type);

      mparams[i].is_rest = false;
    }

    char *ret_type2 = (nparts > 0 && parts[nparts - 1][0])
                          ? my_strdup(parts[nparts - 1])
                          : NULL;
    if (ret_type2) {
      char rt_buf2[4096];
      strncpy(rt_buf2, ret_type2, sizeof(rt_buf2) - 1);
      rt_buf2[sizeof(rt_buf2) - 1] = '\0';
      char *self_pos3;
      while ((self_pos3 = strstr(rt_buf2, "Self")) != NULL) {
        char tmp3[4096];
        size_t plen3 = self_pos3 - rt_buf2;
        snprintf(tmp3, sizeof(tmp3), "%.*s%s%s", (int)plen3, rt_buf2, lay_name,
                 self_pos3 + 4);
        strncpy(rt_buf2, tmp3, sizeof(rt_buf2) - 1);
        rt_buf2[sizeof(rt_buf2) - 1] = '\0';
      }
      free(ret_type2);
      char *expanded_return = reader_normalize_shape_parameter_type(rt_buf2);
      char *notation_return = reader_type_syntax_expand(
          expanded_return ? expanded_return : rt_buf2);
      if (notation_return) {
        free(expanded_return);
        expanded_return = notation_return;
      }
      ret_type2 = expanded_return ? expanded_return : my_strdup(rt_buf2);
    }

    /* Wisp emits an explicit boundary between a method's type and its
     * clauses.  Without it, `Either e a -> c` followed by `f g value ->`
     * is grammatically ambiguous after layout has been removed. */
    if (p->current.type == TOK_KEYWORD && p->current.value &&
        strcmp(p->current.value, "clauses") == 0) {
      p->current = lexer_next_token(p->lexer);
    }

    /* A nullary Mat value may be specified by coordinate equations. These
     * bind element indices, not ordinary function arguments; the expected
     * matrix shape supplies their extents at instantiation. */
    int coordinate_count = 0;
    if (mparam_count == 0 && strcmp(lay_name, "Mat") == 0 &&
        p->current.type == TOK_SYMBOL) {
      Lexer scan = *p->lexer;
      Token token = p->current;
      token.value = token.value ? my_strdup(token.value) : NULL;
      while (token.type == TOK_SYMBOL && token.value &&
             strcmp(token.value, "|") != 0) {
        coordinate_count++;
        free(token.value);
        token = lexer_next_token(&scan);
      }
      bool guarded = token.type == TOK_ARROW || token.type == TOK_PIPE ||
                     (token.type == TOK_SYMBOL && token.value &&
                      strcmp(token.value, "|") == 0);
      free(token.value);
      if (!guarded)
        coordinate_count = 0;
    }
    int hidden_index_count = 0;
    if (strcmp(lay_name, "Mat") == 0 && coordinate_count == 0) {
      hidden_index_count =
          reader_append_hidden_nat_indices(&mparams, &mparam_count, sig_buf);
      if (hidden_index_count < 0)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, meth_line, meth_col,
                        "out of memory binding implicit matrix dimensions");
      if (hidden_index_count > 0) {
        size_t original_count = (size_t)(mparam_count - hidden_index_count);
        memmove(signature_source_param + hidden_index_count,
                signature_source_param,
                original_count * sizeof(*signature_source_param));
        memset(signature_source_param, 0,
               (size_t)hidden_index_count * sizeof(*signature_source_param));
      }
    }

    ASTParam *clause_params = mparams;
    int clause_param_count = mparam_count;
    int clause_source_param_count = 0;
    if (coordinate_count) {
      clause_param_count = coordinate_count;
      clause_source_param_count = coordinate_count;
      clause_params = calloc((size_t)coordinate_count, sizeof(*clause_params));
      if (!clause_params)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, meth_line, meth_col,
                        "out of memory preparing matrix coordinates");
      for (int i = 0; i < coordinate_count; i++) {
        char name[64];
        snprintf(name, sizeof(name), "__matrix_index_%d", i);
        clause_params[i].name = my_strdup(name);
        clause_params[i].type_name = my_strdup("Int");
        clause_params[i].is_anon = true;
      }
    } else {
      for (int i = 0; i < mparam_count; i++) {
        if (signature_source_param[i])
          clause_source_param_count++;
      }
    }

    int all_source_param_count = mparam_count - hidden_index_count;
    bool method_has_pmatch = false;
    if (all_source_param_count > 0 && p->current.type != TOK_RPAREN &&
        p->current.type != TOK_EOF) {
      Lexer scan_lex = *p->lexer;
      Token scan_tok = p->current;
      if (scan_tok.value)
        scan_tok.value = my_strdup(scan_tok.value);

      int scan_depth = 0;
      while (!(scan_tok.type == TOK_RPAREN && scan_depth == 0) &&
             scan_tok.type != TOK_EOF && scan_tok.type != TOK_KEYWORD) {
        if (scan_tok.type == TOK_LPAREN || scan_tok.type == TOK_LBRACKET ||
            scan_tok.type == TOK_LBRACE || scan_tok.type == TOK_HASH_LBRACE) {
          scan_depth++;
        }

        if ((scan_tok.type == TOK_RPAREN || scan_tok.type == TOK_RBRACKET ||
             scan_tok.type == TOK_RBRACE) &&
            scan_depth > 0) {
          scan_depth--;
        }

        if (scan_depth == 0 &&
            (scan_tok.type == TOK_ARROW || scan_tok.type == TOK_PIPE ||
             (scan_tok.type == TOK_SYMBOL && scan_tok.value &&
              strcmp(scan_tok.value, "|") == 0))) {
          method_has_pmatch = true;
          free(scan_tok.value);
          break;
        }

        free(scan_tok.value);
        scan_tok = lexer_next_token(&scan_lex);
      }

      if (!method_has_pmatch) {
        free(scan_tok.value);
      }
    }
    if (method_has_pmatch && !coordinate_count &&
        all_source_param_count > clause_source_param_count &&
        pmatch_first_clause_matches_arity(p, all_source_param_count)) {
      /* Named dependent parameters are normally bound directly from their
       * signature and omitted from method clauses. A clause may explicitly
       * pattern-match the complete argument list when the source supplies
       * every visible parameter; hidden Mat indices remain compiler-owned. */
      clause_source_param_count = all_source_param_count;
      for (int i = 0; i < hidden_index_count; i++)
        signature_source_param[i] = false;
      for (int i = hidden_index_count; i < mparam_count; i++)
        signature_source_param[i] = true;
    }
    AST *body_expr = NULL;
    AST *method_pattern_match = NULL;
    DefineMetadata meta = {NULL, NULL, false, false, 0};
    bool metadata_before_body = p->current.type == TOK_KEYWORD &&
                                p->current.value &&
                                (strcmp(p->current.value, "doc") == 0 ||
                                 strcmp(p->current.value, "alias") == 0 ||
                                 strcmp(p->current.value, "naked") == 0);
    if (metadata_before_body) {
      /* Wisp lowers a method group containing only nested submethods to a
       * signature plus aliases. There is no parent implementation body to
       * parse; preserve its declaration metadata and use the ordinary
       * undefined-method body used by empty Wisp definitions. */
      meta = parse_define_metadata(p);
      body_expr = ast_new_list();
      ast_list_append(body_expr, ast_new_symbol("undefined"));
    } else if (method_has_pmatch && clause_source_param_count > 0) {
      AST *pm = parse_pmatch_clauses(p, clause_source_param_count);
      if (clause_source_param_count != clause_param_count) {
        for (int clause_index = 0; clause_index < pm->pmatch.clause_count;
             clause_index++) {
          ASTPMatchClause *clause = &pm->pmatch.clauses[clause_index];
          ASTPattern *expanded_patterns =
              calloc((size_t)clause_param_count, sizeof(*expanded_patterns));
          int source_pattern_index = 0;
          for (int param_index = 0; param_index < clause_param_count;
               param_index++) {
            if (signature_source_param[param_index]) {
              if (source_pattern_index < clause->pattern_count)
                expanded_patterns[param_index] =
                    clause->patterns[source_pattern_index++];
            } else {
              expanded_patterns[param_index].kind = PAT_WILDCARD;
            }
          }
          free(clause->patterns);
          clause->patterns = expanded_patterns;
          clause->pattern_count = clause_param_count;
        }
      }
      pm->line = meth_line;
      pm->column = meth_col;
      pmatch_validate_ignored_signature_params(pm, clause_params,
                                               clause_param_count);
      pmatch_rename_anon_params(pm, clause_params, clause_param_count);
      method_pattern_match = ast_clone(pm);
      body_expr = pmatch_desugar(pm, clause_params, clause_param_count);
      if (getenv("MONAD_PMAT_DEBUG_METHOD") &&
          (!strcmp(mname, "search-derived") ||
           !strcmp(mname, "candidates-of") ||
           !strcmp(mname, "admit-diagram"))) {
        fprintf(stderr, "[method-pmatch] %s source\n", mname);
        ast_print(method_pattern_match);
        fflush(stdout);
        fprintf(stderr, "\n[method-pmatch] %s lowered\n", mname);
        ast_print(body_expr);
        fflush(stdout);
        fprintf(stderr, "\n");
      }

      for (int _i = 0; _i < pm->pmatch.clause_count; _i++) {
        ASTPMatchClause *cl = &pm->pmatch.clauses[_i];
        for (int _j = 0; _j < cl->pattern_count; _j++) {
          ast_pattern_free(&cl->patterns[_j]);
        }
        free(cl->patterns);
      }
      free(pm->pmatch.clauses);
      ast_free_shell(pm);
      if (coordinate_count) {
        AST **coordinate_body = malloc(sizeof(*coordinate_body));
        coordinate_body[0] = body_expr;
        AST *callback =
            ast_new_lambda(clause_params, clause_param_count, NULL, NULL, NULL,
                           false, body_expr, coordinate_body, 1);
        callback->lambda.pattern_match = method_pattern_match;
        callback->line = meth_line;
        callback->column = meth_col;
        method_pattern_match = NULL;
        body_expr = ast_new_list();
        ast_list_append(body_expr, ast_new_symbol("generate"));
        ast_list_append(body_expr, callback);
        body_expr->line = meth_line;
        body_expr->column = meth_col;
      }
      meta = parse_define_metadata(p);
    } else {
      if (clause_source_param_count == 0 && p->current.type == TOK_ARROW)
        p->current = lexer_next_token(p->lexer);
      if (p->current.type == TOK_RPAREN) {
        if (strcmp(lay_name, "Tuple") == 0) {
          body_expr = reader_synthesize_structural_method(
              sig_buf, ret_type2, mparams, mparam_count, &method_pattern_match);
          if (!body_expr)
            READER_ERROR_ID(
                MON_DIAG_INVALID_READER_SYNTAX_EXPRESSION, meth_line, meth_col,
                "omitted Tuple method '%s' has no unique structural "
                "implementation for its signature",
                mname);
        } else {
          body_expr = ast_new_list();
          ast_list_append(body_expr, ast_new_symbol("undefined"));
        }
      } else {
        body_expr = parse_expr(p);
      }
      meta = parse_define_metadata(p);
    }

    if (p->current.type != TOK_RPAREN) {
      compiler_error_id(MON_DIAG_METHOD_CLOSE_MISSING, p->current.line,
                        p->current.column,
                        "Expected ')' to close method definition");
    }
    p->current = lexer_next_token(p->lexer);

    if (method_has_pmatch && !coordinate_count)
      reader_remove_unused_named_indices(
          mparams, &mparam_count, signature_source_param, hidden_index_count,
          ret_type2, body_expr, method_pattern_match);

    AST **body_exprs2 = malloc(sizeof(AST *));
    body_exprs2[0] = body_expr;
    AST *method_lam =
        ast_new_lambda(mparams, mparam_count, ret_type2, meta.docstring,
                       meta.alias_name, false, body_expr, body_exprs2, 1);
    method_lam->lambda.hidden_index_count = hidden_index_count;
    method_lam->lambda.pattern_match = method_pattern_match;
    method_lam->line = meth_line;
    method_lam->column = meth_col;
    free(ret_type2);
    free(meta.docstring);
    free(meta.alias_name);
    free(sig_copy);

    /* Emit as (define TypeName.methodname lambda) */
    char full_mname[512];
    snprintf(full_mname, sizeof(full_mname), "%s.%s", lay_name, mname);

    AST *def = ast_new_list();
    ast_list_append(def, ast_new_symbol("define"));
    AST *fname_ast2 = ast_new_symbol(full_mname);
    fname_ast2->line = meth_line;
    fname_ast2->column = meth_col;
    ast_list_append(def, fname_ast2);
    ast_list_append(def, method_lam);
    def->line = meth_line;
    def->column = meth_col;

    for (size_t i = 0; i < g_reader_self_type_member_count; i++) {
      const char *member_type = g_reader_self_type_members[i];
      if (strcmp(member_type, lay_name) == 0)
        continue;
      AST *specialized =
          reader_specialize_type_method(def, lay_name, member_type, mname);
      if (!specialized)
        READER_ERROR_ID(MON_DIAG_SELF_METHOD_SPECIALIZATION_FAILED, meth_line,
                        meth_col,
                        "Could not specialize method '%s' for Self member '%s'",
                        mname, member_type);
      AST **grown =
          realloc(g_pending_defines, sizeof(*g_pending_defines) *
                                         (size_t)(g_pending_define_count + 1));
      if (!grown) {
        ast_free(specialized);
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, meth_line, meth_col,
                        "out of memory while specializing Self method");
      }
      g_pending_defines = grown;
      g_pending_defines[g_pending_define_count++] = specialized;
    }

    ast_free(list);
    return def;
  }

  /* Module declarations.
   *
   * Old style, still supported:
   *   (module Name [a b c])
   *   (module Data.Char [a b c])
   *
   * New grouped style:
   *   (module Data.Char where
   *     :ascii nul tab lf
   *     :predicates lower? upper?)
   *
   * Group keywords are metadata for later. For now we flatten the exported
   * names into the old export array so the existing backend keeps working.
   */
  if (p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "module") == 0) {
    int mod_line = p->current.line;
    int mod_col = p->current.column;

    p->current = lexer_next_token(p->lexer); /* consume module */

    if (p->current.type != TOK_SYMBOL || !p->current.value) {
      reader_error_at_id(MON_DIAG_INVALID_MODULE_DECLARATION, p->current.line,
                         p->current.column, p->current.column + 1,
                         "Expected module name after 'module'");
    }

    char module_name[512] = {0};
    strncat(module_name, p->current.value,
            sizeof(module_name) - strlen(module_name) - 1);
    p->current = lexer_next_token(p->lexer);

    while (p->current.type == TOK_DOT) {
      strncat(module_name, ".", sizeof(module_name) - strlen(module_name) - 1);
      if (p->current.value) {
        strncat(module_name, p->current.value,
                sizeof(module_name) - strlen(module_name) - 1);
      }
      p->current = lexer_next_token(p->lexer);
    }
    snprintf(g_reader_module_name, sizeof(g_reader_module_name), "%s",
             module_name);

    AST *exports = ast_new_array();
    bool has_explicit_exports = false;

    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, "where") == 0) {
      p->current = lexer_next_token(p->lexer); /* consume optional where */
    }

    if (p->current.type == TOK_LBRACKET) {
      has_explicit_exports = true;
      p->current = lexer_next_token(p->lexer); /* consume '[' */

      while (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_SYMBOL && p->current.value) {
          has_explicit_exports = true;
          ast_array_append(exports, ast_new_symbol(p->current.value));
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        if (p->current.type == TOK_DOT && p->current.value) {
          has_explicit_exports = true;
          ast_array_append(exports, ast_new_symbol(p->current.value));
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        if (p->current.type == TOK_KEYWORD) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        AST *item = parse_expr(p);
        has_explicit_exports = true;
        ast_array_append(exports, item);
      }

      if (p->current.type != TOK_RBRACKET) {
        reader_error_at_id(MON_DIAG_INVALID_MODULE_DECLARATION, p->current.line,
                           p->current.column, p->current.column + 1,
                           "Expected ']' to close module export list");
      }

      p->current = lexer_next_token(p->lexer); /* consume ']' */
    } else {
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_KEYWORD) {
          /* Group metadata like :ascii, :predicates, :case.
           * For now ignore the group key and keep the names. */
          has_explicit_exports = true;
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, "where") == 0) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        if (p->current.type == TOK_SYMBOL && p->current.value) {
          has_explicit_exports = true;
          ast_array_append(exports, ast_new_symbol(p->current.value));
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        if (p->current.type == TOK_DOT && p->current.value) {
          has_explicit_exports = true;
          ast_array_append(exports, ast_new_symbol(p->current.value));
          p->current = lexer_next_token(p->lexer);
          continue;
        }

        AST *item = parse_expr(p);
        has_explicit_exports = true;
        ast_array_append(exports, item);
      }
    }

    if (p->current.type != TOK_RPAREN) {
      reader_error_at_id(MON_DIAG_INVALID_MODULE_DECLARATION, p->current.line,
                         p->current.column, p->current.column + 1,
                         "Expected ')' to close module declaration");
    }

    p->current = lexer_next_token(p->lexer); /* consume ')' */

    AST *result = ast_new_list();
    ast_list_append(result, ast_new_symbol("module"));
    ast_list_append(result, ast_new_symbol(module_name));
    if (has_explicit_exports)
      ast_list_append(result, exports);
    else
      ast_free(exports);

    ast_free(list);

    result->line = mod_line;
    result->column = mod_col;
    return result;
  }

  /* (include <stdio.h>) or (include "myheader.h") */
  if (p->current.type == TOK_SYMBOL &&
      strcmp(p->current.value, "include") == 0) {

    int inc_line = p->current.line;
    int inc_col = p->current.column;
    p->current = lexer_next_token(p->lexer); /* consume 'include' */

    /* Read the header name — could be a symbol like <stdio.h>
     * which the lexer tokenises as a comparison chain, or a string */
    bool system_include = false;
    char header_name[256] = {0};

    if (p->current.type == TOK_STRING) {
      /* "myheader.h" */
      strncpy(header_name, p->current.value, sizeof(header_name) - 1);
      system_include = false;
      p->current = lexer_next_token(p->lexer);
    } else if (p->current.type == TOK_SYMBOL && p->current.value[0] == '<') {
      /* <stdio.h> tokenised as a single symbol by some lexers */
      const char *s = p->current.value;
      size_t len = strlen(s);
      if (s[len - 1] == '>') {
        /* strip < and > */
        strncpy(header_name, s + 1, len - 2);
        header_name[len - 2] = '\0';
      } else {
        strncpy(header_name, s + 1, sizeof(header_name) - 1);
      }
      system_include = true;
      p->current = lexer_next_token(p->lexer);
    } else {
      /* Fallback: collect tokens until ) building the header name */
      /* This handles <stdio.h> that got split across tokens */
      char buf[256] = {0};
      while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
        if (p->current.value) {
          strncat(buf, p->current.value, sizeof(buf) - strlen(buf) - 1);
        }
        p->current = lexer_next_token(p->lexer);
      }
      /* strip < > if present */
      if (buf[0] == '<') {
        size_t blen = strlen(buf);
        if (buf[blen - 1] == '>')
          buf[blen - 1] = '\0';
        snprintf(header_name, sizeof(header_name), "%s", buf + 1);
        system_include = true;
      } else {
        snprintf(header_name, sizeof(header_name), "%s", buf);
        system_include = false;
      }
    }

    /* Parse optional :unprefix PREFIX1 PREFIX2 ... */
    char *unprefix_strs[16] = {0};
    int unprefix_count = 0;
    if (p->current.type == TOK_KEYWORD &&
        strcmp(p->current.value, "unprefix") == 0) {
      p->current = lexer_next_token(p->lexer); /* consume :unprefix */
      while (p->current.type == TOK_SYMBOL && p->current.type != TOK_RPAREN &&
             p->current.type != TOK_EOF && unprefix_count < 16) {
        unprefix_strs[unprefix_count++] = strdup(p->current.value);
        p->current = lexer_next_token(p->lexer);
      }
    }
    if (p->current.type == TOK_RPAREN)
      p->current = lexer_next_token(p->lexer);
    /* Build (include "header_name" system_flag "pfx1" "pfx2" ...) */
    AST *result = ast_new_list();
    ast_list_append(result, ast_new_symbol("include"));
    ast_list_append(result, ast_new_string(header_name));
    ast_list_append(result,
                    ast_new_symbol(system_include ? "system" : "local"));
    for (int i = 0; i < unprefix_count; i++) {
      ast_list_append(result, ast_new_string(unprefix_strs[i]));
      free(unprefix_strs[i]);
    }
    ast_free(list);
    result->line = inc_line;
    result->column = inc_col;
    return result;
  }

  if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, "tests") == 0) {
    p->current = lexer_next_token(p->lexer);

    AST *node = ast_allocate();
    node->type = AST_TESTS;
    node->tests.assertions = NULL;
    node->tests.count = 0;

    /* Optional progress cookie:
     *   tests [1/5]
     *   tests [/]
     * For now this is metadata only. Parse it and ignore it.
     * Later the test runner can update it automatically. */
    if (p->current.type == TOK_LBRACKET) {
      int depth = 1;
      p->current = lexer_next_token(p->lexer);

      while (depth > 0 && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_LBRACKET) {
          depth++;
        } else if (p->current.type == TOK_RBRACKET) {
          depth--;
        }

        p->current = lexer_next_token(p->lexer);
      }

      if (depth != 0) {
        compiler_error_id(MON_DIAG_TEST_PROGRESS_COOKIE_CLOSE_MISSING,
                          p->current.line, p->current.column,
                          "Expected ']' to close tests progress cookie");
      }
    }

    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
      AST *assertion = parse_expr(p);
      node->tests.count++;
      node->tests.assertions =
          realloc(node->tests.assertions, sizeof(AST *) * node->tests.count);
      node->tests.assertions[node->tests.count - 1] = assertion;
    }

    if (p->current.type != TOK_RPAREN) {
      compiler_error_id(MON_DIAG_TEST_BLOCK_CLOSE_MISSING, p->current.line,
                        p->current.column, "Expected ')' to close tests block");
    }
    p->current = lexer_next_token(p->lexer);

    ast_free(list);
    node->line = start_line;
    node->column = start_column;
    return node;
  }

  // Normal list — but check for range after first element
  // (start..end) or (start,step..end) or (start..)
  {
    // peek: is first non-whitespace token a number/symbol followed by .. ?
    // We parse first element then check
    if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF) {
      /* empty list () */
    } else if (p->current.type == TOK_SYMBOL && p->current.value &&
               strcmp(p->current.value, ",") == 0) {
      /* Wisp emits tuple construction in prefix form: `(, first second)`.
       * Keep it equivalent to the source tuple `(first, second)` rather
       * than treating the comma as an ordinary function head. */
      p->current = lexer_next_token(p->lexer);
      AST *first = parse_expr(p);
      if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF)
        compiler_error_id(MON_DIAG_TUPLE_ELEMENT_REQUIRED, p->current.line,
                          p->current.column,
                          "Expected tuple element after ','");

      AST *second = parse_expr(p);
      if (p->current.type != TOK_RPAREN)
        compiler_error_id(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                          p->current.line, p->current.column, "Expected ')'");

      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      const char *tuple_target = NULL;
      int tuple_rule = reader_tuple_syntax_lookup("Product", 2, &tuple_target);
      if (tuple_rule < 0)
        compiler_error_id(MON_DIAG_AMBIGUOUS_READER_SYNTAX, start_line,
                          start_column,
                          "ambiguous tuple reader rules for Product");
      if (tuple_rule > 0 && tuple_target && strcmp(tuple_target, "pair") == 0) {
        ast_list_append(list, ast_new_symbol(tuple_target));
        ast_list_append(list, first);
        ast_list_append(list, second);
      } else {
        ast_list_append(list, first);
        ast_list_append(list, ast_new_symbol(","));
        ast_list_append(list, second);
      }
      list->line = start_line;
      list->column = start_column;
      list->end_column = end_col;
      return list;
    } else if (reader_paren_has_top_level_comma(p)) {
      AST *first = reader_parse_tuple_element(p);

      if (!reader_is_tuple_separator(p))
        compiler_error_id(MON_DIAG_TUPLE_SEPARATOR_REQUIRED, p->current.line,
                          p->current.column,
                          "Expected ',' in tuple expression");

      p->current = lexer_next_token(p->lexer);

      if (p->current.type == TOK_RPAREN) {
        const char *target = NULL;
        int tuple_rule = reader_tuple_syntax_lookup("Solo", 1, &target);
        if (tuple_rule < 0)
          compiler_error_id(
              MON_DIAG_AMBIGUOUS_READER_SYNTAX, p->current.line,
              p->current.column,
              "ambiguous tuple reader rules for Solo with arity 1");
        if (tuple_rule > 0 && target) {
          int end_col = p->current.column + 1;
          ast_list_append(list, ast_new_symbol(target));
          ast_list_append(list, first);
          p->current = lexer_next_token(p->lexer);
          list->line = start_line;
          list->column = start_column;
          list->end_column = end_col;
          return list;
        }
      }

      if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF)
        compiler_error_id(MON_DIAG_TUPLE_ELEMENT_REQUIRED, p->current.line,
                          p->current.column,
                          "Expected tuple element after ','");

      AST *second = reader_parse_tuple_element(p);

      /* The tuple lookahead also sees the comma in stepped range
       * syntax.  In `(start,step..end)`, parsing the second element
       * naturally consumes `step..end` as a range; fold that range
       * back into the stepped range whose start is `first`. */
      if (second->type == AST_RANGE && second->range.start &&
          second->range.end && !second->range.step &&
          p->current.type == TOK_RPAREN) {
        AST *step_range = second;
        AST *node = ast_new_range(first, step_range->range.start,
                                  step_range->range.end, false);
        step_range->range.start = NULL;
        step_range->range.end = NULL;
        ast_free(step_range);
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        ast_free(list);
        node->line = start_line;
        node->column = start_column;
        node->end_column = end_col;
        return node;
      }

      if (p->current.type == TOK_DOTDOT) {
        p->current = lexer_next_token(p->lexer);
        AST *end = NULL;
        if (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF)
          end = parse_expr(p);
        if (p->current.type != TOK_RPAREN)
          compiler_error_id(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                            p->current.line, p->current.column, "Expected ')'");
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        ast_free(list);
        AST *node = ast_new_range(first, second, end, false);
        node->line = start_line;
        node->column = start_column;
        node->end_column = end_col;
        return node;
      }

      ast_list_append(list, first);
      ast_list_append(list, ast_new_symbol(","));
      ast_list_append(list, second);

      while (reader_is_tuple_separator(p)) {
        p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF)
          compiler_error_id(MON_DIAG_TUPLE_ELEMENT_REQUIRED, p->current.line,
                            p->current.column,
                            "Expected tuple element after ','");
        ast_list_append(list, ast_new_symbol(","));
        ast_list_append(list, reader_parse_tuple_element(p));
      }

      if (p->current.type != TOK_RPAREN)
        compiler_error_id(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                          p->current.line, p->current.column, "Expected ')'");

      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      const char *tuple_target = NULL;
      int tuple_rule = reader_tuple_syntax_lookup(
          "Product", (list->list.count + 1) / 2, &tuple_target);
      if (tuple_rule < 0)
        compiler_error_id(MON_DIAG_AMBIGUOUS_READER_SYNTAX, start_line,
                          start_column,
                          "ambiguous tuple reader rules for Product");
      if (tuple_rule > 0 && tuple_target && strcmp(tuple_target, "pair") == 0 &&
          list->list.count > 0) {
        size_t element_count = (list->list.count + 1) / 2;
        AST *folded = list->list.items[(element_count - 1) * 2];
        for (size_t i = element_count - 1; i > 0; i--) {
          AST *pair_call = ast_new_list();
          ast_list_append(pair_call, ast_new_symbol(tuple_target));
          ast_list_append(pair_call, list->list.items[(i - 1) * 2]);
          ast_list_append(pair_call, folded);
          folded = pair_call;
        }
        for (size_t i = 0; i < list->list.count; i++)
          if (i % 2 == 1)
            ast_free(list->list.items[i]);
        free(list->list.items);
        free(list);
        folded->line = start_line;
        folded->column = start_column;
        folded->end_column = end_col;
        return folded;
      }
      list->line = start_line;
      list->column = start_column;
      list->end_column = end_col;
      return list;
    } else {
      AST *first = parse_expr(p);

      /* parse_expr owns the unwrapped `start..end` form and may already
       * have consumed the closing delimiter.  In a parenthesized range
       * this is the complete expression, not a one-element application
       * list (`((start..end))`). */
      if (first && first->type == AST_RANGE && p->current.type == TOK_RPAREN) {
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        ast_free(list);
        first->line = start_line;
        first->column = start_column;
        first->end_column = end_col;
        return first;
      }

      /* step syntax: (1,3..10) — comma between start and step */
      AST *step = NULL;
      /* comma is lexed as a symbol in your lexer */
      if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, ",") == 0) {
        p->current = lexer_next_token(p->lexer);
        step = parse_expr(p);
      }

      if (p->current.type == TOK_DOTDOT) {
        /* RANGE */
        p->current = lexer_next_token(p->lexer);
        AST *end = NULL;
        if (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF)
          end = parse_expr(p);
        if (p->current.type != TOK_RPAREN)
          compiler_error_id(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                            p->current.line, p->current.column, "Expected ')'");
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        ast_free(list);
        AST *node = ast_new_range(first, step, end, false);
        node->line = start_line;
        node->column = start_column;
        node->end_column = end_col;
        return node;
      }

      if (step) {
        ast_list_append(list, first);
        ast_list_append(list, ast_new_symbol(","));
        ast_list_append(list, step);

        while (p->current.type == TOK_SYMBOL &&
               strcmp(p->current.value, ",") == 0) {
          p->current = lexer_next_token(p->lexer);
          if (p->current.type == TOK_RPAREN || p->current.type == TOK_EOF)
            compiler_error_id(MON_DIAG_TUPLE_ELEMENT_REQUIRED, p->current.line,
                              p->current.column,
                              "Expected tuple element after ','");
          ast_list_append(list, ast_new_symbol(","));
          ast_list_append(list, parse_expr(p));
        }

        if (p->current.type != TOK_RPAREN)
          compiler_error_id(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                            p->current.line, p->current.column, "Expected ')'");

        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        list->line = start_line;
        list->column = start_column;
        list->end_column = end_col;
        return list;
      }

      /* Not a range — proceed as normal list with first already parsed */

      /* ── Automatic infix detection ─────────────────────────────────
       * (a f b) => (f a b)  when:
       *   - next token is a symbol (candidate infix op)
       *   - the token after that is NOT ')' or EOF (so f has a rhs)
       *   - first is NOT a known callable (already a prefix call head)
       *   - the head `first` does NOT expect a function at the next slot
       * Chains left-to-right: (a f b g c) => (g (f a b) c)          */
      if (!(first->type == AST_SYMBOL &&
            is_infix_operator_symbol(first->symbol)) &&
          reader_paren_has_top_level_infix(p))
        first = reader_parse_infix_operand(p, first);

      bool first_is_infix_operator =
          first->type == AST_SYMBOL && is_infix_operator_symbol(first->symbol);
      bool first_is_known_callable =
          first->type == AST_SYMBOL &&
          reader_is_known_callable_name(first->symbol);
      bool candidate_is_infix_operator =
          p->current.type == TOK_SYMBOL &&
          is_infix_operator_symbol(p->current.value);

      if (!first_is_infix_operator && !first_is_known_callable &&
          p->current.type == TOK_SYMBOL && p->current.value &&
          strcmp(p->current.value, "__index") != 0 &&
          candidate_is_infix_operator) {
        /* peek: is there a rhs after the candidate? */
        /* We need at least one more token that isn't ')' */
        /* Strategy: tentatively check using saved lexer state */
        Lexer saved_lex = *p->lexer;
        Token after = lexer_next_token(p->lexer);
        *p->lexer = saved_lex; /* restore — we only peeked */

        bool has_rhs = (after.type != TOK_RPAREN && after.type != TOK_EOF);
        free(after.value);

        /* Check whether `first`'s head wants a func at slot 0 */
        bool head_wants_func = false;
        if (g_param_kind_is_func) {
          const char *head_name = NULL;
          int slot = 0;
          if (first->type == AST_SYMBOL) {
            head_name = first->symbol;
            slot = 0;
          } else if (first->type == AST_LIST && first->list.count >= 1 &&
                     first->list.items[0]->type == AST_SYMBOL) {
            head_name = first->list.items[0]->symbol;
            slot = (int)first->list.count - 1;
          }
          if (head_name)
            head_wants_func = g_param_kind_is_func(head_name, slot);
        }

        if (has_rhs && !head_wants_func) {
          Lexer infix_saved_lexer = *p->lexer;
          Token infix_saved_current = p->current;
          bool infix_failed = false;

          /* Infix rewrite with proper operator precedence */
          int op_cap = 4;
          int op_count = 0;
          AST **operands = malloc(sizeof(AST *) * op_cap);
          char **operators = malloc(sizeof(char *) * op_cap);
          int *op_lines = malloc(sizeof(int) * op_cap);
          int *op_cols = malloc(sizeof(int) * op_cap);

          operands[0] = first;
          int num_operands = 1;

          while (p->current.type == TOK_SYMBOL && p->current.value) {
            bool chain_is_infix_operator =
                is_infix_operator_symbol(p->current.value);
            if (!chain_is_infix_operator)
              break;

            /* peek again to confirm rhs exists */
            Lexer sl2 = *p->lexer;
            Token after2 = lexer_next_token(p->lexer);
            *p->lexer = sl2;
            bool has_rhs2 =
                (after2.type != TOK_RPAREN && after2.type != TOK_EOF);
            free(after2.value);
            if (!has_rhs2)
              break;

            /* check the current acc head's next slot (for left-most only) */
            bool wants_func = false;
            if (g_param_kind_is_func) {
              const char *hname = NULL;
              int sl = 0;
              if (operands[num_operands - 1]->type == AST_LIST &&
                  operands[num_operands - 1]->list.count >= 1 &&
                  operands[num_operands - 1]->list.items[0]->type ==
                      AST_SYMBOL) {
                hname = operands[num_operands - 1]->list.items[0]->symbol;
                sl = (int)operands[num_operands - 1]->list.count - 1;
              } else if (operands[num_operands - 1]->type == AST_SYMBOL) {
                hname = operands[num_operands - 1]->symbol;
                sl = 0;
              }
              if (hname)
                wants_func = g_param_kind_is_func(hname, sl);
            }
            if (wants_func)
              break;

            if (num_operands >= op_cap) {
              op_cap *= 2;
              operands = realloc(operands, sizeof(AST *) * op_cap);
              operators = realloc(operators, sizeof(char *) * op_cap);
              op_lines = realloc(op_lines, sizeof(int) * op_cap);
              op_cols = realloc(op_cols, sizeof(int) * op_cap);
            }

            op_lines[op_count] = p->current.line;
            op_cols[op_count] = p->current.column;
            operators[op_count++] =
                my_strdup(reader_normalize_infix_operator(p->current.value));
            p->current = lexer_next_token(p->lexer);

            AST *operand_head = parse_expr(p);
            operands[num_operands++] =
                reader_parse_infix_operand(p, operand_head);

            if (p->current.type == TOK_RPAREN)
              break;
            if (!(p->current.type == TOK_SYMBOL && p->current.value)) {
              infix_failed = true;
              break;
            }
          }

          if (infix_failed) {
            for (int i = 1; i < num_operands; i++)
              ast_free(operands[i]);
            for (int i = 0; i < op_count; i++)
              free(operators[i]);
            free(operands);
            free(operators);
            free(op_lines);
            free(op_cols);
            *p->lexer = infix_saved_lexer;
            p->current = infix_saved_current;
          } else {
            /* Reduce operands according to precedence */
            while (op_count > 0) {
              int max_prec = -1;
              int best_idx = -1;
              for (int i = 0; i < op_count; i++) {
                int prec = wisp_syntax_operator_precedence(operators[i]);
                if (prec < 0)
                  prec = 6;

                if (prec > max_prec ||
                    (prec == max_prec && strcmp(operators[i], "$") == 0)) {
                  max_prec = prec;
                  best_idx = i;
                }
              }

              AST *fn_sym = ast_new_symbol(operators[best_idx]);
              fn_sym->line = op_lines[best_idx];
              fn_sym->column = op_cols[best_idx];

              AST *call = ast_new_list();
              call->line = op_lines[best_idx];
              call->column = op_cols[best_idx];
              ast_list_append(call, fn_sym);
              ast_list_append(call, operands[best_idx]);
              ast_list_append(call, operands[best_idx + 1]);

              free(operators[best_idx]);

              operands[best_idx] = call;
              for (int i = best_idx + 1; i < num_operands - 1; i++)
                operands[i] = operands[i + 1];
              for (int i = best_idx; i < op_count - 1; i++) {
                operators[i] = operators[i + 1];
                op_lines[i] = op_lines[i + 1];
                op_cols[i] = op_cols[i + 1];
              }
              num_operands--;
              op_count--;
            }

            AST *acc = operands[0];
            free(operands);
            free(operators);
            free(op_lines);
            free(op_cols);

            if (p->current.type != TOK_RPAREN)
              compiler_error_id(
                  MON_DIAG_INFIX_EXPRESSION_CLOSE_MISSING, p->current.line,
                  p->current.column,
                  "Expected ')' after infix expression, found '%s'",
                  p->current.value ? p->current.value : "<token>");
            int end_col = p->current.column + 1;
            p->current = lexer_next_token(p->lexer);
            /* list was never appended to — safe to free the empty shell */
            free(list->list.items);
            ast_free_shell(list);
            acc->line = start_line;
            acc->column = start_column;
            acc->end_column = end_col;
            return acc;
          }
        }
      }

      /* A single parenthesized literal is grouping, not a call:
       * (-1.0) must remain a numeric value inside infix expressions. */
      if (g_quote_depth == 0 && p->current.type == TOK_RPAREN &&
          (first->type == AST_NUMBER || first->type == AST_CHAR ||
           first->type == AST_KEYWORD)) {
        int end_col = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        free(list->list.items);
        ast_free_shell(list);
        first->line = start_line;
        first->column = start_column;
        first->end_column = end_col;
        return first;
      }

      /* Guard: literals cannot appear in function position
       * unless we are inside a quoted form or were rewritten as infix.
       * Ratios are intentionally excluded — (1/4 x) is valid sugar for scaling.
       */
      if (g_quote_depth == 0 &&
          (first->type == AST_NUMBER || first->type == AST_CHAR ||
           first->type == AST_KEYWORD)) {
        const char *kind = first->type == AST_NUMBER ? "number"
                           : first->type == AST_CHAR ? "character"
                                                     : "keyword";
        const char *lit = first->literal_str           ? first->literal_str
                          : first->type == AST_KEYWORD ? first->keyword
                                                       : "?";
        compiler_error_id(
            MON_DIAG_LITERAL_NOT_CALLABLE, first->line, first->column,
            "'%s' is a %s literal and cannot be called as a function", lit,
            kind);
      }

      ast_list_append(list, first);
      if (step) {
        compiler_error_id(
            MON_DIAG_STEPPED_RANGE_COMMA_INVALID, p->current.line,
            p->current.column,
            "Unexpected ',' in list — did you mean a range (start,step..end)?");
      }
    }

    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF) {
      AST *item = parse_expr(p);
      if (!item) {
        ast_free(list);
        return NULL;
      }
      ast_list_append(list, item);
    }
    if (p->current.type != TOK_RPAREN)
      compiler_error_id(MON_DIAG_PARENTHESIZED_EXPRESSION_CLOSE_MISSING,
                        p->current.line, p->current.column, "Expected ')'");
    int end_column = p->current.column + 1;
    p->current = lexer_next_token(p->lexer);

    /* Keyword constructor desugaring: (Ctor :field1 v1 :field2 v2 ...)
     * Reorder keyword arguments into positional order using the layout
     * field registry.  Works for any registered layout type.
     * (Point :y 3 :x 4) -> (Point 4 3)  given layout Point [x] [y]   */
    if (list->list.count >= 3 && list->list.items[0]->type == AST_SYMBOL) {
      const char *ctor_name = list->list.items[0]->symbol;
      /* Check if arg[1] is a keyword — if so, this is keyword-style */
      bool has_keywords = (list->list.items[1]->type == AST_KEYWORD);
      if (has_keywords) {
        /* Count fields for this layout */
        int nfields = 0;
        while (layout_get_field_name(ctor_name, nfields) != NULL)
          nfields++;
        if (nfields > 0) {
          /* Build positional array, initialized to NULL */
          AST **positional = calloc(nfields, sizeof(AST *));
          /* Walk keyword/value pairs: items[1]=:k items[2]=v ... */
          size_t i = 1;
          while (i + 1 < list->list.count) {
            AST *kw = list->list.items[i];
            AST *val = list->list.items[i + 1];
            if (kw->type != AST_KEYWORD) {
              reader_error_at_id(
                  MON_DIAG_MIXED_KEYWORD_CONSTRUCTOR_ARGUMENTS, kw->line,
                  kw->column,
                  kw->end_column > kw->column ? kw->end_column : kw->column + 1,
                  "Expected keyword in keyword constructor call "
                  "'%s' — use (:field value) pairs or positional args, "
                  "not a mix",
                  ctor_name);
            }
            /* Find field index */
            int found = -1;
            for (int fi = 0; fi < nfields; fi++) {
              if (strcmp(layout_get_field_name(ctor_name, fi), kw->keyword) ==
                  0) {
                found = fi;
                break;
              }
            }
            if (found < 0) {
              reader_error_at_id(MON_DIAG_UNKNOWN_KEYWORD_CONSTRUCTOR_FIELD,
                                 kw->line, kw->column,
                                 kw->end_column > kw->column ? kw->end_column
                                                             : kw->column + 1,
                                 "Unknown field ':%s' in keyword constructor "
                                 "call for layout '%s'",
                                 kw->keyword, ctor_name);
            }
            if (positional[found] != NULL) {
              reader_error_at_id(MON_DIAG_DUPLICATE_KEYWORD_CONSTRUCTOR_FIELD,
                                 kw->line, kw->column,
                                 kw->end_column > kw->column ? kw->end_column
                                                             : kw->column + 1,
                                 "Duplicate field ':%s' in keyword constructor "
                                 "call for layout '%s'",
                                 kw->keyword, ctor_name);
            }
            positional[found] = val;
            /* free the keyword AST node — no longer needed */
            ast_free(kw);
            list->list.items[i] = NULL;
            list->list.items[i + 1] = NULL;
            i += 2;
          }
          /* Check all fields were supplied */
          for (int fi = 0; fi < nfields; fi++) {
            if (positional[fi] == NULL) {
              reader_error_at_id(
                  MON_DIAG_MISSING_KEYWORD_CONSTRUCTOR_FIELD, list->line,
                  list->column,
                  list->end_column > list->column ? list->end_column
                                                  : list->column + 1,
                  "Missing field ':%s' in keyword constructor "
                  "call for layout '%s'",
                  layout_get_field_name(ctor_name, fi), ctor_name);
            }
          }
          /* Rebuild list: head + positional values in order */
          AST *reordered = ast_new_list();
          reordered->line = list->line;
          reordered->column = list->column;
          reordered->end_column = end_column;
          ast_list_append(reordered, list->list.items[0]);
          list->list.items[0] = NULL;
          for (int fi = 0; fi < nfields; fi++)
            ast_list_append(reordered, positional[fi]);
          free(positional);
          /* free the old list shell (items already stolen/freed) */
          free(list->list.items);
          ast_free_shell(list);
          list = reordered;
        }
      }
    }

    if (list->list.count == 1 && list->list.items[0]->type == AST_LIST &&
        list->list.items[0]->list.count > 0 &&
        list->list.items[0]->list.items[0]->type == AST_SYMBOL &&
        list->list.items[0]->list.items[0]->literal_str &&
        (strcmp(list->list.items[0]->list.items[0]->literal_str, "<-") == 0 ||
         strcmp(list->list.items[0]->list.items[0]->literal_str,
                "<postfix-dot-method>") == 0)) {

      AST *inner = list->list.items[0];
      free(list->list.items);
      ast_free_shell(list);

      inner->line = start_line;
      inner->column = start_column;
      inner->end_column = end_column;
      return inner;
    }

    /* Wisp's ordinary call/arity parser may emit an alias spelling as a
     * call head. Resolve that head here, beside compact-prefix expansion, so
     * the declared target—not a Wisp-specific rewrite—owns the call. */
    if (list->list.count > 1 && list->list.items[0]->type == AST_SYMBOL &&
        list->list.items[0]->symbol &&
        !is_infix_operator_symbol(list->list.items[0]->symbol)) {
      AST *head = list->list.items[0];
      const char *target = NULL;
      size_t prefix_length = 0;
      if (reader_prefix_syntax_lookup("Wisp", head->symbol, &target,
                                      &prefix_length) == 1 &&
          strlen(head->symbol) == prefix_length && target &&
          strcmp(head->symbol, target) != 0) {
        AST *rewritten_head = ast_new_symbol(target);
        rewritten_head->line = head->line;
        rewritten_head->column = head->column;
        rewritten_head->end_column = head->end_column;
        ast_free(head);
        list->list.items[0] = rewritten_head;
      }
    }

    list->line = start_line;
    list->column = start_column;
    list->end_column = end_column;

    /*
     * A parenthesized sequence of multiple parenthesized expressions
     * constructs an evaluated list. A singleton is grouping, so redundant
     * parentheses around one expression do not change its value. Quotation
     * suppresses this rewrite, preserving code data.
     */
    bool nested_form_list = g_quote_depth == 0 && list->list.count > 1;
    for (size_t i = 0; nested_form_list && i < list->list.count; i++) {
      if (!list->list.items[i] || list->list.items[i]->type != AST_LIST)
        nested_form_list = false;
    }
    if (nested_form_list) {
      AST *evaluated = ast_new_list();
      evaluated->line = start_line;
      evaluated->column = start_column;
      evaluated->end_column = end_column;

      AST *head = ast_new_symbol("list");
      head->line = start_line;
      head->column = start_column;
      head->end_column = start_column + 1;
      ast_list_append(evaluated, head);
      for (size_t i = 0; i < list->list.count; i++)
        ast_list_append(evaluated, list->list.items[i]);

      free(list->list.items);
      list->list.items = NULL;
      ast_free_shell(list);
      return evaluated;
    }

    return list;
  }
}

/* Helper: parse a size suffix (kb/mb/gb/tb) from a token string.
 * Returns byte count, or 0 if not a size literal.
 * elem_type_out receives the optional type token that follows (may be NULL). */
static unsigned long long parse_size_suffix(const char *s) {
  if (!s || s[0] < '0' || s[0] > '9')
    return 0;
  char *endptr;
  unsigned long long num = strtoull(s, &endptr, 10);
  if (endptr == s || num == 0)
    return 0;
  if ((endptr[0] == 'k' || endptr[0] == 'K') &&
      (endptr[1] == 'b' || endptr[1] == 'B') && endptr[2] == '\0')
    return num * 1024ULL;
  if ((endptr[0] == 'm' || endptr[0] == 'M') &&
      (endptr[1] == 'b' || endptr[1] == 'B') && endptr[2] == '\0')
    return num * 1024ULL * 1024;
  if ((endptr[0] == 'g' || endptr[0] == 'G') &&
      (endptr[1] == 'b' || endptr[1] == 'B') && endptr[2] == '\0')
    return num * 1024ULL * 1024 * 1024;
  if ((endptr[0] == 't' || endptr[0] == 'T') &&
      (endptr[1] == 'b' || endptr[1] == 'B') && endptr[2] == '\0')
    return num * 1024ULL * 1024 * 1024 * 1024;
  return 0;
}

static unsigned long long elem_type_size(const char *t) {
  if (!t)
    return 1;
  if (strcmp(t, "I8") == 0 || strcmp(t, "U8") == 0)
    return 1;
  if (strcmp(t, "I16") == 0 || strcmp(t, "U16") == 0)
    return 2;
  if (strcmp(t, "I32") == 0 || strcmp(t, "U32") == 0 || strcmp(t, "F32") == 0)
    return 4;
  if (strcmp(t, "I64") == 0 || strcmp(t, "U64") == 0 || strcmp(t, "F64") == 0 ||
      strcmp(t, "Float") == 0)
    return 8;
  if (strcmp(t, "I128") == 0 || strcmp(t, "U128") == 0)
    return 16;
  return 0;
}

static bool matrix_array_same_shape(const AST *left, const AST *right) {
  if (!left || !right)
    return false;
  bool left_array = left->type == AST_ARRAY;
  bool right_array = right->type == AST_ARRAY;
  if (left_array != right_array)
    return false;
  if (!left_array)
    return true;
  if (left->array.element_count != right->array.element_count)
    return false;
  for (size_t i = 0; i < left->array.element_count; i++) {
    const AST *a = left->array.elements[i];
    const AST *b = right->array.elements[i];
    bool a_array = a && a->type == AST_ARRAY;
    bool b_array = b && b->type == AST_ARRAY;
    if (a_array != b_array || (a_array && !matrix_array_same_shape(a, b)))
      return false;
  }
  return true;
}

static void matrix_mark_tree(AST *array) {
  if (!array || array->type != AST_ARRAY)
    return;
  array->array.is_matrix = true;
  for (size_t i = 0; i < array->array.element_count; i++)
    matrix_mark_tree(array->array.elements[i]);
}

static AST *matrix_group_take(AST **items, size_t count, int line, int column,
                              int end_column) {
  AST *group = ast_new_array();
  group->array.is_matrix = true;
  group->line = line;
  group->column = column;
  group->end_column = end_column;
  for (size_t i = 0; i < count; i++)
    ast_array_append(group, items[i]);
  return group;
}

static size_t matrix_line_end(AST *list, size_t start, size_t count) {
  size_t end = start + 1;
  while (end < count &&
         list->list.items[end]->line == list->list.items[start]->line &&
         list->list.items[end]->column >= list->list.items[end - 1]->end_column)
    end++;
  return end;
}

static size_t matrix_cell_group_end(AST *list, size_t start, size_t row_end) {
  size_t end = start + 1;
  while (end < row_end) {
    AST *previous = list->list.items[end - 1];
    AST *item = list->list.items[end];
    if (item->line != previous->line || item->column < previous->end_column ||
        item->column - previous->end_column > 1)
      break;
    end++;
  }
  return end;
}

static bool matrix_rows_share_grouping(AST *list, size_t count) {
  size_t first_end = matrix_line_end(list, 0, count);
  for (size_t row_start = first_end; row_start < count;) {
    size_t row_end = matrix_line_end(list, row_start, count);
    size_t first = 0;
    size_t current = row_start;
    while (first < first_end && current < row_end) {
      size_t first_group_end = matrix_cell_group_end(list, first, first_end);
      size_t current_group_end = matrix_cell_group_end(list, current, row_end);
      if (first_group_end - first != current_group_end - current)
        return false;
      first = first_group_end;
      current = current_group_end;
    }
    if (first != first_end || current != row_end)
      return false;
    row_start = row_end;
  }
  return true;
}

static bool matrix_operator_matches(const AST *item, const char *const *ops,
                                    size_t op_count) {
  if (!item || item->type != AST_SYMBOL || !item->symbol)
    return false;
  for (size_t i = 0; i < op_count; i++)
    if (strcmp(item->symbol, ops[i]) == 0)
      return true;
  return false;
}

static bool matrix_collapse_infix(AST *row) {
  bool collapsed = false;
  static const char *const high_precedence[] = {"*", "/", "%"};
  static const char *const low_precedence[] = {"+", "-"};
  const char *const *precedence[] = {high_precedence, low_precedence};
  const size_t precedence_counts[] = {
      sizeof(high_precedence) / sizeof(high_precedence[0]),
      sizeof(low_precedence) / sizeof(low_precedence[0])};

  for (size_t pass = 0; pass < 2; pass++) {
    size_t i = 1;
    while (i + 1 < row->array.element_count) {
      AST *op = row->array.elements[i];
      if (!matrix_operator_matches(op, precedence[pass],
                                   precedence_counts[pass])) {
        i++;
        continue;
      }

      AST *call = ast_new_list();
      ast_list_append(call, ast_new_symbol(op->symbol));
      ast_list_append(call, row->array.elements[i - 1]);
      ast_list_append(call, row->array.elements[i + 1]);
      call->line = row->array.elements[i - 1]->line;
      call->column = row->array.elements[i - 1]->column;
      call->end_column = row->array.elements[i + 1]->end_column;
      row->array.elements[i - 1] = call;
      ast_free(row->array.elements[i]);
      memmove(&row->array.elements[i], &row->array.elements[i + 2],
              (row->array.element_count - i - 2) *
                  sizeof(*row->array.elements));
      row->array.element_count -= 2;
      collapsed = true;
      i = i > 1 ? i - 1 : 1;
    }
  }
  return collapsed;
}

/*
 * In matrix literals, one space separates cells, repeated horizontal spaces
 * separate cell groups, a line break separates rows, and a blank line
 * separates planes. Ordinary one-line bracket arrays keep their existing
 * flat AST_ARRAY representation.
 */
static AST *parse_matrix_grouping(AST *list, int start_line, int start_column,
                                  int end_column, bool has_comma_separator) {
  size_t count = list->list.count;
  if (count < 2)
    return NULL;

  bool has_line_break = false;
  bool has_blank_line = false;
  bool has_group_gap = false;
  bool all_rows = true;
  for (size_t i = 0; i < count; i++) {
    AST *item = list->list.items[i];
    if (!item || item->type != AST_ARRAY)
      all_rows = false;
    if (i == 0)
      continue;
    AST *previous = list->list.items[i - 1];
    if (!previous)
      continue;
    if (item->line > previous->line ||
        (item->line == previous->line && item->column < previous->end_column)) {
      has_line_break = true;
      if (item->line - previous->line > 1)
        has_blank_line = true;
    } else if (item->line == previous->line &&
               item->column - previous->end_column > 1) {
      has_group_gap = true;
    }
  }

  if (all_rows) {
    AST *root = ast_new_array();
    root->array.is_matrix = true;
    root->line = start_line;
    root->column = start_column;
    root->end_column = end_column;
    for (size_t i = 0; i < count; i++) {
      AST *row = list->list.items[i];
      if (matrix_collapse_infix(row) && row->array.element_count == 1) {
        AST *expression = row->array.elements[0];
        row->array.elements[0] = NULL;
        ast_free(row);
        row = expression;
      }
      matrix_mark_tree(row);
      ast_array_append(root, row);
      list->list.items[i] = NULL;
    }
    if (!g_allow_bounded_ragged_matrix && root->array.element_count > 1 &&
        !matrix_array_same_shape(root->array.elements[0],
                                 root->array.elements[1])) {
      READER_ERROR_ID(MON_DIAG_MATRIX_LITERAL_SHAPE_MISMATCH, start_line,
                      start_column,
                      "matrix literal rows must have the same shape");
    }
    return root;
  }

  if (has_comma_separator)
    return NULL;

  if (!has_line_break && !has_group_gap)
    return NULL;

  bool scalar_cells = true;
  for (size_t i = 0; i < count; i++)
    if (!list->list.items[i] || list->list.items[i]->type == AST_ARRAY)
      scalar_cells = false;
  bool preserve_groups =
      has_group_gap && !(has_line_break && scalar_cells &&
                         !matrix_rows_share_grouping(list, count));

  AST *rows = ast_new_array();
  rows->array.is_matrix = true;
  rows->line = start_line;
  rows->column = start_column;
  rows->end_column = end_column;

  size_t row_start = 0;
  while (row_start < count) {
    size_t row_end = matrix_line_end(list, row_start, count);

    bool row_has_groups = false;
    for (size_t i = row_start + 1; i < row_end; i++) {
      AST *previous = list->list.items[i - 1];
      AST *item = list->list.items[i];
      if (preserve_groups && item->line == previous->line &&
          item->column - previous->end_column > 1) {
        row_has_groups = true;
        break;
      }
    }

    AST *row = ast_new_array();
    row->array.is_matrix = true;
    row->line = list->list.items[row_start]->line;
    row->column = list->list.items[row_start]->column;
    row->end_column = list->list.items[row_end - 1]->end_column;
    size_t group_start = row_start;
    while (group_start < row_end) {
      size_t group_end = preserve_groups
                             ? matrix_cell_group_end(list, group_start, row_end)
                             : group_start + 1;
      if (!preserve_groups)
        while (group_end < row_end)
          group_end++;
      if (row_has_groups) {
        AST *group = matrix_group_take(
            &list->list.items[group_start], group_end - group_start,
            list->list.items[group_start]->line,
            list->list.items[group_start]->column,
            list->list.items[group_end - 1]->end_column);
        if (matrix_collapse_infix(group) && group->array.element_count == 1) {
          AST *expression = group->array.elements[0];
          group->array.elements[0] = NULL;
          ast_free(group);
          group = expression;
        }
        ast_array_append(row, group);
        for (size_t i = group_start; i < group_end; i++)
          list->list.items[i] = NULL;
      } else {
        for (size_t i = group_start; i < group_end; i++) {
          ast_array_append(row, list->list.items[i]);
          list->list.items[i] = NULL;
        }
      }
      group_start = group_end;
    }
    if (!preserve_groups)
      (void)matrix_collapse_infix(row);
    ast_array_append(rows, row);
    row_start = row_end;
  }

  AST *root = rows;
  if (has_blank_line) {
    root = ast_new_array();
    root->array.is_matrix = true;
    root->line = start_line;
    root->column = start_column;
    root->end_column = end_column;
    size_t plane_start = 0;
    while (plane_start < rows->array.element_count) {
      size_t plane_end = plane_start + 1;
      while (plane_end < rows->array.element_count) {
        AST *previous = rows->array.elements[plane_end - 1];
        AST *next = rows->array.elements[plane_end];
        if (next->line - previous->line > 1)
          break;
        plane_end++;
      }
      AST *plane = ast_new_array();
      plane->array.is_matrix = true;
      plane->line = rows->array.elements[plane_start]->line;
      plane->column = rows->array.elements[plane_start]->column;
      plane->end_column = rows->array.elements[plane_end - 1]->end_column;
      for (size_t i = plane_start; i < plane_end; i++) {
        ast_array_append(plane, rows->array.elements[i]);
        rows->array.elements[i] = NULL;
      }
      ast_array_append(root, plane);
      plane_start = plane_end;
    }
    ast_free(rows);
  } else if (!has_line_break && rows->array.element_count == 1) {
    root = rows->array.elements[0];
    rows->array.elements[0] = NULL;
    ast_free(rows);
  }

  for (size_t i = 0;
       !g_allow_bounded_ragged_matrix && i < root->array.element_count; i++) {
    if (!matrix_array_same_shape(root->array.elements[0],
                                 root->array.elements[i])) {
      READER_ERROR_ID(MON_DIAG_MATRIX_LITERAL_SHAPE_MISMATCH, start_line,
                      start_column,
                      has_group_gap || has_blank_line
                          ? "matrix literal groups must have the same shape"
                          : "matrix literal rows must have the same shape");
    }
  }
  return root;
}

static void group_bracket_constructors(AST *list) {
  if (!list || list->type != AST_LIST || g_quote_depth > 0)
    return;

  for (size_t i = 0; i < list->list.count;) {
    AST *head = list->list.items[i];
    if (!head || head->type != AST_SYMBOL || !head->symbol) {
      i++;
      continue;
    }
    unsigned char initial = (unsigned char)head->symbol[0];
    if (!((initial >= 'A' && initial <= 'Z') || initial >= 0x80)) {
      i++;
      continue;
    }

    int arity = wisp_get_active_arity(head->symbol);
    if (arity <= 0) {
      i++;
      continue;
    }

    size_t end = i + 1;
    bool complete = true;
    while (end - i - 1 < (size_t)arity) {
      if (end >= list->list.count) {
        complete = false;
        break;
      }
      AST *argument = list->list.items[end];
      if (!argument || (argument->type == AST_SYMBOL && argument->symbol &&
                        strcmp(argument->symbol, ",") == 0)) {
        complete = false;
        break;
      }
      if (argument->line > head->line) {
        if (argument->type != AST_LIST && argument->type != AST_ARRAY) {
          complete = false;
          break;
        }
      }
      end++;
    }
    if (!complete) {
      i++;
      continue;
    }

    AST *call = ast_new_list();
    call->line = head->line;
    call->column = head->column;
    call->end_column = list->list.items[end - 1]->end_column;
    for (size_t item = i; item < end; item++) {
      ast_list_append(call, list->list.items[item]);
      list->list.items[item] = NULL;
    }
    list->list.items[i] = call;
    size_t removed = end - i - 1;
    memmove(&list->list.items[i + 1], &list->list.items[end],
            (list->list.count - end) * sizeof(*list->list.items));
    list->list.count -= removed;
    i++;
  }
}

static AST *parse_bracket_list(Parser *p, bool force_vector_literal) {
  int start_line = p->current.line;
  int start_column = p->current.column;

  AST *list = ast_new_list();
  bool has_comma_separator = false;
  p->current = lexer_next_token(p->lexer);

  /* Size-literal sugar: [16kb] -> [16384 U8], [16kb I32] -> [4096 I32]
   * Detected when the first token is a symbol matching NNNkb/mb/gb/tb.  */
  if (p->current.type == TOK_SYMBOL && p->current.value) {
    unsigned long long byte_count = parse_size_suffix(p->current.value);
    if (byte_count > 0) {
      p->current = lexer_next_token(p->lexer); /* consume size token */
      const char *type_name = "U8";
      unsigned long long esz = 1;
      if (p->current.type == TOK_SYMBOL && p->current.value &&
          elem_type_size(p->current.value) > 0) {
        esz = elem_type_size(p->current.value);
        type_name = p->current.value;
        p->current = lexer_next_token(p->lexer); /* consume type */
      }
      if (p->current.type != TOK_RBRACKET)
        compiler_error_id(MON_DIAG_ARRAY_LITERAL_CLOSE_MISSING, p->current.line,
                          p->current.column, "Expected ']' after size literal");
      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer); /* consume ']' */
      if (byte_count % esz != 0)
        compiler_error_id(
            MON_DIAG_BUFFER_SIZE_ELEMENT_SIZE_MISMATCH, start_line,
            start_column,
            "buffer size %llu bytes not divisible by element size %llu",
            byte_count, esz);
      unsigned long long count = byte_count / esz;
      /* Build [count :: Type] list so codegen sees a typed array annotation */
      char count_buf[32];
      snprintf(count_buf, sizeof(count_buf), "%llu", count);
      AST *count_ast = ast_new_number((double)count, count_buf);
      count_ast->has_raw_int = true;
      count_ast->raw_int = count;
      count_ast->line = start_line;
      count_ast->column = start_column;
      AST *result = ast_new_list();
      ast_list_append(result, count_ast);
      ast_list_append(result, ast_new_symbol("::"));
      ast_list_append(result, ast_new_symbol(type_name));
      result->line = start_line;
      result->column = start_column;
      result->end_column = end_col;
      free(list->list.items);
      ast_free_shell(list);
      return result;
    }
  }

  /* Range detection: [start..end] or [start,step..end] */
  if (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_DOTDOT) {
      p->current = lexer_next_token(p->lexer);
      AST *end = NULL;
      if (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF)
        end = parse_expr(p);
      if (p->current.type != TOK_RBRACKET)
        compiler_error_id(MON_DIAG_ARRAY_LITERAL_CLOSE_MISSING, p->current.line,
                          p->current.column, "Expected ']'");
      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      ast_free(list);
      AST *node = ast_new_range(NULL, NULL, end, true);
      node->line = start_line;
      node->column = start_column;
      node->end_column = end_col;
      return node;
    }

    AST *first = parse_expr(p);

    /* parse_expr also recognizes an unwrapped range.  Inside brackets,
     * preserve the bracket contract instead of constructing a one-element
     * array whose sole element is a lazy range value. */
    if (first && first->type == AST_RANGE && p->current.type == TOK_RBRACKET) {
      first->range.is_array = true;
      first->end_column = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      ast_free(list);
      return first;
    }

    AST *step = NULL;
    if (p->current.type == TOK_SYMBOL && strcmp(p->current.value, ",") == 0) {
      has_comma_separator = true;
      p->current = lexer_next_token(p->lexer);
      step = parse_expr(p);

      /* parse_expr recognizes an unwrapped range, so in [start,step..end]
       * it may consume the ``step..end`` tail as AST_RANGE before the
       * bracket parser gets to its own DOTDOT branch.  Recover the two
       * components here and construct the array range below. */
      if (step && step->type == AST_RANGE && step->range.start &&
          step->range.end && p->current.type == TOK_RBRACKET) {
        AST *range_step = step->range.start;
        AST *range_end = step->range.end;
        step->range.start = NULL;
        step->range.end = NULL;
        ast_free_shell(step);
        ast_free(list);
        AST *node = ast_new_range(first, range_step, range_end, true);
        node->line = start_line;
        node->column = start_column;
        node->end_column = p->current.column + 1;
        p->current = lexer_next_token(p->lexer);
        return node;
      }
    }

    if (p->current.type == TOK_DOTDOT) {
      p->current = lexer_next_token(p->lexer);
      AST *end = NULL;
      if (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF)
        end = parse_expr(p);
      if (!end) {
        ast_free(first);
        ast_free(step);
        ast_free(list);
        READER_ERROR_ID(
            MON_DIAG_UNBOUNDED_ARRAY_RANGE, p->current.line, p->current.column,
            "Can't do infinite arrays. Are you trying to blow up the stack?");
        return NULL;
      }
      if (p->current.type != TOK_RBRACKET)
        compiler_error_id(MON_DIAG_ARRAY_LITERAL_CLOSE_MISSING, p->current.line,
                          p->current.column, "Expected ']'");
      int end_col = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      ast_free(list);
      AST *node = ast_new_range(first, step, end, true);
      node->line = start_line;
      node->column = start_column;
      node->end_column = end_col;
      return node;
    }

    /* Not a range — the comma separates ordinary array elements. */
    ast_list_append(list, first);
    if (step)
      ast_list_append(list, step);
  }

  while (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF) {
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, ",") == 0) {
      has_comma_separator = true;
      p->current = lexer_next_token(p->lexer);
      continue;
    }
    ast_list_append(list, parse_expr(p));
  }
  if (p->current.type != TOK_RBRACKET) {
    compiler_error_id(MON_DIAG_ARRAY_LITERAL_CLOSE_MISSING, p->current.line,
                      p->current.column, "Expected ']'");
  }
  int end_column = p->current.column + 1;
  p->current = lexer_next_token(p->lexer);

  bool has_double_colon = false;
  for (size_t i = 0; i < list->list.count; i++) {
    if (list->list.items[i]->type == AST_SYMBOL &&
        (strcmp(list->list.items[i]->symbol, "::") == 0 ||
         strcmp(list->list.items[i]->symbol, "->") == 0)) {
      has_double_colon = true;
      break;
    }
  }
  if (has_double_colon) {
    list->line = start_line;
    list->column = start_column;
    list->end_column = end_column;
    return list;
  }

  group_bracket_constructors(list);

  ssize_t pipe_index = -1;
  for (size_t i = 0; i < list->list.count; i++) {
    AST *item = list->list.items[i];
    if (item->type == AST_SYMBOL && item->symbol &&
        strcmp(item->symbol, "|") == 0) {
      pipe_index = (ssize_t)i;
      break;
    }
  }
  if (pipe_index >= 0) {
    if (pipe_index == 0 || (size_t)pipe_index + 1 >= list->list.count) {
      compiler_error_id(
          MON_DIAG_LIST_CONS_SHAPE_INVALID, start_line, start_column,
          "[E-READER-LIST-CONS] list-cons syntax must be [head | tail]");
    }

    AST *result = NULL;
    if ((size_t)pipe_index + 2 == list->list.count) {
      result = list->list.items[pipe_index + 1];
    } else {
      result = ast_new_list();
      for (size_t i = (size_t)pipe_index + 1; i < list->list.count; i++)
        ast_list_append(result, list->list.items[i]);
      result->line = start_line;
      result->column = start_column;
      result->end_column = end_column;
    }
    for (ssize_t i = pipe_index - 1; i >= 0; i--) {
      AST *node = ast_new_list();
      ast_list_append(node, ast_new_symbol("rt_coll_concat"));
      ast_list_append(node, list->list.items[i]);
      ast_list_append(node, result);
      node->line = start_line;
      node->column = start_column;
      node->end_column = end_column;
      result = node;
    }

    ast_free(list->list.items[pipe_index]);
    free(list->list.items);
    ast_free_shell(list);
    result->line = start_line;
    result->column = start_column;
    result->end_column = end_column;
    return result;
  }

  AST *array = force_vector_literal
                   ? NULL
                   : parse_matrix_grouping(list, start_line, start_column,
                                           end_column, has_comma_separator);
  if (!array) {
    array = ast_new_array();
    for (size_t i = 0; i < list->list.count; i++) {
      ast_array_append(array, list->list.items[i]);
      list->list.items[i] = NULL;
    }
  }
  free(list->list.items);
  ast_free_shell(list);
  array->line = start_line;
  array->column = start_column;
  array->end_column = end_column;
  return array;
}

static bool is_elem_of(const char *s) {
  if (!s)
    return false;
  unsigned char u0 = (unsigned char)s[0];
  unsigned char u1 = (unsigned char)s[1];
  unsigned char u2 = (unsigned char)s[2];
  return (u0 == 0xE2 && u1 == 0x88 && u2 == 0x88);
}

/* Parse the predicate tail of a brace comprehension.  parse_expr deliberately
 * parses one prefix expression, so brace syntax owns the surrounding infix
 * chain and stops at its closing delimiter. */
static AST *parse_brace_predicate(Parser *p) {
  AST *predicate = parse_expr(p);
  while (p->current.type == TOK_SYMBOL && p->current.value &&
         strcmp(p->current.value, "|") != 0) {
    char *operator_name = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer);
    if (p->current.type == TOK_RBRACE || p->current.type == TOK_EOF)
      compiler_error_id(MON_DIAG_COMPREHENSION_PREDICATE_OPERAND_REQUIRED,
                        p->current.line, p->current.column,
                        "Expected expression after '%s' in comprehension",
                        operator_name);
    AST *rhs = parse_expr(p);
    AST *application = ast_new_list();
    ast_list_append(application, ast_new_symbol(operator_name));
    ast_list_append(application, predicate);
    ast_list_append(application, rhs);
    free(operator_name);
    predicate = application;
  }
  return predicate;
}

/* Parse { x ∈ T | pred } as a refinement expression (anonymous).
 * Called from parse_set when we detect the set-builder pattern.
 * Returns an AST_REFINEMENT with name=NULL (anonymous). */
static AST *parse_refinement_expr(Parser *p, int start_line, int start_col) {
  /* var already confirmed to be current token */
  if (!p->current.value)
    compiler_error_id(MON_DIAG_REFINEMENT_BINDER_REQUIRED, p->current.line,
                      p->current.column,
                      "Expected variable name in refinement { x ∈ T | pred }");
  char *var = my_strdup(p->current.value);
  p->current = lexer_next_token(p->lexer); // consume var

  /* consume ∈ or 'in' */
  if (!p->current.value)
    compiler_error_id(MON_DIAG_REFINEMENT_MEMBERSHIP_REQUIRED, p->current.line,
                      p->current.column, "Expected '∈' after variable name");
  p->current = lexer_next_token(p->lexer); // consume ∈

  char *base = NULL;
  if (p->current.type == TOK_SYMBOL && p->current.value) {
    base = my_strdup(p->current.value);
    p->current = lexer_next_token(p->lexer); // consume base type
  } else if (p->current.type == TOK_LBRACKET) {
    /* Collection bases are types too: { xs ∈ [Char] | p xs }.
     * Preserve the type spelling for type_from_name rather than treating
     * the brackets as a value-level collection literal. */
    p->current = lexer_next_token(p->lexer); // consume '['
    if (p->current.type != TOK_SYMBOL || !p->current.value)
      compiler_error_id(MON_DIAG_REFINEMENT_COLLECTION_ELEMENT_TYPE_REQUIRED,
                        p->current.line, p->current.column,
                        "Expected element type in refinement collection base");
    size_t n = strlen(p->current.value);
    base = malloc(n + 3);
    snprintf(base, n + 3, "[%s]", p->current.value);
    p->current = lexer_next_token(p->lexer); // consume element type
    if (p->current.type != TOK_RBRACKET)
      compiler_error_id(MON_DIAG_REFINEMENT_COLLECTION_CLOSE_MISSING,
                        p->current.line, p->current.column,
                        "Expected ']' after refinement collection base");
    p->current = lexer_next_token(p->lexer); // consume ']'
  } else {
    compiler_error_id(MON_DIAG_REFINEMENT_BASE_TYPE_REQUIRED, p->current.line,
                      p->current.column, "Expected base type after '∈'");
  }

  if (!(p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, "|") == 0))
    compiler_error_id(MON_DIAG_REFINEMENT_PREDICATE_SEPARATOR_REQUIRED,
                      p->current.line, p->current.column,
                      "Expected '|' after base type");
  p->current = lexer_next_token(p->lexer); // consume '|'

  /* Predicate: everything until '}' parsed as one expression.
   * Support both s-expr (>= x 0) and infix x >= 0 by checking:
   * if next token is '(' parse normally, otherwise wrap tokens
   * until '}' into an infix expression using existing backtick logic */
  AST *pred = NULL;
  if (p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACE) {
    pred = parse_expr(p);
  } else {
    /* Collect tokens until '}' and build (op lhs rhs) */
    /* lhs */
    AST *lhs = parse_expr(p);
    if (p->current.type != TOK_RBRACE) {
      /* op */
      if (p->current.type != TOK_SYMBOL)
        compiler_error_id(MON_DIAG_REFINEMENT_PREDICATE_OPERATOR_REQUIRED,
                          p->current.line, p->current.column,
                          "Expected operator in refinement predicate");
      char *op = my_strdup(p->current.value);
      p->current = lexer_next_token(p->lexer);
      /* rhs — collect remaining until '}' into a begin if multiple */
      AST *rhs = parse_expr(p);
      /* handle chained: x >= 0 and x < 100 etc. */
      pred = ast_new_list();
      ast_list_append(pred, ast_new_symbol(op));
      ast_list_append(pred, lhs);
      ast_list_append(pred, rhs);
      free(op);
      /* chain: either arithmetic continuation (x % 2 = 0 → (= (% x 2) 0))
       * or logical connector (x > 0 and x < 10 → (and (> x 0) (< x 10))) */
      while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF &&
             p->current.type == TOK_SYMBOL) {
        const char *sv = p->current.value;
        unsigned char c0 = (unsigned char)sv[0];
        unsigned char c1 = (unsigned char)sv[1];
        unsigned char c2 = (unsigned char)sv[2];

        /* logical connector: and ∧ or ∨ */
        const char *conn = NULL;
        if (strcmp(sv, "and") == 0 || (c0 == 0xE2 && c1 == 0x88 && c2 == 0xA7))
          conn = "and";
        else if (strcmp(sv, "or") == 0 ||
                 (c0 == 0xE2 && c1 == 0x88 && c2 == 0xA8))
          conn = "or";

        if (conn) {
          p->current = lexer_next_token(p->lexer); // consume connector
          /* parse next comparison: lhs op rhs */
          AST *lhs2 = parse_expr(p);
          if (p->current.type == TOK_RBRACE || p->current.type == TOK_EOF) {
            /* bare predicate call like (prime? x) */
            AST *node = ast_new_list();
            ast_list_append(node, ast_new_symbol(conn));
            ast_list_append(node, pred);
            ast_list_append(node, lhs2);
            pred = node;
            break;
          }
          /* op rhs */
          char *op2 = my_strdup(p->current.value);
          p->current = lexer_next_token(p->lexer);
          AST *rhs2 = parse_expr(p);
          AST *cmp2 = ast_new_list();
          ast_list_append(cmp2, ast_new_symbol(op2));
          ast_list_append(cmp2, lhs2);
          ast_list_append(cmp2, rhs2);
          free(op2);
          /* handle further chaining on rhs2: x % 2 = 0 */
          while (p->current.type == TOK_SYMBOL &&
                 p->current.type != TOK_RBRACE) {
            const char *sv2 = p->current.value;
            unsigned char d0 = (unsigned char)sv2[0];
            unsigned char d1 = (unsigned char)sv2[1];
            unsigned char d2 = (unsigned char)sv2[2];
            if (strcmp(sv2, "and") == 0 || strcmp(sv2, "or") == 0 ||
                (d0 == 0xE2 && d1 == 0x88 && (d2 == 0xA7 || d2 == 0xA8)))
              break; /* logical connector — outer loop handles it */
            char *op3 = my_strdup(sv2);
            p->current = lexer_next_token(p->lexer);
            AST *rhs3 = parse_expr(p);
            AST *cmp3 = ast_new_list();
            ast_list_append(cmp3, ast_new_symbol(op3));
            ast_list_append(cmp3, cmp2);
            ast_list_append(cmp3, rhs3);
            free(op3);
            cmp2 = cmp3;
          }
          AST *node = ast_new_list();
          ast_list_append(node, ast_new_symbol(conn));
          ast_list_append(node, pred);
          ast_list_append(node, cmp2);
          pred = node;
        } else {
          /* arithmetic continuation: (pred) op rhs
           * e.g. after (% x 2) we see = 0 → (= (% x 2) 0) */
          char *op2 = my_strdup(sv);
          p->current = lexer_next_token(p->lexer);
          AST *rhs2 = parse_expr(p);
          AST *node = ast_new_list();
          ast_list_append(node, ast_new_symbol(op2));
          ast_list_append(node, pred);
          ast_list_append(node, rhs2);
          free(op2);
          pred = node;
        }
      }
    } else {
      pred = lhs; /* single predicate call like (prime? x) */
    }
  }

  if (p->current.type != TOK_RBRACE)
    compiler_error_id(MON_DIAG_REFINEMENT_CLOSE_MISSING, p->current.line,
                      p->current.column,
                      "Expected '}' to close refinement, got '%s'",
                      p->current.value ? p->current.value : "?");
  p->current = lexer_next_token(p->lexer); // consume '}'

  AST *node = ast_new_refinement(NULL, var, base, pred, NULL, NULL);
  free(var);
  free(base);
  node->line = start_line;
  node->column = start_col;
  return node;
}

static AST *parse_set(Parser *p) {
  int start_line = p->current.line;
  int start_col = p->current.column;
  p->current = lexer_next_token(p->lexer); /* consume '{' */

  const char *term_empty = NULL;
  const char *term_elements = NULL;
  const char *term_filter = NULL;
  bool declared_terms = reader_term_syntax_lookup("{", "}", &term_empty,
                                                  &term_elements, &term_filter);

  /* Value-bearing contexts: {x = expression, y = expression}. Keep names
   * explicit in the core form; they are never positional tuple slots. */
  if (p->current.type == TOK_SYMBOL) {
    Lexer probe = *p->lexer;
    Token separator = lexer_next_token(&probe);
    bool bindings = separator.type == TOK_SYMBOL && separator.value &&
                    strcmp(separator.value, "=") == 0;
    free(separator.value);
    if (bindings) {
      AST *context = ast_new_list();
      ast_list_append(context, ast_new_symbol("__binding_set"));
      while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF) {
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, ",") == 0) {
          p->current = lexer_next_token(p->lexer);
          continue;
        }
        if (p->current.type != TOK_SYMBOL)
          compiler_error_id(MON_DIAG_BINDING_SET_NAME_REQUIRED, p->current.line,
                            p->current.column, "Expected a binding name");
        AST *name = ast_new_string(p->current.value);
        name->line = p->current.line;
        name->column = p->current.column;
        p->current = lexer_next_token(p->lexer);
        if (p->current.type != TOK_SYMBOL || !p->current.value ||
            strcmp(p->current.value, "=") != 0)
          compiler_error_id(MON_DIAG_BINDING_SET_EQUALS_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected '=' after binding name");
        p->current = lexer_next_token(p->lexer);
        AST *value = parse_expr(p);
        ast_list_append(context, name);
        ast_list_append(context, value);
      }
      if (p->current.type != TOK_RBRACE)
        compiler_error_id(MON_DIAG_BINDING_SET_CLOSE_MISSING, start_line,
                          start_col, "Expected '}' after binding set");
      context->line = start_line;
      context->column = start_col;
      context->end_column = p->current.column + 1;
      p->current = lexer_next_token(p->lexer);
      return context;
    }
  }

  /* Detect set-builder / refinement: { x ∈ T | pred } */
  if (p->current.type == TOK_SYMBOL && p->current.value) {
    /* peek ahead — if next token is ∈ or 'in', it's a refinement */
    Lexer saved_lex = *p->lexer;
    Token peek2 = lexer_next_token(p->lexer);
    bool keyword_in = peek2.value && strcmp(peek2.value, "in") == 0;
    bool has_membership =
        peek2.type == TOK_COLON ||
        (peek2.value && (is_elem_of(peek2.value) || keyword_in));
    bool unicode_membership = peek2.value && is_elem_of(peek2.value);
    free(peek2.value);
    *p->lexer = saved_lex; /* restore lexer position */
    /* `x : T` is shared by explicit judgment contexts and set builders.
     * Commit to a builder only when this same brace contains a top-level
     * predicate separator.  Nested domain braces do not count. */
    bool has_top_level_pipe = false;
    if (has_membership) {
      Lexer scan = saved_lex;
      int paren_depth = 0;
      int bracket_depth = 0;
      int brace_depth = 0;
      for (;;) {
        Token look = lexer_next_token(&scan);
        if (look.type == TOK_EOF) {
          free(look.value);
          break;
        }
        if (look.type == TOK_LPAREN)
          paren_depth++;
        else if (look.type == TOK_RPAREN && paren_depth > 0)
          paren_depth--;
        else if (look.type == TOK_LBRACKET)
          bracket_depth++;
        else if (look.type == TOK_RBRACKET && bracket_depth > 0)
          bracket_depth--;
        else if (look.type == TOK_LBRACE)
          brace_depth++;
        else if (look.type == TOK_RBRACE) {
          if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0) {
            free(look.value);
            break;
          }
          if (brace_depth > 0)
            brace_depth--;
        } else if (paren_depth == 0 && bracket_depth == 0 && brace_depth == 0 &&
                   (look.type == TOK_PIPE ||
                    (look.type == TOK_SYMBOL && look.value &&
                     strcmp(look.value, "|") == 0))) {
          has_top_level_pipe = true;
          free(look.value);
          break;
        }
        free(look.value);
      }
    }
    /* A Unicode ∈ builder is unambiguously refinement syntax even when
     * its predicate separator is missing; route it through the dedicated
     * parser so the user receives the expected `|` diagnostic instead of
     * the finite-set singleton error.  Colon entries remain ambiguous
     * context-set syntax until a top-level pipe is present. */
    bool is_ref = has_membership && (has_top_level_pipe || unicode_membership);
    /* p->current is unchanged — still the var token */
    if (is_ref) {
      Lexer after_membership = saved_lex;
      Token membership = lexer_next_token(&after_membership);
      Token domain = lexer_next_token(&after_membership);
      bool bounded = keyword_in || domain.type == TOK_LBRACE;
      free(membership.value);
      free(domain.value);
      if (bounded) {
        char *binder = my_strdup(p->current.value);
        p->current = lexer_next_token(p->lexer); /* binder */
        p->current = lexer_next_token(p->lexer); /* membership */
        AST *domain_expr = parse_expr(p);
        if (!(p->current.type == TOK_SYMBOL && p->current.value &&
              strcmp(p->current.value, "|") == 0))
          compiler_error_id(MON_DIAG_COMPREHENSION_DOMAIN_SEPARATOR_REQUIRED,
                            p->current.line, p->current.column,
                            "Expected '|' after comprehension domain");
        p->current = lexer_next_token(p->lexer);
        AST *predicate = parse_brace_predicate(p);
        if (p->current.type != TOK_RBRACE)
          compiler_error_id(MON_DIAG_COMPREHENSION_CLOSE_MISSING,
                            p->current.line, p->current.column,
                            "Expected '}' to close comprehension");
        p->current = lexer_next_token(p->lexer);

        ASTParam *params = calloc(1, sizeof(*params));
        params[0].name = binder;
        AST **bodies = malloc(sizeof(*bodies));
        bodies[0] = predicate;
        AST *lambda = ast_new_lambda(params, 1, NULL, NULL, NULL, false,
                                     predicate, bodies, 1);
        AST *call = ast_new_list();
        ast_list_append(
            call, ast_new_symbol(term_filter ? term_filter : "filter-set"));
        ast_list_append(call, lambda);
        ast_list_append(call, domain_expr);
        call->line = start_line;
        call->column = start_col;
        return call;
      }
    }
    if (is_ref)
      return parse_refinement_expr(p, start_line, start_col);
  }

  AST *node = ast_new_set();
  while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF) {
    while (parser_current_is_line_directive(p))
      parser_skip_line_directive(p);
    if (p->current.type == TOK_RBRACE || p->current.type == TOK_EOF)
      break;
    /* Commas are optional layout punctuation in sets.  They do not become
     * members, so {a,b}, {a, b}, and {a b} have the same AST. */
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        strcmp(p->current.value, ",") == 0) {
      p->current = lexer_next_token(p->lexer);
      continue;
    }

    AST *elem = parse_expr(p);

    /* Preserve the historical context-entry spelling `x:` in explicit
     * judgment contexts while allowing the lexer to recognize adjacent
     * colons as delimiters elsewhere. */
    if (p->current.type == TOK_COLON && elem && elem->type == AST_SYMBOL &&
        elem->symbol) {
      size_t len = strlen(elem->symbol);
      char *joined = malloc(len + 2);
      memcpy(joined, elem->symbol, len);
      joined[len] = ':';
      joined[len + 1] = '\0';
      free(elem->symbol);
      elem->symbol = joined;
      p->current = lexer_next_token(p->lexer);
    }

    /* A top-level arrow makes the brace literal a relation.  AST_MAP is
     * used only as a temporary pair collector; below it is lowered to the
     * Core-owned relation-from-list constructor before inference. */
    if (p->current.type == TOK_ARROW) {
      free(node->set.elements);
      node->type = AST_MAP;
      node->map.capacity = 4;
      node->map.count = 0;
      node->map.keys = malloc(sizeof(AST *) * node->map.capacity);
      node->map.vals = malloc(sizeof(AST *) * node->map.capacity);

      while (true) {
        p->current = lexer_next_token(p->lexer); /* consume '->' */
        if (p->current.type == TOK_RBRACE || p->current.type == TOK_EOF)
          compiler_error_id(MON_DIAG_RELATION_ENTRY_VALUE_REQUIRED,
                            p->current.line, p->current.column,
                            "map entry requires a value after '->'");
        AST *value = parse_expr(p);
        if (node->map.count >= node->map.capacity) {
          node->map.capacity *= 2;
          node->map.keys =
              realloc(node->map.keys, sizeof(AST *) * node->map.capacity);
          node->map.vals =
              realloc(node->map.vals, sizeof(AST *) * node->map.capacity);
        }
        node->map.keys[node->map.count] = elem;
        node->map.vals[node->map.count] = value;
        node->map.count++;

        while (parser_current_is_line_directive(p))
          parser_skip_line_directive(p);
        while (p->current.type == TOK_SYMBOL && p->current.value &&
               strcmp(p->current.value, ",") == 0)
          p->current = lexer_next_token(p->lexer);
        if (p->current.type == TOK_RBRACE || p->current.type == TOK_EOF)
          break;
        elem = parse_expr(p);
        if (p->current.type != TOK_ARROW)
          compiler_error_id(MON_DIAG_RELATION_ENTRY_ARROW_REQUIRED,
                            p->current.line, p->current.column,
                            "expected '->' between map key and value");
      }
      break;
    }
    if (node->set.element_count >= node->set.element_capacity) {
      node->set.element_capacity *= 2;
      node->set.elements = realloc(node->set.elements,
                                   sizeof(AST *) * node->set.element_capacity);
    }
    node->set.elements[node->set.element_count++] = elem;
  }
  if (p->current.type != TOK_RBRACE)
    compiler_error_id(MON_DIAG_SET_LITERAL_CLOSE_MISSING, p->current.line,
                      p->current.column, "Expected '}' to close set literal");
  int end_col = p->current.column + 1;
  p->current = lexer_next_token(p->lexer);

  node->line = start_line;
  node->column = start_col;
  node->end_column = end_col;

  if (node->type == AST_MAP) {
    /* Arrow braces are syntax for the ordinary Core Relation ADT, never
     * the runtime Map representation used by #{}.  Lower before both
     * dependent and HM inference so compilation, headers, and the REPL
     * all observe exactly the same value and type. */
    AST *edges = ast_new_list();
    ast_list_append(edges, ast_new_symbol("list"));
    for (size_t i = 0; i < node->map.count; i++) {
      AST *edge = ast_new_list();
      ast_list_append(edge, ast_new_symbol("relation-edge"));
      ast_list_append(edge, node->map.keys[i]);
      ast_list_append(edge, node->map.vals[i]);
      ast_list_append(edges, edge);
    }
    free(node->map.keys);
    free(node->map.vals);
    node->map.keys = NULL;
    node->map.vals = NULL;
    node->map.count = 0;
    node->map.capacity = 0;
    ast_free_shell(node);

    AST *relation = ast_new_list();
    ast_list_append(relation, ast_new_symbol("relation-from-list"));
    ast_list_append(relation, edges);
    relation->line = start_line;
    relation->column = start_col;
    relation->end_column = end_col;
    return relation;
  }

  if (declared_terms) {
    if (node->set.element_count == 0) {
      ast_free(node);
      AST *empty = ast_new_symbol(term_empty);
      empty->line = start_line;
      empty->column = start_col;
      empty->end_column = end_col;
      return empty;
    }
    AST *presentation = ast_new_array();
    for (size_t i = 0; i < node->set.element_count; i++)
      ast_array_append(presentation, node->set.elements[i]);
    free(node->set.elements);
    ast_free_shell(node);
    AST *call = ast_new_list();
    ast_list_append(call, ast_new_symbol(term_elements));
    ast_list_append(call, presentation);
    call->line = start_line;
    call->column = start_col;
    call->end_column = end_col;
    return call;
  }
  return node;
}

static AST *parse_map(Parser *p) {
  int start_line = p->current.line;
  int start_col = p->current.column;
  p->current = lexer_next_token(p->lexer); /* consume '{' (after '#') */

  AST *node = ast_new_map();
  while (p->current.type != TOK_RBRACE && p->current.type != TOK_EOF) {
    AST *key = parse_expr(p);
    if (p->current.type == TOK_RBRACE || p->current.type == TOK_EOF) {
      compiler_error_id(MON_DIAG_MAP_ENTRY_VALUE_REQUIRED, p->current.line,
                        p->current.column,
                        "map literal requires an even number of forms — key "
                        "'%s' has no value",
                        "?");
    }
    AST *val = parse_expr(p);

    if (node->map.count >= node->map.capacity) {
      node->map.capacity *= 2;
      node->map.keys =
          realloc(node->map.keys, sizeof(AST *) * node->map.capacity);
      node->map.vals =
          realloc(node->map.vals, sizeof(AST *) * node->map.capacity);
    }
    node->map.keys[node->map.count] = key;
    node->map.vals[node->map.count] = val;
    node->map.count++;
  }
  if (p->current.type != TOK_RBRACE)
    compiler_error_id(MON_DIAG_MAP_LITERAL_CLOSE_MISSING, p->current.line,
                      p->current.column, "Expected '}' to close map literal");
  int end_col = p->current.column + 1;
  p->current = lexer_next_token(p->lexer);

  node->line = start_line;
  node->column = start_col;
  node->end_column = end_col;
  return node;
}

typedef AST *(*ReaderMacroHandler)(Parser *, Token);
typedef struct {
  TokenType token;
  ReaderMacroHandler handler;
} ReaderMacro;

static AST *parse_quote_reader_macro(Parser *parser, Token macro_token) {
  parser->current = lexer_next_token(parser->lexer);
  g_quote_depth++;
  AST *quoted = parse_expr(parser);
  g_quote_depth--;
  AST *form = ast_new_list();
  ast_list_append(form, ast_new_symbol("quote"));
  ast_list_append(form, quoted);
  form->line = macro_token.line;
  form->column = macro_token.column;
  form->end_column = quoted->end_column;
  return form;
}

static AST *parse_function_quote_reader_macro(Parser *parser,
                                              Token macro_token) {
  (void)macro_token;
  parser->current = lexer_next_token(parser->lexer);
  /* Monad has a single inferred value namespace. Function quote is therefore
   * a reader-only marker; preserve the following expression and let ordinary
   * inference decide whether it is used as a function value. */
  return parse_expr(parser);
}

static int split_layout_method_signature(char *signature, char **parts,
                                         int part_capacity) {
  if (!signature || !parts || part_capacity < 1)
    return -1;

  char *part_start = signature;
  char *cursor = signature;
  int depth = 0;
  int part_count = 0;
  while (*cursor) {
    if (*cursor == '(' || *cursor == '[' || *cursor == '{') {
      depth++;
      cursor++;
      continue;
    }
    if (*cursor == ')' || *cursor == ']' || *cursor == '}') {
      if (depth > 0)
        depth--;
      cursor++;
      continue;
    }

    size_t separator_length = 0;
    if (depth == 0 && cursor[0] == '-' && cursor[1] == '>') {
      separator_length = 2;
    } else if (depth == 0 && cursor[0] == '-' && cursor > part_start &&
               isspace((unsigned char)cursor[-1]) &&
               isspace((unsigned char)cursor[1])) {
      separator_length = 1;
    }
    if (!separator_length) {
      cursor++;
      continue;
    }
    if (part_count >= part_capacity - 1)
      return -1;

    *cursor = '\0';
    if (separator_length == 2)
      cursor[1] = '\0';
    char *part = part_start;
    while (isspace((unsigned char)*part))
      part++;
    char *end = part + strlen(part);
    while (end > part && isspace((unsigned char)end[-1]))
      *--end = '\0';
    parts[part_count++] = part;

    cursor += separator_length;
    part_start = cursor;
  }

  char *part = part_start;
  while (isspace((unsigned char)*part))
    part++;
  char *end = part + strlen(part);
  while (end > part && isspace((unsigned char)end[-1]))
    *--end = '\0';
  parts[part_count++] = part;
  return part_count;
}

static bool reader_parenthesized_binder_ahead(Parser *p) {
  if (!p || p->current.type != TOK_LPAREN)
    return false;

  Lexer lookahead = *p->lexer;
  Token name = lexer_next_token(&lookahead);
  Token separator = lexer_next_token(&lookahead);
  bool has_binder =
      name.type == TOK_SYMBOL && name.value && separator.type == TOK_COLON;
  free(name.value);
  free(separator.value);
  if (!has_binder)
    return false;

  int depth = 1;
  while (depth > 0) {
    Token token = lexer_next_token(&lookahead);
    if (token.type == TOK_EOF) {
      free(token.value);
      return false;
    }
    if (token.type == TOK_LPAREN || token.type == TOK_LBRACKET ||
        token.type == TOK_LBRACE || token.type == TOK_HASH_LBRACE) {
      depth++;
    } else if (token.type == TOK_RPAREN || token.type == TOK_RBRACKET ||
               token.type == TOK_RBRACE) {
      depth--;
    }
    free(token.value);
  }

  Token continuation = lexer_next_token(&lookahead);
  bool has_arrow =
      continuation.type == TOK_ARROW || continuation.type == TOK_EFFECT_ARROW;
  free(continuation.value);
  return has_arrow;
}

static AST *parse_expr_base(Parser *p) {
  Token tok = p->current;

  switch (tok.type) {
  case TOK_NUMBER: {
    int end_col = tok.column + (tok.value ? strlen(tok.value) : 1);
    p->current = lexer_next_token(p->lexer);

    // Implicit multiplication sugar: 3x -> (* 3 x)
    // Only when the symbol is immediately adjacent (no space) and is a plain
    // identifier
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        p->current.column == end_col && p->current.line == tok.line) {
      const char *sv = p->current.value;
      char fc = sv[0];
      // Only trigger for plain identifiers (alpha or underscore start), not
      // operators
      if ((fc >= 'a' && fc <= 'z') || (fc >= 'A' && fc <= 'Z') || fc == '_' ||
          (unsigned char)fc > 127) {
        // Parse the adjacent expression as the RHS
        // We do NOT call parse_expr here to avoid consuming too much;
        // we just take the single symbol token as the variable.
        AST *num_ast = ast_new_number(0.0, tok.value);
        if (tok.value) {
          if (tok.value[0] == '0' &&
              (tok.value[1] == 'x' || tok.value[1] == 'X')) {
            num_ast->raw_int = strtoull(tok.value, NULL, 16);
            num_ast->has_raw_int = true;
            num_ast->number = (double)(uint64_t)num_ast->raw_int;
          } else if (tok.value[0] == '0' &&
                     (tok.value[1] == 'b' || tok.value[1] == 'B')) {
            num_ast->raw_int = strtoull(tok.value + 2, NULL, 2);
            num_ast->has_raw_int = true;
            num_ast->number = (double)(uint64_t)num_ast->raw_int;
          } else if (tok.value[0] == '0' &&
                     (tok.value[1] == 'o' || tok.value[1] == 'O')) {
            num_ast->raw_int = strtoull(tok.value + 2, NULL, 8);
            num_ast->has_raw_int = true;
            num_ast->number = (double)(uint64_t)num_ast->raw_int;
          } else {
            if (!strpbrk(tok.value, ".eE")) {
              num_ast->raw_int = (uint64_t)strtoll(tok.value, NULL, 10);
              num_ast->has_raw_int = true;
              num_ast->number = (double)(int64_t)num_ast->raw_int;
            } else {
              num_ast->number = atof(tok.value);
            }
          }
        }
        num_ast->line = tok.line;
        num_ast->column = tok.column;
        num_ast->end_column = end_col;

        AST *var_ast = ast_new_symbol(p->current.value);
        var_ast->line = p->current.line;
        var_ast->column = p->current.column;
        var_ast->end_column = p->current.column + (int)strlen(p->current.value);
        p->current = lexer_next_token(p->lexer);

        AST *mul = ast_new_list();
        ast_list_append(mul, ast_new_symbol("*"));
        ast_list_append(mul, num_ast);
        ast_list_append(mul, var_ast);
        mul->line = tok.line;
        mul->column = tok.column;
        mul->end_column = var_ast->end_column;
        return mul;
      }
    }

    // Check if it's a ratio (contains '/')
    if (tok.value && strchr(tok.value, '/')) {
      char *slash = strchr(tok.value, '/');
      *slash = '\0'; // temporarily split
      long long num = atoll(tok.value);
      long long denom = atoll(slash + 1);
      *slash = '/'; // restore

      AST *ast = ast_new_ratio(num, denom);
      ast->line = tok.line;
      ast->column = tok.column;
      ast->end_column = end_col;
      ast->literal_str = strdup(tok.value);
      return ast;
    }

    // Regular number
    AST *ast = ast_new_number(0.0, tok.value);
    if (tok.value) {
      if (tok.value[0] == '0' && (tok.value[1] == 'x' || tok.value[1] == 'X')) {
        ast->raw_int = strtoull(tok.value, NULL, 16);
        ast->has_raw_int = true;
        ast->number = (double)(uint64_t)ast->raw_int;
      } else if (tok.value[0] == '0' &&
                 (tok.value[1] == 'b' || tok.value[1] == 'B')) {
        ast->raw_int = strtoull(tok.value + 2, NULL, 2);
        ast->has_raw_int = true;
        ast->number = (double)(uint64_t)ast->raw_int;
      } else if (tok.value[0] == '0' &&
                 (tok.value[1] == 'o' || tok.value[1] == 'O')) {
        ast->raw_int = strtoull(tok.value + 2, NULL, 8);
        ast->has_raw_int = true;
        ast->number = (double)(uint64_t)ast->raw_int;
      } else {
        if (!strpbrk(tok.value, ".eE")) {
          ast->raw_int = (uint64_t)strtoll(tok.value, NULL, 10);
          ast->has_raw_int = true;
          ast->number = (double)(int64_t)ast->raw_int;
        } else {
          ast->number = atof(tok.value);
        }
      }
    }
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }
  case TOK_SYMBOL: {
    // ~[ heap array literal: ~[1 2 3] -> AST_ARRAY with is_heap=true
    if (tok.value && strcmp(tok.value, "~") == 0) {
      int heap_line = tok.line;
      int heap_col = tok.column;
      p->current = lexer_next_token(p->lexer);

      if (p->current.type == TOK_LBRACKET &&
          p->current.column == tok.column + 1 && p->current.line == tok.line) {
        // parse_bracket_list consumes '[' through ']'
        AST *inner = parse_bracket_list(p, false);
        if (inner->type == AST_ARRAY) {
          inner->array.is_heap = true;
        } else {
          // Typed annotation or range inside ~[] — wrap in a heap marker.
          AST *wrapper = ast_new_list();
          ast_list_append(wrapper, ast_new_symbol("heap-array"));
          ast_list_append(wrapper, inner);
          wrapper->line = heap_line;
          wrapper->column = heap_col;
          wrapper->end_column = inner->end_column;
          return wrapper;
        }
        inner->line = heap_line;
        inner->column = heap_col;
        return inner;
      }

      AST *ast = ast_new_symbol("~");
      ast->line = tok.line;
      ast->column = tok.column;
      ast->end_column = tok.column + 1;
      return ast;
    }

    // & is address-of only when the & is immediately adjacent to the next
    // token (no whitespace between them), meaning tok.end_column == next
    // tok.column. We detect this by comparing columns: if & is at col N and
    // next token is also at col N+1, they are adjacent → address-of. If there's
    // a space between them → bitwise AND symbol.
    if (tok.value && strcmp(tok.value, "&") == 0) {
      /* Advance past & first, then check what follows */
      p->current = lexer_next_token(p->lexer);
      int next_col = p->current.column;
      int amp_col = tok.column;
      bool adjacent = (next_col == amp_col + 1);
      if (adjacent &&
          (p->current.type == TOK_SYMBOL || p->current.type == TOK_NUMBER ||
           p->current.type == TOK_STRING || p->current.type == TOK_PATH ||
           p->current.type == TOK_CHAR || p->current.type == TOK_LPAREN)) {
        int addr_line = tok.line, addr_col = tok.column;
        AST *operand = parse_expr(p);
        AST *node = ast_new_address_of(operand);
        node->line = addr_line;
        node->column = addr_col;
        node->end_column = operand->end_column;
        return node;
      }
      /* Not adjacent — just a bitwise AND symbol, already advanced */
      AST *ast = ast_new_symbol("&");
      ast->line = tok.line;
      ast->column = tok.column;
      ast->end_column = tok.column + 1;
      return ast;
    }

    /* Module-declared reader prefixes are function application syntax in the
     * ordinary expression reader. A compact spelling can arrive as one
     * symbol token (for example `¬False`); parse its suffix as a normal
     * expression atom and call the declaration's target. */
    const char *prefix_target = NULL;
    size_t prefix_length = 0;
    bool has_declared_prefix =
        tok.value && !is_infix_operator_symbol(tok.value) &&
        reader_prefix_syntax_lookup("Wisp", tok.value, &prefix_target,
                                    &prefix_length) == 1;
    if (has_declared_prefix) {
      int call_line = tok.line;
      int call_col = tok.column;
      AST *operand = NULL;
      if (tok.value[prefix_length] != '\0') {
        const char *suffix = tok.value + prefix_length;
        Lexer operand_lexer;
        lexer_init(&operand_lexer, suffix);
        operand_lexer.line = tok.line - g_srcmap_line_bias;
        operand_lexer.column =
            tok.column + (int)prefix_length - g_srcmap_col_bias;
        Parser operand_parser;
        parser_init(&operand_parser, &operand_lexer);
        operand = parse_expr_base(&operand_parser);
        p->current = lexer_next_token(p->lexer);
        bool argument_start =
            p->current.type == TOK_SYMBOL || p->current.type == TOK_NUMBER ||
            p->current.type == TOK_STRING || p->current.type == TOK_PATH ||
            p->current.type == TOK_CHAR || p->current.type == TOK_LPAREN ||
            p->current.type == TOK_LBRACKET;
        bool argument_boundary = p->current.type == TOK_SYMBOL &&
                                 (is_infix_operator_symbol(p->current.value) ||
                                  strcmp(p->current.value, "then") == 0 ||
                                  strcmp(p->current.value, "else") == 0 ||
                                  strcmp(p->current.value, "with") == 0 ||
                                  strcmp(p->current.value, "in") == 0);
        if (operand && argument_start && !argument_boundary) {
          AST *argument = parse_expr_base(p);
          if (argument) {
            AST *application = ast_new_list();
            if (application) {
              ast_list_append(application, operand);
              ast_list_append(application, argument);
              application->line = operand->line;
              application->column = operand->column;
              application->end_column = argument->end_column;
              operand = application;
            } else {
              ast_free(argument);
            }
          }
        }
      } else {
        p->current = lexer_next_token(p->lexer);
        bool adjacent =
            p->current.line == tok.line &&
            p->current.column == tok.column + (int)strlen(tok.value);
        if (adjacent &&
            (p->current.type == TOK_SYMBOL || p->current.type == TOK_NUMBER ||
             p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
             p->current.type == TOK_STRING)) {
          operand = parse_expr(p);
        }
      }

      if (operand) {
        AST *call = ast_new_list();
        AST *target = ast_new_symbol(prefix_target);
        target->line = call_line;
        target->column = call_col;
        target->end_column = call_col + (int)prefix_length;
        ast_list_append(call, target);
        ast_list_append(call, operand);
        call->line = call_line;
        call->column = call_col;
        call->end_column = operand->end_column;
        return call;
      }

      AST *ast = ast_new_symbol(tok.value);
      ast->line = tok.line;
      ast->column = tok.column;
      ast->end_column = tok.column + (int)strlen(tok.value);
      return ast;
    }

    // Preserve the original undeclared Unicode-function shorthand.
    if (tok.value && (unsigned char)tok.value[0] > 127) {
      p->current = lexer_next_token(p->lexer);
      int next_col = p->current.column;
      int sym_col = tok.column;
      bool adjacent = (next_col == sym_col + (int)strlen(tok.value));

      if (adjacent &&
          (p->current.type == TOK_SYMBOL || p->current.type == TOK_NUMBER ||
           p->current.type == TOK_LPAREN || p->current.type == TOK_LBRACKET ||
           p->current.type == TOK_STRING)) {

        int call_line = tok.line, call_col = tok.column;
        AST *operand = parse_expr(p);

        AST *call = ast_new_list();
        ast_list_append(call, ast_new_symbol(tok.value));
        ast_list_append(call, operand);

        call->line = call_line;
        call->column = call_col;
        call->end_column = operand->end_column;
        return call;
      }

      AST *ast = ast_new_symbol(tok.value);
      ast->line = tok.line;
      ast->column = tok.column;
      ast->end_column = tok.column + (int)strlen(tok.value);
      return ast;
    }

    int end_col = tok.column + (tok.value ? strlen(tok.value) : 1);
    p->current = lexer_next_token(p->lexer);
    AST *ast = ast_new_symbol(tok.value);
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }
  case TOK_STRING: {
    int end_col = tok.column + (tok.value ? strlen(tok.value) : 1) + 2;
    p->current = lexer_next_token(p->lexer);
    if (p->current.type == TOK_STRING && p->current.line == tok.line &&
        p->current.column == end_col) {
      compiler_error_range_id(
          MON_DIAG_ADJACENT_STRING_LITERALS_UNSUPPORTED, p->current.line,
          p->current.column, p->current.column + 1,
          "adjacent string literals are not supported\n"
          "  - Hint: write one string literal, for example \"helloworld\"; "
          "strings may already span multiple lines inside one pair of quotes");
    }
    AST *ast = ast_new_string(tok.value);
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }
  case TOK_PATH: {
    int end_col = tok.column + (tok.value ? (int)strlen(tok.value) : 1);
    p->current = lexer_next_token(p->lexer);
    AST *ast = ast_new_path(tok.value);
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }
  case TOK_CHAR: {
    int end_col = tok.column + 3;
    p->current = lexer_next_token(p->lexer);
    AST *ast = ast_new_char(tok.value[0]);
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }
  case TOK_LPAREN:
    if (reader_parenthesized_binder_ahead(p)) {
      bool previous_judgment_mode = g_parsing_explicit_judgment_term;
      g_parsing_explicit_judgment_term = true;
      AST *binder = parse_list(p);
      g_parsing_explicit_judgment_term = previous_judgment_mode;
      return binder;
    }
    return parse_list(p);
  case TOK_HASH_LBRACE:
    return parse_map(p);
  case TOK_LBRACKET:
    if (!tok.is_vector_literal)
      return parse_bracket_list(p, false);
    else {
      AST *vector = parse_bracket_list(p, true);
      if (vector->type != AST_ARRAY)
        READER_ERROR_ID(
            MON_DIAG_VECTOR_LITERAL_REQUIRES_ARRAY, tok.line, tok.column,
            "#[...] vector literals require an array literal, not a "
            "range or comprehension");
      vector->array.is_vector = true;
      vector->line = tok.line;
      vector->column = tok.column;
      return vector;
    }
  case TOK_LBRACE:
    return parse_set(p);
  case TOK_QUOTE:
  case TOK_FUNCTION_QUOTE: {
    static const ReaderMacro reader_macros[] = {
        {TOK_QUOTE, parse_quote_reader_macro},
        {TOK_FUNCTION_QUOTE, parse_function_quote_reader_macro},
    };
    for (size_t i = 0; i < sizeof(reader_macros) / sizeof(reader_macros[0]);
         i++) {
      if (reader_macros[i].token == tok.type)
        return reader_macros[i].handler(p, tok);
    }
    compiler_error_id(MON_DIAG_INTERNAL_READER_MACRO_UNREGISTERED, tok.line,
                      tok.column, "unregistered reader macro");
  }

  case TOK_BACKTICK: {
    p->current = lexer_next_token(p->lexer);
    g_quote_depth++;
    AST *template = parse_expr(p);
    g_quote_depth--;
    if (template->type == AST_LIST) {
      /* Backtick is evaluated-list syntax: each direct list element is an
       * expression. Lower it to the existing quasiquote/unquote pipeline. */
      for (size_t i = 0; i < template->list.count; i++) {
        AST *expression = template->list.items[i];
        AST *unquote = ast_new_list();
        ast_list_append(unquote, ast_new_symbol("unquote"));
        ast_list_append(unquote, expression);
        unquote->line = expression->line;
        unquote->column = expression->column;
        template->list.items[i] = unquote;
      }
    }

    AST *result = ast_new_list();
    ast_list_append(result, ast_new_symbol("quasiquote"));
    ast_list_append(result, template);
    result->line = tok.line;
    result->column = tok.column;
    return result;
  }

  case TOK_QUASI_OPEN: {
    /* ⌜e1 e2 ⌞expr⌟ e3⌝
     * No ⌞⌟ holes  ->  (quote      (e1 e2 e3))
     * Has ⌞⌟ holes ->  (quasiquote (e1 e2 (unquote expr) e3))
     * parse_expr's infix rewriter handles  a + b  ->  (+ a b)  naturally;
     * TOK_UNQUOTE_CLOSE is not a symbol so the infix loop stops at ⌟. */
    int ql = tok.line, qc = tok.column;
    p->current = lexer_next_token(p->lexer); /* consume ⌜ */

    AST *inner = ast_new_list();
    inner->line = ql;
    inner->column = qc;
    bool has_unquote = false;

    while (p->current.type != TOK_QUASI_CLOSE && p->current.type != TOK_EOF) {
      if (p->current.type == TOK_UNQUOTE_OPEN) {
        /* ⌞expr⌟  ->  (unquote expr) */
        int ul = p->current.line, uc = p->current.column;
        p->current = lexer_next_token(p->lexer); /* consume ⌞ */

        if (p->current.type == TOK_UNQUOTE_CLOSE)
          compiler_error_id(MON_DIAG_EMPTY_UNQUOTE_EXPRESSION, p->current.line,
                            p->current.column,
                            "Empty unquote ⌞⌟ — expected an expression inside");
        if (p->current.type == TOK_LPAREN)
          compiler_error_id(
              MON_DIAG_UNQUOTE_PARENTHESIZED_EXPRESSION_INVALID,
              p->current.line, p->current.column,
              "⌞(...)⌟ is invalid — do not wrap the expression in "
              "parens inside an unquote; write ⌞expr⌟ not ⌞(expr)⌟");

        /* Collect all tokens until ⌟ into a temporary source string,
         * wrap in parens, and re-parse so the infix rewriter fires
         * normally on the whole expression e.g. 2 + 2 -> (+ 2 2).
         * We cannot call parse_expr once because it returns after the
         * first atom and leaves  + 2 ⌟  unconsumed.                 */
        AST *uexpr = NULL;
        {
          SB tmp;
          sb_init(&tmp);
          /* p->current is already lexed; put its text in first */
          bool first_dt = true;
          size_t datum_tokens = 0;
          Token cur = p->current;
          /* Find start: rewind by re-scanning from last known safe
           * point is fragile. Instead just re-lex into SB.        */
          /* Simpler: lex tokens from p->current forward into SB,
           * stopping before TOK_UNQUOTE_CLOSE.                    */
          {
            /* cur = p->current (already consumed from lexer) */
            Token t2 = cur;
            Lexer l2 = *p->lexer; /* position AFTER cur */
            while (t2.type != TOK_UNQUOTE_CLOSE && t2.type != TOK_QUASI_CLOSE &&
                   t2.type != TOK_EOF) {
              datum_tokens++;
              if (!first_dt)
                sb_putc(&tmp, ' ');
              first_dt = false;
              if (t2.value)
                sb_puts(&tmp, t2.value);
              else if (t2.type == TOK_ARROW)
                sb_puts(&tmp, "->");
              else if (t2.type == TOK_LPAREN)
                sb_putc(&tmp, '(');
              else if (t2.type == TOK_RPAREN)
                sb_putc(&tmp, ')');
              else if (t2.type == TOK_LBRACKET)
                sb_putc(&tmp, '[');
              else if (t2.type == TOK_RBRACKET)
                sb_putc(&tmp, ']');
              free(t2.value);
              t2 = lexer_next_token(&l2);
            }
            bool has_unquote_close = t2.type == TOK_UNQUOTE_CLOSE;
            int terminator_line = t2.line;
            int terminator_column = t2.column;
            free(t2.value);
            /* l2 is positioned just after the terminator.  Restore it,
             * then synthesize the validated close token for the outer loop. */
            *p->lexer = l2;
            if (!has_unquote_close) {
              free(sb_take(&tmp));
              compiler_error_id(MON_DIAG_UNQUOTE_CLOSE_MISSING, terminator_line,
                                terminator_column,
                                "Expected ⌟ to close unquote expression");
            }
            p->current.type = TOK_UNQUOTE_CLOSE;
            p->current.value = NULL;
            p->current.line = tok.line;
            p->current.column = tok.column;
            /* p->current is now TOK_UNQUOTE_CLOSE */
          }
          char *datum_src = sb_take(&tmp);
          char *expr_src = datum_src;
          if (datum_tokens > 1) {
            SB wrapped;
            sb_init(&wrapped);
            sb_putc(&wrapped, '(');
            sb_puts(&wrapped, datum_src);
            sb_putc(&wrapped, ')');
            expr_src = sb_take(&wrapped);
            free(datum_src);
          }

          /* A single atom is parsed directly; wrapping it in parentheses
           * would turn a variable such as x into the nullary call (x).
           * Multiple tokens need a grouped source so the infix rewriter
           * parses the complete expression before the unquote close. */
          int saved_qd = g_quote_depth;
          g_quote_depth = 0;
          Lexer el;
          lexer_init(&el, expr_src);
          Parser ep;
          ep.lexer = &el;
          ep.current = lexer_next_token(&el);
          uexpr = parse_expr(&ep);
          g_quote_depth = saved_qd;
          free(expr_src);
        }

        int ue = p->current.column + 3;
        p->current = lexer_next_token(p->lexer); /* consume ⌟ */

        AST *unquote_node = ast_new_list();
        ast_list_append(unquote_node, ast_new_symbol("unquote"));
        ast_list_append(unquote_node, uexpr);
        unquote_node->line = ul;
        unquote_node->column = uc;
        unquote_node->end_column = ue;
        ast_list_append(inner, unquote_node);
        has_unquote = true;
      } else {
        g_quote_depth++;
        AST *item = parse_expr(p);

        AST *step = NULL;
        if (p->current.type == TOK_SYMBOL && p->current.value &&
            strcmp(p->current.value, ",") == 0) {
          p->current = lexer_next_token(p->lexer);
          step = parse_expr(p);
        }

        if (p->current.type == TOK_DOTDOT) {
          p->current = lexer_next_token(p->lexer);
          AST *end = NULL;
          if (p->current.type != TOK_QUASI_CLOSE &&
              p->current.type != TOK_EOF) {
            end = parse_expr(p);
          }
          item = ast_new_range(item, step, end, false);
          item->line = ql;
          item->column = qc;
        } else if (step && step->type == AST_RANGE && step->range.start &&
                   !step->range.step && !step->range.end &&
                   p->current.type == TOK_QUASI_CLOSE) {
          /* parse_expr may consume the `..` while reading the
           * step operand.  Fold that recovered tail back into the
           * stepped infinite range. */
          AST *step_value = step->range.start;
          step->range.start = NULL;
          ast_free(step);
          item = ast_new_range(item, step_value, NULL, false);
        } else if (step) {
          compiler_error_id(
              MON_DIAG_QUASIQUOTE_RANGE_COMMA_INVALID, p->current.line,
              p->current.column,
              "Unexpected ',' — did you mean a range start,step..end?");
        }

        ast_list_append(inner, item);
        g_quote_depth--;
      }
    }

    if (p->current.type != TOK_QUASI_CLOSE)
      compiler_error_id(MON_DIAG_QUASIQUOTE_CLOSE_MISSING, ql, qc,
                        "Expected ⌝ to close quasiquote");
    int qe = p->current.column + 3;
    p->current = lexer_next_token(p->lexer); /* consume ⌝ */
    inner->end_column = qe;

    AST *quoted_arg = inner;
    if (!has_unquote && inner->list.count == 1 &&
        inner->list.items[0]->type == AST_RANGE) {
      quoted_arg = inner->list.items[0];
    }

    AST *result = ast_new_list();
    ast_list_append(result,
                    ast_new_symbol(has_unquote ? "quasiquote" : "quote"));
    ast_list_append(result, quoted_arg);
    result->line = ql;
    result->column = qc;
    result->end_column = qe;
    return result;
  }

  case TOK_UNQUOTE_OPEN:
    compiler_error_id(MON_DIAG_UNQUOTE_OUTSIDE_QUASIQUOTE, tok.line, tok.column,
                      "Unquote bracket used outside of a quasiquote block");
    break;

  case TOK_QUASI_CLOSE:
    compiler_error_id(
        MON_DIAG_UNEXPECTED_QUASIQUOTE_CLOSE, tok.line, tok.column,
        "Unexpected closing corner bracket with no matching open");
    break;

  case TOK_ARROW: {
    int end_col = tok.column + 2;
    p->current = lexer_next_token(p->lexer);
    AST *ast = ast_new_symbol("->");
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }

  case TOK_LAMBDA_LIT: {
    // tok.value holds space-separated param names ("x" or "x y" etc.)
    int lam_line = tok.line;
    int lam_col = tok.column;
    p->current = lexer_next_token(p->lexer);

    // Count param names by splitting on spaces
    char *val_copy = my_strdup(tok.value);
    int param_count = 1;
    for (char *s = val_copy; *s; s++)
      if (*s == ' ')
        param_count++;
    free(val_copy);

    ASTParam *params = calloc((size_t)param_count, sizeof(ASTParam));
    char *rest = tok.value;
    for (int i = 0; i < param_count; i++) {
      char *space = strchr(rest, ' ');
      if (space)
        *space = '\0';
      char *annotation = strchr(rest, ':');
      if (annotation)
        *annotation++ = '\0';
      params[i].name = my_strdup(rest);
      params[i].type_name = annotation ? my_strdup(annotation) : NULL;
      params[i].is_rest = false;
      params[i].is_anon = false;
      if (space)
        rest = space + 1;
    }

    AST *body = parse_expr(p);

    /* A lambda body extends to the enclosing delimiter.  In particular,
     * `(lambda x. x + 3)` means `lambda x. (+ x 3)`, not
     * `(+ (lambda x. x) 3)`.  The ordinary parenthesized infix rewriter
     * cannot know this because the lambda token has already introduced a
     * binder, so fold the body-local operator chain here. */
    while (p->current.type == TOK_SYMBOL && p->current.value &&
           is_infix_operator_symbol(p->current.value)) {
      Token op = p->current;
      p->current = lexer_next_token(p->lexer);
      AST *rhs = parse_expr(p);
      AST *call = ast_new_list();
      AST *fn = ast_new_symbol(reader_normalize_infix_operator(op.value));
      fn->line = op.line;
      fn->column = op.column;
      ast_list_append(call, fn);
      ast_list_append(call, body);
      ast_list_append(call, rhs);
      call->line = body->line;
      call->column = body->column;
      call->end_column = rhs->end_column;
      body = call;
    }

    AST **body_exprs = malloc(sizeof(AST *));
    body_exprs[0] = body;

    AST *lam = ast_new_lambda(params, param_count, NULL, NULL, NULL, false,
                              body, body_exprs, 1);
    lam->line = lam_line;
    lam->column = lam_col;
    if (body->type == AST_ARRAY && body->array.element_count == 1 &&
        body->array.elements[0] &&
        body->array.elements[0]->type == AST_JUDGMENT) {
      AST *group = body;
      body = group->array.elements[0];
      free(group->array.elements);
      group->array.elements = NULL;
      group->array.element_count = 0;
      group->array.element_capacity = 0;
      ast_free(group);
      lam->lambda.body = body;
      lam->lambda.body_exprs[0] = body;
    }
    /* `lambda. body : T` judges the whole abstraction.  Since the body
     * parser necessarily sees the colon first, lift that low-precedence
     * judgment across the lambda node here. */
    if (body->type == AST_JUDGMENT && body->judgment.context &&
        body->judgment.context->type == AST_SET &&
        body->judgment.context->set.element_count == 0 &&
        !body->judgment.equal_to) {
      AST *judgment = body;
      AST *inner = judgment->judgment.expression;
      lam->lambda.body = inner;
      lam->lambda.body_exprs[0] = inner;
      judgment->judgment.expression = lam;
      judgment->line = lam_line;
      judgment->column = lam_col;
      return judgment;
    }
    return lam;
  }
  case TOK_KEYWORD: {
    int end_col =
        tok.column + (tok.value ? strlen(tok.value) : 1) + 1; // +1 for ':'
    p->current = lexer_next_token(p->lexer);
    AST *ast = ast_new_keyword(tok.value);
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = end_col;
    return ast;
  }

  case TOK_DOT: {
    /* A standalone dot is a legal symbolic constructor/function name.
     * Field access remains postfix because those TOK_DOT tokens carry
     * the adjacent field spelling in tok.value. */
    p->current = lexer_next_token(p->lexer);
    AST *ast = ast_new_symbol(".");
    ast->line = tok.line;
    ast->column = tok.column;
    ast->end_column = tok.column + 1;
    return ast;
  }

  default:
    compiler_error_id(MON_DIAG_UNEXPECTED_TOKEN_IN_EXPRESSION, tok.line,
                      tok.column, "unexpected token type: %d", tok.type);
  }
}

static bool token_is_symbol(const Token *token, const char *spelling) {
  return token && token->type == TOK_SYMBOL && token->value &&
         strcmp(token->value, spelling) == 0;
}

/* Parse the expression portion of a surface judgment up to `≡` or `:`.
 * Application is juxtaposition and the usual symbolic operators remain infix.
 * This parser is deliberately delimiter-driven: unlike an ordinary top-level
 * expression, a judgment tells us exactly where its subject ends. */
static AST *parse_judgment_term(Parser *p) {
  bool previous_judgment_mode = g_parsing_explicit_judgment_term;
  g_parsing_explicit_judgment_term = true;
  AST *term = parse_expr(p);
  if (term && term->type == AST_LIST && term->list.count == 1) {
    AST *inner = term->list.items[0];
    free(term->list.items);
    free(term);
    term = inner;
  }
  while (p->current.type != TOK_EOF && p->current.type != TOK_COLON &&
         p->current.type != TOK_RPAREN && p->current.type != TOK_RBRACKET &&
         p->current.type != TOK_RBRACE && !token_is_symbol(&p->current, "≡") &&
         !token_is_symbol(&p->current, "⊢") &&
         !token_is_symbol(&p->current, ":")) {
    if (p->current.type == TOK_SYMBOL && p->current.value &&
        is_infix_operator_symbol(p->current.value)) {
      Token op = p->current;
      p->current = lexer_next_token(p->lexer);
      AST *rhs = parse_expr(p);
      AST *call = ast_new_list();
      AST *fn = ast_new_symbol(reader_normalize_infix_operator(op.value));
      fn->line = op.line;
      fn->column = op.column;
      ast_list_append(call, fn);
      ast_list_append(call, term);
      ast_list_append(call, rhs);
      call->line = term->line;
      call->column = term->column;
      call->end_column = rhs->end_column;
      term = call;
    } else {
      AST *argument = parse_expr(p);
      AST *application = ast_new_list();
      ast_list_append(application, term);
      ast_list_append(application, argument);
      application->line = term->line;
      application->column = term->column;
      application->end_column = argument->end_column;
      term = application;
    }
  }
  g_parsing_explicit_judgment_term = previous_judgment_mode;
  return term;
}

static AST *parse_explicit_judgment(Parser *p, AST *context) {
  int line = context->line;
  int column = context->column;
  p->current = lexer_next_token(p->lexer); /* consume turnstile */
  AST *left = parse_judgment_term(p);
  AST *right = NULL;
  if (token_is_symbol(&p->current, "≡")) {
    p->current = lexer_next_token(p->lexer);
    right = parse_judgment_term(p);
  }
  AST *embedded_claim = NULL;
  /* Wisp may group an infix subject and its judgment colon into one list,
   * e.g. (+ x 5 : Int).  Recover that delimiter without changing ordinary
   * list parsing. */
  AST *claim_source = right ? right : left;
  if (p->current.type != TOK_COLON && claim_source &&
      claim_source->type == AST_LIST && claim_source->list.count >= 2) {
    size_t n = claim_source->list.count;
    AST *tail = claim_source->list.items[n - 1];
    if (tail && tail->type == AST_ARRAY && tail->array.element_count == 3) {
      AST *separator = tail->array.elements[1];
      if (separator && separator->type == AST_SYMBOL && separator->symbol &&
          strcmp(separator->symbol, ":") == 0) {
        embedded_claim = tail->array.elements[2];
        tail->array.elements[2] = NULL;
        ast_free(separator);
        tail->array.elements[1] = NULL;
        claim_source->list.items[n - 1] = tail->array.elements[0];
        tail->array.elements[0] = NULL;
        ast_free(tail);
      }
    }
  }
  if (p->current.type != TOK_COLON && claim_source &&
      claim_source->type == AST_LIST && claim_source->list.count >= 3) {
    size_t n = claim_source->list.count;
    AST *separator = claim_source->list.items[n - 2];
    if (separator && separator->type == AST_SYMBOL && separator->symbol &&
        strcmp(separator->symbol, ":") == 0) {
      embedded_claim = claim_source->list.items[n - 1];
      ast_free(separator);
      claim_source->list.count = n - 2;
    }
  }
  /* Inside a preserved Wisp form, `e : T` can arrive as the legacy
   * section encoding [e, (lambda (:) T)].  This colon is still the judgment
   * delimiter, never a function section. */
  if (!embedded_claim && p->current.type != TOK_COLON && claim_source &&
      claim_source->type == AST_LIST && claim_source->list.count > 0) {
    size_t n = claim_source->list.count;
    AST *tail = claim_source->list.items[n - 1];
    if (tail && tail->type == AST_ARRAY && tail->array.element_count == 2) {
      AST *section = tail->array.elements[1];
      if (section && section->type == AST_LAMBDA &&
          section->lambda.param_count == 1 && section->lambda.params[0].name &&
          (strcmp(section->lambda.params[0].name, ":") == 0 ||
           section->lambda.params[0].name[0] == '\0') &&
          section->lambda.body_count == 1) {
        AST *subject_tail = ast_clone(tail->array.elements[0]);
        embedded_claim = ast_clone(section->lambda.body_exprs[0]);
        ast_free(tail);
        claim_source->list.items[n - 1] = subject_tail;
      }
    }
  }
  /* Wisp's infix/judgment bridge can leave the delimiter as a standalone
   * symbol anywhere in the preserved application list.  Recover the first
   * `: Type` pair before reporting a missing delimiter. */
  if (!embedded_claim && p->current.type != TOK_COLON && claim_source &&
      claim_source->type == AST_LIST) {
    for (size_t i = 1; i + 1 < claim_source->list.count; i++) {
      AST *sep = claim_source->list.items[i];
      if (!sep || sep->type != AST_SYMBOL || !sep->symbol ||
          strcmp(sep->symbol, ":") != 0)
        continue;
      embedded_claim = claim_source->list.items[i + 1];
      ast_free(sep);
      for (size_t j = i; j + 2 < claim_source->list.count; j++)
        claim_source->list.items[j] = claim_source->list.items[j + 2];
      claim_source->list.count -= 2;
      break;
    }
  }
  /* Wisp's infix bridge preserves `e : T` as a bracketed typed atom when
   * the whole subject is parenthesized: `(+ x [3 : Int])`.  In a judgment
   * that final bracket is the claim delimiter, not an array argument. */
  if (!embedded_claim && p->current.type != TOK_COLON && claim_source &&
      claim_source->type == AST_LIST && claim_source->list.count >= 2) {
    size_t n = claim_source->list.count;
    AST *tail = claim_source->list.items[n - 1];
    if (tail && tail->type == AST_ARRAY && tail->array.element_count == 2) {
      AST *candidate = tail->array.elements[1];
      if (candidate &&
          (candidate->type == AST_SYMBOL || candidate->type == AST_LIST)) {
        embedded_claim = candidate;
        claim_source->list.items[n - 1] = tail->array.elements[0];
        tail->array.elements[0] = NULL;
        tail->array.elements[1] = NULL;
        ast_free(tail);
        claim_source->list.count = n;
      }
    }
  }
  if (p->current.type != TOK_COLON && !token_is_symbol(&p->current, ":"))
    if (!embedded_claim)
      compiler_error_id(MON_DIAG_EXPLICIT_JUDGMENT_COLON_REQUIRED,
                        p->current.line, p->current.column,
                        "Expected ':' in explicit judgment");
  AST *claimed_type = embedded_claim;
  if (!claimed_type) {
    p->current = lexer_next_token(p->lexer);
    claimed_type = parse_expr(p);
  }

  AST *judgment = ast_new_judgment(context, left, right, claimed_type);
  judgment->line = line;
  judgment->column = column;
  judgment->end_column = claimed_type->end_column;
  return judgment;
}

static bool token_is_symbol(const Token *token, const char *spelling);
static AST *parse_explicit_judgment(Parser *p, AST *context);

static AST *reader_parse_type_expression(Parser *p) {
  AST *first = parse_expr(p);
  if (!first || p->current.line != first->line)
    return first;

  AST *type = ast_new_list();
  ast_list_append(type, first);
  while (p->current.type != TOK_EOF && p->current.line == first->line &&
         p->current.type != TOK_RPAREN && p->current.type != TOK_RBRACKET &&
         p->current.type != TOK_RBRACE &&
         !(p->current.type == TOK_SYMBOL && p->current.value &&
           strcmp(p->current.value, "=") == 0)) {
    AST *part = parse_expr(p);
    if (!part)
      break;
    ast_list_append(type, part);
  }

  if (type->list.count == 1) {
    AST *single = type->list.items[0];
    free(type->list.items);
    type->list.items = NULL;
    type->list.count = 0;
    type->list.capacity = 0;
    ast_free(type);
    return single;
  }
  type->line = first->line;
  type->column = first->column;
  type->end_column = type->list.items[type->list.count - 1]->end_column;
  return type;
}

AST *parse_expr(Parser *p) {
  Token tok = p->current;
  if (g_parsing_explicit_judgment_term && tok.type == TOK_COLON) {
    p->current = lexer_next_token(p->lexer);
    AST *delimiter = ast_new_symbol(":");
    delimiter->line = tok.line;
    delimiter->column = tok.column;
    delimiter->end_column = tok.column + 1;
    return delimiter;
  }

  AST *expr_result = parse_expr_base(p);
  /* The bracket reader consumes the cons separator as syntax, not a
   * callable value. In `[head|[tail]]` the adjacent bracket starts the
   * tail; it must not become postfix indexing on the separator. */
  if (expr_result && expr_result->type == AST_SYMBOL &&
      strcmp(expr_result->symbol, "|") == 0)
    return expr_result;
  if (expr_result && expr_result->type == AST_LIST &&
      expr_result->list.count >= 3 && expr_result->list.items[0] &&
      expr_result->list.items[0]->type == AST_SYMBOL &&
      expr_result->list.items[0]->symbol &&
      strcmp(expr_result->list.items[0]->symbol, "__postfix_index") == 0) {
    AST *marker = expr_result->list.items[0];
    memmove(expr_result->list.items, expr_result->list.items + 1,
            (expr_result->list.count - 1) * sizeof(*expr_result->list.items));
    expr_result->list.count--;
    expr_result->list.is_postfix_index = true;
    ast_free(marker);
  }

  /* Judgments are expressions, not merely top-level declarations.  Keeping
   * this in parse_expr lets quotation and the Lisp macro layer receive the
   * complete structured form. */
  if (expr_result && expr_result->type == AST_SET &&
      token_is_symbol(&p->current, "⊢"))
    return parse_explicit_judgment(p, expr_result);

  /* In expression position `e : T` is evidence-producing syntax.  Typed
   * definitions are parsed earlier as declaration heads `[name : T]`, so
   * this cannot reinterpret `name : T = e`. */
  if (expr_result && !g_parsing_explicit_judgment_term &&
      p->current.type == TOK_COLON) {
    p->current = lexer_next_token(p->lexer);
    AST *claimed = reader_parse_type_expression(p);
    AST *empty_context = ast_new_set();
    AST *judgment = ast_new_judgment(empty_context, expr_result, NULL, claimed);
    judgment->line = expr_result->line;
    judgment->column = expr_result->column;
    judgment->end_column =
        claimed ? claimed->end_column : expr_result->end_column;
    return judgment;
  }

  /* Bare finite range syntax is a complete expression just like its
   * parenthesized form.  The lexer already keeps `..` separate from a
   * decimal point; consume it here before generic postfix processing. */
  if (p->current.type == TOK_DOTDOT) {
    p->current = lexer_next_token(p->lexer);
    AST *end = NULL;
    if (p->current.type != TOK_RBRACE && p->current.type != TOK_RPAREN &&
        p->current.type != TOK_RBRACKET && p->current.type != TOK_QUASI_CLOSE &&
        p->current.type != TOK_UNQUOTE_CLOSE && p->current.type != TOK_EOF)
      end = parse_expr(p);
    AST *range = ast_new_range(expr_result, NULL, end, false);
    range->line = tok.line;
    range->column = tok.column;
    range->end_column = end ? end->end_column : p->current.column;
    expr_result = range;
  }

  /* Postfix superscripts: v²³ -> (^ v 23) */
  if (p->current.type == TOK_SYMBOL && p->current.value &&
      p->current.column == expr_result->end_column) {
    int power = 0;
    bool is_super = false;
    int end_col = expr_result->end_column;

    while (p->current.type == TOK_SYMBOL && p->current.value &&
           p->current.column == end_col) {
      const char *sv = p->current.value;
      size_t sv_len = strlen(sv);
      unsigned char u0 = sv_len > 0 ? (unsigned char)sv[0] : 0;
      unsigned char u1 = sv_len > 1 ? (unsigned char)sv[1] : 0;
      unsigned char u2 = sv_len > 2 ? (unsigned char)sv[2] : 0;
      int d = -1;
      /* Map UTF-8 superscript codepoints to their integer values */
      if (u0 == 0xC2 && u1 == 0xB9)
        d = 1;
      else if (u0 == 0xC2 && u1 == 0xB2)
        d = 2;
      else if (u0 == 0xC2 && u1 == 0xB3)
        d = 3;
      else if (u0 == 0xE2 && u1 == 0x81) {
        if (u2 == 0xB0)
          d = 0;
        else if (u2 >= 0xB4 && u2 <= 0xB9)
          d = u2 - 0xB0;
      }
      if (d == -1)
        break;

      power = power * 10 + d;
      is_super = true;
      end_col += sv_len;
      p->current = lexer_next_token(p->lexer);
    }

    if (is_super) {
      AST *pow_node = ast_new_list();
      ast_list_append(pow_node, ast_new_symbol("^"));
      ast_list_append(pow_node, expr_result);
      ast_list_append(pow_node, ast_new_number((double)power, NULL));

      pow_node->line = expr_result->line;
      pow_node->column = expr_result->column;
      pow_node->end_column = end_col;
      expr_result = pow_node;
    }
  }

  /* Postfix index lowers to the collection-as-call AST shape. Source positions
   * retain the proof that this was indexing rather than an ordinary call. */
  /* Only when adjacent (no space): arr[0] yes, arr [0] no            */
  while (p->current.type == TOK_LBRACKET &&
         p->current.column == expr_result->end_column &&
         p->current.line == expr_result->line) {
    int idx_line = p->current.line;
    int idx_col = p->current.column;
    p->current = lexer_next_token(p->lexer); /* consume '[' */

    AST *index_call = ast_new_list();
    ast_list_append(index_call, expr_result);

    while (p->current.type != TOK_RBRACKET && p->current.type != TOK_EOF)
      ast_list_append(index_call, parse_expr(p));

    if (p->current.type != TOK_RBRACKET)
      compiler_error_id(MON_DIAG_POSTFIX_INDEX_CLOSE_MISSING, p->current.line,
                        p->current.column,
                        "Expected ']' to close index expression");

    int end_col = p->current.column + 1;
    p->current = lexer_next_token(p->lexer); /* consume ']' */

    index_call->line = idx_line;
    index_call->column = idx_col;
    index_call->end_column = end_col;
    index_call->list.is_postfix_index = true;
    expr_result = index_call;
  }

  ///// Function-call sugars

  /* Postfix call: expr(args...) -> (expr args...), only when adjacent (no
   * space) */
  while (p->current.type == TOK_LPAREN &&
         p->current.column == expr_result->end_column &&
         p->current.line == expr_result->line) {
    int call_line = p->current.line;
    int call_col = p->current.column;
    p->current = lexer_next_token(p->lexer); /* consume '(' */
    AST *call = ast_new_list();
    ast_list_append(call, expr_result);
    while (p->current.type != TOK_RPAREN && p->current.type != TOK_EOF)
      ast_list_append(call, parse_expr(p));
    if (p->current.type != TOK_RPAREN)
      compiler_error_id(MON_DIAG_POSTFIX_CALL_CLOSE_MISSING, p->current.line,
                        p->current.column,
                        "Expected ')' to close postfix call");
    int end_col = p->current.column + 1;
    p->current = lexer_next_token(p->lexer); /* consume ')' */
    call->line = call_line;
    call->column = call_col;
    call->end_column = end_col;
    expr_result = call;
  }

  /* Postfix dot: (expr).field.field2 */
  while (p->current.type == TOK_DOT && p->current.value) {
    const char *field = p->current.value;
    if (!field[0])
      break;
    int dot_line = p->current.line;
    int dot_col = p->current.column;
    p->current = lexer_next_token(p->lexer);
    /* Build a synthetic symbol "____postfix_dot" list:
     * represent as (dot-access expr "field") so codegen can handle it,
     * OR synthesize a combined symbol if expr is already a symbol.     */
    if (expr_result->type == AST_SYMBOL) {
      /* Merge any symbol.field into a fused string for codegen_dot_chain */
      char combined[512];
      snprintf(combined, sizeof(combined), "%s.%s", expr_result->symbol, field);
      AST *merged = ast_new_symbol(combined);
      merged->line = expr_result->line;
      merged->column = expr_result->column;
      merged->end_column = dot_col + (int)strlen(field) + 1;
      ast_free(expr_result);
      expr_result = merged;
    } else {
      /* Non-symbol base with postfix dot is method-call sugar:
       *
       *   'a'.upcase
       *
       * lowers to:
       *
       *   (upcase 'a')
       *
       * Field access on symbol bases is still represented as a fused
       * symbol above, e.g. point.x, and continues through the normal
       * dot-chain/layout path. This keeps "dot" out of the runtime
       * function namespace entirely.
       */
      AST *method_call = ast_new_list();
      AST *method_sym = ast_new_symbol(field);
      method_sym->literal_str = my_strdup("<postfix-dot-method>");

      method_sym->line = dot_line;
      method_sym->column = dot_col + 1;
      method_sym->end_column = dot_col + (int)strlen(field) + 1;

      ast_list_append(method_call, method_sym);
      ast_list_append(method_call, expr_result);

      method_call->line = dot_line;
      method_call->column = dot_col;
      method_call->end_column = dot_col + (int)strlen(field) + 1;

      expr_result = method_call;
    }
  }

  /* Assignment sugar: expr <- rhs */
  if (p->current.type == TOK_SYMBOL && p->current.value &&
      strcmp(p->current.value, "<-") == 0) {

    int arrow_line = p->current.line;
    int arrow_col = p->current.column;
    p->current = lexer_next_token(p->lexer); // consume '<-'

    AST *rhs = parse_expr(p);

    AST *set_node = ast_new_list();
    AST *set_sym = ast_new_symbol("set!");
    set_sym->literal_str = my_strdup("<-");

    ast_list_append(set_node, set_sym);
    ast_list_append(set_node, expr_result);
    ast_list_append(set_node, rhs);

    set_node->line = arrow_line;
    set_node->column = arrow_col;
    set_node->end_column = rhs->end_column;

    expr_result = set_node;
  }

  return expr_result;
}

// Helper to skip an expression without parsing it
static void skip_expr(Parser *p) {
  if (p->current.type == TOK_LPAREN) {
    p->current = lexer_next_token(p->lexer);
    int depth = 1;
    while (depth > 0 && p->current.type != TOK_EOF) {
      if (p->current.type == TOK_LPAREN)
        depth++;
      if (p->current.type == TOK_RPAREN)
        depth--;
      p->current = lexer_next_token(p->lexer);
    }
  } else if (p->current.type == TOK_LBRACKET) {
    p->current = lexer_next_token(p->lexer);
    int depth = 1;
    while (depth > 0 && p->current.type != TOK_EOF) {
      if (p->current.type == TOK_LBRACKET)
        depth++;
      if (p->current.type == TOK_RBRACKET)
        depth--;
      p->current = lexer_next_token(p->lexer);
    }
  } else if (p->current.type == TOK_LBRACE ||
             p->current.type == TOK_HASH_LBRACE) {
    /* Both {} (set) and #{} (map) close with TOK_RBRACE */
    p->current = lexer_next_token(p->lexer);
    int depth = 1;
    while (depth > 0 && p->current.type != TOK_EOF) {
      if (p->current.type == TOK_LBRACE || p->current.type == TOK_HASH_LBRACE)
        depth++;
      if (p->current.type == TOK_RBRACE)
        depth--;
      p->current = lexer_next_token(p->lexer);
    }
  } else {
    p->current = lexer_next_token(p->lexer);
  }
}

// Check if a feature is active
static bool is_feature_active(const char *feature_name) {
  return has_feature(feature_name);
}

// Parse feature blocks - #--- closes ALL nested blocks at current level
static void parse_feature_blocks(Parser *p, AST ***exprs, size_t *count,
                                 size_t *capacity, bool parent_enabled) {
  while (p->current.type == TOK_FEATURE_BEGIN) {
    // Read feature name
    p->current = lexer_next_token(p->lexer);

    if (p->current.type != TOK_KEYWORD && p->current.type != TOK_SYMBOL) {
      compiler_error_id(MON_DIAG_FEATURE_NAME_REQUIRED, p->current.line,
                        p->current.column, "Expected feature name after #+");
    }

    const char *feature_name = p->current.value;

    // Feature is only enabled if parent is also enabled (for nesting)
    bool feature_enabled = parent_enabled && is_feature_active(feature_name);

    // Skip the feature name
    p->current = lexer_next_token(p->lexer);

    // Parse content for this feature block
    while (p->current.type != TOK_EOF && p->current.type != TOK_FEATURE_END) {

      // If we hit another #+, it's a sibling block at same level
      if (p->current.type == TOK_FEATURE_BEGIN) {
        break;
      }

      if (feature_enabled) {
        AST *expr = parse_expr(p);

        if (*count >= *capacity) {
          *capacity = *capacity == 0 ? 4 : *capacity * 2;
          *exprs = realloc(*exprs, sizeof(AST *) * *capacity);
        }
        (*exprs)[(*count)++] = expr;
      } else {
        skip_expr(p);
      }
    }
  }

  // Must end with #---
  if (p->current.type != TOK_FEATURE_END) {
    compiler_error_id(MON_DIAG_FEATURE_BLOCK_CLOSE_MISSING, p->current.line,
                      p->current.column,
                      "Expected #--- to close feature block");
  }

  // Consume the #---
  p->current = lexer_next_token(p->lexer);
}

static void reader_resolve_self_constructor_calls(AST *node) {
  if (!node)
    return;

  switch (node->type) {
  case AST_LIST:
    if (g_reader_self_type_member_count == 1 && node->list.count > 0 &&
        node->list.items[0]->type == AST_SYMBOL &&
        strcmp(node->list.items[0]->symbol, "◯") == 0) {
      char *member = my_strdup(g_reader_self_type_members[0]);
      if (member) {
        free(node->list.items[0]->symbol);
        node->list.items[0]->symbol = member;
      }
    }
    if (g_reader_self_type_member_count == 1 && node->list.count > 1 &&
        node->list.items[0]->type == AST_SYMBOL &&
        strcmp(node->list.items[0]->symbol, "begin") == 0) {
      const char *member = g_reader_self_type_members[0];
      int arity = reader_layout_constructor_arity(member);
      for (size_t i = 1; arity > 0 && i < node->list.count; i++) {
        AST *head = node->list.items[i];
        if (!head || head->type != AST_SYMBOL ||
            strcmp(head->symbol, "◯") != 0 ||
            i + (size_t)arity >= node->list.count)
          continue;
        AST *call = ast_new_list();
        ast_list_append(call, ast_new_symbol(member));
        for (int arg = 0; arg < arity; arg++)
          ast_list_append(call, node->list.items[i + 1 + (size_t)arg]);
        call->line = head->line;
        call->column = head->column;
        node->list.items[i] = call;
        size_t remove_count = (size_t)arity;
        memmove(&node->list.items[i + 1],
                &node->list.items[i + 1 + remove_count],
                (node->list.count - i - remove_count - 1) *
                    sizeof(*node->list.items));
        node->list.count -= remove_count;
      }
    }
    for (size_t i = 0; i < node->list.count; i++)
      reader_resolve_self_constructor_calls(node->list.items[i]);
    break;
  case AST_ARRAY:
    for (size_t i = 0; i < node->array.element_count; i++)
      reader_resolve_self_constructor_calls(node->array.elements[i]);
    break;
  case AST_LAMBDA:
  case TOK_LAMBDA_LIT:
    for (int i = 0; i < node->lambda.body_count; i++)
      reader_resolve_self_constructor_calls(node->lambda.body_exprs[i]);
    reader_resolve_self_constructor_calls(node->lambda.pattern_match);
    break;
  case AST_PMATCH:
    for (int i = 0; i < node->pmatch.clause_count; i++) {
      ASTPMatchClause *clause = &node->pmatch.clauses[i];
      for (int j = 0; j < clause->pattern_count; j++)
        reader_resolve_self_constructor_calls(clause->patterns[j].value_expr);
      reader_resolve_self_constructor_calls(clause->body);
      for (int j = 0; j < clause->guard_count; j++) {
        reader_resolve_self_constructor_calls(clause->guard_conds[j]);
        reader_resolve_self_constructor_calls(clause->guard_bodies[j]);
      }
    }
    break;
  case AST_TESTS:
    for (int i = 0; i < node->tests.count; i++)
      reader_resolve_self_constructor_calls(node->tests.assertions[i]);
    break;
  default:
    break;
  }
}

static bool reader_generate_param_name(const char *name) {
  if (!name || !*name || strcmp(name, "_") == 0 ||
      !(isalpha((unsigned char)name[0]) || name[0] == '_'))
    return false;
  for (const unsigned char *p = (const unsigned char *)name + 1; *p; p++)
    if (!isalnum(*p) && *p != '_' && *p != '-')
      return false;
  return true;
}

static AST *reader_lower_generate_arrow(AST *node) {
  if (!node)
    return NULL;

  switch (node->type) {
  case AST_LIST:
    for (size_t i = 0; i < node->list.count; i++)
      node->list.items[i] = reader_lower_generate_arrow(node->list.items[i]);
    if (node->list.count < 3 || !node->list.items[0] ||
        node->list.items[0]->type != AST_SYMBOL ||
        strcmp(node->list.items[0]->symbol, "generate") != 0 ||
        !node->list.items[1] || node->list.items[1]->type != AST_ARRAY)
      return node;

    /* Wisp can split an inline two-coordinate arrow at the operator scanner:
     * `r c -> body` arrives as `(> r (- c) body)`. That tree is not a valid
     * comparison application (it has three operands), and the only source
     * form owned by this primitive with that structure is its callback sugar.
     * Recover the callback structurally before type inference. */
    if (node->list.count == 3 && node->list.items[2] &&
        node->list.items[2]->type == AST_LIST) {
      AST *broken = node->list.items[2];
      if (broken->list.count == 4 && broken->list.items[0] &&
          broken->list.items[0]->type == AST_SYMBOL &&
          strcmp(broken->list.items[0]->symbol, ">") == 0 &&
          broken->list.items[1] && broken->list.items[1]->type == AST_SYMBOL &&
          broken->list.items[2] && broken->list.items[2]->type == AST_LIST &&
          broken->list.items[2]->list.count == 2 &&
          broken->list.items[2]->list.items[0] &&
          broken->list.items[2]->list.items[0]->type == AST_SYMBOL &&
          strcmp(broken->list.items[2]->list.items[0]->symbol, "-") == 0 &&
          broken->list.items[2]->list.items[1] &&
          broken->list.items[2]->list.items[1]->type == AST_SYMBOL &&
          reader_generate_param_name(broken->list.items[1]->symbol) &&
          reader_generate_param_name(
              broken->list.items[2]->list.items[1]->symbol)) {
        ASTParam *params = calloc(2, sizeof(*params));
        AST **body_exprs = malloc(sizeof(*body_exprs));
        if (!params || !body_exprs) {
          free(params);
          free(body_exprs);
          return node;
        }
        params[0].name = strdup(broken->list.items[1]->symbol);
        params[1].name = strdup(broken->list.items[2]->list.items[1]->symbol);
        if (!params[0].name || !params[1].name ||
            strcmp(params[0].name, params[1].name) == 0) {
          free(params[0].name);
          free(params[1].name);
          free(params);
          free(body_exprs);
          return node;
        }
        body_exprs[0] = broken->list.items[3];
        broken->list.items[3] = NULL;
        AST *callback = ast_new_lambda(params, 2, NULL, NULL, NULL, false,
                                       body_exprs[0], body_exprs, 1);
        AST *lowered = ast_new_list();
        AST *head = node->list.items[0];
        AST *shape = node->list.items[1];
        if (!callback || !lowered) {
          ast_free(callback);
          ast_free(lowered);
          node->list.items[0] = head;
          node->list.items[1] = shape;
          return node;
        }
        node->list.items[0] = NULL;
        node->list.items[1] = NULL;
        node->list.items[2] = NULL;
        ast_list_append(lowered, head);
        ast_list_append(lowered, shape);
        ast_list_append(lowered, callback);
        lowered->line = node->line;
        lowered->column = node->column;
        lowered->end_column = node->end_column;
        ast_free(node);
        return lowered;
      }
    }

    for (size_t arrow = 3; arrow < node->list.count; arrow++) {
      AST *arrow_node = node->list.items[arrow];
      if (!arrow_node || arrow_node->type != AST_SYMBOL ||
          strcmp(arrow_node->symbol, "->") != 0)
        continue;
      size_t parameter_count = arrow - 2;
      size_t body_count = node->list.count - arrow - 1;
      if (!parameter_count || !body_count)
        return node;

      ASTParam *params = calloc(parameter_count, sizeof(*params));
      if (!params)
        return node;
      bool valid = true;
      for (size_t i = 0; i < parameter_count; i++) {
        AST *parameter = node->list.items[i + 2];
        if (!parameter || parameter->type != AST_SYMBOL ||
            !reader_generate_param_name(parameter->symbol)) {
          valid = false;
          break;
        }
        for (size_t previous = 0; previous < i; previous++)
          if (strcmp(params[previous].name, parameter->symbol) == 0) {
            valid = false;
            break;
          }
        if (!valid)
          break;
        params[i].name = strdup(parameter->symbol);
        if (!params[i].name) {
          valid = false;
          break;
        }
      }
      if (!valid) {
        for (size_t i = 0; i < parameter_count; i++)
          free(params[i].name);
        free(params);
        return node;
      }

      AST *body = NULL;
      if (body_count == 1) {
        body = node->list.items[arrow + 1];
        node->list.items[arrow + 1] = NULL;
      } else {
        body = ast_new_list();
        if (!body) {
          for (size_t i = 0; i < parameter_count; i++)
            free(params[i].name);
          free(params);
          return node;
        }
        for (size_t i = arrow + 1; i < node->list.count; i++) {
          ast_list_append(body, node->list.items[i]);
          node->list.items[i] = NULL;
        }
      }
      AST **body_exprs = malloc(sizeof(*body_exprs));
      if (!body_exprs) {
        ast_free(body);
        for (size_t i = 0; i < parameter_count; i++)
          free(params[i].name);
        free(params);
        return node;
      }
      body_exprs[0] = body;
      AST *callback = ast_new_lambda(params, (int)parameter_count, NULL, NULL,
                                     NULL, false, body, body_exprs, 1);
      callback->line = arrow_node->line;
      callback->column = arrow_node->column;

      AST *lowered = ast_new_list();
      ast_list_append(lowered, node->list.items[0]);
      ast_list_append(lowered, node->list.items[1]);
      ast_list_append(lowered, callback);
      lowered->line = node->line;
      lowered->column = node->column;
      lowered->end_column = node->end_column;

      for (size_t i = 2; i < node->list.count; i++)
        ast_free(node->list.items[i]);
      free(node->list.items);
      node->list.items = NULL;
      node->list.count = 0;
      ast_free_shell(node);
      return lowered;
    }
    return node;
  case AST_ARRAY:
    for (size_t i = 0; i < node->array.element_count; i++)
      node->array.elements[i] =
          reader_lower_generate_arrow(node->array.elements[i]);
    return node;
  case AST_LAMBDA:
    for (int i = 0; i < node->lambda.body_count; i++)
      node->lambda.body_exprs[i] =
          reader_lower_generate_arrow(node->lambda.body_exprs[i]);
    node->lambda.body =
        node->lambda.body_count
            ? node->lambda.body_exprs[node->lambda.body_count - 1]
            : NULL;
    return node;
  case AST_TESTS:
    for (int i = 0; i < node->tests.count; i++)
      node->tests.assertions[i] =
          reader_lower_generate_arrow(node->tests.assertions[i]);
    return node;
  default:
    return node;
  }
}

void reader_normalize_toplevel_modifiers(ASTList *list) {
  if (!list)
    return;

  size_t i = 0;
  while (i < list->count) {
    AST *node = list->exprs[i];
    if (node && node->type == AST_SYMBOL &&
        strcmp(node->symbol, "primitive") == 0 && i + 1 < list->count) {
      AST *declaration = list->exprs[i + 1];
      AST *primitive = NULL;
      size_t span = 2;
      if (declaration && declaration->type == AST_JUDGMENT) {
        primitive = declaration;
      } else if (declaration && declaration->type == AST_ARRAY) {
        if (declaration->array.element_count == 1 &&
            declaration->array.elements[0] &&
            declaration->array.elements[0]->type == AST_JUDGMENT) {
          primitive = declaration->array.elements[0];
        } else if (declaration->array.element_count == 2 &&
                   declaration->array.elements[0] &&
                   declaration->array.elements[0]->type == AST_SYMBOL &&
                   strcmp(declaration->array.elements[0]->symbol, "_") == 0 &&
                   declaration->array.elements[1] &&
                   declaration->array.elements[1]->type == AST_JUDGMENT) {
          AST *underscore = declaration->array.elements[0];
          AST *judgment = declaration->array.elements[1];
          AST *operator_name = judgment->judgment.expression;
          if (operator_name && operator_name->type == AST_SYMBOL &&
              operator_name->symbol &&
              operator_name->line == underscore->line &&
              operator_name->column == underscore->column + 1) {
            size_t name_length = strlen(operator_name->symbol);
            char *combined_name = malloc(name_length + 2);
            if (!combined_name)
              return;
            combined_name[0] = '_';
            memcpy(combined_name + 1, operator_name->symbol, name_length + 1);
            free(operator_name->symbol);
            operator_name->symbol = combined_name;
            primitive = judgment;
          }
        }
        if (primitive)
          declaration->array.elements[declaration->array.element_count - 1] =
              NULL;
      } else if (declaration && declaration->type == AST_SYMBOL &&
                 strcmp(declaration->symbol, "_") == 0 && i + 2 < list->count) {
        AST *operator_declaration = list->exprs[i + 2];
        AST *operator_name =
            operator_declaration && operator_declaration->type == AST_JUDGMENT
                ? operator_declaration->judgment.expression
                : NULL;
        if (operator_name && operator_name->type == AST_SYMBOL &&
            operator_name->symbol && operator_name->line == declaration->line &&
            operator_name->column == declaration->column + 1) {
          size_t name_length = strlen(operator_name->symbol);
          char *combined_name = malloc(name_length + 2);
          if (!combined_name)
            return;
          combined_name[0] = '_';
          memcpy(combined_name + 1, operator_name->symbol, name_length + 1);
          free(operator_name->symbol);
          operator_name->symbol = combined_name;
          primitive = operator_declaration;
          span = 3;
        }
      }
      if (primitive) {
        primitive->is_primitive = true;
        for (size_t removed = i; removed < i + span; removed++)
          if (list->exprs[removed] != primitive)
            ast_free(list->exprs[removed]);
        list->exprs[i] = primitive;
        memmove(&list->exprs[i + 1], &list->exprs[i + span],
                (list->count - i - span) * sizeof(*list->exprs));
        list->count -= span - 1;
        continue;
      }
    }
    if (!node || node->type != AST_LIST || node->list.count != 2 ||
        !node->list.items[0] || node->list.items[0]->type != AST_SYMBOL ||
        strcmp(node->list.items[0]->symbol, "opaque") != 0) {
      i++;
      continue;
    }

    AST *definition = node->list.items[1];
    if (!definition || definition->type != AST_LIST ||
        definition->list.count < 3 || !definition->list.items[0] ||
        definition->list.items[0]->type != AST_SYMBOL ||
        strcmp(definition->list.items[0]->symbol, "define") != 0) {
      i++;
      continue;
    }

    definition->is_opaque = true;
    node->list.items[1] = NULL;
    ast_free(node);
    list->exprs[i] = definition;
    i++;
  }
}

ASTList parse_all(const char *source) {
  Lexer lex;
  lexer_init(&lex, source);

  ASTList list = {0};
  list.exprs = NULL;
  list.count = 0;
  size_t capacity = 0;

  Parser p;
  parser_init(&p, &lex);

  while (p.current.type != TOK_EOF) {
    if (p.current.type == TOK_FEATURE_BEGIN) {
      parse_feature_blocks(&p, &list.exprs, &list.count, &capacity, true);
    } else {
      AST *expr = parse_expr(&p);

      if (list.count >= capacity) {
        size_t next_capacity = capacity == 0 ? 4 : capacity * 2;
        AST **grown = realloc(list.exprs, sizeof(AST *) * next_capacity);
        if (!grown) {
          free(list.exprs);
          list.exprs = NULL;
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                          "out of memory while growing parsed expressions");
        }
        list.exprs = grown;
        capacity = next_capacity;
      }
      list.exprs[list.count++] = expr;
    }
    /* Drain any pending defines emitted by layout where blocks */
    while (g_pending_define_count > 0) {
      AST *pending = g_pending_defines[--g_pending_define_count];
      if (list.count >= capacity) {
        size_t next_capacity = capacity == 0 ? 4 : capacity * 2;
        AST **grown = realloc(list.exprs, sizeof(AST *) * next_capacity);
        if (!grown) {
          free(list.exprs);
          list.exprs = NULL;
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                          "out of memory while growing parsed expressions");
        }
        list.exprs = grown;
        capacity = next_capacity;
      }
      list.exprs[list.count++] = pending;
    }
    if (g_pending_define_count == 0 && g_pending_defines) {
      free(g_pending_defines);
      g_pending_defines = NULL;
    }
  }

  reader_normalize_toplevel_modifiers(&list);

  for (size_t i = 0; i < list.count; i++)
    list.exprs[i] = reader_lower_generate_arrow(list.exprs[i]);

  register_function_arities_and_aliases(list.exprs, list.count);
  reader_qualify_module_methods(list.exprs, list.count);
  for (size_t i = 0; i < list.count; i++)
    rewrite_function_alias_calls(list.exprs[i]);

  if (g_reader_self_type_member_count == 1) {
    for (size_t i = 0; i < list.count; i++)
      reader_resolve_self_constructor_calls(list.exprs[i]);
  }

  return list;
}

/// String builder

void sb_init(SB *b) {
  if (!b)
    return;
  b->data = malloc(256);
  b->len = 0;
  b->cap = b->data ? 256 : 0;
  b->failed = b->data == NULL;
  if (b->data)
    b->data[0] = '\0';
}
void sb_free(SB *b) { free(b->data); }
char *sb_take(SB *b) {
  if (!b || !b->data)
    return strdup("");
  char *r = b->data;
  b->data = NULL;
  b->len = 0;
  b->cap = 0;
  return r;
}

void sb_putc(SB *b, char c) {
  if (!b || b->failed || !b->data)
    return;
  if (b->len + 1 >= b->cap) {
    size_t capacity = b->cap * 2;
    char *grown = realloc(b->data, capacity);
    if (!grown) {
      b->failed = true;
      return;
    }
    b->data = grown;
    b->cap = capacity;
  }
  b->data[b->len++] = c;
  b->data[b->len] = '\0';
}

void sb_puts(SB *b, const char *s) {
  if (!b || !s || b->failed || !b->data)
    return;
  size_t l = strlen(s);
  while (b->len + l + 1 >= b->cap) {
    size_t capacity = b->cap * 2;
    char *grown = realloc(b->data, capacity);
    if (!grown) {
      b->failed = true;
      return;
    }
    b->data = grown;
    b->cap = capacity;
  }
  memcpy(b->data + b->len, s, l + 1);
  b->len += l;
}

/// AST -> JSON

static void json_escape(SB *b, const char *s) {
  sb_putc(b, '"');
  for (; *s; s++) {
    switch (*s) {
    case '"':
      sb_puts(b, "\\\"");
      break;
    case '\\':
      sb_puts(b, "\\\\");
      break;
    case '\n':
      sb_puts(b, "\\n");
      break;
    case '\r':
      sb_puts(b, "\\r");
      break;
    case '\t':
      sb_puts(b, "\\t");
      break;
    default:
      if ((unsigned char)*s < 0x20) {
        char buf[7];
        snprintf(buf, sizeof(buf), "\\u%04x", (unsigned char)*s);
        sb_puts(b, buf);
      } else {
        sb_putc(b, *s);
      }
      break;
    }
  }
  sb_putc(b, '"');
}

static void json_loc(SB *b, AST *a) {
  char buf[64];
  snprintf(buf, sizeof(buf), "\"line\":%d,\"col\":%d", a->line, a->column);
  sb_puts(b, buf);
}

static void ast_to_json_sb(SB *b, AST *ast);

static void json_pattern(SB *b, ASTPattern *p) {
  sb_puts(b, "{\"kind\":");
  switch (p->kind) {
  case PAT_WILDCARD:
    sb_puts(b, "\"wildcard\"");
    break;
  case PAT_VAR:
    sb_puts(b, "\"var\",\"name\":");
    json_escape(b, p->var_name ? p->var_name : "");
    break;
  case PAT_LITERAL_INT:
    sb_puts(b, "\"literal_int\",\"value\":");
    {
      char buf[32];
      snprintf(buf, sizeof(buf), "%lld", (long long)p->lit_value);
      sb_puts(b, buf);
    }
    break;
  case PAT_RANGE_INT:
    sb_puts(b, "\"range_int\",\"start\":");
    {
      char buf[32];
      snprintf(buf, sizeof(buf), "%lld", (long long)p->lit_value);
      sb_puts(b, buf);
    }
    sb_puts(b, ",\"end\":");
    {
      char buf[32];
      snprintf(buf, sizeof(buf), "%lld", (long long)p->range_end);
      sb_puts(b, buf);
    }
    break;
  case PAT_LITERAL_FLOAT:
    sb_puts(b, "\"literal_float\",\"value\":");
    {
      char buf[32];
      snprintf(buf, sizeof(buf), "%g", p->lit_value);
      sb_puts(b, buf);
    }
    break;
  case PAT_LITERAL_NIL:
    sb_puts(b, "\"literal_nil\"");
    break;
  case PAT_LIST_EMPTY:
    sb_puts(b, "\"list_empty\"");
    break;
  case PAT_LIST:
    sb_puts(b, "\"list\",\"elements\":[");
    for (int i = 0; i < p->element_count; i++) {
      if (i)
        sb_putc(b, ',');
      json_pattern(b, &p->elements[i]);
    }
    sb_puts(b, "]");
    if (p->tail) {
      sb_puts(b, ",\"tail\":");
      json_pattern(b, p->tail);
    }
    break;
  case PAT_CONSTRUCTOR:
    sb_puts(b, "\"constructor\",\"name\":");
    json_escape(b, p->var_name ? p->var_name : "");
    if (p->ctor_field_count > 0) {
      sb_puts(b, ",\"fields\":[");
      for (int i = 0; i < p->ctor_field_count; i++) {
        if (i)
          sb_putc(b, ',');
        json_pattern(b, &p->ctor_fields[i]);
      }
      sb_puts(b, "]");
    }
    break;
  case PAT_LITERAL_STRING:
    sb_puts(b, "\"literal_string\",\"value\":");
    json_escape(b, p->var_name ? p->var_name : "");
    break;
  case PAT_VALUE_EXPR:
    sb_puts(b, "\"value_expr\",\"expression\":");
    ast_to_json_sb(b, p->value_expr);
    break;
  }
  sb_putc(b, '}');
}

static void ast_to_json_sb(SB *b, AST *ast) {
  if (!ast) {
    sb_puts(b, "null");
    return;
  }

  sb_puts(b, "{");
  json_loc(b, ast);
  if (ast->syntax_context) {
    sb_puts(b, ",\"syntax_context\":");
    json_escape(b, ast->syntax_context);
  }
  sb_puts(b, ",\"type\":");

  switch (ast->type) {

  case AST_NUMBER:
    sb_puts(b, "\"number\",\"value\":");
    if (ast->literal_str)
      json_escape(b, ast->literal_str);
    else {
      char buf[64];
      snprintf(buf, sizeof(buf), "%g", ast->number);
      sb_puts(b, buf);
    }
    break;

  case AST_SYMBOL:
    sb_puts(b, "\"symbol\",\"name\":");
    json_escape(b, ast->symbol ? ast->symbol : "");
    break;

  case AST_STRING:
    sb_puts(b, "\"string\",\"value\":");
    json_escape(b, ast->string ? ast->string : "");
    break;

  case AST_PATH:
    sb_puts(b, "\"path\",\"value\":");
    json_escape(b, ast->string ? ast->string : "");
    break;

  case AST_CHAR: {
    char buf[3] = {ast->character, 0};
    sb_puts(b, "\"char\",\"value\":");
    json_escape(b, buf);
    break;
  }

  case AST_KEYWORD:
    sb_puts(b, "\"keyword\",\"name\":");
    json_escape(b, ast->keyword ? ast->keyword : "");
    break;

  case AST_RATIO: {
    char buf[64];
    snprintf(buf, sizeof(buf),
             "\"ratio\",\"numerator\":%lld,\"denominator\":%lld",
             ast->ratio.numerator, ast->ratio.denominator);
    sb_puts(b, buf);
    break;
  }

  case AST_LIST:
    sb_puts(b, "\"list\"");
    if (ast->list.is_postfix_index)
      sb_puts(b, ",\"postfix_index\":true");
    sb_puts(b, ",\"items\":[");
    for (size_t i = 0; i < ast->list.count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->list.items[i]);
    }
    sb_puts(b, "]");
    break;

  case AST_JUDGMENT:
    sb_puts(b, "\"judgment\",\"context\":");
    ast_to_json_sb(b, ast->judgment.context);
    sb_puts(b, ",\"expression\":");
    ast_to_json_sb(b, ast->judgment.expression);
    sb_puts(b, ",\"equal_to\":");
    ast_to_json_sb(b, ast->judgment.equal_to);
    sb_puts(b, ",\"claimed_type\":");
    ast_to_json_sb(b, ast->judgment.claimed_type);
    break;

  case AST_ARRAY: {
    sb_puts(b, "\"array\"");
    sb_puts(b, ",\"is_heap\":");
    sb_puts(b, ast->array.is_heap ? "true" : "false");
    if (ast->array.is_matrix)
      sb_puts(b, ",\"is_matrix\":true");
    if (ast->array.is_vector)
      sb_puts(b, ",\"is_vector\":true");
    sb_puts(b, ",\"elements\":[");
    for (size_t i = 0; i < ast->array.element_count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->array.elements[i]);
    }
    sb_puts(b, "]");
    break;
  }

  case AST_SET:
    sb_puts(b, "\"set\",\"elements\":[");
    for (size_t i = 0; i < ast->set.element_count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->set.elements[i]);
    }
    sb_puts(b, "]");
    break;

  case AST_TYPE_SET:
    sb_puts(b, "\"type_set\",\"name\":");
    json_escape(b, ast->type_set.name ? ast->type_set.name : "");
    sb_puts(b, ",\"members\":[");
    for (size_t i = 0; i < ast->type_set.member_count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->type_set.members[i]);
    }
    sb_puts(b, "]");
    break;

  case AST_MAP:
    sb_puts(b, "\"map\",\"entries\":[");
    for (size_t i = 0; i < ast->map.count; i++) {
      if (i)
        sb_putc(b, ',');
      sb_puts(b, "{\"key\":");
      ast_to_json_sb(b, ast->map.keys[i]);
      sb_puts(b, ",\"val\":");
      ast_to_json_sb(b, ast->map.vals[i]);
      sb_putc(b, '}');
    }
    sb_puts(b, "]");
    break;

  case AST_LAMBDA:
    sb_puts(b, "\"lambda\",\"params\":[");
    for (int i = 0; i < ast->lambda.param_count; i++) {
      if (i)
        sb_putc(b, ',');
      sb_puts(b, "{\"name\":");
      json_escape(b,
                  ast->lambda.params[i].name ? ast->lambda.params[i].name : "");
      if (ast->lambda.params[i].type_name) {
        sb_puts(b, ",\"type\":");
        json_escape(b, ast->lambda.params[i].type_name);
      }
      if (ast->lambda.params[i].is_rest)
        sb_puts(b, ",\"rest\":true");
      if (ast->lambda.params[i].is_anon)
        sb_puts(b, ",\"anon\":true");
      sb_putc(b, '}');
    }
    sb_puts(b, "]");
    if (ast->lambda.return_type) {
      sb_puts(b, ",\"return_type\":");
      json_escape(b, ast->lambda.return_type);
    }
    if (ast->lambda.docstring) {
      sb_puts(b, ",\"docstring\":");
      json_escape(b, ast->lambda.docstring);
    }
    if (ast->lambda.naked)
      sb_puts(b, ",\"naked\":true");
    sb_puts(b, ",\"body\":[");
    for (int i = 0; i < ast->lambda.body_count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->lambda.body_exprs[i]);
    }
    sb_puts(b, "]");
    break;

  case AST_RANGE:
    sb_puts(b, "\"range\"");
    sb_puts(b, ",\"is_array\":");
    sb_puts(b, ast->range.is_array ? "true" : "false");
    sb_puts(b, ",\"start\":");
    ast_to_json_sb(b, ast->range.start);
    if (ast->range.step) {
      sb_puts(b, ",\"step\":");
      ast_to_json_sb(b, ast->range.step);
    }
    if (ast->range.end) {
      sb_puts(b, ",\"end\":");
      ast_to_json_sb(b, ast->range.end);
    }
    break;

  case AST_ADDRESS_OF:
    sb_puts(b, "\"address_of\",\"operand\":");
    ast_to_json_sb(b, ast->list.items[0]);
    break;

  case AST_REFINEMENT:
    sb_puts(b, "\"refinement\"");
    if (ast->refinement.name) {
      sb_puts(b, ",\"name\":");
      json_escape(b, ast->refinement.name);
    }
    if (ast->refinement.var) {
      sb_puts(b, ",\"var\":");
      json_escape(b, ast->refinement.var);
    }
    if (ast->refinement.base_type) {
      sb_puts(b, ",\"base_type\":");
      json_escape(b, ast->refinement.base_type);
    }
    if (ast->refinement.type_parameter_count > 0) {
      sb_puts(b, ",\"type_parameters\":[");
      for (size_t i = 0; i < ast->refinement.type_parameter_count; i++) {
        if (i)
          sb_putc(b, ',');
        json_escape(b, ast->refinement.type_parameters[i]);
      }
      sb_putc(b, ']');
    }
    if (ast->refinement.predicate) {
      sb_puts(b, ",\"predicate\":");
      ast_to_json_sb(b, ast->refinement.predicate);
    }
    if (ast->refinement.docstring) {
      sb_puts(b, ",\"docstring\":");
      json_escape(b, ast->refinement.docstring);
    }
    break;

  case AST_LAYOUT:
    sb_puts(b, "\"layout\",\"name\":");
    json_escape(b, ast->layout.name ? ast->layout.name : "");
    sb_puts(b, ",\"fields\":[");
    for (int i = 0; i < ast->layout.field_count; i++) {
      if (i)
        sb_putc(b, ',');
      ASTLayoutField *f = &ast->layout.fields[i];
      sb_puts(b, "{\"name\":");
      json_escape(b, f->name ? f->name : "");
      if (f->is_array) {
        sb_puts(b, ",\"is_array\":true,\"array_elem\":");
        json_escape(b, f->array_elem ? f->array_elem : "");
        char buf[32];
        snprintf(buf, sizeof(buf), ",\"array_size\":%d", f->array_size);
        sb_puts(b, buf);
      } else {
        sb_puts(b, ",\"type\":");
        json_escape(b, f->type_name ? f->type_name : "");
      }
      sb_putc(b, '}');
    }
    sb_puts(b, "]");
    if (ast->layout.packed)
      sb_puts(b, ",\"packed\":true");
    if (ast->layout.align) {
      char buf[32];
      snprintf(buf, sizeof(buf), ",\"align\":%d", ast->layout.align);
      sb_puts(b, buf);
    }
    break;

  case AST_DATA:
    sb_puts(b, "\"data\",\"name\":");
    json_escape(b, ast->data.name ? ast->data.name : "");
    if (ast->data.kind_signature) {
      sb_puts(b, ",\"kind\":");
      json_escape(b, ast->data.kind_signature);
    }
    if (ast->data.type_operator_name) {
      sb_puts(b, ",\"operator\":");
      json_escape(b, ast->data.type_operator_name);
    }
    sb_puts(b, ",\"constructors\":[");
    for (int i = 0; i < ast->data.constructor_count; i++) {
      if (i)
        sb_putc(b, ',');
      ASTDataConstructor *ct = &ast->data.constructors[i];
      sb_puts(b, "{\"name\":");
      json_escape(b, ct->name ? ct->name : "");
      if (ct->type_signature) {
        sb_puts(b, ",\"signature\":");
        json_escape(b, ct->type_signature);
      }
      if (ct->result_type) {
        sb_puts(b, ",\"result\":");
        json_escape(b, ct->result_type);
      }
      sb_puts(b, ",\"fields\":[");
      for (int j = 0; j < ct->field_count; j++) {
        if (j)
          sb_putc(b, ',');
        json_escape(b, ct->field_types[j] ? ct->field_types[j] : "");
      }
      sb_puts(b, "]}");
    }
    sb_puts(b, "]");
    if (ast->data.deriving_count > 0) {
      sb_puts(b, ",\"deriving\":[");
      for (int i = 0; i < ast->data.deriving_count; i++) {
        if (i)
          sb_putc(b, ',');
        json_escape(b, ast->data.deriving[i] ? ast->data.deriving[i] : "");
      }
      sb_puts(b, "]");
    }
    break;

  case AST_PMATCH:
    sb_puts(b, "\"pmatch\",\"clauses\":[");
    for (int i = 0; i < ast->pmatch.clause_count; i++) {
      if (i)
        sb_putc(b, ',');
      ASTPMatchClause *cl = &ast->pmatch.clauses[i];
      sb_puts(b, "{\"patterns\":[");
      for (int j = 0; j < cl->pattern_count; j++) {
        if (j)
          sb_putc(b, ',');
        json_pattern(b, &cl->patterns[j]);
      }
      sb_puts(b, "],\"body\":");
      ast_to_json_sb(b, cl->body);
      sb_putc(b, '}');
    }
    sb_puts(b, "]");
    break;

  case AST_CLASS:
    sb_puts(b, "\"class\",\"name\":");
    json_escape(b, ast->class_decl.name ? ast->class_decl.name : "");
    sb_puts(b, ",\"type_var\":");
    json_escape(b, ast->class_decl.type_var ? ast->class_decl.type_var : "");
    if (ast->class_decl.superclass_count > 0) {
      sb_puts(b, ",\"superclasses\":[");
      for (int i = 0; i < ast->class_decl.superclass_count; i++) {
        if (i)
          sb_putc(b, ',');
        sb_puts(b, "{\"name\":");
        json_escape(b, ast->class_decl.superclass_names[i]
                           ? ast->class_decl.superclass_names[i]
                           : "");
        sb_puts(b, ",\"type_var\":");
        json_escape(b, ast->class_decl.superclass_type_vars[i]
                           ? ast->class_decl.superclass_type_vars[i]
                           : "");
        sb_putc(b, '}');
      }
      sb_puts(b, "]");
    }
    if (ast->class_decl.assoc_count > 0) {
      sb_puts(b, ",\"assoc_types\":[");
      for (int i = 0; i < ast->class_decl.assoc_count; i++) {
        if (i)
          sb_putc(b, ',');
        json_escape(b, ast->class_decl.assoc_types[i]);
      }
      sb_puts(b, "]");
      sb_puts(b, ",\"assoc_kinds\":[");
      for (int i = 0; i < ast->class_decl.assoc_count; i++) {
        if (i)
          sb_putc(b, ',');
        json_escape(b, ast->class_decl.assoc_kinds &&
                               ast->class_decl.assoc_kinds[i]
                           ? ast->class_decl.assoc_kinds[i]
                           : "");
      }
      sb_puts(b, "]");
    }
    sb_puts(b, ",\"methods\":[");
    for (int i = 0; i < ast->class_decl.method_count; i++) {
      if (i)
        sb_putc(b, ',');
      sb_puts(b, "{\"name\":");
      json_escape(b, ast->class_decl.method_names[i]
                         ? ast->class_decl.method_names[i]
                         : "");
      sb_puts(b, ",\"type\":");
      json_escape(b, ast->class_decl.method_types[i]
                         ? ast->class_decl.method_types[i]
                         : "");
      sb_putc(b, '}');
    }
    sb_puts(b, "]");
    if (ast->class_decl.default_count > 0) {
      sb_puts(b, ",\"defaults\":[");
      for (int i = 0; i < ast->class_decl.default_count; i++) {
        if (i)
          sb_putc(b, ',');
        sb_puts(b, "{\"name\":");
        json_escape(b, ast->class_decl.default_names[i]
                           ? ast->class_decl.default_names[i]
                           : "");
        sb_puts(b, ",\"body\":");
        ast_to_json_sb(b, ast->class_decl.default_bodies[i]);
        sb_putc(b, '}');
      }
      sb_puts(b, "]");
    }
    if (ast->class_decl.law_count > 0) {
      sb_puts(b, ",\"laws\":[");
      for (int i = 0; i < ast->class_decl.law_count; i++) {
        if (i)
          sb_putc(b, ',');
        AST *law = ast->class_decl.law_bodies[i];
        sb_puts(b, "{\"name\":");
        json_escape(b, ast->class_decl.law_names[i]
                           ? ast->class_decl.law_names[i]
                           : "");
        sb_puts(b, ",\"type\":");
        json_escape(b, ast->class_decl.law_types[i]
                           ? ast->class_decl.law_types[i]
                           : "");
        sb_puts(b, ",\"parameters\":[");
        if (law && law->type == AST_LAMBDA) {
          for (int j = 0; j < law->lambda.param_count; j++) {
            if (j)
              sb_putc(b, ',');
            json_escape(b, law->lambda.params[j].name
                               ? law->lambda.params[j].name
                               : "");
          }
        }
        sb_puts(b, "],\"body\":");
        if (law && law->type == AST_LAMBDA)
          ast_to_json_sb(b, law->lambda.body);
        else
          sb_puts(b, "null");
        sb_putc(b, '}');
      }
      sb_puts(b, "]");
    }
    break;

  case AST_INSTANCE:
    sb_puts(b, "\"instance\",\"class\":");
    json_escape(b, ast->instance_decl.class_name ? ast->instance_decl.class_name
                                                 : "");
    sb_puts(b, ",\"type\":");
    json_escape(b, ast->instance_decl.type_name ? ast->instance_decl.type_name
                                                : "");
    if (ast->instance_decl.assoc_count > 0) {
      sb_puts(b, ",\"assoc_types\":[");
      for (int i = 0; i < ast->instance_decl.assoc_count; i++) {
        if (i)
          sb_putc(b, ',');
        sb_puts(b, "{\"name\":");
        json_escape(b, ast->instance_decl.assoc_names[i]);
        sb_puts(b, ",\"value\":");
        json_escape(b, ast->instance_decl.assoc_values[i]);
        sb_putc(b, '}');
      }
      sb_puts(b, "]");
    }
    sb_puts(b, ",\"methods\":[");
    for (int i = 0; i < ast->instance_decl.method_count; i++) {
      if (i)
        sb_putc(b, ',');
      sb_puts(b, "{\"name\":");
      json_escape(b, ast->instance_decl.method_names[i]
                         ? ast->instance_decl.method_names[i]
                         : "");
      sb_puts(b, ",\"body\":");
      ast_to_json_sb(b, ast->instance_decl.method_bodies[i]);
      sb_putc(b, '}');
    }
    sb_puts(b, "]");
    break;

  case AST_ASM:
    sb_puts(b, "\"asm\",\"instructions\":[");
    for (size_t i = 0; i < ast->asm_block.instruction_count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->asm_block.instructions[i]);
    }
    sb_puts(b, "]");
    break;

  case AST_TESTS:
    sb_puts(b, "\"tests\",\"assertions\":[");
    for (int i = 0; i < ast->tests.count; i++) {
      if (i)
        sb_putc(b, ',');
      ast_to_json_sb(b, ast->tests.assertions[i]);
    }
    sb_puts(b, "]");
    break;

  default:
    sb_puts(b, "\"unknown\"");
    break;
  }

  sb_putc(b, '}');
}

char *ast_to_json(AST *ast) {
  SB b;
  sb_init(&b);
  ast_to_json_sb(&b, ast);
  return sb_take(&b);
}

AST *parse(const char *source) {
  Lexer lex;
  lexer_init(&lex, source);
  Parser p;
  parser_init(&p, &lex);
  return parse_expr(&p);
}

AST *parse_type_ast(const char *source) {
  bool previous_judgment_mode = g_parsing_explicit_judgment_term;
  g_parsing_explicit_judgment_term = true;
  AST *ast = parse(source);
  g_parsing_explicit_judgment_term = previous_judgment_mode;
  return ast;
}
