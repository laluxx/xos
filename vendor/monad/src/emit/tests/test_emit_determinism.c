/// test_emit_determinism.c — deterministic native artifact contract
//// Repeated ELF emission must be byte-identical
#include "ir.h"
#include "native.h"
#include "objbuf.h"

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

static bool read_file(const char *path, unsigned char **out, size_t *out_len) {
  *out = NULL;
  *out_len = 0;
  FILE *f = fopen(path, "rb");
  if (!f)
    return false;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return false;
  }
  long end = ftell(f);
  if (end < 0 || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return false;
  }
  size_t len = (size_t)end;
  unsigned char *data = malloc(len ? len : 1u);
  if (!data || (len && fread(data, 1, len, f) != len)) {
    free(data);
    fclose(f);
    return false;
  }
  fclose(f);
  *out = data;
  *out_len = len;
  return true;
}

int main(void) {
  ir_func_t f = {0};
  char err[512] = {0};
  ir_inst_t a = inst(IR_CONST_I64);
  a.imm = 40;
  int va = ir_emit(&f, a);
  ir_inst_t b = inst(IR_CONST_I64);
  b.imm = 2;
  int vb = ir_emit(&f, b);
  ir_inst_t add = inst(IR_ADD_I64);
  add.a = va;
  add.b = vb;
  int sum = ir_emit(&f, add);
  ir_inst_t ret = inst(IR_RET);
  ret.a = sum;
  (void)ir_emit(&f, ret);
  if (va < 0 || vb < 0 || sum < 0 || !ir_verify(&f, err, sizeof(err))) {
    fprintf(stderr, "emit determinism: invalid fixture: %s\n", err);
    ir_func_free(&f);
    return 1;
  }

  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV,
  };
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req)) {
    ir_func_free(&f);
    return 1;
  }

  const char *p1 = "build/determinism-a.o";
  const char *p2 = "build/determinism-b.o";
  if (!native_emit_elf64_object_from_ir_set(&f, NULL, NULL, 0, &target,
                                             p1, "determinism", false,
                                             err, sizeof(err)) ||
      !native_emit_elf64_object_from_ir_set(&f, NULL, NULL, 0, &target,
                                             p2, "determinism", false,
                                             err, sizeof(err))) {
    fprintf(stderr, "emit determinism: object emission failed: %s\n", err);
    remove(p1);
    remove(p2);
    ir_func_free(&f);
    return 1;
  }

  unsigned char *a_bytes = NULL, *b_bytes = NULL;
  size_t a_len = 0, b_len = 0;
  bool ok = read_file(p1, &a_bytes, &a_len) && read_file(p2, &b_bytes, &b_len) &&
            a_len == b_len && memcmp(a_bytes, b_bytes, a_len) == 0;
  if (!ok)
    fprintf(stderr, "emit determinism: repeated ELF emission differs\n");
  else
    printf("emit determinism: repeated ELF objects are byte-identical (%zu bytes)\n",
           a_len);

  free(a_bytes);
  free(b_bytes);
  remove(p1);
  remove(p2);
  ir_func_free(&f);
  return ok ? 0 : 1;
}
