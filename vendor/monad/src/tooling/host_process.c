#include "host_process.h"

#include <errno.h>
#include <stdint.h>

#if defined(_WIN32)
#include <process.h>

int host_process_run(const char *program, char *const argv[]) {
  if (!program || !argv) {
    errno = EINVAL;
    return -1;
  }

  intptr_t status = _spawnvp(_P_WAIT, program, (const char *const *)argv);
  if (status == -1)
    return -1;
  return status == 0 ? 0 : 1;
}
#else
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>

extern char **environ;

int host_process_run(const char *program, char *const argv[]) {
  if (!program || !argv) {
    errno = EINVAL;
    return -1;
  }

  pid_t child;
  int spawn_error = posix_spawnp(&child, program, NULL, NULL, argv, environ);
  if (spawn_error != 0) {
    errno = spawn_error;
    return -1;
  }

  int status;
  while (waitpid(child, &status, 0) < 0) {
    if (errno == EINTR)
      continue;
    return -1;
  }

  return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}
#endif
