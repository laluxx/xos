#include "live_eval.h"
#include "infer.h"
#include "tooling/repl.h"
#include "wisp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct MonadLiveEvaluator {
  REPLContext repl;
};

static MonadLiveEvaluator *
monad_live_evaluator_create_internal(bool disable_core) {
  MonadLiveEvaluator *evaluator = calloc(1, sizeof(*evaluator));
  if (!evaluator)
    return NULL;
  /* The editor loads one .mon form at a time, but Syntax transformers are
   * intentionally image-global: a macro definition must remain available
   * when the next module form is evaluated. */
  wisp_set_preserve_macros(true);
  if (disable_core)
    repl_init_embedded_without_core(&evaluator->repl);
  else
    repl_init_embedded(&evaluator->repl);
  if (!disable_core && evaluator->repl.core_init_failed) {
    repl_dispose(&evaluator->repl);
    free(evaluator);
    return NULL;
  }
  return evaluator;
}

MonadLiveEvaluator *monad_live_evaluator_create(void) {
  return monad_live_evaluator_create_internal(false);
}

MonadLiveEvaluator *monad_live_evaluator_create_without_core(void) {
  return monad_live_evaluator_create_internal(true);
}

void monad_live_evaluator_destroy(MonadLiveEvaluator *evaluator) {
  if (!evaluator)
    return;
  repl_dispose(&evaluator->repl);
  free(evaluator);
}

bool monad_live_evaluator_run(MonadLiveEvaluator *evaluator,
                              const char *source) {
  return monad_live_evaluator_run_named(evaluator, source, "<input>");
}

bool monad_live_evaluator_run_quiet(MonadLiveEvaluator *evaluator,
                                    const char *source) {
  return monad_live_evaluator_run_named_quiet(evaluator, source, "<input>");
}

bool monad_live_evaluator_run_named(MonadLiveEvaluator *evaluator,
                                    const char *source,
                                    const char *source_name) {
  if (!evaluator || !source)
    return false;
  /* An interactive evaluation can be nested inside a quiet outer form
   * (for example keychord dispatch during --eval). Result visibility
   * belongs to this submitted form, so do not inherit the caller's quiet
   * policy. Restore it on every ordinary return so the outer transaction
   * keeps its own output contract. */
  bool saved = evaluator->repl.suppress_result_output;
  evaluator->repl.suppress_result_output = false;
  bool ok = repl_eval_source(&evaluator->repl, source, source_name);
  evaluator->repl.suppress_result_output = saved;
  return ok;
}

bool monad_live_evaluator_run_named_quiet(MonadLiveEvaluator *evaluator,
                                          const char *source,
                                          const char *source_name) {
  if (!evaluator || !source)
    return false;
  bool saved = evaluator->repl.suppress_result_output;
  evaluator->repl.suppress_result_output = true;
  bool ok = repl_eval_source(&evaluator->repl, source, source_name);
  evaluator->repl.suppress_result_output = saved;
  return ok;
}

bool monad_live_evaluator_batch_begin(MonadLiveEvaluator *evaluator) {
  return evaluator && repl_eval_batch_begin(&evaluator->repl);
}

bool monad_live_evaluator_batch_end(MonadLiveEvaluator *evaluator,
                                    bool commit) {
  return evaluator && repl_eval_batch_end(&evaluator->repl, commit);
}

const char *
monad_live_evaluator_last_diagnostic(const MonadLiveEvaluator *evaluator) {
  return evaluator ? repl_last_diagnostic(&evaluator->repl) : NULL;
}

const monad_compiler_diagnostic_t *
monad_live_evaluator_diagnostic(const MonadLiveEvaluator *evaluator) {
  return evaluator && evaluator->repl.diagnostic.message
             ? &evaluator->repl.diagnostic
             : NULL;
}
const char *
monad_live_evaluator_diagnostic_output(const MonadLiveEvaluator *evaluator) {
  return evaluator ? evaluator->repl.diagnostic_output : NULL;
}

bool monad_live_evaluator_include(MonadLiveEvaluator *evaluator,
                                  const char *header, bool system_include) {
  if (!evaluator || !header || !*header)
    return false;
  size_t size = strlen(header) + 16;
  char *source = malloc(size);
  if (!source)
    return false;
  snprintf(source, size, system_include ? "include <%s>" : "include \"%s\"",
           header);
  bool ok = repl_eval_line(&evaluator->repl, source);
  free(source);
  return ok;
}

bool monad_live_evaluator_global(MonadLiveEvaluator *evaluator,
                                 const char *name, const char *symbol,
                                 const char *type, void *address) {
  return evaluator && repl_publish_external_global(&evaluator->repl, name,
                                                   symbol, type, address);
}

bool monad_live_evaluator_function_with_context(
    MonadLiveEvaluator *evaluator, const char *name, const char *symbol,
    const char *scheme, void *address, void *closure_env, bool closure_abi) {
  return evaluator && repl_publish_external_function_with_context(
                          &evaluator->repl, name, symbol, scheme, address,
                          closure_env, closure_abi);
}

bool monad_live_evaluator_function(MonadLiveEvaluator *evaluator,
                                   const char *name, const char *symbol,
                                   const char *scheme, void *address,
                                   bool closure_abi) {
  return evaluator && repl_publish_external_function_with_context(
                          &evaluator->repl, name, symbol, scheme, address, NULL,
                          closure_abi);
}

typedef struct {
  EnvEntry *entry;
  size_t order;
} LiveBindingCandidate;

static int live_binding_candidate_compare(const void *left, const void *right) {
  const LiveBindingCandidate *a = left;
  const LiveBindingCandidate *b = right;
  int names = strcmp(a->entry->name, b->entry->name);
  if (names)
    return names;
  return (a->order > b->order) - (a->order < b->order);
}

bool monad_live_evaluator_bindings(MonadLiveEvaluator *evaluator,
                                   MonadControlBinding *records,
                                   uint32_t capacity, uint32_t *count,
                                   bool *truncated) {
  if (!evaluator || !records || !count || !truncated)
    return false;
  *count = 0;
  *truncated = false;

  LiveBindingCandidate *candidates = NULL;
  size_t candidate_count = 0, candidate_capacity = 0;
  /* Preserve the old shadowing preference: live-program entries first,
   * then nearer scopes and earlier bucket-chain entries. The discovery
   * ordinal provides that tie-break after one O(n log n) name sort. */
  for (int pass = 0; pass < 2; ++pass) {
    for (Env *scope = evaluator->repl.cg.env; scope; scope = scope->parent) {
      for (size_t bucket = 0; bucket < scope->size; ++bucket) {
        for (EnvEntry *entry = scope->buckets[bucket]; entry;
             entry = entry->next) {
          bool live_program = entry->module_name &&
                              strcmp(entry->module_name, "<live-program>") == 0;
          if ((pass == 0) != live_program)
            continue;
          /* Match the ordinary REPL completion namespace: every
           * named entry is completable except compiler internals. */
          if (!entry->name || (entry->name[0] == '_' && entry->name[1] == '_'))
            continue;
          if (candidate_count == candidate_capacity) {
            size_t next_capacity =
                candidate_capacity ? candidate_capacity * 2 : 256;
            if (next_capacity < candidate_capacity ||
                next_capacity > SIZE_MAX / sizeof(*candidates)) {
              free(candidates);
              return false;
            }
            LiveBindingCandidate *grown =
                realloc(candidates, next_capacity * sizeof(*candidates));
            if (!grown) {
              free(candidates);
              return false;
            }
            candidates = grown;
            candidate_capacity = next_capacity;
          }
          candidates[candidate_count] =
              (LiveBindingCandidate){entry, candidate_count};
          candidate_count++;
        }
      }
    }
  }

  if (candidate_count > 1)
    qsort(candidates, candidate_count, sizeof(*candidates),
          live_binding_candidate_compare);
  const char *previous_name = NULL;
  for (size_t i = 0; i < candidate_count; ++i) {
    EnvEntry *entry = candidates[i].entry;
    if (previous_name && strcmp(previous_name, entry->name) == 0)
      continue;
    previous_name = entry->name;
    if (*count == capacity) {
      *truncated = true;
      continue;
    }

    MonadControlBinding *record = &records[(*count)++];
    memset(record, 0, sizeof(*record));
    snprintf(record->name, sizeof(record->name), "%s", entry->name);
    Type *type = entry->scheme && entry->scheme->type
                     ? entry->scheme->type
                     : (entry->type ? entry->type : entry->return_type);
    const char *type_text = type ? type_to_string(type) : NULL;
    snprintf(record->type, sizeof(record->type), "%s",
             type_text ? type_text : "?");
    snprintf(record->doc, sizeof(record->doc), "%s",
             entry->docstring ? entry->docstring : "");
    switch (entry->kind) {
    case ENV_FUNC:
    case ENV_BUILTIN:
      record->kind = MONAD_CONTROL_BINDING_FUNCTION;
      break;
    case ENV_VAR:
      record->kind = type && (type->kind == TYPE_FN || type->kind == TYPE_ARROW)
                         ? MONAD_CONTROL_BINDING_FUNCTION
                         : MONAD_CONTROL_BINDING_VAR;
      break;
    case ENV_LAYOUT:
      record->kind = MONAD_CONTROL_BINDING_TYPE;
      break;
    case ENV_ADT_CTOR:
      record->kind = MONAD_CONTROL_BINDING_CONSTRUCTOR;
      break;
    default:
      record->kind = MONAD_CONTROL_BINDING_VAR;
      break;
    }
  }
  free(candidates);
  return true;
}

bool monad_live_evaluator_binding_value(MonadLiveEvaluator *evaluator,
                                        const char *name,
                                        RuntimeValue **value) {
  return evaluator && name && value &&
         repl_binding_runtime_value(&evaluator->repl, name, value);
}

bool monad_live_evaluator_binding_scalar(MonadLiveEvaluator *evaluator,
                                         const char *name, const void **address,
                                         size_t *size,
                                         MonadLiveScalarKind *kind) {
  return evaluator && name && address && size && kind &&
         repl_binding_runtime_scalar(&evaluator->repl, name, address, size,
                                     (int *)kind);
}

bool monad_live_evaluator_binding_set(MonadLiveEvaluator *evaluator,
                                      const char *name, RuntimeValue *value) {
  return evaluator && name && value &&
         repl_binding_runtime_set(&evaluator->repl, name, value);
}

void monad_live_evaluator_raise_language_error(const char *message) {
  repl_raise_language_error(message);
}

bool monad_live_evaluator_call_closure_guarded(MonadLiveEvaluator *evaluator,
                                               RuntimeValue *closure, int argc,
                                               RuntimeValue **argv,
                                               RuntimeValue **result) {
  return evaluator && repl_call_closure_guarded(&evaluator->repl, closure, argc,
                                                argv, result);
}

bool monad_live_evaluator_definition_info(MonadLiveEvaluator *evaluator,
                                          const char *name,
                                          MonadLiveDefinitionInfo *info) {
  if (info)
    *info = (MonadLiveDefinitionInfo){0};
  if (!evaluator || !name || !info)
    return false;
  EnvEntry *entry = env_lookup(evaluator->repl.cg.env, name);
  if (!entry)
    return false;
  info->source_name = entry->source_name;
  info->line = entry->source_line;
  info->column = entry->source_column;
  info->minimum_arity = entry->arity_min;
  info->maximum_arity = entry->arity_max;
  Type *type =
      entry->scheme && entry->scheme->type ? entry->scheme->type : entry->type;
  if (type) {
    const char *type_text = type_to_string(type);
    if (type_text) {
      snprintf(info->type_signature, sizeof(info->type_signature), "%s",
               type_text);
    }
  }
  if (entry->params && entry->param_count > 0) {
    size_t declared = (size_t)entry->param_count;
    size_t lifted = entry->lifted_count > 0 ? (size_t)entry->lifted_count : 0;
    if (lifted > declared)
      lifted = declared;
    size_t count = declared - lifted;
    if (count > MONAD_LIVE_MAX_PARAMETERS)
      count = MONAD_LIVE_MAX_PARAMETERS;
    info->parameter_count = count;
    for (size_t i = 0; i < count; ++i) {
      info->parameter_names[i] = entry->params[i].name;
      if (entry->source_ast && entry->source_ast->type == AST_LAMBDA &&
          i < (size_t)entry->source_ast->lambda.param_count)
        info->parameter_is_rest[i] =
            entry->source_ast->lambda.params[i].is_rest;
    }
  }
  return true;
}
