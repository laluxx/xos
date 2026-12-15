#ifndef MONADC_TEST_COMMAND_H
#define MONADC_TEST_COMMAND_H

/* Execute and clean up the test binary emitted by compile() in test-run mode.
 */
#include "../compiler_diagnostic.h"

int test_command_run_compiled(const char *input_file,
                              const MonDiagnosticPolicy *diagnostic_policy);

#endif
