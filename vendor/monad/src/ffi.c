#include "ffi.h"
#include "codegen.h"
#include "compat.h"
#include "compiler_diagnostic.h"
#include "env.h"
#include "module.h"
#include "types.h"
#include <clang-c/Index.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#if !defined(_WIN32)
#include <dlfcn.h>
#endif
#include <llvm-c/Core.h>

/// Helpers

static bool ffi_debug_enabled(const MonDiagnosticPolicy *policy) {
  const char *value = getenv("MONAD_FFI_DEBUG");
  return value && value[0] && strcmp(value, "0") != 0 &&
         (!policy || policy->format != MON_DIAGNOSTIC_FORMAT_JSON);
}

static void ffi_debug_log(bool enabled, const char *format, ...) {
  if (!enabled)
    return;
  fputs("[ffi-debug] ", stderr);
  va_list args;
  va_start(args, format);
  vfprintf(stderr, format, args);
  va_end(args);
  fputc('\n', stderr);
}

static char *my_strdup(const char *s) {
  if (!s)
    return NULL;
  size_t n = strlen(s);
  char *r = malloc(n + 1);
  memcpy(r, s, n + 1);
  return r;
}

static bool file_exists(const char *path) {
  struct stat st;
  return stat(path, &st) == 0;
}

/// FFI Context lifecycle

FFIContext *ffi_context_create(void) {
  FFIContext *ctx = calloc(1, sizeof(FFIContext));
  if (!ctx)
    return NULL;
  mon_diag_policy_init(&ctx->diagnostic_policy);
  ctx->emit_diagnostics = true;
  ctx->function_cap = 64;
  ctx->constant_cap = 256;
  ctx->struct_cap = 64;
  ctx->included_cap = 512;
  ctx->functions = malloc(sizeof(FFIFunction) * ctx->function_cap);
  ctx->constants = malloc(sizeof(FFIConstant) * ctx->constant_cap);
  ctx->structs = malloc(sizeof(FFIStruct) * ctx->struct_cap);
  ctx->included = malloc(sizeof(char *) * ctx->included_cap);
  ctx->injected_into_cap = 64;
  ctx->injected_into_count = 0;
  ctx->injected_into = malloc(sizeof(char *) * ctx->injected_into_cap);
  ctx->wm_functions = calloc(ctx->injected_into_cap, sizeof(int));
  ctx->wm_structs = calloc(ctx->injected_into_cap, sizeof(int));
  ctx->wm_constants = calloc(ctx->injected_into_cap, sizeof(int));
  return ctx;
}

void ffi_context_free(FFIContext *ctx) {
  if (!ctx)
    return;
  for (int i = 0; i < ctx->function_count; i++) {
    free(ctx->functions[i].name);
    free(ctx->functions[i].doc);
    for (int j = 0; j < ctx->functions[i].param_count; j++) {
      free(ctx->functions[i].params[j].name);
      type_free(ctx->functions[i].params[j].type);
    }
    free(ctx->functions[i].params);
    type_free(ctx->functions[i].return_type);
  }
  free(ctx->functions);
  for (int i = 0; i < ctx->constant_count; i++) {
    free(ctx->constants[i].name);
    free(ctx->constants[i].str_value);
  }
  free(ctx->constants);
  for (int i = 0; i < ctx->struct_count; i++) {
    free(ctx->structs[i].name);
    for (int j = 0; j < ctx->structs[i].field_count; j++) {
      free(ctx->structs[i].fields[j].name);
      type_free(ctx->structs[i].fields[j].type);
    }
    free(ctx->structs[i].fields);
  }
  free(ctx->structs);
  for (int i = 0; i < ctx->included_count; i++)
    free(ctx->included[i]);
  free(ctx->included);
  for (int i = 0; i < ctx->include_root_count; i++)
    free(ctx->include_roots[i]);
  free(ctx->include_roots);
  for (int i = 0; i < ctx->injected_into_count; i++)
    free(ctx->injected_into[i]);
  free(ctx->injected_into);
  free(ctx->wm_functions);
  free(ctx->wm_structs);
  free(ctx->wm_constants);
  free(ctx);
}

/// Type mapping  C spelling -> Monad Type*

Type *ffi_map_c_type(const char *s) {
  if (!s)
    return type_unknown();

  /* void */
  if (strcmp(s, "void") == 0)
    return NULL; /* NULL signals void return to inject */

  /* bool */
  if (strcmp(s, "_Bool") == 0 || strcmp(s, "bool") == 0)
    return type_bool();

  /* char — signed char and plain char map to Char,
   * unsigned char is a numeric byte type, maps to U8  */
  if (strcmp(s, "char") == 0 || strcmp(s, "signed char") == 0)
    return type_char();
  if (strcmp(s, "unsigned char") == 0)
    return type_u8();

  /* 8-bit */
  if (strstr(s, "int8_t") || strcmp(s, "signed char") == 0)
    return type_i8();
  if (strstr(s, "uint8_t"))
    return type_u8();

  /* 16-bit */
  if (strstr(s, "int16_t") || strcmp(s, "short") == 0 ||
      strcmp(s, "signed short") == 0 || strcmp(s, "short int") == 0)
    return type_i16();
  if (strstr(s, "uint16_t") || strcmp(s, "unsigned short") == 0 ||
      strcmp(s, "unsigned short int") == 0)
    return type_u16();

  /* 32-bit */
  if (strstr(s, "int32_t") || strcmp(s, "int") == 0 ||
      strcmp(s, "signed int") == 0 || strcmp(s, "signed") == 0 ||
      strcmp(s, "unsigned int") == 0 || strcmp(s, "unsigned") == 0)
    return type_i32();
  if (strstr(s, "uint32_t") || strcmp(s, "unsigned int") == 0 ||
      strcmp(s, "unsigned") == 0)
    return type_u32();

  /* 64-bit */
  if (strstr(s, "int64_t") || strcmp(s, "long") == 0 ||
      strcmp(s, "long int") == 0 || strcmp(s, "signed long") == 0 ||
      strcmp(s, "long long") == 0 || strcmp(s, "signed long long") == 0)
    return type_i64();
  if (strstr(s, "uint64_t") || strcmp(s, "unsigned long") == 0 ||
      strcmp(s, "unsigned long long") == 0 || strcmp(s, "size_t") == 0 ||
      strcmp(s, "uintptr_t") == 0 || strcmp(s, "ptrdiff_t") == 0)
    return type_u64();

  /* float / double */
  if (strcmp(s, "float") == 0)
    return type_f32();
  if (strcmp(s, "double") == 0)
    return type_float(); /* Float = f64 */
  if (strcmp(s, "long double") == 0)
    return type_float();

  /* const char * — treat as String (must come before generic pointer catch) */
  if (strstr(s, "char") && strchr(s, '*'))
    return type_string();

  /* Pointer to named struct — extract base name and return layout ref */
  if (strchr(s, '*')) {
    /* Extract the base type name before the '*' and any qualifiers */
    char base[256];
    strncpy(base, s, sizeof(base) - 1);
    base[sizeof(base) - 1] = '\0';
    /* Strip trailing spaces and '*' */
    char *star = strchr(base, '*');
    if (star)
      *star = '\0';
    /* Strip trailing spaces */
    char *end = base + strlen(base) - 1;
    while (end > base && (*end == ' ' || *end == '\t'))
      *end-- = '\0';
    /* Strip leading "const ", "struct ", "unsigned " etc. */
    char *start = base;
    if (strncmp(start, "const ", 6) == 0)
      start += 6;
    if (strncmp(start, "struct ", 7) == 0)
      start += 7;
    /* Strip trailing spaces again after prefix removal */
    end = start + strlen(start) - 1;
    while (end > start && (*end == ' ' || *end == '\t'))
      *end-- = '\0';
    /* Named struct pointer (uppercase) — copy to heap before passing */
    if (start[0] && isupper((unsigned char)start[0])) {
      char *heap_name = strdup(start);
      Type *t = type_layout_ref(heap_name);
      free(heap_name);
      return t;
    }
    /* Primitive pointer — wrap in type_ptr with mapped pointee */
    if (strcmp(start, "float") == 0)
      return type_ptr(type_f32());
    if (strcmp(start, "double") == 0)
      return type_ptr(type_float());
    if (strcmp(start, "int") == 0)
      return type_ptr(type_i32());
    if (strcmp(start, "unsigned int") == 0)
      return type_ptr(type_u32());
    if (strcmp(start, "unsigned char") == 0)
      return type_ptr(type_u8());
    if (strcmp(start, "unsigned short") == 0)
      return type_ptr(type_u16());
    if (strcmp(start, "short") == 0)
      return type_ptr(type_i16());
    if (strcmp(start, "void") == 0)
      return type_ptr(NULL);
    /* Unknown pointer — opaque hex */
    return type_unknown();
  }

  /* Array types: BaseType [Size] */
  const char *bracket = strchr(s, '[');
  if (bracket) {
    char base[256];
    size_t blen = bracket - s;
    if (blen >= sizeof(base))
      blen = sizeof(base) - 1;
    strncpy(base, s, blen);
    base[blen] = '\0';
    /* Strip trailing spaces from base name */
    while (blen > 0 && (base[blen - 1] == ' ' || base[blen - 1] == '\t'))
      base[--blen] = '\0';
    int arr_size = atoi(bracket + 1);
    return type_arr(ffi_map_c_type(base), arr_size);
  }

  /* Named struct/typedef — return a layout reference by name */
  const char *clean_name = s;
  if (strncmp(clean_name, "const ", 6) == 0)
    clean_name += 6; // six
  if (strncmp(clean_name, "struct ", 7) == 0)
    clean_name += 7; // seven
  return type_layout_ref(clean_name);
}

/// Clang visitor state

typedef struct {
  FFIContext *ffi;
  bool in_system_header;
  bool debug;
} VisitorState;

static bool already_included(FFIContext *ctx, const char *name) {
  for (int i = 0; i < ctx->included_count; i++)
    if (strcmp(ctx->included[i], name) == 0)
      return true;
  return false;
}

static bool already_have_function(FFIContext *ctx, const char *name) {
  for (int i = 0; i < ctx->function_count; i++)
    if (strcmp(ctx->functions[i].name, name) == 0)
      return true;
  return false;
}

static void ffi_parse_struct_macros(FFIContext *ctx, const char *header_path);

static bool already_have_constant(FFIContext *ctx, const char *name) {
  for (int i = 0; i < ctx->constant_count; i++)
    if (strcmp(ctx->constants[i].name, name) == 0)
      return true;
  return false;
}

static void ffi_add_function(FFIContext *ctx, FFIFunction fn) {
  if (ctx->function_count >= ctx->function_cap) {
    ctx->function_cap *= 2;
    ctx->functions =
        realloc(ctx->functions, sizeof(FFIFunction) * ctx->function_cap);
  }
  ctx->functions[ctx->function_count++] = fn;
}

/* C aggregates cross the foreign boundary by value.  Monad keeps layout
 * values behind pointers internally, but exposing that representation in an
 * LLVM function declaration changes the platform ABI and makes callees read
 * pointer bits as fields. */
static LLVMTypeRef ffi_abi_type_to_llvm(CodegenContext *cg, Type *type) {
  if (!type || type->kind != TYPE_LAYOUT)
    return type_to_llvm(cg, type);

  Type *full = type;
  if (type->layout_field_count == 0 && type->layout_name) {
    Type *registered = env_lookup_layout(cg->env, type->layout_name);
    if (registered)
      full = registered;
  }
  if (full->layout_is_scalar && full->layout_field_count == 1)
    return type_to_llvm(cg, full->layout_fields[0].type);

  /* Clang's x86-64 C ABI coerces small plain aggregates into integer
   * registers. Keep declarations compatible with the header-generated
   * object code in both argument and return position. */
  if (full->layout_total_size > 0 && full->layout_total_size <= 4)
    return LLVMInt32TypeInContext(cg->context);
  if (full->layout_total_size > 4 && full->layout_total_size <= 8)
    return LLVMInt64TypeInContext(cg->context);

  (void)type_to_llvm(cg, full);
  if (full->layout_name) {
    char name[256];
    snprintf(name, sizeof(name), "layout.%s", full->layout_name);
    LLVMTypeRef aggregate = LLVMGetTypeByName2(cg->context, name);
    if (aggregate)
      return aggregate;
  }
  return type_to_llvm(cg, type);
}

static void ffi_add_constant(FFIContext *ctx, FFIConstant c) {
  if (ctx->constant_count >= ctx->constant_cap) {
    ctx->constant_cap *= 2;
    ctx->constants =
        realloc(ctx->constants, sizeof(FFIConstant) * ctx->constant_cap);
  }
  ctx->constants[ctx->constant_count++] = c;
}

/// Struct visitors

static bool already_have_struct(FFIContext *ctx, const char *name) {
  for (int i = 0; i < ctx->struct_count; i++)
    if (strcmp(ctx->structs[i].name, name) == 0)
      return true;
  return false;
}

static enum CXChildVisitResult
ffi_count_fields(CXCursor cursor, CXCursor parent, CXClientData data) {
  (void)parent;
  if (clang_getCursorKind(cursor) == CXCursor_FieldDecl)
    (*(int *)data)++;
  return CXChildVisit_Continue;
}

typedef struct {
  FFIStruct *s;
  int idx;
  bool debug;
} FieldVisitState;

static enum CXChildVisitResult field_visitor(CXCursor cursor, CXCursor parent,
                                             CXClientData client_data) {
  (void)parent;
  FieldVisitState *fs = (FieldVisitState *)client_data;
  if (clang_getCursorKind(cursor) != CXCursor_FieldDecl)
    return CXChildVisit_Continue;
  if (fs->idx >= fs->s->field_count)
    return CXChildVisit_Continue;

  CXString fname = clang_getCursorSpelling(cursor);
  CXType ftype = clang_getCursorType(cursor);
  CXType canon = clang_getCanonicalType(ftype);

  fs->s->fields[fs->idx].name = my_strdup(clang_getCString(fname));

  /* Use the canonical type kind directly for accurate size mapping.
   * Spelling-based mapping fails for enums ("enum VkStructureType" → unknown)
   * and for typedefs that resolve to primitive sizes. */
  Type *field_type;
  enum CXTypeKind ck = canon.kind;
  if (ck == CXType_Enum) {
    /* Enums are always i32 in C */
    field_type = type_i32();
  } else if (ck == CXType_Bool) {
    field_type = type_bool();
  } else if (ck == CXType_UChar || ck == CXType_Char_U) {
    field_type = type_u8();
  } else if (ck == CXType_SChar || ck == CXType_Char_S) {
    field_type = type_char();
  } else if (ck == CXType_UShort) {
    field_type = type_u16();
  } else if (ck == CXType_Short) {
    field_type = type_i16();
  } else if (ck == CXType_UInt) {
    field_type = type_u32();
  } else if (ck == CXType_Int) {
    field_type = type_i32();
  } else if (ck == CXType_ULong || ck == CXType_ULongLong) {
    field_type = type_u64();
  } else if (ck == CXType_Long || ck == CXType_LongLong) {
    field_type = type_i64();
  } else if (ck == CXType_Float) {
    field_type = type_f32();
  } else if (ck == CXType_Double || ck == CXType_LongDouble) {
    field_type = type_float();
  } else if (ck == CXType_Record) {
    /* Embedded struct by value — mark as inline */
    CXString ftype_s = clang_getTypeSpelling(canon);
    field_type = ffi_map_c_type(clang_getCString(ftype_s));
    if (field_type && field_type->kind == TYPE_LAYOUT) {
      field_type->layout_is_inline = true;
      ffi_debug_log(fs->debug, "inline field %s.%s has C type %s",
                    fs->s->name ? fs->s->name : "?",
                    fs->s->fields[fs->idx].name ? fs->s->fields[fs->idx].name
                                                : "?",
                    clang_getCString(ftype_s));
    }
    clang_disposeString(ftype_s);
  } else {
    /* Fall back to spelling-based mapping for pointers, structs, arrays */
    CXString ftype_s = clang_getTypeSpelling(canon);
    field_type = ffi_map_c_type(clang_getCString(ftype_s));
    clang_disposeString(ftype_s);
  }

  fs->s->fields[fs->idx].type = field_type;
  fs->idx++;

  clang_disposeString(fname);
  return CXChildVisit_Continue;
}

/// Clang AST visitor

static enum CXChildVisitResult visitor(CXCursor cursor, CXCursor parent,
                                       CXClientData client_data) {
  (void)parent;
  VisitorState *state = (VisitorState *)client_data;
  FFIContext *ffi = state->ffi;

  /* If the user explicitly included a system header (like stdlib.h),
   * we MUST process its contents even if they are marked as system headers. */
  CXSourceLocation loc = clang_getCursorLocation(cursor);
  if (clang_Location_isInSystemHeader(loc)) {
    if (!state->in_system_header)
      return CXChildVisit_Continue;
  }

  /* Track all header files we visit so ffi_parse_struct_macros can
   * scan them all for macros clang's evaluator missed */
  {
    CXFile file;
    unsigned line, col, offset;
    clang_getExpansionLocation(loc, &file, &line, &col, &offset);
    if (file) {
      CXString fname = clang_getFileName(file);
      const char *fpath = clang_getCString(fname);
      if (fpath && fpath[0] && !already_included(state->ffi, fpath))
        state->ffi->included[state->ffi->included_count++] = my_strdup(fpath);
      clang_disposeString(fname);
    }
  }

  enum CXCursorKind kind = clang_getCursorKind(cursor);

  /* Recurse into extern "C" blocks and enum declarations */
  if (kind == CXCursor_LinkageSpec || kind == CXCursor_EnumDecl) {
    return CXChildVisit_Recurse;
  }

  /* ── Function declarations ─────────────────────────────────────────── */

  if (kind == CXCursor_FunctionDecl) {
    CXString cx_name = clang_getCursorSpelling(cursor);
    const char *name = clang_getCString(cx_name);

    if (name && name[0] && !already_have_function(ffi, name)) {
      CXType fn_type = clang_getCursorType(cursor);
      CXType ret_cx = clang_getResultType(fn_type);
      CXType ret_canon = clang_getCanonicalType(ret_cx);
      CXString ret_s = clang_getTypeSpelling(ret_cx);

      FFIFunction fn = {0};
      fn.name = my_strdup(name);
      /* Use canonical kind for return type, same as field_visitor */
      switch (ret_canon.kind) {
      case CXType_Void:
        fn.return_type = NULL;
        break;
      case CXType_Enum:
        fn.return_type = type_i32();
        break;
      case CXType_Bool:
        fn.return_type = type_bool();
        break;
      case CXType_UChar:
      case CXType_Char_U:
        fn.return_type = type_u8();
        break;
      case CXType_SChar:
      case CXType_Char_S:
        fn.return_type = type_char();
        break;
      case CXType_UShort:
        fn.return_type = type_u16();
        break;
      case CXType_Short:
        fn.return_type = type_i16();
        break;
      case CXType_UInt:
        fn.return_type = type_u32();
        break;
      case CXType_Int:
        fn.return_type = type_i32();
        break;
      case CXType_ULong:
      case CXType_ULongLong:
        fn.return_type = type_u64();
        break;
      case CXType_Long:
      case CXType_LongLong:
        fn.return_type = type_i64();
        break;
      case CXType_Float:
        fn.return_type = type_f32();
        break;
      case CXType_Double:
      case CXType_LongDouble:
        fn.return_type = type_float();
        break;
      case CXType_Pointer:
      case CXType_BlockPointer: {
        CXType pointee = clang_getPointeeType(ret_canon);
        CXString pointee_s = clang_getTypeSpelling(pointee);
        fn.return_type = type_ptr(ffi_map_c_type(clang_getCString(pointee_s)));
        clang_disposeString(pointee_s);
        break;
      }
      default:
        fn.return_type = ffi_map_c_type(clang_getCString(ret_s));
        break;
      }
      fn.variadic = clang_isFunctionTypeVariadic(fn_type);

      int nparams = clang_Cursor_getNumArguments(cursor);
      fn.param_count = nparams;
      fn.params = nparams > 0 ? malloc(sizeof(FFIParam) * nparams) : NULL;

      for (int i = 0; i < nparams; i++) {
        CXCursor arg = clang_Cursor_getArgument(cursor, i);
        CXString aname_s = clang_getCursorSpelling(arg);
        CXType atype_cx = clang_getCursorType(arg);
        CXType atype_can = clang_getCanonicalType(atype_cx);
        CXString atype_s = clang_getTypeSpelling(atype_cx);

        const char *aname = clang_getCString(aname_s);
        fn.params[i].name = (aname && aname[0]) ? my_strdup(aname) : NULL;
        switch (atype_can.kind) {
        case CXType_Enum:
          fn.params[i].type = type_i32();
          break;
        case CXType_Bool:
          fn.params[i].type = type_bool();
          break;
        case CXType_UChar:
        case CXType_Char_U:
          fn.params[i].type = type_u8();
          break;
        case CXType_SChar:
        case CXType_Char_S:
          fn.params[i].type = type_char();
          break;
        case CXType_UShort:
          fn.params[i].type = type_u16();
          break;
        case CXType_Short:
          fn.params[i].type = type_i16();
          break;
        case CXType_UInt:
          fn.params[i].type = type_u32();
          break;
        case CXType_Int:
          fn.params[i].type = type_i32();
          break;
        case CXType_ULong:
        case CXType_ULongLong:
          fn.params[i].type = type_u64();
          break;
        case CXType_Long:
        case CXType_LongLong:
          fn.params[i].type = type_i64();
          break;
        case CXType_Float:
          fn.params[i].type = type_f32();
          break;
        case CXType_Double:
        case CXType_LongDouble:
          fn.params[i].type = type_float();
          break;
        case CXType_Pointer:
        case CXType_BlockPointer: {
          CXType pointee = clang_getPointeeType(atype_can);
          CXString pointee_s = clang_getTypeSpelling(pointee);
          fn.params[i].type =
              type_ptr(ffi_map_c_type(clang_getCString(pointee_s)));
          clang_disposeString(pointee_s);
          break;
        }
        default:
          fn.params[i].type = ffi_map_c_type(clang_getCString(atype_s));
          break;
        }

        clang_disposeString(aname_s);
        clang_disposeString(atype_s);
      }

      ffi_add_function(ffi, fn);
      clang_disposeString(ret_s);
    }
    clang_disposeString(cx_name);
    return CXChildVisit_Continue;
  }

  /* ── Enum constants ────────────────────────────────────────────────── */
  if (kind == CXCursor_EnumConstantDecl) {
    CXString cx_name = clang_getCursorSpelling(cursor);
    const char *name = clang_getCString(cx_name);
    if (name && name[0] && !already_have_constant(ffi, name)) {
      FFIConstant c = {0};
      c.name = my_strdup(name);
      c.value = clang_getEnumConstantDeclValue(cursor);
      c.is_float = false;
      ffi_add_constant(ffi, c);
    }
    clang_disposeString(cx_name);
    return CXChildVisit_Continue;
  }

  /* ── Macro definitions ─────────────────────────────────────────────── */
  if (kind == CXCursor_MacroDefinition) {
    CXString cx_name = clang_getCursorSpelling(cursor);
    const char *name = clang_getCString(cx_name);

    /* Only process simple ALL_CAPS or known constant macros */
    if (name && name[0] && !already_have_constant(ffi, name)) {
      /* We can't evaluate arbitrary macros without preprocessing.
       * Use clang_Cursor_Evaluate to get numeric values where possible. */
      CXEvalResult eval = clang_Cursor_Evaluate(cursor);
      if (eval) {
        CXEvalResultKind ek = clang_EvalResult_getKind(eval);
        FFIConstant c = {0};
        c.name = my_strdup(name);
        if (ek == CXEval_Int) {
          c.value = clang_EvalResult_getAsLongLong(eval);
          c.is_float = false;
          ffi_add_constant(ffi, c);
        } else if (ek == CXEval_Float) {
          c.float_value = clang_EvalResult_getAsDouble(eval);
          c.is_float = true;
          ffi_add_constant(ffi, c);
        } else {
          free(c.name); /* string/other — skip for now */
        }
        clang_EvalResult_dispose(eval);
      }
    }
    clang_disposeString(cx_name);
    return CXChildVisit_Continue;
  }

  /* ── Struct / typedef struct ───────────────────────────────────────── */
  if (kind == CXCursor_StructDecl || kind == CXCursor_TypedefDecl) {
    CXString cx_name = clang_getCursorSpelling(cursor);
    const char *name = clang_getCString(cx_name);

    /* Handle typedef aliases: typedef Texture Texture2D */
    if (kind == CXCursor_TypedefDecl && name && name[0]) {
      CXType cx_type = clang_getCursorType(cursor);
      CXType canon = clang_getCanonicalType(cx_type);
      if (canon.kind != CXType_Record) {
        /* Scalar typedef: uint64_t alias, opaque pointer, etc.
         * e.g. VK_DEFINE_NON_DISPATCHABLE_HANDLE(VkImage) */
        if (!already_have_struct(ffi, name)) {
          CXString canon_s = clang_getTypeSpelling(canon);
          if (ffi->struct_count >= ffi->struct_cap) {
            ffi->struct_cap *= 2;
            ffi->structs =
                realloc(ffi->structs, sizeof(FFIStruct) * ffi->struct_cap);
          }
          if (ffi->struct_count >= ffi->struct_cap) {
            ffi->struct_cap *= 2;
            ffi->structs =
                realloc(ffi->structs, sizeof(FFIStruct) * ffi->struct_cap);
          }
          int scalar_idx = ffi->struct_count++;
          memset(&ffi->structs[scalar_idx], 0, sizeof(FFIStruct));
          ffi->structs[scalar_idx].name = my_strdup(name);
          ffi->structs[scalar_idx].alias_of =
              my_strdup(clang_getCString(canon_s));
          ffi->structs[scalar_idx].field_count = 0;
          ffi->structs[scalar_idx].fields = NULL;
          ffi->structs[scalar_idx].is_scalar_typedef = true;
          clang_disposeString(canon_s);
        }
        clang_disposeString(cx_name);
        return CXChildVisit_Continue;
      }
      if (canon.kind == CXType_Record) {
        CXString canon_s = clang_getTypeSpelling(canon);
        const char *canon_raw = clang_getCString(canon_s);
        /* Strip "struct " prefix */
        const char *canon_name =
            (strncmp(canon_raw, "struct ", 7) == 0) ? canon_raw + 7 : canon_raw;
        if (strcmp(name, canon_name) != 0 && !already_have_struct(ffi, name)) {
          if (ffi->struct_count >= ffi->struct_cap) {
            ffi->struct_cap *= 2;
            ffi->structs =
                realloc(ffi->structs, sizeof(FFIStruct) * ffi->struct_cap);
          }
          FFIStruct *s = &ffi->structs[ffi->struct_count++];
          memset(s, 0, sizeof(FFIStruct));
          s->name = my_strdup(name);
          s->alias_of = my_strdup(canon_name);
          s->field_count = 0;
          s->fields = NULL;
        }
        clang_disposeString(canon_s);
        clang_disposeString(cx_name);
        return CXChildVisit_Continue;
      }
    }

    if (name && name[0] && !already_have_struct(ffi, name)) {
      int n_fields = 0;
      clang_visitChildren(cursor, ffi_count_fields, &n_fields);

      if (n_fields > 0) {
        /* Get size BEFORE any realloc that visitChildren may trigger */
        CXType cx_type = clang_getCursorType(cursor);
        CXType canon = clang_getCanonicalType(cx_type);
        long long sz = clang_Type_getSizeOf(canon);

        /* Build a temporary struct on the stack — do NOT take a
         * pointer into ffi->structs until after field_visitor runs,
         * because clang_visitChildren may recurse into nested struct
         * declarations which call ffi_add_struct → realloc,
         * invalidating any pointer we hold into the array.        */
        FFIStruct tmp;
        memset(&tmp, 0, sizeof(tmp));
        tmp.name = my_strdup(name);
        tmp.field_count = n_fields;
        tmp.fields = calloc(n_fields, sizeof(FFIStructField));
        tmp.packed = false;
        tmp.size_bytes = (sz > 0) ? (int)sz : 0;

        FieldVisitState fs = {.s = &tmp, .idx = 0, .debug = state->debug};
        clang_visitChildren(cursor, field_visitor, &fs);

        /* Now safe to grow the array and copy in */
        if (ffi->struct_count >= ffi->struct_cap) {
          ffi->struct_cap *= 2;
          ffi->structs =
              realloc(ffi->structs, sizeof(FFIStruct) * ffi->struct_cap);
        }
        ffi->structs[ffi->struct_count++] = tmp;
      }
    }
    clang_disposeString(cx_name);
    return CXChildVisit_Recurse;
  }

  return CXChildVisit_Continue;
}

/// Header resolution

char *ffi_resolve_header(const char *name, bool system) {
  if (!system) {
    /* Local header — check cwd first */
    if (file_exists(name))
      return my_strdup(name);
  }

  /* Standard system include paths */
  static const char *sys_paths[] = {"/usr/include", "/usr/local/include",
                                    "/usr/lib/clang/include",
                                    "/usr/include/x86_64-linux-gnu", NULL};

  for (int i = 0; sys_paths[i]; i++) {
    char buf[512];
    snprintf(buf, sizeof(buf), "%s/%s", sys_paths[i], name);
    if (file_exists(buf))
      return my_strdup(buf);
  }

  /* Let clang find it via its own search path by returning the name */
  return my_strdup(name);
}

/// Docstring extraction

/* Extract a docstring for `fname` from the header source text.
 * Handles three patterns:
 *   1. Trailing //  comment on the same line as the declaration
 *   2. Trailing / * * / comment on the same line
 *   3. Preceding block comment / * ... * / immediately above the declaration
 * Returns a malloc'd string or NULL. */
static char *extract_doc_for_function(const char *src, const char *fname) {
  if (!src || !fname)
    return NULL;

  /* Build a pattern that matches the function declaration line:
   * look for "fname(" not preceded by -> or * (excludes comments/calls) */
  const char *p = src;
  while (*p) {
    /* Find next occurrence of fname( */
    const char *found = strstr(p, fname);
    if (!found)
      break;

    /* Must be followed by '(' possibly with spaces and newlines */
    const char *after = found + strlen(fname);
    while (*after == ' ' || *after == '\t' || *after == '\n' ||
           *after == '\r' || *after == '\\')
      after++;
    if (*after != '(') {
      p = found + 1;
      continue;
    }

    if (found > src) {
      char immediately_before = *(found - 1);
      if (immediately_before == '_' ||
          isalnum((unsigned char)immediately_before)) {
        p = found + 1;
        continue;
      }
      if (found >= src + 2 && *(found - 1) == ' ' && *(found - 2) == '>') {
        p = found + 1;
        continue;
      }
    }

    /* Reject if the line is a comment line — skip to next occurrence */
    {
      const char *ls = found;
      while (ls > src && *(ls - 1) != '\n')
        ls--;
      const char *lp = ls;
      while (*lp == ' ' || *lp == '\t')
        lp++;
      if (lp[0] == '/' || lp[0] == '*' || (lp[0] == '*') ||
          strstr(ls, "//") < found) {
        /* Check if any // appears before fname on this line */
        const char *sl2 = ls;
        bool in_comment = false;
        while (sl2 < found) {
          if (sl2[0] == '/' && sl2[1] == '/') {
            in_comment = true;
            break;
          }
          if (sl2[0] == '/' && sl2[1] == '*') {
            in_comment = true;
            break;
          }
          if (sl2[0] == '*' && sl2 == lp) {
            in_comment = true;
            break;
          }
          sl2++;
        }
        if (in_comment) {
          p = found + 1;
          continue;
        }
      }
    }

    /* Found a real declaration — find the end of this line */
    const char *line_start = found;
    while (line_start > src && *(line_start - 1) != '\n')
      line_start--;
    const char *line_end = found;
    while (*line_end && *line_end != '\n')
      line_end++;

    // Pattern 1 & 2: trailing // or /* comment on same line */
    const char *comment = NULL;
    /* Search for // after the declaration */
    const char *sl = strstr(found, "//");
    if (sl && sl < line_end)
      comment = sl + 2;
    if (!comment) {
      // Search for /* ... */ on same line */
      const char *ml = strstr(found, "/*");
      if (ml && ml < line_end) {
        ml += 2;
        while (*ml == ' ' || *ml == '*')
          ml++;
        comment = ml;
      }
    }
    if (comment) {
      while (*comment == ' ' || *comment == '\t')
        comment++;
      // Trim trailing whitespace and */ and newline */
      const char *cend = comment;
      while (*cend && *cend != '\n')
        cend++;
      // Strip trailing */ */
      while (cend > comment && (*(cend - 1) == ' ' || *(cend - 1) == '\t' ||
                                *(cend - 1) == '/' || *(cend - 1) == '*'))
        cend--;
      if (cend > comment)
        return strndup(comment, cend - comment);
    }

    // Pattern 3: preceding block comment /* ... */
    // Walk backward from line_start to find a closing */
    {
      /* Step 1: from line_start go backward skipping whitespace/newlines */
      const char *back = line_start;
      if (back > src)
        back--; /* step over the \n before this line */
      while (back > src &&
             (*back == '\n' || *back == '\r' || *back == ' ' || *back == '\t'))
        back--;
      /* back now points at the last non-whitespace char before our line.
       * For a block comment it should be '/' with '*' before it: ...* / */
      if (back > src && *back == '/' && *(back - 1) == '*') {
        const char *close = back - 1; /* points at '*' of closing * / */
        /* Step 2: find the opening / * walking backward */
        const char *open = close - 1;
        while (open > src) {
          if (*open == '*' && open > src && *(open - 1) == '/')
            break;
          open--;
        }
        if (open > src && *(open - 1) == '/') {
          const char *content = open + 1; /* skip the '*' of opening */
          // skip whitespace/newline immediately after opening /*
          while (*content == ' ' || *content == '\t' || *content == '\n' ||
                 *content == '\r')
            content++;
          /* skip leading * on first line if present */
          if (*content == '*' && *(content + 1) != '/')
            content++;
          while (*content == ' ' || *content == '\t')
            content++;
          /* Step 3: collect text, stripping leading ' * ' per line */
          char buf[2048] = {0};
          int bi = 0;
          const char *cp = content;
          while (cp < close && bi < (int)sizeof(buf) - 2) {
            /* Skip leading whitespace, '*', newlines at line start */
            if (*cp == '\n' || *cp == '\r') {
              cp++;
              /* skip leading whitespace and * on next line */
              while (*cp == ' ' || *cp == '\t')
                cp++;
              if (*cp == '*' && *(cp + 1) != '/')
                cp++;
              while (*cp == ' ' || *cp == '\t')
                cp++;
              /* empty line = keep as \n\n, continuation = space */
              if (*cp == '\n' || *cp == '\r') {
                buf[bi++] = '\n';
                buf[bi++] = '\n';
              } else {
                if (bi > 0 && buf[bi - 1] != ' ' && buf[bi - 1] != '\n')
                  buf[bi++] = ' ';
              }
              continue;
            }
            buf[bi++] = *cp++;
          }
          /* Trim trailing whitespace */
          while (bi > 0 && (buf[bi - 1] == ' ' || buf[bi - 1] == '\t' ||
                            buf[bi - 1] == '\n'))
            bi--;
          buf[bi] = '\0';
          if (bi > 0)
            return strdup(buf);
        }
      }
    }

    /* Found the declaration but no comment — stop */
    return NULL;
  }
  return NULL;
}

static void ffi_report_header_parse_error(FFIContext *ctx, const char *file,
                                          uint32_t line, uint32_t column,
                                          uint32_t end_column,
                                          const char *message) {
  if (!ctx || !ctx->emit_diagnostics)
    return;
  if (mon_diag_emit(stderr, &ctx->diagnostic_policy,
                    MON_DIAG_FFI_HEADER_PARSE_FAILED, file, line, column, line,
                    end_column, message) &&
      ctx->diagnostic_failed)
    *ctx->diagnostic_failed = true;
}

static void ffi_forget_last_header(FFIContext *ctx, char *resolved_path) {
  if (ctx && ctx->included_count > 0 &&
      ctx->included[ctx->included_count - 1] == resolved_path) {
    ctx->included[--ctx->included_count] = NULL;
  }
  if (ctx && ctx->include_root_count > 0 &&
      strcmp(ctx->include_roots[ctx->include_root_count - 1], resolved_path) ==
          0) {
    free(ctx->include_roots[--ctx->include_root_count]);
    ctx->include_roots[ctx->include_root_count] = NULL;
  }
  free(resolved_path);
}

/// Main parse entry point

bool ffi_parse_header(FFIContext *ctx, const char *header_path,
                      bool system_include) {
  if (!ctx || !header_path)
    return false;
  bool debug = ffi_debug_enabled(&ctx->diagnostic_policy);
  /* Avoid double-parsing — check both the raw name and resolved path */
  if (already_included(ctx, header_path))
    return true;
  char *resolved_early = ffi_resolve_header(header_path, system_include);
  bool already = already_included(ctx, resolved_early);
  free(resolved_early);
  if (already)
    return true;

  int prior_root_count = ctx->include_root_count;

  /* Record the explicit root separately from transitive includes.  Only
   * explicit roots are replayed with -include for dependent headers; feeding
   * every system sub-header back to Clang makes private libc headers look like
   * direct user includes. */
  if (ctx->include_root_count >= ctx->include_root_cap) {
    int new_cap = ctx->include_root_cap ? ctx->include_root_cap * 2 : 8;
    char **new_roots = realloc(ctx->include_roots, sizeof(char *) * new_cap);
    if (!new_roots)
      return false;
    ctx->include_roots = new_roots;
    ctx->include_root_cap = new_cap;
  }

  /* Record as included — use a larger initial cap since sub-headers
   * will be added during the visitor pass */
  if (ctx->included_count >= ctx->included_cap) {
    ctx->included_cap *= 2;
    ctx->included = realloc(ctx->included, sizeof(char *) * ctx->included_cap);
  }

  char *resolved_path = ffi_resolve_header(header_path, system_include);
  char *root_path = strdup(resolved_path);
  if (!root_path) {
    free(resolved_path);
    return false;
  }
  ctx->included[ctx->included_count++] = resolved_path;
  ctx->include_roots[ctx->include_root_count++] = root_path;

  /* Try cache first */
  struct timespec t0 = {0}, t1 = {0};
  if (debug)
    clock_gettime(CLOCK_MONOTONIC, &t0);
  if (ffi_cache_load(ctx, resolved_path)) {
    if (debug) {
      clock_gettime(CLOCK_MONOTONIC, &t1);
      double ms =
          (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
      ffi_debug_log(true, "cache loaded in %.1f ms", ms);
    }
    return true;
  }

  /* Build a small translation unit that just #includes the header */
  char tu_src[512];
  if (system_include)
    snprintf(tu_src, sizeof(tu_src), "#include <%s>\n", header_path);
  else
    snprintf(tu_src, sizeof(tu_src), "#include \"%s\"\n", header_path);

  /* clang args — enable macros, system includes */
  /* Find clang resource dir for builtins like stddef.h */
  static char resource_arg[1024] = {0};
  static bool resource_found = false;
  if (!resource_found) {
    const char *candidates[] = {
        "/usr/lib/clang/21/include",   "/usr/lib/clang/20/include",
        "/usr/lib/clang/19/include",   "/usr/lib/clang/18/include",
        "/usr/lib/clang/17/include",   "/usr/lib64/clang/21/include",
        "/usr/lib64/clang/20/include", NULL};
    for (int ci = 0; candidates[ci]; ci++) {
      if (file_exists(candidates[ci])) {
        snprintf(resource_arg, sizeof(resource_arg), "-I%s", candidates[ci]);
        resource_found = true;
        break;
      }
    }
    if (!resource_found) {
      /* Try to find via clang --print-resource-dir at runtime */
      FILE *pp = popen("clang --print-resource-dir 2>/dev/null", "r");
      if (pp) {
        char rdir[256] = {0};
        if (fgets(rdir, sizeof(rdir), pp)) {
          size_t rlen = strlen(rdir);
          while (rlen > 0 && (rdir[rlen - 1] == '\n' || rdir[rlen - 1] == '\r'))
            rdir[--rlen] = '\0';
          snprintf(resource_arg, sizeof(resource_arg), "-I%s/include", rdir);
          resource_found = true;
        }
        pclose(pp);
      }
    }
  }

  /* Build -include args for all previously parsed headers so that
   * guards like #ifdef VK_VERSION_1_0 evaluate correctly when
   * a later header (glfw3.h) depends on a prior one (vulkan.h). */
  int n_prior = prior_root_count;
  /* Each prior header needs 2 slots: "-include" + path.
   * Plus 16 for fixed args. */
  const char **clang_args = malloc(sizeof(char *) * (16 + n_prior * 2));
  int n_args = 0;
  clang_args[n_args++] = "-x";
  clang_args[n_args++] = "c";
  clang_args[n_args++] = "-std=gnu11";
  clang_args[n_args++] = "-D_GNU_SOURCE";
  clang_args[n_args++] = "-D__STDC_CONSTANT_MACROS";
  clang_args[n_args++] = "-D__STDC_LIMIT_MACROS";
  /* GLFW defaults to including the platform OpenGL headers.  Monad clients
   * include the graphics API they actually use separately; importing every
   * GL extension here creates thousands of irrelevant declarations and can
   * exhaust libclang's traversal on a cold FFI cache. */
  if (strstr(header_path, "GLFW/glfw3.h"))
    clang_args[n_args++] = "-DGLFW_INCLUDE_NONE";
  for (int pi = 0; pi < n_prior; pi++) {
    clang_args[n_args++] = "-include";
    clang_args[n_args++] = ctx->include_roots[pi];
  }

  /* Add FreeType include directory directly */
  clang_args[n_args++] = "-I/usr/include/freetype2";

  /* FreeType fix: ft2build.h MUST be present for freetype.h to parse in C */
  if (strstr(header_path, "freetype/")) {
    clang_args[n_args++] = "-include";
    clang_args[n_args++] = "ft2build.h";
    clang_args[n_args++] =
        "-Dconst="; // Optional: prevents some Clang parser skips
  }

  if (resource_found && resource_arg[0])
    clang_args[n_args++] = resource_arg;
  /* n_args is now final — clang_args was heap-allocated above */

  clock_gettime(CLOCK_MONOTONIC, &t0);
  CXIndex index = clang_createIndex(0, 0);

  /* Parse from an in-memory buffer */
  struct CXUnsavedFile unsaved = {.Filename = "__ffi_include__.c",
                                  .Contents = tu_src,
                                  .Length = strlen(tu_src)};

  CXTranslationUnit tu = clang_parseTranslationUnit(
      index, "__ffi_include__.c", clang_args, n_args, &unsaved, 1,
      CXTranslationUnit_DetailedPreprocessingRecord |
          CXTranslationUnit_SkipFunctionBodies);

  if (!tu) {
    ffi_report_header_parse_error(ctx, header_path, 0, 0, 0,
                                  "failed to parse C header for FFI");
    clang_disposeIndex(index);
    free((void *)clang_args);
    ffi_forget_last_header(ctx, resolved_path);
    return false;
  }

  /* Report errors */
  unsigned n_diag = clang_getNumDiagnostics(tu);
  bool parse_failed = false;
  for (unsigned i = 0; i < n_diag; i++) {
    CXDiagnostic diag = clang_getDiagnostic(tu, i);
    enum CXDiagnosticSeverity sev = clang_getDiagnosticSeverity(diag);
    if (sev >= CXDiagnostic_Error) {
      parse_failed = true;
      CXString msg = clang_getDiagnosticSpelling(diag);
      CXFile source_file = NULL;
      unsigned line = 0, column = 0, offset = 0;
      clang_getSpellingLocation(clang_getDiagnosticLocation(diag), &source_file,
                                &line, &column, &offset);
      CXString source_name = clang_getFileName(source_file);
      const char *message = clang_getCString(msg);
      const char *file = clang_getCString(source_name);
      ffi_report_header_parse_error(
          ctx, file && *file ? file : header_path, line, column, column + 1,
          message ? message : "C header parsing failed");
      clang_disposeString(source_name);
      clang_disposeString(msg);
    }
    clang_disposeDiagnostic(diag);
  }

  if (parse_failed) {
    clang_disposeTranslationUnit(tu);
    clang_disposeIndex(index);
    free((void *)clang_args);
    ffi_forget_last_header(ctx, resolved_path);
    return false;
  }

  /* Visit the AST */
  VisitorState state = {.ffi = ctx, .in_system_header = true, .debug = debug};
  CXCursor root = clang_getTranslationUnitCursor(tu);
  clang_visitChildren(root, visitor, &state);

  clang_disposeTranslationUnit(tu);
  clang_disposeIndex(index);
  free(clang_args);

  /* Post-parse: read source text once and extract docstrings for all
   * functions that were added during this parse. */
  {
    const char *resolved = ctx->included[ctx->included_count - 1];
    FILE *sf = fopen(resolved, "r");
    if (sf) {
      fseek(sf, 0, SEEK_END);
      long fsz = ftell(sf);
      rewind(sf);
      char *src = malloc(fsz + 1);
      if (src) {
        fread(src, 1, fsz, sf);
        src[fsz] = '\0';
        for (int i = 0; i < ctx->function_count; i++) {
          if (!ctx->functions[i].doc)
            ctx->functions[i].doc =
                extract_doc_for_function(src, ctx->functions[i].name);
        }
        free(src);
      }
      fclose(sf);
    }
  }

  /* extract struct-literal macros and numeric macros
   * that clang's evaluator couldn't handle.
   * Scan ALL resolved headers, not just the top-level one — constants
   * like SDL_INIT_VIDEO are defined in sub-headers (SDL_init.h etc.) */
  for (int i = 0; i < ctx->included_count; i++)
    ffi_parse_struct_macros(ctx, ctx->included[i]);

  /* Save to cache for next time */
  ffi_cache_save(ctx, resolved_path);
  if (debug) {
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ms =
        (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
    ffi_debug_log(true, "full parse in %.1f ms (cache saved)", ms);
  }
  return true;
}

/// Post-parse struct-literal macro extractor
//
// Handles patterns like:
//   #define BLACK  CLITERAL(Color){ 0, 0, 0, 255 }
//   #define BLACK  (Color){ 0, 0, 0, 255 }
//   #define PI     3.14159265f
//   #define WIDTH  800
//
// Called after ffi_parse_header to fill in constants the clang evaluator
// missed (struct literals, expressions referencing other macros).
//
static void ffi_parse_struct_macros(FFIContext *ctx, const char *header_path) {
  FILE *f = fopen(header_path, "r");
  if (!f) {
    return;
  }

  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  rewind(f);
  char *src = malloc(sz + 1);
  if (!src) {
    fclose(f);
    return;
  }
  fread(src, 1, sz, f);
  src[sz] = '\0';
  fclose(f);

  const char *p = src;
  while (*p) {
    /* Find next # character */
    while (*p && *p != '#')
      p++;
    if (!*p)
      break;
    p++; /* skip # */
    /* Skip whitespace between # and directive name */
    while (*p == ' ' || *p == '\t')
      p++;
    /* Only process #define */
    if (strncmp(p, "define", 6) != 0) {
      while (*p && *p != '\n')
        p++;
      if (*p)
        p++;
      continue;
    }
    p += 6;
    /* Must have whitespace after 'define' */
    if (*p != ' ' && *p != '\t') {
      while (*p && *p != '\n')
        p++;
      if (*p)
        p++;
      continue;
    }

    /* Skip whitespace */
    while (*p == ' ' || *p == '\t')
      p++;

    /* Read macro name */
    const char *name_start = p;
    while (*p && (isalnum((unsigned char)*p) || *p == '_'))
      p++;
    if (p == name_start) {
      continue;
    }
    size_t name_len = p - name_start;
    char name[256];
    if (name_len >= sizeof(name)) {
      continue;
    }
    memcpy(name, name_start, name_len);
    name[name_len] = '\0';

    /* Skip function-like macros */
    if (*p ==
        '(') { /* But only if the '(' immediately follows the name with no space
                * i.e. #define FOO(x) — function-like macro definition.
                * We already consumed the name and whitespace so if we're at '('
                * it must be a parameter list. Skip it. */
      while (*p && *p != '\n')
        p++;
      continue;
    }

    /* Skip whitespace */
    while (*p == ' ' || *p == '\t')
      p++;

    /* Read value — may span multiple lines with backslash continuation */
    char value[512] = {0};
    int vi = 0;
    while (*p && *p != '\n' && vi < (int)sizeof(value) - 1) {
      if (*p == '\\' && *(p + 1) == '\n') {
        p += 2;
        continue;
      }
      if (*p == '/' && *(p + 1) == '/')
        break; /* line comment */
      if (*p == '/' && *(p + 1) == '*')
        break; /* block comment */
      value[vi++] = *p++;
    }
    value[vi] = '\0';

    /* Trim trailing whitespace */
    while (vi > 0 && (value[vi - 1] == ' ' || value[vi - 1] == '\t'))
      value[--vi] = '\0';

    if (!value[0])
      continue;
    if (already_have_constant(ctx, name))
      continue;

    /* ── Pattern 1: struct literal macro ──────────────────────────────
     * CLITERAL(TypeName){ a, b, c, d }
     * (TypeName){ a, b, c, d }
     * TypeName{ a, b, c, d }                                          */
    {
      const char *v = value;
      /* Skip CLITERAL(...) wrapper */
      if (strncmp(v, "CLITERAL", 8) == 0) {
        v += 8;
        while (*v == ' ')
          v++;
        if (*v == '(') {
          v++;
          while (*v && *v != ')')
            v++;
          if (*v == ')')
            v++;
        }
      }
      /* Skip optional cast (TypeName) */
      if (*v == '(') {
        v++;
        while (*v && *v != ')')
          v++;
        if (*v == ')')
          v++;
      }
      while (*v == ' ')
        v++;

      if (*v == '{') {
        /* Parse comma-separated integers */
        v++;
        long long fields[16];
        int nf = 0;
        while (*v && *v != '}' && nf < 16) {
          while (*v == ' ' || *v == '\t' || *v == ',')
            v++;
          if (*v == '}')
            break;
          char *end;
          long long val = strtoll(v, &end, 0);
          if (end != v) {
            fields[nf++] = val;
            v = end;
          } else {
            /* Not a plain integer — skip this macro */
            nf = -1;
            break;
          }
        }
        if (nf > 0) {
          /* Store each sub-field as NAME.0, NAME.1, ... etc.
           * Then add a sentinel (value=-1) so PASS 5 in
           * ffi_inject_into_env can pack them into an integer. */
          for (int fi = 0; fi < nf; fi++) {
            char subname[280];
            snprintf(subname, sizeof(subname), "%s.%d", name, fi);
            if (!already_have_constant(ctx, subname)) {
              FFIConstant sc = {0};
              sc.name = my_strdup(subname);
              sc.value = fields[fi];
              ffi_add_constant(ctx, sc);
            }
          }
          FFIConstant sentinel = {0};
          sentinel.name = my_strdup(name);
          sentinel.value = -1;
          sentinel.is_float = false;
          sentinel.is_struct_literal = true;
          ffi_add_constant(ctx, sentinel);
          continue;
        }
      }
    }

    /* ── Pattern 2: plain numeric literal ─────────────────────────── */
    {
      const char *v = value;
      while (*v == ' ')
        v++;
      /* Strip common integer cast wrappers:
       * SDL_UINT64_C(x), UINT64_C(x), INT64_C(x), (uint64_t)(x) etc.
       * These are used to define 64-bit constants portably. */
      static const char *cast_wrappers[] = {
          "SDL_UINT64_C", "SDL_INT64_C", "UINT64_C",   "INT64_C",   "UINT32_C",
          "INT32_C",      "UINT16_C",    "INT16_C",    "UINT8_C",   "INT8_C",
          "(uint64_t)",   "(int64_t)",   "(uint32_t)", "(int32_t)", "(Uint64)",
          "(Sint64)",     "(Uint32)",    "(Sint32)",   NULL};
      for (int wi = 0; cast_wrappers[wi]; wi++) {
        size_t wlen = strlen(cast_wrappers[wi]);
        if (strncmp(v, cast_wrappers[wi], wlen) == 0) {
          v += wlen;
          while (*v == ' ')
            v++;
          /* Strip surrounding parens if present */
          if (*v == '(') {
            v++;
            /* find matching ) */
            const char *end = v;
            while (*end && *end != ')')
              end++;
            /* copy inner value to a temp buffer */
            static char inner[64];
            size_t ilen = end - v;
            if (ilen < sizeof(inner)) {
              memcpy(inner, v, ilen);
              inner[ilen] = '\0';
              v = inner;
            }
          }
          break;
        }
      }
      while (*v == '(' || *v == ' ')
        v++;

      bool is_not = false;
      if (*v == '~') {
        is_not = true;
        v++;
        while (*v == ' ' || *v == '(')
          v++;
      }

      /* Strip trailing f/F/l/L float suffixes into a temp buffer */
      char numval[256];
      strncpy(numval, v, sizeof(numval) - 1);
      numval[sizeof(numval) - 1] = '\0';
      int nlen = strlen(numval);

      /* Strip trailing closing parens and whitespace */
      while (nlen > 0 && (numval[nlen - 1] == ')' || numval[nlen - 1] == ' ' ||
                          numval[nlen - 1] == '\t')) {
        numval[--nlen] = '\0';
      }

      while (nlen > 0 && (numval[nlen - 1] == 'f' || numval[nlen - 1] == 'F' ||
                          numval[nlen - 1] == 'l' || numval[nlen - 1] == 'L' ||
                          numval[nlen - 1] == 'u' || numval[nlen - 1] == 'U')) {
        numval[--nlen] = '\0';
      }
      char *end;
      /* Try float first */
      double fval = strtod(numval, &end);
      if (end != numval) {
        /* Check if it's actually a float (has . or e or f suffix) */
        bool is_float = false;
        if (strncmp(numval, "0x", 2) != 0 && strncmp(numval, "0X", 2) != 0) {
          for (const char *cp = v; *cp && cp < v + strlen(v); cp++) {
            if (*cp == '.' || *cp == 'e' || *cp == 'E' || *cp == 'f' ||
                *cp == 'F') {
              is_float = true;
              break;
            }
          }
        }
        FFIConstant c = {0};
        c.name = my_strdup(name);
        if (is_float) {
          c.is_float = true;
          c.float_value = fval;
        } else {
          c.is_float = false;
          long long parsed_val = (long long)strtoll(numval, NULL, 0);
          c.value = is_not ? ~parsed_val : parsed_val;
        }
        ffi_add_constant(ctx, c);
        continue;
      }
    }

    /* ── Pattern 4: bitwise OR of already-known constants ─────────── */
    {
      const char *v = value;
      while (*v == '(')
        v++;

      long long result = 0;
      bool ok = false;
      bool any = false;
      const char *cur = v;

      while (*cur) {
        while (*cur == ' ' || *cur == '\t')
          cur++;
        if (!*cur || *cur == ')')
          break;

        const char *tok_start = cur;
        while (*cur && *cur != ' ' && *cur != '\t' && *cur != '|' &&
               *cur != ')')
          cur++;
        size_t tok_len = cur - tok_start;
        if (tok_len == 0) {
          any = false;
          break;
        }

        char tok[256] = {0};
        if (tok_len >= sizeof(tok)) {
          any = false;
          break;
        }
        memcpy(tok, tok_start, tok_len);

        bool found = false;
        for (int j = 0; j < ctx->constant_count; j++) {
          if (strcmp(ctx->constants[j].name, tok) == 0 &&
              !ctx->constants[j].is_float && !ctx->constants[j].is_string) {
            result |= ctx->constants[j].value;
            found = true;
            break;
          }
        }
        if (!found) {
          any = false;
          break;
        }
        any = true;

        while (*cur == ' ' || *cur == '\t')
          cur++;
        if (*cur == '|')
          cur++;
      }
      ok = any;

      if (ok) {
        FFIConstant c = {0};
        c.name = my_strdup(name);
        c.value = result;
        ffi_add_constant(ctx, c);
        continue;
      }
    }

    /* ── Pattern 3: string literal ───────────────────────────────── */
    {
      const char *v = value;
      while (*v == ' ')
        v++;
      if (*v == '"') {
        v++; /* skip opening quote */
        char strval[256] = {0};
        int si = 0;
        while (*v && *v != '"' && si < (int)sizeof(strval) - 1) {
          if (*v == '\\' && *(v + 1)) {
            v++;
            switch (*v) {
            case 'n':
              strval[si++] = '\n';
              break;
            case 't':
              strval[si++] = '\t';
              break;
            default:
              strval[si++] = *v;
              break;
            }
            v++;
          } else {
            strval[si++] = *v++;
          }
        }
        strval[si] = '\0';
        /* Store as a string constant with value=0 and
         * a special negative float_value to signal string type.
         * We store the string pointer in float_value via a union
         * trick — but FFIConstant doesn't support strings.
         * Simplest: store a hash of the string as the int value
         * and separately keep a string table. For now, skip
         * string constants that aren't version numbers. */
        FFIConstant c = {0};
        c.name = my_strdup(name);
        c.is_string = true;
        c.str_value = my_strdup(strval);
        ffi_add_constant(ctx, c);
        continue;
      }
    }
  }

  free(src);
}

/// Inject into codegen env

/* Strip any matching prefix from name, return pointer into name or name itself
 */
static const char *strip_prefix(FFIContext *ffi, const char *name) {
  for (int i = 0; i < ffi->strip_prefix_count; i++) {
    const char *pfx = ffi->strip_prefixes[i];
    size_t plen = strlen(pfx);
    if (strncmp(name, pfx, plen) == 0 && name[plen] != '\0')
      return name + plen;
  }
  return NULL; /* no match */
}

void ffi_inject_into_env(FFIContext *ffi, CodegenContext *cg) {
  bool debug = ffi_debug_enabled(&cg->diagnostic_policy);
  /* Guard: skip entirely if nothing new to inject into this module */
  const char *mod_name = (cg->module_ctx && cg->module_ctx->decl)
                             ? cg->module_ctx->decl->name
                             : "__unknown__";

  /* Find or create per-module watermarks */
  int inject_fn_start = 0;
  int inject_st_start = 0;
  int inject_co_start = 0;
  int wm_idx = -1;
  for (int _i = 0; _i < ffi->injected_into_count; _i++) {
    if (strcmp(ffi->injected_into[_i], mod_name) == 0) {
      wm_idx = _i;
      break;
    }
  }
  if (wm_idx >= 0) {
    inject_fn_start = ffi->wm_functions[wm_idx];
    inject_st_start = ffi->wm_structs[wm_idx];
    inject_co_start = ffi->wm_constants[wm_idx];
    if (inject_fn_start == ffi->function_count &&
        inject_st_start == ffi->struct_count &&
        inject_co_start == ffi->constant_count &&
        ffi->strip_prefix_count == 0) {
      return; /* nothing new */
    }
    ffi->wm_functions[wm_idx] = ffi->function_count;
    ffi->wm_structs[wm_idx] = ffi->struct_count;
    ffi->wm_constants[wm_idx] = ffi->constant_count;
  } else {
    if (ffi->injected_into_count >= ffi->injected_into_cap) {
      ffi->injected_into_cap *= 2;
      ffi->injected_into =
          realloc(ffi->injected_into, sizeof(char *) * ffi->injected_into_cap);
      ffi->wm_functions =
          realloc(ffi->wm_functions, sizeof(int) * ffi->injected_into_cap);
      ffi->wm_structs =
          realloc(ffi->wm_structs, sizeof(int) * ffi->injected_into_cap);
      ffi->wm_constants =
          realloc(ffi->wm_constants, sizeof(int) * ffi->injected_into_cap);
    }
    wm_idx = ffi->injected_into_count;
    ffi->injected_into[wm_idx] = strdup(mod_name);
    ffi->wm_functions[wm_idx] = ffi->function_count;
    ffi->wm_structs[wm_idx] = ffi->struct_count;
    ffi->wm_constants[wm_idx] = ffi->constant_count;
    ffi->injected_into_count++;
    /* inject_fn/st/co_start stay 0 — inject everything for new module */
  }

  size_t pending_entries = (size_t)(ffi->function_count - inject_fn_start) +
                           (size_t)(ffi->struct_count - inject_st_start) +
                           (size_t)(ffi->constant_count - inject_co_start);
  size_t target_buckets = 16;
  size_t min_buckets = pending_entries / 32 + (pending_entries % 32 != 0);
  while (target_buckets < min_buckets && target_buckets <= SIZE_MAX / 2) {
    target_buckets *= 2;
  }
  (void)env_reserve_buckets(cg->env, target_buckets);

  struct timespec _t0 = {0}, _t1 = {0};
  if (debug)
    clock_gettime(CLOCK_MONOTONIC, &_t0);
  LLVMTypeRef ptr_t = LLVMPointerType(LLVMInt8TypeInContext(cg->context), 0);

  static const char *protected[] = {
      /* Only protect functions you define natively in the compiler itself
       * and register manually — NOT standard libc functions */
      NULL};

  /* ── PASS 1: Structs → layouts ──────────────────────────────────────── */
  for (int i = inject_st_start; i < ffi->struct_count; i++) {
    FFIStruct *s = &ffi->structs[i];
    if (!s->name)
      continue;
    if (env_lookup_layout(cg->env, s->name))
      continue;

    if (s->alias_of) {
      /* Wait for aliases until base types are registered */
      continue;
    }
    if (s->field_count == 0)
      continue;

    LayoutField *fields = malloc(sizeof(LayoutField) * s->field_count);
    for (int j = 0; j < s->field_count; j++) {
      fields[j].name = strdup(s->fields[j].name ? s->fields[j].name : "_");
      fields[j].type =
          s->fields[j].type ? type_clone(s->fields[j].type) : type_int();
      fields[j].offset = 0;
      Type *ft = s->fields[j].type;
      int sz = 8;
      if (ft)
        switch (ft->kind) {
        case TYPE_BOOL:
        case TYPE_I8:
        case TYPE_U8:
          sz = 1;
          break;
        case TYPE_I16:
        case TYPE_U16:
          sz = 2;
          break;
        case TYPE_I32:
        case TYPE_U32:
        case TYPE_F32:
          sz = 4;
          break;
        case TYPE_I64:
        case TYPE_U64:
        case TYPE_FLOAT:
        case TYPE_INT:
        case TYPE_STRING:
        case TYPE_PTR:
        case TYPE_LAYOUT:
        case TYPE_UNKNOWN:
          sz = 8;
          break;
        default:
          sz = 8;
          break;
        }
      fields[j].size = sz;
    }
    layout_compute_offsets(fields, s->field_count, false, NULL);
    Type *layout_type =
        type_layout(s->name, fields, s->field_count, s->size_bytes, false, 0);
    env_insert_layout(cg->env, s->name, layout_type, NULL);
    ffi_debug_log(debug, "layout %s (%d fields, %d bytes)", s->name,
                  s->field_count, s->size_bytes);
  }
  /* Second sub-pass: now all layouts are registered, build LLVM types */
  for (int i = inject_st_start; i < ffi->struct_count; i++) {
    FFIStruct *s = &ffi->structs[i];
    if (!s->name || s->alias_of || s->field_count == 0)
      continue;
    Type *lt = env_lookup_layout(cg->env, s->name);
    if (lt)
      type_to_llvm(cg, lt);
  }

  /* ── PASS 2: Typedef aliases (loop until stable) ─────────────────────── */
  {
    bool changed = true;
    while (changed) {
      changed = false;
      for (int i = 0; i < ffi->struct_count; i++) {
        FFIStruct *s = &ffi->structs[i];
        if (!s->name)
          continue;
        if (env_lookup_layout(cg->env, s->name))
          continue;

        /* Scalar typedef (VkImage = uint64_t etc.)
         * Detected by: has alias_of but zero fields and no struct target */
        bool is_scalar = (s->field_count == 0 && s->alias_of != NULL &&
                          env_lookup_layout(cg->env, s->alias_of) == NULL);
        if (is_scalar) {
          Type *scalar = ffi_map_c_type(s->alias_of);
          if (scalar && scalar->kind != TYPE_UNKNOWN) {
            LayoutField *f = malloc(sizeof(LayoutField));
            f->name = strdup("handle");
            f->type = scalar;
            f->size = 8; /* handles are always pointer-sized */
            f->offset = 0;
            Type *lt = type_layout(s->name, f, 1, 8, false, 0);
            lt->layout_is_scalar = true;
            env_insert_layout(cg->env, s->name, lt, NULL);
            type_to_llvm(cg, lt);
            ffi_debug_log(debug, "scalar typedef %s -> %s", s->name,
                          s->alias_of);
            changed = true;
          }
          continue;
        }

        Type *target = env_lookup_layout(cg->env, s->alias_of);
        if (!target)
          continue;
        Type *alias_t =
            type_layout(s->name, target->layout_fields,
                        target->layout_field_count, target->layout_total_size,
                        target->layout_packed, target->layout_align);
        env_insert_layout(cg->env, s->name, alias_t, NULL);
        type_to_llvm(cg, alias_t);
        ffi_debug_log(debug, "layout alias %s -> %s", s->name, s->alias_of);
        changed = true;
      }
    }
  }

  /* ── PASS 3: Functions ───────────────────────────────────────────────── */
  fflush(stderr);
  for (int i = inject_fn_start; i < ffi->function_count; i++) {
    FFIFunction *f = &ffi->functions[i];
    /* fprintf(stderr, "ffi PASS3 fn[%d]: name=%p '%s'\n", */
    /*         i, (void*)f->name, f->name ? f->name : "NULL"); */
    /* for (int j = 0; j < f->param_count; j++) { */
    /*     Type *pt2 = f->params[j].type; */
    /*     fprintf(stderr, "  param[%d]: type=%p kind=%d layout_name=%p\n", */
    /*             j, (void*)pt2, */
    /*             pt2 ? pt2->kind : -1, */
    /*             pt2 ? (void*)pt2->layout_name : NULL); */
    /* } */
    /* fflush(stderr); */
    if (env_lookup(cg->env, f->name))
      continue;

    bool skip = false;
    for (int p = 0; protected[p]; p++)
      if (strcmp(f->name, protected[p]) == 0) {
        skip = true;
        break;
      }
    if (skip)
      continue;

    LLVMTypeRef *pt = f->param_count > 0
                          ? malloc(sizeof(LLVMTypeRef) * f->param_count)
                          : NULL;
    EnvParam *ep =
        f->param_count > 0 ? malloc(sizeof(EnvParam) * f->param_count) : NULL;

    for (int j = 0; j < f->param_count; j++) {
      ep[j].name = f->params[j].name ? strdup(f->params[j].name) : strdup("_");
      ep[j].type = type_clone(f->params[j].type);

      Type *ptype = f->params[j].type;
      if (!ptype) {
        pt[j] = ptr_t;
      } else if (ptype->kind == TYPE_I32 || ptype->kind == TYPE_U32) {
        pt[j] = LLVMInt32TypeInContext(cg->context);
      } else if (ptype->kind == TYPE_LAYOUT && ptype->layout_name) {
        if ((uintptr_t)ptype->layout_name < 0x1000) {
          char message[768];
          snprintf(message, sizeof(message),
                   "corrupted layout name pointer for parameter %d of '%s'", j,
                   f->name ? f->name : "<unknown>");
          (void)mon_diag_emit(stderr, NULL,
                              MON_DIAG_INTERNAL_FFI_LAYOUT_CORRUPTED, NULL, 0,
                              0, 0, 0, message);
          pt[j] = ptr_t;
          ep[j].type = type_clone(ptype);
          continue;
        }
        pt[j] = ffi_abi_type_to_llvm(cg, ptype);
      } else {
        pt[j] = type_to_llvm(cg, ptype);
      }
    }

    LLVMTypeRef ret_llvm = f->return_type
                               ? ffi_abi_type_to_llvm(cg, f->return_type)
                               : LLVMVoidTypeInContext(cg->context);

    LLVMTypeRef fn_type =
        LLVMFunctionType(ret_llvm, pt, f->param_count, f->variadic ? 1 : 0);
    LLVMValueRef fn_ref = LLVMGetNamedFunction(cg->module, f->name);
    if (!fn_ref) {
      fn_ref = LLVMAddFunction(cg->module, f->name, fn_type);
      LLVMSetLinkage(fn_ref, LLVMExternalLinkage);
    }

    // TODO HERE
    /* fprintf(stderr, "FFI doc [%s]: %s\n", f->name, */
    /*         f->doc ? f->doc : "(null)"); */
    env_insert_func(cg->env, f->name, ep, f->param_count,
                    f->return_type ? type_clone(f->return_type) : NULL, fn_ref,
                    f->doc ? f->doc : NULL, NULL);
    const char *f_short = strip_prefix(ffi, f->name);
    if (f_short && !env_lookup(cg->env, f_short)) {
      EnvParam *short_params = clone_params(ep, f->param_count);
      env_insert_func(cg->env, f_short, short_params, f->param_count,
                      f->return_type ? type_clone(f->return_type) : NULL,
                      fn_ref, f->doc ? f->doc : NULL, NULL);
    }

    EnvEntry *e = env_lookup(cg->env, f->name);
    if (e) {
      e->is_closure_abi = false;
      e->lifted_count = 0;
      e->is_ffi = true;
      /* Store the header path so the REPL can jump to it */
      if (ffi->included_count > 0 && !e->header_path)
        e->header_path = strdup(ffi->included[0]);
    }
    if (f_short) {
      EnvEntry *short_entry = env_lookup(cg->env, f_short);
      if (short_entry && short_entry->func_ref == fn_ref) {
        short_entry->is_closure_abi = false;
        short_entry->lifted_count = 0;
        short_entry->is_ffi = true;
        if (!short_entry->llvm_name)
          short_entry->llvm_name = strdup(f->name);
        if (ffi->included_count > 0 && !short_entry->header_path)
          short_entry->header_path = strdup(ffi->included[0]);
      }
    }
    if (pt)
      free(pt);
  }

  /* ── PASS 4: Numeric/float/string constants ──────────────────────────── */
  for (int i = inject_co_start; i < ffi->constant_count; i++) {
    FFIConstant *c = &ffi->constants[i];

    /* SAFETY: Skip compiler built-ins or macros with invalid names/values */
    if (!c || !c->name || c->name[0] == '\0')
      continue;
    if (c->is_string && !c->str_value)
      continue;

    if (env_lookup(cg->env, c->name))
      continue;
    /* Skip sub-field constants (RED.r etc.) and sentinels */
    if (strchr(c->name, '.'))
      continue;
    if (!c->is_float && !c->is_string && c->is_struct_literal)
      continue;

    if (c->is_string) {
      LLVMTypeRef i8 = LLVMInt8TypeInContext(cg->context);
      LLVMTypeRef sptr = LLVMPointerType(i8, 0);
      size_t slen = strlen(c->str_value);
      LLVMTypeRef arr_t = LLVMArrayType(i8, slen + 1);
      char aname[280];
      snprintf(aname, sizeof(aname), ".str.%s", c->name);
      LLVMValueRef arr = LLVMAddGlobal(cg->module, arr_t, aname);
      LLVMSetInitializer(arr,
                         LLVMConstStringInContext(cg->context, c->str_value,
                                                  (unsigned)slen, 0));
      LLVMSetLinkage(arr, LLVMPrivateLinkage);
      LLVMSetUnnamedAddr(arr, LLVMGlobalUnnamedAddr);
      LLVMSetGlobalConstant(arr, 1);
      LLVMValueRef gv = LLVMAddGlobal(cg->module, sptr, c->name);
      LLVMSetInitializer(gv, LLVMConstBitCast(arr, sptr));
      LLVMSetLinkage(gv, LLVMInternalLinkage);
      LLVMSetGlobalConstant(gv, 1);
      env_insert(cg->env, c->name, type_string(), gv);
      {
        const char *s = strip_prefix(ffi, c->name);
        if (s && !env_lookup(cg->env, s))
          env_insert(cg->env, s, type_string(), gv);
      }
    } else if (c->is_float) {
      LLVMTypeRef lt = LLVMDoubleTypeInContext(cg->context);
      LLVMValueRef lv = LLVMConstReal(lt, c->float_value);
      LLVMValueRef gv = LLVMAddGlobal(cg->module, lt, c->name);
      LLVMSetInitializer(gv, lv);
      LLVMSetGlobalConstant(gv, 1);
      LLVMSetLinkage(gv, LLVMInternalLinkage);
      env_insert(cg->env, c->name, type_float(), gv);
      {
        const char *s = strip_prefix(ffi, c->name);
        if (s && !env_lookup(cg->env, s))
          env_insert(cg->env, s, type_float(), gv);
      }
    } else {
      /* C macros and enums typically default to 32-bit integers ('int').
       * Map values that fit in 32 bits to I32 so they natively match
       * FFI function parameters (which are also usually I32).
       * If they exceed 32-bit bounds, fall back to Int. */
      LLVMTypeRef lt;
      bool is_32bit = (c->value >= -2147483648LL && c->value <= 4294967295LL);

      if (is_32bit) {
        lt = LLVMInt32TypeInContext(cg->context);
      } else {
        lt = LLVMInt64TypeInContext(cg->context);
      }

      LLVMValueRef lv = LLVMConstInt(lt, (unsigned long long)c->value, 0);
      LLVMValueRef gv = LLVMAddGlobal(cg->module, lt, c->name);
      LLVMSetInitializer(gv, lv);
      LLVMSetGlobalConstant(gv, 1);
      LLVMSetLinkage(gv, LLVMInternalLinkage);

      env_insert(cg->env, c->name, is_32bit ? type_i32() : type_int(), gv);
      {
        const char *s = strip_prefix(ffi, c->name);
        if (s && !env_lookup(cg->env, s)) {
          env_insert(cg->env, s, is_32bit ? type_i32() : type_int(), gv);
        }
      }
    }
  }

  /* ── PASS 5: Struct literal constants (any layout, any size) ────────── */
  for (int i = inject_co_start; i < ffi->constant_count; i++) {
    FFIConstant *c = &ffi->constants[i];
    if (strchr(c->name, '.'))
      continue;
    if (c->is_float || c->is_string)
      continue;
    if (env_lookup(cg->env, c->name))
      continue;
    /* A sentinel value of -1 signals a struct literal constant.
     * Collect all sub-field constants named "<NAME>.<field_index>" */
    if (!c->is_struct_literal)
      continue;

    /* Find how many sub-fields exist by scanning for <NAME>.0, <NAME>.1...
     * Sub-fields are stored as "<NAME>.<fieldname>" — collect them in order */
    long long fields[64];
    int nf = 0;
    /* Walk all constants looking for ones starting with "<NAME>." */
    /* We need them in insertion order — they were inserted r,g,b,a order */
    for (int j = 0; j < ffi->constant_count && nf < 64; j++) {
      const char *dot = strchr(ffi->constants[j].name, '.');
      if (!dot)
        continue;
      size_t prefix_len = dot - ffi->constants[j].name;
      if (strlen(c->name) != prefix_len)
        continue;
      if (strncmp(ffi->constants[j].name, c->name, prefix_len) != 0)
        continue;
      fields[nf++] = ffi->constants[j].value;
    }
    if (nf == 0)
      continue;

    /* Determine the integer type wide enough to hold the packed struct.
     * Each sub-field is 1 byte (u8) for the common case; derive from count. */
    int total_bytes = nf; /* assume 1 byte per field — holds for Color etc. */
    LLVMTypeRef int_t;
    if (total_bytes <= 1)
      int_t = LLVMInt8TypeInContext(cg->context);
    else if (total_bytes <= 2)
      int_t = LLVMInt16TypeInContext(cg->context);
    else if (total_bytes <= 4)
      int_t = LLVMInt32TypeInContext(cg->context);
    else
      int_t = LLVMInt64TypeInContext(cg->context);

    /* Pack fields little-endian */
    uint64_t packed = 0;
    for (int fi = 0; fi < nf; fi++)
      packed |= ((uint64_t)(unsigned char)fields[fi]) << (fi * 8);

    LLVMValueRef gv = LLVMAddGlobal(cg->module, int_t, c->name);
    LLVMSetInitializer(gv, LLVMConstInt(int_t, packed, 0));
    LLVMSetLinkage(gv, LLVMInternalLinkage);
    LLVMSetGlobalConstant(gv, 1);
    /* Use the matching integer type so loads work correctly */
    Type *int_type = (total_bytes <= 1)   ? type_u8()
                     : (total_bytes <= 2) ? type_u16()
                     : (total_bytes <= 4) ? type_i32()
                                          : type_int();
    env_insert(cg->env, c->name, int_type, gv);
    {
      const char *s = strip_prefix(ffi, c->name);
      if (s && !env_lookup(cg->env, s))
        env_insert(cg->env, s, int_type, gv);
    }
    ffi_debug_log(debug, "struct const %s = 0x%llx (%d bytes)", c->name,
                  (unsigned long long)packed, total_bytes);
  }

  if (debug) {
    clock_gettime(CLOCK_MONOTONIC, &_t1);
    double _ms =
        (_t1.tv_sec - _t0.tv_sec) * 1000.0 + (_t1.tv_nsec - _t0.tv_nsec) / 1e6;
    ffi_debug_log(
        true, "injected %d functions, %d constants, %d structs in %.1f ms",
        ffi->function_count, ffi->constant_count, ffi->struct_count, _ms);
  }

  /* ── dlopen the library for JIT symbol resolution (once only) ───────── */
#if !defined(_WIN32)
  static char *g_dlopened[256] = {0};
  static int g_dlopened_count = 0;
  for (int i = 0; i < ffi->included_count; i++) {
    const char *hdr = ffi->included[i];
    const char *base = strrchr(hdr, '/');
    base = base ? base + 1 : hdr;
    char stem[256];
    strncpy(stem, base, sizeof(stem) - 1);
    stem[sizeof(stem) - 1] = '\0';
    char *dot = strrchr(stem, '.');
    if (dot)
      *dot = '\0';
    /* Skip if already dlopened */
    bool already_open = false;
    for (int d = 0; d < g_dlopened_count; d++)
      if (strcmp(g_dlopened[d], stem) == 0) {
        already_open = true;
        break;
      }
    if (already_open)
      continue;
    const char *sufx[] = {".so",   ".so.5", ".so.4", ".so.3",
                          ".so.2", ".so.1", NULL};
    for (int s = 0; sufx[s]; s++) {
      char soname[512];
      snprintf(soname, sizeof(soname), "lib%s%s", stem, sufx[s]);
      void *h = dlopen(soname, RTLD_NOW | RTLD_GLOBAL);
      if (h) {
        ffi_debug_log(debug, "loaded %s for JIT symbol resolution", soname);
        if (g_dlopened_count < 256)
          g_dlopened[g_dlopened_count++] = strdup(stem);
        break;
      }
    }
  }
#endif
}

/// Debug dump

void ffi_dump(FFIContext *ctx) {
  printf("=== FFI Context ===\n");
  printf("Functions (%d):\n", ctx->function_count);
  for (int i = 0; i < ctx->function_count; i++) {
    FFIFunction *f = &ctx->functions[i];
    printf("  %s :: ", f->name);
    for (int j = 0; j < f->param_count; j++) {
      printf("%s -> ", type_to_string(f->params[j].type));
    }
    printf("%s%s\n", type_to_string(f->return_type),
           f->variadic ? " (variadic)" : "");
  }
  printf("Constants (%d):\n", ctx->constant_count);
  for (int i = 0; i < ctx->constant_count; i++) {
    FFIConstant *c = &ctx->constants[i];
    if (c->is_float)
      printf("  %s = %g\n", c->name, c->float_value);
    else
      printf("  %s = %lld\n", c->name, c->value);
  }
}

/// FFI cache
//
// Cache is stored in ~/.cache/monad/<escaped_header_path>.ffic
// Format: magic + mtime + serialized functions/constants/structs.
// If the header mtime matches, we skip the clang parse entirely.
//
#define FFI_CACHE_MAGIC 0x464649C0 /* "FFI\xC0" */
#define FFI_CACHE_VERSION 3
#define FFI_CACHE_FOOTER 0xC0FF1E5A

static char *ffi_cache_path(const char *header_path) {
  const char *home = getenv("HOME");
  if (!home)
    home = "/tmp";
  /* escape the header path: replace / with _ */
  char escaped[512] = {0};
  const char *p = header_path;
  int ei = 0;
  while (*p && ei < (int)sizeof(escaped) - 6) {
    escaped[ei++] = (*p == '/') ? '_' : *p;
    p++;
  }
  escaped[ei] = '\0';
  char *result = malloc(4096);
  snprintf(result, 4096, "%s/.cache/monad/%s.ffic", home, escaped);
  return result;
}

static time_t ffi_header_mtime(const char *header_path) {
  struct stat st;
  if (stat(header_path, &st) != 0)
    return 0;
  return st.st_mtime;
}

static void ffi_cache_mkdir(void) {
  const char *home = getenv("HOME");
  if (!home)
    return;
  char dir[256];
  snprintf(dir, sizeof(dir), "%s/.cache", home);
  monad_mkdir(dir);
  snprintf(dir, sizeof(dir), "%s/.cache/monad", home);
  monad_mkdir(dir);
}

static void write_str(FILE *f, const char *s) {
  if (!s) {
    uint32_t z = 0;
    fwrite(&z, 4, 1, f);
    return;
  }
  uint32_t len = strlen(s);
  fwrite(&len, 4, 1, f);
  fwrite(s, 1, len, f);
}

static char *read_str(FILE *f) {
  uint32_t len;
  if (fread(&len, 4, 1, f) != 1)
    return NULL;
  if (len == 0)
    return NULL;
  if (len > 65536)
    return NULL; /* sanity */
  char *s = malloc(len + 1);
  if (fread(s, 1, len, f) != len) {
    free(s);
    return NULL;
  }
  s[len] = '\0';
  return s;
}

static void write_type(FILE *f, Type *t) {
  if (!t) {
    int32_t k = -1;
    fwrite(&k, 4, 1, f);
    return;
  }
  int32_t kind = t->kind;
  fwrite(&kind, 4, 1, f);
  write_str(f, t->layout_name);
  uint8_t is_inline = (t->kind == TYPE_LAYOUT && t->layout_is_inline) ? 1 : 0;
  fwrite(&is_inline, 1, 1, f);
  if (kind == TYPE_ARR) {
    int32_t sz = t->arr_size;
    fwrite(&sz, 4, 1, f);
    write_type(f, t->arr_element_type);
  }
}

static Type *read_type(FILE *f) {
  int32_t kind;
  if (fread(&kind, 4, 1, f) != 1)
    return NULL;
  if (kind == -1)
    return NULL;
  char *lname = read_str(f);
  uint8_t is_inline = 0;
  fread(&is_inline, 1, 1, f);
  if (kind == TYPE_ARR) {
    int32_t sz;
    if (fread(&sz, 4, 1, f) != 1)
      sz = 0;
    Type *elem = read_type(f);
    Type *t = type_arr(elem, sz);
    free(lname);
    return t;
  }
  /* Reconstruct basic types from kind */
  Type *t = NULL;
  switch (kind) {
  case TYPE_INT:
    t = type_int();
    break;
  case TYPE_FLOAT:
    t = type_float();
    break;
  case TYPE_BOOL:
    t = type_bool();
    break;
  case TYPE_CHAR:
    t = type_char();
    break;
  case TYPE_STRING:
    t = type_string();
    break;
  case TYPE_I8:
    t = type_i8();
    break;
  case TYPE_U8:
    t = type_u8();
    break;
  case TYPE_I16:
    t = type_i16();
    break;
  case TYPE_U16:
    t = type_u16();
    break;
  case TYPE_I32:
    t = type_i32();
    break;
  case TYPE_U32:
    t = type_u32();
    break;
  case TYPE_I64:
    t = type_i64();
    break;
  case TYPE_U64:
    t = type_u64();
    break;
  case TYPE_F32:
    t = type_f32();
    break;
  case TYPE_LAYOUT: {
    t = lname ? type_layout_ref(lname) : type_unknown();
    if (t && is_inline)
      t->layout_is_inline = true;
    break;
  }
  case TYPE_PTR:
    t = type_ptr(NULL);
    break;
  default:
    t = type_unknown();
    break;
  }
  free(lname);
  return t;
}

bool ffi_cache_save(FFIContext *ctx, const char *header_path) {
  bool debug = ffi_debug_enabled(&ctx->diagnostic_policy);
  ffi_cache_mkdir();
  char *path = ffi_cache_path(header_path);
  char temporary[640];
  snprintf(temporary, sizeof(temporary), "%s.tmp.%ld", path, (long)getpid());
  FILE *f = fopen(temporary, "wb");
  if (!f) {
    free(path);
    return false;
  }

  /* Header */
  uint32_t magic = FFI_CACHE_MAGIC;
  uint32_t ver = FFI_CACHE_VERSION;
  int64_t mtime = (int64_t)ffi_header_mtime(header_path);
  fwrite(&magic, 4, 1, f);
  fwrite(&ver, 4, 1, f);
  fwrite(&mtime, 8, 1, f);

  /* Functions */
  uint32_t nfn = ctx->function_count;
  fwrite(&nfn, 4, 1, f);
  for (int i = 0; i < ctx->function_count; i++) {
    FFIFunction *fn = &ctx->functions[i];
    write_str(f, fn->name);
    write_str(f, fn->doc);
    write_type(f, fn->return_type);
    uint8_t var = fn->variadic ? 1 : 0;
    fwrite(&var, 1, 1, f);
    uint32_t np = fn->param_count;
    fwrite(&np, 4, 1, f);
    for (int j = 0; j < fn->param_count; j++) {
      write_str(f, fn->params[j].name);
      write_type(f, fn->params[j].type);
    }
  }

  /* Constants */
  uint32_t nc = ctx->constant_count;
  fwrite(&nc, 4, 1, f);
  for (int i = 0; i < ctx->constant_count; i++) {
    FFIConstant *c = &ctx->constants[i];
    write_str(f, c->name);
    write_str(f, c->str_value);
    fwrite(&c->value, 8, 1, f);
    fwrite(&c->float_value, 8, 1, f);
    uint8_t flags = (c->is_float ? 1 : 0) | (c->is_string ? 2 : 0) |
                    (c->is_struct_literal ? 4 : 0);
    fwrite(&flags, 1, 1, f);
  }

  /* Structs */
  uint32_t ns = ctx->struct_count;
  fwrite(&ns, 4, 1, f);
  for (int i = 0; i < ctx->struct_count; i++) {
    FFIStruct *s = &ctx->structs[i];
    write_str(f, s->name);
    write_str(f, s->alias_of);
    uint32_t nf = s->field_count;
    int32_t sb = s->size_bytes;
    uint8_t pk = s->packed ? 1 : 0;
    uint8_t sc = s->is_scalar_typedef ? 1 : 0;
    fwrite(&nf, 4, 1, f);
    fwrite(&sb, 4, 1, f);
    fwrite(&pk, 1, 1, f);
    fwrite(&sc, 1, 1, f);
    for (int j = 0; j < s->field_count; j++) {
      write_str(f, s->fields[j].name);
      write_type(f, s->fields[j].type);
    }
  }

  /* Included paths */
  uint32_t ni = ctx->included_count;
  fwrite(&ni, 4, 1, f);
  for (int i = 0; i < ctx->included_count; i++)
    write_str(f, ctx->included[i]);

  uint32_t footer = FFI_CACHE_FOOTER;
  fwrite(&footer, 4, 1, f);
  bool complete = !ferror(f);
  if (fflush(f) != 0)
    complete = false;
  if (fclose(f) != 0)
    complete = false;
  if (!complete || rename(temporary, path) != 0) {
    unlink(temporary);
    free(path);
    return false;
  }
  free(path);
  ffi_debug_log(debug, "cache saved (%d fns, %d consts, %d structs)",
                ctx->function_count, ctx->constant_count, ctx->struct_count);
  return true;
}

bool ffi_cache_load(FFIContext *ctx, const char *header_path) {
  bool debug = ffi_debug_enabled(&ctx->diagnostic_policy);
  char *path = ffi_cache_path(header_path);
  FILE *f = fopen(path, "rb");
  free(path);
  if (!f)
    return false;

  uint32_t magic, ver;
  int64_t cached_mtime;
  if (fread(&magic, 4, 1, f) != 1 || magic != FFI_CACHE_MAGIC) {
    fclose(f);
    return false;
  }
  if (fread(&ver, 4, 1, f) != 1 || ver != FFI_CACHE_VERSION) {
    fclose(f);
    return false;
  }
  if (fread(&cached_mtime, 8, 1, f) != 1) {
    fclose(f);
    return false;
  }

  /* A cache becomes visible only after save writes this footer and atomically
   * renames the temporary file. Reject old, truncated, or interrupted files
   * before trusting any serialized allocation counts. */
  long payload_start = ftell(f);
  if (payload_start < 0 || fseek(f, -4, SEEK_END) != 0) {
    fclose(f);
    return false;
  }
  uint32_t footer;
  if (fread(&footer, 4, 1, f) != 1 || footer != FFI_CACHE_FOOTER ||
      fseek(f, payload_start, SEEK_SET) != 0) {
    fclose(f);
    return false;
  }

  /* Check mtime of the top-level header */
  int64_t current_mtime = (int64_t)ffi_header_mtime(header_path);
  if (current_mtime != cached_mtime) {
    fclose(f);
    return false; /* stale */
  }

  /* Functions */
  uint32_t nfn;
  if (fread(&nfn, 4, 1, f) != 1) {
    fclose(f);
    return false;
  }
  for (uint32_t i = 0; i < nfn; i++) {
    FFIFunction fn = {0};
    fn.name = read_str(f);
    fn.doc = read_str(f);
    fn.return_type = read_type(f);
    uint8_t var;
    fread(&var, 1, 1, f);
    fn.variadic = var;
    uint32_t np;
    fread(&np, 4, 1, f);
    fn.param_count = np;
    fn.params = np > 0 ? malloc(sizeof(FFIParam) * np) : NULL;
    for (uint32_t j = 0; j < np; j++) {
      fn.params[j].name = read_str(f);
      fn.params[j].type = read_type(f);
    }
    ffi_add_function(ctx, fn);
  }

  /* Constants */
  uint32_t nc;
  if (fread(&nc, 4, 1, f) != 1) {
    fclose(f);
    return false;
  }
  for (uint32_t i = 0; i < nc; i++) {
    FFIConstant c = {0};
    c.name = read_str(f);
    c.str_value = read_str(f);
    fread(&c.value, 8, 1, f);
    fread(&c.float_value, 8, 1, f);
    uint8_t flags;
    fread(&flags, 1, 1, f);
    c.is_float = (flags & 1) ? true : false;
    c.is_string = (flags & 2) ? true : false;
    c.is_struct_literal = (flags & 4) ? true : false;
    ffi_add_constant(ctx, c);
  }

  /* Structs */
  uint32_t ns;
  if (fread(&ns, 4, 1, f) != 1) {
    fclose(f);
    return false;
  }
  for (uint32_t i = 0; i < ns; i++) {
    FFIStruct s = {0};
    s.name = read_str(f);
    s.alias_of = read_str(f);
    uint32_t nf;
    int32_t sb;
    uint8_t pk;
    fread(&nf, 4, 1, f);
    fread(&sb, 4, 1, f);
    fread(&pk, 1, 1, f);
    uint8_t sc;
    fread(&sc, 1, 1, f);
    s.field_count = nf;
    s.size_bytes = sb;
    s.packed = pk;
    s.is_scalar_typedef = sc;
    s.fields = nf > 0 ? calloc(nf, sizeof(FFIStructField)) : NULL;
    for (uint32_t j = 0; j < nf; j++) {
      s.fields[j].name = read_str(f);
      s.fields[j].type = read_type(f);
    }
    if (ctx->struct_count >= ctx->struct_cap) {
      ctx->struct_cap *= 2;
      ctx->structs = realloc(ctx->structs, sizeof(FFIStruct) * ctx->struct_cap);
    }
    ctx->structs[ctx->struct_count++] = s;
  }

  /* Included paths */
  uint32_t ni;
  if (fread(&ni, 4, 1, f) != 1) {
    fclose(f);
    return false;
  }
  for (uint32_t i = 0; i < ni; i++) {
    char *inc = read_str(f);
    if (inc) {
      if (ctx->included_count >= ctx->included_cap) {
        ctx->included_cap *= 2;
        ctx->included =
            realloc(ctx->included, sizeof(char *) * ctx->included_cap);
      }
      ctx->included[ctx->included_count++] = inc;
    }
  }

  fclose(f);
  ffi_debug_log(debug, "cache loaded (%d fns, %d consts, %d structs)",
                ctx->function_count, ctx->constant_count, ctx->struct_count);
  return true;
}
