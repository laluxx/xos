#ifndef MONAD_MIMG_H
#define MONAD_MIMG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum MonadImageSectionKind {
    MONAD_IMAGE_IDENTITY = 1,
    MONAD_IMAGE_MODULES = 2,
    MONAD_IMAGE_BINDINGS = 3,
    MONAD_IMAGE_HEAP = 4,
    MONAD_IMAGE_CONTINUATIONS = 5,
    MONAD_IMAGE_SCHEDULER = 6,
    MONAD_IMAGE_RESOURCES = 7,
    MONAD_IMAGE_DEBUG = 8,
    MONAD_IMAGE_PROVENANCE = 9
} MonadImageSectionKind;

enum { MONAD_IMAGE_SECTION_REQUIRED = 1u };

typedef struct MonadImageSection {
    uint32_t kind;
    uint16_t schema_version;
    uint16_t flags;
    const void *data;
    uint64_t size;
} MonadImageSection;

typedef struct MonadImageOptions {
    uint64_t feature_bits;
    uint64_t epoch;
    uint8_t image_id[16];
    uint8_t parent_id[16];
} MonadImageOptions;

typedef struct MonadImageLimits {
    uint32_t max_sections;
    uint64_t max_section_size;
    uint64_t max_file_size;
} MonadImageLimits;

typedef struct MonadImageInfo {
    uint16_t format_major;
    uint16_t format_minor;
    uint32_t section_count;
    uint64_t feature_bits;
    uint64_t epoch;
    uint8_t image_id[16];
    uint8_t parent_id[16];
} MonadImageInfo;

typedef enum MonadImageErrorCode {
    MONAD_IMAGE_OK = 0,
    MONAD_IMAGE_INVALID_ARGUMENT,
    MONAD_IMAGE_IO,
    MONAD_IMAGE_FORMAT,
    MONAD_IMAGE_LIMIT,
    MONAD_IMAGE_INTEGRITY,
    MONAD_IMAGE_UNSUPPORTED,
    MONAD_IMAGE_NOT_FOUND
} MonadImageErrorCode;

typedef struct MonadImageError {
    MonadImageErrorCode code;
    char message[192];
} MonadImageError;

void monad_image_options_init(MonadImageOptions *options);
void monad_image_limits_init(MonadImageLimits *limits);

bool monad_image_write(const char *path, const MonadImageOptions *options,
                       const MonadImageSection *sections, size_t section_count,
                       MonadImageError *error);
bool monad_image_verify(const char *path, const MonadImageLimits *limits,
                        MonadImageInfo *info, MonadImageError *error);
bool monad_image_read_section(const char *path, uint32_t kind,
                              unsigned char **data, uint64_t *size,
                              MonadImageError *error);

#endif
