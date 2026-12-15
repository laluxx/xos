/// test_emit_hir_patterns.c — tagged HIR Option/Result pattern and region
/// contracts
//// Executable witnesses and hostile-input tests
#include "hir_semantic.h"
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N(var, expr)                                                           \
  int var = (expr);                                                            \
  if (var < 0)                                                                 \
  return false
#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "pattern contract %s:%d: %s (%s)\n", __FILE__, __LINE__, \
              #expr, err);                                                     \
      goto fail;                                                               \
    }                                                                          \
  } while (0)

/* x < 0 -> nil; otherwise -> Some x
 * match Some v -> 3*v; nil -> -7. Named region keeps arm effects scoped. */
static bool make_option(hir_sem_tree_t *t) {
  if (!hir_sem_init(t, "option-case") || !hir_sem_param(t, "x", HIR_SEM_I64))
    return false;
  N(x, hir_sem_reference(t, "x", HIR_SEM_I64));
  N(z, hir_sem_literal(t, 0));
  N(negative, hir_sem_binary(t, HIR_SEM_LT, x, z));
  N(none, hir_sem_none(t));
  N(some, hir_sem_some(t, x));
  N(choice, hir_sem_guard(t, negative, none, some));
  N(v, hir_sem_reference(t, "value", HIR_SEM_I64));
  N(three, hir_sem_literal(t, 3));
  N(times, hir_sem_binary(t, HIR_SEM_MUL, v, three));
  N(minus, hir_sem_literal(t, -7));
  N(bound, hir_sem_reference(t, "choice", HIR_SEM_OPTION_I64));
  N(pattern, hir_sem_match_option(t, bound, "value", times, minus));
  N(def, hir_sem_define(t, "choice", choice, pattern));
  N(region, hir_sem_region(t, "option-case-body", def));
  return hir_sem_set_root(t, region);
}
/* y == 0 -> Ok x; otherwise -> Err y, requiring two payload bindings.
 * The branches returning Result are themselves joined by two SSA PHIs. */
static bool make_result(hir_sem_tree_t *t) {
  if (!hir_sem_init(t, "result-case") || !hir_sem_param(t, "x", HIR_SEM_I64) ||
      !hir_sem_param(t, "y", HIR_SEM_I64))
    return false;
  N(x, hir_sem_reference(t, "x", HIR_SEM_I64));
  N(y, hir_sem_reference(t, "y", HIR_SEM_I64));
  N(z, hir_sem_literal(t, 0));
  N(valid, hir_sem_binary(t, HIR_SEM_EQ, y, z));
  N(ok, hir_sem_ok(t, x));
  N(err, hir_sem_err(t, y));
  N(choice, hir_sem_guard(t, valid, ok, err));
  N(v, hir_sem_reference(t, "value", HIR_SEM_I64));
  N(e, hir_sem_reference(t, "error", HIR_SEM_I64));
  N(one, hir_sem_literal(t, 1));
  N(two, hir_sem_literal(t, 2));
  N(ok_value, hir_sem_binary(t, HIR_SEM_ADD, v, one));
  N(err_value, hir_sem_binary(t, HIR_SEM_MUL, e, two));
  N(pattern,
    hir_sem_match_result(t, choice, "value", ok_value, "error", err_value));
  return hir_sem_set_root(t, pattern);
}
/* Division appears only in the Some branch, so x=0 must never execute it. */
static bool make_lazy(hir_sem_tree_t *t) {
  if (!hir_sem_init(t, "option-safe-div") ||
      !hir_sem_param(t, "x", HIR_SEM_I64))
    return false;
  N(x, hir_sem_reference(t, "x", HIR_SEM_I64));
  N(z, hir_sem_literal(t, 0));
  N(iszero, hir_sem_binary(t, HIR_SEM_EQ, x, z));
  N(none, hir_sem_none(t));
  N(some, hir_sem_some(t, x));
  N(source, hir_sem_guard(t, iszero, none, some));
  N(v, hir_sem_reference(t, "divisor", HIR_SEM_I64));
  N(hundred, hir_sem_literal(t, 100));
  N(div, hir_sem_binary(t, HIR_SEM_DIV, hundred, v));
  N(fallback, hir_sem_literal(t, 17));
  N(pattern, hir_sem_match_option(t, source, "divisor", div, fallback));
  N(region, hir_sem_region(t, "trapping-branch", pattern));
  return hir_sem_set_root(t, region);
}
/* Cannot pack 64-bit payloads into a low-bit tagged scalar: prove bit
 * preservation. */
static bool make_extreme(hir_sem_tree_t *t) {
  if (!hir_sem_init(t, "extreme-payload"))
    return false;
  N(lo, hir_sem_literal(t, INT64_MIN));
  N(hi, hir_sem_literal(t, INT64_MAX));
  N(some, hir_sem_some(t, lo));
  N(ok, hir_sem_ok(t, hi));
  N(r1, hir_sem_reference(t, "a", HIR_SEM_I64));
  N(r2, hir_sem_reference(t, "b", HIR_SEM_I64));
  N(compare1, hir_sem_binary(t, HIR_SEM_EQ, r1, lo));
  N(compare2, hir_sem_binary(t, HIR_SEM_EQ, r2, hi));
  N(one, hir_sem_literal(t, 1));
  N(zero, hir_sem_literal(t, 0));
  N(first, hir_sem_guard(t, compare1, one, zero));
  N(second, hir_sem_guard(t, compare2, first, zero));
  N(res, hir_sem_match_result(t, ok, "b", second, "error", zero));
  N(final, hir_sem_match_option(t, some, "a", res, zero));
  return hir_sem_set_root(t, final);
}
/* A guard returns a Result whose true arm contains a tagged Option match. */
static bool make_nested(hir_sem_tree_t *t) {
  if (!hir_sem_init(t, "nested-tag-join") ||
      !hir_sem_param(t, "x", HIR_SEM_I64) ||
      !hir_sem_param(t, "y", HIR_SEM_I64))
    return false;
  N(x, hir_sem_reference(t, "x", HIR_SEM_I64));
  N(y, hir_sem_reference(t, "y", HIR_SEM_I64));
  N(zero, hir_sem_literal(t, 0));
  N(is_zero, hir_sem_binary(t, HIR_SEM_EQ, y, zero));
  N(negative, hir_sem_binary(t, HIR_SEM_LT, x, zero));
  N(some, hir_sem_some(t, x));
  N(none, hir_sem_none(t));
  N(option, hir_sem_guard(t, is_zero, some, none));
  N(value, hir_sem_reference(t, "value", HIR_SEM_I64));
  N(error, hir_sem_literal(t, 7));
  N(ok, hir_sem_ok(t, value));
  N(err, hir_sem_err(t, error));
  N(matched, hir_sem_match_option(t, option, "value", ok, err));
  N(fallback_error, hir_sem_literal(t, 9));
  N(fallback, hir_sem_err(t, fallback_error));
  N(result, hir_sem_guard(t, negative, matched, fallback));
  N(ok_value, hir_sem_reference(t, "ok_value", HIR_SEM_I64));
  N(err_value, hir_sem_reference(t, "err_value", HIR_SEM_I64));
  N(one, hir_sem_literal(t, 1));
  N(two, hir_sem_literal(t, 2));
  N(plus, hir_sem_binary(t, HIR_SEM_ADD, ok_value, one));
  N(times, hir_sem_binary(t, HIR_SEM_MUL, err_value, two));
  N(final,
    hir_sem_match_result(t, result, "ok_value", plus, "err_value", times));
  N(region, hir_sem_region(t, "nested-result-join", final));
  return hir_sem_set_root(t, region);
}

typedef bool (*builder_t)(hir_sem_tree_t *);
static const builder_t cases[] = {make_option, make_result, make_lazy,
                                  make_extreme, make_nested};
static const char *names[] = {"hir_option_case", "hir_result_case",
                              "hir_option_safe_div", "hir_extreme_payload",
                              "hir_nested_tags_case"};
static int64_t expected(int which, int64_t x, int64_t y) {
  if (which == 0)
    return x < 0 ? -7 : x * 3;
  if (which == 1)
    return y == 0 ? x + 1 : y * 2;
  if (which == 2)
    return x == 0 ? 17 : 100 / x;
  if (which == 3)
    return 1;
  return x < 0 ? (y == 0 ? x + 1 : 14) : 18;
}
static bool differential(const hir_func_t *f, int which, char *err,
                         size_t len) {
  for (int64_t x = -28; x <= 28; x++)
    for (int64_t y = -11; y <= 11; y++) {
      int64_t locals[256] = {x, y};
      ir_eval_result_t result = {0};
      bool pass = ir_eval(f, locals, 256, 10000, &result, err, len) &&
                  result.returned && result.result == expected(which, x, y);
      if (!pass)
        fprintf(stderr,
                "case %d x=%" PRId64 " y=%" PRId64 ": got %" PRId64
                " expected %" PRId64 " (%s)\n",
                which, x, y, result.result, expected(which, x, y), err);
      ir_eval_result_free(&result);
      if (!pass)
        return false;
    }
  return true;
}
static bool failed_match_append_releases_binders(void) {
  hir_sem_tree_t tree = {0};
  bool ok = false;
  if (!hir_sem_init(&tree, "full-tree"))
    goto done;
  int payload = hir_sem_literal(&tree, 1);
  int result = hir_sem_ok(&tree, payload);
  if (payload < 0 || result < 0)
    goto done;
  while (tree.count < HIR_SEM_MAX_NODES)
    if (hir_sem_literal(&tree, 0) < 0)
      goto done;
  size_t count = tree.count;
  if (hir_sem_match_result(&tree, result, "ok_value", payload, "err_value",
                           payload) >= 0 ||
      tree.count != count)
    goto done;
  ok = true;
done:
  hir_sem_free(&tree);
  return ok;
}
static bool negative(void) {
  char err[512] = {0};
  hir_sem_tree_t t = {0};
  hir_func_t f = {0};
  int zero, one, none, some;
  CHECK(hir_sem_init(&t, "illtyped-match"));
  zero = hir_sem_literal(&t, 0);
  one = hir_sem_literal(&t, 1);
  none = hir_sem_none(&t);
  some = hir_sem_some(&t, one);
  CHECK(zero >= 0 && one >= 0 && none >= 0 && some >= 0);
  CHECK(hir_sem_some(&t, none) < 0);
  CHECK(hir_sem_err(&t, none) < 0);
  CHECK(hir_sem_match_option(&t, one, "v", zero, one) < 0);
  CHECK(hir_sem_match_result(&t, some, "ok", zero, "err", one) < 0);
  CHECK(hir_sem_match_option(&t, some, "illegal name", zero, one) < 0);
  CHECK(hir_sem_match_option(&t, some, "v", zero, none) < 0);
  CHECK(hir_sem_region(&t, "a b", zero) < 0);
  /* A payload name is visible only within its own pattern arm. */
  int leak = hir_sem_reference(&t, "payload", HIR_SEM_I64);
  int pattern = hir_sem_match_option(&t, some, "payload", zero, leak);
  CHECK(pattern >= 0 && hir_sem_set_root(&t, pattern));
  CHECK(!hir_sem_verify(&t, err, sizeof(err)));
  CHECK(!hir_sem_lower(&t, &f, err, sizeof(err)) && !f.data);
  /* The two arms are mandatory: an attacker cannot smuggle in an invalid one.
   */
  t.nodes[pattern].otherwise = -1;
  CHECK(!hir_sem_verify(&t, err, sizeof(err)));
  hir_sem_free(&t);
  memset(&t, 0, sizeof(t));
  CHECK(make_result(&t));
  CHECK(hir_sem_verify(&t, err, sizeof(err)));
  /* Tampering with the Result tag or binder must fail closed. */
  char *saved = t.nodes[t.root].alt_name;
  t.nodes[t.root].alt_name = NULL;
  CHECK(!hir_sem_verify(&t, err, sizeof(err)));
  t.nodes[t.root].alt_name = saved;
  hir_sem_free(&t);
  CHECK(failed_match_append_releases_binders());
  return true;
fail:
  hir_sem_free(&t);
  ir_func_free(&f);
  return false;
}
static bool emit_case_objects(int which, const native_target_info_t *target,
                              const char *build_dir, char *err,
                              size_t err_len) {
  hir_sem_tree_t tree = {0};
  hir_func_t body = {0};
  hir_module_t module = {0};
  bool ok = false;
  if (!cases[which](&tree) || !hir_sem_lower(&tree, &body, err, err_len) ||
      !hir_module_add(&module, names[which], &body, err, err_len) ||
      !hir_module_set_entry(&module, names[which], err, err_len))
    goto done;
  for (int opt = 0; opt < 2; opt++) {
    if (opt && !hir_module_optimize(&module, 2, err, err_len))
      goto done;
    char file[512];
    int written = snprintf(file, sizeof(file), "%s/%s%s.o", build_dir,
                           names[which], opt ? "_opt" : "");
    if (written < 0 || (size_t)written >= sizeof(file) ||
        !hir_module_emit_object(&module, target, file, err, err_len))
      goto done;
  }
  ok = true;
done:
  hir_module_free(&module);
  ir_func_free(&body);
  hir_sem_free(&tree);
  if (!ok)
    fprintf(stderr, "pattern object %s: %s\n", names[which],
            err && err[0] ? err : "failed without diagnostic");
  return ok;
}
static int objects(void) {
  char err[512] = {0};
  const char *build_dir = getenv("MONAD_EMIT_TEST_BUILD_DIR");
  if (!build_dir || !*build_dir)
    build_dir = "build";
  native_target_request_t req = {.host_triple = "x86_64-unknown-linux-gnu",
                                 .native_backend = NATIVE_BACKEND_X86_64,
                                 .native_abi = NATIVE_ABI_SYSV};
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req))
    return 1;
  for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++)
    if (!emit_case_objects(i, &target, build_dir, err, sizeof(err)))
      return 1;
  puts("HIR tagged native objects emitted O0/O2");
  return 0;
}
int main(int argc, char **argv) {
  char err[512] = {0};
  if (argc == 2 && !strcmp(argv[1], "--objects"))
    return objects();
  if (argc == 2 && !strcmp(argv[1], "--negative"))
    return negative() ? 0 : 1;
  if (argc != 1 && !(argc == 2 && !strcmp(argv[1], "--matrix")))
    return 2;
  if (!negative())
    return 1;
  for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
    hir_sem_tree_t tree = {0};
    hir_func_t body = {0}, optimized = {0};
    CHECK(cases[i](&tree));
    CHECK(hir_sem_verify(&tree, err, sizeof(err)));
    unsigned fx = 0;
    CHECK(hir_sem_effects(&tree, &fx, err, sizeof(err)));
    CHECK(fx == (i == 2 ? HIR_SEM_EFFECT_MAY_TRAP : HIR_SEM_EFFECT_PURE));
    CHECK(hir_sem_lower(&tree, &body, err, sizeof(err)));
    CHECK(differential(&body, i, err, sizeof(err)));
    CHECK(ir_func_clone(&body, &optimized));
    CHECK(ir_optimize(&optimized, 2));
    CHECK(ir_verify(&optimized, err, sizeof(err)));
    CHECK(differential(&optimized, i, err, sizeof(err)));
    if (i == 0 || i == 1) {
      FILE *out = tmpfile();
      CHECK(out);
      CHECK(hir_sem_print(out, &tree, err, sizeof(err)));
      rewind(out);
      char line[256] = {0};
      size_t nr = fread(line, 1, sizeof(line) - 1, out);
      CHECK(nr > 0 && strstr(line, "match") != NULL);
      fclose(out);
    }
    printf("HIR patterns case %d: 2622 O0/O2 inputs verified\n", i);
    ir_func_free(&optimized);
    ir_func_free(&body);
    hir_sem_free(&tree);
  }
  return 0;
fail:
  return 1;
}
