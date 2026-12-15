#include "live_eval.h"

#include <assert.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
static void live_evaluator_test_sigint_handler(int signal_number) {
  (void)signal_number;
}
#endif

int main(void) {
#ifndef _WIN32
  struct sigaction host_sigint = {0};
  struct sigaction original_sigint = {0};
  struct sigaction active_sigint = {0};
  assert(sigaction(SIGINT, NULL, &original_sigint) == 0);
  host_sigint.sa_handler = live_evaluator_test_sigint_handler;
  sigemptyset(&host_sigint.sa_mask);
  assert(sigaction(SIGINT, &host_sigint, NULL) == 0);
#endif
  MonadLiveEvaluator *evaluator = monad_live_evaluator_create();
  assert(evaluator);
#ifndef _WIN32
  assert(sigaction(SIGINT, NULL, &active_sigint) == 0);
  assert(active_sigint.sa_handler == live_evaluator_test_sigint_handler);
#endif

  /* Documentation belongs to Monad's binding metadata.  The host must not
   * parse source text to reconstruct it. */
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define documented 42 \"Owned by Monad\")"));
  assert(
      monad_live_evaluator_run_quiet(evaluator, "(if (= documented 42) 1 0)"));

  const void *documented_address = NULL;
  size_t documented_size = 0;
  MonadLiveScalarKind documented_kind = MONAD_LIVE_SCALAR_NONE;
  assert(monad_live_evaluator_binding_scalar(
      evaluator, "documented", &documented_address, &documented_size,
      &documented_kind));
  assert(documented_address && documented_size >= sizeof(int64_t));
  assert(documented_kind == MONAD_LIVE_SCALAR_SIGNED);
  assert(*(const int64_t *)documented_address == 42);

  MonadControlBinding *records = calloc(2048, sizeof(*records));
  assert(records);
  uint32_t count = 0;
  bool truncated = false;
  assert(monad_live_evaluator_bindings(evaluator, records, 2048, &count,
                                       &truncated));

  bool found = false;
  bool found_builtin_function = false;
  for (uint32_t i = 0; i < count; ++i) {
    if (i > 0)
      assert(strcmp(records[i - 1].name, records[i].name) < 0);
    if (strcmp(records[i].name, "+") == 0) {
      found_builtin_function = true;
      assert(records[i].kind == MONAD_CONTROL_BINDING_FUNCTION);
    }
    if (strcmp(records[i].name, "documented") != 0)
      continue;
    found = true;
    assert(records[i].kind == MONAD_CONTROL_BINDING_VAR);
    assert(strcmp(records[i].doc, "Owned by Monad") == 0);
  }
  assert(found && found_builtin_function);

  MonadControlBinding limited[2] = {0};
  uint32_t limited_count = 0;
  bool limited_truncated = false;
  assert(monad_live_evaluator_bindings(evaluator, limited, 2, &limited_count,
                                       &limited_truncated));
  assert(limited_count == (count < 2 ? count : 2));
  assert(limited_truncated == (count > 2));
  for (uint32_t i = 0; i < limited_count; ++i)
    assert(strcmp(limited[i].name, records[i].name) == 0);

  /* The editor uses character equality in command dispatch.  This must
   * resolve to Eq Char through the same live REPL/compiler path; resolving
   * Char as Int emits an invalid LLVM call with i1/i8 arguments. */
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (eq-char [value : Char]) (eq? value 'x))"));
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(if (eq-char (Char 120)) 1 0)"));

  /* Scheme-style source stays unannotated.  HM inference may specialize
   * each call, but the source must not need boilerplate type declarations. */
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(define (identity value) value)"));
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(if (= (identity 41) 41) 1 0)"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define identity-value (lambda (value) value))"));
  uint32_t typed_count = 0;
  bool typed_truncated = false;
  assert(monad_live_evaluator_bindings(evaluator, records, 2048, &typed_count,
                                       &typed_truncated));
  found = false;
  for (uint32_t i = 0; i < typed_count; ++i) {
    if (strcmp(records[i].name, "identity-value") != 0)
      continue;
    found = true;
    assert(records[i].kind == MONAD_CONTROL_BINDING_FUNCTION);
  }
  assert(found && !typed_truncated);
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(if (eq? (identity 'ok) 'ok) 1 0)"));

  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (maybe-value flag value) (if flag False value))"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(if (= (maybe-value True 7) False) 1 0)"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (truthy-value value) (not value))"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (toggle-truncate-lines) True)"));

  /* Editor Lisp variables are runtime-polymorphic cells.  False/nil are
   * absence values, not integer sentinels: a later set! may publish an Int,
   * and readers must retain normal Scheme truthiness and numeric use. */
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(define current-match False)"));
  assert(monad_live_evaluator_run_quiet(evaluator, "(set! current-match 41)"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (current-match-next) "
                 "  (if current-match (+ current-match 1) 0))"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (current-match-repeat forward?) "
                 "  (let* ([cur current-match] "
                 "         [advance-from (if forward? "
                 "                           (if cur (+ cur 1) 0) "
                 "                           (if cur (- cur 1) 0))]) "
                 "    advance-from))"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define current-match-successor "
                 "  (if current-match (+ current-match 1) 0))"));
  RuntimeValue *successor = NULL;
  assert(monad_live_evaluator_binding_value(
      evaluator, "current-match-successor", &successor));
  assert(successor && successor->type == RT_INT);
  assert(successor->data.int_val == 42);
  rt_value_free(successor);
  assert(monad_live_evaluator_run_quiet(evaluator, "(set! current-match nil)"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define current-match-empty (if current-match 0 1))"));
  RuntimeValue *empty = NULL;
  assert(monad_live_evaluator_binding_value(evaluator, "current-match-empty",
                                            &empty));
  assert(empty && empty->type == RT_INT);
  assert(empty->data.int_val == 1);
  rt_value_free(empty);

  /* The host adapter must be able to update a value cell without creating
   * a second evaluator-side binding.  This is the same path used by
   * Glemax's Scheme-compatible setq bridge. */
  RuntimeValue *replacement = rt_value_int(77);
  assert(monad_live_evaluator_binding_set(evaluator, "current-match",
                                          replacement));
  RuntimeValue *updated = NULL;
  assert(
      monad_live_evaluator_binding_value(evaluator, "current-match", &updated));
  assert(updated && updated->type == RT_INT);
  assert(updated->data.int_val == 77);
  rt_value_free(updated);
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(if (= current-match 77) 1 0)"));
  assert(*(const int64_t *)documented_address == 42);
  RuntimeValue *documented_replacement = rt_value_int(99);
  assert(monad_live_evaluator_binding_set(evaluator, "documented",
                                          documented_replacement));
  assert(*(const int64_t *)documented_address == 99);
  assert(
      monad_live_evaluator_run_quiet(evaluator, "(if (= documented 99) 1 0)"));
  assert(monad_live_evaluator_run_quiet(evaluator, "(set! documented 55)"));
  assert(*(const int64_t *)documented_address == 55);

  /* Loading a saved image redefines existing values.  Reuse their raw
   * storage/getter so previously compiled readers observe the new value
   * without exporting the getter twice into the persistent JITDylib. */
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define (read-documented) documented)"));
  assert(monad_live_evaluator_run_quiet(evaluator, "(define documented 88)"));
  const void *redefined_address = NULL;
  size_t redefined_size = 0;
  MonadLiveScalarKind redefined_kind = MONAD_LIVE_SCALAR_NONE;
  assert(monad_live_evaluator_binding_scalar(evaluator, "documented",
                                             &redefined_address,
                                             &redefined_size, &redefined_kind));
  assert(redefined_address == documented_address);
  assert(redefined_size == documented_size);
  assert(redefined_kind == documented_kind);
  assert(*(const int64_t *)documented_address == 88);
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(define redefined-reader-value (read-documented))"));
  RuntimeValue *redefined = NULL;
  assert(monad_live_evaluator_binding_value(evaluator, "redefined-reader-value",
                                            &redefined));
  assert(redefined && redefined->type == RT_INT);
  assert(redefined->data.int_val == 88);
  rt_value_free(redefined);
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(define restored-text \"before\")"));
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(define restored-text \"after\")"));
  RuntimeValue *restored_text = NULL;
  assert(monad_live_evaluator_binding_value(evaluator, "restored-text",
                                            &restored_text));
  assert(restored_text && restored_text->type == RT_STRING);
  assert(strcmp(restored_text->data.string_val, "after") == 0);
  rt_value_free(restored_text);

  assert(
      monad_live_evaluator_run_quiet(evaluator, "(define live-delay 0.125)"));
  RuntimeValue *delay = rt_value_float(1.0);
  assert(monad_live_evaluator_binding_set(evaluator, "live-delay", delay));
  assert(
      monad_live_evaluator_run_quiet(evaluator, "(if (= live-delay 1.0) 1 0)"));

  /* `when`/`unless` are ordinary Scheme control forms.  Their skipped
   * branch still has to produce Monad's nil value so an enclosing call can
   * box it, while the selected branch must retain its side effects. */
  assert(monad_live_evaluator_run_quiet(evaluator, "(define unless-state 0)"));
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(unless True (set! unless-state 7))"));
  assert(
      monad_live_evaluator_run_quiet(evaluator, "(if (= unless-state 0) 1 0)"));
  assert(monad_live_evaluator_run_quiet(
      evaluator, "(unless False (set! unless-state 9))"));
  assert(
      monad_live_evaluator_run_quiet(evaluator, "(if (= unless-state 9) 1 0)"));
  assert(monad_live_evaluator_run_quiet(evaluator,
                                        "(if (eq? (unless True 7) nil) 1 0)"));

  free(records);
  monad_live_evaluator_destroy(evaluator);
#ifndef _WIN32
  assert(sigaction(SIGINT, NULL, &active_sigint) == 0);
  assert(active_sigint.sa_handler == live_evaluator_test_sigint_handler);
  assert(sigaction(SIGINT, &original_sigint, NULL) == 0);
#endif

  return 0;
}
