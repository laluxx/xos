/// emit_compat.c — portable compatibility and diagnostics support
//// Implementation
/*
 * emit_compat.c — sink behind the emit_compat.h logging shims.
 *
 * stderr with per-level prefixes, level filtering reads MONAD_EMIT_LOG, and
 * callers may substitute their own sink so the emit layer never depends on
 * the compiler driver's logger.
 */
#include "emit_compat.h"

#include "../compiler_diagnostic.h"

#include <stdarg.h>
#include <stdio.h>

static emit_log_sink_t emit_log_sink = NULL;
static void *emit_log_sink_ctx = NULL;

static const char *emit_log_prefix(emit_log_level_t level) {
  switch (level) {
  case EMIT_LOG_DEBUG:
    return "[debug] ";
  case EMIT_LOG_INFO:
    return "[info] ";
  case EMIT_LOG_WARN:
    return "[warn] ";
  case EMIT_LOG_ERR:
    return "[error] ";
  case EMIT_LOG_SUCCESS:
    return "[ok] ";
  default:
    return "";
  }
}

static emit_log_level_t emit_log_threshold(void) {
  const char *flag = getenv("MONAD_EMIT_LOG");
  if (!flag || !*flag || strcmp(flag, "0") == 0)
    return EMIT_LOG_ERR + 1; /* everything filtered out */
  if (emit_ascii_ieq(flag, "debug"))
    return EMIT_LOG_DEBUG;
  if (emit_ascii_ieq(flag, "info"))
    return EMIT_LOG_INFO;
  if (emit_ascii_ieq(flag, "warn"))
    return EMIT_LOG_WARN;
  if (emit_ascii_ieq(flag, "err") || emit_ascii_ieq(flag, "error"))
    return EMIT_LOG_ERR;
  return EMIT_LOG_DEBUG;
}

void emit_log_set_sink(emit_log_sink_t sink, void *ctx) {
  emit_log_sink = sink;
  emit_log_sink_ctx = ctx;
}

bool emit_log_enabled(emit_log_level_t level) {
  if (emit_json_diagnostics_active() &&
      (level == EMIT_LOG_DEBUG || level == EMIT_LOG_SUCCESS))
    return false;
  if (!emit_log_sink && !emit_env_truthy(getenv("MONAD_EMIT_LOG")))
    return false;
  return level >= emit_log_threshold();
}

void emit_log_emit(emit_log_level_t level, const char *fmt, ...) {
  char msg[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);

  MonDiagnosticId id = MON_DIAG_NONE;
  switch (level) {
  case EMIT_LOG_INFO:
    id = MON_DIAG_NATIVE_EMIT_LOG_INFO;
    break;
  case EMIT_LOG_WARN:
    id = MON_DIAG_NATIVE_EMIT_LOG_WARNING;
    break;
  case EMIT_LOG_ERR:
    id = MON_DIAG_NATIVE_EMIT_LOG_ERROR;
    break;
  case EMIT_LOG_DEBUG:
  case EMIT_LOG_SUCCESS:
  default:
    break;
  }

  if (id == MON_DIAG_NONE && emit_json_diagnostics_active())
    return;

  if (emit_log_sink) {
    if (id == MON_DIAG_NONE) {
      emit_log_sink(level, msg, emit_log_sink_ctx);
    } else {
      char diagnostic[sizeof(msg) + 64];
      const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
      snprintf(diagnostic, sizeof(diagnostic), "%s[%s]: %s",
               mon_diag_severity_name(descriptor->default_severity),
               mon_diag_code(id), msg);
      emit_log_sink(level, diagnostic, emit_log_sink_ctx);
    }
    return;
  }
  if (id == MON_DIAG_NONE) {
    fprintf(stderr, "%s%s\n", emit_log_prefix(level), msg);
    return;
  }
  MonDiagnosticPolicy policy;
  const MonDiagnosticPolicy *active_policy = emit_active_diagnostic_policy();
  if (active_policy) {
    (void)mon_diag_emit(stderr, active_policy, id, NULL, 0, 0, 0, 0, msg);
  } else {
    mon_diag_policy_init(&policy);
    policy.warning_groups = MON_WARNING_GROUP_DEFAULT | MON_WARNING_GROUP_ALL |
                            MON_WARNING_GROUP_EVERYTHING;
    (void)mon_diag_emit(stderr, &policy, id, NULL, 0, 0, 0, 0, msg);
  }
}
