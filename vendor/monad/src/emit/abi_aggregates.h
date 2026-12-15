/// abi_aggregates.h — frontend-neutral aggregate ABI classification
//// Public contract
/*
 * ABI aggregate classification: the System V x86-64 eightbyte algorithm
 * and the AAPCS (ARM 32-bit) homogeneous-float-aggregate rule, expressed
 * over a neutral field view so any frontend can drive them.
 *
 * Theory. Both ABIs decide "registers or memory?" for an aggregate passed
 * by value:
 *
 *  - System V x86-64 (ABI §3.2.3, classification): compute two eightbyte
 *    classes (INTEGER / SSE) by merging each field's class into the
 *    eightbytes it overlaps; merges of different classes fall down to
 *    INTEGER. Aggregates larger than 16 bytes, misaligned-field layouts,
 *    or long-double members are MEMORY (passed by pointer). Nested
 *    aggregates classify recursively; the recursion is compositional, so
 *    a caller may either drive it through a nested resolver or pre-flatten
 *    the field list — the eightbyte merge is positional and monotone, so
 *    a flattened leaf list with true offsets yields the same classes
 *    (including unions, whose overlapping members merge independently).
 *
 *  - AAPCS (ARM, §5.4 "Homogeneous Aggregates"): an aggregate is an HFA
 *    if every member is floating-point of one uniform kind and the member
 *    count is 1..4; HFAs go in FP registers, everything else is
 *    INTEGER on the stack (with the 16-byte two-register split mirrored
 *    from SysV practice), and a >8-byte alignment promotes the A16 rule.
 *
 * The classifiers are total functions from (size, fields) to classes and
 * never allocate; callers own the flattened field array.
 */
#ifndef MONADC_EMIT_ABI_AGGREGATES_H
#define MONADC_EMIT_ABI_AGGREGATES_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  NATIVE_SYSV_CLASS_NONE = 0,
  NATIVE_SYSV_CLASS_INTEGER,
  NATIVE_SYSV_CLASS_SSE,
  NATIVE_SYSV_CLASS_MEMORY,
  /* AAPCS HFA results: homogeneous float members of one width. */
  NATIVE_SYSV_CLASS_HFA_F32,
  NATIVE_SYSV_CLASS_HFA_F64,
  /* AAPCS: integer aggregate with >8-byte alignment (passed on stack). */
  NATIVE_SYSV_CLASS_AAPCS_INTEGER_A16,
} native_sysv_class_t;

typedef enum {
  NATIVE_ABI_FIELD_INTEGER = 0, /* integral/pointer data                */
  NATIVE_ABI_FIELD_FLOAT,       /* 4-byte IEEE float                    */
  NATIVE_ABI_FIELD_DOUBLE,      /* 8-byte IEEE double                   */
  NATIVE_ABI_FIELD_LONG_DOUBLE, /* x87 80-bit — forces MEMORY (SysV)    */
  NATIVE_ABI_FIELD_HFA_F32,     /* pre-classified homogeneous f32 group */
  NATIVE_ABI_FIELD_HFA_F64,     /* pre-classified homogeneous f64 group */
} native_abi_field_kind_t;

typedef struct {
  size_t size;                /* field byte size                       */
  size_t offset;              /* offset within the aggregate           */
  unsigned align;             /* declared alignment (0 = natural)      */
  native_abi_field_kind_t kind;
  unsigned hfa_count;         /* element count for HFA_* kinds (1..4)  */
} native_abi_field_t;

/* System V x86-64: classify one aggregate into two eightbyte classes.
 * `size` is the total aggregate size (0 => MEMORY is not implied; the
 * caller should treat empty aggregates per its own ABI rules).
 * Returns false when the aggregate cannot be register-classified
 * (the caller must then pass it in memory). */
bool native_sysv_classify_aggregate(
    size_t size, const native_abi_field_t *fields, size_t field_count,
    native_sysv_class_t out_classes[2]);

/* AAPCS: HFA detection first, then the INTEGER/A16 fallback. */
bool native_aapcs_classify_aggregate(
    size_t size, size_t aggregate_align, const native_abi_field_t *fields,
    size_t field_count, native_sysv_class_t out_classes[2]);

#ifdef __cplusplus
}
#endif

#endif
