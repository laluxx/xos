/// hir_c_abi.c — explicit C scalar layouts and value-preserving conversions
//// Target-independent layout rules for the two supported 64-bit data models
#include "hir_c_abi.h"

static bool integral(hir_c_scalar_t type) {
  return type >= HIR_C_BOOL && type <= HIR_C_ULLONG;
}

bool hir_c_scalar_layout(hir_c_target_t target, hir_c_scalar_t type,
                         hir_c_layout_t *out) {
  if (!out || (target.model != HIR_C_LP64 && target.model != HIR_C_LLP64) ||
      type < 0 || type >= HIR_C_TYPE_COUNT)
    return false;
  unsigned bits = 0, alignment = 0, rank = 0;
  bool is_integer = integral(type), is_signed = false;
  switch (type) {
  case HIR_C_BOOL:
    bits = 8;
    alignment = 1;
    rank = 1;
    break;
  case HIR_C_CHAR:
  case HIR_C_SCHAR:
  case HIR_C_UCHAR:
    bits = 8;
    alignment = 1;
    rank = 2;
    break;
  case HIR_C_SHORT:
  case HIR_C_USHORT:
    bits = 16;
    alignment = 2;
    rank = 3;
    break;
  case HIR_C_INT:
  case HIR_C_UINT:
    bits = 32;
    alignment = 4;
    rank = 4;
    break;
  case HIR_C_LONG:
  case HIR_C_ULONG:
    bits = target.model == HIR_C_LP64 ? 64 : 32;
    alignment = bits / 8;
    rank = 5;
    break;
  case HIR_C_LLONG:
  case HIR_C_ULLONG:
    bits = 64;
    alignment = 8;
    rank = 6;
    break;
  case HIR_C_FLOAT:
    bits = 32;
    alignment = 4;
    break;
  case HIR_C_DOUBLE:
    bits = 64;
    alignment = 8;
    break;
  case HIR_C_POINTER:
    bits = 64;
    alignment = 8;
    break;
  default:
    return false;
  }
  is_signed = type == HIR_C_SCHAR || type == HIR_C_SHORT || type == HIR_C_INT ||
              type == HIR_C_LONG || type == HIR_C_LLONG ||
              (type == HIR_C_CHAR && target.plain_char_signed);
  *out = (hir_c_layout_t){bits, alignment, is_integer, is_signed, rank};
  return true;
}

/// C integer promotions
//// Small unsigned types promote to int when their whole range fits
bool hir_c_integer_promote(hir_c_target_t target, hir_c_scalar_t type,
                           hir_c_scalar_t *out) {
  hir_c_layout_t info;
  if (!out || !hir_c_scalar_layout(target, type, &info) || !info.integer)
    return false;
  *out = info.rank < 4 ? HIR_C_INT : type;
  return true;
}

static hir_c_scalar_t unsigned_version(hir_c_scalar_t t) {
  switch (t) {
  case HIR_C_INT:
    return HIR_C_UINT;
  case HIR_C_LONG:
    return HIR_C_ULONG;
  case HIR_C_LLONG:
    return HIR_C_ULLONG;
  default:
    return t;
  }
}

bool hir_c_usual_arithmetic(hir_c_target_t target, hir_c_scalar_t lhs,
                            hir_c_scalar_t rhs, hir_c_scalar_t *out) {
  hir_c_layout_t l, r;
  if (!out || !hir_c_integer_promote(target, lhs, &lhs) ||
      !hir_c_integer_promote(target, rhs, &rhs) ||
      !hir_c_scalar_layout(target, lhs, &l) ||
      !hir_c_scalar_layout(target, rhs, &r))
    return false;
  if (lhs == rhs) {
    *out = lhs;
    return true;
  }
  if (l.signed_integer == r.signed_integer) {
    *out = l.rank >= r.rank ? lhs : rhs;
    return true;
  }
  hir_c_scalar_t st = l.signed_integer ? lhs : rhs;
  hir_c_scalar_t ut = l.signed_integer ? rhs : lhs;
  hir_c_layout_t signed_info = l.signed_integer ? l : r;
  hir_c_layout_t unsigned_info = l.signed_integer ? r : l;
  if (unsigned_info.rank >= signed_info.rank)
    *out = ut;
  else if (signed_info.bits > unsigned_info.bits)
    *out = st;
  else
    *out = unsigned_version(st);
  return true;
}
