/// native.h — target, ABI, tier, and native emission contract
//// Public contract
/*
 * Target model for the emit layer: target/ABI enumerations, per-target
 * capability bits, and the native_target_info_t ABI table (argument
 * register sequences, shadow space, red zone, stack alignment).
 *
 * frontend-free target model. The backend-facing entry points remain in
 * each emitter translation unit.
 */
#ifndef MONADC_EMIT_NATIVE_H
#define MONADC_EMIT_NATIVE_H

#include "ir.h"
#include "machine.h"

#include <stdbool.h>
#include <stddef.h>



typedef enum {
  NATIVE_BACKEND_LLVM = 0,
  NATIVE_BACKEND_X86_64 = 1,
  NATIVE_BACKEND_X86 = 2,
  NATIVE_BACKEND_AARCH64 = 3,
  NATIVE_BACKEND_AMDGPU = 4,
  NATIVE_BACKEND_ARM = 5,
  NATIVE_BACKEND_AVR = 6,
  NATIVE_BACKEND_BPF = 7,
  NATIVE_BACKEND_MIPS = 8,
  NATIVE_BACKEND_POWERPC = 9,
  NATIVE_BACKEND_RISCV = 10,
  NATIVE_BACKEND_WASM = 11,
} native_backend_t;

typedef enum {
  NATIVE_ABI_AUTO = 0,
  NATIVE_ABI_SYSV = 1,
  NATIVE_ABI_WIN64 = 2,
  NATIVE_ABI_AAPCS = 3,
} native_abi_t;

/* Optimization profile kinds (generalized from the upstream options
 * layer; selects compile budgets and tier defaults). */
typedef enum {
  NATIVE_PROFILE_DEFAULT = 0,
  NATIVE_PROFILE_SPEED,
  NATIVE_PROFILE_PEAK,
  NATIVE_PROFILE_BALANCED,
  NATIVE_PROFILE_COMPILE,
  NATIVE_PROFILE_NONE,
  NATIVE_PROFILE_SIZE,
  NATIVE_PROFILE_CUSTOM,
} native_profile_kind_t;

/* Frontend-free request describing what the caller wants from the target
 * table. Replaces a process-global options struct. */
typedef struct native_target_request_t {
  const char *host_triple;
  native_backend_t native_backend;
  native_abi_t native_abi;
  bool opt_size;
  /* Optional explicit tier request ("baseline" | "stencil" | "fast" | "opt");
   * NULL or empty means "auto". */
  const char *native_tier_raw;
  /* Optional optimization profile name (see native_profile_kind_from_name);
   * NULL means the default profile. */
  const char *opt_profile;
  /* Optional explicit overrides of the profile-derived plan values; a
   * negative int (or false) means "use the profile default". */
  int native_tier_budget;
  int native_hot_threshold;
  int native_cold_threshold;
  int native_cache_score;
  bool native_prefer_vm;
  bool native_prefer_asm;
} native_target_request_t;


typedef enum {
  NATIVE_TARGET_UNKNOWN = 0,
  NATIVE_TARGET_X86_64,
  NATIVE_TARGET_X86,
  NATIVE_TARGET_AARCH64,
  NATIVE_TARGET_AMDGPU,
  NATIVE_TARGET_ARM,
  NATIVE_TARGET_AVR,
  NATIVE_TARGET_BPF,
  NATIVE_TARGET_MIPS,
  NATIVE_TARGET_POWERPC,
  NATIVE_TARGET_RISCV,
  NATIVE_TARGET_WASM,
} native_target_t;

typedef enum {
  NATIVE_CAP_IR_ASM = 1u << 0,
  /* Bit 1 is intentionally unassigned; it was an obsolete frontend fallback. */
  NATIVE_CAP_ASM_OBJECT = 1u << 2,
  NATIVE_CAP_IR_VM = 1u << 3,
  NATIVE_CAP_ELF_OBJECT = 1u << 4,
  NATIVE_CAP_COFF_OBJECT = 1u << 5,
  NATIVE_CAP_MACHO_OBJECT = 1u << 6,
  /* The target has a emit-layer-owned in-memory executable encoder for the host
   * architecture.  Text assembly or an object writer alone must not imply
   * that `--native-only` can execute it live. */
  NATIVE_CAP_LIVE_JIT = 1u << 7,
  /* The target can lower IR_BOUNDS_CHECK to a native trap instruction. */
  NATIVE_CAP_MACH_TRAP = 1u << 8,
  /* The target can lower pointer byte loads/stores through machine form. */
  NATIVE_CAP_MACH_BYTE = 1u << 9
} native_target_cap_t;


typedef struct native_target_info_t {
  native_target_t target;
  native_abi_t abi;
  const char *target_name;
  const char *abi_name;
  const char *object_format;
  const char *symbol_prefix;
  const char *float_abi_name;
  size_t pointer_bits;
  const char *gp_arg_regs[8];
  size_t gp_arg_reg_count;
  /* Floating-point argument registers are target/ABI-owned.  Keep them
   * separate from GP argument registers because SysV assigns each class an
   * independent sequence, while other ABIs may impose different rules. */
  const char *fp_arg_regs[8];
  size_t fp_arg_reg_count;
  size_t shadow_space_bytes;
  size_t stack_align;
  unsigned caps;
  bool red_zone;
  /* Size tier: outline byte-identical machine functions through local thunks. */
  bool outline_machine_functions;
} native_target_info_t;

typedef struct native_tier_plan_t {
  size_t compile_budget;
  size_t hot_threshold;
  size_t cold_threshold;
  unsigned cache_score;
  bool prefer_ir_vm;
  const char *backend_name;
  const char *requested_tier;
  const char *resolved_tier;
} native_tier_plan_t;

typedef struct native_handoff_summary_t {
  size_t entry_points;
  size_t return_points;
  size_t call_points;
  size_t branch_points;
  size_t label_points;
  size_t deopt_safe_points;
} native_handoff_summary_t;

typedef struct native_jit_image_t {
  void *memory;
  size_t size;
  void *entry;
  /* Writable data pool (.Lemitarr literal lists); kept RW while code is RX. */
  void *data_memory;
  size_t data_size;
} native_jit_image_t;



/* Target table init (defined in target.c). */
bool native_target_info_init(native_target_info_t *info,
                             const native_target_request_t *req);

native_profile_kind_t native_profile_kind_from_name(const char *profile_name);

#endif
