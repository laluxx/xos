#ifndef MONAD_SURFACE_RESULT_INTERNAL_H
#define MONAD_SURFACE_RESULT_INTERNAL_H

#include "include/monad/monad.h"
#include "include/monad/compiler.h"

typedef struct surface_owned_native_export {
    monad_source_native_export_t view;
    char *name;
    monad_abi_type_t *parameters;
} surface_owned_native_export_t;

struct monad_source_result {
    monad_compiler_diagnostic_set_t *diagnostics;
    monad_compiler_environment_t *environment;
    surface_owned_native_export_t *native_exports;
    size_t native_export_count;
    int published;
};

#endif
