/// module.c — Module system for Monad
//
//  See module.h for the section map. This file mirrors it 1:1.

#include "module.h"
#include "compiler_diagnostic.h"
#include "string_index.h"

#include <ctype.h>
#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/// §1  Includes and constants

//// Memory helpers
//
//  Thin abort-on-OOM wrappers, matching lsp.c's convention. A module
//  system that runs out of memory mid-build has no good recovery story
//  anyway, so we fail loudly and immediately.
//
static void *mod_xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0,
                        0, 0, 0, "out of memory in the module system");
    abort();
  }
  return p;
}

static void *mod_xcalloc(size_t n, size_t sz) {
  void *p = calloc(n, sz);
  if (!p) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0,
                        0, 0, 0, "out of memory in the module system");
    abort();
  }
  return p;
}

static void *mod_xrealloc(void *ptr, size_t n) {
  void *p = realloc(ptr, n);
  if (!p) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0,
                        0, 0, 0, "out of memory in the module system");
    abort();
  }
  return p;
}

static char *mod_xstrdup(const char *s) {
  if (!s)
    return NULL;
  size_t n = strlen(s) + 1;
  char *d = mod_xmalloc(n);
  memcpy(d, s, n);
  return d;
}

/* Grow a heap array to at least (count + 1) slots. */
#define MOD_GROW(ptr, count, cap, type)                                        \
  do {                                                                         \
    if ((count) >= (cap)) {                                                    \
      (cap) = (cap) ? (cap) * 2 : 8;                                           \
      (ptr) = mod_xrealloc((ptr), (cap) * sizeof(type));                       \
    }                                                                          \
  } while (0)

/// §2  Export lists and module declarations

void export_list_init(ExportList *list) {
  list->symbols = NULL;
  list->count = 0;
  list->capacity = 0;
}

void export_list_add(ExportList *list, const char *symbol) {
  MOD_GROW(list->symbols, list->count, list->capacity, char *);
  list->symbols[list->count++] = mod_xstrdup(symbol);
}

bool export_list_contains(const ExportList *list, const char *symbol) {
  for (size_t i = 0; i < list->count; i++) {
    if (strcmp(list->symbols[i], symbol) == 0)
      return true;
  }
  return false;
}

void export_list_free(ExportList *list) {
  for (size_t i = 0; i < list->count; i++)
    free(list->symbols[i]);
  free(list->symbols);
  list->symbols = NULL;
  list->count = 0;
  list->capacity = 0;
}

bool module_name_is_valid(const char *name) {
  if (!name || !*name)
    return false;

  /* Must start with an uppercase letter. */
  if (!isupper((unsigned char)name[0]))
    return false;

  /* May contain letters, digits, dots, and underscores. */
  for (const char *p = name; *p; p++) {
    if (!isalnum((unsigned char)*p) && *p != '.' && *p != '_')
      return false;
  }
  return true;
}

ModuleDecl *module_decl_create(const char *name, ExportMode mode) {
  if (!module_name_is_valid(name))
    return NULL;

  ModuleDecl *decl = calloc(1, sizeof(ModuleDecl));
  decl->name = mod_xstrdup(name);
  decl->mode = mode;
  export_list_init(&decl->exports);
  return decl;
}

void module_decl_add_export(ModuleDecl *decl, const char *symbol) {
  export_list_add(&decl->exports, symbol);
}

void module_decl_add_reexport(ModuleDecl *decl, ReExportDecl *re) {
  MOD_GROW(decl->reexports, decl->reexport_count, decl->reexport_capacity,
           ReExportDecl *);
  decl->reexports[decl->reexport_count++] = re;
}

bool module_decl_is_exported(ModuleDecl *decl, const char *symbol) {
  /* No module declaration => everything is exported (script-style file). */
  if (!decl)
    return true;

  switch (decl->mode) {
  case EXPORT_ALL:
    return true;
  case EXPORT_NONE:
    return false;
  case EXPORT_SELECTED:
    return export_list_contains(&decl->exports, symbol);
  }
  return false;
}

void module_decl_free(ModuleDecl *decl) {
  if (!decl)
    return;
  free(decl->name);
  export_list_free(&decl->exports);
  for (size_t i = 0; i < decl->reexport_count; i++)
    reexport_decl_free(decl->reexports[i]);
  free(decl->reexports);
  free(decl);
}

/// §3  Re-export declarations

ReExportDecl *reexport_decl_create(const char *module_name, bool reexport_all) {
  ReExportDecl *re = mod_xcalloc(1, sizeof(*re));
  re->module_name = mod_xstrdup(module_name);
  re->reexport_all = reexport_all;
  export_list_init(&re->symbols);
  return re;
}

void reexport_decl_add_symbol(ReExportDecl *re, const char *symbol) {
  export_list_add(&re->symbols, symbol);
}

void reexport_decl_free(ReExportDecl *re) {
  if (!re)
    return;
  free(re->module_name);
  export_list_free(&re->symbols);
  free(re);
}

/// §4  Import declarations

ImportDecl *import_decl_create(const char *module_name, const char *alias,
                               ImportMode mode) {
  ImportDecl *decl = mod_xcalloc(1, sizeof(*decl));
  decl->module_name = mod_xstrdup(module_name);
  decl->alias = alias ? mod_xstrdup(alias) : NULL;
  decl->mode = mode;
  decl->qualified = false;
  decl->for_syntax = false;
  decl->symbols = NULL;
  decl->symbol_count = 0;
  return decl;
}

void import_decl_add_symbol(ImportDecl *decl, const char *symbol) {
  decl->symbols =
      mod_xrealloc(decl->symbols, sizeof(char *) * (decl->symbol_count + 1));
  decl->symbols[decl->symbol_count++] = mod_xstrdup(symbol);
}

bool import_decl_includes_symbol(ImportDecl *decl, const char *symbol) {
  switch (decl->mode) {
  case IMPORT_QUALIFIED:
  case IMPORT_UNQUALIFIED:
    return true;

  case IMPORT_SELECTIVE:
    for (size_t i = 0; i < decl->symbol_count; i++) {
      if (strcmp(decl->symbols[i], symbol) == 0)
        return true;
    }
    return false;

  case IMPORT_HIDING:
    for (size_t i = 0; i < decl->symbol_count; i++) {
      if (strcmp(decl->symbols[i], symbol) == 0)
        return false;
    }
    return true;
  }
  return false;
}

/* The prefix used for qualified access: the explicit alias if given,
   otherwise the last dot-component of the module name. */
const char *import_decl_prefix(const ImportDecl *decl) {
  if (decl->alias)
    return decl->alias;
  const char *last_dot = strrchr(decl->module_name, '.');
  return last_dot ? last_dot + 1 : decl->module_name;
}

void import_decl_free(ImportDecl *decl) {
  if (!decl)
    return;
  free(decl->module_name);
  free(decl->alias);
  for (size_t i = 0; i < decl->symbol_count; i++)
    free(decl->symbols[i]);
  free(decl->symbols);
  free(decl);
}

/// §5  Module context (per-file compilation state)

ModuleContext *module_context_create(void) {
  ModuleContext *ctx = mod_xcalloc(1, sizeof(*ctx));
  ctx->import_capacity = 4;
  ctx->imports = mod_xmalloc(sizeof(ImportDecl *) * ctx->import_capacity);
  return ctx;
}

void module_context_free(ModuleContext *ctx) {
  if (!ctx)
    return;
  if (ctx->decl)
    module_decl_free(ctx->decl);
  for (size_t i = 0; i < ctx->import_count; i++)
    import_decl_free(ctx->imports[i]);
  free(ctx->imports);
  free(ctx->current_file);
  free(ctx);
}

void module_context_set_file(ModuleContext *ctx, const char *filename) {
  free(ctx->current_file);
  ctx->current_file = mod_xstrdup(filename);
}

void module_context_set_decl(ModuleContext *ctx, ModuleDecl *decl) {
  if (ctx->decl)
    module_decl_free(ctx->decl);
  ctx->decl = decl;
}

void module_context_add_import(ModuleContext *ctx, ImportDecl *import) {
  MOD_GROW(ctx->imports, ctx->import_count, ctx->import_capacity, ImportDecl *);
  ctx->imports[ctx->import_count++] = import;
}

static bool module_context_has_import(ModuleContext *ctx,
                                      const char *module_name) {
  for (size_t i = 0; i < ctx->import_count; i++) {
    if (strcmp(ctx->imports[i]->module_name, module_name) == 0)
      return true;
  }
  return false;
}

static bool module_path_is_separator(char c) { return c == '/' || c == '\\'; }

static bool module_path_has_component(const char *path, const char *component) {
  if (!path || !component || !*component)
    return false;
  size_t component_len = strlen(component);
  for (const char *at = path; (at = strstr(at, component)) != NULL; at++) {
    bool left_boundary = at == path || module_path_is_separator(at[-1]);
    bool right_boundary = at[component_len] == '\0' ||
                          module_path_is_separator(at[component_len]);
    if (left_boundary && right_boundary)
      return true;
  }
  return false;
}

static bool module_path_has_prefix(const char *path, const char *prefix) {
  if (!path || !prefix || !*prefix)
    return false;
  while (*prefix) {
    if (!*path)
      return false;
    if (module_path_is_separator(*path) && module_path_is_separator(*prefix)) {
      path++;
      prefix++;
      continue;
    }
    if (*path++ != *prefix++)
      return false;
  }
  return *path == '\0' || module_path_is_separator(*path) ||
         module_path_is_separator(prefix[-1]);
}

static bool module_context_is_prelude_file(ModuleContext *ctx) {
  if (!ctx || !ctx->current_file)
    return false;
  if (module_path_has_component(ctx->current_file, "prelude"))
    return true;

  /* Dependency paths are often relative to the importing module's
     directory (for example Data/Bool.mon while cwd is core/prelude).
     Classifying only the spelling of current_file then injects the whole
     prelude into a prelude dependency and creates recursive bootstrap
     cycles such as Functor -> Bool -> Sequence -> Functor. */
  if (ctx->current_file[0] != '/' && ctx->current_file[0] != '\\') {
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) && module_path_has_component(cwd, "prelude"))
      return true;
  }
  return false;
}

static bool module_context_is_core_library_file(ModuleContext *ctx) {
  if (!ctx || !ctx->current_file)
    return false;

  const char *env_core = getenv("MONAD_CORE");
  if (env_core && module_path_has_prefix(ctx->current_file, env_core))
    return true;

  if (module_path_has_prefix(ctx->current_file, "core"))
    return true;

  const char *system_core = "/usr/local/lib/monad/core/";
  return module_path_has_prefix(ctx->current_file, system_core);
}

static bool mon_file_stem(const char *filename, char *out, size_t out_size) {
  size_t len = strlen(filename);
  if (len <= 4 || strcmp(filename + len - 4, ".mon") != 0)
    return false;
  if (len - 4 >= out_size)
    return false;
  memcpy(out, filename, len - 4);
  out[len - 4] = '\0';
  return true;
}

static void module_context_add_prelude_dir(ModuleContext *ctx,
                                           const char *dir) {
  DIR *d = opendir(dir);
  if (!d)
    return;

  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    char module_name[256];
    if (!mon_file_stem(ent->d_name, module_name, sizeof(module_name)))
      continue;
    if (!module_name_is_valid(module_name))
      continue;
    if (ctx->decl && strcmp(ctx->decl->name, module_name) == 0)
      continue;
    if (module_context_has_import(ctx, module_name))
      continue;
    ImportDecl *import =
        import_decl_create(module_name, NULL, IMPORT_UNQUALIFIED);
    import->is_implicit = true;
    import->preserve_existing_unqualified = true;
    /* Subr supplies the implicit Wisp prefix macros, but has no runtime
     * value exports. Keep its bootstrap dependency at expansion phase so
     * generated modules do not call a nonexistent __init_Subr. */
    if (strcmp(module_name, "Subr") == 0)
      import->for_syntax = true;
    module_context_add_import(ctx, import);
  }

  closedir(d);
}

void module_context_add_prelude_imports(ModuleContext *ctx) {
  if (!ctx)
    return;

  /* Prelude modules define the always-available surface. Avoid injecting
     the whole prelude into itself while those files are being compiled. */
  if (module_context_is_prelude_file(ctx))
    return;

  /* Primitive owns the kernel's universe declarations and cannot depend on
     the library that is compiled on top of them. */
  if (module_context_is_core_library_file(ctx) && ctx->decl &&
      ctx->decl->name && strcmp(ctx->decl->name, "Primitive") == 0)
    return;

  /* Core library modules are bootstrapping the prelude itself. When they
     already declare imports, keep that dependency set explicit so modules
     such as Data.Maybe and Coll do not recursively force each other. The
     structural Nat module is a compiler-level foundation for core signatures,
     however; make its exported constructors available unless this is the
     module defining that foundation or the source imported it explicitly. */
  if (module_context_is_core_library_file(ctx) && ctx->import_count > 0) {
    bool defining_builtin_nat = ctx->decl && ctx->decl->name &&
                                strcmp(ctx->decl->name, "Builtin.Nat") == 0;
    if (!defining_builtin_nat &&
        !module_context_has_import(ctx, "Builtin.Nat")) {
      ImportDecl *import =
          import_decl_create("Builtin.Nat", NULL, IMPORT_UNQUALIFIED);
      module_context_add_import(ctx, import);
    }
    if (!module_context_has_import(ctx, "Data.Nat")) {
      ImportDecl *import =
          import_decl_create("Data.Nat", NULL, IMPORT_UNQUALIFIED);
      module_context_add_import(ctx, import);
    }
    return;
  }

  const char *env_core = getenv("MONAD_CORE");
  if (env_core) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/prelude", env_core);
    module_context_add_prelude_dir(ctx, path);
    snprintf(path, sizeof(path), "%s/prelude/Data/Relation.mon", env_core);
    if (!module_context_is_core_library_file(ctx) && access(path, F_OK) == 0 &&
        !module_context_has_import(ctx, "Data.Relation")) {
      ImportDecl *import =
          import_decl_create("Data.Relation", NULL, IMPORT_UNQUALIFIED);
      import->is_implicit = true;
      import->preserve_existing_unqualified = true;
      module_context_add_import(ctx, import);
    }
    return;
  }

  if (access("core/prelude", F_OK) == 0) {
    module_context_add_prelude_dir(ctx, "core/prelude");
    if (!module_context_is_core_library_file(ctx) &&
        access("core/prelude/Data/Relation.mon", F_OK) == 0 &&
        !module_context_has_import(ctx, "Data.Relation")) {
      ImportDecl *import =
          import_decl_create("Data.Relation", NULL, IMPORT_UNQUALIFIED);
      import->is_implicit = true;
      import->preserve_existing_unqualified = true;
      module_context_add_import(ctx, import);
    }
    return;
  }

  module_context_add_prelude_dir(ctx, "/usr/local/lib/monad/core/prelude");
  if (!module_context_is_core_library_file(ctx) &&
      access("/usr/local/lib/monad/core/prelude/Data/Relation.mon", F_OK) ==
          0 &&
      !module_context_has_import(ctx, "Data.Relation")) {
    ImportDecl *import =
        import_decl_create("Data.Relation", NULL, IMPORT_UNQUALIFIED);
    import->is_implicit = true;
    import->preserve_existing_unqualified = true;
    module_context_add_import(ctx, import);
  }
}

/* Find an import by prefix.  The prefix is matched against:
     1. The alias (`:as Name`) if one was given, OR
     2. The last component of the module name when no alias was given.
        e.g. `(import qualified Math)` → prefix "Math" matches module "Math".
        e.g. `(import qualified Std.Math)` → prefix "Math" matches too,
             because the last dot-component of "Std.Math" is "Math".
   This allows `Math.phi` to resolve even when no `:as` was written. */
ImportDecl *module_context_find_import(ModuleContext *ctx, const char *prefix) {
  for (size_t i = 0; i < ctx->import_count; i++) {
    ImportDecl *imp = ctx->imports[i];
    if (strcmp(import_decl_prefix(imp), prefix) == 0)
      return imp;
  }
  return NULL;
}

/// §6  Module registry (global, content-addressed)

//// FNV-1a hashing
//
//  Used both for the registry hash table (32-bit, for bucket selection)
//  and for content-hashing source files for the build cache (64-bit,
//  hex-encoded). FNV-1a is not cryptographically strong, but it is more
//  than adequate for "did this file change" cache invalidation and has
//  negligible cost.
//
static uint64_t fnv1a64(const char *data, size_t len) {
  uint64_t h = 0xcbf29ce484222325ULL;
  for (size_t i = 0; i < len; i++) {
    h ^= (unsigned char)data[i];
    h *= 0x100000001b3ULL;
  }
  return h;
}

static uint32_t fnv1a32_str(const char *s) {
  uint32_t h = 2166136261u;
  while (*s) {
    h ^= (uint32_t)(unsigned char)*s++;
    h *= 16777619u;
  }
  return h;
}

void module_hash_buffer(const char *data, size_t len, char *out) {
  uint64_t h = fnv1a64(data, len);
  snprintf(out, MODULE_HASH_HEX_LEN + 1, "%016" PRIx64, h);
}

ModuleRegistry *module_registry_create(void) {
  ModuleRegistry *registry = mod_xcalloc(1, sizeof(*registry));
  registry->sorted_capacity = 16;
  registry->sorted =
      mod_xmalloc(sizeof(ModuleRegistryEntry *) * registry->sorted_capacity);
  return registry;
}

ModuleRegistryEntry *module_registry_entry_create(const char *name) {
  ModuleRegistryEntry *e = mod_xcalloc(1, sizeof(*e));
  e->source_path = NULL;
  e->dep_names = NULL;
  e->dep_count = 0;
  e->dep_capacity = 0;
  e->content_hash[0] = '\0';
  (void)name;
  return e;
}

void module_registry_entry_add_dep(ModuleRegistryEntry *entry,
                                   const char *dep_name) {
  MOD_GROW(entry->dep_names, entry->dep_count, entry->dep_capacity, char *);
  entry->dep_names[entry->dep_count++] = mod_xstrdup(dep_name);
}

void module_registry_entry_free(ModuleRegistryEntry *entry) {
  if (!entry)
    return;
  module_decl_free(entry->decl);
  free(entry->source_path);
  for (size_t i = 0; i < entry->dep_count; i++)
    free(entry->dep_names[i]);
  free(entry->dep_names);
  free(entry);
}

void module_registry_add(ModuleRegistry *registry, ModuleRegistryEntry *entry) {
  if (!entry->decl || !entry->decl->name)
    return;

  /* Remove any prior entry for this module name first. */
  module_registry_remove(registry, entry->decl->name);

  uint32_t bucket = fnv1a32_str(entry->decl->name) % MODULE_INDEX_BUCKETS;
  entry->next = registry->buckets[bucket];
  registry->buckets[bucket] = entry;

  MOD_GROW(registry->sorted, registry->sorted_count, registry->sorted_capacity,
           ModuleRegistryEntry *);
  registry->sorted[registry->sorted_count++] = entry;
  registry->sorted_dirty = true;
}

ModuleRegistryEntry *module_registry_find(ModuleRegistry *registry,
                                          const char *name) {
  if (!name)
    return NULL;
  uint32_t bucket = fnv1a32_str(name) % MODULE_INDEX_BUCKETS;
  for (ModuleRegistryEntry *e = registry->buckets[bucket]; e; e = e->next) {
    if (e->decl && e->decl->name && strcmp(e->decl->name, name) == 0)
      return e;
  }
  return NULL;
}

ModuleDecl *module_registry_find_decl(ModuleRegistry *registry,
                                      const char *name) {
  ModuleRegistryEntry *e = module_registry_find(registry, name);
  return e ? e->decl : NULL;
}

void module_registry_remove(ModuleRegistry *registry, const char *name) {
  if (!name)
    return;
  uint32_t bucket = fnv1a32_str(name) % MODULE_INDEX_BUCKETS;
  ModuleRegistryEntry **pp = &registry->buckets[bucket];
  while (*pp) {
    ModuleRegistryEntry *e = *pp;
    if (e->decl && e->decl->name && strcmp(e->decl->name, name) == 0) {
      *pp = e->next;
      for (size_t i = 0; i < registry->sorted_count; i++) {
        if (registry->sorted[i] == e) {
          registry->sorted[i] = registry->sorted[--registry->sorted_count];
          registry->sorted_dirty = true;
          break;
        }
      }
      module_registry_entry_free(e);
      return;
    }
    pp = &(*pp)->next;
  }
}

void module_registry_free(ModuleRegistry *registry) {
  if (!registry)
    return;
  for (size_t b = 0; b < MODULE_INDEX_BUCKETS; b++) {
    ModuleRegistryEntry *e = registry->buckets[b];
    while (e) {
      ModuleRegistryEntry *next = e->next;
      module_registry_entry_free(e);
      e = next;
    }
  }
  free(registry->sorted);
  free(registry);
}

/// §7  Dependency graph

char **module_dep_list_from_context(ModuleContext *ctx, size_t *out_count) {
  *out_count = ctx->import_count;
  if (ctx->import_count == 0)
    return NULL;

  char **deps = mod_xmalloc(sizeof(char *) * ctx->import_count);
  for (size_t i = 0; i < ctx->import_count; i++)
    deps[i] = mod_xstrdup(ctx->imports[i]->module_name);
  return deps;
}

void module_dep_list_free(char **deps, size_t count) {
  if (!deps)
    return;
  for (size_t i = 0; i < count; i++)
    free(deps[i]);
  free(deps);
}

//// Topological sort
//
//  Iterative-via-recursion post-order DFS over the dependency graph
//  rooted at `root_module`. Modules with no registry entry (not yet
//  discovered) are included in the order but treated as leaves — the
//  build driver is responsible for discovering and registering them
//  before their dependents are compiled.
//
//  Cycle detection uses a simple three-color (white/grey/black) scheme.
//  On finding a cycle, traversal stops and `cycle_module` is set to the
//  name of the module whose self-dependency closed the cycle.
//
typedef struct {
  unsigned char state; /* 0 = white, 1 = grey, 2 = black */
} DepVisitEntry;

typedef struct {
  DepVisitEntry *entries;
  size_t count;
  size_t capacity;
  StringIndex *by_name;
} DepVisitSet;

static void dep_visit_set_init(DepVisitSet *s) {
  s->entries = NULL;
  s->count = 0;
  s->capacity = 0;
  s->by_name = string_index_create();
}

/* The graph owns all names until this traversal returns; keep borrowed keys
   here instead of duplicating every module name. */
static size_t dep_visit_index(DepVisitSet *s, const char *name) {
  size_t idx;
  if (string_index_get(s->by_name, name, &idx))
    return idx;

  if (s->count >= s->capacity) {
    size_t new_cap = s->capacity ? s->capacity * 2 : 8;
    s->entries = mod_xrealloc(s->entries, new_cap * sizeof(*s->entries));
    s->capacity = new_cap;
  }

  idx = s->count;
  s->entries[idx].state = 0;
  s->count++;
  string_index_insert(s->by_name, name, idx);
  return idx;
}

static void dep_visit_set_free(DepVisitSet *s) {
  string_index_free(s->by_name);
  free(s->entries);
}

static bool dep_dfs(ModuleRegistry *registry, DepVisitSet *visit,
                    const char *name, char ***order, size_t *order_count,
                    size_t *order_cap, char **cycle_module) {
  size_t idx = dep_visit_index(visit, name);
  if (visit->entries[idx].state == 1) {
    *cycle_module = mod_xstrdup(name);
    return false;
  }
  if (visit->entries[idx].state == 2)
    return true;

  visit->entries[idx].state = 1; /* grey */

  ModuleRegistryEntry *entry = module_registry_find(registry, name);
  if (entry) {
    for (size_t i = 0; i < entry->dep_count; i++) {
      if (!dep_dfs(registry, visit, entry->dep_names[i], order, order_count,
                   order_cap, cycle_module))
        return false;
    }
  }

  /* The integer index remains stable when the entries array reallocates. */
  visit->entries[idx].state = 2; /* black */

  MOD_GROW(*order, *order_count, *order_cap, char *);
  (*order)[(*order_count)++] = mod_xstrdup(name);
  return true;
}

ModuleDepOrder *module_dep_order_compute(ModuleRegistry *registry,
                                         const char *root_module) {
  ModuleDepOrder *result = mod_xcalloc(1, sizeof(*result));

  DepVisitSet visit;
  dep_visit_set_init(&visit);

  char **order = NULL;
  size_t order_count = 0, order_cap = 0;
  char *cycle = NULL;

  bool ok = dep_dfs(registry, &visit, root_module, &order, &order_count,
                    &order_cap, &cycle);

  if (!ok) {
    for (size_t i = 0; i < order_count; i++)
      free(order[i]);
    free(order);
    result->order = NULL;
    result->order_count = 0;
    result->cycle_module = cycle;
  } else {
    result->order = order;
    result->order_count = order_count;
    result->cycle_module = NULL;
  }

  dep_visit_set_free(&visit);
  return result;
}

void module_dep_order_free(ModuleDepOrder *order) {
  if (!order)
    return;
  for (size_t i = 0; i < order->order_count; i++)
    free(order->order[i]);
  free(order->order);
  free(order->cycle_module);
  free(order);
}

/// §8  Symbol resolution

char *module_resolve_symbol(ModuleContext *ctx, const char *symbol) {
  /* Already qualified (contains '.')? */
  const char *dot = strchr(symbol, '.');
  if (dot) {
    size_t prefix_len = (size_t)(dot - symbol);
    char *prefix = mod_xmalloc(prefix_len + 1);
    memcpy(prefix, symbol, prefix_len);
    prefix[prefix_len] = '\0';

    ImportDecl *import = module_context_find_import(ctx, prefix);
    free(prefix);

    if (import) {
      const char *sym_name = dot + 1;
      if (import_decl_includes_symbol(import, sym_name))
        return mod_xstrdup(symbol);
    }
    return NULL;
  }

  /* Unqualified: check all non-qualified-only imports. */
  for (size_t i = 0; i < ctx->import_count; i++) {
    ImportDecl *import = ctx->imports[i];
    if (import->mode == IMPORT_QUALIFIED)
      continue;

    if (import_decl_includes_symbol(import, symbol)) {
      const char *prefix = import_decl_prefix(import);
      size_t len = strlen(prefix) + 1 + strlen(symbol) + 1;
      char *result = mod_xmalloc(len);
      snprintf(result, len, "%s.%s", prefix, symbol);
      return result;
    }
  }

  /* Possibly a local symbol. */
  return mod_xstrdup(symbol);
}

bool module_resolve_export(ModuleRegistry *registry, ModuleDecl *decl,
                           const char *symbol) {
  if (!decl)
    return true;

  if (module_decl_is_exported(decl, symbol))
    return true;

  /* Follow re-exports transitively. */
  for (size_t i = 0; i < decl->reexport_count; i++) {
    ReExportDecl *re = decl->reexports[i];

    bool selected =
        re->reexport_all || export_list_contains(&re->symbols, symbol);
    if (!selected)
      continue;

    ModuleDecl *target = module_registry_find_decl(registry, re->module_name);
    if (!target) {
      /* Target not yet registered: trust the re-export declaration. */
      return true;
    }
    if (module_resolve_export(registry, target, symbol))
      return true;
  }

  return false;
}

/// §9  Module file path resolution

// Recursively search dir for <module_name>.mon, returning a strdup'd
// path on success or NULL if not found.
static char *find_mon_recursive(const char *dir, const char *module_name) {
  char target[512];
  snprintf(target, sizeof(target), "%s.mon", module_name);

  DIR *d = opendir(dir);
  if (!d)
    return NULL;

  char *result = NULL;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL && !result) {
    if (ent->d_name[0] == '.')
      continue;

    char full[1024];
    snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);

    if (strcmp(ent->d_name, target) == 0) {
      result = mod_xstrdup(full);
    } else {
      struct stat st;
      if (stat(full, &st) == 0 && S_ISDIR(st.st_mode))
        result = find_mon_recursive(full, module_name);
    }
  }

  closedir(d);
  return result;
}

static bool module_path_under_root(char *candidate, size_t candidate_size,
                                   const char *root, const char *rel,
                                   const char *extension) {
  size_t root_len = strlen(root);
  size_t rel_len = strlen(rel);
  size_t extension_size = strlen(extension) + 1;
  if (root_len >= candidate_size)
    return false;

  size_t remaining = candidate_size - root_len;
  if (remaining <= 1 || rel_len > remaining - 1 ||
      extension_size > remaining - 1 - rel_len)
    return false;

  memcpy(candidate, root, root_len);
  candidate[root_len] = '/';
  memcpy(candidate + root_len + 1, rel, rel_len);
  memcpy(candidate + root_len + 1 + rel_len, extension, extension_size);
  return true;
}

static char *module_builtin_source_path(const char *root, const char *rel) {
  if (strncmp(rel, "Builtin/", sizeof("Builtin/") - 1) != 0)
    return NULL;

  char builtin_rel[512];
  int relative_length =
      snprintf(builtin_rel, sizeof(builtin_rel), "Syntax/Agda/%s", rel);
  if (relative_length < 0 || (size_t)relative_length >= sizeof(builtin_rel))
    return NULL;

  char candidate[4096];
  if (module_path_under_root(candidate, sizeof(candidate), root, builtin_rel,
                             ".mon") &&
      access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);
  if (module_path_under_root(candidate, sizeof(candidate), root, builtin_rel,
                             ".monad") &&
      access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);
  return NULL;
}

char *module_name_to_path(const char *module_name) {
  char rel[512];
  size_t len = strlen(module_name);
  if (len >= sizeof(rel))
    len = sizeof(rel) - 1;
  for (size_t i = 0; i < len; i++)
    rel[i] = (module_name[i] == '.') ? '/' : module_name[i];
  rel[len] = '\0';

  char candidate[4096];

  /* 1. Local: ./ModuleName.mon */
  snprintf(candidate, sizeof(candidate), "%s.mon", rel);
  if (access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);

  /* 1b. Local: ./ModuleName.monad */
  snprintf(candidate, sizeof(candidate), "%s.monad", rel);
  if (access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);

  /* 2. $MONAD_CORE (development without installing) */
  /* Additional source roots are useful for standalone clients and the
     verification runner (for example, tests/fixtures).  Keep this opt-in
     so normal compiler resolution remains checkout/install-local. */
  const char *module_path = getenv("MONAD_MODULE_PATH");
  if (module_path && *module_path) {
    const char *root_part = module_path;
    while (*root_part) {
      const char *next = strchr(root_part, ':');
      size_t root_len = next ? (size_t)(next - root_part) : strlen(root_part);
      char root_stack[4096];
      char *root = root_stack;
      if (root_len >= sizeof(root_stack))
        root = mod_xmalloc(root_len + 1);
      memcpy(root, root_part, root_len);
      root[root_len] = '\0';

      if (root_len) {
        if (module_path_under_root(candidate, sizeof(candidate), root, rel,
                                   ".mon") &&
            access(candidate, F_OK) == 0) {
          if (root != root_stack)
            free(root);
          return mod_xstrdup(candidate);
        }
        if (module_path_under_root(candidate, sizeof(candidate), root, rel,
                                   ".monad") &&
            access(candidate, F_OK) == 0) {
          if (root != root_stack)
            free(root);
          return mod_xstrdup(candidate);
        }
        char *found = find_mon_recursive(root, module_name);
        if (found) {
          if (root != root_stack)
            free(root);
          return found;
        }
      }

      if (root != root_stack)
        free(root);
      root_part = next ? next + 1 : root_part + root_len;
    }
  }

  /* 2b. $MONAD_CORE (development without installing) */
  const char *env_core = getenv("MONAD_CORE");
  if (env_core) {
    snprintf(candidate, sizeof(candidate), "%s/%s.mon", env_core, rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);
    snprintf(candidate, sizeof(candidate), "%s/%s.monad", env_core, rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);

    char *builtin_source = module_builtin_source_path(env_core, rel);
    if (builtin_source)
      return builtin_source;

    snprintf(candidate, sizeof(candidate), "%s/prelude/%s.mon", env_core, rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);
    snprintf(candidate, sizeof(candidate), "%s/prelude/%s.monad", env_core,
             rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);

    char *found = find_mon_recursive(env_core, module_name);
    if (found)
      return found;
  }

  /* 2b. Checkout core. Keep module resolution consistent with main.c's
     monad_core_dir(), which selects ./core for an uninstalled compiler. */
  if (access("core", F_OK) == 0) {
    snprintf(candidate, sizeof(candidate), "core/%s.mon", rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);
    snprintf(candidate, sizeof(candidate), "core/%s.monad", rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);

    char *builtin_source = module_builtin_source_path("core", rel);
    if (builtin_source)
      return builtin_source;

    snprintf(candidate, sizeof(candidate), "core/prelude/%s.mon", rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);
    snprintf(candidate, sizeof(candidate), "core/prelude/%s.monad", rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);

    char *found = find_mon_recursive("core", module_name);
    if (found)
      return found;
  }

  /* Per-user installations place Core under ~/.local. Dependency discovery
     can call this resolver before main.c has published MONAD_CORE, so keep
     PATH-based `monad` invocation relocatable here as well. */
  const char *user_home = getenv("HOME");
  if (user_home && *user_home) {
    char user_core[1024];
    snprintf(user_core, sizeof(user_core), "%s/.local/lib/monad/core",
             user_home);

    snprintf(candidate, sizeof(candidate), "%s/%s.mon", user_core, rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);
    snprintf(candidate, sizeof(candidate), "%s/%s.monad", user_core, rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);

    char *builtin_source = module_builtin_source_path(user_core, rel);
    if (builtin_source)
      return builtin_source;

    snprintf(candidate, sizeof(candidate), "%s/prelude/%s.mon", user_core, rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);
    snprintf(candidate, sizeof(candidate), "%s/prelude/%s.monad", user_core,
             rel);
    if (access(candidate, F_OK) == 0)
      return mod_xstrdup(candidate);

    char *found = find_mon_recursive(user_core, module_name);
    if (found)
      return found;
  }

  /* 3. Installed core */
  snprintf(candidate, sizeof(candidate), "/usr/local/lib/monad/core/%s.mon",
           rel);
  if (access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);
  snprintf(candidate, sizeof(candidate), "/usr/local/lib/monad/core/%s.monad",
           rel);
  if (access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);

  {
    char *builtin_source =
        module_builtin_source_path("/usr/local/lib/monad/core", rel);
    if (builtin_source)
      return builtin_source;
  }

  snprintf(candidate, sizeof(candidate),
           "/usr/local/lib/monad/core/prelude/%s.mon", rel);
  if (access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);
  snprintf(candidate, sizeof(candidate),
           "/usr/local/lib/monad/core/prelude/%s.monad", rel);
  if (access(candidate, F_OK) == 0)
    return mod_xstrdup(candidate);

  {
    char *found = find_mon_recursive("/usr/local/lib/monad/core", module_name);
    if (found)
      return found;
  }

  /* Not found — return the local .mon path; caller reports the error. */
  snprintf(candidate, sizeof(candidate), "%s.mon", rel);
  return mod_xstrdup(candidate);
}

/// §10  Parsing module/import/export forms

static void module_decl_add_grouped_exports(ModuleDecl *decl, AST *node) {
  if (!decl || !node)
    return;

  if (node->type == AST_SYMBOL) {
    if (strcmp(node->symbol, "where") != 0)
      module_decl_add_export(decl, node->symbol);
    return;
  }

  if (node->type == AST_LIST) {
    for (size_t i = 0; i < node->list.count; i++)
      module_decl_add_grouped_exports(decl, node->list.items[i]);
  }
}

static void module_parse_set_diagnostic(ModuleParseDiagnostic *diagnostic,
                                        MonDiagnosticId id, const AST *location,
                                        const char *message) {
  if (!diagnostic)
    return;
  diagnostic->id = id;
  diagnostic->location = location;
  diagnostic->message = message;
}

ModuleDecl *parse_module_decl(AST *ast, ModuleParseDiagnostic *diagnostic) {
  if (diagnostic)
    memset(diagnostic, 0, sizeof(*diagnostic));
  /* (module Name) | (module Name []) | (module Name [f1 f2]) */
  if (ast->type != AST_LIST || ast->list.count < 2)
    return NULL;

  AST *head = ast->list.items[0];
  if (head->type != AST_SYMBOL || strcmp(head->symbol, "module") != 0)
    return NULL;

  AST *name_ast = ast->list.items[1];
  if (name_ast->type != AST_SYMBOL) {
    module_parse_set_diagnostic(diagnostic, MON_DIAG_INVALID_MODULE_DECLARATION,
                                name_ast, "module name must be a symbol");
    return NULL;
  }
  if (!module_name_is_valid(name_ast->symbol)) {
    module_parse_set_diagnostic(
        diagnostic, MON_DIAG_INVALID_MODULE_DECLARATION, name_ast,
        "module name must start with an uppercase letter");
    return NULL;
  }

  if (ast->list.count == 2)
    return module_decl_create(name_ast->symbol, EXPORT_ALL);

  if (ast->list.count != 3) {
    module_parse_set_diagnostic(diagnostic, MON_DIAG_INVALID_MODULE_DECLARATION,
                                ast, "invalid module declaration syntax");
    return NULL;
  }

  AST *exports_ast = ast->list.items[2];
  if (exports_ast->type != AST_ARRAY) {
    module_parse_set_diagnostic(diagnostic, MON_DIAG_INVALID_MODULE_DECLARATION,
                                exports_ast,
                                "invalid export list in module declaration");
    return NULL;
  }

  if (exports_ast->array.element_count == 0)
    return module_decl_create(name_ast->symbol, EXPORT_NONE);

  ModuleDecl *decl = module_decl_create(name_ast->symbol, EXPORT_SELECTED);
  if (!decl)
    return NULL;

  for (size_t i = 0; i < exports_ast->array.element_count; i++)
    module_decl_add_grouped_exports(decl, exports_ast->array.elements[i]);
  return decl;
}

ReExportDecl *parse_export_decl(AST *ast, ModuleParseDiagnostic *diagnostic) {
  if (diagnostic)
    memset(diagnostic, 0, sizeof(*diagnostic));
  /* (export Std.Math)            -> reexport everything from Std.Math
     (export Std.Math [sqrt log]) -> reexport selected symbols       */
  if (ast->type != AST_LIST || ast->list.count < 2)
    return NULL;

  AST *head = ast->list.items[0];
  if (head->type != AST_SYMBOL || strcmp(head->symbol, "export") != 0)
    return NULL;

  AST *name_ast = ast->list.items[1];
  if (name_ast->type != AST_SYMBOL) {
    module_parse_set_diagnostic(diagnostic, MON_DIAG_INVALID_EXPORT_DECLARATION,
                                name_ast,
                                "expected module name in export declaration");
    return NULL;
  }

  if (ast->list.count == 2)
    return reexport_decl_create(name_ast->symbol, /*reexport_all=*/true);

  AST *list_ast = ast->list.items[2];
  if (list_ast->type != AST_ARRAY) {
    module_parse_set_diagnostic(diagnostic, MON_DIAG_INVALID_EXPORT_DECLARATION,
                                list_ast,
                                "expected symbol array in export declaration");
    return NULL;
  }

  ReExportDecl *re =
      reexport_decl_create(name_ast->symbol, /*reexport_all=*/false);
  for (size_t i = 0; i < list_ast->array.element_count; i++) {
    AST *sym = list_ast->array.elements[i];
    if (sym->type == AST_SYMBOL)
      reexport_decl_add_symbol(re, sym->symbol);
  }
  return re;
}

//// Import alias validation
//
//  Aliases (`:as Name`) must start with an uppercase letter, matching
//  module-name conventions. The caller reports violations through the
//  centralized diagnostic engine.
//
static bool import_alias_is_valid(const char *alias) {
  return alias && alias[0] && isupper((unsigned char)alias[0]);
}

ImportDecl *parse_import_decl(AST *ast, ModuleParseDiagnostic *diagnostic) {
  if (diagnostic)
    memset(diagnostic, 0, sizeof(*diagnostic));
  /* (import qualified Std.Math :as Math)
     (import qualified Math)
     (import Std.Math :as Math)
     (import Std.Math [sqrt log])
     (import Std.Math hiding [sqrt log]) */

  if (ast->type != AST_LIST || ast->list.count < 2)
    return NULL;

  AST *head = ast->list.items[0];
  if (head->type != AST_SYMBOL || strcmp(head->symbol, "import") != 0)
    return NULL;

  size_t idx = 1;
  bool qualified = false;
  bool for_syntax = false;

  if (idx < ast->list.count && ast->list.items[idx]->type == AST_SYMBOL &&
      strcmp(ast->list.items[idx]->symbol, "for-syntax") == 0) {
    for_syntax = true;
    idx++;
  }

  if (idx < ast->list.count && ast->list.items[idx]->type == AST_SYMBOL &&
      strcmp(ast->list.items[idx]->symbol, "qualified") == 0) {
    qualified = true;
    idx++;
  }

  if (idx >= ast->list.count || ast->list.items[idx]->type != AST_SYMBOL) {
    module_parse_set_diagnostic(diagnostic, MON_DIAG_INVALID_IMPORT_DECLARATION,
                                ast,
                                "expected module name in import declaration");
    return NULL;
  }
  const char *module_name = ast->list.items[idx]->symbol;
  idx++;

  /* Optional leading :as alias */
  char *alias = NULL;
  if (idx < ast->list.count && ast->list.items[idx]->type == AST_KEYWORD &&
      strcmp(ast->list.items[idx]->keyword, "as") == 0) {
    idx++;
    if (idx >= ast->list.count || ast->list.items[idx]->type != AST_SYMBOL) {
      module_parse_set_diagnostic(diagnostic,
                                  MON_DIAG_INVALID_IMPORT_DECLARATION, ast,
                                  "expected alias after :as");
      return NULL;
    }
    alias = ast->list.items[idx]->symbol;
    if (!import_alias_is_valid(alias)) {
      module_parse_set_diagnostic(
          diagnostic, MON_DIAG_INVALID_IMPORT_ALIAS, ast->list.items[idx],
          "module alias must start with an uppercase letter");
      return NULL;
    }
    idx++;
  }

  ImportMode mode;
  ImportDecl *decl;

  if (qualified) {
    /* A qualified import may also specify hiding or a selective list.
       e.g. (import qualified Math hiding [phi] :as M)
            (import qualified Math [sqrt])
       With neither, it imports everything (qualified). */
    if (idx < ast->list.count) {
      AST *spec = ast->list.items[idx];

      if (spec->type == AST_SYMBOL && strcmp(spec->symbol, "hiding") == 0) {
        idx++;
        if (idx >= ast->list.count || ast->list.items[idx]->type != AST_ARRAY) {
          module_parse_set_diagnostic(diagnostic,
                                      MON_DIAG_INVALID_IMPORT_DECLARATION, ast,
                                      "expected array after 'hiding'");
          return NULL;
        }
        mode = IMPORT_HIDING;
        decl = import_decl_create(module_name, alias, mode);
        AST *symbols_ast = ast->list.items[idx];
        idx++;
        for (size_t i = 0; i < symbols_ast->array.element_count; i++) {
          AST *sym = symbols_ast->array.elements[i];
          if (sym->type == AST_SYMBOL)
            import_decl_add_symbol(decl, sym->symbol);
        }
      } else if (spec->type == AST_ARRAY) {
        mode = IMPORT_SELECTIVE;
        decl = import_decl_create(module_name, alias, mode);
        idx++;
        for (size_t i = 0; i < spec->array.element_count; i++) {
          AST *sym = spec->array.elements[i];
          if (sym->type == AST_SYMBOL)
            import_decl_add_symbol(decl, sym->symbol);
        }
      } else {
        mode = IMPORT_QUALIFIED;
        decl = import_decl_create(module_name, alias, mode);
      }
    } else {
      mode = IMPORT_QUALIFIED;
      decl = import_decl_create(module_name, alias, mode);
    }
    decl->qualified = true;

    /* A trailing :as may appear after hiding/selective spec:
         (import qualified Math hiding [phi] :as M) */
    if (!decl->alias && idx < ast->list.count &&
        ast->list.items[idx]->type == AST_KEYWORD &&
        strcmp(ast->list.items[idx]->keyword, "as") == 0) {
      idx++;
      if (idx < ast->list.count && ast->list.items[idx]->type == AST_SYMBOL) {
        const char *late_alias = ast->list.items[idx]->symbol;
        if (!import_alias_is_valid(late_alias)) {
          module_parse_set_diagnostic(
              diagnostic, MON_DIAG_INVALID_IMPORT_ALIAS, ast->list.items[idx],
              "module alias must start with an uppercase letter");
          import_decl_free(decl);
          return NULL;
        }
        decl->alias = mod_xstrdup(late_alias);
        idx++;
      }
    }
    decl->for_syntax = for_syntax;
    return decl;
  }

  /* Unqualified */
  if (idx < ast->list.count) {
    AST *spec = ast->list.items[idx];

    if (spec->type == AST_SYMBOL && strcmp(spec->symbol, "hiding") == 0) {
      idx++;
      if (idx >= ast->list.count || ast->list.items[idx]->type != AST_ARRAY) {
        module_parse_set_diagnostic(diagnostic,
                                    MON_DIAG_INVALID_IMPORT_DECLARATION, ast,
                                    "expected array after 'hiding'");
        return NULL;
      }
      mode = IMPORT_HIDING;
      decl = import_decl_create(module_name, alias, mode);
      AST *symbols_ast = ast->list.items[idx];
      for (size_t i = 0; i < symbols_ast->array.element_count; i++) {
        AST *sym = symbols_ast->array.elements[i];
        if (sym->type == AST_SYMBOL)
          import_decl_add_symbol(decl, sym->symbol);
      }
    } else if (spec->type == AST_ARRAY) {
      mode = IMPORT_SELECTIVE;
      decl = import_decl_create(module_name, alias, mode);
      for (size_t i = 0; i < spec->array.element_count; i++) {
        AST *sym = spec->array.elements[i];
        if (sym->type == AST_SYMBOL)
          import_decl_add_symbol(decl, sym->symbol);
      }
    } else {
      module_parse_set_diagnostic(diagnostic,
                                  MON_DIAG_INVALID_IMPORT_DECLARATION, ast,
                                  "invalid import specification");
      return NULL;
    }
  } else {
    mode = IMPORT_UNQUALIFIED;
    decl = import_decl_create(module_name, alias, mode);
  }

  decl->qualified = false;
  decl->for_syntax = for_syntax;
  return decl;
}
