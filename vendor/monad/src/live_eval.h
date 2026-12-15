#ifndef MONAD_LIVE_EVAL_H
#define MONAD_LIVE_EVAL_H

#include "embed/include/monad/compiler.h"
#include "mimg/control.h"
#include "runtime.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct MonadLiveEvaluator MonadLiveEvaluator;

typedef enum MonadLiveScalarKind {
  MONAD_LIVE_SCALAR_NONE = 0,
  MONAD_LIVE_SCALAR_BOOL,
  MONAD_LIVE_SCALAR_SIGNED,
  MONAD_LIVE_SCALAR_UNSIGNED,
  MONAD_LIVE_SCALAR_F32,
  MONAD_LIVE_SCALAR_F64,
} MonadLiveScalarKind;

#define MONAD_LIVE_MAX_PARAMETERS 16u
/* Borrowed definition metadata.  Source and parameter-name strings remain
 * owned by the evaluator's live environment and are valid until that binding
 * is redefined or the evaluator is destroyed.  Type text is copied into the
 * result.  Queries are intended for explicit reflection, not command
 * dispatch hot paths. */
typedef struct MonadLiveDefinitionInfo {
  const char *source_name;
  char type_signature[512];
  uint32_t line;
  uint32_t column;
  int minimum_arity;
  int maximum_arity; /* -1 means variadic */
  size_t parameter_count;
  const char *parameter_names[MONAD_LIVE_MAX_PARAMETERS];
  bool parameter_is_rest[MONAD_LIVE_MAX_PARAMETERS];
} MonadLiveDefinitionInfo;

MonadLiveEvaluator *monad_live_evaluator_create(void);
/* Create an evaluator for a host that must start without Monad core modules. */
MonadLiveEvaluator *monad_live_evaluator_create_without_core(void);
void monad_live_evaluator_destroy(MonadLiveEvaluator *evaluator);
bool monad_live_evaluator_run(MonadLiveEvaluator *evaluator,
                              const char *source);
bool monad_live_evaluator_run_quiet(MonadLiveEvaluator *evaluator,
                                    const char *source);
bool monad_live_evaluator_run_named(MonadLiveEvaluator *evaluator,
                                    const char *source,
                                    const char *source_name);
bool monad_live_evaluator_run_named_quiet(MonadLiveEvaluator *evaluator,
                                          const char *source,
                                          const char *source_name);
bool monad_live_evaluator_batch_begin(MonadLiveEvaluator *evaluator);
bool monad_live_evaluator_batch_end(MonadLiveEvaluator *evaluator, bool commit);
const char *
monad_live_evaluator_last_diagnostic(const MonadLiveEvaluator *evaluator);
/* Borrowed snapshot, invalidated by evaluator reentry/destruction. Coordinates
 * come from the compiler producer; zero means unavailable. No string parsing.
 */
const monad_compiler_diagnostic_t *
monad_live_evaluator_diagnostic(const MonadLiveEvaluator *evaluator);
const char *
monad_live_evaluator_diagnostic_output(const MonadLiveEvaluator *evaluator);
bool monad_live_evaluator_include(MonadLiveEvaluator *evaluator,
                                  const char *header, bool system_include);
bool monad_live_evaluator_global(MonadLiveEvaluator *evaluator,
                                 const char *name, const char *symbol,
                                 const char *type, void *address);
bool monad_live_evaluator_function(MonadLiveEvaluator *evaluator,
                                   const char *name, const char *symbol,
                                   const char *scheme, void *address,
                                   bool closure_abi);
bool monad_live_evaluator_function_with_context(
    MonadLiveEvaluator *evaluator, const char *name, const char *symbol,
    const char *scheme, void *address, void *closure_env, bool closure_abi);
bool monad_live_evaluator_bindings(MonadLiveEvaluator *evaluator,
                                   MonadControlBinding *records,
                                   uint32_t capacity, uint32_t *count,
                                   bool *truncated);
bool monad_live_evaluator_binding_value(MonadLiveEvaluator *evaluator,
                                        const char *name, RuntimeValue **value);
/* Resolve a compiler-owned scalar binding once.  ADDRESS remains valid until
 * the evaluator is destroyed; the pointed-to cell is the same storage used by
 * generated Monad code and is updated by binding_set/set! commits. */
bool monad_live_evaluator_binding_scalar(MonadLiveEvaluator *evaluator,
                                         const char *name, const void **address,
                                         size_t *size,
                                         MonadLiveScalarKind *kind);
/* Store a host-produced value in an existing top-level image binding.  The
 * image takes ownership of VALUE on success, keeping one persistent cell
 * visible to both compiled code and embedding reflection. */
bool monad_live_evaluator_binding_set(MonadLiveEvaluator *evaluator,
                                      const char *name, RuntimeValue *value);
/* Compiler-owned language-error boundary; result is borrowed. On failure,
 * last_diagnostic owns the captured message. Signals are never contained. */
void monad_live_evaluator_raise_language_error(const char *message);
bool monad_live_evaluator_call_closure_guarded(MonadLiveEvaluator *evaluator,
                                               RuntimeValue *closure, int argc,
                                               RuntimeValue **argv,
                                               RuntimeValue **result);

bool monad_live_evaluator_definition_info(MonadLiveEvaluator *evaluator,
                                          const char *name,
                                          MonadLiveDefinitionInfo *info);

#endif
