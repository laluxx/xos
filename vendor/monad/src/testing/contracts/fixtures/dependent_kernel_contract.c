#include "dep.h"
#include "reader.h"
#include "runtime.h"
#include "wisp.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool function_application_converts(bool opaque) {
  DepCtx *ctx = dep_ctx_create("dependent-kernel-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);

  const char *source =
      opaque ? "(opaque (define opaque-identity :: Nat -> Nat (lambda (x) x)))"
             : "(define transparent-identity :: Nat -> Nat (lambda (x) x))";
  const char *name = opaque ? "opaque-identity" : "transparent-identity";
  ASTList definitions = parse_all(source);
  bool normalized =
      definitions.count == 1 && definitions.exprs[0]->is_opaque == opaque;
  Term *defined =
      normalized ? dep_toplevel(ctx, definitions.exprs[0], NULL) : NULL;
  DepEnvEntry *entry = dep_env_lookup(ctx->globals, name);
  bool registered = defined && entry && entry->def_term && entry->def_val &&
                    entry->opaque == opaque;

  Term *application = term_app1(term_fvar(name), term_zero());
  Term *zero = term_zero();
  bool converts = registered && dep_conv_terms(ctx, application, zero, 0);

  term_free(application);
  term_free(zero);
  term_free(defined);
  for (size_t i = 0; i < definitions.count; i++)
    ast_free(definitions.exprs[i]);
  free(definitions.exprs);
  dep_ctx_free(ctx);
  return normalized && registered && converts == !opaque;
}

static bool imported_monomorphic_function_signatures_are_available(void) {
  DepCtx *ctx = dep_ctx_create("imported-function-signature-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);

  Type *integer_type = type_int();
  EnvParam parameter = {.name = "argument", .type = type_clone(integer_type)};
  EnvEntry ordinary = {.name = "imported-transparent",
                       .kind = ENV_FUNC,
                       .params = &parameter,
                       .param_count = 1,
                       .return_type = type_clone(integer_type),
                       .module_name = "Ordinary"};
  dep_register_imported_function(ctx, &ordinary);
  bool ordinary_function_skipped =
      dep_env_lookup(ctx->globals, ordinary.name) == NULL;

  EnvEntry imported = {.name = "imported-primitive",
                       .kind = ENV_FUNC,
                       .is_primitive = true,
                       .params = &parameter,
                       .param_count = 1,
                       .return_type = type_clone(integer_type),
                       .module_name = "Primitive"};
  dep_register_imported_function(ctx, &imported);

  dep_ctx_push(ctx, "argument", val_embed(type_clone(integer_type)));
  Term *application =
      term_app1(term_fvar(imported.name), term_fvar("argument"));
  Value *expected = val_embed(type_clone(integer_type));
  bool typed = dep_env_lookup(ctx->globals, imported.name) && application &&
               expected && dep_check(ctx, application, expected);

  term_free(application);
  val_free(expected);
  dep_ctx_pop(ctx);
  type_free(ordinary.return_type);
  type_free(parameter.type);
  type_free(imported.return_type);
  type_free(integer_type);
  dep_ctx_free(ctx);
  return ordinary_function_skipped && typed;
}

static bool uppercase_local_binders_shadow_globals(void) {
  DepCtx *ctx = dep_ctx_create("uppercase-local-shadow-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  ASTList definitions =
      parse_all("(define uppercase-shadow :: Nat -> Nat (lambda (Nat) Nat))");
  Term *defined = definitions.count == 1
                      ? dep_toplevel(ctx, definitions.exprs[0], NULL)
                      : NULL;
  bool accepted = defined && !ctx->had_error &&
                  dep_env_lookup(ctx->globals, "uppercase-shadow");
  term_free(defined);
  for (size_t i = 0; i < definitions.count; i++)
    ast_free(definitions.exprs[i]);
  free(definitions.exprs);
  dep_ctx_free(ctx);
  return accepted;
}

static bool embedded_type_conversion_is_nominal(void) {
  DepCtx *ctx = dep_ctx_create("embedded-type-conversion-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);

  Type *integer_type = type_int();
  Type *float_type = type_float();
  ConvCtx conversion = conv_ctx_make(ctx, 0);
  bool distinct_ground_types = !dep_conv(&conversion, val_embed(integer_type),
                                         val_embed(float_type), NULL);
  dep_ctx_free(ctx);
  type_free(integer_type);
  type_free(float_type);

  ctx = dep_ctx_create("nominal-type-conversion-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  Term *natural = term_fvar("Nat");
  Term *integer = term_fvar("Int");
  bool distinct_nominal_types = !dep_conv_terms(ctx, natural, integer, 0);
  term_free(natural);
  term_free(integer);
  dep_ctx_free(ctx);
  return distinct_ground_types && distinct_nominal_types;
}

static bool primitive_contracts_are_checked(void) {
  DepCtx *ctx = dep_ctx_create("primitive-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  const char *source = "primitive Level : LevelUniv\n"
                       "primitive lzero : Level\n"
                       "primitive lsuc : (Level → Level)\n"
                       "primitive _⊔_ : (Level → Level → Level)\n"
                       "primitive Set : ((ℓ : Level) → Sort (lsuc ℓ))";
  ASTList declarations = wisp_parse_all(source, "primitive-contract");
  const char *expected_names[] = {"Level", "lzero", "lsuc", "_⊔_", "Set"};
  bool normalized = declarations.count == 5;
  for (size_t i = 0; normalized && i < declarations.count; i++) {
    AST *declaration = declarations.exprs[i];
    normalized =
        declaration->type == AST_JUDGMENT && declaration->is_primitive &&
        declaration->judgment.expression &&
        declaration->judgment.expression->type == AST_SYMBOL &&
        strcmp(declaration->judgment.expression->symbol, expected_names[i]) ==
            0;
  }
  if (!normalized) {
    fprintf(stderr, "primitive declarations normalized=%d count=%zu\n",
            normalized, declarations.count);
    for (size_t i = 0; i < declarations.count; i++) {
      char *json = ast_to_json(declarations.exprs[i]);
      fprintf(stderr, "primitive[%zu]=%s primitive-flag=%d\n", i,
              json ? json : "(null)", declarations.exprs[i]->is_primitive);
      free(json);
    }
  }

  bool implemented = normalized;
  for (size_t i = 0; implemented && i < declarations.count; i++) {
    Term *result = dep_toplevel(ctx, declarations.exprs[i], NULL);
    implemented = result != NULL && !ctx->had_error;
    if (!implemented)
      fprintf(stderr, "primitive[%zu] rejected: %s\n", i, ctx->error_msg);
    term_free(result);
  }
  for (size_t i = 0; i < declarations.count; i++)
    ast_free(declarations.exprs[i]);
  free(declarations.exprs);
  dep_ctx_free(ctx);

  ctx = dep_ctx_create("unknown-primitive-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  ASTList unknown =
      wisp_parse_all("primitive unimplemented : Nat", "unknown-primitive");
  Term *unknown_result =
      unknown.count == 1 ? dep_toplevel(ctx, unknown.exprs[0], NULL) : NULL;
  bool rejects_unknown = unknown.count == 1 && !unknown_result &&
                         ctx->had_error &&
                         !dep_env_lookup(ctx->globals, "unimplemented");
  term_free(unknown_result);
  for (size_t i = 0; i < unknown.count; i++)
    ast_free(unknown.exprs[i]);
  free(unknown.exprs);
  dep_ctx_free(ctx);

  ctx = dep_ctx_create("wrong-primitive-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  ASTList wrong =
      wisp_parse_all("primitive lsuc : (Level → Nat)", "wrong-primitive");
  Term *wrong_result =
      wrong.count == 1 ? dep_toplevel(ctx, wrong.exprs[0], NULL) : NULL;
  bool rejects_wrong_type = wrong.count == 1 && !wrong_result && ctx->had_error;
  term_free(wrong_result);
  for (size_t i = 0; i < wrong.count; i++)
    ast_free(wrong.exprs[i]);
  free(wrong.exprs);
  dep_ctx_free(ctx);

  ctx = dep_ctx_create("self-authorizing-primitive-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  ASTList self_authorized =
      wisp_parse_all("(define forged (lambda ([n :: Nat]) n))\n"
                     "primitive forged : (Nat → Nat)",
                     "self-authorizing-primitive");
  Term *fake_definition =
      self_authorized.count == 2
          ? dep_toplevel(ctx, self_authorized.exprs[0], NULL)
          : NULL;
  DepEnvEntry *fake_entry = dep_env_lookup(ctx->globals, "forged");
  Term *fake_primitive = fake_definition && self_authorized.count == 2
                             ? dep_toplevel(ctx, self_authorized.exprs[1], NULL)
                             : NULL;
  bool rejects_self_authorized =
      self_authorized.count == 2 && fake_definition && !fake_primitive &&
      ctx->had_error && fake_entry && !fake_entry->compiler_owned_primitive;
  term_free(fake_definition);
  term_free(fake_primitive);
  for (size_t i = 0; i < self_authorized.count; i++)
    ast_free(self_authorized.exprs[i]);
  free(self_authorized.exprs);
  dep_ctx_free(ctx);

  return normalized && implemented && rejects_unknown && rejects_wrong_type &&
         rejects_self_authorized;
}

static bool primitive_signature_types_are_preserved(void) {
  ASTList declarations =
      wisp_parse_all("primitive primDependent : "
                     "String → Maybe (Σ Char (λ _ → String))\n"
                     "primitive primContinued : Nat →\n"
                     "  Nat",
                     "primitive-signature-types");
  bool preserved = declarations.count == 2;
  AST *dependent = preserved ? declarations.exprs[0] : NULL;
  AST *continued = preserved ? declarations.exprs[1] : NULL;
  AST *dependent_type = dependent && dependent->type == AST_JUDGMENT
                            ? dependent->judgment.claimed_type
                            : NULL;
  AST *sigma = dependent_type && dependent_type->type == AST_LIST &&
                       dependent_type->list.count == 4
                   ? dependent_type->list.items[3]
                   : NULL;
  AST *continued_type = continued && continued->type == AST_JUDGMENT
                            ? continued->judgment.claimed_type
                            : NULL;
  preserved =
      preserved && dependent && dependent->is_primitive && dependent_type &&
      dependent_type->type == AST_LIST && dependent_type->list.count == 4 &&
      dependent_type->list.items[0]->type == AST_SYMBOL &&
      strcmp(dependent_type->list.items[0]->symbol, "String") == 0 &&
      dependent_type->list.items[1]->type == AST_SYMBOL &&
      strcmp(dependent_type->list.items[1]->symbol, "->") == 0 &&
      dependent_type->list.items[2]->type == AST_SYMBOL &&
      strcmp(dependent_type->list.items[2]->symbol, "Maybe") == 0 && sigma &&
      sigma->type == AST_LIST && sigma->list.count == 3 &&
      sigma->list.items[0]->type == AST_SYMBOL &&
      strcmp(sigma->list.items[0]->symbol, "Σ") == 0 && continued &&
      continued->is_primitive && continued_type &&
      continued_type->type == AST_LIST && continued_type->list.count == 3 &&
      continued_type->list.items[0]->type == AST_SYMBOL &&
      strcmp(continued_type->list.items[0]->symbol, "Nat") == 0 &&
      continued_type->list.items[1]->type == AST_SYMBOL &&
      strcmp(continued_type->list.items[1]->symbol, "->") == 0 &&
      continued_type->list.items[2]->type == AST_SYMBOL &&
      strcmp(continued_type->list.items[2]->symbol, "Nat") == 0;
  for (size_t i = 0; i < declarations.count; i++)
    ast_free(declarations.exprs[i]);
  free(declarations.exprs);
  return preserved;
}

typedef struct {
  uint32_t tag;
  uint32_t padding;
  uintptr_t fields[2];
} PrimitiveAdtValue;

static bool word64_nat_conversions_roundtrip(void) {
  PrimitiveAdtValue zero = {.tag = 0};
  PrimitiveAdtValue one = {.tag = 1, .fields = {(uintptr_t)&zero, 0}};
  PrimitiveAdtValue two = {.tag = 1, .fields = {(uintptr_t)&one, 0}};
  PrimitiveAdtValue three = {.tag = 1, .fields = {(uintptr_t)&two, 0}};
  RuntimeValue *boxed_zero = rt_value_opaque(&zero);
  PrimitiveAdtValue boxed_one = {.tag = 1,
                                 .fields = {(uintptr_t)boxed_zero, 0}};
  RuntimeValue *from_structural_nat = primWord64FromNat(&three);
  RuntimeValue *from_boxed_nat = primWord64FromNat(&boxed_one);

  RuntimeValue *zero_nat_value = primWord64ToNat(rt_value_int(0));
  RuntimeValue *word_nat_value = primWord64ToNat(rt_value_int(42));
  PrimitiveAdtValue *zero_nat = rt_unbox_opaque(zero_nat_value);
  PrimitiveAdtValue *word_nat = rt_unbox_opaque(word_nat_value);
  char *shown_word_nat = primShowNat(word_nat);
  bool zero_is_structural = zero_nat && zero_nat->tag == 0 &&
                            rt_unbox_int(primWord64FromNat(zero_nat)) == 0;
  bool word_roundtrips = rt_unbox_int(from_structural_nat) == 3 &&
                         rt_unbox_int(from_boxed_nat) == 1 && word_nat &&
                         shown_word_nat && strcmp(shown_word_nat, "42") == 0 &&
                         rt_unbox_int(primWord64FromNat(word_nat)) == 42;

  free(zero_nat);
  free(word_nat);
  free(shown_word_nat);
  return zero_is_structural && word_roundtrips;
}

static bool unicode_string_primitives_roundtrip(void) {
  const char *text = "A€🦀";
  RuntimeList *characters = primStringToList(text);
  char *roundtrip = primStringFromList(characters);
  bool roundtrips = characters && roundtrip && strcmp(roundtrip, text) == 0 &&
                    rt_list_length(characters) == 3;

  RuntimeValue *head = characters ? rt_list_car(characters) : NULL;
  PrimitiveAdtValue *head_scalar =
      head && head->type == RT_OPAQUE ? head->data.opaque_val : NULL;
  bool scalar_is_a =
      head_scalar && head_scalar->tag == 0 && head_scalar->fields[0] == 'A';

  PrimitiveAdtValue *maybe = primStringUncons(text);
  PrimitiveAdtValue *pair =
      maybe && maybe->tag == 1 ? (PrimitiveAdtValue *)maybe->fields[0] : NULL;
  PrimitiveAdtValue *first = pair ? (PrimitiveAdtValue *)pair->fields[0] : NULL;
  const char *rest = pair ? (const char *)pair->fields[1] : NULL;
  bool unconses_scalar = first && first->tag == 0 && first->fields[0] == 'A' &&
                         rest && strcmp(rest, "€🦀") == 0;

  PrimitiveAdtValue *empty = primStringUncons("");
  bool empty_is_nothing = empty && empty->tag == 0;
  RuntimeList *empty_list = rt_list_empty();
  char *empty_text = primStringFromList(empty_list);
  bool empty_roundtrip = empty_text && empty_text[0] == '\0';

  char *appended = primStringAppend("A€", "🦀");
  bool append_preserves_utf8 = appended && strcmp(appended, text) == 0;
  bool equality_is_byte_exact =
      primStringEquality(text, "A€🦀") && !primStringEquality(text, "A€");
  char *shown_string = primShowString("line\n");
  bool string_display_is_escaped =
      shown_string && strcmp(shown_string, "\"line\\n\"") == 0;

  PrimitiveAdtValue zero = {.tag = 0};
  PrimitiveAdtValue one = {.tag = 1, .fields = {(uintptr_t)&zero, 0}};
  PrimitiveAdtValue two = {.tag = 1, .fields = {(uintptr_t)&one, 0}};
  char *shown_nat = primShowNat(&two);
  bool natural_display_is_decimal = shown_nat && strcmp(shown_nat, "2") == 0;

  PrimitiveAdtValue nine_successors[9];
  for (size_t i = 0; i < sizeof(nine_successors) / sizeof(nine_successors[0]);
       i++) {
    nine_successors[i].tag = 1;
    nine_successors[i].fields[0] =
        (uintptr_t)(i == 0 ? &zero : &nine_successors[i - 1]);
  }
  PrimitiveAdtValue integer_zero = {.tag = 0, .fields = {(uintptr_t)&zero, 0}};
  PrimitiveAdtValue integer_positive = {.tag = 0,
                                        .fields = {(uintptr_t)&two, 0}};
  PrimitiveAdtValue integer_negative_one = {.tag = 1,
                                            .fields = {(uintptr_t)&zero, 0}};
  PrimitiveAdtValue integer_negative_ten = {
      .tag = 1, .fields = {(uintptr_t)&nine_successors[8], 0}};
  char *shown_integer_zero = primShowInteger(&integer_zero);
  char *shown_integer_positive = primShowInteger(&integer_positive);
  char *shown_integer_negative_one = primShowInteger(&integer_negative_one);
  char *shown_integer_negative_ten = primShowInteger(&integer_negative_ten);
  bool integer_display_is_canonical =
      shown_integer_zero && strcmp(shown_integer_zero, "0") == 0 &&
      shown_integer_positive && strcmp(shown_integer_positive, "2") == 0 &&
      shown_integer_negative_one &&
      strcmp(shown_integer_negative_one, "-1") == 0 &&
      shown_integer_negative_ten &&
      strcmp(shown_integer_negative_ten, "-10") == 0;

  free(roundtrip);
  free(empty_text);
  free(appended);
  free(shown_string);
  free(shown_nat);
  free(shown_integer_zero);
  free(shown_integer_positive);
  free(shown_integer_negative_one);
  free(shown_integer_negative_ten);
  return roundtrips && scalar_is_a && unconses_scalar && empty_is_nothing &&
         empty_roundtrip && append_preserves_utf8 && equality_is_byte_exact &&
         string_display_is_escaped && natural_display_is_decimal &&
         integer_display_is_canonical;
}

static bool universe_levels_are_unbounded(void) {
  DepCtx *ctx = dep_ctx_create("unbounded-universe-contract");
  if (!ctx)
    return false;
  Term *wide = term_type(level_const(128));
  Term *rigid = term_type(level_var(41));
  bool accepted = dep_infer_level(ctx, wide) == 129;
  bool unresolved_is_not_fabricated =
      dep_infer_level(ctx, rigid) == -1 && !ctx->had_error;
  term_free(wide);
  term_free(rigid);
  dep_ctx_free(ctx);
  return accepted && unresolved_is_not_fabricated;
}

static bool fixity_declarations_shape_infix_chains(void) {
  wisp_clear_arities();
  ASTList expressions =
      wisp_parse_all("infixr 4 _⊔_\na ⊔ b ⊔ c", "fixity-contract");
  AST *root = expressions.count == 1 ? expressions.exprs[0] : NULL;
  AST *right = root && root->type == AST_LIST && root->list.count == 3
                   ? root->list.items[2]
                   : NULL;
  bool right_associates =
      root && root->type == AST_LIST && root->list.count == 3 &&
      root->list.items[0]->type == AST_SYMBOL &&
      strcmp(root->list.items[0]->symbol, "⊔") == 0 &&
      root->list.items[1]->type == AST_SYMBOL &&
      strcmp(root->list.items[1]->symbol, "a") == 0 && right &&
      right->type == AST_LIST && right->list.count == 3 &&
      right->list.items[0]->type == AST_SYMBOL &&
      strcmp(right->list.items[0]->symbol, "⊔") == 0 &&
      right->list.items[1]->type == AST_SYMBOL &&
      strcmp(right->list.items[1]->symbol, "b") == 0 &&
      right->list.items[2]->type == AST_SYMBOL &&
      strcmp(right->list.items[2]->symbol, "c") == 0;
  for (size_t i = 0; i < expressions.count; i++)
    ast_free(expressions.exprs[i]);
  free(expressions.exprs);
  wisp_clear_arities();
  return right_associates;
}

static bool universe_checking_is_cumulative(void) {
  DepCtx *ctx = dep_ctx_create("universe-cumulativity-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  Term *small_type = term_type_n(0);
  Value *larger_sort = val_universe_n(2);
  bool promotes = dep_check(ctx, small_type, larger_sort);
  term_free(small_type);
  val_free(larger_sort);
  dep_ctx_free(ctx);

  ctx = dep_ctx_create("universe-cumulativity-rejection-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  Term *large_type = term_type_n(1);
  Value *smaller_sort = val_universe_n(1);
  bool rejects_reverse = !dep_check(ctx, large_type, smaller_sort);
  term_free(large_type);
  val_free(smaller_sort);
  dep_ctx_free(ctx);

  ctx = dep_ctx_create("symbolic-universe-cumulativity-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);
  Term *symbolic_type = term_type(level_var(17));
  Value *symbolic_larger_sort =
      val_universe(level_succ(level_succ(level_var(17))));
  bool promotes_symbolically =
      dep_check(ctx, symbolic_type, symbolic_larger_sort);
  term_free(symbolic_type);
  val_free(symbolic_larger_sort);
  dep_ctx_free(ctx);
  return promotes && rejects_reverse && promotes_symbolically;
}

static bool metavariable_solutions_are_scope_safe(void) {
  DepCtx *ctx = dep_ctx_create("metavariable-scope-contract");
  if (!ctx)
    return false;
  dep_register_builtins(ctx);

  int escaping_id = meta_fresh(ctx->mctx, val_nat(), 0, "escaping");
  Term *escaping = term_bvar(0);
  bool rejects_escaping =
      !meta_solve(ctx->mctx, escaping_id, escaping) &&
      meta_lookup(ctx->mctx, escaping_id)->state == META_UNSOLVED;
  term_free(escaping);

  int self_id = meta_fresh(ctx->mctx, val_nat(), 0, "self");
  Term *self = term_meta(self_id);
  bool rejects_self = !meta_solve(ctx->mctx, self_id, self);
  term_free(self);

  int applied_id = meta_fresh(ctx->mctx, val_nat(), 0, "applied");
  Spine arguments = val_spine_empty();
  val_spine_push(&arguments, val_zero());
  Value *applied = val_meta(applied_id, arguments);
  Value *zero = val_zero();
  ConvCtx conversion = conv_ctx_make(ctx, 0);
  bool rejects_applied =
      !dep_conv(&conversion, applied, zero, NULL) && conversion.had_error &&
      meta_lookup(ctx->mctx, applied_id)->state == META_UNSOLVED;
  bool applied_reported_error = conversion.had_error;
  val_free(applied);
  val_free(zero);

  int closed_id = meta_fresh(ctx->mctx, val_nat(), 0, "closed");
  Term *closed_solution = term_zero();
  bool accepts_closed = meta_solve(ctx->mctx, closed_id, closed_solution);
  term_free(closed_solution);
  Spine no_arguments = val_spine_empty();
  Value *solved = val_meta(closed_id, no_arguments);
  zero = val_zero();
  conversion = conv_ctx_make(ctx, 0);
  bool forces_closed =
      accepts_closed && dep_conv(&conversion, solved, zero, NULL);
  val_free(solved);
  val_free(zero);

  if (!rejects_escaping || !rejects_self || !rejects_applied || !forces_closed)
    fprintf(stderr,
            "rejects-escaping=%d rejects-self=%d rejects-applied=%d "
            "applied-error=%d closed-solved=%d forces-closed=%d (%s)\n",
            rejects_escaping, rejects_self, rejects_applied,
            applied_reported_error, accepts_closed, forces_closed,
            conversion.error_msg);
  dep_ctx_free(ctx);
  return rejects_escaping && rejects_self && rejects_applied && forces_closed;
}

int main(void) {
  Level *u = level_var(7);
  Level *successor_u = level_succ(level_var(7));
  Level *max_successor_u_u = level_max(level_succ(level_var(7)), level_var(7));
  Level *two = level_const(2);
  Level *succ_u_max_two = level_max(level_succ(level_var(7)), level_const(2));
  Level *large = level_const(128);
  Level *large_copy = level_const(128);
  Level *overflow = level_succ(level_const(INT_MAX));

  bool levels_normalize =
      levels_equal(successor_u, max_successor_u_u) &&
      level_leq(u, successor_u) && !level_leq(successor_u, u) &&
      level_leq(two, succ_u_max_two) && level_leq(large, large_copy) &&
      !levels_equal(overflow, overflow);
  bool unbounded_universes = universe_levels_are_unbounded();
  bool transparent_unfolds = function_application_converts(false);
  bool opaque_stays_sealed = function_application_converts(true);
  bool imported_function_signatures =
      imported_monomorphic_function_signatures_are_available();
  bool uppercase_locals_shadow_globals =
      uppercase_local_binders_shadow_globals();
  bool primitive_contracts_checked = primitive_contracts_are_checked();
  bool primitive_types_are_preserved =
      primitive_signature_types_are_preserved();
  bool word64_nat_roundtrip = word64_nat_conversions_roundtrip();
  bool string_primitives_roundtrip = unicode_string_primitives_roundtrip();
  bool fixities_shape_chains = fixity_declarations_shape_infix_chains();
  bool embedded_types_are_nominal = embedded_type_conversion_is_nominal();
  bool universes_are_cumulative = universe_checking_is_cumulative();
  bool metas_are_scope_safe = metavariable_solutions_are_scope_safe();

  level_free(u);
  level_free(successor_u);
  level_free(max_successor_u_u);
  level_free(two);
  level_free(succ_u_max_two);
  level_free(large);
  level_free(large_copy);
  level_free(overflow);

  if (!levels_normalize || !unbounded_universes || !transparent_unfolds ||
      !opaque_stays_sealed || !imported_function_signatures ||
      !uppercase_locals_shadow_globals || !primitive_contracts_checked ||
      !fixities_shape_chains || !embedded_types_are_nominal ||
      !universes_are_cumulative || !metas_are_scope_safe ||
      !primitive_types_are_preserved || !word64_nat_roundtrip ||
      !string_primitives_roundtrip) {
    fprintf(stderr,
            "universe-normalization=%d unbounded=%d transparent-delta=%d "
            "opaque-sealed=%d imported-signature=%d uppercase-shadow=%d "
            "primitive-contracts=%d fixity-assoc=%d "
            "embedded-nominal=%d "
            "universe-cumulative=%d meta-scope-safe=%d "
            "primitive-types-preserved=%d word64-nat=%d "
            "unicode-string-primitives=%d\n",
            levels_normalize, unbounded_universes, transparent_unfolds,
            opaque_stays_sealed, imported_function_signatures,
            uppercase_locals_shadow_globals, primitive_contracts_checked,
            fixities_shape_chains, embedded_types_are_nominal,
            universes_are_cumulative, metas_are_scope_safe,
            primitive_types_are_preserved, word64_nat_roundtrip,
            string_primitives_roundtrip);
    return 1;
  }
  return 0;
}
