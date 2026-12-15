/// hir_typed.h — persistent, language-neutral HIR scalar types and ABI planning
//// Ownership, target policy, and public contracts
#ifndef MONAD_HIR_TYPED_H
#define MONAD_HIR_TYPED_H

#include "hir.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* A semantic type, not a machine register and not an optimizer proof.
 * A frontend must normalize narrow values explicitly in executable HIR;
 * attaching a type does not license no-overflow or range assumptions. */
typedef enum {
  HIR_T_VOID = 0, HIR_T_SINT = 1, HIR_T_UINT = 2,
  HIR_T_F32 = 3, HIR_T_F64 = 4, HIR_T_POINTER = 5
} hir_type_kind_t;

typedef struct {
  uint8_t kind;
  uint8_t bits;
  uint16_t address_space;
} hir_type_t;

typedef enum {
  HIR_ABI_SYSV_X86_64 = 1,
  HIR_ABI_WIN64_X86_64 = 2,
  HIR_ABI_AAPCS64 = 3
} hir_abi_t;

typedef struct {
  char *name;                 /* owned, same symbol as in module */
  hir_type_t result;
  hir_type_t *parameters;    /* owned, one per HIR function parameter */
  size_t parameter_count;
} hir_signature_t;

typedef struct {
  hir_module_t module;       /* owned verified HIR SSA functions */
  hir_abi_t abi;             /* target ABI is a required semantic policy */
  hir_signature_t *signatures;
  size_t signature_count;
} hir_typed_module_t;

bool hir_type_valid(hir_type_t type, bool allow_void);
unsigned hir_type_storage_bits(hir_type_t type, hir_abi_t abi);
void hir_typed_free(hir_typed_module_t *typed);
/* Add each function to typed.module through hir_module_add() first. Signatures
 * may be bound in any order; duplicates and incompatible IR parameter
 * representations are rejected without altering an existing signature. */
bool hir_typed_bind(hir_typed_module_t *typed, const char *name,
                    hir_type_t result, const hir_type_t *parameters,
                    size_t count, char *err, size_t err_len);
bool hir_typed_verify(const hir_typed_module_t *typed,
                      char *err, size_t err_len);
const hir_signature_t *hir_typed_find(const hir_typed_module_t *typed,
                                      const char *name);

/* Independent typed transport v1, MHTY: SHA-256 authenticates a canonical
 * type table AND the complete legacy MHIR module. Legacy MHIR remains valid
 * and unmodified. Read requires an empty destination and is failure-atomic.
 * These files are transport, NEVER a trusted optimizer proof certificate. */
bool hir_typed_write(FILE *out, const hir_typed_module_t *typed,
                     char *err, size_t err_len);
bool hir_typed_read(FILE *in, hir_typed_module_t *empty_destination,
                    char *err, size_t err_len);
bool hir_typed_digest(const hir_typed_module_t *typed, unsigned char out[32],
                      char *err, size_t err_len);

/* One strictly scalar ABI argument or return location. This is an ABI
 * classification plan, not call-frame lowering or a claim of complete C
 * compatibility (aggregates, varargs and platform extensions are excluded). */
typedef enum {
  HIR_ABI_GPR = 1, HIR_ABI_FPR = 2, HIR_ABI_STACK = 3
} hir_abi_location_kind_t;
typedef struct {
  hir_abi_location_kind_t kind;
  uint16_t index;          /* integer/floating register number */
  uint32_t stack_offset;   /* relative to first argument area; Win64 +32 */
} hir_abi_location_t;
typedef struct {
  hir_abi_location_t result;
  hir_abi_location_t *arguments; /* owned */
  size_t argument_count;
  uint32_t outgoing_stack_bytes; /* 16-byte aligned, includes Win64 shadow */
} hir_abi_plan_t;
bool hir_abi_classify(hir_abi_t abi, const hir_signature_t *signature,
                      hir_abi_plan_t *empty_destination,
                      char *err, size_t err_len);
void hir_abi_plan_free(hir_abi_plan_t *plan);

#endif
