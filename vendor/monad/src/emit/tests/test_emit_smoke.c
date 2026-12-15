/// test_emit_smoke.c — end-to-end contract smoke test
//// Verified IR, optimization, interpretation, and machine lowering
#include "ir.h"
#include "machine.h"
#include "native.h"
#include "objbuf.h"

#include <stdio.h>
#include <string.h>

static ir_inst_t test_inst(ir_op_t op) {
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

static int fail(const char *stage, const char *detail) {
  fprintf(stderr, "emit smoke: %s failed%s%s\n", stage,
          detail && *detail ? ": " : "", detail && *detail ? detail : "");
  return 1;
}

//// Binary IR round-trip contract
static int check_binary_roundtrip(const ir_func_t *source) {
  char err[512] = {0};
  FILE *file = tmpfile();
  if (!file)
    return fail("binary tmpfile", "could not create temporary stream");
  if (!ir_dump_binary(file, source, "smoke")) {
    fclose(file);
    return fail("binary dump", "serializer rejected verified IR");
  }
  rewind(file);
  unsigned char magic[4] = {0};
  if (fread(magic, 1, sizeof(magic), file) != sizeof(magic) ||
      memcmp(magic, "MDIR", sizeof(magic)) != 0) {
    fclose(file);
    return fail("binary magic", "expected MDIR");
  }
  rewind(file);
  ir_func_t loaded = {0};
  char name[32] = {0};
  if (!ir_load_binary(file, &loaded, name, sizeof(name), err, sizeof(err))) {
    fclose(file);
    ir_func_free(&loaded);
    return fail("binary load", err);
  }
  fclose(file);
  ir_eval_result_t result = {0};
  int rc = 0;
  if (strcmp(name, "smoke") != 0 ||
      !ir_eval(&loaded, NULL, 0, 64, &result, err, sizeof(err)) ||
      !result.returned || result.result != 42)
    rc = fail("binary round-trip", err[0] ? err : "round-trip changed semantics");
  ir_eval_result_free(&result);
  ir_func_free(&loaded);
  return rc;
}

int main(void) {
  char err[512] = {0};
  ir_func_t ir = {0};
  ir_func_t optimized = {0};
  mach_func_t mach = {0};
  ir_eval_result_t result = {0};
  int rc = 1;

  ir_inst_t c40 = test_inst(IR_CONST_I64);
  c40.imm = 40;
  int v40 = ir_emit(&ir, c40);
  ir_inst_t c2 = test_inst(IR_CONST_I64);
  c2.imm = 2;
  int v2 = ir_emit(&ir, c2);
  if (v40 < 0 || v2 < 0)
    goto oom;

  ir_inst_t add = test_inst(IR_ADD_I64);
  add.a = v40;
  add.b = v2;
  int sum = ir_emit(&ir, add);
  if (sum < 0)
    goto oom;

  ir_inst_t ret = test_inst(IR_RET);
  ret.a = sum;
  if (ir_emit(&ir, ret) < -1)
    goto oom;

  if (!ir_verify(&ir, err, sizeof(err))) {
    rc = fail("verify(source)", err);
    goto done;
  }
  if (!ir_eval(&ir, NULL, 0, 64, &result, err, sizeof(err))) {
    rc = fail("eval(source)", err);
    goto done;
  }
  if (!result.returned || result.result != 42) {
    rc = fail("eval(source)", "expected return value 42");
    goto done;
  }
  ir_eval_result_free(&result);
  memset(&result, 0, sizeof(result));

  if (!ir_func_clone(&ir, &optimized))
    goto oom;
  ir_set_verify_each_pass(true);
  if (!ir_optimize(&optimized, 2)) {
    rc = fail("optimize(O2)", "optimizer rejected the fixture");
    goto done;
  }
  if (!ir_verify(&optimized, err, sizeof(err))) {
    rc = fail("verify(optimized)", err);
    goto done;
  }
  if (!ir_eval(&optimized, NULL, 0, 64, &result, err, sizeof(err))) {
    rc = fail("eval(optimized)", err);
    goto done;
  }
  if (!result.returned || result.result != 42) {
    rc = fail("eval(optimized)", "optimization changed observable result");
    goto done;
  }
  ir_eval_result_free(&result);
  memset(&result, 0, sizeof(result));

  if (check_binary_roundtrip(&optimized) != 0)
    goto done;

  if (!mach_lower_ir(&optimized, &mach, 0, err, sizeof(err))) {
    rc = fail("machine lowering", err);
    goto done;
  }
  if (!mach_verify(&mach, 0, err, sizeof(err))) {
    rc = fail("machine verify", err);
    goto done;
  }

  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV,
  };
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req) ||
      target.target != NATIVE_TARGET_X86_64 ||
      !(target.caps & NATIVE_CAP_ELF_OBJECT)) {
    rc = fail("target contract", "x86-64 SysV/ELF capability mismatch");
    goto done;
  }

  const char *object_path = "build/test_emit_smoke.o";
  if (!native_emit_elf64_object_from_ir_set(&optimized, NULL, NULL, 0,
                                             &target, object_path, "smoke",
                                             false, err, sizeof(err))) {
    rc = fail("ELF object emission", err);
    goto done;
  }
  FILE *object = fopen(object_path, "rb");
  unsigned char elf_magic[4] = {0};
  if (!object || fread(elf_magic, 1, sizeof(elf_magic), object) != sizeof(elf_magic) ||
      memcmp(elf_magic, "\x7f" "ELF", sizeof(elf_magic)) != 0) {
    if (object) fclose(object);
    remove(object_path);
    rc = fail("ELF object contract", "missing ELF magic");
    goto done;
  }
  fclose(object);
  remove(object_path);

  puts("emit smoke: verified IR -> O2 -> eval(42) -> MDIR round-trip -> verified machine IR -> ELF");
  rc = 0;
  goto done;

oom:
  rc = fail("fixture construction", "out of memory");

done:
  ir_eval_result_free(&result);
  mach_func_free(&mach);
  ir_func_free(&optimized);
  ir_func_free(&ir);
  return rc;
}
