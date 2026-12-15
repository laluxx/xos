/// test_emit_native_semantics.c — differential native CFG, PHI, division, memory
//// Exact-result execution (fork isolation) against the verified IR evaluator
#include "ir.h"
#include "machine.h"
#include "native.h"
#include "objbuf.h"
#include "jit_wx.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__) && defined(__x86_64__)
#include <errno.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
  obj_buf_t code;
  void *entry;
} native_image_t;

typedef struct {
  int64_t result;
  int64_t memory;
} native_result_t;

static ir_inst_t op(ir_op_t name) {
  ir_inst_t in = {0};
  in.op = name;
  in.dst = in.a = in.b = in.c = in.d = in.e = in.f = -1;
  return in;
}

static int load_local(ir_func_t *f, int local) {
  ir_inst_t i = op(IR_LOAD_LOCAL);
  i.imm = local;
  return ir_emit(f, i);
}

static int constant(ir_func_t *f, int64_t n) {
  ir_inst_t i = op(IR_CONST_I64);
  i.imm = n;
  return ir_emit(f, i);
}

static int binary(ir_func_t *f, ir_op_t name, int a, int b) {
  ir_inst_t i = op(name);
  i.a = a;
  i.b = b;
  return ir_emit(f, i);
}

static bool nonvalue(ir_func_t *f, ir_inst_t i) {
  size_t count = f->len;
  (void)ir_emit(f, i);
  return f->len == count + 1;
}

static bool label(ir_func_t *f, int n) {
  ir_inst_t i = op(IR_LABEL);
  i.imm = n;
  return nonvalue(f, i);
}

static bool branch(ir_func_t *f, ir_op_t name, int condition, int target) {
  ir_inst_t i = op(name);
  i.a = condition;
  i.imm = target;
  return nonvalue(f, i);
}

static bool ret(ir_func_t *f, int v) {
  ir_inst_t i = op(IR_RET);
  i.a = v;
  return nonvalue(f, i);
}

static bool params(ir_func_t *f) {
  f->param_count = 2;
  f->param_types = calloc(2, sizeof(*f->param_types));
  return f->param_types != NULL;
}

static bool phi(ir_func_t *f, int left_pred, int left, int right_pred,
                int right, int *value) {
  ir_inst_t i = op(IR_PHI);
  i.phi_incoming_len = 2;
  i.phi_incoming = calloc(2, sizeof(*i.phi_incoming));
  if (!i.phi_incoming)
    return false;
  i.phi_incoming[0] = (ir_phi_incoming_t){left_pred, left};
  i.phi_incoming[1] = (ir_phi_incoming_t){right_pred, right};
  *value = ir_emit(f, i);
  if (*value < 0) {
    free(i.phi_incoming);
    return false;
  }
  return true;
}

/* abs(a-b), two distinct incoming SSA definitions, both branch directions. */
static bool make_diamond(ir_func_t *f) {
  if (!params(f) || !label(f, 0)) return false;
  int a = load_local(f, 0), b = load_local(f, 1);
  ir_inst_t cmp = op(IR_CMP_I64);
  cmp.a = a; cmp.b = b; cmp.cmp = IR_CMP_LT;
  int cond = ir_emit(f, cmp);
  if (a < 0 || b < 0 || cond < 0 || !branch(f, IR_BR_IF, cond, 10) ||
      !label(f, 20)) return false;
  int no = binary(f, IR_SUB_I64, a, b);
  if (no < 0 || !branch(f, IR_BR, -1, 30) || !label(f, 10)) return false;
  int yes = binary(f, IR_SUB_I64, b, a);
  if (yes < 0 || !branch(f, IR_BR, -1, 30) || !label(f, 30)) return false;
  int selected = -1;
  return phi(f, 20, no, 10, yes, &selected) && ret(f, selected);
}

/* Loop PHI with forward loop-carried value and a conditional back-edge. */
static bool make_loop(ir_func_t *f) {
  if (!params(f) || !label(f, 0)) return false;
  int limit = load_local(f, 0);
  int zero = constant(f, 0), one = constant(f, 1);
  if (limit < 0 || zero < 0 || one < 0 || !branch(f, IR_BR, -1, 10) ||
      !label(f, 10)) return false;
  /* The backedge instruction is created later; set its SSA incoming by
   * allocating its identity up front, then filling it after constructing BB20. */
  ir_inst_t ph = op(IR_PHI);
  ph.phi_incoming_len = 2;
  ph.phi_incoming = calloc(2, sizeof(*ph.phi_incoming));
  if (!ph.phi_incoming) return false;
  ph.phi_incoming[0] = (ir_phi_incoming_t){0, zero};
  ph.phi_incoming[1] = (ir_phi_incoming_t){20, zero};
  int current = ir_emit(f, ph);
  if (current < 0) { free(ph.phi_incoming); return false; }
  ir_inst_t cmp = op(IR_CMP_I64);
  cmp.a = current; cmp.b = limit; cmp.cmp = IR_CMP_LT;
  int test = ir_emit(f, cmp);
  if (test < 0 || !branch(f, IR_BR_IF, test, 20) || !label(f, 30) ||
      !ret(f, current) || !label(f, 20)) return false;
  int next = binary(f, IR_ADD_I64, current, one);
  if (next < 0 || !branch(f, IR_BR, -1, 10)) return false;
  for (size_t k = 0; k < f->len; ++k)
    if (f->data[k].op == IR_PHI) {
      f->data[k].phi_incoming[1].value = next;
      return true;
    }
  return false;
}

static bool make_div(ir_func_t *f, ir_op_t operation, bool fixed,
                     int64_t divisor) {
  if (!params(f)) return false;
  int a = load_local(f, 0);
  int b = fixed ? constant(f, divisor) : load_local(f, 1);
  int v = binary(f, operation, a, b);
  return a >= 0 && b >= 0 && v >= 0 && ret(f, v);
}

static bool make_memory(ir_func_t *f, bool byte_mode) {
  if (!params(f)) return false;
  int address = load_local(f, 0), addend = load_local(f, 1);
  ir_inst_t load = op(IR_LOAD_I64);
  load.a = address;
  if (byte_mode) load.flags = IR_INST_F_MEM_BYTE;
  int before = ir_emit(f, load);
  int value = binary(f, IR_ADD_I64, before, addend);
  ir_inst_t store = op(IR_STORE_I64);
  store.a = address; store.c = value;
  if (byte_mode) store.flags = IR_INST_F_MEM_BYTE;
  return address >= 0 && addend >= 0 && before >= 0 && value >= 0 &&
         nonvalue(f, store) && ret(f, value);
}

static void release_native(native_image_t *image) {
  if (image->entry) munmap(image->entry, image->code.len);
  obj_free(&image->code);
  memset(image, 0, sizeof(*image));
}

static bool compile_native(ir_func_t *f, native_image_t *image, unsigned caps,
                           char *err, size_t err_len) {
  mach_func_t mach = {0};
  x64_obj_symbol_def_t defs[4] = {0};
  x64_obj_reloc_t relocs[4] = {0};
  size_t defs_len = 0, relocs_len = 0;
  native_target_request_t req = {
      .host_triple = "x86_64-unknown-linux-gnu",
      .native_backend = NATIVE_BACKEND_X86_64,
      .native_abi = NATIVE_ABI_SYSV};
  native_target_info_t target = {0};
  bool ok = ir_verify(f, err, err_len) &&
            mach_lower_ir(f, &mach, caps, err, err_len) &&
            mach_verify(&mach, caps, err, err_len) &&
            native_target_info_init(&target, &req) &&
            x64_mach_append_function(&image->code, defs, &defs_len, relocs,
                                     &relocs_len, &mach, &target, "test_semantics",
                                     false, err, err_len) &&
            defs_len == 1 && relocs_len == 0 && image->code.len > 0;
  mach_func_free(&mach);
  if (!ok) {
    if (!err[0]) snprintf(err, err_len, "native compilation rejected fixture");
    return false;
  }
  image->entry = native_jit_alloc(image->code.len);
  if (!image->entry) {
    snprintf(err, err_len, "JIT allocation failed");
    return false;
  }
  memcpy(image->entry, image->code.data, image->code.len);
  if (!native_jit_seal(image->entry, image->code.len)) {
    snprintf(err, err_len, "W^X seal failed");
    return false;
  }
  return true;
}

static bool execute_native(const native_image_t *image, int64_t a, int64_t b,
                           bool memory_mode, int64_t initial,
                           native_result_t *out, int *signal_number) {
  int fd[2];
  if (pipe(fd) != 0) return false;
  pid_t child = fork();
  if (child == 0) {
    close(fd[0]);
    int64_t cell = initial;
    int64_t first = memory_mode ? (int64_t)(uintptr_t)&cell : a;
    int64_t (*fn)(int64_t, int64_t) = NULL;
    memcpy(&fn, &image->entry, sizeof(fn));
    native_result_t result = {fn(first, b), cell};
    ssize_t count = write(fd[1], &result, sizeof(result));
    close(fd[1]);
    _exit(count == (ssize_t)sizeof(result) ? 0 : 5);
  }
  close(fd[1]);
  if (child < 0) { close(fd[0]); return false; }
  native_result_t result = {0};
  ssize_t count = read(fd[0], &result, sizeof(result));
  close(fd[0]);
  int status = 0;
  if (waitpid(child, &status, 0) != child) return false;
  *signal_number = WIFSIGNALED(status) ? WTERMSIG(status) : 0;
  if (*signal_number) return true;
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0 ||
      count != (ssize_t)sizeof(result)) return false;
  *out = result;
  return true;
}

static bool test_fixture(const char *name, ir_func_t *f,
                         const int64_t cases[][2], size_t len,
                         bool memory_mode, bool byte_mode, unsigned caps,
                         size_t *checked) {
  char err[512] = {0};
  native_image_t image = {0};
  bool ok = compile_native(f, &image, caps, err, sizeof(err));
  if (!ok) goto done;
  for (size_t i = 0; i < len; ++i) {
    int64_t a = cases[i][0], b = cases[i][1];
    int64_t initial = (int64_t)(uint64_t)(i * UINT64_C(0x9e3779b97f4a7c15));
    if (memory_mode && byte_mode) initial &= 255;
    int64_t reference_cell = initial;
    int64_t args[2] = {memory_mode ? (int64_t)(uintptr_t)&reference_cell : a, b};
    ir_eval_result_t evaluation = {0};
    bool succeeded = ir_eval(f, args, 2, 4096, &evaluation, err, sizeof(err));
    int64_t expected = evaluation.result;
    bool returned = evaluation.returned;
    ir_eval_result_free(&evaluation);
    bool expected_fault = !succeeded && !memory_mode &&
                          (b == 0 || (a == INT64_MIN && b == -1));
    if ((!succeeded || !returned) && !expected_fault) goto done;
    if (expected_fault) err[0] = '\0'; /* Expected VM refusal is not a fixture failure. */
    native_result_t actual = {0};
    int signal_number = 0;
    if (!execute_native(&image, a, b, memory_mode, initial,
                        &actual, &signal_number)) {
      snprintf(err, sizeof(err), "child execution/pipe failed on case %zu", i);
      goto done;
    }
    if (expected_fault) {
      if (signal_number != SIGFPE) {
        snprintf(err, sizeof(err), "case %zu expected SIGFPE, got signal %d",
                 i, signal_number);
        goto done;
      }
    } else if (signal_number != 0 || actual.result != expected ||
               (memory_mode && actual.memory != reference_cell)) {
      snprintf(err, sizeof(err), "case %zu a=%" PRId64 " b=%" PRId64
               " expected=%" PRId64 " got=%" PRId64 " signal=%d"
               " expected-memory=%" PRId64 " got-memory=%" PRId64,
               i, a, b, expected, actual.result, signal_number,
               reference_cell, actual.memory);
      goto done;
    }
    ++*checked;
  }
 done:
  if (!ok || err[0]) {
    fprintf(stderr, "native semantics [%s]: %s\n", name,
            err[0] ? err : "native compilation failed");
    ok = false;
  }
  release_native(&image);
  return ok;
}

static bool run_diamond(size_t *checked) {
  static const int64_t cases[][2] = {
      {0, 0}, {0, 1}, {1, 0}, {13, 7}, {7, 13}, {-5, 5}, {5, -5},
      {INT64_MIN, INT64_MAX}, {INT64_MAX, INT64_MIN}, {INT64_MIN, -1},
      {-1, INT64_MIN}, {INT64_MAX, 0}, {0, INT64_MAX}};
  ir_func_t f = {0};
  bool ok = make_diamond(&f) &&
            test_fixture("diamond", &f, cases,
                         sizeof(cases) / sizeof(cases[0]), false, false, 0, checked);
  ir_func_free(&f);
  return ok;
}

static bool run_loop(size_t *checked) {
  static const int64_t cases[][2] = {
      {-3, 5}, {-1, 0}, {0, 0}, {1, 123}, {2, -7}, {3, 0},
      {9, 5}, {33, 7}, {127, 9}, {255, -11}};
  ir_func_t f = {0};
  bool ok = make_loop(&f) &&
            test_fixture("loop", &f, cases,
                         sizeof(cases) / sizeof(cases[0]), false, false, 0, checked);
  ir_func_free(&f);
  return ok;
}

static bool run_division(size_t *checked) {
  static const int64_t numerators[] = {
      INT64_MIN, INT64_MIN + 1, -INT64_C(92233720368547757),
      -999, -31, -2, -1, 0, 1, 2, 31, 999,
      INT64_C(92233720368547757), INT64_MAX - 1, INT64_MAX};
  static const int64_t denominators[] = {
      0, -1, 1, -2, 2, -3, 3, -7, 7, -31, 31,
      -INT64_C(2147483647), INT64_C(2147483647),
      -INT64_C(4294967296), INT64_C(4294967296),
      INT64_MIN, INT64_MIN + 1, INT64_MAX - 1, INT64_MAX,
      -(INT64_C(1) << 62), (INT64_C(1) << 62),
      -(INT64_C(1) << 40), (INT64_C(1) << 40)};
  for (int operation = IR_DIV_I64; operation <= IR_MOD_I64; ++operation) {
    for (size_t mode = 0; mode < 2; ++mode) {
      for (size_t d = 0; d < sizeof(denominators) / sizeof(denominators[0]); ++d) {
        ir_func_t f = {0};
        if (!make_div(&f, (ir_op_t)operation, mode == 1, denominators[d])) {
          ir_func_free(&f);
          return false;
        }
        if (mode == 1 && denominators[d] == 0) {
          char error[256] = {0};
          bool rejected = !ir_verify(&f, error, sizeof(error));
          ir_func_free(&f);
          if (!rejected) return false;
          continue;
        }
        int64_t cases[sizeof(numerators) / sizeof(numerators[0])][2];
        for (size_t n = 0; n < sizeof(numerators) / sizeof(numerators[0]); ++n) {
          cases[n][0] = numerators[n];
          cases[n][1] = denominators[d];
        }
        char name[96];
        snprintf(name, sizeof(name), "%s %s d=%" PRId64,
                 ir_op_name((ir_op_t)operation), mode ? "constant" : "dynamic",
                 denominators[d]);
        bool ok = test_fixture(name, &f, cases,
                               sizeof(cases) / sizeof(cases[0]),
                               false, false, 0, checked);
        ir_func_free(&f);
        if (!ok) return false;
      }
    }
  }
  return true;
}

/* Verify the sixth GP register boundary and two stack-passed arguments.
 * The host C compiler is the independent SysV caller. */
static bool run_sysv_eight_arguments(size_t *checked) {
  static const int64_t inputs[][8] = {
      {0, 0, 0, 0, 0, 0, 0, 0},
      {1, 2, 3, 4, 5, 6, 7, 8},
      {-1, -2, -3, -4, -5, -6, -7, -8},
      {INT64_MAX, INT64_MIN, 1, -1, 0, 7, 13, -19},
      {0, 0, 0, 0, 0, 0, INT64_MAX, INT64_MIN},
      {INT64_MIN, 0, 0, 0, 0, 0, 0, INT64_MAX},
      {123, 987, -456, 0, 222, 1, 3, 777},
  };
  ir_func_t ir = {0};
  native_image_t image = {0};
  char err[512] = {0};
  bool ok = false;
  ir.param_count = 8;
  ir.param_types = calloc(ir.param_count, sizeof(*ir.param_types));
  if (!ir.param_types) goto done;
  int sum = constant(&ir, 0);
  if (sum < 0) goto done;
  for (int index = 0; index < 8; ++index) {
    int arg = load_local(&ir, index);
    int weight = constant(&ir, index + 1);
    int term = binary(&ir, IR_MUL_I64, arg, weight);
    if (arg < 0 || weight < 0 || term < 0) goto done;
    sum = binary(&ir, IR_ADD_I64, sum, term);
    if (sum < 0) goto done;
  }
  if (!ret(&ir, sum) || !compile_native(&ir, &image, 0, err, sizeof(err)))
    goto done;
  for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
    ir_eval_result_t evaluation = {0};
    if (!ir_eval(&ir, (int64_t *)inputs[i], 8, 4096, &evaluation,
                 err, sizeof(err)) || !evaluation.returned) {
      ir_eval_result_free(&evaluation);
      goto done;
    }
    int64_t expected = evaluation.result;
    ir_eval_result_free(&evaluation);
    int fd[2];
    if (pipe(fd) != 0) goto done;
    pid_t child = fork();
    if (child == 0) {
      close(fd[0]);
      int64_t (*fn)(int64_t, int64_t, int64_t, int64_t,
                    int64_t, int64_t, int64_t, int64_t) = NULL;
      memcpy(&fn, &image.entry, sizeof(fn));
      int64_t got = fn(inputs[i][0], inputs[i][1], inputs[i][2], inputs[i][3],
                       inputs[i][4], inputs[i][5], inputs[i][6], inputs[i][7]);
      ssize_t sent = write(fd[1], &got, sizeof(got));
      close(fd[1]);
      _exit(sent == (ssize_t)sizeof(got) ? 0 : 7);
    }
    close(fd[1]);
    if (child < 0) { close(fd[0]); goto done; }
    int64_t got = 0;
    ssize_t count = read(fd[0], &got, sizeof(got));
    close(fd[0]);
    int status = 0;
    if (waitpid(child, &status, 0) != child ||
        !WIFEXITED(status) || WEXITSTATUS(status) != 0 ||
        count != (ssize_t)sizeof(got) || got != expected) {
      snprintf(err, sizeof(err), "SysV case %zu: got=%" PRId64
               " expected=%" PRId64, i, got, expected);
      goto done;
    }
    ++*checked;
  }
  ok = true;
 done:
  if (!ok)
    fprintf(stderr, "native semantics [sysv.eight]: %s\n",
            err[0] ? err : "fixture or child failed");
  release_native(&image);
  ir_func_free(&ir);
  return ok;
}

static bool run_memory(size_t *checked) {
  static const int64_t cases[][2] = {
      {0, 0}, {0, 1}, {0, -1}, {0, 127}, {0, 128},
      {0, INT64_MIN}, {0, INT64_MAX}, {0, INT64_C(0x1122334455667788)}};
  for (int mode = 0; mode < 2; ++mode) {
    ir_func_t f = {0};
    bool ok = make_memory(&f, mode != 0) &&
              test_fixture(mode ? "memory.byte" : "memory.i64", &f, cases,
                           sizeof(cases) / sizeof(cases[0]), true, mode != 0,
                           mode ? NATIVE_CAP_MACH_BYTE : 0, checked);
    ir_func_free(&f);
    if (!ok) return false;
  }
  return true;
}
#endif

int main(void) {
#if defined(__linux__) && defined(__x86_64__)
  size_t cases = 0;
  if (!run_diamond(&cases) || !run_loop(&cases) ||
      !run_division(&cases) || !run_memory(&cases) ||
      !run_sysv_eight_arguments(&cases))
    return 1;
  printf("emit native semantics: %zu verified CFG/PHI/division/memory cases passed\n", cases);
#else
  puts("emit native semantics: skipped (requires Linux x86-64)");
#endif
  return 0;
}
