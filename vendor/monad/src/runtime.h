#ifndef RUNTIME_H
#define RUNTIME_H

#include "arena.h"
#include "codegen.h"
#include <gmp.h>
#include <llvm-c/Core.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>

/// Arena

extern volatile int rt_interrupted;
extern Arena g_eval_arena;

/* Cooperative process attachment lifecycle used by compiler safe points. */
int __monad_live_start(void);
void __monad_live_checkpoint(void);
void __monad_live_stop(void);
void __monad_live_register_source(const char *source_path);
void __monad_live_register_include(const char *header, int system_include);
void __monad_live_register_global(const char *name, const char *symbol,
                                  const char *type, void *address);
void __monad_live_register_function(const char *name, const char *symbol,
                                    const char *scheme, void *address,
                                    int closure_abi);

/// Value Types

typedef enum {
  RT_INT,
  RT_BOOL,
  RT_FLOAT,
  RT_CHAR,
  RT_STRING,
  RT_SYMBOL,
  RT_KEYWORD,
  RT_LIST,
  RT_RATIO,
  RT_ARRAY,
  RT_NIL,
  RT_THUNK,
  RT_BIGNUM,
  RT_SET,
  RT_MAP,
  RT_OPAQUE,
  RT_CLOSURE,
  RT_PROOF,
  RT_BINDING,
  RT_VALUE_TYPE_COUNT, /* sentinel; not a runtime value */
} RuntimeValueType;

/// Forward Declarations

struct RuntimeValue;
struct ConsCell;
struct RuntimeList;
struct RuntimeSet;
struct RuntimeMap;
struct RuntimeProof;

typedef struct RuntimeValue *(*ThunkFn)(void *env);

/// RuntimeThunk

typedef struct RuntimeThunk {
  ThunkFn fn;
  void *env;
  struct RuntimeValue *value;
  int forced;
} RuntimeThunk;

/// RuntimeValue

typedef struct {
  void *fn_ptr;     // LLVM-compiled function pointer
  void **env;       // heap array of captured RuntimeValue* pointers
  int env_size;     // number of captured variables
  int arity;        // number of declared (non-captured) parameters
  char *name;       // optional debug name, NULL if anonymous
  void *opaque_env; // host-owned context for imported closure-ABI calls
} RuntimeClosure;

typedef struct RuntimeValue {
  RuntimeValueType type;
  union {
    int64_t int_val;
    double float_val;
    char char_val;
    char *string_val;
    char *symbol_val;
    char *keyword_val;
    mpz_t bignum_val;
    struct RuntimeList *list_val;
    struct RuntimeSet *set_val;
    struct RuntimeMap *map_val;
    RuntimeThunk *thunk_val;
    RuntimeClosure *closure_val;
    struct RuntimeProof *proof_val;
    void *opaque_val;
    struct {
      char *name;
      char *type;
      struct RuntimeValue *value; /* NULL for a declaration without a value */
    } binding;

    struct {
      int64_t numerator;
      int64_t denominator;
    } ratio_val;

    struct {
      struct RuntimeValue **elements;
      size_t length;
    } array_val;
  } data;
} RuntimeValue;

/// Closure

RuntimeValue *rt_value_closure(void *fn_ptr, void **env, int env_size,
                               int arity);
RuntimeValue *rt_value_closure_named(void *fn_ptr, void **env, int env_size,
                                     int arity, const char *name);
RuntimeValue *rt_value_closure_with_context(void *fn_ptr, void *context,
                                            int arity);
RuntimeValue *rt_value_closure_with_context_named(void *fn_ptr, void *context,
                                                  int arity, const char *name);
RuntimeValue *rt_closure_calln(RuntimeValue *closure, int n,
                               RuntimeValue **args);
/* The closure currently being invoked on this thread.  Hosts using the
 * closure ABI can use this to recover stable call identity when the ABI's
 * environment slot is intentionally null for imported functions. */
RuntimeValue *rt_current_call_closure(void);
/* Optional, bounded call-stack snapshot for native profilers.  The snapshot
 * is innermost-first and performs no allocation; return 0 if a call frame is
 * being changed or capture is disabled. */
void rt_profile_call_stack_enable(bool enabled);
extern volatile sig_atomic_t rt_profile_call_stack_enabled;
void rt_profile_call_enter(const char *name);
void rt_profile_call_exit(void);
size_t rt_profile_call_stack_snapshot(char (*frames)[64], size_t capacity);
void rt_closure_destroy_unique(RuntimeValue *closure, uint64_t moved_fields);
void *rt_closure_get_env(RuntimeValue *closure);
void *rt_closure_get_fn_ptr(RuntimeValue *closure);

/// HOF Callback Types

/* typedef RuntimeValue *(*RT_UnaryFn)(RuntimeValue *); */
/* typedef RuntimeValue *(*RT_BinaryFn)(RuntimeValue *, RuntimeValue *); */
typedef RuntimeValue *(*RT_UnaryFn)(void *env, int n, RuntimeValue **args);
typedef RuntimeValue *(*RT_BinaryFn)(void *env, int n, RuntimeValue **args);
typedef int (*RT_PredFn)(RuntimeValue *);

/// ConsCell
//
//  One arena allocation per cons node.
//  Head and tail thunks are inlined directly into the cell.
//  A NULL tail_val with tail_forced=1 signals end-of-list.

typedef struct ConsCell {
  ThunkFn head_fn;
  void *head_env;
  RuntimeValue *head_val;
  int head_forced;

  ThunkFn tail_fn;
  void *tail_env;
  RuntimeValue *tail_val;
  int tail_forced;
} ConsCell;

/// RuntimeList
//
//  Thin wrapper around ConsCell*.  NULL cell == empty list.

typedef struct RuntimeList {
  ConsCell *cell;
} RuntimeList;

/// RuntimeSet
//
//  Heap-allocated hash set using open addressing with linear probing.
//  Tombstones mark deleted slots so probe chains remain intact after disj.
//  Capacity is always a power of two.  Load factor threshold: 0.7.

typedef struct RuntimeSet {
  RuntimeValue **buckets;
  size_t capacity;
  size_t count;
  size_t tombstones;
  RuntimeValue *membership_predicate;
  bool is_integer_range;
  bool range_has_end;
  int64_t range_start;
  int64_t range_step;
  int64_t range_end;
} RuntimeSet;

/// RuntimeSet
//
// TODO Write description

typedef struct RuntimeMapEntry {
  RuntimeValue *key;
  RuntimeValue *val;
} RuntimeMapEntry;

typedef struct RuntimeMap {
  RuntimeMapEntry *buckets;
  size_t capacity;
  size_t count;
  size_t tombstones;
} RuntimeMap;

/// Thunks

RuntimeThunk *rt_thunk_of_value(RuntimeValue *val);
RuntimeThunk *rt_thunk_create(ThunkFn fn, void *env);
RuntimeValue *rt_force(RuntimeThunk *thunk);

/// List

RuntimeList *rt_list_new(void);
RuntimeList *rt_list_empty(void);
int rt_list_is_empty_list(RuntimeList *list);
int rt_is_pair(RuntimeValue *v);

RuntimeList *rt_list_lazy_cons(RuntimeThunk *head_thunk,
                               RuntimeThunk *tail_thunk);
RuntimeList *rt_list_cons(RuntimeValue *head_val, RuntimeList *tail_list);
RuntimeValue *rt_list_car(RuntimeList *list);
RuntimeList *rt_list_cdr(RuntimeList *list);
/* Exact pair-tail access preserves improper tails; sequence algorithms should
 * continue to use rt_list_cdr, which intentionally truncates non-list tails. */
RuntimeValue *rt_list_cdr_value(RuntimeList *list);
RuntimeValue *rt_value_cons(RuntimeValue *head, RuntimeValue *tail);
RuntimeValue *rt_list_nth(RuntimeList *list, int64_t index);
int64_t rt_list_length(RuntimeList *list);

void rt_list_append(RuntimeList *list, RuntimeValue *value);
RuntimeList *rt_list_append_lists(RuntimeList *a, RuntimeList *b);
RuntimeList *rt_list_copy(RuntimeList *src);
RuntimeList *rt_make_list(int64_t n, RuntimeValue *fill_val);

RuntimeList *rt_list_range(int64_t lo, int64_t hi);
RuntimeList *rt_list_from(int64_t lo);
RuntimeList *rt_list_from_step(int64_t lo, int64_t step);
RuntimeList *rt_list_take(RuntimeList *list, int64_t n);
RuntimeList *rt_list_drop(RuntimeList *list, int64_t n);

RuntimeList *rt_list_map(RuntimeList *list, void *env, RT_UnaryFn fn);
RuntimeValue *__rt_coll_map_closure(RuntimeValue *closure,
                                    RuntimeValue *collection);
RuntimeValue *rt_list_foldl(RuntimeList *list, RuntimeValue *init, void *env,
                            RT_BinaryFn fn);
RuntimeValue *rt_list_foldr(RuntimeList *list, RuntimeValue *init, void *env,
                            RT_BinaryFn fn);
RuntimeList *rt_list_filter(RuntimeList *list, void *env, RT_UnaryFn pred);
RuntimeList *rt_list_zipwith(RuntimeList *a, RuntimeList *b, void *env,
                             RT_BinaryFn fn);

/// Set

RuntimeSet *rt_set_new(void);
RuntimeSet *rt_set_of(RuntimeValue **vals, size_t n);
RuntimeSet *rt_set_from_list(RuntimeList *list);
RuntimeSet *rt_set_from_array(RuntimeValue *array_rv);
RuntimeSet *rt_set_from_predicate(RuntimeValue *predicate);
RuntimeSet *rt_set_range(int64_t start, int64_t step, int64_t end, int has_end);
RuntimeSet *rt_set_conj(RuntimeSet *s, RuntimeValue *val);
RuntimeSet *rt_set_disj(RuntimeSet *s, RuntimeValue *val);
RuntimeSet *rt_set_conj_mut(RuntimeSet *s, RuntimeValue *val);
RuntimeSet *rt_set_disj_mut(RuntimeSet *s, RuntimeValue *val);
int rt_set_contains(RuntimeSet *s, RuntimeValue *val);
RuntimeValue *rt_set_get(RuntimeSet *s, RuntimeValue *key);
int64_t rt_set_count(RuntimeSet *s);
RuntimeList *rt_set_seq(RuntimeSet *s);
int rt_set_equal(RuntimeSet *a, RuntimeSet *b);
void rt_set_free(RuntimeSet *s);

RuntimeValue *rt_set_foldl(RuntimeSet *s, RuntimeValue *init, void *env,
                           RT_BinaryFn fn);
RuntimeList *rt_set_map(RuntimeSet *s, void *env, RT_UnaryFn fn);
RuntimeSet *rt_set_filter(RuntimeSet *s, void *env, RT_UnaryFn pred);

/// Map

RuntimeMap *rt_map_new(void);
RuntimeMap *rt_map_assoc(RuntimeMap *m, RuntimeValue *key, RuntimeValue *val);
RuntimeMap *rt_map_assoc_mut(RuntimeMap *m, RuntimeValue *key,
                             RuntimeValue *val);
RuntimeMap *rt_map_dissoc(RuntimeMap *m, RuntimeValue *key);
RuntimeMap *rt_map_dissoc_mut(RuntimeMap *m, RuntimeValue *key);
RuntimeValue *rt_map_get(RuntimeMap *m, RuntimeValue *key,
                         RuntimeValue *default_val);
int rt_map_contains(RuntimeMap *m, RuntimeValue *key);
RuntimeValue *rt_map_find(RuntimeMap *m, RuntimeValue *key);
int64_t rt_map_count(RuntimeMap *m);
RuntimeList *rt_map_keys(RuntimeMap *m);
RuntimeList *rt_map_vals(RuntimeMap *m);
RuntimeMap *rt_map_merge(RuntimeMap *a, RuntimeMap *b);
RuntimeMap *rt_map_merge_with(RuntimeMap *a, RuntimeMap *b,
                              RuntimeValue *(*fn)(RuntimeValue *,
                                                  RuntimeValue *));
int rt_map_equal(RuntimeMap *a, RuntimeMap *b);
void rt_map_free(RuntimeMap *m);

/// Equality

int rt_equal_p(RuntimeValue *a, RuntimeValue *b);

/// Value Construction
//
//  Hot path (arena):   int, float, char, list, nil, thunk
//  Long-lived (heap):  string, symbol, keyword, ratio, array, set

RuntimeValue *rt_value_int(int64_t val);
RuntimeValue *rt_value_bool(int val);
RuntimeValue *rt_value_float(double val);
RuntimeValue *rt_value_char(char val);
RuntimeValue *rt_value_string(const char *val);
RuntimeValue *rt_value_string_take(char *val);
RuntimeValue *rt_value_symbol(const char *val);
RuntimeValue *rt_value_keyword(const char *val);
RuntimeValue *rt_value_list(RuntimeList *val);
RuntimeValue *rt_value_nil(void);
RuntimeValue *rt_value_thunk(RuntimeThunk *thunk);
RuntimeValue *rt_value_ratio(int64_t numerator, int64_t denominator);
RuntimeValue *rt_value_array(size_t length);
RuntimeValue *rt_value_set(RuntimeSet *s);
RuntimeValue *rt_value_map(RuntimeMap *m);
RuntimeValue *rt_value_opaque(void *p);
RuntimeValue *rt_value_proof(const char *conclusion);
RuntimeValue *rt_value_binding(const char *name, const char *type,
                               RuntimeValue *value);
RuntimeValue *rt_binding_get(RuntimeValue *context, const char *name,
                             const char *type);
/* Copy a value out of the transient evaluation arena for storage in a live
 * top-level cell.  The embedding layer uses this at the setq boundary so a
 * later arena reset cannot invalidate persistent Lisp state. */
RuntimeValue *rt_value_persist(RuntimeValue *value);
void *rt_unbox_opaque(RuntimeValue *v);

/// Unboxing

int64_t rt_unbox_int(RuntimeValue *v);
double rt_unbox_float(RuntimeValue *v);
char rt_unbox_char(RuntimeValue *v);
char *rt_unbox_string(RuntimeValue *v);
RuntimeList *rt_unbox_list(RuntimeValue *v);
RuntimeSet *rt_unbox_set(RuntimeValue *v);
RuntimeMap *rt_unbox_map(RuntimeValue *v);
int rt_value_is_nil(RuntimeValue *v);
/* Scheme nil? treats the empty list as nil as well as the explicit nil box.
 * The helper accepts both erased RuntimeValue* boxes and native RuntimeList*
 * values used by typed sequence functions. */
int rt_value_is_nil_or_empty_list(RuntimeValue *v);
int rt_value_truthy(RuntimeValue *v);

/// Array

void rt_array_set(RuntimeValue *array, size_t index, RuntimeValue *value);
RuntimeValue *rt_array_get(RuntimeValue *array, size_t index);
int64_t rt_array_length(RuntimeValue *array);

/* Generate a nested matrix/list from runtime extents and an index callback.
 * The callback receives one zero-based Int argument per extent. */
RuntimeValue *rt_matrix_generate(RuntimeValue *dimensions,
                                 RuntimeValue *callback);

/// Ratio

RuntimeValue *rt_ratio_from_int(int64_t n);
RuntimeValue *rt_ratio_add(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_ratio_sub(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_ratio_mul(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_ratio_div(RuntimeValue *a, RuntimeValue *b);
int64_t rt_ratio_to_int(RuntimeValue *ratio);
double rt_ratio_to_float(RuntimeValue *ratio);

/// Bignum

RuntimeValue *rt_value_bignum_from_str(const char *s);
RuntimeValue *rt_value_bignum_from_i64(int64_t n);
RuntimeValue *rt_promote_to_bignum(RuntimeValue *v);
int rt_value_is_bignum(RuntimeValue *v);
RuntimeValue *rt_bignum_add(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_bignum_sub(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_bignum_mul(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_bignum_div(RuntimeValue *a, RuntimeValue *b);

/// Printing

void rt_print_value(RuntimeValue *val);
void rt_print_int_grouped(int64_t value, int newline);
void rt_print_uint_grouped(uint64_t value, int newline);
void rt_print_value_newline(RuntimeValue *val);
void rt_print_list(RuntimeList *list);
void rt_print_list_unbounded(RuntimeList *list);
void __print_i128(__int128 v);
void __print_u128(unsigned __int128 v);

/// Memory Management

void rt_value_free(RuntimeValue *val);
void rt_list_free(RuntimeList *list);
void rt_thunk_free(RuntimeThunk *thunk);
void rt_set_free(RuntimeSet *s);

/// Layout pointer registry
void __layout_ptr_set(const char *name, void *ptr);
void *__layout_ptr_get(const char *name);

/// Assert

void __monad_assert_fail(const char *label);
void __monad_runtime_error(const char *file, long line, long col,
                           const char *msg);

/// AST Conversion

RuntimeValue *rt_ast_to_runtime_value(AST *ast);
char *rt_string_take(const char *s, int64_t n);
char *rt_string_drop(const char *s, int64_t n);
int64_t rt_string_byte(const char *s, int64_t index);
char *rt_char_string(int64_t codepoint);
char *rt_int_to_string(int64_t value);
char *rt_string_concat(const char *a, const char *b);
RuntimeList *rt_string_to_list(const char *s);
void *rt_nat_from_int(int64_t value);
void *primStringUncons(const char *text);
RuntimeList *primStringToList(const char *text);
char *primStringFromList(RuntimeList *characters);
char *primStringAppend(const char *left, const char *right);
int primStringEquality(const char *left, const char *right);
void *Builtin_Char__primByteCharToNat(uint8_t character);
void *primByteCharToNat(uint8_t character);
void *primNonnegativeIntToNat(int64_t value);
int primCharEquality(const void *left, const void *right);
RuntimeValue *primWord64ToNat(RuntimeValue *word);
RuntimeValue *primWord64FromNat(void *natural);
int primFloatInequality(double left, double right);
int primFloatEquality(double left, double right);
int primFloatLess(double left, double right);
int primFloatIsInfinite(double value);
int primFloatIsNaN(double value);
int primFloatIsNegativeZero(double value);
int primFloatIsSafeInteger(double value);
double primFloatPlus(double left, double right);
double primFloatMinus(double left, double right);
double primFloatTimes(double left, double right);
double primFloatDiv(double left, double right);
double primFloatPow(double left, double right);
double primFloatNegate(double value);
double primFloatSqrt(double value);
double primFloatExp(double value);
double primFloatLog(double value);
double primFloatSin(double value);
double primFloatCos(double value);
double primFloatTan(double value);
double primFloatASin(double value);
double primFloatACos(double value);
double primFloatATan(double value);
double primFloatATan2(double y, double x);
double primFloatSinh(double value);
double primFloatCosh(double value);
double primFloatTanh(double value);
double primFloatASinh(double value);
double primFloatACosh(double value);
double primFloatATanh(double value);
char *primShowChar(void *character);
char *primShowString(const char *text);
char *primShowNat(void *natural);
char *primShowInteger(void *integer);
void *rt_arr_concat(void *d1, int64_t l1, void *d2, int64_t l2,
                    int64_t elem_size);
RuntimeValue *rt_coll_wrap(RuntimeValue *coll, RuntimeValue *item);
RuntimeValue *rt_coll_empty(RuntimeValue *coll);
RuntimeValue *rt_coll_concat(RuntimeValue *a, RuntimeValue *b);
RuntimeValue *rt_coll_prepend(RuntimeValue *item, RuntimeValue *coll);
RuntimeValue *rt_coll_lazy_cons(RuntimeValue *head, RuntimeThunk *tail_thunk);
RuntimeValue *rt_coll_drop(RuntimeValue *coll, int64_t n);
int64_t rt_coll_count(RuntimeValue *coll);
int64_t __rt_count(RuntimeValue *coll);
RuntimeValue *__rt_directory_names(const char *path, int64_t *status);
char *__rt_join_path(const char *parent, const char *child);
bool __rt_set_singleton(RuntimeValue *set);
RuntimeValue *__rt_set_intersection(RuntimeValue *left, RuntimeValue *right);
int rt_coll_contains(RuntimeValue *coll, RuntimeValue *value);
int rt_coll_starts_with(RuntimeValue *coll, RuntimeValue *prefix);
int rt_coll_ends_with(RuntimeValue *coll, RuntimeValue *suffix);
int rt_coll_is_empty(RuntimeValue *coll);

/// LLVM
//// Runtime Declaration

void declare_runtime_functions(CodegenContext *ctx);
LLVMTypeRef get_rt_value_type(CodegenContext *ctx);
LLVMTypeRef get_rt_list_type(CodegenContext *ctx);

LLVMValueRef get___print_i128(CodegenContext *ctx);
LLVMValueRef get___print_u128(CodegenContext *ctx);

LLVMValueRef get___monad_runtime_error(CodegenContext *ctx);

//// Closure

LLVMValueRef get_rt_value_closure(CodegenContext *ctx);
LLVMValueRef get_rt_value_string_take(CodegenContext *ctx);
LLVMValueRef get_rt_value_closure_named(CodegenContext *ctx);
LLVMValueRef get_rt_value_closure_with_context(CodegenContext *ctx);
LLVMValueRef get_rt_value_closure_with_context_named(CodegenContext *ctx);
LLVMValueRef get_rt_closure_calln(CodegenContext *ctx);
LLVMValueRef get_rt_closure_get_fn_ptr(CodegenContext *ctx);

//// Thunks

LLVMValueRef get_rt_thunk_of_value(CodegenContext *ctx);
LLVMValueRef get_rt_thunk_create(CodegenContext *ctx);
LLVMValueRef get_rt_force(CodegenContext *ctx);

//// List

LLVMValueRef get_rt_list_new(CodegenContext *ctx);
LLVMValueRef get_rt_list_empty(CodegenContext *ctx);
LLVMValueRef get_rt_list_lazy_cons(CodegenContext *ctx);
LLVMValueRef get_rt_list_cons(CodegenContext *ctx);
LLVMValueRef get_rt_list_is_empty_list(CodegenContext *ctx);
LLVMValueRef get_rt_list_is_empty(CodegenContext *ctx);
LLVMValueRef get_rt_is_pair(CodegenContext *ctx);
LLVMValueRef get_rt_list_car(CodegenContext *ctx);
LLVMValueRef get_rt_list_cdr(CodegenContext *ctx);
LLVMValueRef get_rt_list_cdr_value(CodegenContext *ctx);
LLVMValueRef get_rt_list_nth(CodegenContext *ctx);
LLVMValueRef get_rt_list_length(CodegenContext *ctx);
LLVMValueRef get_rt_list_append(CodegenContext *ctx);
LLVMValueRef get_rt_list_append_lists(CodegenContext *ctx);
LLVMValueRef get_rt_list_copy(CodegenContext *ctx);
LLVMValueRef get_rt_make_list(CodegenContext *ctx);
LLVMValueRef get_rt_list_range(CodegenContext *ctx);
LLVMValueRef get_rt_list_from(CodegenContext *ctx);
LLVMValueRef get_rt_list_from_step(CodegenContext *ctx);
LLVMValueRef get_rt_list_take(CodegenContext *ctx);
LLVMValueRef get_rt_list_drop(CodegenContext *ctx);
LLVMValueRef get_rt_list_map(CodegenContext *ctx);
LLVMValueRef get___rt_coll_map_closure(CodegenContext *ctx);
LLVMValueRef get_rt_list_foldl(CodegenContext *ctx);
LLVMValueRef get_rt_list_foldr(CodegenContext *ctx);
LLVMValueRef get_rt_list_filter(CodegenContext *ctx);
LLVMValueRef get_rt_list_zip(CodegenContext *ctx);
LLVMValueRef get_rt_list_zipwith(CodegenContext *ctx);

////  Set

LLVMValueRef get_rt_set_new(CodegenContext *ctx);
LLVMValueRef get_rt_set_of(CodegenContext *ctx);
LLVMValueRef get_rt_set_from_list(CodegenContext *ctx);
LLVMValueRef get_rt_set_from_array(CodegenContext *ctx);
LLVMValueRef get_rt_set_from_predicate(CodegenContext *ctx);
LLVMValueRef get_rt_set_contains(CodegenContext *ctx);
LLVMValueRef get_rt_set_conj(CodegenContext *ctx);
LLVMValueRef get_rt_set_disj(CodegenContext *ctx);
LLVMValueRef get_rt_set_conj_mut(CodegenContext *ctx);
LLVMValueRef get_rt_set_disj_mut(CodegenContext *ctx);
LLVMValueRef get_rt_set_get(CodegenContext *ctx);
LLVMValueRef get_rt_set_count(CodegenContext *ctx);
LLVMValueRef get_rt_set_seq(CodegenContext *ctx);
LLVMValueRef get_rt_set_range(CodegenContext *ctx);
LLVMValueRef get_rt_value_set(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_set(CodegenContext *ctx);

LLVMValueRef get_rt_set_foldl(CodegenContext *ctx);
LLVMValueRef get_rt_set_map(CodegenContext *ctx);
LLVMValueRef get_rt_set_filter(CodegenContext *ctx);

//// Map

LLVMValueRef get_rt_map_new(CodegenContext *ctx);
LLVMValueRef get_rt_map_assoc(CodegenContext *ctx);
LLVMValueRef get_rt_map_assoc_mut(CodegenContext *ctx);
LLVMValueRef get_rt_map_dissoc(CodegenContext *ctx);
LLVMValueRef get_rt_map_dissoc_mut(CodegenContext *ctx);
LLVMValueRef get_rt_map_get(CodegenContext *ctx);
LLVMValueRef get_rt_map_contains(CodegenContext *ctx);
LLVMValueRef get_rt_map_find(CodegenContext *ctx);
LLVMValueRef get_rt_map_count(CodegenContext *ctx);
LLVMValueRef get_rt_map_keys(CodegenContext *ctx);
LLVMValueRef get_rt_map_vals(CodegenContext *ctx);
LLVMValueRef get_rt_map_merge(CodegenContext *ctx);
LLVMValueRef get_rt_value_map(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_map(CodegenContext *ctx);

//// Equality

LLVMValueRef get_rt_equal_p(CodegenContext *ctx);

//// Unboxing

LLVMValueRef get_rt_unbox_int(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_float(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_char(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_string(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_list(CodegenContext *ctx);
LLVMValueRef get_rt_unbox_opaque(CodegenContext *ctx);
LLVMValueRef get_rt_value_is_nil(CodegenContext *ctx);
LLVMValueRef get_rt_value_is_nil_or_empty_list(CodegenContext *ctx);
LLVMValueRef get_rt_value_truthy(CodegenContext *ctx);
LLVMValueRef get_rt_print_value_newline(CodegenContext *ctx);

//// Value Construction

LLVMValueRef get_rt_value_int(CodegenContext *ctx);
LLVMValueRef get_rt_value_bool(CodegenContext *ctx);
LLVMValueRef get_rt_value_float(CodegenContext *ctx);
LLVMValueRef get_rt_value_char(CodegenContext *ctx);
LLVMValueRef get_rt_value_string(CodegenContext *ctx);
LLVMValueRef get_rt_value_symbol(CodegenContext *ctx);
LLVMValueRef get_rt_value_keyword(CodegenContext *ctx);
LLVMValueRef get_rt_value_list(CodegenContext *ctx);
LLVMValueRef get_rt_value_nil(CodegenContext *ctx);
LLVMValueRef get_rt_value_thunk(CodegenContext *ctx);
LLVMValueRef get_rt_value_proof(CodegenContext *ctx);
LLVMValueRef get_rt_value_binding(CodegenContext *ctx);
LLVMValueRef get_rt_binding_get(CodegenContext *ctx);
LLVMValueRef get_rt_value_ratio(CodegenContext *ctx);
LLVMValueRef get_rt_value_array(CodegenContext *ctx);
LLVMValueRef get_rt_value_opaque(CodegenContext *ctx);

//// Array

LLVMValueRef get_rt_array_set(CodegenContext *ctx);
LLVMValueRef get_rt_array_get(CodegenContext *ctx);
LLVMValueRef get_rt_array_length(CodegenContext *ctx);

//// Ratio

LLVMValueRef get_rt_ratio_from_int(CodegenContext *ctx);
LLVMValueRef get_rt_ratio_add(CodegenContext *ctx);
LLVMValueRef get_rt_ratio_sub(CodegenContext *ctx);
LLVMValueRef get_rt_ratio_mul(CodegenContext *ctx);
LLVMValueRef get_rt_ratio_div(CodegenContext *ctx);
LLVMValueRef get_rt_ratio_to_int(CodegenContext *ctx);
LLVMValueRef get_rt_ratio_to_float(CodegenContext *ctx);

//// Print

LLVMValueRef get_rt_print_value(CodegenContext *ctx);
LLVMValueRef get_rt_print_int_grouped(CodegenContext *ctx);
LLVMValueRef get_rt_print_uint_grouped(CodegenContext *ctx);
LLVMValueRef get_rt_print_list(CodegenContext *ctx);

//// String

LLVMValueRef get_rt_string_take(CodegenContext *ctx);
LLVMValueRef get_rt_string_drop(CodegenContext *ctx);
LLVMValueRef get_rt_string_byte(CodegenContext *ctx);
LLVMValueRef get_rt_char_string(CodegenContext *ctx);
LLVMValueRef get_rt_int_to_string(CodegenContext *ctx);
LLVMValueRef get_rt_string_concat(CodegenContext *ctx);
LLVMValueRef get_rt_arr_concat(CodegenContext *ctx);
LLVMValueRef get_rt_coll_wrap(CodegenContext *ctx);
LLVMValueRef get_rt_coll_empty(CodegenContext *ctx);
LLVMValueRef get_rt_coll_concat(CodegenContext *ctx);
LLVMValueRef get_rt_coll_prepend(CodegenContext *ctx);
LLVMValueRef get_rt_coll_lazy_cons(CodegenContext *ctx);
LLVMValueRef get_rt_coll_drop(CodegenContext *ctx);
LLVMValueRef get_rt_coll_count(CodegenContext *ctx);
LLVMValueRef get_rt_coll_contains(CodegenContext *ctx);
LLVMValueRef get_rt_coll_starts_with(CodegenContext *ctx);
LLVMValueRef get_rt_coll_ends_with(CodegenContext *ctx);
LLVMValueRef get_rt_coll_is_empty(CodegenContext *ctx);

LLVMValueRef get_rt_ast_to_runtime_value(CodegenContext *ctx);

#endif // RUNTIME_H
