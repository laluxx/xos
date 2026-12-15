/// oracle.c — differential optimization oracle
//// Implementation
/* Differential result oracle: interpret an IR function with the debug VM
 * (eval.c) and compare against the x86-64 machine result, plus the seeded
 * IR program fuzzer that drives it. The harness is re-expressed against
 * the monadc emit layer; the fuzz generator is maintained as part of Emit. The
 * assembler path uses the IR text emitter directly (the machine-form
 * object path is proven separately by the end-to-end contract), and
 * runtime-calling programs are rejected — the standalone oracle links no
 * runtime. */
#include "emit_internal.h"
#include "objbuf.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
  uint64_t state;
} native_fuzz_rng_t;

static bool native_fuzz_program(native_fuzz_rng_t *rng,
                                ir_func_t *out, int min_insts,
                                int max_insts);

static const char *oracle_temp_dir(void) {
  const char *dir = getenv("TMPDIR");
  return dir && dir[0] ? dir : "/tmp";
}

static bool oracle_write_file(const char *path, const char *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f)
    return false;
  bool ok = fwrite(data, 1, len, f) == len;
  fclose(f);
  return ok;
}

static bool oracle_has_runtime_call(const ir_func_t *f) {
  if (!f)
    return false;
  for (size_t i = 0; i < f->len; ++i)
    if (f->data[i].op == IR_CALL)
      return true;
  return false;
}

/* Interpret rt_main with the debug VM; returns the i64 result. */
static bool oracle_eval_i64(const ir_func_t *rt_main, int64_t *out,
                            char *err, size_t err_len) {
  ir_eval_result_t vm = {0};
  if (!ir_eval_with_calls(rt_main, NULL, 0, 200000, &vm, NULL, NULL,
                          err, err_len))
    return false;
  if (!vm.returned) {
    native_set_err(err, err_len, "native oracle: VM did not return");
    return false;
  }
  *out = vm.result;
  return true;
}

/* Emit the program as x86-64 text assembly via the IR isel path. */
static bool oracle_emit_asm(const native_target_info_t *target,
                            const ir_func_t *rt_main, const char *path,
                            char *err, size_t err_len) {
  native_writer_t w = {0};
  bool ok = false;
  if (!native_printf(&w, "# monadc native result oracle (IR path)\n") ||
      !native_put(&w, "\t.text\n"))
    goto done;
  if (!native_strtab_append_asm(&w, err, err_len) ||
      !native_arraytab_append_asm(&w, err, err_len))
    goto done;
  if (!native_put(&w, "\t.section .text.rt_main,\"ax\",@progbits\n"))
    goto done;
  if (!native_x86_64_emit_ir(&w, target, rt_main, MONAD_RUNTIME_ENTRY_SYMBOL, false,
                             err, err_len))
    goto done;
  if (!native_put(&w, "\t.section .note.GNU-stack,\"\",@progbits\n"))
    goto done;
  ok = oracle_write_file(path, w.data, w.len);
  if (!ok)
    native_set_err(err, err_len, "native oracle: failed to write assembly");
done:
  native_writer_free(&w);
  return ok;
}

static bool oracle_run_capture_i64(const char *exe, int64_t *out) {
  FILE *pipe = popen(exe, "r");
  if (!pipe)
    return false;
  char line[512];
  bool got = false;
  while (fgets(line, sizeof line, pipe)) {
    const char *mark = strstr(line, "result=");
    if (mark) {
      *out = strtoll(mark + 7, NULL, 10);
      got = true;
    }
  }
  int rc = pclose(pipe);
  return got && rc == 0;
}

bool native_result_oracle_for_ir(ir_func_t *rt_main,
                                 const native_target_request_t *req,
                                 const char *cc, char *err, size_t err_len) {
  if (!rt_main || !req || !cc) {
    native_set_err(err, err_len, "native oracle: missing arguments");
    return false;
  }
  if (oracle_has_runtime_call(rt_main)) {
    native_set_err(err, err_len,
                   "native oracle: runtime-calling programs need a linked "
                   "runtime and are outside the standalone oracle");
    return false;
  }
  native_target_info_t target = {0};
  if (!native_target_info_init(&target, req) ||
      target.target != NATIVE_TARGET_X86_64) {
    native_set_err(err, err_len,
                   "native oracle: x86-64 native backend is required");
    return false;
  }

  int64_t vm_result = 0;
  if (!oracle_eval_i64(rt_main, &vm_result, err, err_len))
    return false;

  char dir[512];
  snprintf(dir, sizeof dir, "%s", oracle_temp_dir());
  char asm_path[1100], exe_path[1280];
  snprintf(asm_path, sizeof asm_path, "%s/monadc_oracle_%ld.s", dir,
           (long)getpid());
  snprintf(exe_path, sizeof exe_path, "%s/monadc_oracle_%ld", dir,
           (long)getpid());

  bool ok = false;
  if (!oracle_emit_asm(&target, rt_main, asm_path, err, err_len))
    goto done;

  const char *harness =
      "#include <stdio.h>\n"
      "extern long long rt_main(void);\n"
      "int main(void) {\n"
      "  printf(\"result=%lld\\n\", rt_main());\n"
      "  return 0;\n"
      "}\n";
  char c_path[1104];
  snprintf(c_path, sizeof c_path, "%s.c", asm_path);
  if (!oracle_write_file(c_path, harness, strlen(harness))) {
    native_set_err(err, err_len, "native oracle: failed to write harness");
    goto done;
  }

  {
    char cmd[4200];
    snprintf(cmd, sizeof cmd, "%s %s %s -o %s 2>/dev/null", cc, asm_path,
             c_path, exe_path);
    if (system(cmd) != 0) {
      native_set_err(err, err_len, "native oracle: build failed");
      goto done;
    }
  }

  {
    int64_t native_result = 0;
    if (!oracle_run_capture_i64(exe_path, &native_result)) {
      native_set_err(err, err_len, "native oracle: executable failed");
      goto done;
    }
    if (native_result != vm_result) {
      native_set_err(err, err_len,
                     "native oracle MISMATCH: vm=%lld native=%lld",
                     (long long)vm_result, (long long)native_result);
      goto done;
    }
  }
  ok = true;
done:
  unlink(asm_path);
  {
    char tmp[1280];
    snprintf(tmp, sizeof tmp, "%s.c", asm_path);
    unlink(tmp);
    unlink(exe_path);
  }
  return ok;
}

bool native_oracle_fuzz(const native_target_request_t *req, const char *cc,
                        int count, char *err, size_t err_len) {
  if (count <= 0)
    return true;
  int failures = 0;
  for (int seed = 0; seed < count && failures < 3; ++seed) {
    native_fuzz_rng_t rng = {(uint64_t)(seed + 1)};
    ir_func_t rt_main = {0};
    if (!native_fuzz_program(&rng, &rt_main, 3, 16)) {
      native_set_err(err, err_len,
                     "native oracle fuzz: failed to generate program %d", seed);
      return false;
    }
    char local_err[512] = {0};
    if (!native_result_oracle_for_ir(&rt_main, req, cc, local_err,
                                     sizeof local_err)) {
      fprintf(stderr, "native oracle fuzz seed=%d failed: %s\n", seed,
              local_err[0] ? local_err : NATIVE_UNKNOWN_ERR);
      ir_dump_compact(stderr, &rt_main, "<fuzz-failure>");
      ++failures;
    }
    ir_func_free(&rt_main);
  }
  if (failures == 0)
    fprintf(stderr, "native oracle fuzz: %d programs passed\n", count);
  return failures == 0;
}
static uint64_t native_fuzz_rng_next(native_fuzz_rng_t *rng) {
  uint64_t x = rng->state;
  x ^= x >> 12;
  x ^= x << 25;
  x ^= x >> 27;
  rng->state = x;
  return x * UINT64_C(2685821657736338717);
}

static int64_t native_fuzz_i64(native_fuzz_rng_t *rng, int bits) {
  uint64_t mask = bits >= 64 ? UINT64_MAX : ((UINT64_C(1) << bits) - 1);
  int64_t v = (int64_t)(native_fuzz_rng_next(rng) & mask);
  /*
   * Sign-extend.
   */
  if (bits < 64 && (v >> (bits - 1)) & 1)
    v |= ~mask;
  return v;
}

static size_t native_fuzz_pick(native_fuzz_rng_t *rng, size_t n) {
  return n ? (size_t)(native_fuzz_rng_next(rng) % n) : 0;
}

static bool native_fuzz_emit_noerr(ir_func_t *f, ir_inst_t inst) {
  size_t before = f->len;
  (void)ir_emit(f, inst);
  return f->len > before;
}

static bool native_fuzz_emit_binary(ir_func_t *f, ir_op_t op,
                                       int left, int right, int *dst_out) {
  int dst = f->next_value++;
  bool ok = native_fuzz_emit_noerr(f, (ir_inst_t){.op = op,
                                                         .dst = dst,
                                                         .a = left,
                                                         .b = right,
                                                         .c = -1,
                                                         .d = -1,
                                                         .e = -1,
                                                         .f = -1,
                                                         .imm = 0,
                                                         .cmp = IR_CMP_EQ,
                                                         .symbol = NULL,
                                                         .flags = 0,
                                                         .effects = IR_EFFECT_NONE});
  *dst_out = dst;
  return ok;
}

static bool native_fuzz_program(native_fuzz_rng_t *rng,
                                   ir_func_t *out, int min_insts,
                                   int max_insts) {
  memset(out, 0, sizeof(*out));
  int inst_count = min_insts +
                   (int)(native_fuzz_rng_next(rng) % (max_insts - min_insts + 1));
  int *values = malloc((size_t)inst_count * sizeof(*values));
  if (!values)
    return false;
  int value_count = 0;
  bool ok = true;
  for (int i = 0; i < inst_count && ok; ++i) {
    if (value_count < 2 || (native_fuzz_rng_next(rng) & 3) == 0) {
      /*
       * Emit a constant.  Keep values small so folds stay predictable.
       */
      int64_t c = native_fuzz_i64(rng, 16);
      int dst = out->next_value++;
      ok = native_fuzz_emit_noerr(out, (ir_inst_t){.op = IR_CONST_I64,
                                                          .dst = dst,
                                                          .a = -1,
                                                          .b = -1,
                                                          .c = -1,
                                                          .d = -1,
                                                          .e = -1,
                                                          .f = -1,
                                                          .imm = c,
                                                          .cmp = IR_CMP_EQ,
                                                          .symbol = NULL,
                                                          .flags = 0,
                                                          .effects = IR_EFFECT_NONE});
      values[value_count++] = dst;
    } else {
      /*
       * Emit a binary op on two existing values.
       */
      size_t li = native_fuzz_pick(rng, (size_t)value_count);
      size_t ri = native_fuzz_pick(rng, (size_t)value_count);
      int left = values[li];
      int right = values[ri];
      static const ir_op_t ops[] = {
          IR_ADD_I64, IR_SUB_I64, IR_MUL_I64,
          IR_AND_I64, IR_OR_I64,  IR_XOR_I64,
      };
      ir_op_t op = ops[native_fuzz_pick(rng, sizeof(ops) / sizeof(ops[0]))];
      ir_cmp_t cmp = IR_CMP_EQ;
      if ((native_fuzz_rng_next(rng) & 3) == 0) {
        op = IR_CMP_I64;
        cmp = (ir_cmp_t)native_fuzz_pick(rng, 6);
      }
      /*
       * Avoid division/mod by zero: skip div/mod entirely for now.
       */
      int dst = 0;
      if (op == IR_CMP_I64) {
        dst = out->next_value++;
        ok = native_fuzz_emit_noerr(out, (ir_inst_t){.op = op,
                                                            .dst = dst,
                                                            .a = left,
                                                            .b = right,
                                                            .c = -1,
                                                            .d = -1,
                                                            .e = -1,
                                                            .f = -1,
                                                            .imm = 0,
                                                            .cmp = cmp,
                                                            .symbol = NULL,
                                                            .flags = 0,
                                                            .effects = IR_EFFECT_NONE});
      } else {
        ok = native_fuzz_emit_binary(out, op, left, right, &dst);
      }
      if (ok)
        values[value_count++] = dst;
    }
  }
  if (ok && value_count > 0) {
    ok = native_fuzz_emit_noerr(out, (ir_inst_t){.op = IR_RET,
                                                        .dst = -1,
                                                        .a = values[value_count - 1],
                                                        .b = -1,
                                                        .c = -1,
                                                        .d = -1,
                                                        .e = -1,
                                                        .f = -1,
                                                        .imm = 0,
                                                        .cmp = IR_CMP_EQ,
                                                        .symbol = NULL,
                                                        .flags = 0,
                                                        .effects = IR_EFFECT_CONTROL});
  }
  free(values);
  if (!ok) {
    ir_func_free(out);
    return false;
  }
  return true;
}
