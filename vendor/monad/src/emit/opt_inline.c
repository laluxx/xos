/// opt_inline.c — interprocedural constant propagation and inlining
//// Inlining registry, profitability, and cloning
/*
 * The inliner owns only Emit IR-to-IR transformations.  It does not infer QTT
 * authority: callees are already lowered and verified before registration.
 */
#include "../compiler_diagnostic.h"
#include "emit_compat.h"
#include "emit_internal.h"
#include "ir_internal.h"
#include "opt_loop.h"
#include "opt_util.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Small pure-function inliner: replace CALL to a known callee with a copy of
 * its straight-line body when body is tiny and pure.
 */
void ir_set_inline_callees(const ir_inline_callee_t *callees, size_t count) {
  ir_opt_context_set_inline_callees(ir_opt_context_current(), callees, count);
}
#define ir_inline_callees (ir_opt_context_current()->inline_callees)
#define ir_inline_callee_count (ir_opt_context_current()->inline_callee_count)

static const ir_inline_callee_t *ir_find_inline_callee_entry(const char *name) {
  if (!name)
    return NULL;
  for (size_t i = 0; i < ir_inline_callee_count; ++i) {
    const char *cname = ir_inline_callees[i].name;
    if (!cname)
      continue;
    if (strcmp(cname, name) == 0)
      return &ir_inline_callees[i];
    const char *dot = strrchr(cname, '.');
    if (dot && strcmp(dot + 1, name) == 0)
      return &ir_inline_callees[i];
    const char *ndot = strrchr(name, '.');
    if (ndot && strcmp(cname, ndot + 1) == 0)
      return &ir_inline_callees[i];
    if (native_sym_has_prefix(name, NATIVE_SYM_FN_PREFIX) &&
        strcmp(cname, name + NATIVE_SYM_PREFIX_LEN(NATIVE_SYM_FN_PREFIX)) == 0)
      return &ir_inline_callees[i];
    if (native_sym_has_prefix(cname, NATIVE_SYM_FN_PREFIX) &&
        strcmp(cname + NATIVE_SYM_PREFIX_LEN(NATIVE_SYM_FN_PREFIX), name) == 0)
      return &ir_inline_callees[i];
  }
  return NULL;
}

static const ir_func_t *ir_find_inline_callee(const char *name) {
  const ir_inline_callee_t *entry = ir_find_inline_callee_entry(name);
  return entry ? entry->func : NULL;
}

static bool ir_func_is_inline_candidate(const ir_func_t *f) {
  if (!f || f->len == 0 || f->len > 48)
    return false;
  if (f->len > 24 && !native_profile_should_inline(f->len))
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op == IR_CALL || in->op == IR_PHI || in->op == IR_BR ||
        in->op == IR_BR_IF || (in->op == IR_LABEL && i > 0))
      return false;
    if (in->op == IR_STORE_LOCAL &&
        (in->imm < 0 || in->imm >= (int64_t)f->param_count))
      return false;
  }
  return true;
}

static bool ir_func_has_control_flow(const ir_func_t *f) {
  if (!f)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    ir_op_t op = f->data[i].op;
    if (op == IR_BR || op == IR_BR_IF || op == IR_PHI ||
        (op == IR_LABEL && i > 0))
      return true;
  }
  return false;
}

static bool ir_is_i64_binop(ir_op_t op) {
  return op == IR_ADD_I64 || op == IR_MUL_I64 || op == IR_SUB_I64 ||
         op == IR_AND_I64 || op == IR_OR_I64 || op == IR_XOR_I64 ||
         op == IR_SHL_I64 || op == IR_SAR_I64 || op == IR_DIV_I64 ||
         op == IR_MOD_I64;
}

/*
 * Ensure room for `extra` more instructions at index `at` (shifts tail).
 */
static bool ir_ensure_insert(ir_func_t *f, size_t at, size_t extra) {
  if (!f || extra == 0)
    return true;
  if (f->len + extra > f->cap) {
    size_t nc = f->cap ? f->cap * 2 : 64;
    while (nc < f->len + extra)
      nc *= 2;
    ir_inst_t *nd = native_realloc_array(f->data, nc, sizeof(*nd));
    if (!nd)
      return false;
    f->data = nd;
    f->cap = nc;
  }
  memmove(&f->data[at + extra], &f->data[at],
          (f->len - at) * sizeof(ir_inst_t));
  f->len += extra;
  return true;
}

typedef struct {
  bool known;
  int64_t value;
} ir_ipa_const_fact_t;

static bool ir_ipa_i64_binop(ir_op_t op) {
  return op == IR_ADD_I64 || op == IR_SUB_I64 || op == IR_MUL_I64 ||
         op == IR_AND_I64 || op == IR_OR_I64 || op == IR_XOR_I64 ||
         op == IR_SHL_I64 || op == IR_SAR_I64 || op == IR_ROR32_I64;
}

static bool ir_ipa_const_eval(ir_op_t op, int64_t a, int64_t b, ir_cmp_t cmp,
                              int64_t *out) {
  uint64_t ua = (uint64_t)a;
  uint64_t ub = (uint64_t)b;
  if (!out)
    return false;
  switch (op) {
  case IR_ADD_I64:
    *out = (int64_t)(ua + ub);
    return true;
  case IR_SUB_I64:
    *out = (int64_t)(ua - ub);
    return true;
  case IR_MUL_I64:
    *out = (int64_t)(ua * ub);
    return true;
  case IR_AND_I64:
    *out = (int64_t)(ua & ub);
    return true;
  case IR_OR_I64:
    *out = (int64_t)(ua | ub);
    return true;
  case IR_XOR_I64:
    *out = (int64_t)(ua ^ ub);
    return true;
  case IR_SHL_I64:
    *out = (int64_t)(ua << (ub & 63u));
    return true;
  case IR_SAR_I64:
    *out = (int64_t)(ua >> (ub & 63u));
    if (a < 0 && (ub & 63u) != 0)
      *out |= (int64_t)(UINT64_MAX << (64u - (ub & 63u)));
    return true;
  case IR_ROR32_I64: {
    uint32_t x = (uint32_t)ua;
    unsigned shift = (unsigned)(ub & 31u);
    uint32_t r = shift == 0 ? x : (x >> shift) | (x << (32u - shift));
    *out = (int64_t)r;
    return true;
  }
  case IR_CMP_I64: {
    bool result = false;
    switch (cmp) {
    case IR_CMP_EQ:
      result = a == b;
      break;
    case IR_CMP_NE:
      result = a != b;
      break;
    case IR_CMP_LT:
      result = a < b;
      break;
    case IR_CMP_LE:
      result = a <= b;
      break;
    case IR_CMP_GT:
      result = a > b;
      break;
    case IR_CMP_GE:
      result = a >= b;
      break;
    default:
      return false;
    }
    *out = result ? 1 : 0;
    return true;
  }
  default:
    return false;
  }
}

static bool ir_ipa_body_is_scalar_pure(const ir_func_t *callee) {
  if (!callee || callee->len == 0 || callee->param_count == 0)
    return callee && callee->len != 0;
  for (size_t i = 0; i < callee->len; ++i) {
    const ir_inst_t *in = &callee->data[i];
    unsigned effects = in->effects | ir_inst_effects(in);
    const unsigned forbidden =
        IR_EFFECT_READ_MEMORY | IR_EFFECT_WRITE_MEMORY | IR_EFFECT_VOLATILE |
        IR_EFFECT_MAY_TRAP | IR_EFFECT_ALLOCATION |
        IR_EFFECT_UNKNOWN_SIDE_EFFECT | IR_EFFECT_IO | IR_EFFECT_THREAD |
        IR_EFFECT_FFI | IR_EFFECT_FENV;
    if ((effects & forbidden) != 0)
      return false;
    switch (in->op) {
    case IR_NOP:
    case IR_LABEL:
    case IR_CONST_I64:
    case IR_COPY:
    case IR_LOAD_LOCAL:
    case IR_STORE_LOCAL:
    case IR_RET:
    case IR_ADD_I64:
    case IR_SUB_I64:
    case IR_MUL_I64:
    case IR_AND_I64:
    case IR_OR_I64:
    case IR_XOR_I64:
    case IR_SHL_I64:
    case IR_SAR_I64:
    case IR_ROR32_I64:
    case IR_CMP_I64:
      break;
    default:
      /*
       * In particular reject calls, branches, and every address operation.
       */
      return false;
    }
  }
  return true;
}

static bool ir_ipa_eval_callee(const ir_func_t *callee, const int64_t *args,
                               size_t arg_count, int64_t *result) {
  if (!callee || !args || !result || arg_count != callee->param_count ||
      !ir_ipa_body_is_scalar_pure(callee))
    return false;
  size_t value_count = callee->next_value > 0 ? (size_t)callee->next_value : 1;
  size_t local_count = callee->param_count;
  for (size_t i = 0; i < callee->len; ++i) {
    const ir_inst_t *in = &callee->data[i];
    if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL) && in->imm >= 0 &&
        (size_t)in->imm + 1 > local_count)
      local_count = (size_t)in->imm + 1;
  }
  ir_ipa_const_fact_t *facts = calloc(value_count, sizeof(*facts));
  ir_ipa_const_fact_t *locals =
      calloc(local_count ? local_count : 1, sizeof(*locals));
  if (!facts || !locals) {
    free(facts);
    free(locals);
    return false;
  }
  for (size_t i = 0; i < arg_count; ++i) {
    locals[i].known = true;
    locals[i].value = args[i];
  }
  bool found_return = false;
  int64_t return_value = 0;
  bool ok = true;
  for (size_t i = 0; ok && i < callee->len; ++i) {
    const ir_inst_t *in = &callee->data[i];
    int64_t value = 0;
    switch (in->op) {
    case IR_NOP:
    case IR_LABEL:
      break;
    case IR_CONST_I64:
      if (in->dst < 0 || (size_t)in->dst >= value_count) {
        ok = false;
        break;
      }
      facts[in->dst] = (ir_ipa_const_fact_t){true, in->imm};
      break;
    case IR_COPY:
      if (in->dst < 0 || in->a < 0 || (size_t)in->dst >= value_count ||
          (size_t)in->a >= value_count || !facts[in->a].known) {
        ok = false;
        break;
      }
      facts[in->dst] = facts[in->a];
      break;
    case IR_LOAD_LOCAL:
      if (in->dst < 0 || in->imm < 0 || (size_t)in->dst >= value_count ||
          (size_t)in->imm >= local_count || !locals[in->imm].known) {
        ok = false;
        break;
      }
      facts[in->dst] = locals[in->imm];
      break;
    case IR_STORE_LOCAL:
      if (in->imm < 0 || (size_t)in->imm >= local_count || in->a < 0 ||
          (size_t)in->a >= value_count || !facts[in->a].known) {
        ok = false;
        break;
      }
      locals[in->imm] = facts[in->a];
      break;
    case IR_RET:
      if (in->a < 0 || (size_t)in->a >= value_count || !facts[in->a].known) {
        ok = false;
        break;
      }
      return_value = facts[in->a].value;
      found_return = true;
      break;
    default:
      if (ir_ipa_i64_binop(in->op) || in->op == IR_CMP_I64) {
        if (in->dst < 0 || in->a < 0 || in->b < 0 ||
            (size_t)in->dst >= value_count || (size_t)in->a >= value_count ||
            (size_t)in->b >= value_count || !facts[in->a].known ||
            !facts[in->b].known ||
            !ir_ipa_const_eval(in->op, facts[in->a].value, facts[in->b].value,
                               in->cmp, &value)) {
          ok = false;
          break;
        }
        facts[in->dst] = (ir_ipa_const_fact_t){true, value};
      } else {
        ok = false;
      }
      break;
    }
  }
  free(facts);
  free(locals);
  if (!ok || !found_return)
    return false;
  *result = return_value;
  return true;
}

static bool ir_ipa_collect_constants(const ir_func_t *caller,
                                     ir_ipa_const_fact_t *facts) {
  if (!caller || !facts)
    return false;
  for (size_t i = 0; i < caller->len; ++i) {
    const ir_inst_t *in = &caller->data[i];
    if (in->dst < 0 || (size_t)in->dst >= (size_t)caller->next_value)
      continue;
    int64_t value = 0;
    if (in->op == IR_CONST_I64) {
      facts[in->dst] = (ir_ipa_const_fact_t){true, in->imm};
    } else if (in->op == IR_COPY && in->a >= 0 &&
               (size_t)in->a < (size_t)caller->next_value &&
               facts[in->a].known) {
      facts[in->dst] = facts[in->a];
    } else if ((ir_ipa_i64_binop(in->op) || in->op == IR_CMP_I64) &&
               in->a >= 0 && in->b >= 0 &&
               (size_t)in->a < (size_t)caller->next_value &&
               (size_t)in->b < (size_t)caller->next_value &&
               facts[in->a].known && facts[in->b].known &&
               ir_ipa_const_eval(in->op, facts[in->a].value, facts[in->b].value,
                                 in->cmp, &value)) {
      facts[in->dst] = (ir_ipa_const_fact_t){true, value};
    }
  }
  return true;
}

bool ir_ipa_constprop(ir_func_t *f) {
  if (!f || f->len == 0 || f->next_value <= 0 || ir_inline_callee_count == 0)
    return true;
  ir_ipa_const_fact_t *facts = calloc((size_t)f->next_value, sizeof(*facts));
  if (!facts)
    return false;
  ir_ipa_collect_constants(f, facts);
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op != IR_CALL || in->dst < 0 || !in->symbol ||
        !(in->flags & IR_INST_F_EFFECTS_KNOWN))
      continue;
    unsigned effects = ir_effective_effects(in);
    if ((effects &
         (IR_EFFECT_READ_MEMORY | IR_EFFECT_WRITE_MEMORY | IR_EFFECT_VOLATILE |
          IR_EFFECT_MAY_TRAP | IR_EFFECT_ALLOCATION |
          IR_EFFECT_UNKNOWN_SIDE_EFFECT | IR_EFFECT_IO | IR_EFFECT_THREAD |
          IR_EFFECT_FFI | IR_EFFECT_FENV)) != 0)
      continue;
    const ir_func_t *callee = ir_find_inline_callee(in->symbol);
    if (!callee || callee == f || in->imm < 0 ||
        in->imm != (int64_t)callee->param_count || in->imm > IR_CALL_MAX_ARGS)
      continue;
    int args[IR_CALL_MAX_ARGS];
    int argc = 0;
    if (!ir_call_args(in, f->next_value, args, IR_CALL_MAX_ARGS, &argc, NULL,
                      0) ||
        argc != in->imm)
      continue;
    int64_t arg_values[IR_CALL_MAX_ARGS];
    bool args_ok = true;
    for (int j = 0; j < argc; ++j) {
      if (args[j] < 0 || (size_t)args[j] >= (size_t)f->next_value ||
          !facts[args[j]].known) {
        args_ok = false;
        break;
      }
      arg_values[j] = facts[args[j]].value;
    }
    if (!args_ok)
      continue;
    int64_t result = 0;
    if (!ir_ipa_eval_callee(callee, arg_values, (size_t)argc, &result))
      continue;
    int dst = in->dst;
    ir_debug_loc_t debug = in->debug;
    free(in->extra_args);
    free(in->arg_sizes);
    free(in->phi_incoming);
    *in = (ir_inst_t){
        .op = IR_CONST_I64,
        .dst = dst,
        .imm = result,
        .debug = debug,
        .range = {
            .has_min = true, .has_max = true, .min = result, .max = result}};
    facts[dst] = (ir_ipa_const_fact_t){true, result};
    if (trace_enabled("TRACE_IPA_CP"))
      fprintf(stderr, "ipa-cp: %s -> %" PRId64 "\n", in->symbol, result);
  }
  free(facts);
  return true;
}

bool ir_inline_small(ir_func_t *f) {
  if (!f || ir_inline_callee_count == 0)
    return true;
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op != IR_CALL || !in->symbol)
      continue;
    /*
     * An extern may share its spelling with a runtime helper (for example
     * libc's `div`).  Its ABI and side effects belong to the foreign
     * declaration; never inline a same-named local body into it.
     */
    if (in->flags & IR_INST_F_EXTERN)
      continue;
    const ir_func_t *callee = ir_find_inline_callee(in->symbol);
    if (!callee || !ir_func_is_inline_candidate(callee))
      continue;
    size_t callee_ret_count = 0;
    for (size_t k = 0; k < callee->len; ++k)
      callee_ret_count += callee->data[k].op == IR_RET;

    /*
     * Constant-return fast path: replace the call with the constant ONLY
     * when EVERY return in the callee yields that SAME constant and the
     * body contains nothing observable (no calls, stores, or trapping
     * ops). The previous shape fired when ANY ret was constant, so a
     * callee like `if c { return 1 } expensive()` folded to 1 on every
     * path and silently dropped the other return's value.
     */
    int64_t ret_imm = 0;
    bool ret_const = true;
    bool saw_ret = false;
    for (size_t k = 0; k < callee->len && ret_const; ++k) {
      const ir_inst_t *c = &callee->data[k];
      if (c->op == IR_RET) {
        if (c->a < 0) {
          ret_const = false;
          break;
        }
        int64_t this_imm = 0;
        bool this_const = false;
        for (size_t j = 0; j < k; ++j) {
          if (callee->data[j].op == IR_CONST_I64 &&
              callee->data[j].dst == c->a) {
            this_imm = callee->data[j].imm;
            this_const = true;
          }
        }
        if (!this_const || (saw_ret && this_imm != ret_imm)) {
          ret_const = false;
          break;
        }
        ret_imm = this_imm;
        saw_ret = true;
        continue;
      }
      switch (c->op) {
      case IR_NOP:
      case IR_LABEL:
      case IR_BR:
      case IR_BR_IF:
      case IR_CONST_I64:
      case IR_COPY:
        continue;
      default:
        ret_const = false;
        break;
      }
    }
    if (ret_const && saw_ret && in->dst >= 0) {
      *in = (ir_inst_t){.op = IR_CONST_I64,
                        .dst = in->dst,
                        .imm = ret_imm,
                        .range = {.has_min = true,
                                  .has_max = true,
                                  .min = ret_imm,
                                  .max = ret_imm}};
      continue;
    }

    /*
     * Single-expression callees: load.local 0; op; ret — specialize when
     * one arg and pure unary/binary on that arg only.
     */
    if (callee->len == 3 && in->a >= 0 && in->dst >= 0 &&
        callee->data[0].op == IR_LOAD_LOCAL && callee->data[0].imm == 0 &&
        callee->data[2].op == IR_RET &&
        callee->data[2].a == callee->data[1].dst) {
      const ir_inst_t *op = &callee->data[1];
      if (ir_is_i64_binop(op->op)) {
        /*
         * Need const second operand in callee.
         */
        int64_t imm = 0;
        bool has_imm = false;
        if (op->a == callee->data[0].dst && op->b >= 0) {
          for (size_t j = 0; j < callee->len; ++j)
            if (callee->data[j].op == IR_CONST_I64 &&
                callee->data[j].dst == op->b) {
              imm = callee->data[j].imm;
              has_imm = true;
            }
        }
        if (has_imm) {
          /*
           * Expand call to: const imm; op arg, imm → dst
           */
          if (!ir_ensure_insert(f, i, 1))
            return false;
          int cdst = f->next_value++;
          int adst = in->dst;
          int arg = in->a;
          ir_op_t oop = op->op;
          f->data[i] = (ir_inst_t){
              .op = IR_CONST_I64,
              .dst = cdst,
              .imm = imm,
              .range = {
                  .has_min = true, .has_max = true, .min = imm, .max = imm}};
          f->data[i + 1] =
              (ir_inst_t){.op = oop, .dst = adst, .a = arg, .b = cdst};
          i++;
          continue;
        }
      }
    }

    /*
     * Generic two-parameter binary operation callee inlining:
     * trace return value back to an operation on parameters (add, mul, cmp,
     * etc.)
     */
    int b_op = -1, b_p0 = -1, b_p1 = -1;
    ir_cmp_t b_cmp = IR_CMP_EQ;
    int ret_val = -1;
    for (size_t k = 0; k < callee->len; ++k) {
      if (callee->data[k].op == IR_RET) {
        ret_val = callee->data[k].a;
        break;
      }
    }
    if (ret_val >= 0 && in->dst >= 0) {
      for (int depth = 0; depth < 16; ++depth) {
        int def_i = -1;
        for (size_t k = 0; k < callee->len; ++k) {
          if (callee->data[k].dst == ret_val) {
            def_i = (int)k;
            break;
          }
        }
        if (def_i < 0)
          break;
        const ir_inst_t *def = &callee->data[def_i];
        if (def->op == IR_COPY && def->a >= 0) {
          ret_val = def->a;
        } else if (ir_is_i64_binop(def->op) || def->op == IR_ADD_F64 ||
                   def->op == IR_SUB_F64 || def->op == IR_MUL_F64 ||
                   def->op == IR_DIV_F64 || def->op == IR_CMP_I64 ||
                   def->op == IR_CMP_F64) {
          int p0 = def->a, p1 = def->b;
          int param0 = (p0 >= 0 && p0 < (int)callee->param_count) ? p0 : -1;
          int param1 = (p1 >= 0 && p1 < (int)callee->param_count) ? p1 : -1;
          for (size_t k = 0; k < callee->len; ++k) {
            const ir_inst_t *c = &callee->data[k];
            if (c->dst == p0 && c->op == IR_LOAD_LOCAL && c->imm >= 0 &&
                c->imm < (int64_t)callee->param_count)
              param0 = (int)c->imm;
            if (c->dst == p1 && c->op == IR_LOAD_LOCAL && c->imm >= 0 &&
                c->imm < (int64_t)callee->param_count)
              param1 = (int)c->imm;
            if (c->dst == p0 && c->op == IR_COPY && c->a >= 0 &&
                c->a < (int)callee->param_count)
              param0 = c->a;
            if (c->dst == p1 && c->op == IR_COPY && c->a >= 0 &&
                c->a < (int)callee->param_count)
              param1 = c->a;
          }
          if (param0 >= 0 && param1 >= 0) {
            b_op = def->op;
            b_p0 = param0;
            b_p1 = param1;
            b_cmp = def->cmp;
          }
          break;
        } else
          break;
      }
    }
    if (callee_ret_count == 1 && b_op >= 0 && b_p0 >= 0 && b_p1 >= 0 &&
        (in->imm >= 2 || (in->a >= 0 && in->b >= 0))) {
      int call_args[6] = {in->a, in->b, in->c, in->d, in->e, in->f};
      int arg0 = b_p0 < 6 ? call_args[b_p0] : -1;
      int arg1 = b_p1 < 6 ? call_args[b_p1] : -1;
      if (arg0 >= 0 && arg1 >= 0) {
        *in = (ir_inst_t){.op = (ir_op_t)b_op,
                          .dst = in->dst,
                          .a = arg0,
                          .b = arg1,
                          .cmp = b_cmp};
        continue;
      }
    }

    /*
     * Three-inst with const in middle: load0; const; binop; ret (len 4).
     */
    if (callee->len == 4 && in->a >= 0 && in->dst >= 0 &&
        callee->data[0].op == IR_LOAD_LOCAL && callee->data[0].imm == 0 &&
        callee->data[1].op == IR_CONST_I64 &&
        ir_is_i64_binop(callee->data[2].op) &&
        callee->data[2].a == callee->data[0].dst &&
        callee->data[2].b == callee->data[1].dst &&
        callee->data[3].op == IR_RET &&
        callee->data[3].a == callee->data[2].dst) {
      if (!ir_ensure_insert(f, i, 1))
        return false;
      int cdst = f->next_value++;
      int adst = in->dst;
      int arg = in->a;
      int64_t imm = callee->data[1].imm;
      ir_op_t oop = callee->data[2].op;
      f->data[i] = (ir_inst_t){
          .op = IR_CONST_I64,
          .dst = cdst,
          .imm = imm,
          .range = {.has_min = true, .has_max = true, .min = imm, .max = imm}};
      f->data[i + 1] = (ir_inst_t){.op = oop, .dst = adst, .a = arg, .b = cdst};
      i++;
      continue;
    }

    /*
     * General pure body splice (≤12 insts): map load.local p → arg, remap
     * temps, replace CALL with inlined stream ending in COPY to call dst.
     */
    if (callee_ret_count == 1 && callee->len <= 14 && callee->len >= 2 &&
        in->dst >= 0) {
      int args[6] = {in->a, in->b, in->c, in->d, in->e, in->f};
      int arity = (int)in->imm;
      if (arity < 0)
        arity = 0;
      if (arity > 6)
        arity = 6;
      bool ok_s = true;
      int max_loc = -1;
      for (size_t k = 0; k < callee->len; ++k) {
        const ir_inst_t *c = &callee->data[k];
        if (c->op == IR_NOP || c->op == IR_RET || c->op == IR_LABEL)
          continue;
        if (c->op == IR_LOAD_LOCAL) {
          if (c->imm > max_loc)
            max_loc = (int)c->imm;
          continue;
        }
        if (c->op == IR_STORE_LOCAL) {
          ok_s = false;
          break;
        }
        if (c->op == IR_CONST_I64 || c->op == IR_CONST_F64 ||
            c->op == IR_COPY || ir_is_i64_binop(c->op) || c->op == IR_ADD_F64 ||
            c->op == IR_SUB_F64 || c->op == IR_MUL_F64 || c->op == IR_DIV_F64 ||
            c->op == IR_CMP_I64 || c->op == IR_CMP_F64)
          continue;
        ok_s = false;
        break;
      }
      if (ok_s && max_loc < arity) {
        size_t body_n = 0;
        for (size_t k = 0; k < callee->len; ++k)
          if (callee->data[k].op != IR_RET && callee->data[k].op != IR_NOP &&
              callee->data[k].op != IR_LABEL)
            body_n++;
        if (body_n > 0 && body_n <= 12) {
          int *vmap = NULL;
          if (callee->next_value > 0) {
            vmap = calloc((size_t)callee->next_value, sizeof(int));
            if (!vmap)
              return false;
            for (int v = 0; v < callee->next_value; ++v)
              vmap[v] = -1;
          }
          int call_dst = in->dst;
          if (!ir_ensure_insert(f, i, body_n)) {
            free(vmap);
            return false;
          }
          size_t w = i;
          for (size_t k = 0; k < callee->len; ++k) {
            const ir_inst_t *c = &callee->data[k];
            if (c->op == IR_NOP || c->op == IR_LABEL)
              continue;
            if (c->op == IR_RET) {
              int src = -1;
              if (c->a >= 0 && vmap && c->a < callee->next_value &&
                  vmap[c->a] >= 0)
                src = vmap[c->a];
              else if (c->a >= 0 && c->a < arity)
                src = args[c->a];
              if (src >= 0)
                f->data[w++] = (ir_inst_t){
                    .op = IR_COPY, .dst = call_dst, .a = src, .b = -1};
              continue;
            }
            if (c->op == IR_LOAD_LOCAL && c->imm >= 0 && (int)c->imm < arity) {
              int nd = f->next_value++;
              if (vmap && c->dst >= 0 && c->dst < callee->next_value)
                vmap[c->dst] = nd;
              f->data[w++] = (ir_inst_t){
                  .op = IR_COPY, .dst = nd, .a = args[c->imm], .b = -1};
              continue;
            }
            ir_inst_t ni = *c;
            if (ni.dst >= 0) {
              int nd = f->next_value++;
              if (vmap && ni.dst < callee->next_value)
                vmap[ni.dst] = nd;
              ni.dst = nd;
            }
            if (ni.a >= 0 && vmap && ni.a < callee->next_value &&
                vmap[ni.a] >= 0)
              ni.a = vmap[ni.a];
            if (ni.b >= 0 && vmap && ni.b < callee->next_value &&
                vmap[ni.b] >= 0)
              ni.b = vmap[ni.b];
            f->data[w++] = ni;
          }
          for (size_t z = w; z <= i + body_n && z < f->len; ++z)
            f->data[z] = (ir_inst_t){.op = IR_NOP, .dst = -1, .a = -1, .b = -1};
          free(vmap);
          i = w > 0 ? w - 1 : i;
          continue;
        }
      }
    }
  }
  return true;
}

/*
 * Opt-in inliner remarks.  Keep explanation work off the optimizer fast path
 * unless explicitly requested so normal compilation does not allocate or
 * format diagnostics.
 */
static bool ir_inline_trace_enabled(void) {
  return trace_enabled("TRACE_INLINE");
}

static void ir_inline_trace(const ir_func_t *caller, size_t call_idx,
                            const char *callee, const char *status,
                            const char *reason) {
  if (!ir_inline_trace_enabled())
    return;
  const ir_inst_t *call =
      caller && call_idx < caller->len ? &caller->data[call_idx] : NULL;
  const char *file = call && call->debug.file ? call->debug.file : "<unknown>";
  unsigned line = call ? call->debug.line : 0;
  unsigned column = call ? call->debug.column : 0;
  char message[1024];
  snprintf(message, sizeof(message),
           "inlining %s at instruction %zu for '%s': %s",
           status ? status : "remark", call_idx, callee ? callee : "<unknown>",
           reason ? reason : "none");
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_NATIVE_OPTIMIZER_REMARK, file,
                      line, column, 0, 0, message);
}

static bool ir_inline_value_is_const(const ir_func_t *f, size_t before,
                                     int value) {
  if (!f || value < 0)
    return false;
  if (before > f->len)
    before = f->len;
  for (size_t i = before; i-- > 0;) {
    const ir_inst_t *in = &f->data[i];
    if (in->dst != value)
      continue;
    return in->op == IR_CONST_I64 || in->op == IR_CONST_F64 ||
           in->op == IR_CONST_F32;
  }
  return false;
}

/*
 * Cheap structural loop-depth estimate for profitability.  Canonical IR
 * loops carry a backward branch to an earlier label; count the intervals that
 * contain the call.  This is deliberately only a cost-model hint: legality
 * and correctness never depend on the estimate, and deeply nested credit is
 * capped by the caller below.
 */
static size_t ir_inline_static_loop_depth(const ir_func_t *f, size_t call_idx) {
  if (!f || call_idx >= f->len)
    return 0;
  size_t depth = 0;
  for (size_t i = call_idx + 1; i < f->len; ++i) {
    const ir_inst_t *term = &f->data[i];
    if (term->op != IR_BR && term->op != IR_BR_IF)
      continue;
    size_t target = SIZE_MAX;
    for (size_t j = 0; j <= call_idx; ++j) {
      if (f->data[j].op == IR_LABEL && f->data[j].imm == term->imm) {
        target = j;
        break;
      }
    }
    if (target != SIZE_MAX && target <= call_idx) {
      ++depth;
      if (depth == 3)
        break;
    }
  }
  return depth;
}

typedef size_t ir_inline_expansion_t;

/*
 * Immutable ancestry nodes replace the old fixed six-symbol expansion stack.
 * An instruction stores only a node index; descendants append one node and
 * share their parent's prefix.  Exact cycle detection is therefore O(depth)
 * with no arbitrary call-chain depth limit, while the pass-wide splice budget
 * below remains the sole code-growth bound.
 */
typedef struct {
  const char *symbol;
  size_t parent;
} ir_inline_chain_node_t;

typedef struct {
  ir_inline_chain_node_t *data;
  size_t len;
  size_t cap;
} ir_inline_chain_t;

static bool ir_inline_expansion_allows(const ir_inline_chain_t *chain,
                                       ir_inline_expansion_t expansion,
                                       const char *callee_symbol) {
  if (!chain || !callee_symbol)
    return false;
  for (size_t at = expansion; at != SIZE_MAX;) {
    if (at >= chain->len)
      return false;
    const ir_inline_chain_node_t *node = &chain->data[at];
    if (!node->symbol || strcmp(node->symbol, callee_symbol) == 0)
      return false;
    at = node->parent;
  }
  return true;
}

static bool ir_inline_chain_push(ir_inline_chain_t *chain,
                                 ir_inline_expansion_t parent,
                                 const char *symbol,
                                 ir_inline_expansion_t *out) {
  if (!chain || !symbol || !out)
    return false;
  if (chain->len == chain->cap) {
    size_t next = chain->cap ? chain->cap * 2u : 16u;
    if (next < chain->cap)
      return false;
    ir_inline_chain_node_t *data =
        native_realloc_array(chain->data, next, sizeof(*data));
    if (!data)
      return false;
    chain->data = data;
    chain->cap = next;
  }
  *out = chain->len;
  chain->data[chain->len++] =
      (ir_inline_chain_node_t){.symbol = symbol, .parent = parent};
  return true;
}

static bool ir_inline_expansion_reserve(ir_inline_expansion_t **expansions,
                                        size_t *capacity, size_t needed) {
  if (needed <= *capacity)
    return true;
  size_t next_capacity = *capacity ? *capacity : 16;
  while (next_capacity < needed) {
    if (next_capacity > SIZE_MAX / 2) {
      next_capacity = needed;
      break;
    }
    next_capacity *= 2;
  }
  ir_inline_expansion_t *next =
      native_realloc_array(*expansions, next_capacity, sizeof(*next));
  if (!next)
    return false;
  *expansions = next;
  *capacity = next_capacity;
  return true;
}

static void ir_inline_expansion_splice(ir_inline_expansion_t *expansions,
                                       size_t old_len, size_t call_idx,
                                       size_t inserted,
                                       ir_inline_expansion_t child) {
  memmove(&expansions[call_idx + inserted], &expansions[call_idx + 1],
          (old_len - call_idx - 1) * sizeof(*expansions));
  for (size_t i = 0; i < inserted; ++i)
    expansions[call_idx + i] = child;
}

/*
 * Cost model for inlining.  Profile heat raises the size budget, constants and
 * optimization-exposing operations add a bounded benefit credit, while a high
 * temporary-value count approximates post-inline register-pressure growth.
 */
static bool ir_should_inline_general(const ir_func_t *caller,
                                     const ir_inst_t *call,
                                     const ir_func_t *callee, size_t call_idx,
                                     const ir_inline_chain_t *chain,
                                     ir_inline_expansion_t expansion,
                                     const char *callee_symbol) {
  const char *symbol = call ? call->symbol : NULL;
  if (!caller || !call || !callee || callee == caller || callee->len == 0 ||
      call->imm < 0 || call->imm > IR_CALL_MAX_ARGS ||
      (call->flags & (IR_INST_F_SRET | IR_INST_F_EXTERN))) {
    ir_inline_trace(caller, call_idx, symbol, "reject",
                    "unsupported call shape or recursive/sret callee");
    return false;
  }

  if (!ir_inline_expansion_allows(chain, expansion, callee_symbol)) {
    ir_inline_trace(caller, call_idx, symbol, "reject",
                    "symbol-recursive inline expansion");
    return false;
  }

  /*
   * Qualified calls are commonly attached-method/module dispatches.  Their
   * names are also intentionally matched by leaf during reachability, while
   * the CFG inliner rewrites labels and continuation edges.  Keeping a
   * control-flow body as a real call preserves the nominal owner and avoids
   * conflating two qualified methods that share a leaf name.  Straight-line
   * qualified helpers remain eligible for the cheap/safe path below.
   */
  if (symbol && strchr(symbol, '.') && ir_func_has_control_flow(callee)) {
    ir_inline_trace(caller, call_idx, symbol, "reject",
                    "qualified control-flow callee remains out of line");
    return false;
  }

  uint64_t block_heat = native_profile_block_hot(call_idx);
  uint64_t loop_heat = native_profile_loop_hot(call_idx);
  uint64_t edge_heat = native_profile_edge_hot(call_idx, call_idx + 1);
  bool hot = (native_profile_steps() > 10000 && edge_heat > 100) ||
             (native_profile_steps() > 1000 && block_heat > 50) ||
             loop_heat >= 32;
  size_t max_callee_size = hot ? 256 : 192;

  int args[IR_CALL_MAX_ARGS];
  int arity = 0;
  if (!ir_call_args(call, caller->next_value, args, IR_CALL_MAX_ARGS, &arity,
                    NULL, 0)) {
    ir_inline_trace(caller, call_idx, symbol, "reject",
                    "malformed call argument vector");
    return false;
  }

  size_t constant_args = 0;
  for (int a = 0; a < arity; ++a)
    if (ir_inline_value_is_const(caller, call_idx, args[a]))
      ++constant_args;
  size_t static_loop_depth = ir_inline_static_loop_depth(caller, call_idx);

  /*
   * A call in a statically-recognizable loop pays its overhead every
   * iteration even when runtime profile data is unavailable (the normal
   * ahead-of-time / warm-no-exec benchmark case).  The old 64-instruction
   * ceiling therefore rejected medium-sized loop helpers before later
   * scalarization/BCE/vectorization could see through the call boundary.
   * Keep straight-line cold callers conservative, but give repeated static
   * loop calls the same first-tier budget as a hot call, and a little more
   * for nested loops where the amortized benefit is larger.
   */
  if (static_loop_depth >= 2 && max_callee_size < 384)
    max_callee_size = 384;
  else if (static_loop_depth >= 1 && max_callee_size < 256)
    max_callee_size = 256;

  size_t optimization_credit = constant_args * 8 + static_loop_depth * 12;
  for (size_t k = 0; k < callee->len; ++k) {
    const ir_inst_t *in = &callee->data[k];
    /*
     * Immutable parameter loads are substituted with caller SSA arguments.
     * Mutable/address-taken formals are legal too: the clone path materializes
     * only those bindings into fresh caller-local slots before entering the
     * cloned body.
     */
    if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL ||
         in->op == IR_ADDR_LOCAL) &&
        (in->imm < 0 || in->imm >= INT_MAX)) {
      ir_inline_trace(caller, call_idx, symbol, "reject",
                      "callee has an invalid local-slot reference");
      return false;
    }
    if (in->op == IR_ALLOCA)
      optimization_credit += 4;
    else if (in->op == IR_BOUNDS_CHECK)
      optimization_credit += 3;
  }
  if (optimization_credit > 64)
    optimization_credit = 64;

  size_t pressure_penalty = 0;
  if (callee->next_value > 32) {
    pressure_penalty = (size_t)(callee->next_value - 32) / 2;
    /*
     * Register pressure still matters, but an unbounded synthetic penalty
     * used to defeat otherwise-profitable repeated-call inlining.
     */
    if (static_loop_depth && pressure_penalty > 64)
      pressure_penalty = 64;
  }
  size_t effective_size = callee->len;
  if (pressure_penalty > SIZE_MAX - effective_size)
    effective_size = SIZE_MAX;
  else
    effective_size += pressure_penalty;
  size_t budget = max_callee_size;
  if (optimization_credit <= SIZE_MAX - budget)
    budget += optimization_credit;

  if (effective_size > budget) {
    ir_inline_trace(caller, call_idx, symbol, "reject",
                    "code-size/register-pressure cost exceeds benefit budget");
    return false;
  }

  ir_inline_trace(
      caller, call_idx, symbol, "accept",
      hot ? "hot call is legal and profitable"
          : (static_loop_depth
                 ? "loop nesting raises repeated-call benefit"
                 : (constant_args ? "constant exposure offsets inline cost"
                                  : "legal callee fits inline budget")));
  return true;
}

static bool ir_inline_push(ir_func_t *f, ir_inst_t in) {
  /*
   * Synthesized control-flow/local instructions must carry the same canonical
   * effect mask as instructions emitted through ir_emit().  Recompute here
   * so clone/splice helpers cannot accidentally leave stale metadata behind.
   */
  in.effects = ir_inst_effects(&in);
  if (f->len == f->cap) {
    size_t cap = f->cap ? f->cap * 2 : 32;
    ir_inst_t *data = native_realloc_array(f->data, cap, sizeof(*data));
    if (!data)
      return false;
    f->data = data;
    f->cap = cap;
  }
  f->data[f->len++] = in;
  return true;
}

/*
 * Move instruction-owned arrays from a deep-cloned callee into `body`.
 */
static bool ir_inline_take(ir_func_t *body, ir_inst_t *in) {
  if (!ir_inline_push(body, *in))
    return false;
  in->extra_args = NULL;
  in->extra_args_len = 0;
  in->arg_sizes = NULL;
  in->phi_incoming = NULL;
  in->phi_incoming_len = 0;
  return true;
}

static bool ir_inline_next_label(const ir_func_t *f, int64_t *out) {
  int64_t next = 0;
  for (size_t i = 0; i < f->len; ++i) {
    if (f->data[i].op != IR_LABEL || f->data[i].imm < next)
      continue;
    if (f->data[i].imm == INT64_MAX)
      return false;
    next = f->data[i].imm + 1;
  }
  *out = next;
  return true;
}

static int ir_inline_block_for_label(const ir_cfg_t *cfg, int64_t label) {
  for (size_t b = 0; b < cfg->block_count; ++b)
    if (cfg->block_label[b] == label)
      return (int)b;
  return -1;
}

static int ir_inline_value(const int *vmap, int n, int value) {
  return value < 0 ? value : (!vmap || value >= n ? -1 : vmap[value]);
}

static int ir_inline_local_count(const ir_func_t *f) {
  int max_slot = -1;
  if (!f)
    return 0;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL ||
         in->op == IR_ADDR_LOCAL) &&
        in->imm >= 0 && in->imm < INT_MAX && in->imm > max_slot)
      max_slot = (int)in->imm;
  }
  return max_slot + 1;
}

/*
 * Clone a callee with fresh SSA values and labels. PHIs are remapped from a
 * complete value map (including backedges), all RETs converge at a fresh
 * continuation PHI, and nested calls retain deep-copied owned metadata.
 */
static size_t ir_inline_clone_body(ir_func_t *caller, size_t call_idx,
                                   const ir_func_t *callee,
                                   const int *arg_values, int arity,
                                   int call_dst, int *out_ret_dst) {
  if (!caller || !callee || callee->len == 0 || call_idx >= caller->len ||
      arity < 0 || arity > IR_CALL_MAX_ARGS)
    return 0;

  ir_func_t clone = {0}, body = {0};
  ir_cfg_t ccfg = {0}, fcfg = {0};
  int *vmap = NULL, *ret_values = NULL;
  int64_t *labels = NULL, *ret_labels = NULL;
  bool materialized_formal[IR_CALL_MAX_ARGS] = {false};
  int formal_local[IR_CALL_MAX_ARGS];
  int caller_local_count = 0, callee_local_count = 0, local_base = 0;
  int materialized_count = 0;
  int next_value = caller->next_value;
  int64_t next_label = 0, continuation = -1;
  size_t ret_count = 0, ret_at = 0, committed = 0;
  size_t call_block = 0;
  int64_t old_pred_label = -1;
  bool ok = false;

  if (!ir_func_clone(callee, &clone) || !ir_cfg_build_topology(&clone, &fcfg) ||
      fcfg.block_count == 0 || !ir_cfg_build_topology(caller, &ccfg))
    goto done;
  caller_local_count = ir_inline_local_count(caller);
  callee_local_count = ir_inline_local_count(&clone);
  for (int p = 0; p < IR_CALL_MAX_ARGS; ++p)
    formal_local[p] = -1;
  for (size_t i = 0; i < clone.len; ++i) {
    const ir_inst_t *in = &clone.data[i];
    if ((in->op != IR_STORE_LOCAL && in->op != IR_ADDR_LOCAL) || in->imm < 0 ||
        in->imm >= arity)
      continue;
    if (!materialized_formal[in->imm]) {
      materialized_formal[in->imm] = true;
      ++materialized_count;
    }
  }
  int private_count =
      callee_local_count > arity ? callee_local_count - arity : 0;
  if (materialized_count > INT_MAX - private_count ||
      caller_local_count > INT_MAX - (materialized_count + private_count))
    goto done;
  local_base = caller_local_count;
  int next_formal_local = local_base;
  for (int p = 0; p < arity; ++p)
    if (materialized_formal[p])
      formal_local[p] = next_formal_local++;
  call_block = ccfg.inst_block[call_idx];
  old_pred_label = ccfg.block_label[call_block];

  /*
   * Inlining materializes the implicit invocation edge. An entry PHI has no
   * encoded value for that edge, so keep that unusual CFG shape out.
   */
  {
    size_t at = fcfg.block_start[0];
    if (at < fcfg.block_end[0] && clone.data[at].op == IR_LABEL)
      ++at;
    while (at < fcfg.block_end[0] && clone.data[at].op == IR_NOP)
      ++at;
    if (at < fcfg.block_end[0] && clone.data[at].op == IR_PHI)
      goto done;
  }

  /*
   * Do not let the cloned function physically fall through into caller code.
   */
  {
    size_t end = clone.len;
    while (end > 0 && (clone.data[end - 1].op == IR_NOP ||
                       clone.data[end - 1].op == IR_LABEL))
      --end;
    if (end == 0 ||
        (clone.data[end - 1].op != IR_RET && clone.data[end - 1].op != IR_BR))
      goto done;
  }

  if (!ir_inline_next_label(caller, &next_label) ||
      fcfg.block_count > (size_t)(INT64_MAX - next_label))
    goto done;
  labels = native_malloc_array(fcfg.block_count, sizeof(*labels));
  if (!labels)
    goto done;
  for (size_t b = 0; b < fcfg.block_count; ++b)
    labels[b] = next_label++;
  if (next_label == INT64_MAX)
    goto done;
  continuation = next_label++;

  if (clone.next_value > 0) {
    vmap = native_malloc_array((size_t)clone.next_value, sizeof(*vmap));
    if (!vmap)
      goto done;
    for (int v = 0; v < clone.next_value; ++v)
      vmap[v] = -1;
  }

  /*
   * Allocate every definition up front so PHI backedge values remap even when
   * their defining instruction appears later in linear order.
   */
  for (size_t i = 0; i < clone.len; ++i) {
    ir_inst_t *in = &clone.data[i];
    if (in->dst < 0)
      continue;
    if (!vmap || in->dst >= clone.next_value)
      goto done;
    if (in->op == IR_LOAD_LOCAL && in->imm >= 0 && in->imm < arity &&
        !materialized_formal[in->imm]) {
      int actual = arg_values ? arg_values[in->imm] : -1;
      if (actual < 0 || actual >= caller->next_value)
        goto done;
      vmap[in->dst] = actual;
    } else {
      if (next_value == INT_MAX)
        goto done;
      vmap[in->dst] = next_value++;
    }
  }

  for (size_t i = 0; i < clone.len; ++i)
    if (clone.data[i].op == IR_RET)
      ++ret_count;
  if (call_dst >= 0 && ret_count == 0)
    goto done;
  if (ret_count) {
    ret_labels = native_malloc_array(ret_count, sizeof(*ret_labels));
    if (!ret_labels)
      goto done;
    if (call_dst >= 0) {
      ret_values = native_malloc_array(ret_count, sizeof(*ret_values));
      if (!ret_values)
        goto done;
    }
  }

  for (size_t b = 0; b < fcfg.block_count; ++b) {
    if (!ir_inline_push(&body, (ir_inst_t){.op = IR_LABEL,
                                           .dst = -1,
                                           .a = -1,
                                           .b = -1,
                                           .c = -1,
                                           .d = -1,
                                           .e = -1,
                                           .f = -1,
                                           .imm = labels[b]}))
      goto done;

    if (b == 0) {
      for (int p = 0; p < arity; ++p) {
        if (!materialized_formal[p])
          continue;
        int actual = arg_values ? arg_values[p] : -1;
        if (actual < 0 || actual >= caller->next_value || formal_local[p] < 0)
          goto done;
        if (!ir_inline_push(&body,
                            (ir_inst_t){.op = IR_STORE_LOCAL,
                                        .dst = -1,
                                        .a = actual,
                                        .b = -1,
                                        .c = -1,
                                        .d = -1,
                                        .e = -1,
                                        .f = -1,
                                        .imm = formal_local[p],
                                        .effects = IR_EFFECT_WRITE_LOCAL}))
          goto done;
      }
    }

    for (size_t i = fcfg.block_start[b]; i < fcfg.block_end[b]; ++i) {
      ir_inst_t *in = &clone.data[i];
      if (in->op == IR_NOP || in->op == IR_LABEL ||
          (in->op == IR_LOAD_LOCAL && in->imm >= 0 && in->imm < arity &&
           !materialized_formal[in->imm]))
        continue;

      if (in->op == IR_RET) {
        ret_labels[ret_at] = labels[b];
        if (call_dst >= 0) {
          int value = ir_inline_value(vmap, clone.next_value, in->a);
          if (value < 0 || next_value == INT_MAX)
            goto done;
          ret_values[ret_at] = next_value;
          if (!ir_inline_push(&body, (ir_inst_t){.op = IR_COPY,
                                                 .dst = next_value++,
                                                 .a = value,
                                                 .b = -1,
                                                 .c = -1,
                                                 .d = -1,
                                                 .e = -1,
                                                 .f = -1}))
            goto done;
        }
        ++ret_at;
        if (!ir_inline_push(&body, (ir_inst_t){.op = IR_BR,
                                               .dst = -1,
                                               .a = -1,
                                               .b = -1,
                                               .c = -1,
                                               .d = -1,
                                               .e = -1,
                                               .f = -1,
                                               .imm = continuation}))
          goto done;
        continue;
      }

      if (in->op == IR_BR || in->op == IR_BR_IF) {
        int target = ir_inline_block_for_label(&fcfg, in->imm);
        if (target < 0)
          goto done;
        in->imm = labels[target];
        if (in->op == IR_BR_IF &&
            (in->a = ir_inline_value(vmap, clone.next_value, in->a)) < 0)
          goto done;
      } else if (in->op == IR_PHI) {
        in->dst = ir_inline_value(vmap, clone.next_value, in->dst);
        if (in->dst < 0)
          goto done;
        for (size_t p = 0; p < in->phi_incoming_len; ++p) {
          int pred = ir_inline_block_for_label(
              &fcfg, in->phi_incoming[p].predecessor_label);
          int value = ir_inline_value(vmap, clone.next_value,
                                      in->phi_incoming[p].value);
          if (pred < 0 || value < 0)
            goto done;
          in->phi_incoming[p].predecessor_label = labels[pred];
          in->phi_incoming[p].value = value;
        }
      } else {
        if ((in->op == IR_LOAD_LOCAL || in->op == IR_STORE_LOCAL ||
             in->op == IR_ADDR_LOCAL) &&
            in->imm >= 0) {
          if (in->imm < arity) {
            if (!materialized_formal[in->imm] || formal_local[in->imm] < 0)
              goto done;
            in->imm = formal_local[in->imm];
          } else {
            int64_t offset = in->imm - arity;
            int64_t mapped = (int64_t)local_base + materialized_count + offset;
            if (mapped < 0 || mapped >= INT_MAX)
              goto done;
            in->imm = mapped;
          }
        }
        if (in->dst >= 0 &&
            (in->dst = ir_inline_value(vmap, clone.next_value, in->dst)) < 0)
          goto done;
        int *ops[] = {&in->a, &in->b, &in->c, &in->d, &in->e, &in->f};
        for (size_t p = 0; p < sizeof(ops) / sizeof(ops[0]); ++p)
          if (*ops[p] >= 0 &&
              (*ops[p] = ir_inline_value(vmap, clone.next_value, *ops[p])) < 0)
            goto done;
        for (size_t p = 0; p < in->extra_args_len; ++p)
          if ((in->extra_args[p] = ir_inline_value(vmap, clone.next_value,
                                                   in->extra_args[p])) < 0)
            goto done;
      }

      if (!ir_inline_take(&body, in))
        goto done;
    }
  }

  if (!ir_inline_push(&body, (ir_inst_t){.op = IR_LABEL,
                                         .dst = -1,
                                         .a = -1,
                                         .b = -1,
                                         .c = -1,
                                         .d = -1,
                                         .e = -1,
                                         .f = -1,
                                         .imm = continuation}))
    goto done;
  if (call_dst >= 0) {
    ir_phi_incoming_t *incoming =
        native_malloc_array(ret_count, sizeof(*incoming));
    if (!incoming)
      goto done;
    for (size_t r = 0; r < ret_count; ++r)
      incoming[r] = (ir_phi_incoming_t){ret_labels[r], ret_values[r]};
    if (!ir_inline_push(&body, (ir_inst_t){.op = IR_PHI,
                                           .dst = call_dst,
                                           .a = -1,
                                           .b = -1,
                                           .c = -1,
                                           .d = -1,
                                           .e = -1,
                                           .f = -1,
                                           .phi_incoming = incoming,
                                           .phi_incoming_len = ret_count})) {
      free(incoming);
      goto done;
    }
  }

  if (body.len == 0 || body.len > SIZE_MAX - (caller->len - 1))
    goto done;
  size_t new_len = caller->len - 1 + body.len;
  if (new_len > caller->cap) {
    ir_inst_t *data =
        native_realloc_array(caller->data, new_len, sizeof(*data));
    if (!data)
      goto done;
    caller->data = data;
    caller->cap = new_len;
  }
  if (clone.owned_symbols_len > SIZE_MAX - caller->owned_symbols_len)
    goto done;
  size_t owned_need = caller->owned_symbols_len + clone.owned_symbols_len;
  if (owned_need > caller->owned_symbols_cap) {
    char **owned =
        native_realloc_array(caller->owned_symbols, owned_need, sizeof(*owned));
    if (!owned)
      goto done;
    caller->owned_symbols = owned;
    caller->owned_symbols_cap = owned_need;
  }

  ir_inst_discard(&caller->data[call_idx]);
  size_t tail = caller->len - call_idx - 1;
  memmove(&caller->data[call_idx + body.len], &caller->data[call_idx + 1],
          tail * sizeof(*caller->data));
  memcpy(&caller->data[call_idx], body.data, body.len * sizeof(*caller->data));
  caller->len = new_len;
  caller->next_value = next_value;
  for (size_t i = 0; i < clone.owned_symbols_len; ++i)
    caller->owned_symbols[caller->owned_symbols_len++] = clone.owned_symbols[i];

  /*
   * The original post-call tail is now in the continuation block. Update PHI
   * edges in each old successor to name that block instead of the split one.
   */
  size_t delta = body.len - 1;
  for (size_t e = ccfg.succ_offsets[call_block];
       e < ccfg.succ_offsets[call_block + 1]; ++e) {
    size_t at = ccfg.block_start[ccfg.succ_blocks[e]];
    if (at > call_idx)
      at += delta;
    if (at < caller->len && caller->data[at].op == IR_LABEL)
      ++at;
    while (at < caller->len &&
           (caller->data[at].op == IR_NOP || caller->data[at].op == IR_PHI)) {
      if (caller->data[at].op == IR_PHI)
        for (size_t p = 0; p < caller->data[at].phi_incoming_len; ++p)
          if (caller->data[at].phi_incoming[p].predecessor_label ==
              old_pred_label)
            caller->data[at].phi_incoming[p].predecessor_label = continuation;
      ++at;
    }
  }

  committed = body.len;
  free(body.data);
  body.data = NULL;
  body.len = body.cap = 0;
  free(clone.owned_symbols);
  clone.owned_symbols = NULL;
  clone.owned_symbols_len = clone.owned_symbols_cap = 0;
  if (out_ret_dst)
    *out_ret_dst = call_dst;
  ok = true;

done:
  ir_func_free(&body);
  ir_func_free(&clone);
  ir_cfg_free(&ccfg);
  ir_cfg_free(&fcfg);
  free(vmap);
  free(labels);
  free(ret_values);
  free(ret_labels);
  return ok ? committed : 0;
}

/*
 * General inliner: inline profitable calls using the above machinery.
 */
bool ir_inline_general(ir_func_t *f) {
  if (!f || ir_inline_callee_count == 0)
    return true;

  ir_inline_expansion_t *expansions = NULL;
  size_t expansion_capacity = 0;
  ir_inline_chain_t chain = {0};
  if (f->len) {
    expansions = native_malloc_array(f->len, sizeof(*expansions));
    if (!expansions)
      return false;
    for (size_t i = 0; i < f->len; ++i)
      expansions[i] = SIZE_MAX;
    expansion_capacity = f->len;
  }

  /*
   * Every acyclic call chain can need one rescan per registered callee.
   */
  size_t max_rounds = ir_inline_callee_count + 1u;
  /*
   * Cumulative growth budget: repeated splices must not expand a body without
   * bound. Cap total inserted instructions at ~4x the original size (plus
   * slack); exceeding it ends the pass — remaining calls stay as real calls,
   * which is always semantically safe.
   */
  const size_t initial_len = f->len;
  const size_t splice_budget = initial_len * 16u + 2048u;
  size_t spliced_total = 0;
  for (size_t iter = 0; iter < max_rounds; ++iter) {
    if (trace_enabled("TRACE_LOWER"))
      fprintf(stderr, "[inline_general] round %zu len=%zu\n", iter, f->len);
    bool changed = false;
    for (size_t i = 0; i < f->len; ++i) {
      ir_inst_t *call = &f->data[i];
      if (call->op != IR_CALL || !call->symbol)
        continue;

      const ir_inline_callee_t *entry =
          ir_find_inline_callee_entry(call->symbol);
      const ir_func_t *callee = entry ? entry->func : NULL;
      if (!callee) {
        ir_inline_trace(f, i, call->symbol, "reject",
                        "no registered monomorphic IR callee body");
        continue;
      }
      const ir_inline_expansion_t expansion = expansions[i];
      if (!ir_should_inline_general(f, call, callee, i, &chain, expansion,
                                    entry->name))
        continue;
      int args[IR_CALL_MAX_ARGS];
      int arity = 0;
      if (!ir_call_args(call, f->next_value, args, IR_CALL_MAX_ARGS, &arity,
                        NULL, 0))
        continue;

      /*
       * A cloned body has at most one replacement label and two replacement
       * instructions per callee instruction, plus six materialized formals
       * and its continuation. Reserve context storage before mutating `f`.
       */
      ir_inline_expansion_t child = SIZE_MAX;
      if (!ir_inline_chain_push(&chain, expansion, entry->name, &child)) {
        free(expansions);
        free(chain.data);
        return false;
      }
      if (callee->len > (SIZE_MAX - 8u) / 2u ||
          f->len - 1 > SIZE_MAX - (callee->len * 2u + 8u) ||
          !ir_inline_expansion_reserve(&expansions, &expansion_capacity,
                                       f->len - 1 + callee->len * 2u + 8u)) {
        free(expansions);
        free(chain.data);
        return false;
      }

      const size_t old_len = f->len;
      const int call_dst = call->dst;
      const char *symbol = call->symbol;
      int ret_dst = -1;
      size_t inserted =
          ir_inline_clone_body(f, i, callee, args, arity, call_dst, &ret_dst);
      if (inserted > 0) {
        ir_inline_expansion_splice(expansions, old_len, i, inserted, child);
        changed = true;
        bool is_tiny_leaf =
            (callee->len <= 24 && !ir_func_has_control_flow(callee));
        if (!is_tiny_leaf)
          spliced_total += inserted;
        if (spliced_total > splice_budget) {
          /*
           * Budget exhausted: keep the remaining calls as calls.  The body
           * is still valid IR; later cleanup passes see the same function.
           */
          if (trace_enabled("TRACE_LOWER"))
            fprintf(stderr, "[inline_general] budget %zu exceeded, stop\n",
                    splice_budget);
          break;
        }
        i += inserted - 1;
      } else {
        ir_inline_trace(f, i, symbol, "reject",
                        "callee clone/CFG splice legality check failed");
      }
    }
    if (!changed)
      break;
  }
  free(expansions);
  free(chain.data);
  return true;
}
