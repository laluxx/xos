#define _POSIX_C_SOURCE 200809L
#include "include/monad/embed.h"
#include "runtime_internal.h"
#include "registry_internal.h"
#include "value_internal.h"
#include "object_space_internal.h"

#include <stdlib.h>
#include <string.h>

/*
 * Object space translation unit.  The dynamic editor value space lives
 * beside (not inside) the native ABI registry: an editor needs
 * Scheme/Lisp-shaped control values, while compiled Monad code never pays a
 * boxed-value tax on its hot path.
 */


monad_status_t embed_object_space_check(
    monad_object_space_t *space, monad_error_t *error) {
    if (!space)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "object space is required");
    if (!pthread_equal(space->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "object space used from a thread other than its owner");
    return MONAD_OK;
}

void *embed_space_allocate(monad_object_space_t *space, size_t size) {
    return space->runtime->allocator.allocate(
        space->runtime->allocator.context, size);
}

void embed_space_deallocate(monad_object_space_t *space, void *pointer) {
    if (pointer)
        space->runtime->allocator.deallocate(
            space->runtime->allocator.context, pointer);
}

char *embed_space_copy_bytes(
    monad_object_space_t *space, const char *bytes, size_t byte_count) {
    if (byte_count == SIZE_MAX) return NULL;
    char *copy = embed_space_allocate(space, byte_count + 1);
    if (!copy) return NULL;
    if (byte_count) memcpy(copy, bytes, byte_count);
    copy[byte_count] = '\0';
    return copy;
}

char *embed_space_copy_string(monad_object_space_t *space, const char *text) {
    return text ? embed_space_copy_bytes(space, text, strlen(text)) : NULL;
}

/* Object-space names are immutable and never deleted before space teardown, so
 * compact open-addressed indexes are a better fit than linked-list lookup.
 * Entries themselves remain stable allocations; table growth only moves entry
 * pointers, preserving every public binding/value handle. */
uint64_t embed_dynamic_hash_host_ref(
    const char *type_name, const void *pointer, uint64_t generation) {
    uint64_t hash = embed_hash_string(type_name);
    hash ^= embed_hash_mix((uint64_t)(uintptr_t)pointer);
    hash ^= embed_hash_mix(generation + UINT64_C(0x9e3779b97f4a7c15));
    return embed_hash_mix(hash);
}

static int dynamic_index_needs_growth(size_t capacity, size_t count) {
    if (!capacity) return 1;
    /* Grow before the insertion that would exceed a 75% load factor. */
    return count >= capacity - capacity / 4;
}

static size_t dynamic_index_next_capacity(size_t capacity) {
    if (!capacity) return 16;
    if (capacity > SIZE_MAX / 2) return 0;
    return capacity * 2;
}

monad_status_t embed_symbol_index_reserve(
    monad_object_space_t *space, monad_error_t *error) {
    if (!dynamic_index_needs_growth(space->symbol_capacity, space->symbol_count))
        return MONAD_OK;
    size_t capacity = dynamic_index_next_capacity(space->symbol_capacity);
    if (!capacity || capacity > SIZE_MAX / sizeof(*space->symbol_slots))
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "symbol index is too large");
    monad_symbol_entry_t **slots = embed_space_allocate(
        space, capacity * sizeof(*slots));
    if (!slots)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not grow symbol index");
    memset(slots, 0, capacity * sizeof(*slots));
    size_t mask = capacity - 1;
    for (monad_symbol_entry_t *entry = space->symbols; entry; entry = entry->next) {
        size_t index = (size_t)entry->hash & mask;
        while (slots[index]) index = (index + 1) & mask;
        slots[index] = entry;
    }
    embed_space_deallocate(space, space->symbol_slots);
    space->symbol_slots = slots;
    space->symbol_capacity = capacity;
    return MONAD_OK;
}

monad_symbol_entry_t *embed_symbol_index_find(
    monad_object_space_t *space, const char *name, uint64_t hash) {
    if (!space->symbol_capacity) return NULL;
    size_t mask = space->symbol_capacity - 1;
    size_t index = (size_t)hash & mask;
    for (;;) {
        monad_symbol_entry_t *entry = space->symbol_slots[index];
        if (!entry) return NULL;
        if (entry->hash == hash &&
            strcmp(entry->value->as.text.bytes, name) == 0)
            return entry;
        index = (index + 1) & mask;
    }
}

void embed_symbol_index_insert(
    monad_object_space_t *space, monad_symbol_entry_t *entry) {
    size_t mask = space->symbol_capacity - 1;
    size_t index = (size_t)entry->hash & mask;
    while (space->symbol_slots[index]) index = (index + 1) & mask;
    space->symbol_slots[index] = entry;
    space->symbol_count++;
}

monad_status_t embed_host_ref_index_reserve(
    monad_object_space_t *space, monad_error_t *error) {
    if (!dynamic_index_needs_growth(
            space->host_ref_capacity, space->host_ref_count))
        return MONAD_OK;
    size_t capacity = dynamic_index_next_capacity(space->host_ref_capacity);
    if (!capacity || capacity > SIZE_MAX / sizeof(*space->host_ref_slots))
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "host-reference index is too large");
    monad_host_ref_entry_t **slots = embed_space_allocate(
        space, capacity * sizeof(*slots));
    if (!slots)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not grow host-reference index");
    memset(slots, 0, capacity * sizeof(*slots));
    size_t mask = capacity - 1;
    for (monad_host_ref_entry_t *entry = space->host_refs;
         entry; entry = entry->next) {
        size_t index = (size_t)entry->hash & mask;
        while (slots[index]) index = (index + 1) & mask;
        slots[index] = entry;
    }
    embed_space_deallocate(space, space->host_ref_slots);
    space->host_ref_slots = slots;
    space->host_ref_capacity = capacity;
    return MONAD_OK;
}

monad_host_ref_entry_t *embed_host_ref_index_find(
    monad_object_space_t *space, const char *type_name, void *pointer,
    uint64_t generation, uint64_t hash) {
    if (!space->host_ref_capacity) return NULL;
    size_t mask = space->host_ref_capacity - 1;
    size_t index = (size_t)hash & mask;
    for (;;) {
        monad_host_ref_entry_t *entry = space->host_ref_slots[index];
        if (!entry) return NULL;
        monad_value_t *value = entry->value;
        const struct monad_value_host_ref_data *host_ref =
            embed_value_host_ref_data_const(value);
        if (entry->hash == hash && host_ref->pointer == pointer &&
            host_ref->generation == generation &&
            strcmp(host_ref->type_name, type_name) == 0)
            return entry;
        index = (index + 1) & mask;
    }
}

void embed_host_ref_index_insert(
    monad_object_space_t *space, monad_host_ref_entry_t *entry) {
    size_t mask = space->host_ref_capacity - 1;
    size_t index = (size_t)entry->hash & mask;
    while (space->host_ref_slots[index]) index = (index + 1) & mask;
    space->host_ref_slots[index] = entry;
    space->host_ref_count++;
}

static monad_status_t binding_index_reserve(
    monad_object_space_t *space, monad_error_t *error) {
    if (!dynamic_index_needs_growth(space->binding_capacity, space->binding_count))
        return MONAD_OK;
    size_t capacity = dynamic_index_next_capacity(space->binding_capacity);
    if (!capacity || capacity > SIZE_MAX / sizeof(*space->binding_slots))
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "dynamic binding index is too large");
    monad_dynamic_binding_t **slots = embed_space_allocate(
        space, capacity * sizeof(*slots));
    if (!slots)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not grow dynamic binding index");
    memset(slots, 0, capacity * sizeof(*slots));
    size_t mask = capacity - 1;
    for (monad_dynamic_binding_t *entry = space->bindings;
         entry; entry = entry->next) {
        size_t index = (size_t)entry->name_hash & mask;
        while (slots[index]) index = (index + 1) & mask;
        slots[index] = entry;
    }
    embed_space_deallocate(space, space->binding_slots);
    space->binding_slots = slots;
    space->binding_capacity = capacity;
    return MONAD_OK;
}

static monad_dynamic_binding_t *binding_index_find_hash(
    monad_object_space_t *space, const char *name, uint64_t hash) {
    if (!space->binding_capacity) return NULL;
    size_t mask = space->binding_capacity - 1;
    size_t index = (size_t)hash & mask;
    for (;;) {
        monad_dynamic_binding_t *entry = space->binding_slots[index];
        if (!entry) return NULL;
        if (entry->name_hash == hash && strcmp(entry->name, name) == 0)
            return entry;
        index = (index + 1) & mask;
    }
}

static void binding_index_insert(
    monad_object_space_t *space, monad_dynamic_binding_t *entry) {
    size_t mask = space->binding_capacity - 1;
    size_t index = (size_t)entry->name_hash & mask;
    while (space->binding_slots[index]) index = (index + 1) & mask;
    space->binding_slots[index] = entry;
    space->binding_count++;
}


monad_status_t monad_object_space_create(
    monad_thread_t *thread, monad_object_space_t **output,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!thread || !output)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "thread and object-space output are required");
    *output = NULL;
    if (!pthread_equal(thread->owner, pthread_self()))
        return embed_fail(error, MONAD_ERROR_WRONG_THREAD,
                    "object space must be created on the attached thread");
    monad_runtime_t *runtime = thread->runtime;
    monad_object_space_t *space = runtime->allocator.allocate(
        runtime->allocator.context, sizeof(*space));
    if (!space)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate dynamic object space");
    memset(space, 0, sizeof(*space));
    space->runtime = runtime;
    space->owner = pthread_self();
    if (pthread_mutex_init(&space->lock, NULL) != 0) {
        embed_runtime_deallocate(runtime, space);
        return embed_fail(error, MONAD_ERROR_INTERNAL,
                    "could not initialize dynamic object-space lock");
    }
    space->nil_value = embed_value_make_root_scalar(space, MONAD_VALUE_NIL, 0);
    space->false_value = embed_value_make_root_scalar(space, MONAD_VALUE_BOOL, 0);
    space->true_value = embed_value_make_root_scalar(space, MONAD_VALUE_BOOL, 1);
    if (!space->nil_value || !space->false_value || !space->true_value) {
        struct monad_value_node *node = space->values;
        while (node) {
            struct monad_value_node *next = node->next;
            monad_value_t *value = &node->value;
            switch (value->kind) {
            case MONAD_VALUE_STRING:
            case MONAD_VALUE_SYMBOL: embed_space_deallocate(space, value->as.text.bytes); break;
            default: break;
            }
            embed_space_deallocate(space, node);
            node = next;
        }
        struct monad_cons_slab *slab = space->cons_slabs;
        while (slab) {
            struct monad_cons_slab *next = slab->next;
            embed_space_deallocate(space, slab);
            slab = next;
        }
        embed_space_deallocate(space, space->cons_slab_index);
        pthread_mutex_destroy(&space->lock);
        embed_runtime_deallocate(runtime, space);
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate dynamic singleton values");
    }
    pthread_mutex_lock(&runtime->lock);
    runtime->object_spaces++;
    pthread_mutex_unlock(&runtime->lock);
    *output = space;
    return MONAD_OK;
}

monad_status_t monad_object_space_destroy(
    monad_object_space_t *space, monad_error_t *error) {
    embed_clear_error(error);
    monad_status_t checked = embed_object_space_check(space, error);
    if (checked != MONAD_OK) return checked;
    pthread_mutex_lock(&space->lock);
    for (struct monad_value_node *node = space->values; node; node = node->next) {
        monad_value_t *value = &node->value;
        if (value->references != value->internal_references) {
            pthread_mutex_unlock(&space->lock);
            return embed_fail(error, MONAD_ERROR_BUSY,
                        "release every dynamic value before destroying its object space");
        }
    }
    for (struct monad_cons_slab *slab = space->cons_slabs; slab; slab = slab->next) {
        for (size_t i = 0; i < MONAD_CONS_SLAB_CAPACITY; ++i) {
            monad_value_t *value = &slab->values[i];
            if (value->references &&
                value->references != value->internal_references) {
                pthread_mutex_unlock(&space->lock);
                return embed_fail(error, MONAD_ERROR_BUSY,
                            "release every dynamic value before destroying its object space");
            }
        }
    }
    monad_dynamic_binding_t *binding = space->bindings;
    while (binding) {
        monad_dynamic_binding_t *next = binding->next;
        embed_space_deallocate(space, binding->name);
        embed_space_deallocate(space, binding->docstring);
        embed_space_deallocate(space, binding);
        binding = next;
    }
    monad_symbol_entry_t *symbol = space->symbols;
    while (symbol) {
        monad_symbol_entry_t *next = symbol->next;
        embed_space_deallocate(space, symbol);
        symbol = next;
    }
    embed_space_deallocate(space, space->symbol_slots);
    monad_host_ref_entry_t *host_ref = space->host_refs;
    while (host_ref) {
        monad_host_ref_entry_t *next = host_ref->next;
        embed_space_deallocate(space, host_ref);
        host_ref = next;
    }
    embed_space_deallocate(space, space->host_ref_slots);
    embed_space_deallocate(space, space->binding_slots);
    struct monad_value_node *node = space->values;
    while (node) {
        struct monad_value_node *next = node->next;
        monad_value_t *value = &node->value;
        switch (value->kind) {
        case MONAD_VALUE_STRING:
        case MONAD_VALUE_SYMBOL:
            embed_space_deallocate(space, value->as.text.bytes);
            break;
        case MONAD_VALUE_HOST_REF:
            embed_space_deallocate(
                space, embed_value_host_ref_data(value)->type_name);
            break;
        case MONAD_VALUE_PROCEDURE:
            embed_space_deallocate(
                space, embed_value_procedure_data(value)->name);
            embed_space_deallocate(
                space, embed_value_procedure_data(value)->docstring);
            break;
        default:
            break;
        }
        embed_space_deallocate(space, node);
        node = next;
    }
    struct monad_cons_slab *slab = space->cons_slabs;
    while (slab) {
        struct monad_cons_slab *next = slab->next;
        embed_space_deallocate(space, slab);
        slab = next;
    }
    embed_space_deallocate(space, space->cons_slab_index);
    pthread_mutex_unlock(&space->lock);
    pthread_mutex_destroy(&space->lock);
    monad_runtime_t *runtime = space->runtime;
    embed_runtime_deallocate(runtime, space);
    pthread_mutex_lock(&runtime->lock);
    runtime->object_spaces--;
    pthread_mutex_unlock(&runtime->lock);
    return MONAD_OK;
}


static monad_dynamic_binding_t *dynamic_find_binding_unchecked(
    monad_object_space_t *space, const char *name) {
    uint64_t hash = embed_hash_string(name);
    return binding_index_find_hash(space, name, hash);
}

static monad_status_t dynamic_get_or_create_binding(
    monad_object_space_t *space, const char *name, const char *docstring,
    monad_dynamic_binding_t **output, monad_error_t *error) {
    uint64_t hash = embed_hash_string(name);
    monad_dynamic_binding_t *binding =
        binding_index_find_hash(space, name, hash);
    if (binding) { *output = binding; return MONAD_OK; }
    monad_status_t status = binding_index_reserve(space, error);
    if (status != MONAD_OK) return status;
    binding = embed_space_allocate(space, sizeof(*binding));
    if (!binding)
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not allocate dynamic binding");
    memset(binding, 0, sizeof(*binding));
    binding->space = space;
    binding->name = embed_space_copy_string(space, name);
    binding->docstring = embed_space_copy_string(space, docstring ? docstring : "");
    if (!binding->name || !binding->docstring) {
        embed_space_deallocate(space, binding->name);
        embed_space_deallocate(space, binding->docstring);
        embed_space_deallocate(space, binding);
        return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                    "could not copy dynamic binding metadata");
    }
    binding->generation = 1;
    binding->name_hash = hash;
    binding->next = space->bindings;
    space->bindings = binding;
    binding_index_insert(space, binding);
    *output = binding;
    return MONAD_OK;
}

monad_status_t monad_dynamic_define(
    monad_object_space_t *space, const char *name, monad_value_t *initial_value,
    const char *docstring, monad_dynamic_binding_t **output,
    monad_error_t *error) {
    embed_clear_error(error);
    if (output) *output = NULL;
    monad_status_t status = embed_object_space_check(space, error);
    if (status != MONAD_OK) return status;
    if (!name || !name[0] ||
        !embed_value_belongs_to_space(initial_value, space))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding name and same-space initial value are required");
    monad_dynamic_binding_t *binding = NULL;
    status = dynamic_get_or_create_binding(space, name, docstring, &binding, error);
    if (status != MONAD_OK) return status;
    if (binding->has_value)
        return embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                    "dynamic value cell is already bound");
    if (embed_value_is_immediate(initial_value)) {
        binding->i64_value = embed_value_i64(initial_value);
        binding->has_i64_value = 1;
    } else {
        binding->value = initial_value;
        embed_value_retain_internal(initial_value);
    }
    binding->has_value = 1;
    if (output) *output = binding;
    return MONAD_OK;
}

monad_status_t monad_dynamic_define_procedure(
    monad_object_space_t *space,
    const monad_dynamic_procedure_descriptor_t *descriptor,
    monad_dynamic_binding_t **output, monad_error_t *error) {
    embed_clear_error(error);
    if (output) *output = NULL;
    if (!descriptor || !descriptor->name || !descriptor->name[0])
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "named procedure descriptor is required");
    monad_value_t *procedure = NULL;
    monad_status_t status = monad_value_make_procedure(
        space, descriptor, &procedure, error);
    if (status != MONAD_OK) return status;
    monad_dynamic_binding_t *binding = NULL;
    status = dynamic_get_or_create_binding(
        space, descriptor->name, descriptor->docstring, &binding, error);
    if (status == MONAD_OK && binding->has_function)
        status = embed_fail(error, MONAD_ERROR_ALREADY_EXISTS,
                      "dynamic function cell is already bound");
    if (status == MONAD_OK) {
        binding->function = procedure;
        binding->has_function = 1;
        embed_value_retain_internal(procedure);
        if (output) *output = binding;
    }
    monad_value_release(procedure);
    return status;
}

monad_status_t monad_dynamic_find(
    monad_object_space_t *space, const char *name,
    monad_dynamic_binding_t **output, monad_error_t *error) {
    embed_clear_error(error);
    monad_status_t status = embed_object_space_check(space, error);
    if (status != MONAD_OK) return status;
    if (!name || !output)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding name and output are required");
    *output = dynamic_find_binding_unchecked(space, name);
    return *output ? MONAD_OK
                   : embed_fail(error, MONAD_ERROR_NOT_FOUND,
                          "dynamic binding was not found");
}

monad_status_t monad_dynamic_binding_get(
    const monad_dynamic_binding_t *binding, monad_value_t **output,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!binding || !output)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding and value output are required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;
    if (!binding->has_value)
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "dynamic value cell is unbound");
    if (binding->has_i64_value)
        return monad_value_make_i64(binding->space, binding->i64_value,
                                    output, error);
    monad_value_retain(binding->value);
    *output = binding->value;
    return MONAD_OK;
}

monad_status_t monad_dynamic_binding_get_i64(
    const monad_dynamic_binding_t *binding, int64_t *output,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!binding || !output)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding and i64 output are required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;
    if (!binding->has_value)
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "dynamic value cell is unbound");
    if (binding->has_i64_value) {
        *output = binding->i64_value;
        return MONAD_OK;
    }
    if (embed_value_kind(binding->value) != MONAD_VALUE_I64)
        return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                    "dynamic value cell does not contain an i64");
    *output = embed_value_i64(binding->value);
    return MONAD_OK;
}

monad_status_t monad_dynamic_binding_borrow_i64(
    monad_dynamic_binding_t *binding,
    monad_dynamic_i64_ref_t *reference, monad_error_t *error) {
    embed_clear_error(error);
    if (reference) *reference = (monad_dynamic_i64_ref_t){0};
    if (!binding || !reference)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding and i64 reference output are required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;
    if (!binding->has_value)
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "dynamic value cell is unbound");
    if (!binding->has_i64_value)
        return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                    "dynamic value cell has no raw i64 slot");
    *reference = (monad_dynamic_i64_ref_t){
        ._value = &binding->i64_value,
        ._generation = &binding->generation,
        ._observed_generation = binding->generation,
    };
    return MONAD_OK;
}

monad_status_t monad_dynamic_binding_set_i64(
    monad_dynamic_binding_t *binding, int64_t number,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!binding)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "dynamic binding is required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;

    if (!monad_value_i64_immediate(number)) {
        monad_value_t *value = NULL;
        status = monad_value_make_i64(binding->space, number, &value, error);
        if (status != MONAD_OK) return status;
        status = monad_dynamic_binding_set(binding, value, error);
        monad_value_release(value);
        return status;
    }
    monad_value_t *old = binding->has_value && !binding->has_i64_value
        ? binding->value : NULL;
    binding->value = NULL;
    binding->i64_value = number;
    binding->has_i64_value = 1;
    binding->has_value = 1;
    binding->generation++;
    embed_value_release_internal(old);
    return MONAD_OK;
}

monad_status_t monad_dynamic_binding_set(
    monad_dynamic_binding_t *binding, monad_value_t *value,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!binding || !embed_value_belongs_to_space(value, binding->space))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding and same-space value are required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;
    monad_value_t *old = binding->has_value && !binding->has_i64_value
        ? binding->value : NULL;
    if (embed_value_is_immediate(value)) {
        binding->value = NULL;
        binding->i64_value = embed_value_i64(value);
        binding->has_i64_value = 1;
    } else {
        embed_value_retain_internal(value);
        binding->value = value;
        binding->has_i64_value = 0;
    }
    binding->has_value = 1;
    binding->generation++;
    embed_value_release_internal(old);
    return MONAD_OK;
}

monad_status_t monad_dynamic_binding_get_function(
    const monad_dynamic_binding_t *binding, monad_value_t **output,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!binding || !output)
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding and function output are required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;
    if (!binding->has_function)
        return embed_fail(error, MONAD_ERROR_NOT_FOUND,
                    "dynamic function cell is unbound");
    monad_value_retain(binding->function);
    *output = binding->function;
    return MONAD_OK;
}

monad_status_t monad_dynamic_binding_set_function(
    monad_dynamic_binding_t *binding, monad_value_t *procedure,
    monad_error_t *error) {
    embed_clear_error(error);
    if (!binding || !embed_value_belongs_to_space(procedure, binding->space))
        return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                    "binding and same-space procedure are required");
    monad_status_t status = embed_object_space_check(binding->space, error);
    if (status != MONAD_OK) return status;
    if (embed_value_kind(procedure) != MONAD_VALUE_PROCEDURE)
        return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                    "function cell requires a procedure value");
    embed_value_retain_internal(procedure);
    monad_value_t *old = binding->has_function ? binding->function : NULL;
    binding->function = procedure;
    binding->has_function = 1;
    binding->generation++;
    embed_value_release_internal(old);
    return MONAD_OK;
}

int monad_dynamic_binding_is_bound(const monad_dynamic_binding_t *binding) {
    return binding && binding->has_value;
}

int monad_dynamic_binding_is_function_bound(
    const monad_dynamic_binding_t *binding) {
    return binding && binding->has_function;
}

monad_status_t monad_dynamic_call_named(
    monad_object_space_t *space, const char *name, size_t argc,
    monad_value_t *const *argv, monad_value_t **result, monad_error_t *error) {
    monad_dynamic_binding_t *binding = NULL;
    monad_status_t status = monad_dynamic_find(space, name, &binding, error);
    if (status != MONAD_OK) return status;
    monad_value_t *procedure = NULL;
    status = monad_dynamic_binding_get_function(binding, &procedure, error);
    if (status != MONAD_OK) return status;
    status = monad_value_call(space, procedure, argc, argv, result, error);
    monad_value_release(procedure);
    return status;
}

monad_status_t monad_dynamic_run_hook(
    monad_object_space_t *space, const char *name, size_t argc,
    monad_value_t *const *argv, monad_error_t *error) {
    embed_clear_error(error);
    monad_dynamic_binding_t *binding = NULL;
    monad_status_t status = monad_dynamic_find(space, name, &binding, error);
    if (status == MONAD_ERROR_NOT_FOUND) { embed_clear_error(error); return MONAD_OK; }
    if (status != MONAD_OK) return status;
    if (!binding->has_value) return MONAD_OK;
    if (binding->has_i64_value)
        return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                    "hook value must be a proper list of procedures");
    /* Dispatch linearizes at entry: the list generation pinned here is
     * immutable (cons cells have no mutators), and hooks run against this
     * retained snapshot even when a hook replaces the binding mid-dispatch.
     * A replacement publishes a new generation that only later dispatches
     * observe; this one can never walk deallocated structure. */
    monad_value_t *list = binding->value;
    monad_value_retain(list);
    monad_value_t *cursor = list;
    while (embed_value_kind(cursor) != MONAD_VALUE_NIL) {
        if (embed_value_kind(cursor) != MONAD_VALUE_CONS) {
            monad_value_release(list);
            return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                        "hook value must be a proper list of procedures");
        }
        monad_value_t *procedure = cursor->as.cons.car;
        if (embed_value_kind(procedure) != MONAD_VALUE_PROCEDURE) {
            monad_value_release(list);
            return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                        "hook list contains a non-procedure value");
        }
        monad_value_t *ignored = NULL;
        status = monad_value_call(space, procedure, argc, argv, &ignored, error);
        if (status == MONAD_OK) monad_value_release(ignored);
        if (status != MONAD_OK) { monad_value_release(list); return status; }
        cursor = cursor->as.cons.cdr;
    }
    monad_value_release(list);
    return MONAD_OK;
}

const char *monad_dynamic_binding_name(const monad_dynamic_binding_t *binding) {
    return binding ? binding->name : NULL;
}

const char *monad_dynamic_binding_docstring(const monad_dynamic_binding_t *binding) {
    return binding ? binding->docstring : NULL;
}

uint64_t monad_dynamic_binding_generation(const monad_dynamic_binding_t *binding) {
    return binding ? binding->generation : 0;
}
