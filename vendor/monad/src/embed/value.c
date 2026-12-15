#define _POSIX_C_SOURCE 200809L
#include "../compiler_diagnostic.h"
#include "include/monad/embed.h"
#include "object_space_internal.h"
#include "registry_internal.h"
#include "runtime_internal.h"
#include "value_internal.h"

#include <stdlib.h>
#include <string.h>

/*
 * Dynamic value translation unit.  Constructors, iterative bounded-stack
 * destruction, and structural equality for the cold-path object space; the
 * native ABI never boxes through these.
 */

int embed_value_is_immediate(const monad_value_t *value) {
  return monad_value_is_immediate_i64(value);
}

monad_value_kind_t embed_value_kind(const monad_value_t *value) {
  if (!value)
    return MONAD_VALUE_NIL;
  return embed_value_is_immediate(value) ? MONAD_VALUE_I64 : value->kind;
}

int embed_value_belongs_to_space(const monad_value_t *value,
                                 const monad_object_space_t *space) {
  return value && (embed_value_is_immediate(value) || value->space == space);
}

int64_t embed_value_i64(const monad_value_t *value) {
  int64_t number = 0;
  if (monad_value_i64_immediate_unbox(value, &number))
    return number;
  return value->as.i64;
}

static int64_t immediate_i64_min(void) { return -(INT64_C(1) << 60); }

static int64_t immediate_i64_max(void) { return (INT64_C(1) << 60) - 1; }

static monad_value_t *value_encode_i64(int64_t number) {
  return monad_value_i64_immediate(number);
}

static monad_value_t *value_allocate_sized(monad_object_space_t *space,
                                           monad_value_kind_t kind,
                                           size_t extra_bytes) {
  if (extra_bytes > SIZE_MAX - sizeof(struct monad_value_node))
    return NULL;
  struct monad_value_node *node =
      embed_space_allocate(space, sizeof(*node) + extra_bytes);
  if (!node)
    return NULL;
  /* The value's variable-sized payload follows the inventory node.  Clear
   * it too: constructors publish pointer-owning payloads only after every
   * allocation succeeds, and rollback destroys a partially initialized
   * value when a later allocation fails. */
  memset(node, 0, sizeof(*node) + extra_bytes);
  monad_value_t *value = &node->value;
  value->space = space;
  value->kind = kind;
  value->references = 1;
  node->next = space->values;
  if (space->values)
    space->values->previous = node;
  space->values = node;
  return value;
}

static monad_value_t *value_allocate(monad_object_space_t *space,
                                     monad_value_kind_t kind) {
  return value_allocate_sized(space, kind, 0);
}

#define CONS_SLAB_RESERVED ((struct monad_cons_slab *)(uintptr_t)1)

static void cons_slab_invariant_failure(void) {
  (void)mon_diag_emit(
      stderr, NULL, MON_DIAG_INTERNAL_EMBED_CONS_SLAB_INVALID, NULL, 0, 0, 0, 0,
      "embedding runtime cons-slab bookkeeping is inconsistent");
  abort();
}

static int cons_slab_reserve_id(monad_object_space_t *space, uint32_t *id_out) {
  for (;;) {
    size_t capacity = space->cons_slab_index_capacity;
    size_t hint = space->cons_slab_free_hint;
    for (size_t i = hint; i < capacity; ++i) {
      if (space->cons_slab_index[i])
        continue;
      space->cons_slab_index[i] = CONS_SLAB_RESERVED;
      space->cons_slab_free_hint = i + 1;
      *id_out = (uint32_t)i;
      return 1;
    }
    size_t stop = hint < capacity ? hint : capacity;
    for (size_t i = 0; i < stop; ++i) {
      if (space->cons_slab_index[i])
        continue;
      space->cons_slab_index[i] = CONS_SLAB_RESERVED;
      space->cons_slab_free_hint = i + 1;
      *id_out = (uint32_t)i;
      return 1;
    }

    if (capacity >= UINT32_MAX || capacity > SIZE_MAX / 2)
      return 0;
    size_t next_capacity = capacity ? capacity * 2 : 16;
    if (next_capacity > UINT32_MAX ||
        next_capacity > SIZE_MAX / sizeof(*space->cons_slab_index))
      next_capacity = UINT32_MAX;
    if (next_capacity <= capacity)
      return 0;
    struct monad_cons_slab **old = space->cons_slab_index;
    struct monad_cons_slab **next =
        embed_space_allocate(space, next_capacity * sizeof(*next));
    if (!next)
      return 0;

    /* The custom allocator may re-enter the object space. Retry if that
     * callback replaced the index; never copy from a stale allocation. */
    if (space->cons_slab_index != old ||
        space->cons_slab_index_capacity != capacity) {
      embed_space_deallocate(space, next);
      continue;
    }
    memset(next, 0, next_capacity * sizeof(*next));
    if (capacity)
      memcpy(next, space->cons_slab_index, capacity * sizeof(*next));
    space->cons_slab_index = next;
    space->cons_slab_index_capacity = next_capacity;
    if (space->cons_slab_free_hint >= capacity)
      space->cons_slab_free_hint = capacity;
    embed_space_deallocate(space, old);
  }
}

static monad_value_t *cons_allocate(monad_object_space_t *space) {
  struct monad_cons_slab *slab = space->cons_slabs;
  while (slab && !slab->free_values)
    slab = slab->next;
  if (!slab) {
    uint32_t id = 0;
    if (!cons_slab_reserve_id(space, &id))
      return NULL;
    slab = embed_space_allocate(space, sizeof(*slab));
    if (!slab) {
      space->cons_slab_index[id] = NULL;
      if (id < space->cons_slab_free_hint)
        space->cons_slab_free_hint = id;
      return NULL;
    }
    memset(slab, 0, sizeof(*slab));
    slab->space = space;
    slab->id = id;
    for (size_t i = 0; i < MONAD_CONS_SLAB_CAPACITY; ++i) {
      slab->values[i].as.cons.cdr = slab->free_values;
      slab->free_values = &slab->values[i];
    }
    space->cons_slab_index[id] = slab;
    slab->next = space->cons_slabs;
    space->cons_slabs = slab;
  }

  monad_value_t *value = slab->free_values;
  slab->free_values = value->as.cons.cdr;
  slab->live_values++;
  memset(value, 0, sizeof(*value));
  value->space = space;
  value->kind = MONAD_VALUE_CONS;
  value->references = 1;
  value->cons_slab_id = slab->id;
  return value;
}

static void cons_deallocate(monad_object_space_t *space, monad_value_t *value) {
  uint32_t id = value->cons_slab_id;
  if (id >= space->cons_slab_index_capacity)
    cons_slab_invariant_failure();
  struct monad_cons_slab *slab = space->cons_slab_index[id];
  if (!slab || slab == CONS_SLAB_RESERVED || slab->space != space ||
      !slab->live_values)
    cons_slab_invariant_failure();
  ptrdiff_t slot = value - slab->values;
  if (slot < 0 || (size_t)slot >= MONAD_CONS_SLAB_CAPACITY)
    cons_slab_invariant_failure();
  slab->pending_next[slot] = NULL;
  slab->live_values--;
  if (slab->live_values) {
    value->as.cons.car = NULL;
    value->as.cons.cdr = slab->free_values;
    slab->free_values = value;
    return;
  }

  struct monad_cons_slab **link = &space->cons_slabs;
  while (*link && *link != slab)
    link = &(*link)->next;
  if (*link != slab)
    cons_slab_invariant_failure();
  *link = slab->next;
  space->cons_slab_index[id] = NULL;
  if (id < space->cons_slab_free_hint)
    space->cons_slab_free_hint = id;
  struct monad_cons_slab **old_index = NULL;
  if (!space->cons_slabs) {
    old_index = space->cons_slab_index;
    space->cons_slab_index = NULL;
    space->cons_slab_index_capacity = 0;
    space->cons_slab_free_hint = 0;
  }
  embed_space_deallocate(space, slab);
  embed_space_deallocate(space, old_index);
}

void embed_value_retain_internal(monad_value_t *value) {
  if (!value || embed_value_is_immediate(value))
    return;
  value->references++;
  value->internal_references++;
}

static void value_destroy(monad_value_t *value);

void embed_value_release_internal(monad_value_t *value) {
  if (!value || embed_value_is_immediate(value))
    return;
  if (value->internal_references == 0 || value->references == 0)
    return;
  value->internal_references--;
  value->references--;
  if (value->references == 0)
    value_destroy(value);
}

static void value_unlink(monad_value_t *value) {
  monad_object_space_t *space = value->space;
  struct monad_value_node *node =
      (struct monad_value_node *)((unsigned char *)value -
                                  offsetof(struct monad_value_node, value));
  if (node->previous)
    node->previous->next = node->next;
  else
    space->values = node->next;
  if (node->next)
    node->next->previous = node->previous;
}

static struct monad_value_node *value_node(monad_value_t *value) {
  return (struct monad_value_node *)((unsigned char *)value -
                                     offsetof(struct monad_value_node, value));
}

static monad_value_t **cons_pending_link(monad_value_t *value) {
  monad_object_space_t *space = value->space;
  uint32_t id = value->cons_slab_id;
  if (id >= space->cons_slab_index_capacity)
    cons_slab_invariant_failure();
  struct monad_cons_slab *slab = space->cons_slab_index[id];
  if (!slab || slab == CONS_SLAB_RESERVED || slab->space != space)
    cons_slab_invariant_failure();
  ptrdiff_t slot = value - slab->values;
  if (slot < 0 || (size_t)slot >= MONAD_CONS_SLAB_CAPACITY)
    cons_slab_invariant_failure();
  return &slab->pending_next[slot];
}

static monad_value_t *value_queue_next(monad_value_t *value) {
  if (value->kind == MONAD_VALUE_CONS)
    return *cons_pending_link(value);
  return value_node(value)->pending_next;
}

static void value_queue_set_next(monad_value_t *value, monad_value_t *next) {
  if (value->kind == MONAD_VALUE_CONS) {
    *cons_pending_link(value) = next;
    return;
  }
  value_node(value)->pending_next = next;
}

/* Dead values are removed from the live inventory before their next link is
 * reused as an allocation-free destruction stack. Both car and cdr graphs
 * can be deep, and shared children must be queued only on their final edge. */
static void value_release_queued(monad_value_t *value,
                                 monad_value_t **pending) {
  if (!value || embed_value_is_immediate(value) ||
      !value->internal_references || !value->references)
    return;
  value->internal_references--;
  value->references--;
  if (!value->references) {
    if (value->kind != MONAD_VALUE_CONS)
      value_unlink(value);
    value_queue_set_next(value, *pending);
    *pending = value;
  }
}

static void value_destroy(monad_value_t *value) {
  if (!value)
    return;
  if (value->kind != MONAD_VALUE_CONS)
    value_unlink(value);
  value_queue_set_next(value, NULL);
  monad_value_t *pending = value;
  while (pending) {
    value = pending;
    pending = value_queue_next(value);
    monad_object_space_t *space = value->space;
    switch (value->kind) {
    case MONAD_VALUE_STRING:
    case MONAD_VALUE_SYMBOL:
      embed_space_deallocate(space, value->as.text.bytes);
      break;
    case MONAD_VALUE_CONS:
      value_release_queued(value->as.cons.car, &pending);
      value_release_queued(value->as.cons.cdr, &pending);
      break;
    case MONAD_VALUE_HOST_REF:
      embed_space_deallocate(space,
                             embed_value_host_ref_data(value)->type_name);
      break;
    case MONAD_VALUE_PROCEDURE:
      embed_space_deallocate(space, embed_value_procedure_data(value)->name);
      embed_space_deallocate(space,
                             embed_value_procedure_data(value)->docstring);
      break;
    default:
      break;
    }
    if (value->kind == MONAD_VALUE_CONS)
      cons_deallocate(space, value);
    else {
      embed_space_deallocate(space, value_node(value));
    }
  }
}

monad_value_t *embed_value_make_root_scalar(monad_object_space_t *space,
                                            monad_value_kind_t kind,
                                            int truth) {
  monad_value_t *value = value_allocate(space, kind);
  if (!value)
    return NULL;
  value->as.boolean = truth;
  value->internal_references = 1;
  return value;
}

monad_value_kind_t monad_value_kind(const monad_value_t *value) {
  return embed_value_kind(value);
}

void monad_value_retain(monad_value_t *value) {
  if (value && !embed_value_is_immediate(value))
    value->references++;
}

void monad_value_release(monad_value_t *value) {
  if (!value || embed_value_is_immediate(value) ||
      value->references <= value->internal_references)
    return;
  value->references--;
  if (value->references == 0)
    value_destroy(value);
}

static monad_value_t *singleton_retain(monad_value_t *value) {
  monad_value_retain(value);
  return value;
}

monad_value_t *monad_value_nil(monad_object_space_t *space) {
  return space ? singleton_retain(space->nil_value) : NULL;
}

monad_value_t *monad_value_bool(monad_object_space_t *space, int truth) {
  return space
             ? singleton_retain(truth ? space->true_value : space->false_value)
             : NULL;
}

int monad_value_is_true(const monad_value_t *value) {
  if (!value)
    return 0;
  if (embed_value_is_immediate(value))
    return embed_value_i64(value) != 0;
  return !(value->kind == MONAD_VALUE_NIL ||
           (value->kind == MONAD_VALUE_BOOL && !value->as.boolean));
}

static monad_status_t prepare_value_output(monad_object_space_t *space,
                                           monad_value_t **output,
                                           monad_error_t *error) {
  monad_status_t checked = embed_object_space_check(space, error);
  if (checked != MONAD_OK)
    return checked;
  if (!output)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "dynamic value output is required");
  *output = NULL;
  return MONAD_OK;
}

monad_status_t monad_value_make_i64(monad_object_space_t *space, int64_t number,
                                    monad_value_t **output,
                                    monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  if (number >= immediate_i64_min() && number <= immediate_i64_max()) {
    monad_value_t *immediate = value_encode_i64(number);
    if (immediate) {
      *output = immediate;
      return MONAD_OK;
    }
  }
  monad_value_t *value = value_allocate(space, MONAD_VALUE_I64);
  if (!value)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate integer value");
  value->as.i64 = number;
  *output = value;
  return MONAD_OK;
}

monad_status_t monad_value_make_f64(monad_object_space_t *space, double number,
                                    monad_value_t **output,
                                    monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  monad_value_t *value = value_allocate(space, MONAD_VALUE_F64);
  if (!value)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate floating value");
  value->as.f64 = number;
  *output = value;
  return MONAD_OK;
}

monad_status_t monad_value_make_string(monad_object_space_t *space,
                                       const char *bytes, size_t byte_count,
                                       monad_value_t **output,
                                       monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  if (!bytes && byte_count)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "string bytes are required for a non-empty string");
  monad_value_t *value = value_allocate(space, MONAD_VALUE_STRING);
  if (!value)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate string value");
  value->as.text.bytes =
      embed_space_copy_bytes(space, bytes ? bytes : "", byte_count);
  if (!value->as.text.bytes) {
    value_destroy(value);
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not copy string bytes");
  }
  value->as.text.byte_count = byte_count;
  *output = value;
  return MONAD_OK;
}

monad_status_t monad_value_intern_symbol(monad_object_space_t *space,
                                         const char *name,
                                         monad_value_t **output,
                                         monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  if (!name || !name[0])
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "symbol name is required");
  uint64_t hash = embed_hash_string(name);
  monad_symbol_entry_t *existing = embed_symbol_index_find(space, name, hash);
  if (existing) {
    monad_value_retain(existing->value);
    *output = existing->value;
    return MONAD_OK;
  }
  status = embed_symbol_index_reserve(space, error);
  if (status != MONAD_OK)
    return status;
  monad_value_t *value = value_allocate(space, MONAD_VALUE_SYMBOL);
  monad_symbol_entry_t *entry = embed_space_allocate(space, sizeof(*entry));
  if (!value || !entry) {
    if (value)
      value_destroy(value);
    if (entry)
      embed_space_deallocate(space, entry);
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate interned symbol");
  }
  value->as.text.bytes = embed_space_copy_string(space, name);
  if (!value->as.text.bytes) {
    value_destroy(value);
    embed_space_deallocate(space, entry);
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not copy symbol name");
  }
  value->as.text.byte_count = strlen(name);
  embed_value_retain_internal(value);
  entry->value = value;
  entry->hash = hash;
  entry->next = space->symbols;
  space->symbols = entry;
  embed_symbol_index_insert(space, entry);
  *output = value;
  return MONAD_OK;
}

monad_status_t monad_value_cons(monad_object_space_t *space, monad_value_t *car,
                                monad_value_t *cdr, monad_value_t **output,
                                monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  if (!embed_value_belongs_to_space(car, space) ||
      !embed_value_belongs_to_space(cdr, space))
    return embed_fail(
        error, MONAD_ERROR_INVALID_ARGUMENT,
        "cons cells require two values from the same object space");
  monad_value_t *value = cons_allocate(space);
  if (!value)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate cons cell");
  value->as.cons.car = car;
  value->as.cons.cdr = cdr;
  embed_value_retain_internal(car);
  embed_value_retain_internal(cdr);
  *output = value;
  return MONAD_OK;
}

monad_status_t monad_value_intern_host_ref(monad_object_space_t *space,
                                           const char *type_name, void *pointer,
                                           uint64_t generation,
                                           monad_value_t **output,
                                           monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  if (!type_name || !type_name[0] || !pointer || generation == 0)
    return embed_fail(
        error, MONAD_ERROR_INVALID_ARGUMENT,
        "host reference type, pointer, and non-zero generation are required");
  uint64_t hash = embed_dynamic_hash_host_ref(type_name, pointer, generation);
  monad_host_ref_entry_t *existing =
      embed_host_ref_index_find(space, type_name, pointer, generation, hash);
  if (existing) {
    monad_value_retain(existing->value);
    *output = existing->value;
    return MONAD_OK;
  }
  status = embed_host_ref_index_reserve(space, error);
  if (status != MONAD_OK)
    return status;
  monad_value_t *value = value_allocate_sized(
      space, MONAD_VALUE_HOST_REF, sizeof(struct monad_value_host_ref_data));
  monad_host_ref_entry_t *entry = embed_space_allocate(space, sizeof(*entry));
  if (!value || !entry) {
    if (value)
      value_destroy(value);
    if (entry)
      embed_space_deallocate(space, entry);
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate canonical host reference");
  }
  struct monad_value_host_ref_data *host_ref = embed_value_host_ref_data(value);
  memset(host_ref, 0, sizeof(*host_ref));
  host_ref->type_name = embed_space_copy_string(space, type_name);
  if (!host_ref->type_name) {
    value_destroy(value);
    embed_space_deallocate(space, entry);
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not copy host-reference type name");
  }
  host_ref->pointer = pointer;
  host_ref->generation = generation;
  embed_value_retain_internal(value);
  entry->value = value;
  entry->hash = hash;
  entry->next = space->host_refs;
  space->host_refs = entry;
  embed_host_ref_index_insert(space, entry);
  *output = value;
  return MONAD_OK;
}

void monad_dynamic_procedure_descriptor_init(
    monad_dynamic_procedure_descriptor_t *descriptor) {
  if (!descriptor)
    return;
  memset(descriptor, 0, sizeof(*descriptor));
  descriptor->struct_size = sizeof(*descriptor);
  descriptor->maximum_arity = SIZE_MAX;
}

monad_status_t monad_value_make_procedure(
    monad_object_space_t *space,
    const monad_dynamic_procedure_descriptor_t *descriptor,
    monad_value_t **output, monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = prepare_value_output(space, output, error);
  if (status != MONAD_OK)
    return status;
  if (!descriptor || descriptor->struct_size < sizeof(*descriptor) ||
      !descriptor->function ||
      descriptor->minimum_arity > descriptor->maximum_arity)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "valid dynamic procedure descriptor is required");
  monad_value_t *value = value_allocate_sized(
      space, MONAD_VALUE_PROCEDURE, sizeof(struct monad_value_procedure_data));
  if (!value)
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not allocate procedure value");
  struct monad_value_procedure_data *procedure =
      embed_value_procedure_data(value);
  memset(procedure, 0, sizeof(*procedure));
  procedure->name = embed_space_copy_string(
      space, descriptor->name ? descriptor->name : "<native-procedure>");
  procedure->docstring = embed_space_copy_string(
      space, descriptor->docstring ? descriptor->docstring : "");
  if (!procedure->name || !procedure->docstring) {
    value_destroy(value);
    return embed_fail(error, MONAD_ERROR_OUT_OF_MEMORY,
                      "could not copy procedure metadata");
  }
  procedure->minimum_arity = descriptor->minimum_arity;
  procedure->maximum_arity = descriptor->maximum_arity;
  procedure->function = descriptor->function;
  procedure->context = descriptor->context;
  *output = value;
  return MONAD_OK;
}

static monad_status_t expect_value_kind(const monad_value_t *value,
                                        monad_value_kind_t kind,
                                        monad_error_t *error) {
  if (!value)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "dynamic value is required");
  if (embed_value_kind(value) != kind)
    return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                      "dynamic value has the wrong kind");
  return MONAD_OK;
}

monad_status_t monad_value_procedure_info(const monad_value_t *value,
                                          const char **name,
                                          size_t *minimum_arity,
                                          size_t *maximum_arity,
                                          monad_error_t *error) {
  embed_clear_error(error);
  if (!name || !minimum_arity || !maximum_arity)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "procedure metadata outputs are required");
  monad_status_t status =
      expect_value_kind(value, MONAD_VALUE_PROCEDURE, error);
  if (status != MONAD_OK)
    return status;
  const struct monad_value_procedure_data *procedure =
      embed_value_procedure_data_const(value);
  *name = procedure->name;
  *minimum_arity = procedure->minimum_arity;
  *maximum_arity = procedure->maximum_arity;
  return MONAD_OK;
}

monad_status_t monad_value_as_i64(const monad_value_t *value, int64_t *number,
                                  monad_error_t *error) {
  embed_clear_error(error);
  if (!number)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "integer output is required");
  monad_status_t status = expect_value_kind(value, MONAD_VALUE_I64, error);
  if (status == MONAD_OK)
    *number = embed_value_is_immediate(value) ? embed_value_i64(value)
                                              : value->as.i64;
  return status;
}

monad_status_t monad_value_as_f64(const monad_value_t *value, double *number,
                                  monad_error_t *error) {
  embed_clear_error(error);
  if (!number)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "floating output is required");
  monad_status_t status = expect_value_kind(value, MONAD_VALUE_F64, error);
  if (status == MONAD_OK)
    *number = value->as.f64;
  return status;
}

monad_status_t monad_value_bytes(const monad_value_t *value, const char **bytes,
                                 size_t *byte_count, monad_error_t *error) {
  embed_clear_error(error);
  if (!bytes || !byte_count)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "byte pointer and size outputs are required");
  if (!value || (embed_value_kind(value) != MONAD_VALUE_STRING &&
                 embed_value_kind(value) != MONAD_VALUE_SYMBOL))
    return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                      "string or symbol value is required");
  *bytes = value->as.text.bytes;
  *byte_count = value->as.text.byte_count;
  return MONAD_OK;
}

monad_status_t monad_value_car(const monad_value_t *value, monad_value_t **car,
                               monad_error_t *error) {
  embed_clear_error(error);
  if (!car)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "car output is required");
  monad_status_t status = expect_value_kind(value, MONAD_VALUE_CONS, error);
  if (status != MONAD_OK)
    return status;
  monad_value_retain(value->as.cons.car);
  *car = value->as.cons.car;
  return MONAD_OK;
}

monad_status_t monad_value_cdr(const monad_value_t *value, monad_value_t **cdr,
                               monad_error_t *error) {
  embed_clear_error(error);
  if (!cdr)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "cdr output is required");
  monad_status_t status = expect_value_kind(value, MONAD_VALUE_CONS, error);
  if (status != MONAD_OK)
    return status;
  monad_value_retain(value->as.cons.cdr);
  *cdr = value->as.cons.cdr;
  return MONAD_OK;
}

const monad_value_t *monad_value_car_borrowed(const monad_value_t *value) {
  return value && embed_value_kind(value) == MONAD_VALUE_CONS
             ? value->as.cons.car
             : NULL;
}

const monad_value_t *monad_value_cdr_borrowed(const monad_value_t *value) {
  return value && embed_value_kind(value) == MONAD_VALUE_CONS
             ? value->as.cons.cdr
             : NULL;
}

monad_value_pair_view_t monad_value_pair_borrowed(const monad_value_t *pair) {
  if (!pair || embed_value_kind(pair) != MONAD_VALUE_CONS)
    return (monad_value_pair_view_t){0};
  return (monad_value_pair_view_t){
      .car = pair->as.cons.car,
      .cdr = pair->as.cons.cdr,
  };
}

monad_i64_pair_step_t
monad_value_i64_pair_step_borrowed(const monad_value_t *pair) {
  /* Keep this mixed C boundary deliberately self-contained.  Calling the
   * generic kind/unbox helpers here costs extra cross-TU calls in the hot
   * borrowed-pair path, even though both checks are simple tag tests. */
  if (!pair || monad_value_is_immediate_i64(pair) ||
      pair->kind != MONAD_VALUE_CONS)
    return (monad_i64_pair_step_t){0};
  const monad_value_t *car = pair->as.cons.car;
  if (!car)
    return (monad_i64_pair_step_t){0};
  int64_t number;
  if (!monad_value_i64_immediate_unbox(car, &number)) {
    if (car->kind != MONAD_VALUE_I64)
      return (monad_i64_pair_step_t){0};
    number = car->as.i64;
  }
  return (monad_i64_pair_step_t){
      .cdr = pair->as.cons.cdr,
      .car = number,
  };
}

int monad_value_pair_parts_borrowed(const monad_value_t *pair,
                                    const monad_value_t **car,
                                    const monad_value_t **cdr) {
  if (car)
    *car = NULL;
  if (cdr)
    *cdr = NULL;
  if (!car || !cdr || car == cdr || !pair ||
      embed_value_kind(pair) != MONAD_VALUE_CONS)
    return 0;
  *car = pair->as.cons.car;
  *cdr = pair->as.cons.cdr;
  return 1;
}

monad_status_t monad_value_host_ref(const monad_value_t *value,
                                    const char *expected_type_name,
                                    void **pointer, uint64_t *generation,
                                    monad_error_t *error) {
  embed_clear_error(error);
  if (!expected_type_name || !pointer || !generation)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "host-reference type and outputs are required");
  monad_status_t status = expect_value_kind(value, MONAD_VALUE_HOST_REF, error);
  if (status != MONAD_OK)
    return status;
  const struct monad_value_host_ref_data *host_ref =
      embed_value_host_ref_data_const(value);
  if (strcmp(host_ref->type_name, expected_type_name) != 0)
    return embed_fail(error, MONAD_ERROR_TYPE_MISMATCH,
                      "host reference has the wrong nominal type");
  *pointer = host_ref->pointer;
  *generation = host_ref->generation;
  return MONAD_OK;
}

monad_status_t monad_value_host_ref_info(const monad_value_t *value,
                                         const char **type_name, void **pointer,
                                         uint64_t *generation,
                                         monad_error_t *error) {
  embed_clear_error(error);
  if (!type_name || !pointer || !generation)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "host-reference outputs are required");
  monad_status_t status = expect_value_kind(value, MONAD_VALUE_HOST_REF, error);
  if (status != MONAD_OK)
    return status;
  const struct monad_value_host_ref_data *host_ref =
      embed_value_host_ref_data_const(value);
  *type_name = host_ref->type_name;
  *pointer = host_ref->pointer;
  *generation = host_ref->generation;
  return MONAD_OK;
}

int monad_value_eq(const monad_value_t *left, const monad_value_t *right) {
  return left == right;
}

/* Structural equality over the acyclic value graph. The depth budget covers
 * car nesting (left-nested pairs); the cdr chain is iterated, so proper lists
 * compare in bounded stack regardless of length. */
static monad_status_t value_equal_recursive(const monad_value_t *left,
                                            const monad_value_t *right,
                                            size_t depth, int *equal,
                                            monad_error_t *error) {
  for (;;) {
    if (left == right) {
      *equal = 1;
      return MONAD_OK;
    }
    monad_value_kind_t left_kind = embed_value_kind(left);
    monad_value_kind_t right_kind = embed_value_kind(right);
    if (!left || !right || left_kind != right_kind) {
      *equal = 0;
      return MONAD_OK;
    }
    if (left_kind != MONAD_VALUE_CONS) {
      switch (left_kind) {
      case MONAD_VALUE_NIL:
        *equal = 1;
        return MONAD_OK;
      case MONAD_VALUE_BOOL:
        *equal = left->as.boolean == right->as.boolean;
        return MONAD_OK;
      case MONAD_VALUE_I64:
        *equal = embed_value_i64(left) == embed_value_i64(right);
        return MONAD_OK;
      case MONAD_VALUE_F64:
        *equal = left->as.f64 == right->as.f64;
        return MONAD_OK;
      case MONAD_VALUE_STRING:
      case MONAD_VALUE_SYMBOL:
        *equal = left->as.text.byte_count == right->as.text.byte_count &&
                 memcmp(left->as.text.bytes, right->as.text.bytes,
                        left->as.text.byte_count) == 0;
        return MONAD_OK;
      case MONAD_VALUE_HOST_REF:
      case MONAD_VALUE_PROCEDURE:
      default:
        *equal = 0;
        return MONAD_OK;
      }
    }
    if (depth > 4096)
      return embed_fail(error, MONAD_ERROR_INTERNAL,
                        "dynamic equality exceeded the structural depth limit");
    int first = 0;
    monad_status_t status = value_equal_recursive(
        left->as.cons.car, right->as.cons.car, depth + 1, &first, error);
    if (status != MONAD_OK || !first) {
      *equal = 0;
      return status;
    }
    left = left->as.cons.cdr;
    right = right->as.cons.cdr;
  }
}

monad_status_t monad_value_equal(const monad_value_t *left,
                                 const monad_value_t *right, int *equal,
                                 monad_error_t *error) {
  embed_clear_error(error);
  if (!equal)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "equality output is required");
  return value_equal_recursive(left, right, 0, equal, error);
}

monad_status_t monad_value_call(monad_object_space_t *space,
                                monad_value_t *procedure, size_t argc,
                                monad_value_t *const *argv,
                                monad_value_t **result, monad_error_t *error) {
  embed_clear_error(error);
  monad_status_t status = embed_object_space_check(space, error);
  if (status != MONAD_OK)
    return status;
  if (!embed_value_belongs_to_space(procedure, space) ||
      embed_value_kind(procedure) != MONAD_VALUE_PROCEDURE || !result ||
      (argc && !argv))
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "procedure, arguments, and result output are required");
  *result = NULL;
  const struct monad_value_procedure_data *procedure_data =
      embed_value_procedure_data_const(procedure);
  if (argc < procedure_data->minimum_arity ||
      argc > procedure_data->maximum_arity)
    return embed_fail(error, MONAD_ERROR_INVALID_ARGUMENT,
                      "dynamic procedure called with the wrong arity");
  for (size_t i = 0; i < argc; i++)
    if (!embed_value_belongs_to_space(argv[i], space))
      return embed_fail(
          error, MONAD_ERROR_INVALID_ARGUMENT,
          "every dynamic argument must belong to the same object space");
  status = procedure_data->function(space, argc, argv, result,
                                    procedure_data->context, error);
  if (status == MONAD_OK && !embed_value_belongs_to_space(*result, space))
    return embed_fail(
        error, MONAD_ERROR_INTERNAL,
        "dynamic procedure did not return a value from its object space");
  return status;
}
