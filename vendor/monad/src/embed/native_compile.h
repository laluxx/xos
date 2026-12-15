#ifndef MONAD_NATIVE_COMPILE_H
#define MONAD_NATIVE_COMPILE_H

#include "frontend_transaction.h"
#include "include/monad/embed.h"

typedef struct MonadNativeImage MonadNativeImage;

typedef enum MonadNativeBuildStage {
  MONAD_NATIVE_BUILD_NONE = 0,
  MONAD_NATIVE_BUILD_ABI,
  MONAD_NATIVE_BUILD_QTT,
  MONAD_NATIVE_BUILD_CODEGEN,
  MONAD_NATIVE_BUILD_VERIFY,
  MONAD_NATIVE_BUILD_ORC
} MonadNativeBuildStage;

typedef struct MonadNativeBuildError {
  monad_status_t status;
  MonadNativeBuildStage stage;
  MonDiagnosticId diagnostic_id;
  /* Borrowed from the unit; used only while the native hook translates error.
   */
  const char *definition;
  int line;
  int column;
  int end_column;
  char message[2048];
} MonadNativeBuildError;

bool monad_native_image_build(MonadCompilationUnit *unit,
                              MonadNativeImage **image,
                              MonadNativeBuildError *error);
size_t monad_native_image_count(const MonadNativeImage *image);
const char *monad_native_image_name(const MonadNativeImage *image,
                                    size_t index);
const char *monad_native_image_docstring(const MonadNativeImage *image,
                                         size_t index);
const monad_abi_signature_t *
monad_native_image_signature(const MonadNativeImage *image, size_t index);
uint64_t monad_native_image_qtt_fingerprint(const MonadNativeImage *image,
                                            size_t index);
void (*monad_native_image_address(const MonadNativeImage *image,
                                  size_t index))(void);
void monad_native_image_destroy(void *image);

#endif
