/// opt_dead_arg_elim.c — IR optimization pass: dead arg elim
//// Implementation
/*
 * Remove dead results from calls whose callee is audited as pure.
 *
 * This pass never changes a call's argument list or ABI.  Unknown and foreign
 * calls stay intact; only a call with a known local effect summary, or an
 * audited runtime helper with a CALL-only summary, can be removed when its
 * result has no uses.
 *
 */
#include "opt_util.h"
#include "ir_internal.h"
#include "emit_compat.h"
#include "emit_internal.h"

#include <stdlib.h>

static bool dead_arg_removable_call(const ir_inst_t *in) {
  if (!in || in->op != IR_CALL || in->dst < 0 ||
      (in->flags & IR_INST_F_SRET) != 0 || !in->symbol || !in->symbol[0])
    return false;

  unsigned effects;
  if ((in->flags & IR_INST_F_EXTERN) != 0) {
    /*
     * Foreign calls are accepted only when the runtime table proves purity.
     */
    effects = ir_call_effect_summary(in);
    if (effects != IR_EFFECT_CALL)
      return false;
  } else {
    /*
     * A local callee needs a builder-attached interprocedural summary.
     */
    if ((in->flags & IR_INST_F_EFFECTS_KNOWN) == 0 &&
        in->effects != IR_EFFECT_CALL)
      return false;
    effects = ir_effective_effects(in);
    if (effects != IR_EFFECT_CALL)
      return false;
  }

  return (effects & ~(IR_EFFECT_CALL)) == 0;
}

bool ir_dead_arg_elim(ir_func_t *f) {
  if (!f || f->len == 0 || f->next_value <= 0)
    return true;

  /*
   * Removing a dead result can expose another dead call in a result chain.
   */
  bool changed;
  do {
    changed = false;
    ir_use_def_t uses = {0};
    if (!ir_build_use_def(f, &uses))
      return false;
    for (size_t i = f->len; i > 0; --i) {
      ir_inst_t *in = &f->data[i - 1];
      if (!dead_arg_removable_call(in) ||
          (size_t)in->dst >= uses.value_count ||
          uses.offsets[in->dst] != uses.offsets[in->dst + 1])
        continue;
      /*
       * CAPTURE_RET implicitly reads the secondary return register of the
       * lexically preceding call. Erasing that call strands the capture
       * (stale rdx/xmm1 or a verifier failure), so a call followed by
       * CAPTURE_RET is never removable here even when its primary dst is
       * unused.
       */
      if (i < f->len && f->data[i].op == IR_CAPTURE_RET)
        continue;
      if (!ir_erase_instruction(f, i - 1)) {
        ir_use_def_free(&uses);
        return false;
      }
      changed = true;
    }
    ir_use_def_free(&uses);
  } while (changed);
  return true;
}
