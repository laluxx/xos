#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef MONAD_THREAD_LOCAL
#if defined(_MSC_VER)
#define MONAD_THREAD_LOCAL __declspec(thread)
#else
#define MONAD_THREAD_LOCAL __thread
#endif
#endif

typedef enum {
  TYPE_INT,
  TYPE_FLOAT,
  TYPE_CHAR,
  TYPE_BYTE,
  TYPE_STRING,
  TYPE_SYMBOL,
  TYPE_BOOL,
  TYPE_HEX,
  TYPE_BIN,
  TYPE_OCT,
  TYPE_LIST,
  TYPE_KEYWORD,
  TYPE_RATIO,
  TYPE_ARR,
  TYPE_FN,
  TYPE_LAYOUT,
  TYPE_SET,
  TYPE_MAP,
  TYPE_F32,
  TYPE_I8,
  TYPE_U8,
  TYPE_I16,
  TYPE_U16,
  TYPE_I32,
  TYPE_U32,
  TYPE_I64,
  TYPE_U64,
  TYPE_I128,
  TYPE_U128,
  TYPE_UNKNOWN,
  TYPE_VAR,           // HM type variable    — 'a, 'b, etc.
  TYPE_ARROW,         // function type       — param -> return
  TYPE_VARIADIC,      // List 'a rest params — (. args)
  TYPE_COLL,          // Abstract collection — List | Set | Arr
  TYPE_PTR,           // Pointer :: T        — typed pointer to T
  TYPE_INT_ARBITRARY, // I<n> / U<n>         — arbitrary-width integer, 1–64 or
                      // 128
  TYPE_F80,           // F80                 — x87 extended precision
  TYPE_OPTIONAL,      // T?                  — optional type
  TYPE_NIL,           // nil
  TYPE_APP,           // type application: M a (e.g. Maybe Float)
  TYPE_PATH,          // Path literal      -- filesystem path
  TYPE_ESCAPE,        // Escape literal    -- terminal/control escape sequence
  TYPE_UNIT,          // () / Unit         -- one-value unit return type
  TYPE_FINITE_SET,    // {v1, v2, ...}     -- finite union of singleton types
  TYPE_UNION,         // canonical inclusive union of value types
  TYPE_ANY,           // top type: accepts every value
  TYPE_NEVER,         // bottom type: has no values
  TYPE_INTERSECTION,  // canonical structural intersection of value types
} TypeKind;

/// A single function parameter descriptor

typedef struct FnParam {
  char *name;        // parameter name (may be NULL for builtins)
  struct Type *type; // parameter type (NULL = polymorphic '_')
  bool optional;     // => (#:optional)
  bool rest;         // variadic rest '. _'
} FnParam;

// One field inside a TYPE_LAYOUT
typedef struct LayoutField {
  char *name;        // field name
  struct Type *type; // resolved type of the field
  int offset;        // byte offset within the struct
  int size;          // byte size of this field
} LayoutField;

/// Type

typedef struct Type {
  TypeKind kind;

  // TYPE_VAR
  int var_id; // unique type-variable ID

  // TYPE_ARROW  (param -> ret)
  struct Type *arrow_param;
  struct Type *arrow_ret;
  /* A leading effect arrow such as `-io-> T` has no ordinary value
   * parameter.  Keep that distinction explicit instead of encoding a
   * fake unknown parameter in the semantic type. */
  bool arrow_is_nullary;
  /* Canonical portable latent-effect contract for this arrow stage.
   * Solver-owned rows stay in inference arenas; types and interfaces own
   * this arena-independent encoding. NULL denotes legacy/absent evidence,
   * while a serialized empty scheme denotes a proved-pure stage. */
  char *arrow_effect_scheme;
  bool arrow_effect_complete;
  bool arrow_effect_scheme_owned;
  /* Lossless source-level spelling between '-' and '->'.  Elaboration
   * decides whether this names a concrete effect row or a quantified row
   * variable; the type parser must not guess from capitalization. */
  char *arrow_effect_name;

  // TYPE_FN
  struct FnParam *params;
  int param_count;
  struct Type *return_type;

  // TYPE_LIST
  struct Type **list_types;
  int list_count;

  // SINGLE ELEMENT (used by PTR, OPTIONAL, COLL)
  struct Type *element_type;

  // TYPE_ARR — fat pointer { T* data, i64 size }
  struct Type *arr_element_type;
  int64_t arr_size;     // fixed size; -1 = runtime-sized
  int64_t arr_min_size; // minimum runtime length; zero if unbounded
  int64_t arr_max_size; // maximum runtime length; -1 = unbounded
  bool arr_is_fat;      // true = runtime fat pointer {data, size}
  bool arr_is_heap;     // true = heap-growable    {data, size, cap}
  bool arr_is_matrix;   // matrix axes use one-based callable indexing

  // TYPE_MAP — runtime representation is erased, semantic type is Map k v
  struct Type *map_key_type;
  struct Type *map_value_type;

  // TYPE_LAYOUT
  char *layout_name;
  LayoutField *layout_fields;
  int layout_field_count;
  int layout_total_size;
  bool layout_packed;
  int layout_align;
  bool layout_is_scalar; /* true for opaque handle typedefs like VkInstance */
  bool layout_is_inline; /* true when used as a nested field (not a pointer) */

  // TYPE_INT_ARBITRARY
  int numeric_width;   // bit-width: 1–64 or 128
  bool numeric_signed; // true = I (signed), false = U (unsigned)
  enum {
    INTEGER_OVERFLOW_TRAP = 0,
    INTEGER_OVERFLOW_WRAP,
    INTEGER_OVERFLOW_SATURATE,
    INTEGER_OVERFLOW_CHECKED
  } integer_overflow;

  // TYPE_APP — type constructor application: M a
  char *app_constructor; // e.g. "Maybe"
  struct Type *app_arg;  // e.g. Float

  // TYPE_FINITE_SET
  char *finite_name;
  size_t finite_member_count;
} Type;

#define list_elem element_type

/// Type Refinement

typedef struct RefinementEntry {
  char *name;
  char *pred_name;
  char *base_type;
  struct AST *predicate_ast; // owned clone for static evaluation
  char *var;                 // bound variable name e.g. "x"
  struct RefinementEntry *next;
} RefinementEntry;

extern MONAD_THREAD_LOCAL RefinementEntry *g_refinements;

typedef struct TypeAlias {
  char *alias_name;
  char *target_name;
  char **parameters;
  size_t parameter_count;
  bool transparent;
  struct TypeAlias *next;
} TypeAlias;

extern MONAD_THREAD_LOCAL TypeAlias *g_aliases;

typedef enum {
  FINITE_MEMBER_SYMBOL,
  FINITE_MEMBER_NUMBER,
  FINITE_MEMBER_STRING,
  FINITE_MEMBER_CHAR,
  FINITE_MEMBER_KEYWORD,
} FiniteMemberKind;

typedef struct FiniteTypeMember {
  FiniteMemberKind kind;
  char *spelling;
  double number;
  unsigned int character;
} FiniteTypeMember;

typedef struct FiniteTypeSetEntry {
  char *name;
  FiniteTypeMember *members;
  size_t member_count;
  struct FiniteTypeSetEntry *next;
} FiniteTypeSetEntry;

extern MONAD_THREAD_LOCAL FiniteTypeSetEntry *g_finite_type_sets;

bool finite_type_set_register(const char *name, const char **members,
                              size_t member_count);
bool finite_type_set_register_ast(const char *name, struct AST **members,
                                  size_t member_count);
const FiniteTypeSetEntry *finite_type_set_lookup(const char *name);
bool finite_type_set_is_integer_family(const FiniteTypeSetEntry *entry);
const FiniteTypeSetEntry *finite_type_set_lookup_member(const char *member,
                                                        size_t *ordinal);
size_t finite_type_set_member_type_count(const char *member);
bool finite_type_set_contains_symbol(const char *name, const char *member,
                                     size_t *ordinal);
const FiniteTypeSetEntry *
finite_type_set_lookup_literal(const struct AST *member, size_t *ordinal);
bool finite_type_set_contains_literal(const char *name,
                                      const struct AST *member,
                                      size_t *ordinal);
void finite_type_set_free_all(void);
Type *type_finite_set(const char *name, size_t member_count);

/// Constructors — ground types

Type *type_unknown(void);
Type *type_int(void);
Type *type_float(void);
Type *type_char(void);
Type *type_byte(void);
Type *type_string(void);
Type *type_symbol(void);
Type *type_bool(void);
bool type_is_bool(const Type *type);
Type *type_hex(void);
Type *type_bin(void);
Type *type_oct(void);
Type *type_keyword(void);
Type *type_ratio(void);
Type *type_set(void);
Type *type_set_of(Type *element_type);
Type *type_map(void);
Type *type_map_of(Type *key_type, Type *value_type);
Type *type_coll(void);
Type *type_f32(void);
Type *type_i8(void);
Type *type_u8(void);
Type *type_i16(void);
Type *type_u16(void);
Type *type_i32(void);
Type *type_u32(void);
Type *type_i64(void);
Type *type_u64(void);
Type *type_i128(void);
Type *type_u128(void);
Type *type_f80(void);
Type *type_int_arbitrary(int width, bool is_signed); // I<n> or U<n>

/// Constructors — compound types

Type *type_list(Type **types, int count);
Type *type_arr(Type *element_type, int64_t size);
Type *type_arr_fat(Type *element_type); // runtime fat pointer  {data, size}
Type *
type_arr_heap(Type *element_type); // heap growable array  {data, size, cap}
bool type_array_extent(const Type *type, size_t axis, int64_t *extent);
Type *type_path(void);
Type *type_escape(void);
Type *type_unit(void);
Type *type_fn(FnParam *params, int param_count, Type *return_type);
/* Canonical, name-sorted telescope. Field names are semantic, not positional.
 */
Type *type_bindings(const FnParam *fields, int count);
bool type_is_bindings(const Type *type);
Type *type_binding_field(const Type *type, const char *name);
Type *type_fn_builtin(int min_args, int opt_args, bool variadic);
Type *type_layout(const char *name, LayoutField *fields, int field_count,
                  int total_size, bool packed, int align);
Type *type_layout_ref(const char *name);
Type *type_ptr(Type *pointee);
Type *type_optional(Type *inner);
Type *type_nil(void);
Type *type_union(Type **members, int count);
Type *type_intersection(Type **members, int count);
Type *type_app(const char *constructor, Type *arg);

/// Constructors — HM types

Type *type_var(int id);                   // fresh type variable
Type *type_arrow(Type *param, Type *ret); // function/arrow type

Type *type_parse_fn_arrow(const char *fn_type_name);

/// Operations

Type *type_clone(Type *t);
void type_free(Type *t);
const char *type_to_string(Type *t);
bool types_equal(const Type *a, const Type *b); // structural equality
bool type_is_subtype(Type *sub, Type *sup);
bool type_name_is_subtype(const char *sub_name, const char *sup_name);
bool type_family_member_register(const char *base_name,
                                 const char *member_name);
const char *type_family_member_at(const char *base_name, size_t index);

/// Utilities

Type *infer_literal_type(double value, const char *literal_str);
Type *type_from_name(const char *name);

/// Refinement Type

void refinement_register(const char *name, const char *pred_name,
                         const char *base_type, void *pred_ast,
                         const char *var);

const char *refinement_pred_name(const char *type_name);
int refinement_check_literal(const char *type_name, double val,
                             const char **out_pred_src);
void refinement_free_all(void);
void type_alias_register(const char *alias_name, const char *target_name);
void type_alias_register_parameterized(const char *alias_name,
                                       const char *const *parameters,
                                       size_t parameter_count,
                                       const char *target_name);
char *type_alias_expand_application(const char *type_expression);
bool type_alias_is_registered(const char *type_name);
bool type_alias_is_parameterized(const char *type_name);
void type_alias_mark_transparent(const char *alias_name);
bool type_alias_is_transparent(const char *alias_name);
bool type_alias_target_head_matches(const char *alias_name,
                                    const char *target_name);
bool integer_policy_name_parse(const char *name, char *base_name,
                               size_t base_name_size, int *overflow_policy);
void type_alias_free_all(void);
/* Register a source-owned algebraic type name before function signatures are
 * elaborated. The runtime layout is supplied later by code generation. */
bool type_nominal_register(const char *name);
/* Record declaration ownership, distinguishing mathematical data Int from
 * publication of the machine Int namespace. */
bool type_nominal_declare(const char *name);
bool type_nominal_is_registered(const char *name);
typedef struct TypesPersistentState TypesPersistentState;
TypesPersistentState *types_persistent_state_create(void);
void types_persistent_state_destroy(TypesPersistentState *state);
bool types_persistent_state_enter(TypesPersistentState *state);
void types_persistent_state_leave(TypesPersistentState *state);

/// Annotation parsing

struct AST;
Type *parse_type_annotation(struct AST *ast);

/// Layout

int layout_compute_offsets(LayoutField *fields, int count, bool packed,
                           int (*elem_size_fn)(const char *type_name));

#endif // TYPES_H
