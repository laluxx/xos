#ifndef MONAD_MIMG_CACHE_H
#define MONAD_MIMG_CACHE_H

#include "mimg.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Store a target-specific compiled object inside the verified MIMG envelope.
 * IDENTITY is the complete build/source/target fingerprint for the object. */
bool monad_mimg_write_jit_object(const char *path, const uint8_t identity[32],
                                 const void *object, size_t object_size,
                                 MonadImageError *error);
bool monad_mimg_read_jit_object(const char *path,
                                const uint8_t expected_identity[32],
                                unsigned char **object, size_t *object_size,
                                MonadImageError *error);

#endif
