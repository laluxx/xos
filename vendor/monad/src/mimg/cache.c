#define _POSIX_C_SOURCE 200809L
#include "cache.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { JIT_IDENTITY_SIZE = 40 };

static const unsigned char jit_identity_magic[8] = {
    'M', 'O', 'N', 'A', 'D', 'J', 'I', 'T',
};

static void set_error(MonadImageError *error, MonadImageErrorCode code,
                      const char *message) {
  if (!error)
    return;
  error->code = code;
  snprintf(error->message, sizeof(error->message), "%s", message);
}

static bool is_elf_object(const void *object, size_t size) {
  const unsigned char *bytes = object;
  return bytes && size >= 64 && bytes[0] == 0x7f && bytes[1] == 'E' &&
         bytes[2] == 'L' && bytes[3] == 'F';
}

bool monad_mimg_write_jit_object(const char *path, const uint8_t identity[32],
                                 const void *object, size_t object_size,
                                 MonadImageError *error) {
  if (!path || !*path || !identity || !is_elf_object(object, object_size)) {
    set_error(error, MONAD_IMAGE_INVALID_ARGUMENT,
              "invalid JIT object image arguments");
    return false;
  }

  unsigned char identity_data[JIT_IDENTITY_SIZE];
  memcpy(identity_data, jit_identity_magic, sizeof(jit_identity_magic));
  memcpy(identity_data + sizeof(jit_identity_magic), identity, 32);
  MonadImageSection sections[] = {
      {MONAD_IMAGE_IDENTITY, 1, MONAD_IMAGE_SECTION_REQUIRED, identity_data,
       sizeof(identity_data)},
      {MONAD_IMAGE_MODULES, 1, MONAD_IMAGE_SECTION_REQUIRED, object,
       object_size},
  };
  MonadImageOptions options;
  monad_image_options_init(&options);
  memcpy(options.image_id, identity, sizeof(options.image_id));
  return monad_image_write(path, &options, sections,
                           sizeof(sections) / sizeof(sections[0]), error);
}

bool monad_mimg_read_jit_object(const char *path,
                                const uint8_t expected_identity[32],
                                unsigned char **object, size_t *object_size,
                                MonadImageError *error) {
  if (!path || !*path || !expected_identity || !object || !object_size) {
    set_error(error, MONAD_IMAGE_INVALID_ARGUMENT,
              "invalid JIT object image read arguments");
    return false;
  }
  *object = NULL;
  *object_size = 0;

  struct stat info;
  if (lstat(path, &info) != 0 || !S_ISREG(info.st_mode) ||
      info.st_uid != geteuid() || info.st_size < 64) {
    set_error(error, MONAD_IMAGE_FORMAT,
              "JIT object image is not a regular owned file");
    return false;
  }

  unsigned char *identity_data = NULL;
  uint64_t identity_size = 0;
  if (!monad_image_read_section(path, MONAD_IMAGE_IDENTITY, &identity_data,
                                &identity_size, error))
    return false;
  bool identity_matches = identity_size == JIT_IDENTITY_SIZE &&
                          memcmp(identity_data, jit_identity_magic,
                                 sizeof(jit_identity_magic)) == 0 &&
                          memcmp(identity_data + sizeof(jit_identity_magic),
                                 expected_identity, 32) == 0;
  free(identity_data);
  if (!identity_matches) {
    set_error(error, MONAD_IMAGE_INTEGRITY,
              "JIT object image fingerprint mismatch");
    return false;
  }

  unsigned char *bytes = NULL;
  uint64_t size = 0;
  if (!monad_image_read_section(path, MONAD_IMAGE_MODULES, &bytes, &size,
                                error))
    return false;
  if (size > SIZE_MAX || !is_elf_object(bytes, (size_t)size)) {
    free(bytes);
    set_error(error, MONAD_IMAGE_FORMAT,
              "JIT object image has an invalid object payload");
    return false;
  }
  *object = bytes;
  *object_size = (size_t)size;
  return true;
}
