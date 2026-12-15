#include "frontend_transaction.h"

#include "../compiler_diagnostic.h"
#include "../effects/effect.h"
#include "../features.h"
#include "../infer.h"
#include "../qtt/bindings.h"
#include "../qtt/compiler.h"
#include "../qtt/pipeline.h"
#include "../qtt/signature.h"
#include "../types.h"
#include "../wisp.h"

#include <pthread.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A protected host-language call turns source rejection into data instead of
 * process control. Lua documents the mature analogue of this boundary here:
 * https://www.lua.org/manual/5.4/manual.html#4.4
 */

/* The entry probe is a test-orchestration hook, published with release and
 * read with acquire so a probe installed before concurrent parses begins is
 * observed consistently. The context is stored before the probe pointer;
 * installed cells are never freed, so a stale pairing remains valid memory. */
static MonadFrontendEntryProbe frontend_entry_probe;
static void *frontend_entry_probe_context;
static const char *frontend_definition_name(const AST *ast);
static const AST *frontend_definition_lambda(const AST *ast);

static void frontend_oom_diagnostic(MonadFrontendResult *result) {
  if (!result)
    return;
  result->has_diagnostic = true;
  result->diagnostic.id = MON_DIAG_FRONTEND_OUT_OF_MEMORY;
  result->diagnostic.line = 1;
  result->diagnostic.column = 1;
  result->diagnostic.end_column = 1;
  snprintf(result->diagnostic.message, sizeof(result->diagnostic.message),
           "out of memory during type inference");
}

static void frontend_pop_reader_context(ReaderDiagnosticContext *context,
                                        const char *detail) {
  if (!reader_diagnostic_context_pop(context))
    reader_diagnostic_abort_invariant(detail);
}

static uint64_t frontend_module_id(const char *identity) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (const unsigned char *p = (const unsigned char *)identity; *p; p++) {
    hash ^= *p;
    hash *= UINT64_C(1099511628211);
  }
  return hash ? hash : 1;
}

static void frontend_hash_word(uint64_t *hash, uint64_t word) {
  for (size_t i = 0; i < sizeof(word); i++) {
    *hash ^= (unsigned char)(word >> (i * 8));
    *hash *= UINT64_C(1099511628211);
  }
}

static uint64_t
frontend_resource_evidence_fingerprint(const QttShadowEvidence *evidence) {
  if (!evidence || evidence->summary.status != QTT_SHADOW_VERIFIED)
    return 0;
  uint64_t hash = UINT64_C(14695981039346656037);
  frontend_hash_word(&hash, evidence->contract_fingerprint);
  frontend_hash_word(&hash, evidence->summary.block_count);
  frontend_hash_word(&hash, evidence->summary.instruction_count);
  frontend_hash_word(&hash, evidence->result_representation);
  frontend_hash_word(&hash, evidence->result_type_id.value);
  for (size_t i = 0; i < evidence->parameter_count; i++) {
    frontend_hash_word(&hash, evidence->parameters[i].mode);
    frontend_hash_word(&hash, evidence->parameters[i].representation);
    frontend_hash_word(&hash, evidence->parameters[i].type_id.value);
    frontend_hash_word(&hash, evidence->parameters[i].allowance.finite);
    frontend_hash_word(&hash, evidence->parameters[i].allowance.is_omega);
    frontend_hash_word(&hash, evidence->parameters[i].observed.finite);
    frontend_hash_word(&hash, evidence->parameters[i].observed.is_omega);
  }
  for (size_t i = 0; i < evidence->block_count; i++)
    for (size_t j = 0; j < evidence->blocks[i].instruction_count; j++) {
      const QttShadowInstructionEvidence *instruction =
          &evidence->blocks[i].instructions[j];
      frontend_hash_word(&hash, instruction->kind);
      frontend_hash_word(&hash, instruction->representation);
      frontend_hash_word(&hash, instruction->resource.module_id);
      frontend_hash_word(&hash, instruction->resource.binder_id);
    }
  return hash ? hash : 1;
}

struct MonadFrontendState {
  /* The thread that created the state. Sessions are thread-affine, so the
   * creator owns every binding cycle; destroying on any other thread would
   * strand move-bound graphs in the creating thread's TLS. */
  pthread_t owner;
  WispPersistentState *wisp;
  ReaderPersistentState *reader;
  TypesPersistentState *types;
  FeaturePersistentState *features;
};

struct MonadCompilationUnit {
  /* One owner couples semantic context and generated resources, following
   * LLVM's context isolation and ORCv2 resource-tracker lifetime model:
   * https://llvm.org/doxygen/classllvm_1_1LLVMContext.html
   * https://llvm.org/docs/ORCv2.html#resource-trackers
   */
  MonadFrontendState *state;
  ASTList ast;
  /* Γ₀ is stable builtins; source bindings accumulate only in child Δ.
   * Δ becomes publishable iff every judgment succeeds, mirroring ORCv2's
   * all-or-fail materialization responsibility:
   * https://llvm.org/docs/ORCv2.html#materialization-units-and-materialization-responsibility
   */
  InferEnv *infer_base_env;
  InferEnv *infer_env;
  /* Inferred AST annotations borrow context-owned substitution/effect data,
   * so contexts have the unit's arena-like lifetime. LLVM documents the
   * corresponding allocate-together/free-together discipline here:
   * https://llvm.org/doxygen/classllvm_1_1BumpPtrAllocatorImpl.html
   */
  InferCtx **infer_contexts;
  size_t infer_context_count;
  bool *quantitative_usage_available;
  QttQuantity **parameter_usages;
  size_t *parameter_usage_counts;
  QttQuantity **closure_usages;
  size_t *closure_usage_counts;
  MonadQttResourceSummary *resource_summaries;
  char *filename;
  char **i64_imports;
  size_t i64_import_count;
  size_t i64_import_capacity;
  monad_native_address_t *i64_import_addresses;
  monad_native_import_t **i64_import_lifetimes;
  bool parsed;
  bool inferred;
  bool inference_committed;
};

static bool frontend_state_enter(MonadFrontendState *state) {
  if (!state || !wisp_persistent_state_enter(state->wisp))
    return false;
  if (!reader_persistent_state_enter(state->reader))
    goto reader_failed;
  if (!types_persistent_state_enter(state->types))
    goto types_failed;
  if (!feature_persistent_state_enter(state->features))
    goto features_failed;
  return true;
features_failed:
  types_persistent_state_leave(state->types);
types_failed:
  reader_persistent_state_leave(state->reader);
reader_failed:
  wisp_persistent_state_leave(state->wisp);
  return false;
}

static void frontend_state_leave(MonadFrontendState *state) {
  if (!state)
    return;
  feature_persistent_state_leave(state->features);
  types_persistent_state_leave(state->types);
  reader_persistent_state_leave(state->reader);
  wisp_persistent_state_leave(state->wisp);
}

MonadFrontendState *monad_frontend_state_create(void) {
  MonadFrontendState *state = calloc(1, sizeof(*state));
  if (!state)
    return NULL;
  state->owner = pthread_self();
  state->wisp = wisp_persistent_state_create();
  state->reader = reader_persistent_state_create();
  state->types = types_persistent_state_create();
  state->features = feature_persistent_state_create();
  if (!state->wisp || !state->reader || !state->types || !state->features) {
    wisp_persistent_state_destroy(state->wisp);
    reader_persistent_state_destroy(state->reader);
    types_persistent_state_destroy(state->types);
    feature_persistent_state_destroy(state->features);
    free(state);
    return NULL;
  }
  return state;
}

/* A state whose substates were move-bound on another thread cannot be
 * released from here: every *_persistent_state_leave would silently no-op
 * and strand the bound graphs in the owner's TLS. That is an invariant
 * failure of the host, reported the same way as the transaction layer's
 * other ownership invariants. */
static void frontend_state_check_affinity(const MonadFrontendState *state) {
  if (state && !pthread_equal(state->owner, pthread_self())) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_EMBED_WRONG_THREAD, NULL, 0, 0,
                        0, 0, "frontend state destroyed from a foreign thread");
    abort();
  }
}

void monad_frontend_state_destroy(MonadFrontendState *state) {
  if (!state)
    return;
  frontend_state_check_affinity(state);
  wisp_persistent_state_destroy(state->wisp);
  reader_persistent_state_destroy(state->reader);
  types_persistent_state_destroy(state->types);
  feature_persistent_state_destroy(state->features);
  free(state);
}

bool monad_frontend_state_register_arity(MonadFrontendState *state,
                                         const char *name, int arity) {
  if (!state || !name || !frontend_state_enter(state))
    return false;
  wisp_register_arity(name, arity);
  frontend_state_leave(state);
  return true;
}

bool monad_frontend_state_register_nominal(MonadFrontendState *state,
                                           const char *name) {
  if (!name || !name[0] || !frontend_state_enter(state))
    return false;
  bool result = type_nominal_register(name);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_has_nominal(MonadFrontendState *state,
                                      const char *name) {
  if (!name || !name[0] || !frontend_state_enter(state))
    return false;
  bool result = type_nominal_is_registered(name);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_register_alias(MonadFrontendState *state,
                                         const char *alias,
                                         const char *target) {
  if (!alias || !target || !frontend_state_enter(state))
    return false;
  type_alias_register(alias, target);
  frontend_state_leave(state);
  return true;
}

bool monad_frontend_state_alias_targets(MonadFrontendState *state,
                                        const char *alias, const char *target) {
  if (!alias || !target || !frontend_state_enter(state))
    return false;
  bool result = type_name_is_subtype(alias, target);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_register_refinement(MonadFrontendState *state,
                                              const char *name,
                                              const char *predicate,
                                              const char *base_type) {
  if (!name || !predicate || !base_type || !frontend_state_enter(state))
    return false;
  refinement_register(name, predicate, base_type, NULL, NULL);
  frontend_state_leave(state);
  return true;
}

bool monad_frontend_state_has_refinement(MonadFrontendState *state,
                                         const char *name,
                                         const char *predicate) {
  if (!name || !predicate || !frontend_state_enter(state))
    return false;
  const char *stored = refinement_pred_name(name);
  bool result = stored && strcmp(stored, predicate) == 0;
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_register_finite_member(MonadFrontendState *state,
                                                 const char *name,
                                                 const char *member) {
  if (!name || !member || !frontend_state_enter(state))
    return false;
  const char *members[] = {member};
  bool result = finite_type_set_register(name, members, 1);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_finite_contains(MonadFrontendState *state,
                                          const char *name,
                                          const char *member) {
  if (!name || !member || !frontend_state_enter(state))
    return false;
  bool result = finite_type_set_contains_symbol(name, member, NULL);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_register_layout(MonadFrontendState *state,
                                          const char *layout,
                                          const char *field) {
  if (!layout || !field || !frontend_state_enter(state))
    return false;
  ASTLayoutField value = {.name = (char *)field};
  register_layout_fields(layout, &value, 1);
  frontend_state_leave(state);
  return true;
}

bool monad_frontend_state_has_layout_field(MonadFrontendState *state,
                                           const char *layout,
                                           const char *field) {
  if (!layout || !layout[0] || !field || !field[0] ||
      !frontend_state_enter(state))
    return false;
  bool result = layout_registry_has_field(layout, field);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_add_feature(MonadFrontendState *state,
                                      const char *feature) {
  if (!feature || !feature[0] || !frontend_state_enter(state))
    return false;
  bool result = feature_register(feature);
  frontend_state_leave(state);
  return result;
}

bool monad_frontend_state_has_feature(MonadFrontendState *state,
                                      const char *feature) {
  if (!feature || !feature[0] || !frontend_state_enter(state))
    return false;
  bool result = has_feature(feature) != 0;
  frontend_state_leave(state);
  return result;
}

WispInputStatus monad_frontend_classify_input(MonadFrontendState *state,
                                              const char *source,
                                              bool terminated_by_blank_line) {
  if (!state || !frontend_state_enter(state))
    return WISP_INPUT_INVALID;
  WispInputStatus status =
      wisp_classify_input(source, terminated_by_blank_line);
  frontend_state_leave(state);
  return status;
}

void monad_frontend_set_entry_probe(MonadFrontendEntryProbe probe,
                                    void *context) {
  frontend_entry_probe_context = context;
  __atomic_store_n(&frontend_entry_probe, probe, __ATOMIC_RELEASE);
}

static void frontend_capture(void *opaque, const ReaderDiagnostic *diagnostic) {
  MonadFrontendResult *result = opaque;
  result->has_diagnostic = true;
  result->diagnostic.id = diagnostic
                              ? diagnostic->id
                              : MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING;
  result->diagnostic.line = diagnostic->line;
  result->diagnostic.column = diagnostic->column;
  result->diagnostic.end_column = diagnostic->end_column;
  snprintf(result->diagnostic.message, sizeof(result->diagnostic.message), "%s",
           diagnostic->message ? diagnostic->message : "parser error");
}

static bool frontend_parse_bound(const char *source, const char *filename,
                                 WispArityLookup lookup, void *context,
                                 MonadFrontendResult *result) {
  if (!result)
    return false;
  memset(result, 0, sizeof(*result));
  MonadFrontendEntryProbe probe =
      __atomic_load_n(&frontend_entry_probe, __ATOMIC_ACQUIRE);
  if (probe)
    probe(frontend_entry_probe_context);

  ReaderDiagnosticContext diagnostic;
  ReaderDiagnosticCleanup ast_cleanup;
  ReaderAstLedger ledger;
  reader_diagnostic_context_push(&diagnostic, frontend_capture, result);
  reader_ast_ledger_begin(&ledger);
  if (!reader_diagnostic_cleanup_defer(&diagnostic, &ast_cleanup,
                                       reader_ast_ledger_abort, &ledger)) {
    reader_ast_ledger_commit(&ledger);
    frontend_pop_reader_context(
        &diagnostic, "could not restore reader context after cleanup setup");
    result->has_diagnostic = true;
    result->diagnostic.id = MON_DIAG_FRONTEND_OUT_OF_MEMORY;
    result->diagnostic.line = 1;
    result->diagnostic.column = 1;
    result->diagnostic.end_column = 1;
    snprintf(result->diagnostic.message, sizeof(result->diagnostic.message),
             "out of memory while preparing parser cleanup");
    return false;
  }

  if (setjmp(diagnostic.escape) != 0) {
    if (!result->has_diagnostic) {
      result->has_diagnostic = true;
      result->diagnostic.id = MON_DIAG_FRONTEND_OUT_OF_MEMORY;
      result->diagnostic.line = 1;
      result->diagnostic.column = 1;
      result->diagnostic.end_column = 1;
      snprintf(result->diagnostic.message, sizeof(result->diagnostic.message),
               "out of memory while parsing source");
    }
    return false;
  }
  reader_diagnostic_context_arm(&diagnostic);
  result->ast = wisp_parse_all_with_arity_lookup(source ? source : "", filename,
                                                 lookup, context);
  if (!reader_diagnostic_cleanup_cancel(&diagnostic, &ast_cleanup))
    reader_diagnostic_abort_invariant(
        "could not remove parser AST cleanup from reader recovery state");
  reader_ast_ledger_commit(&ledger);
  frontend_pop_reader_context(&diagnostic,
                              "could not restore reader context after parsing");
  return true;
}

MonadCompilationUnit *monad_compilation_unit_begin(MonadFrontendState *state) {
  if (!state)
    return NULL;
  frontend_state_check_affinity(state);
  if (!frontend_state_enter(state))
    return NULL;
  MonadCompilationUnit *unit = calloc(1, sizeof(*unit));
  if (!unit) {
    frontend_state_leave(state);
    return NULL;
  }
  unit->state = state;
  unit->infer_base_env = infer_env_create();
  unit->infer_env = unit->infer_base_env
                        ? infer_env_create_child(unit->infer_base_env)
                        : NULL;
  if (!unit->infer_base_env || !unit->infer_env) {
    infer_env_free(unit->infer_env);
    infer_env_free(unit->infer_base_env);
    frontend_state_leave(state);
    free(unit);
    return NULL;
  }
  return unit;
}

bool monad_compilation_unit_parse(MonadCompilationUnit *unit,
                                  const char *source, const char *filename,
                                  MonadFrontendResult *result) {
  return monad_compilation_unit_parse_with_arity_lookup(unit, source, filename,
                                                        NULL, NULL, result);
}

bool monad_compilation_unit_parse_with_arity_lookup(
    MonadCompilationUnit *unit, const char *source, const char *filename,
    WispArityLookup lookup, void *context, MonadFrontendResult *result) {
  if (!unit || unit->parsed || !result)
    return false;
  unit->parsed = true;
  const char *unit_filename = filename ? filename : "<input>";
  size_t filename_size = strlen(unit_filename) + 1;
  unit->filename = malloc(filename_size);
  if (!unit->filename) {
    memset(result, 0, sizeof(*result));
    result->has_diagnostic = true;
    result->diagnostic.id = MON_DIAG_FRONTEND_OUT_OF_MEMORY;
    result->diagnostic.line = 1;
    result->diagnostic.column = 1;
    result->diagnostic.end_column = 1;
    snprintf(result->diagnostic.message, sizeof(result->diagnostic.message),
             "out of memory while recording source name");
    return false;
  }
  memcpy(unit->filename, unit_filename, filename_size);
  bool accepted =
      frontend_parse_bound(source, filename, lookup, context, result);
  if (accepted) {
    unit->ast = result->ast;
    memset(&result->ast, 0, sizeof(result->ast));
  }
  return accepted;
}

bool monad_compilation_unit_add_i64_import(MonadCompilationUnit *unit,
                                           const char *name,
                                           monad_native_address_t address,
                                           monad_native_import_t *lifetime) {
  if (!unit || !unit->parsed || unit->inferred || !name || !name[0])
    return false;
  if (!address || !lifetime)
    return false;
  for (size_t i = 0; i < unit->i64_import_count; i++)
    if (strcmp(unit->i64_imports[i], name) == 0)
      return true;
  if (unit->i64_import_count == unit->i64_import_capacity) {
    size_t capacity =
        unit->i64_import_capacity ? unit->i64_import_capacity * 2 : 8;
    char **grown = realloc(unit->i64_imports, capacity * sizeof(*grown));
    if (!grown)
      return false;
    unit->i64_imports = grown;
    monad_native_address_t *addresses =
        realloc(unit->i64_import_addresses, capacity * sizeof(*addresses));
    if (!addresses)
      return false;
    unit->i64_import_addresses = addresses;
    monad_native_import_t **lifetimes =
        realloc(unit->i64_import_lifetimes, capacity * sizeof(*lifetimes));
    if (!lifetimes)
      return false;
    unit->i64_import_lifetimes = lifetimes;
    unit->i64_import_capacity = capacity;
  }
  size_t size = strlen(name) + 1;
  char *copy = malloc(size);
  if (!copy)
    return false;
  memcpy(copy, name, size);
  unit->i64_imports[unit->i64_import_count] = copy;
  unit->i64_import_addresses[unit->i64_import_count] = address;
  unit->i64_import_lifetimes[unit->i64_import_count] = lifetime;
  unit->i64_import_count++;
  return true;
}

bool monad_compilation_unit_declares_name(const MonadCompilationUnit *unit,
                                          const char *name) {
  if (!unit || !name)
    return false;
  for (size_t i = 0; i < unit->ast.count; i++) {
    const char *defined = frontend_definition_name(unit->ast.exprs[i]);
    if (defined && strcmp(defined, name) == 0)
      return true;
  }
  return false;
}

size_t
monad_compilation_unit_i64_import_count(const MonadCompilationUnit *unit) {
  return unit ? unit->i64_import_count : 0;
}

bool monad_compilation_unit_i64_import_at(const MonadCompilationUnit *unit,
                                          size_t index, const char **name,
                                          monad_native_address_t *address,
                                          monad_native_import_t **lifetime) {
  if (!unit || index >= unit->i64_import_count)
    return false;
  if (name)
    *name = unit->i64_imports[index];
  if (address)
    *address = unit->i64_import_addresses[index];
  if (lifetime)
    *lifetime = unit->i64_import_lifetimes[index];
  return true;
}

monad_native_import_t *
monad_compilation_unit_take_i64_import(MonadCompilationUnit *unit,
                                       size_t index) {
  if (!unit || index >= unit->i64_import_count)
    return NULL;
  monad_native_import_t *lifetime = unit->i64_import_lifetimes[index];
  unit->i64_import_lifetimes[index] = NULL;
  return lifetime;
}

size_t monad_compilation_unit_ast_count(const MonadCompilationUnit *unit) {
  return unit ? unit->ast.count : 0;
}

bool monad_compilation_unit_infer(MonadCompilationUnit *unit,
                                  MonadFrontendResult *result) {
  if (!unit || !unit->parsed || unit->inferred || !result)
    return false;
  unit->inferred = true;
  memset(result, 0, sizeof(*result));
  if (!unit->ast.count) {
    unit->inference_committed = true;
    return true;
  }
  QttBindingSummary bindings =
      qtt_bindings_resolve_many(unit->ast.exprs, unit->ast.count);
  if (bindings.error != QTT_BINDINGS_OK) {
    if (bindings.error == QTT_BINDINGS_OUT_OF_MEMORY) {
      frontend_oom_diagnostic(result);
      return false;
    }
    result->has_diagnostic = true;
    result->diagnostic.id = MON_DIAG_DUPLICATE_QUANTITATIVE_BINDER;
    result->diagnostic.line = 1;
    result->diagnostic.column = 1;
    result->diagnostic.end_column = 1;
    snprintf(result->diagnostic.message, sizeof(result->diagnostic.message),
             "quantitative binding resolution failed%s%s",
             bindings.duplicate_name ? " for '" : "",
             bindings.duplicate_name ? bindings.duplicate_name : "");
    return false;
  }
  unit->infer_contexts =
      calloc(unit->ast.count + 1, sizeof(*unit->infer_contexts));
  unit->quantitative_usage_available =
      calloc(unit->ast.count, sizeof(*unit->quantitative_usage_available));
  unit->parameter_usages =
      calloc(unit->ast.count, sizeof(*unit->parameter_usages));
  unit->parameter_usage_counts =
      calloc(unit->ast.count, sizeof(*unit->parameter_usage_counts));
  unit->closure_usages = calloc(unit->ast.count, sizeof(*unit->closure_usages));
  unit->closure_usage_counts =
      calloc(unit->ast.count, sizeof(*unit->closure_usage_counts));
  unit->resource_summaries =
      calloc(unit->ast.count, sizeof(*unit->resource_summaries));
  if (!unit->infer_contexts || !unit->quantitative_usage_available ||
      !unit->parameter_usages || !unit->parameter_usage_counts ||
      !unit->closure_usages || !unit->closure_usage_counts ||
      !unit->resource_summaries) {
    frontend_oom_diagnostic(result);
    return false;
  }
  ReaderDiagnosticContext diagnostic;
  reader_diagnostic_context_push(&diagnostic, frontend_capture, result);
  if (setjmp(diagnostic.escape) != 0)
    return false;
  reader_diagnostic_context_arm(&diagnostic);
  InferCtx *bootstrap =
      infer_ctx_create(unit->infer_base_env, NULL, unit->filename);
  if (!bootstrap) {
    frontend_pop_reader_context(
        &diagnostic, "could not restore reader context after inference setup");
    frontend_oom_diagnostic(result);
    return false;
  }
  unit->infer_contexts[unit->infer_context_count++] = bootstrap;
  infer_register_builtins(bootstrap);
  for (size_t i = 0; i < unit->i64_import_count; i++) {
    const char *name = unit->i64_imports[i];
    Type *argument = type_int();
    Type *result_type = type_int();
    Type *function_type =
        argument && result_type ? type_arrow(argument, result_type) : NULL;
    TypeScheme *scheme = function_type ? scheme_mono(function_type) : NULL;
    if (!scheme || infer_env_lookup(bootstrap, name)) {
      result->has_diagnostic = true;
      result->diagnostic.id = MON_DIAG_FRONTEND_NATIVE_IMPORT_FAILED;
      result->diagnostic.line = 1;
      result->diagnostic.column = 1;
      result->diagnostic.end_column = 1;
      snprintf(result->diagnostic.message, sizeof(result->diagnostic.message),
               "cannot import registered scalar function '%s'", name);
      frontend_pop_reader_context(
          &diagnostic, "could not restore reader context after import failure");
      return false;
    }
    infer_env_insert(unit->infer_base_env, name, scheme);
    QttParameterContract parameter = {
        .quantity = {.is_omega = true},
        .observed = {.is_omega = true},
        .mode = QTT_OWNERSHIP_SHARED,
        .type = type_int(),
        .representation = QTT_REP_IMMEDIATE,
    };
    QttFunctionSignature contract = {
        .parameters = &parameter,
        .parameter_count = 1,
        .result_type = type_int(),
        .result =
            {
                .mode = QTT_RESULT_IMMEDIATE,
                .origin = QTT_RESULT_ORIGIN_IMMEDIATE,
                .type = type_int(),
                .representation = QTT_REP_IMMEDIATE,
            },
        /* A C callback may perform effects. No pure-effect claim is
         * inferred from its immediate scalar representation. */
        .effects_complete = false,
    };
    if (!parameter.type || !contract.result.type ||
        !qtt_compiler_register_contract(unit->filename, name, "runtime", name,
                                        &contract)) {
      result->has_diagnostic = true;
      result->diagnostic.id = MON_DIAG_FRONTEND_NATIVE_IMPORT_CONTRACT_FAILED;
      result->diagnostic.line = 1;
      result->diagnostic.column = 1;
      result->diagnostic.end_column = 1;
      snprintf(
          result->diagnostic.message, sizeof(result->diagnostic.message),
          "cannot establish QTT contract for registered scalar function '%s'",
          name);
      frontend_pop_reader_context(
          &diagnostic,
          "could not restore reader context after import contract failure");
      return false;
    }
  }
  for (size_t i = 0; i < unit->ast.count; i++) {
    InferCtx *context = infer_ctx_create(unit->infer_env, NULL, unit->filename);
    if (!context) {
      frontend_pop_reader_context(&diagnostic,
                                  "could not restore reader context after "
                                  "inference allocation failure");
      frontend_oom_diagnostic(result);
      return false;
    }
    unit->infer_contexts[unit->infer_context_count++] = context;
    infer_toplevel(context, unit->ast.exprs[i]);
    if (context->had_error) {
      result->has_diagnostic = true;
      result->diagnostic.id =
          context->diagnostic_id != MON_DIAG_NONE
              ? context->diagnostic_id
              : MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING;
      result->diagnostic.line = context->diagnostic_line > 0
                                    ? context->diagnostic_line
                                    : unit->ast.exprs[i]->line;
      result->diagnostic.column = context->diagnostic_column > 0
                                      ? context->diagnostic_column
                                      : unit->ast.exprs[i]->column;
      result->diagnostic.end_column =
          result->diagnostic.column > 0 ? result->diagnostic.column + 1 : 0;
      snprintf(
          result->diagnostic.message, sizeof(result->diagnostic.message), "%s",
          context->error_msg[0] ? context->error_msg : "type inference failed");
      frontend_pop_reader_context(
          &diagnostic,
          "could not restore reader context after inference failure");
      return false;
    }
    const char *definition_name = frontend_definition_name(unit->ast.exprs[i]);
    const AST *lambda = frontend_definition_lambda(unit->ast.exprs[i]);
    TypeScheme *scheme =
        definition_name ? infer_env_lookup(context, definition_name) : NULL;
    /* Establish this definition's canonical callable contract in the
     * compiler's module registry before any body verification, mirroring
     * the production pipeline's Σ-before-checking order.  Registration is
     * idempotent by AST identity, so later codegen re-registration is a
     * no-op. */
    if (definition_name && lambda)
      (void)qtt_compiler_register_definition(unit->filename, definition_name,
                                             lambda);
    if (scheme && lambda) {
      QttSourceGradeResult grades = qtt_source_grade_scheme(
          lambda, context, frontend_module_id(unit->filename));
      if (grades.status == QTT_SOURCE_GRADES_OUT_OF_MEMORY) {
        qtt_source_grade_result_free(&grades);
        frontend_pop_reader_context(
            &diagnostic,
            "could not restore reader context after grade analysis failure");
        frontend_oom_diagnostic(result);
        return false;
      }
      if (grades.status == QTT_SOURCE_GRADES_OK) {
        scheme_set_grade_scheme(scheme, grades.scheme);
        /* The availability judgment covers the copied snapshot, not
         * merely the solver run: a failed copy leaves the definition
         * staged-unavailable instead of reporting available evidence
         * with missing data. */
        bool usage_ready = true;
        if (grades.count) {
          unit->parameter_usages[i] =
              malloc(grades.count * sizeof(*grades.solved));
          if (unit->parameter_usages[i]) {
            memcpy(unit->parameter_usages[i], grades.solved,
                   grades.count * sizeof(*grades.solved));
            unit->parameter_usage_counts[i] = grades.count;
          } else {
            usage_ready = false;
          }
        }
        if (grades.closure_count) {
          unit->closure_usages[i] =
              malloc(grades.closure_count * sizeof(*grades.closure_solved));
          if (unit->closure_usages[i]) {
            memcpy(unit->closure_usages[i], grades.closure_solved,
                   grades.closure_count * sizeof(*grades.closure_solved));
            unit->closure_usage_counts[i] = grades.closure_count;
          } else {
            usage_ready = false;
          }
        }
        unit->quantitative_usage_available[i] = usage_ready;
      }
      qtt_source_grade_result_free(&grades);
      bool complete = false;
      QttEffectScheme *effects =
          infer_effect_scheme_for_lambda(context, lambda, &complete);
      if (effects) {
        scheme_set_effect_scheme(scheme, effects, complete);
        qtt_effect_scheme_free(effects);
      }
      /* Verification resolves calls through the same module signature
       * environment that definition inference populated, so bodies
       * calling sibling definitions or strict scalar primitives carry
       * the same callable authority the production pipeline checks. */
      QttShadowEvidence resource = qtt_shadow_collect_lambda_in_env(
          lambda, qtt_compiler_module_id(unit->filename),
          qtt_compiler_signatures(unit->filename));
      if (resource.summary.out_of_memory ||
          resource.summary.core_error == QTT_CORE_OUT_OF_MEMORY ||
          resource.summary.core_validation ==
              QTT_CORE_VALIDATION_OUT_OF_MEMORY) {
        qtt_shadow_evidence_free(&resource);
        frontend_pop_reader_context(
            &diagnostic,
            "could not restore reader context after resource analysis failure");
        frontend_oom_diagnostic(result);
        return false;
      }
      if (resource.summary.status == QTT_SHADOW_VERIFIED) {
        unit->resource_summaries[i] = (MonadQttResourceSummary){
            .verified = true,
            .destructor_plan_available = resource.details_complete,
            .result_representation = resource.result_representation,
            .block_count = resource.summary.block_count,
            .instruction_count = resource.summary.instruction_count,
            .certificate_fingerprint =
                frontend_resource_evidence_fingerprint(&resource),
        };
      }
      qtt_shadow_evidence_free(&resource);
    }
  }
  frontend_pop_reader_context(
      &diagnostic, "could not restore reader context after inference");
  unit->inference_committed = true;
  return true;
}

bool monad_compilation_unit_inference_committed(
    const MonadCompilationUnit *unit) {
  return unit && unit->inference_committed;
}

bool monad_compilation_unit_has_committed_binding(
    const MonadCompilationUnit *unit, const char *name) {
  if (!unit || !unit->inference_committed || !name)
    return false;
  for (size_t i = 0; i < unit->infer_env->size; i++)
    for (InferEnvEntry *entry = unit->infer_env->buckets[i]; entry;
         entry = entry->next)
      if (strcmp(entry->name, name) == 0)
        return true;
  return false;
}

const AST *monad_compilation_unit_ast_at(const MonadCompilationUnit *unit,
                                         size_t index) {
  if (!unit || !unit->parsed || index >= unit->ast.count)
    return NULL;
  return unit->ast.exprs[index];
}

static const char *frontend_definition_name(const AST *ast) {
  if (!ast || ast->type != AST_LIST || ast->list.count < 3 ||
      !ast->list.items[0] || ast->list.items[0]->type != AST_SYMBOL ||
      strcmp(ast->list.items[0]->symbol, "define") != 0)
    return NULL;
  const AST *binding = ast->list.items[1];
  if (!binding)
    return NULL;
  if (binding->type == AST_SYMBOL)
    return binding->symbol;
  if (binding->type == AST_LIST && binding->list.count &&
      binding->list.items[0] && binding->list.items[0]->type == AST_SYMBOL)
    return binding->list.items[0]->symbol;
  return NULL;
}

static const char *frontend_definition_docstring(const AST *ast) {
  if (!ast || ast->type != AST_LIST)
    return NULL;
  for (size_t i = 0; i < ast->list.count; i++) {
    const AST *item = ast->list.items[i];
    if (item && item->type == AST_LAMBDA && item->lambda.docstring)
      return item->lambda.docstring;
  }
  return NULL;
}

static const AST *frontend_definition_lambda(const AST *ast) {
  if (!ast || ast->type != AST_LIST)
    return NULL;
  for (size_t i = 0; i < ast->list.count; i++) {
    const AST *item = ast->list.items[i];
    if (item && item->type == AST_LAMBDA)
      return item;
  }
  return NULL;
}

size_t
monad_compilation_unit_definition_count(const MonadCompilationUnit *unit) {
  if (!unit || !unit->inference_committed)
    return 0;
  size_t count = 0;
  for (size_t i = 0; i < unit->ast.count; i++)
    if (frontend_definition_name(unit->ast.exprs[i]))
      count++;
  return count;
}

bool monad_compilation_unit_definition_at(const MonadCompilationUnit *unit,
                                          size_t index, const char **name,
                                          const TypeScheme **scheme,
                                          const AST **source_ast,
                                          const char **docstring) {
  if (name)
    *name = NULL;
  if (scheme)
    *scheme = NULL;
  if (source_ast)
    *source_ast = NULL;
  if (docstring)
    *docstring = NULL;
  if (!unit || !unit->inference_committed)
    return false;
  for (size_t i = 0; i < unit->ast.count; i++) {
    const char *candidate = frontend_definition_name(unit->ast.exprs[i]);
    if (!candidate)
      continue;
    if (index) {
      index--;
      continue;
    }
    for (size_t bucket = 0; bucket < unit->infer_env->size; bucket++)
      for (InferEnvEntry *entry = unit->infer_env->buckets[bucket]; entry;
           entry = entry->next)
        if (strcmp(entry->name, candidate) == 0) {
          if (name)
            *name = candidate;
          if (scheme)
            *scheme = entry->scheme;
          if (source_ast)
            *source_ast = unit->ast.exprs[i];
          if (docstring)
            *docstring = frontend_definition_docstring(unit->ast.exprs[i]);
          return true;
        }
    return false;
  }
  return false;
}

bool monad_compilation_unit_definition_quantities(
    const MonadCompilationUnit *unit, size_t index, bool *available,
    const QttQuantity **parameters, size_t *parameter_count,
    const QttQuantity **closures, size_t *closure_count) {
  if (available)
    *available = false;
  if (parameters)
    *parameters = NULL;
  if (parameter_count)
    *parameter_count = 0;
  if (closures)
    *closures = NULL;
  if (closure_count)
    *closure_count = 0;
  if (!unit || !unit->inference_committed)
    return false;
  for (size_t i = 0; i < unit->ast.count; i++) {
    if (!frontend_definition_name(unit->ast.exprs[i]))
      continue;
    if (index) {
      index--;
      continue;
    }
    if (available)
      *available = unit->quantitative_usage_available[i];
    if (parameters)
      *parameters = unit->parameter_usages[i];
    if (parameter_count)
      *parameter_count = unit->parameter_usage_counts[i];
    if (closures)
      *closures = unit->closure_usages[i];
    if (closure_count)
      *closure_count = unit->closure_usage_counts[i];
    return true;
  }
  return false;
}

bool monad_compilation_unit_definition_resource(
    const MonadCompilationUnit *unit, size_t index,
    MonadQttResourceSummary *summary) {
  if (summary)
    *summary = (MonadQttResourceSummary){0};
  if (!unit || !unit->inference_committed || !summary)
    return false;
  for (size_t i = 0; i < unit->ast.count; i++) {
    if (!frontend_definition_name(unit->ast.exprs[i]))
      continue;
    if (index) {
      index--;
      continue;
    }
    *summary = unit->resource_summaries[i];
    return true;
  }
  return false;
}

void monad_compilation_unit_destroy(MonadCompilationUnit *unit) {
  if (!unit)
    return;
  frontend_state_check_affinity(unit->state);
  for (size_t i = 0; i < unit->ast.count; i++) {
    free(unit->parameter_usages ? unit->parameter_usages[i] : NULL);
    free(unit->closure_usages ? unit->closure_usages[i] : NULL);
  }
  free(unit->quantitative_usage_available);
  free(unit->parameter_usages);
  free(unit->parameter_usage_counts);
  free(unit->closure_usages);
  free(unit->closure_usage_counts);
  free(unit->resource_summaries);
  for (size_t i = 0; i < unit->ast.count; i++)
    ast_free(unit->ast.exprs[i]);
  free(unit->ast.exprs);
  for (size_t i = 0; i < unit->infer_context_count; i++)
    infer_ctx_free(unit->infer_contexts[i]);
  free(unit->infer_contexts);
  infer_env_free_owned_schemes(unit->infer_env);
  infer_env_free_owned_schemes(unit->infer_base_env);
  free(unit->filename);
  for (size_t i = 0; i < unit->i64_import_count; i++)
    free(unit->i64_imports[i]);
  free(unit->i64_imports);
  free(unit->i64_import_addresses);
  free(unit->i64_import_lifetimes);
  frontend_state_leave(unit->state);
  free(unit);
}

bool monad_frontend_parse_in_state(MonadFrontendState *state,
                                   const char *source, const char *filename,
                                   MonadFrontendResult *result) {
  if (!state)
    return frontend_parse_bound(source, filename, NULL, NULL, result);
  MonadCompilationUnit *unit = monad_compilation_unit_begin(state);
  if (!unit) {
    if (result)
      memset(result, 0, sizeof(*result));
    return false;
  }
  bool accepted = monad_compilation_unit_parse(unit, source, filename, result);
  if (accepted) {
    result->ast = unit->ast;
    memset(&unit->ast, 0, sizeof(unit->ast));
  }
  monad_compilation_unit_destroy(unit);
  return accepted;
}

bool monad_frontend_parse(const char *source, const char *filename,
                          MonadFrontendResult *result) {
  return monad_frontend_parse_in_state(NULL, source, filename, result);
}

void monad_frontend_result_destroy(MonadFrontendResult *result) {
  if (!result)
    return;
  for (size_t i = 0; i < result->ast.count; i++)
    ast_free(result->ast.exprs[i]);
  free(result->ast.exprs);
  memset(result, 0, sizeof(*result));
}
