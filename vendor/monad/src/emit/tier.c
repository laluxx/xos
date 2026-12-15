/// tier.c — native tier planning and handoff accounting
//// Implementation
/* Tier plan heuristics: which lowering path should own a function. */
/*
 * Native tiering: classifies functions into baseline/stencil/fast/opt
 * tiers based on call frequency, size, and cache-pressure heuristics.
 */
#include "native.h"

#include <string.h>

/*
 * Tier defaults and IR handoff accounting are independent of lowering,
 * execution, and report formatting.
 */

bool native_tier_plan_init(native_tier_plan_t *plan,
                              const native_target_info_t *target,
                              const native_target_request_t *req) {
  if (!plan)
    return false;
  memset(plan, 0, sizeof(*plan));
  plan->backend_name = target && target->target_name ? target->target_name : "unknown";
  plan->requested_tier = req && req->native_tier_raw ? req->native_tier_raw : "auto";
  /*
   * This planner is used only after a native target has been selected.
   * Experimental tier requests (including `llvm`) must not claim a different
   * executable path until that target actually has one. LLVM selection lives
   * in the top-level backend choice, not in a native-target tier report.
   */
  plan->resolved_tier = "baseline";
  /*
   * Honour explicit tier requests as resolved labels even while the executable
   * path remains the shared IR→Machine IR→encode pipeline. Stencil/fast/opt
   * select budgets; llvm remains a top-level backend choice.
   */
  if (req && req->native_tier_raw && req->native_tier_raw[0]) {
    if (strcmp(req->native_tier_raw, "stencil") == 0)
      plan->resolved_tier = "stencil";
    else if (strcmp(req->native_tier_raw, "fast") == 0)
      plan->resolved_tier = "fast";
    else if (strcmp(req->native_tier_raw, "opt") == 0)
      plan->resolved_tier = "opt";
    else if (strcmp(req->native_tier_raw, "baseline") == 0)
      plan->resolved_tier = "baseline";
  }
  native_profile_kind_t profile =
      native_profile_kind_from_name(req && req->opt_profile ? req->opt_profile
                                                            : NULL);
  switch (profile) {
  case NATIVE_PROFILE_PEAK:
    plan->compile_budget = 1000000;
    plan->hot_threshold = 64;
    plan->cold_threshold = 2;
    plan->cache_score = 100;
    if (!req || !req->native_tier_raw || !req->native_tier_raw[0] ||
        strcmp(req->native_tier_raw, "auto") == 0)
      plan->resolved_tier = "opt";
    break;
  case NATIVE_PROFILE_SPEED:
    plan->compile_budget = 500000;
    plan->hot_threshold = 32;
    plan->cold_threshold = 2;
    plan->cache_score = 80;
    break;
  case NATIVE_PROFILE_COMPILE:
  case NATIVE_PROFILE_NONE:
    plan->compile_budget = 25000;
    plan->hot_threshold = 8;
    plan->cold_threshold = 1;
    plan->cache_score = 20;
    plan->prefer_ir_vm = true;
    break;
  case NATIVE_PROFILE_SIZE:
    plan->compile_budget = 75000;
    plan->hot_threshold = 16;
    plan->cold_threshold = 1;
    plan->cache_score = 50;
    break;
  case NATIVE_PROFILE_BALANCED:
  case NATIVE_PROFILE_CUSTOM:
  case NATIVE_PROFILE_DEFAULT:
  default:
    plan->compile_budget = 150000;
    plan->hot_threshold = 16;
    plan->cold_threshold = 1;
    plan->cache_score = 60;
    break;
  }
  if (req) {
    if (req->native_tier_budget >= 0)
      plan->compile_budget = (size_t)req->native_tier_budget;
    if (req->native_hot_threshold >= 0)
      plan->hot_threshold = (size_t)req->native_hot_threshold;
    if (req->native_cold_threshold >= 0)
      plan->cold_threshold = (size_t)req->native_cold_threshold;
    if (req->native_cache_score >= 0)
      plan->cache_score = (unsigned)req->native_cache_score;
    if (req->native_prefer_vm)
      plan->prefer_ir_vm = true;
    if (req->native_prefer_asm)
      plan->prefer_ir_vm = false;
  }
  return true;
}

bool native_handoff_summary(const ir_func_t *ir,
                               native_handoff_summary_t *summary) {
  if (!ir || !summary)
    return false;
  memset(summary, 0, sizeof(*summary));
  if (ir->len == 0)
    return true;
  summary->entry_points = 1;
  summary->deopt_safe_points = 1;
  for (size_t i = 0; i < ir->len; ++i) {
    const ir_inst_t *in = &ir->data[i];
    switch (in->op) {
    case IR_RET:
      summary->return_points++;
      summary->deopt_safe_points++;
      break;
    case IR_CALL:
      summary->call_points++;
      summary->deopt_safe_points++;
      break;
    case IR_BR:
    case IR_BR_IF:
      summary->branch_points++;
      summary->deopt_safe_points++;
      break;
    case IR_LABEL:
      summary->label_points++;
      summary->deopt_safe_points++;
      break;
    default:
      break;
    }
  }
  return true;
}
