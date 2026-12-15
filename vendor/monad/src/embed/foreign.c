#define _POSIX_C_SOURCE 200809L
#include "include/monad/embed.h"
#include "runtime_internal.h"
#include "registry_internal.h"

#include <stdlib.h>
#include <string.h>

/*
 * Foreign type and object translation unit.  Host-defined types are
 * generative and nominal: payload projection requires exact type-handle
 * identity, ownership follows the QTT storage-capability distinction, and
 * final release invokes the host destructor exactly once.
 */


void monad_foreign_type_descriptor_init(
    monad_foreign_type_descriptor_t *descriptor) {
    if (!descriptor) return;
    memset(descriptor, 0, sizeof(*descriptor));
    descriptor->struct_size = (uint32_t)sizeof(*descriptor);
    descriptor->abi_version = MONAD_FOREIGN_TYPE_ABI_VERSION;
    descriptor->ownership = MONAD_FOREIGN_SHARED;
}

monad_status_t monad_runtime_register_foreign_type(
    monad_thread_t *thread, const monad_foreign_type_descriptor_t *descriptor,
    monad_foreign_type_t **type, monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !descriptor || !type || !descriptor->name ||
        !descriptor->name[0])
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread, named descriptor, and type output are required");
    *type = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "foreign type registration requires its attached thread");
    if (descriptor->struct_size < sizeof(*descriptor))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign type descriptor is smaller than required");
    if (descriptor->abi_version != MONAD_FOREIGN_TYPE_ABI_VERSION)
        return embed_fail(error, MONAD_ERROR_ABI_MISMATCH,
                    "foreign type descriptor ABI is not supported");
    if (descriptor->ownership != MONAD_FOREIGN_UNIQUE &&
        descriptor->ownership != MONAD_FOREIGN_SHARED)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign ownership must be unique or shared");

    monad_runtime_t *runtime = thread->runtime;
    monad_foreign_type_t *created = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*created));
    if (!created)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate foreign type");
    memset(created, 0, sizeof(*created));
    created->name = embed_allocator_copy_string(runtime, descriptor->name);
    created->docstring = embed_allocator_copy_string(runtime, descriptor->docstring);
    if (!created->name || (descriptor->docstring && !created->docstring)) {
        embed_runtime_deallocate(runtime, created->docstring);
        embed_runtime_deallocate(runtime, created->name);
        embed_runtime_deallocate(runtime, created);
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not copy foreign type metadata");
    }
    created->runtime = runtime;
    created->destroy = descriptor->destroy;
    created->destroy_context = descriptor->destroy_context;
    created->ownership = descriptor->ownership;
    created->executor = descriptor->executor;
    pthread_mutex_lock(&runtime->lock);
    for (monad_foreign_type_t *entry = runtime->foreign_types;
         entry; entry = entry->next) {
        if (strcmp(entry->name, descriptor->name) == 0) {
            pthread_mutex_unlock(&runtime->lock);
            embed_runtime_deallocate(runtime, created->docstring);
            embed_runtime_deallocate(runtime, created->name);
            embed_runtime_deallocate(runtime, created);
            return embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                        "foreign type name is already registered");
        }
    }
    created->next = runtime->foreign_types;
    created->identity.runtime = runtime->identity;
    created->identity.local = ++runtime->next_foreign_type_identity;
    runtime->foreign_types = created;
    runtime->binding_epoch++;
    pthread_mutex_unlock(&runtime->lock);
    *type = created;
    return MONAD_OK;
}

monad_status_t monad_foreign_type_release(monad_foreign_type_t *type,
                                          monad_error_t *error) {
    embed_clear_error(error);
    if (!type)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign type is required");
    monad_runtime_t *runtime = type->runtime;
    pthread_mutex_lock(&runtime->lock);
    if (type->live_objects != 0) {
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_BUSY,
                    "release every foreign object before its type");
    }
    monad_foreign_type_t **link = &runtime->foreign_types;
    while (*link && *link != type) link = &(*link)->next;
    if (!*link) {
        pthread_mutex_unlock(&runtime->lock);
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign type does not belong to its runtime");
    }
    *link = type->next;
    runtime->binding_epoch++;
    pthread_mutex_unlock(&runtime->lock);
    embed_runtime_deallocate(runtime, type->docstring);
    embed_runtime_deallocate(runtime, type->name);
    embed_runtime_deallocate(runtime, type);
    return MONAD_OK;
}

monad_status_t monad_foreign_type_identity(
    const monad_foreign_type_t *type,
    monad_foreign_type_identity_t *identity, monad_error_t *error) {
    embed_clear_error(error);
    if (!type || !identity)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign type and identity output are required");
    *identity = type->identity;
    return MONAD_OK;
}

int monad_foreign_type_identity_equal(monad_foreign_type_identity_t left,
                                      monad_foreign_type_identity_t right) {
    return left.runtime != 0 && left.local != 0 &&
           left.runtime == right.runtime && left.local == right.local;
}

monad_status_t monad_foreign_object_create(
    monad_foreign_type_t *type, void *payload,
    monad_foreign_object_t **object, monad_error_t *error) {
    embed_clear_error(error);
    if (!type || !object)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign type and object output are required");
    *object = NULL;
    monad_runtime_t *runtime = type->runtime;
    monad_foreign_object_t *created = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*created));
    if (!created)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate foreign object");
    created->type = type;
    created->payload = payload;
    created->references = 1;
    pthread_mutex_lock(&runtime->lock);
    type->live_objects++;
    pthread_mutex_unlock(&runtime->lock);
    *object = created;
    return MONAD_OK;
}

monad_status_t monad_foreign_object_retain(monad_foreign_object_t *object,
                                           monad_error_t *error) {
    embed_clear_error(error);
    if (!object)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "foreign object is required");
    if (object->type->ownership == MONAD_FOREIGN_UNIQUE)
        return embed_fail(error, MONAD_ERROR_OWNERSHIP_VIOLATION,
                    "a unique foreign object cannot be retained");
    __atomic_add_fetch(&object->references, 1, __ATOMIC_RELAXED);
    return MONAD_OK;
}

void monad_foreign_object_retain_shared(monad_foreign_object_t *object) {
    __atomic_add_fetch(&object->references, 1, __ATOMIC_RELAXED);
}

static void foreign_object_finalize(void *context) {
    monad_foreign_object_t *object = context;
    monad_foreign_type_t *type = object->type;
    monad_runtime_t *runtime = type->runtime;
    /* Keep live_objects nonzero during the host callback. This pins the type,
     * its callback, and callback context without invoking host code under the
     * runtime lock. */
    if (type->destroy) type->destroy(object->payload, type->destroy_context);
    pthread_mutex_lock(&runtime->lock);
    type->live_objects--;
    pthread_mutex_unlock(&runtime->lock);
    embed_runtime_deallocate(runtime, object);
}

void monad_foreign_object_release(monad_foreign_object_t *object) {
    if (!object) return;
    if (__atomic_sub_fetch(&object->references, 1, __ATOMIC_ACQ_REL) != 0)
        return;
    monad_foreign_type_t *type = object->type;
    if (type->executor.schedule) {
        type->executor.schedule(type->executor.context,
                                foreign_object_finalize, object);
        return;
    }
    foreign_object_finalize(object);
}

monad_status_t monad_foreign_object_payload(
    const monad_foreign_object_t *object,
    const monad_foreign_type_t *expected_type, void **payload,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!object || !expected_type || !payload)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "object, expected type, and payload output are required");
    *payload = NULL;
    if (object->type != expected_type)
        return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                    "foreign object has a different nominal type");
    *payload = object->payload;
    return MONAD_OK;
}
