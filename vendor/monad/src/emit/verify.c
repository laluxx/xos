/// verify.c — structural and semantic IR verification
//// Implementation
/*
 * IR verifier: structural and semantic sanity checks on the IR
 * after each transform pass to catch malformed ops or type mismatches.
 */
#include "emit_compat.h"
#include "emit_internal.h"
#include "ir.h"
#include "ir_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool ir_value_valid(const ir_func_t *f, int v) {
  return v >= 0 && v < f->next_value;
}

static bool ir_verify_inst_err(const ir_func_t *f, char *err, size_t err_len,
                               const ir_inst_t *in, size_t index,
                               const char *reason) {
  char detail[384];
  const char *why = reason ? reason : "invalid instruction";
  ir_cfg_t cfg = {0};
  if (f && index < f->len && ir_cfg_build_topology(f, &cfg) && cfg.inst_block &&
      index < f->len) {
    size_t block = cfg.inst_block[index];
    if (block < cfg.block_count && cfg.block_label &&
        cfg.block_label[block] >= 0)
      snprintf(detail, sizeof(detail), "%s [block=%zu label=L%lld]", why, block,
               (long long)cfg.block_label[block]);
    else
      snprintf(detail, sizeof(detail), "%s [block=%zu]", why, block);
    ir_cfg_free(&cfg);
    return ir_inst_err(err, err_len, in, index, detail);
  }
  ir_cfg_free(&cfg);
  return ir_inst_err(err, err_len, in, index, why);
}

static bool ir_value_defined(const ir_func_t *f, const bool *defined, int v) {
  return ir_value_valid(f, v) && defined && defined[v];
}

static bool ir_label_exists(const ir_func_t *f, int64_t label) {
  if (!f)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op == IR_LABEL && in->imm == label)
      return true;
  }
  return false;
}

bool ir_label_referenced(const ir_func_t *f, int64_t label) {
  if (!f)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if ((in->op == IR_BR || in->op == IR_BR_IF) && in->imm == label)
      return true;
  }
  return false;
}

/*
 * Instruction flags are part of IR's typed ABI metadata.  Keeping their
 * legality here prevents a malformed bundle from silently changing a call or
 * return register class in Machine IR lowering.
 */
static bool ir_flags_valid(const ir_inst_t *in) {
  if (!in)
    return false;
  unsigned allowed = 0;
  switch (in->op) {
  case IR_CALL:
    allowed = IR_INST_F_EXTERN | IR_INST_F_RET_F64 | IR_INST_F_RET_F32 |
              IR_INST_F_SRET | IR_INST_F_EFFECTS_KNOWN;
    break;
  case IR_RET:
    allowed = IR_INST_F_RET_F64 | IR_INST_F_RET_F32;
    break;
  case IR_LOAD_I64:
  case IR_STORE_I64:
    allowed = IR_INST_F_MEM_F64 | IR_INST_F_MEM_BYTE;
    break;
  case IR_ADD_I64:
  case IR_SUB_I64:
  case IR_MUL_I64:
  case IR_AND_I64:
  case IR_OR_I64:
  case IR_XOR_I64:
  case IR_DIV_I64:
  case IR_MOD_I64:
    /*
     * F_NARROW32 is set by the range-narrowing pass (opt/narrow.c) so the
     * codegen backend may emit 32-bit register forms.
     * IR_INST_F_NO_OVERFLOW is set by overflow_check_elim when operations
     * are proven safe by range analysis.
     */
    allowed = IR_INST_F_NARROW32 | IR_INST_F_NO_OVERFLOW;
    break;
  default:
    return in->flags == 0;
  }
  return (in->flags & ~allowed) == 0 &&
         !((in->flags & IR_INST_F_MEM_F64) &&
           (in->flags & IR_INST_F_MEM_BYTE)) &&
         !((in->flags & IR_INST_F_RET_F64) && (in->flags & IR_INST_F_RET_F32));
}

/*
 * PHI operands live on CFG edges, not at their linear instruction position.
 * Keep this check separate from the scalar operand verifier so malformed
 * incoming sets cannot reach SSA destruction or a native backend.
 */
static bool ir_verify_phi_edges(const ir_func_t *f, char *err, size_t err_len) {
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(f, &cfg))
    return ir_err(err, err_len, "native IR verify: cannot build CFG");
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *phi = &f->data[i];
    if (phi->op != IR_PHI)
      continue;
    size_t block = cfg.inst_block[i];
    size_t predecessors = cfg.pred_offsets[block + 1] - cfg.pred_offsets[block];
    if (phi->phi_incoming_len != predecessors) {
      ir_cfg_free(&cfg);
      return ir_verify_inst_err(
          f, err, err_len, phi, i,
          "phi incoming edges do not match CFG predecessors");
    }
    for (size_t k = 0; k < phi->phi_incoming_len; ++k) {
      bool matched = false;
      for (size_t edge = cfg.pred_offsets[block];
           edge < cfg.pred_offsets[block + 1]; ++edge) {
        size_t p = cfg.pred_blocks[edge];
        if (cfg.block_label[p] == phi->phi_incoming[k].predecessor_label) {
          matched = true;
          break;
        }
      }
      if (!matched) {
        ir_cfg_free(&cfg);
        return ir_verify_inst_err(
            f, err, err_len, phi, i,
            "phi incoming label is not a CFG predecessor");
      }
    }
  }
  ir_cfg_free(&cfg);
  return true;
}

static bool ir_verify_cfg_structure(const ir_func_t *f, char *err,
                                    size_t err_len) {
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(f, &cfg))
    return ir_err(err, err_len, "native IR verify: cannot build CFG");
  for (size_t block = 0; block < cfg.block_count; ++block) {
    /*
     * Unreachable blocks are a normal transient state after SCCP or branch
     * folding.  They are still checked structurally below, but CFG cleanup
     * owns their deletion; rejecting them here would make it impossible to
     * verify after every individual transformation.
     */
    size_t end = cfg.block_end[block];
    while (end > cfg.block_start[block] && f->data[end - 1].op == IR_NOP)
      --end;
    if (end == cfg.block_start[block])
      continue;
    ir_op_t op = f->data[end - 1].op;
    if ((op == IR_BR || op == IR_BR_IF || op == IR_RET) &&
        end != cfg.block_end[block]) {
      ir_cfg_free(&cfg);
      return ir_verify_inst_err(
          f, err, err_len, &f->data[end - 1], end - 1,
          "terminator is followed by a non-NOP instruction");
    }
  }
  ir_cfg_free(&cfg);
  return true;
}

static bool cfg_dominates_bit_debug(const ir_cfg_t *cfg, size_t dominator,
                                    size_t dominated) {
  if (!cfg || dominator >= cfg->block_count || dominated >= cfg->block_count)
    return false;
  return ir_cfg_dominates(cfg, dominator, dominated);
}

static bool ir_value_dominates_use(const ir_func_t *f, const ir_cfg_t *cfg,
                                   const int *definitions, int value,
                                   size_t use, char *err, size_t err_len,
                                   const ir_inst_t *in) {
  if (value < 0 || !definitions || definitions[value] < 0)
    return ir_verify_inst_err(f, err, err_len, in, use,
                              "value has no definition");
  size_t def = (size_t)definitions[value];
  size_t def_block = cfg->inst_block[def];
  size_t use_block = cfg->inst_block[use];
  /*
   * SCCP may leave structurally valid, unreachable edge blocks until CFG
   * cleanup. They cannot execute, so executable dominance is not defined for
   * their uses. Keep definition and structural checks intact.
   */
  if (!cfg->reachable[use_block])
    return true;
  if ((def_block == use_block && def < use) ||
      (def_block != use_block && ir_cfg_dominates(cfg, def_block, use_block)))
    return true;
  if (emit_debug_env_enabled("TRACE_DOM")) {
    fprintf(stderr,
            "[dom-debug] def_block=%zu (label=%lld reachable=%d) "
            "use_block=%zu (label=%lld reachable=%d)\n",
            def_block, (long long)cfg->block_label[def_block],
            cfg->reachable[def_block], use_block,
            (long long)cfg->block_label[use_block], cfg->reachable[use_block]);
    for (size_t b = 0; b < cfg->block_count; ++b) {
      fprintf(stderr, "  block %zu label=%lld reachable=%d idom=%d succ=[", b,
              (long long)cfg->block_label[b], cfg->reachable[b],
              cfg->idom ? cfg->idom[b] : -2);
      for (size_t si = cfg->succ_offsets[b]; si < cfg->succ_offsets[b + 1];
           ++si)
        fprintf(stderr, "%zu ", cfg->succ_blocks[si]);
      fprintf(stderr, "] pred=[");
      for (size_t pi = cfg->pred_offsets[b]; pi < cfg->pred_offsets[b + 1];
           ++pi)
        fprintf(stderr, "%zu ", cfg->pred_blocks[pi]);
      fprintf(stderr, "] dominates_use_block=%d\n",
              cfg_dominates_bit_debug(cfg, use_block, b));
    }
  }
  return ir_verify_inst_err(f, err, err_len, in, use,
                            "value definition does not dominate its use");
}

static bool ir_select_condition_is_boolean(const ir_func_t *f, int value,
                                           size_t before, unsigned depth) {
  if (!f || value < 0 || value >= f->next_value || depth > 16)
    return false;
  for (size_t i = before; i-- > 0;) {
    const ir_inst_t *def = &f->data[i];
    if (def->dst != value)
      continue;
    if (def->op == IR_CMP_I64 || def->op == IR_CMP_F64 || def->op == IR_CMP_F32)
      return true;
    if (def->op == IR_CONST_I64)
      return def->imm == 0 || def->imm == 1;
    return def->op == IR_COPY &&
           ir_select_condition_is_boolean(f, def->a, i, depth + 1);
  }
  return false;
}

static bool ir_verify_select_types(const ir_func_t *f, char *err,
                                   size_t err_len) {
  ir_type_map_t types = {0};
  if (!ir_type_map_init(&types, f, ir_max_local(f)))
    return ir_err(err, err_len, "native IR verify: cannot build type map");
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op != IR_SELECT_I64)
      continue;
    int values[] = {in->dst, in->a, in->b, in->c};
    for (size_t k = 0; k < sizeof(values) / sizeof(values[0]); ++k) {
      int value = values[k];
      if (value < 0 || (size_t)value >= types.value_count ||
          types.value_f64[value] || types.value_f32[value] ||
          types.value_v128_i64[value] || types.value_v256_i64[value] ||
          types.value_v128_f64[value] || types.value_v128_f32[value]) {
        ir_type_map_free(&types);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "select.i64 requires i64 operands");
      }
    }
  }
  ir_type_map_free(&types);
  return true;
}

static bool ir_verify_dominance(const ir_func_t *f, char *err, size_t err_len) {
  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(f, &cfg))
    return ir_err(err, err_len, "native IR verify: cannot build CFG");
  /*
   * value -> defining instruction index, used by the dominance checks
   * below.  NULL when next_value <= 0; the CHECK_DOMINATES paths already
   * tolerate a NULL map (they test definitions[value] < 0 first).  The
   * fill loop previously ran unconditionally outside the next_value > 0
   * guard; the helper now owns both the guard and the dst bounds check.
   */
  int *definitions = ir_build_defs(f);
  if (f->next_value > 0 && !definitions) {
    ir_cfg_free(&cfg);
    return ir_err(err, err_len, "native IR verify: out of memory");
  }

#define CHECK_DOMINATES(value)                                                 \
  do {                                                                         \
    if (!ir_value_dominates_use(f, &cfg, definitions, (value), i, err,         \
                                err_len, in))                                  \
      goto fail;                                                               \
  } while (0)

  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    switch (in->op) {
    case IR_PHI: {
      size_t phi_block = cfg.inst_block[i];
      for (size_t k = 0; k < in->phi_incoming_len; ++k) {
        int pred = -1;
        for (size_t b = 0; b < cfg.block_count; ++b)
          if (cfg.block_label[b] == in->phi_incoming[k].predecessor_label) {
            pred = (int)b;
            break;
          }
        int value = in->phi_incoming[k].value;
        if (pred >= 0 && !cfg.reachable[pred])
          continue;
        if (pred < 0 || value < 0 || !definitions || definitions[value] < 0 ||
            !ir_cfg_dominates(&cfg, cfg.inst_block[(size_t)definitions[value]],
                              (size_t)pred)) {
          ir_verify_inst_err(
              f, err, err_len, in, i,
              "phi value does not dominate its predecessor edge");
          goto fail;
        }
        (void)phi_block;
      }
      break;
    }
    case IR_COPY:
    case IR_I64_TO_F64:
    case IR_F64_TO_I64:
    case IR_F32_TO_I64:
    case IR_I64_TO_F32:
    case IR_F64_TO_F32:
    case IR_F32_TO_F64:
    case IR_SQRT_F64:
    case IR_SIN_F64:
    case IR_COS_F64:
    case IR_LOAD_I64:
    case IR_VEC4_LOAD_I64:
    case IR_VEC8_LOAD_I64:
    case IR_VEC4_LOAD_F64:
    case IR_VEC8_LOAD_F32:
    case IR_VEC4_SET1_F64:
    case IR_VEC8_SET1_F32:
    case IR_VEC4_SET1_I64:
    case IR_VEC4_SHUFFLE_F64:
    case IR_VEC8_SHUFFLE_F32:
    case IR_STORE_LOCAL:
    case IR_RET:
    case IR_BR_IF:
      if (in->a >= 0)
        CHECK_DOMINATES(in->a);
      break;
    case IR_STORE_I64:
      CHECK_DOMINATES(in->a);
      CHECK_DOMINATES(in->c);
      break;
    case IR_VEC4_STORE_I64:
    case IR_VEC8_STORE_I64:
    case IR_VEC4_STORE_F64:
    case IR_VEC8_STORE_F32:
      CHECK_DOMINATES(in->a);
      CHECK_DOMINATES(in->b >= 0 ? in->b : in->c);
      break;
    case IR_VEC4_FMA_F64:
    case IR_SELECT_I64:
      CHECK_DOMINATES(in->a);
      CHECK_DOMINATES(in->b);
      CHECK_DOMINATES(in->c);
      break;
    case IR_VEC8_FMA_F32:
      CHECK_DOMINATES(in->a);
      CHECK_DOMINATES(in->b);
      CHECK_DOMINATES(in->c);
      break;
    case IR_CALL: {
      int args[6] = {in->a, in->b, in->c, in->d, in->e, in->f};
      size_t direct = in->imm < 6 ? (size_t)in->imm : 6;
      for (size_t arg = 0; arg < direct; ++arg)
        CHECK_DOMINATES(args[arg]);
      for (size_t arg = 0; arg < in->extra_args_len; ++arg)
        CHECK_DOMINATES(in->extra_args[arg]);
      break;
    }
    case IR_NOP:
    case IR_CONST_I64:
    case IR_LABEL:
    case IR_LOAD_LOCAL:
    case IR_BR:
    case IR_CONST_F64:
    case IR_CONST_F32:
    case IR_ADDR_LOCAL:
    case IR_ADDR_SYMBOL:
    case IR_ALLOCA:
    case IR_CAPTURE_RET:
      break;
    case IR_BOUNDS_CHECK:
      if (in->a >= 0)
        CHECK_DOMINATES(in->a);
      if (in->b >= 0)
        CHECK_DOMINATES(in->b);
      if (in->c >= 0)
        CHECK_DOMINATES(in->c);
      break;
    default:
      CHECK_DOMINATES(in->a);
      CHECK_DOMINATES(in->b);
      break;
    }
  }
#undef CHECK_DOMINATES
  free(definitions);
  ir_cfg_free(&cfg);
  return true;
fail:
#undef CHECK_DOMINATES
  free(definitions);
  ir_cfg_free(&cfg);
  return false;
}

//// Verifier entry point
bool ir_verify(const ir_func_t *f, char *err, size_t err_len) {
  if (!f)
    return ir_err(err, err_len, "native IR verify: missing function");
  if (f->next_value < 0)
    return ir_err(err, err_len, "native IR verify: invalid value count");
  if (f->param_count && !f->param_types)
    return ir_err(err, err_len, "native IR verify: missing parameter types");
  for (size_t i = 0; i < f->param_count; ++i)
    if (f->param_types[i] > IR_PARAM_F64)
      return ir_err(err, err_len, "native IR verify: invalid parameter type");
  bool *defined = NULL;
  if (f->next_value > 0) {
    defined = (bool *)calloc((size_t)f->next_value, sizeof(bool));
    if (!defined)
      return ir_err(err, err_len, "native IR verify: out of memory");
  }
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op != IR_CALL && in->arg_sizes) {
      free(defined);
      return ir_verify_inst_err(
          f, err, err_len, in, i,
          "non-call instruction has aggregate argument metadata");
    }
    if (in->op < 0 || in->op >= IR_OP_COUNT) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i, "unknown opcode");
    }
    if (!ir_flags_valid(in)) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "invalid instruction flags");
    }
    if (in->op == IR_PHI) {
      /*
       * SSA joins are a block prefix.  Keeping that invariant explicit makes
       * edge use/dominance checks unambiguous and is required by PHI lowering.
       * NOPs are tolerated because in-place DCE may leave them temporarily.
       */
      size_t prev = i;
      while (prev > 0 && f->data[prev - 1].op == IR_NOP)
        --prev;
      if (prev > 0 && f->data[prev - 1].op != IR_LABEL &&
          f->data[prev - 1].op != IR_PHI) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "phi is not at the start of its block");
      }
    }
    if ((in->op == IR_CMP_I64 || in->op == IR_CMP_F64 ||
         in->op == IR_CMP_F32) &&
        in->cmp > IR_CMP_GE) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "unknown comparison predicate");
    }
    unsigned required_effects = ir_inst_effects(in);
    unsigned known_effects = ir_effect_known_mask();
    if ((in->effects & ~known_effects) != 0) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i, "invalid effect mask");
    }
    bool trusted_call_ok = in->op == IR_CALL &&
                           (in->flags & IR_INST_F_EFFECTS_KNOWN) &&
                           (in->effects & IR_EFFECT_CALL) != 0;
    if (in->effects != required_effects && !trusted_call_ok) {
      char detail[192];
      snprintf(detail, sizeof(detail),
               "effect mask does not match opcode effects"
               " (actual=0x%x required=0x%x symbol=%s flags=0x%x)",
               in->effects, required_effects,
               in->symbol ? in->symbol : "<none>", in->flags);
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i, detail);
    }
    if ((in->range.has_min && !in->range.has_max) ||
        (!in->range.has_min && in->range.has_max)) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "incomplete range fact");
    }
    if (in->range.has_min && in->range.has_max &&
        in->range.min > in->range.max) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i, "invalid range fact");
    }
    if (in->dst < 0 && (in->range.has_min || in->range.has_max)) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "range fact attached to non-value instruction");
    }
    if (in->op == IR_CONST_I64 && in->range.has_min && in->range.has_max &&
        (in->imm < in->range.min || in->imm > in->range.max)) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "constant is excluded by its range fact");
    }
    if ((!in->debug.line && in->debug.column) ||
        (!in->debug.line && in->debug.file && in->debug.file[0])) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "invalid debug location");
    }
    if (in->dst >= f->next_value) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "invalid destination value");
    }
    if (in->dst >= 0 && defined && defined[in->dst]) {
      free(defined);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "destination value is already defined");
    }
    switch (in->op) {
    case IR_NOP:
    case IR_BOUNDS_CHECK:
      break;
    case IR_LABEL:
      for (size_t j = 0; j < i; ++j) {
        if (f->data[j].op == IR_LABEL && f->data[j].imm == in->imm) {
          free(defined);
          return ir_verify_inst_err(f, err, err_len, in, i, "duplicate label");
        }
      }
      break;
    case IR_CONST_I64:
    case IR_CONST_F64:
    case IR_CONST_F32:
      if (in->dst < 0) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "constant has no destination");
      }
      break;
    case IR_SQRT_F64:
    case IR_SIN_F64:
    case IR_COS_F64:
      if (in->dst < 0 || !ir_value_defined(f, defined, in->a)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "unary f64 operand is invalid");
      }
      break;
    case IR_COPY:
    case IR_I64_TO_F64:
    case IR_F64_TO_I64:
    case IR_F32_TO_I64:
    case IR_I64_TO_F32:
    case IR_F64_TO_F32:
    case IR_F32_TO_F64:
    case IR_LOAD_I64:
    case IR_VEC4_LOAD_I64:
    case IR_VEC8_LOAD_I64:
    case IR_VEC4_LOAD_F64:
    case IR_VEC8_LOAD_F32:
    case IR_VEC4_SET1_F64:
    case IR_VEC8_SET1_F32:
    case IR_VEC4_SET1_I64:
    case IR_VEC4_SHUFFLE_F64:
    case IR_VEC8_SHUFFLE_F32:
      if (in->dst < 0 || !ir_value_defined(f, defined, in->a)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid unary value operand");
      }
      break;
    case IR_SELECT_I64:
      if (in->dst < 0 || !ir_value_defined(f, defined, in->a) ||
          !ir_value_defined(f, defined, in->b) ||
          !ir_value_defined(f, defined, in->c) ||
          !ir_select_condition_is_boolean(f, in->a, i, 0)) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "select.i64 requires an evaluated boolean and i64 values");
      }
      break;
    case IR_PHI:
      if (in->dst < 0 || in->phi_incoming_len == 0 || !in->phi_incoming) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "phi requires a destination and incoming edges");
      }
      /*
       * PHIs may read a backedge value defined later in linear IR. CFG
       * validation below establishes the edge; require a real definition
       * somewhere rather than a linear predecessor here.
       */
      for (size_t k = 0; k < in->phi_incoming_len; ++k) {
        int v = in->phi_incoming[k].value;
        bool has_definition = false;
        for (size_t j = 0; j < f->len; ++j)
          if (f->data[j].dst == v) {
            has_definition = true;
            break;
          }
        if (!ir_value_valid(f, v) || !has_definition) {
          free(defined);
          return ir_verify_inst_err(f, err, err_len, in, i,
                                    "phi has invalid incoming value");
        }
        for (size_t j = 0; j < k; ++j) {
          if (in->phi_incoming[j].predecessor_label ==
              in->phi_incoming[k].predecessor_label) {
            free(defined);
            return ir_verify_inst_err(f, err, err_len, in, i,
                                      "phi has duplicate predecessor");
          }
        }
      }
      break;
    case IR_LOAD_LOCAL:
      if (in->dst < 0 || in->imm < 0) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i, "invalid local load");
      }
      break;
    case IR_ADDR_LOCAL:
      if (in->dst < 0 || in->imm < 0) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid local address");
      }
      break;
    case IR_ADDR_SYMBOL:
      if (in->dst < 0 || !in->symbol || !in->symbol[0]) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "addr.symbol requires a non-empty symbol");
      }
      break;
    case IR_ALLOCA:
      if (in->dst < 0 || in->imm < 0) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "alloca requires a valid destination and positive size");
      }
      break;
    case IR_COPY_STRUCT:
      if (in->a < 0 || in->b < 0 || in->imm < 0) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "copy.struct requires valid src, dst, and size");
      }
      break;
    case IR_CAPTURE_RET:
      if (in->dst < 0 || in->imm < 0 || in->imm > 13 || i == 0 ||
          (f->data[i - 1].op != IR_CALL &&
           f->data[i - 1].op != IR_CAPTURE_RET)) {
        free(defined);
        return ir_inst_err(err, err_len, in, i,
                           "capture.ret requires a call/capture chain "
                           "immediately before it and selector 0..13");
      }
      break;
    case IR_STORE_LOCAL:
      if (in->imm < 0 || !ir_value_defined(f, defined, in->a)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid local store");
      }
      break;
    case IR_STORE_I64:
      if (!ir_value_defined(f, defined, in->a) ||
          !ir_value_defined(f, defined, in->c)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid memory store");
      }
      break;
    case IR_VEC4_STORE_I64:
    case IR_VEC8_STORE_I64:
    case IR_VEC4_STORE_F64:
    case IR_VEC8_STORE_F32:
      if (!ir_value_defined(f, defined, in->a) ||
          !ir_value_defined(f, defined, in->b >= 0 ? in->b : in->c)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid vector memory store");
      }
      break;
    case IR_VEC4_FMA_F64:
    case IR_VEC8_FMA_F32:
      if (in->dst < 0 || !ir_value_defined(f, defined, in->a) ||
          !ir_value_defined(f, defined, in->b) ||
          !ir_value_defined(f, defined, in->c)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid ternary vector operands");
      }
      break;
    case IR_RET:
      if (in->a >= 0 && !ir_value_defined(f, defined, in->a)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid return value");
      }
      break;
    case IR_BR:
      if (!ir_label_exists(f, in->imm)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "missing branch target label");
      }
      break;
    case IR_BR_IF:
      if (!ir_value_defined(f, defined, in->a) ||
          !ir_label_exists(f, in->imm)) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "invalid conditional branch operand or target");
      }
      break;
    case IR_CALL:
      if (!in->symbol || !in->symbol[0]) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i, "call has no symbol");
      }
      if (in->imm < 0) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "negative call arg count");
      }
      if (in->imm == 0 && (in->a >= 0 || in->b >= 0 || in->c >= 0 ||
                           in->d >= 0 || in->e >= 0 || in->f >= 0)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "zero-argument call has value operands");
      }
      if (in->imm == 1 && (in->b >= 0 || in->c >= 0 || in->d >= 0 ||
                           in->e >= 0 || in->f >= 0)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "one-argument call has extra value operand");
      }
      if (in->imm == 2 &&
          (in->c >= 0 || in->d >= 0 || in->e >= 0 || in->f >= 0)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "two-argument call has extra value operand");
      }
      if (in->imm == 3 && (in->d >= 0 || in->e >= 0 || in->f >= 0)) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "three-argument call has extra value operand");
      }
      if (in->imm == 4 && (in->e >= 0 || in->f >= 0)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "four-argument call has extra value operand");
      }
      if (in->imm == 5 && in->f >= 0) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "five-argument call has extra value operand");
      }
      if (in->imm > 0 && !ir_value_defined(f, defined, in->a)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "call arg0 is invalid");
      }
      if (in->imm > 1 && !ir_value_defined(f, defined, in->b)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "call arg1 is invalid");
      }
      if (in->imm > 2 && !ir_value_defined(f, defined, in->c)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "call arg2 is invalid");
      }
      if (in->imm > 3 && !ir_value_defined(f, defined, in->d)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "call arg3 is invalid");
      }
      if (in->imm > 4 && !ir_value_defined(f, defined, in->e)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "call arg4 is invalid");
      }
      if (in->imm > 5 && !ir_value_defined(f, defined, in->f)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "call arg5 is invalid");
      }
      if (in->imm > IR_CALL_MAX_ARGS) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "call exceeds the maximum supported argument count");
      }
      if (in->arg_sizes && in->imm <= 0) {
        free(defined);
        return ir_verify_inst_err(
            f, err, err_len, in, i,
            "zero-argument call has aggregate argument metadata");
      }
      if (in->arg_sizes) {
        for (int64_t arg = 0; arg < in->imm; ++arg) {
          uint32_t packed = in->arg_sizes[arg];
          unsigned c0 = IR_ARG_AGG_CLASS(packed, 0);
          unsigned c1 = IR_ARG_AGG_CLASS(packed, 1);
          if (packed != 0 && (IR_ARG_AGG_SIZE(packed) == 0 ||
                              c0 > IR_ARG_CLASS_AAPCS_INTEGER_A16 ||
                              c1 > IR_ARG_CLASS_AAPCS_INTEGER_A16)) {
            free(defined);
            return ir_verify_inst_err(f, err, err_len, in, i,
                                      "invalid aggregate argument metadata");
          }
        }
      }
      if (in->imm <= 6) {
        if (in->extra_args || in->extra_args_len != 0) {
          free(defined);
          return ir_verify_inst_err(
              f, err, err_len, in, i,
              "call has stray stack-args for a register-only arity");
        }
      } else {
        size_t want = (size_t)(in->imm - 6);
        if (!in->extra_args || in->extra_args_len != want) {
          free(defined);
          return ir_verify_inst_err(
              f, err, err_len, in, i,
              "call stack-arg count does not match arity");
        }
        for (size_t k = 0; k < want; ++k) {
          if (!ir_value_defined(f, defined, in->extra_args[k])) {
            free(defined);
            return ir_verify_inst_err(f, err, err_len, in, i,
                                      "call stack-arg is invalid");
          }
        }
      }
      break;
    default:
      if (in->op == IR_OP_COUNT) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i, "unknown opcode");
      }
      if (!ir_value_defined(f, defined, in->a) ||
          !ir_value_defined(f, defined, in->b)) {
        free(defined);
        return ir_verify_inst_err(f, err, err_len, in, i,
                                  "invalid value operands");
      }
      break;
    }
    if (in->dst >= 0 && defined)
      defined[in->dst] = true;
  }
  free(defined);
  if (!ir_verify_cfg_structure(f, err, err_len))
    return false;
  if (!ir_verify_phi_edges(f, err, err_len))
    return false;
  if (!ir_verify_dominance(f, err, err_len))
    return false;
  if (!ir_verify_select_types(f, err, err_len))
    return false;
  if (!ir_validate_constraints(f, err, err_len))
    return false;
  if (err && err_len > 0)
    err[0] = '\0';
  return true;
}

bool ir_analyze_binary_fold(ir_op_t op, int64_t a, int64_t b, int64_t *out) {
  if (!out)
    return false;
  switch (op) {
  case IR_ADD_I64:
    /*
     * the Emit i64 add/sub/mul wrapping semantics.  Spell that in unsigned
     * arithmetic rather than relying on signed C overflow, since this evaluator
     * is shared by constant folding, SCCP, and the IR VM.
     */
    *out = (int64_t)((uint64_t)a + (uint64_t)b);
    return true;
  case IR_SUB_I64:
    *out = (int64_t)((uint64_t)a - (uint64_t)b);
    return true;
  case IR_MUL_I64:
    *out = (int64_t)((uint64_t)a * (uint64_t)b);
    return true;
  case IR_DIV_I64:
    if (b == 0 || (a == INT64_MIN && b == -1))
      return false;
    *out = a / b;
    return true;
  case IR_MOD_I64:
    if (b == 0 || (a == INT64_MIN && b == -1))
      return false;
    *out = a % b;
    return true;
  case IR_AND_I64:
    *out = a & b;
    return true;
  case IR_OR_I64:
    *out = a | b;
    return true;
  case IR_XOR_I64:
    *out = a ^ b;
    return true;
  /*
   * Shifts and rotates mask their count exactly like the hardware (x86
   * masks variable counts to 6 bits, ROR32 to 5) and like the vector
   * evaluation path. Refusing out-of-range counts here made translation
   * validation report spurious "eval divergence" whenever a variable
   * shift count reached 64+, because only the VM side aborted.
   */
  case IR_SHL_I64:
    *out = (int64_t)((uint64_t)a << ((uint64_t)b & 63u));
    return true;
  case IR_SAR_I64:
    *out = a >> ((uint64_t)b & 63u);
    return true;
  case IR_ROR_I64: {
    unsigned shift = (unsigned)((uint64_t)b & 63u);
    if (shift == 0)
      *out = a;
    else
      *out = (int64_t)(((uint64_t)a >> shift) | ((uint64_t)a << (64 - shift)));
    return true;
  }
  case IR_ROR32_I64: {
    uint32_t word = (uint32_t)a;
    unsigned shift = (unsigned)((uint64_t)b & 31u);
    *out = (int64_t)(uint32_t)(shift == 0
                                   ? word
                                   : (word >> shift) | (word << (32 - shift)));
    return true;
  }
  default:
    return false;
  }
}

bool ir_analyze_cmp_fold(ir_cmp_t cmp, int64_t a, int64_t b, int64_t *out) {
  switch (cmp) {
  case IR_CMP_EQ:
    *out = a == b;
    return true;
  case IR_CMP_NE:
    *out = a != b;
    return true;
  case IR_CMP_LT:
    *out = a < b;
    return true;
  case IR_CMP_LE:
    *out = a <= b;
    return true;
  case IR_CMP_GT:
    *out = a > b;
    return true;
  case IR_CMP_GE:
    *out = a >= b;
    return true;
  }
  return false;
}

static void ir_fact_set_const(ir_value_fact_t *fact, int64_t value) {
  if (!fact)
    return;
  fact->known_const = true;
  fact->const_value = value;
  fact->range.has_min = true;
  fact->range.has_max = true;
  fact->range.min = value;
  fact->range.max = value;
}

static bool ir_i64_add_checked(int64_t a, int64_t b, int64_t *out) {
  if (!out)
    return false;
  if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b))
    return false;
  *out = a + b;
  return true;
}

static bool ir_i64_sub_checked(int64_t a, int64_t b, int64_t *out) {
  if (!out)
    return false;
  if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b))
    return false;
  *out = a - b;
  return true;
}

static bool ir_i64_div_checked(int64_t a, int64_t b, int64_t *out) {
  if (!out || b == 0 || (a == INT64_MIN && b == -1))
    return false;
  *out = a / b;
  return true;
}

static bool ir_i64_mul_checked(int64_t a, int64_t b, int64_t *out) {
#if defined(__GNUC__) || defined(__clang__)
  if (!out)
    return false;
  return !__builtin_mul_overflow(a, b, out);
#else
  if (!out)
    return false;
  if (a == 0 || b == 0) {
    *out = 0;
    return true;
  }
  if (a == -1) {
    if (b == INT64_MIN)
      return false;
    *out = -b;
    return true;
  }
  if (b == -1) {
    if (a == INT64_MIN)
      return false;
    *out = -a;
    return true;
  }
  if (a > 0) {
    if (b > 0) {
      if (a > INT64_MAX / b)
        return false;
    } else if (b < INT64_MIN / a) {
      return false;
    }
  } else {
    if (b > 0) {
      if (a < INT64_MIN / b)
        return false;
    } else if (a != 0 && b < INT64_MAX / a) {
      return false;
    }
  }
  *out = a * b;
  return true;
#endif
}

static bool ir_range_from_corners(const int64_t *v, size_t n, ir_range_t *out) {
  if (!v || n == 0 || !out)
    return false;
  int64_t lo = v[0];
  int64_t hi = v[0];
  for (size_t i = 1; i < n; ++i) {
    if (v[i] < lo)
      lo = v[i];
    if (v[i] > hi)
      hi = v[i];
  }
  *out = (ir_range_t){.has_min = true, .has_max = true, .min = lo, .max = hi};
  return true;
}

static bool ir_verify_fact_singleton(const ir_value_fact_t *fact,
                                     int64_t *value) {
  if (!fact || !value)
    return false;
  if (fact->known_const) {
    *value = fact->const_value;
    return true;
  }
  if (fact->range.has_min && fact->range.has_max &&
      fact->range.min == fact->range.max) {
    *value = fact->range.min;
    return true;
  }
  return false;
}

static bool ir_fact_binary_range(ir_op_t op, const ir_value_fact_t *a,
                                 const ir_value_fact_t *b, ir_range_t *out) {
  if (!a || !b || !out)
    return false;
  if (op == IR_AND_I64) {
    if (b->known_const && b->const_value >= 0) {
      *out = (ir_range_t){
          .has_min = true, .has_max = true, .min = 0, .max = b->const_value};
      return true;
    }
    if (a->known_const && a->const_value >= 0) {
      *out = (ir_range_t){
          .has_min = true, .has_max = true, .min = 0, .max = a->const_value};
      return true;
    }
  }
  int64_t lo = 0;
  int64_t hi = 0;
  switch (op) {
  case IR_ADD_I64: {
    ir_range_t r = {0};
    if (a->range.has_min && b->range.has_min &&
        ir_i64_add_checked(a->range.min, b->range.min, &lo)) {
      r.has_min = true;
      r.min = lo;
    }
    if (a->range.has_max && b->range.has_max &&
        ir_i64_add_checked(a->range.max, b->range.max, &hi)) {
      r.has_max = true;
      r.max = hi;
    }
    if (!r.has_min && !r.has_max)
      return false;
    *out = r;
    return true;
  }
  case IR_SUB_I64: {
    ir_range_t r = {0};
    if (a->range.has_min && b->range.has_max &&
        ir_i64_sub_checked(a->range.min, b->range.max, &lo)) {
      r.has_min = true;
      r.min = lo;
    }
    if (a->range.has_max && b->range.has_min &&
        ir_i64_sub_checked(a->range.max, b->range.min, &hi)) {
      r.has_max = true;
      r.max = hi;
    }
    if (!r.has_min && !r.has_max)
      return false;
    *out = r;
    return true;
  }
  case IR_MUL_I64: {
    if (!a->range.has_min || !a->range.has_max || !b->range.has_min ||
        !b->range.has_max)
      return false;
    int64_t corners[4];
    if (!ir_i64_mul_checked(a->range.min, b->range.min, &corners[0]) ||
        !ir_i64_mul_checked(a->range.min, b->range.max, &corners[1]) ||
        !ir_i64_mul_checked(a->range.max, b->range.min, &corners[2]) ||
        !ir_i64_mul_checked(a->range.max, b->range.max, &corners[3]) ||
        !ir_range_from_corners(corners, 4, out))
      return false;
    return true;
  }
  case IR_DIV_I64: {
    int64_t d = 0;
    if (ir_verify_fact_singleton(b, &d) && d > 0) {
      ir_range_t r = {0};
      if (a->range.has_min) {
        r.has_min = true;
        r.min = a->range.min / d;
      }
      if (a->range.has_max) {
        r.has_max = true;
        r.max = a->range.max / d;
      }
      if (r.has_min || r.has_max) {
        *out = r;
        return true;
      }
    }
    if (!a->range.has_min || !a->range.has_max || !b->range.has_min ||
        !b->range.has_max)
      return false;
    if (b->range.min <= 0 && b->range.max >= 0)
      return false;
    int64_t corners[4];
    if (!ir_i64_div_checked(a->range.min, b->range.min, &corners[0]) ||
        !ir_i64_div_checked(a->range.min, b->range.max, &corners[1]) ||
        !ir_i64_div_checked(a->range.max, b->range.min, &corners[2]) ||
        !ir_i64_div_checked(a->range.max, b->range.max, &corners[3]) ||
        !ir_range_from_corners(corners, 4, out))
      return false;
    return true;
  }
  case IR_MOD_I64: {
    int64_t mod = 0;
    if (!ir_verify_fact_singleton(b, &mod) || mod == 0 || mod == INT64_MIN)
      return false;
    int64_t mod_abs = mod < 0 ? (mod == INT64_MIN ? INT64_MAX : -mod) : mod;
    int64_t limit = mod_abs - 1;
    ir_range_t r = {0};
    r.has_min = true;
    r.has_max = true;
    if (a->range.has_min && a->range.min >= 0) {
      r.min = 0;
      r.max = limit;
      if (a->range.has_max && a->range.max < limit)
        r.max = a->range.max;
    } else if (a->range.has_max && a->range.max <= 0) {
      r.min = -limit;
      r.max = 0;
      if (a->range.has_min && a->range.min > -limit)
        r.min = a->range.min;
    } else {
      r.min = -limit;
      r.max = limit;
    }
    *out = r;
    return true;
  }
  case IR_SHL_I64: {
    if (!a->range.has_min || !a->range.has_max || !b->range.has_min ||
        !b->range.has_max)
      return false;
    int64_t shift = 0;
    if (!ir_verify_fact_singleton(b, &shift) || shift < 0 || shift >= 63 ||
        a->range.min < 0)
      return false;
    if (!ir_i64_mul_checked(a->range.min, (int64_t)1 << shift, &lo) ||
        !ir_i64_mul_checked(a->range.max, (int64_t)1 << shift, &hi))
      return false;
    break;
  }
  case IR_SAR_I64: {
    int64_t shift = 0;
    if (!ir_verify_fact_singleton(b, &shift) || shift < 0 || shift >= 64)
      return false;
    ir_range_t r = {0};
    if (a->range.has_min) {
      r.has_min = true;
      r.min = a->range.min >> (unsigned)shift;
    }
    if (a->range.has_max) {
      r.has_max = true;
      r.max = a->range.max >> (unsigned)shift;
    }
    if (!r.has_min && !r.has_max)
      return false;
    *out = r;
    return true;
  }
  case IR_ROR32_I64:
    *out = (ir_range_t){
        .has_min = true, .has_max = true, .min = 0, .max = 0xffffffffLL};
    return true;
  case IR_AND_I64:
    if (!a->range.has_min || !a->range.has_max || !b->range.has_min ||
        !b->range.has_max)
      return false;
    /*
     * For non-negative operands, a & b cannot exceed either operand, so the
     * tightest sound upper bound from the interval maxima is min(a.max,
     * b.max) rather than the OR-based over-approximation.  This unlocks BCE
     * on masked-index patterns (e.g. arr[i & (len-1)]) that the looser bound
     * would have kept.
     */
    if (a->range.min < 0 || b->range.min < 0)
      return false;
    lo = 0;
    hi = a->range.max < b->range.max ? a->range.max : b->range.max;
    break;
  case IR_OR_I64:
  case IR_XOR_I64:
    if (!a->range.has_min || !a->range.has_max || !b->range.has_min ||
        !b->range.has_max)
      return false;
    if (a->range.min < 0 || b->range.min < 0)
      return false;
    lo = 0;
    hi = a->range.max | b->range.max;
    break;
  default:
    return false;
  }
  if (lo > hi)
    return false;
  *out = (ir_range_t){.has_min = true, .has_max = true, .min = lo, .max = hi};
  return true;
}

bool ir_metadata_summary(const ir_func_t *f, ir_metadata_summary_t *summary,
                         char *err, size_t err_len) {
  if (!f)
    return ir_err(err, err_len, "native IR metadata: missing function");
  if (!summary)
    return ir_err(err, err_len, "native IR metadata: missing summary output");
  char verify_err[256] = {0};
  if (!ir_verify(f, verify_err, sizeof(verify_err)))
    return ir_err(err, err_len,
                  "native IR metadata: verifier rejected input: %s",
                  verify_err);
  memset(summary, 0, sizeof(*summary));
  summary->instructions = f->len;
  summary->values = f->next_value > 0 ? (size_t)f->next_value : 0;
  summary->vectorize_attempted_loops = f->vectorize_attempted_loops;
  summary->vectorize_rejected_loops = f->vectorize_rejected_loops;
  summary->vectorized_loops = f->vectorized_loops;
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op >= 0 && in->op < IR_OP_COUNT)
      summary->ops[in->op]++;
    summary->effect_mask |= in->effects | ir_inst_effects(in);
    if (in->range.has_min || in->range.has_max)
      summary->range_facts++;
    if (in->debug.line || (in->debug.file && in->debug.file[0]))
      summary->debug_locs++;
    switch (in->op) {
    case IR_LABEL:
      summary->labels++;
      break;
    case IR_BR:
      summary->branches++;
      break;
    case IR_BR_IF:
      summary->branches++;
      summary->conditional_branches++;
      break;
    case IR_CALL:
      summary->calls++;
      break;
    case IR_RET:
      summary->returns++;
      break;
    case IR_ADDR_SYMBOL:
      break;
    default:
      break;
    }
  }
  summary->locals = ir_max_local(f);
  if (err && err_len > 0)
    err[0] = '\0';
  return true;
}

void ir_metadata_summary_dump(FILE *out, const char *name,
                              const ir_metadata_summary_t *summary) {
  if (!out || !summary)
    return;
  fprintf(
      out,
      "ir metadata function=%s insts=%zu values=%zu locals=%zu labels=%zu "
      "branches=%zu br_if=%zu calls=%zu returns=%zu ranges=%zu debug=%zu "
      "vector_attempted=%zu vector_rejected=%zu vectorized=%zu effects=0x%x\n",
      name && name[0] ? name : "<anon>", summary->instructions, summary->values,
      summary->locals, summary->labels, summary->branches,
      summary->conditional_branches, summary->calls, summary->returns,
      summary->range_facts, summary->debug_locs,
      summary->vectorize_attempted_loops, summary->vectorize_rejected_loops,
      summary->vectorized_loops, summary->effect_mask);
  for (int op = 0; op < IR_OP_COUNT; ++op) {
    if (summary->ops[op])
      fprintf(out, "  op %-14s %zu\n", ir_op_name((ir_op_t)op),
              summary->ops[op]);
  }
}

bool ir_analyze_values(const ir_func_t *f, ir_value_fact_t *facts,
                       size_t fact_count, char *err, size_t err_len) {
  if (!f)
    return ir_err(err, err_len, "native IR analysis: missing function");
  if (f->next_value < 0)
    return ir_err(err, err_len, "native IR analysis: invalid value count");
  if ((size_t)f->next_value > fact_count)
    return ir_err(err, err_len,
                  "native IR analysis: fact table too small (%zu < %d)",
                  fact_count, f->next_value);
  if (facts && fact_count > 0)
    memset(facts, 0, fact_count * sizeof(*facts));

  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op < 0 || in->op >= IR_OP_COUNT)
      return ir_verify_inst_err(f, err, err_len, in, i, "unknown opcode");
    if (in->a >= 0 && facts && (size_t)in->a < fact_count)
      facts[in->a].use_count++;
    if (in->b >= 0 && facts && (size_t)in->b < fact_count)
      facts[in->b].use_count++;
    if (in->op == IR_CALL && in->extra_args && facts) {
      for (size_t k = 0; k < in->extra_args_len; ++k) {
        int v = in->extra_args[k];
        if (v >= 0 && (size_t)v < fact_count)
          facts[v].use_count++;
      }
    }
    if (in->op == IR_PHI && in->phi_incoming && facts) {
      for (size_t k = 0; k < in->phi_incoming_len; ++k) {
        int v = in->phi_incoming[k].value;
        if (v >= 0 && (size_t)v < fact_count)
          facts[v].use_count++;
      }
    }
    if (in->dst < 0 || !facts || (size_t)in->dst >= fact_count)
      continue;
    ir_value_fact_t *dst = &facts[in->dst];
    dst->effects |= in->effects | ir_inst_effects(in);
    if (in->range.has_min || in->range.has_max)
      dst->range = in->range;

    switch (in->op) {
    case IR_CONST_I64:
      ir_fact_set_const(dst, in->imm);
      break;
    case IR_COPY:
      if (in->a >= 0 && (size_t)in->a < fact_count) {
        dst->known_const = facts[in->a].known_const;
        dst->const_value = facts[in->a].const_value;
        dst->range = facts[in->a].range;
      }
      break;
    case IR_PHI: {
      if (in->phi_incoming_len > 0 && !in->phi_incoming)
        break;
      bool have_input = false;
      bool all_const = true;
      int64_t const_value = 0;
      bool have_min = true;
      bool have_max = true;
      int64_t lo = 0, hi = 0;
      for (size_t k = 0; k < in->phi_incoming_len; ++k) {
        int v = in->phi_incoming[k].value;
        if (v < 0 || (size_t)v >= fact_count) {
          all_const = false;
          have_min = false;
          have_max = false;
          continue;
        }
        const ir_value_fact_t *input = &facts[v];
        if (!have_input) {
          have_input = true;
          const_value = input->const_value;
          if (input->range.has_min)
            lo = input->range.min;
          else
            have_min = false;
          if (input->range.has_max)
            hi = input->range.max;
          else
            have_max = false;
        } else {
          if (have_min) {
            if (!input->range.has_min)
              have_min = false;
            else if (input->range.min < lo)
              lo = input->range.min;
          }
          if (have_max) {
            if (!input->range.has_max)
              have_max = false;
            else if (input->range.max > hi)
              hi = input->range.max;
          }
        }
        if (!input->known_const || input->const_value != const_value)
          all_const = false;
      }
      if (have_input && all_const)
        ir_fact_set_const(dst, const_value);
      else if (have_input && (have_min || have_max))
        dst->range = (ir_range_t){
            .has_min = have_min, .has_max = have_max, .min = lo, .max = hi};
      break;
    }
    case IR_CMP_I64:
      dst->range.has_min = true;
      dst->range.has_max = true;
      dst->range.min = 0;
      dst->range.max = 1;
      if (in->a >= 0 && in->b >= 0 && (size_t)in->a < fact_count &&
          (size_t)in->b < fact_count && facts[in->a].known_const &&
          facts[in->b].known_const) {
        int64_t folded = 0;
        if (ir_analyze_cmp_fold(in->cmp, facts[in->a].const_value,
                                facts[in->b].const_value, &folded))
          ir_fact_set_const(dst, folded);
      }
      break;
    default:
      if (in->a >= 0 && in->b >= 0 && (size_t)in->a < fact_count &&
          (size_t)in->b < fact_count && facts[in->a].known_const &&
          facts[in->b].known_const) {
        int64_t folded = 0;
        if (ir_analyze_binary_fold(in->op, facts[in->a].const_value,
                                   facts[in->b].const_value, &folded)) {
          ir_fact_set_const(dst, folded);
          break;
        }
      }
      if (in->a >= 0 && in->b >= 0 && (size_t)in->a < fact_count &&
          (size_t)in->b < fact_count) {
        ir_range_t r = {0};
        if (ir_fact_binary_range(in->op, &facts[in->a], &facts[in->b], &r))
          dst->range = r;
      }
      break;
    }
  }
  if (err && err_len > 0)
    err[0] = '\0';
  return true;
}

bool ir_validate_constraints(const ir_func_t *f, char *err, size_t err_len) {
  if (!f)
    return ir_err(err, err_len, "native IR constraints: missing function");
  bool *known = NULL;
  int64_t *value = NULL;
  if (f->next_value > 0) {
    known = (bool *)calloc((size_t)f->next_value, sizeof(bool));
    value = (int64_t *)calloc((size_t)f->next_value, sizeof(int64_t));
    if (!known || !value) {
      free(known);
      free(value);
      return ir_err(err, err_len, "native IR constraints: out of memory");
    }
  }
  for (size_t i = 0; i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->op < 0 || in->op >= IR_OP_COUNT) {
      free(known);
      free(value);
      return ir_verify_inst_err(f, err, err_len, in, i, "unknown opcode");
    }
    if (in->range.has_min && in->range.has_max &&
        in->range.min > in->range.max) {
      free(known);
      free(value);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "range minimum exceeds maximum");
    }
    if ((in->op == IR_SHL_I64 || in->op == IR_SAR_I64) && in->b >= 0 && known &&
        known[in->b] && (value[in->b] < 0 || value[in->b] >= 64)) {
      free(known);
      free(value);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "constant shift amount out of range");
    }
    if ((in->op == IR_DIV_I64 || in->op == IR_MOD_I64) && in->b >= 0 && known &&
        known[in->b] && value[in->b] == 0) {
      free(known);
      free(value);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "constant divide/modulo by zero");
    }
    if ((in->op == IR_DIV_I64 || in->op == IR_MOD_I64) && in->a >= 0 &&
        in->b >= 0 && known && known[in->a] && known[in->b] &&
        value[in->a] == INT64_MIN && value[in->b] == -1) {
      free(known);
      free(value);
      return ir_verify_inst_err(f, err, err_len, in, i,
                                "constant signed divide/modulo overflow");
    }
    if (in->dst >= 0 && known) {
      if (in->op == IR_CONST_I64) {
        known[in->dst] = true;
        value[in->dst] = in->imm;
      } else if (in->op == IR_COPY && in->a >= 0 && known[in->a]) {
        known[in->dst] = true;
        value[in->dst] = value[in->a];
      } else {
        known[in->dst] = false;
      }
    }
  }
  free(known);
  free(value);
  if (err && err_len > 0)
    err[0] = '\0';
  return true;
}
