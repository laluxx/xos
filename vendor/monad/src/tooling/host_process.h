#ifndef MONADC_HOST_PROCESS_H
#define MONADC_HOST_PROCESS_H

/* Run argv directly, inheriting the caller's environment and standard streams.
 * Returns 0 on success, 1 when the child fails, and -1 on launch/wait errors.
 */
int host_process_run(const char *program, char *const argv[]);

#endif
