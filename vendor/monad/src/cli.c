#include "cli.h"
#include "buildsystem.h"
#include "compat.h"
#include "completion.h"
#include "config.h"
#include "debugger.h"
#include "emit/native_cli.h"
#include "lsp_repl.h"
#include "tooling/host_process.h"
#include <libgen.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#if !defined(_WIN32)
#include <sys/wait.h>
#endif
#include <dirent.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#if defined(_WIN32)
#include <direct.h>
#include <windows.h>
#endif

/// Internal helpers

static void emit_cli_diagnostic(const CompilerFlags *flags, MonDiagnosticId id,
                                const char *message) {
  const MonDiagnosticPolicy *policy = flags ? &flags->diagnostic_policy : NULL;
  (void)mon_diag_emit(stderr, policy, id, NULL, 0, 0, 0, 0, message);
}

static void emit_policy_diagnostic(const MonDiagnosticPolicy *policy,
                                   MonDiagnosticId id, const char *message) {
  (void)mon_diag_emit(stderr, policy, id, NULL, 0, 0, 0, 0, message);
}

static void emit_cli_out_of_memory(const CompilerFlags *flags,
                                   const char *operation) {
  char message[256];
  snprintf(message, sizeof(message), "out of memory %s",
           operation ? operation : "processing command");
  emit_cli_diagnostic(flags, MON_DIAG_CLI_FILE_CREATE_FAILED, message);
  exit(1);
}

static void emit_cli_path_failure(const CompilerFlags *flags,
                                  const char *operation) {
  if (errno == ENOMEM)
    emit_cli_out_of_memory(flags, operation);
  char message[256];
  snprintf(message, sizeof(message), "%s path is too long",
           operation ? operation : "requested");
  emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_PATH_TOO_LONG, message);
  exit(1);
}

static void emit_unknown_cli_option(const CompilerFlags *flags,
                                    const char *option) {
  char message[256];
  snprintf(message, sizeof(message), "unrecognized option `%s`",
           option ? option : "");
  emit_cli_diagnostic(flags, MON_DIAG_UNKNOWN_COMMAND_LINE_OPTION, message);
}

static void emit_unexpected_cli_argument(const CompilerFlags *flags,
                                         const char *argument) {
  char message[256];
  snprintf(message, sizeof(message), "unexpected argument `%s`",
           argument ? argument : "");
  emit_cli_diagnostic(flags, MON_DIAG_UNEXPECTED_COMMAND_LINE_ARGUMENT,
                      message);
}

static void emit_unknown_cli_argument(const CompilerFlags *flags,
                                      const char *argument) {
  if (argument && argument[0] == '-')
    emit_unknown_cli_option(flags, argument);
  else
    emit_unexpected_cli_argument(flags, argument);
}

static bool cli_diagnostics_are_human(const CompilerFlags *flags) {
  return !flags ||
         flags->diagnostic_policy.format == MON_DIAGNOSTIC_FORMAT_HUMAN;
}

static int host_mkdir(const char *path) {
#if defined(_WIN32)
  return _mkdir(path);
#else
  return mkdir(path, 0755);
#endif
}

static char *cli_strndup(const char *s, size_t n) {
  char *r = malloc(n + 1);
  if (!r) {
    errno = ENOMEM;
    return NULL;
  }
  memcpy(r, s, n);
  r[n] = '\0';
  return r;
}

static char *cli_join_path(const char *directory, const char *name) {
  if (!directory || !name) {
    errno = EINVAL;
    return NULL;
  }
  size_t directory_length = strlen(directory);
  size_t name_length = strlen(name);
  bool separator = directory_length > 0 &&
                   directory[directory_length - 1] != '/' &&
                   directory[directory_length - 1] != '\\';
  size_t prefix_length = directory_length;
  if (separator) {
    if (prefix_length == SIZE_MAX) {
      errno = ENAMETOOLONG;
      return NULL;
    }
    prefix_length++;
  }
  if (prefix_length == SIZE_MAX || name_length > SIZE_MAX - prefix_length - 1) {
    errno = ENAMETOOLONG;
    return NULL;
  }
  char *path = malloc(prefix_length + name_length + 1);
  if (!path) {
    errno = ENOMEM;
    return NULL;
  }
  memcpy(path, directory, directory_length);
  if (separator)
    path[directory_length] = '/';
  memcpy(path + prefix_length, name, name_length + 1);
  return path;
}

static char *cli_format_alloc(const char *format, ...) {
  va_list arguments;
  va_start(arguments, format);
  va_list measure_arguments;
  va_copy(measure_arguments, arguments);
  int length = vsnprintf(NULL, 0, format, measure_arguments);
  va_end(measure_arguments);
  if (length < 0) {
    va_end(arguments);
    errno = EIO;
    return NULL;
  }
  size_t capacity = (size_t)length + 1;
  char *result = malloc(capacity);
  if (!result) {
    va_end(arguments);
    errno = ENOMEM;
    return NULL;
  }
  int written = vsnprintf(result, capacity, format, arguments);
  va_end(arguments);
  if (written != length) {
    free(result);
    errno = EIO;
    return NULL;
  }
  return result;
}

static void host_self_path(char *buf, size_t size) {
  if (!buf || size == 0)
    return;
#if defined(_WIN32)
  DWORD n = GetModuleFileNameA(NULL, buf, (DWORD)size);
  if (n == 0 || n >= size)
    buf[0] = '\0';
#else
  ssize_t n = readlink("/proc/self/exe", buf, size - 1);
  if (n > 0) {
    buf[n] = '\0';
    static const char deleted[] = " (deleted)";
    if ((size_t)n >= sizeof(deleted) - 1 &&
        strcmp(buf + n - (sizeof(deleted) - 1), deleted) == 0)
      snprintf(buf, size, "/proc/%ld/exe", (long)getpid());
  } else {
    buf[0] = '\0';
  }
#endif
}

static void make_dir(const char *path, const CompilerFlags *flags) {
  if (host_mkdir(path) == 0)
    return;

  int saved_errno = errno;
  if (saved_errno == EEXIST) {
    struct stat status;
    if (lstat(path, &status) == 0 && S_ISDIR(status.st_mode) &&
        !S_ISLNK(status.st_mode))
      return;
  }
  errno = saved_errno;
  char message[768];
  snprintf(message, sizeof(message), "cannot create directory '%.600s': %s",
           path, strerror(errno));
  emit_cli_diagnostic(flags, MON_DIAG_CLI_DIRECTORY_CREATE_FAILED, message);
  exit(1);
}

static void write_file(const char *path, const char *content,
                       const CompilerFlags *flags) {
  FILE *f = fopen(path, "wx");
  if (!f) {
    char message[768];
    snprintf(message, sizeof(message), "cannot create '%s': %s", path,
             strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_CLI_FILE_CREATE_FAILED, message);
    exit(1);
  }
  bool failed = fputs(content, f) == EOF;
  int saved_errno = failed ? errno : 0;
  if (fclose(f) != 0 && !failed) {
    failed = true;
    saved_errno = errno;
  }
  if (failed) {
    if (!saved_errno)
      saved_errno = EIO;
    (void)remove(path);
    char message[768];
    snprintf(message, sizeof(message), "cannot finish writing '%s': %s", path,
             strerror(saved_errno));
    emit_cli_diagnostic(flags, MON_DIAG_CLI_FILE_CREATE_FAILED, message);
    exit(1);
  }
}

static const char *host_exe_suffix(void) {
#if defined(_WIN32) || defined(__CYGWIN__) || defined(__MSYS__)
  return ".exe";
#else
  return "";
#endif
}

static bool cli_create_temp_file(char *path, size_t capacity) {
#if defined(_WIN32)
  char directory[MAX_PATH + 1];
  DWORD length = GetTempPathA((DWORD)sizeof(directory), directory);
  if (length == 0 || length >= sizeof(directory)) {
    errno = ENAMETOOLONG;
    return false;
  }
  if (!GetTempFileNameA(directory, "mnd", 0, path)) {
    errno = EIO;
    return false;
  }
  if (strlen(path) >= capacity) {
    (void)DeleteFileA(path);
    errno = ENAMETOOLONG;
    return false;
  }
  return true;
#else
  const char *directory = getenv("TMPDIR");
  if (!directory || !directory[0])
    directory = "/tmp";
  size_t length = strlen(directory);
  bool has_separator = length > 0 && directory[length - 1] == '/';
  int written = snprintf(path, capacity, "%s%smonad-check-XXXXXX", directory,
                         has_separator ? "" : "/");
  if (written < 0 || (size_t)written >= capacity) {
    errno = ENAMETOOLONG;
    return false;
  }
  int descriptor = mkstemp(path);
  if (descriptor < 0)
    return false;
  if (close(descriptor) != 0) {
    int saved_errno = errno;
    (void)remove(path);
    errno = saved_errno;
    return false;
  }
  return true;
#endif
}

static char *git_config(const char *key) {
  char cmd[256];
  snprintf(cmd, sizeof(cmd), "git config --global %s 2>/dev/null", key);
  FILE *p = popen(cmd, "r");
  if (!p)
    return NULL;
  char buf[256] = {0};
  if (!fgets(buf, sizeof(buf), p)) {
    pclose(p);
    return NULL;
  }
  pclose(p);
  size_t len = strlen(buf);
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
    buf[--len] = '\0';
  return len > 0 ? strdup(buf) : NULL;
}

static char *current_year(void) {
  time_t t = time(NULL);
  struct tm *tm_info = localtime(&t);
  if (!tm_info)
    return NULL;
  char *buf = malloc(16);
  if (!buf)
    return NULL;
  int written = snprintf(buf, 16, "%d", tm_info->tm_year + 1900);
  if (written < 0 || written >= 16) {
    free(buf);
    return NULL;
  }
  return buf;
}

static char *read_file_str(const char *path) {
  if (!path)
    return NULL;
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return NULL;
  }
  long sz = ftell(f);
  if (sz < 0 || (uintmax_t)sz >= (uintmax_t)SIZE_MAX ||
      fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return NULL;
  }
  size_t length = (size_t)sz;
  char *buf = malloc(length + 1);
  if (!buf) {
    fclose(f);
    return NULL;
  }
  size_t n = fread(buf, 1, length, f);
  if (n != length || ferror(f)) {
    free(buf);
    fclose(f);
    return NULL;
  }
  buf[n] = '\0';
  if (fclose(f) != 0) {
    free(buf);
    return NULL;
  }
  return buf;
}

/// YAML parsing

static char *yaml_scalar(const char *content, const char *key) {
  char search[128];
  snprintf(search, sizeof(search), "%s:", key);
  const char *p = content;
  while (p && *p) {
    if (strncmp(p, search, strlen(search)) == 0) {
      p += strlen(search);
      while (*p == ' ' || *p == '\t')
        p++;
      if (*p == '\0' || *p == '\n')
        break;
      if (*p == '"') {
        p++;
        const char *end = strchr(p, '"');
        if (!end)
          return NULL;
        return cli_strndup(p, end - p);
      }
      const char *end = p;
      while (*end && *end != '\n' && *end != '\r')
        end++;
      while (end > p && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
      return cli_strndup(p, end - p);
    }
    p = strchr(p, '\n');
    if (p)
      p++;
  }
  return NULL;
}

static void yaml_list_free(char **items, size_t count) {
  if (!items)
    return;
  for (size_t index = 0; index < count; ++index)
    free(items[index]);
  free(items);
}

static char **yaml_list(const char *content, const char *key, int *count) {
  if (!count) {
    errno = EINVAL;
    return NULL;
  }
  *count = 0;
  if (!content || !key) {
    errno = EINVAL;
    return NULL;
  }
  char search[128];
  snprintf(search, sizeof(search), "%s:", key);
  const char *p = content;
  bool found_key = false;
  while (p && *p) {
    if (strncmp(p, search, strlen(search)) == 0) {
      found_key = true;
      break;
    }
    p = strchr(p, '\n');
    if (p)
      p++;
  }
  if (!found_key)
    return NULL;
  p = strchr(p, '\n');
  if (!p)
    return NULL;
  p++;

  size_t capacity = 8;
  char **items = calloc(capacity, sizeof(*items));
  if (!items) {
    errno = ENOMEM;
    return NULL;
  }
  while (*p) {
    const char *line = p;
    while (*line == ' ' || *line == '\t')
      line++;
    if (strncmp(line, "- ", 2) == 0) {
      line += 2;
      const char *end = line;
      while (*end && *end != '\n' && *end != '\r')
        end++;
      while (end > line && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
      if ((size_t)*count == capacity) {
        if (capacity > SIZE_MAX / 2 ||
            capacity * 2 > SIZE_MAX / sizeof(*items) || *count == INT_MAX) {
          yaml_list_free(items, (size_t)*count);
          *count = 0;
          errno = ENOMEM;
          return NULL;
        }
        size_t new_capacity = capacity * 2;
        char **grown = realloc(items, new_capacity * sizeof(*items));
        if (!grown) {
          yaml_list_free(items, (size_t)*count);
          *count = 0;
          errno = ENOMEM;
          return NULL;
        }
        items = grown;
        capacity = new_capacity;
      }
      char *item = cli_strndup(line, (size_t)(end - line));
      if (!item) {
        yaml_list_free(items, (size_t)*count);
        *count = 0;
        errno = ENOMEM;
        return NULL;
      }
      items[(*count)++] = item;
    } else if (*line != '\0' && *line != '\n' && *line != '\r') {
      break;
    }
    p = strchr(p, '\n');
    if (!p)
      break;
    p++;
  }
  if (*count == 0) {
    free(items);
    return NULL;
  }
  return items;
}

static char *yaml_exe_field(const char *content, const char *exe_name,
                            const char *field) {
  char needle[256];
  snprintf(needle, sizeof(needle), "  %s:", exe_name);
  const char *p = content;
  while (p && *p) {
    if (strncmp(p, needle, strlen(needle)) == 0)
      break;
    p = strchr(p, '\n');
    if (p)
      p++;
  }
  if (!p || !*p)
    return NULL;
  p = strchr(p, '\n');
  if (!p)
    return NULL;
  p++;

  char fn[128];
  snprintf(fn, sizeof(fn), "%s:", field);
  while (*p) {
    const char *line = p;
    if (*line != ' ' && *line != '\t')
      break;
    while (*line == ' ' || *line == '\t')
      line++;
    if (strncmp(line, fn, strlen(fn)) == 0) {
      const char *val = line + strlen(fn);
      while (*val == ' ' || *val == '\t')
        val++;
      const char *end = val;
      while (*end && *end != '\n' && *end != '\r')
        end++;
      while (end > val && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
      return cli_strndup(val, end - val);
    }
    p = strchr(p, '\n');
    if (!p)
      break;
    p++;
  }
  return NULL;
}

static char *yaml_first_exe(const char *content) {
  const char *p = content;
  while (p && *p) {
    if (strncmp(p, "executables:", 12) == 0)
      break;
    p = strchr(p, '\n');
    if (p)
      p++;
  }
  if (!p || !*p)
    return NULL;
  p = strchr(p, '\n');
  if (!p)
    return NULL;
  p++;
  const char *line = p;
  while (*line == ' ' || *line == '\t')
    line++;
  const char *end = line;
  while (*end && *end != ':' && *end != '\n')
    end++;
  if (*end != ':')
    return NULL;
  return cli_strndup(line, end - line);
}

/// Usage
//
// Levenshtein distance for "did you mean?" suggestions.
// Works on short strings (subcommand names) so a stack matrix is fine.
//
static int levenshtein(const char *a, const char *b) {
  int la = (int)strlen(a), lb = (int)strlen(b);
  /* cap to avoid VLA abuse on garbage input */
  if (la > 32)
    la = 32;
  if (lb > 32)
    lb = 32;
  int d[33][33];
  for (int i = 0; i <= la; i++)
    d[i][0] = i;
  for (int j = 0; j <= lb; j++)
    d[0][j] = j;
  for (int i = 1; i <= la; i++)
    for (int j = 1; j <= lb; j++) {
      int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
      int del = d[i - 1][j] + 1;
      int ins = d[i][j - 1] + 1;
      int sub = d[i - 1][j - 1] + cost;
      d[i][j] = del < ins ? (del < sub ? del : sub) : (ins < sub ? ins : sub);
    }
  return d[la][lb];
}

static const char *SUBCOMMANDS[] = {
    "new",   "build",       "run",    "clean",   "install", "test",
    "batch", "check",       "lint",   "trace",   "debug",   "lsp",
    "eval",  "repl",        "tui",    "connect", "header",  "jit",
    "spirv", "emit-x86-64", "format", "help",    NULL};

static bool parse_optimization_flag(const char *arg, int *level) {
  if (strcmp(arg, "-O") == 0 || strcmp(arg, "optimize") == 0 ||
      strcmp(arg, "--optimize") == 0) {
    *level = 1;
    return true;
  }
  if (arg[0] == '-' && arg[1] == 'O' && arg[2] >= '0' && arg[2] <= '2' &&
      arg[3] == '\0') {
    *level = arg[2] - '0';
    return true;
  }
  if (strncmp(arg, "optimize=", 9) == 0 && arg[9] >= '0' && arg[9] <= '2' &&
      arg[10] == '\0') {
    *level = arg[9] - '0';
    return true;
  }
  if (strncmp(arg, "--optimize=", 11) == 0 && arg[11] >= '0' &&
      arg[11] <= '2' && arg[12] == '\0') {
    *level = arg[11] - '0';
    return true;
  }
  return false;
}

static void trace_set_all(CompilerFlags *flags, bool enabled) {
  flags->trace_ast = enabled;
  flags->trace_semantic = enabled;
  flags->trace_dep = enabled;
  flags->trace_qtt = enabled ? 3 : 0;
  flags->trace_codegen = enabled;
}

static bool trace_apply_item(const char *item, CompilerFlags *flags) {
  if (strcmp(item, "all") == 0) {
    trace_set_all(flags, true);
    return true;
  }
  if (strcmp(item, "none") == 0 || strcmp(item, "off") == 0) {
    trace_set_all(flags, false);
    return true;
  }
  if (strcmp(item, "ast") == 0 || strcmp(item, "reader") == 0) {
    flags->trace_ast = true;
    return true;
  }
  if (strcmp(item, "semantic") == 0 || strcmp(item, "opt") == 0) {
    flags->trace_semantic = true;
    return true;
  }
  if (strcmp(item, "dep") == 0 || strcmp(item, "type") == 0) {
    flags->trace_dep = true;
    return true;
  }
  if (strcmp(item, "qtt") == 0 || strcmp(item, "usage") == 0 ||
      strcmp(item, "resource") == 0) {
    if (flags->trace_qtt < 1)
      flags->trace_qtt = 1;
    return true;
  }
  if (strcmp(item, "qtt-proof") == 0 || strcmp(item, "qtt-detailed") == 0) {
    if (flags->trace_qtt < 2)
      flags->trace_qtt = 2;
    return true;
  }
  if (strcmp(item, "qtt-all") == 0) {
    flags->trace_qtt = 3;
    return true;
  }
  if (strcmp(item, "codegen") == 0 || strcmp(item, "ir") == 0) {
    flags->trace_codegen = true;
    return true;
  }
  return false;
}

static bool parse_trace_value(const char *value, CompilerFlags *flags) {
  const char *cursor = value;
  char item[32];
  while (*cursor) {
    size_t length = 0;
    while (cursor[length] && cursor[length] != ',')
      length++;
    size_t copy_length = length < sizeof(item) - 1 ? length : sizeof(item) - 1;
    memcpy(item, cursor, copy_length);
    item[copy_length] = '\0';

    if (length >= sizeof(item) || !trace_apply_item(item, flags)) {
      char message[256];
      snprintf(message, sizeof(message), "unknown trace pass `%s`", item);
      emit_cli_diagnostic(flags, MON_DIAG_UNKNOWN_TRACE_PASS, message);
      exit(1);
    }

    cursor += length;
    if (*cursor == ',')
      cursor++;
  }
  return true;
}

static bool parse_trace_flag(const char *arg, CompilerFlags *flags) {
  if (strcmp(arg, "-v") == 0 || strcmp(arg, "--verbose") == 0 ||
      strcmp(arg, "verbose") == 0) {
    flags->verbose_level++;
    return true;
  }
  if (strcmp(arg, "-vv") == 0 || strcmp(arg, "--very-verbose") == 0) {
    flags->verbose_level += 2;
    return true;
  }
  if (strncmp(arg, "--verbose=", 10) == 0 && arg[10] >= '0' && arg[10] <= '9' &&
      arg[11] == '\0') {
    flags->verbose_level = arg[10] - '0';
    return true;
  }
  if (strcmp(arg, "-q") == 0 || strcmp(arg, "--quiet") == 0 ||
      strcmp(arg, "quiet") == 0) {
    flags->verbose_level = 0;
    trace_set_all(flags, false);
    return true;
  }
  if (strcmp(arg, "--trace-all") == 0 || strcmp(arg, "trace-all") == 0) {
    trace_set_all(flags, true);
    return true;
  }
  if (strcmp(arg, "--trace-off") == 0 || strcmp(arg, "--no-trace") == 0 ||
      strcmp(arg, "trace-off") == 0 || strcmp(arg, "trace-none") == 0) {
    trace_set_all(flags, false);
    return true;
  }
  if (strcmp(arg, "--trace-ast") == 0 || strcmp(arg, "--trace-reader") == 0) {
    flags->trace_ast = true;
    return true;
  }
  if (strcmp(arg, "--trace-semantic") == 0 || strcmp(arg, "--trace-opt") == 0) {
    flags->trace_semantic = true;
    return true;
  }
  if (strcmp(arg, "--trace-dep") == 0 || strcmp(arg, "--trace-type") == 0) {
    flags->trace_dep = true;
    return true;
  }
  if (strcmp(arg, "--trace-qtt") == 0 || strcmp(arg, "--trace-usage") == 0) {
    if (flags->trace_qtt < 1)
      flags->trace_qtt = 1;
    return true;
  }
  if (strcmp(arg, "--trace-codegen") == 0 || strcmp(arg, "--trace-ir") == 0) {
    flags->trace_codegen = true;
    return true;
  }
  if (strncmp(arg, "--trace=", 8) != 0)
    return false;
  return parse_trace_value(arg + 8, flags);
}

static bool parse_bytecode_flag(const char *arg, CompilerFlags *flags) {
  if (!strcmp(arg, "--emit-bytecode") || !strcmp(arg, "emit-bytecode") ||
      !strcmp(arg, "--bytecode") || !strcmp(arg, "bytecode")) {
    flags->emit_bytecode = true;
    return true;
  }
  if (!strcmp(arg, "--bytecode-verify") || !strcmp(arg, "bytecode-verify")) {
    flags->bytecode_verify = true;
    return true;
  }
  if (!strcmp(arg, "--bytecode-disassemble") ||
      !strcmp(arg, "bytecode-disassemble") || !strcmp(arg, "--bytecode-dump") ||
      !strcmp(arg, "bytecode-dump")) {
    flags->bytecode_disassemble = true;
    return true;
  }
  if (!strcmp(arg, "--bytecode-decompile") ||
      !strcmp(arg, "bytecode-decompile")) {
    flags->bytecode_decompile = true;
    return true;
  }
  if (!strcmp(arg, "--bytecode-sections") ||
      !strcmp(arg, "bytecode-sections")) {
    flags->bytecode_dump_sections = true;
    return true;
  }
  if (!strcmp(arg, "--bytecode-trace") || !strcmp(arg, "bytecode-trace")) {
    flags->bytecode_trace = true;
    return true;
  }
  if (!strcmp(arg, "--bytecode-baseline-jit") ||
      !strcmp(arg, "bytecode-baseline-jit")) {
    flags->bytecode_baseline_jit = true;
    return true;
  }
  if (!strcmp(arg, "-jit") || !strcmp(arg, "jit") || !strcmp(arg, "--jit")) {
    flags->jit = true;
    flags->emit_bytecode = true;
    flags->bytecode_baseline_jit = true;
    return true;
  }
  return false;
}

static bool parse_positive_int(const char *value, int *out) {
  if (!value || !*value)
    return false;
  errno = 0;
  char *end = NULL;
  long parsed = strtol(value, &end, 10);
  if (errno == ERANGE || end == value || *end != '\0' || parsed <= 0 ||
      parsed > 1000000)
    return false;
  *out = (int)parsed;
  return true;
}

static bool parse_positive_pid(const char *value, uint64_t *out) {
  if (!value || !*value)
    return false;
  for (const unsigned char *cursor = (const unsigned char *)value; *cursor;
       cursor++)
    if (*cursor < '0' || *cursor > '9')
      return false;

  errno = 0;
  char *end = NULL;
  unsigned long long parsed = strtoull(value, &end, 10);
  if (errno || end == value || *end || parsed == 0 ||
      parsed > (unsigned long long)UINT64_MAX)
    return false;
  *out = (uint64_t)parsed;
  return true;
}

static void parse_debug_positive_integer(int argc, char **argv, int *index,
                                         CompilerFlags *flags,
                                         const char *option, int *value) {
  if (*index + 1 >= argc) {
    char message[256];
    snprintf(message, sizeof(message), "%s requires a positive integer",
             option);
    emit_cli_diagnostic(flags, MON_DIAG_MISSING_OPTION_ARGUMENT, message);
    exit(1);
  }
  if (!parse_positive_int(argv[*index + 1], value)) {
    char message[256];
    snprintf(message, sizeof(message), "%s requires a positive integer",
             option);
    emit_cli_diagnostic(flags, MON_DIAG_INVALID_OPTION_VALUE, message);
    exit(1);
  }
  (*index)++;
}

static bool parse_debug_flag(int argc, char **argv, int *index,
                             CompilerFlags *flags) {
  const char *arg = argv[*index];

  if (!strcmp(arg, "--debug-no-mouse")) {
    flags->debug_no_mouse = true;
    return true;
  }
  if (!strcmp(arg, "--debug-truecolor")) {
    flags->debug_truecolor = true;
    return true;
  }
  if (!strcmp(arg, "--debug-fps")) {
    parse_debug_positive_integer(argc, argv, index, flags, arg,
                                 &flags->debug_target_fps);
    return true;
  }
  if (!strcmp(arg, "--debug-blink-ms")) {
    parse_debug_positive_integer(argc, argv, index, flags, arg,
                                 &flags->debug_blink_ms);
    return true;
  }
  if (!strcmp(arg, "--debug-blinks")) {
    parse_debug_positive_integer(argc, argv, index, flags, arg,
                                 &flags->debug_blink_count);
    return true;
  }
  return false;
}

static bool parse_common_flag(int argc, char **argv, int *index,
                              CompilerFlags *flags) {
  const char *arg = argv[*index];
  MonDiagnosticId invalid_diagnostic;
  MonDiagnosticOptionResult diagnostic_option = mon_diag_policy_parse_option(
      &flags->diagnostic_policy, arg, &invalid_diagnostic);
  if (diagnostic_option == MON_DIAG_OPTION_INVALID) {
    char message[256];
    snprintf(message, sizeof(message), "unrecognized option `%s`", arg);
    mon_diag_emit(stderr, &flags->diagnostic_policy, invalid_diagnostic, NULL,
                  0, 0, 0, 0, message);
    exit(1);
  }
  if (diagnostic_option == MON_DIAG_OPTION_APPLIED)
    return true;

  if (!strcmp(arg, "--emit-ir") || !strcmp(arg, "emit-ir") ||
      !strcmp(arg, "--emit-llvm") || !strcmp(arg, "emit-llvm"))
    flags->emit_ir = true;
  else if (!strcmp(arg, "--emit-bc") || !strcmp(arg, "emit-bc") ||
           !strcmp(arg, "--bitcode") || !strcmp(arg, "bitcode"))
    flags->emit_bc = true;
  else if (!strcmp(arg, "--emit-asm") || !strcmp(arg, "emit-asm") ||
           !strcmp(arg, "-S") || !strcmp(arg, "asm"))
    flags->emit_asm = true;
  else if (!strcmp(arg, "--emit-obj") || !strcmp(arg, "emit-obj") ||
           !strcmp(arg, "-c") || !strcmp(arg, "obj"))
    flags->emit_obj = true;
  else if (!strcmp(arg, "--emit-json") || !strcmp(arg, "emit-json"))
    flags->emit_json = true;
  else if (!strcmp(arg, "--emit-typst") || !strcmp(arg, "emit-typst"))
    flags->emit_typst = true;
  else if (!strcmp(arg, "--allow-implicit-effects") ||
           !strcmp(arg, "allow-implicit-effects"))
    flags->allow_implicit_effects = true;
  else if (!strcmp(arg, "--timings") || !strcmp(arg, "timings"))
    flags->timings = true;
  else if (parse_bytecode_flag(arg, flags)) {
  } else if (parse_debug_flag(argc, argv, index, flags)) {
  } else if (!strcmp(arg, "--test") || !strcmp(arg, "test"))
    flags->test_mode = true;
  else if (!strcmp(arg, "-i") || !strcmp(arg, "repl") ||
           !strcmp(arg, "--repl") || !strcmp(arg, "--interactive") ||
           !strcmp(arg, "interactive"))
    flags->start_repl = true;
  else if (!strcmp(arg, "Wall") || !strcmp(arg, "warnings"))
    (void)mon_diag_policy_parse_option(&flags->diagnostic_policy, "-Wall",
                                       NULL);
  else if (!strcmp(arg, "Wextra") || !strcmp(arg, "extra-warnings"))
    (void)mon_diag_policy_parse_option(&flags->diagnostic_policy, "-Wextra",
                                       NULL);
  else if (parse_optimization_flag(arg, &flags->optimization_level)) {
  } else if (parse_trace_flag(arg, flags)) {
  } else if (!strcmp(arg, "trace")) {
    if (*index + 1 >= argc) {
      emit_cli_diagnostic(flags, MON_DIAG_MISSING_OPTION_ARGUMENT,
                          "trace requires an argument");
      exit(1);
    }
    parse_trace_value(argv[++(*index)], flags);
  } else if (!strcmp(arg, "-o") || !strcmp(arg, "--output") ||
             !strcmp(arg, "output")) {
    if (*index + 1 >= argc) {
      char message[256];
      snprintf(message, sizeof(message), "%s requires an argument", arg);
      emit_cli_diagnostic(flags, MON_DIAG_MISSING_OPTION_ARGUMENT, message);
      exit(1);
    }
    flags->output_name = argv[++(*index)];
  } else {
    return false;
  }
  return true;
}

static void parse_common_option_tail(int argc, char **argv, int first,
                                     const char *program_name,
                                     CompilerFlags *flags) {
  for (int index = first; index < argc; index++) {
    if (parse_common_flag(argc, argv, &index, flags))
      continue;
    emit_unknown_cli_argument(flags, argv[index]);
    if (cli_diagnostics_are_human(flags))
      print_usage(program_name);
    exit(1);
  }
}

static bool is_dispatch_word(const char *arg) {
  if (!arg)
    return false;
  if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0 ||
      strcmp(arg, "-d") == 0 || strcmp(arg, "--debug") == 0 ||
      strcmp(arg, "-jit") == 0 || strcmp(arg, "--jit") == 0 ||
      strcmp(arg, "-i") == 0 || strcmp(arg, "-e") == 0 ||
      strcmp(arg, "--eval") == 0 || strcmp(arg, "--test") == 0 ||
      strcmp(arg, "--test-run") == 0)
    return true;
  for (int i = 0; SUBCOMMANDS[i]; i++)
    if (strcmp(arg, SUBCOMMANDS[i]) == 0)
      return true;
  return false;
}

static bool is_repl_dispatch_word(const char *arg) {
  return arg && (strcmp(arg, "-i") == 0 || strcmp(arg, "repl") == 0 ||
                 strcmp(arg, "tui") == 0);
}

static bool is_test_suite_word(const char *arg) {
  return arg && (strcmp(arg, "list") == 0 || strcmp(arg, "runner") == 0 ||
                 strcmp(arg, "core") == 0 || strcmp(arg, "laws") == 0 ||
                 strcmp(arg, "how-to") == 0 || strcmp(arg, "windows") == 0 ||
                 strcmp(arg, "cmake") == 0 || strcmp(arg, "readme") == 0 ||
                 strcmp(arg, "bytecode") == 0 || strcmp(arg, "all") == 0);
}

static bool is_help_word(const char *arg) {
  return arg && (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0 ||
                 strcmp(arg, "help") == 0);
}

static void print_test_help(void) {
  printf("Usage: monad test [list|runner|core|laws|windows|how-to|file.mon] "
         "[options]\n\n");
  printf("Run repository test suites or compile and run tests in one .mon "
         "file.\n\n");
  printf("Available test suites:\n");
  printf("  list      Show this suite menu\n");
  printf("  runner    Python harness contracts, portability checks, examples, "
         "and bytecode tests\n");
  printf("  core      Core and prelude module tests\n");
  printf("  laws      Execute every structured core law family\n");
  printf("  how-to    README-listed how_to example smokes\n");
  printf("  windows   MSYS2/Windows portability contracts\n");
  printf("  cmake     CMake and CI contract tests\n");
  printf("  readme    Human-facing README product contract\n");
  printf("  bytecode  Bytecode VM, verifier, serialization, and visual "
         "diagnostics\n");
  printf("  all       Runner plus core suites\n\n");
  printf("Examples:\n");
  printf("  monad test list\n");
  printf("  monad test runner\n");
  printf("  monad test laws\n");
  printf("  monad test core/prelude/Data/Enum.mon\n");
}

static bool is_common_option_word(const char *arg) {
  if (!arg)
    return false;
  return arg[0] == '-' || strcmp(arg, "verbose") == 0 ||
         strcmp(arg, "quiet") == 0 || strcmp(arg, "trace") == 0 ||
         strcmp(arg, "trace-all") == 0 || strcmp(arg, "trace-off") == 0 ||
         strcmp(arg, "trace-none") == 0 || strcmp(arg, "optimize") == 0 ||
         strncmp(arg, "optimize=", 9) == 0 || strcmp(arg, "output") == 0 ||
         strcmp(arg, "emit-ir") == 0 || strcmp(arg, "emit-llvm") == 0 ||
         strcmp(arg, "emit-bc") == 0 || strcmp(arg, "bitcode") == 0 ||
         strcmp(arg, "emit-asm") == 0 || strcmp(arg, "asm") == 0 ||
         strcmp(arg, "emit-obj") == 0 || strcmp(arg, "obj") == 0 ||
         strcmp(arg, "emit-json") == 0 || strcmp(arg, "emit-typst") == 0 ||
         strcmp(arg, "allow-implicit-effects") == 0 ||
         strcmp(arg, "emit-bytecode") == 0 || strcmp(arg, "bytecode") == 0 ||
         strcmp(arg, "bytecode-verify") == 0 ||
         strcmp(arg, "bytecode-disassemble") == 0 ||
         strcmp(arg, "bytecode-dump") == 0 ||
         strcmp(arg, "bytecode-decompile") == 0 ||
         strcmp(arg, "bytecode-sections") == 0 ||
         strcmp(arg, "bytecode-trace") == 0 ||
         strcmp(arg, "bytecode-baseline-jit") == 0 ||
         strcmp(arg, "Wall") == 0 || strcmp(arg, "warnings") == 0 ||
         strcmp(arg, "Wextra") == 0 || strcmp(arg, "extra-warnings") == 0 ||
         strcmp(arg, "timings") == 0;
}

static const char *suggest_subcommand(const char *unknown) {
  const char *best = NULL;
  int best_d = 4; /* only suggest if distance <= 3 */
  for (int i = 0; SUBCOMMANDS[i]; i++) {
    int d = levenshtein(unknown, SUBCOMMANDS[i]);
    if (d < best_d) {
      best_d = d;
      best = SUBCOMMANDS[i];
    }
  }
  return best;
}

static CompilerFlags parse_repl_command(int argc, char **argv,
                                        CompilerFlags flags) {
  bool tui_mode = strcmp(argv[1], "tui") == 0;
  flags.mode = tui_mode ? CMD_TUI : CMD_REPL;
  flags.start_repl = true;
  if (tui_mode) {
    if (argc != 2) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad tui");
      exit(1);
    }
    return flags;
  }
  if (argc <= 2)
    return flags;
  if (argc == 3 && strcmp(argv[2], "--readline") == 0) {
    flags.repl_readline = true;
    return flags;
  }
  if (argc != 4 || strcmp(argv[2], "--attach") != 0) {
    emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                        "usage: monad repl [--readline | --attach PID]");
    exit(1);
  }
  uint64_t pid = 0;
  if (!parse_positive_pid(argv[3], &pid)) {
    emit_cli_diagnostic(&flags, MON_DIAG_INVALID_PROCESS_ID,
                        "--attach requires a positive PID");
    exit(1);
  }
  flags.attach_pid = pid;
  return flags;
}

CompilerFlags parse_flags(int argc, char **argv) {
  CompilerFlags flags = {0};
  const char *program_name = argc > 0 && argv[0] ? argv[0] : "monad";
  flags.mode = CMD_COMPILE;
  mon_diag_policy_init(&flags.diagnostic_policy);
  config_apply_default_flags(&flags);
  if (flags.diagnostic_failed)
    exit(1);

  if (argc < 2) {
    flags.mode = CMD_REPL;
    flags.start_repl = true;
    return flags;
  }

  /* Accept common options before the subcommand, e.g.
   *   monad verbose test file.mon
   *   monad -v test file.mon
   * The rest of the parser is intentionally subcommand-first, so normalize
   * leading option words/flags by applying them, then dispatching from the
   * first real command or input path. */
  int first = 1;
  while (first < argc && !is_dispatch_word(argv[first])) {
    int before = first;
    if (!parse_common_flag(argc, argv, &first, &flags))
      break;
    first++;
    if (first <= before)
      break;
  }
  if (first >= argc) {
    flags.mode = CMD_REPL;
    flags.start_repl = true;
    return flags;
  }
  if (first > 1) {
    argv += first - 1;
    argc -= first - 1;
  }

  /* Help is a suffix in the command grammar: `monad <command> help`.
   * Keep the prefix spelling as a compatibility convenience. */
  if (argc >= 3 && is_help_word(argv[argc - 1])) {
    print_subcommand_menu(argv[1]);
    exit(0);
  }

  if (strcmp(argv[1], "trace") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad trace <pass> [file.mon] [options]");
      exit(1);
    }
    parse_trace_value(argv[2], &flags);
    if (argc == 3) {
      flags.mode = CMD_REPL;
      flags.start_repl = true;
      return flags;
    }
    flags.input_file = argv[3];
    parse_common_option_tail(argc, argv, 4, program_name, &flags);
    return flags;
  }

  // Help
  if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
    print_usage(program_name);
    exit(0);
  }
  if (strcmp(argv[1], "help") == 0) {
    if (argc >= 3)
      print_subcommand_menu(argv[2]);
    else
      print_usage(program_name);
    exit(0);
  }
  if (strcmp(argv[1], "menu") == 0 || strcmp(argv[1], "flags") == 0) {
    char message[256];
    snprintf(message, sizeof(message), "unknown command `%s`", argv[1]);
    emit_cli_diagnostic(&flags, MON_DIAG_UNKNOWN_COMMAND, message);
    exit(2);
  }

  if (strcmp(argv[1], "-d") == 0 || strcmp(argv[1], "--debug") == 0 ||
      strcmp(argv[1], "debug") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad debug <file.mon> [options]");
      exit(1);
    }
    flags.mode = CMD_DEBUG;
    flags.input_file = argv[2];
    parse_common_option_tail(argc, argv, 3, program_name, &flags);
    return flags;
  }

  if (strcmp(argv[1], "-jit") == 0 || strcmp(argv[1], "--jit") == 0 ||
      strcmp(argv[1], "jit") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad jit <file.mon> [options]");
      exit(1);
    }
    flags.jit = true;
    flags.emit_bytecode = true;
    flags.bytecode_baseline_jit = true;
    flags.input_file = argv[2];
    parse_common_option_tail(argc, argv, 3, program_name, &flags);
    return flags;
  }

  // Subcommands
  if (strcmp(argv[1], "new") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad new <name>");
      exit(1);
    }
    flags.mode = CMD_NEW;
    flags.package_name = argv[2];
    return flags;
  }
  if (strcmp(argv[1], "spirv") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(
          &flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
          "usage: monad spirv <shader> [-o <module.mon>] [--name <binding>]");
      exit(1);
    }
    flags.mode = CMD_SPIRV;
    flags.input_file = argv[2];
    for (int i = 3; i < argc; i++) {
      if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output") == 0) &&
          i + 1 < argc) {
        flags.output_name = argv[++i];
      } else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
        flags.spirv_name = argv[++i];
      } else {
        emit_unknown_cli_argument(&flags, argv[i]);
        exit(1);
      }
    }
    return flags;
  }
  if (strcmp(argv[1], "emit-x86-64") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(
          &flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
          "usage: monad emit-x86-64 <input.mdir> [-o <output.s>]");
      exit(1);
    }
    flags.mode = CMD_EMIT_X86_64;
    flags.input_file = argv[2];
    for (int i = 3; i < argc; i++) {
      if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output") == 0) &&
          i + 1 < argc) {
        flags.output_name = argv[++i];
      } else {
        emit_unknown_cli_argument(&flags, argv[i]);
        exit(1);
      }
    }
    return flags;
  }
  if (strcmp(argv[1], "run") == 0 || strcmp(argv[1], "build") == 0) {
    flags.mode = strcmp(argv[1], "run") == 0 ? CMD_RUN : CMD_BUILD;
    for (int i = 2; i < argc; i++) {
      if (parse_common_flag(argc, argv, &i, &flags)) {
        continue;
      } else if (strcmp(argv[1], "run") == 0 && !flags.input_file) {
        flags.input_file = argv[i];
        flags.run_after_compile = true;
      } else {
        emit_unknown_cli_argument(&flags, argv[i]);
        if (cli_diagnostics_are_human(&flags))
          print_usage(program_name);
        exit(1);
      }
    }
    if (flags.run_after_compile)
      flags.mode = CMD_COMPILE;
    return flags;
  }
  if (strcmp(argv[1], "clean") == 0) {
    flags.mode = CMD_CLEAN;
    return flags;
  }
  if (strcmp(argv[1], "install") == 0) {
    flags.mode = CMD_INSTALL;
    return flags;
  }
  if (strcmp(argv[1], "check") == 0) {
    flags.mode = CMD_CHECK;
    if (argc >= 3)
      flags.input_file = argv[2];
    parse_common_option_tail(argc, argv, 3, program_name, &flags);
    return flags;
  }
  if (strcmp(argv[1], "lint") == 0) {
    flags.mode = CMD_LINT;
    for (int i = 2; i < argc; i++) {
      if (strcmp(argv[i], "--json") == 0)
        flags.lint_json = true;
      else if (strcmp(argv[i], "--fix") == 0)
        flags.lint_fix = true;
      else if (!flags.input_file)
        flags.input_file = argv[i];
      else {
        emit_unexpected_cli_argument(&flags, argv[i]);
        exit(1);
      }
    }
    return flags;
  }
  if (strcmp(argv[1], "format") == 0) {
    flags.mode = CMD_FORMAT;
    for (int i = 2; i < argc; i++) {
      if (strcmp(argv[i], "--control-flow=glyph") == 0)
        flags.format_ascii = false;
      else if (strcmp(argv[i], "--control-flow=ascii") == 0)
        flags.format_ascii = true;
      else if (strcmp(argv[i], "--docstrings=glyph") == 0)
        flags.format_doc_glyph = true;
      else if (strcmp(argv[i], "--docstrings=inline") == 0)
        flags.format_doc_glyph = false;
      else if (strcmp(argv[i], "--write") == 0)
        flags.format_write = true;
      else if (strcmp(argv[i], "--check") == 0)
        flags.format_check = true;
      else if (!flags.input_file)
        flags.input_file = argv[i];
      else {
        emit_unexpected_cli_argument(&flags, argv[i]);
        exit(2);
      }
    }
    return flags;
  }
  if (is_repl_dispatch_word(argv[1]))
    return parse_repl_command(argc, argv, flags);
  if (strcmp(argv[1], "connect") == 0) {
    if (argc != 3 || !argv[2][0]) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad connect <PID|ProcessName>");
      exit(1);
    }
    flags.mode = CMD_CONNECT;
    flags.connect_target = argv[2];
    return flags;
  }
  if (strcmp(argv[1], "header") == 0) {
    if (argc != 3 || !argv[2][0]) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad header <file.mon|directory>");
      exit(1);
    }
    flags.mode = CMD_HEADER;
    flags.input_file = argv[2];
    return flags;
  }
  if (strcmp(argv[1], "lsp") == 0) {
    flags.mode = CMD_LSP;
    return flags;
  }
  if (strcmp(argv[1], "-e") == 0 || strcmp(argv[1], "--eval") == 0 ||
      strcmp(argv[1], "eval") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad eval <code>");
      exit(1);
    }
    flags.mode = CMD_EVAL;
    flags.eval_code = argv[2];
    return flags;
  }

  // monad test <suite>     ->  run unified repository test suite
  // monad test <file.mon>  ->  compile with tests, run _test binary, delete it
  if (strcmp(argv[1], "test") == 0) {
    flags.mode = CMD_TEST;
    flags.test_mode = true;
    flags.test_run = true;
    if (argc >= 3 && is_help_word(argv[2])) {
      flags.test_suite = "help";
      return flags;
    }
    int option_start = 2;
    if (argc >= 3 && !is_common_option_word(argv[2])) {
      if (is_test_suite_word(argv[2]))
        flags.test_suite = argv[2];
      else
        flags.input_file = argv[2];
      option_start = 3;
    }
    parse_common_option_tail(argc, argv, option_start, program_name, &flags);
    return flags;
  }

  /* monad batch [options] -> compile tab-delimited jobs from stdin. */
  if (strcmp(argv[1], "batch") == 0) {
    flags.mode = CMD_BATCH;
    parse_common_option_tail(argc, argv, 2, program_name, &flags);
    return flags;
  }

  // monad --test <file.mon>  ->  compile with tests embedded, keep binary
  if (strcmp(argv[1], "--test") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad --test <file.mon>");
      exit(1);
    }
    flags.test_mode = true;
    flags.input_file = argv[2];
    parse_common_option_tail(argc, argv, 3, program_name, &flags);
    return flags;
  }

  // Internal flag used by cmd_test — compile with tests + _test suffix
  if (strcmp(argv[1], "--test-run") == 0) {
    if (argc < 3) {
      emit_cli_diagnostic(&flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                          "usage: monad --test-run <file.mon>");
      exit(1);
    }
    flags.test_mode = true;
    flags.test_run = true;
    flags.input_file = argv[2];
    parse_common_option_tail(argc, argv, 3, program_name, &flags);
    return flags;
  }

  /* If the first argument looks like a subcommand (no dot, no slash, no dash)
     but wasn't recognised, offer a Levenshtein suggestion before falling
     through to treat it as a filename.                                       */
  {
    const char *a1 = argv[1];
    bool looks_like_subcmd =
        (a1[0] != '-' && a1[0] != '.' && !strchr(a1, '/') && !strchr(a1, '.'));
    if (looks_like_subcmd) {
      bool known = false;
      for (int k = 0; SUBCOMMANDS[k]; k++)
        if (strcmp(a1, SUBCOMMANDS[k]) == 0) {
          known = true;
          break;
        }
      if (!known) {
        char message[256];
        const char *suggestion = suggest_subcommand(a1);
        if (suggestion)
          snprintf(message, sizeof(message),
                   "unknown command `%s`; did you mean `%s`?", a1, suggestion);
        else
          snprintf(message, sizeof(message), "unknown command `%s`", a1);
        emit_cli_diagnostic(&flags, MON_DIAG_UNKNOWN_COMMAND, message);
        if (cli_diagnostics_are_human(&flags)) {
          fprintf(stderr, "\n");
          print_usage(program_name);
        }
        exit(1);
      }
    }
  }

  /* monad <file.mon> [flags...]  ->  normal compile */
  flags.input_file = argv[1];
  parse_common_option_tail(argc, argv, 2, program_name, &flags);
  return flags;
}

char *get_base_executable_name(const char *path) {
  if (!path || !path[0])
    return NULL;
  char *copy = strdup(path);
  if (!copy)
    return NULL;
  char *base = basename(copy);
  if (!base) {
    free(copy);
    return NULL;
  }
  char *dot = strrchr(base, '.');
  if (dot)
    *dot = '\0';
  char *result = strdup(base);
  free(copy);
  return result;
}

/* Keep implicit build products beside the source that produced them.  The
 * linker state is derived from this path too, so commands run from a project
 * root cannot leak basename-only artifacts into that root. */
char *get_default_executable_path(const char *path) {
  if (!path || !*path)
    return NULL;

  char *base = get_base_executable_name(path);
  if (!base)
    return NULL;

  const char *slash = strrchr(path, '/');
  const char *backslash = strrchr(path, '\\');
  if (!slash || (backslash && backslash > slash))
    slash = backslash;
  if (!slash)
    return base;

  size_t directory_length = (size_t)(slash - path);
  size_t base_length = strlen(base);
  if (base_length > SIZE_MAX - 2 ||
      directory_length > SIZE_MAX - base_length - 2) {
    free(base);
    return NULL;
  }
  size_t total = directory_length + base_length + 2;
  char *result = malloc(total);
  if (!result) {
    free(base);
    return NULL;
  }
  memcpy(result, path, directory_length);
  result[directory_length] = *slash;
  strcpy(result + directory_length + 1, base);
  free(base);
  return result;
}

static bool cli_package_name_safe(const char *name) {
  if (!name || !name[0])
    return false;
  for (const unsigned char *cursor = (const unsigned char *)name; *cursor;
       ++cursor) {
    if (*cursor < 0x20 || *cursor == 0x7f || *cursor == '"' ||
        *cursor == '\\' || *cursor == ':' || *cursor == '#')
      return false;
  }
  return true;
}

void cmd_new(const char *package_name, const CompilerFlags *flags) {
  if (!cli_package_name_safe(package_name)) {
    emit_cli_diagnostic(flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                        "project name is empty or contains unsafe characters");
    exit(1);
  }

  struct stat existing;
  if (lstat(package_name, &existing) == 0) {
    char message[768];
    snprintf(message, sizeof(message), "project path '%.700s' already exists",
             package_name);
    emit_cli_diagnostic(flags, MON_DIAG_CLI_DIRECTORY_CREATE_FAILED, message);
    exit(1);
  }
  if (errno != ENOENT) {
    char message[768];
    snprintf(message, sizeof(message),
             "cannot inspect project path '%.600s': %s", package_name,
             strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_CLI_DIRECTORY_CREATE_FAILED, message);
    exit(1);
  }

  char *author = git_config("user.name");
  if (!author) {
    char *u = getenv("USER");
    author = u ? strdup(u) : strdup("unknown");
  }
  char *email = git_config("user.email");
  if (!email)
    email = strdup("");
  char *year = current_year();
  if (!author || !email || !year)
    emit_cli_out_of_memory(flags, "preparing project metadata");

  char *src_path = cli_join_path(package_name, "src");
  if (!src_path)
    emit_cli_path_failure(flags, "project source");
  char *manifest_path = cli_join_path(package_name, "package.yaml");
  if (!manifest_path)
    emit_cli_path_failure(flags, "project manifest");
  char *main_path = cli_join_path(src_path, "Main.mon");
  if (!main_path)
    emit_cli_path_failure(flags, "project main source");
  char *gitignore_path = cli_join_path(package_name, ".gitignore");
  if (!gitignore_path)
    emit_cli_path_failure(flags, "project ignore file");
  char *readme_path = cli_join_path(package_name, "README.md");
  if (!readme_path)
    emit_cli_path_failure(flags, "project README");

  char *manifest = cli_format_alloc(
      "name:                %s\n"
      "version:             0.1.0.0\n"
      "github:              \"%s/%s\"\n"
      "license:             MIT\n"
      "author:              \"%s\"\n"
      "maintainer:          \"%s\"\n"
      "copyright:           \"%s %s\"\n"
      "\nextra-source-files:\n"
      "\ndescription:         A Monad package\n"
      "\ndependencies:\n- core >= 0.1 && < 1.0\n"
      "\nmonad-options:\n- -Wall\n- -Wextra\n"
      "\nexecutables:\n  %s:\n    main: Main.mon\n    source-dirs: src\n",
      package_name, author, package_name, author, email, year, author,
      package_name);
  char *main_source = cli_format_alloc(
      "(module Main)\n\n(show \"Say Hello to %s!\")\n", package_name);
  char *readme = cli_format_alloc("# %s\n\nA Monad language project.\n\n"
                                  "## Build\n\n```sh\nmonad run\n```\n",
                                  package_name);
  if (!manifest || !main_source || !readme)
    emit_cli_out_of_memory(flags, "formatting project files");

  if (host_mkdir(package_name) != 0) {
    char message[768];
    snprintf(message, sizeof(message),
             "cannot create project directory '%.600s': %s", package_name,
             strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_CLI_DIRECTORY_CREATE_FAILED, message);
    exit(1);
  }
  make_dir(src_path, flags);
  write_file(manifest_path, manifest, flags);
  write_file(main_path, main_source, flags);
  write_file(gitignore_path, "build/\n*.o\n*.ll\n*.s\n", flags);
  write_file(readme_path, readme, flags);

  printf("\n");
  printf("  ╭─ %s/\n", package_name);
  printf("  │  ├── src/\n");
  printf("  │  │   ╰── Main.mon\n");
  printf("  │  ├── package.yaml\n");
  printf("  │  ├── README.md\n");
  printf("  │  ╰── .gitignore\n");
  printf("  │\n");
  printf("  ╰─ \x1b[32m✓\x1b[0m Ready!\n\n");
  printf("  cd %s && monad run\n\n", package_name);

  free(src_path);
  free(manifest_path);
  free(main_path);
  free(gitignore_path);
  free(readme_path);
  free(manifest);
  free(main_source);
  free(readme);
  free(author);
  free(email);
  free(year);
}

/// Build helpers

static bool file_has_main_module(const char *path) {
  char *src = read_file_str(path);
  if (!src)
    return false;
  const char *p = src;
  bool found = false;
  while (*p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
      p++;
    if (*p == ';') {
      while (*p && *p != '\n')
        p++;
      continue;
    }
    if (*p != '(')
      break;
    if (strncmp(p, "(module", 7) == 0) {
      const char *q = p + 7;
      while (*q == ' ' || *q == '\t')
        q++;
      if (strncmp(q, "Main", 4) == 0 &&
          (q[4] == ' ' || q[4] == '\t' || q[4] == '\n' || q[4] == '\r' ||
           q[4] == ')')) {
        found = true;
        break;
      }
    }
    break;
  }
  free(src);
  return found;
}

static char *find_main_recursive(const char *dir) {
  char *candidate = cli_join_path(dir, "Main.mon");
  if (candidate && access(candidate, F_OK) == 0 &&
      file_has_main_module(candidate))
    return candidate;
  free(candidate);

  DIR *d = opendir(dir);
  if (!d)
    return NULL;
  char *result = NULL;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL && !result) {
    if (ent->d_name[0] == '.')
      continue;
    char *full = cli_join_path(dir, ent->d_name);
    if (!full)
      continue;
    struct stat st;
    if (lstat(full, &st) != 0) {
      free(full);
      continue;
    }
    if (S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode)) {
      result = find_main_recursive(full);
    } else if (S_ISREG(st.st_mode)) {
      size_t len = strlen(ent->d_name);
      if (len > 4 && strcmp(ent->d_name + len - 4, ".mon") == 0)
        if (file_has_main_module(full))
          result = strdup(full);
    }
    free(full);
  }
  closedir(d);
  return result;
}

typedef struct {
  char *pkg_name;
  char *exe_name;
  char *main_file;
  char *build_dir;
  char *out_path;
  char *project_root;
  char *src_dirs; /* preserved for clean */
  char *monad_options;
} BuildInfo;

static BuildInfo resolve_build_info(const CompilerFlags *flags) {
  BuildInfo bi = {0};

  char yaml_path[1024] = "package.yaml";
  bool found = false;
  for (int lvl = 0; lvl < 5; lvl++) {
    if (access(yaml_path, F_OK) == 0) {
      found = true;
      break;
    }
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "../%s", yaml_path);
    {
      size_t copy_len = strlen(tmp);
      if (copy_len >= sizeof(yaml_path))
        copy_len = sizeof(yaml_path) - 1;
      memcpy(yaml_path, tmp, copy_len);
      yaml_path[copy_len] = '\0';
    }
  }
  if (!found) {
    emit_cli_diagnostic(flags, MON_DIAG_PACKAGE_MANIFEST_NOT_FOUND,
                        "package.yaml not found");
    exit(1);
  }

  bi.project_root = strdup(yaml_path);
  if (!bi.project_root)
    emit_cli_out_of_memory(flags, "resolving the project root");
  char *root_separator = strrchr(bi.project_root, '/');
  if (root_separator)
    *root_separator = '\0';
  else
    strcpy(bi.project_root, ".");

  char *yaml = read_file_str(yaml_path);
  if (!yaml) {
    char message[768];
    snprintf(message, sizeof(message), "cannot read %.740s", yaml_path);
    emit_cli_diagnostic(flags, MON_DIAG_PACKAGE_MANIFEST_READ_FAILED, message);
    exit(1);
  }

  errno = 0;
  bi.pkg_name = yaml_scalar(yaml, "name");
  if (!bi.pkg_name) {
    if (errno == ENOMEM)
      emit_cli_out_of_memory(flags, "reading the package name");
    emit_cli_diagnostic(flags, MON_DIAG_PACKAGE_NAME_MISSING,
                        "'name' is not defined in package.yaml");
    exit(1);
  }

  errno = 0;
  bi.exe_name = yaml_first_exe(yaml);
  if (!bi.exe_name && errno == ENOMEM)
    emit_cli_out_of_memory(flags, "reading the executable name");
  if (!bi.exe_name) {
    bi.exe_name = strdup(bi.pkg_name);
    if (!bi.exe_name)
      emit_cli_out_of_memory(flags, "copying the executable name");
  }

  errno = 0;
  char *src_dirs = yaml_exe_field(yaml, bi.exe_name, "source-dirs");
  if (!src_dirs && errno == ENOMEM)
    emit_cli_out_of_memory(flags, "reading source directories");
  errno = 0;
  if (!src_dirs)
    src_dirs = yaml_scalar(yaml, "source-dirs");
  if (!src_dirs && errno == ENOMEM)
    emit_cli_out_of_memory(flags, "reading source directories");
  if (!src_dirs) {
    src_dirs = strdup("src");
    if (!src_dirs)
      emit_cli_out_of_memory(flags, "allocating the default source directory");
  }
  bi.src_dirs = src_dirs; /* owned by bi */

  errno = 0;
  char *main_val = yaml_exe_field(yaml, bi.exe_name, "main");
  if (!main_val && errno == ENOMEM)
    emit_cli_out_of_memory(flags, "reading the main source path");
  if (!main_val) {
    main_val = strdup("Main.mon");
    if (!main_val)
      emit_cli_out_of_memory(flags, "allocating the default main source path");
  }

  char *source_root = cli_join_path(bi.project_root, bi.src_dirs);
  if (!source_root)
    emit_cli_path_failure(flags, "package source");
  char *try_path = cli_join_path(source_root, main_val);
  if (!try_path)
    emit_cli_path_failure(flags, "package main source");
  if (access(try_path, F_OK) == 0 && file_has_main_module(try_path)) {
    bi.main_file = try_path;
    try_path = NULL;
  } else {
    errno = 0;
    bi.main_file = find_main_recursive(source_root);
    if (!bi.main_file) {
      if (errno == ENOMEM)
        emit_cli_out_of_memory(flags, "searching for the package main source");
      char message[1024];
      snprintf(message, sizeof(message),
               "cannot find main file '%.300s' in '%.650s'", main_val,
               source_root);
      emit_cli_diagnostic(flags, MON_DIAG_PACKAGE_MAIN_NOT_FOUND, message);
      free(yaml);
      free(main_val);
      free(try_path);
      free(source_root);
      exit(1);
    }
  }
  free(try_path);
  free(source_root);
  free(main_val);

  bi.build_dir = cli_join_path(bi.project_root, "build");
  if (!bi.build_dir)
    emit_cli_path_failure(flags, "package build");
  bi.out_path = cli_join_path(bi.build_dir, bi.exe_name);
  if (!bi.out_path)
    emit_cli_path_failure(flags, "package output");

  int opt_count = 0;
  errno = 0;
  char **opts = yaml_list(yaml, "monad-options", &opt_count);
  if (!opts && errno == ENOMEM)
    emit_cli_out_of_memory(flags, "reading package options");
  if (opts && opt_count > 0) {
    size_t total = 1;
    for (int i = 0; i < opt_count; i++) {
      size_t length = strlen(opts[i]);
      size_t separator_length = i > 0 ? 1 : 0;
      if (separator_length > SIZE_MAX - total ||
          length > SIZE_MAX - total - separator_length) {
        yaml_list_free(opts, (size_t)opt_count);
        emit_cli_out_of_memory(flags, "joining package options");
      }
      total += separator_length + length;
    }
    bi.monad_options = malloc(total);
    if (!bi.monad_options) {
      yaml_list_free(opts, (size_t)opt_count);
      emit_cli_out_of_memory(flags, "joining package options");
    }
    char *destination = bi.monad_options;
    for (int i = 0; i < opt_count; i++) {
      if (i > 0)
        *destination++ = ' ';
      size_t length = strlen(opts[i]);
      memcpy(destination, opts[i], length);
      destination += length;
    }
    *destination = '\0';
    yaml_list_free(opts, (size_t)opt_count);
  } else {
    bi.monad_options = strdup("");
    if (!bi.monad_options)
      emit_cli_out_of_memory(flags, "allocating package options");
  }

  free(yaml);
  return bi;
}

static void build_info_free(BuildInfo *bi) {
  free(bi->pkg_name);
  free(bi->exe_name);
  free(bi->main_file);
  free(bi->build_dir);
  free(bi->out_path);
  free(bi->project_root);
  free(bi->src_dirs);
  free(bi->monad_options);
}

static int do_build(const BuildInfo *bi, const CompilerFlags *flags) {
  make_dir(bi->build_dir, flags);
  return monad_build_package(bi->main_file, bi->out_path, flags) ? 0 : 1;
}

void cmd_build(const CompilerFlags *flags) {
  BuildInfo bi = resolve_build_info(flags);
  printf("╭─ Build %s\n╰", bi.pkg_name);
  fflush(stdout);

  int rc = do_build(&bi, flags);

  if (rc == 0)
    printf("─ \x1b[32m✓\x1b[0m build/%s\n", bi.exe_name);
  else
    printf("─ failed\n");

  build_info_free(&bi);
  exit(rc == 0 ? 0 : 1);
}

void cmd_run(const CompilerFlags *flags) {
  BuildInfo bi = resolve_build_info(flags);
  printf("╭─ Run %s\n╰", bi.pkg_name);
  fflush(stdout);

  int rc = do_build(&bi, flags);
  if (rc != 0) {
    printf("─ failed\n");
    build_info_free(&bi);
    exit(1);
  }

  /* compile() already printed [done] ./build/exe with no newline.
     We print the connecting line immediately after on the same line,
     then the program output follows on the next line.             */
  printf("\n│\n├─ \x1b[32m✓\x1b[0m Build %s\n╰─▶ ", bi.exe_name);
  fflush(stdout);

  rc = cmd_run_executable_with_policy(bi.out_path,
                                      flags ? &flags->diagnostic_policy : NULL);
  printf("\n");
  build_info_free(&bi);
  exit(rc == 0 ? 0 : 1);
}

int cmd_run_executable_with_policy(const char *path,
                                   const MonDiagnosticPolicy *policy) {
  if (!path || !path[0])
    return 1;

  const char *executable = path;
  char *owned_executable = NULL;
  bool has_separator = strchr(path, '/') != NULL || strchr(path, '\\') != NULL;
  if (!has_separator) {
    size_t path_length = strlen(path);
    if (path_length > SIZE_MAX - 3) {
      emit_policy_diagnostic(policy, MON_DIAG_EXECUTABLE_PATH_TOO_LONG,
                             "executable path is too long");
      return 1;
    }
    owned_executable = malloc(path_length + 3);
    if (!owned_executable) {
      emit_policy_diagnostic(policy, MON_DIAG_EXECUTABLE_PATH_OUT_OF_MEMORY,
                             "out of memory preparing executable path");
      return 1;
    }
#if defined(_WIN32)
    snprintf(owned_executable, path_length + 3, ".\\%s", path);
#else
    snprintf(owned_executable, path_length + 3, "./%s", path);
#endif
    executable = owned_executable;
  }

  char *arguments[] = {(char *)executable, NULL};
  int status = host_process_run(executable, arguments);
  free(owned_executable);
  if (status < 0) {
    char message[768];
    snprintf(message, sizeof(message), "cannot execute '%s': %s", path,
             strerror(errno));
    emit_policy_diagnostic(policy, MON_DIAG_EXECUTABLE_LAUNCH_FAILED, message);
    return 1;
  }
  return status;
}

int cmd_run_executable(const char *path) {
  return cmd_run_executable_with_policy(path, NULL);
}

static void clean_ext_in_dir(const char *dir, const char *ext) {
  DIR *d = opendir(dir);
  if (!d)
    return;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    if (ent->d_name[0] == '.')
      continue;
    size_t nlen = strlen(ent->d_name);
    size_t elen = strlen(ext);
    if (nlen > elen && strcmp(ent->d_name + nlen - elen, ext) == 0) {
      char full[1024];
      int written = snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
      if (written > 0 && (size_t)written < sizeof(full))
        (void)remove(full);
    }
  }
  closedir(d);
}

#if defined(_WIN32)
static bool clean_remove_reparse_point(const char *path) {
  DWORD attributes = GetFileAttributesA(path);
  if (attributes == INVALID_FILE_ATTRIBUTES ||
      !(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
    return false;
  if (attributes & FILE_ATTRIBUTE_DIRECTORY)
    (void)RemoveDirectoryA(path);
  else
    (void)DeleteFileA(path);
  return true;
}
#endif

static void rmdir_recursive(const char *path) {
#if defined(_WIN32)
  if (clean_remove_reparse_point(path))
    return;
#endif
  struct stat path_status;
  if (lstat(path, &path_status) != 0)
    return;
  if (!S_ISDIR(path_status.st_mode) || S_ISLNK(path_status.st_mode)) {
    (void)remove(path);
    return;
  }

  DIR *d = opendir(path);
  if (!d)
    return;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    if (!strcmp(ent->d_name, ".") || !strcmp(ent->d_name, ".."))
      continue;
    char full[1024];
    int written = snprintf(full, sizeof(full), "%s/%s", path, ent->d_name);
    if (written <= 0 || (size_t)written >= sizeof(full))
      continue;
#if defined(_WIN32)
    if (clean_remove_reparse_point(full))
      continue;
#endif
    struct stat st;
    if (lstat(full, &st) != 0)
      continue;
    if (S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
      rmdir_recursive(full);
    else
      (void)remove(full);
  }
  closedir(d);
  (void)rmdir(path);
}

static bool clean_has_package(void) {
  char path[4096] = "package.yaml";
  for (int level = 0; level < 5; level++) {
    if (access(path, F_OK) == 0)
      return true;
    char parent[4096];
    if (snprintf(parent, sizeof(parent), "../%s", path) >= (int)sizeof(parent))
      return false;
    if (snprintf(path, sizeof(path), "%s", parent) >= (int)sizeof(path))
      return false;
  }
  return false;
}

static bool clean_generated_suffix(const char *name) {
  static const char *suffixes[] = {
      ".mqti", ".msem", ".mo", ".mldstate", ".o", ".ll", ".s", ".bc", NULL,
  };
  size_t length = strlen(name);
  for (size_t i = 0; suffixes[i]; i++) {
    size_t suffix_length = strlen(suffixes[i]);
    if (length > suffix_length &&
        strcmp(name + length - suffix_length, suffixes[i]) == 0)
      return true;
  }
  return false;
}

static bool clean_matches_source_executable(const char *directory,
                                            const char *name,
                                            const struct stat *st) {
  if (!directory || !name || !st || !S_ISREG(st->st_mode) ||
      !(st->st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)))
    return false;
  char source[1024];
  int written = snprintf(source, sizeof(source), "%s/%s.mon", directory, name);
  return written > 0 && (size_t)written < sizeof(source) &&
         access(source, F_OK) == 0;
}

static size_t clean_standalone_directory(const char *directory) {
  DIR *opened = opendir(directory);
  if (!opened)
    return 0;
  size_t removed = 0;
  struct dirent *entry;
  while ((entry = readdir(opened)) != NULL) {
    if (entry->d_name[0] == '.')
      continue;
    char path[1024];
    int written =
        snprintf(path, sizeof(path), "%s/%s", directory, entry->d_name);
    if (written <= 0 || (size_t)written >= sizeof(path))
      continue;
    struct stat st;
    if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode))
      continue;
    if (!clean_generated_suffix(entry->d_name) &&
        !clean_matches_source_executable(directory, entry->d_name, &st))
      continue;
    if (remove(path) == 0)
      removed++;
  }
  closedir(opened);
  return removed;
}

void cmd_clean(const CompilerFlags *flags) {
  if (!clean_has_package()) {
    size_t removed = clean_standalone_directory(".");
    printf("╭─ Clean standalone directory\n");
    printf("│  removed %zu generated artifact%s\n", removed,
           removed == 1 ? "" : "s");
    printf("╰─ \x1b[32m✓\x1b[0m sources preserved\n");
    return;
  }
  BuildInfo bi = resolve_build_info(flags);

  printf("╭─ Clean %s\n", bi.pkg_name);

  /* Remove build/ */
  char build_dir[1024];
  int build_length =
      snprintf(build_dir, sizeof(build_dir), "%s/build", bi.project_root);
  if (build_length < 0 || (size_t)build_length >= sizeof(build_dir)) {
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_PATH_TOO_LONG,
                        "project build path is too long to clean");
    build_info_free(&bi);
    exit(1);
  }
  if (access(build_dir, F_OK) == 0) {
    rmdir_recursive(build_dir);
    printf("│  removed build/\n");
  }

  /* Remove .o, .ll, .s from source-dirs
     source-dirs is a single path for now; split on spaces if ever needed */
  char src_full[1024];
  int source_length = snprintf(src_full, sizeof(src_full), "%s/%s",
                               bi.project_root, bi.src_dirs);
  if (source_length < 0 || (size_t)source_length >= sizeof(src_full)) {
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_PATH_TOO_LONG,
                        "project source path is too long to clean");
    build_info_free(&bi);
    exit(1);
  }
  clean_ext_in_dir(src_full, ".o");
  clean_ext_in_dir(src_full, ".ll");
  clean_ext_in_dir(src_full, ".s");
  printf("│  removed *.o *.ll *.s from %s/\n", bi.src_dirs);

  printf("╰─ \x1b[32m✓\x1b[0m done\n");

  build_info_free(&bi);
}

void cmd_install(const CompilerFlags *flags) {
  BuildInfo bi = resolve_build_info(flags);

  /* Build if binary doesn't exist yet */
  if (access(bi.out_path, F_OK) != 0) {
    printf("╭─ Install %s\n│  (building first...)\n╰", bi.pkg_name);
    fflush(stdout);
    int rc = do_build(&bi, NULL);
    if (rc != 0) {
      printf("─ build failed\n");
      build_info_free(&bi);
      exit(1);
    }
    printf("\n");
  } else {
    printf("╭─ Install %s\n", bi.pkg_name);
  }

  const char *home = getenv("HOME");
  if (!home || !home[0]) {
    emit_cli_diagnostic(flags, MON_DIAG_INSTALL_HOME_UNAVAILABLE,
                        "$HOME is not set");
    exit(1);
  }

  /* Ensure ~/.local/bin exists */
  char local[512], local_bin[512];
  int local_length = snprintf(local, sizeof(local), "%s/.local", home);
  int bin_length =
      snprintf(local_bin, sizeof(local_bin), "%s/.local/bin", home);
  if (local_length < 0 || (size_t)local_length >= sizeof(local) ||
      bin_length < 0 || (size_t)bin_length >= sizeof(local_bin)) {
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_PATH_TOO_LONG,
                        "installation destination path is too long");
    build_info_free(&bi);
    exit(1);
  }
  make_dir(local, flags);
  make_dir(local_bin, flags);

  char dest[8192];
  int dest_length =
      snprintf(dest, sizeof(dest), "%s/%s", local_bin, bi.exe_name);
  if (dest_length < 0 || (size_t)dest_length >= sizeof(dest)) {
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_PATH_TOO_LONG,
                        "installation destination path is too long");
    build_info_free(&bi);
    exit(1);
  }

  /* Keep argument boundaries intact; package and HOME paths are user data. */
  char *install_arguments[] = {"install", "-m", "755", bi.out_path, dest, NULL};
  int rc = host_process_run("install", install_arguments);
  if (rc < 0) {
    char message[768];
    snprintf(message, sizeof(message), "cannot launch install for '%.700s': %s",
             bi.out_path, strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_LAUNCH_FAILED, message);
    rc = 1;
  }

  if (rc == 0) {
    printf("│  → %s\n", dest);
    printf("╰─ \x1b[32m✓\x1b[0m installed\n");

    /* Warn if ~/.local/bin not in PATH */
    const char *path_env = getenv("PATH");
    if (!path_env || !strstr(path_env, local_bin)) {
      (void)mon_diag_emit(stdout, flags ? &flags->diagnostic_policy : NULL,
                          MON_DIAG_INSTALL_PATH_HINT, NULL, 0, 0, 0, 0,
                          "~/.local/bin is not in your PATH");
      printf("  add to your shell rc:\n");
      printf("    export PATH=\"$HOME/.local/bin:$PATH\"\n\n");
    }
  } else {
    printf("╰─ failed\n");
  }

  build_info_free(&bi);
  exit(rc == 0 ? 0 : 1);
}

void cmd_check(const CompilerFlags *flags) {
  /* If a specific file was given, check just that file (no link).
   * Otherwise find the project's main file and check the whole project.
   * Either way: compile only, no link, no binary emitted.
   * Exit 0 = no errors, exit 1 = errors (for flycheck/editors).    */
  char self[1024] = "monad";
  {
    char buf[1024] = {0};
    host_self_path(buf, sizeof(buf));
    if (buf[0])
      snprintf(self, sizeof(self), "%s", buf);
  }

  const char *target = flags ? flags->input_file : NULL;
  BuildInfo bi = {0};
  bool used_bi = false;

  if (!target) {
    /* No file given — find the project main file */
    bi = resolve_build_info(flags);
    used_bi = true;
    target = bi.main_file;
  }

  /* Compile with --emit-obj so dependencies are resolved and type-checked,
   * but suppress the linker step by not passing -o.
   * The unique temporary path and argv-based launch keep user source paths
   * from being interpreted by a shell. */
  char tmp_out[1024];
  if (!cli_create_temp_file(tmp_out, sizeof(tmp_out))) {
    char message[256];
    snprintf(message, sizeof(message),
             "cannot create temporary check output: %s", strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_CLI_FILE_CREATE_FAILED, message);
    if (used_bi)
      build_info_free(&bi);
    exit(1);
  }

  char *arguments[] = {self, (char *)target, "-o", tmp_out, NULL};
  int rc = host_process_run(self, arguments);
  if (rc < 0) {
    char message[768];
    snprintf(message, sizeof(message),
             "cannot launch compiler for '%.680s': %s", target,
             strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_LAUNCH_FAILED, message);
    rc = 1;
  }

  /* Clean up any binary that was produced */
  (void)remove(tmp_out);
  if (host_exe_suffix()[0]) {
    char tmp_exe[1060];
    int written =
        snprintf(tmp_exe, sizeof(tmp_exe), "%s%s", tmp_out, host_exe_suffix());
    if (written > 0 && (size_t)written < sizeof(tmp_exe))
      (void)remove(tmp_exe);
  }

  if (used_bi)
    build_info_free(&bi);
  exit(rc == 0 ? 0 : 1);
}

void cmd_debug(const CompilerFlags *flags) {
#if defined(_WIN32)
  emit_cli_diagnostic(flags, MON_DIAG_UNSUPPORTED_COMMAND_PLATFORM,
                      "monad debug is not available on this Windows build");
  exit(1);
#else
  if (!flags || !flags->input_file) {
    emit_cli_diagnostic(flags, MON_DIAG_INVALID_COMMAND_INVOCATION,
                        "usage: monad debug <file.mon> [options]");
    exit(1);
  }

  DbgConfig cfg = dbg_default_config();
  if (flags->debug_no_mouse)
    cfg.mouse_enabled = false;
  if (flags->debug_truecolor)
    cfg.truecolor_force = true;
  if (flags->debug_target_fps > 0)
    cfg.target_fps = (uint32_t)flags->debug_target_fps;
  if (flags->debug_blink_ms > 0)
    cfg.blink_period_ms = (uint32_t)flags->debug_blink_ms;
  if (flags->debug_blink_count > 0)
    cfg.blink_max_count = (uint32_t)flags->debug_blink_count;

  char emit_ir_command[256] = "monad --emit-ir";
  if (flags->optimization_level > 0) {
    char opt[16];
    snprintf(opt, sizeof(opt), " -O%d", flags->optimization_level);
    strncat(emit_ir_command, opt,
            sizeof(emit_ir_command) - strlen(emit_ir_command) - 1);
  }
  cfg.emit_ir_command = emit_ir_command;

  char *dbg_argv[] = {"monad debug", flags->input_file, NULL};
  int rc = dbg_main_with_config(2, dbg_argv, cfg);
  exit(rc);
#endif
}

void cmd_lsp(void) {
  extern int lsp_server_main(void); /* defined in lsp.c */

  if (isatty(STDOUT_FILENO)) {
    /* Interactive terminal: run the REPL instead of just printing */
    int rc = lsp_repl_run();
    exit(rc);
  }

  int rc = lsp_server_main();
  exit(rc);
}

void cmd_test(const CompilerFlags *flags) {
  const char *suite = (flags && flags->test_suite) ? flags->test_suite : "list";
  if (is_help_word(suite)) {
    print_test_help();
    exit(0);
  }

  char *arguments[] = {"python3",     "-B", "-m", "src.testing.suites",
                       (char *)suite, NULL};
  int rc = host_process_run("python3", arguments);
  if (rc < 0) {
    char message[256];
    snprintf(message, sizeof(message), "cannot launch test runner: %s",
             strerror(errno));
    emit_cli_diagnostic(flags, MON_DIAG_EXECUTABLE_LAUNCH_FAILED, message);
    rc = 1;
  }
  exit(rc);
}
