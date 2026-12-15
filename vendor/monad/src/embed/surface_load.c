#include "compiler_internal.h"
#include "include/monad/monad.h"
#include "native_compile.h"
#include "runtime_internal.h"
#include "surface_internal.h"
#include "surface_result_internal.h"

#include <stdlib.h>
#include <string.h>

static monad_status_t load_fail(monad_error_t *error, monad_status_t status,
                                const char *message);

static char *load_copy(const char *text) {
  if (!text)
    return NULL;
  size_t size = strlen(text) + 1;
  char *copy = malloc(size);
  if (copy)
    memcpy(copy, text, size);
  return copy;
}

static monad_status_t capture_native_exports(monad_source_result_t *result,
                                             const MonadNativeImage *image,
                                             monad_error_t *error) {
  size_t count = monad_native_image_count(image);
  surface_owned_native_export_t *exports =
      count ? calloc(count, sizeof(*exports)) : NULL;
  if (count && !exports)
    return load_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                     "could not allocate native export certificates");
  result->native_exports = exports;
  result->native_export_count = count;
  for (size_t i = 0; i < count; i++) {
    const char *name = monad_native_image_name(image, i);
    const monad_abi_signature_t *signature =
        monad_native_image_signature(image, i);
    uint64_t fingerprint = monad_native_image_qtt_fingerprint(image, i);
    exports[i].name = load_copy(name);
    size_t parameter_count = signature ? signature->parameter_count : 0;
    if (!name || !signature || !fingerprint ||
        (parameter_count && !signature->parameters))
      return load_fail(error, MONAD_ERROR_INTERNAL,
                       "native image returned incomplete export evidence");
    if (parameter_count) {
      if (parameter_count > SIZE_MAX / sizeof(*exports[i].parameters))
        return load_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                         "native export ABI is too large");
      exports[i].parameters =
          malloc(parameter_count * sizeof(*exports[i].parameters));
      if (exports[i].parameters)
        memcpy(exports[i].parameters, signature->parameters,
               parameter_count * sizeof(*exports[i].parameters));
    }
    if (!exports[i].name || (parameter_count && !exports[i].parameters))
      return load_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                       "could not copy native export certificate");
    exports[i].view = (monad_source_native_export_t){
        .struct_size = sizeof(monad_source_native_export_t),
        .name = exports[i].name,
        .signature = *signature,
        .qtt_certificate_fingerprint = fingerprint,
    };
    exports[i].view.signature.parameters = exports[i].parameters;
  }
  return MONAD_OK;
}

monad_status_t monad_compiler_analyze_native_source(
    monad_compiler_session_t *, const monad_compiler_source_t *,
    monad_compiler_diagnostic_set_t **, monad_compiler_environment_t **,
    MonadNativeImage **, const monad_compiler_native_import_t *, size_t, bool *,
    monad_error_t *);

static monad_status_t load_fail(monad_error_t *error, monad_status_t status,
                                const char *message) {
  if (error) {
    error->status = status;
    error->message = message;
    error->code = embed_status_diagnostic_code(status);
  }
  return status;
}

monad_status_t monad_load_source(monad_t *monad, const char *source_name,
                                 const char *source, size_t byte_count,
                                 monad_source_result_t **output,
                                 monad_error_t *error) {
  if (!output)
    return load_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                     "source result output is required");
  *output = NULL;
  if (!monad || !source_name || !source_name[0] || (!source && byte_count != 0))
    return load_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                     "Monad host, source name, and source bytes are required");

  monad_compiler_source_descriptor_t descriptor;
  monad_compiler_source_t *unit = NULL;
  monad_compiler_session_t *session = NULL;
  MonadNativeImage *image = NULL;
  monad_source_result_t *result = calloc(1, sizeof(*result));
  if (!result)
    return load_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                     "could not allocate source result");

  monad_compiler_source_descriptor_init(&descriptor);
  descriptor.name = source_name;
  descriptor.bytes = source;
  descriptor.byte_count = byte_count;
  descriptor.version = 1;

  monad_status_t status =
      monad_compiler_source_create(&descriptor, &unit, error);
  if (status == MONAD_OK)
    status = monad_compiler_session_create(&session, error);
  monad_compiler_native_import_t *imports = NULL;
  bool *imported = NULL;
  size_t import_count = 0;
  monad_binding_snapshot_t *binding_snapshot = NULL;
  if (status == MONAD_OK) {
    status = monad_runtime_snapshot_host_bindings(monad_thread_handle(monad),
                                                  &binding_snapshot, error);
    if (status == MONAD_OK) {
      size_t available = monad_binding_snapshot_count(binding_snapshot);
      imports = available ? calloc(available, sizeof(*imports)) : NULL;
      imported = available ? calloc(available, sizeof(*imported)) : NULL;
      if (available && (!imports || !imported))
        status = load_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                           "could not stage registered scalar imports");
      static const monad_abi_type_t parameter = MONAD_ABI_I64;
      monad_abi_signature_t expected;
      monad_abi_signature_init(&expected, MONAD_ABI_I64, &parameter, 1);
      for (size_t i = 0; status == MONAD_OK && i < available; i++) {
        const monad_binding_info_t *info =
            monad_binding_snapshot_at(binding_snapshot, i);
        if (!info || !info->signature ||
            !monad_abi_signature_equal(info->signature, &expected))
          continue;
        monad_native_import_t *lifetime = NULL;
        monad_native_address_t address = NULL;
        status =
            monad_runtime_resolve_native(monad_thread_handle(monad), info->name,
                                         &expected, &lifetime, &address, error);
        if (status == MONAD_OK)
          imports[import_count++] = (monad_compiler_native_import_t){
              .name = info->name,
              .arity = 1,
              .address = address,
              .lifetime = lifetime,
          };
      }
    }
  }
  if (status == MONAD_OK) {
    status = monad_compiler_analyze_native_source(
        session, unit, &result->diagnostics, &result->environment, &image,
        imports, import_count, imported, error);
  }
  for (size_t i = 0; i < import_count; i++)
    if (!image || !imported[i])
      monad_native_import_release(imports[i].lifetime);
  monad_binding_snapshot_release(binding_snapshot);
  free(imported);
  free(imports);
  monad_compiler_session_destroy(session);
  monad_compiler_source_destroy(unit);

  if (status != MONAD_OK) {
    monad_native_image_destroy(image);
    monad_source_result_destroy(result);
    return status;
  }

  if (monad_source_result_is_valid(result)) {
    size_t export_count = monad_native_image_count(image);
    monad_surface_native_export_t *exports =
        calloc(export_count, sizeof(*exports));
    if (export_count && !exports) {
      monad_native_image_destroy(image);
      monad_source_result_destroy(result);
      return load_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                       "could not stage native exports");
    }
    for (size_t i = 0; i < export_count; i++)
      exports[i] = (monad_surface_native_export_t){
          .name = monad_native_image_name(image, i),
          .address =
              (monad_native_address_t)monad_native_image_address(image, i),
          .docstring = monad_native_image_docstring(image, i),
          .signature = monad_native_image_signature(image, i),
          .qtt_fingerprint = monad_native_image_qtt_fingerprint(image, i),
      };
    status = capture_native_exports(result, image, error);
    if (status != MONAD_OK) {
      free(exports);
      monad_native_image_destroy(image);
      monad_source_result_destroy(result);
      return status;
    }
    status = monad_surface_publish_native_exports(
        monad, source_name, exports, export_count, image,
        monad_native_image_destroy, error);
    image = NULL;
    free(exports);
    if (status != MONAD_OK) {
      monad_source_result_destroy(result);
      return status;
    }
    result->published = 1;
  }

  *output = result;
  return MONAD_OK;
}

monad_status_t monad_load_string(monad_t *monad, const char *source_name,
                                 const char *source,
                                 monad_source_result_t **output,
                                 monad_error_t *error) {
  if (!output)
    return load_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                     "source result output is required");
  *output = NULL;
  if (!source)
    return load_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                     "source string is required");
  return monad_load_source(monad, source_name, source, strlen(source), output,
                           error);
}

monad_status_t monad_load_file(monad_t *monad, const char *path,
                               monad_source_result_t **output,
                               monad_error_t *error) {
  if (!output)
    return load_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                     "source result output is required");
  *output = NULL;
  if (!monad || !path || !path[0])
    return load_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                     "Monad host and source path are required");

  char *bytes = NULL;
  size_t byte_count = 0;
  monad_status_t status =
      surface_read_file_owned(path, &bytes, &byte_count, error);
  if (status == MONAD_OK)
    status = monad_load_source(monad, path, bytes, byte_count, output, error);
  free(bytes);
  return status;
}
