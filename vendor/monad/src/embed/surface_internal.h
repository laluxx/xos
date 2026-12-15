#ifndef MONAD_SURFACE_INTERNAL_H
#define MONAD_SURFACE_INTERNAL_H

#include "include/monad/monad.h"

typedef void (*monad_owned_resource_destroy_t)(void *resource);

typedef struct monad_surface_native_export {
    const char *name;
    monad_native_address_t address;
    const char *docstring;
    const monad_abi_signature_t *signature;
    uint64_t qtt_fingerprint;
} monad_surface_native_export_t;

MONAD_API monad_status_t monad_surface_publish_native_exports(
    monad_t *monad, const char *source_name,
    const monad_surface_native_export_t *exports, size_t count,
    void *resource, monad_owned_resource_destroy_t destroy,
    monad_error_t *error);

monad_status_t surface_read_file_owned(
    const char *path, char **bytes, size_t *byte_count, monad_error_t *error);

#endif
