#ifndef MONAD_PROCESS_H
#define MONAD_PROCESS_H

#include <stdint.h>

/* Generated native main registers borrowed argv storage for process lifetime.
 * Embedders may register their own argv; before registration the count is zero.
 * Out-of-range argument access returns NULL. */
void monad_process_init(int argc, char **argv);
int64_t monad_process_argument_count(void);
const char *monad_process_argument(int64_t index);

/* Whole-file text IO returns zero or a negative errno. Read rejects embedded
 * NUL and oversized input; on success the caller owns *text (free with free).
 * On failure *text is NULL. Writes check both data transfer and close. */
int64_t monad_text_read_file(const char *path, int64_t limit, char **text);
int64_t monad_text_write_file(const char *path, const char *text);

/* Execute an explicitly supplied shell command, returning its exit status or
 * negative errno. The caller owns shell quoting and command construction. */
int64_t monad_process_shell(const char *command);
void monad_process_exit(int64_t status);

#endif
