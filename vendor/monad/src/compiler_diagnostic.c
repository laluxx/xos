#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "compiler_diagnostic.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

typedef struct DiagnosticWriter {
  FILE *file;
  char *buffer;
  size_t length;
  size_t capacity;
  bool failed;
} DiagnosticWriter;

static bool diagnostic_writer_reserve(DiagnosticWriter *writer,
                                      size_t additional) {
  if (writer->length == SIZE_MAX ||
      additional > SIZE_MAX - writer->length - 1) {
    writer->failed = true;
    return false;
  }
  size_t required = writer->length + additional + 1;
  if (required <= writer->capacity)
    return true;

  size_t capacity = writer->capacity ? writer->capacity : 256;
  while (capacity < required) {
    if (capacity > SIZE_MAX / 2) {
      capacity = required;
      break;
    }
    capacity *= 2;
  }
  char *buffer = realloc(writer->buffer, capacity);
  if (!buffer) {
    writer->failed = true;
    return false;
  }
  writer->buffer = buffer;
  writer->capacity = capacity;
  return true;
}

static void diagnostic_writer_write(DiagnosticWriter *writer, const char *text,
                                    size_t length) {
  if (writer->failed || !length)
    return;
  if (writer->file) {
    if (fwrite(text, 1, length, writer->file) != length)
      writer->failed = true;
    return;
  }
  if (!diagnostic_writer_reserve(writer, length))
    return;
  memcpy(writer->buffer + writer->length, text, length);
  writer->length += length;
  writer->buffer[writer->length] = '\0';
}

static void diagnostic_writer_char(DiagnosticWriter *writer, char value) {
  diagnostic_writer_write(writer, &value, 1);
}

static void diagnostic_writer_text(DiagnosticWriter *writer, const char *text) {
  diagnostic_writer_write(writer, text, strlen(text));
}

static void diagnostic_writer_printf(DiagnosticWriter *writer,
                                     const char *format, ...) {
  if (writer->failed)
    return;
  va_list args;
  va_start(args, format);
  if (writer->file) {
    if (vfprintf(writer->file, format, args) < 0)
      writer->failed = true;
    va_end(args);
    return;
  }
  va_list size_args;
  va_copy(size_args, args);
  int needed = vsnprintf(NULL, 0, format, size_args);
  va_end(size_args);
  if (needed < 0 ||
      !diagnostic_writer_reserve(writer, (size_t)(needed < 0 ? 0 : needed))) {
    writer->failed = true;
    va_end(args);
    return;
  }
  int written = vsnprintf(writer->buffer + writer->length,
                          writer->capacity - writer->length, format, args);
  if (written < 0 || written != needed) {
    writer->failed = true;
    va_end(args);
    return;
  }
  writer->length += (size_t)written;
  va_end(args);
}

static const MonDiagnosticDescriptor registry[] = {
#define MON_DIAG(symbol, number, code, name, severity, category, groups,       \
                 status, summary)                                              \
  {symbol, code, name, summary, severity, category, groups, status},
#include "compiler_diagnostic.def"
#undef MON_DIAG
};

typedef struct MonWarningCategoryInfo {
  MonWarningCategory category;
  const char *name;
} MonWarningCategoryInfo;

typedef struct MonWarningGroupInfo {
  MonWarningGroup group;
  const char *name;
} MonWarningGroupInfo;

static const MonWarningCategoryInfo warning_categories[] = {
    {MON_WARNING_CATEGORY_INCOMPLETE_PATTERNS, "incomplete-patterns"},
    {MON_WARNING_CATEGORY_UNREACHABLE_PATTERNS, "unreachable-patterns"},
    {MON_WARNING_CATEGORY_DERIVING, "deriving"},
    {MON_WARNING_CATEGORY_ARITY_ALIASES, "arity-aliases"},
    {MON_WARNING_CATEGORY_TYPE_NAME_STYLE, "type-name-style"},
    {MON_WARNING_CATEGORY_CONFIGURATION, "configuration"},
    {MON_WARNING_CATEGORY_INCREMENTAL_STATE, "incremental-state"},
    {MON_WARNING_CATEGORY_UNSOLVED_METAVARIABLES, "unsolved-metavariables"},
    {MON_WARNING_CATEGORY_PROCESS_CONTROL, "process-control"},
    {MON_WARNING_CATEGORY_STYLE, "style"},
    {MON_WARNING_CATEGORY_PATTERN_PARSING, "pattern-parsing"},
    {MON_WARNING_CATEGORY_NATIVE_BACKEND, "native-backend"},
};

static const MonWarningGroupInfo warning_groups[] = {
    {MON_WARNING_GROUP_DEFAULT, "default"},
    {MON_WARNING_GROUP_EXTRA, "extra"},
    {MON_WARNING_GROUP_ALL, "all"},
    {MON_WARNING_GROUP_EVERYTHING, "everything"},
    {MON_WARNING_GROUP_COMPAT, "compat"},
    {MON_WARNING_GROUP_PEDANTIC, "pedantic"},
};

static void set_error(char *error, size_t error_size, const char *message) {
  if (error && error_size)
    snprintf(error, error_size, "%s", message);
}

const MonDiagnosticDescriptor *mon_diag_lookup(MonDiagnosticId id) {
  for (size_t i = 0; i < sizeof(registry) / sizeof(registry[0]); i++)
    if (registry[i].id == id)
      return &registry[i];
  return NULL;
}

const MonDiagnosticDescriptor *mon_diag_lookup_name(const char *name) {
  if (!name)
    return NULL;
  for (size_t i = 0; i < sizeof(registry) / sizeof(registry[0]); i++)
    if (strcmp(registry[i].name, name) == 0)
      return &registry[i];
  return NULL;
}

size_t mon_diag_registry_count(void) {
  return sizeof(registry) / sizeof(registry[0]);
}

static bool warning_category_known(MonWarningCategory category) {
  for (size_t i = 0;
       i < sizeof(warning_categories) / sizeof(warning_categories[0]); i++)
    if (warning_categories[i].category == category)
      return true;
  return category == MON_WARNING_CATEGORY_NONE;
}

static bool warning_groups_known(MonWarningGroup groups) {
  const uint32_t all_groups =
      MON_WARNING_GROUP_DEFAULT | MON_WARNING_GROUP_EXTRA |
      MON_WARNING_GROUP_ALL | MON_WARNING_GROUP_EVERYTHING |
      MON_WARNING_GROUP_COMPAT | MON_WARNING_GROUP_PEDANTIC;
  return ((uint32_t)groups & ~all_groups) == 0;
}

bool mon_diag_registry_validate(char *error, size_t error_size) {
  for (size_t i = 0;
       i < sizeof(warning_categories) / sizeof(warning_categories[0]); i++) {
    if (!warning_categories[i].name || !warning_categories[i].name[0] ||
        !warning_categories[i].category) {
      set_error(error, error_size, "warning category metadata is invalid");
      return false;
    }
    for (size_t j = i + 1;
         j < sizeof(warning_categories) / sizeof(warning_categories[0]); j++) {
      if (warning_categories[i].category == warning_categories[j].category ||
          strcmp(warning_categories[i].name, warning_categories[j].name) == 0) {
        set_error(error, error_size, "duplicate warning category");
        return false;
      }
    }
  }
  for (size_t i = 0; i < sizeof(warning_groups) / sizeof(warning_groups[0]);
       i++) {
    if (!warning_groups[i].name || !warning_groups[i].name[0] ||
        !warning_groups[i].group) {
      set_error(error, error_size, "warning group metadata is invalid");
      return false;
    }
    for (size_t j = i + 1;
         j < sizeof(warning_groups) / sizeof(warning_groups[0]); j++) {
      if (warning_groups[i].group == warning_groups[j].group ||
          strcmp(warning_groups[i].name, warning_groups[j].name) == 0) {
        set_error(error, error_size, "duplicate warning group");
        return false;
      }
    }
  }

  for (size_t i = 0; i < sizeof(registry) / sizeof(registry[0]); i++) {
    const MonDiagnosticDescriptor *item = &registry[i];
    if (!item->name || !item->name[0] || !item->summary || !item->summary[0]) {
      set_error(error, error_size, "diagnostic name and summary are required");
      return false;
    }
    if (item->default_severity < MON_DIAG_NOTE ||
        item->default_severity > MON_DIAG_HINT ||
        (item->status != MON_DIAG_ACTIVE && item->status != MON_DIAG_RETIRED)) {
      set_error(error, error_size, "diagnostic classification is invalid");
      return false;
    }
    char expected_code[16];
    snprintf(expected_code, sizeof(expected_code), "MON-%05u",
             (unsigned)item->id);
    if (!item->code || strcmp(item->code, expected_code) != 0) {
      set_error(error, error_size, "diagnostic code does not match its ID");
      return false;
    }
    if (item->default_severity == MON_DIAG_WARNING) {
      if (item->warning_category == MON_WARNING_CATEGORY_NONE ||
          !warning_category_known(item->warning_category)) {
        set_error(error, error_size,
                  "warning diagnostic has no registered warning category");
        return false;
      }
      if (!(item->warning_groups & MON_WARNING_GROUP_EVERYTHING)) {
        set_error(error, error_size,
                  "warning diagnostic is excluded from -Weverything");
        return false;
      }
    } else if (item->warning_category != MON_WARNING_CATEGORY_NONE) {
      set_error(error, error_size,
                "non-warning diagnostic has warning-category metadata");
      return false;
    }
    if (!warning_groups_known(item->warning_groups)) {
      set_error(error, error_size, "diagnostic references an unknown group");
      return false;
    }
    for (size_t j = i + 1; j < sizeof(registry) / sizeof(registry[0]); j++) {
      if (item->id == registry[j].id) {
        set_error(error, error_size, "duplicate diagnostic ID");
        return false;
      }
      if (strcmp(item->name, registry[j].name) == 0) {
        set_error(error, error_size, "duplicate diagnostic name");
        return false;
      }
    }
  }
  if (error && error_size)
    error[0] = '\0';
  return true;
}

const char *mon_diag_code(MonDiagnosticId id) {
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
  return descriptor ? descriptor->code : "MON-90040";
}

const char *mon_diag_severity_name(MonDiagnosticSeverity severity) {
  switch (severity) {
  case MON_DIAG_NOTE:
    return "note";
  case MON_DIAG_WARNING:
    return "warning";
  case MON_DIAG_ERROR:
    return "error";
  case MON_DIAG_FATAL:
    return "fatal";
  case MON_DIAG_INTERNAL:
    return "internal compiler error";
  case MON_DIAG_INFORMATION:
    return "information";
  case MON_DIAG_HINT:
    return "hint";
  }
  return "error";
}

const char *mon_diag_warning_category_name(MonWarningCategory category) {
  for (size_t i = 0;
       i < sizeof(warning_categories) / sizeof(warning_categories[0]); i++)
    if (warning_categories[i].category == category)
      return warning_categories[i].name;
  return NULL;
}

const char *mon_diag_warning_group_name(MonWarningGroup group) {
  for (size_t i = 0; i < sizeof(warning_groups) / sizeof(warning_groups[0]);
       i++)
    if (warning_groups[i].group == group)
      return warning_groups[i].name;
  return NULL;
}

void mon_diag_policy_init(MonDiagnosticPolicy *policy) {
  if (policy) {
    memset(policy, 0, sizeof(*policy));
    policy->warning_groups = MON_WARNING_GROUP_DEFAULT;
  }
}

static MonWarningCategory warning_category_by_name(const char *name) {
  for (size_t i = 0;
       i < sizeof(warning_categories) / sizeof(warning_categories[0]); i++)
    if (strcmp(warning_categories[i].name, name) == 0)
      return warning_categories[i].category;
  return MON_WARNING_CATEGORY_NONE;
}

static MonWarningGroup warning_group_by_name(const char *name) {
  for (size_t i = 0; i < sizeof(warning_groups) / sizeof(warning_groups[0]);
       i++)
    if (strcmp(warning_groups[i].name, name) == 0)
      return warning_groups[i].group;
  return MON_WARNING_GROUP_NONE;
}

static MonDiagnosticOptionResult invalid_option(MonDiagnosticId id,
                                                MonDiagnosticId *invalid_id) {
  if (invalid_id)
    *invalid_id = id;
  return MON_DIAG_OPTION_INVALID;
}

static void set_group(MonDiagnosticPolicy *policy, MonWarningGroup group,
                      bool enabled) {
  if (enabled)
    policy->warning_groups |= (uint32_t)group;
  else
    policy->warning_groups &= ~(uint32_t)group;
}

static MonDiagnosticOptionResult
parse_group_option(MonDiagnosticPolicy *policy, const char *name, bool enabled,
                   MonDiagnosticId *invalid_id) {
  MonWarningGroup group = warning_group_by_name(name);
  if (group == MON_WARNING_GROUP_NONE)
    return MON_DIAG_OPTION_NOT_HANDLED;
  set_group(policy, group, enabled);
  (void)invalid_id;
  return MON_DIAG_OPTION_APPLIED;
}

static MonDiagnosticOptionResult
parse_category_enable(MonDiagnosticPolicy *policy, const char *name,
                      bool enabled, MonDiagnosticId *invalid_id) {
  MonWarningCategory category = warning_category_by_name(name);
  if (category == MON_WARNING_CATEGORY_NONE)
    return invalid_option(MON_DIAG_UNKNOWN_WARNING_OPTION, invalid_id);
  if (enabled) {
    policy->categories_enabled |= (uint32_t)category;
    policy->categories_disabled &= ~(uint32_t)category;
  } else {
    policy->categories_disabled |= (uint32_t)category;
    policy->categories_enabled &= ~(uint32_t)category;
  }
  return MON_DIAG_OPTION_APPLIED;
}

static MonDiagnosticOptionResult
parse_category_promotion(MonDiagnosticPolicy *policy, const char *name,
                         bool promoted, MonDiagnosticId *invalid_id) {
  MonWarningCategory category = warning_category_by_name(name);
  if (category == MON_WARNING_CATEGORY_NONE)
    return invalid_option(MON_DIAG_UNKNOWN_WARNING_OPTION, invalid_id);
  if (promoted) {
    policy->categories_promoted |= (uint32_t)category;
    policy->categories_not_promoted &= ~(uint32_t)category;
    /* GCC-compatible behavior: -Werror=category also enables the warning. */
    policy->categories_enabled |= (uint32_t)category;
    policy->categories_disabled &= ~(uint32_t)category;
  } else {
    policy->categories_not_promoted |= (uint32_t)category;
    policy->categories_promoted &= ~(uint32_t)category;
  }
  return MON_DIAG_OPTION_APPLIED;
}

MonDiagnosticOptionResult
mon_diag_policy_parse_option(MonDiagnosticPolicy *policy, const char *option,
                             MonDiagnosticId *invalid_id) {
  if (!policy || !option)
    return MON_DIAG_OPTION_NOT_HANDLED;
  if (invalid_id)
    *invalid_id = MON_DIAG_UNKNOWN_WARNING_OPTION;

  if (strcmp(option, "--diagnostic-format=json") == 0) {
    policy->format = MON_DIAGNOSTIC_FORMAT_JSON;
    return MON_DIAG_OPTION_APPLIED;
  }
  if (strcmp(option, "--diagnostic-format=human") == 0) {
    policy->format = MON_DIAGNOSTIC_FORMAT_HUMAN;
    return MON_DIAG_OPTION_APPLIED;
  }
  if (strcmp(option, "--diagnostic-format") == 0)
    return invalid_option(MON_DIAG_UNKNOWN_DIAGNOSTIC_FORMAT, invalid_id);
  if (strncmp(option, "--diagnostic-format=", 20) == 0)
    return invalid_option(MON_DIAG_UNKNOWN_DIAGNOSTIC_FORMAT, invalid_id);

  if (strcmp(option, "-Werror") == 0) {
    policy->warnings_as_errors = true;
    return MON_DIAG_OPTION_APPLIED;
  }
  if (strcmp(option, "-Wno-error") == 0) {
    policy->warnings_as_errors = false;
    return MON_DIAG_OPTION_APPLIED;
  }
  if (strncmp(option, "-Werror=", 8) == 0) {
    if (!option[8])
      return invalid_option(MON_DIAG_UNKNOWN_WARNING_OPTION, invalid_id);
    return parse_category_promotion(policy, option + 8, true, invalid_id);
  }
  if (strncmp(option, "-Wno-error=", 11) == 0) {
    if (!option[11])
      return invalid_option(MON_DIAG_UNKNOWN_WARNING_OPTION, invalid_id);
    return parse_category_promotion(policy, option + 11, false, invalid_id);
  }
  if (strncmp(option, "-Wno-", 5) == 0) {
    if (!option[5])
      return invalid_option(MON_DIAG_UNKNOWN_WARNING_OPTION, invalid_id);
    MonDiagnosticOptionResult group_result =
        parse_group_option(policy, option + 5, false, invalid_id);
    if (group_result != MON_DIAG_OPTION_NOT_HANDLED)
      return group_result;
    return parse_category_enable(policy, option + 5, false, invalid_id);
  }
  if (strncmp(option, "-W", 2) != 0)
    return MON_DIAG_OPTION_NOT_HANDLED;
  if (!option[2])
    return invalid_option(MON_DIAG_UNKNOWN_WARNING_OPTION, invalid_id);
  MonDiagnosticOptionResult group_result =
      parse_group_option(policy, option + 2, true, invalid_id);
  if (group_result != MON_DIAG_OPTION_NOT_HANDLED)
    return group_result;
  return parse_category_enable(policy, option + 2, true, invalid_id);
}

bool mon_diag_warning_enabled(const MonDiagnosticPolicy *policy,
                              MonDiagnosticId id) {
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
  if (!descriptor || descriptor->default_severity != MON_DIAG_WARNING)
    return false;
  if (!policy)
    return false;
  uint32_t category = (uint32_t)descriptor->warning_category;
  if (policy->categories_disabled & category)
    return false;
  if (policy->categories_enabled & category)
    return true;
  return (policy->warning_groups & (uint32_t)descriptor->warning_groups) != 0;
}

MonDiagnosticSeverity
mon_diag_effective_severity(const MonDiagnosticPolicy *policy,
                            MonDiagnosticId id) {
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
  if (!descriptor)
    return MON_DIAG_ERROR;
  if (descriptor->default_severity != MON_DIAG_WARNING)
    return descriptor->default_severity;
  if (!mon_diag_warning_enabled(policy, id))
    return MON_DIAG_WARNING;

  uint32_t category = (uint32_t)descriptor->warning_category;
  if (policy->categories_promoted & category)
    return MON_DIAG_ERROR;
  if (policy->categories_not_promoted & category)
    return MON_DIAG_WARNING;
  return policy->warnings_as_errors ? MON_DIAG_ERROR : MON_DIAG_WARNING;
}

static size_t utf8_sequence_length(const unsigned char *text) {
  unsigned char lead = text[0];
  if (lead < 0x80)
    return 1;
  if (lead >= 0xc2 && lead <= 0xdf) {
    if (text[1] && (text[1] & 0xc0) == 0x80)
      return 2;
    return 0;
  }
  if (lead >= 0xe0 && lead <= 0xef) {
    unsigned char second = text[1];
    unsigned char third = second ? text[2] : 0;
    if (!second || !third || (second & 0xc0) != 0x80 ||
        (third & 0xc0) != 0x80 || (lead == 0xe0 && second < 0xa0) ||
        (lead == 0xed && second >= 0xa0))
      return 0;
    return 3;
  }
  if (lead >= 0xf0 && lead <= 0xf4) {
    unsigned char second = text[1];
    unsigned char third = second ? text[2] : 0;
    unsigned char fourth = third ? text[3] : 0;
    if (!second || !third || !fourth || (second & 0xc0) != 0x80 ||
        (third & 0xc0) != 0x80 || (fourth & 0xc0) != 0x80 ||
        (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second >= 0x90))
      return 0;
    return 4;
  }
  return 0;
}

static void json_string(DiagnosticWriter *writer, const char *text) {
  diagnostic_writer_char(writer, '"');
  if (text) {
    for (const unsigned char *p = (const unsigned char *)text; *p;) {
      switch (*p) {
      case '"':
        diagnostic_writer_write(writer, "\\\"", 2);
        p++;
        break;
      case '\\':
        diagnostic_writer_write(writer, "\\\\", 2);
        p++;
        break;
      case '\b':
        diagnostic_writer_write(writer, "\\b", 2);
        p++;
        break;
      case '\f':
        diagnostic_writer_write(writer, "\\f", 2);
        p++;
        break;
      case '\n':
        diagnostic_writer_write(writer, "\\n", 2);
        p++;
        break;
      case '\r':
        diagnostic_writer_write(writer, "\\r", 2);
        p++;
        break;
      case '\t':
        diagnostic_writer_write(writer, "\\t", 2);
        p++;
        break;
      default:
        if (*p < 0x20) {
          diagnostic_writer_printf(writer, "\\u%04x", (unsigned)*p);
          p++;
        } else if (*p < 0x80) {
          diagnostic_writer_char(writer, (char)*p++);
        } else {
          size_t length = utf8_sequence_length(p);
          if (length) {
            diagnostic_writer_write(writer, (const char *)p, length);
            p += length;
          } else {
            diagnostic_writer_write(writer, "\\uFFFD", 6);
            p++;
          }
        }
        break;
      }
    }
  }
  diagnostic_writer_char(writer, '"');
}

static void human_text(DiagnosticWriter *writer, const char *text,
                       bool preserve_newlines) {
  if (!text)
    return;
  static const char hex[] = "0123456789ABCDEF";
  for (const unsigned char *p = (const unsigned char *)text; *p;) {
    if (*p == '\n' && preserve_newlines) {
      diagnostic_writer_char(writer, '\n');
      p++;
    } else if (*p < 0x20 || *p == 0x7f) {
      char escaped[4] = {'\\', 'x', hex[*p >> 4], hex[*p & 0x0f]};
      diagnostic_writer_write(writer, escaped, sizeof(escaped));
      p++;
    } else if (*p < 0x80) {
      diagnostic_writer_char(writer, (char)*p++);
    } else {
      size_t length = utf8_sequence_length(p);
      if (length) {
        diagnostic_writer_write(writer, (const char *)p, length);
        p += length;
      } else {
        char escaped[4] = {'\\', 'x', hex[*p >> 4], hex[*p & 0x0f]};
        diagnostic_writer_write(writer, escaped, sizeof(escaped));
        p++;
      }
    }
  }
}

static void emit_json(DiagnosticWriter *writer,
                      const MonDiagnosticDescriptor *descriptor,
                      MonDiagnosticSeverity severity, const char *file,
                      uint32_t line, uint32_t column, uint32_t end_line,
                      uint32_t end_column, const char *message,
                      const char *help) {
  const char *category =
      mon_diag_warning_category_name(descriptor->warning_category);
  diagnostic_writer_printf(
      writer,
      "{\"schema_version\":1,\"code\":\"%s\",\"name\":\"%s\","
      "\"severity\":\"%s\",\"original_severity\":\"%s\","
      "\"warning_flag\":",
      mon_diag_code(descriptor->id), descriptor->name,
      mon_diag_severity_name(severity),
      mon_diag_severity_name(descriptor->default_severity));
  if (category) {
    diagnostic_writer_char(writer, '"');
    diagnostic_writer_printf(writer, "-W%s", category);
    diagnostic_writer_char(writer, '"');
  } else {
    diagnostic_writer_write(writer, "null", 4);
  }
  diagnostic_writer_text(writer, ",\"message\":");
  json_string(writer, message ? message : descriptor->summary);
  diagnostic_writer_text(writer, ",\"notes\":[");
  if (help && help[0]) {
    diagnostic_writer_text(writer, "{\"kind\":\"help\",\"message\":");
    json_string(writer, help);
    diagnostic_writer_char(writer, '}');
  }
  diagnostic_writer_text(writer, "],\"primary_span\":{\"file\":");
  if (file)
    json_string(writer, file);
  else
    diagnostic_writer_text(writer, "null");
  diagnostic_writer_printf(writer,
                           ",\"line\":%u,\"column\":%u,\"end_line\":%u,"
                           "\"end_column\":%u}}\n",
                           (unsigned)line, (unsigned)column, (unsigned)end_line,
                           (unsigned)end_column);
}

static size_t source_character_length(const unsigned char *text,
                                      size_t remaining) {
  if (text[0] < 0x80)
    return 1;
  size_t length = utf8_sequence_length(text);
  return length && length <= remaining ? length : 1;
}

static size_t source_character_width(unsigned char first, size_t length,
                                     size_t display_column) {
  if (first == '\t')
    return 8 - display_column % 8;
  if (first < 0x20 || first == 0x7f || (first >= 0x80 && length == 1))
    return 4;
  return 1;
}

static void emit_source_character(DiagnosticWriter *writer,
                                  const unsigned char *text, size_t length,
                                  size_t display_column) {
  unsigned char first = text[0];
  if (first == '\t') {
    size_t spaces = source_character_width(first, length, display_column);
    for (size_t i = 0; i < spaces; i++)
      diagnostic_writer_char(writer, ' ');
  } else if (first < 0x20 || first == 0x7f || (first >= 0x80 && length == 1)) {
    static const char hex[] = "0123456789ABCDEF";
    char escaped[4] = {'\\', 'x', hex[first >> 4], hex[first & 0x0f]};
    diagnostic_writer_write(writer, escaped, sizeof(escaped));
  } else {
    diagnostic_writer_write(writer, (const char *)text, length);
  }
}

static void emit_source_context(DiagnosticWriter *writer,
                                const char *source_text, uint32_t line,
                                uint32_t column, uint32_t end_column) {
  if (!source_text || !line)
    return;

  const char *line_start = source_text;
  uint32_t source_line = 1;
  while (source_line < line && *line_start) {
    if (*line_start == '\n')
      source_line++;
    line_start++;
  }
  if (source_line != line)
    return;

  const char *line_end = line_start;
  while (*line_end && *line_end != '\n')
    line_end++;
  size_t line_length = (size_t)(line_end - line_start);
  if (line_length && line_start[line_length - 1] == '\r')
    line_length--;
  diagnostic_writer_printf(writer, "%5u | ", (unsigned)line);
  size_t display_column = 0;
  for (size_t i = 0; i < line_length;) {
    const unsigned char *text = (const unsigned char *)&line_start[i];
    size_t length = source_character_length(text, line_length - i);
    emit_source_character(writer, text, length, display_column);
    display_column += source_character_width(text[0], length, display_column);
    i += length;
  }
  diagnostic_writer_char(writer, '\n');
  diagnostic_writer_write(writer, "      | ", 8);

  size_t start_byte = column ? (size_t)column - 1 : 0;
  if (start_byte > line_length)
    start_byte = line_length;
  size_t end_byte = end_column > column ? (size_t)end_column - 1 : start_byte;
  if (end_byte > line_length)
    end_byte = line_length;
  size_t prefix_end = 0;
  while (prefix_end < start_byte) {
    const unsigned char *text = (const unsigned char *)&line_start[prefix_end];
    size_t length = source_character_length(text, line_length - prefix_end);
    if (prefix_end + length > start_byte)
      break;
    prefix_end += length;
  }
  size_t marker_end = prefix_end;
  while (marker_end < end_byte && marker_end < line_length) {
    const unsigned char *text = (const unsigned char *)&line_start[marker_end];
    marker_end += source_character_length(text, line_length - marker_end);
  }

  display_column = 0;
  for (size_t i = 0; i < prefix_end;) {
    const unsigned char *text = (const unsigned char *)&line_start[i];
    size_t length = source_character_length(text, prefix_end - i);
    size_t width = source_character_width(text[0], length, display_column);
    for (size_t j = 0; j < width; j++)
      diagnostic_writer_char(writer, ' ');
    display_column += width;
    i += length;
  }
  size_t marker_count = 0;
  for (size_t i = prefix_end; i < marker_end;) {
    const unsigned char *text = (const unsigned char *)&line_start[i];
    size_t length = source_character_length(text, marker_end - i);
    size_t width = source_character_width(text[0], length, display_column);
    marker_count += width;
    display_column += width;
    i += length;
  }
  if (!marker_count)
    marker_count = 1;
  for (size_t i = 0; i < marker_count; i++)
    diagnostic_writer_char(writer, i == 0 ? '^' : '~');
  diagnostic_writer_char(writer, '\n');
}

static bool render_diagnostic(DiagnosticWriter *writer,
                              const MonDiagnosticPolicy *policy,
                              MonDiagnosticId id, const char *file,
                              uint32_t line, uint32_t column, uint32_t end_line,
                              uint32_t end_column, const char *message,
                              const char *source_text, const char *help,
                              bool *is_error) {
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
  if (!descriptor)
    return false;
  if (descriptor->default_severity == MON_DIAG_WARNING &&
      !mon_diag_warning_enabled(policy, id))
    return true;

  if (line && column &&
      (!end_line || end_line < line ||
       (end_line == line && end_column < column))) {
    end_line = line;
    end_column = column == UINT32_MAX ? column : column + 1;
  }
  MonDiagnosticSeverity severity = mon_diag_effective_severity(policy, id);
  if (is_error)
    *is_error = severity == MON_DIAG_ERROR || severity == MON_DIAG_FATAL ||
                severity == MON_DIAG_INTERNAL;
  if (policy && policy->format == MON_DIAGNOSTIC_FORMAT_JSON) {
    emit_json(writer, descriptor, severity, file, line, column, end_line,
              end_column, message, help);
  } else {
    if (file && file[0]) {
      human_text(writer, file, false);
      diagnostic_writer_printf(writer, ":%u:%u: ", (unsigned)line,
                               (unsigned)column);
    }
    diagnostic_writer_printf(writer,
                             "%s[%s]: ", mon_diag_severity_name(severity),
                             mon_diag_code(id));
    human_text(writer, message ? message : descriptor->summary, true);
    const char *category =
        mon_diag_warning_category_name(descriptor->warning_category);
    if (category)
      diagnostic_writer_printf(writer, " [-W%s]", category);
    diagnostic_writer_char(writer, '\n');
    if (end_line == line)
      emit_source_context(writer, source_text, line, column, end_column);
    if (help && help[0]) {
      diagnostic_writer_text(writer, "  help: ");
      human_text(writer, help, true);
      diagnostic_writer_char(writer, '\n');
    }
  }
  return !writer->failed;
}

static bool render_registered_diagnostic(
    DiagnosticWriter *writer, const MonDiagnosticPolicy *policy,
    MonDiagnosticId id, const char *file, uint32_t line, uint32_t column,
    uint32_t end_line, uint32_t end_column, const char *message,
    const char *source_text, const char *help, bool *is_error) {
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(id);
  if (descriptor && descriptor->status == MON_DIAG_ACTIVE)
    return render_diagnostic(writer, policy, id, file, line, column, end_line,
                             end_column, message, source_text, help, is_error);

  char internal_message[128];
  MonDiagnosticId internal_id;
  if (descriptor) {
    internal_id = MON_DIAG_INTERNAL_RETIRED_DIAGNOSTIC_EMITTED;
    snprintf(internal_message, sizeof(internal_message),
             "emission referenced retired diagnostic ID %u", (unsigned)id);
  } else {
    internal_id = MON_DIAG_INTERNAL_UNREGISTERED_DIAGNOSTIC_ID;
    snprintf(internal_message, sizeof(internal_message),
             "emission referenced unregistered diagnostic ID %u", (unsigned)id);
  }
  return render_diagnostic(writer, policy, internal_id, file, line, column,
                           end_line, end_column, internal_message, source_text,
                           NULL, is_error);
}

bool mon_diag_emit_source_with_help(FILE *out,
                                    const MonDiagnosticPolicy *policy,
                                    MonDiagnosticId id, const char *file,
                                    uint32_t line, uint32_t column,
                                    uint32_t end_line, uint32_t end_column,
                                    const char *message,
                                    const char *source_text, const char *help) {
  FILE *target = out ? out : stderr;
  flockfile(target);
  DiagnosticWriter writer = {.file = target};
  bool is_error = false;
  bool rendered = render_registered_diagnostic(
      &writer, policy, id, file, line, column, end_line, end_column, message,
      source_text, help, &is_error);
  funlockfile(target);
  return !rendered || is_error;
}

bool mon_diag_format_source_with_help(const MonDiagnosticPolicy *policy,
                                      MonDiagnosticId id, const char *file,
                                      uint32_t line, uint32_t column,
                                      uint32_t end_line, uint32_t end_column,
                                      const char *message,
                                      const char *source_text, const char *help,
                                      char **formatted, bool *is_error) {
  if (!formatted)
    return false;
  *formatted = NULL;
  if (is_error)
    *is_error = false;
  DiagnosticWriter writer = {0};
  if (!render_registered_diagnostic(&writer, policy, id, file, line, column,
                                    end_line, end_column, message, source_text,
                                    help, is_error)) {
    free(writer.buffer);
    return false;
  }
  if (!writer.buffer)
    return true;
  *formatted = writer.buffer;
  return true;
}

bool mon_diag_emit_source(FILE *out, const MonDiagnosticPolicy *policy,
                          MonDiagnosticId id, const char *file, uint32_t line,
                          uint32_t column, uint32_t end_line,
                          uint32_t end_column, const char *message,
                          const char *source_text) {
  return mon_diag_emit_source_with_help(out, policy, id, file, line, column,
                                        end_line, end_column, message,
                                        source_text, NULL);
}

bool mon_diag_emit(FILE *out, const MonDiagnosticPolicy *policy,
                   MonDiagnosticId id, const char *file, uint32_t line,
                   uint32_t column, uint32_t end_line, uint32_t end_column,
                   const char *message) {
  return mon_diag_emit_source(out, policy, id, file, line, column, end_line,
                              end_column, message, NULL);
}

bool mon_diag_emit_with_help(FILE *out, const MonDiagnosticPolicy *policy,
                             MonDiagnosticId id, const char *file,
                             uint32_t line, uint32_t column, uint32_t end_line,
                             uint32_t end_column, const char *message,
                             const char *help) {
  return mon_diag_emit_source_with_help(out, policy, id, file, line, column,
                                        end_line, end_column, message, NULL,
                                        help);
}
