#ifndef MONAD_TOOLING_LINKER_MONAD_LINKER_H
#define MONAD_TOOLING_LINKER_MONAD_LINKER_H

#include "link_state.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *path;
    uint64_t alignment;
} MldInputSpec;

typedef struct {
    uint64_t generation;
    size_t inputs;
    size_t retained;
    size_t changed;
    size_t allocated;
    size_t moved;
    size_t removed;
    size_t reused_gaps;
    uint64_t extent;
    bool previous_state_loaded;
    bool previous_state_rejected;
} MldLinkStats;

typedef struct {
    char *output_path;
    char *state_path;
    MldLinkState state;
    MldLinkStats stats;
    bool prepared;
} MldLinkPlan;

void mld_link_plan_init(MldLinkPlan *plan);
void mld_link_plan_dispose(MldLinkPlan *plan);

/*
 * Prepare an incremental file-space transaction from the exact object/archive
 * inputs of the real link. This only mutates memory. The state file is written
 * by commit(), after the oracle/system linker has succeeded.
 */
bool mld_link_plan_prepare(MldLinkPlan *plan, const char *output_path,
                           const MldInputSpec *inputs, size_t input_count);

bool mld_link_plan_commit(MldLinkPlan *plan);

/* Abandoning a plan is intentionally just dispose(): no persistent state was touched. */
void mld_link_plan_trace(const MldLinkPlan *plan);

MldAtomId mld_identity_hash(const char *identity);
uint64_t mld_file_fingerprint(const char *path, uint64_t *size_out);

#ifdef __cplusplus
}
#endif

#endif
