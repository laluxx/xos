#define _POSIX_C_SOURCE 200809L
#include "include/monad/embed.h"
#include "registry_internal.h"
#include "runtime_internal.h"

#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * Runtime lifecycle translation unit of the embedding subsystem.  See
 * embed.c history in this directory for the design references (Guile
 * initialization, Lua protected calls, CPython stable ABI and thread
 * attachment, Julia cfunction entrypoints, LLVM ORCv2) that motivate the
 * opaque-handle, thread-affine, protected-boundary architecture.
 */

/* A process-local generative stamp, not a structural or persistent hash. */
static uint64_t next_runtime_identity;

static void *default_allocate(void *context, size_t size) {
  (void)context;
  return malloc(size);
}

static void default_deallocate(void *context, void *pointer) {
  (void)context;
  free(pointer);
}

/* Host deallocators are never invoked with NULL, so injected allocators need
 * no NULL tolerance. This guard is the single place that upholds the rule. */
void embed_runtime_deallocate(monad_runtime_t *runtime, void *pointer) {
  if (pointer)
    runtime->allocator.deallocate(runtime->allocator.context, pointer);
}

monad_status_t embed_fail(monad_error_t *error, monad_status_t status,
                          const char *message) {
  if (error) {
    error->status = status;
    error->message = message;
    error->code = embed_status_diagnostic_code(status);
  }
  return status;
}

void embed_clear_error(monad_error_t *error) {
  if (error) {
    error->status = MONAD_OK;
    error->message = NULL;
    error->code = NULL;
  }
}

char *embed_allocator_copy_string(monad_runtime_t *runtime,
                                  const char *source) {
  if (!source)
    return NULL;
  size_t size = strlen(source) + 1;
  char *copy = runtime->allocator.allocate(runtime->allocator.context, size);
  if (copy)
    memcpy(copy, source, size);
  return copy;
}

uint64_t embed_hash_mix(uint64_t value) {
  value ^= value >> 30;
  value *= UINT64_C(0xbf58476d1ce4e5b9);
  value ^= value >> 27;
  value *= UINT64_C(0x94d049bb133111eb);
  value ^= value >> 31;
  return value;
}

static uint64_t hash_bytes(const char *bytes, size_t byte_count) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (size_t i = 0; i < byte_count; i++) {
    hash ^= (unsigned char)bytes[i];
    hash *= UINT64_C(1099511628211);
  }
  return embed_hash_mix(hash ^ (uint64_t)byte_count);
}

uint64_t embed_hash_string(const char *text) {
  return hash_bytes(text, strlen(text));
}

const char *monad_status_name(monad_status_t status) {
  switch (status) {
  case MONAD_OK:
    return "ok";
  case MONAD_ERROR_INVALID_ARGUMENT:
    return "invalid argument";
  case MONAD_ERROR_OUT_OF_MEMORY:
    return "out of memory";
  case MONAD_ERROR_ABI_MISMATCH:
    return "ABI mismatch";
  case MONAD_ERROR_BUSY:
    return "busy";
  case MONAD_ERROR_WRONG_THREAD:
    return "wrong thread";
  case MONAD_ERROR_NOT_FOUND:
    return "not found";
  case MONAD_ERROR_SIGNATURE_MISMATCH:
    return "signature mismatch";
  case MONAD_ERROR_CERTIFICATE_MISMATCH:
    return "certificate mismatch";
  case MONAD_ERROR_ALREADY_EXISTS:
    return "already exists";
  case MONAD_ERROR_TYPE_MISMATCH:
    return "type mismatch";
  case MONAD_ERROR_OWNERSHIP_VIOLATION:
    return "ownership violation";
  case MONAD_ERROR_IO:
    return "I/O error";
  case MONAD_ERROR_INTERNAL:
    return "internal error";
  }
  return "unknown status";
}

void monad_abi_signature_init(monad_abi_signature_t *signature,
                              monad_abi_type_t result,
                              const monad_abi_type_t *parameters,
                              size_t parameter_count) {
  if (!signature)
    return;
  *signature = (monad_abi_signature_t){
      .struct_size = (uint32_t)sizeof(*signature),
      .abi_version = MONAD_NATIVE_ABI_VERSION,
      .calling_convention = MONAD_ABI_C,
      .result = result,
      .parameters = parameters,
      .parameter_count = parameter_count,
  };
}

void monad_module_descriptor_init(monad_module_descriptor_t *descriptor) {
  if (!descriptor)
    return;
  memset(descriptor, 0, sizeof(*descriptor));
  descriptor->struct_size = (uint32_t)sizeof(*descriptor);
  descriptor->abi_version = MONAD_MODULE_ABI_VERSION;
}

void monad_runtime_config_init(monad_runtime_config_t *config) {
  if (!config)
    return;
  config->struct_size = (uint32_t)sizeof(*config);
  config->abi_version = MONAD_EMBED_ABI_VERSION;
  config->allocator.context = NULL;
  config->allocator.allocate = default_allocate;
  config->allocator.deallocate = default_deallocate;
}

monad_status_t monad_runtime_create(const monad_runtime_config_t *config,
                                    monad_runtime_t **runtime,
                                    monad_error_t *error) {
  embed_clear_error(error);
  if (!config || !runtime)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "config and runtime output are required");
  *runtime = NULL;
  if (config->struct_size < sizeof(monad_runtime_config_t))
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "runtime config is smaller than this ABI requires");
  if (config->abi_version != MONAD_EMBED_ABI_VERSION)
    return embed_fail(error, MONAD_ERROR_ABI_MISMATCH,
                      "requested embedding ABI is not supported");
  if (!config->allocator.allocate || !config->allocator.deallocate)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "allocator callbacks must be provided as a pair");

  monad_runtime_t *created =
      config->allocator.allocate(config->allocator.context, sizeof(*created));
  if (!created)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate the Monad runtime");
  created->allocator = config->allocator;
  created->attached_threads = 0;
  created->loaded_modules = 0;
  created->object_spaces = 0;
  created->native_registrations = NULL;
  created->retired_native_registrations = NULL;
  created->variables = NULL;
  created->binding_slots = NULL;
  created->binding_capacity = 0;
  created->binding_count = 0;
  created->foreign_types = NULL;
  created->module_initializations = NULL;
  created->binding_epoch = 0;
  created->identity =
      __atomic_add_fetch(&next_runtime_identity, UINT64_C(1), __ATOMIC_RELAXED);
  created->next_foreign_type_identity = 0;
  if (pthread_mutex_init(&created->lock, NULL) != 0) {
    created->allocator.deallocate(created->allocator.context, created);
    return embed_fail(error, MONAD_ERROR_INTERNAL,
                      "could not initialize the runtime lock");
  }
  if (pthread_rwlock_init(&created->binding_lock, NULL) != 0) {
    pthread_mutex_destroy(&created->lock);
    created->allocator.deallocate(created->allocator.context, created);
    return embed_fail(error, MONAD_ERROR_INTERNAL,
                      "could not initialize the native binding lock");
  }
  *runtime = created;
  return MONAD_OK;
}

monad_status_t monad_runtime_destroy(monad_runtime_t *runtime,
                                     monad_error_t *error) {
  embed_clear_error(error);
  if (!runtime)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "runtime is required");
  pthread_mutex_lock(&runtime->lock);
  if (runtime->attached_threads != 0 || runtime->loaded_modules != 0 ||
      runtime->object_spaces != 0 || runtime->native_registrations != NULL ||
      runtime->retired_native_registrations != NULL ||
      runtime->variables != NULL || runtime->binding_count != 0 ||
      runtime->foreign_types != NULL) {
    pthread_mutex_unlock(&runtime->lock);
    return embed_fail(error, MONAD_ERROR_BUSY,
                      "detach every thread before destroying the runtime");
  }
  struct monad_module_initialization *initialization =
      runtime->module_initializations;
  runtime->module_initializations = NULL;
  pthread_mutex_unlock(&runtime->lock);
  pthread_rwlock_destroy(&runtime->binding_lock);
  pthread_mutex_destroy(&runtime->lock);
  embed_runtime_deallocate(runtime, runtime->binding_slots);
  while (initialization) {
    struct monad_module_initialization *next = initialization->next;
    pthread_cond_destroy(&initialization->ready);
    embed_runtime_deallocate(runtime, initialization->name);
    embed_runtime_deallocate(runtime, initialization);
    initialization = next;
  }
  monad_allocator_t allocator = runtime->allocator;
  allocator.deallocate(allocator.context, runtime);
  return MONAD_OK;
}

monad_status_t monad_thread_attach(monad_runtime_t *runtime,
                                   monad_thread_t **thread,
                                   monad_error_t *error) {
  embed_clear_error(error);
  if (!runtime || !thread)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "runtime and thread output are required");
  *thread = NULL;
  monad_thread_t *attached = runtime->allocator.allocate(
      runtime->allocator.context, sizeof(*attached));
  if (!attached)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate the thread attachment");
  attached->runtime = runtime;
  attached->owner = pthread_self();
  pthread_mutex_lock(&runtime->lock);
  runtime->attached_threads++;
  pthread_mutex_unlock(&runtime->lock);
  *thread = attached;
  return MONAD_OK;
}

monad_status_t monad_thread_detach(monad_thread_t *thread,
                                   monad_error_t *error) {
  embed_clear_error(error);
  if (!thread)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "thread attachment is required");
  if (!pthread_equal(thread->owner, pthread_self()))
    return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                      "a thread attachment must be detached by its owner");
  monad_runtime_t *runtime = thread->runtime;
  pthread_mutex_lock(&runtime->lock);
  runtime->attached_threads--;
  pthread_mutex_unlock(&runtime->lock);
  embed_runtime_deallocate(runtime, thread);
  return MONAD_OK;
}

monad_runtime_t *monad_thread_runtime(monad_thread_t *thread) {
  if (!thread || !pthread_equal(thread->owner, pthread_self()))
    return NULL;
  return thread->runtime;
}
