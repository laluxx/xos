/// emit_backend.h — target emitter interface
//// Public contract
/* Backend emitter vtable: the seam between the machine-form pipeline and
 * per-target emitters. */
#ifndef MONADC_EMIT_BACKEND_H
#define MONADC_EMIT_BACKEND_H

#include "emit_internal.h"
#include "objbuf.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct emit_backend_emitter_t {
  const char *name;
  const native_target_info_t *target;
  /* Machine-form -> target emission (text or bytes via obj writers). */
  bool (*emit_mach_scalar)(native_writer_t *w, const native_target_info_t *target,
                           const mach_func_t *mach, const char *func_name,
                           bool tag_return, char *err, size_t err_len);
  /* Optimized-IR -> target emission. */
  bool (*emit_ir)(native_writer_t *w, const native_target_info_t *target,
                  const ir_func_t *ir, const char *func_name,
                  bool tag_return, char *err, size_t err_len);
} emit_backend_emitter_t;

#endif
