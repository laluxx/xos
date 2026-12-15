#include "env.h"
#include "dep.h"
#include "effects/effect.h"
#include "infer.h"
#include "qtt/bindings.h"
#include "qtt/compiler.h"
#include "qtt/pipeline.h"
#include "reader.h"

static bool require_explicit_effect_arrows = true;

void env_require_explicit_effect_arrows(bool required) {
  require_explicit_effect_arrows = required;
}
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_SIZE 16

static unsigned int hash(const char *str) {
  unsigned int h = 5381;
  int c;
  while ((c = *str++))
    h = ((h << 5) + h) + c;
  return h;
}

static bool adt_type_application_compatible(Type *a, Type *b) {
  if (!a || !b)
    return false;
  if (types_equal(a, b))
    return true;

  if (a->kind == TYPE_APP && b->kind == TYPE_LAYOUT) {
    if (a->app_constructor && b->layout_name &&
        strcmp(a->app_constructor, b->layout_name) == 0)
      return true;
    const char *bname = b->layout_name ? b->layout_name : "";
    if (strncmp(bname, "__type_", 7) == 0 && a->app_constructor &&
        strcmp(a->app_constructor, bname + 7) == 0)
      return true;
  }

  if (b->kind == TYPE_APP && a->kind == TYPE_LAYOUT) {
    if (b->app_constructor && a->layout_name &&
        strcmp(b->app_constructor, a->layout_name) == 0)
      return true;
    const char *aname = a->layout_name ? a->layout_name : "";
    if (strncmp(aname, "__type_", 7) == 0 && b->app_constructor &&
        strcmp(b->app_constructor, aname + 7) == 0)
      return true;
  }

  return false;
}

static bool text_path_byte_pointer_compatible(Type *a, Type *b) {
  Type *pointer = a && a->kind == TYPE_PTR   ? a
                  : b && b->kind == TYPE_PTR ? b
                                             : NULL;
  Type *addressable = a && (a->kind == TYPE_STRING || a->kind == TYPE_PATH) ? a
                      : b && (b->kind == TYPE_STRING || b->kind == TYPE_PATH)
                          ? b
                          : NULL;
  return pointer && addressable && pointer->element_type &&
         (pointer->element_type->kind == TYPE_U8 ||
          pointer->element_type->kind == TYPE_BYTE ||
          pointer->element_type->kind == TYPE_CHAR);
}

static Env *env_create_sized(size_t bucket_count) {
  Env *t = malloc(sizeof(Env));
  if (!t)
    return NULL;
  t->size = bucket_count;
  t->buckets = calloc(t->size, sizeof(EnvEntry *));
  if (!t->buckets) {
    free(t);
    return NULL;
  }
  t->parent = NULL;
  t->infer_env = NULL;
  t->diagnostic_format = MON_DIAGNOSTIC_FORMAT_HUMAN;
  return t;
}

Env *env_create(void) { return env_create_sized(INITIAL_SIZE); }

Env *env_create_child(Env *parent) {
  Env *t = env_create_sized(INITIAL_SIZE);
  if (!t)
    return NULL;
  t->parent = parent;
  if (parent)
    t->diagnostic_format = parent->diagnostic_format;
  return t;
}

void env_set_diagnostic_format(Env *env, MonDiagnosticFormat format) {
  if (env)
    env->diagnostic_format = format;
}

bool env_reserve_buckets(Env *table, size_t bucket_count) {
  if (!table)
    return false;
  if (bucket_count <= table->size)
    return true;

  size_t new_size = INITIAL_SIZE;
  while (new_size < bucket_count) {
    if (new_size > SIZE_MAX / 2)
      return false;
    new_size *= 2;
  }

  EnvEntry **buckets = calloc(new_size, sizeof(*buckets));
  if (!buckets)
    return false;
  for (size_t i = 0; i < table->size; i++) {
    EnvEntry *entry = table->buckets[i];
    while (entry) {
      EnvEntry *next = entry->next;
      size_t index = hash(entry->name) % new_size;
      entry->next = buckets[index];
      buckets[index] = entry;
      entry = next;
    }
  }
  free(table->buckets);
  table->buckets = buckets;
  table->size = new_size;
  return true;
}

static void free_entry_fields(EnvEntry *e) {
  free(e->name);
  e->name = NULL;
  free(e->docstring);
  e->docstring = NULL;
  free(e->module_name);
  e->module_name = NULL;
  free(e->source_name);
  e->source_name = NULL;
  free(e->source_text);
  e->source_text = NULL;
  free(e->repl_ir);
  e->repl_ir = NULL;
  free(e->llvm_name);
  e->llvm_name = NULL;
  type_free(e->type);
  e->type = NULL;
  type_free(e->return_type);
  e->return_type = NULL;
  if (e->scheme) {
    scheme_free(e->scheme);
    e->scheme = NULL;
  }
  if (e->params) {
    for (int i = 0; i < e->param_count; i++) {
      free(e->params[i].name);
      e->params[i].name = NULL;
      type_free(e->params[i].type);
      e->params[i].type = NULL;
    }
    free(e->params);
    e->params = NULL;
  }
  if (e->source_ast_owned)
    ast_free(e->source_ast);
  e->source_ast = NULL;
  e->source_ast_owned = false;
  /* llvm_name already freed above */
}

void env_entry_set_source_ast(EnvEntry *entry, AST *source_ast, bool owned) {
  if (!entry) {
    if (owned)
      ast_free(source_ast);
    return;
  }
  if (entry->source_ast_owned && entry->source_ast != source_ast)
    ast_free(entry->source_ast);
  entry->source_ast = source_ast;
  entry->source_ast_owned = owned;
}

void env_entry_set_source_location(EnvEntry *entry, const char *source_name,
                                   uint32_t line, uint32_t column) {
  if (!entry)
    return;
  if (source_name && entry->source_name &&
      strcmp(source_name, entry->source_name) == 0) {
    entry->source_line = line;
    entry->source_column = column;
    return;
  }
  char *copy = source_name && *source_name ? strdup(source_name) : NULL;
  if (source_name && *source_name && !copy) {
    free(entry->source_name);
    entry->source_name = NULL;
    entry->source_line = 0;
    entry->source_column = 0;
    return;
  }
  free(entry->source_name);
  entry->source_name = copy;
  entry->source_line = line;
  entry->source_column = column;
}

// TODO Free llvm_name
void env_free(Env *table) {
  if (!table)
    return;
  for (size_t i = 0; i < table->size; i++) {
    EnvEntry *e = table->buckets[i];
    while (e) {
      EnvEntry *next = e->next;
      free_entry_fields(e);
      free(e);
      e = next;
    }
  }
  free(table->buckets);
  if (table->infer_env) {
    /* EnvEntry schemes are clones, while the HM environment owns the
     * originals.  Release the originals (deduplicating aliases) at the
     * same transaction boundary instead of leaking every inferred
     * definition in a persistent batch worker. */
    infer_env_free_owned_schemes(table->infer_env);
    table->infer_env = NULL;
  }
  free(table);
}

static EnvEntry *find(Env *table, const char *name) {
  unsigned int idx = hash(name) % table->size;
  EnvEntry *e = table->buckets[idx];
  while (e) {
    if (strcmp(e->name, name) == 0)
      return e;
    e = e->next;
  }
  return NULL;
}

bool env_is_local(Env *table, const char *name) {
  while (table) {
    EnvEntry *e = find(table, name);
    if (e) {
      if (!e->value)
        return (table->parent != NULL);
      return LLVMGetValueKind(e->value) != LLVMGlobalVariableValueKind;
    }
    table = table->parent;
  }
  return false;
}

static EnvEntry *new_entry(const char *name) {
  EnvEntry *e = calloc(1, sizeof(EnvEntry));
  if (!e)
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while allocating environment entry");
  e->name = strdup(name);
  if (!e->name) {
    free(e);
    READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                    "out of memory while copying environment name");
  }
  e->arity_min = -1;
  e->arity_max = -1;
  e->adt_tag = -1;
  return e;
}

static void chain(Env *table, EnvEntry *e) {
  unsigned int idx = hash(e->name) % table->size;
  e->next = table->buckets[idx];
  table->buckets[idx] = e;
}

void env_insert(Env *table, const char *name, Type *type, LLVMValueRef value) {
  env_insert_with_doc(table, name, type, value, NULL);
}

void env_insert_layout(Env *table, const char *name, Type *layout_type,
                       const char *source_text) {
  EnvEntry *e = find(table, name);
  if (e) {
    type_free(e->type);
    free(e->source_text);
    e->kind = ENV_LAYOUT;
    e->type = layout_type;
    e->source_text = source_text ? strdup(source_text) : NULL;
    e->is_exported = true;
    return;
  }
  e = new_entry(name);
  e->kind = ENV_LAYOUT;
  e->type = layout_type;
  e->source_text = source_text ? strdup(source_text) : NULL;
  e->is_exported = true;
  chain(table, e);
}

Type *env_lookup_layout(Env *table, const char *name) {
  if (!name)
    return NULL;
  for (Env *scope = table; scope; scope = scope->parent) {
    unsigned index = hash(name) % scope->size;
    for (EnvEntry *entry = scope->buckets[index]; entry; entry = entry->next) {
      if (!entry->name || strcmp(entry->name, name) != 0)
        continue;
      if (entry->kind == ENV_LAYOUT)
        return entry->type;
      /* A data declaration may name one of its constructors identically to
       * the type (for example `data Token = Token Int`).  The constructor
       * occupies the value namespace entry, but its result type still carries
       * the nominal layout needed by type lookup. */
      if (entry->kind == ENV_ADT_CTOR && entry->type &&
          entry->type->kind == TYPE_LAYOUT && entry->type->layout_name &&
          strcmp(entry->type->layout_name, name) == 0)
        return entry->type;
    }
  }
  return NULL;
}

Type *env_find_layout_with_field(Env *table, const char *field_name) {
  for (Env *e = table; e; e = e->parent) {
    for (size_t i = 0; i < e->size; i++) {
      for (EnvEntry *entry = e->buckets[i]; entry; entry = entry->next) {
        if (entry->kind != ENV_LAYOUT || !entry->type)
          continue;
        Type *t = entry->type;
        for (int f = 0; f < t->layout_field_count; f++) {
          if (strcmp(t->layout_fields[f].name, field_name) == 0)
            return t;
        }
      }
    }
  }
  return NULL;
}

void env_insert_adt_ctor(Env *table, const char *name, int tag, Type *data_type,
                         LLVMValueRef func_ref) {
  EnvEntry *e = find(table, name);
  if (e) {
    type_free(e->type);
    e->kind = ENV_ADT_CTOR;
    e->adt_tag = tag;
    e->type = data_type;
    e->func_ref = func_ref;
    e->is_exported = true;
    return;
  }
  e = new_entry(name);
  e->kind = ENV_ADT_CTOR;
  e->adt_tag = tag;
  e->type = data_type;
  e->func_ref = func_ref;
  e->is_exported = true;
  chain(table, e);
}

EnvEntry *env_lookup_adt_ctor(Env *table, const char *name) {
  /* Constructor tags live in their own semantic namespace.  A generated
   * specialization may introduce a value binding with the same spelling as
   * a constructor (notably `Stop` in Producer machinery); ordinary lookup
   * would stop at that binding and make pattern lowering forget the tag. */
  for (Env *scope = table; scope; scope = scope->parent) {
    unsigned index = hash(name) % scope->size;
    for (EnvEntry *entry = scope->buckets[index]; entry; entry = entry->next) {
      if (entry->kind == ENV_ADT_CTOR && entry->name &&
          strcmp(entry->name, name) == 0)
        return entry;
    }
  }
  return NULL;
}

void env_insert_with_doc(Env *table, const char *name, Type *type,
                         LLVMValueRef value, const char *docstring) {
  EnvEntry *e = find(table, name);
  if (e) {
    type_free(e->type);
    free(e->docstring);
    free(e->module_name);
    e->kind = ENV_VAR;
    e->type = type;
    e->value = value;
    e->docstring = docstring ? strdup(docstring) : NULL;
    e->module_name = NULL;
    e->is_exported = true; //  local symbols are "exported" by default
    return;
  }
  e = new_entry(name);
  e->kind = ENV_VAR;
  e->type = type;
  e->value = value;
  e->docstring = docstring ? strdup(docstring) : NULL;
  e->module_name = NULL;
  e->is_exported = true;
  chain(table, e);
}

void env_insert_from_module(Env *table, const char *name,
                            const char *module_name, Type *type,
                            LLVMValueRef value, bool is_exported) {
  EnvEntry *e = find(table, name);
  if (e) {
    char *saved_source = e->source_text;
    e->source_text = NULL;
    type_free(e->type);
    free(e->docstring);
    free(e->module_name);
    e->kind = ENV_VAR;
    e->type = type;
    e->value = value;
    e->module_name = module_name ? strdup(module_name) : NULL;
    e->is_exported = is_exported;
    e->is_primitive = false;
    e->source_text = saved_source;
    return;
  }
  e = new_entry(name);
  e->kind = ENV_VAR;
  e->type = type;
  e->value = value;
  e->module_name = module_name ? strdup(module_name) : NULL;
  e->is_exported = is_exported;
  e->is_primitive = false;
  chain(table, e);
}

void env_insert_builtin(Env *table, const char *name, int arity_min,
                        int arity_max, const char *docstring,
                        const ParamKind *param_kinds) {
  EnvEntry *e = find(table, name);
  if (e) {
    e->kind = ENV_BUILTIN;
    e->arity_min = arity_min;
    e->arity_max = arity_max;
    free(e->docstring);
    e->docstring = docstring ? strdup(docstring) : NULL;
    if (docstring && !e->docstring)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while copying builtin documentation");
  } else {
    e = new_entry(name);
    e->kind = ENV_BUILTIN;
    e->arity_min = arity_min;
    e->arity_max = arity_max;
    e->docstring = docstring ? strdup(docstring) : NULL;
    if (docstring && !e->docstring) {
      free_entry_fields(e);
      free(e);
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory while copying builtin documentation");
    }
    chain(table, e);
  }
  memset(e->param_kinds, PARAM_VALUE, sizeof(e->param_kinds));
  if (param_kinds) {
    int n = arity_max > 0 ? arity_max : arity_min;
    for (int i = 0; i < n && i < WISP_MAX_PARAMS; i++)
      e->param_kinds[i] = param_kinds[i];
  }
}

void env_insert_func(Env *table, const char *name, EnvParam *params,
                     int param_count, Type *return_type, LLVMValueRef func_ref,
                     const char *docstring, const ParamKind *param_kinds) {
  EnvEntry *e = find(table, name);
  if (e) {
    char *saved_source = e->source_text;
    char *saved_llvm = e->llvm_name;
    AST *saved_ast = e->source_ast;
    bool saved_ast_owned = e->source_ast_owned;
    TypeScheme *saved_scheme = e->scheme;
    bool saved_is_ffi = e->is_ffi;
    e->source_text = NULL;
    e->llvm_name = NULL;
    e->source_ast = NULL;
    e->source_ast_owned = false;
    e->scheme = NULL;
    free_entry_fields(e);
    e->name = strdup(name);
    e->source_text = saved_source;
    e->llvm_name = saved_llvm;
    e->source_ast = saved_ast;
    e->source_ast_owned = saved_ast_owned;
    e->scheme = saved_scheme;
    e->is_ffi = saved_is_ffi;
  } else {
    e = new_entry(name);
    chain(table, e);
  }
  e->kind = ENV_FUNC;
  e->params = params;
  e->param_count = param_count;
  e->return_type = return_type;
  e->func_ref = func_ref;
  e->closure_env = NULL;
  memset(e->closure_env_key, 0, sizeof(e->closure_env_key));
  e->closure_env_key_valid = false;
  e->is_opaque = false;
  e->is_primitive = false;
  e->arity_min = param_count;
  e->arity_max = param_count;
  e->docstring = docstring ? strdup(docstring) : NULL;
  e->type = type_fn(NULL, 0, NULL);
  e->module_name = NULL;
  e->is_exported = true;
  memset(e->param_kinds, PARAM_VALUE, sizeof(e->param_kinds));
  if (param_kinds) {
    for (int i = 0; i < param_count && i < WISP_MAX_PARAMS; i++)
      e->param_kinds[i] = param_kinds[i];
  }
}

EnvEntry *env_lookup(Env *table, const char *name) {
  while (table) {
    EnvEntry *e = find(table, name);
    if (e)
      return e;
    table = table->parent;
  }
  return NULL;
}

void env_remove(Env *table, const char *name) {
  unsigned int idx = hash(name) % table->size;
  EnvEntry **pp = &table->buckets[idx];
  while (*pp) {
    if (strcmp((*pp)->name, name) == 0) {
      EnvEntry *dead = *pp;
      *pp = dead->next;
      free_entry_fields(dead);
      free(dead);
      return;
    }
    pp = &(*pp)->next;
  }
  /* Not in this table — check parent */
  if (table->parent)
    env_remove(table->parent, name);
}

static void build_bracket(EnvEntry *e, char *buf, size_t sz) {
  char sig[256] = {0};

  /* Name: if the name already starts with "ModuleName." don't prepend module
   * again */
  char name_buf[256];
  if (e->module_name) {
    /* Check if name is already prefixed with "ModuleName." */
    size_t mlen = strlen(e->module_name);
    if (strncmp(e->name, e->module_name, mlen) == 0 && e->name[mlen] == '.') {
      /* name is already "Module.foo" — just use it as-is */
      snprintf(name_buf, sizeof(name_buf), "%s", e->name);
    } else {
      snprintf(name_buf, sizeof(name_buf), "%s.%s", e->module_name, e->name);
    }
  } else {
    snprintf(name_buf, sizeof(name_buf), "%s", e->name);
  }

  switch (e->kind) {

  case ENV_LAYOUT: {
    int field_count = e->type ? e->type->layout_field_count : 0;
    snprintf(buf, sz, "[%s :: Layout (%d fields)]", name_buf, field_count);
    return;
  }

  case ENV_VAR:
    snprintf(buf, sz, "[%s :: %s]", name_buf,
             e->type ? type_to_string(e->type) : "?");
    return;

  case ENV_BUILTIN: {
    int mn = e->arity_min > 0 ? e->arity_min : 0;
    int mx = e->arity_max;
    if (mn == 0 && mx == -1) {
      snprintf(buf, sz, "[%s :: Fn _]", name_buf);
      return;
    }
    for (int i = 0; i < mn; i++) {
      if (i > 0)
        strncat(sig, " ", sizeof(sig) - strlen(sig) - 1);
      strncat(sig, "_", sizeof(sig) - strlen(sig) - 1);
    }
    if (mx > mn && mx != -1) {
      strncat(sig, mn > 0 ? " =>" : "=>", sizeof(sig) - strlen(sig) - 1);
      for (int i = mn; i < mx; i++)
        strncat(sig, " _", sizeof(sig) - strlen(sig) - 1);
    }
    if (mx == -1 && mn > 0)
      strncat(sig, " => _ . _", sizeof(sig) - strlen(sig) - 1);
    snprintf(buf, sz, "[%s :: Fn (%s)]", name_buf, sig);
    return;
  }

  case ENV_FUNC: {
    for (int i = 0; i < e->param_count; i++) {
      if (i > 0)
        strncat(sig, " ", sizeof(sig) - strlen(sig) - 1);
      strncat(sig,
              (e->params[i].name && e->params[i].name[0]) ? e->params[i].name
                                                          : "_",
              sizeof(sig) - strlen(sig) - 1);
    }
    const char *ret = e->return_type ? type_to_string(e->return_type) : "?";
    if (sig[0])
      snprintf(buf, sz, "[%s :: Fn (%s) -> %s]", name_buf, sig, ret);
    else
      snprintf(buf, sz, "[%s :: Fn -> %s]", name_buf, ret);
    return;
  }

  default:
    break;
  }
}

static int cmp_env_entry(const void *a, const void *b) {
  EnvEntry *ea = *(EnvEntry **)a;
  EnvEntry *eb = *(EnvEntry **)b;
  if (ea->kind == ENV_BUILTIN && eb->kind != ENV_BUILTIN)
    return 1;
  if (ea->kind != ENV_BUILTIN && eb->kind == ENV_BUILTIN)
    return -1;
  int ma = ea->module_name ? 1 : 0;
  int mb = eb->module_name ? 1 : 0;
  if (ma != mb)
    return ma - mb;
  if (ea->module_name && eb->module_name) {
    int mc = strcmp(ea->module_name, eb->module_name);
    if (mc)
      return mc;
  }
  return strcmp(ea->name, eb->name);
}

void env_print(Env *table) {
  /* Collect entries, skipping unqualified aliases for module symbols.
   * declare_externals inserts both "Module.foo" (qualified) and "foo"
   * (unqualified) for non-qualified imports. We only display the
   * qualified form so each symbol appears exactly once.              */
  int total = 0;
  for (size_t i = 0; i < table->size; i++)
    for (EnvEntry *e = table->buckets[i]; e; e = e->next)
      if (e->name)
        total++;

  if (total == 0) {
    printf("  (empty)\n");
    return;
  }

  EnvEntry **entries = malloc(total * sizeof(EnvEntry *));
  int n = 0;
  for (size_t i = 0; i < table->size; i++) {
    for (EnvEntry *e = table->buckets[i]; e; e = e->next) {
      if (!e->name)
        continue;
      /* Skip unqualified aliases: module entries whose name does
       * not start with "ModuleName." are bare-name copies kept
       * only for unqualified lookup — don't display them.        */
      if (e->module_name) {
        size_t mlen = strlen(e->module_name);
        if (!(strncmp(e->name, e->module_name, mlen) == 0 &&
              e->name[mlen] == '.'))
          continue;
      }
      entries[n++] = e;
    }
  }

  if (n == 0) {
    printf("  (empty)\n");
    free(entries);
    return;
  }

  qsort(entries, n, sizeof(EnvEntry *), cmp_env_entry);

  /* Build all bracket strings */
  char **brackets = malloc(n * sizeof(char *));
  for (int i = 0; i < n; i++) {
    brackets[i] = malloc(512);
    build_bracket(entries[i], brackets[i], 512);
  }

  /* Print section by section, computing max_w per section */
  int i = 0;
  while (i < n) {
    int section_start = i;
    const char *sec_mod = entries[i]->module_name;
    int sec_kind = entries[i]->kind;

    int j = i;
    while (j < n) {
      EnvEntry *ej = entries[j];
      bool same = (sec_kind == ENV_BUILTIN)
                      ? (ej->kind == ENV_BUILTIN)
                      : (ej->kind != ENV_BUILTIN &&
                         ((sec_mod == NULL && ej->module_name == NULL) ||
                          (sec_mod && ej->module_name &&
                           strcmp(sec_mod, ej->module_name) == 0)));
      if (!same)
        break;
      j++;
    }
    int section_end = j;

    /* Max bracket width for alignment within this section */
    size_t max_w = 0;
    for (int k = section_start; k < section_end; k++) {
      size_t w = strlen(brackets[k]);
      if (w > max_w)
        max_w = w;
    }

    /* Section header */
    if (sec_kind == ENV_BUILTIN)
      printf("\n  \033[2m-- builtins --\033[0m\n");
    else if (sec_mod)
      printf("\n  \033[34m-- %s --\033[0m\n", sec_mod);
    else
      printf("\n  \033[2m-- local --\033[0m\n");

    /* Print entries */
    for (int k = section_start; k < section_end; k++) {
      EnvEntry *e = entries[k];
      if (e->docstring && e->docstring[0])
        printf("  %-*s  \"%s\"\n", (int)max_w, brackets[k], e->docstring);
      else
        printf("  %s\n", brackets[k]);
      free(brackets[k]);
    }

    i = section_end;
  }

  printf("\n  \033[2m%d bindings\033[0m\n", n);
  free(brackets);
  free(entries);
}

/// HM integration

static struct DepCtx *env_get_dep(Env *env) {
  while (env) {
    if (env->dep_ctx)
      return env->dep_ctx;
    env = env->parent;
  }
  return NULL;
}

static InferCtx *env_infer_ctx_create(Env *env, InferEnv *infer_env,
                                      const char *filename) {
  InferCtx *ctx = infer_ctx_create(infer_env, env_get_dep(env), filename);
  infer_ctx_set_diagnostic_format(ctx, env ? env->diagnostic_format
                                           : MON_DIAGNOSTIC_FORMAT_HUMAN);
  return ctx;
}

bool env_init_infer(Env *root) {
  if (!root)
    return false;
  if (root->infer_env)
    return true; /* idempotent */
  root->infer_env = infer_env_create();
  if (!root->infer_env)
    return false;
  /* Bootstrap built-in type schemes into the infer env */
  InferCtx *bctx = env_infer_ctx_create(root, root->infer_env, "<builtins>");
  if (!bctx) {
    infer_env_free(root->infer_env);
    root->infer_env = NULL;
    return false;
  }
  infer_register_builtins(bctx);
  infer_ctx_free(bctx);
  return true;
}

struct InferEnv *env_get_infer(Env *env) {
  while (env) {
    if (env->infer_env)
      return env->infer_env;
    env = env->parent;
  }
  return NULL;
}

MonDiagnosticId env_check_judgment(Env *env, AST *ast, char *error,
                                   size_t error_size, uint32_t *error_line,
                                   uint32_t *error_column) {
  DepCtx *dctx = env_get_dep(env);
  if (error_line)
    *error_line = 0;
  if (error_column)
    *error_column = 0;
  if (!dctx) {
    if (error && error_size)
      snprintf(error, error_size,
               "dependent context is unavailable for explicit judgment");
    if (error_line && ast && ast->line > 0)
      *error_line = (uint32_t)ast->line;
    if (error_column && ast && ast->column > 0)
      *error_column = (uint32_t)ast->column;
    return MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT;
  }
  if (dep_check_surface_judgment(dctx, ast, error, error_size))
    return MON_DIAG_NONE;
  if (error_line && dctx->error_line > 0)
    *error_line = (uint32_t)dctx->error_line;
  if (error_column && dctx->error_column > 0)
    *error_column = (uint32_t)dctx->error_column;
  return dctx->error_id != MON_DIAG_NONE
             ? dctx->error_id
             : MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT;
}

DepDerivation *env_take_judgment_derivation(Env *env) {
  DepCtx *dctx = env_get_dep(env);
  return dctx ? dep_take_surface_derivation(dctx) : NULL;
}

void env_set_scheme(Env *env, const char *name, struct TypeScheme *scheme) {
  EnvEntry *e = env_lookup(env, name);
  if (!e)
    return;
  if (e->scheme) {
    scheme_free(e->scheme);
    e->scheme = NULL;
  }
  e->scheme = scheme ? scheme_clone(scheme) : NULL;
  e->scheme_codegen_evidence_only = false;
}

void env_hm_register_type(Env *env, const char *name, Type *type) {
  InferEnv *ienv = env_get_infer(env);
  if (!ienv || !name || !type) {
    type_free(type);
    return;
  }
  InferCtx *ctx = env_infer_ctx_create(env, ienv, "<constructor>");
  TypeScheme *scheme = infer_generalise(ctx, type, ienv);
  infer_env_insert(ienv, name, scheme);
  env_set_scheme(env, name, scheme);
  infer_ctx_free(ctx);
}

bool env_install_hm_scheme(Env *env, const char *name,
                           const char *portable_hm_scheme) {
  InferEnv *ienv = env_get_infer(env);
  EnvEntry *entry = env_lookup(env, name);
  if (!ienv || !entry ||
      (entry->kind != ENV_FUNC && entry->kind != ENV_ADT_CTOR) ||
      !portable_hm_scheme)
    return false;

  TypeScheme *scheme = infer_type_scheme_deserialize(portable_hm_scheme);
  if (!scheme)
    return false;
  infer_env_insert(ienv, name, scheme);
  env_set_scheme(env, name, scheme);
  return true;
}

bool env_set_portable_scheme(Env *env, const char *name,
                             const char *portable_hm_scheme) {
  if (!env_lookup(env, name) || !portable_hm_scheme)
    return false;
  TypeScheme *scheme = infer_type_scheme_deserialize(portable_hm_scheme);
  if (!scheme)
    return false;
  env_set_scheme(env, name, scheme);
  EnvEntry *entry = env_lookup(env, name);
  if (entry)
    entry->scheme_codegen_evidence_only = true;
  scheme_free(scheme);
  return true;
}

bool env_install_callable_contract(Env *env, const char *name,
                                   const char *portable_contract,
                                   uint64_t expected_fingerprint,
                                   const char *portable_hm_scheme) {
  InferEnv *ienv = env_get_infer(env);
  EnvEntry *entry = env_lookup(env, name);
  if (!ienv || !entry || entry->kind != ENV_FUNC || !entry->return_type ||
      !portable_contract || !expected_fingerprint)
    return false;
  InferCallableContract contract = {0};
  if (!infer_callable_contract_deserialize(&contract, portable_contract) ||
      infer_callable_contract_fingerprint(&contract) != expected_fingerprint) {
    infer_callable_contract_free(&contract);
    return false;
  }
  TypeScheme *scheme = portable_hm_scheme
                           ? infer_type_scheme_deserialize(portable_hm_scheme)
                           : NULL;
  if (portable_hm_scheme && !scheme) {
    infer_callable_contract_free(&contract);
    return false;
  }
  if (scheme) {
    Type *cursor = scheme->type;
    int arity = 0;
    while (cursor && cursor->kind == TYPE_ARROW) {
      arity++;
      cursor = cursor->arrow_ret;
    }
    if (arity != entry->param_count || !cursor) {
      scheme_free(scheme);
      infer_callable_contract_free(&contract);
      return false;
    }
  } else {
    Type *type = type_clone(entry->return_type);
    for (int i = entry->param_count - 1; type && i >= 0; i--) {
      Type *parameter = entry->params[i].type
                            ? type_clone(entry->params[i].type)
                            : type_unknown();
      type = parameter ? type_arrow(parameter, type) : NULL;
    }
    scheme = type ? scheme_mono(type) : NULL;
    if (scheme)
      scheme->owns_type = true;
  }
  bool installed = scheme && scheme_set_callable_contract(scheme, &contract);
  infer_callable_contract_free(&contract);
  if (!installed) {
    scheme_free(scheme);
    return false;
  }
  infer_env_insert(ienv, name, scheme);
  env_set_scheme(env, name, scheme);
  return true;
}

static Type *hm_signature_from_lambda(InferCtx *ctx, AST *lambda_ast) {
  if (!lambda_ast || lambda_ast->type != AST_LAMBDA)
    return NULL;
  if (!lambda_ast->lambda.return_type)
    return NULL;

  Type *sig = type_from_name(lambda_ast->lambda.return_type);
  if (!sig)
    sig = type_unknown();

  /* A zero-parameter effectful lambda carries its effect in the annotated
   * return spelling (`-io-> T`) rather than on a parameter row.  Keep that
   * nullary arrow intact so callers can evaluate the definition with no
   * synthetic argument. */
  if (lambda_ast->lambda.param_count == 0 && sig->kind == TYPE_ARROW &&
      sig->arrow_is_nullary)
    return sig;

  int ann_from[64];
  Type *ann_to[64];
  int ann_count = 0;
  sig = infer_freshen_annotation_vars(ctx, sig, ann_from, ann_to, &ann_count);

  int first_visible_param = lambda_ast->lambda.hidden_index_count;
  if (first_visible_param < 0)
    first_visible_param = 0;
  if (first_visible_param > lambda_ast->lambda.param_count)
    first_visible_param = lambda_ast->lambda.param_count;
  for (int i = lambda_ast->lambda.param_count - 1; i >= first_visible_param;
       i--) {
    Type *p = NULL;
    if (lambda_ast->lambda.params[i].type_name) {
      p = type_from_name(lambda_ast->lambda.params[i].type_name);
    }
    if (!p)
      p = type_unknown();
    p = infer_freshen_annotation_vars(ctx, p, ann_from, ann_to, &ann_count);
    if (lambda_ast->lambda.params[i].is_rest)
      p = type_list(&p, 1);
    Type *arrow = type_arrow(p, sig);
    arrow->arrow_effect_name =
        lambda_ast->lambda.has_effect_arrows &&
                lambda_ast->lambda.params[i].effect_name
            ? strdup(lambda_ast->lambda.params[i].effect_name)
            : NULL;
    sig = arrow;
  }

  return sig;
}

static TypeScheme *hm_resolve_lexical_value(void *context, InferCtx *ctx,
                                            const char *name) {
  for (Env *scope = context; scope; scope = scope->parent) {
    unsigned int bucket = hash(name) % scope->size;
    for (EnvEntry *entry = scope->buckets[bucket]; entry; entry = entry->next) {
      if (entry->kind != ENV_VAR || !entry->type ||
          strcmp(entry->name, name) != 0)
        continue;
      Type *copy = type_clone(entry->type);
      Type *remapped = infer_freshen_lexical_type(ctx, copy);
      type_free(copy);
      copy = remapped;
      TypeScheme *scheme = copy ? scheme_mono(copy) : NULL;
      if (!scheme) {
        type_free(copy);
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                        "out of memory while resolving lexical HM binding '%s'",
                        name);
      }
      scheme->owns_type = true;
      return scheme;
    }
  }
  return NULL;
}

static bool hm_scope_has_lexical_value(Env *scope, const char *name) {
  unsigned int bucket = hash(name) % scope->size;
  for (EnvEntry *entry = scope->buckets[bucket]; entry; entry = entry->next)
    if (entry->kind == ENV_VAR && entry->type && strcmp(entry->name, name) == 0)
      return true;
  return false;
}

static void hm_collect_lexical_free_vars(void *context, InferCtx *ctx,
                                         InferEnv *hm_env,
                                         const char *excluded_name, int *out,
                                         int *count, int capacity) {
  Env *nearest_scope = context;
  if (!nearest_scope || !ctx || !ctx->subst)
    return;

  int body_free[INFER_MAX_VARS];
  for (Env *scope = nearest_scope; scope; scope = scope->parent) {
    for (size_t bucket = 0; bucket < scope->size; bucket++) {
      for (EnvEntry *entry = scope->buckets[bucket]; entry;
           entry = entry->next) {
        if (entry->kind != ENV_VAR || !entry->type || !entry->name ||
            (excluded_name && strcmp(entry->name, excluded_name) == 0) ||
            infer_env_find_local(hm_env, entry->name))
          continue;

        bool superseded_in_scope = false;
        for (EnvEntry *later = entry->next; later; later = later->next) {
          if (later->kind == ENV_VAR && later->type && later->name &&
              strcmp(later->name, entry->name) == 0) {
            superseded_in_scope = true;
            break;
          }
        }
        if (superseded_in_scope)
          continue;

        bool shadowed = false;
        for (Env *nearer = nearest_scope; nearer != scope;
             nearer = nearer->parent) {
          if (hm_scope_has_lexical_value(nearer, entry->name)) {
            shadowed = true;
            break;
          }
        }
        if (shadowed)
          continue;

        Type *remapped = infer_freshen_lexical_type(ctx, entry->type);
        int body_count = 0;
        infer_free_vars_type(ctx->subst, remapped, body_free, &body_count,
                             INFER_MAX_VARS);
        type_free(remapped);
        for (int i = 0; i < body_count; i++) {
          int variable = body_free[i];
          if (variable >= ctx->subst->next_id || *count >= capacity)
            continue;
          bool seen = false;
          for (int j = 0; j < *count; j++)
            if (out[j] == variable) {
              seen = true;
              break;
            }
          if (!seen)
            out[(*count)++] = variable;
        }
      }
    }
  }
}

/* Effect labels describe evaluation, not the value-level shape of a
 * signature.  During recursive inference a dependent placeholder can leave
 * a stale constraint behind even though the inferred value type agrees with
 * an explicitly effectful annotation. */
static bool hm_value_shapes_equal(const Type *a, const Type *b) {
  if (!a || !b || a->kind != b->kind)
    return false;
  if (a->kind == TYPE_ARROW)
    return hm_value_shapes_equal(a->arrow_param, b->arrow_param) &&
           hm_value_shapes_equal(a->arrow_ret, b->arrow_ret);
  return types_equal(a, b);
}

static bool compact_effect_label_is_trait(const char *label) {
  if (!label || !*label || strchr(label, '.'))
    return false;
  bool ambiguous = false;
  if (qtt_effect_declaration_resolve(label, &ambiguous) || ambiguous)
    return false;
  /* One-letter labels are the concise lexical row-variable convention
   * (`e`, `f`, ...). Descriptive labels denote open Core-owned traits even
   * before the module declaring their operations is imported. */
  return label[1] != '\0' || qtt_effect_trait_is_declared(label);
}

static char *missing_effect_arrow_label(InferCtx *ctx, const TypeScheme *scheme,
                                        size_t stage) {
  for (size_t i = 0; i < scheme_effect_trait_predicate_count(scheme); i++)
    if (scheme_effect_trait_predicate_stage(scheme, i) == stage)
      return strdup(scheme_effect_trait_predicate_name(scheme, i));

  Type *arrow = scheme ? scheme->type : NULL;
  for (size_t i = 0; arrow && arrow->kind == TYPE_ARROW && i < stage; i++)
    arrow = arrow->arrow_ret;
  QttEffectScheme *effects = NULL;
  if (arrow && arrow->kind == TYPE_ARROW && arrow->arrow_effect_scheme)
    effects = qtt_effect_scheme_deserialize(arrow->arrow_effect_scheme);
  else if (scheme && stage < scheme->arrow_effect_count &&
           scheme->arrow_effect_schemes[stage])
    effects = qtt_effect_scheme_retain(scheme->arrow_effect_schemes[stage]);
  if (!effects || qtt_effect_scheme_is_empty(effects)) {
    qtt_effect_scheme_free(effects);
    return NULL;
  }
  QttEffectRow *row = qtt_effect_instantiate(ctx->effect_arena, effects);
  char *formatted = row ? qtt_effect_format(ctx->effect_solver, row) : NULL;
  qtt_effect_scheme_free(effects);
  if (!formatted)
    return strdup("e");
  size_t length = strlen(formatted);
  if (length >= 2 && formatted[0] == '<' && formatted[length - 1] == '>') {
    memmove(formatted, formatted + 1, length - 2);
    formatted[length - 2] = '\0';
  }
  if (!formatted[0]) {
    free(formatted);
    return strdup("e");
  }
  if (formatted[0] == '|' || strchr(formatted, ',') || strchr(formatted, '|')) {
    free(formatted);
    return strdup("e");
  }
  return formatted;
}

static void normalize_vars(Type *t, int *map, int *next_id) {
  if (!t)
    return;
  if (t->kind == TYPE_VAR) {
    if (t->var_id >= 2000)
      return;
    for (int i = 0; i < *next_id; i++) {
      if (map[i * 2] == t->var_id) {
        t->var_id = map[i * 2 + 1];
        return;
      }
    }
    map[*next_id * 2] = t->var_id;
    t->var_id = 2000 + *next_id;
    map[*next_id * 2 + 1] = t->var_id;
    (*next_id)++;
    return;
  }
  if (t->kind == TYPE_ARROW) {
    normalize_vars(t->arrow_param, map, next_id);
    normalize_vars(t->arrow_ret, map, next_id);
  }
  if (t->kind == TYPE_LIST) {
    for (int i = 0; i < t->list_count; i++)
      normalize_vars(t->list_types[i], map, next_id);
  }
  if (t->kind == TYPE_COLL || t->kind == TYPE_PTR || t->kind == TYPE_OPTIONAL) {
    normalize_vars(t->element_type, map, next_id);
  }
  if (t->kind == TYPE_UNION || t->kind == TYPE_INTERSECTION)
    for (int i = 0; i < t->list_count; i++)
      normalize_vars(t->list_types[i], map, next_id);
  if (t->kind == TYPE_ARR) {
    normalize_vars(t->arr_element_type, map, next_id);
  }
  if (t->kind == TYPE_MAP) {
    normalize_vars(t->map_key_type, map, next_id);
    normalize_vars(t->map_value_type, map, next_id);
  }
}

struct TypeScheme *env_hm_infer_define(Env *env, const char *name,
                                       AST *lambda_ast, const char *filename) {
  InferEnv *ienv = env_get_infer(env);
  if (!ienv)
    return NULL;

  bool unresolved_parameter = false;
  for (int i = 0; i < lambda_ast->lambda.param_count; i++)
    if (!lambda_ast->lambda.params[i].binder_id) {
      unresolved_parameter = true;
      break;
    }
  if (unresolved_parameter) {
    QttBindingSummary bindings = qtt_bindings_resolve_generated(lambda_ast);
    if (bindings.error != QTT_BINDINGS_OK)
      READER_ERROR_ID(MON_DIAG_INTERNAL_QTT_BINDING_RESOLUTION_FAILED,
                      lambda_ast->line, lambda_ast->column,
                      "quantitative binding resolution failed for generated "
                      "definition '%s' (code %d)",
                      name, (int)bindings.error);
  }

  InferEnv *child = infer_env_create_child(ienv);
  if (!child)
    READER_ERROR_ID(
        MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
        "out of memory while creating definition inference environment");
  InferCtx *ctx =
      env_infer_ctx_create(env, child, filename ? filename : "<unknown>");
  if (!ctx) {
    infer_env_free(child);
    READER_ERROR_ID(
        MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
        "out of memory while creating definition inference context");
  }
  infer_env_set_resolver(child, hm_resolve_lexical_value,
                         hm_collect_lexical_free_vars, env);

  /* Pre-bind recursive self references.
   * If the function has an explicit signature, recursive calls must use
   * that signature while inferring the body. Otherwise a recursive call can
   * float as a fresh variable and later drift into bogus higher-nested types
   * such as Maybe (Maybe a). */
  Type *self_t = hm_signature_from_lambda(ctx, lambda_ast);
  if (!self_t) {
    ctx->subst->next_id = 1000;
    self_t = infer_fresh(ctx);
    ctx->subst->next_id = 0; /* reset so params get 'a, 'b, 'c... */
  }

  infer_env_insert(child, name, scheme_mono(self_t));
  InferExpressionJudgment inferred_judgment = {0};
  (void)infer_toplevel_judgment(ctx, lambda_ast, &inferred_judgment);
  Type *inferred = inferred_judgment.type;
  TypeScheme *scheme = NULL;
  QttSourceGradeResult source_grades = {
      .status = QTT_SOURCE_GRADES_UNSUPPORTED,
  };

  if (ctx->had_error) {
    MonDiagnosticId diagnostic_id = ctx->diagnostic_id != MON_DIAG_NONE
                                        ? ctx->diagnostic_id
                                        : MON_DIAG_INCOMPATIBLE_TYPES;
    Type *sig = hm_signature_from_lambda(ctx, lambda_ast);

    /* Unification can report a spurious occurs-check when two explicitly
     * polymorphic signatures differ only in freshly allocated variable
     * ids (especially under Optional tuples and associated applications).
     * Accept the declaration when their alpha-normalized structures are
     * identical; the signature remains authoritative. */
    if (inferred && sig) {
      Type *inferred_alpha = type_clone(inferred);
      Type *sig_alpha = type_clone(sig);
      int inferred_map[128], sig_map[128];
      int inferred_next = 0, sig_next = 0;
      normalize_vars(inferred_alpha, inferred_map, &inferred_next);
      normalize_vars(sig_alpha, sig_map, &sig_next);
      bool alpha_equal = types_equal(inferred_alpha, sig_alpha);
      type_free(inferred_alpha);
      type_free(sig_alpha);
      if (alpha_equal) {
        scheme = infer_generalise(ctx, sig, ienv);
        if (!scheme_add_lambda_class_predicates(scheme, lambda_ast))
          READER_ERROR_ID(
              MON_DIAG_INCOMPATIBLE_TYPES, lambda_ast->line, lambda_ast->column,
              "invalid class constraint in signature of '%s'", name);
        infer_env_insert(ienv, name, scheme);
        env_set_scheme(env, name, scheme_clone(scheme));
        infer_expression_judgment_free(&inferred_judgment);
        infer_ctx_free(ctx);
        infer_env_free(child);
        return scheme;
      }

      /* A declared effect arrow and the value-level HM arrow have the
       * same runtime shape.  Preserve the declaration when inference
       * differs only in the per-arrow effect metadata. */
      if (hm_value_shapes_equal(inferred, sig)) {
        scheme = infer_generalise(ctx, sig, ienv);
        if (!scheme_add_lambda_class_predicates(scheme, lambda_ast))
          READER_ERROR_ID(
              MON_DIAG_INCOMPATIBLE_TYPES, lambda_ast->line, lambda_ast->column,
              "invalid class constraint in signature of '%s'", name);
        infer_env_insert(ienv, name, scheme);
        env_set_scheme(env, name, scheme_clone(scheme));
        infer_expression_judgment_free(&inferred_judgment);
        infer_ctx_free(ctx);
        infer_env_free(child);
        return scheme;
      }
    }

    /* Class defaults have already been checked once in their generic
     * class context.  Their specialized signature is authoritative here;
     * recursive defaults synthesized while deriving an instance may not
     * be representable in the ordinary source HM environment yet. */
    bool trusted_default =
        lambda_ast->type == AST_LAMBDA && lambda_ast->lambda.docstring &&
        strcmp(lambda_ast->lambda.docstring, "__monad_typeclass_default__") ==
            0;
    if (trusted_default && sig) {
      scheme = infer_generalise(ctx, sig, ienv);
      if (!scheme_add_lambda_class_predicates(scheme, lambda_ast))
        READER_ERROR_ID(MON_DIAG_INCOMPATIBLE_TYPES, lambda_ast->line,
                        lambda_ast->column,
                        "invalid class constraint in signature of '%s'", name);
      infer_env_insert(ienv, name, scheme);
      env_set_scheme(env, name, scheme_clone(scheme));
      infer_expression_judgment_free(&inferred_judgment);
      infer_ctx_free(ctx);
      infer_env_free(child);
      return scheme;
    }

    if (inferred && inferred->kind == TYPE_ARROW && sig &&
        sig->kind == TYPE_ARROW) {
      Type *inf_ret = inferred;
      while (inf_ret->kind == TYPE_ARROW)
        inf_ret = inf_ret->arrow_ret;
      Type *sig_ret = sig;
      while (sig_ret->kind == TYPE_ARROW)
        sig_ret = sig_ret->arrow_ret;
      if (inf_ret && inf_ret->kind == TYPE_COLL && sig_ret &&
          sig_ret->kind == TYPE_LIST) {
        Type *wrap = type_coll();
        wrap->element_type = sig_ret;
        Type *cur = sig;
        while (cur->arrow_ret->kind == TYPE_ARROW)
          cur = cur->arrow_ret;
        cur->arrow_ret = wrap;
      }
    }

    int vmap[128];
    int next_id = 0;
    normalize_vars(inferred, vmap, &next_id);

    char *core_msg = strstr(ctx->error_msg, "type error: ");
    if (core_msg)
      core_msg += 12; /* skip "type error: " */
    else
      core_msg = ctx->error_msg;

    if (getenv("MONAD_MAT_LAMBDA_DEBUG")) {
      fprintf(stderr, "[matrix-scope] failed lambda %s AST: ", name);
      ast_print(lambda_ast);
      fprintf(stderr, "\n");
    }

    if (sig) {
      READER_ERROR_ID(diagnostic_id, lambda_ast->line, lambda_ast->column,
                      "\n"
                      "    • Type inference failed for function ‘%s’\n"
                      "    • Expected signature :: %s\n"
                      "    • Provided signature :: %s\n"
                      "   - Hint: %s",
                      name, type_to_string(inferred), type_to_string(sig),
                      core_msg);
    } else {
      READER_ERROR_ID(diagnostic_id, lambda_ast->line, lambda_ast->column,
                      "\n"
                      "    • Type inference failed for function ‘%s’\n"
                      "    • Expected signature :: %s\n"
                      "   - Hint: %s",
                      name, type_to_string(inferred), core_msg);
    }
  } else {
    infer_unify_one(ctx, self_t, inferred, lambda_ast->line,
                    lambda_ast->column);

    /* A source signature belongs to the definition currently being
     * checked.  A same-named imported or previously inferred source entry
     * may remain in the runtime environment until code generation installs
     * the new binding; neither is a declaration and neither constrains this
     * definition. */
    Type *declared_t = hm_signature_from_lambda(ctx, lambda_ast);
    EnvEntry *ee = declared_t ? NULL : env_lookup(env, name);
    if (ee && (ee->module_name || ee->source_ast))
      ee = NULL;
    if (ee) {
      /* Skip signature check for instance method implementations.
       * Instance methods are registered with params that have no
       * type annotations (type_name = NULL) because the class type
       * variable (e.g. 'm') has not been substituted with the
       * concrete type (e.g. 'Maybe'). Attempting to build a sig
       * from NULL param types produces a chain of fresh vars that
       * cannot meaningfully constrain the inferred type, and any
       * mismatch error message would be misleading. The dep checker
       * already verified the instance body is well-typed. */
      bool is_instance_method = (strncmp(name, "__impl_", 7) == 0);

      if (!is_instance_method) {
        /* Build expected signature from registered param types */
        bool has_concrete_params = true;
        /* Live-image bindings may carry only a parameter count while
         * their erased parameter vector is not materialized.  Such a
         * binding must not make the compiler dereference a null
         * vector while checking a later definition with the same
         * name; treat it exactly like an unconstrained signature. */
        if (ee->param_count > 0 && !ee->params) {
          has_concrete_params = false;
        } else {
          for (int i = 0; i < ee->param_count; i++) {
            if (!ee->params[i].type) {
              has_concrete_params = false;
              break;
            }
            if (ee->params[i].type->kind == TYPE_UNKNOWN) {
              has_concrete_params = false;
              break;
            }
          }
        }

        if (has_concrete_params || ee->return_type) {
          Type *sig =
              ee->return_type ? type_clone(ee->return_type) : infer_fresh(ctx);
          for (int i = ee->param_count - 1; i >= 0; i--) {
            Type *p = ee->params[i].type ? type_clone(ee->params[i].type)
                                         : infer_fresh(ctx);
            sig = type_arrow(p, sig);
          }

          TypeScheme *sig_sc = infer_generalise(ctx, sig, ienv);
          Type *inst_sig = infer_instantiate(ctx, sig_sc);
          scheme_free(sig_sc);

          if (!infer_unify_one(ctx, inferred, inst_sig, lambda_ast->line,
                               lambda_ast->column)) {
            MonDiagnosticId diagnostic_id = ctx->diagnostic_id != MON_DIAG_NONE
                                                ? ctx->diagnostic_id
                                                : MON_DIAG_INCOMPATIBLE_TYPES;
            Type *show_exp = subst_apply(ctx->subst, inst_sig);
            Type *show_inf = subst_apply(ctx->subst, inferred);
            READER_ERROR_ID(diagnostic_id, lambda_ast->line, lambda_ast->column,
                            "\n"
                            "    • Signature mismatch for definition '%s'\n"
                            "    • Expected type: %s\n"
                            "    • Inferred type: %s\n"
                            "    • Details: %s",
                            name, type_to_string(show_exp),
                            type_to_string(show_inf), ctx->error_msg);
          }
        }
      }
    }

    if (declared_t)
      inferred = declared_t;

    /* Fully apply substitution so the scheme's type nodes are concrete
     * ground types — no TYPE_VAR nodes that reference the now-dead ctx */
    /* Let-rec generalisation is relative to Γ without the provisional
     * self binding. Otherwise an earlier discovery placeholder can make
     * an unused polymorphic export accidentally monomorphic. */
    scheme = infer_generalise_excluding(ctx, inferred, ienv, name);
    scheme->type = subst_apply(ctx->subst, scheme->type);
    {
      Type *t = scheme->type;
      while (t && t->kind == TYPE_ARROW) {
        t->arrow_param = subst_apply(ctx->subst, t->arrow_param);
        t->arrow_ret = subst_apply(ctx->subst, t->arrow_ret);
        t = t->arrow_ret;
      }
    }

    {
      bool effects_complete = inferred_judgment.effects_complete;
      QttEffectScheme *effects = inferred_judgment.effects;
      if (effects) {
        scheme_set_effect_scheme(scheme, effects, effects_complete);
        size_t arrow_count = 0;
        for (Type *t = scheme->type; t && t->kind == TYPE_ARROW;
             t = t->arrow_ret)
          arrow_count++;
        if (arrow_count) {
          if (inferred_judgment.arrow_effect_count == arrow_count) {
            InferCallableContract contract = {0};
            if (infer_callable_contract_from_judgment(&contract,
                                                      &inferred_judgment))
              (void)scheme_set_callable_contract(scheme, &contract);
            infer_callable_contract_free(&contract);
          } else {
            QttEffectScheme *pure =
                qtt_effect_generalize(ctx->effect_arena, ctx->effect_solver,
                                      qtt_effect_empty(ctx->effect_arena));
            QttEffectScheme **stages = calloc(arrow_count, sizeof(*stages));
            bool *stage_complete =
                malloc(arrow_count * sizeof(*stage_complete));
            if (pure && stages && stage_complete) {
              for (size_t i = 0; i < arrow_count; i++) {
                stages[i] = i + 1 == arrow_count ? effects : pure;
                stage_complete[i] =
                    i + 1 == arrow_count ? effects_complete : true;
              }
              (void)scheme_set_arrow_effect_schemes(
                  scheme, stages, stage_complete, arrow_count);
            }
            free(stages);
            free(stage_complete);
            qtt_effect_scheme_free(pure);
          }
        }
      }
    }

    if (scheme && !infer_elaborate_effect_row_binders(ctx, scheme))
      READER_ERROR_ID(MON_DIAG_INVALID_EFFECT_QUALIFICATION_CONTEXT,
                      lambda_ast->line, lambda_ast->column,
                      "failed to elaborate lexical effect row binders");

    if (scheme && lambda_ast->lambda.effect_qualifier_count) {
      size_t arrow_count = 0;
      for (Type *arrow = scheme->type; arrow && arrow->kind == TYPE_ARROW;
           arrow = arrow->arrow_ret)
        arrow_count++;
      if (lambda_ast->lambda.effect_qualifier_count &&
          arrow_count > SIZE_MAX / lambda_ast->lambda.effect_qualifier_count)
        READER_ERROR_ID(MON_DIAG_EFFECT_QUALIFICATION_LIMIT_EXCEEDED,
                        lambda_ast->line, lambda_ast->column,
                        "too many effect qualifications");
      size_t capacity = arrow_count * lambda_ast->lambda.effect_qualifier_count;
      size_t *stages = capacity ? malloc(capacity * sizeof(*stages)) : NULL;
      const char **traits =
          capacity ? malloc(capacity * sizeof(*traits)) : NULL;
      if (capacity && (!stages || !traits)) {
        free(stages);
        free(traits);
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, lambda_ast->line,
                        lambda_ast->column,
                        "out of memory elaborating effect qualifications");
      }
      size_t predicate_count = 0;
      for (size_t q = 0; q < lambda_ast->lambda.effect_qualifier_count; q++) {
        const char *row_name = lambda_ast->lambda.effect_qualifier_rows[q];
        bool bound = false;
        Type *arrow = scheme->type;
        for (size_t stage = 0; arrow && arrow->kind == TYPE_ARROW;
             stage++, arrow = arrow->arrow_ret) {
          if (!arrow->arrow_effect_name ||
              strcmp(arrow->arrow_effect_name, row_name) != 0)
            continue;
          stages[predicate_count] = stage;
          traits[predicate_count] =
              lambda_ast->lambda.effect_qualifier_traits[q];
          predicate_count++;
          bound = true;
        }
        if (!bound) {
          free(stages);
          free(traits);
          READER_ERROR_ID(MON_DIAG_EFFECT_ROW_BINDER_NOT_FOUND,
                          lambda_ast->line, lambda_ast->column,
                          "effect qualification has missing row binder '%s'",
                          row_name);
        }
      }
      bool predicates_ok = scheme_set_effect_trait_predicates(
          scheme, stages, traits, predicate_count);
      free(stages);
      free(traits);
      if (!predicates_ok)
        READER_ERROR_ID(MON_DIAG_INVALID_EFFECT_QUALIFICATION_CONTEXT,
                        lambda_ast->line, lambda_ast->column,
                        "invalid effect qualification context");
    }

    /* A compact arrow labelled with a Core-declared trait is shorthand
     * for a fresh row constrained by that trait:
     *
     *     A -io-> B  ==  A -e-> B where e has io
     *
     * Unknown simple labels remain lexical row binders. Exact effect
     * declarations and trait.operation shorthands retain their nominal
     * interpretation in infer_source_constrain_stage_label. */
    if (scheme) {
      size_t existing = scheme_effect_trait_predicate_count(scheme);
      size_t shorthand = 0;
      for (Type *arrow = scheme->type; arrow && arrow->kind == TYPE_ARROW;
           arrow = arrow->arrow_ret)
        if (compact_effect_label_is_trait(arrow->arrow_effect_name))
          shorthand++;
      size_t total = existing + shorthand;
      size_t *stages = total ? malloc(total * sizeof(*stages)) : NULL;
      const char **traits = total ? malloc(total * sizeof(*traits)) : NULL;
      if (total && (!stages || !traits)) {
        free(stages);
        free(traits);
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, lambda_ast->line,
                        lambda_ast->column,
                        "out of memory elaborating compact effect trait");
      }
      for (size_t i = 0; i < existing; i++) {
        stages[i] = scheme_effect_trait_predicate_stage(scheme, i);
        traits[i] = scheme_effect_trait_predicate_name(scheme, i);
      }
      size_t at = existing;
      size_t stage = 0;
      for (Type *arrow = scheme->type; arrow && arrow->kind == TYPE_ARROW;
           arrow = arrow->arrow_ret, stage++) {
        if (!compact_effect_label_is_trait(arrow->arrow_effect_name))
          continue;
        stages[at] = stage;
        traits[at++] = arrow->arrow_effect_name;
      }
      bool predicates_ok = !shorthand || scheme_set_effect_trait_predicates(
                                             scheme, stages, traits, total);
      free(stages);
      free(traits);
      if (!predicates_ok)
        READER_ERROR_ID(MON_DIAG_INVALID_EFFECT_QUALIFICATION_CONTEXT,
                        lambda_ast->line, lambda_ast->column,
                        "invalid compact effect trait context");
    }

    size_t failing_effect_stage = SIZE_MAX;
    const char *failing_effect_label = NULL;
    if (require_explicit_effect_arrows && scheme && declared_t) {
      Type *arrow = scheme->type;
      for (size_t stage = 0; arrow && arrow->kind == TYPE_ARROW;
           stage++, arrow = arrow->arrow_ret) {
        if (arrow->arrow_effect_name)
          continue;
        char *required = missing_effect_arrow_label(ctx, scheme, stage);
        if (!required)
          continue;
        const char *parameter = type_to_string(arrow->arrow_param);
        const char *result = type_to_string(arrow->arrow_ret);
        READER_ERROR_ID(
            MON_DIAG_EFFECT_ANNOTATION_REQUIRED, lambda_ast->line,
            lambda_ast->column,
            "\n"
            "    • Missing effect annotation for definition ‘%s’\n"
            "    • Arrow stage: %zu\n"
            "    • Inferred effect: %s\n"
            "    • Required arrow: %s -%s-> %s\n"
            "   - Hint: add the inferred effect to the function signature",
            name, stage + 1, required, parameter, required, result);
      }
    }
    if (scheme &&
        !infer_validate_effect_annotations(ctx, scheme, &failing_effect_stage,
                                           &failing_effect_label)) {
      READER_ERROR_ID(
          MON_DIAG_EFFECT_CONTRACT_MISMATCH, lambda_ast->line,
          lambda_ast->column,
          "\n"
          "    • Effect contract%s for definition ‘%s’\n"
          "    • Arrow stage: %zu\n"
          "    • Declared effect: %s\n"
          "   - Hint: make the body effect match the declared row",
          lambda_ast->lambda.effect_qualifier_count ? " does not satisfy trait"
                                                    : " mismatch",
          name, failing_effect_stage == SIZE_MAX ? 0 : failing_effect_stage + 1,
          failing_effect_label ? failing_effect_label : "<unknown>");
    }

    if (qtt_compiler_analysis_enabled()) {
      source_grades = qtt_source_grade_scheme(lambda_ast, ctx,
                                              qtt_compiler_module_id(filename));
      if (source_grades.status == QTT_SOURCE_GRADES_OUT_OF_MEMORY)
        READER_ERROR_ID(
            MON_DIAG_FRONTEND_OUT_OF_MEMORY, lambda_ast->line,
            lambda_ast->column,
            "out of memory while deriving quantitative scheme for '%s'", name);
      /* Source-grade extraction is an optional refinement over the HM
       * scheme.  HM may accept evaluator-generated or macro-shaped source
       * whose binder identities/shape are unavailable to this pass; retain
       * the definition and leave its quantitative scheme unspecified rather
       * than turning an analysis limitation into a source error. */
      if (source_grades.status == QTT_SOURCE_GRADES_OK) {
        scheme_set_grade_scheme(scheme, source_grades.scheme);
      }
      qtt_compiler_register_definition(filename, name, lambda_ast);
      char *portable_hm = infer_type_scheme_serialize(scheme);
      if (portable_hm) {
        (void)qtt_compiler_register_hm_scheme(filename, name, portable_hm);
        free(portable_hm);
      }
      InferCallableContract portable = {0};
      if (infer_callable_contract_from_scheme(&portable, scheme)) {
        char *encoded = infer_callable_contract_serialize(&portable);
        uint64_t fingerprint = infer_callable_contract_fingerprint(&portable);
        if (encoded && fingerprint)
          (void)qtt_compiler_register_callable_contract(filename, name, encoded,
                                                        fingerprint);
        free(encoded);
        infer_callable_contract_free(&portable);
      }
    }

    /* Sanity check: if HM poisoned the first param to an arrow type
     * EnvEntry gets its own clone so free_entry_fields() can
     * safely call scheme_free() without double-freeing.        */
    infer_env_insert(ienv, name, scheme);
    /* with '?' but the inferred return type resolves to Nil or
     * Optional, the function can return nil without declaring it.
     * Force the user to annotate the return type with '?'.        */
    if (lambda_ast && lambda_ast->type == AST_LAMBDA &&
        lambda_ast->lambda.return_type) {
      const char *decl_ret = lambda_ast->lambda.return_type;
      Type *declared_return_type = type_from_name(decl_ret);
      bool decl_is_optional = declared_return_type &&
                              (declared_return_type->kind == TYPE_OPTIONAL ||
                               declared_return_type->kind == TYPE_NIL);
      type_free(declared_return_type);

      if (!decl_is_optional) {
        /* Walk the inferred arrow chain to find the return type */
        Type *inf_ret = subst_apply(ctx->subst, inferred);
        while (inf_ret && inf_ret->kind == TYPE_ARROW)
          inf_ret = inf_ret->arrow_ret;
        inf_ret = subst_apply(ctx->subst, inf_ret);

        if (inf_ret &&
            (inf_ret->kind == TYPE_NIL || inf_ret->kind == TYPE_OPTIONAL)) {
          READER_ERROR_ID(
              MON_DIAG_NIL_RETURN_REQUIRES_OPTIONAL_TYPE, lambda_ast->line,
              lambda_ast->column,
              "\n"
              "    • Function ‘%s’ can return nil but return type '%s' does "
              "not end with ‘?’\n"
              "  - Hint: change the return type to '%s?' to allow nil returns",
              name, decl_ret, decl_ret);
        }
      }
    }

    if (!scheme_add_lambda_class_predicates(scheme, lambda_ast))
      READER_ERROR_ID(MON_DIAG_INCOMPATIBLE_TYPES, lambda_ast->line,
                      lambda_ast->column,
                      "invalid class constraint in signature of '%s'", name);
    infer_env_insert(ienv, name, scheme);
    env_set_scheme(env, name, scheme_clone(scheme));
  }

  if (!ctx->had_error && qtt_compiler_diagnostics_enabled()) {
    uint64_t module_id = qtt_compiler_module_id(filename);
    QttShadowEvidence evidence = qtt_shadow_collect_lambda_in_env(
        lambda_ast, module_id, qtt_compiler_signatures(filename));
    QttShadowResult shadow = evidence.summary;
    fprintf(stderr, "[qtt-shadow] %s: %s", name,
            qtt_shadow_status_name(shadow.status));
    if (shadow.status == QTT_SHADOW_VERIFIED)
      fprintf(stderr,
              " (%zu blocks, %zu instructions, %zu types, grades=%zu, "
              "erased=%zu, hm-scheme=%zu, applications=%zu)",
              shadow.block_count, shadow.instruction_count,
              shadow.canonical_type_count, shadow.graded_parameter_count,
              shadow.erased_parameter_count, scheme_grade_count(scheme),
              infer_grade_application_count(ctx));
    else
      fprintf(stderr,
              " (params=%zu body=%zu core=%d validation=%d lower=%d verify=%d, "
              "applications=%zu)",
              shadow.parameter_count, shadow.body_count, shadow.core_error,
              shadow.core_validation, shadow.lower_error,
              shadow.verification_error, infer_grade_application_count(ctx));
    if (source_grades.status == QTT_SOURCE_GRADES_OK) {
      fputs(" source-grades=", stderr);
      for (size_t i = 0; i < source_grades.count; i++) {
        if (i)
          fputc(',', stderr);
        if (source_grades.solved[i].is_omega)
          fputs("omega", stderr);
        else
          fprintf(stderr, "%llu",
                  (unsigned long long)source_grades.solved[i].finite);
      }
      fprintf(stderr, " closure-entries=%zu", source_grades.closure_count);
      fprintf(stderr, " closure-param-entries=%zu",
              source_grades.substitutable_closure_count);
      fprintf(stderr, " closure-domains=%zu",
              source_grades.closure_domain_count);
      fprintf(stderr, " invoked-closure-instances=%zu",
              source_grades.invoked_closure_instance_count);
      fprintf(stderr, " callable-parameters=%zu",
              source_grades.callable_parameter_count);
      fprintf(stderr, " callable-domains=%zu",
              source_grades.callable_domain_count);
      if (source_grades.closure_count) {
        fputs(" closure-latent=", stderr);
        for (size_t i = 0; i < source_grades.closure_count; i++) {
          if (i)
            fputc(',', stderr);
          if (source_grades.closure_solved[i].is_omega)
            fputs("omega", stderr);
          else
            fprintf(stderr, "%llu",
                    (unsigned long long)source_grades.closure_solved[i].finite);
        }
      }
      fprintf(stderr, " result-closures=%zu",
              source_grades.result_closure_count);
    }
    const QttEffectScheme *effect_evidence = scheme->effect_scheme;
    if (effect_evidence &&
        qtt_effect_scheme_evidence_fingerprint(effect_evidence)) {
      char *coverage = qtt_effect_coverage_format(
          qtt_effect_scheme_coverage_gaps(effect_evidence));
      fprintf(stderr,
              " effect-constraints=%zu effect-certificate=#%016llx "
              "effect-status=%s effect-coverage=%s",
              qtt_effect_scheme_evidence_count(effect_evidence),
              (unsigned long long)qtt_effect_scheme_evidence_fingerprint(
                  effect_evidence),
              qtt_effect_scheme_evidence_status(effect_evidence) ==
                      QTT_EFFECT_EVIDENCE_RESIDUAL
                  ? "residual"
                  : "solved",
              coverage ? coverage : "unavailable");
      free(coverage);
    }
    fputc('\n', stderr);
    qtt_shadow_evidence_free(&evidence);
  }

  qtt_source_grade_result_free(&source_grades);
  infer_expression_judgment_free(&inferred_judgment);
  infer_ctx_free(ctx);
  infer_env_free(child);
  return scheme;
}

/* Return the element type of a collection type, or NULL if not a collection. */
static Type *collection_element_type(Type *t) {
  if (!t)
    return NULL;
  if (t->kind == TYPE_STRING)
    return type_char();
  if (t->kind == TYPE_LIST && t->list_elem)
    return t->list_elem;
  if (t->kind == TYPE_LIST && t->list_count == 1 && t->list_types)
    return t->list_types[0];
  if (t->kind == TYPE_ARR && t->arr_element_type)
    return t->arr_element_type;
  if (t->kind == TYPE_SET && t->element_type)
    return t->element_type;
  if (t->kind == TYPE_APP && t->app_constructor &&
      strcmp(t->app_constructor, "Set") == 0)
    return t->app_arg;
  /* untyped Coll — element type unknown */
  return NULL;
}

static bool call_type_is_mat(const Type *type) {
  return type && ((type->kind == TYPE_LAYOUT && type->layout_name &&
                   strcmp(type->layout_name, "Mat") == 0) ||
                  (type->kind == TYPE_APP && type->app_constructor &&
                   strcmp(type->app_constructor, "Mat") == 0));
}

static Type *call_mat_element_type(Type *type) {
  if (call_type_is_mat(type))
    return type->kind == TYPE_LAYOUT ? type->element_type : type->app_arg;
  if (type && type->kind == TYPE_ARR && type->arr_element_type) {
    if (!type->arr_is_matrix)
      return type->arr_element_type;
    Type *element = type;
    while (element->arr_element_type &&
           element->arr_element_type->kind == TYPE_ARR &&
           element->arr_element_type->arr_is_matrix)
      element = element->arr_element_type;
    return element->arr_element_type;
  }
  if (type && type->kind == TYPE_COLL)
    return type->element_type;
  return NULL;
}

static bool call_types_compatible(Type *param, Type *arg) {
  if (!param || !arg)
    return true;
  while (param->kind == TYPE_LIST && param->list_count == 1 &&
         param->list_types && param->list_types[0])
    param = param->list_types[0];
  while (arg->kind == TYPE_LIST && arg->list_count == 1 && arg->list_types &&
         arg->list_types[0])
    arg = arg->list_types[0];
  bool param_is_mat = call_type_is_mat(param);
  bool arg_is_mat = call_type_is_mat(arg);
  if (param_is_mat || arg_is_mat) {
    bool arg_is_shaped = arg_is_mat ||
                         (arg->kind == TYPE_ARR && arg->arr_element_type) ||
                         arg->kind == TYPE_COLL;
    bool param_is_shaped =
        param_is_mat || (param->kind == TYPE_ARR && param->arr_element_type) ||
        param->kind == TYPE_COLL;
    if ((param_is_mat && !arg_is_shaped) || (arg_is_mat && !param_is_shaped))
      return false;
    Type *param_element = call_mat_element_type(param);
    Type *arg_element = call_mat_element_type(arg);
    return !param_element || !arg_element ||
           call_types_compatible(param_element, arg_element);
  }
  if (param->kind == TYPE_VAR || param->kind == TYPE_UNKNOWN ||
      arg->kind == TYPE_VAR || arg->kind == TYPE_UNKNOWN)
    return true;
  if ((param->kind == TYPE_UNION || param->kind == TYPE_INTERSECTION ||
       param->kind == TYPE_ANY) &&
      type_is_subtype(arg, param))
    return true;
  if (param->kind == TYPE_OPTIONAL &&
      (arg->kind == TYPE_NIL || type_is_subtype(arg, param->element_type)))
    return true;
  if (param->kind == arg->kind)
    return true;
  if ((arg->kind == TYPE_NIL && param->kind == TYPE_OPTIONAL) ||
      (arg->kind == TYPE_OPTIONAL && param->kind == TYPE_NIL))
    return true;
  if (text_path_byte_pointer_compatible(param, arg))
    return true;

  if (param->kind == TYPE_FINITE_SET &&
      (arg->kind == TYPE_INT || arg->kind == TYPE_INT_ARBITRARY ||
       arg->kind == TYPE_FLOAT || arg->kind == TYPE_CHAR ||
       arg->kind == TYPE_STRING || arg->kind == TYPE_KEYWORD))
    return true;

  bool arg_is_int = (arg->kind == TYPE_INT || arg->kind == TYPE_HEX ||
                     arg->kind == TYPE_BIN || arg->kind == TYPE_OCT ||
                     arg->kind == TYPE_INT_ARBITRARY);
  bool param_is_int =
      (param->kind == TYPE_INT || param->kind == TYPE_INT_ARBITRARY);
  bool arg_is_float = (arg->kind == TYPE_FLOAT || arg->kind == TYPE_F32 ||
                       arg->kind == TYPE_F80);
  bool param_is_float = (param->kind == TYPE_FLOAT || param->kind == TYPE_F32 ||
                         param->kind == TYPE_F80);
  if ((arg_is_int && param_is_int) || (arg_is_float && param_is_float) ||
      (arg_is_int && param_is_float))
    return true;

  bool arg_is_set_app = arg->kind == TYPE_APP && arg->app_constructor &&
                        strcmp(arg->app_constructor, "Set") == 0;
  bool param_is_set_app = param->kind == TYPE_APP && param->app_constructor &&
                          strcmp(param->app_constructor, "Set") == 0;
  bool arg_is_coll =
      (arg->kind == TYPE_LIST || arg->kind == TYPE_ARR ||
       arg->kind == TYPE_SET || arg->kind == TYPE_MAP ||
       arg->kind == TYPE_COLL || arg->kind == TYPE_STRING || arg_is_set_app);
  bool param_is_coll = (param->kind == TYPE_LIST || param->kind == TYPE_ARR ||
                        param->kind == TYPE_SET || param->kind == TYPE_MAP ||
                        param->kind == TYPE_COLL ||
                        param->kind == TYPE_STRING || param_is_set_app);
  return arg_is_coll && param_is_coll;
}

static bool call_types_structurally_unifiable(Type *left, Type *right) {
  if (!left || !right)
    return false;
  if (left->kind == TYPE_VAR || left->kind == TYPE_UNKNOWN ||
      right->kind == TYPE_VAR || right->kind == TYPE_UNKNOWN)
    return true;
  if (left->kind != right->kind)
    return false;
  switch (left->kind) {
  case TYPE_ARROW:
    return call_types_structurally_unifiable(left->arrow_param,
                                             right->arrow_param) &&
           call_types_structurally_unifiable(left->arrow_ret, right->arrow_ret);
  case TYPE_APP:
    return left->app_constructor && right->app_constructor &&
           strcmp(left->app_constructor, right->app_constructor) == 0 &&
           call_types_structurally_unifiable(left->app_arg, right->app_arg);
  case TYPE_LIST:
    if (left->list_count != right->list_count)
      return false;
    for (int i = 0; i < left->list_count; i++)
      if (!call_types_structurally_unifiable(left->list_types[i],
                                             right->list_types[i]))
        return false;
    return true;
  case TYPE_COLL:
  case TYPE_OPTIONAL:
    return call_types_structurally_unifiable(left->element_type,
                                             right->element_type);
  case TYPE_ARR:
    return left->arr_is_matrix == right->arr_is_matrix &&
           call_types_structurally_unifiable(left->arr_element_type,
                                             right->arr_element_type);
  case TYPE_MAP:
    return call_types_structurally_unifiable(left->map_key_type,
                                             right->map_key_type) &&
           call_types_structurally_unifiable(left->map_value_type,
                                             right->map_value_type);
  default:
    return types_equal(left, right);
  }
}

bool env_hm_check_call(Env *env, const char *name, Type **arg_types, int n,
                       const char *filename, int line, int col) {
  InferEnv *ienv = env_get_infer(env);
  if (!ienv)
    return true;

  InferCtx *ctx =
      env_infer_ctx_create(env, ienv, filename ? filename : "<check>");

  TypeScheme *sc = infer_env_lookup(ctx, name);
  if (!sc) {
    infer_ctx_free(ctx);
    return true;
  }
  Type *inst = infer_instantiate(ctx, sc);
  bool has_class_obligations = sc->class_predicate_count > 0;
  Type *cursor = inst;
  /* fprintf(stderr, "DEBUG hm_check_call entry: name=%s sc->quantified_count=%d
   * sc->type_kind=%d inst_kind=%d\n", */
  /*         name, */
  /*         sc->quantified_count, */
  /*         sc->type ? sc->type->kind : -1, */
  /*         inst ? inst->kind : -1); */
  bool ok = true;

  EnvEntry *ee = env_lookup(env, name);
  int source_hidden_count =
      ee && ee->source_ast && ee->source_ast->type == AST_LAMBDA
          ? ee->source_ast->lambda.hidden_index_count
          : 0;
  int visible_param_count =
      ee && ee->source_ast && ee->source_ast->type == AST_LAMBDA
          ? ee->source_ast->lambda.param_count - source_hidden_count
          : 0;
  int scheme_arrow_count = 0;
  for (Type *arrow = inst; arrow && arrow->kind == TYPE_ARROW;
       arrow = arrow->arrow_ret)
    scheme_arrow_count++;
  int hidden_arrow_count = scheme_arrow_count - visible_param_count;
  if (hidden_arrow_count < 0)
    hidden_arrow_count = 0;
  if (hidden_arrow_count > source_hidden_count)
    hidden_arrow_count = source_hidden_count;
  for (int i = 0;
       i < hidden_arrow_count && cursor && cursor->kind == TYPE_ARROW; i++)
    cursor = cursor->arrow_ret;

  for (int i = 0; i < n && cursor && cursor->kind == TYPE_ARROW; i++) {
    Type *param = cursor->arrow_param;
    Type *arg = arg_types[i];
    Type *orig_param = param;
    Type *orig_arg = arg;

    bool is_rest_slot =
        ee && i + source_hidden_count == ee->param_count - 1 &&
        ee->source_ast && ee->source_ast->type == AST_LAMBDA &&
        ee->source_ast->lambda.param_count > 0 &&
        ee->source_ast->lambda.params[ee->source_ast->lambda.param_count - 1]
            .is_rest;

    if (is_rest_slot) {
      Type *rest_elem =
          collection_element_type(ee->params[i + source_hidden_count].type);
      if (!rest_elem && param && param->kind == TYPE_LIST)
        rest_elem = collection_element_type(param);
      if (!rest_elem)
        rest_elem = type_unknown();

      for (int j = i; j < n; j++) {
        Type *rest_arg = arg_types[j];
        if (!call_types_compatible(rest_elem, rest_arg)) {
          char param_str[256];
          char arg_str[256];
          strncpy(param_str, type_to_string(rest_elem), sizeof(param_str) - 1);
          param_str[sizeof(param_str) - 1] = '\0';
          strncpy(arg_str, type_to_string(rest_arg), sizeof(arg_str) - 1);
          arg_str[sizeof(arg_str) - 1] = '\0';
          READER_ERROR_ID(
              MON_DIAG_INCOMPATIBLE_TYPES, line, col,
              "\n"
              "    • Couldn't match expected type '%s' with actual type '%s'\n"
              "    • In argument %d of a call to ‘%s’\n"
              "  - Hint: variadic argument %d must be %s, but you passed %s",
              param_str, arg_str, j + 1, name, j + 1, param_str, arg_str);
        }
      }
      break;
    }

    if (ee && i < ee->param_count && ee->params[i].type && arg) {
      Type *decl_param = ee->params[i].type;
      if (decl_param->kind == TYPE_LIST && decl_param->list_count > 1 &&
          arg->kind == TYPE_LIST && arg->list_count > 0) {

        /* Copy strings locally since type_to_string uses static buffers */
        char exp_t_str[256];
        strncpy(exp_t_str, type_to_string(decl_param), sizeof(exp_t_str) - 1);
        exp_t_str[sizeof(exp_t_str) - 1] = '\0';

        char act_t_str[256];
        strncpy(act_t_str, type_to_string(arg), sizeof(act_t_str) - 1);
        act_t_str[sizeof(act_t_str) - 1] = '\0';

        if (decl_param->list_count != arg->list_count) {
          READER_ERROR_ID(
              MON_DIAG_TUPLE_SIZE_MISMATCH, line, col,
              "\n"
              "    • Couldn't match expected list size %d with actual size %d\n"
              "    • In argument %d of a call to ‘%s’\n"
              "    • Expected type: %s\n"
              "    • Provided type: %s\n"
              "  - Hint: the function expects exactly %d elements, but you "
              "passed a list of %d",
              decl_param->list_count, arg->list_count, i + 1, name, exp_t_str,
              act_t_str, decl_param->list_count, arg->list_count);
        } else {
          for (int j = 0; j < decl_param->list_count; j++) {
            Type *dt = decl_param->list_types[j];
            Type *at = arg->list_types[j];
            bool mismatch = false;

            if (dt->kind != at->kind) {
              bool dt_int = (dt->kind == TYPE_INT || dt->kind == TYPE_HEX ||
                             dt->kind == TYPE_BIN || dt->kind == TYPE_OCT ||
                             dt->kind == TYPE_INT_ARBITRARY);
              bool at_int = (at->kind == TYPE_INT || at->kind == TYPE_HEX ||
                             at->kind == TYPE_BIN || at->kind == TYPE_OCT ||
                             at->kind == TYPE_INT_ARBITRARY);
              bool dt_float = (dt->kind == TYPE_FLOAT || dt->kind == TYPE_F32 ||
                               dt->kind == TYPE_F80);
              bool at_float = (at->kind == TYPE_FLOAT || at->kind == TYPE_F32 ||
                               at->kind == TYPE_F80);

              /* Allow standard numeric widening but catch hard mismatches */
              if (!(dt_int && at_int) && !(dt_float && at_float) &&
                  !(dt_float && at_int) &&
                  !(dt->kind == TYPE_UNKNOWN || at->kind == TYPE_UNKNOWN ||
                    dt->kind == TYPE_VAR || at->kind == TYPE_VAR)) {
                mismatch = true;
              }
            }

            if (mismatch) {
              char dt_str[128];
              strncpy(dt_str, type_to_string(dt), sizeof(dt_str) - 1);
              dt_str[sizeof(dt_str) - 1] = '\0';

              char at_str[128];
              strncpy(at_str, type_to_string(at), sizeof(at_str) - 1);
              at_str[sizeof(at_str) - 1] = '\0';

              const char *suffix = (j == 0)   ? "st"
                                   : (j == 1) ? "nd"
                                   : (j == 2) ? "rd"
                                              : "th";

              READER_ERROR_ID(
                  MON_DIAG_INCOMPATIBLE_TYPES, line, col,
                  "\n"
                  "    • Couldn't match expected type '%s' with "
                  "actual type '%s' at list index %d\n"
                  "    • In argument %d of a call to ‘%s’\n"
                  "    • Expected type: %s\n"
                  "    • Provided type: %s\n"
                  "  - Hint: the function expects the %d%s element to "
                  "be '%s', but you passed '%s'",
                  dt_str, at_str, j, i + 1, name, exp_t_str, act_t_str, j + 1,
                  suffix, dt_str, at_str);
            }
          }
        }
      }
    }

    /* fprintf(stderr, "DEBUG hm_check_call: name=%s i=%d param_kind=%d
     * arg_kind=%d\n", */
    /*         name, i, */
    /*         param ? (int)param->kind : -1, */
    /*         arg   ? (int)arg->kind   : -1); */
    if (param && param->kind != TYPE_VAR && param->kind != TYPE_UNKNOWN &&
        arg && arg->kind != TYPE_VAR && arg->kind != TYPE_UNKNOWN) {
      /* If param is TYPE_FN, check if it carries an arrow annotation
       * via the source lambda param's type_name (e.g. "Fn :: (Int -> Int)").
       * We recover it from the InferEnv scheme's arrow chain if available. */
      bool arg_is_fn = (arg->kind == TYPE_ARROW || arg->kind == TYPE_FN);
      bool param_is_fn = (param->kind == TYPE_ARROW || param->kind == TYPE_FN);
      bool mismatch = false;
      if (arg_is_fn && !param_is_fn) {
        mismatch = true;
      } else if (!arg_is_fn && param_is_fn) {
        mismatch = true;
      } else if (arg_is_fn && param_is_fn && param->kind == TYPE_ARROW &&
                 arg->kind == TYPE_ARROW) {
        /* Both have full arrow types — compare slot by slot */
        Type *ap = arg->arrow_param;
        Type *pp = param->arrow_param;
        Type *aa = arg;
        Type *pa = param;
        while (ap && pp) {
          bool ap_c = (ap->kind != TYPE_VAR && ap->kind != TYPE_UNKNOWN);
          bool pp_c = (pp->kind != TYPE_VAR && pp->kind != TYPE_UNKNOWN);
          if (ap_c && pp_c && !types_equal(ap, pp) && ap->kind != pp->kind) {
            bool a_int = (ap->kind == TYPE_INT || ap->kind == TYPE_HEX ||
                          ap->kind == TYPE_BIN || ap->kind == TYPE_OCT ||
                          ap->kind == TYPE_INT_ARBITRARY);
            bool p_int =
                (pp->kind == TYPE_INT || pp->kind == TYPE_INT_ARBITRARY);
            if (!(a_int && p_int)) {
              mismatch = true;
              break;
            }
          }
          Type *an = (aa->kind == TYPE_ARROW) ? aa->arrow_ret : NULL;
          Type *pn = (pa->kind == TYPE_ARROW) ? pa->arrow_ret : NULL;
          if (!an || !pn) {
            /* One chain ended before the other — arity mismatch */
            if (an != pn)
              mismatch = true;
            break;
          }
          aa = an;
          ap = aa->kind == TYPE_ARROW ? aa->arrow_param : aa;
          pa = pn;
          pp = pa->kind == TYPE_ARROW ? pa->arrow_param : pa;
        }
        /* After the loop, if param chain is exhausted but arg chain
         * still has arrows (or vice versa), arities differ */
        if (!mismatch) {
          bool aa_done = (aa->kind != TYPE_ARROW);
          bool pa_done = (pa->kind != TYPE_ARROW);
          if (aa_done != pa_done)
            mismatch = true;
        }
      } else if (!arg_is_fn && !param_is_fn && arg->kind != param->kind) {
        /* Allow nil -> Optional */
        if ((arg->kind == TYPE_NIL && param->kind == TYPE_OPTIONAL) ||
            (arg->kind == TYPE_OPTIONAL && param->kind == TYPE_NIL)) {
          /* nil is perfectly compatible with any Optional argument */
        } else if (text_path_byte_pointer_compatible(arg, param)) {
          /* Core String is byte-addressable at the FFI boundary. */
        } else if (adt_type_application_compatible(arg, param)) {
          /* Nullary ADT constructors such as Nothing have the bare
           * layout type, while polymorphic APIs expect Maybe a. */
        } else if (call_types_compatible(param, arg)) {
          /* Literal inhabitants are validated against their finite
           * set before this representation-level call check. */
        } else {
          /* Allow numeric widening: any int kind satisfies Int param */
          bool arg_is_int = (arg->kind == TYPE_INT || arg->kind == TYPE_HEX ||
                             arg->kind == TYPE_BIN || arg->kind == TYPE_OCT ||
                             arg->kind == TYPE_INT_ARBITRARY);
          bool param_is_int =
              (param->kind == TYPE_INT || param->kind == TYPE_INT_ARBITRARY);
          bool arg_is_coll =
              (arg->kind == TYPE_LIST || arg->kind == TYPE_ARR ||
               arg->kind == TYPE_SET || arg->kind == TYPE_MAP ||
               arg->kind == TYPE_COLL || arg->kind == TYPE_STRING);
          bool param_is_coll =
              (param->kind == TYPE_LIST || param->kind == TYPE_ARR ||
               param->kind == TYPE_SET || param->kind == TYPE_MAP ||
               param->kind == TYPE_COLL || param->kind == TYPE_STRING);
          bool arg_is_float = (arg->kind == TYPE_FLOAT ||
                               arg->kind == TYPE_F32 || arg->kind == TYPE_F80);
          bool param_is_float =
              (param->kind == TYPE_FLOAT || param->kind == TYPE_F32 ||
               param->kind == TYPE_F80);
          if (!(arg_is_int && param_is_int) &&
              !(arg_is_float && param_is_float) &&
              !(arg_is_int && param_is_float) &&
              !(arg_is_coll && param_is_coll))
            mismatch = true;
        }
      }
      if (mismatch) {
        /* Use orig_arg/orig_param — arg/param may have been advanced
         * by the arrow-walking loop and type_to_string uses static
         * buffers so we copy the param string before calling again. */
        char param_str[256];
        char arg_str[256];
        strncpy(param_str, type_to_string(orig_param), sizeof(param_str) - 1);
        param_str[sizeof(param_str) - 1] = '\0';
        strncpy(arg_str, type_to_string(orig_arg), sizeof(arg_str) - 1);
        arg_str[sizeof(arg_str) - 1] = '\0';
        const char *arg_desc = arg_str;
        /* Build a full signature string from the scheme type */
        char sig[256] = {0};
        Type *_walk = sc->type;
        bool _first = true;
        while (_walk && _walk->kind == TYPE_ARROW) {
          if (!_first)
            strncat(sig, " -> ", sizeof(sig) - strlen(sig) - 1);
          strncat(sig, type_to_string(_walk->arrow_param),
                  sizeof(sig) - strlen(sig) - 1);
          _first = false;
          _walk = _walk->arrow_ret;
        }
        if (_walk) {
          strncat(sig, " -> ", sizeof(sig) - strlen(sig) - 1);
          strncat(sig, type_to_string(_walk), sizeof(sig) - strlen(sig) - 1);
        }
        READER_ERROR_ID(
            MON_DIAG_INCOMPATIBLE_TYPES, line, col,
            "\n"
            "    • Couldn't match expected type '%s' with actual type '%s'\n"
            "    • In argument %d of a call to ‘%s’\n"
            "    • Of type: %s :: %s\n"
            "  - Hint: argument %d must be %s, but you passed %s",
            param_str, arg_desc, i + 1, name, name, sig, i + 1, param_str,
            arg_desc);
      }
    }
    if (has_class_obligations &&
        call_types_structurally_unifiable(param, arg) &&
        !infer_unify_one(ctx, param, arg, line, col)) {
      ok = false;
      break;
    }
    cursor = cursor->arrow_ret;
  }

  if (ok && has_class_obligations && !infer_unify_all(ctx))
    ok = false;

  /* Cross-argument check: if argument i is a function (arrow) and argument j
   * is a collection, verify that the function's domain matches the
   * collection's element type.  This catches (my-map double "ciao") where
   * double :: Int->Int but String elements are Char.                        */
  {
    /* Find the first function arg and the first collection arg */
    int fn_idx = -1;
    int coll_idx = -1;
    for (int i = 0; i < n; i++) {
      if (!arg_types[i])
        continue;
      bool is_fn =
          (arg_types[i]->kind == TYPE_ARROW || arg_types[i]->kind == TYPE_FN);
      bool is_coll =
          (arg_types[i]->kind == TYPE_STRING ||
           arg_types[i]->kind == TYPE_LIST || arg_types[i]->kind == TYPE_ARR ||
           arg_types[i]->kind == TYPE_COLL);
      if (is_fn && fn_idx < 0)
        fn_idx = i;
      if (is_coll && coll_idx < 0)
        coll_idx = i;
    }

    if (fn_idx >= 0 && coll_idx >= 0) {
      Type *fn_t = arg_types[fn_idx];
      Type *coll_t = arg_types[coll_idx];

      /* Extract the function's input (domain) type */
      Type *fn_domain = (fn_t->kind == TYPE_ARROW) ? fn_t->arrow_param : NULL;

      /* Extract the collection's element type */
      Type *elem_t = collection_element_type(coll_t);

      if (fn_domain && elem_t && fn_domain->kind != TYPE_VAR &&
          fn_domain->kind != TYPE_UNKNOWN && elem_t->kind != TYPE_VAR &&
          elem_t->kind != TYPE_UNKNOWN && fn_domain->kind != elem_t->kind) {

        /* Allow nil -> Optional */
        bool is_opt_nil =
            ((fn_domain->kind == TYPE_NIL && elem_t->kind == TYPE_OPTIONAL) ||
             (fn_domain->kind == TYPE_OPTIONAL && elem_t->kind == TYPE_NIL));

        /* Allow numeric widening (HEX/BIN/OCT/arbitrary all satisfy Int) */
        bool dom_is_int =
            (fn_domain->kind == TYPE_INT || fn_domain->kind == TYPE_HEX ||
             fn_domain->kind == TYPE_BIN || fn_domain->kind == TYPE_OCT ||
             fn_domain->kind == TYPE_INT_ARBITRARY);
        bool elem_is_int =
            (elem_t->kind == TYPE_INT || elem_t->kind == TYPE_HEX ||
             elem_t->kind == TYPE_BIN || elem_t->kind == TYPE_OCT ||
             elem_t->kind == TYPE_INT_ARBITRARY);

        if (!is_opt_nil && !(dom_is_int && elem_is_int)) {
          char dom_str[128], elem_str[128], coll_str[128];
          strncpy(dom_str, type_to_string(fn_domain), sizeof(dom_str) - 1);
          strncpy(elem_str, type_to_string(elem_t), sizeof(elem_str) - 1);
          strncpy(coll_str, type_to_string(coll_t), sizeof(coll_str) - 1);
          dom_str[sizeof(dom_str) - 1] = '\0';
          elem_str[sizeof(elem_str) - 1] = '\0';
          coll_str[sizeof(coll_str) - 1] = '\0';
          READER_ERROR_ID(
              MON_DIAG_INCOMPATIBLE_TYPES, line, col,
              "\n"
              "    • Couldn't match collection element type '%s' with function "
              "domain '%s'\n"
              "    • In call to '%s': the function (argument %d) expects '%s'\n"
              "    • but the collection (argument %d) has element type '%s' "
              "(%s)\n"
              "  - Hint: you cannot map a '%s -> ...' function over a %s",
              elem_str, dom_str, name, fn_idx + 1, dom_str, coll_idx + 1,
              elem_str, coll_str, dom_str, coll_str);
        }
      }
    }
  }

  if (!ok && ctx->had_error && ctx->error_msg[0]) {
    int diagnostic_id =
        ctx->diagnostic_id ? ctx->diagnostic_id : MON_DIAG_INCOMPATIBLE_TYPES;
    READER_ERROR_ID(diagnostic_id, line, col, "%s", ctx->error_msg);
  }

  infer_ctx_free(ctx);
  return ok;
}

bool env_hm_instantiate_call(Env *env, const char *name, Type **out_params,
                             int n, Type **out_ret) {
  InferEnv *ienv = env_get_infer(env);
  if (!ienv)
    return false;

  InferCtx *ctx = env_infer_ctx_create(env, ienv, "<instantiate>");

  TypeScheme *sc = infer_env_lookup(ctx, name);
  if (!sc) {
    infer_ctx_free(ctx);
    return false;
  }
  Type *inst = infer_instantiate(ctx, sc);
  Type *cursor = inst;
  bool complete = true;

  for (int i = 0; i < n; i++) {
    if (cursor && cursor->kind == TYPE_ARROW) {
      out_params[i] = type_clone(subst_apply(ctx->subst, cursor->arrow_param));
      cursor = cursor->arrow_ret;
    } else {
      out_params[i] = type_unknown();
    }
    if (!out_params[i])
      complete = false;
  }
  if (out_ret) {
    Type *result = cursor ? subst_apply(ctx->subst, cursor) : NULL;
    *out_ret = result ? type_clone(result) : type_unknown();
    if (!*out_ret)
      complete = false;
  }

  if (!complete) {
    for (int i = 0; i < n; i++) {
      type_free(out_params[i]);
      out_params[i] = NULL;
    }
    if (out_ret) {
      type_free(*out_ret);
      *out_ret = NULL;
    }
  }

  infer_ctx_free(ctx);
  return complete;
}
