#include "../compiler_diagnostic.h"
#include "include/monad/embed.h"

#include "runtime_internal.h"

const char *embed_status_diagnostic_code(monad_status_t status) {
  MonDiagnosticId id;
  switch (status) {
  case MONAD_ERROR_INVALID_ARGUMENT:
    id = MON_DIAG_EMBED_INVALID_ARGUMENT;
    break;
  case MONAD_ERROR_OUT_OF_MEMORY:
    id = MON_DIAG_EMBED_OUT_OF_MEMORY;
    break;
  case MONAD_ERROR_ABI_MISMATCH:
    id = MON_DIAG_EMBED_ABI_MISMATCH;
    break;
  case MONAD_ERROR_BUSY:
    id = MON_DIAG_EMBED_BUSY;
    break;
  case MONAD_ERROR_WRONG_THREAD:
    id = MON_DIAG_EMBED_WRONG_THREAD;
    break;
  case MONAD_ERROR_NOT_FOUND:
    id = MON_DIAG_EMBED_NOT_FOUND;
    break;
  case MONAD_ERROR_SIGNATURE_MISMATCH:
    id = MON_DIAG_EMBED_SIGNATURE_MISMATCH;
    break;
  case MONAD_ERROR_CERTIFICATE_MISMATCH:
    id = MON_DIAG_EMBED_CERTIFICATE_MISMATCH;
    break;
  case MONAD_ERROR_ALREADY_EXISTS:
    id = MON_DIAG_EMBED_ALREADY_EXISTS;
    break;
  case MONAD_ERROR_TYPE_MISMATCH:
    id = MON_DIAG_EMBED_TYPE_MISMATCH;
    break;
  case MONAD_ERROR_OWNERSHIP_VIOLATION:
    id = MON_DIAG_EMBED_OWNERSHIP_VIOLATION;
    break;
  case MONAD_ERROR_IO:
    id = MON_DIAG_EMBED_IO_FAILURE;
    break;
  case MONAD_ERROR_INTERNAL:
  default:
    id = MON_DIAG_EMBED_INTERNAL_FAILURE;
    break;
  }
  return mon_diag_code(id);
}
