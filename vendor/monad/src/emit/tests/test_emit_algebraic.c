/// test_emit_algebraic.c — preserving SSA and wrapping semantics under rewrites
//// Differential proof obligation: IR verification and evaluator parity
#include "ir.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ir_inst_t instruction(ir_op_t op) {
  ir_inst_t in = {0};
  in.op = op;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}

static bool program(ir_func_t *f, ir_op_t op, bool nested) {
  f->param_count = 2;
  f->param_types = calloc(f->param_count, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  ir_inst_t load0 = instruction(IR_LOAD_LOCAL);
  load0.imm = 0;
  int a = ir_emit(f, load0);
  ir_inst_t load1 = instruction(IR_LOAD_LOCAL);
  load1.imm = 1;
  int b = ir_emit(f, load1);
  ir_inst_t c1 = instruction(IR_CONST_I64);
  c1.imm = op == IR_ADD_I64 ? INT64_MAX : 0xff00;
  int k1 = ir_emit(f, c1);
  ir_inst_t first = instruction(op);
  first.a = nested ? b : a;
  first.b = k1;
  int partial = ir_emit(f, first);
  ir_inst_t c2 = instruction(IR_CONST_I64);
  c2.imm = op == IR_ADD_I64 ? 1 : 0xf0f0;
  int k2 = ir_emit(f, c2);
  ir_inst_t second = instruction(op);
  second.a = nested ? a : partial;
  second.b = nested ? partial : k2;
  int result = ir_emit(f, second);
  ir_inst_t ret = instruction(IR_RET);
  ret.a = result;
  (void)ir_emit(f, ret);
  return a >= 0 && b >= 0 && k1 >= 0 && k2 >= 0 && partial >= 0 && result >= 0;
}

static bool eval(const ir_func_t *f, int64_t a, int64_t b, int64_t *out) {
  int64_t locals[2] = {a, b};
  ir_eval_result_t result = {0};
  char err[256] = {0};
  bool ok = ir_eval(f, locals, 2, 128, &result, err, sizeof(err)) &&
            result.returned;
  if (ok)
    *out = result.result;
  else
    fprintf(stderr, "algebraic evaluator: %s\n", err);
  ir_eval_result_free(&result);
  return ok;
}

static bool check(ir_op_t op, bool nested) {
  static const int64_t values[][2] = {
      {0, 0}, {1, -1}, {INT64_MIN, INT64_MAX},
      {INT64_MAX, INT64_MIN}, {-123456, 987654}, {INT64_MAX, 1}};
  ir_func_t before = {0}, after = {0};
  bool ok = false;
  char err[256] = {0};
  if (!program(&before, op, nested) ||
      !ir_verify(&before, err, sizeof(err)) ||
      !ir_func_clone(&before, &after) ||
      !ir_rewrite_fuel(&after) ||
      !ir_verify(&after, err, sizeof(err)) ||
      (after.len <= before.len && (!nested || op == IR_ADD_I64)))
    goto done;
  for (size_t i = 0; i < sizeof(values)/sizeof(values[0]); ++i) {
    int64_t expected = 0, actual = 0;
    if (!eval(&before, values[i][0], values[i][1], &expected) ||
        !eval(&after, values[i][0], values[i][1], &actual) ||
        expected != actual) {
      snprintf(err, sizeof(err), "semantic mismatch sample %zu: %" PRId64 " != %" PRId64,
               i, expected, actual);
      goto done;
    }
  }
  ok = true;
done:
  if (!ok)
    fprintf(stderr, "algebraic %s nested=%d: %s\n", ir_op_name(op),
            (int)nested, err[0] ? err : "construction/rewrite failed");
  ir_func_free(&before);
  ir_func_free(&after);
  return ok;
}

int main(void) {
  for (int nested = 0; nested < 2; ++nested)
    if (!check(IR_ADD_I64, nested) || !check(IR_AND_I64, nested))
      return 1;
  puts("emit algebraic: 4 verified SSA rewrites, 24 exact semantic comparisons passed");
  return 0;
}
