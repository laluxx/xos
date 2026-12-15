/// hir_c_abi.h — target-indexed ISO C scalar model, separate from HIR execution
//// Public data model and integer conversion contract
#ifndef MONAD_HIR_C_ABI_H
#define MONAD_HIR_C_ABI_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
  HIR_C_LP64,       /* Linux/macOS x86-64 and AArch64 */
  HIR_C_LLP64       /* Win64: long is 32 bits */
} hir_c_data_model_t;

typedef enum {
  HIR_C_BOOL, HIR_C_CHAR, HIR_C_SCHAR, HIR_C_UCHAR,
  HIR_C_SHORT, HIR_C_USHORT, HIR_C_INT, HIR_C_UINT,
  HIR_C_LONG, HIR_C_ULONG, HIR_C_LLONG, HIR_C_ULLONG,
  HIR_C_FLOAT, HIR_C_DOUBLE, HIR_C_POINTER,
  HIR_C_TYPE_COUNT
} hir_c_scalar_t;

typedef struct {
  hir_c_data_model_t model;
  bool plain_char_signed;      /* implementation-defined target policy */
} hir_c_target_t;

typedef struct {
  unsigned bits, alignment_bytes;
  bool integer, signed_integer;
  unsigned rank;               /* ordered integer conversion rank, zero if noninteger */
} hir_c_layout_t;

/* No host sizeof(), implicit compiler defaults, or accidental LP64 leakage.
 * Future frontends must use the target model when building object layouts. */
bool hir_c_scalar_layout(hir_c_target_t target,hir_c_scalar_t type,
                         hir_c_layout_t *out);
bool hir_c_integer_promote(hir_c_target_t target,hir_c_scalar_t type,
                           hir_c_scalar_t *out);
bool hir_c_usual_arithmetic(hir_c_target_t target,hir_c_scalar_t lhs,
                            hir_c_scalar_t rhs,hir_c_scalar_t *out);
#endif
