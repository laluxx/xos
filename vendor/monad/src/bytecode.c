#include "bytecode.h"
#include "compiler_diagnostic.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

// We should probably take advantage that the language is a lisp somehow.

#if defined(__x86_64__) && defined(__unix__)
#include <sys/mman.h>
#include <unistd.h>
#define BC_HAS_X64_JIT 1
#else
#define BC_HAS_X64_JIT 0
#endif

#define BC_CLR_RESET "\033[0m"
#define BC_CLR_DIM "\033[2m"
#define BC_CLR_GRAY "\033[90m"
#define BC_CLR_RED "\033[31m"
#define BC_CLR_GREEN "\033[32m"
#define BC_CLR_YELLOW "\033[33m"
#define BC_CLR_BLUE "\033[34m"
#define BC_CLR_MAGENTA "\033[35m"
#define BC_CLR_CYAN "\033[36m"
#define BC_CLR_BOLD_CYAN "\033[1;36m"

typedef enum {
  FRAME_BLOCK,
  FRAME_IF,
  FRAME_ELSE,
  FRAME_LOOP,
} FrameKind;

typedef struct {
  FrameKind kind;
  size_t start;
  uint16_t loop_counter;
} VerifyFrame;

typedef struct {
  size_t start;
  size_t end;
  uint16_t counter_register;
} LoopFrame;

typedef struct {
  const BcProgram *program;
  const BcFunction *function;
  size_t ip;
  size_t end;
  size_t register_base;
  size_t register_count;
  size_t return_destination;
  size_t loop_base;
  BcType return_type;
  size_t *control_targets;
  bool has_return_destination;
} BcCallFrame;

typedef struct {
  const BcProgram *program;
  size_t *targets;
  size_t target_capacity;
  bool is_root;
} BcProgramTargets;

typedef struct BcOwnedClosure {
  BcClosure closure;
  struct BcOwnedClosure *next;
} BcOwnedClosure;

static void bc_errorf(BcError *error, const BcProgram *program, size_t instr,
                      uint8_t opcode, const char *fmt, ...);

static bool instruction_writes_a(BcOp op) {
  switch (op) {
  case BC_OP_CONST:
  case BC_OP_NIL:
  case BC_OP_BOOL:
  case BC_OP_MOV:
  case BC_OP_ADD:
  case BC_OP_SUB:
  case BC_OP_MUL:
  case BC_OP_DIV:
  case BC_OP_MOD:
  case BC_OP_NEG:
  case BC_OP_EQ:
  case BC_OP_LT:
  case BC_OP_LE:
  case BC_OP_GT:
  case BC_OP_GE:
  case BC_OP_NOT:
  case BC_OP_CALL_NATIVE:
  case BC_OP_MAKE_CLOSURE:
  case BC_OP_CALL:
  case BC_OP_LOOP:
    return true;
  default:
    return false;
  }
}

static bool instruction_uses_a(BcOp op) {
  switch (op) {
  case BC_OP_IF:
  case BC_OP_LOOP:
  case BC_OP_RETURN:
  case BC_OP_TAILCALL:
    return true;
  default:
    return false;
  }
}

static bool instruction_uses_b(BcOp op) {
  switch (op) {
  case BC_OP_MOV:
  case BC_OP_ADD:
  case BC_OP_SUB:
  case BC_OP_MUL:
  case BC_OP_DIV:
  case BC_OP_MOD:
  case BC_OP_NEG:
  case BC_OP_EQ:
  case BC_OP_LT:
  case BC_OP_LE:
  case BC_OP_GT:
  case BC_OP_GE:
  case BC_OP_NOT:
  case BC_OP_MAKE_CLOSURE:
  case BC_OP_CALL:
  case BC_OP_TAILCALL:
    return true;
  default:
    return false;
  }
}

static bool instruction_uses_c(BcOp op) {
  switch (op) {
  case BC_OP_ADD:
  case BC_OP_SUB:
  case BC_OP_MUL:
  case BC_OP_DIV:
  case BC_OP_MOD:
  case BC_OP_EQ:
  case BC_OP_LT:
  case BC_OP_LE:
  case BC_OP_GT:
  case BC_OP_GE:
    return true;
  default:
    return false;
  }
}

static bool verify_register_operands(const BcProgram *program, BcInstr in,
                                     size_t ip, size_t register_count,
                                     BcError *error) {
  BcOp op = (BcOp)in.op;
  uint16_t regs[] = {in.a, in.b, in.c};
  bool used[] = {instruction_writes_a(op) || instruction_uses_a(op),
                 instruction_uses_b(op) || op == BC_OP_CALL_NATIVE ||
                     op == BC_OP_MAKE_CLOSURE || op == BC_OP_CALL,
                 instruction_uses_c(op)};
  for (size_t i = 0; i < sizeof(regs) / sizeof(regs[0]); i++) {
    if (used[i] && regs[i] >= register_count) {
      bc_errorf(error, program, ip, in.op, "register r%u out of range",
                regs[i]);
      return false;
    }
  }
  if (op == BC_OP_CALL_NATIVE && (size_t)in.c > register_count - (size_t)in.b) {
    bc_errorf(error, program, ip, in.op,
              "native argument registers out of range");
    return false;
  }
  if (op == BC_OP_MAKE_CLOSURE &&
      (size_t)in.c > register_count - (size_t)in.b) {
    bc_errorf(error, program, ip, in.op,
              "closure capture registers out of range");
    return false;
  }
  if (op == BC_OP_CALL && (size_t)in.imm > register_count - (size_t)in.c) {
    bc_errorf(error, program, ip, in.op,
              "call argument registers out of range");
    return false;
  }
  if (op == BC_OP_TAILCALL && (size_t)in.c > register_count - (size_t)in.b) {
    bc_errorf(error, program, ip, in.op,
              "tail-call argument registers out of range");
    return false;
  }
  return true;
}

static bool is_active_loop_counter(const VerifyFrame *frames, size_t depth,
                                   uint16_t reg) {
  for (size_t i = 0; i < depth; i++)
    if (frames[i].kind == FRAME_LOOP && frames[i].loop_counter == reg)
      return true;
  return false;
}

typedef struct {
  uint8_t *data;
  size_t count;
  size_t capacity;
} CodeBuf;

typedef struct {
  bool known;
  BcValue value;
} ConstFact;

static char *bc_strdup(const char *s) {
  if (!s)
    return NULL;
  size_t n = strlen(s) + 1;
  char *p = malloc(n);
  if (!p) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0,
                        0, 0, 0, "out of memory copying bytecode string");
    abort();
  }
  memcpy(p, s, n);
  return p;
}

static void bc_die_oom(size_t bytes) {
  char message[96];
  snprintf(message, sizeof(message),
           "out of memory requesting %zu bytecode bytes", bytes);
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0,
                      0, 0, message);
  abort();
}

static void *bc_realloc_array(void *ptr, size_t count, size_t elem_size) {
  if (elem_size && count > SIZE_MAX / elem_size)
    bc_die_oom(count * elem_size);
  void *p = realloc(ptr, count * elem_size);
  if (!p && count)
    bc_die_oom(count * elem_size);
  return p;
}

static void cb_emit_u8(CodeBuf *cb, uint8_t byte) {
  if (cb->count == cb->capacity) {
    size_t cap = cb->capacity ? cb->capacity * 2 : 256;
    cb->data = bc_realloc_array(cb->data, cap, sizeof(cb->data[0]));
    cb->capacity = cap;
  }
  cb->data[cb->count++] = byte;
}

static void cb_emit_i32(CodeBuf *cb, int32_t value) {
  for (int i = 0; i < 4; i++)
    cb_emit_u8(cb, (uint8_t)(((uint32_t)value >> (8u * (uint32_t)i)) & 0xffu));
}

static void cb_emit_i64(CodeBuf *cb, int64_t value) {
  for (int i = 0; i < 8; i++)
    cb_emit_u8(cb, (uint8_t)(((uint64_t)value >> (8u * (uint32_t)i)) & 0xffu));
}

static int32_t reg_slot(uint16_t reg) {
  return -(int32_t)(((uint32_t)reg + 1u) * 8u);
}

static void x64_mov_rax_imm64(CodeBuf *cb, int64_t imm) {
  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0xb8);
  cb_emit_i64(cb, imm);
}

static void x64_mov_rax_slot(CodeBuf *cb, uint16_t reg) {
  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0x8b);
  cb_emit_u8(cb, 0x85);
  cb_emit_i32(cb, reg_slot(reg));
}

static void x64_mov_slot_rax(CodeBuf *cb, uint16_t reg) {
  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0x89);
  cb_emit_u8(cb, 0x85);
  cb_emit_i32(cb, reg_slot(reg));
}

static void x64_binop_slot(CodeBuf *cb, uint8_t op_ext, uint16_t reg) {
  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, op_ext);
  cb_emit_u8(cb, 0x85);
  cb_emit_i32(cb, reg_slot(reg));
}

#define BC_JIT_PROBE_STRIDE 4096

static void x64_emit_probed_stack_alloc(CodeBuf *cb, size_t frame_bytes) {
  if (frame_bytes < BC_JIT_PROBE_STRIDE) {
    cb_emit_u8(cb, 0x48);
    cb_emit_u8(cb, 0x81);
    cb_emit_u8(cb, 0xec);
    cb_emit_i32(cb, (int32_t)frame_bytes); /* sub rsp, frame_bytes */
    return;
  }

  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0xb9); /* mov rcx, frame_bytes */
  cb_emit_i64(cb, (int64_t)frame_bytes);

  size_t loop_start = cb->count;
  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0x81);
  cb_emit_u8(cb, 0xf9);
  cb_emit_i32(cb, BC_JIT_PROBE_STRIDE); /* cmp rcx, BC_JIT_PROBE_STRIDE */

  cb_emit_u8(cb, 0x0f);
  cb_emit_u8(cb, 0x86); /* jbe rel32 (forward, patched below) */
  size_t jbe_patch = cb->count;
  cb_emit_i32(cb, 0);

  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0x81);
  cb_emit_u8(cb, 0xec);
  cb_emit_i32(cb, BC_JIT_PROBE_STRIDE); /* sub rsp, BC_JIT_PROBE_STRIDE */

  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0xc7);
  cb_emit_u8(cb, 0x04);
  cb_emit_u8(cb, 0x24);
  cb_emit_i32(cb, 0); /* mov qword [rsp], 0 -- touch the probed page */

  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0x81);
  cb_emit_u8(cb, 0xe9);
  cb_emit_i32(cb, BC_JIT_PROBE_STRIDE); /* sub rcx, BC_JIT_PROBE_STRIDE */

  cb_emit_u8(cb, 0xe9); /* jmp rel32 back to loop_start */
  int32_t back = (int32_t)((int64_t)loop_start - (int64_t)(cb->count + 4));
  cb_emit_i32(cb, back);

  int32_t fwd = (int32_t)((int64_t)cb->count - (int64_t)(jbe_patch + 4));
  cb->data[jbe_patch + 0] = (uint8_t)((uint32_t)fwd & 0xffu);
  cb->data[jbe_patch + 1] = (uint8_t)(((uint32_t)fwd >> 8) & 0xffu);
  cb->data[jbe_patch + 2] = (uint8_t)(((uint32_t)fwd >> 16) & 0xffu);
  cb->data[jbe_patch + 3] = (uint8_t)(((uint32_t)fwd >> 24) & 0xffu);

  cb_emit_u8(cb, 0x48);
  cb_emit_u8(cb, 0x81);
  cb_emit_u8(cb, 0xec);
  cb_emit_i32(cb, BC_JIT_PROBE_STRIDE); /* sub rsp, BC_JIT_PROBE_STRIDE
                                           (remainder, always < stride) */
}

static BcSourceSpan instr_span(const BcProgram *program, size_t index) {
  if (program && program->debug_mode == BC_DEBUG_FULL_SPANS && program->spans &&
      index < program->code_count)
    return program->spans[index];
  if (program && program->debug_mode == BC_DEBUG_LINES && program->lines &&
      index < program->code_count)
    return bc_span(NULL, program->lines[index], 0);
  return bc_span(NULL, 0, 0);
}

static void print_padding(FILE *out, size_t width) {
  for (size_t i = 0; i < width; i++)
    fputc(' ', out);
}

static size_t location_text_width(BcSourceSpan span) {
  char buf[160];
  if (span.file && span.line)
    return (size_t)snprintf(buf, sizeof(buf), "%s:%u:%u: at:", span.file,
                            span.line, span.column);
  if (span.line)
    return (size_t)snprintf(buf, sizeof(buf),
                            "<bytecode>:%u:0: at:", span.line);
  return 0;
}

static size_t program_location_column_width(const BcProgram *program) {
  size_t width = 0;
  for (size_t i = 0; i < program->code_count; i++) {
    size_t w = location_text_width(instr_span(program, i));
    if (w > width)
      width = w;
  }
  return width;
}

static void print_location_field(FILE *out, BcSourceSpan span,
                                 size_t column_width) {
  char buf[160];
  size_t w;
  if (span.file && span.line)
    w = (size_t)snprintf(buf, sizeof(buf), "%s:%u:%u: at:", span.file,
                         span.line, span.column);
  else if (span.line)
    w = (size_t)snprintf(buf, sizeof(buf), "<bytecode>:%u:0: at:", span.line);
  else {
    print_padding(out, column_width + 1);
    return;
  }
  fprintf(out, "%s ", buf);
  print_padding(out, column_width > w ? column_width - w : 0);
}

static void print_location_blank(FILE *out, size_t column_width) {
  print_padding(out, column_width + 1);
}

static const char *op_color(BcOp op) {
  if (op == BC_OP_IF || op == BC_OP_ELSE || op == BC_OP_LOOP ||
      op == BC_OP_BLOCK || op == BC_OP_END)
    return BC_CLR_YELLOW;
  if (op == BC_OP_RETURN || op == BC_OP_HALT)
    return BC_CLR_MAGENTA;
  if (op == BC_OP_CALL_NATIVE || op == BC_OP_MAKE_CLOSURE || op == BC_OP_CALL ||
      op == BC_OP_TAILCALL)
    return BC_CLR_BLUE;
  return BC_CLR_CYAN;
}

static void print_colored_op(FILE *out, BcOp op) {
  fprintf(out, "%s%s%s", op_color(op), bc_op_name(op), BC_CLR_RESET);
}

static void print_padded_op(FILE *out, BcOp op, size_t field_width) {
  const char *name = bc_op_name(op);
  size_t len = strlen(name);
  print_colored_op(out, op);
  print_padding(out, field_width > len ? field_width - len : 1);
}

static void print_status(FILE *out, bool ok) {
  fprintf(out, "%s%s%s", ok ? BC_CLR_GREEN : BC_CLR_RED, ok ? "OK" : "FAIL",
          BC_CLR_RESET);
}

static void print_dim(FILE *out, const char *fmt, ...) {
  fprintf(out, "%s", BC_CLR_DIM);
  va_list ap;
  va_start(ap, fmt);
  vfprintf(out, fmt, ap);
  va_end(ap);
  fprintf(out, "%s", BC_CLR_RESET);
}

static void bc_errorf(BcError *error, const BcProgram *program, size_t instr,
                      uint8_t opcode, const char *fmt, ...) {
  if (!error)
    return;
  error->instr = instr;
  error->opcode = opcode;
  if (program && instr < program->code_count &&
      program->debug_mode == BC_DEBUG_FULL_SPANS && program->spans) {
    error->span = program->spans[instr];
  } else if (program && instr < program->code_count &&
             program->debug_mode == BC_DEBUG_LINES && program->lines) {
    error->span = bc_span(NULL, program->lines[instr], 0);
  } else {
    error->span = bc_span(NULL, 0, 0);
  }

  va_list ap;
  va_start(ap, fmt);
  vsnprintf(error->message, sizeof(error->message), fmt, ap);
  va_end(ap);
}

static void ensure_code(BcProgram *program) {
  if (program->code_count < program->code_capacity)
    return;
  size_t cap = program->code_capacity ? program->code_capacity * 2 : 64;
  program->code =
      bc_realloc_array(program->code, cap, sizeof(program->code[0]));
  if (program->debug_mode == BC_DEBUG_FULL_SPANS)
    program->spans =
        bc_realloc_array(program->spans, cap, sizeof(program->spans[0]));
  if (program->debug_mode == BC_DEBUG_LINES)
    program->lines =
        bc_realloc_array(program->lines, cap, sizeof(program->lines[0]));
  program->code_capacity = cap;
}

static bool reserve_array(void **ptr, size_t *capacity, size_t requested,
                          size_t elem_size) {
  if (requested <= *capacity)
    return true;
  *ptr = bc_realloc_array(*ptr, requested, elem_size);
  *capacity = requested;
  return true;
}

static void ensure_constants(BcProgram *program) {
  if (program->const_count < program->const_capacity)
    return;
  size_t cap = program->const_capacity ? program->const_capacity * 2 : 16;
  program->constants =
      bc_realloc_array(program->constants, cap, sizeof(program->constants[0]));
  program->const_capacity = cap;
}

static void ensure_registers(BcProgram *program, uint32_t reg) {
  if ((size_t)reg < program->register_count)
    return;
  size_t need = (size_t)reg + 1;
  size_t cap = program->register_capacity ? program->register_capacity : 32;
  while (cap < need)
    cap *= 2;
  program->register_types = bc_realloc_array(
      program->register_types, cap, sizeof(program->register_types[0]));
  for (size_t i = program->register_count; i < cap; i++)
    program->register_types[i] = BC_TYPE_UNKNOWN;
  program->register_count = need;
  program->register_capacity = cap;
}

static void ensure_natives(BcProgram *program) {
  if (program->native_count < program->native_capacity)
    return;
  size_t cap = program->native_capacity ? program->native_capacity * 2 : 8;
  program->natives =
      bc_realloc_array(program->natives, cap, sizeof(program->natives[0]));
  program->native_capacity = cap;
}

static void ensure_inline_caches(BcProgram *program) {
  if (program->inline_cache_count < program->inline_cache_capacity)
    return;
  size_t cap =
      program->inline_cache_capacity ? program->inline_cache_capacity * 2 : 16;
  program->inline_caches = bc_realloc_array(program->inline_caches, cap,
                                            sizeof(program->inline_caches[0]));
  program->inline_cache_capacity = cap;
}

static void ensure_deopts(BcProgram *program) {
  if (program->deopt_count < program->deopt_capacity)
    return;
  size_t cap = program->deopt_capacity ? program->deopt_capacity * 2 : 16;
  program->deopts =
      bc_realloc_array(program->deopts, cap, sizeof(program->deopts[0]));
  program->deopt_capacity = cap;
}

static void write_byte(FILE *out, uint8_t byte, bool *ok) {
  if (*ok && fputc(byte, out) == EOF)
    *ok = false;
}

static void write_leb_u64(FILE *out, uint64_t value, bool *ok) {
  do {
    uint8_t byte = (uint8_t)(value & 0x7fu);
    value >>= 7u;
    if (value)
      byte |= 0x80u;
    write_byte(out, byte, ok);
  } while (value);
}

static bool read_leb_u64(FILE *in, uint64_t *out) {
  uint64_t result = 0;
  unsigned shift = 0;
  for (;;) {
    int ch = fgetc(in);
    if (ch == EOF || shift >= 64)
      return false;
    result |= (uint64_t)(ch & 0x7f) << shift;
    if (!(ch & 0x80)) {
      *out = result;
      return true;
    }
    shift += 7;
  }
}

static bool skip_bytes(FILE *in, uint64_t size) {
  unsigned char buf[4096];
  while (size) {
    size_t chunk = size < sizeof(buf) ? (size_t)size : sizeof(buf);
    if (fread(buf, 1, chunk, in) != chunk)
      return false;
    size -= chunk;
  }
  return true;
}

static bool section_is_known(uint32_t id) {
  return id == BC_SECTION_CODE || id == BC_SECTION_CONSTANTS ||
         id == BC_SECTION_TYPES || id == BC_SECTION_DEBUG ||
         id == BC_SECTION_DEOPT || id == BC_SECTION_IC ||
         id == BC_SECTION_FUNCTIONS;
}

static const char *section_name(uint32_t id) {
  switch (id) {
  case BC_SECTION_CODE:
    return "code";
  case BC_SECTION_CONSTANTS:
    return "constants";
  case BC_SECTION_TYPES:
    return "types";
  case BC_SECTION_DEBUG:
    return "debug";
  case BC_SECTION_DEOPT:
    return "deopt";
  case BC_SECTION_IC:
    return "inline-cache";
  case BC_SECTION_FUNCTIONS:
    return "functions";
  default:
    return "unknown";
  }
}

static void write_i64(FILE *out, int64_t value, bool *ok) {
  for (int i = 0; i < 8; i++)
    write_byte(out, (uint8_t)(((uint64_t)value >> (8u * (uint32_t)i)) & 0xffu),
               ok);
}

static void write_f64(FILE *out, double value, bool *ok) {
  uint64_t bits;
  memcpy(&bits, &value, sizeof(bits));
  for (int i = 0; i < 8; i++)
    write_byte(out, (uint8_t)((bits >> (8u * (uint32_t)i)) & 0xffu), ok);
}

static bool write_section(const BcProgram *program, FILE *out, uint32_t id,
                          void (*writer)(const BcProgram *, FILE *, bool *),
                          BcError *error) {
  FILE *tmp = tmpfile();
  if (!tmp) {
    bc_errorf(error, program, 0, 0,
              "could not create temporary section buffer");
    return false;
  }
  bool ok = true;
  writer(program, tmp, &ok);
  long size = ftell(tmp);
  if (size < 0)
    ok = false;
  rewind(tmp);
  write_leb_u64(out, id, &ok);
  write_leb_u64(out, (uint64_t)size, &ok);
  for (long i = 0; ok && i < size; i++) {
    int ch = fgetc(tmp);
    if (ch == EOF)
      ok = false;
    else
      write_byte(out, (uint8_t)ch, &ok);
  }
  fclose(tmp);
  if (!ok)
    bc_errorf(error, program, 0, 0, "failed writing bytecode section %u", id);
  return ok;
}

static bool same_numeric(BcType a, BcType b) {
  return (a == BC_TYPE_I64 || a == BC_TYPE_F64 || a == BC_TYPE_ANY) &&
         (b == BC_TYPE_I64 || b == BC_TYPE_F64 || b == BC_TYPE_ANY);
}

static BcType numeric_result(BcType a, BcType b) {
  if (a == BC_TYPE_ANY || b == BC_TYPE_ANY)
    return BC_TYPE_ANY;
  if (a == BC_TYPE_F64 || b == BC_TYPE_F64)
    return BC_TYPE_F64;
  return BC_TYPE_I64;
}

static bool value_equal(BcValue a, BcValue b) {
  if (a.kind != b.kind)
    return false;
  switch (a.kind) {
  case BC_VALUE_NIL:
    return true;
  case BC_VALUE_BOOL:
    return a.as.boolean == b.as.boolean;
  case BC_VALUE_I64:
    return a.as.i64 == b.as.i64;
  case BC_VALUE_F64:
    return a.as.f64 == b.as.f64;
  case BC_VALUE_PTR:
    return a.as.ptr == b.as.ptr;
  case BC_VALUE_CLOSURE:
    return a.as.closure == b.as.closure;
  }
  return false;
}

static const char *i64_divmod_error(int64_t dividend, int64_t divisor) {
  if (divisor == 0)
    return "integer division by zero";
  if (dividend == INT64_MIN && divisor == -1)
    return "signed integer division overflow";
  return NULL;
}

static bool value_i64_binary(BcOp op, BcValue a, BcValue b, BcValue *out) {
  if (a.kind != BC_VALUE_I64 || b.kind != BC_VALUE_I64)
    return false;
  switch (op) {
  case BC_OP_ADD:
    *out = bc_value_i64(a.as.i64 + b.as.i64);
    return true;
  case BC_OP_SUB:
    *out = bc_value_i64(a.as.i64 - b.as.i64);
    return true;
  case BC_OP_MUL:
    *out = bc_value_i64(a.as.i64 * b.as.i64);
    return true;
  case BC_OP_DIV:
    if (i64_divmod_error(a.as.i64, b.as.i64))
      return false;
    *out = bc_value_i64(a.as.i64 / b.as.i64);
    return true;
  case BC_OP_MOD:
    if (i64_divmod_error(a.as.i64, b.as.i64))
      return false;
    *out = bc_value_i64(a.as.i64 % b.as.i64);
    return true;
  case BC_OP_EQ:
    *out = bc_value_bool(a.as.i64 == b.as.i64);
    return true;
  case BC_OP_LT:
    *out = bc_value_bool(a.as.i64 < b.as.i64);
    return true;
  case BC_OP_LE:
    *out = bc_value_bool(a.as.i64 <= b.as.i64);
    return true;
  case BC_OP_GT:
    *out = bc_value_bool(a.as.i64 > b.as.i64);
    return true;
  case BC_OP_GE:
    *out = bc_value_bool(a.as.i64 >= b.as.i64);
    return true;
  default:
    return false;
  }
}

BcValue bc_value_nil(void) {
  BcValue v;
  v.kind = BC_VALUE_NIL;
  v.as.ptr = NULL;
  return v;
}

BcValue bc_value_bool(bool value) {
  BcValue v;
  v.kind = BC_VALUE_BOOL;
  v.as.boolean = value;
  return v;
}

BcValue bc_value_i64(int64_t value) {
  BcValue v;
  v.kind = BC_VALUE_I64;
  v.as.i64 = value;
  return v;
}

BcValue bc_value_f64(double value) {
  BcValue v;
  v.kind = BC_VALUE_F64;
  v.as.f64 = value;
  return v;
}

BcValue bc_value_ptr(void *value) {
  BcValue v;
  v.kind = BC_VALUE_PTR;
  v.as.ptr = value;
  return v;
}

BcValue bc_value_closure(const BcClosure *value) {
  BcValue v;
  v.kind = BC_VALUE_CLOSURE;
  v.as.closure = value;
  return v;
}

BcType bc_type_of_value(BcValue value) {
  switch (value.kind) {
  case BC_VALUE_NIL:
    return BC_TYPE_NIL;
  case BC_VALUE_BOOL:
    return BC_TYPE_BOOL;
  case BC_VALUE_I64:
    return BC_TYPE_I64;
  case BC_VALUE_F64:
    return BC_TYPE_F64;
  case BC_VALUE_PTR:
    return BC_TYPE_PTR;
  case BC_VALUE_CLOSURE:
    return BC_TYPE_CLOSURE;
  }
  return BC_TYPE_UNKNOWN;
}

static bool bc_value_matches_type(BcValue value, BcType type) {
  return type == BC_TYPE_ANY || bc_type_of_value(value) == type;
}

bool bc_value_truthy(BcValue value) {
  switch (value.kind) {
  case BC_VALUE_NIL:
    return false;
  case BC_VALUE_BOOL:
    return value.as.boolean;
  case BC_VALUE_I64:
    return value.as.i64 != 0;
  case BC_VALUE_F64:
    return value.as.f64 != 0.0;
  case BC_VALUE_PTR:
    return value.as.ptr != NULL;
  case BC_VALUE_CLOSURE:
    return value.as.closure != NULL;
  }
  return false;
}

BcSourceSpan bc_span(const char *file, uint32_t line, uint32_t column) {
  BcSourceSpan span;
  span.file = file;
  span.line = line;
  span.column = column;
  return span;
}

void bc_error_clear(BcError *error) {
  if (error)
    memset(error, 0, sizeof(*error));
}

const char *bc_op_name(BcOp op) {
  static const char *names[] = {
      "bc.nop",      "bc.const",       "bc.nil",          "bc.bool",
      "bc.mov",      "bc.add",         "bc.sub",          "bc.mul",
      "bc.div",      "bc.mod",         "bc.neg",          "bc.eq",
      "bc.lt",       "bc.le",          "bc.gt",           "bc.ge",
      "bc.not",      "bc.call-native", "bc.make-closure", "bc.call",
      "bc.tailcall", "bc.block",       "bc.if",           "bc.else",
      "bc.loop",     "bc.end",         "bc.return",       "bc.halt",
  };
  if ((unsigned)op >= BC_OP_COUNT)
    return "bc.<invalid>";
  return names[op];
}

const char *bc_type_name(BcType type) {
  switch (type) {
  case BC_TYPE_UNKNOWN:
    return "Unknown";
  case BC_TYPE_NIL:
    return "Nil";
  case BC_TYPE_BOOL:
    return "Bool";
  case BC_TYPE_I64:
    return "I64";
  case BC_TYPE_F64:
    return "F64";
  case BC_TYPE_PTR:
    return "Ptr";
  case BC_TYPE_CLOSURE:
    return "Closure";
  case BC_TYPE_ANY:
    return "Any";
  }
  return "<type>";
}

void bc_program_init(BcProgram *program, const char *name) {
  memset(program, 0, sizeof(*program));
  program->name = bc_strdup(name ? name : "<bytecode>");
  program->debug_mode = BC_DEBUG_FULL_SPANS;
}

void bc_program_free(BcProgram *program) {
  if (!program)
    return;
  free(program->name);
  free(program->code);
  free(program->spans);
  free(program->lines);
  free(program->constants);
  free(program->register_types);
  for (size_t i = 0; i < program->native_count; i++)
    free(program->natives[i].name);
  free(program->natives);
  free(program->inline_caches);
  free(program->deopts);
  for (size_t i = 0; i < program->function_count; i++) {
    free(program->functions[i].parameter_types);
    free(program->functions[i].capture_types);
    free(program->functions[i].name);
  }
  free(program->functions);
  memset(program, 0, sizeof(*program));
}

void bc_program_set_debug_mode(BcProgram *program, BcDebugMode mode) {
  if (!program)
    return;
  if (program->code_count != 0 || program->code_capacity != 0)
    return;
  program->debug_mode = mode;
}

bool bc_program_reserve(BcProgram *program, size_t code_capacity,
                        size_t const_capacity, size_t register_capacity,
                        BcError *error) {
  bc_error_clear(error);
  if (code_capacity > SIZE_MAX / sizeof(BcInstr) ||
      const_capacity > SIZE_MAX / sizeof(BcValue) ||
      register_capacity > SIZE_MAX / sizeof(BcType)) {
    bc_errorf(error, program, 0, 0, "bytecode reserve size overflow");
    return false;
  }

  reserve_array((void **)&program->code, &program->code_capacity, code_capacity,
                sizeof(program->code[0]));
  if (program->debug_mode == BC_DEBUG_FULL_SPANS)
    program->spans = bc_realloc_array(program->spans, program->code_capacity,
                                      sizeof(program->spans[0]));
  else if (program->debug_mode == BC_DEBUG_LINES)
    program->lines = bc_realloc_array(program->lines, program->code_capacity,
                                      sizeof(program->lines[0]));

  reserve_array((void **)&program->constants, &program->const_capacity,
                const_capacity, sizeof(program->constants[0]));

  size_t old_reg_capacity = program->register_capacity;
  reserve_array((void **)&program->register_types, &program->register_capacity,
                register_capacity, sizeof(program->register_types[0]));
  for (size_t i = old_reg_capacity; i < program->register_capacity; i++)
    program->register_types[i] = BC_TYPE_UNKNOWN;
  return true;
}

void bc_program_shrink_to_fit(BcProgram *program) {
  if (!program)
    return;
  size_t code_count = program->code_count;
  if (code_count != program->code_capacity) {
    program->code =
        bc_realloc_array(program->code, code_count, sizeof(program->code[0]));
    if (program->debug_mode == BC_DEBUG_FULL_SPANS)
      program->spans = bc_realloc_array(program->spans, code_count,
                                        sizeof(program->spans[0]));
    if (program->debug_mode == BC_DEBUG_LINES)
      program->lines = bc_realloc_array(program->lines, code_count,
                                        sizeof(program->lines[0]));
    program->code_capacity = code_count;
  }
  if (program->const_count != program->const_capacity) {
    program->constants =
        bc_realloc_array(program->constants, program->const_count,
                         sizeof(program->constants[0]));
    program->const_capacity = program->const_count;
  }
  if (program->register_count != program->register_capacity) {
    program->register_types =
        bc_realloc_array(program->register_types, program->register_count,
                         sizeof(program->register_types[0]));
    program->register_capacity = program->register_count;
  }
  if (program->function_count != program->function_capacity) {
    program->functions =
        bc_realloc_array(program->functions, program->function_count,
                         sizeof(program->functions[0]));
    program->function_capacity = program->function_count;
  }
}

BcProgramMemoryStats bc_program_memory_stats(const BcProgram *program) {
  BcProgramMemoryStats stats = {0};
  if (!program)
    return stats;
  stats.instruction_count = program->code_count;
  stats.instruction_capacity = program->code_capacity;
  stats.register_count = program->register_count;
  stats.constant_count = program->const_count;
  stats.code_bytes = program->code_capacity * sizeof(program->code[0]);
  if (program->debug_mode == BC_DEBUG_FULL_SPANS)
    stats.debug_bytes = program->code_capacity * sizeof(program->spans[0]);
  else if (program->debug_mode == BC_DEBUG_LINES)
    stats.debug_bytes = program->code_capacity * sizeof(program->lines[0]);
  stats.register_type_bytes =
      program->register_capacity * sizeof(program->register_types[0]);
  stats.constant_bytes =
      program->const_capacity * sizeof(program->constants[0]);
  stats.metadata_bytes =
      program->native_capacity * sizeof(program->natives[0]) +
      program->inline_cache_capacity * sizeof(program->inline_caches[0]) +
      program->deopt_capacity * sizeof(program->deopts[0]) +
      program->function_capacity * sizeof(program->functions[0]);
  for (size_t i = 0; i < program->function_count; i++)
    stats.metadata_bytes +=
        ((size_t)program->functions[i].parameter_count +
         (size_t)program->functions[i].capture_count) *
            sizeof(BcType) +
        (program->functions[i].name ? strlen(program->functions[i].name) + 1
                                    : 0);
  stats.total_bytes = stats.code_bytes + stats.debug_bytes +
                      stats.register_type_bytes + stats.constant_bytes +
                      stats.metadata_bytes;
  return stats;
}

static bool bc_index_available(const BcProgram *program, size_t count,
                               const char *table, BcError *error) {
  if (count <= UINT32_MAX)
    return true;
  bc_errorf(error, program, program->code_count, 0,
            "%s count exceeds uint32 index range", table);
  return false;
}

bool bc_program_add_const(BcProgram *program, BcValue value, uint32_t *index,
                          BcError *error) {
  bc_error_clear(error);
  if (!bc_index_available(program, program->const_count, "constant", error))
    return false;
  ensure_constants(program);
  *index = (uint32_t)program->const_count;
  program->constants[program->const_count++] = value;
  return true;
}

bool bc_program_add_native(BcProgram *program, const char *name, BcNativeFn fn,
                           void *userdata, uint8_t min_arity, uint8_t max_arity,
                           uint32_t *index, BcError *error) {
  return bc_program_add_native_typed(program, name, fn, userdata,
                                     BC_TYPE_UNKNOWN, min_arity, max_arity,
                                     index, error);
}

bool bc_program_add_native_typed(BcProgram *program, const char *name,
                                 BcNativeFn fn, void *userdata,
                                 BcType return_type, uint8_t min_arity,
                                 uint8_t max_arity, uint32_t *index,
                                 BcError *error) {
  bc_error_clear(error);
  if (!bc_index_available(program, program->native_count, "native", error))
    return false;
  ensure_natives(program);
  *index = (uint32_t)program->native_count;
  BcNative *native = &program->natives[program->native_count++];
  native->name = bc_strdup(name ? name : "<native>");
  native->fn = fn;
  native->userdata = userdata;
  native->return_type = return_type;
  native->min_arity = min_arity;
  native->max_arity = max_arity;
  return true;
}

bool bc_program_add_inline_cache(BcProgram *program, uint32_t callsite,
                                 uint32_t *index, BcError *error) {
  bc_error_clear(error);
  if (!bc_index_available(program, program->inline_cache_count, "inline cache",
                          error))
    return false;
  ensure_inline_caches(program);
  *index = (uint32_t)program->inline_cache_count;
  program->inline_caches[program->inline_cache_count++] =
      (BcInlineCache){callsite, BC_TYPE_UNKNOWN, 0, 0};
  return true;
}

bool bc_program_add_deopt_point(BcProgram *program, uint32_t safepoint,
                                uint32_t first_register,
                                uint32_t register_count, uint32_t source_id,
                                uint32_t *index, BcError *error) {
  bc_error_clear(error);
  if (!bc_index_available(program, program->deopt_count, "deopt point", error))
    return false;
  ensure_deopts(program);
  *index = (uint32_t)program->deopt_count;
  program->deopts[program->deopt_count++] =
      (BcDeoptPoint){safepoint, first_register, register_count, source_id};
  return true;
}

bool bc_program_add_function(BcProgram *program, const char *name,
                             uint32_t entry, uint32_t end,
                             uint32_t register_count,
                             const BcType *parameter_types,
                             uint16_t parameter_count,
                             const BcType *capture_types,
                             uint16_t capture_count, BcType return_type,
                             uint32_t *index, BcError *error) {
  bc_error_clear(error);
  if (!bc_index_available(program, program->function_count, "function", error))
    return false;
  if (entry >= end || end > program->code_count ||
      register_count > BC_MAX_REGISTERS ||
      (size_t)parameter_count + capture_count > register_count ||
      (parameter_count && !parameter_types) ||
      (capture_count && !capture_types) || return_type == BC_TYPE_UNKNOWN) {
    bc_errorf(error, program, entry, 0, "invalid bytecode function descriptor");
    return false;
  }
  if (program->function_count &&
      program->functions[program->function_count - 1].end != entry) {
    bc_errorf(error, program, entry, 0,
              "bytecode functions must be registered in code order");
    return false;
  }
  if (!program->function_count && entry != 0) {
    bc_errorf(error, program, entry, 0,
              "first bytecode function must begin at instruction zero");
    return false;
  }
  for (size_t i = 0; i < parameter_count; i++)
    if (parameter_types[i] == BC_TYPE_UNKNOWN ||
        parameter_types[i] > BC_TYPE_ANY) {
      bc_errorf(error, program, entry, 0,
                "function parameter type cannot be unknown");
      return false;
    }
  for (size_t i = 0; i < capture_count; i++)
    if (capture_types[i] == BC_TYPE_UNKNOWN || capture_types[i] > BC_TYPE_ANY) {
      bc_errorf(error, program, entry, 0,
                "function capture type cannot be unknown");
      return false;
    }
  for (size_t i = 0; i < program->function_count; i++) {
    BcFunction current = program->functions[i];
    if (entry < current.end && current.entry < end) {
      bc_errorf(error, program, entry, 0, "bytecode function ranges overlap");
      return false;
    }
  }
  if (program->function_count == program->function_capacity) {
    size_t capacity =
        program->function_capacity ? program->function_capacity * 2 : 8;
    if (capacity < program->function_capacity ||
        capacity > SIZE_MAX / sizeof(program->functions[0]))
      bc_die_oom(SIZE_MAX);
    program->functions = bc_realloc_array(program->functions, capacity,
                                          sizeof(program->functions[0]));
    program->function_capacity = capacity;
  }
  BcType *params = parameter_count
                       ? bc_realloc_array(NULL, parameter_count, sizeof(BcType))
                       : NULL;
  BcType *captures = capture_count
                         ? bc_realloc_array(NULL, capture_count, sizeof(BcType))
                         : NULL;
  if (parameter_count)
    memcpy(params, parameter_types, parameter_count * sizeof(BcType));
  if (capture_count)
    memcpy(captures, capture_types, capture_count * sizeof(BcType));
  *index = (uint32_t)program->function_count;
  program->functions[program->function_count++] = (BcFunction){
      entry,           end,           register_count,
      parameter_count, capture_count, return_type,
      params,          captures,      bc_strdup(name ? name : "<function>")};
  return true;
}

size_t bc_emit(BcProgram *program, BcInstr instr, BcSourceSpan span) {
  ensure_code(program);
  size_t index = program->code_count;
  program->code[program->code_count] = instr;
  if (program->debug_mode == BC_DEBUG_FULL_SPANS && program->spans)
    program->spans[program->code_count] = span;
  else if (program->debug_mode == BC_DEBUG_LINES && program->lines)
    program->lines[program->code_count] = span.line;
  program->code_count++;
  if (instr.a < BC_MAX_REGISTERS)
    ensure_registers(program, instr.a);
  if (instr.b < BC_MAX_REGISTERS && instr.op != BC_OP_BLOCK &&
      instr.op != BC_OP_ELSE && instr.op != BC_OP_END)
    ensure_registers(program, instr.b);
  if (instr.c < BC_MAX_REGISTERS && instr.op != BC_OP_CALL_NATIVE &&
      instr.op != BC_OP_MAKE_CLOSURE && instr.op != BC_OP_TAILCALL)
    ensure_registers(program, instr.c);
  return index;
}

size_t bc_emit_abc(BcProgram *program, BcOp op, uint16_t a, uint16_t b,
                   uint16_t c, BcSourceSpan span) {
  return bc_emit(program, (BcInstr){(uint8_t)op, a, b, c, 0}, span);
}

size_t bc_emit_const(BcProgram *program, uint16_t dst, uint32_t constant,
                     BcSourceSpan span) {
  return bc_emit(program, (BcInstr){BC_OP_CONST, dst, 0, 0, constant}, span);
}

size_t bc_emit_return(BcProgram *program, uint16_t src, BcSourceSpan span) {
  return bc_emit(program, (BcInstr){BC_OP_RETURN, src, 0, 0, 0}, span);
}

static bool bc_verify_range(const BcProgram *program, size_t start, size_t end,
                            size_t register_count, const BcFunction *function,
                            BcError *error) {
  BcType *types = calloc(register_count ? register_count : 1, sizeof(BcType));
  if (!types)
    bc_die_oom(register_count * sizeof(BcType));
  if (function) {
    for (size_t i = 0; i < function->capture_count; i++)
      types[i] = function->capture_types[i];
    for (size_t i = 0; i < function->parameter_count; i++)
      types[function->capture_count + i] = function->parameter_types[i];
  }
  VerifyFrame frames[BC_STRUCTURED_DEPTH_MAX];
  size_t depth = 0;
  bool terminated = false;

  for (size_t i = start; i < end; i++) {
    BcInstr in = program->code[i];
    if (in.op >= BC_OP_COUNT) {
      bc_errorf(error, program, i, in.op, "invalid opcode %u", in.op);
      free(types);
      return false;
    }

    BcOp op = (BcOp)in.op;
    if (!verify_register_operands(program, in, i, register_count, error)) {
      free(types);
      return false;
    }
    if (instruction_writes_a(op) &&
        is_active_loop_counter(frames, depth, in.a)) {
      bc_errorf(error, program, i, in.op,
                "loop count register r%u is modified inside its loop", in.a);
      free(types);
      return false;
    }
    if (terminated && op != BC_OP_END && op != BC_OP_ELSE) {
      bc_errorf(error, program, i, in.op,
                "unreachable instruction after return/halt");
      free(types);
      return false;
    }

    switch (op) {
    case BC_OP_NOP:
      break;
    case BC_OP_CONST:
      if (in.imm >= program->const_count) {
        bc_errorf(error, program, i, in.op, "constant index %u out of range",
                  in.imm);
        free(types);
        return false;
      }
      types[in.a] = bc_type_of_value(program->constants[in.imm]);
      break;
    case BC_OP_NIL:
      types[in.a] = BC_TYPE_NIL;
      break;
    case BC_OP_BOOL:
      types[in.a] = BC_TYPE_BOOL;
      break;
    case BC_OP_MOV:
      if (types[in.b] == BC_TYPE_UNKNOWN)
        goto unknown_operand;
      types[in.a] = types[in.b];
      break;
    case BC_OP_ADD:
    case BC_OP_SUB:
    case BC_OP_MUL:
    case BC_OP_DIV:
    case BC_OP_MOD:
      if (!same_numeric(types[in.b], types[in.c]))
        goto type_error;
      if (op == BC_OP_MOD &&
          ((types[in.b] != BC_TYPE_I64 && types[in.b] != BC_TYPE_ANY) ||
           (types[in.c] != BC_TYPE_I64 && types[in.c] != BC_TYPE_ANY)))
        goto type_error;
      types[in.a] = numeric_result(types[in.b], types[in.c]);
      break;
    case BC_OP_NEG:
      if (types[in.b] != BC_TYPE_I64 && types[in.b] != BC_TYPE_F64 &&
          types[in.b] != BC_TYPE_ANY)
        goto type_error;
      types[in.a] = types[in.b];
      break;
    case BC_OP_EQ:
      if (types[in.b] == BC_TYPE_UNKNOWN || types[in.c] == BC_TYPE_UNKNOWN)
        goto unknown_operand;
      types[in.a] = BC_TYPE_BOOL;
      break;
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE:
      if (!same_numeric(types[in.b], types[in.c]))
        goto type_error;
      types[in.a] = BC_TYPE_BOOL;
      break;
    case BC_OP_NOT:
      if (types[in.b] == BC_TYPE_UNKNOWN)
        goto unknown_operand;
      types[in.a] = BC_TYPE_BOOL;
      break;
    case BC_OP_CALL_NATIVE:
      if (in.imm >= program->native_count) {
        bc_errorf(error, program, i, in.op, "native index %u out of range",
                  in.imm);
        free(types);
        return false;
      }
      if (in.c < program->natives[in.imm].min_arity ||
          in.c > program->natives[in.imm].max_arity) {
        bc_errorf(error, program, i, in.op,
                  "native arity %u outside accepted range", in.c);
        free(types);
        return false;
      }
      for (uint16_t r = 0; r < in.c; r++) {
        if ((size_t)in.b + r >= register_count ||
            types[in.b + r] == BC_TYPE_UNKNOWN)
          goto unknown_operand;
      }
      types[in.a] = program->natives[in.imm].return_type;
      break;
    case BC_OP_MAKE_CLOSURE:
      if (in.imm >= program->function_count) {
        bc_errorf(error, program, i, in.op, "function index %u out of range",
                  in.imm);
        free(types);
        return false;
      }
      if (in.c != program->functions[in.imm].capture_count) {
        bc_errorf(error, program, i, in.op,
                  "closure capture arity does not match function");
        free(types);
        return false;
      }
      for (uint16_t r = 0; r < in.c; r++) {
        if (types[in.b + r] == BC_TYPE_UNKNOWN)
          goto unknown_operand;
        BcType expected = program->functions[in.imm].capture_types[r];
        if (expected != BC_TYPE_ANY && types[in.b + r] != expected &&
            types[in.b + r] != BC_TYPE_ANY) {
          bc_errorf(error, program, i, in.op,
                    "closure capture r%u has type %s, expected %s", in.b + r,
                    bc_type_name(types[in.b + r]),
                    bc_type_name(program->functions[in.imm].capture_types[r]));
          free(types);
          return false;
        }
      }
      types[in.a] = BC_TYPE_CLOSURE;
      break;
    case BC_OP_CALL: {
      if (types[in.b] != BC_TYPE_CLOSURE && types[in.b] != BC_TYPE_ANY)
        goto type_error;
      for (uint32_t r = 0; r < in.imm; r++)
        if (types[in.c + r] == BC_TYPE_UNKNOWN)
          goto unknown_operand;
      types[in.a] = BC_TYPE_ANY;
      break;
    }
    case BC_OP_TAILCALL:
      if (types[in.a] != BC_TYPE_CLOSURE && types[in.a] != BC_TYPE_ANY)
        goto type_error;
      for (uint16_t r = 0; r < in.c; r++)
        if (types[in.b + r] == BC_TYPE_UNKNOWN)
          goto unknown_operand;
      terminated = true;
      break;
    case BC_OP_BLOCK:
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, in.op,
                  "structured block nesting too deep");
        free(types);
        return false;
      }
      frames[depth++] = (VerifyFrame){FRAME_BLOCK, i, 0};
      break;
    case BC_OP_IF:
      if (types[in.a] != BC_TYPE_BOOL && types[in.a] != BC_TYPE_ANY) {
        bc_errorf(error, program, i, in.op,
                  "if condition register r%u has type %s", in.a,
                  bc_type_name(types[in.a]));
        free(types);
        return false;
      }
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, in.op,
                  "structured block nesting too deep");
        free(types);
        return false;
      }
      frames[depth++] = (VerifyFrame){FRAME_IF, i, 0};
      terminated = false;
      break;
    case BC_OP_ELSE:
      if (!depth || frames[depth - 1].kind != FRAME_IF) {
        bc_errorf(error, program, i, in.op, "else without matching if");
        free(types);
        return false;
      }
      frames[depth - 1].kind = FRAME_ELSE;
      terminated = false;
      break;
    case BC_OP_LOOP:
      if (types[in.a] != BC_TYPE_I64 && types[in.a] != BC_TYPE_ANY) {
        bc_errorf(error, program, i, in.op,
                  "loop count register r%u has type %s", in.a,
                  bc_type_name(types[in.a]));
        free(types);
        return false;
      }
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, in.op,
                  "structured block nesting too deep");
        free(types);
        return false;
      }
      frames[depth++] = (VerifyFrame){FRAME_LOOP, i, in.a};
      terminated = false;
      break;
    case BC_OP_END:
      if (!depth) {
        bc_errorf(error, program, i, in.op, "end without matching block");
        free(types);
        return false;
      }
      depth--;
      terminated = false;
      break;
    case BC_OP_RETURN:
      if (types[in.a] == BC_TYPE_UNKNOWN)
        goto unknown_operand;
      if (function && types[in.a] != function->return_type &&
          types[in.a] != BC_TYPE_ANY) {
        bc_errorf(error, program, i, in.op,
                  "function return has type %s, expected %s",
                  bc_type_name(types[in.a]),
                  bc_type_name(function->return_type));
        free(types);
        return false;
      }
      terminated = true;
      break;
    case BC_OP_HALT:
      terminated = true;
      break;
    case BC_OP_COUNT:
      break;
    }
    continue;

  unknown_operand:
    bc_errorf(error, program, i, in.op,
              "instruction %s reads an unknown register type", bc_op_name(op));
    free(types);
    return false;
  type_error:
    bc_errorf(error, program, i, in.op, "type mismatch in %s: r%u=%s r%u=%s",
              bc_op_name(op), in.b, bc_type_name(types[in.b]), in.c,
              bc_type_name(types[in.c]));
    free(types);
    return false;
  }

  if (depth) {
    bc_errorf(error, program, frames[depth - 1].start,
              program->code[frames[depth - 1].start].op,
              "unclosed structured block");
    free(types);
    return false;
  }
  if (end > start && !terminated) {
    size_t last = end - 1;
    bc_errorf(error, program, last, program->code[last].op,
              "program does not end in return or halt");
    free(types);
    return false;
  }
  free(types);
  return true;
}

bool bc_verify(const BcProgram *program, BcError *error) {
  bc_error_clear(error);
  if (!program->function_count)
    return bc_verify_range(program, 0, program->code_count,
                           program->register_count, NULL, error);

  size_t root_end = program->functions[0].entry;
  if (root_end > program->code_count ||
      (root_end && !bc_verify_range(program, 0, root_end,
                                    program->register_count, NULL, error)))
    return false;
  size_t expected = root_end;
  for (size_t i = 0; i < program->function_count; i++) {
    const BcFunction *function = &program->functions[i];
    if (function->entry != expected || function->end <= function->entry ||
        function->end > program->code_count ||
        function->register_count > BC_MAX_REGISTERS ||
        (size_t)function->capture_count + function->parameter_count >
            function->register_count ||
        (function->parameter_count && !function->parameter_types) ||
        (function->capture_count && !function->capture_types) ||
        function->return_type == BC_TYPE_UNKNOWN ||
        function->return_type > BC_TYPE_ANY) {
      bc_errorf(error, program, function->entry, 0,
                "invalid bytecode function layout");
      return false;
    }
    for (size_t p = 0; p < function->parameter_count; p++)
      if (function->parameter_types[p] == BC_TYPE_UNKNOWN ||
          function->parameter_types[p] > BC_TYPE_ANY) {
        bc_errorf(error, program, function->entry, 0,
                  "invalid function parameter type");
        return false;
      }
    for (size_t c = 0; c < function->capture_count; c++)
      if (function->capture_types[c] == BC_TYPE_UNKNOWN ||
          function->capture_types[c] > BC_TYPE_ANY) {
        bc_errorf(error, program, function->entry, 0,
                  "invalid function capture type");
        return false;
      }
    if (!bc_verify_range(program, function->entry, function->end,
                         function->register_count, function, error))
      return false;
    expected = function->end;
  }
  if (expected != program->code_count) {
    bc_errorf(error, program, expected, 0,
              "bytecode function ranges must cover trailing code");
    return false;
  }
  return true;
}

static void trace_indent(FILE *out, size_t depth) {
  for (size_t i = 0; i < depth; i++)
    fprintf(out, "│   ");
}

static void trace_reg_type(FILE *out, size_t depth, size_t loc_col,
                           uint16_t reg, BcType type) {
  print_location_blank(out, loc_col);
  trace_indent(out, depth);
  fprintf(out, "╰─ r%u : %s\n", reg, bc_type_name(type));
}

bool bc_verify_trace(const BcProgram *program, FILE *out, BcError *error) {
  if (!out)
    out = stderr;
  bc_error_clear(error);
  fprintf(out, "Bytecode verify %s\n",
          program->name ? program->name : "<bytecode>");
  if (program->function_count) {
    bool valid = bc_verify(program, error);
    for (size_t i = 0; i < program->function_count; i++) {
      const BcFunction *function = &program->functions[i];
      fprintf(out, "  function %s [%u,%u) regs=%u params=%u captures=%u\n",
              function->name, function->entry, function->end,
              function->register_count, function->parameter_count,
              function->capture_count);
    }
    fprintf(out, "  %s\n", valid ? "OK" : "FAIL");
    return valid;
  }

  size_t loc_col = program_location_column_width(program);
  BcType *types = calloc(program->register_count ? program->register_count : 1,
                         sizeof(BcType));
  if (!types)
    bc_die_oom(program->register_count * sizeof(BcType));
  VerifyFrame frames[BC_STRUCTURED_DEPTH_MAX];
  size_t depth = 0;
  bool terminated = false;
  bool ok = true;

  for (size_t i = 0; i < program->code_count && ok; i++) {
    BcInstr in = program->code[i];
    if (in.op >= BC_OP_COUNT) {
      bc_errorf(error, program, i, in.op, "invalid opcode %u", in.op);
      ok = false;
      break;
    }

    BcOp op = (BcOp)in.op;
    if (!verify_register_operands(program, in, i, program->register_count,
                                  error)) {
      ok = false;
      break;
    }
    if (instruction_writes_a(op) &&
        is_active_loop_counter(frames, depth, in.a)) {
      bc_errorf(error, program, i, in.op,
                "loop count register r%u is modified inside its loop", in.a);
      ok = false;
      break;
    }
    BcSourceSpan span = instr_span(program, i);
    print_location_field(out, span, loc_col);

    trace_indent(out, depth);
    fprintf(out, "├─ ");
    print_dim(out, "%04zu ", i);
    print_padded_op(out, op, 14);
    if (op == BC_OP_CONST)
      fprintf(out, "r%u const[%u]", in.a, in.imm);
    else if (op == BC_OP_IF)
      fprintf(out, "r%u", in.a);
    else if (op == BC_OP_RETURN)
      fprintf(out, "r%u", in.a);
    else if (op == BC_OP_MOV || op == BC_OP_NEG || op == BC_OP_NOT)
      fprintf(out, "r%u <- r%u", in.a, in.b);
    else if (op == BC_OP_ADD || op == BC_OP_SUB || op == BC_OP_MUL ||
             op == BC_OP_DIV || op == BC_OP_MOD || op == BC_OP_EQ ||
             op == BC_OP_LT || op == BC_OP_LE || op == BC_OP_GT ||
             op == BC_OP_GE)
      fprintf(out, "r%u <- r%u r%u", in.a, in.b, in.c);
    fputc('\n', out);

    if (terminated && op != BC_OP_END && op != BC_OP_ELSE) {
      bc_errorf(error, program, i, in.op,
                "unreachable instruction after return/halt");
      ok = false;
      break;
    }

    switch (op) {
    case BC_OP_NOP:
      break;
    case BC_OP_CONST:
      if (in.imm >= program->const_count) {
        bc_errorf(error, program, i, in.op, "constant index %u out of range",
                  in.imm);
        ok = false;
        break;
      }
      types[in.a] = bc_type_of_value(program->constants[in.imm]);
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_NIL:
      types[in.a] = BC_TYPE_NIL;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_BOOL:
      types[in.a] = BC_TYPE_BOOL;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_MOV:
      if (types[in.b] == BC_TYPE_UNKNOWN)
        goto trace_unknown_operand;
      types[in.a] = types[in.b];
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_ADD:
    case BC_OP_SUB:
    case BC_OP_MUL:
    case BC_OP_DIV:
    case BC_OP_MOD:
      if (!same_numeric(types[in.b], types[in.c]))
        goto trace_type_error;
      if (op == BC_OP_MOD &&
          (types[in.b] != BC_TYPE_I64 || types[in.c] != BC_TYPE_I64))
        goto trace_type_error;
      types[in.a] = numeric_result(types[in.b], types[in.c]);
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_NEG:
      if (types[in.b] != BC_TYPE_I64 && types[in.b] != BC_TYPE_F64)
        goto trace_type_error;
      types[in.a] = types[in.b];
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_EQ:
      if (types[in.b] == BC_TYPE_UNKNOWN || types[in.c] == BC_TYPE_UNKNOWN)
        goto trace_unknown_operand;
      types[in.a] = BC_TYPE_BOOL;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE:
      if (!same_numeric(types[in.b], types[in.c]))
        goto trace_type_error;
      types[in.a] = BC_TYPE_BOOL;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_NOT:
      if (types[in.b] == BC_TYPE_UNKNOWN)
        goto trace_unknown_operand;
      types[in.a] = BC_TYPE_BOOL;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_CALL_NATIVE:
      if (in.imm >= program->native_count) {
        bc_errorf(error, program, i, in.op, "native index %u out of range",
                  in.imm);
        ok = false;
        break;
      }
      if (in.c < program->natives[in.imm].min_arity ||
          in.c > program->natives[in.imm].max_arity) {
        bc_errorf(error, program, i, in.op,
                  "native arity %u outside accepted range", in.c);
        ok = false;
        break;
      }
      for (uint16_t r = 0; r < in.c; r++)
        if ((size_t)in.b + r >= program->register_count ||
            types[in.b + r] == BC_TYPE_UNKNOWN)
          goto trace_unknown_operand;
      types[in.a] = program->natives[in.imm].return_type;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_MAKE_CLOSURE:
      types[in.a] = BC_TYPE_CLOSURE;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_CALL:
      if (types[in.b] != BC_TYPE_CLOSURE && types[in.b] != BC_TYPE_ANY)
        goto trace_type_error;
      types[in.a] = BC_TYPE_ANY;
      trace_reg_type(out, depth + 1, loc_col, in.a, types[in.a]);
      break;
    case BC_OP_TAILCALL:
      if (types[in.a] != BC_TYPE_CLOSURE && types[in.a] != BC_TYPE_ANY)
        goto trace_type_error;
      terminated = true;
      break;

    case BC_OP_BLOCK:
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, in.op,
                  "structured block nesting too deep");
        ok = false;
        break;
      }
      frames[depth++] = (VerifyFrame){FRAME_BLOCK, i, 0};
      break;
    case BC_OP_IF:
      if (types[in.a] != BC_TYPE_BOOL && types[in.a] != BC_TYPE_ANY) {
        bc_errorf(error, program, i, in.op,
                  "if condition register r%u has type %s", in.a,
                  bc_type_name(types[in.a]));
        ok = false;
        break;
      }
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, in.op,
                  "structured block nesting too deep");
        ok = false;
        break;
      }
      frames[depth++] = (VerifyFrame){FRAME_IF, i, 0};
      terminated = false;
      break;
    case BC_OP_ELSE:
      if (!depth || frames[depth - 1].kind != FRAME_IF) {
        bc_errorf(error, program, i, in.op, "else without matching if");
        ok = false;
        break;
      }
      frames[depth - 1].kind = FRAME_ELSE;
      terminated = false;
      break;
    case BC_OP_LOOP:
      if (types[in.a] != BC_TYPE_I64 && types[in.a] != BC_TYPE_ANY) {
        bc_errorf(error, program, i, in.op,
                  "loop count register r%u has type %s", in.a,
                  bc_type_name(types[in.a]));
        ok = false;
        break;
      }
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, in.op,
                  "structured block nesting too deep");
        ok = false;
        break;
      }
      frames[depth++] = (VerifyFrame){FRAME_LOOP, i, in.a};
      terminated = false;
      break;
    case BC_OP_END:
      if (!depth) {
        bc_errorf(error, program, i, in.op, "end without matching block");
        ok = false;
        break;
      }
      depth--;
      terminated = false;
      break;
    case BC_OP_RETURN:
      if (types[in.a] == BC_TYPE_UNKNOWN)
        goto trace_unknown_operand;
      terminated = true;
      break;
    case BC_OP_HALT:
      terminated = true;
      break;
    case BC_OP_COUNT:
      break;
    }
    continue;

  trace_unknown_operand:
    bc_errorf(error, program, i, in.op,
              "instruction %s reads an unknown register type", bc_op_name(op));
    ok = false;
    break;
  trace_type_error:
    bc_errorf(error, program, i, in.op, "type mismatch in %s: r%u=%s r%u=%s",
              bc_op_name(op), in.b, bc_type_name(types[in.b]), in.c,
              bc_type_name(types[in.c]));
    ok = false;
    break;
  }

  if (ok && depth) {
    bc_errorf(error, program, frames[depth - 1].start,
              program->code[frames[depth - 1].start].op,
              "unclosed structured block");
    ok = false;
  }
  if (ok && program->code_count && !terminated) {
    size_t last = program->code_count - 1;
    bc_errorf(error, program, last, program->code[last].op,
              "program does not end in return or halt");
    ok = false;
  }

  print_location_blank(out, loc_col);
  fprintf(out, "└─ ");
  print_status(out, ok);
  fputc('\n', out);
  free(types);
  return ok;
}

static void write_code_section(const BcProgram *program, FILE *out, bool *ok) {
  write_leb_u64(out, program->code_count, ok);
  for (size_t i = 0; i < program->code_count; i++) {
    BcInstr in = program->code[i];
    write_leb_u64(out, in.op, ok);
    write_leb_u64(out, in.a, ok);
    write_leb_u64(out, in.b, ok);
    write_leb_u64(out, in.c, ok);
    write_leb_u64(out, in.imm, ok);
  }
}

static void write_constants_section(const BcProgram *program, FILE *out,
                                    bool *ok) {
  write_leb_u64(out, program->const_count, ok);
  for (size_t i = 0; i < program->const_count; i++) {
    BcValue v = program->constants[i];
    write_leb_u64(out, v.kind, ok);
    switch (v.kind) {
    case BC_VALUE_NIL:
      break;
    case BC_VALUE_BOOL:
      write_leb_u64(out, v.as.boolean ? 1 : 0, ok);
      break;
    case BC_VALUE_I64:
      write_i64(out, v.as.i64, ok);
      break;
    case BC_VALUE_F64:
      write_f64(out, v.as.f64, ok);
      break;
    case BC_VALUE_PTR:
      write_leb_u64(out, 0, ok);
      break;
    case BC_VALUE_CLOSURE:
      write_leb_u64(out, 0, ok);
      *ok = false;
      break;
    }
  }
}

static void write_types_section(const BcProgram *program, FILE *out, bool *ok) {
  write_leb_u64(out, program->register_count, ok);
  for (size_t i = 0; i < program->register_count; i++)
    write_leb_u64(out, program->register_types[i], ok);
}

static void write_debug_section(const BcProgram *program, FILE *out, bool *ok) {
  write_leb_u64(out, program->code_count, ok);
  for (size_t i = 0; i < program->code_count; i++) {
    BcSourceSpan span = bc_span("", 0, 0);
    if (program->debug_mode == BC_DEBUG_FULL_SPANS && program->spans)
      span = program->spans[i];
    else if (program->debug_mode == BC_DEBUG_LINES && program->lines)
      span.line = program->lines[i];
    const char *file = span.file ? span.file : "";
    size_t len = strlen(file);
    write_leb_u64(out, len, ok);
    for (size_t j = 0; j < len; j++)
      write_byte(out, (uint8_t)file[j], ok);
    write_leb_u64(out, span.line, ok);
    write_leb_u64(out, span.column, ok);
  }
}

static void write_deopt_section(const BcProgram *program, FILE *out, bool *ok) {
  write_leb_u64(out, program->deopt_count, ok);
  for (size_t i = 0; i < program->deopt_count; i++) {
    BcDeoptPoint d = program->deopts[i];
    write_leb_u64(out, d.safepoint, ok);
    write_leb_u64(out, d.first_register, ok);
    write_leb_u64(out, d.register_count, ok);
    write_leb_u64(out, d.source_id, ok);
  }
}

static void write_ic_section(const BcProgram *program, FILE *out, bool *ok) {
  write_leb_u64(out, program->inline_cache_count, ok);
  for (size_t i = 0; i < program->inline_cache_count; i++) {
    BcInlineCache ic = program->inline_caches[i];
    write_leb_u64(out, ic.callsite, ok);
    write_leb_u64(out, ic.receiver_type, ok);
    write_leb_u64(out, ic.target, ok);
    write_leb_u64(out, ic.misses, ok);
  }
}

static void write_functions_section(const BcProgram *program, FILE *out,
                                    bool *ok) {
  write_leb_u64(out, program->function_count, ok);
  for (size_t i = 0; i < program->function_count; i++) {
    const BcFunction *function = &program->functions[i];
    const char *name = function->name ? function->name : "";
    size_t name_length = strlen(name);
    write_leb_u64(out, name_length, ok);
    for (size_t j = 0; j < name_length; j++)
      write_byte(out, (uint8_t)name[j], ok);
    write_leb_u64(out, function->entry, ok);
    write_leb_u64(out, function->end, ok);
    write_leb_u64(out, function->register_count, ok);
    write_leb_u64(out, function->parameter_count, ok);
    for (size_t j = 0; j < function->parameter_count; j++)
      write_leb_u64(out, function->parameter_types[j], ok);
    write_leb_u64(out, function->capture_count, ok);
    for (size_t j = 0; j < function->capture_count; j++)
      write_leb_u64(out, function->capture_types[j], ok);
    write_leb_u64(out, function->return_type, ok);
  }
}

bool bc_write_binary(const BcProgram *program, FILE *out, BcError *error) {
  bc_error_clear(error);
  BcError verify_error;
  if (!bc_verify(program, &verify_error)) {
    if (error)
      *error = verify_error;
    return false;
  }
  for (size_t i = 0; i < program->const_count; i++) {
    if (program->constants[i].kind == BC_VALUE_CLOSURE) {
      bc_errorf(error, program, 0, 0,
                "runtime closure constants cannot be serialized");
      return false;
    }
  }

  bool ok = true;
  write_leb_u64(out, BC_MAGIC, &ok);
  write_leb_u64(out, BC_VERSION_MAJOR, &ok);
  write_leb_u64(out, BC_VERSION_MINOR, &ok);
  write_leb_u64(out, 7, &ok);
  if (!write_section(program, out, BC_SECTION_CODE, write_code_section, error))
    return false;
  if (!write_section(program, out, BC_SECTION_CONSTANTS,
                     write_constants_section, error))
    return false;
  if (!write_section(program, out, BC_SECTION_TYPES, write_types_section,
                     error))
    return false;
  if (!write_section(program, out, BC_SECTION_DEBUG, write_debug_section,
                     error))
    return false;
  if (!write_section(program, out, BC_SECTION_DEOPT, write_deopt_section,
                     error))
    return false;
  if (!write_section(program, out, BC_SECTION_IC, write_ic_section, error))
    return false;
  if (!write_section(program, out, BC_SECTION_FUNCTIONS,
                     write_functions_section, error))
    return false;
  if (!ok) {
    bc_errorf(error, program, 0, 0,
              "bytecode contains a runtime closure constant that cannot be "
              "serialized");
    return false;
  }
  if (!ok) {
    bc_errorf(error, program, 0, 0, "failed writing bytecode header");
    return false;
  }
  return true;
}

static void bc_binary_error(BcError *error, const char *message) {
  if (!error)
    return;
  bc_error_clear(error);
  snprintf(error->message, sizeof(error->message), "%s", message);
}

bool bc_read_binary_info(FILE *in, BcBinaryInfo *info, BcError *error) {
  bc_error_clear(error);
  if (!in || !info) {
    bc_binary_error(error, "bytecode binary info requires input and output");
    return false;
  }
  memset(info, 0, sizeof(*info));

  uint64_t magic = 0, major = 0, minor = 0, sections = 0;
  if (!read_leb_u64(in, &magic) || !read_leb_u64(in, &major) ||
      !read_leb_u64(in, &minor) || !read_leb_u64(in, &sections)) {
    bc_binary_error(error, "truncated bytecode binary header");
    return false;
  }
  if (magic != BC_MAGIC) {
    bc_binary_error(error, "invalid bytecode magic");
    return false;
  }

  info->major = (uint32_t)major;
  info->minor = (uint32_t)minor;
  info->section_count = sections;

  for (uint64_t i = 0; i < sections; i++) {
    uint64_t id = 0, size = 0;
    if (!read_leb_u64(in, &id) || !read_leb_u64(in, &size)) {
      bc_binary_error(error, "truncated bytecode section header");
      return false;
    }
    bool known = id <= UINT32_MAX && section_is_known((uint32_t)id);
    if (!known)
      info->unknown_section_count++;
    info->total_payload_bytes += size;
    if (info->stored_section_count <
        sizeof(info->sections) / sizeof(info->sections[0])) {
      BcSectionInfo *slot = &info->sections[info->stored_section_count++];
      slot->id = id <= UINT32_MAX ? (uint32_t)id : BC_SECTION_UNKNOWN;
      slot->size = size;
      slot->known = known;
    }
    if (!skip_bytes(in, size)) {
      bc_binary_error(error, "truncated bytecode section payload");
      return false;
    }
  }
  return true;
}

bool bc_dump_binary_sections(FILE *in, FILE *out, BcError *error) {
  if (!out)
    out = stdout;
  BcBinaryInfo info;
  if (!bc_read_binary_info(in, &info, error))
    return false;
  fprintf(out, "== bytecode sections v%u.%u ==\n", info.major, info.minor);
  fprintf(out, "sections=%" PRIu64 " payload=%" PRIu64 " unknown=%" PRIu64 "\n",
          info.section_count, info.total_payload_bytes,
          info.unknown_section_count);
  for (size_t i = 0; i < info.stored_section_count; i++) {
    BcSectionInfo section = info.sections[i];
    fprintf(out, "section %u %-12s size=%" PRIu64 "%s\n", section.id,
            section_name(section.id), section.size,
            section.known ? "" : " skipped");
  }
  if (info.stored_section_count < info.section_count)
    fprintf(out, "... %" PRIu64 " more section(s) not shown\n",
            info.section_count - (uint64_t)info.stored_section_count);
  return true;
}

BcOptimizeOptions bc_optimize_options_default(void) {
  BcOptimizeOptions options;
  options.fold_constants = true;
  options.remove_self_moves = true;
  options.compact_nops = true;
  options.verify_after = true;
  return options;
}

static void clear_const_facts(ConstFact *facts, size_t count) {
  for (size_t i = 0; i < count; i++)
    facts[i].known = false;
}

static void set_const_fact(ConstFact *facts, size_t count, uint16_t reg,
                           BcValue value) {
  if ((size_t)reg >= count)
    return;
  facts[reg].known = true;
  facts[reg].value = value;
}

static void clear_const_fact(ConstFact *facts, size_t count, uint16_t reg) {
  if ((size_t)reg < count)
    facts[reg].known = false;
}

static bool get_const_fact(const ConstFact *facts, size_t count, uint16_t reg,
                           BcValue *value) {
  if ((size_t)reg >= count || !facts[reg].known)
    return false;
  *value = facts[reg].value;
  return true;
}

bool bc_optimize_program(BcProgram *program, const BcOptimizeOptions *options,
                         BcOptimizeReport *report, BcError *error) {
  bc_error_clear(error);
  if (!program) {
    bc_errorf(error, program, 0, 0, "bytecode optimizer requires a program");
    return false;
  }
  BcOptimizeOptions local = options ? *options : bc_optimize_options_default();
  BcOptimizeReport r = {0};
  r.before_instructions = program->code_count;

  BcError verify_error;
  if (!bc_verify(program, &verify_error)) {
    if (error)
      *error = verify_error;
    if (report)
      *report = r;
    return false;
  }

  ConstFact *facts = calloc(
      program->register_count ? program->register_count : 1, sizeof(facts[0]));
  if (!facts)
    bc_die_oom(program->register_count * sizeof(facts[0]));

  size_t next_function = 0;
  for (size_t i = 0; i < program->code_count; i++) {
    if (next_function < program->function_count &&
        i == program->functions[next_function].entry) {
      clear_const_facts(facts, program->register_count);
      next_function++;
    }
    BcInstr *in = &program->code[i];
    BcValue left, right, folded;
    switch ((BcOp)in->op) {
    case BC_OP_CONST:
      if (in->imm < program->const_count) {
        if (local.fold_constants &&
            get_const_fact(facts, program->register_count, in->a, &left) &&
            value_equal(left, program->constants[in->imm])) {
          in->op = BC_OP_NOP;
          r.nops_removed++;
        } else {
          set_const_fact(facts, program->register_count, in->a,
                         program->constants[in->imm]);
        }
      }
      break;
    case BC_OP_NIL:
      set_const_fact(facts, program->register_count, in->a, bc_value_nil());
      break;
    case BC_OP_BOOL:
      set_const_fact(facts, program->register_count, in->a,
                     bc_value_bool(in->imm != 0));
      break;
    case BC_OP_MOV:
      if (local.remove_self_moves && in->a == in->b) {
        in->op = BC_OP_NOP;
        r.moves_eliminated++;
        r.nops_removed++;
        break;
      }
      if (get_const_fact(facts, program->register_count, in->b, &left))
        set_const_fact(facts, program->register_count, in->a, left);
      else
        clear_const_fact(facts, program->register_count, in->a);
      break;
    case BC_OP_ADD:
    case BC_OP_SUB:
    case BC_OP_MUL:
    case BC_OP_DIV:
    case BC_OP_MOD:
    case BC_OP_EQ:
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE: {
      bool have_inputs =
          get_const_fact(facts, program->register_count, in->b, &left) &&
          get_const_fact(facts, program->register_count, in->c, &right);
      if (local.fold_constants && have_inputs &&
          (in->op == BC_OP_DIV || in->op == BC_OP_MOD) &&
          left.kind == BC_VALUE_I64 && right.kind == BC_VALUE_I64) {
        const char *message = i64_divmod_error(left.as.i64, right.as.i64);
        if (message) {
          bc_errorf(error, program, i, in->op, "%s", message);
          free(facts);
          if (report)
            *report = r;
          return false;
        }
      }
      if (local.fold_constants && have_inputs &&
          value_i64_binary((BcOp)in->op, left, right, &folded)) {
        uint32_t constant;
        if (!bc_program_add_const(program, folded, &constant, error)) {
          free(facts);
          if (report)
            *report = r;
          return false;
        }
        r.constants_added++;
        in->op = BC_OP_CONST;
        in->b = 0;
        in->c = 0;
        in->imm = constant;
        set_const_fact(facts, program->register_count, in->a, folded);
        r.constants_folded++;
      } else {
        clear_const_fact(facts, program->register_count, in->a);
      }
      break;
    }
    case BC_OP_NEG:
      if (local.fold_constants &&
          get_const_fact(facts, program->register_count, in->b, &left) &&
          left.kind == BC_VALUE_I64) {
        folded = bc_value_i64(-left.as.i64);
        uint32_t constant;
        if (!bc_program_add_const(program, folded, &constant, error)) {
          free(facts);
          if (report)
            *report = r;
          return false;
        }
        r.constants_added++;
        in->op = BC_OP_CONST;
        in->b = 0;
        in->c = 0;
        in->imm = constant;
        set_const_fact(facts, program->register_count, in->a, folded);
        r.constants_folded++;
      } else {
        clear_const_fact(facts, program->register_count, in->a);
      }
      break;
    case BC_OP_NOT:
      if (local.fold_constants &&
          get_const_fact(facts, program->register_count, in->b, &left)) {
        folded = bc_value_bool(!bc_value_truthy(left));
        uint32_t constant;
        if (!bc_program_add_const(program, folded, &constant, error)) {
          free(facts);
          if (report)
            *report = r;
          return false;
        }
        r.constants_added++;
        in->op = BC_OP_CONST;
        in->b = 0;
        in->c = 0;
        in->imm = constant;
        set_const_fact(facts, program->register_count, in->a, folded);
        r.constants_folded++;
      } else {
        clear_const_fact(facts, program->register_count, in->a);
      }
      break;
    case BC_OP_CALL_NATIVE:
    case BC_OP_MAKE_CLOSURE:
    case BC_OP_CALL:
      clear_const_fact(facts, program->register_count, in->a);
      break;
    case BC_OP_TAILCALL:
      break;
    case BC_OP_BLOCK:
    case BC_OP_IF:
    case BC_OP_ELSE:
    case BC_OP_LOOP:
    case BC_OP_END:
      clear_const_facts(facts, program->register_count);
      break;
    case BC_OP_RETURN:
    case BC_OP_HALT:
    case BC_OP_COUNT:
      break;
    case BC_OP_NOP:
      if (local.compact_nops)
        r.nops_removed++;
      break;
    }
  }
  free(facts);

  if (local.compact_nops && r.nops_removed) {
    size_t *offsets =
        bc_realloc_array(NULL, program->code_count + 1, sizeof(offsets[0]));
    size_t out = 0;
    for (size_t i = 0; i < program->code_count; i++) {
      offsets[i] = out;
      if (program->code[i].op == BC_OP_NOP)
        continue;
      if (out != i) {
        program->code[out] = program->code[i];
        if (program->debug_mode == BC_DEBUG_FULL_SPANS && program->spans)
          program->spans[out] = program->spans[i];
        else if (program->debug_mode == BC_DEBUG_LINES && program->lines)
          program->lines[out] = program->lines[i];
      }
      out++;
    }
    offsets[program->code_count] = out;
    for (size_t i = 0; i < program->function_count; i++) {
      program->functions[i].entry =
          (uint32_t)offsets[program->functions[i].entry];
      program->functions[i].end = (uint32_t)offsets[program->functions[i].end];
    }
    for (size_t i = 0; i < program->inline_cache_count; i++) {
      uint32_t callsite = program->inline_caches[i].callsite;
      if (callsite < program->code_count)
        program->inline_caches[i].callsite = (uint32_t)offsets[callsite];
    }
    for (size_t i = 0; i < program->deopt_count; i++) {
      uint32_t safepoint = program->deopts[i].safepoint;
      if (safepoint < program->code_count)
        program->deopts[i].safepoint = (uint32_t)offsets[safepoint];
    }
    free(offsets);
    program->code_count = out;
  }

  r.after_instructions = program->code_count;
  if (local.verify_after && !bc_verify(program, &verify_error)) {
    if (error)
      *error = verify_error;
    if (report)
      *report = r;
    return false;
  }
  if (report)
    *report = r;
  return true;
}

static void print_optimize_instr_row(FILE *out, size_t i, BcInstr in,
                                     BcSourceSpan span) {
  fprintf(out, "%s│   ├─ %s", BC_CLR_GRAY, BC_CLR_RESET);
  print_dim(out, "%04zu ", i);
  print_padded_op(out, (BcOp)in.op, 14);
  fprintf(out, "r%u r%u r%u %simm=%u%s", in.a, in.b, in.c, BC_CLR_MAGENTA,
          in.imm, BC_CLR_RESET);
  if (span.line)
    fprintf(out, "%s @ %u:%u%s", BC_CLR_GREEN, span.line, span.column,
            BC_CLR_RESET);
  fputc('\n', out);
}

bool bc_optimize_trace(BcProgram *program, const BcOptimizeOptions *options,
                       BcOptimizeReport *report, FILE *out, BcError *error) {
  if (!out)
    out = stderr;
  const char *name = program && program->name ? program->name : "<bytecode>";
  fprintf(out, "%sBytecode optimize %s%s\n", BC_CLR_BOLD_CYAN, name,
          BC_CLR_RESET);
  if (!program) {
    bc_errorf(error, program, 0, 0, "bytecode optimizer requires a program");
    fprintf(out, "%s└─ %s", BC_CLR_GRAY, BC_CLR_RESET);
    print_status(out, false);
    fprintf(out, " null program\n");
    return false;
  }

  BcOptimizeOptions local = options ? *options : bc_optimize_options_default();
  BcOptimizeReport r = {0};
  size_t before = program->code_count;
  fprintf(out, "%s├─ %sbefore\n", BC_CLR_GRAY, BC_CLR_RESET);
  for (size_t i = 0; i < program->code_count; i++) {
    print_optimize_instr_row(out, i, program->code[i], instr_span(program, i));
  }

  bool ok = bc_optimize_program(program, &local, &r, error);
  fprintf(out, "%s├─ %spasses\n", BC_CLR_GRAY, BC_CLR_RESET);
  fprintf(out, "%s│   ├─ %sconstant folds: %zu\n", BC_CLR_GRAY, BC_CLR_RESET,
          r.constants_folded);
  fprintf(out, "%s│   ├─ %sdead/self moves: %zu\n", BC_CLR_GRAY, BC_CLR_RESET,
          r.moves_eliminated);
  fprintf(out, "%s│   ├─ %snops removed: %zu\n", BC_CLR_GRAY, BC_CLR_RESET,
          r.nops_removed);
  fprintf(out, "%s│   └─ %sconstants added: %zu\n", BC_CLR_GRAY, BC_CLR_RESET,
          r.constants_added);
  fprintf(out, "%s├─ %sinstructions %zu -> %zu\n", BC_CLR_GRAY, BC_CLR_RESET,
          before, program->code_count);
  fprintf(out, "%s├─ %safter\n", BC_CLR_GRAY, BC_CLR_RESET);
  for (size_t i = 0; i < program->code_count; i++) {
    print_optimize_instr_row(out, i, program->code[i], bc_span(NULL, 0, 0));
  }

  fprintf(out, "%s└─ %s", BC_CLR_GRAY, BC_CLR_RESET);
  print_status(out, ok);
  fputc('\n', out);
  if (report)
    *report = r;
  return ok;
}

BcJitOptions bc_jit_options_default(void) {
  BcJitOptions options;
  options.tier = BC_JIT_BASELINE_TEMPLATE;
  options.enable_inline_caches = true;
  options.require_deopt_maps = true;
  options.trace = false;
  return options;
}

static bool bc_jit_check_divmod(const BcProgram *program, BcError *error) {
  size_t count = program->register_count ? program->register_count : 1;
  ConstFact *facts = calloc(count, sizeof(facts[0]));
  if (!facts)
    bc_die_oom(count * sizeof(facts[0]));

  for (size_t i = 0; i < program->code_count; i++) {
    BcInstr in = program->code[i];
    BcValue result;
    switch ((BcOp)in.op) {
    case BC_OP_CONST:
      if (program->constants[in.imm].kind == BC_VALUE_I64) {
        set_const_fact(facts, count, in.a, program->constants[in.imm]);
      } else {
        clear_const_fact(facts, count, in.a);
      }
      break;
    case BC_OP_MOV:
      if (get_const_fact(facts, count, in.b, &result))
        set_const_fact(facts, count, in.a, result);
      else
        clear_const_fact(facts, count, in.a);
      break;
    case BC_OP_DIV:
    case BC_OP_MOD: {
      BcValue dividend, divisor;
      if (!get_const_fact(facts, count, in.b, &dividend) ||
          !get_const_fact(facts, count, in.c, &divisor)) {
        bc_errorf(error, program, i, in.op,
                  "baseline JIT requires statically known safe operands for %s",
                  bc_op_name((BcOp)in.op));
        free(facts);
        return false;
      }
      const char *message = i64_divmod_error(dividend.as.i64, divisor.as.i64);
      if (message) {
        bc_errorf(error, program, i, in.op, "%s", message);
        free(facts);
        return false;
      }
      if (value_i64_binary((BcOp)in.op, dividend, divisor, &result))
        set_const_fact(facts, count, in.a, result);
      else
        clear_const_fact(facts, count, in.a);
      break;
    }
    case BC_OP_NIL:
    case BC_OP_BOOL:
    case BC_OP_ADD:
    case BC_OP_SUB:
    case BC_OP_MUL:
    case BC_OP_NEG:
    case BC_OP_EQ:
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE:
    case BC_OP_NOT:
      clear_const_fact(facts, count, in.a);
      break;
    case BC_OP_NOP:
    case BC_OP_BLOCK:
    case BC_OP_IF:
    case BC_OP_ELSE:
    case BC_OP_LOOP:
    case BC_OP_END:
    case BC_OP_RETURN:
    case BC_OP_HALT:
    case BC_OP_CALL_NATIVE:
    case BC_OP_MAKE_CLOSURE:
    case BC_OP_CALL:
    case BC_OP_TAILCALL:
    case BC_OP_COUNT:
      break;
    }
  }
  free(facts);
  return true;
}

bool bc_jit_compile_baseline(const BcProgram *program,
                             const BcJitOptions *options,
                             BcJitArtifact *artifact, BcError *error) {
  if (artifact)
    memset(artifact, 0, sizeof(*artifact));
  if (artifact && options)
    artifact->tier = options->tier;

  BcError verify_error;
  if (!bc_verify(program, &verify_error)) {
    if (error)
      *error = verify_error;
    return false;
  }
  if (program->function_count) {
    bc_errorf(error, program, program->functions[0].entry, 0,
              "baseline JIT does not support bytecode function descriptors");
    return false;
  }

#if !BC_HAS_X64_JIT
  bc_errorf(error, program, 0, 0,
            "baseline JIT is not available on this host architecture");
  return false;
#else
  if (!artifact) {
    bc_errorf(error, program, 0, 0, "baseline JIT requires an output artifact");
    return false;
  }
  if (!bc_jit_check_divmod(program, error))
    return false;

  BcType *types = calloc(program->register_count ? program->register_count : 1,
                         sizeof(BcType));
  if (!types)
    bc_die_oom(program->register_count * sizeof(BcType));
  CodeBuf cb = {0};
  bool returned = false;

  size_t frame_bytes =
      program->register_count ? program->register_count * 8 : 8;
  frame_bytes = (frame_bytes + 15u) & ~(size_t)15u;

  cb_emit_u8(&cb, 0x55); /* push rbp */
  cb_emit_u8(&cb, 0x48);
  cb_emit_u8(&cb, 0x89);
  cb_emit_u8(&cb, 0xe5); /* mov rbp,rsp */
  x64_emit_probed_stack_alloc(&cb, frame_bytes);

  for (size_t i = 0; i < program->code_count; i++) {
    BcInstr in = program->code[i];
    switch ((BcOp)in.op) {
    case BC_OP_NOP:
    case BC_OP_BLOCK:
    case BC_OP_END:
      break;
    case BC_OP_CONST:
      if (program->constants[in.imm].kind != BC_VALUE_I64 &&
          program->constants[in.imm].kind != BC_VALUE_BOOL &&
          program->constants[in.imm].kind != BC_VALUE_NIL) {
        bc_errorf(error, program, i, in.op,
                  "baseline JIT supports only I64/Bool/Nil constants");
        free(types);
        free(cb.data);
        return false;
      }
      types[in.a] = bc_type_of_value(program->constants[in.imm]);
      if (program->constants[in.imm].kind == BC_VALUE_BOOL)
        x64_mov_rax_imm64(&cb, program->constants[in.imm].as.boolean ? 1 : 0);
      else if (program->constants[in.imm].kind == BC_VALUE_NIL)
        x64_mov_rax_imm64(&cb, 0);
      else
        x64_mov_rax_imm64(&cb, program->constants[in.imm].as.i64);
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_NIL:
      types[in.a] = BC_TYPE_NIL;
      x64_mov_rax_imm64(&cb, 0);
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_BOOL:
      types[in.a] = BC_TYPE_BOOL;
      x64_mov_rax_imm64(&cb, in.imm ? 1 : 0);
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_MOV:
      types[in.a] = types[in.b];
      x64_mov_rax_slot(&cb, in.b);
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_ADD:
      types[in.a] = numeric_result(types[in.b], types[in.c]);
      x64_mov_rax_slot(&cb, in.b);
      x64_binop_slot(&cb, 0x03, in.c); /* add rax, mem */
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_SUB:
      types[in.a] = numeric_result(types[in.b], types[in.c]);
      x64_mov_rax_slot(&cb, in.b);
      x64_binop_slot(&cb, 0x2b, in.c); /* sub rax, mem */
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_MUL:
      types[in.a] = numeric_result(types[in.b], types[in.c]);
      x64_mov_rax_slot(&cb, in.b);
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0x0f);
      cb_emit_u8(&cb, 0xaf);
      cb_emit_u8(&cb, 0x85);
      cb_emit_i32(&cb, reg_slot(in.c)); /* imul rax, mem */
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_DIV:
    case BC_OP_MOD:
      types[in.a] = BC_TYPE_I64;
      x64_mov_rax_slot(&cb, in.b);
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0x99); /* cqo */
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0xf7);
      cb_emit_u8(&cb, 0xbd);
      cb_emit_i32(&cb, reg_slot(in.c)); /* idiv qword [rbp+disp] */
      if (in.op == BC_OP_MOD) {
        cb_emit_u8(&cb, 0x48);
        cb_emit_u8(&cb, 0x89);
        cb_emit_u8(&cb, 0xd0); /* mov rax,rdx */
      }
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_NEG:
      types[in.a] = types[in.b];
      x64_mov_rax_slot(&cb, in.b);
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0xf7);
      cb_emit_u8(&cb, 0xd8); /* neg rax */
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_EQ:
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE: {
      types[in.a] = BC_TYPE_BOOL;
      x64_mov_rax_slot(&cb, in.b);
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0x3b);
      cb_emit_u8(&cb, 0x85);
      cb_emit_i32(&cb, reg_slot(in.c)); /* cmp rax, mem */
      uint8_t cc = in.op == BC_OP_EQ   ? 0x94
                   : in.op == BC_OP_LT ? 0x9c
                   : in.op == BC_OP_LE ? 0x9e
                   : in.op == BC_OP_GT ? 0x9f
                                       : 0x9d;
      cb_emit_u8(&cb, 0x0f);
      cb_emit_u8(&cb, cc);
      cb_emit_u8(&cb, 0xc0); /* setcc al */
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0x0f);
      cb_emit_u8(&cb, 0xb6);
      cb_emit_u8(&cb, 0xc0); /* movzx rax,al */
      x64_mov_slot_rax(&cb, in.a);
      break;
    }
    case BC_OP_NOT:
      types[in.a] = BC_TYPE_BOOL;
      x64_mov_rax_slot(&cb, in.b);
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0x83);
      cb_emit_u8(&cb, 0xf8);
      cb_emit_u8(&cb, 0x00); /* cmp rax,0 */
      cb_emit_u8(&cb, 0x0f);
      cb_emit_u8(&cb, 0x94);
      cb_emit_u8(&cb, 0xc0); /* sete al */
      cb_emit_u8(&cb, 0x48);
      cb_emit_u8(&cb, 0x0f);
      cb_emit_u8(&cb, 0xb6);
      cb_emit_u8(&cb, 0xc0);
      x64_mov_slot_rax(&cb, in.a);
      break;
    case BC_OP_RETURN:
      if (types[in.a] != BC_TYPE_I64 && types[in.a] != BC_TYPE_BOOL &&
          types[in.a] != BC_TYPE_NIL) {
        bc_errorf(error, program, i, in.op,
                  "baseline JIT can return only I64/Bool/Nil values");
        free(types);
        free(cb.data);
        return false;
      }
      x64_mov_rax_slot(&cb, in.a);
      cb_emit_u8(&cb, 0xc9); /* leave */
      cb_emit_u8(&cb, 0xc3); /* ret */
      returned = true;
      break;
    case BC_OP_IF:
    case BC_OP_ELSE:
    case BC_OP_LOOP:
    case BC_OP_CALL_NATIVE:
    case BC_OP_MAKE_CLOSURE:
    case BC_OP_CALL:
    case BC_OP_TAILCALL:
    case BC_OP_HALT:
    case BC_OP_COUNT:
      bc_errorf(error, program, i, in.op,
                "baseline JIT supports straight-line I64 bytecode only; "
                "unsupported %s",
                bc_op_name((BcOp)in.op));
      free(types);
      free(cb.data);
      return false;
    }
  }

  if (!returned) {
    bc_errorf(error, program, 0, 0, "baseline JIT program has no return");
    free(types);
    free(cb.data);
    return false;
  }

  size_t page = (size_t)sysconf(_SC_PAGESIZE);
  size_t alloc_size = (cb.count + page - 1u) & ~(page - 1u);
  void *mem = mmap(NULL, alloc_size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (mem == MAP_FAILED) {
    bc_errorf(error, program, 0, 0, "baseline JIT mmap failed");
    free(types);
    free(cb.data);
    return false;
  }
  memcpy(mem, cb.data, cb.count);
  if (mprotect(mem, alloc_size, PROT_READ | PROT_EXEC) != 0) {
    munmap(mem, alloc_size);
    bc_errorf(error, program, 0, 0, "baseline JIT mprotect failed");
    free(types);
    free(cb.data);
    return false;
  }

  artifact->entry = mem;
  artifact->code = mem;
  artifact->code_size = alloc_size;
  artifact->tier = options ? options->tier : BC_JIT_BASELINE_TEMPLATE;
  free(types);
  free(cb.data);
  return true;
#endif
}

void bc_jit_artifact_free(BcJitArtifact *artifact) {
  if (!artifact)
    return;
#if BC_HAS_X64_JIT
  if (artifact->code && artifact->code_size) {
    munmap(artifact->code, artifact->code_size);
    memset(artifact, 0, sizeof(*artifact));
    return;
  }
#endif
  free(artifact->code);
  memset(artifact, 0, sizeof(*artifact));
}

BcTierPlan bc_tier_plan_default(void) {
  BcTierPlan plan;
  plan.call_hot_threshold = 100;
  plan.loop_hot_threshold = 32;
  plan.enable_baseline_jit = true;
  plan.enable_optimizing_jit = true;
  plan.enable_osr = true;
  return plan;
}

bool bc_tier_plan_trace(const BcProgram *program, const BcTierPlan *plan,
                        FILE *out, BcError *error) {
  if (!out)
    out = stderr;
  BcTierPlan local = plan ? *plan : bc_tier_plan_default();
  BcError verify_error;
  if (!bc_verify(program, &verify_error)) {
    if (error)
      *error = verify_error;
    fprintf(out, "%sTier plan %s%s\n%s└─ %s", BC_CLR_BOLD_CYAN,
            program->name ? program->name : "<bytecode>", BC_CLR_RESET,
            BC_CLR_GRAY, BC_CLR_RESET);
    print_status(out, false);
    fprintf(out, " verify: %s\n", verify_error.message);
    return false;
  }

  fprintf(out, "%sTier plan %s%s\n", BC_CLR_BOLD_CYAN,
          program->name ? program->name : "<bytecode>", BC_CLR_RESET);
  fprintf(out, "%s├─ %sbaseline template JIT: %s\n", BC_CLR_GRAY, BC_CLR_RESET,
          local.enable_baseline_jit ? "enabled" : "disabled");
  fprintf(out, "%s├─ %soptimizing JIT: %s\n", BC_CLR_GRAY, BC_CLR_RESET,
          local.enable_optimizing_jit ? "enabled" : "disabled");
  fprintf(out, "%s├─ %shotness call=%u loop=%u\n", BC_CLR_GRAY, BC_CLR_RESET,
          local.call_hot_threshold, local.loop_hot_threshold);
  fprintf(out, "%s├─ %sOSR: %s\n", BC_CLR_GRAY, BC_CLR_RESET,
          local.enable_osr ? "enabled" : "disabled");
  for (size_t i = 0; i < program->code_count; i++) {
    if (program->code[i].op == BC_OP_LOOP) {
      fprintf(out, "%s│   ├─ %sOSR safepoint @%zu loop register r%u\n",
              BC_CLR_GRAY, BC_CLR_RESET, i, program->code[i].a);
      for (size_t d = 0; d < program->deopt_count; d++) {
        BcDeoptPoint dp = program->deopts[d];
        if (dp.safepoint == i && dp.register_count > 0) {
          uint32_t last = dp.first_register + dp.register_count - 1;
          fprintf(out, "%s│   │   ├─ %sdeopt registers r%u..r%u source=%u\n",
                  BC_CLR_GRAY, BC_CLR_RESET, dp.first_register, last,
                  dp.source_id);
        }
      }
    }
  }
  fprintf(out, "%s└─ %s", BC_CLR_GRAY, BC_CLR_RESET);
  print_status(out, true);
  fputc('\n', out);
  return true;
}

void bc_vm_init(BcVM *vm) {
  memset(vm, 0, sizeof(*vm));
  vm->trace_out = stderr;
}

void bc_vm_free(BcVM *vm) {
  if (!vm)
    return;
  free(vm->register_storage);
  free(vm->control_targets);
  free(vm->call_frames);
  free(vm->loop_frames);
  BcProgramTargets *targets = vm->program_targets;
  for (size_t i = 0; i < vm->program_target_storage_count; i++)
    if (!targets[i].is_root)
      free(targets[i].targets);
  free(targets);
  free(vm->call_values);
  BcOwnedClosure *closure = vm->closure_allocations;
  while (closure) {
    BcOwnedClosure *next = closure->next;
    free(closure);
    closure = next;
  }
  memset(vm, 0, sizeof(*vm));
}

typedef struct {
  BcOp op;
  size_t start;
  size_t else_index;
} ControlFrame;

static bool bc_build_control_targets(const BcProgram *program, size_t *targets,
                                     BcError *error) {
  for (size_t i = 0; i < program->code_count; i++)
    targets[i] = SIZE_MAX;

  ControlFrame frames[BC_STRUCTURED_DEPTH_MAX];
  size_t depth = 0;
  for (size_t i = 0; i < program->code_count; i++) {
    BcOp op = (BcOp)program->code[i].op;
    if (op == BC_OP_IF || op == BC_OP_BLOCK || op == BC_OP_LOOP) {
      if (depth == BC_STRUCTURED_DEPTH_MAX) {
        bc_errorf(error, program, i, op,
                  "structured target nesting exceeds verified limit");
        return false;
      }
      frames[depth++] = (ControlFrame){op, i, SIZE_MAX};
    } else if (op == BC_OP_ELSE) {
      if (!depth || frames[depth - 1].op != BC_OP_IF) {
        bc_errorf(error, program, i, op, "else without matching if");
        return false;
      }
      frames[depth - 1].else_index = i;
    } else if (op == BC_OP_END) {
      if (!depth) {
        bc_errorf(error, program, i, op, "end without matching block");
        return false;
      }
      ControlFrame frame = frames[--depth];
      if (frame.op == BC_OP_LOOP) {
        targets[frame.start] = i;
        targets[i] = frame.start;
      } else if (frame.op == BC_OP_IF) {
        targets[frame.start] =
            frame.else_index == SIZE_MAX ? i : frame.else_index;
        if (frame.else_index != SIZE_MAX)
          targets[frame.else_index] = i;
      }
    }
  }
  if (depth != 0) {
    bc_errorf(error, program, program->code_count, BC_OP_END,
              "unclosed structured control target");
    return false;
  }
  return true;
}

static size_t *bc_vm_targets_for(BcVM *vm, const BcProgram *program,
                                 bool is_root, BcError *error) {
  BcProgramTargets *entries = vm->program_targets;
  for (size_t i = 0; i < vm->program_target_count; i++) {
    if (entries[i].program == program)
      return entries[i].targets;
  }
  if (vm->program_target_count == vm->program_target_capacity) {
    size_t old_capacity = vm->program_target_capacity;
    size_t capacity = old_capacity ? old_capacity * 2 : 4;
    if (capacity < vm->program_target_capacity ||
        capacity > SIZE_MAX / sizeof(entries[0]))
      bc_die_oom(SIZE_MAX);
    entries = bc_realloc_array(entries, capacity, sizeof(entries[0]));
    memset(entries + old_capacity, 0,
           (capacity - old_capacity) * sizeof(entries[0]));
    vm->program_targets = entries;
    vm->program_target_capacity = capacity;
  }

  BcError verify_error;
  if (!bc_verify(program, &verify_error)) {
    if (error)
      *error = verify_error;
    return NULL;
  }
  BcProgramTargets *entry = &entries[vm->program_target_count];
  bool new_entry = vm->program_target_count >= vm->program_target_storage_count;
  if (is_root) {
    entry->targets = vm->control_targets;
    entry->target_capacity = vm->control_target_capacity;
    entry->is_root = true;
  } else if (new_entry) {
    entry->is_root = false;
  }
  if (program->code_count > entry->target_capacity) {
    entry->targets = bc_realloc_array(entry->targets, program->code_count,
                                      sizeof(entry->targets[0]));
    entry->target_capacity = program->code_count;
    if (is_root) {
      vm->control_targets = entry->targets;
      vm->control_target_capacity = entry->target_capacity;
    }
  }
  if (!bc_build_control_targets(program, entry->targets, error))
    return NULL;
  entry->program = program;
  vm->program_target_count++;
  if (new_entry)
    vm->program_target_storage_count++;
  return entry->targets;
}

bool bc_vm_run(BcVM *vm, const BcProgram *program, BcValue *result,
               BcError *error) {
  bc_error_clear(error);
  if (!vm || !program) {
    bc_errorf(error, program, 0, 0,
              "bytecode execution requires a VM and program");
    return false;
  }
  if (vm->call_frame_count) {
    bc_errorf(error, program, 0, 0, "bytecode VM execution is not reentrant");
    return false;
  }
  vm->program_target_count = 0;
  size_t root_register_count = program->register_count;
  const BcFunction *root_function = NULL;
  size_t root_ip = 0, root_end = program->code_count;
  if (program->function_count) {
    root_function = &program->functions[0];
    if (root_function->parameter_count || root_function->capture_count) {
      bc_errorf(error, program, root_function->entry, 0,
                "entry function cannot require parameters or captures");
      return false;
    }
    root_ip = root_function->entry;
    root_end = root_function->end;
    root_register_count = root_function->register_count;
  }
  size_t *root_targets = bc_vm_targets_for(vm, program, true, error);
  if (!root_targets)
    return false;
  if (vm->register_storage_capacity < root_register_count) {
    vm->register_storage =
        bc_realloc_array(vm->register_storage, root_register_count,
                         sizeof(vm->register_storage[0]));
    vm->register_storage_capacity = root_register_count;
  }
  vm->registers = vm->register_storage;
  vm->register_count = root_register_count;
  for (size_t i = 0; i < root_register_count; i++)
    vm->registers[i] = bc_value_nil();

  BcCallFrame *frames = vm->call_frames;
  if (!vm->call_frame_capacity) {
    vm->call_frames = bc_realloc_array(NULL, 8, sizeof(frames[0]));
    vm->call_frame_capacity = 8;
    frames = vm->call_frames;
  }
  vm->call_frame_count = 1;
  frames[0] = (BcCallFrame){program,
                            root_function,
                            root_ip,
                            root_end,
                            0,
                            root_register_count,
                            0,
                            0,
                            BC_TYPE_UNKNOWN,
                            root_targets,
                            false};
  LoopFrame *loop_stack = vm->loop_frames;
  size_t loop_depth = 0;
  vm->loop_depth = 0;

  while (vm->call_frame_count) {
    frames = vm->call_frames;
    BcCallFrame *frame = &frames[vm->call_frame_count - 1];
    const BcProgram *current = frame->program;
    size_t ip = frame->ip;
    if (ip >= frame->end) {
      bc_errorf(error, current, ip ? ip - 1 : ip, 0,
                "function execution reached its end without return");
      goto runtime_error;
    }
    vm->registers = vm->register_storage + frame->register_base;
    vm->register_count = frame->register_count;
    BcInstr in = current->code[ip];
    BcValue x, y;
    bool advance = true;
    if (vm->trace)
      fprintf(vm->trace_out ? vm->trace_out : stderr, "[bc] %s:%04zu %s\n",
              current->name ? current->name : "<bytecode>", ip,
              bc_op_name((BcOp)in.op));
    switch ((BcOp)in.op) {
    case BC_OP_NOP:
    case BC_OP_BLOCK:
      break;
    case BC_OP_END:
      if (loop_depth > frame->loop_base &&
          loop_stack[loop_depth - 1].end == ip) {
        LoopFrame *loop = &loop_stack[loop_depth - 1];
        int64_t remaining = vm->registers[loop->counter_register].as.i64;
        if (remaining > 0)
          remaining--;
        vm->registers[loop->counter_register] = bc_value_i64(remaining);
        if (remaining > 0) {
          frame->ip = frame->control_targets[ip] + 1;
          advance = false;
        } else {
          loop_depth--;
          vm->loop_depth = loop_depth;
        }
      }
      break;
    case BC_OP_CONST:
      vm->registers[in.a] = current->constants[in.imm];
      break;
    case BC_OP_NIL:
      vm->registers[in.a] = bc_value_nil();
      break;
    case BC_OP_BOOL:
      vm->registers[in.a] = bc_value_bool(in.imm != 0);
      break;
    case BC_OP_MOV:
      vm->registers[in.a] = vm->registers[in.b];
      break;
    case BC_OP_ADD:
    case BC_OP_SUB:
    case BC_OP_MUL:
    case BC_OP_DIV:
    case BC_OP_MOD:
      x = vm->registers[in.b];
      y = vm->registers[in.c];
      if ((x.kind != BC_VALUE_I64 && x.kind != BC_VALUE_F64) ||
          (y.kind != BC_VALUE_I64 && y.kind != BC_VALUE_F64) ||
          (in.op == BC_OP_MOD &&
           (x.kind != BC_VALUE_I64 || y.kind != BC_VALUE_I64))) {
        bc_errorf(error, current, ip, in.op,
                  "numeric instruction received non-numeric operand");
        goto runtime_error;
      }
      if (x.kind == BC_VALUE_I64 && y.kind == BC_VALUE_I64) {
        if (in.op == BC_OP_DIV || in.op == BC_OP_MOD) {
          const char *message = i64_divmod_error(x.as.i64, y.as.i64);
          if (message) {
            bc_errorf(error, current, ip, in.op, "%s", message);
            goto runtime_error;
          }
        }
        if (in.op == BC_OP_ADD)
          vm->registers[in.a] = bc_value_i64(x.as.i64 + y.as.i64);
        else if (in.op == BC_OP_SUB)
          vm->registers[in.a] = bc_value_i64(x.as.i64 - y.as.i64);
        else if (in.op == BC_OP_MUL)
          vm->registers[in.a] = bc_value_i64(x.as.i64 * y.as.i64);
        else if (in.op == BC_OP_DIV)
          vm->registers[in.a] = bc_value_i64(x.as.i64 / y.as.i64);
        else
          vm->registers[in.a] = bc_value_i64(x.as.i64 % y.as.i64);
      } else {
        double a = x.kind == BC_VALUE_I64 ? (double)x.as.i64 : x.as.f64;
        double b = y.kind == BC_VALUE_I64 ? (double)y.as.i64 : y.as.f64;
        if (in.op == BC_OP_ADD)
          vm->registers[in.a] = bc_value_f64(a + b);
        else if (in.op == BC_OP_SUB)
          vm->registers[in.a] = bc_value_f64(a - b);
        else if (in.op == BC_OP_MUL)
          vm->registers[in.a] = bc_value_f64(a * b);
        else
          vm->registers[in.a] = bc_value_f64(a / b);
      }
      break;
    case BC_OP_NEG:
      x = vm->registers[in.b];
      if (x.kind != BC_VALUE_I64 && x.kind != BC_VALUE_F64) {
        bc_errorf(error, current, ip, in.op,
                  "negation received non-numeric operand");
        goto runtime_error;
      }
      vm->registers[in.a] = x.kind == BC_VALUE_I64 ? bc_value_i64(-x.as.i64)
                                                   : bc_value_f64(-x.as.f64);
      break;
    case BC_OP_EQ:
      vm->registers[in.a] =
          bc_value_bool(value_equal(vm->registers[in.b], vm->registers[in.c]));
      break;
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE: {
      x = vm->registers[in.b];
      y = vm->registers[in.c];
      if ((x.kind != BC_VALUE_I64 && x.kind != BC_VALUE_F64) ||
          (y.kind != BC_VALUE_I64 && y.kind != BC_VALUE_F64)) {
        bc_errorf(error, current, ip, in.op,
                  "comparison received non-numeric operand");
        goto runtime_error;
      }
      double a = x.kind == BC_VALUE_I64 ? (double)x.as.i64 : x.as.f64;
      double b = y.kind == BC_VALUE_I64 ? (double)y.as.i64 : y.as.f64;
      bool r = in.op == BC_OP_LT   ? a < b
               : in.op == BC_OP_LE ? a <= b
               : in.op == BC_OP_GT ? a > b
                                   : a >= b;
      vm->registers[in.a] = bc_value_bool(r);
      break;
    }
    case BC_OP_NOT:
      vm->registers[in.a] =
          bc_value_bool(!bc_value_truthy(vm->registers[in.b]));
      break;
    case BC_OP_CALL_NATIVE: {
      BcNative native = current->natives[in.imm];
      BcValue out = bc_value_nil();
      if (!native.fn(vm, &vm->registers[in.b], (uint8_t)in.c, &out,
                     native.userdata)) {
        bc_errorf(error, current, ip, in.op, "native '%s' failed", native.name);
        goto runtime_error;
      }
      if (native.return_type != BC_TYPE_UNKNOWN &&
          !bc_value_matches_type(out, native.return_type)) {
        bc_errorf(error, current, ip, in.op,
                  "native '%s' returned a value that violates its signature",
                  native.name);
        goto runtime_error;
      }
      vm->registers[in.a] = out;
      break;
    }
    case BC_OP_MAKE_CLOSURE: {
      if (in.imm >= current->function_count) {
        bc_errorf(error, current, ip, in.op, "function index %u out of range",
                  in.imm);
        goto runtime_error;
      }
      const BcFunction *function = &current->functions[in.imm];
      if (in.c != function->capture_count) {
        bc_errorf(error, current, ip, in.op,
                  "closure capture count does not match function");
        goto runtime_error;
      }
      size_t bytes = sizeof(BcOwnedClosure) + (size_t)in.c * sizeof(BcValue);
      BcOwnedClosure *allocation = malloc(bytes);
      if (!allocation)
        bc_die_oom(bytes);
      BcClosure *closure = &allocation->closure;
      closure->program = current;
      closure->function_index = in.imm;
      closure->capture_count = in.c;
      closure->captures = (const BcValue *)(allocation + 1);
      allocation->next = vm->closure_allocations;
      vm->closure_allocations = allocation;
      BcValue *captures = (BcValue *)(uintptr_t)closure->captures;
      for (uint16_t i = 0; i < in.c; i++) {
        captures[i] = vm->registers[in.b + i];
        if (!bc_value_matches_type(captures[i], function->capture_types[i])) {
          bc_errorf(error, current, ip, in.op,
                    "closure capture type does not match function");
          goto runtime_error;
        }
      }
      vm->registers[in.a] = bc_value_closure(closure);
      break;
    }
    case BC_OP_CALL:
    case BC_OP_TAILCALL: {
      bool tail = in.op == BC_OP_TAILCALL;
      BcValue closure_value = vm->registers[tail ? in.a : in.b];
      uint32_t arg_base = tail ? in.b : in.c;
      size_t argc = tail ? in.c : in.imm;
      if (closure_value.kind != BC_VALUE_CLOSURE || !closure_value.as.closure ||
          !closure_value.as.closure->program) {
        bc_errorf(error, current, ip, in.op,
                  "call target is not a bytecode closure");
        goto runtime_error;
      }
      const BcClosure *closure = closure_value.as.closure;
      const BcProgram *callee_program = closure->program;
      if (closure->function_index >= callee_program->function_count) {
        bc_errorf(error, current, ip, in.op,
                  "closure function index out of range");
        goto runtime_error;
      }
      const BcFunction *function =
          &callee_program->functions[closure->function_index];
      if (argc != function->parameter_count ||
          closure->capture_count != function->capture_count ||
          (closure->capture_count && !closure->captures)) {
        bc_errorf(error, current, ip, in.op,
                  "call argument or capture count does not match function");
        goto runtime_error;
      }
      if (tail && frame->return_type != BC_TYPE_UNKNOWN &&
          frame->return_type != BC_TYPE_ANY &&
          function->return_type != frame->return_type &&
          function->return_type != BC_TYPE_ANY) {
        bc_errorf(error, current, ip, in.op,
                  "tail-call return type differs from current function");
        goto runtime_error;
      }
      size_t input_count = closure->capture_count + argc;
      if (input_count > vm->call_value_capacity) {
        vm->call_values = bc_realloc_array(vm->call_values, input_count,
                                           sizeof(vm->call_values[0]));
        vm->call_value_capacity = input_count;
      }
      for (size_t i = 0; i < closure->capture_count; i++) {
        BcValue captured = closure->captures[i];
        if (!bc_value_matches_type(captured, function->capture_types[i])) {
          bc_errorf(error, current, ip, in.op,
                    "closure capture type mismatch at call");
          goto runtime_error;
        }
        vm->call_values[i] = captured;
      }
      for (size_t i = 0; i < argc; i++) {
        BcValue argument = vm->registers[arg_base + i];
        if (!bc_value_matches_type(argument, function->parameter_types[i])) {
          bc_errorf(error, current, ip, in.op,
                    "call argument type mismatch at position %zu", i);
          goto runtime_error;
        }
        vm->call_values[closure->capture_count + i] = argument;
      }
      size_t *callee_targets =
          bc_vm_targets_for(vm, callee_program, false, error);
      if (!callee_targets)
        goto runtime_error;
      size_t base = tail ? frame->register_base
                         : frame->register_base + frame->register_count;
      if (function->register_count > SIZE_MAX - base) {
        bc_errorf(error, current, ip, in.op, "VM register stack overflow");
        goto runtime_error;
      }
      size_t required = base + function->register_count;
      if (required > vm->register_storage_capacity) {
        vm->register_storage = bc_realloc_array(
            vm->register_storage, required, sizeof(vm->register_storage[0]));
        vm->register_storage_capacity = required;
      }
      for (size_t i = 0; i < function->register_count; i++)
        vm->register_storage[base + i] = bc_value_nil();
      for (size_t i = 0; i < input_count; i++)
        vm->register_storage[base + i] = vm->call_values[i];

      if (tail) {
        frame = &((BcCallFrame *)vm->call_frames)[vm->call_frame_count - 1];
        loop_depth = frame->loop_base;
        vm->loop_depth = loop_depth;
        frame->program = callee_program;
        frame->function = function;
        frame->ip = function->entry;
        frame->end = function->end;
        frame->register_count = function->register_count;
        frame->control_targets = callee_targets;
        frame->function = function;
      } else {
        frame->ip++;
        if (vm->call_frame_count == vm->call_frame_capacity) {
          size_t capacity = vm->call_frame_capacity * 2;
          if (capacity < vm->call_frame_capacity ||
              capacity > SIZE_MAX / sizeof(BcCallFrame))
            bc_die_oom(SIZE_MAX);
          vm->call_frames =
              bc_realloc_array(vm->call_frames, capacity, sizeof(BcCallFrame));
          vm->call_frame_capacity = capacity;
        }
        frames = vm->call_frames;
        frames[vm->call_frame_count++] =
            (BcCallFrame){callee_program,  function,   function->entry,
                          function->end,   base,       function->register_count,
                          tail ? 0 : in.a, loop_depth, function->return_type,
                          callee_targets,  true};
      }
      advance = false;
      break;
    }
    case BC_OP_IF:
      if (!bc_value_truthy(vm->registers[in.a])) {
        frame->ip = frame->control_targets[ip] + 1;
        advance = false;
      }
      break;
    case BC_OP_ELSE:
      frame->ip = frame->control_targets[ip] + 1;
      advance = false;
      break;
    case BC_OP_LOOP:
      if (vm->registers[in.a].kind != BC_VALUE_I64) {
        bc_errorf(error, current, ip, in.op,
                  "loop count register is not an I64 at runtime");
        goto runtime_error;
      }
      if (loop_depth == frame->loop_base ||
          loop_stack[loop_depth - 1].start != ip) {
        if (loop_depth == vm->loop_capacity) {
          size_t capacity = vm->loop_capacity ? vm->loop_capacity * 2 : 16;
          if (capacity < vm->loop_capacity ||
              capacity > SIZE_MAX / sizeof(loop_stack[0]))
            bc_die_oom(SIZE_MAX);
          loop_stack =
              bc_realloc_array(loop_stack, capacity, sizeof(loop_stack[0]));
          vm->loop_frames = loop_stack;
          vm->loop_capacity = capacity;
        }
        loop_stack[loop_depth++] =
            (LoopFrame){ip, frame->control_targets[ip], in.a};
        vm->loop_depth = loop_depth;
      }
      if (vm->registers[in.a].as.i64 <= 0) {
        frame->ip = loop_stack[loop_depth - 1].end + 1;
        loop_depth--;
        vm->loop_depth = loop_depth;
        advance = false;
      }
      break;
    case BC_OP_RETURN: {
      BcValue returned = vm->registers[in.a];
      if (frame->return_type != BC_TYPE_UNKNOWN &&
          !bc_value_matches_type(returned, frame->return_type)) {
        bc_errorf(error, current, ip, in.op,
                  "runtime return type does not match function descriptor");
        goto runtime_error;
      }
      size_t loop_base = frame->loop_base;
      bool has_destination = frame->has_return_destination;
      size_t destination = frame->return_destination;
      vm->call_frame_count--;
      loop_depth = loop_base;
      vm->loop_depth = loop_depth;
      if (!has_destination) {
        if (result)
          *result = returned;
        vm->registers = vm->register_storage;
        vm->register_count = root_register_count;
        return true;
      }
      BcCallFrame *caller =
          &((BcCallFrame *)vm->call_frames)[vm->call_frame_count - 1];
      vm->register_storage[caller->register_base + destination] = returned;
      advance = false;
      break;
    }
    case BC_OP_HALT: {
      BcValue returned = bc_value_nil();
      if (frame->return_type != BC_TYPE_UNKNOWN &&
          !bc_value_matches_type(returned, frame->return_type)) {
        bc_errorf(error, current, ip, in.op,
                  "runtime halt value does not match function descriptor");
        goto runtime_error;
      }
      size_t loop_base = frame->loop_base;
      bool has_destination = frame->has_return_destination;
      size_t destination = frame->return_destination;
      vm->call_frame_count--;
      loop_depth = loop_base;
      vm->loop_depth = loop_depth;
      if (!has_destination) {
        if (result)
          *result = returned;
        vm->registers = vm->register_storage;
        vm->register_count = root_register_count;
        return true;
      }
      BcCallFrame *caller =
          &((BcCallFrame *)vm->call_frames)[vm->call_frame_count - 1];
      vm->register_storage[caller->register_base + destination] = returned;
      advance = false;
      break;
    }
    case BC_OP_COUNT:
      bc_errorf(error, current, ip, in.op, "invalid bytecode opcode");
      goto runtime_error;
    }
    if (advance) {
      frames = vm->call_frames;
      frames[vm->call_frame_count - 1].ip++;
    }
  }
  if (result)
    *result = bc_value_nil();
  vm->registers = vm->register_storage;
  vm->register_count = root_register_count;
  return true;

runtime_error:
  vm->call_frame_count = 0;
  vm->loop_depth = 0;
  vm->registers = vm->register_storage;
  vm->register_count = root_register_count;
  return false;
}

static void print_value(FILE *out, BcValue value) {
  switch (value.kind) {
  case BC_VALUE_NIL:
    fprintf(out, "nil");
    break;
  case BC_VALUE_BOOL:
    fprintf(out, "%s", value.as.boolean ? "true" : "false");
    break;
  case BC_VALUE_I64:
    fprintf(out, "%" PRId64, value.as.i64);
    break;
  case BC_VALUE_F64:
    fprintf(out, "%g", value.as.f64);
    break;
  case BC_VALUE_PTR:
    fprintf(out, "ptr:%p", value.as.ptr);
    break;
  case BC_VALUE_CLOSURE:
    fprintf(out, "closure:%p", (const void *)value.as.closure);
    break;
  }
}

void bc_disassemble(const BcProgram *program, FILE *out) {
  if (!out)
    out = stdout;
  fprintf(out, "== %s ==\n", program->name ? program->name : "<bytecode>");
  size_t next_function = 0;
  for (size_t i = 0; i < program->code_count; i++) {
    if (next_function < program->function_count &&
        program->functions[next_function].entry == i) {
      const BcFunction *function = &program->functions[next_function];
      fprintf(out, "function %zu %s regs=%u params=%u captures=%u\n",
              next_function, function->name ? function->name : "<function>",
              function->register_count, function->parameter_count,
              function->capture_count);
      next_function++;
    }
    BcInstr in = program->code[i];
    print_dim(out, "%04zu  ", i);
    print_padded_op(out, (BcOp)in.op, 16);
    print_dim(out, "r%u r%u r%u imm=%u", in.a, in.b, in.c, in.imm);
    if (in.op == BC_OP_CONST && in.imm < program->const_count) {
      fprintf(out, " ; ");
      print_value(out, program->constants[in.imm]);
    } else if (in.op == BC_OP_CALL_NATIVE && in.imm < program->native_count) {
      fprintf(out, " ; %s", program->natives[in.imm].name);
    } else if (in.op == BC_OP_MAKE_CLOSURE &&
               in.imm < program->function_count) {
      fprintf(out, " ; %s", program->functions[in.imm].name);
    }
    fputc('\n', out);
  }
}

static char *fmt_expr(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(NULL, 0, fmt, ap);
  va_end(ap);
  if (n < 0)
    return bc_strdup("<format-error>");
  char *buf = malloc((size_t)n + 1);
  if (!buf)
    bc_die_oom((size_t)n + 1);
  va_start(ap, fmt);
  vsnprintf(buf, (size_t)n + 1, fmt, ap);
  va_end(ap);
  return buf;
}

static char *value_expr(BcValue value) {
  char buf[96];
  switch (value.kind) {
  case BC_VALUE_NIL:
    return bc_strdup("nil");
  case BC_VALUE_BOOL:
    return bc_strdup(value.as.boolean ? "true" : "false");
  case BC_VALUE_I64:
    snprintf(buf, sizeof(buf), "%" PRId64, value.as.i64);
    return bc_strdup(buf);
  case BC_VALUE_F64:
    snprintf(buf, sizeof(buf), "%g", value.as.f64);
    return bc_strdup(buf);
  case BC_VALUE_PTR:
    snprintf(buf, sizeof(buf), "<ptr:%p>", value.as.ptr);
    return bc_strdup(buf);
  case BC_VALUE_CLOSURE:
    return bc_strdup("<closure>");
  }
  return bc_strdup("<unknown>");
}

void bc_decompile_monad(const BcProgram *program, FILE *out) {
  if (!out)
    out = stdout;
  fprintf(out, ";; register bytecode decompile: %s\n",
          program->name ? program->name : "<bytecode>");
  char **expr = calloc(program->register_count ? program->register_count : 1,
                       sizeof(char *));
  if (!expr)
    bc_die_oom(program->register_count * sizeof(char *));
  size_t next_function = 0;
  for (size_t i = 0; i < program->code_count; i++) {
    if (next_function < program->function_count &&
        program->functions[next_function].entry == i) {
      const BcFunction *function = &program->functions[next_function++];
      for (size_t r = 0; r < program->register_count; r++) {
        free(expr[r]);
        expr[r] = NULL;
      }
      fprintf(out, "\n;; function %s captures=%u params=%u -> %s\n",
              function->name ? function->name : "<anonymous>",
              function->capture_count, function->parameter_count,
              bc_type_name(function->return_type));
    }
    BcInstr in = program->code[i];
    char *a, *b;
    switch ((BcOp)in.op) {
    case BC_OP_CONST:
      free(expr[in.a]);
      expr[in.a] = in.imm < program->const_count
                       ? value_expr(program->constants[in.imm])
                       : bc_strdup("<bad-const>");
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    case BC_OP_NIL:
      free(expr[in.a]);
      expr[in.a] = bc_strdup("nil");
      fprintf(out, ";; r%u = nil\n", in.a);
      break;
    case BC_OP_BOOL:
      free(expr[in.a]);
      expr[in.a] = bc_strdup(in.imm ? "true" : "false");
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    case BC_OP_MOV:
      free(expr[in.a]);
      expr[in.a] = bc_strdup(expr[in.b] ? expr[in.b] : "<unknown>");
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    case BC_OP_ADD:
    case BC_OP_SUB:
    case BC_OP_MUL:
    case BC_OP_DIV:
    case BC_OP_MOD:
    case BC_OP_EQ:
    case BC_OP_LT:
    case BC_OP_LE:
    case BC_OP_GT:
    case BC_OP_GE: {
      const char *sym = in.op == BC_OP_ADD   ? "+"
                        : in.op == BC_OP_SUB ? "-"
                        : in.op == BC_OP_MUL ? "*"
                        : in.op == BC_OP_DIV ? "/"
                        : in.op == BC_OP_MOD ? "mod"
                        : in.op == BC_OP_EQ  ? "="
                        : in.op == BC_OP_LT  ? "<"
                        : in.op == BC_OP_LE  ? "<="
                        : in.op == BC_OP_GT  ? ">"
                                             : ">=";
      a = expr[in.b] ? expr[in.b] : "<unknown>";
      b = expr[in.c] ? expr[in.c] : "<unknown>";
      free(expr[in.a]);
      expr[in.a] = fmt_expr("(%s %s %s)", sym, a, b);
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    }
    case BC_OP_NEG:
      free(expr[in.a]);
      expr[in.a] = fmt_expr("(- %s)", expr[in.b] ? expr[in.b] : "<unknown>");
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    case BC_OP_NOT:
      free(expr[in.a]);
      expr[in.a] = fmt_expr("(not %s)", expr[in.b] ? expr[in.b] : "<unknown>");
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    case BC_OP_CALL_NATIVE:
      free(expr[in.a]);
      expr[in.a] = fmt_expr("(%s ...)", in.imm < program->native_count
                                            ? program->natives[in.imm].name
                                            : "<native>");
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    case BC_OP_MAKE_CLOSURE:
      free(expr[in.a]);
      expr[in.a] =
          fmt_expr("<closure:%s>", in.imm < program->function_count
                                       ? (program->functions[in.imm].name
                                              ? program->functions[in.imm].name
                                              : "<function>")
                                       : "invalid");
      fprintf(out, ";; r%u = %s captures=%u from r%u\n", in.a, expr[in.a], in.c,
              in.b);
      break;
    case BC_OP_CALL: {
      char *call =
          fmt_expr("(call %s args r%u count %u)",
                   expr[in.b] ? expr[in.b] : "<unknown>", in.c, in.imm);
      free(expr[in.a]);
      expr[in.a] = call;
      fprintf(out, ";; r%u = %s\n", in.a, expr[in.a]);
      break;
    }
    case BC_OP_TAILCALL:
      fprintf(out, "(tailcall %s args r%u count %u)\n",
              expr[in.a] ? expr[in.a] : "<unknown>", in.b, in.c);
      break;
    case BC_OP_RETURN:
      fprintf(out, "%s\n", expr[in.a] ? expr[in.a] : "<unknown>");
      break;
    case BC_OP_IF:
      fprintf(out, "(if %s\n", expr[in.a] ? expr[in.a] : "<unknown>");
      break;
    case BC_OP_ELSE:
      fprintf(out, " else\n");
      break;
    case BC_OP_END:
      fprintf(out, ")\n");
      break;
    default:
      break;
    }
  }
  for (size_t i = 0; i < program->register_count; i++)
    free(expr[i]);
  free(expr);
}
