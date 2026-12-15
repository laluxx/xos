/*
:TEST-ID tests.embedding.live-source.closed-native-calls
:TEST-CONTEXT dec.embedding.compiler-boundary
obs.embedding.glemax-direct-native-barriers :TEST-PURPOSE Closed image calls
execute through scalar machine signatures without per-call heap traffic,
retaining evaluated bindings. :TEST-ATOM
atom.embedding.44.live-source.closed-native-calls :TEST-EXPECT compile, run;
100000 native calls allocate zero times :TEST-MENU-PATH
embedding/branches/live-source/atom.embedding.44.live-source.closed-native-calls
*/
#define _POSIX_C_SOURCE 200809L
#include "runtime.h"
#include "tooling/repl.h"
#include <llvm-c/Disassembler.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>

#include <assert.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static size_t heap_calls;
static int measure_heap;
static int64_t host_query(void) { return 42; }
void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *pointer, size_t size);
void *__wrap_malloc(size_t size) {
  heap_calls += measure_heap != 0;
  return __real_malloc(size);
}
void *__wrap_calloc(size_t count, size_t size) {
  heap_calls += measure_heap != 0;
  return __real_calloc(count, size);
}
void *__wrap_realloc(void *pointer, size_t size) {
  heap_calls += measure_heap != 0;
  return __real_realloc(pointer, size);
}

static void evaluate(REPLContext *image, const char *source) {
  if (!repl_eval_line(image, source)) {
    fprintf(stderr, "%s\n", repl_last_diagnostic(image));
    abort();
  }
}

static RuntimeValue *reflect_during_host_call(void *context, int argc,
                                              RuntimeValue **argv) {
  (void)argc;
  (void)argv;
  RuntimeValue *before = rt_value_string("outer frame survives");
  RuntimeValue *procedure = NULL;
  assert(repl_binding_runtime_value(context, "native-query", &procedure));
  RuntimeValue *after = rt_value_string("another outer frame value");
  assert(before != after);
  assert(strcmp(before->data.string_val, "outer frame survives") == 0);
  RuntimeValue *result = rt_closure_calln(procedure, 0, NULL);
  rt_value_free(procedure);
  return result;
}

static int64_t (*native_caller(REPLContext *image, const char *name))(int64_t) {
  EnvEntry *entry = env_lookup(image->cg.env, name);
  assert(entry && !entry->is_closure_abi);
  assert(entry->param_count == 1 && entry->params[0].type->kind == TYPE_INT);
  assert(entry->return_type->kind == TYPE_INT);
  assert(entry->repl_ir);
  /* Calls stay statically linked to their closed companions. Profiling
   * hooks are emitted conditionally by codegen, even while profiling is off. */
  assert(!strstr(entry->repl_ir, "@rt_closure_call"));
  assert(!strstr(entry->repl_ir, "@rt_native_dispatch"));
  assert(!strstr(entry->repl_ir, "@malloc"));
  LLVMOrcJITTargetAddress address = 0;
  LLVMErrorRef error =
      LLVMOrcLLJITLookup(image->jit, &address, entry->llvm_name);
  assert(!error && address);
  return (int64_t (*)(int64_t))(uintptr_t)address;
}

__attribute__((noinline)) static int64_t c_equivalent(int64_t value) {
  return 42 + (value + 1);
}

__attribute__((noinline)) static uint64_t
sample(int64_t (*volatile function)(int64_t), int64_t iterations,
       int64_t *checksum) {
  struct timespec before, after;
  assert(clock_gettime(CLOCK_MONOTONIC, &before) == 0);
  int64_t sum = 0;
  for (int64_t i = 0; i < iterations; ++i)
    sum += function(i);
  assert(clock_gettime(CLOCK_MONOTONIC, &after) == 0);
  *checksum = sum;
  return (uint64_t)(after.tv_sec - before.tv_sec) * UINT64_C(1000000000) +
         (uint64_t)(after.tv_nsec - before.tv_nsec);
}

static void benchmark(int64_t (*native)(int64_t)) {
  enum { SAMPLES = 9, ITERATIONS = 1000000 };
  uint64_t c_samples[SAMPLES], native_samples[SAMPLES];
  int64_t c_checksum = 0, native_checksum = 0;
  sample(c_equivalent, 10000, &c_checksum);
  sample(native, 10000, &native_checksum);
  assert(c_checksum == native_checksum);
  for (int i = 0; i < SAMPLES; ++i) {
    /* Alternate order to expose, rather than hide, host drift. */
    if (i % 2) {
      native_samples[i] = sample(native, ITERATIONS, &native_checksum);
      c_samples[i] = sample(c_equivalent, ITERATIONS, &c_checksum);
    } else {
      c_samples[i] = sample(c_equivalent, ITERATIONS, &c_checksum);
      native_samples[i] = sample(native, ITERATIONS, &native_checksum);
    }
    assert(c_checksum == INT64_C(500042500000));
    assert(native_checksum == c_checksum);
  }
  printf("{\"iterations\":%d,\"samples\":%d,\"warmup_calls\":10000,"
         "\"checksum\":%" PRId64 ",\"c_elapsed_ns\":[",
         ITERATIONS, SAMPLES, c_checksum);
  for (int i = 0; i < SAMPLES; ++i)
    printf("%s%" PRIu64, i ? "," : "", c_samples[i]);
  printf("],\"native_elapsed_ns\":[");
  for (int i = 0; i < SAMPLES; ++i)
    printf("%s%" PRIu64, i ? "," : "", native_samples[i]);
  puts("]}");
}

int main(int argc, char **argv) {
  REPLContext image;
  repl_init(&image);
  image.suppress_result_output = true;
  Type *query_type = type_fn_builtin(0, 0, false);
  type_free(query_type->return_type);
  query_type->return_type = type_int();
  TypeScheme query_scheme = {0};
  query_scheme.type = query_type;
  char *portable_query = infer_type_scheme_serialize(&query_scheme);
  assert(portable_query);
  assert(repl_publish_external_function(&image, "native-query", "host_query",
                                        portable_query,
                                        (void *)(uintptr_t)host_query, false));
  assert(repl_publish_external_function_with_context(
      &image, "native-reflection-from-host", "reflect_during_host_call",
      portable_query, (void *)(uintptr_t)reflect_during_host_call, &image,
      true));
  free(portable_query);
  type_free(query_type);
  RuntimeValue *native_procedure = NULL;
  assert(repl_binding_runtime_value(&image, "native-query", &native_procedure));
  RuntimeValue *reflected_result = rt_closure_calln(native_procedure, 0, NULL);
  assert((uintptr_t)reflected_result > 4096);
  assert(reflected_result->type == RT_INT &&
         rt_unbox_int(reflected_result) == 42);
  rt_value_free(reflected_result);
  rt_value_free(native_procedure);
  assert(repl_eval_source(&image, "(native-reflection-from-host)",
                          "native-context.mon"));
  assert(repl_eval_batch_begin(&image));
  RuntimeValue *uncommitted = NULL;
  assert(!repl_binding_runtime_value(&image, "native-query", &uncommitted));
  assert(!uncommitted &&
         strstr(repl_last_diagnostic(&image), "open source batch"));
  evaluate(&image, "(define batch-committed 7)");
  assert(repl_eval_batch_end(&image, true));
  evaluate(&image, "(define saved-query native-query)");
  RuntimeValue *saved_query = NULL;
  assert(repl_binding_runtime_value(&image, "saved-query", &saved_query));
  assert(saved_query && saved_query->type == RT_CLOSURE);
  RuntimeValue *saved_query_result = rt_closure_calln(saved_query, 0, NULL);
  assert(rt_unbox_int(saved_query_result) == 42);
  rt_value_free(saved_query_result);
  evaluate(&image, "(define (raw-answer) 42)");
  evaluate(&image, "(define (raw-step [x : Int]) (+ x 1))");
  evaluate(&image, "(define saved-answer raw-answer)");
  evaluate(&image, "(define [raw-caller :: Int -> Int] (lambda ([x : Int]) (+ "
                   "(raw-answer) (raw-step x))))");
  int64_t (*old_caller)(int64_t) = native_caller(&image, "raw-caller");
  RuntimeValue *first_class_caller = NULL;
  assert(repl_binding_runtime_value(&image, "raw-caller", &first_class_caller));
  RuntimeValue *three = rt_value_int(3);
  RuntimeValue *first_class_result =
      rt_closure_calln(first_class_caller, 1, &three);
  assert(rt_unbox_int(first_class_result) == 46);
  rt_value_free(first_class_result);
  RuntimeValue *saved = NULL;
  assert(repl_binding_runtime_value(&image, "saved-answer", &saved));
  assert(saved && saved->type == RT_INT && rt_unbox_int(saved) == 42);

  measure_heap = 1;
  int64_t checksum = 0;
  for (int64_t i = 0; i < 100000; ++i)
    checksum += old_caller(i);
  measure_heap = 0;
  assert(checksum == INT64_C(5004250000));
  assert(heap_calls == 0);

  if (argc == 2 && strcmp(argv[1], "--benchmark") == 0) {
    benchmark(old_caller);
    repl_dispose(&image);
    return 0;
  }

  evaluate(&image, "(define (raw-answer) 100)");
  evaluate(&image, "(define [new-caller :: Int -> Int] (lambda ([x : Int]) (+ "
                   "(raw-answer) (raw-step x))))");
  int64_t (*new_caller)(int64_t) = native_caller(&image, "new-caller");
  assert(old_caller(3) == 46 && new_caller(3) == 104);
  RuntimeValue *frozen_adapter_result =
      rt_closure_calln(first_class_caller, 1, &three);
  assert(rt_unbox_int(frozen_adapter_result) == 46);
  rt_value_free(frozen_adapter_result);
  rt_value_free(first_class_caller);
  assert(saved->type == RT_INT && rt_unbox_int(saved) == 42);
  rt_value_free(saved);
  repl_dispose(&image);
  puts("closed live native calls: exact scalar ABI, zero heap, generations "
       "retained");
  return 0;
}
