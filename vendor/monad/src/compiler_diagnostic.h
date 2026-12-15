#ifndef MONAD_COMPILER_DIAGNOSTIC_H
#define MONAD_COMPILER_DIAGNOSTIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum MonDiagnosticSeverity {
  MON_DIAG_NOTE,
  MON_DIAG_WARNING,
  MON_DIAG_ERROR,
  MON_DIAG_FATAL,
  MON_DIAG_INTERNAL,
  MON_DIAG_INFORMATION,
  MON_DIAG_HINT
} MonDiagnosticSeverity;

typedef enum MonDiagnosticStatus {
  MON_DIAG_ACTIVE,
  MON_DIAG_RETIRED
} MonDiagnosticStatus;

typedef enum MonWarningCategory {
  MON_WARNING_CATEGORY_NONE = 0,
  MON_WARNING_CATEGORY_INCOMPLETE_PATTERNS = UINT32_C(1) << 0,
  MON_WARNING_CATEGORY_UNREACHABLE_PATTERNS = UINT32_C(1) << 1,
  MON_WARNING_CATEGORY_DERIVING = UINT32_C(1) << 2,
  MON_WARNING_CATEGORY_ARITY_ALIASES = UINT32_C(1) << 3,
  MON_WARNING_CATEGORY_TYPE_NAME_STYLE = UINT32_C(1) << 4,
  MON_WARNING_CATEGORY_CONFIGURATION = UINT32_C(1) << 5,
  MON_WARNING_CATEGORY_INCREMENTAL_STATE = UINT32_C(1) << 6,
  MON_WARNING_CATEGORY_UNSOLVED_METAVARIABLES = UINT32_C(1) << 7,
  MON_WARNING_CATEGORY_PROCESS_CONTROL = UINT32_C(1) << 8,
  MON_WARNING_CATEGORY_STYLE = UINT32_C(1) << 9,
  MON_WARNING_CATEGORY_PATTERN_PARSING = UINT32_C(1) << 10,
  MON_WARNING_CATEGORY_NATIVE_BACKEND = UINT32_C(1) << 11
} MonWarningCategory;

typedef enum MonWarningGroup {
  MON_WARNING_GROUP_NONE = 0,
  MON_WARNING_GROUP_DEFAULT = UINT32_C(1) << 0,
  MON_WARNING_GROUP_EXTRA = UINT32_C(1) << 1,
  MON_WARNING_GROUP_ALL = UINT32_C(1) << 2,
  MON_WARNING_GROUP_EVERYTHING = UINT32_C(1) << 3,
  MON_WARNING_GROUP_COMPAT = UINT32_C(1) << 4,
  MON_WARNING_GROUP_PEDANTIC = UINT32_C(1) << 5
} MonWarningGroup;

typedef enum MonDiagnosticId {
  MON_DIAG_NONE = 0,
#define MON_DIAG(symbol, number, code, name, severity, category, groups,       \
                 status, summary)                                              \
  symbol = number,
#include "compiler_diagnostic.def"
#undef MON_DIAG
} MonDiagnosticId;

typedef struct MonDiagnosticDescriptor {
  MonDiagnosticId id;
  const char *code;
  const char *name;
  const char *summary;
  MonDiagnosticSeverity default_severity;
  MonWarningCategory warning_category;
  MonWarningGroup warning_groups;
  MonDiagnosticStatus status;
} MonDiagnosticDescriptor;

typedef enum MonDiagnosticFormat {
  MON_DIAGNOSTIC_FORMAT_HUMAN,
  MON_DIAGNOSTIC_FORMAT_JSON
} MonDiagnosticFormat;

/* Explicit category settings outrank group settings regardless of command
 * line order. Contradictory settings at the same specificity use the last
 * option. Warning promotion is resolved independently from warning enablement.
 */
typedef struct MonDiagnosticPolicy {
  uint32_t warning_groups;
  uint32_t categories_enabled;
  uint32_t categories_disabled;
  uint32_t categories_promoted;
  uint32_t categories_not_promoted;
  bool warnings_as_errors;
  MonDiagnosticFormat format;
} MonDiagnosticPolicy;

typedef enum MonDiagnosticOptionResult {
  MON_DIAG_OPTION_NOT_HANDLED,
  MON_DIAG_OPTION_APPLIED,
  MON_DIAG_OPTION_INVALID
} MonDiagnosticOptionResult;

const MonDiagnosticDescriptor *mon_diag_lookup(MonDiagnosticId id);
const MonDiagnosticDescriptor *mon_diag_lookup_name(const char *name);
size_t mon_diag_registry_count(void);
bool mon_diag_registry_validate(char *error, size_t error_size);

const char *mon_diag_code(MonDiagnosticId id);
const char *mon_diag_severity_name(MonDiagnosticSeverity severity);
const char *mon_diag_warning_category_name(MonWarningCategory category);
const char *mon_diag_warning_group_name(MonWarningGroup group);

void mon_diag_policy_init(MonDiagnosticPolicy *policy);
MonDiagnosticOptionResult
mon_diag_policy_parse_option(MonDiagnosticPolicy *policy, const char *option,
                             MonDiagnosticId *invalid_id);
bool mon_diag_warning_enabled(const MonDiagnosticPolicy *policy,
                              MonDiagnosticId id);
MonDiagnosticSeverity
mon_diag_effective_severity(const MonDiagnosticPolicy *policy,
                            MonDiagnosticId id);

/* Writes one complete diagnostic record to out. Warning policy is resolved
 * here; mandatory errors and internal failures cannot be suppressed.
 * Returns true when the effective severity is an error or worse, or when
 * rendering/writing fails. An unregistered ID is rendered as MON-90040.
 */
bool mon_diag_emit(FILE *out, const MonDiagnosticPolicy *policy,
                   MonDiagnosticId id, const char *file, uint32_t line,
                   uint32_t column, uint32_t end_line, uint32_t end_column,
                   const char *message);
bool mon_diag_emit_with_help(FILE *out, const MonDiagnosticPolicy *policy,
                             MonDiagnosticId id, const char *file,
                             uint32_t line, uint32_t column, uint32_t end_line,
                             uint32_t end_column, const char *message,
                             const char *help);
bool mon_diag_emit_source(FILE *out, const MonDiagnosticPolicy *policy,
                          MonDiagnosticId id, const char *file, uint32_t line,
                          uint32_t column, uint32_t end_line,
                          uint32_t end_column, const char *message,
                          const char *source_text);
bool mon_diag_emit_source_with_help(FILE *out,
                                    const MonDiagnosticPolicy *policy,
                                    MonDiagnosticId id, const char *file,
                                    uint32_t line, uint32_t column,
                                    uint32_t end_line, uint32_t end_column,
                                    const char *message,
                                    const char *source_text, const char *help);
/* Formats through the same renderer as mon_diag_emit_source_with_help.
 * On success, *formatted is owned by the caller, or NULL when warning policy
 * suppresses the diagnostic. Unregistered IDs format as MON-90040. Returns
 * false when rendering cannot complete, including allocation failure. */
bool mon_diag_format_source_with_help(const MonDiagnosticPolicy *policy,
                                      MonDiagnosticId id, const char *file,
                                      uint32_t line, uint32_t column,
                                      uint32_t end_line, uint32_t end_column,
                                      const char *message,
                                      const char *source_text, const char *help,
                                      char **formatted, bool *is_error);

#endif
