/// abi_aggregates.c — frontend-neutral aggregate ABI classification
//// Implementation
/* See abi_aggregates.h for the theory and contract. The merge/eightbyte
 * machinery follows the System V algorithm used by the reference implementation in
 * native/lower.c (MIT, Copyright (c) 2026 x3ric), re-expressed over a
 * frontend-neutral flattened field view. */
#include "abi_aggregates.h"

#include <string.h>

static void sysv_merge_class(native_sysv_class_t *dst, native_sysv_class_t src) {
  if (*dst == NATIVE_SYSV_CLASS_NONE)
    *dst = src;
  else if (*dst != src)
    *dst = NATIVE_SYSV_CLASS_INTEGER;
}

static native_sysv_class_t sysv_leaf_class(const native_abi_field_t *f,
                                           native_sysv_class_t second[2],
                                           bool *skip) {
  second[0] = NATIVE_SYSV_CLASS_NONE;
  second[1] = NATIVE_SYSV_CLASS_NONE;
  *skip = false;
  switch (f->kind) {
  case NATIVE_ABI_FIELD_FLOAT:
  case NATIVE_ABI_FIELD_HFA_F32:
    second[0] = NATIVE_SYSV_CLASS_SSE;
    if (f->size > 8)
      second[1] = NATIVE_SYSV_CLASS_SSE;
    return NATIVE_SYSV_CLASS_SSE;
  case NATIVE_ABI_FIELD_DOUBLE:
  case NATIVE_ABI_FIELD_HFA_F64:
    second[0] = NATIVE_SYSV_CLASS_SSE;
    if (f->size > 8)
      second[1] = NATIVE_SYSV_CLASS_SSE;
    return NATIVE_SYSV_CLASS_SSE;
  case NATIVE_ABI_FIELD_LONG_DOUBLE:
    /* x87 long double is MEMORY and poisons the whole aggregate. */
    *skip = true;
    return NATIVE_SYSV_CLASS_MEMORY;
  case NATIVE_ABI_FIELD_INTEGER:
  default:
    return NATIVE_SYSV_CLASS_INTEGER;
  }
}

bool native_sysv_classify_aggregate(
    size_t size, const native_abi_field_t *fields, size_t field_count,
    native_sysv_class_t out_classes[2]) {
  out_classes[0] = NATIVE_SYSV_CLASS_NONE;
  out_classes[1] = NATIVE_SYSV_CLASS_NONE;
  if (size == 0 || size > 16)
    return false; /* >16 bytes: MEMORY by rule (caller decides) */

  for (size_t i = 0; i < field_count; ++i) {
    const native_abi_field_t *field = &fields[i];
    if ((field->align > 1 && field->offset % field->align != 0) ||
        field->offset + field->size > size) {
      /* Misaligned or out-of-bounds field: the layout is not one the
       * register model can represent — pass in memory. */
      out_classes[0] = NATIVE_SYSV_CLASS_MEMORY;
      out_classes[1] = NATIVE_SYSV_CLASS_NONE;
      return true;
    }
    native_sysv_class_t field_classes[2];
    bool skip = false;
    field_classes[0] = sysv_leaf_class(field, field_classes, &skip);
    if (skip) {
      out_classes[0] = NATIVE_SYSV_CLASS_MEMORY;
      out_classes[1] = NATIVE_SYSV_CLASS_NONE;
      return true;
    }
    size_t remaining = field->size;
    for (size_t chunk_index = 0; chunk_index < 2 && remaining > 0;
         ++chunk_index) {
      native_sysv_class_t field_class = field_classes[chunk_index];
      size_t bytes = remaining > 8 ? 8 : remaining;
      size_t start = field->offset + chunk_index * 8;
      size_t end = start + bytes - 1;
      if (field_class == NATIVE_SYSV_CLASS_NONE || end / 8 > 1)
        return false; /* a field cannot straddle past the second eightbyte */
      for (size_t chunk = start / 8; chunk <= end / 8; ++chunk)
        sysv_merge_class(&out_classes[chunk], field_class);
      remaining -= bytes;
    }
  }
  if (out_classes[0] == NATIVE_SYSV_CLASS_NONE)
    out_classes[0] = NATIVE_SYSV_CLASS_INTEGER;
  if (size > 8 && out_classes[1] == NATIVE_SYSV_CLASS_NONE)
    out_classes[1] = NATIVE_SYSV_CLASS_INTEGER;
  return true;
}

/* HFA detection over the flattened field list: uniform float kind,
 * contiguous packed layout, 1..4 elements total. */
static bool aapcs_is_hfa(size_t size, const native_abi_field_t *fields,
                         size_t field_count, native_sysv_class_t *kind,
                         unsigned *count) {
  native_sysv_class_t aggregate_kind = NATIVE_SYSV_CLASS_NONE;
  unsigned aggregate_count = 0;
  size_t expected_offset = 0;
  for (size_t i = 0; i < field_count; ++i) {
    const native_abi_field_t *field = &fields[i];
    native_sysv_class_t field_kind;
    size_t elem_size;
    unsigned elems = 1;
    switch (field->kind) {
    case NATIVE_ABI_FIELD_FLOAT:
      field_kind = NATIVE_SYSV_CLASS_HFA_F32;
      elem_size = 4;
      break;
    case NATIVE_ABI_FIELD_DOUBLE:
    case NATIVE_ABI_FIELD_HFA_F64:
      field_kind = NATIVE_SYSV_CLASS_HFA_F64;
      elem_size = 8;
      break;
    case NATIVE_ABI_FIELD_HFA_F32:
      field_kind = NATIVE_SYSV_CLASS_HFA_F32;
      elem_size = 4;
      elems = field->hfa_count;
      break;
    default:
      return false; /* pointers, integers, unions: not homogeneous */
    }
    if (!field->size || field->size % elem_size)
      return false;
    if (field->kind == NATIVE_ABI_FIELD_FLOAT ||
        field->kind == NATIVE_ABI_FIELD_DOUBLE)
      elems = (unsigned)(field->size / elem_size);
    if (!elems || elems > 4)
      return false;
    if ((aggregate_kind != NATIVE_SYSV_CLASS_NONE &&
         aggregate_kind != field_kind) ||
        field->offset != expected_offset)
      return false;
    aggregate_kind = field_kind;
    aggregate_count += elems;
    if (aggregate_count > 4)
      return false;
    expected_offset += (size_t)elems * elem_size;
  }
  if (aggregate_kind == NATIVE_SYSV_CLASS_NONE || !aggregate_count ||
      expected_offset != size)
    return false;
  *kind = aggregate_kind;
  *count = aggregate_count;
  return true;
}

bool native_aapcs_classify_aggregate(
    size_t size, size_t aggregate_align, const native_abi_field_t *fields,
    size_t field_count, native_sysv_class_t out_classes[2]) {
  out_classes[0] = NATIVE_SYSV_CLASS_NONE;
  out_classes[1] = NATIVE_SYSV_CLASS_NONE;
  if (size == 0)
    return false;
  native_sysv_class_t hfa = NATIVE_SYSV_CLASS_NONE;
  unsigned count = 0;
  if (aapcs_is_hfa(size, fields, field_count, &hfa, &count) && count >= 1 &&
      count <= 4) {
    out_classes[0] = hfa;
    return true;
  }
  if (size > 16) {
    out_classes[0] = NATIVE_SYSV_CLASS_MEMORY;
    return true;
  }
  out_classes[0] = aggregate_align > 8 ? NATIVE_SYSV_CLASS_AAPCS_INTEGER_A16
                                       : NATIVE_SYSV_CLASS_INTEGER;
  if (size > 8)
    out_classes[1] = NATIVE_SYSV_CLASS_INTEGER;
  return true;
}
