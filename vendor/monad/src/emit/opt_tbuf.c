/// opt_tbuf.c — private typed-buffer scalarization
//// Non-escaping typed-buffer rewrites
/*
 * These rewrites remove only private managed-buffer traffic whose use graph
 * proves non-escape and observational equivalence.  Runtime values are still
 * evaluated unless the helper contract makes removal semantically exact.
 */
#include "opt_util.h"
#include "ir_internal.h"
#include "emit_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static bool ir_tbuf_const_before(const ir_func_t *f, int value,
                                   size_t before, int64_t *out) {
  if (!f || value < 0 || !out)
    return false;
  for (size_t i = 0; i < before && i < f->len; ++i) {
    const ir_inst_t *in = &f->data[i];
    if (in->dst == value) {
      if (in->op == IR_CONST_I64) {
        *out = in->imm;
        return true;
      }
      if (in->op == IR_COPY)
        return ir_tbuf_const_before(f, in->a, i, out);
      if (in->op == IR_MUL_I64) {
        int64_t ca = 0, cb = 0;
        if (ir_tbuf_const_before(f, in->a, i, &ca) &&
            ir_tbuf_const_before(f, in->b, i, &cb)) {
          *out = ca * cb;
          return true;
        }
      }
      if (in->op == IR_ADD_I64) {
        int64_t ca = 0, cb = 0;
        if (ir_tbuf_const_before(f, in->a, i, &ca) &&
            ir_tbuf_const_before(f, in->b, i, &cb)) {
          *out = ca + cb;
          return true;
        }
      }
    }
  }
  return false;
}

static bool ir_tbuf_uses_exact(const ir_use_def_t *uses, int value,
                                 size_t first, size_t second, bool two) {
  if (!uses || value < 0 || (size_t)value >= uses->value_count)
    return false;
  size_t begin = uses->offsets[value];
  size_t end = uses->offsets[value + 1];
  if (end - begin != (two ? 2u : 1u))
    return false;
  bool have_first = false, have_second = !two;
  for (size_t i = begin; i < end; ++i) {
    if (uses->users[i] == first)
      have_first = true;
    else if (two && uses->users[i] == second)
      have_second = true;
    else
      return false;
  }
  return have_first && have_second;
}

static bool ir_tbuf_linear_between(const ir_func_t *f, size_t begin,
                                     size_t end) {
  if (!f || begin > end || end > f->len)
    return false;
  for (size_t i = begin; i < end; ++i) {
    ir_op_t op = f->data[i].op;
    if (op == IR_CALL || op == IR_LABEL || op == IR_BR ||
        op == IR_BR_IF || op == IR_PHI || op == IR_RET)
      return false;
  }
  return true;
}
/*
 * Scalarize a non-escaping zero-length tbuf append chain followed only by a
 * length query.  Every intermediate pointer must be consumed exactly once by
 * the next append (and the final pointer exactly once by len), so removing the
 * private allocation/mutations cannot change observable state.  Values passed
 * to append remain evaluated normally; only the dead managed-buffer traffic is
 * removed.
 */
bool ir_tbuf_scalar_len(ir_func_t *f) {
  if (!f || f->len == 0)
    return true;
  ir_use_def_t uses = {0};
  if (!ir_build_use_def(f, &uses))
    return false;

  for (size_t ni = 0; ni < f->len; ++ni) {
    ir_inst_t *alloc = &f->data[ni];
    if (alloc->op != IR_CALL || !alloc->symbol ||
        !monad_runtime_symbol_is(alloc->symbol, MONAD_RUNTIME_TBUF_NEW_RAW) || alloc->dst < 0)
      continue;
    int64_t count = 0, elem_size = 0;
    if (alloc->a < 0 || alloc->b < 0 ||
        !ir_tbuf_const_before(f, alloc->a, ni, &count) ||
        !ir_tbuf_const_before(f, alloc->b, ni, &elem_size) || count != 0 ||
        elem_size <= 0)
      continue;

    /*
     * new(0, width) followed only by len is exactly zero even when the
     * allocation itself fails (rt_tbuf_len_raw(0) == 0).  Unlike an
     * append-chain fold, this therefore preserves the runtime's null/OOM
     * behavior while eliminating both the dead allocation and helper call.
     */
    if (count == 0 && (size_t)alloc->dst < uses.value_count) {
      size_t begin = uses.offsets[alloc->dst];
      size_t end = uses.offsets[alloc->dst + 1];
      if (end - begin == 1u) {
        size_t user_idx = uses.users[begin];
        if (user_idx < f->len) {
          ir_inst_t *user = &f->data[user_idx];
          if (user->op == IR_CALL && user->symbol &&
              monad_runtime_symbol_is(user->symbol, MONAD_RUNTIME_TBUF_LEN_RAW) &&
              user->a == alloc->dst && user->dst >= 0) {
            int dst = user->dst;
            ir_inst_discard(user);
            f->data[user_idx] = (ir_inst_t){.op = IR_CONST_I64,
                                              .dst = dst,
                                              .a = -1,
                                              .b = -1,
                                              .c = -1,
                                              .d = -1,
                                              .e = -1,
                                              .f = -1,
                                              .imm = 0};
            ir_inst_discard(alloc);
            ir_use_def_free(&uses);
            return true;
          }
        }
      }
    }

    size_t cap = 8, append_len = 0;
    size_t *append_idx = malloc(cap * sizeof(*append_idx));
    int *chain_values = malloc((cap + 1u) * sizeof(*chain_values));
    if (!append_idx || !chain_values) {
      free(append_idx);
      free(chain_values);
      ir_use_def_free(&uses);
      return false;
    }
    chain_values[0] = alloc->dst;
    int current = alloc->dst;
    size_t last = ni;
    bool committed = false;

    for (size_t i = ni + 1; i < f->len; ++i) {
      ir_inst_t *in = &f->data[i];
      if (in->op == IR_LABEL || in->op == IR_BR || in->op == IR_BR_IF ||
          in->op == IR_PHI || in->op == IR_RET)
        break;
      if (in->op != IR_CALL)
        continue;
      if (!in->symbol)
        break;

      bool is_append = monad_runtime_symbol_is(in->symbol, MONAD_RUNTIME_TBUF_APPEND_RAW) ||
                       monad_runtime_symbol_is(in->symbol, MONAD_RUNTIME_TBUF_APPEND_I64_RAW);
      if (is_append && in->a == current && in->dst >= 0 && in->dst != current &&
          ir_tbuf_linear_between(f, last + 1u, i)) {
        if (append_len == cap) {
          size_t new_cap = cap * 2u;
          size_t *new_idx = realloc(append_idx, new_cap * sizeof(*new_idx));
          if (!new_idx) {
            free(append_idx);
            free(chain_values);
            ir_use_def_free(&uses);
            return false;
          }
          append_idx = new_idx;
          int *new_values =
              realloc(chain_values, (new_cap + 1u) * sizeof(*new_values));
          if (!new_values) {
            free(append_idx);
            free(chain_values);
            ir_use_def_free(&uses);
            return false;
          }
          chain_values = new_values;
          cap = new_cap;
        }
        append_idx[append_len] = i;
        chain_values[append_len + 1u] = in->dst;
        ++append_len;
        current = in->dst;
        last = i;
        continue;
      }

      if (append_len > 0 && monad_runtime_symbol_is(in->symbol, MONAD_RUNTIME_TBUF_LEN_RAW) &&
          in->a == current && in->dst >= 0 &&
          ir_tbuf_linear_between(f, last + 1u, i)) {
        bool safe = true;
        for (size_t a = 0; a < append_len; ++a) {
          size_t user = append_idx[a];
          if (!ir_tbuf_uses_exact(&uses, chain_values[a], user, user,
                                    false)) {
            safe = false;
            break;
          }
        }
        if (safe &&
            !ir_tbuf_uses_exact(&uses, chain_values[append_len], i, i, false))
          safe = false;
        if (!safe)
          break;

        int dst = in->dst;
        ir_inst_discard(in);
        f->data[i] = (ir_inst_t){.op = IR_CONST_I64,
                                   .dst = dst,
                                   .a = -1,
                                   .b = -1,
                                   .c = -1,
                                   .d = -1,
                                   .e = -1,
                                   .f = -1,
                                   .imm = (int64_t)append_len};
        for (size_t a = 0; a < append_len; ++a)
          ir_inst_discard(&f->data[append_idx[a]]);
        ir_inst_discard(alloc);
        committed = true;
        break;
      }

      /*
       * Any other call can observe/perturb state, so this chain is not local.
       */
      break;
    }
    free(append_idx);
    free(chain_values);
    if (committed) {
      ir_use_def_free(&uses);
      return true;
    }
  }
  ir_use_def_free(&uses);
  return true;
}

static bool ir_tbuf_eval_const_offset(const ir_func_t *f, int v, int base,
                                        int64_t *out_off, int depth) {
  if (depth > 16)
    return false;
  if (base >= 0 && v == base) {
    *out_off = 0;
    return true;
  }
  if (v < 0 || v >= f->next_value)
    return false;
  for (size_t i = 0; i < f->len; ++i) {
    if (f->data[i].dst == v) {
      const ir_inst_t *in = &f->data[i];
      if (in->op == IR_COPY && in->a >= 0)
        return ir_tbuf_eval_const_offset(f, in->a, base, out_off, depth + 1);
      if (in->op == IR_ADD_I64) {
        int64_t off1 = 0, off2 = 0;
        if (ir_tbuf_eval_const_offset(f, in->a, base, &off1, depth + 1) &&
            ir_tbuf_eval_const_offset(f, in->b, -1, &off2, depth + 1)) {
          *out_off = off1 + off2;
          return true;
        }
        if (ir_tbuf_eval_const_offset(f, in->b, base, &off1, depth + 1) &&
            ir_tbuf_eval_const_offset(f, in->a, -1, &off2, depth + 1)) {
          *out_off = off1 + off2;
          return true;
        }
      }
      if (in->op == IR_CONST_I64 && base == -1) {
        *out_off = in->imm;
        return true;
      }
      if (in->op == IR_MUL_I64 && base == -1) {
        int64_t c1 = 0, c2 = 0;
        if (ir_tbuf_eval_const_offset(f, in->a, -1, &c1, depth + 1) &&
            ir_tbuf_eval_const_offset(f, in->b, -1, &c2, depth + 1)) {
          *out_off = c1 * c2;
          return true;
        }
      }
      if (in->op == IR_SHL_I64 && base == -1) {
        int64_t c1 = 0, c2 = 0;
        if (ir_tbuf_eval_const_offset(f, in->a, -1, &c1, depth + 1) &&
            ir_tbuf_eval_const_offset(f, in->b, -1, &c2, depth + 1) &&
            c2 >= 0 && c2 < 64) {
          *out_off = c1 << c2;
          return true;
        }
      }
      break;
    }
  }
  return false;
}

static bool ir_tbuf_same_addr(const ir_func_t *f, int a, int b) {
  if (a == b)
    return true;
  if (a < 0 || b < 0 || a >= f->next_value || b >= f->next_value)
    return false;
  for (int depth = 0; depth < 16; ++depth) {
    int def_a = -1;
    for (size_t i = 0; i < f->len; ++i) {
      if (f->data[i].dst == a) {
        def_a = (int)i;
        break;
      }
    }
    if (def_a >= 0 && f->data[def_a].op == IR_COPY && f->data[def_a].a >= 0) {
      a = f->data[def_a].a;
      if (a == b)
        return true;
    } else if (def_a >= 0 && f->data[def_a].op == IR_LOAD_LOCAL &&
               f->data[def_a].imm >= 0) {
      int64_t slot = f->data[def_a].imm;
      int found_val = -1;
      for (size_t k = (size_t)def_a; k > 0; --k) {
        if (f->data[k - 1].op == IR_STORE_LOCAL &&
            f->data[k - 1].imm == slot && f->data[k - 1].a >= 0) {
          found_val = f->data[k - 1].a;
          break;
        }
      }
      if (found_val >= 0) {
        a = found_val;
        if (a == b)
          return true;
      } else
        break;
    } else
      break;
  }
  for (int depth = 0; depth < 16; ++depth) {
    int def_b = -1;
    for (size_t i = 0; i < f->len; ++i) {
      if (f->data[i].dst == b) {
        def_b = (int)i;
        break;
      }
    }
    if (def_b >= 0 && f->data[def_b].op == IR_COPY && f->data[def_b].a >= 0) {
      b = f->data[def_b].a;
      if (a == b)
        return true;
    } else if (def_b >= 0 && f->data[def_b].op == IR_LOAD_LOCAL &&
               f->data[def_b].imm >= 0) {
      int64_t slot = f->data[def_b].imm;
      int found_val = -1;
      for (size_t k = (size_t)def_b; k > 0; --k) {
        if (f->data[k - 1].op == IR_STORE_LOCAL &&
            f->data[k - 1].imm == slot && f->data[k - 1].a >= 0) {
          found_val = f->data[k - 1].a;
          break;
        }
      }
      if (found_val >= 0) {
        b = found_val;
        if (a == b)
          return true;
      } else
        break;
    } else
      break;
  }
  if (a == b)
    return true;

  /*
   * Check offset evaluation against shared base allocation
   */
  for (size_t i = 0; i < f->len; ++i) {
    if (f->data[i].op == IR_CALL && f->data[i].symbol &&
        monad_runtime_symbol_is(f->data[i].symbol, MONAD_RUNTIME_TBUF_NEW_RAW) &&
        f->data[i].dst >= 0) {
      int base = f->data[i].dst;
      int64_t off_a = 0, off_b = 0;
      if (ir_tbuf_eval_const_offset(f, a, base, &off_a, 0) &&
          ir_tbuf_eval_const_offset(f, b, base, &off_b, 0) && off_a == off_b)
        return true;
    }
  }
  return false;
}

/*
 * Remove a private dynamic list object when optimization has already proven
 * that every use is only address formation followed by stores.  This is the
 * named-temporary form of escape scalar replacement: the value loaded from
 * `p[0]` may already have been forwarded, leaving only the allocation and its
 * dead initialization stores behind.
 */
bool ir_tbuf_private_object(ir_func_t *f) {
  if (!f || f->len == 0 || f->next_value <= 0)
    return true;
  ir_use_def_t uses = {0};
  if (!ir_build_use_def(f, &uses))
    return false;
  size_t value_count = (size_t)f->next_value;
  for (size_t alloc_idx = 0; alloc_idx < f->len; ++alloc_idx) {
    ir_inst_t *alloc = &f->data[alloc_idx];
    if (alloc->op != IR_CALL || !alloc->symbol ||
        !monad_runtime_symbol_is(alloc->symbol, MONAD_RUNTIME_TBUF_NEW_RAW) || alloc->dst < 0 ||
        (size_t)alloc->dst >= value_count)
      continue;
    bool *derived = calloc(value_count, sizeof(*derived));
    bool *seen = calloc(f->len, sizeof(*seen));
    int *queue = malloc(value_count * sizeof(*queue));
    if (!derived || !seen || !queue) {
      free(derived);
      free(seen);
      free(queue);
      ir_use_def_free(&uses);
      return false;
    }
    size_t queue_len = 0, queue_pos = 0;
    bool has_store = false;
    derived[alloc->dst] = true;
    queue[queue_len++] = alloc->dst;
    bool safe = true;
    while (safe && queue_pos < queue_len) {
      int value = queue[queue_pos++];
      size_t begin = uses.offsets[value];
      size_t end = uses.offsets[value + 1];
      for (size_t ui = begin; ui < end && safe; ++ui) {
        size_t user_idx = uses.users[ui];
        if (user_idx == alloc_idx || user_idx >= f->len)
          continue;
        ir_inst_t *in = &f->data[user_idx];
        bool a = in->a == value;
        bool b = in->b == value;
        bool c = in->c == value;
        if (in->op == IR_COPY && a && !b && !c && in->dst >= 0 &&
            (size_t)in->dst < value_count) {
          if (!derived[in->dst]) {
            derived[in->dst] = true;
            queue[queue_len++] = in->dst;
          }
        } else if ((in->op == IR_ADD_I64 || in->op == IR_SUB_I64) &&
                   (a != b) && (a || b) && in->dst >= 0 &&
                   (size_t)in->dst < value_count) {
          int other = a ? in->b : in->a;
          int64_t constant = 0;
          if (other < 0 ||
              !ir_tbuf_const_before(f, other, user_idx, &constant)) {
            safe = false;
            break;
          }
          if (!derived[in->dst]) {
            derived[in->dst] = true;
            queue[queue_len++] = in->dst;
          }
        } else if (in->op == IR_STORE_I64 && a && in->c >= 0 &&
                   !derived[in->c]) {
          seen[user_idx] = true;
          has_store = true;
        } else if (in->op == IR_CALL && a && !c && in->symbol &&
                   monad_runtime_symbol_is(in->symbol, MONAD_RUNTIME_TBUF_INDEX_READ_RAW)) {
          /*
           * A private list read is just a load from the element address when
           * the slot was initialized earlier in the same straight-line
           * region.  Forward that stored value so the allocation and both
           * runtime helpers can be removed by the scalar replacement pass.
           */
          int64_t index = 0;
          if (in->b < 0 ||
              !ir_tbuf_const_before(f, in->b, user_idx, &index) ||
              index < 0) {
            safe = false;
          } else {
            int stored_val = -1;
            for (size_t k = user_idx; k > alloc_idx; --k) {
              const ir_inst_t *prev = &f->data[k - 1];
              if (prev->op == IR_LABEL || prev->op == IR_BR ||
                  prev->op == IR_BR_IF)
                break;
              if (prev->op == IR_STORE_I64 &&
                  (prev->a == in->a ||
                   ir_tbuf_same_addr(f, prev->a, in->a))) {
                stored_val = prev->c;
                break;
              }
            }
            if (stored_val >= 0 && in->dst >= 0)
              ir_make_copy(in, stored_val);
            else
              safe = false;
          }
        } else if (in->op == IR_CALL && a && !b && !c && in->symbol &&
                   monad_runtime_symbol_is(in->symbol, MONAD_RUNTIME_TBUF_LEN_RAW)) {
          int64_t off = 0;
          /*
           * A private tbuf whose only operations are address formation,
           * payload stores/loads and length reads cannot have its count
           * changed.  Replace an exact-base length query with the allocator's
           * count SSA value.  Do not mark the rewritten COPY as dead: it
           * defines the original call result just like forwarded loads below.
           */
          if (ir_tbuf_eval_const_offset(f, in->a, alloc->dst, &off, 0) &&
              off == 0 && alloc->a >= 0) {
            ir_make_copy(in, alloc->a);
          } else {
            safe = false;
          }
        } else if (in->op == IR_LOAD_I64 && a) {
          int stored_val = -1;
          for (size_t k = user_idx; k > alloc_idx; --k) {
            const ir_inst_t *prev = &f->data[k - 1];
            if (prev->op == IR_LABEL || prev->op == IR_BR ||
                prev->op == IR_BR_IF)
              break;
            if (prev->op == IR_STORE_I64 &&
                (prev->a == in->a || ir_tbuf_same_addr(f, prev->a, in->a))) {
              stored_val = prev->c;
              break;
            }
          }
          if (stored_val >= 0) {
            /*
             * Keep the forwarded COPY: it defines the original load result.
             * Only the dead object/address/store scaffolding is discarded.
             */
            ir_make_copy(in, stored_val);
          } else {
            safe = false;
          }
        } else if (in->op == IR_STORE_LOCAL && a && in->imm >= 0) {
          seen[user_idx] = true;
          int64_t slot = in->imm;
          for (size_t k = 0; k < f->len; ++k) {
            if (f->data[k].op == IR_LOAD_LOCAL && f->data[k].imm == slot &&
                f->data[k].dst >= 0 && (size_t)f->data[k].dst < value_count) {
              seen[k] = true;
              if (!derived[f->data[k].dst]) {
                derived[f->data[k].dst] = true;
                queue[queue_len++] = f->data[k].dst;
              }
            }
          }
        } else if (in->op == IR_BOUNDS_CHECK && a) {
          seen[user_idx] = true;
        } else {
          safe = false;
        }
        if (safe && in->dst >= 0 && (size_t)in->dst < value_count &&
            derived[in->dst] &&
            (in->op == IR_COPY || in->op == IR_ADD_I64 ||
             in->op == IR_SUB_I64))
          seen[user_idx] = true;
      }
    }
    if (safe && has_store) {
      for (size_t i = 0; i < f->len; ++i)
        if (i == alloc_idx || seen[i] ||
            (f->data[i].dst >= 0 && (size_t)f->data[i].dst < value_count &&
             derived[f->data[i].dst]))
          ir_inst_discard(&f->data[i]);
    }
    free(derived);
    free(seen);
    free(queue);
    if (!safe || !has_store)
      continue;
  }
  ir_use_def_free(&uses);
  return true;
}


