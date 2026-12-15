/// native_cli.h — native emitter command-line entry
//// Public contract
#ifndef MONADC_EMIT_NATIVE_CLI_H
#define MONADC_EMIT_NATIVE_CLI_H

#include "compiler_diagnostic.h"

/* Emit verified MDIR function input as host-ABI x86-64 assembly.
 * `output_path == NULL` derives an adjacent .s path from `input_path`.
 * Returns zero on success and one after reporting any failure. */
int native_cli_emit_x86_64(const char *input_path, const char *output_path,
                           const MonDiagnosticPolicy *diagnostic_policy);

#endif
