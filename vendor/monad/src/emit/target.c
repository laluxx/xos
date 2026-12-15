/// target.c — target and ABI capability resolution
//// Implementation
/*
 * Native target selection: resolves the target triple, ABI, and
 * CPU features for the selected native backend and optimization tier.
 */
#include "native.h"

#include <stdlib.h>
#include <string.h>

static bool native_triple_is_windows(const char *triple) {
  return triple && (strstr(triple, "windows") || strstr(triple, "mingw") ||
                    strstr(triple, "msvc") || strstr(triple, "win32"));
}

static bool native_triple_is_macho(const char *triple) {
  return triple && (strstr(triple, "apple") || strstr(triple, "darwin") ||
                    strstr(triple, "macos"));
}

static const char *native_arm_float_abi_name(void) {
  const char *abi = getenv("MONAD_EMIT_ARM_FLOAT_ABI");
  if (abi && *abi) {
    if (strcmp(abi, "hard") == 0 || strcmp(abi, "softfp") == 0 ||
        strcmp(abi, "soft") == 0)
      return abi;
  }
  return "softfp";
}

static const char *native_abi_label(native_abi_t abi) {
  switch (abi) {
  case NATIVE_ABI_SYSV:
    return "sysv";
  case NATIVE_ABI_WIN64:
    return "win64";
  case NATIVE_ABI_AAPCS:
    return "aapcs";
  default:
    return "auto";
  }
}

static bool native_backend_target(native_backend_t backend,
                                     native_target_t *target,
                                     const char **name) {
  if (!target || !name)
    return false;
  switch (backend) {
  case NATIVE_BACKEND_X86_64:
    *target = NATIVE_TARGET_X86_64;
    *name = "x86_64";
    return true;
  case NATIVE_BACKEND_X86:
    *target = NATIVE_TARGET_X86;
    *name = "x86";
    return true;
  case NATIVE_BACKEND_AARCH64:
    *target = NATIVE_TARGET_AARCH64;
    *name = "aarch64";
    return true;
  case NATIVE_BACKEND_AMDGPU:
    *target = NATIVE_TARGET_AMDGPU;
    *name = "amdgpu";
    return true;
  case NATIVE_BACKEND_ARM:
    *target = NATIVE_TARGET_ARM;
    *name = "arm";
    return true;
  case NATIVE_BACKEND_AVR:
    *target = NATIVE_TARGET_AVR;
    *name = "avr";
    return true;
  case NATIVE_BACKEND_BPF:
    *target = NATIVE_TARGET_BPF;
    *name = "bpf";
    return true;
  case NATIVE_BACKEND_MIPS:
    *target = NATIVE_TARGET_MIPS;
    *name = "mips";
    return true;
  case NATIVE_BACKEND_POWERPC:
    *target = NATIVE_TARGET_POWERPC;
    *name = "powerpc";
    return true;
  case NATIVE_BACKEND_RISCV:
    *target = NATIVE_TARGET_RISCV;
    *name = "riscv";
    return true;
  case NATIVE_BACKEND_WASM:
    *target = NATIVE_TARGET_WASM;
    *name = "wasm";
    return true;
  default:
    *target = NATIVE_TARGET_UNKNOWN;
    *name = "unknown";
    return false;
  }
}

bool native_target_info_init(native_target_info_t *info,
                                const native_target_request_t *req) {
  if (!info || !req)
    return false;
  memset(info, 0, sizeof(*info));
  info->outline_machine_functions = req->opt_size;
  const char *triple = req->host_triple;
  native_backend_t backend = req->native_backend;
  if (backend == NATIVE_BACKEND_LLVM)
    return false;
  const char *target_name = "unknown";
  if (!native_backend_target(backend, &info->target, &target_name)) {
    info->target = NATIVE_TARGET_UNKNOWN;
    target_name = "unknown";
  }
  info->target_name = target_name;

  info->abi = req->native_abi;
  if (info->abi == NATIVE_ABI_AUTO) {
    if (info->target == NATIVE_TARGET_ARM ||
        info->target == NATIVE_TARGET_AARCH64)
      info->abi = NATIVE_ABI_AAPCS;
    else
      info->abi = native_triple_is_windows(triple) ? NATIVE_ABI_WIN64
                                                      : NATIVE_ABI_SYSV;
  } else if (info->abi == NATIVE_ABI_AAPCS &&
             info->target != NATIVE_TARGET_ARM &&
             info->target != NATIVE_TARGET_AARCH64) {
    info->abi = native_triple_is_windows(triple) ? NATIVE_ABI_WIN64
                                                    : NATIVE_ABI_SYSV;
  }
  info->abi_name = native_abi_label(info->abi);
  info->object_format = native_triple_is_macho(triple) ? "macho"
                        : native_triple_is_windows(triple) ? "coff"
                                                              : "elf";
  info->symbol_prefix = strcmp(info->object_format, "macho") == 0 ? "_" : "";
  info->stack_align = 16;
  info->pointer_bits = 64;
  info->float_abi_name = "";
  if (info->target == NATIVE_TARGET_X86_64 && info->abi == NATIVE_ABI_WIN64) {
    static const char *win64_regs[] = {"%rcx", "%rdx", "%r8", "%r9"};
    static const char *win64_fp_regs[] = {"%xmm0", "%xmm1", "%xmm2", "%xmm3"};
    for (size_t i = 0; i < 4; i++)
      info->gp_arg_regs[i] = win64_regs[i];
    for (size_t i = 0; i < 4; i++)
      info->fp_arg_regs[i] = win64_fp_regs[i];
    info->gp_arg_reg_count = 4;
    info->fp_arg_reg_count = 4;
    info->shadow_space_bytes = 32;
    info->red_zone = false;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_ASM_OBJECT | NATIVE_CAP_IR_VM |
                 NATIVE_CAP_LIVE_JIT | NATIVE_CAP_MACH_BYTE |
                 NATIVE_CAP_MACH_TRAP;
    if (strcmp(info->object_format, "elf") == 0)
      info->caps |= NATIVE_CAP_ELF_OBJECT;
    else if (strcmp(info->object_format, "coff") == 0)
      info->caps |= NATIVE_CAP_COFF_OBJECT;
    else if (strcmp(info->object_format, "macho") == 0)
      info->caps |= NATIVE_CAP_MACHO_OBJECT;
  } else if (info->target == NATIVE_TARGET_X86_64) {
    static const char *sysv_regs[] = {"%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"};
    static const char *sysv_fp_regs[] = {"%xmm0", "%xmm1", "%xmm2", "%xmm3",
                                         "%xmm4", "%xmm5", "%xmm6", "%xmm7"};
    for (size_t i = 0; i < 6; i++)
      info->gp_arg_regs[i] = sysv_regs[i];
    for (size_t i = 0; i < 8; i++)
      info->fp_arg_regs[i] = sysv_fp_regs[i];
    info->gp_arg_reg_count = 6;
    info->fp_arg_reg_count = 8;
    info->shadow_space_bytes = 0;
    info->red_zone = true;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_ASM_OBJECT | NATIVE_CAP_IR_VM |
                 NATIVE_CAP_LIVE_JIT | NATIVE_CAP_MACH_BYTE |
                 NATIVE_CAP_MACH_TRAP;
    if (strcmp(info->object_format, "elf") == 0)
      info->caps |= NATIVE_CAP_ELF_OBJECT;
    else if (strcmp(info->object_format, "coff") == 0)
      info->caps |= NATIVE_CAP_COFF_OBJECT;
    else if (strcmp(info->object_format, "macho") == 0)
      info->caps |= NATIVE_CAP_MACHO_OBJECT;
  } else if (info->target == NATIVE_TARGET_AARCH64) {
    static const char *aarch64_regs[] = {"x0", "x1", "x2", "x3", "x4", "x5",
                                         "x6", "x7"};
    static const char *aarch64_fp_regs[] = {"v0", "v1", "v2", "v3", "v4", "v5",
                                            "v6", "v7"};
    for (size_t i = 0; i < 8; i++)
      info->gp_arg_regs[i] = aarch64_regs[i];
    for (size_t i = 0; i < 8; i++)
      info->fp_arg_regs[i] = aarch64_fp_regs[i];
    info->gp_arg_reg_count = 8;
    info->fp_arg_reg_count = 8;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 64;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM |
                 NATIVE_CAP_LIVE_JIT | NATIVE_CAP_MACH_TRAP;
    if (strcmp(info->object_format, "elf") == 0)
      info->caps |= NATIVE_CAP_ASM_OBJECT | NATIVE_CAP_ELF_OBJECT;
  } else if (info->target == NATIVE_TARGET_X86) {
    info->gp_arg_reg_count = 0;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 32;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM |
                 NATIVE_CAP_ASM_OBJECT;
    if (strcmp(info->object_format, "elf") == 0)
      info->caps |= NATIVE_CAP_ELF_OBJECT;
  } else if (info->target == NATIVE_TARGET_ARM) {
    static const char *aapcs_regs[] = {"r0", "r1", "r2", "r3"};
    info->abi = NATIVE_ABI_AAPCS;
    info->abi_name = native_abi_label(info->abi);
    for (size_t i = 0; i < 4; i++)
      info->gp_arg_regs[i] = aapcs_regs[i];
    info->gp_arg_reg_count = 4;
    info->shadow_space_bytes = 0;
    info->stack_align = 8;
    info->red_zone = false;
    info->pointer_bits = 32;
    info->float_abi_name = native_arm_float_abi_name();
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  } else if (info->target == NATIVE_TARGET_BPF) {
    static const char *bpf_regs[] = {"r1", "r2", "r3", "r4", "r5"};
    for (size_t i = 0; i < 5; i++)
      info->gp_arg_regs[i] = bpf_regs[i];
    info->gp_arg_reg_count = 5;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 64;
    info->stack_align = 8;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  } else if (info->target == NATIVE_TARGET_MIPS) {
    static const char *mips_regs[] = {"$a0", "$a1", "$a2", "$a3", "$a4",
                                      "$a5", "$a6", "$a7"};
    for (size_t i = 0; i < 8; i++)
      info->gp_arg_regs[i] = mips_regs[i];
    info->gp_arg_reg_count = 8;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 64;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  } else if (info->target == NATIVE_TARGET_POWERPC) {
    static const char *ppc_regs[] = {"r3", "r4", "r5", "r6", "r7", "r8",
                                     "r9", "r10"};
    for (size_t i = 0; i < 8; i++)
      info->gp_arg_regs[i] = ppc_regs[i];
    info->gp_arg_reg_count = 8;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 64;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  } else if (info->target == NATIVE_TARGET_AVR) {
    static const char *avr_regs[] = {"r24:r31", "r16:r23"};
    for (size_t i = 0; i < 2; i++)
      info->gp_arg_regs[i] = avr_regs[i];
    info->gp_arg_reg_count = 2;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 16;
    info->stack_align = 1;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  } else if (info->target == NATIVE_TARGET_WASM) {
    static const char *wasm_regs[] = {"$a0", "$a1", "$a2", "$a3"};
    for (size_t i = 0; i < 4; i++)
      info->gp_arg_regs[i] = wasm_regs[i];
    info->gp_arg_reg_count = 4;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 32;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  } else if (info->target == NATIVE_TARGET_RISCV) {
    static const char *riscv_regs[] = {"a0", "a1", "a2", "a3", "a4", "a5",
                                       "a6", "a7"};
    for (size_t i = 0; i < 8; i++)
      info->gp_arg_regs[i] = riscv_regs[i];
    info->gp_arg_reg_count = 8;
    info->shadow_space_bytes = 0;
    info->red_zone = false;
    info->pointer_bits = 64;
    info->caps = NATIVE_CAP_IR_ASM | NATIVE_CAP_IR_VM;
  }
  return info->target != NATIVE_TARGET_UNKNOWN;
}
