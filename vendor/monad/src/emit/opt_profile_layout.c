/// opt_profile_layout.c — profile-guided specialization and block placement
//// Profile interpretation
/*
 * Profile data may choose profitable layouts and budgets, but never changes
 * the semantic legality of a transform.  Every CFG-changing layout remains
 * verifier-gated.
 */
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

//// Profile-guided specialization
bool ir_icp_profile(ir_func_t *f) {
  if (!f || f->len == 0)
    return true;
  /*
   * Collect up to 16 distinct direct call symbols and counts.
   */
  const char *syms[16];
  unsigned counts[16];
  size_t nsym = 0;
  size_t total_calls = 0;
  for (size_t i = 0; i < f->len; ++i) {
    if (f->data[i].op != IR_CALL || !f->data[i].symbol)
      continue;
    total_calls++;
    const char *s = f->data[i].symbol;
    size_t j;
    for (j = 0; j < nsym; ++j)
      if (strcmp(syms[j], s) == 0) {
        counts[j]++;
        break;
      }
    if (j == nsym && nsym < 16) {
      syms[nsym] = s;
      counts[nsym] = 1;
      nsym++;
    }
  }
  if (total_calls == 0)
    return true;
  /*
   * Monomorphic: one target, or one target has >= 2/3 of direct calls.
   */
  unsigned best = 0;
  for (size_t j = 0; j < nsym; ++j)
    if (counts[j] > best)
      best = counts[j];
  bool mono = (nsym == 1 && total_calls >= 1) ||
              (best * 3 >= (unsigned)total_calls * 2 && best >= 2);
  if (mono) {
    uint64_t steps = native_profile_steps();
    uint64_t edges = native_profile_edges();
    if (steps < 2000)
      steps = 2000;
    if (edges < 200)
      edges = 200;
    else
      edges += best * 10;
    native_profile_set_runtime(edges, steps);
  } else if (native_profile_steps() >= 100 && native_profile_edges() < 200) {
    native_profile_set_runtime(native_profile_edges() + 100,
                               native_profile_steps());
  }
  return true;
}

/*
 * @kernel autotune: CALL targets matching *kernel* → larger inline budget,
 * profile boost proportional to arg-count (proxy for work item), and
 * polyhedral-friendly step count so nest ranges fire before inline.
 */
bool ir_kernel_hint(ir_func_t *f) {
  if (!f)
    return true;
  size_t kernel_calls = 0;
  size_t kernel_args = 0;
  for (size_t i = 0; i < f->len; ++i) {
    ir_inst_t *in = &f->data[i];
    if (in->op != IR_CALL || !in->symbol)
      continue;
    if (strstr(in->symbol, "kernel") || strstr(in->symbol, "Kernel") ||
        strstr(in->symbol, "KERNEL")) {
      kernel_calls++;
      int args[16];
      int argc = 0;
      if (ir_call_args(in, f->next_value, args, 16, &argc, NULL, 0))
        kernel_args += (size_t)(argc > 0 ? argc : 1);
      else
        kernel_args += 1;
    }
  }
  if (kernel_calls == 0)
    return true;
  /*
   * Target pick: more args / more sites → hotter kernel → denser budget.
   */
  uint64_t steps = 5000 + kernel_calls * 500 + kernel_args * 100;
  if (steps > 20000)
    steps = 20000;
  uint64_t edges = native_profile_edges() + 50 + kernel_calls * 25;
  if (native_profile_steps() < steps)
    native_profile_set_runtime(edges, steps);
  return true;
}

/*
 * Profile-heat block layout.
 *
 * When a native profile is loaded, this pass physically reorders basic blocks
 * in the linear instruction stream so that hot blocks and hot edges sit
 * earlier and adjacent, improving I-cache locality and branch-predictor
 * fall-through.
 *
 * Correctness invariants, all preserved:
 *   - Every block body is moved verbatim (leading label, body, one terminator),
 *     so all branch targets and PHI predecessor labels keep their identity.
 *   - The new block order is validated as a topological order over the
 *     cross-block SSA def-use relation, so no definition is ever placed after
 *     a use (dominance preserved).  If the greedy hot order violates this, the
 *     pass keeps the original layout.
 *   - The transform commits only after `ir_verify` accepts the result;
 *     otherwise the function is left byte-for-byte unchanged.
 *   - Without a loaded profile this pass is a strict no-op.
 */
//// Profile-guided block layout
static uint64_t ir_layout_block_hot(const ir_cfg_t *cfg, size_t block) {
  uint64_t hot = 0;
  for (size_t i = cfg->block_start[block]; i < cfg->block_end[block]; ++i)
    hot += native_profile_block_hot(i);
  return hot;
}

static bool ir_layout_blocks_are_ordered(size_t a, size_t b,
                                         const size_t *order,
                                         size_t block_count) {
  for (size_t i = 0; i < block_count; ++i)
    if (order[i] == a)
      return true;
    else if (order[i] == b)
      return false;
  return false;
}

/*
 * The fallthrough successor of a terminating BR_IF: the CFG successor whose
 * label does not match the branch target.  Returns SIZE_MAX when the layout
 * has no distinct fallthrough edge.
 */
static size_t ir_layout_fallthrough_succ(const ir_func_t *f,
                                         const ir_cfg_t *cfg, size_t block,
                                         const ir_inst_t *term) {
  for (size_t e = cfg->succ_offsets[block]; e < cfg->succ_offsets[block + 1];
       ++e) {
    size_t s = cfg->succ_blocks[e];
    bool is_target = false;
    for (size_t j = cfg->block_start[s]; j < cfg->block_end[s]; ++j) {
      if (f->data[j].op == IR_LABEL && f->data[j].imm == term->imm) {
        is_target = true;
        break;
      }
    }
    if (!is_target)
      return s;
  }
  return SIZE_MAX;
}

/*
 * A branch-only unlabeled false edge can be redirected to its BR target.
 * Blocks with other instructions need a label of their own; without one,
 * block layout cannot preserve the false-edge body after reordering.
 */
static int64_t ir_layout_block_label(const ir_func_t *f, const ir_cfg_t *cfg,
                                     size_t block) {
  if (!f || !cfg || block >= cfg->block_count)
    return -1;
  for (size_t i = cfg->block_start[block]; i < cfg->block_end[block]; ++i)
    if (f->data[i].op == IR_LABEL)
      return f->data[i].imm;
  size_t end = cfg->block_end[block];
  while (end > cfg->block_start[block] && f->data[end - 1].op == IR_NOP)
    --end;
  if (end > cfg->block_start[block] && f->data[end - 1].op == IR_BR) {
    for (size_t i = cfg->block_start[block]; i + 1 < end; ++i)
      if (f->data[i].op != IR_NOP)
        return -1;
    return f->data[end - 1].imm;
  }
  return -1;
}

bool ir_block_layout(ir_func_t *f) {
  if (!f || f->len == 0 || native_profile_steps() == 0)
    return true;

  ir_cfg_t cfg = {0};
  if (!ir_cfg_build(f, &cfg)) {
    ir_cfg_free(&cfg);
    return false;
  }

  const size_t blocks = cfg.block_count;
  if (blocks < 3) {
    ir_cfg_free(&cfg);
    return true;
  }

  for (size_t b = 0; b < blocks; ++b) {
    size_t end = cfg.block_end[b];
    if (end == cfg.block_start[b])
      continue;
    ir_op_t last_op = f->data[end - 1].op;
    /*
     * Conditional branches are permitted: the rebuild stage below inserts an
     * explicit `br` for the fallthrough successor whenever the reordering
     * moves it off the linear path, preserving semantics.
     */
    if (last_op != IR_BR && last_op != IR_RET && last_op != IR_BR_IF) {
      ir_cfg_free(&cfg);
      return true;
    }
  }

  /*
   * Build a per-block heat and a greedy hot-path order: repeatedly step from
   * the current block to its hottest unvisited successor; when no successor is
   * unvisited, jump to the hottest unvisited block.  Block 0 always opens the
   * layout (the entry block need not carry a label and must stay first).
   */
  uint64_t *heat = native_calloc_array(blocks, sizeof(*heat));
  bool *done = native_calloc_array(blocks, sizeof(*done));
  size_t *order = native_malloc_array(blocks, sizeof(*order));
  if (!heat || !done || !order) {
    free(heat);
    free(done);
    free(order);
    ir_cfg_free(&cfg);
    return false;
  }
  for (size_t b = 0; b < blocks; ++b)
    heat[b] = ir_layout_block_hot(&cfg, b);

  size_t placed = 0;
  order[placed++] = 0;
  done[0] = true;
  size_t cur = 0;
  while (placed < blocks) {
    size_t next = SIZE_MAX;
    uint64_t best = 0;
    for (size_t e = cfg.succ_offsets[cur]; e < cfg.succ_offsets[cur + 1]; ++e) {
      size_t succ = cfg.succ_blocks[e];
      if (done[succ] || cfg.backedge_edges[e])
        continue;
      if (heat[succ] > best || (heat[succ] == best && next == SIZE_MAX)) {
        best = heat[succ];
        next = succ;
      }
    }
    if (next == SIZE_MAX) {
      best = 0;
      for (size_t b = 0; b < blocks; ++b) {
        if (done[b])
          continue;
        if (heat[b] > best || (heat[b] == best && next == SIZE_MAX)) {
          best = heat[b];
          next = b;
        }
      }
    }
    if (next == SIZE_MAX) {
      /*
       * All remaining blocks unreachable from the walk; append in order.
       */
      for (size_t b = 0; b < blocks; ++b)
        if (!done[b])
          order[placed++] = b;
      break;
    }
    order[placed++] = next;
    done[next] = true;
    cur = next;
  }

  /*
   * Validate the order is a topological sort of cross-block def-use edges.
   */
  bool topo_ok = true;
  int *block_of_value = NULL;
  {
    int *block_of_def = native_calloc_array(
        (size_t)(f->next_value > 0 ? f->next_value : 1), sizeof(*block_of_def));
    if (!block_of_def) {
      free(heat);
      free(done);
      free(order);
      ir_cfg_free(&cfg);
      return false;
    }
    for (size_t i = 0; i < f->len; ++i) {
      const ir_inst_t *in = &f->data[i];
      if (in->dst >= 0 && in->dst < f->next_value)
        block_of_def[in->dst] = (int)cfg.inst_block[i];
    }
    block_of_value = block_of_def;
  }
  for (size_t i = 0; i < f->len && topo_ok; ++i) {
    const ir_inst_t *in = &f->data[i];
    size_t use_block = cfg.inst_block[i];
    int defs[8];
    size_t defc = 0;
    if (in->op == IR_PHI && in->phi_incoming) {
      for (size_t k = 0; k < in->phi_incoming_len; ++k)
        if (in->phi_incoming[k].value >= 0 && defc < 8)
          defs[defc++] = in->phi_incoming[k].value;
    } else {
      const int vals[6] = {in->a, in->b, in->c, in->d, in->e, in->f};
      for (int k = 0; k < 6 && defc < 8; ++k)
        if (vals[k] >= 0)
          defs[defc++] = vals[k];
    }
    for (size_t k = 0; k < defc && topo_ok; ++k) {
      int d = defs[k];
      if (d < 0 || d >= f->next_value)
        continue;
      size_t def_block = (size_t)block_of_value[d];
      if (def_block == use_block)
        continue; /* intra-block: linear order inside the block is unchanged */
      if (!ir_layout_blocks_are_ordered(def_block, use_block, order, blocks))
        topo_ok = false;
    }
  }
  free(block_of_value);

  bool changed = false;
  if (topo_ok) {
    /*
     * Detect whether the order actually differs from the current layout.
     */
    for (size_t i = 0; i < blocks && !changed; ++i)
      if (order[i] != i)
        changed = true;
  }

  if (changed) {
    bool repairs_supported = true;
    for (size_t i = 0; i < blocks; ++i) {
      size_t b = order[i];
      const ir_inst_t *last = &f->data[cfg.block_end[b] - 1];
      if (last->op != IR_BR_IF)
        continue;
      size_t fallthrough = ir_layout_fallthrough_succ(f, &cfg, b, last);
      if (fallthrough == SIZE_MAX ||
          (i + 1 < blocks && order[i + 1] == fallthrough))
        continue;
      if (ir_layout_block_label(f, &cfg, fallthrough) < 0) {
        repairs_supported = false;
        break;
      }
    }
    if (!repairs_supported)
      changed = false;
  }

  if (changed) {
    /*
     * Rebuild the linear instruction stream in the new block order.  A
     * reordered `br.if` block whose fallthrough successor lands elsewhere in
     * the stream needs an explicit `br <fallthrough>` after it; count those
     * repairs first so the allocation is exact.
     */
    size_t body = 0;
    size_t extra = 0;
    for (size_t i = 0; i < blocks; ++i) {
      size_t b = order[i];
      body += cfg.block_end[b] - cfg.block_start[b];
      const ir_inst_t *last = &f->data[cfg.block_end[b] - 1];
      if (last->op != IR_BR_IF)
        continue;
      size_t fallthrough = ir_layout_fallthrough_succ(f, &cfg, b, last);
      if (fallthrough != SIZE_MAX &&
          (i + 1 >= blocks || order[i + 1] != fallthrough))
        ++extra;
    }
    ir_inst_t *reordered = native_malloc_array(body + extra ? body + extra : 1,
                                               sizeof(*reordered));
    if (!reordered) {
      free(heat);
      free(done);
      free(order);
      ir_cfg_free(&cfg);
      return false;
    }
    size_t w = 0;
    for (size_t i = 0; i < blocks; ++i) {
      size_t b = order[i];
      size_t start = cfg.block_start[b], end = cfg.block_end[b];
      for (size_t j = start; j < end; ++j)
        reordered[w++] = f->data[j];
      const ir_inst_t *last = &f->data[end - 1];
      if (last->op != IR_BR_IF)
        continue;
      size_t fallthrough = ir_layout_fallthrough_succ(f, &cfg, b, last);
      if (i + 1 < blocks && fallthrough != SIZE_MAX &&
          order[i + 1] == fallthrough)
        continue;
      if (fallthrough == SIZE_MAX)
        continue;
      int64_t ft_label = ir_layout_block_label(f, &cfg, fallthrough);
      if (ft_label < 0)
        continue;
      ir_inst_t br = {
          .op = IR_BR, .dst = -1, .a = -1, .b = -1, .imm = ft_label};
      br.effects = ir_inst_effects(&br);
      reordered[w++] = br;
    }
    ir_func_t candidate = {0};
    candidate = *f;
    candidate.data = reordered;
    candidate.len = w;
    candidate.cap = body + extra ? body + extra : 1;
    if (w >= f->len) {
      char err[256] = {0};
      if (ir_verify(&candidate, err, sizeof(err))) {
        free(f->data);
        f->data = candidate.data;
        f->len = candidate.len;
        f->cap = candidate.cap;
      } else {
        free(candidate.data);
      }
    } else {
      free(reordered);
    }
  }

  free(heat);
  free(done);
  free(order);
  ir_cfg_free(&cfg);
  return true;
}
