/* Reuse the compiler's module-import bridge inside libmonad-live without
 * exporting a second process entry point. This translation unit is compiled
 * only for the live-evaluator archive; the normal compiler builds main.c. */
#define main monad_live_compiler_cli_main
#include "main.c"
