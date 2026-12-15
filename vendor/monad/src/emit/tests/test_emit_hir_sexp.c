/// test_emit_hir_sexp.c — HIR Lisp structure round-trip, effects and execution
//// Behavioral contracts and malformed-input rejection
#include "hir_sexp.h"
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "HIR Lisp line %d: %s (%s)\n", __LINE__, #cond, err);    \
      goto fail;                                                               \
    }                                                                          \
  } while (0)

static const char *const cases[] = {
    "(equation difference? (params (x Int) (y Int)) "
    "(def delta (sub (ref x Int) (ref y Int)) "
    "(guard (ge (ref delta Int) (int 0)) (ref delta Int) "
    "(sub (int 0) (ref delta Int)))))",
    "(equation safe-div? (params (x Int)) "
    "(guard (eq (ref x Int) (int 0)) (int 17) "
    "(div (int 100) (ref x Int))))",
    "(equation nested-option? (params (x Int)) "
    "(region code (def choice (guard (lt (ref x Int) (int 0)) "
    "(none) (some (ref x Int))) "
    "(match-option (ref choice OptionInt) value "
    "(mul (ref value Int) (int 3)) (int -7)))))",
    "(equation result? (params (x Int) (y Int)) "
    "(match-result (guard (eq (ref y Int) (int 0)) "
    "(ok (ref x Int)) (err (ref y Int))) value "
    "(add (ref value Int) (int 1)) error "
    "(mul (ref error Int) (int 2))))",
    "(equation full-bits? (params) "
    "(match-option (some (int -9223372036854775808)) v "
    "(match-result (ok (int 9223372036854775807)) u "
    "(guard (eq (ref u Int) (int 9223372036854775807)) "
    "(guard (eq (ref v Int) (int -9223372036854775808)) "
    "(int 42) (int 0)) (int 0)) e (int 0)) (int 0)))"};
static int64_t expected(size_t which, int64_t x, int64_t y) {
  switch (which) {
  case 0:
    return llabs(x - y);
  case 1:
    return x == 0 ? 17 : 100 / x;
  case 2:
    return x < 0 ? -7 : x * 3;
  case 3:
    return y == 0 ? x + 1 : y * 2;
  default:
    return 42;
  }
}
static bool check_eval(const hir_func_t *f, const int64_t *args,
                       int64_t answer) {
  int64_t locals[64] = {0};
  char err[256] = {0};
  for (size_t k = 0; k < 2; k++)
    locals[k] = args[k];
  ir_eval_result_t result = {0};
  bool ok = ir_eval(f, locals, 64, 10000, &result, err, sizeof(err)) &&
            result.returned && result.result == answer;
  if (!ok)
    fprintf(stderr, "eval want %" PRId64 " got %" PRId64 ": %s\n", answer,
            result.result, err);
  ir_eval_result_free(&result);
  return ok;
}
static char *write_text(const hir_sem_tree_t *tree) {
  FILE *f = tmpfile();
  if (!f)
    return NULL;
  char err[256] = {0};
  if (!hir_sem_write_sexp(f, tree, err, sizeof(err))) {
    fclose(f);
    return NULL;
  }
  long end = ftell(f);
  if (end < 0 || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return NULL;
  }
  char *result = calloc((size_t)end + 1, 1);
  if (!result) {
    fclose(f);
    return NULL;
  }
  if (fread(result, 1, (size_t)end, f) != (size_t)end) {
    free(result);
    result = NULL;
  }
  fclose(f);
  return result;
}
static int run_roundtrips(void) {
  char err[512] = {0};
  for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
    hir_sem_tree_t a = {0}, b = {0};
    hir_func_t base = {0}, opt = {0};
    char *text = NULL, *twice = NULL;
    int failed = 1;
    if (!hir_sem_parse_sexp(cases[k], &a, err, sizeof(err)))
      goto case_end;
    text = write_text(&a);
    if (!text || !hir_sem_parse_sexp(text, &b, err, sizeof(err)))
      goto case_end;
    twice = write_text(&b);
    if (!twice || strcmp(text, twice))
      goto case_end;
    unsigned ea = 0, eb = 0;
    if (!hir_sem_effects(&a, &ea, err, sizeof(err)) ||
        !hir_sem_effects(&b, &eb, err, sizeof(err)) || ea != eb ||
        ea != (k == 1 ? HIR_SEM_EFFECT_MAY_TRAP : HIR_SEM_EFFECT_PURE))
      goto case_end;
    if (!hir_sem_lower(&b, &base, err, sizeof(err)) ||
        !ir_func_clone(&base, &opt) || !ir_optimize(&opt, 2))
      goto case_end;
    for (int64_t x = -12; x <= 12; x++)
      for (int64_t y = -9; y <= 9; y++) {
        int64_t args[2] = {x, y}, want = expected(k, x, y);
        if (!check_eval(&base, args, want) || !check_eval(&opt, args, want))
          goto case_end;
      }
    failed = 0;
  case_end:
    if (failed)
      fprintf(stderr, "HIR Lisp case %zu failed: %s\n", k, err);
    free(text);
    free(twice);
    hir_sem_free(&a);
    hir_sem_free(&b);
    ir_func_free(&base);
    ir_func_free(&opt);
    if (failed)
      return 1;
  }
  printf("HIR Lisp round-trip: %zu expressions, 4,750 O0/O2 input pairs OK\n",
         sizeof cases / sizeof cases[0]);
  return 0;
}
static int run_negative(void) {
  const char *invalid[] = {
      "(equation e (params (x Int)) (ref missing Int))",
      "(equation e (params) (guard (int 2) (int 1) (int 0)))",
      "(equation e (params (x Int) (x Int)) (int 2))",
      "(equation e (params) (ref ghost Bool))",
      "(equation e (params) (int 9223372036854775808))",
      "(equation e (params) (int -9223372036854775809))",
      "(equation e (params) (int 123)) garbage",
      "(equation e (params) (none))",
      ("(equation e (params) (match-option (some (int 2)) z (int 3) (ref z "
       "Int)))"),
      "(equation e (params) (def z (int 1) (ref z Bool)))",
      "(equation e (params) (div (int 1) (none)))",
      "(equation e (params) (region z (bogus (int 0))))",
      "(equation e (params) (int 1)",
      "(equation e (params) (int 2)) (equation other (params) (int 3))",
      "(equation e (params) (int 12oops))",
      "(equation e (params (t OptionInt)) (int 1))"};
  char err[512] = {0};
  hir_sem_tree_t dest = {0};
  for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
    if (hir_sem_parse_sexp(invalid[i], &dest, err, sizeof(err)) || dest.nodes ||
        dest.count || dest.equation_name) {
      fprintf(stderr, "malformed HIR Lisp accepted at %zu: %s\n", i,
              invalid[i]);
      hir_sem_free(&dest);
      return 1;
    }
  }
  {
    size_t bytes = (size_t)HIR_SEXP_MAX_BYTES + 2u;
    char *oversized = malloc(bytes);
    CHECK(oversized != NULL);
    memset(oversized, ' ', bytes - 1u);
    oversized[bytes - 1u] = '\0';
    bool rejected = !hir_sem_parse_sexp(oversized, &dest, err, sizeof(err));
    free(oversized);
    CHECK(rejected && !dest.nodes && dest.count == 0 && !dest.equation_name);
  }
  {
    hir_sem_tree_t nonempty = {0};
    nonempty.root = 1;
    CHECK(!hir_sem_parse_sexp(cases[0], &nonempty, err, sizeof(err)) &&
          nonempty.root == 1 && !nonempty.nodes && !nonempty.equation_name);
  }
  {
    const char prefix[] = "(region r ";
    const char value[] = "(int 1)";
    size_t layers = (size_t)HIR_SEM_MAX_DEPTH + 1u;
    size_t capacity = layers * sizeof(prefix) + sizeof(value) + layers + 1u;
    char *deep = malloc(capacity);
    CHECK(deep != NULL);
    size_t used = 0;
    for (size_t i = 0; i < layers; i++) {
      memcpy(deep + used, prefix, sizeof(prefix) - 1u);
      used += sizeof(prefix) - 1u;
    }
    memcpy(deep + used, value, sizeof(value) - 1u);
    used += sizeof(value) - 1u;
    for (size_t i = 0; i < layers; i++)
      deep[used++] = ')';
    deep[used] = '\0';
    bool rejected = !hir_sem_parse_sexp(deep, &dest, err, sizeof(err));
    free(deep);
    CHECK(rejected && !dest.nodes && dest.count == 0 && !dest.equation_name);
  }
  CHECK(hir_sem_parse_sexp("(equation valid (params) (int 42))", &dest, err,
                           sizeof(err)));
  hir_sem_node_t *owned = dest.nodes;
  CHECK(!hir_sem_parse_sexp(cases[0], &dest, err, sizeof(err)) &&
        dest.nodes == owned && dest.count == 1);
  hir_sem_free(&dest);
  /* A compact shared DAG can expand beyond the reader's byte budget.
   * The writer must reject it BEFORE publishing any partial stream. */
  {
    hir_sem_tree_t bomb = {0};
    char longname[110];
    memset(longname, 'p', sizeof(longname) - 1);
    longname[sizeof(longname) - 1] = '\0';
    CHECK(hir_sem_init(&bomb, "bounded") &&
          hir_sem_param(&bomb, longname, HIR_SEM_I64));
    int node = hir_sem_reference(&bomb, longname, HIR_SEM_I64);
    CHECK(node >= 0);
    for (int i = 0; i < 12; i++) {
      node = hir_sem_binary(&bomb, HIR_SEM_ADD, node, node);
      CHECK(node >= 0);
    }
    CHECK(hir_sem_set_root(&bomb, node) &&
          hir_sem_verify(&bomb, err, sizeof(err)));
    FILE *f = tmpfile();
    CHECK(f != NULL);
    CHECK(!hir_sem_write_sexp(f, &bomb, err, sizeof(err)) && ftell(f) == 0);
    fclose(f);
    hir_sem_free(&bomb);
  }
  puts("HIR Lisp negatives: 16 malformed forms, source/depth/writer budgets "
       "and atomic destinations OK");
  return 0;
fail:
  hir_sem_free(&dest);
  return 1;
}
int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--projection")) {
    char err[512] = {0};
    hir_sem_tree_t tree = {0};
    bool ok = hir_sem_parse_sexp(cases[0], &tree, err, sizeof(err)) &&
              hir_sem_print(stdout, &tree, err, sizeof(err));
    hir_sem_free(&tree);
    if (!ok)
      fprintf(stderr, "Lisp-to-HIR mathematical projection: %s\n", err);
    return ok ? 0 : 1;
  }
  if (argc == 2 && !strcmp(argv[1], "--negative"))
    return run_negative();
  if (argc == 2 && !strcmp(argv[1], "--matrix"))
    return run_roundtrips();
  if (argc != 1)
    return 1;
  return run_negative() || run_roundtrips();
}
