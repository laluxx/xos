/// emit_io.c — writer, errors, profiles, and tracing
//// Implementation
/* Text writer, bounded error reporting, and trace hook for the emit layer. */
#include "emit_compat.h"
#include "emit_internal.h"

#include "../compat.h"
#include "../compiler_diagnostic.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static MONAD_THREAD_LOCAL const MonDiagnosticPolicy *active_diagnostic_policy;

const MonDiagnosticPolicy *
emit_set_diagnostic_policy(const MonDiagnosticPolicy *policy) {
  const MonDiagnosticPolicy *previous = active_diagnostic_policy;
  active_diagnostic_policy = policy;
  return previous;
}

const MonDiagnosticPolicy *emit_active_diagnostic_policy(void) {
  return active_diagnostic_policy;
}

bool emit_json_diagnostics_active(void) {
  const MonDiagnosticPolicy *policy = active_diagnostic_policy;
  return policy && policy->format == MON_DIAGNOSTIC_FORMAT_JSON;
}

bool emit_debug_env_enabled(const char *name) {
  return !emit_json_diagnostics_active() && name &&
         emit_env_truthy(getenv(name));
}

bool native_writer_reserve(native_writer_t *w, size_t extra) {
  if (!w || extra == 0)
    return true;
  size_t needed = 0;
  if (!native_size_mul_ok(0, 0, &needed) || w->len > SIZE_MAX - extra)
    return false;
  needed = w->len + extra + 1;
  if (needed <= w->cap)
    return true;
  size_t cap = w->cap ? w->cap : 256;
  while (cap < needed) {
    if (cap > SIZE_MAX / 2) {
      cap = needed;
      break;
    }
    cap *= 2;
  }
  char *grown = realloc(w->data, cap);
  if (!grown)
    return false;
  w->data = grown;
  w->cap = cap;
  return true;
}

bool native_put(native_writer_t *w, const char *s) {
  if (!w || !s)
    return false;
  size_t len = strlen(s);
  if (!native_writer_reserve(w, len))
    return false;
  memcpy(w->data + w->len, s, len);
  w->len += len;
  w->data[w->len] = '\0';
  return true;
}

bool native_printf(native_writer_t *w, const char *fmt, ...) {
  if (!w || !fmt)
    return false;
  va_list args;
  va_start(args, fmt);
  va_list copy;
  va_copy(copy, args);
  int needed = vsnprintf(NULL, 0, fmt, copy);
  va_end(copy);
  if (needed < 0 || !native_writer_reserve(w, (size_t)needed)) {
    va_end(args);
    return false;
  }
  vsnprintf(w->data + w->len, (size_t)needed + 1, fmt, args);
  va_end(args);
  w->len += (size_t)needed;
  return true;
}

void native_writer_free(native_writer_t *w) {
  if (!w)
    return;
  free(w->data);
  w->data = NULL;
  w->len = 0;
  w->cap = 0;
}

void native_set_err(char *err, size_t err_len, const char *fmt, ...) {
  if (!err || err_len == 0)
    return;
  va_list args;
  va_start(args, fmt);
  vsnprintf(err, err_len, fmt, args);
  va_end(args);
}

/*
 * Channel-aware trace gate. The shared MONAD_EMIT_TRACE switch enables every
 * channel. Internal callers may keep short TRACE_FOO channel keys; the public
 * environment spelling is normalized to MONAD_EMIT_TRACE_FOO.
 */
bool trace_enabled(const char *channel) {
  if (emit_json_diagnostics_active())
    return false;
  if (emit_env_truthy(getenv("MONAD_EMIT_TRACE")))
    return true;
  if (!channel || !channel[0])
    return false;

  if (strncmp(channel, "MONAD_EMIT_", 11) == 0)
    return emit_env_truthy(getenv(channel));

  const char *suffix = channel;
  if (strncmp(channel, "TRACE_", 6) == 0)
    suffix = channel + 6;

  char env_name[128];
  int n = snprintf(env_name, sizeof(env_name), "MONAD_EMIT_TRACE_%s", suffix);
  if (n <= 0 || (size_t)n >= sizeof(env_name))
    return false;
  return emit_env_truthy(getenv(env_name));
}

void trace_line(const char *tag, const char *fmt, ...) {
  if (!trace_enabled(NULL))
    return;
  char msg[1024];
  va_list args;
  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);
  fprintf(stderr, "[trace %s] %s\n", tag ? tag : "emit", msg);
}

native_profile_kind_t native_profile_kind_from_name(const char *profile_name) {
  if (!profile_name || !*profile_name)
    return NATIVE_PROFILE_DEFAULT;
  if (emit_ascii_ieq(profile_name, "default"))
    return NATIVE_PROFILE_DEFAULT;
  if (emit_ascii_ieq(profile_name, "speed"))
    return NATIVE_PROFILE_SPEED;
  if (emit_ascii_ieq(profile_name, "peak"))
    return NATIVE_PROFILE_PEAK;
  if (emit_ascii_ieq(profile_name, "balanced"))
    return NATIVE_PROFILE_BALANCED;
  if (emit_ascii_ieq(profile_name, "compile"))
    return NATIVE_PROFILE_COMPILE;
  if (emit_ascii_ieq(profile_name, "none"))
    return NATIVE_PROFILE_NONE;
  if (emit_ascii_ieq(profile_name, "size"))
    return NATIVE_PROFILE_SIZE;
  return NATIVE_PROFILE_CUSTOM;
}
