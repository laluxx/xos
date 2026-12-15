#ifndef MONAD_TOOLING_LINKER_LINK_STATE_H
#define MONAD_TOOLING_LINKER_LINK_STATE_H

#include "incremental_space.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MLD_STATE_VERSION UINT32_C(2)

typedef enum {
  MLD_STATE_OK = 0,
  MLD_STATE_NOT_FOUND,
  MLD_STATE_IO_ERROR,
  MLD_STATE_CORRUPT,
  MLD_STATE_UNSUPPORTED,
  MLD_STATE_OOM,
} MldStateStatus;

typedef struct {
  uint64_t generation;
  MldSpace space;
} MldLinkState;

void mld_link_state_init(MldLinkState *state);
void mld_link_state_dispose(MldLinkState *state);

MldStateStatus mld_link_state_load(const char *path, MldLinkState *state);
MldStateStatus mld_link_state_save_atomic(const char *path,
                                          const MldLinkState *state);
const char *mld_state_status_name(MldStateStatus status);

#ifdef __cplusplus
}
#endif

#endif
