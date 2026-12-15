#include "bytecode_lowering.h"

#include "reader.h"
#include "types.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static BcType scalar_type(const Type *type) {
  if (!type)
    return BC_TYPE_UNKNOWN;
  switch (type->kind) {
  case TYPE_INT:
  case TYPE_I64:
    return BC_TYPE_I64;
  case TYPE_FLOAT:
    return BC_TYPE_F64;
  case TYPE_BOOL:
    return BC_TYPE_BOOL;
  default:
    return BC_TYPE_UNKNOWN;
  }
}

static bool parse_i64_literal(const AST *ast, int64_t *value) {
  if (ast->has_raw_int) {
    if (ast->raw_int > INT64_MAX)
      return false;
    *value = (int64_t)ast->raw_int;
    return true;
  }
  if (ast->literal_str && ast->literal_str[0]) {
    for (const char *p = ast->literal_str; *p; p++)
      if (*p < '0' || *p > '9')
        return false;
    errno = 0;
    char *end = NULL;
    long long parsed = strtoll(ast->literal_str, &end, 10);
    if (errno == ERANGE || end == ast->literal_str || *end != '\0')
      return false;
    *value = (int64_t)parsed;
    return true;
  }
  if (!isfinite(ast->number) || ast->number < 0.0 ||
      ast->number > 9007199254740991.0 ||
      ast->number != (double)(int64_t)ast->number)
    return false;
  *value = (int64_t)ast->number;
  return true;
}

static const char *eligibility_reason(const AST *ast) {
  if (!ast)
    return "missing AST";
  BcType result_type = scalar_type(ast->inferred_type);
  if (ast->type == AST_NUMBER) {
    if (result_type == BC_TYPE_I64) {
      int64_t ignored;
      return parse_i64_literal(ast, &ignored)
                 ? NULL
                 : "integer literal is not exactly representable as I64";
    }
    if (result_type == BC_TYPE_F64)
      return isfinite(ast->number) ? NULL : "non-finite Float literal";
    return "numeric literal has an unsupported inferred type";
  }
  if (ast->type == AST_SYMBOL) {
    if (ast->resolved_binder_id != 0 || result_type != BC_TYPE_BOOL)
      return "runtime or bound symbols are not bytecode literals";
    if (ast->symbol &&
        (strcmp(ast->symbol, "True") == 0 || strcmp(ast->symbol, "False") == 0))
      return NULL;
    return "only True and False symbols are supported";
  }
  if (ast->type != AST_LIST || ast->list.count < 2 || !ast->list.items ||
      !ast->list.items[0] || ast->list.items[0]->type != AST_SYMBOL ||
      ast->list.items[0]->resolved_binder_id != 0 ||
      !ast->list.items[0]->symbol)
    return "form is not a supported scalar expression";
  for (size_t i = 1; i < ast->list.count; i++)
    if (!ast->list.items[i])
      return "expression contains a missing operand";

  const char *op = ast->list.items[0]->symbol;
  if (strcmp(op, "if") == 0) {
    if (ast->list.count != 4 ||
        scalar_type(ast->list.items[1]->inferred_type) != BC_TYPE_BOOL)
      return "if requires a Bool condition and two branches";
    BcType then_type = scalar_type(ast->list.items[2]->inferred_type);
    if (then_type == BC_TYPE_UNKNOWN ||
        scalar_type(ast->list.items[3]->inferred_type) != then_type ||
        result_type != then_type)
      return "if branches and result must have the same scalar type";
    const char *reason = eligibility_reason(ast->list.items[1]);
    if (reason)
      return reason;
    reason = eligibility_reason(ast->list.items[2]);
    if (reason)
      return reason;
    return eligibility_reason(ast->list.items[3]);
  }

  if (strcmp(op, "not") == 0 || strcmp(op, "!") == 0) {
    if (ast->list.count != 2 || result_type != BC_TYPE_BOOL ||
        scalar_type(ast->list.items[1]->inferred_type) != BC_TYPE_BOOL)
      return "not requires one Bool operand";
    return eligibility_reason(ast->list.items[1]);
  }

  BcType operand_type;
  if (strcmp(op, "+") == 0 || strcmp(op, "*") == 0 || strcmp(op, "/") == 0 ||
      strcmp(op, "mod") == 0) {
    if (ast->list.count != 3 || result_type == BC_TYPE_UNKNOWN ||
        (strcmp(op, "mod") == 0 && result_type != BC_TYPE_I64))
      return "arithmetic bytecode forms require two supported scalar operands";
    operand_type = result_type;
  } else if (strcmp(op, "-") == 0) {
    if ((ast->list.count != 2 && ast->list.count != 3) ||
        result_type == BC_TYPE_UNKNOWN)
      return "subtraction bytecode forms require one or two scalar operands";
    operand_type = result_type;
  } else if (strcmp(op, "=") == 0 || strcmp(op, "<") == 0 ||
             strcmp(op, "<=") == 0 || strcmp(op, ">") == 0 ||
             strcmp(op, ">=") == 0) {
    if (ast->list.count != 3 || result_type != BC_TYPE_BOOL)
      return "comparison bytecode forms require two operands and a Bool result";
    operand_type = scalar_type(ast->list.items[1]->inferred_type);
    if (operand_type == BC_TYPE_UNKNOWN ||
        scalar_type(ast->list.items[2]->inferred_type) != operand_type)
      return "comparison operands must have the same supported scalar type";
  } else {
    return "operator is not in the bytecode scalar subset";
  }

  for (size_t i = 1; i < ast->list.count; i++) {
    if (scalar_type(ast->list.items[i]->inferred_type) != operand_type)
      return "operator operand type does not match its inferred signature";
    const char *reason = eligibility_reason(ast->list.items[i]);
    if (reason)
      return reason;
  }
  return NULL;
}

bool bc_ast_bytecode_eligible(const AST *ast, const char **reason) {
  const char *why = eligibility_reason(ast);
  if (reason)
    *reason = why;
  return why == NULL;
}

typedef struct {
  BcProgram *program;
  const char *file;
  size_t next_register;
  BcError *error;
} LowerContext;

static BcSourceSpan ast_span(const LowerContext *ctx, const AST *ast) {
  return bc_span(ctx->file, ast && ast->line > 0 ? (uint32_t)ast->line : 1,
                 ast && ast->column > 0 ? (uint32_t)ast->column : 1);
}

static void lower_error(LowerContext *ctx, const AST *ast,
                        const char *message) {
  if (!ctx->error)
    return;
  bc_error_clear(ctx->error);
  snprintf(ctx->error->message, sizeof(ctx->error->message), "%s", message);
  ctx->error->span = ast_span(ctx, ast);
}

static bool allocate_register(LowerContext *ctx, const AST *ast,
                              uint16_t *reg) {
  if (ctx->next_register >= BC_MAX_REGISTERS) {
    lower_error(ctx, ast, "AST lowering exceeds the bytecode register limit");
    return false;
  }
  *reg = (uint16_t)ctx->next_register++;
  return true;
}

static bool lower_expr(LowerContext *ctx, const AST *ast, uint16_t dst);

static BcOp binary_opcode(const char *op) {
  if (strcmp(op, "+") == 0)
    return BC_OP_ADD;
  if (strcmp(op, "-") == 0)
    return BC_OP_SUB;
  if (strcmp(op, "*") == 0)
    return BC_OP_MUL;
  if (strcmp(op, "/") == 0)
    return BC_OP_DIV;
  if (strcmp(op, "mod") == 0)
    return BC_OP_MOD;
  if (strcmp(op, "=") == 0)
    return BC_OP_EQ;
  if (strcmp(op, "<") == 0)
    return BC_OP_LT;
  if (strcmp(op, "<=") == 0)
    return BC_OP_LE;
  if (strcmp(op, ">") == 0)
    return BC_OP_GT;
  return BC_OP_GE;
}

static bool lower_expr(LowerContext *ctx, const AST *ast, uint16_t dst) {
  BcSourceSpan span = ast_span(ctx, ast);
  if (ast->type == AST_NUMBER) {
    BcValue value;
    if (scalar_type(ast->inferred_type) == BC_TYPE_I64) {
      int64_t integer;
      if (!parse_i64_literal(ast, &integer)) {
        lower_error(ctx, ast,
                    "integer literal is not exactly representable as I64");
        return false;
      }
      value = bc_value_i64(integer);
    } else {
      value = bc_value_f64(ast->number);
    }
    uint32_t constant = 0;
    if (!bc_program_add_const(ctx->program, value, &constant, ctx->error))
      return false;
    bc_emit_const(ctx->program, dst, constant, span);
    return true;
  }
  if (ast->type == AST_SYMBOL) {
    bc_emit(ctx->program,
            (BcInstr){BC_OP_BOOL, dst, 0, 0, strcmp(ast->symbol, "True") == 0},
            span);
    return true;
  }

  const char *op = ast->list.items[0]->symbol;
  if (strcmp(op, "if") == 0) {
    uint16_t condition;
    if (!allocate_register(ctx, ast->list.items[1], &condition) ||
        !lower_expr(ctx, ast->list.items[1], condition))
      return false;
    bc_emit(ctx->program, (BcInstr){BC_OP_IF, condition, 0, 0, 0}, span);
    if (!lower_expr(ctx, ast->list.items[2], dst))
      return false;
    bc_emit(ctx->program, (BcInstr){BC_OP_ELSE, 0, 0, 0, 0}, span);
    if (!lower_expr(ctx, ast->list.items[3], dst))
      return false;
    bc_emit(ctx->program, (BcInstr){BC_OP_END, 0, 0, 0, 0}, span);
    return true;
  }
  if (strcmp(op, "not") == 0 || strcmp(op, "!") == 0) {
    uint16_t operand;
    if (!allocate_register(ctx, ast->list.items[1], &operand) ||
        !lower_expr(ctx, ast->list.items[1], operand))
      return false;
    bc_emit_abc(ctx->program, BC_OP_NOT, dst, operand, 0, span);
    return true;
  }
  if (strcmp(op, "-") == 0 && ast->list.count == 2) {
    uint16_t operand;
    if (!allocate_register(ctx, ast->list.items[1], &operand) ||
        !lower_expr(ctx, ast->list.items[1], operand))
      return false;
    bc_emit_abc(ctx->program, BC_OP_NEG, dst, operand, 0, span);
    return true;
  }

  uint16_t left, right;
  if (!allocate_register(ctx, ast->list.items[1], &left) ||
      !allocate_register(ctx, ast->list.items[2], &right) ||
      !lower_expr(ctx, ast->list.items[1], left) ||
      !lower_expr(ctx, ast->list.items[2], right))
    return false;
  bc_emit_abc(ctx->program, binary_opcode(op), dst, left, right, span);
  return true;
}

bool bc_ast_lower(const AST *ast, const char *source_file, BcProgram *program,
                  BcError *error) {
  bc_error_clear(error);
  if (!program) {
    if (error)
      snprintf(error->message, sizeof(error->message),
               "AST lowering requires an initialized output program");
    return false;
  }
  const char *reason = NULL;
  if (!bc_ast_bytecode_eligible(ast, &reason)) {
    if (error)
      snprintf(error->message, sizeof(error->message),
               "AST is not bytecode-eligible: %s",
               reason ? reason : "unsupported expression");
    if (ast && error) {
      error->span = bc_span(source_file ? source_file : "<ast>",
                            ast->line > 0 ? (uint32_t)ast->line : 1,
                            ast->column > 0 ? (uint32_t)ast->column : 1);
    }
    return false;
  }

  BcProgram lowered;
  bc_program_init(&lowered, program->name ? program->name : "<ast-bytecode>");
  if (program->debug_mode != BC_DEBUG_NONE)
    bc_program_set_debug_mode(&lowered, program->debug_mode);
  LowerContext ctx = {&lowered, source_file ? source_file : "<ast>", 0, error};
  uint16_t result_reg;
  bool ok = allocate_register(&ctx, ast, &result_reg) &&
            lower_expr(&ctx, ast, result_reg);
  if (ok) {
    bc_emit_return(&lowered, result_reg, ast_span(&ctx, ast));
    ok = bc_verify(&lowered, error);
  }
  if (!ok) {
    bc_program_free(&lowered);
    return false;
  }
  bc_program_free(program);
  *program = lowered;
  return true;
}
