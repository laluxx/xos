#ifndef MONAD_EMBED_H
#define MONAD_EMBED_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(MONAD_EMBED_BUILD)
#define MONAD_API __declspec(dllexport)
#else
#define MONAD_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define MONAD_API __attribute__((visibility("default")))
#else
#define MONAD_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define MONAD_EMBED_ABI_VERSION UINT32_C(3)

typedef struct monad_runtime monad_runtime_t;
typedef struct monad_thread monad_thread_t;
typedef struct monad_module monad_module_t;
typedef struct monad_function monad_function_t;
typedef struct monad_native_registration monad_native_registration_t;
typedef struct monad_native_import monad_native_import_t;
typedef struct monad_variable monad_variable_t;
typedef struct monad_binding_snapshot monad_binding_snapshot_t;
typedef struct monad_foreign_type monad_foreign_type_t;
typedef struct monad_foreign_object monad_foreign_object_t;
typedef struct monad_object_space monad_object_space_t;
typedef struct monad_value monad_value_t;
typedef struct monad_dynamic_binding monad_dynamic_binding_t;
typedef void (*monad_native_address_t)(void);

/* Inline immediate-value helpers let C hosts use an allocation-free scalar
 * path without a checked object-space constructor on each value. The
 * constructor returns NULL outside its immediate range or on unsupported
 * targets; in that case use monad_value_make_i64. Immediate unboxing returns
 * 0 when VALUE is not an immediate i64. */
#if UINTPTR_MAX == UINT64_MAX
#define MONAD_EMBED_HAS_IMMEDIATE_I64 1
static inline int monad_value_is_immediate_i64(const monad_value_t *value) {
  return value && (((uintptr_t)value & (uintptr_t)7) == (uintptr_t)1);
}
static inline monad_value_t *monad_value_i64_immediate(int64_t number) {
  if (number < -(INT64_C(1) << 60) || number >= (INT64_C(1) << 60))
    return NULL;
  return (monad_value_t *)(((uintptr_t)(uint64_t)number << 3) | (uintptr_t)1);
}
static inline int monad_value_i64_immediate_unbox(const monad_value_t *value,
                                                  int64_t *number) {
  if (!number || !monad_value_is_immediate_i64(value))
    return 0;
  /* The tag occupies the low bits and the signed 61-bit payload occupies
   * the high bits. Arithmetic shift restores the sign in one operation;
   * supported 64-bit targets use two's-complement intptr_t. */
  *number = (int64_t)(intptr_t)value >> 3;
  return 1;
}
#else
#define MONAD_EMBED_HAS_IMMEDIATE_I64 0
static inline int monad_value_is_immediate_i64(const monad_value_t *value) {
  (void)value;
  return 0;
}
static inline monad_value_t *monad_value_i64_immediate(int64_t number) {
  (void)number;
  return NULL;
}
static inline int monad_value_i64_immediate_unbox(const monad_value_t *value,
                                                  int64_t *number) {
  (void)value;
  (void)number;
  return 0;
}
#endif

#define MONAD_MODULE_ABI_VERSION UINT32_C(1)
#define MONAD_NATIVE_ABI_VERSION UINT32_C(1)
#define MONAD_FOREIGN_TYPE_ABI_VERSION UINT32_C(2)

typedef enum monad_abi_calling_convention {
  MONAD_ABI_C = 1
} monad_abi_calling_convention_t;

/* Closed native ABI atoms. Composite and managed values are intentionally
 * absent until their representation and ownership judgments are complete. */
typedef enum monad_abi_type {
  MONAD_ABI_VOID = 0,
  MONAD_ABI_I8 = 1,
  MONAD_ABI_U8 = 2,
  MONAD_ABI_I16 = 3,
  MONAD_ABI_U16 = 4,
  MONAD_ABI_I32 = 5,
  MONAD_ABI_U32 = 6,
  MONAD_ABI_I64 = 7,
  MONAD_ABI_U64 = 8,
  MONAD_ABI_F32 = 9,
  MONAD_ABI_F64 = 10
} monad_abi_type_t;

typedef struct monad_abi_signature {
  uint32_t struct_size;
  uint32_t abi_version;
  monad_abi_calling_convention_t calling_convention;
  monad_abi_type_t result;
  const monad_abi_type_t *parameters;
  size_t parameter_count;
} monad_abi_signature_t;

/* Structural equality, not hash equality, authorizes an indirect call.
 * LLVM requires caller and callee prototypes to match; significant mismatch
 * can be undefined behavior:
 * https://llvm.org/docs/LangRef.html#call-instruction
 */

typedef struct monad_native_export_descriptor {
  const char *name;
  const monad_abi_signature_t *signature;
  uint64_t qtt_fingerprint;
  monad_native_address_t address;
} monad_native_export_descriptor_t;

/* Native module descriptors are borrowed for the lifetime of every bound
 * module handle. The export table must be strictly sorted by name, contain no
 * duplicates, and remain immutable until the last module handle is unloaded.
 * The runtime validates that contract once at bind time and then performs
 * logarithmic lookup without introducing a call wrapper. */
typedef struct monad_module_descriptor {
  uint32_t struct_size;
  uint32_t abi_version;
  const char *name;
  uint64_t artifact_fingerprint;
  /* Invoked at most once per runtime for a (name, artifact fingerprint)
   * identity, outside the runtime lock. It must not recursively bind the same
   * module while its initialization is in progress. */
  void (*initialize)(void);
  const monad_native_export_descriptor_t *exports;
  size_t export_count;
} monad_module_descriptor_t;

typedef enum monad_status {
  MONAD_OK = 0,
  MONAD_ERROR_INVALID_ARGUMENT = 1,
  MONAD_ERROR_OUT_OF_MEMORY = 2,
  MONAD_ERROR_ABI_MISMATCH = 3,
  MONAD_ERROR_BUSY = 4,
  MONAD_ERROR_WRONG_THREAD = 5,
  MONAD_ERROR_NOT_FOUND = 6,
  MONAD_ERROR_SIGNATURE_MISMATCH = 7,
  MONAD_ERROR_CERTIFICATE_MISMATCH = 8,
  MONAD_ERROR_ALREADY_EXISTS = 9,
  MONAD_ERROR_TYPE_MISMATCH = 10,
  MONAD_ERROR_OWNERSHIP_VIOLATION = 11,
  MONAD_ERROR_IO = 12,
  MONAD_ERROR_INTERNAL = 255
} monad_status_t;

typedef void *(*monad_alloc_fn)(void *context, size_t size);
typedef void (*monad_free_fn)(void *context, void *pointer);

/* Allocator contract: allocate returns NULL exactly on failure and otherwise
 * returns storage aligned for any standard C object (at least max_align_t);
 * deallocate receives only pointers previously returned by this allocator's
 * allocate and is never invoked with NULL. */
typedef struct monad_allocator {
  void *context;
  monad_alloc_fn allocate;
  monad_free_fn deallocate;
} monad_allocator_t;

typedef struct monad_runtime_config {
  uint32_t struct_size;
  uint32_t abi_version;
  monad_allocator_t allocator;
} monad_runtime_config_t;

typedef struct monad_error {
  monad_status_t status;
  const char *message;
  /* Stable MON-xxxxx diagnostic identifier; NULL on success. */
  const char *code;
} monad_error_t;

/* The successful create operation transfers payload ownership to the object.
 * Its destroy callback runs synchronously on final release unless an executor
 * is supplied. No collector or hidden finalizer thread is involved. */
typedef void (*monad_foreign_destroy_fn)(void *payload, void *context);
typedef void (*monad_foreign_job_fn)(void *job_context);
/* schedule takes ownership of one finalization job and must invoke run(context)
 * exactly once. It may invoke it inline. The type and payload remain pinned
 * until that invocation completes. */
typedef void (*monad_foreign_schedule_fn)(void *context,
                                          monad_foreign_job_fn run,
                                          void *job_context);

typedef enum monad_foreign_ownership {
  MONAD_FOREIGN_UNIQUE = 1,
  MONAD_FOREIGN_SHARED = 2
} monad_foreign_ownership_t;

/* Runtime-generative nominal authority. Both words participate in identity;
 * neither is a portable structural type fingerprint. */
typedef struct monad_foreign_type_identity {
  uint64_t runtime;
  uint64_t local;
} monad_foreign_type_identity_t;

typedef struct monad_foreign_executor {
  void *context;
  monad_foreign_schedule_fn schedule;
} monad_foreign_executor_t;

typedef struct monad_foreign_type_descriptor {
  uint32_t struct_size;
  uint32_t abi_version;
  const char *name;
  const char *docstring;
  monad_foreign_ownership_t ownership;
  monad_foreign_destroy_fn destroy;
  void *destroy_context;
  monad_foreign_executor_t executor;
} monad_foreign_type_descriptor_t;

typedef enum monad_binding_kind {
  MONAD_BINDING_FUNCTION = 1,
  MONAD_BINDING_VARIABLE = 2,
  MONAD_BINDING_FOREIGN_TYPE = 3
} monad_binding_kind_t;

typedef struct monad_binding_info {
  uint32_t struct_size;
  monad_binding_kind_t kind;
  const char *name;
  const char *docstring;
  const monad_abi_signature_t *signature;
  monad_abi_type_t value_type;
  int64_t i64_value;
  uint64_t generation;
  monad_foreign_type_identity_t foreign_type_identity;
  monad_foreign_ownership_t foreign_ownership;
  int foreign_has_executor;
} monad_binding_info_t;

/* info strings and signature are borrowed from the registration and remain
 * valid only until that binding is redefined or released. Inventory APIs will
 * return independently retained snapshots for concurrent editor tooling. */

#define MONAD_BINDING_MASK_FUNCTION (UINT32_C(1) << MONAD_BINDING_FUNCTION)
#define MONAD_BINDING_MASK_VARIABLE (UINT32_C(1) << MONAD_BINDING_VARIABLE)
#define MONAD_BINDING_MASK_FOREIGN_TYPE                                        \
  (UINT32_C(1) << MONAD_BINDING_FOREIGN_TYPE)
#define MONAD_BINDING_MASK_ALL                                                 \
  (MONAD_BINDING_MASK_FUNCTION | MONAD_BINDING_MASK_VARIABLE |                 \
   MONAD_BINDING_MASK_FOREIGN_TYPE)

typedef struct monad_binding_filter {
  uint32_t struct_size;
  uint32_t kind_mask;
  monad_abi_type_t exact_type;
  const char *name_prefix;
} monad_binding_filter_t;

MONAD_API uint32_t monad_embed_abi_version(void);
MONAD_API const char *monad_embed_version_string(void);
MONAD_API const char *monad_status_name(monad_status_t status);
MONAD_API void monad_abi_signature_init(monad_abi_signature_t *signature,
                                        monad_abi_type_t result,
                                        const monad_abi_type_t *parameters,
                                        size_t parameter_count);
MONAD_API void
monad_module_descriptor_init(monad_module_descriptor_t *descriptor);
MONAD_API int monad_abi_signature_equal(const monad_abi_signature_t *left,
                                        const monad_abi_signature_t *right);

MONAD_API void monad_runtime_config_init(monad_runtime_config_t *config);
MONAD_API monad_status_t
monad_runtime_create(const monad_runtime_config_t *config,
                     monad_runtime_t **runtime, monad_error_t *error);
MONAD_API monad_status_t monad_runtime_destroy(monad_runtime_t *runtime,
                                               monad_error_t *error);

MONAD_API monad_status_t monad_thread_attach(monad_runtime_t *runtime,
                                             monad_thread_t **thread,
                                             monad_error_t *error);
MONAD_API monad_status_t monad_thread_detach(monad_thread_t *thread,
                                             monad_error_t *error);
MONAD_API monad_runtime_t *monad_thread_runtime(monad_thread_t *thread);

/* Dynamic editor value layer.  This is deliberately separate from the native
 * scalar ABI above: editor control paths need heterogeneous values, while hot
 * compiled calls must remain unboxed.  Values are immutable and reference
 * counted; object spaces own symbol interning, canonical host references, and
 * mutable global cells. */
typedef enum monad_value_kind {
  MONAD_VALUE_NIL = 0,
  MONAD_VALUE_BOOL = 1,
  MONAD_VALUE_I64 = 2,
  MONAD_VALUE_F64 = 3,
  MONAD_VALUE_STRING = 4,
  MONAD_VALUE_SYMBOL = 5,
  MONAD_VALUE_CONS = 6,
  MONAD_VALUE_HOST_REF = 7,
  MONAD_VALUE_PROCEDURE = 8
} monad_value_kind_t;

typedef monad_status_t (*monad_dynamic_native_fn)(
    monad_object_space_t *space, size_t argc, monad_value_t *const *argv,
    monad_value_t **result, void *context, monad_error_t *error);

typedef struct monad_dynamic_procedure_descriptor {
  uint32_t struct_size;
  const char *name;
  const char *docstring;
  size_t minimum_arity;
  size_t maximum_arity;
  monad_dynamic_native_fn function;
  void *context;
} monad_dynamic_procedure_descriptor_t;

MONAD_API monad_status_t monad_object_space_create(monad_thread_t *thread,
                                                   monad_object_space_t **space,
                                                   monad_error_t *error);
MONAD_API monad_status_t monad_object_space_destroy(monad_object_space_t *space,
                                                    monad_error_t *error);

/* Heap values are thread-affine: they belong to the object space that created
 * them, and only that space's owning thread may observe or mutate their
 * ownership. Common signed i64 values are immutable tagged immediates; they
 * allocate no storage, need no retain/release, and may be shared across object
 * spaces and threads. Immediate-only source inline paths do not access the
 * object-space handle; heap fallback remains owner-thread checked. Reference
 * counts for heap values are not atomic. */
MONAD_API monad_value_kind_t monad_value_kind(const monad_value_t *value);
MONAD_API void monad_value_retain(monad_value_t *value);
MONAD_API void monad_value_release(monad_value_t *value);
MONAD_API monad_value_t *monad_value_nil(monad_object_space_t *space);
MONAD_API monad_value_t *monad_value_bool(monad_object_space_t *space,
                                          int truth);
MONAD_API int monad_value_is_true(const monad_value_t *value);
MONAD_API monad_status_t monad_value_make_i64(monad_object_space_t *space,
                                              int64_t number,
                                              monad_value_t **value,
                                              monad_error_t *error);
MONAD_API monad_status_t monad_value_make_f64(monad_object_space_t *space,
                                              double number,
                                              monad_value_t **value,
                                              monad_error_t *error);
MONAD_API monad_status_t monad_value_make_string(monad_object_space_t *space,
                                                 const char *bytes,
                                                 size_t byte_count,
                                                 monad_value_t **value,
                                                 monad_error_t *error);
MONAD_API monad_status_t monad_value_intern_symbol(monad_object_space_t *space,
                                                   const char *name,
                                                   monad_value_t **value,
                                                   monad_error_t *error);
MONAD_API monad_status_t monad_value_cons(monad_object_space_t *space,
                                          monad_value_t *car,
                                          monad_value_t *cdr,
                                          monad_value_t **value,
                                          monad_error_t *error);
MONAD_API monad_status_t monad_value_intern_host_ref(
    monad_object_space_t *space, const char *type_name, void *pointer,
    uint64_t generation, monad_value_t **value, monad_error_t *error);
MONAD_API void monad_dynamic_procedure_descriptor_init(
    monad_dynamic_procedure_descriptor_t *descriptor);
MONAD_API monad_status_t monad_value_make_procedure(
    monad_object_space_t *space,
    const monad_dynamic_procedure_descriptor_t *descriptor,
    monad_value_t **value, monad_error_t *error);
/* Procedure metadata remains observable after a procedure crosses an
 * embedding boundary. Hosts use this to reconnect imported callable values
 * with native command/function cells without depending on opaque layout. */
MONAD_API monad_status_t monad_value_procedure_info(const monad_value_t *value,
                                                    const char **name,
                                                    size_t *minimum_arity,
                                                    size_t *maximum_arity,
                                                    monad_error_t *error);

MONAD_API monad_status_t monad_value_as_i64(const monad_value_t *value,
                                            int64_t *number,
                                            monad_error_t *error);
MONAD_API monad_status_t monad_value_as_f64(const monad_value_t *value,
                                            double *number,
                                            monad_error_t *error);
MONAD_API monad_status_t monad_value_bytes(const monad_value_t *value,
                                           const char **bytes,
                                           size_t *byte_count,
                                           monad_error_t *error);
MONAD_API monad_status_t monad_value_car(const monad_value_t *value,
                                         monad_value_t **car,
                                         monad_error_t *error);
MONAD_API monad_status_t monad_value_cdr(const monad_value_t *value,
                                         monad_value_t **cdr,
                                         monad_error_t *error);
/* Borrowed pair access for tight read-only walkers.  The returned child is
 * valid while VALUE remains retained; no reference is added and no error
 * object is populated.  Return NULL for a non-pair or missing child. */
MONAD_API const monad_value_t *
monad_value_car_borrowed(const monad_value_t *value);
MONAD_API const monad_value_t *
monad_value_cdr_borrowed(const monad_value_t *value);
typedef struct monad_value_pair_view {
  const monad_value_t *car;
  const monad_value_t *cdr;
} monad_value_pair_view_t;
/* Return both borrowed pair fields by value. The children stay valid while
 * PAIR remains retained. An empty view means non-pair. */
MONAD_API monad_value_pair_view_t
monad_value_pair_borrowed(const monad_value_t *pair);
typedef struct monad_i64_pair_step {
  const monad_value_t *cdr;
  int64_t car;
} monad_i64_pair_step_t;
/* Read an i64-headed pair and its borrowed tail with one boundary crossing.
 * A NULL cdr means PAIR is not a cons with an i64 car. */
MONAD_API monad_i64_pair_step_t
monad_value_i64_pair_step_borrowed(const monad_value_t *pair);
/* Read both pair fields with one boundary crossing. Return 1 for a cons and
 * 0 otherwise; outputs are borrowed and are cleared on failure. */
MONAD_API int monad_value_pair_parts_borrowed(const monad_value_t *pair,
                                              const monad_value_t **car,
                                              const monad_value_t **cdr);
MONAD_API monad_status_t monad_value_host_ref(const monad_value_t *value,
                                              const char *expected_type_name,
                                              void **pointer,
                                              uint64_t *generation,
                                              monad_error_t *error);
/* Inspect a host reference without requiring callers to know its nominal
 * type ahead of time.  The returned name is owned by the value and remains
 * valid while the value is retained. */
MONAD_API monad_status_t monad_value_host_ref_info(const monad_value_t *value,
                                                   const char **type_name,
                                                   void **pointer,
                                                   uint64_t *generation,
                                                   monad_error_t *error);
MONAD_API int monad_value_eq(const monad_value_t *left,
                             const monad_value_t *right);
MONAD_API monad_status_t monad_value_equal(const monad_value_t *left,
                                           const monad_value_t *right,
                                           int *equal, monad_error_t *error);
MONAD_API monad_status_t monad_value_call(monad_object_space_t *space,
                                          monad_value_t *procedure, size_t argc,
                                          monad_value_t *const *argv,
                                          monad_value_t **result,
                                          monad_error_t *error);

MONAD_API monad_status_t monad_dynamic_define(monad_object_space_t *space,
                                              const char *name,
                                              monad_value_t *initial_value,
                                              const char *docstring,
                                              monad_dynamic_binding_t **binding,
                                              monad_error_t *error);
MONAD_API monad_status_t monad_dynamic_define_procedure(
    monad_object_space_t *space,
    const monad_dynamic_procedure_descriptor_t *descriptor,
    monad_dynamic_binding_t **binding, monad_error_t *error);
MONAD_API monad_status_t monad_dynamic_find(monad_object_space_t *space,
                                            const char *name,
                                            monad_dynamic_binding_t **binding,
                                            monad_error_t *error);
MONAD_API monad_status_t
monad_dynamic_binding_get(const monad_dynamic_binding_t *binding,
                          monad_value_t **value, monad_error_t *error);
/* Scalar accessors for dynamic cells holding signed integers. Common-range
 * reads and writes do not allocate or create a boxed value. */
MONAD_API monad_status_t
monad_dynamic_binding_get_i64(const monad_dynamic_binding_t *binding,
                              int64_t *value, monad_error_t *error);
MONAD_API monad_status_t monad_dynamic_binding_set_i64(
    monad_dynamic_binding_t *binding, int64_t value, monad_error_t *error);
/* A checked acquisition of a common raw-i64 binding slot. Keep the reference
 * on the object-space owner thread and only while the object space is alive.
 * Each inline access checks the binding generation; ordinary writes preserve
 * the slot and its generation, while binding mutations invalidate references.
 * Do not edit fields. */
typedef struct monad_dynamic_i64_ref {
  int64_t *_value;
  uint64_t *_generation;
  uint64_t _observed_generation;
} monad_dynamic_i64_ref_t;
static inline int
monad_dynamic_i64_ref_read(const monad_dynamic_i64_ref_t *reference,
                           int64_t *value) {
  if (!reference || !value || !reference->_value || !reference->_generation ||
      *reference->_generation != reference->_observed_generation)
    return 0;
  *value = *reference->_value;
  return 1;
}
static inline int
monad_dynamic_i64_ref_write(monad_dynamic_i64_ref_t *reference, int64_t value) {
  if (!reference || !reference->_value || !reference->_generation ||
      *reference->_generation != reference->_observed_generation)
    return 0;
  *reference->_value = value;
  return 1;
}
MONAD_API monad_status_t monad_dynamic_binding_borrow_i64(
    monad_dynamic_binding_t *binding, monad_dynamic_i64_ref_t *reference,
    monad_error_t *error);
MONAD_API monad_status_t
monad_dynamic_binding_set(monad_dynamic_binding_t *binding,
                          monad_value_t *value, monad_error_t *error);
MONAD_API monad_status_t monad_dynamic_binding_get_function(
    const monad_dynamic_binding_t *binding, monad_value_t **procedure,
    monad_error_t *error);
MONAD_API monad_status_t monad_dynamic_binding_set_function(
    monad_dynamic_binding_t *binding, monad_value_t *procedure,
    monad_error_t *error);
MONAD_API int
monad_dynamic_binding_is_bound(const monad_dynamic_binding_t *binding);
MONAD_API int
monad_dynamic_binding_is_function_bound(const monad_dynamic_binding_t *binding);
MONAD_API monad_status_t monad_dynamic_call_named(monad_object_space_t *space,
                                                  const char *name, size_t argc,
                                                  monad_value_t *const *argv,
                                                  monad_value_t **result,
                                                  monad_error_t *error);
/* Hook dispatch linearizes at entry: the hook list generation pinned when
 * dispatch begins is dispatched completely, even if a hook replaces the
 * binding's value (or the function cell) during dispatch. A replacement
 * publishes a new generation that only later dispatches observe. Each
 * procedure must run to completion; a failing hook stops dispatch with its
 * status and earlier results are discarded. */
MONAD_API monad_status_t monad_dynamic_run_hook(monad_object_space_t *space,
                                                const char *name, size_t argc,
                                                monad_value_t *const *argv,
                                                monad_error_t *error);
MONAD_API const char *
monad_dynamic_binding_name(const monad_dynamic_binding_t *binding);
MONAD_API const char *
monad_dynamic_binding_docstring(const monad_dynamic_binding_t *binding);
MONAD_API uint64_t
monad_dynamic_binding_generation(const monad_dynamic_binding_t *binding);

MONAD_API void
monad_foreign_type_descriptor_init(monad_foreign_type_descriptor_t *descriptor);
MONAD_API monad_status_t monad_runtime_register_foreign_type(
    monad_thread_t *thread, const monad_foreign_type_descriptor_t *descriptor,
    monad_foreign_type_t **type, monad_error_t *error);
MONAD_API monad_status_t monad_foreign_type_release(monad_foreign_type_t *type,
                                                    monad_error_t *error);
MONAD_API monad_status_t monad_foreign_type_identity(
    const monad_foreign_type_t *type, monad_foreign_type_identity_t *identity,
    monad_error_t *error);
MONAD_API int
monad_foreign_type_identity_equal(monad_foreign_type_identity_t left,
                                  monad_foreign_type_identity_t right);
MONAD_API monad_status_t monad_foreign_object_create(
    monad_foreign_type_t *type, void *payload, monad_foreign_object_t **object,
    monad_error_t *error);
MONAD_API monad_status_t monad_foreign_object_retain(
    monad_foreign_object_t *object, monad_error_t *error);
/* Certified shared-DUP primitive for compiler-emitted code. The caller must
 * already hold a live shared object reference. */
MONAD_API void
monad_foreign_object_retain_shared(monad_foreign_object_t *object);
MONAD_API void monad_foreign_object_release(monad_foreign_object_t *object);
MONAD_API monad_status_t
monad_foreign_object_payload(const monad_foreign_object_t *object,
                             const monad_foreign_type_t *expected_type,
                             void **payload, monad_error_t *error);

MONAD_API monad_status_t monad_runtime_register_native(
    monad_thread_t *thread, const char *name,
    const monad_abi_signature_t *signature, monad_native_address_t address,
    const char *docstring, monad_native_registration_t **registration,
    monad_error_t *error);
MONAD_API monad_status_t monad_runtime_resolve_native(
    monad_thread_t *thread, const char *name,
    const monad_abi_signature_t *expected_signature,
    monad_native_import_t **native_import, monad_native_address_t *address,
    monad_error_t *error);
MONAD_API void
monad_native_import_release(monad_native_import_t *native_import);
MONAD_API monad_native_address_t
monad_native_import_address(const monad_native_import_t *native_import);
MONAD_API monad_status_t monad_native_registration_redefine(
    monad_native_registration_t *registration,
    const monad_abi_signature_t *signature, monad_native_address_t address,
    const char *docstring, monad_error_t *error);
MONAD_API monad_status_t monad_native_registration_info(
    const monad_native_registration_t *registration, monad_binding_info_t *info,
    monad_error_t *error);
MONAD_API monad_status_t monad_native_registration_release(
    monad_native_registration_t *registration, monad_error_t *error);

MONAD_API monad_status_t monad_runtime_define_i64(
    monad_thread_t *thread, const char *name, int64_t initial_value,
    const char *docstring, monad_variable_t **variable, monad_error_t *error);
MONAD_API monad_status_t monad_variable_get_i64(
    const monad_variable_t *variable, int64_t *value, monad_error_t *error);
MONAD_API monad_status_t monad_variable_set_i64(monad_variable_t *variable,
                                                int64_t value,
                                                monad_error_t *error);
MONAD_API monad_status_t monad_variable_compare_exchange_i64(
    monad_variable_t *variable, int64_t *expected, int64_t replacement,
    int *changed, monad_error_t *error);
MONAD_API monad_status_t monad_variable_release(monad_variable_t *variable,
                                                monad_error_t *error);

MONAD_API void monad_binding_filter_init(monad_binding_filter_t *filter);
MONAD_API monad_status_t monad_runtime_snapshot_bindings(
    monad_thread_t *thread, const monad_binding_filter_t *filter,
    monad_binding_snapshot_t **snapshot, monad_error_t *error);
/* Snapshot only C-host registrations, excluding generated source exports. */
MONAD_API monad_status_t monad_runtime_snapshot_host_bindings(
    monad_thread_t *thread, monad_binding_snapshot_t **snapshot,
    monad_error_t *error);
MONAD_API size_t
monad_binding_snapshot_count(const monad_binding_snapshot_t *snapshot);
MONAD_API const monad_binding_info_t *
monad_binding_snapshot_at(const monad_binding_snapshot_t *snapshot,
                          size_t index);
MONAD_API void
monad_binding_snapshot_release(monad_binding_snapshot_t *snapshot);

MONAD_API monad_status_t monad_module_bind(
    monad_thread_t *thread, const monad_module_descriptor_t *descriptor,
    uint64_t expected_artifact_fingerprint, monad_module_t **module,
    monad_error_t *error);
MONAD_API monad_status_t
monad_module_find_native(monad_module_t *module, const char *name,
                         const monad_abi_signature_t *expected_signature,
                         monad_function_t **function,
                         monad_native_address_t *address, monad_error_t *error);
/* Strong module lookup. Structural ABI equality authorizes the call shape;
 * exact QTT certificate equality additionally authorizes the compiled
 * resource/ownership proof attached to that export. A zero certificate is not
 * accepted by this entry point. */
MONAD_API monad_status_t monad_module_find_native_certified(
    monad_module_t *module, const char *name,
    const monad_abi_signature_t *expected_signature,
    uint64_t expected_qtt_fingerprint, monad_function_t **function,
    monad_native_address_t *address, monad_error_t *error);
MONAD_API void monad_function_release(monad_function_t *function);
MONAD_API monad_status_t monad_module_unload(monad_module_t *module,
                                             monad_error_t *error);

#ifdef __cplusplus
}
#endif

#endif
