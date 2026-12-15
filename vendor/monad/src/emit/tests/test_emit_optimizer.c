/// test_emit_optimizer.c — deterministic randomized optimizer differential test
//// Seeded straight-line IR generator
#include "ir.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  uint64_t state;
} rng_t;

static uint64_t rng_next(rng_t *r) {
  uint64_t x = r->state;
  x ^= x >> 12;
  x ^= x << 25;
  x ^= x >> 27;
  r->state = x;
  return x * UINT64_C(2685821657736338717);
}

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

static bool push_value(int **values, size_t *len, size_t *cap, int value) {
  if (*len == *cap) {
    size_t nc = *cap ? *cap * 2u : 64u;
    int *nv = realloc(*values, nc * sizeof(*nv));
    if (!nv)
      return false;
    *values = nv;
    *cap = nc;
  }
  (*values)[(*len)++] = value;
  return true;
}

static bool make_program(uint64_t seed, ir_func_t *f) {
  rng_t rng = {.state = seed ? seed : 1};
  int *values = NULL;
  size_t values_len = 0, values_cap = 0;
  f->param_count = 4;
  f->param_types = calloc(f->param_count, sizeof(*f->param_types));
  if (!f->param_types)
    return false;
  for (size_t i = 0; i < f->param_count; ++i) {
    f->param_types[i] = IR_PARAM_I64;
    ir_inst_t ld = inst(IR_LOAD_LOCAL);
    ld.imm = (int64_t)i;
    int v = ir_emit(f, ld);
    if (v < 0 || !push_value(&values, &values_len, &values_cap, v))
      goto fail;
  }

  static const ir_op_t ops[] = {
      IR_ADD_I64, IR_SUB_I64, IR_MUL_I64, IR_AND_I64,
      IR_OR_I64,  IR_XOR_I64, IR_SHL_I64, IR_SAR_I64,
  };
  const size_t rounds = 28u + (size_t)(rng_next(&rng) % 36u);
  for (size_t i = 0; i < rounds; ++i) {
    if ((rng_next(&rng) & 3u) == 0u) {
      ir_inst_t c = inst(IR_CONST_I64);
      c.imm = (int64_t)(rng_next(&rng) ^ (rng_next(&rng) << 1));
      int v = ir_emit(f, c);
      if (v < 0 || !push_value(&values, &values_len, &values_cap, v))
        goto fail;
      continue;
    }

    ir_op_t op = ops[rng_next(&rng) % (sizeof(ops) / sizeof(ops[0]))];
    ir_inst_t in = inst(op);
    in.a = values[rng_next(&rng) % values_len];
    if (op == IR_SHL_I64 || op == IR_SAR_I64) {
      ir_inst_t c = inst(IR_CONST_I64);
      c.imm = (int64_t)(rng_next(&rng) & 63u);
      int shift = ir_emit(f, c);
      if (shift < 0 || !push_value(&values, &values_len, &values_cap, shift))
        goto fail;
      in.b = shift;
    } else {
      in.b = values[rng_next(&rng) % values_len];
    }
    int v = ir_emit(f, in);
    if (v < 0 || !push_value(&values, &values_len, &values_cap, v))
      goto fail;

    if ((rng_next(&rng) & 7u) == 0u && values_len >= 3) {
      ir_inst_t cmp = inst(IR_CMP_I64);
      cmp.a = values[rng_next(&rng) % values_len];
      cmp.b = values[rng_next(&rng) % values_len];
      cmp.cmp = (ir_cmp_t)(rng_next(&rng) % 6u);
      int pred = ir_emit(f, cmp);
      if (pred < 0 || !push_value(&values, &values_len, &values_cap, pred))
        goto fail;
      ir_inst_t sel = inst(IR_SELECT_I64);
      sel.a = pred;
      sel.b = values[rng_next(&rng) % values_len];
      sel.c = values[rng_next(&rng) % values_len];
      int sv = ir_emit(f, sel);
      if (sv < 0 || !push_value(&values, &values_len, &values_cap, sv))
        goto fail;
    }
  }

  ir_inst_t ret = inst(IR_RET);
  ret.a = values[rng_next(&rng) % values_len];
  (void)ir_emit(f, ret);
  free(values);
  return true;

fail:
  free(values);
  return false;
}

//// Source-versus-O3 semantic differential
static bool eval_value(const ir_func_t *f, const int64_t input[4],
                       int64_t *out, char *err, size_t err_len) {
  int64_t locals[4];
  memcpy(locals, input, sizeof(locals));
  ir_eval_result_t result = {0};
  bool ok = ir_eval(f, locals, 4, 100000, &result, err, err_len);
  if (ok && result.returned)
    *out = result.result;
  else if (ok)
    snprintf(err, err_len, "evaluation did not return");
  ir_eval_result_free(&result);
  return ok && result.returned;
}

static unsigned test_count_from_env(const char *name, unsigned fallback) {
  const char *text = getenv(name);
  if (!text || !*text)
    return fallback;
  char *end = NULL;
  unsigned long value = strtoul(text, &end, 10);
  if (!end || *end != '\0' || value == 0 || value > 100000u)
    return fallback;
  return (unsigned)value;
}

int main(void) {
  const unsigned programs =
      test_count_from_env("MONAD_EMIT_TEST_PROGRAMS", 64u);
  const unsigned inputs = test_count_from_env("MONAD_EMIT_TEST_INPUTS", 24u);
  ir_set_verify_each_pass(true);
  ir_set_tv_seed(16);

  for (uint64_t seed = 1; seed <= programs; ++seed) {
    ir_func_t source = {0};
    ir_func_t optimized = {0};
    char err[512] = {0};
    if (!make_program(seed, &source)) {
      fprintf(stderr, "emit optimizer: fixture OOM seed=%" PRIu64 "\n", seed);
      return 1;
    }
    if (!ir_verify(&source, err, sizeof(err)) ||
        !ir_func_clone(&source, &optimized) ||
        !ir_optimize(&optimized, 3) ||
        !ir_verify(&optimized, err, sizeof(err))) {
      fprintf(stderr, "emit optimizer: compile seed=%" PRIu64 " failed: %s\n",
              seed, err[0] ? err : "optimizer failure");
      ir_func_free(&optimized);
      ir_func_free(&source);
      return 1;
    }

    rng_t rng = {.state = seed ^ UINT64_C(0x9e3779b97f4a7c15)};
    for (unsigned trial = 0; trial < inputs; ++trial) {
      int64_t input[4];
      for (size_t i = 0; i < 4; ++i)
        input[i] = (int64_t)rng_next(&rng);
      int64_t before = 0, after = 0;
      err[0] = '\0';
      if (!eval_value(&source, input, &before, err, sizeof(err)) ||
          !eval_value(&optimized, input, &after, err, sizeof(err)) ||
          before != after) {
        fprintf(stderr,
                "emit optimizer: mismatch seed=%" PRIu64 " trial=%u before=%" PRId64
                " after=%" PRId64 " err=%s\n",
                seed, trial, before, after, err);
        ir_dump_compact(stderr, &source, "source");
        ir_dump_compact(stderr, &optimized, "optimized");
        ir_func_free(&optimized);
        ir_func_free(&source);
        return 1;
      }
    }
    ir_func_free(&optimized);
    ir_func_free(&source);
  }

  printf("emit optimizer: %u seeded programs x %u inputs preserved under O3\n",
         programs, inputs);
  return 0;
}
