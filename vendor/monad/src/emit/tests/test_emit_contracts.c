/// test_emit_contracts.c — verifier, effect, symbol, and binary trust contracts
//// Shared fixtures
#include "emit_internal.h"
#include "ir_internal.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ir_inst_t inst(ir_op_t op) {
  ir_inst_t in = {0};
  in.op = op;
  in.dst = -1;
  in.a = -1;
  in.b = -1;
  in.c = -1;
  in.d = -1;
  in.e = -1;
  in.f = -1;
  return in;
}

static int fail(const char *what, const char *detail) {
  fprintf(stderr, "emit contracts: %s failed%s%s\n", what,
          detail && detail[0] ? ": " : "", detail && detail[0] ? detail : "");
  return 1;
}

//// Symbol vocabulary regression
static int test_symbol_prefixes(void) {
  if (!native_sym_has_prefix("mdfn_worker", NATIVE_SYM_FN_PREFIX) ||
      native_sym_has_prefix("mdf_worker", NATIVE_SYM_FN_PREFIX) ||
      !native_sym_has_prefix(
          monad_runtime_helper_symbol(MONAD_RUNTIME_PRINT_I64_RAW),
          MONAD_RUNTIME_SYMBOL_PREFIX) ||
      native_sym_has_prefix("rt", MONAD_RUNTIME_SYMBOL_PREFIX) ||
      !native_sym_has_prefix("abcdef-tail", "abcdef") ||
      native_sym_has_prefix("abcdeX-tail", "abcdef"))
    return fail("symbol prefix", "prefix length must be the string length");
  return 0;
}

//// Runtime ABI and effect-catalog invariants
static int test_effect_catalog(void) {
  char err[256] = {0};
  if (!monad_runtime_abi_verify(err, sizeof(err)))
    return fail("runtime ABI", err);
  if (!ir_pass_catalog_verify(err, sizeof(err)))
    return fail("optimizer pass catalog", err);

  for (int raw = MONAD_RUNTIME_UNKNOWN + 1; raw < MONAD_RUNTIME_COUNT; ++raw) {
    monad_runtime_helper_t helper = (monad_runtime_helper_t)raw;
    const char *symbol = monad_runtime_helper_symbol(helper);
    if (!symbol || monad_runtime_helper_lookup(symbol) != helper)
      return fail("runtime ABI round-trip", symbol ? symbol : "null symbol");
    unsigned effects = monad_runtime_helper_effects(helper);
    if ((effects & IR_EFFECT_CALL) == 0)
      return fail("runtime ABI effects", symbol);
  }

  ir_inst_t known = inst(IR_CALL);
  known.symbol = monad_runtime_helper_symbol(MONAD_RUNTIME_FMOD_F64);
  unsigned k = ir_call_effect_summary(&known);
  if (k != (IR_EFFECT_CALL | IR_EFFECT_FENV))
    return fail("known effect", "fmod runtime summary drifted");

  if ((monad_runtime_helper_effects(MONAD_RUNTIME_TBUF_INDEX_READ_RAW) &
       (IR_EFFECT_READ_MEMORY | IR_EFFECT_MAY_TRAP)) !=
      (IR_EFFECT_READ_MEMORY | IR_EFFECT_MAY_TRAP))
    return fail("typed-buffer read effects",
                "index-read helper must remain a trapping read");
  if ((monad_runtime_helper_effects(MONAD_RUNTIME_MALLOC) &
       IR_EFFECT_ALLOCATION) == 0)
    return fail("allocator effects", "runtime allocator lost ALLOCATION");

  ir_inst_t unknown = inst(IR_CALL);
  unknown.symbol = "foreign_unknown";
  unsigned u = ir_call_effect_summary(&unknown);
  if ((u & (IR_EFFECT_CALL | IR_EFFECT_FFI | IR_EFFECT_UNKNOWN_SIDE_EFFECT)) !=
      (IR_EFFECT_CALL | IR_EFFECT_FFI | IR_EFFECT_UNKNOWN_SIDE_EFFECT))
    return fail("unknown effect", "unknown calls must remain conservative");
  return 0;
}

//// Binary import erases ephemeral optimization authority
static int test_binary_trust_boundary(void) {
  char err[512] = {0};
  ir_func_t source = {0};
  ir_func_t loaded = {0};
  FILE *file = NULL;
  int rc = 1;

  ir_inst_t a = inst(IR_CONST_I64);
  a.imm = 7;
  int va = ir_emit(&source, a);
  ir_inst_t b = inst(IR_CONST_I64);
  b.imm = 3;
  int vb = ir_emit(&source, b);
  ir_inst_t add = inst(IR_ADD_I64);
  add.a = va;
  add.b = vb;
  int vsum = ir_emit(&source, add);
  if (va < 0 || vb < 0 || vsum < 0)
    goto oom;

  source.data[2].flags |= IR_INST_F_NARROW32 | IR_INST_F_NO_OVERFLOW;
  source.data[2].range = (ir_range_t){.has_min = true,
                                      .has_max = true,
                                      .min = 0,
                                      .max = INT32_MAX};

  ir_inst_t call = inst(IR_CALL);
  call.a = vsum;
  call.imm = 1;
  call.symbol = "mdfn_worker";
  int vcall = ir_emit(&source, call);
  if (vcall < 0)
    goto oom;
  source.data[3].flags |= IR_INST_F_EFFECTS_KNOWN;
  source.data[3].effects = IR_EFFECT_CALL; /* deliberately stronger claim */

  ir_inst_t ret = inst(IR_RET);
  ret.a = vsum;
  if (ir_emit(&source, ret) < -1)
    goto oom;

  if (!ir_verify(&source, err, sizeof(err))) {
    rc = fail("trusted source verify", err);
    goto done;
  }

  file = tmpfile();
  if (!file) {
    rc = fail("binary trust tmpfile", "could not create temporary file");
    goto done;
  }
  if (!ir_dump_binary(file, &source, "trust-boundary")) {
    rc = fail("binary trust dump", "writer rejected fixture");
    goto done;
  }
  rewind(file);
  if (!ir_load_binary(file, &loaded, NULL, 0, err, sizeof(err))) {
    rc = fail("binary trust load", err);
    goto done;
  }
  if (loaded.len != source.len) {
    rc = fail("binary trust length", "instruction count changed");
    goto done;
  }
  if (loaded.data[2].flags &
      (IR_INST_F_NARROW32 | IR_INST_F_NO_OVERFLOW)) {
    rc = fail("binary trust flags", "derived arithmetic proof escaped byte boundary");
    goto done;
  }
  if (loaded.data[2].range.has_min || loaded.data[2].range.has_max) {
    rc = fail("binary trust range", "derived range escaped byte boundary");
    goto done;
  }
  if (loaded.data[3].flags & IR_INST_F_EFFECTS_KNOWN) {
    rc = fail("binary trust call", "interprocedural effect proof escaped byte boundary");
    goto done;
  }
  if (loaded.data[3].effects != ir_inst_effects(&loaded.data[3])) {
    rc = fail("binary trust effects", "call baseline effects were not reconstructed");
    goto done;
  }
  if (!loaded.data[0].range.has_min || !loaded.data[0].range.has_max ||
      loaded.data[0].range.min != 7 || loaded.data[0].range.max != 7) {
    rc = fail("binary trust canonical facts",
              "constant facts must be reconstructed after verification");
    goto done;
  }
  rc = 0;
  goto done;

oom:
  rc = fail("binary trust fixture", "out of memory");
done:
  if (file)
    fclose(file);
  ir_func_free(&loaded);
  ir_func_free(&source);
  return rc;
}

//// Structural verifier rejection contracts
static int test_verifier_rejections(void) {
  char err[512] = {0};
  ir_func_t f = {0};

  ir_inst_t c1 = inst(IR_CONST_I64);
  c1.imm = 1;
  int v1 = ir_emit(&f, c1);
  ir_inst_t c2 = inst(IR_CONST_I64);
  c2.imm = 2;
  int v2 = ir_emit(&f, c2);
  if (v1 < 0 || v2 < 0) {
    ir_func_free(&f);
    return fail("verifier fixture", "out of memory");
  }
  f.data[1].dst = v1; /* duplicate SSA definition */
  if (ir_verify(&f, err, sizeof(err))) {
    ir_func_free(&f);
    return fail("duplicate SSA rejection", "verifier accepted duplicate definition");
  }
  ir_func_free(&f);

  memset(&f, 0, sizeof(f));
  ir_inst_t cond = inst(IR_CONST_I64);
  cond.imm = 1;
  int vc = ir_emit(&f, cond);
  ir_inst_t br = inst(IR_BR_IF);
  br.a = vc;
  br.imm = 9999;
  (void)ir_emit(&f, br);
  ir_inst_t ret = inst(IR_RET);
  ret.a = vc;
  (void)ir_emit(&f, ret);
  if (ir_verify(&f, err, sizeof(err))) {
    ir_func_free(&f);
    return fail("branch target rejection", "verifier accepted missing label");
  }
  ir_func_free(&f);

  memset(&f, 0, sizeof(f));
  ir_inst_t c = inst(IR_CONST_I64);
  c.imm = 9;
  int v = ir_emit(&f, c);
  f.data[0].effects = IR_EFFECT_WRITE_MEMORY;
  ret = inst(IR_RET);
  ret.a = v;
  (void)ir_emit(&f, ret);
  if (ir_verify(&f, err, sizeof(err))) {
    ir_func_free(&f);
    return fail("effect rejection", "verifier accepted forged opcode effects");
  }
  ir_func_free(&f);
  return 0;
}

int main(void) {
  if (test_symbol_prefixes() || test_effect_catalog() ||
      test_binary_trust_boundary() || test_verifier_rejections())
    return 1;
  puts("emit contracts: symbol/effect/import/verifier contracts passed");
  return 0;
}
