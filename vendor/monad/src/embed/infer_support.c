#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "../dep.h"

/* The embedding compiler has no dependent-checker process globals. Inference
 * tracing remains private and disabled; this preserves the inferencer's
 * existing direct branch without linking the unrelated CLI checker. */
bool g_trace_enabled;
int g_trace_depth;

void shared_trace_indent(void) {
    if (!g_trace_enabled) return;
    for (int i = 0; i < g_trace_depth; i++) fputs("  ", stderr);
}

/* The embedding frontend runs HM inference without a DepCtx.  Keep the
 * dependent-family refinement conservative instead of pulling the complete
 * CLI dependent checker into the SDK library. Surface typing judgments
 * short-circuit on the null context at their call site, so these
 * conservative definitions exist to satisfy the SDK link closure and are
 * unreachable in embedded sessions. */
bool dep_is_indexed_family(const DepCtx *ctx, const char *name) {
    (void)ctx;
    (void)name;
    return false;
}

bool dep_check_surface_judgment(
    DepCtx *base, AST *judgment, char *error, size_t error_size) {
    (void)base;
    (void)judgment;
    if (error && error_size) error[0] = '\0';
    return false;
}

DepDerivation *dep_take_surface_derivation(DepCtx *ctx) {
    (void)ctx;
    return NULL;
}

const char *dep_derivation_conclusion(const DepDerivation *derivation) {
    (void)derivation;
    return NULL;
}

void dep_derivation_free(DepDerivation *derivation) {
    (void)derivation;
}
