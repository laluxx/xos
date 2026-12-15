/// test_emit_native_integer.c — IR evaluator versus executable x86-64 integers
//// Boundary: verified SSA -> machine IR -> W^X native code -> exact result
#include "ir.h"
#include "machine.h"
#include "native.h"
#include "objbuf.h"
#include "jit_wx.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__x86_64__) && defined(__linux__)
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static ir_inst_t instruction(ir_op_t op) {
  ir_inst_t in = {0};
  in.op = op;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}

static bool make_function(ir_func_t *ir, ir_op_t op, ir_cmp_t cond) {
  ir->param_count = 2;
  ir->param_types = calloc(2, sizeof(*ir->param_types));
  if (!ir->param_types)
    return false;
  ir_inst_t p0 = instruction(IR_LOAD_LOCAL), p1 = p0;
  p0.imm = 0;
  p1.imm = 1;
  int a = ir_emit(ir, p0);
  int b = ir_emit(ir, p1);
  if (a < 0 || b < 0)
    return false;
  ir_inst_t calc = instruction(op);
  calc.a = a;
  calc.b = b;
  calc.cmp = cond;
  int result = ir_emit(ir, calc);
  if (result < 0)
    return false;
  ir_inst_t ret = instruction(IR_RET);
  ret.a = result;
  (void)ir_emit(ir, ret);
  return true;
}

/* The child is intentionally untrusted: an encoder bug must not crash the
 * harness, nor may a truncated process exit status hide high-bit mismatches. */
static bool native_call(void *memory, int64_t a, int64_t b, int64_t *out,
                        char *err, size_t err_len) {
  int fds[2];
  if (pipe(fds) != 0)
    return false;
  pid_t child = fork();
  if (child == 0) {
    close(fds[0]);
    int64_t (*fn)(int64_t, int64_t) = NULL;
    memcpy(&fn, &memory, sizeof(fn));
    int64_t got = fn(a, b);
    ssize_t wrote = write(fds[1], &got, sizeof(got));
    close(fds[1]);
    _exit(wrote == (ssize_t)sizeof(got) ? 0 : 4);
  }
  close(fds[1]);
  if (child < 0) {
    close(fds[0]);
    return false;
  }
  int64_t value = 0;
  ssize_t count = read(fds[0], &value, sizeof(value));
  close(fds[0]);
  int status = 0;
  if (waitpid(child, &status, 0) != child ||
      !WIFEXITED(status) || WEXITSTATUS(status) != 0 ||
      count != (ssize_t)sizeof(value)) {
    snprintf(err, err_len, "native execution failed (signal %d)",
             WIFSIGNALED(status) ? WTERMSIG(status) : 0);
    return false;
  }
  *out = value;
  return true;
}

static bool run_op(ir_op_t op, ir_cmp_t cond, size_t *cases) {
  static const int64_t inputs[][2] = {
      {0, 0}, {1, 1}, {-1, -1}, {INT64_MIN, 0},
      {INT64_MAX, 1}, {INT64_MIN, INT64_MAX}, {1, -1},
      {INT64_MAX, INT64_MIN}, {UINT32_MAX, 3},
      {INT64_C(0x123456789abcdef), 31}, {-123456789, 63},
      {987654321, 64}, {-1, 65}, {INT64_MIN, 127},
      {INT64_C(0x1122334455667788), 7}, {INT64_C(-0x112233445566778), 32},
  };
  bool ok = false;
  ir_func_t ir = {0};
  mach_func_t mach = {0};
  obj_buf_t code = {0};
  void *memory = NULL;
  char err[512] = {0};
  x64_obj_symbol_def_t defs[4] = {0};
  x64_obj_reloc_t relocs[4] = {0};
  size_t ndefs = 0, nrelocs = 0;
  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV};
  native_target_info_t target = {0};
  if (!make_function(&ir, op, cond) ||
      !ir_verify(&ir, err, sizeof(err)) ||
      !mach_lower_ir(&ir, &mach, 0, err, sizeof(err)) ||
      !mach_verify(&mach, 0, err, sizeof(err)) ||
      !native_target_info_init(&target, &req) ||
      !x64_mach_append_function(&code, defs, &ndefs, relocs, &nrelocs,
                                &mach, &target, "integer_oracle", false,
                                err, sizeof(err)) ||
      ndefs != 1 || nrelocs != 0 || code.len == 0)
    goto done;
  memory = native_jit_alloc(code.len);
  if (!memory) {
    snprintf(err, sizeof(err), "W^X allocation failed");
    goto done;
  }
  memcpy(memory, code.data, code.len);
  if (!native_jit_seal(memory, code.len)) {
    snprintf(err, sizeof(err), "W^X seal failed");
    goto done;
  }
  for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
    int64_t locals[2] = {inputs[i][0], inputs[i][1]};
    ir_eval_result_t result = {0};
    bool evaluated = ir_eval(&ir, locals, 2, 256, &result, err, sizeof(err));
    int64_t expected = result.result;
    bool returned = result.returned;
    ir_eval_result_free(&result);
    if (!evaluated || !returned)
      goto done;
    int64_t got = 0;
    if (!native_call(memory, inputs[i][0], inputs[i][1], &got,
                     err, sizeof(err)))
      goto done;
    if (expected != got) {
      snprintf(err, sizeof(err), "case %zu a=%" PRId64 " b=%" PRId64
               " expected=%" PRId64 " got=%" PRId64,
               i, inputs[i][0], inputs[i][1], expected, got);
      goto done;
    }
    ++*cases;
  }
  ok = true;
done:
  if (!ok)
    fprintf(stderr, "native integer oracle %s cmp=%u: %s\n",
            ir_op_name(op), (unsigned)cond, err[0] ? err : "unknown failure");
  if (memory)
    munmap(memory, code.len);
  obj_free(&code);
  mach_func_free(&mach);
  ir_func_free(&ir);
  return ok;
}
#endif

int main(void) {
#if defined(__x86_64__) && defined(__linux__)
  const ir_op_t ops[] = {
      IR_ADD_I64, IR_SUB_I64, IR_MUL_I64, IR_AND_I64, IR_OR_I64,
      IR_XOR_I64, IR_SHL_I64, IR_SAR_I64, IR_ROR_I64, IR_ROR32_I64,
  };
  size_t cases = 0;
  for (size_t i = 0; i < sizeof(ops)/sizeof(ops[0]); ++i)
    if (!run_op(ops[i], IR_CMP_EQ, &cases))
      return 1;
  for (int cond = IR_CMP_EQ; cond <= IR_CMP_GE; ++cond)
    if (!run_op(IR_CMP_I64, (ir_cmp_t)cond, &cases))
      return 1;
  printf("emit native integer: %zu exact evaluator/native cases passed\n", cases);
#else
  puts("emit native integer: skipped (requires Linux x86-64)");
#endif
  return 0;
}
