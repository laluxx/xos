#ifndef ENV_H
#define ENV_H
#include "compiler_diagnostic.h"
#include "reader.h"
#include "types.h"
#include <llvm-c/Core.h>
#include <stdint.h>

/* Forward declaration — full definition in infer.h */
struct TypeScheme;
struct DepCtx;

#define WISP_MAX_PARAMS 16
typedef enum { PARAM_VALUE, PARAM_FUNC } ParamKind;

typedef enum {
  ENV_VAR,      // a variable
  ENV_BUILTIN,  // a built-in
  ENV_FUNC,     // a user-defined function
  ENV_LAYOUT,   // a layout type definition
  ENV_ADT_CTOR, // an ADT constructor (tag index stored in adt_tag)
} EnvEntryKind;

typedef struct EnvParam {
  char *name;
  Type *type;
} EnvParam;

typedef struct EnvEntry {
  char *name;
  char *docstring; // NULL if none
  EnvEntryKind kind;

  // Variables
  Type *type;
  LLVMValueRef value;
  bool is_mutable;

  /* HM type scheme — set after inference, NULL if not yet inferred.
   * Richer than `type`: carries quantified type variables for
   * polymorphic definitions.  Used by infer_instantiate at call sites. */
  struct TypeScheme *scheme;
  bool scheme_codegen_evidence_only;

  // Arity  (-1 = variadic)
  int arity_min;
  int arity_max;
  ParamKind param_kinds[WISP_MAX_PARAMS]; // per-param: PARAM_FUNC if slot
                                          // expects a function

  // Functions (ENV_FUNC)
  LLVMValueRef func_ref;
  EnvParam *params; // array of named+typed params
  int param_count;
  int lifted_count; // number of hidden captured params (lambda lifting)
  bool is_closure_abi;
  void *closure_env;           // host context passed to closure-ABI imports
  uint8_t closure_env_key[32]; // stable ORC slot identity for cached code
  bool closure_env_key_valid;
  bool is_ffi;
  Type *return_type;
  bool is_opaque; // dependent delta opacity, preserved across module imports
  bool
      is_primitive; // compiler-owned source primitive, preserved across imports

  char *module_name; // Which module this symbol belongs to (NULL for local)
  bool is_exported;  // Whether this symbol is exported
  bool is_implicit_import; // Auto-imported; not re-exported by local export
                           // lists
  char *llvm_name; // mangled LLVM symbol name, snapshot while module is alive

  AST *source_ast; // original define AST, NULL if not available
  bool source_ast_owned;

  /* Source identity belongs to the definition, not to the current REPL
   * request.  Help and diagnostics can therefore report where a live
   * binding came from after its source loader has returned. */
  char *source_name;
  uint32_t source_line;
  uint32_t source_column;

  char *source_text; // original define Source code, NULL if not available
  char *repl_ir;     // latest REPL-generated IR for this binding
  char *header_path; // path to C header for FFI symbols, NULL if not FFI
  int adt_tag;       // tag index for ADT constructors (-1 if not an ADT ctor)

  struct EnvEntry *next;
} EnvEntry;

typedef struct Env {
  EnvEntry **buckets;
  size_t size;
  struct Env *parent;
  struct InferEnv *infer_env; // owned by root Env only; NULL on child scopes
  struct DepCtx *dep_ctx;     // TT Master Global Scope (owned by main)
  MonDiagnosticFormat diagnostic_format;
} Env;

Env *env_create(void);
Env *env_create_child(Env *parent);
void env_set_diagnostic_format(Env *env, MonDiagnosticFormat format);
bool env_reserve_buckets(Env *table, size_t bucket_count);
void env_free(Env *table);
/* Replace source metadata while preserving ownership.  Most entries receive
 * an AST clone; a few short-lived child environments borrow an outer entry's
 * pointer and must pass owned=false. */
void env_entry_set_source_ast(EnvEntry *entry, AST *source_ast, bool owned);
void env_entry_set_source_location(EnvEntry *entry, const char *source_name,
                                   uint32_t line, uint32_t column);

void env_insert(Env *table, const char *name, Type *type, LLVMValueRef value);

void env_insert_with_doc(Env *table, const char *name, Type *type,
                         LLVMValueRef value, const char *docstring);

void env_insert_builtin(Env *table, const char *name, int arity_min,
                        int arity_max, const char *docstring,
                        const ParamKind *param_kinds);
void env_insert_func(Env *table, const char *name, EnvParam *params,
                     int param_count, Type *return_type, LLVMValueRef func_ref,
                     const char *docstring, const ParamKind *param_kinds);
/* Convenience macro — for functions with no higher-order params */
#define env_insert_builtin_simple(t, n, mn, mx, doc)                           \
  env_insert_builtin((t), (n), (mn), (mx), (doc), NULL)

void env_insert_from_module(Env *table, const char *name,
                            const char *module_name, Type *type,
                            LLVMValueRef value, bool is_exported);

EnvEntry *env_lookup(Env *table, const char *name);
void env_remove(Env *table, const char *name);

void env_print(Env *table);
void env_print_entry(EnvEntry *e);

void env_insert_layout(Env *table, const char *name, Type *layout_type,
                       const char *source_text);
Type *env_lookup_layout(Env *table, const char *name);
Type *env_find_layout_with_field(Env *table, const char *field_name);
void env_insert_adt_ctor(Env *table, const char *name, int tag, Type *data_type,
                         LLVMValueRef func_ref);
EnvEntry *env_lookup_adt_ctor(Env *table, const char *name);

bool env_is_local(Env *table, const char *name);

bool env_init_infer(Env *root);
struct InferEnv *env_get_infer(Env *env);
MonDiagnosticId env_check_judgment(Env *env, struct AST *ast, char *error,
                                   size_t error_size, uint32_t *error_line,
                                   uint32_t *error_column);
struct DepDerivation *env_take_judgment_derivation(Env *env);
void env_set_scheme(Env *env, const char *name, struct TypeScheme *scheme);
void env_hm_register_type(Env *env, const char *name, Type *type);
bool env_install_hm_scheme(Env *env, const char *name,
                           const char *portable_hm_scheme);
bool env_set_portable_scheme(Env *env, const char *name,
                             const char *portable_hm_scheme);
bool env_install_callable_contract(Env *env, const char *name,
                                   const char *portable_contract,
                                   uint64_t expected_fingerprint,
                                   const char *portable_hm_scheme);

struct TypeScheme *env_hm_infer_define(Env *env, const char *name,
                                       AST *lambda_ast, const char *filename);
void env_require_explicit_effect_arrows(bool required);

bool env_hm_check_call(Env *env, const char *name, Type **arg_types, int n,
                       const char *filename, int line, int col);
/* On success, each output is an independently owned type valid after the
 * inference context is destroyed. Callers release it with type_free. */
bool env_hm_instantiate_call(Env *env, const char *name, Type **out_params,
                             int n, Type **out_ret);

#endif
