#include "linker_config.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Resolve NAME through PATH without launching a probe process. */
static bool linker_command_exists(const char *name) {
  if (!name || !*name)
    return false;
  const char *path = getenv("PATH");
  if (!path || !*path)
    return false;

  const char *cursor = path;
  while (*cursor) {
    const char *sep = strchr(cursor, ':');
    size_t dir_len = sep ? (size_t)(sep - cursor) : strlen(cursor);
    if (dir_len == 0)
      dir_len = 1; /* an empty PATH component means the current dir */

    char candidate[1024];
    if (dir_len + 1 + strlen(name) + 1 <= sizeof(candidate)) {
      if (dir_len == 1 && cursor[0] == ':')
        snprintf(candidate, sizeof(candidate), "./%s", name);
      else
        snprintf(candidate, sizeof(candidate), "%.*s/%s", (int)dir_len, cursor,
                 name);
      if (access(candidate,
#if defined(_WIN32) || defined(__CYGWIN__) || defined(__MSYS__)
                 F_OK
#else
                 X_OK
#endif
                 ) == 0)
        return true;
    }
    if (!sep)
      break;
    cursor = sep + 1;
  }
  return false;
}

/* Prefer lld when present; preserve MONAD_LINKER=bfd as a diagnostic escape. */
const char *monad_host_linker_flag(void) {
#if defined(_WIN32) || defined(__CYGWIN__) || defined(__MSYS__)
  const char *requested = getenv("MONAD_LINKER");
  return (requested && strcmp(requested, "lld") == 0) ? " -fuse-ld=lld" : "";
#else
  const char *requested = getenv("MONAD_LINKER");
  if (requested && strcmp(requested, "bfd") == 0)
    return "";
  if ((requested && strcmp(requested, "lld") == 0) ||
      (!requested && linker_command_exists("ld.lld")))
    return " -fuse-ld=lld";
  return "";
#endif
}
