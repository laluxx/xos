/// ir_internal.h — internal IR analysis and transformation contract
//// Internal shared facilities
#ifndef MONADC_EMIT_IR_INTERNAL_H
#define MONADC_EMIT_IR_INTERNAL_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "ir.h"
#include "runtime_abi.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Dump-color facility (was base/common.h). Dumps stay plain unless the
 * caller opts in via MONAD_EMIT_COLOR. */
#define CLR_RESET "\033[0m"
#define CLR_BOLD "\033[1m"
#define CLR_BRIGHT_BLACK "\033[90m"
#define CLR_BRIGHT_RED "\033[91m"
#define CLR_BRIGHT_GREEN "\033[92m"
#define CLR_BRIGHT_YELLOW "\033[93m"
#define CLR_BRIGHT_BLUE "\033[94m"
#define CLR_BRIGHT_MAGENTA "\033[95m"
#define CLR_BRIGHT_CYAN "\033[96m"
static inline bool color_enabled(void) {
  const char *flag = getenv("MONAD_EMIT_COLOR");
  return flag && flag[0] && strcmp(flag, "0") != 0 && isatty(2);
}
/* init.c — bit cast helpers shared by eval and display. */
int64_t ir_f64_to_bits(double v);
double ir_bits_to_f64(int64_t bits);
int64_t ir_f32_to_bits(float v);
float ir_bits_to_f32(int64_t bits);

/* init.c — error helpers used by verify, eval, and opt. */
bool ir_err(char *err, size_t err_len, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
bool ir_inst_err(char *err, size_t err_len, const ir_inst_t *in,
                     size_t index, const char *reason);
void ir_eval_globals_clear(void);

/* init.c — stats collection used by optimize. */
void ir_collect_stats(const ir_func_t *f, size_t *insts,
                          int *values, size_t *ops, size_t op_count);

/* verify.c — helpers used by eval and opt. */
bool ir_analyze_binary_fold(ir_op_t op, int64_t a, int64_t b,
                                int64_t *out);
bool ir_analyze_cmp_fold(ir_cmp_t cmp, int64_t a, int64_t b,
                             int64_t *out);
bool ir_label_referenced(const ir_func_t *f, int64_t label);

/* ir_effects.c — one owner for effect-lattice vocabulary and catalog checks. */
unsigned ir_effect_known_mask(void);
bool ir_pass_catalog_verify(char *err, size_t err_len);

/* ssa.c — repair PHIs after CFG edge deletion. */
bool ir_prune_phis(ir_func_t *f);

#endif
