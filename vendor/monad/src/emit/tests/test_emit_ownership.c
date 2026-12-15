/// test_emit_ownership.c — immutable, repeatable x86-64 machine encoding
//// Encoder boundary must not rewrite caller-owned machine IR
#include "ir.h"
#include "machine.h"
#include "native.h"
#include "objbuf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ir_inst_t make_inst(ir_op_t op) {
  ir_inst_t in = {0};
  in.op = op;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}

int main(void) {
  ir_func_t ir = {0};
  mach_func_t mach = {0};
  obj_buf_t first = {0}, second = {0};
  mach_inst_t *snapshot = NULL;
  char err[512] = {0};
  bool ok = false;

  /* x+x is an actual ISLE machine rewrite, not an inert encoding fixture. */
  ir_inst_t c = make_inst(IR_CONST_I64);
  c.imm = 21;
  int input = ir_emit(&ir, c);
  ir_inst_t twice = make_inst(IR_ADD_I64);
  twice.a = input;
  twice.b = input;
  int sum = ir_emit(&ir, twice);
  ir_inst_t ret = make_inst(IR_RET);
  ret.a = sum;
  if (input < 0 || sum < 0 || ir_emit(&ir, ret) < -1 ||
      !ir_verify(&ir, err, sizeof(err)) ||
      !mach_lower_ir(&ir, &mach, 0, err, sizeof(err)))
    goto done;

  bool has_rewrite = false;
  for (size_t i = 0; i < mach.inst_len; ++i)
    if (mach.insts[i].opcode == MACH_ADD &&
        mach.insts[i].src0.kind == MACH_OPERAND_VREG &&
        mach.insts[i].src1.kind == MACH_OPERAND_VREG &&
        mach.insts[i].src0.as.reg == mach.insts[i].src1.as.reg)
      has_rewrite = true;
  if (!has_rewrite || !mach.inst_len)
    goto done;

  snapshot = malloc(mach.inst_len * sizeof(*snapshot));
  if (!snapshot)
    goto done;
  memcpy(snapshot, mach.insts, mach.inst_len * sizeof(*snapshot));
  const native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV};
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req))
    goto done;

  for (size_t iteration = 0; iteration != 2; ++iteration) {
    obj_buf_t *dest = iteration ? &second : &first;
    x64_obj_symbol_def_t defs[4] = {0};
    x64_obj_reloc_t relocs[4] = {0};
    size_t ndefs = 0, nrelocs = 0;
    if (!x64_mach_append_function(dest, defs, &ndefs, relocs, &nrelocs,
                                  &mach, &target, "ownership_fixture", false,
                                  err, sizeof(err)) ||
        ndefs != 1 || nrelocs != 0 || !dest->len ||
        memcmp(snapshot, mach.insts,
               mach.inst_len * sizeof(*snapshot)) != 0)
      goto done;
  }
  ok = first.len == second.len &&
       memcmp(first.data, second.data, first.len) == 0;
done:
  if (!ok)
    fprintf(stderr, "emit ownership: %s\n",
            err[0] ? err : "encoding mutated caller IR or was nondeterministic");
  else
    puts("emit ownership: machine input immutable across two identical encodes");
  free(snapshot);
  obj_free(&first);
  obj_free(&second);
  mach_func_free(&mach);
  ir_func_free(&ir);
  return ok ? 0 : 1;
}
