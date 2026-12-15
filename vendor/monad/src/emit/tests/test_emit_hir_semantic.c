/// test_emit_hir_semantic.c — differential executable HIR semantic-tree
/// contracts
//// Implementation
#include "hir_semantic.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail_at(int line, const char *what, const char *detail) {
  fprintf(stderr, "HIR semantic contract line %d: %s (%s)\n", line, what,
          detail ? detail : "");
  return 1;
}
#define NEED(expr, msg)                                                        \
  do {                                                                         \
    if (!(expr)) {                                                             \
      rc = fail_at(__LINE__, msg, err);                                        \
      goto done;                                                               \
    }                                                                          \
  } while (0)

/* x, y -> def delta = x - y; guard delta >= 0 -> delta; otherwise -> -delta */
static bool abs_tree(hir_sem_tree_t *t) {
  int x, y, sub, zero, ref, cond, neg, result, def;
  return hir_sem_init(t, "difference?") && hir_sem_param(t, "x", HIR_SEM_I64) &&
         hir_sem_param(t, "y", HIR_SEM_I64) &&
         (x = hir_sem_reference(t, "x", HIR_SEM_I64)) >= 0 &&
         (y = hir_sem_reference(t, "y", HIR_SEM_I64)) >= 0 &&
         (sub = hir_sem_binary(t, HIR_SEM_SUB, x, y)) >= 0 &&
         (zero = hir_sem_literal(t, 0)) >= 0 &&
         (ref = hir_sem_reference(t, "delta", HIR_SEM_I64)) >= 0 &&
         (cond = hir_sem_binary(t, HIR_SEM_GE, ref, zero)) >= 0 &&
         (neg = hir_sem_binary(t, HIR_SEM_SUB, zero, ref)) >= 0 &&
         (result = hir_sem_guard(t, cond, ref, neg)) >= 0 &&
         (def = hir_sem_define(t, "delta", sub, result)) >= 0 &&
         hir_sem_set_root(t, def);
}
/* Trapful division is placed ONLY in the taken branch; x=0 must return 17. */
static bool trap_tree(hir_sem_tree_t *t) {
  int x, zero, cond, hundred, div, otherwise, guard;
  return hir_sem_init(t, "safe-div?") && hir_sem_param(t, "x", HIR_SEM_I64) &&
         (x = hir_sem_reference(t, "x", HIR_SEM_I64)) >= 0 &&
         (zero = hir_sem_literal(t, 0)) >= 0 &&
         (cond = hir_sem_binary(t, HIR_SEM_EQ, x, zero)) >= 0 &&
         (hundred = hir_sem_literal(t, 100)) >= 0 &&
         (div = hir_sem_binary(t, HIR_SEM_DIV, hundred, x)) >= 0 &&
         (otherwise = hir_sem_literal(t, 17)) >= 0 &&
         (guard = hir_sem_guard(t, cond, otherwise, div)) >= 0 &&
         hir_sem_set_root(t, guard);
}
static bool nested_tree(hir_sem_tree_t *t) {
  int x, y, z, lt_x, lt_y, seven, eight, plus, inner, outer;
  return hir_sem_init(t, "nested?") && hir_sem_param(t, "x", HIR_SEM_I64) &&
         hir_sem_param(t, "y", HIR_SEM_I64) &&
         (x = hir_sem_reference(t, "x", HIR_SEM_I64)) >= 0 &&
         (y = hir_sem_reference(t, "y", HIR_SEM_I64)) >= 0 &&
         (z = hir_sem_literal(t, 0)) >= 0 &&
         (lt_x = hir_sem_binary(t, HIR_SEM_LT, x, z)) >= 0 &&
         (lt_y = hir_sem_binary(t, HIR_SEM_LT, y, z)) >= 0 &&
         (seven = hir_sem_literal(t, -7)) >= 0 &&
         (eight = hir_sem_literal(t, 8)) >= 0 &&
         (plus = hir_sem_binary(t, HIR_SEM_ADD, x, y)) >= 0 &&
         (inner = hir_sem_guard(t, lt_y, seven, eight)) >= 0 &&
         (outer = hir_sem_guard(t, lt_x, inner, plus)) >= 0 &&
         hir_sem_set_root(t, outer);
}
static bool shadow_tree(hir_sem_tree_t *t) {
  int one, two, ref, inner, outer;
  return hir_sem_init(t, "shadow?") && (one = hir_sem_literal(t, 1)) >= 0 &&
         (two = hir_sem_literal(t, 2)) >= 0 &&
         (ref = hir_sem_reference(t, "x", HIR_SEM_I64)) >= 0 &&
         (inner = hir_sem_define(t, "x", two, ref)) >= 0 &&
         (outer = hir_sem_define(t, "x", one, inner)) >= 0 &&
         hir_sem_set_root(t, outer);
}
static bool bool_eq_tree(hir_sem_tree_t *t) {
  int a, b, equal, one, zero, result;
  return hir_sem_init(t, "bool-equal?") &&
         hir_sem_param(t, "a", HIR_SEM_BOOL) &&
         hir_sem_param(t, "b", HIR_SEM_BOOL) &&
         (a = hir_sem_reference(t, "a", HIR_SEM_BOOL)) >= 0 &&
         (b = hir_sem_reference(t, "b", HIR_SEM_BOOL)) >= 0 &&
         (equal = hir_sem_binary(t, HIR_SEM_EQ, a, b)) >= 0 &&
         (one = hir_sem_literal(t, 1)) >= 0 &&
         (zero = hir_sem_literal(t, 0)) >= 0 &&
         (result = hir_sem_guard(t, equal, one, zero)) >= 0 &&
         hir_sem_set_root(t, result);
}
static bool eval_equals(const hir_func_t *f, const int64_t *args, size_t nargs,
                        int64_t want) {
  int64_t locals[256] = {0};
  char err[256] = {0};
  if (nargs > 16)
    return false;
  for (size_t i = 0; i < nargs; i++)
    locals[i] = args[i];
  ir_eval_result_t r = {0};
  bool ok = ir_eval(f, locals, 256, 20000, &r, err, sizeof(err)) &&
            r.returned && r.result == want;
  if (!ok)
    fprintf(stderr, "IR eval expected %" PRId64 ": got %" PRId64 " (%s)\n",
            want, r.result, err);
  ir_eval_result_free(&r);
  return ok;
}
static int matrix_case(int which) {
  hir_sem_tree_t t = {0};
  hir_func_t f = {0}, opt = {0};
  char err[512] = {0};
  int rc = 1;
  bool made = which == 0   ? abs_tree(&t)
              : which == 1 ? trap_tree(&t)
              : which == 2 ? nested_tree(&t)
                           : shadow_tree(&t);
  NEED(made, "construct HIR equation");
  NEED(hir_sem_verify(&t, err, sizeof(err)), "verify HIR semantics");
  unsigned effects = 99;
  NEED(hir_sem_effects(&t, &effects, err, sizeof(err)), "infer effects");
  NEED(effects == (which == 1 ? HIR_SEM_EFFECT_MAY_TRAP : HIR_SEM_EFFECT_PURE),
       "effects mismatch");
  NEED(hir_sem_lower(&t, &f, err, sizeof(err)), "lower HIR to SSA");
  NEED(ir_verify(&f, err, sizeof(err)), "verify lowered SSA");
  for (int x = -12; x <= 12; x++)
    for (int y = -9; y <= 9; y++) {
      int64_t args[2] = {x, y};
      int64_t want = 0;
      if (which == 0)
        want = llabs((int64_t)x - y);
      if (which == 1)
        want = x == 0 ? 17 : 100 / x;
      if (which == 2)
        want = x < 0 ? (y < 0 ? -7 : 8) : (int64_t)x + y;
      if (which == 3)
        want = 2;
      NEED(eval_equals(&f, args, t.param_count, want),
           "unoptimized HIR differential");
    }
  NEED(ir_func_clone(&f, &opt), "clone before optimizing");
  NEED(ir_optimize(&opt, 2), "HIR O2 optimization");
  NEED(ir_verify(&opt, err, sizeof(err)), "verify optimized HIR");
  for (int x = -12; x <= 12; x++)
    for (int y = -9; y <= 9; y++) {
      int64_t args[2] = {x, y};
      int64_t want = 0;
      if (which == 0)
        want = llabs((int64_t)x - y);
      if (which == 1)
        want = x == 0 ? 17 : 100 / x;
      if (which == 2)
        want = x < 0 ? (y < 0 ? -7 : 8) : (int64_t)x + y;
      if (which == 3)
        want = 2;
      NEED(eval_equals(&opt, args, t.param_count, want), "O2 HIR differential");
    }
  printf("HIR case %d: 950 semantic/native-compatible interpreter checks OK\n",
         which);
  rc = 0;
done:
  ir_func_free(&f);
  ir_func_free(&opt);
  hir_sem_free(&t);
  return rc;
}
static int bool_case(void) {
  static const int64_t inputs[] = {INT64_MIN, -2, 0, 1, 3, INT64_MAX};
  hir_sem_tree_t tree = {0};
  hir_func_t lowered = {0}, optimized = {0};
  char err[512] = {0};
  int rc = 1;

  NEED(bool_eq_tree(&tree), "construct Bool equality equation");
  NEED(hir_sem_verify(&tree, err, sizeof(err)), "verify Bool equality");
  NEED(hir_sem_lower(&tree, &lowered, err, sizeof(err)), "lower Bool equality");
  for (size_t a = 0; a < sizeof(inputs) / sizeof(inputs[0]); ++a) {
    for (size_t b = 0; b < sizeof(inputs) / sizeof(inputs[0]); ++b) {
      int64_t args[2] = {inputs[a], inputs[b]};
      int64_t expected = (inputs[a] != 0) == (inputs[b] != 0);
      NEED(eval_equals(&lowered, args, 2, expected),
           "unoptimized Bool parameters use canonical truth values");
    }
  }

  NEED(ir_func_clone(&lowered, &optimized), "clone Bool equation");
  NEED(ir_optimize(&optimized, 2), "optimize Bool equation");
  NEED(ir_verify(&optimized, err, sizeof(err)),
       "verify optimized Bool equation");
  for (size_t a = 0; a < sizeof(inputs) / sizeof(inputs[0]); ++a) {
    for (size_t b = 0; b < sizeof(inputs) / sizeof(inputs[0]); ++b) {
      int64_t args[2] = {inputs[a], inputs[b]};
      int64_t expected = (inputs[a] != 0) == (inputs[b] != 0);
      NEED(eval_equals(&optimized, args, 2, expected),
           "optimized Bool parameters use canonical truth values");
    }
  }
  puts("HIR Bool parameters: canonicalized equality preserved at O0/O2");
  rc = 0;
done:
  ir_func_free(&lowered);
  ir_func_free(&optimized);
  hir_sem_free(&tree);
  return rc;
}
static int negative_cases(void) {
  char err[256] = {0};
  hir_sem_tree_t t = {0};
  hir_sem_tree_t duplicate = {0};
  hir_sem_tree_t dirty = {0};
  hir_func_t f = {0};
  int rc = 1;
  dirty.root = 7;
  NEED(!hir_sem_init(&dirty, "dirty-storage?") && dirty.root == 7,
       "reject nonzero tree storage without mutation");
  NEED(hir_sem_init(&t, "negatives?"), "initialise");
  NEED(hir_sem_param(&t, "x", HIR_SEM_I64), "add param");
  NEED(!hir_sem_param(&t, "x", HIR_SEM_I64), "reject duplicate param");
  NEED(!hir_sem_param(&t, "x y", HIR_SEM_I64), "reject malformed param");
  int x = hir_sem_reference(&t, "x", HIR_SEM_I64);
  int z = hir_sem_literal(&t, 0);
  NEED(x >= 0 && z >= 0, "construct params");
  int cmp = hir_sem_binary(&t, HIR_SEM_EQ, x, z);
  NEED(cmp >= 0, "construct cmp");
  NEED(hir_sem_binary(&t, HIR_SEM_ADD, x, cmp) < 0, "reject type mismatch");
  NEED(hir_sem_guard(&t, x, z, z) < 0, "reject untyped guard");
  NEED(!hir_sem_set_root(&t, cmp), "root must be i64");
  int unbound = hir_sem_reference(&t, "missing", HIR_SEM_I64);
  NEED(hir_sem_set_root(&t, unbound), "select unbound root");
  NEED(!hir_sem_verify(&t, err, sizeof(err)), "reject unbound name");
  NEED(!hir_sem_lower(&t, &f, err, sizeof(err)), "reject unbound lowering");
  NEED(f.len == 0 && f.data == NULL, "failed lowering is atomic");
  NEED(hir_sem_set_root(&t, x), "select valid root");
  NEED(hir_sem_verify(&t, err, sizeof(err)), "valid root accepted");
  NEED(hir_sem_init(&duplicate, "duplicate-parameters?"),
       "initialize duplicate parameter case");
  NEED(hir_sem_param(&duplicate, "a", HIR_SEM_BOOL) &&
           hir_sem_param(&duplicate, "b", HIR_SEM_I64),
       "construct distinct parameter names");
  int duplicate_root = hir_sem_literal(&duplicate, 0);
  NEED(duplicate_root >= 0 && hir_sem_set_root(&duplicate, duplicate_root),
       "select duplicate-case root");
  strcpy(duplicate.params[1].name, "a");
  NEED(!hir_sem_verify(&duplicate, err, sizeof(err)),
       "reject duplicate parameter names regardless of type");
  t.nodes[x].lhs = x;
  NEED(!hir_sem_verify(&t, err, sizeof(err)), "reject backedge/tampering");
  t.nodes[x].lhs = -1;
  NEED(hir_sem_verify(&t, err, sizeof(err)), "repair tampering");
  NEED(hir_sem_lower(&t, &f, err, sizeof(err)), "lower valid tree");
  size_t original = f.len;
  NEED(!hir_sem_lower(&t, &f, err, sizeof(err)) && f.len == original,
       "reject nonempty destination without mutation");
  hir_func_t malformed_empty = {0};
  malformed_empty.cap = 1;
  NEED(!hir_sem_lower(&t, &malformed_empty, err, sizeof(err)) &&
           malformed_empty.cap == 1 && !malformed_empty.data,
       "reject nonempty destination metadata without mutation");
  ir_func_free(&malformed_empty);
  hir_sem_tree_t bomb = {0};
  NEED(hir_sem_init(&bomb, "bomb?"), "initialize bounded DAG");
  int cur = hir_sem_literal(&bomb, 1);
  NEED(cur >= 0, "seed DAG");
  for (int k = 0; k < 20; ++k) {
    cur = hir_sem_binary(&bomb, HIR_SEM_ADD, cur, cur);
    NEED(cur >= 0, "construct shared DAG");
  }
  NEED(hir_sem_set_root(&bomb, cur), "select shared DAG root");
  NEED(!hir_sem_verify(&bomb, err, sizeof(err)), "reject exponential DAG");
  NEED(strstr(err, "budget") != NULL, "DAG rejection diagnostics");
  hir_sem_free(&bomb);
  printf("HIR negatives: scope, type, acyclicity, failure atomicity OK\n");
  rc = 0;
done:
  ir_func_free(&f);
  hir_sem_free(&duplicate);
  hir_sem_free(&dirty);
  hir_sem_free(&t);
  return rc;
}
static int projection(void) {
  hir_sem_tree_t t = {0};
  hir_sem_tree_t bool_tree = {0};
  char err[256] = {0};
  int rc = 1;
  NEED(abs_tree(&t), "build projection equation");
  NEED(hir_sem_print(stdout, &t, err, sizeof(err)), "print UTF-8 projection");
  NEED(bool_eq_tree(&bool_tree), "build typed Bool projection equation");
  NEED(hir_sem_print(stdout, &bool_tree, err, sizeof(err)),
       "print typed Bool projection");
  rc = 0;
done:
  hir_sem_free(&bool_tree);
  hir_sem_free(&t);
  return rc;
}
static int projection_depth_case(void) {
  enum { DEPTH = HIR_SEM_MAX_DEPTH - 1 };
  hir_sem_tree_t tree = {0};
  FILE *out = NULL;
  char err[256] = {0};
  int rc = 1;

  NEED(hir_sem_init(&tree, "deep-projection?"), "initialize deep projection");
  NEED(hir_sem_param(&tree, "condition", HIR_SEM_BOOL),
       "add deep-projection condition");
  int condition = hir_sem_reference(&tree, "condition", HIR_SEM_BOOL);
  int yes = hir_sem_literal(&tree, 1);
  int no = hir_sem_literal(&tree, 0);
  NEED(condition >= 0 && yes >= 0 && no >= 0, "build deep-projection leaves");
  int root = yes;
  for (int depth = 0; depth < DEPTH; ++depth) {
    root = hir_sem_guard(&tree, condition, root, no);
    NEED(root >= 0, "build nested projection guard");
  }
  NEED(hir_sem_set_root(&tree, root), "select deep-projection root");
  out = tmpfile();
  NEED(out != NULL, "create bounded projection output");
  NEED(hir_sem_print(out, &tree, err, sizeof(err)),
       "print maximum-depth semantic projection");
  NEED(fseek(out, 0, SEEK_SET) == 0, "rewind bounded projection output");
  size_t lines = 0;
  int byte;
  while ((byte = fgetc(out)) != EOF)
    if (byte == '\n')
      ++lines;
  NEED(!ferror(out), "read bounded projection output");
  if (lines != 2 + 4 * DEPTH + 1)
    fprintf(stderr, "deep projection rendered %zu lines; expected %d\n", lines,
            2 + 4 * DEPTH + 1);
  NEED(lines == 2 + 4 * DEPTH + 1,
       "render every guard arm at the maximum verified nesting depth");
  rc = 0;
done:
  if (out)
    fclose(out);
  hir_sem_free(&tree);
  return rc;
}
static int native_object(void) {
  char err[512] = {0};
  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV,
  };
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req))
    return fail_at(__LINE__, "target initialization", "");
  static const char *const names[] = {"hir_sem_contract", "hir_sem_safe_div",
                                      "hir_sem_boolean_eq"};
  static bool (*const builders[])(hir_sem_tree_t *) = {abs_tree, trap_tree,
                                                       bool_eq_tree};
  for (int which = 0; which < 3; ++which) {
    hir_sem_tree_t tree = {0};
    hir_func_t body = {0};
    hir_module_t module = {0};
    int rc = 1;
    const char *name = names[which];
    char output[128];
    NEED(builders[which](&tree), "build guarded equation");
    NEED(hir_sem_lower(&tree, &body, err, sizeof(err)),
         "lower guarded equation");
    NEED(hir_module_add(&module, name, &body, err, sizeof(err)), "module add");
    NEED(hir_module_set_entry(&module, name, err, sizeof(err)), "module entry");
    for (int opt = 0; opt < 2; ++opt) {
      if (opt)
        NEED(hir_module_optimize(&module, 2, err, sizeof(err)),
             "optimize HIR module");
      snprintf(output, sizeof(output), "build/%s%s.o", name, opt ? "_opt" : "");
      NEED(hir_module_emit_object(&module, &target, output, err, sizeof(err)),
           "emit guarded HIR native ELF");
    }
    rc = 0;
  done:
    hir_module_free(&module);
    ir_func_free(&body);
    hir_sem_free(&tree);
    if (rc)
      return rc;
  }
  puts("HIR native semantic objects written (unoptimized and O2)");
  return 0;
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--projection"))
    return projection();
  if (argc == 2 && !strcmp(argv[1], "--projection-depth"))
    return projection_depth_case();
  if (argc == 2 && !strcmp(argv[1], "--negative"))
    return negative_cases();
  if (argc == 2 && !strcmp(argv[1], "--native-object"))
    return native_object();
  if (argc == 2 && !strcmp(argv[1], "--matrix")) {
    for (int i = 0; i < 4; i++)
      if (matrix_case(i))
        return 1;
    if (bool_case())
      return 1;
    return 0;
  }
  if (argc != 1)
    return fail_at(__LINE__, "unknown test argument", argc > 1 ? argv[1] : "");
  if (negative_cases())
    return 1;
  for (int i = 0; i < 4; i++)
    if (matrix_case(i))
      return 1;
  if (bool_case())
    return 1;
  return projection();
}
