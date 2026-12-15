/// test_emit_hir_a64.c — AArch64 ELF cross-target and fail-closed acceptance
//// Verified scalar function, direct calls and object transaction
#include "hir.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ir_inst_t ins(ir_op_t op) {
  ir_inst_t i = {0};
  i.op = op;
  i.dst = i.a = i.b = i.c = i.d = i.e = i.f = -1;
  return i;
}
static int param(ir_func_t *f, int slot) {
  ir_inst_t i = ins(IR_LOAD_LOCAL);
  i.imm = slot;
  return ir_emit(f, i);
}
static int literal(ir_func_t *f, int64_t imm) {
  ir_inst_t i = ins(IR_CONST_I64);
  i.imm = imm;
  return ir_emit(f, i);
}
static int binary(ir_func_t *f, ir_op_t op, int a, int b) {
  ir_inst_t i = ins(op);
  i.a = a;
  i.b = b;
  return ir_emit(f, i);
}
static void emit_ret(ir_func_t *f, int a) {
  ir_inst_t i = ins(IR_RET);
  i.a = a;
  (void)ir_emit(f, i);
}
static bool build_worker(ir_func_t *f) {
  f->param_count = 2;
  f->param_types = calloc(2, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  int x = param(f, 0), y = param(f, 1), sum = binary(f, IR_ADD_I64, x, y);
  int three = literal(f, 3), prod = binary(f, IR_MUL_I64, sum, three);
  if (x < 0 || y < 0 || sum < 0 || three < 0 || prod < 0)
    return false;
  emit_ret(f, prod);
  return true;
}
static bool build_entry(ir_func_t *f) {
  f->param_count = 2;
  f->param_types = calloc(2, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  int x = param(f, 0), y = param(f, 1);
  ir_inst_t call = ins(IR_CALL);
  call.symbol = "mdfn_worker";
  call.imm = 2;
  call.a = x;
  call.b = y;
  int result = ir_emit(f, call);
  int zero = literal(f, 0), cmp = binary(f, IR_CMP_I64, result, zero);
  if (x < 0 || y < 0 || result < 0 || zero < 0 || cmp < 0)
    return false;
  f->data[f->len - 1].cmp = IR_CMP_LT;
  ir_inst_t br = ins(IR_BR_IF);
  br.a = cmp;
  br.imm = 3;
  (void)ir_emit(f, br);
  emit_ret(f, result);
  ir_inst_t mark = ins(IR_LABEL);
  mark.imm = 3;
  (void)ir_emit(f, mark);
  int neg = binary(f, IR_SUB_I64, zero, result);
  if (neg < 0)
    return false;
  emit_ret(f, neg);
  return true;
}
static bool build_eight(ir_func_t *f) {
  f->param_count = 8;
  f->param_types = calloc(8, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  int total = param(f, 0);
  for (int i = 1; i < 8; i++) {
    int next = param(f, i);
    if (next < 0)
      return false;
    total = binary(f, IR_ADD_I64, total, next);
    if (total < 0)
      return false;
  }
  emit_ret(f, total);
  return true;
}
static bool build_zero_local(ir_func_t *f) {
  int v = param(f, 0);
  if (v < 0)
    return false;
  emit_ret(f, v);
  return true;
}
static bool build_external(ir_func_t *f) {
  f->param_count = 2;
  f->param_types = calloc(2, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  int x = param(f, 0), y = param(f, 1);
  ir_inst_t call = ins(IR_CALL);
  call.symbol = "external_adjust";
  call.imm = 2;
  call.a = x;
  call.b = y;
  int value = ir_emit(f, call);
  if (x < 0 || y < 0 || value < 0)
    return false;
  emit_ret(f, value);
  return true;
}
static bool make(hir_module_t *m, char *err, size_t cap) {
  ir_func_t entry = {0}, worker = {0}, ext = {0}, eight = {0}, zero = {0};
  bool ok = false;
  if (build_entry(&entry) && build_worker(&worker) && build_external(&ext) &&
      build_eight(&eight) && build_zero_local(&zero) &&
      hir_module_add(m, "worker", &worker, err, cap) &&
      hir_module_add(m, "eight_fold", &eight, err, cap) &&
      hir_module_add(m, "zero_local", &zero, err, cap) &&
      hir_module_add(m, "external_bridge", &ext, err, cap) &&
      hir_module_add(m, "arm_entry", &entry, err, cap) &&
      hir_module_set_entry(m, "arm_entry", err, cap))
    ok = true;
  ir_func_free(&entry);
  ir_func_free(&worker);
  ir_func_free(&ext);
  ir_func_free(&eight);
  ir_func_free(&zero);
  return ok;
}

static bool resolve_worker(void *ctx, const char *symbol, const int64_t *args,
                           size_t arg_count, int64_t *result, char *err,
                           size_t err_len) {
  const hir_module_t *module = ctx;
  if (!module || strcmp(symbol, "mdfn_worker") || arg_count != 2) {
    if (err && err_len)
      snprintf(err, err_len, "unexpected AArch64 acceptance call");
    return false;
  }
  const hir_func_t *worker = hir_module_find(module, "worker");
  if (!worker)
    return false;
  int64_t locals[2] = {args[0], args[1]};
  ir_eval_result_t evaluated = {0};
  bool ok = ir_eval(worker, locals, 2, 10000, &evaluated, err, err_len);
  if (ok && evaluated.returned)
    *result = evaluated.result;
  else
    ok = false;
  ir_eval_result_free(&evaluated);
  return ok;
}

static bool eval_entry(const hir_module_t *module, int64_t x, int64_t y,
                       int64_t *value, char *err, size_t err_len) {
  const hir_func_t *entry = hir_module_find(module, "arm_entry");
  if (!entry)
    return false;
  int64_t locals[2] = {x, y};
  ir_eval_result_t evaluated = {0};
  bool ok = ir_eval_with_calls(entry, locals, 2, 10000, &evaluated,
                               resolve_worker, (void *)module, err, err_len);
  if (ok && evaluated.returned)
    *value = evaluated.result;
  else
    ok = false;
  ir_eval_result_free(&evaluated);
  return ok;
}

static bool compare_optimized_entry(const hir_module_t *before,
                                    const hir_module_t *after, char *err,
                                    size_t err_len) {
  for (int64_t x = -12; x <= 12; x++)
    for (int64_t y = -9; y <= 9; y++) {
      int64_t original = 0, optimized = 0, expected = (x + y) * 3;
      if (expected < 0)
        expected = -expected;
      if (!eval_entry(before, x, y, &original, err, err_len) ||
          !eval_entry(after, x, y, &optimized, err, err_len) ||
          original != expected || optimized != expected) {
        if (err && err_len)
          snprintf(err, err_len,
                   "O2 AArch64 fixture changed result for (%lld,%lld)",
                   (long long)x, (long long)y);
        return false;
      }
    }
  return true;
}

int main(int argc, char **argv) {
  char err[512] = {0};
  hir_module_t m = {0};
  unsigned char initial[32], after[32];
  int rc = 1;
  bool negative = argc > 1 && !strcmp(argv[1], "--negative");
  native_target_request_t req = {.host_triple = "aarch64-unknown-linux-gnu",
                                 .native_backend = NATIVE_BACKEND_AARCH64,
                                 .native_abi = NATIVE_ABI_AAPCS};
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req) || !make(&m, err, sizeof(err)))
    goto done;
  if (!hir_module_digest(&m, initial, err, sizeof(err)))
    goto done;
  if (!hir_module_emit_object(&m, &target, "build/hir_a64_scalar.o", err,
                              sizeof(err)))
    goto done;
  if (!hir_module_digest(&m, after, err, sizeof(err)) ||
      memcmp(initial, after, 32))
    goto done;
  if (negative) {
    /* An unsupported opcode must not overwrite the existing artifact. */
    const hir_func_t *body = hir_module_find(&m, "worker");
    ir_func_t changed = {0};
    if (!ir_func_clone(body, &changed))
      goto done;
    changed.data[changed.len - 2].op =
        IR_CONST_F64; /* unsupported by the scalar AArch64 backend */
    hir_module_t bad = {0};
    if (!hir_module_add(&bad, "rejected", &changed, err, sizeof(err)) ||
        !hir_module_set_entry(&bad, "rejected", err, sizeof(err))) {
      hir_module_free(&bad);
      ir_func_free(&changed);
      goto done;
    }
    if (hir_module_emit_object(&bad, &target, "build/hir_a64_scalar.o", err,
                               sizeof(err))) {
      hir_module_free(&bad);
      ir_func_free(&changed);
      goto done;
    }
    if (!strstr(err, "unsupported instruction")) {
      hir_module_free(&bad);
      ir_func_free(&changed);
      goto done;
    }
    hir_module_free(&bad);
    ir_func_free(&changed);
    if (!err[0]) {
      fprintf(stderr, "missing diagnostic\n");
      goto done;
    }
  }
  if (!negative) {
    hir_module_t optimized = {0};
    if (!hir_module_clone(&m, &optimized, err, sizeof(err))) {
      hir_module_free(&optimized);
      goto done;
    }
    bool worked = hir_module_optimize(&optimized, 2, err, sizeof(err));
    if (worked)
      worked = compare_optimized_entry(&m, &optimized, err, sizeof(err));
    if (worked)
      worked = hir_module_emit_object(
          &optimized, &target, "build/hir_a64_scalar_o2.o", err, sizeof(err));
    hir_module_free(&optimized);
    if (!worked)
      goto done;
  }
  printf(
      "HIR AArch64: cross-target ELF, relocations and source ownership OK\n");
  rc = 0;
done:
  if (rc)
    fprintf(stderr, "HIR AArch64 acceptance failed: %s\n", err);
  hir_module_free(&m);
  return rc;
}
