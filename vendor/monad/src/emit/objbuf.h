/// objbuf.h — object byte buffer and relocation utilities
//// Public contract
#ifndef NATIVE_OBJECT_INTERNAL_H
#define NATIVE_OBJECT_INTERNAL_H

#include "emit_internal.h"

#include <stdint.h>

typedef struct {
  unsigned char *data;
  size_t len;
  size_t cap;
} obj_buf_t;

#define OBJ_RELOC_PC32 1
#define OBJ_RELOC_PLT32 2
#define OBJ_RELOC_AARCH64_CALL26 3
#define OBJ_RELOC_AARCH64_ADR_PREL_PG_HI21 4
#define OBJ_RELOC_AARCH64_ADD_ABS_LO12_NC 5

/* A single straight-line function can legitimately contain hundreds
 * of calls. Keep the program-level relocation transport larger than the
 * function-count limit so x86-64 JIT/object emission does not reject such a
 * program before the encoder or linker sees it. */
#define X64_OBJ_MAX_RELOCS NATIVE_MAX_RELOCS
#define NATIVE_MAX_DEFS NATIVE_MAX_SYMBOLS

typedef struct {
  size_t segments;
  size_t colored;
  size_t spilled;
  size_t reloads;
  size_t peak_live;
  /* Subset whose machine block maps to a profile-hot IR loop region. */
  size_t hot_loop_segments;
  size_t hot_loop_spilled;
  size_t hot_loop_reloads;
  size_t hot_loop_peak_live;
} native_regalloc_metrics_t;

bool native_x64_regalloc_metrics(const mach_func_t *mach,
                                    native_regalloc_metrics_t *gpr,
                                    native_regalloc_metrics_t *fpr,
                                    native_regalloc_metrics_t *vector);
bool native_a64_regalloc_metrics(const mach_func_t *mach,
                                    native_regalloc_metrics_t *gpr,
                                    native_regalloc_metrics_t *fpr,
                                    native_regalloc_metrics_t *vector);
bool mach_regalloc_build_class(const mach_func_t *mach,
                                  mach_reg_class_t reg_class,
                                  size_t color_count,
                                  mach_regalloc_t *out);

typedef struct { int64_t label; size_t off; } x64_obj_label_t;
typedef struct { int64_t label; size_t disp_off; } x64_obj_patch_t;
typedef struct { char symbol[256]; size_t disp_off; int type; } x64_obj_reloc_t;
typedef struct {
  char name[256];
  size_t off;
  size_t size;
  bool is_data;
} x64_obj_symbol_def_t;

typedef struct {
  size_t def_index;
  size_t offset;
  const char *file;
  uint32_t line;
  uint32_t column;
} native_debug_line_t;

/* Append one source-map record, growing the caller-owned vector safely. */
bool native_debug_line_append(native_debug_line_t **lines,
                                 size_t *count, size_t *cap,
                                 native_debug_line_t line);

bool native_build_debug_line(
    const native_debug_line_t *lines, size_t line_count, size_t text_len,
    obj_buf_t *out, size_t *base_reloc_offset, size_t *base_def_index,
    char *err, size_t err_len);
bool native_globaltab_append_defs(obj_buf_t *code,
                                     x64_obj_symbol_def_t *defs,
                                     size_t *def_count, char *err,
                                     size_t err_len);
typedef struct { const ir_inst_t **defs; int count; } x64_obj_valmap_t;

/* Append interned pure-native C strings into the code blob as local defs. */
bool native_strtab_append_defs(obj_buf_t *code, x64_obj_symbol_def_t *defs,
                                  size_t *def_count, char *err, size_t err_len);

/* True when `name` names a pooled .data definition owned by the const/global
 * pools. Relocation naming must not route these through the function-name
 * formatter: they are already local definitions in the object. */
bool native_consttab_has(const char *name);
bool native_globaltab_has(const char *name);

/* Pool lookups shared with the IR interpreter and the optimization passes:
 * they answer "what bytes stand behind this interned symbol" without needing
 * the owning pool's representation. */
const char *native_strtab_get(const char *name, size_t *len_out);
void *native_arraytab_data(const char *name);

/* Append foldable top-level def constants into the code blob as 8-byte
 * .data definitions (conway's HALF_W, CELL_ALIVE, ...). */
bool native_consttab_append_defs(obj_buf_t *code,
                                    x64_obj_symbol_def_t *defs,
                                    size_t *def_count, char *err,
                                    size_t err_len);

/* Append interned constant arrays (list literals) into the code blob as
 * count * 8 bytes of .data definitions. */
bool native_arraytab_append_defs(obj_buf_t *code,
                                    x64_obj_symbol_def_t *defs,
                                    size_t *def_count, char *err,
                                    size_t err_len);

typedef struct {
  obj_buf_t code;
  const native_target_info_t *target;
  const ir_func_t *ir;
  x64_obj_valmap_t valmap;
  int value_slots, spill_slots, callee_save_slots, local_slots, frame_bytes;
  bool *value_f64, *value_f32, *local_f64, *local_f32;
  bool *value_immediate;
  int8_t *value_reg, *value_xmm;
  int *value_spill;
  int callee_save_slot[16];
  int callee_save_xmm[16];
  x64_obj_label_t *labels; size_t label_count; size_t label_cap;
  x64_obj_patch_t *patches; size_t patch_count; size_t patch_cap;
  x64_obj_reloc_t *relocs; size_t reloc_count; size_t reloc_cap;
  size_t *inst_offsets;
  char *err; size_t err_len;
} x64_obj_ctx_t;

typedef struct { int64_t label; size_t off; } i386_obj_label_t;
typedef struct { int64_t label; size_t disp_off; } i386_obj_patch_t;
typedef struct { char symbol[256]; size_t disp_off; } i386_obj_reloc_t;
typedef struct { char name[256]; size_t off; size_t size; } i386_obj_symbol_def_t;

typedef struct {
  obj_buf_t code;
  const native_target_info_t *target;
  int value_slots, local_slots, frame_bytes, local_base, max_local_slot;
  bool *value_f64, *value_f32, *local_f64, *local_f32;
  i386_obj_label_t labels[1024]; size_t label_count;
  i386_obj_patch_t patches[1024]; size_t patch_count;
  size_t epilogue_patches[1024]; size_t epilogue_patch_count;
  i386_obj_reloc_t *relocs; size_t reloc_count; size_t reloc_cap;
  char *err; size_t err_len;
} i386_obj_ctx_t;

void obj_free(obj_buf_t *b);
bool obj_emit(obj_buf_t *b, const void *data, size_t len);

/* Format a relocation symbol name for `prefix`: pooled data symbols pass
 * through verbatim, callables gain the canonical generated-function prefix. */

/* Top-level entry: emit a set of IR functions (rt_main first) into an
 * ELF64 x86-64 relocatable object at `path`. (object_format.c) */
bool native_emit_elf64_object_from_ir_set(
    const ir_func_t *rt_main, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *path,
    const char *entry_symbol, bool tag_return, char *err, size_t err_len);

/* Multi-function PE/COFF and Mach-O counterparts of ELF bundle emission. */
bool native_emit_coff_x64_object_from_ir_set(
    const ir_func_t *entry, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *path,
    const char *entry_symbol, bool tag_return, char *err, size_t err_len);
bool native_emit_macho_x64_object_from_ir_set(
    const ir_func_t *entry, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *path,
    const char *entry_symbol, bool tag_return, char *err, size_t err_len);

bool obj_reloc_symbol(char *out, size_t out_len, const char *prefix,
                      const char *symbol);

/* Value-ID -> defining-instruction map. Owned by the x86-64 encoder
 * (x64_object.c) because only it builds one per function emission. */
void x64_obj_valmap_init(x64_obj_valmap_t *m, const ir_func_t *ir);
void x64_obj_valmap_free(x64_obj_valmap_t *m);
const ir_inst_t *x64_obj_valmap_def(x64_obj_valmap_t *m, int v);
bool obj_pad_to(obj_buf_t *b, size_t align);
bool obj_zero(obj_buf_t *b, size_t len);
bool obj_u8(obj_buf_t *b, unsigned v);
bool obj_u16(obj_buf_t *b, uint16_t v);
bool obj_u32(obj_buf_t *b, uint32_t v);
bool obj_u64(obj_buf_t *b, uint64_t v);
void obj_patch_u16(obj_buf_t *b, size_t off, uint16_t v);
void obj_patch_u32(obj_buf_t *b, size_t off, uint32_t v);
void obj_patch_u64(obj_buf_t *b, size_t off, uint64_t v);
bool elf32_write_sym(obj_buf_t *b, uint32_t name, uint32_t value,
                        uint32_t size, unsigned char info, uint16_t shndx);
bool elf32_write_sh(obj_buf_t *b, uint32_t name, uint32_t type,
                       uint32_t flags, uint32_t off, uint32_t size,
                       uint32_t link, uint32_t info, uint32_t addralign,
                       uint32_t entsize);

void x64_obj_ctx_free(x64_obj_ctx_t *c);
bool x64_obj_emit_code(x64_obj_ctx_t *c, const ir_func_t *ir,
                          bool tag_return);
int x64_obj_symbol_index(char symbols[][256], size_t count,
                            const char *name);
int x64_obj_def_index(const x64_obj_symbol_def_t *defs, size_t count,
                         const char *name);
bool x64_mach_is_f64_operand(const mach_func_t *mach,
                                const mach_operand_t *op);
bool x64_obj_collect_external_reloc_symbols(
    const x64_obj_reloc_t *relocs, size_t reloc_count,
    const x64_obj_symbol_def_t *defs, size_t def_count,
    char symbols[][256], size_t *symbol_count, char *err, size_t err_len);
bool x64_obj_collect_reloc_symbols(const x64_obj_reloc_t *relocs,
                                      size_t reloc_count,
                                      char symbols[][256],
                                      size_t *symbol_count, char *err,
                                      size_t err_len);
bool x64_obj_append_function(
    obj_buf_t *code, x64_obj_symbol_def_t *defs, size_t *def_count,
    x64_obj_reloc_t *relocs, size_t *reloc_count,
    const ir_func_t *ir, const native_target_info_t *target,
    const char *symbol, bool tag_return, char *err, size_t err_len);
bool x64_obj_append_function_debug(
    obj_buf_t *code, x64_obj_symbol_def_t *defs, size_t *def_count,
    x64_obj_reloc_t *relocs, size_t *reloc_count,
    const ir_func_t *ir, const native_target_info_t *target,
    const char *symbol, bool tag_return, const ir_func_t *source,
    native_debug_line_t **debug_lines, size_t *debug_line_count,
    size_t *debug_line_cap, char *err, size_t err_len);
bool x64_obj_build_bundle(
    const ir_func_t *rt_main, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *entry_symbol,
    bool tag_return, obj_buf_t *code, x64_obj_symbol_def_t *defs,
    size_t *def_count, x64_obj_reloc_t *relocs, size_t *reloc_count,
    char *err, size_t err_len);

/* Independence path: encode finalized machine form to bytes (no IR encoder). */
#include "machine.h"
bool native_x64_build_mixed_bundle(
    const ir_func_t *rt_main, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *entry_symbol,
    bool tag_return, obj_buf_t *code, x64_obj_symbol_def_t *defs,
    size_t *def_count, x64_obj_reloc_t *relocs, size_t *reloc_count,
    char *err, size_t err_len);
bool x64_mach_build_bundle(
    const mach_func_t *rt_main_mir, const mach_func_t *func_mirs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *entry_symbol,
    bool tag_return, obj_buf_t *code, x64_obj_symbol_def_t *defs,
    size_t *def_count, x64_obj_reloc_t *relocs, size_t *reloc_count,
    char *err, size_t err_len);
bool x64_mach_append_function(
    obj_buf_t *code, x64_obj_symbol_def_t *defs, size_t *def_count,
    x64_obj_reloc_t *relocs, size_t *reloc_count,
    const mach_func_t *mach, const native_target_info_t *target,
    const char *symbol, bool tag_return, char *err, size_t err_len);
bool x64_mach_append_function_debug(
    obj_buf_t *code, x64_obj_symbol_def_t *defs, size_t *def_count,
    x64_obj_reloc_t *relocs, size_t *reloc_count,
    const mach_func_t *mach, const native_target_info_t *target,
    const char *symbol, bool tag_return, const ir_func_t *source,
    native_debug_line_t **debug_lines, size_t *debug_line_count,
    size_t *debug_line_cap, char *err, size_t err_len);
bool x64_try_stencil_bundle(const ir_func_t *rt_main,
                               const native_target_info_t *target,
                               obj_buf_t *code, x64_obj_symbol_def_t *defs,
                               size_t *def_count, x64_obj_reloc_t *relocs,
                               size_t *reloc_count, char *err, size_t err_len);
/* Same as above but folds pure direct calls into helper IR bodies (call
 * stencil): when every CALL target is a pure foldable helper, emit const/local
 * shell without emitting the call. */
bool x64_try_stencil_bundle_calls(
    const ir_func_t *rt_main, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, obj_buf_t *code,
    x64_obj_symbol_def_t *defs, size_t *def_count, x64_obj_reloc_t *relocs,
    size_t *reloc_count, char *err, size_t err_len);
bool a64_mach_build_bundle(
    const mach_func_t *rt_main_mir, const mach_func_t *func_mirs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *entry_symbol,
    bool tag_return, obj_buf_t *code, x64_obj_symbol_def_t *defs,
    size_t *def_count, x64_obj_reloc_t *relocs, size_t *reloc_count,
    char *err, size_t err_len);
bool a64_obj_build_bundle(
    const ir_func_t *rt_main, const ir_func_t *funcs,
    const char *const *func_names, size_t func_count,
    const native_target_info_t *target, const char *entry_symbol,
    bool tag_return, obj_buf_t *code, x64_obj_symbol_def_t *defs,
    size_t *def_count, x64_obj_reloc_t *relocs, size_t *reloc_count,
    char *err, size_t err_len);

void i386_obj_ctx_free(i386_obj_ctx_t *c);
bool i386_obj_emit_code(i386_obj_ctx_t *c, const ir_func_t *ir,
                           bool tag_return);
int i386_obj_symbol_index(char symbols[][256], size_t count,
                             const char *name);
int i386_obj_def_index(const i386_obj_symbol_def_t *defs, size_t count,
                          const char *name);
bool i386_obj_collect_external_reloc_symbols(
    const i386_obj_reloc_t *relocs, size_t reloc_count,
    const i386_obj_symbol_def_t *defs, size_t def_count,
    char symbols[][256], size_t *symbol_count,
    char *err, size_t err_len);

#endif
