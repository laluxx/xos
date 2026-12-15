/// test_emit_hir_a64_phi.c — AArch64 PHI joins and C/Monad shared HIR
//// High-level source construction and native object acceptance
#include "hir_c_frontend.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NEED(x)                                                                \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "cycle 08 at %d: %s (%s)\n", __LINE__, #x, err);         \
      goto done;                                                               \
    }                                                                          \
  } while (0)

/* C source represented by the typed frontend AST:
 * long long c_pick(long long x, long long y) {
 *   return x < y ? x + y : x - y;
 * }
 */
static bool build_c(hir_func_t *out, char *err, size_t cap) {
  const char *params[] = {"x", "y"};
  const hir_c_ast_node_t expr[] = {
      {.kind = HIR_C_AST_PARAMETER, .type = HIR_C_LLONG, .integer = 0},
      {.kind = HIR_C_AST_PARAMETER, .type = HIR_C_LLONG, .integer = 1},
      {.kind = HIR_C_AST_LT, .type = HIR_C_INT, .left = 0, .right = 1},
      {.kind = HIR_C_AST_ADD, .type = HIR_C_LLONG, .left = 0, .right = 1},
      {.kind = HIR_C_AST_SUB, .type = HIR_C_LLONG, .left = 0, .right = 1},
      {.kind = HIR_C_AST_CONDITIONAL,
       .type = HIR_C_LLONG,
       .left = 2,
       .right = 3,
       .third = 4}};
  const hir_c_function_t input = {.name = "c_pick",
                                  .target = {HIR_C_LP64, true},
                                  .parameters = params,
                                  .parameter_count = 2,
                                  .nodes = expr,
                                  .node_count = sizeof(expr) / sizeof(expr[0]),
                                  .root = 5};
  return hir_c_lower_i64(&input, out, err, cap);
}

/* Monad: same HIR semantic guards, including a joined tagged value.
 * match (Some (x-y)) with Some payload -> payload | None -> 0
 * The nested guard deliberately emits multiple PHI pairs. */
static bool build_monad(hir_func_t *out, char *err, size_t cap) {
  hir_sem_tree_t tree = {0};
  bool ok = false;
  if (!hir_sem_init(&tree, "monad_pick") ||
      !hir_sem_param(&tree, "x", HIR_SEM_I64) ||
      !hir_sem_param(&tree, "y", HIR_SEM_I64))
    goto done;
  int x = hir_sem_reference(&tree, "x", HIR_SEM_I64);
  int y = hir_sem_reference(&tree, "y", HIR_SEM_I64);
  int minus = hir_sem_binary(&tree, HIR_SEM_SUB, x, y);
  int some = hir_sem_some(&tree, minus);
  int zero = hir_sem_literal(&tree, 0);
  int var = hir_sem_reference(&tree, "payload", HIR_SEM_I64);
  int match = hir_sem_match_option(&tree, some, "payload", var, zero);
  int cmp = hir_sem_binary(&tree, HIR_SEM_LT, x, y);
  int plus = hir_sem_binary(&tree, HIR_SEM_ADD, x, y);
  int guard = hir_sem_guard(&tree, cmp, plus, match);
  if (x < 0 || y < 0 || minus < 0 || some < 0 || zero < 0 || var < 0 ||
      match < 0 || cmp < 0 || plus < 0 || guard < 0 ||
      !hir_sem_set_root(&tree, guard))
    goto done;
  ok = hir_sem_lower(&tree, out, err, cap);
done:
  hir_sem_free(&tree);
  return ok;
}

/// Trap-bearing guarded region
//// Non-taken division must not execute, even with a zero denominator
static bool build_div(hir_func_t *out, char *err, size_t cap) {
  hir_sem_tree_t tree = {0};
  bool ok = false;
  if (!hir_sem_init(&tree, "safe_quotient") ||
      !hir_sem_param(&tree, "x", HIR_SEM_I64))
    goto done;
  int x = hir_sem_reference(&tree, "x", HIR_SEM_I64);
  int zero = hir_sem_literal(&tree, 0);
  int condition = hir_sem_binary(&tree, HIR_SEM_EQ, x, zero);
  int hundred = hir_sem_literal(&tree, 100);
  int quotient = hir_sem_binary(&tree, HIR_SEM_DIV, hundred, x);
  int fallback = hir_sem_literal(&tree, 17);
  int guard = hir_sem_guard(&tree, condition, fallback, quotient);
  if (x < 0 || zero < 0 || condition < 0 || hundred < 0 || quotient < 0 ||
      fallback < 0 || guard < 0 || !hir_sem_set_root(&tree, guard))
    goto done;
  ok = hir_sem_lower(&tree, out, err, cap);
done:
  hir_sem_free(&tree);
  return ok;
}

/// Loop-carried PHIs
//// Three parallel incoming values, including a two-register swap
static ir_inst_t inst(ir_op_t op) {
  ir_inst_t value = {0};
  value.op = op;
  value.dst = value.a = value.b = value.c = value.d = value.e = value.f = -1;
  return value;
}
static bool emit_nonvalue(ir_func_t *f, ir_inst_t in) {
  size_t len = f->len;
  (void)ir_emit(f, in);
  return f->len == len + 1;
}
static bool build_divmod(ir_func_t *out, ir_op_t operation, char *err,
                         size_t cap) {
  out->param_count = 2;
  out->param_types = calloc(2, sizeof(*out->param_types));
  if (!out->param_types)
    return false;
  ir_inst_t in = inst(IR_LOAD_LOCAL);
  in.imm = 0;
  int lhs = ir_emit(out, in);
  in.imm = 1;
  int rhs = ir_emit(out, in);
  in = inst(operation);
  in.a = lhs;
  in.b = rhs;
  int result = ir_emit(out, in);
  in = inst(IR_RET);
  in.a = result;
  if (lhs < 0 || rhs < 0 || result < 0 || !emit_nonvalue(out, in))
    return false;
  return ir_verify(out, err, cap);
}
static int emit_phi(ir_func_t *f, int64_t entry, int entry_value, int64_t back,
                    int back_value) {
  ir_inst_t i = inst(IR_PHI);
  i.phi_incoming = calloc(2, sizeof(*i.phi_incoming));
  if (!i.phi_incoming)
    return -1;
  i.phi_incoming_len = 2;
  i.phi_incoming[0] = (ir_phi_incoming_t){entry, entry_value};
  i.phi_incoming[1] = (ir_phi_incoming_t){back, back_value};
  int ret = ir_emit(f, i);
  if (ret < 0)
    free(i.phi_incoming);
  return ret;
}
static bool swap_loop(ir_func_t *f, char *err, size_t cap) {
  /* Build a bounded loop: [a,b] <- [b,a] for n iterations.
   * The PHI backedge sources refer to each other's destination; constructing
   * this valid SSA cycle exercises genuine parallel-copy semantics. */
  f->param_count = 3;
  f->param_types = calloc(3, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  ir_inst_t in = inst(IR_LOAD_LOCAL);
  in.imm = 0;
  int x = ir_emit(f, in);
  in.imm = 1;
  int y = ir_emit(f, in);
  in.imm = 2;
  int n = ir_emit(f, in);
  if (x < 0 || y < 0 || n < 0)
    return false;
  in = inst(IR_BR);
  in.imm = 1;
  if (!emit_nonvalue(f, in))
    return false;
  in = inst(IR_LABEL);
  in.imm = 1;
  if (!emit_nonvalue(f, in))
    return false;
  /* The next four IDs are reserved by the SSA builder in order. */
  int pa = f->next_value, pb = pa + 1, pn = pa + 2;
  int decrement = pn + 3; /* placeholder, fixed after backedge emission */
  if (emit_phi(f, -1, x, 2, pb) != pa || emit_phi(f, -1, y, 2, pa) != pb ||
      emit_phi(f, -1, n, 2, decrement) != pn)
    return false;
  in = inst(IR_CONST_I64);
  in.imm = 0;
  int zero = ir_emit(f, in);
  in = inst(IR_CMP_I64);
  in.a = pn;
  in.b = zero;
  in.cmp = IR_CMP_LE;
  int done = ir_emit(f, in);
  in = inst(IR_BR_IF);
  in.a = done;
  in.imm = 3;
  if (!emit_nonvalue(f, in))
    return false;
  in = inst(IR_LABEL);
  in.imm = 2;
  if (!emit_nonvalue(f, in))
    return false;
  in = inst(IR_CONST_I64);
  in.imm = 1;
  int one = ir_emit(f, in);
  in = inst(IR_SUB_I64);
  in.a = pn;
  in.b = one;
  int actual_dec = ir_emit(f, in);
  /* The backedge value was reserved before zero, cmp and one. Patch its ID
   * once the proper SSA identity has been allocated. */
  for (size_t j = 0; j < f->len; j++)
    if (f->data[j].op == IR_PHI && f->data[j].dst == pn)
      f->data[j].phi_incoming[1].value = actual_dec;
  in = inst(IR_BR);
  in.imm = 1;
  if (!emit_nonvalue(f, in))
    return false;
  in = inst(IR_LABEL);
  in.imm = 3;
  if (!emit_nonvalue(f, in))
    return false;
  in = inst(IR_SUB_I64);
  in.a = pa;
  in.b = pb;
  int diff = ir_emit(f, in);
  in = inst(IR_RET);
  in.a = diff;
  if (!emit_nonvalue(f, in))
    return false;
  return ir_verify(f, err, cap);
}

/* Target-independent scalar ABI metadata, with actual C conversion rules.
 * LLP64 does not silently inherit the host's 64-bit long. */
static bool c_layout_contract(void) {
  hir_c_target_t lp = {HIR_C_LP64, true}, win = {HIR_C_LLP64, true};
  hir_c_target_t invalid = {(hir_c_data_model_t)-1, true};
  hir_c_layout_t layout;
  hir_c_scalar_t out;
  return !hir_c_scalar_layout(invalid, HIR_C_LONG, &layout) &&
         hir_c_scalar_layout(lp, HIR_C_LONG, &layout) && layout.bits == 64 &&
         hir_c_scalar_layout(win, HIR_C_LONG, &layout) && layout.bits == 32 &&
         hir_c_scalar_layout(win, HIR_C_POINTER, &layout) &&
         layout.bits == 64 && hir_c_scalar_layout(win, HIR_C_CHAR, &layout) &&
         layout.signed_integer &&
         hir_c_usual_arithmetic(lp, HIR_C_LONG, HIR_C_UINT, &out) &&
         out == HIR_C_LONG &&
         hir_c_usual_arithmetic(win, HIR_C_LONG, HIR_C_UINT, &out) &&
         out == HIR_C_ULONG &&
         hir_c_usual_arithmetic(win, HIR_C_LLONG, HIR_C_ULONG, &out) &&
         out == HIR_C_LLONG &&
         hir_c_usual_arithmetic(lp, HIR_C_LLONG, HIR_C_ULONG, &out) &&
         out == HIR_C_ULLONG && hir_c_integer_promote(lp, HIR_C_UCHAR, &out) &&
         out == HIR_C_INT;
}
/// C frontend failure atomicity
//// Unrepresentable types and cyclic children cannot enter shared HIR
static bool c_negative_contract(void) {
  char err[256] = {0};
  hir_func_t destination = {0};
  const char *parameters[] = {"x"};
  const hir_c_ast_node_t good[] = {
      {.kind = HIR_C_AST_PARAMETER, .type = HIR_C_LLONG, .integer = 0}};
  const hir_c_function_t valid = {.name = "identity",
                                  .target = {HIR_C_LP64, true},
                                  .parameters = parameters,
                                  .parameter_count = 1,
                                  .nodes = good,
                                  .node_count = 1,
                                  .root = 0};
  if (!hir_c_lower_i64(&valid, &destination, err, sizeof(err)))
    return false;
  size_t previous = destination.len;
  if (hir_c_lower_i64(&valid, &destination, err, sizeof(err)) ||
      destination.len != previous)
    goto fail;
  ir_func_free(&destination);
  const hir_c_ast_node_t unsigned_input[] = {
      {.kind = HIR_C_AST_PARAMETER, .type = HIR_C_ULLONG, .integer = 0}};
  hir_c_function_t invalid = valid;
  invalid.nodes = unsigned_input;
  if (hir_c_lower_i64(&invalid, &destination, err, sizeof(err)) ||
      destination.data || destination.len)
    goto fail;
  const hir_c_ast_node_t cycle[] = {
      {.kind = HIR_C_AST_ADD, .type = HIR_C_LLONG, .left = 0, .right = 0}};
  invalid.nodes = cycle;
  if (hir_c_lower_i64(&invalid, &destination, err, sizeof(err)) ||
      destination.data || destination.len)
    goto fail;
  const hir_c_ast_node_t truncated[] = {
      {.kind = HIR_C_AST_PARAMETER, .type = HIR_C_LLONG, .integer = 1}};
  invalid.nodes = truncated;
  if (hir_c_lower_i64(&invalid, &destination, err, sizeof(err)) ||
      destination.data || destination.len)
    goto fail;
  return true;
fail:
  ir_func_free(&destination);
  return false;
}

int main(void) {
  hir_func_t c = {0}, monad = {0}, loop = {0}, division = {0};
  hir_func_t quotient = {0}, remainder = {0};
  hir_module_t module = {0};
  hir_module_t o2 = {0};
  unsigned char before[32], after[32];
  char err[512] = {0};
  int status = 1;
  NEED(c_layout_contract() && c_negative_contract());
  NEED(build_c(&c, err, sizeof(err)) && build_monad(&monad, err, sizeof(err)) &&
       swap_loop(&loop, err, sizeof(err)) &&
       build_div(&division, err, sizeof(err)) &&
       build_divmod(&quotient, IR_DIV_I64, err, sizeof(err)) &&
       build_divmod(&remainder, IR_MOD_I64, err, sizeof(err)));
  NEED(ir_verify(&c, err, sizeof(err)) && ir_verify(&monad, err, sizeof(err)) &&
       ir_verify(&loop, err, sizeof(err)) &&
       ir_verify(&division, err, sizeof(err)) &&
       ir_verify(&quotient, err, sizeof(err)) &&
       ir_verify(&remainder, err, sizeof(err)));
  NEED(hir_module_add(&module, "c_pick", &c, err, sizeof(err)) &&
       hir_module_add(&module, "monad_pick", &monad, err, sizeof(err)) &&
       hir_module_add(&module, "swap_iter", &loop, err, sizeof(err)) &&
       hir_module_add(&module, "safe_quotient", &division, err, sizeof(err)) &&
       hir_module_add(&module, "div_pair", &quotient, err, sizeof(err)) &&
       hir_module_add(&module, "mod_pair", &remainder, err, sizeof(err)) &&
       hir_module_set_entry(&module, "c_pick", err, sizeof(err)));
  NEED(hir_module_digest(&module, before, err, sizeof(err)));
  native_target_request_t req = {.host_triple = "aarch64-unknown-linux-gnu",
                                 .native_backend = NATIVE_BACKEND_AARCH64,
                                 .native_abi = NATIVE_ABI_AAPCS};
  native_target_info_t target = {0};
  NEED(native_target_info_init(&target, &req));
  NEED(hir_module_emit_object(&module, &target, "build/hir_a64_phi.o", err,
                              sizeof(err)));
  NEED(hir_module_digest(&module, after, err, sizeof(err)) &&
       !memcmp(before, after, 32));
  NEED(hir_module_clone(&module, &o2, err, sizeof(err)) &&
       hir_module_optimize(&o2, 2, err, sizeof(err)));
  NEED(hir_module_emit_object(&o2, &target, "build/hir_a64_phi_o2.o", err,
                              sizeof(err)));
  /* Same C AST and Monad guarded tree through the x86-64 implementation. */
  req = (native_target_request_t){.host_triple = "x86_64-unknown-linux-gnu",
                                  .native_backend = NATIVE_BACKEND_X86_64,
                                  .native_abi = NATIVE_ABI_SYSV};
  NEED(native_target_info_init(&target, &req));
  NEED(hir_module_emit_object(&module, &target, "build/hir_c_monad_shared.o",
                              err, sizeof(err)));
  NEED(hir_module_emit_object(&o2, &target, "build/hir_c_monad_shared_o2.o",
                              err, sizeof(err)));
  puts("Cycle 08: C AST and Monad pattern HIR share verified O0/O2 native "
       "backends");
  status = 0;
done:
  ir_func_free(&c);
  ir_func_free(&monad);
  ir_func_free(&loop);
  ir_func_free(&division);
  ir_func_free(&quotient);
  ir_func_free(&remainder);
  hir_module_free(&module);
  hir_module_free(&o2);
  return status;
}
