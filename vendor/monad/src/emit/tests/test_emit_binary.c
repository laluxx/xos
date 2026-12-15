/// test_emit_binary.c — canonical MDIR hostile-input and determinism tests
//// Binary fixture and byte helpers
#include "ir.h"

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

static bool fixture(ir_func_t *f) {
  ir_inst_t a = inst(IR_CONST_I64);
  a.imm = 21;
  int va = ir_emit(f, a);
  ir_inst_t b = inst(IR_CONST_I64);
  b.imm = 2;
  int vb = ir_emit(f, b);
  ir_inst_t mul = inst(IR_MUL_I64);
  mul.a = va;
  mul.b = vb;
  int product = ir_emit(f, mul);
  ir_inst_t ret = inst(IR_RET);
  ret.a = product;
  (void)ir_emit(f, ret);
  return va >= 0 && vb >= 0 && product >= 0;
}

static bool dump_bytes(const ir_func_t *f, unsigned char **out, size_t *out_len) {
  *out = NULL;
  *out_len = 0;
  FILE *file = tmpfile();
  if (!file || !ir_dump_binary(file, f, "binary-contract")) {
    if (file)
      fclose(file);
    return false;
  }
  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    return false;
  }
  long end = ftell(file);
  if (end < 0 || fseek(file, 0, SEEK_SET) != 0) {
    fclose(file);
    return false;
  }
  size_t len = (size_t)end;
  unsigned char *bytes = malloc(len ? len : 1u);
  if (!bytes || (len && fread(bytes, 1, len, file) != len)) {
    free(bytes);
    fclose(file);
    return false;
  }
  fclose(file);
  *out = bytes;
  *out_len = len;
  return true;
}

static bool load_bytes(const unsigned char *bytes, size_t len) {
  FILE *file = tmpfile();
  if (!file)
    return false;
  if (len && fwrite(bytes, 1, len, file) != len) {
    fclose(file);
    return false;
  }
  rewind(file);
  ir_func_t loaded = {0};
  char err[256] = {0};
  bool ok = ir_load_binary(file, &loaded, NULL, 0, err, sizeof(err));
  ir_func_free(&loaded);
  fclose(file);
  return ok;
}

//// Canonical stream and truncation rejection
int main(void) {
  ir_func_t f = {0};
  unsigned char *a = NULL, *b = NULL;
  size_t a_len = 0, b_len = 0;
  if (!fixture(&f) || !dump_bytes(&f, &a, &a_len) ||
      !dump_bytes(&f, &b, &b_len)) {
    fprintf(stderr, "emit binary: fixture/dump failed\n");
    goto fail;
  }
  if (a_len != b_len || memcmp(a, b, a_len) != 0) {
    fprintf(stderr, "emit binary: serialization is not deterministic\n");
    goto fail;
  }
  if (!load_bytes(a, a_len)) {
    fprintf(stderr, "emit binary: canonical stream did not load\n");
    goto fail;
  }

  for (size_t cut = 0; cut < a_len; ++cut) {
    if (load_bytes(a, cut)) {
      fprintf(stderr, "emit binary: truncated stream accepted at %zu/%zu\n",
              cut, a_len);
      goto fail;
    }
  }

  unsigned char *extra = malloc(a_len + 1u);
  if (!extra)
    goto fail;
  memcpy(extra, a, a_len);
  extra[a_len] = 0xa5;
  if (load_bytes(extra, a_len + 1u)) {
    free(extra);
    fprintf(stderr, "emit binary: trailing data was accepted\n");
    goto fail;
  }
  free(extra);

  for (size_t i = 0; i < 4 && i < a_len; ++i) {
    unsigned char saved = a[i];
    a[i] ^= 0x5a;
    if (load_bytes(a, a_len)) {
      fprintf(stderr, "emit binary: corrupted magic byte %zu was accepted\n", i);
      a[i] = saved;
      goto fail;
    }
    a[i] = saved;
  }

  printf("emit binary: deterministic MDIR + %zu truncation rejection cases passed\n",
         a_len);
  free(a);
  free(b);
  ir_func_free(&f);
  return 0;

fail:
  free(a);
  free(b);
  ir_func_free(&f);
  return 1;
}
