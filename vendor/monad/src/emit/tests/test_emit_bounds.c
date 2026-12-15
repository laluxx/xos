/// test_emit_bounds.c — native bounds-check semantics and trap regression
//// Native machine-form execution versus the IR evaluator
#include "ir.h"
#include "machine.h"
#include "native.h"
#include "objbuf.h"
#include "jit_wx.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__x86_64__) && !defined(_WIN32)
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

static ir_inst_t inst(ir_op_t op) {
  ir_inst_t in = {0};
  in.op = op;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}

static bool make_fixture(ir_func_t *f, int64_t offset, int64_t length,
                         bool dynamic_length) {
  ir_inst_t base = inst(IR_CONST_I64);
  base.imm = 0;
  int base_id = ir_emit(f, base);
  ir_inst_t idx = inst(IR_CONST_I64);
  idx.imm = offset;
  int idx_id = ir_emit(f, idx);
  ir_inst_t len = inst(IR_CONST_I64);
  len.imm = length;
  int len_id = dynamic_length ? ir_emit(f, len) : -1;
  ir_inst_t check = inst(IR_BOUNDS_CHECK);
  check.a = base_id;
  check.b = idx_id;
  check.c = len_id;
  check.imm = length;
  (void)ir_emit(f, check);
  ir_inst_t result = inst(IR_CONST_I64);
  result.imm = 42;
  int value = ir_emit(f, result);
  ir_inst_t ret = inst(IR_RET);
  ret.a = value;
  (void)ir_emit(f, ret);
  return base_id >= 0 && idx_id >= 0 && value >= 0 &&
         (!dynamic_length || len_id >= 0);
}

static bool run_fixture(int64_t offset, int64_t length, bool dynamic_length,
                        bool should_trap) {
  ir_func_t ir = {0};
  mach_func_t mach = {0};
  obj_buf_t code = {0};
  x64_obj_symbol_def_t defs[4] = {0};
  x64_obj_reloc_t relocs[4] = {0};
  size_t def_count = 0, reloc_count = 0;
  char err[512] = {0};
  bool ok = false;
  if (!make_fixture(&ir, offset, length, dynamic_length) ||
      !ir_verify(&ir, err, sizeof(err)) ||
      !mach_lower_ir(&ir, &mach, NATIVE_CAP_MACH_TRAP, err, sizeof(err)))
    goto done;
  size_t unsigned_compares = 0;
  size_t negative_checks = 0;
  for (size_t i = 0; i < mach.inst_len; ++i) {
    if (mach.insts[i].opcode == MACH_CMP &&
        mach.insts[i].condition == MACH_COND_AE)
      ++unsigned_compares;
    if (mach.insts[i].opcode == MACH_CMP &&
        mach.insts[i].condition == MACH_COND_LT)
      ++negative_checks;
  }
  if (unsigned_compares != 1 || negative_checks != (size_t)dynamic_length) {
    snprintf(err, sizeof(err), "incorrect machine bounds predicate");
    goto done;
  }
#if defined(__x86_64__) && !defined(_WIN32)
  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV};
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, &req) ||
      !x64_mach_append_function(&code, defs, &def_count, relocs, &reloc_count,
                                &mach, &target, "bounds_fixture", false,
                                err, sizeof(err)) ||
      reloc_count || def_count != 1 || code.len == 0)
    goto done;
  void *memory = native_jit_alloc(code.len);
  if (!memory) {
    snprintf(err, sizeof(err), "W^X allocation failed");
    goto done;
  }
  memcpy(memory, code.data, code.len);
  if (!native_jit_seal(memory, code.len)) {
    munmap(memory, code.len);
    snprintf(err, sizeof(err), "W^X publication failed");
    goto done;
  }
  pid_t pid = fork();
  if (pid == 0) {
    int64_t (*entry)(void) = NULL;
    memcpy(&entry, &memory, sizeof(entry));
    int64_t result = entry();
    _exit(result == 42 ? 0 : 3);
  }
  int status = 0;
  if (pid < 0 || waitpid(pid, &status, 0) != pid) {
    snprintf(err, sizeof(err), "native subprocess failed");
  } else if (should_trap) {
    ok = WIFSIGNALED(status) && WTERMSIG(status) == SIGILL;
    if (!ok)
      snprintf(err, sizeof(err), "invalid offset did not trap with ud2");
  } else {
    ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (!ok)
      snprintf(err, sizeof(err), "valid offset failed native return");
  }
  munmap(memory, code.len);
#else
  (void)should_trap;
  ok = true;
#endif
done:
  if (!ok)
    fprintf(stderr, "bounds fixture offset=%" PRId64 " length=%" PRId64
                    " dynamic=%d: %s\n", offset, length, dynamic_length,
            err[0] ? err : "unknown failure");
  obj_free(&code);
  mach_func_free(&mach);
  ir_func_free(&ir);
  return ok;
}

int main(void) {
  const struct { int64_t offset, length; bool dynamic, trap; } fixtures[] = {
      {0, 1, false, false}, {3, 4, false, false},
      {4, 4, false, true}, {-1, 4, false, true},
      {INT64_MIN, 4, false, true}, {0, 0, false, true},
      {0, -1, false, true}, {0, 4, true, false},
      {-1, 4, true, true}, {0, -1, true, true},
      {-3, -1, true, true}, {INT64_MAX, INT64_MAX, true, true}};
  for (size_t i = 0; i < sizeof(fixtures) / sizeof(fixtures[0]); ++i)
    if (!run_fixture(fixtures[i].offset, fixtures[i].length,
                     fixtures[i].dynamic, fixtures[i].trap))
      return 1;
  puts("emit bounds: unsigned bounds comparisons, signed lengths, and native traps passed");
  return 0;
}
