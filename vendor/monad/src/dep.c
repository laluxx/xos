#include "dep.h"
#include "compat.h"
#include "env.h"
#include "pmatch.h"
#include "reader.h"
#include "reader_syntax.h"
#include <assert.h>
#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct DepTypeVarMap {
  char *name;
  int meta_id;
  int binder_depth;
  Term *term_type;
  bool is_term_binder;
  bool is_context_binder;
  bool is_level_binder;
  bool is_level_meta;
  int level_id;
  struct DepTypeVarMap *next;
} DepTypeVarMap;

static Term *dep_term_of_type_ast_scoped(DepCtx *ctx, AST *ast,
                                         DepTypeVarMap **type_vars);
static Term *dep_term_of_type_ast_scoped_depth(DepCtx *ctx, AST *ast,
                                               DepTypeVarMap **type_vars,
                                               int binder_depth);
static Term *dep_term_of_type_ast_scoped_depth_expected(
    DepCtx *ctx, AST *ast, DepTypeVarMap **type_vars, int binder_depth,
    Value *expected_type);
static AST *dep_parse_type_text(const char *text);
static const char *dep_core_primitive_signature(const char *name);
static const char *dep_imported_primitive_signature(const char *name);
static DepTypeVarMap *dep_type_var_map_bind_context(DepTypeVarMap **type_vars,
                                                    const char *name,
                                                    bool is_level_binder,
                                                    int level_id);
static DepTypeVarMap *dep_type_var_map_bind_term(DepTypeVarMap **type_vars,
                                                 const char *name,
                                                 int binder_depth,
                                                 bool is_level_binder);
static void dep_type_var_map_free(DepTypeVarMap *type_vars);
static Level *dep_level_of_ast(DepCtx *ctx, AST *ast, DepTypeVarMap **type_vars,
                               int binder_depth);
static bool dep_ast_is_level_type(AST *ast);
static bool dep_is_universe_level_variable_name(const char *name);
static int dep_meta_fresh(DepCtx *ctx, Value *type, const char *hint);
static bool meta_solve_scoped(MetaCtx *mctx, int id, Term *solution,
                              int current_depth);
static bool dep_value_has_structural_nat_layout(const DepCtx *ctx,
                                                const Type *type);

/// Trace Utilities

int g_trace_depth = 0;
bool g_trace_enabled = false; // Enable with --trace=dep or --trace=all

void shared_trace_indent(void) {
  if (!g_trace_enabled)
    return;
  for (int i = 0; i < g_trace_depth; i++)
    fprintf(stderr, "│   ");
}

static int dep_fresh_level_var(MetaCtx *mctx) {
  if (!mctx)
    return INT_MIN;
  return mctx->next_level_var_id++;
}

/// Universe levels

static Level *level_alloc(LevelKind kind) {
  Level *l = calloc(1, sizeof(Level));
  l->kind = kind;
  return l;
}

Level *level_const(int n) {
  Level *l = level_alloc(LEVEL_CONST);
  l->value = n;
  return l;
}

Level *level_var(int id) {
  Level *l = level_alloc(LEVEL_VAR);
  l->var_id = id;
  return l;
}

static Level *level_meta(int id) {
  Level *l = level_alloc(LEVEL_META);
  l->var_id = id;
  return l;
}

Level *level_max(Level *u, Level *v) {
  // Eagerly reduce: max(const a, const b) = const(max a b)
  if (u->kind == LEVEL_CONST && v->kind == LEVEL_CONST) {
    int m = u->value > v->value ? u->value : v->value;
    level_free(u);
    level_free(v);
    return level_const(m);
  }
  Level *l = level_alloc(LEVEL_MAX);
  l->left = u;
  l->right = v;
  return l;
}

Level *level_succ(Level *u) {
  // Eagerly reduce: succ(const n) = const(n+1)
  if (u->kind == LEVEL_CONST && u->value >= 0 && u->value < INT_MAX) {
    int n = u->value + 1;
    level_free(u);
    return level_const(n);
  }
  Level *l = level_alloc(LEVEL_SUCC);
  l->left = u;
  l->value = 1;
  return l;
}

Level *level_clone(Level *u) {
  if (!u)
    return NULL;
  switch (u->kind) {
  case LEVEL_CONST:
    return level_const(u->value);
  case LEVEL_VAR:
    return level_var(u->var_id);
  case LEVEL_META:
    return level_meta(u->var_id);
  case LEVEL_MAX:
    return level_max(level_clone(u->left), level_clone(u->right));
  case LEVEL_SUCC: {
    Level *l = level_alloc(LEVEL_SUCC);
    l->left = level_clone(u->left);
    l->value = u->value;
    return l;
  }
  }
  return NULL;
}

void level_free(Level *u) {
  if (!u)
    return;
  level_free(u->left);
  level_free(u->right);
  free(u);
}

int level_eval(Level *u) {
  if (!u)
    return 0;
  switch (u->kind) {
  case LEVEL_CONST:
    return u->value >= 0 ? u->value : -1;
  case LEVEL_VAR:
  case LEVEL_META:
    return -1; // cannot evaluate variable
  case LEVEL_MAX: {
    int a = level_eval(u->left), b = level_eval(u->right);
    if (a < 0 || b < 0)
      return -1;
    return a > b ? a : b;
  }
  case LEVEL_SUCC: {
    int a = level_eval(u->left);
    if (a < 0 || u->value < 0 || u->value > INT_MAX - a)
      return -1;
    return a + u->value;
  }
  }
  return -1;
}

typedef struct {
  int var_id;
  int offset;
  bool is_meta;
} LevelMonomial;

typedef struct {
  int constant;
  LevelMonomial *terms;
  size_t count;
  size_t capacity;
  bool valid;
} LevelNormalForm;

static bool level_normal_add_variable(LevelNormalForm *normal, int var_id,
                                      bool is_meta, int offset) {
  if (offset < 0)
    return false;
  for (size_t i = 0; i < normal->count; i++) {
    if (normal->terms[i].var_id == var_id &&
        normal->terms[i].is_meta == is_meta) {
      if (offset > normal->terms[i].offset)
        normal->terms[i].offset = offset;
      return true;
    }
    if (normal->terms[i].is_meta > is_meta ||
        (normal->terms[i].is_meta == is_meta &&
         normal->terms[i].var_id > var_id)) {
      if (normal->count == normal->capacity) {
        size_t capacity = normal->capacity ? normal->capacity * 2 : 4;
        LevelMonomial *terms =
            realloc(normal->terms, capacity * sizeof(*normal->terms));
        if (!terms)
          return false;
        normal->terms = terms;
        normal->capacity = capacity;
      }
      memmove(&normal->terms[i + 1], &normal->terms[i],
              (normal->count - i) * sizeof(*normal->terms));
      normal->terms[i] = (LevelMonomial){var_id, offset, is_meta};
      normal->count++;
      return true;
    }
  }
  if (normal->count == normal->capacity) {
    size_t capacity = normal->capacity ? normal->capacity * 2 : 4;
    LevelMonomial *terms =
        realloc(normal->terms, capacity * sizeof(*normal->terms));
    if (!terms)
      return false;
    normal->terms = terms;
    normal->capacity = capacity;
  }
  normal->terms[normal->count++] = (LevelMonomial){var_id, offset, is_meta};
  return true;
}

static bool level_normal_collect(LevelNormalForm *normal, Level *level,
                                 long long offset) {
  if (!level) {
    if (offset < 0 || offset > INT_MAX)
      return false;
    if (offset > normal->constant)
      normal->constant = (int)offset;
    return true;
  }
  switch (level->kind) {
  case LEVEL_CONST: {
    long long value = (long long)level->value + offset;
    if (level->value < 0 || value < 0 || value > INT_MAX)
      return false;
    if (value > normal->constant)
      normal->constant = (int)value;
    return true;
  }
  case LEVEL_VAR:
    return offset <= INT_MAX &&
           level_normal_add_variable(normal, level->var_id, false, (int)offset);
  case LEVEL_META:
    return offset <= INT_MAX &&
           level_normal_add_variable(normal, level->var_id, true, (int)offset);
  case LEVEL_MAX:
    return level_normal_collect(normal, level->left, offset) &&
           level_normal_collect(normal, level->right, offset);
  case LEVEL_SUCC:
    if (level->value < 0 || offset > INT_MAX - (long long)level->value)
      return false;
    return level_normal_collect(normal, level->left,
                                offset + (long long)level->value);
  }
  return false;
}

static bool level_normal_form(Level *level, LevelNormalForm *normal) {
  *normal = (LevelNormalForm){.valid = true};
  normal->valid = level_normal_collect(normal, level, 0);
  if (!normal->valid) {
    free(normal->terms);
    normal->terms = NULL;
    normal->count = 0;
    normal->capacity = 0;
    return false;
  }
  // Every variable ranges over non-negative levels. A variable term whose
  // offset dominates the constant makes that constant redundant.
  for (size_t i = 0; i < normal->count; i++)
    if (normal->terms[i].offset >= normal->constant) {
      normal->constant = 0;
      break;
    }
  return true;
}

static void level_normal_free(LevelNormalForm *normal) { free(normal->terms); }

bool levels_equal(Level *u, Level *v) {
  LevelNormalForm left, right;
  bool left_ok = level_normal_form(u, &left);
  bool right_ok = level_normal_form(v, &right);
  bool equal = left_ok && right_ok && left.constant == right.constant &&
               left.count == right.count;
  if (equal)
    for (size_t i = 0; i < left.count; i++)
      if (left.terms[i].var_id != right.terms[i].var_id ||
          left.terms[i].is_meta != right.terms[i].is_meta ||
          left.terms[i].offset != right.terms[i].offset) {
        equal = false;
        break;
      }
  level_normal_free(&left);
  level_normal_free(&right);
  return equal;
}

bool level_leq(Level *u, Level *v) {
  LevelNormalForm left, right;
  bool left_ok = level_normal_form(u, &left);
  bool right_ok = level_normal_form(v, &right);
  bool leq = left_ok && right_ok;
  if (leq) {
    bool constant_bounded = left.constant <= right.constant;
    for (size_t i = 0; !constant_bounded && i < right.count; i++)
      constant_bounded = right.terms[i].offset >= left.constant;
    leq = constant_bounded;
    for (size_t i = 0; leq && i < left.count; i++) {
      bool variable_bounded = false;
      for (size_t j = 0; j < right.count; j++)
        if (left.terms[i].var_id == right.terms[j].var_id &&
            left.terms[i].is_meta == right.terms[j].is_meta &&
            left.terms[i].offset <= right.terms[j].offset) {
          variable_bounded = true;
          break;
        }
      leq = variable_bounded;
    }
  }
  level_normal_free(&left);
  level_normal_free(&right);
  return leq;
}

const char *level_to_string(Level *u) {
  static char bufs[32][64];
  static int buf_idx = 0;
  char *buf = bufs[buf_idx];
  buf_idx = (buf_idx + 1) % 32;
  if (!u) {
    snprintf(buf, 64, "?");
    return buf;
  }
  int n = level_eval(u);
  if (n >= 0)
    snprintf(buf, 64, "%d", n);
  else
    snprintf(buf, 64, "?lvl");
  return buf;
}

/// Term constructors

static Term *term_alloc(TermKind kind) {
  Term *t = calloc(1, sizeof(Term));
  t->kind = kind;
  return t;
}

Term *term_bvar(int index) {
  Term *t = term_alloc(TERM_BVAR);
  t->bvar_index = index;
  return t;
}

Term *term_fvar(const char *name) {
  Term *t = term_alloc(TERM_FVAR);
  t->fvar_name = strdup(name);
  return t;
}

Term *term_type(Level *level) {
  Term *t = term_alloc(TERM_TYPE);
  t->type_level = level;
  return t;
}

Term *term_type_n(int n) { return term_type(level_const(n)); }

Term *term_kind(void) { return term_alloc(TERM_KIND); }
static Term *term_level_univ(void) { return term_alloc(TERM_LEVEL_UNIV); }

Term *term_pi(const char *name, Term *dom, Term *body, Implicitness impl) {
  Term *t = term_alloc(TERM_PI);
  t->binder_name = name ? strdup(name) : strdup("_");
  t->binder_dom = dom;
  t->binder_body = body;
  t->implicit = impl;
  return t;
}

Term *term_lam(const char *name, Term *dom, Term *body) {
  Term *t = term_alloc(TERM_LAM);
  t->binder_name = name ? strdup(name) : strdup("_");
  t->binder_dom = dom;
  t->binder_body = body;
  return t;
}

Term *term_app(Term *fn, Term **args, int argc) {
  Term *t = term_alloc(TERM_APP);
  t->app_fn = fn;
  t->app_args = args; // takes ownership
  t->app_argc = argc;
  return t;
}

Term *term_app1(Term *fn, Term *arg) {
  Term **args = malloc(sizeof(Term *));
  args[0] = arg;
  return term_app(fn, args, 1);
}

Term *term_sigma(const char *name, Term *dom, Term *body) {
  Term *t = term_alloc(TERM_SIGMA);
  t->binder_name = name ? strdup(name) : strdup("_");
  t->binder_dom = dom;
  t->binder_body = body;
  return t;
}

Term *term_pair(Term *fst, Term *snd, Term *type) {
  Term *t = term_alloc(TERM_PAIR);
  t->pair_fst = fst;
  t->pair_snd = snd;
  t->pair_type = type;
  return t;
}

Term *term_fst(Term *pair) {
  Term *t = term_alloc(TERM_FST);
  t->pair_fst = pair;
  return t;
}

Term *term_snd(Term *pair) {
  Term *t = term_alloc(TERM_SND);
  t->pair_fst = pair; // reuse pair_fst as the source
  return t;
}

Term *term_eq(Term *lhs, Term *rhs, Term *type) {
  Term *t = term_alloc(TERM_EQ);
  t->eq_lhs = lhs;
  t->eq_rhs = rhs;
  t->eq_type = type;
  return t;
}

Term *term_refl(Term *val) {
  Term *t = term_alloc(TERM_REFL);
  t->refl_val = val;
  return t;
}

Term *term_subst(Term *proof, Term *motive, Term *base) {
  Term *t = term_alloc(TERM_SUBST);
  t->subst_proof = proof;
  t->subst_motive = motive;
  t->subst_base = base;
  return t;
}

Term *term_nat(void) { return term_alloc(TERM_NAT); }
Term *term_zero(void) { return term_alloc(TERM_ZERO); }

Term *term_succ(Term *pred) {
  Term *t = term_alloc(TERM_SUCC_T);
  t->succ_pred = pred;
  return t;
}

Term *term_num_lit(unsigned long long n) {
  Term *t = term_alloc(TERM_NUM_LIT);
  t->num_lit = n;
  return t;
}

Term *term_nat_elim(Term *motive, Term *pz, Term *ps, Term *n) {
  Term *t = term_alloc(TERM_NAT_ELIM);
  t->nelim_motive = motive;
  t->nelim_zero = pz;
  t->nelim_succ = ps;
  t->nelim_arg = n;
  return t;
}

Term *term_if(Term *cond, Term *t, Term *e) {
  Term *r = term_alloc(TERM_IF);
  r->if_cond = cond;
  r->if_then = t;
  r->if_else = e;
  return r;
}

Term *term_let(const char *name, Term *type, Term *val, Term *body) {
  Term *t = term_alloc(TERM_LET);
  t->binder_name = name ? strdup(name) : strdup("_");
  t->let_type = type;
  t->let_val = val;
  t->binder_body = body;
  return t;
}

Term *term_meta(int id) {
  Term *t = term_alloc(TERM_META);
  t->meta_id = id;
  return t;
}

Term *term_hole(void) { return term_alloc(TERM_HOLE); }

Term *term_embed(Type *ground_type) {
  Term *t = term_alloc(TERM_EMBED);
  t->embed_type = ground_type;
  return t;
}

Term *term_ann(Term *t_, Term *ty) {
  Term *t = term_alloc(TERM_ANN);
  t->ann_term = t_;
  t->ann_type = ty;
  return t;
}

static Term *term_ann_rebuild(const Term *original, Term *value, Term *type) {
  Term *annotation = term_ann(value, type);
  annotation->ann_integral_cast = original->ann_integral_cast;
  return annotation;
}

/// Structural operations on terms
//
//  dep_shift — raise all free De Bruijn indices ≥ cutoff by delta.
//  This is required whenever a term is placed under a new binder:
//    · When building  Π(x:A).B  the body B may contain references to
//      outer binders at indices 0, 1, 2 … Those indices must be raised
//      by 1 to account for the new x binder.
//    · Similarly for λ, Σ, let.
//  cutoff tracks how many binders we have descended into within the
//  shift operation itself, so that locally-bound variables are not moved.
//
Term *dep_shift(Term *t, int delta, int cutoff) {
  if (!t)
    return NULL;
  if (delta == 0)
    return term_clone(t);
  switch (t->kind) {
  case TERM_BVAR:
    if (t->bvar_index >= cutoff)
      return term_bvar(t->bvar_index + delta);
    return term_clone(t);

  case TERM_FVAR:
    return term_clone(t);
  case TERM_TYPE:
    return term_type(level_clone(t->type_level));
  case TERM_KIND:
    return term_kind();
  case TERM_LEVEL_UNIV:
    return term_level_univ();
  case TERM_NAT:
    return term_nat();
  case TERM_ZERO:
    return term_zero();
  case TERM_META:
    return term_meta(t->meta_id);
  case TERM_HOLE:
    return term_hole();
  case TERM_EMBED:
    return term_embed(t->embed_type);

  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA: {
    Term *dom = dep_shift(t->binder_dom, delta, cutoff);
    Term *body =
        dep_shift(t->binder_body, delta, cutoff + 1); /* under binder */
    if (t->kind == TERM_PI)
      return term_pi(t->binder_name, dom, body, t->implicit);
    if (t->kind == TERM_LAM)
      return term_lam(t->binder_name, dom, body);
    return term_sigma(t->binder_name, dom, body);
  }

  case TERM_LET: {
    Term *ty = dep_shift(t->let_type, delta, cutoff);
    Term *val = dep_shift(t->let_val, delta, cutoff);
    Term *body = dep_shift(t->binder_body, delta, cutoff + 1);
    return term_let(t->binder_name, ty, val, body);
  }

  case TERM_APP: {
    Term *fn = dep_shift(t->app_fn, delta, cutoff);
    Term **args = malloc(sizeof(Term *) * t->app_argc);
    for (int i = 0; i < t->app_argc; i++)
      args[i] = dep_shift(t->app_args[i], delta, cutoff);
    return term_app(fn, args, t->app_argc);
  }

  case TERM_PAIR:
    return term_pair(dep_shift(t->pair_fst, delta, cutoff),
                     dep_shift(t->pair_snd, delta, cutoff),
                     dep_shift(t->pair_type, delta, cutoff));

  case TERM_FST: {
    Term *r = term_alloc(TERM_FST);
    r->pair_fst = dep_shift(t->pair_fst, delta, cutoff);
    return r;
  }
  case TERM_SND: {
    Term *r = term_alloc(TERM_SND);
    r->pair_fst = dep_shift(t->pair_fst, delta, cutoff);
    return r;
  }

  case TERM_EQ:
    return term_eq(dep_shift(t->eq_lhs, delta, cutoff),
                   dep_shift(t->eq_rhs, delta, cutoff),
                   dep_shift(t->eq_type, delta, cutoff));

  case TERM_REFL: {
    Term *r = term_alloc(TERM_REFL);
    r->refl_val = dep_shift(t->refl_val, delta, cutoff);
    return r;
  }

  case TERM_SUBST:
    return term_subst(dep_shift(t->subst_proof, delta, cutoff),
                      dep_shift(t->subst_motive, delta, cutoff),
                      dep_shift(t->subst_base, delta, cutoff));

  case TERM_IF:
    return term_if(dep_shift(t->if_cond, delta, cutoff),
                   dep_shift(t->if_then, delta, cutoff),
                   dep_shift(t->if_else, delta, cutoff));

  case TERM_SUCC_T: {
    Term *r = term_alloc(TERM_SUCC_T);
    r->succ_pred = dep_shift(t->succ_pred, delta, cutoff);
    return r;
  }
  case TERM_NUM_LIT:
    return term_num_lit(t->num_lit);

  case TERM_NAT_ELIM:
    return term_nat_elim(dep_shift(t->nelim_motive, delta, cutoff),
                         dep_shift(t->nelim_zero, delta, cutoff),
                         dep_shift(t->nelim_succ, delta, cutoff),
                         dep_shift(t->nelim_arg, delta, cutoff));

  case TERM_ANN:
    return term_ann_rebuild(t, dep_shift(t->ann_term, delta, cutoff),
                            dep_shift(t->ann_type, delta, cutoff));
  }
  return term_clone(t);
}

//  dep_subst_bvar — perform one β-reduction step:
//    body[BVar(0) |-> s]
//  All De Bruijn indices ≥ 1 in body are decremented by 1 (since the
//  binder they referred to has been consumed).  s must be shifted up by
//  depth each time it is substituted under depth additional binders —
//  here depth starts at 0 and grows as we descend.
//
static Term *subst_at(Term *body, Term *s, int depth) {
  if (!body)
    return NULL;
  switch (body->kind) {
  case TERM_BVAR:
    if (body->bvar_index == depth) {
      // Hit — replace with s shifted to the current depth
      return dep_shift(s, depth, 0);
    }
    if (body->bvar_index > depth)
      return term_bvar(body->bvar_index - 1); // close the gap
    return term_clone(body); // index < depth: refers to inner binder

  case TERM_FVAR:
    return term_clone(body);
  case TERM_TYPE:
    return term_type(level_clone(body->type_level));
  case TERM_KIND:
    return term_kind();
  case TERM_LEVEL_UNIV:
    return term_level_univ();
  case TERM_NAT:
    return term_nat();
  case TERM_ZERO:
    return term_zero();
  case TERM_META:
    return term_meta(body->meta_id);
  case TERM_HOLE:
    return term_hole();
  case TERM_EMBED:
    return term_embed(body->embed_type);

  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA: {
    Term *dom = subst_at(body->binder_dom, s, depth);
    Term *bd = subst_at(body->binder_body, s, depth + 1);
    if (body->kind == TERM_PI)
      return term_pi(body->binder_name, dom, bd, body->implicit);
    if (body->kind == TERM_LAM)
      return term_lam(body->binder_name, dom, bd);
    return term_sigma(body->binder_name, dom, bd);
  }

  case TERM_LET: {
    Term *ty = subst_at(body->let_type, s, depth);
    Term *val = subst_at(body->let_val, s, depth);
    Term *bd = subst_at(body->binder_body, s, depth + 1);
    return term_let(body->binder_name, ty, val, bd);
  }

  case TERM_APP: {
    Term *fn = subst_at(body->app_fn, s, depth);
    Term **args = malloc(sizeof(Term *) * body->app_argc);
    for (int i = 0; i < body->app_argc; i++)
      args[i] = subst_at(body->app_args[i], s, depth);
    return term_app(fn, args, body->app_argc);
  }

  case TERM_PAIR:
    return term_pair(subst_at(body->pair_fst, s, depth),
                     subst_at(body->pair_snd, s, depth),
                     subst_at(body->pair_type, s, depth));

  case TERM_FST: {
    Term *r = term_alloc(TERM_FST);
    r->pair_fst = subst_at(body->pair_fst, s, depth);
    return r;
  }
  case TERM_SND: {
    Term *r = term_alloc(TERM_SND);
    r->pair_fst = subst_at(body->pair_fst, s, depth);
    return r;
  }

  case TERM_EQ:
    return term_eq(subst_at(body->eq_lhs, s, depth),
                   subst_at(body->eq_rhs, s, depth),
                   subst_at(body->eq_type, s, depth));

  case TERM_REFL: {
    Term *r = term_alloc(TERM_REFL);
    r->refl_val = subst_at(body->refl_val, s, depth);
    return r;
  }

  case TERM_SUBST:
    return term_subst(subst_at(body->subst_proof, s, depth),
                      subst_at(body->subst_motive, s, depth),
                      subst_at(body->subst_base, s, depth));

  case TERM_IF:
    return term_if(subst_at(body->if_cond, s, depth),
                   subst_at(body->if_then, s, depth),
                   subst_at(body->if_else, s, depth));

  case TERM_SUCC_T: {
    Term *r = term_alloc(TERM_SUCC_T);
    r->succ_pred = subst_at(body->succ_pred, s, depth);
    return r;
  }
  case TERM_NUM_LIT:
    return term_num_lit(body->num_lit);

  case TERM_NAT_ELIM:
    return term_nat_elim(subst_at(body->nelim_motive, s, depth),
                         subst_at(body->nelim_zero, s, depth),
                         subst_at(body->nelim_succ, s, depth),
                         subst_at(body->nelim_arg, s, depth));

  case TERM_ANN:
    return term_ann_rebuild(body, subst_at(body->ann_term, s, depth),
                            subst_at(body->ann_type, s, depth));
  }
  return term_clone(body);
}

Term *dep_subst_bvar(Term *body, Term *s) { return subst_at(body, s, 0); }

Term *dep_subst_fvar(Term *t, const char *name, Term *replacement) {
  if (!t)
    return NULL;
  switch (t->kind) {
  case TERM_FVAR:
    if (strcmp(t->fvar_name, name) == 0)
      return term_clone(replacement);
    return term_clone(t);

  case TERM_BVAR:
  case TERM_TYPE:
  case TERM_KIND:
  case TERM_LEVEL_UNIV:
  case TERM_NAT:
  case TERM_ZERO:
  case TERM_META:
  case TERM_HOLE:
  case TERM_EMBED:
    return term_clone(t);

  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA: {
    Term *dom = dep_subst_fvar(t->binder_dom, name, replacement);
    /* A nested binder with the same source name shadows the variable
     * being substituted. This is the named presentation of the usual
     * De Bruijn cutoff rule and preserves alpha-equivalence. */
    Term *body = strcmp(t->binder_name, name) == 0
                     ? term_clone(t->binder_body)
                     : dep_subst_fvar(t->binder_body, name, replacement);
    if (t->kind == TERM_PI)
      return term_pi(t->binder_name, dom, body, t->implicit);
    if (t->kind == TERM_LAM)
      return term_lam(t->binder_name, dom, body);
    return term_sigma(t->binder_name, dom, body);
  }

  case TERM_LET: {
    Term *ty = dep_subst_fvar(t->let_type, name, replacement);
    Term *val = dep_subst_fvar(t->let_val, name, replacement);
    Term *body = dep_subst_fvar(t->binder_body, name, replacement);
    return term_let(t->binder_name, ty, val, body);
  }

  case TERM_APP: {
    Term *fn = dep_subst_fvar(t->app_fn, name, replacement);
    Term **args = malloc(sizeof(Term *) * t->app_argc);
    for (int i = 0; i < t->app_argc; i++)
      args[i] = dep_subst_fvar(t->app_args[i], name, replacement);
    return term_app(fn, args, t->app_argc);
  }

  case TERM_PAIR:
    return term_pair(dep_subst_fvar(t->pair_fst, name, replacement),
                     dep_subst_fvar(t->pair_snd, name, replacement),
                     dep_subst_fvar(t->pair_type, name, replacement));

  case TERM_FST: {
    Term *r = term_alloc(TERM_FST);
    r->pair_fst = dep_subst_fvar(t->pair_fst, name, replacement);
    return r;
  }
  case TERM_SND: {
    Term *r = term_alloc(TERM_SND);
    r->pair_fst = dep_subst_fvar(t->pair_fst, name, replacement);
    return r;
  }

  case TERM_EQ:
    return term_eq(dep_subst_fvar(t->eq_lhs, name, replacement),
                   dep_subst_fvar(t->eq_rhs, name, replacement),
                   dep_subst_fvar(t->eq_type, name, replacement));

  case TERM_REFL: {
    Term *r = term_alloc(TERM_REFL);
    r->refl_val = dep_subst_fvar(t->refl_val, name, replacement);
    return r;
  }

  case TERM_SUBST:
    return term_subst(dep_subst_fvar(t->subst_proof, name, replacement),
                      dep_subst_fvar(t->subst_motive, name, replacement),
                      dep_subst_fvar(t->subst_base, name, replacement));

  case TERM_IF:
    return term_if(dep_subst_fvar(t->if_cond, name, replacement),
                   dep_subst_fvar(t->if_then, name, replacement),
                   dep_subst_fvar(t->if_else, name, replacement));

  case TERM_SUCC_T: {
    Term *r = term_alloc(TERM_SUCC_T);
    r->succ_pred = dep_subst_fvar(t->succ_pred, name, replacement);
    return r;
  }
  case TERM_NUM_LIT:
    return term_num_lit(t->num_lit);

  case TERM_NAT_ELIM:
    return term_nat_elim(dep_subst_fvar(t->nelim_motive, name, replacement),
                         dep_subst_fvar(t->nelim_zero, name, replacement),
                         dep_subst_fvar(t->nelim_succ, name, replacement),
                         dep_subst_fvar(t->nelim_arg, name, replacement));

  case TERM_ANN:
    return term_ann_rebuild(t, dep_subst_fvar(t->ann_term, name, replacement),
                            dep_subst_fvar(t->ann_type, name, replacement));
  }
  return term_clone(t);
}

Term *term_clone(Term *t) {
  if (!t)
    return NULL;
  switch (t->kind) {
  case TERM_BVAR:
    return term_bvar(t->bvar_index);
  case TERM_FVAR:
    return term_fvar(t->fvar_name);
  case TERM_TYPE:
    return term_type(level_clone(t->type_level));
  case TERM_KIND:
    return term_kind();
  case TERM_LEVEL_UNIV:
    return term_level_univ();
  case TERM_NAT:
    return term_nat();
  case TERM_ZERO:
    return term_zero();
  case TERM_META:
    return term_meta(t->meta_id);
  case TERM_HOLE:
    return term_hole();
  case TERM_EMBED:
    return term_embed(t->embed_type);
  case TERM_PI:
    return term_pi(t->binder_name, term_clone(t->binder_dom),
                   term_clone(t->binder_body), t->implicit);
  case TERM_LAM:
    return term_lam(t->binder_name, term_clone(t->binder_dom),
                    term_clone(t->binder_body));
  case TERM_SIGMA:
    return term_sigma(t->binder_name, term_clone(t->binder_dom),
                      term_clone(t->binder_body));
  case TERM_LET:
    return term_let(t->binder_name, term_clone(t->let_type),
                    term_clone(t->let_val), term_clone(t->binder_body));
  case TERM_APP: {
    Term **args = malloc(sizeof(Term *) * t->app_argc);
    for (int i = 0; i < t->app_argc; i++)
      args[i] = term_clone(t->app_args[i]);
    return term_app(term_clone(t->app_fn), args, t->app_argc);
  }
  case TERM_PAIR:
    return term_pair(term_clone(t->pair_fst), term_clone(t->pair_snd),
                     term_clone(t->pair_type));
  case TERM_FST:
    return term_fst(term_clone(t->pair_fst));
  case TERM_SND:
    return term_snd(term_clone(t->pair_fst));
  case TERM_EQ:
    return term_eq(term_clone(t->eq_lhs), term_clone(t->eq_rhs),
                   term_clone(t->eq_type));
  case TERM_REFL: {
    Term *r = term_alloc(TERM_REFL);
    r->refl_val = term_clone(t->refl_val);
    return r;
  }
  case TERM_SUBST:
    return term_subst(term_clone(t->subst_proof), term_clone(t->subst_motive),
                      term_clone(t->subst_base));
  case TERM_IF:
    return term_if(term_clone(t->if_cond), term_clone(t->if_then),
                   term_clone(t->if_else));
  case TERM_SUCC_T: {
    Term *r = term_alloc(TERM_SUCC_T);
    r->succ_pred = term_clone(t->succ_pred);
    return r;
  }
  case TERM_NUM_LIT:
    return term_num_lit(t->num_lit);
  case TERM_NAT_ELIM:
    return term_nat_elim(term_clone(t->nelim_motive), term_clone(t->nelim_zero),
                         term_clone(t->nelim_succ), term_clone(t->nelim_arg));
  case TERM_ANN:
    return term_ann_rebuild(t, term_clone(t->ann_term),
                            term_clone(t->ann_type));
  }
  return term_alloc(t->kind);
}

static Level *dep_abstract_level_metas(const Level *level, const int *meta_ids,
                                       int meta_count, int binder_depth) {
  if (!level)
    return NULL;

  switch (level->kind) {
  case LEVEL_CONST:
    return level_const(level->value);
  case LEVEL_VAR: {
    int index = level->var_id;
    if (index >= binder_depth) {
      if (meta_count > INT_MAX - index)
        return NULL;
      index += meta_count;
    }
    return level_var(index);
  }
  case LEVEL_META:
    for (int i = 0; i < meta_count; i++)
      if (level->var_id == meta_ids[i]) {
        if (meta_count > INT_MAX - binder_depth)
          return NULL;
        return level_var(binder_depth + meta_count - i - 1);
      }
    return level_meta(level->var_id);
  case LEVEL_MAX: {
    Level *left = dep_abstract_level_metas(level->left, meta_ids, meta_count,
                                           binder_depth);
    Level *right = dep_abstract_level_metas(level->right, meta_ids, meta_count,
                                            binder_depth);
    if (!left || !right) {
      level_free(left);
      level_free(right);
      return NULL;
    }
    return level_max(left, right);
  }
  case LEVEL_SUCC: {
    Level *base = dep_abstract_level_metas(level->left, meta_ids, meta_count,
                                           binder_depth);
    if (!base)
      return NULL;
    Level *successor = level_alloc(LEVEL_SUCC);
    successor->left = base;
    successor->value = level->value;
    return successor;
  }
  }
  return NULL;
}

static Term *dep_abstract_type_metas(const Term *term, const int *meta_ids,
                                     int meta_count, int binder_depth) {
  if (!term)
    return NULL;

  Term *result = NULL;
  switch (term->kind) {
  case TERM_BVAR: {
    int index = term->bvar_index;
    if (index >= binder_depth) {
      if (meta_count > INT_MAX - index)
        return NULL;
      index += meta_count;
    }
    result = term_bvar(index);
    break;
  }
  case TERM_FVAR:
    result = term_fvar(term->fvar_name);
    break;
  case TERM_TYPE:
    result = term_type(dep_abstract_level_metas(term->type_level, meta_ids,
                                                meta_count, binder_depth));
    break;
  case TERM_KIND:
    result = term_kind();
    break;
  case TERM_LEVEL_UNIV:
    result = term_level_univ();
    break;
  case TERM_PI:
    result = term_pi(term->binder_name,
                     dep_abstract_type_metas(term->binder_dom, meta_ids,
                                             meta_count, binder_depth),
                     dep_abstract_type_metas(term->binder_body, meta_ids,
                                             meta_count, binder_depth + 1),
                     term->implicit);
    break;
  case TERM_LAM:
    result = term_lam(term->binder_name,
                      dep_abstract_type_metas(term->binder_dom, meta_ids,
                                              meta_count, binder_depth),
                      dep_abstract_type_metas(term->binder_body, meta_ids,
                                              meta_count, binder_depth + 1));
    break;
  case TERM_SIGMA:
    result = term_sigma(term->binder_name,
                        dep_abstract_type_metas(term->binder_dom, meta_ids,
                                                meta_count, binder_depth),
                        dep_abstract_type_metas(term->binder_body, meta_ids,
                                                meta_count, binder_depth + 1));
    break;
  case TERM_LET:
    result = term_let(term->binder_name,
                      dep_abstract_type_metas(term->let_type, meta_ids,
                                              meta_count, binder_depth),
                      dep_abstract_type_metas(term->let_val, meta_ids,
                                              meta_count, binder_depth),
                      dep_abstract_type_metas(term->binder_body, meta_ids,
                                              meta_count, binder_depth + 1));
    break;
  case TERM_APP: {
    Term **args = calloc((size_t)term->app_argc, sizeof(*args));
    if (!args)
      return NULL;
    for (int i = 0; i < term->app_argc; i++)
      args[i] = dep_abstract_type_metas(term->app_args[i], meta_ids, meta_count,
                                        binder_depth);
    result = term_app(dep_abstract_type_metas(term->app_fn, meta_ids,
                                              meta_count, binder_depth),
                      args, term->app_argc);
    break;
  }
  case TERM_PAIR:
    result = term_pair(dep_abstract_type_metas(term->pair_fst, meta_ids,
                                               meta_count, binder_depth),
                       dep_abstract_type_metas(term->pair_snd, meta_ids,
                                               meta_count, binder_depth),
                       dep_abstract_type_metas(term->pair_type, meta_ids,
                                               meta_count, binder_depth));
    break;
  case TERM_FST:
    result = term_fst(dep_abstract_type_metas(term->pair_fst, meta_ids,
                                              meta_count, binder_depth));
    break;
  case TERM_SND:
    result = term_snd(dep_abstract_type_metas(term->pair_fst, meta_ids,
                                              meta_count, binder_depth));
    break;
  case TERM_EQ:
    result = term_eq(dep_abstract_type_metas(term->eq_lhs, meta_ids, meta_count,
                                             binder_depth),
                     dep_abstract_type_metas(term->eq_rhs, meta_ids, meta_count,
                                             binder_depth),
                     dep_abstract_type_metas(term->eq_type, meta_ids,
                                             meta_count, binder_depth));
    break;
  case TERM_REFL: {
    result = term_alloc(TERM_REFL);
    result->refl_val = dep_abstract_type_metas(term->refl_val, meta_ids,
                                               meta_count, binder_depth);
    break;
  }
  case TERM_SUBST:
    result = term_subst(dep_abstract_type_metas(term->subst_proof, meta_ids,
                                                meta_count, binder_depth),
                        dep_abstract_type_metas(term->subst_motive, meta_ids,
                                                meta_count, binder_depth),
                        dep_abstract_type_metas(term->subst_base, meta_ids,
                                                meta_count, binder_depth));
    break;
  case TERM_NAT:
    result = term_nat();
    break;
  case TERM_ZERO:
    result = term_zero();
    break;
  case TERM_SUCC_T:
    result = term_succ(dep_abstract_type_metas(term->succ_pred, meta_ids,
                                               meta_count, binder_depth));
    break;
  case TERM_NUM_LIT:
    result = term_num_lit(term->num_lit);
    break;
  case TERM_NAT_ELIM:
    result = term_nat_elim(dep_abstract_type_metas(term->nelim_motive, meta_ids,
                                                   meta_count, binder_depth),
                           dep_abstract_type_metas(term->nelim_zero, meta_ids,
                                                   meta_count, binder_depth),
                           dep_abstract_type_metas(term->nelim_succ, meta_ids,
                                                   meta_count, binder_depth),
                           dep_abstract_type_metas(term->nelim_arg, meta_ids,
                                                   meta_count, binder_depth));
    break;
  case TERM_IF:
    result = term_if(dep_abstract_type_metas(term->if_cond, meta_ids,
                                             meta_count, binder_depth),
                     dep_abstract_type_metas(term->if_then, meta_ids,
                                             meta_count, binder_depth),
                     dep_abstract_type_metas(term->if_else, meta_ids,
                                             meta_count, binder_depth));
    break;
  case TERM_META:
    for (int i = 0; i < meta_count; i++)
      if (term->meta_id == meta_ids[i]) {
        result = term_bvar(binder_depth + meta_count - i - 1);
        break;
      }
    if (!result)
      result = term_meta(term->meta_id);
    break;
  case TERM_HOLE:
    result = term_hole();
    break;
  case TERM_EMBED:
    result = term_embed(term->embed_type);
    break;
  case TERM_ANN:
    result =
        term_ann_rebuild((Term *)term,
                         dep_abstract_type_metas(term->ann_term, meta_ids,
                                                 meta_count, binder_depth),
                         dep_abstract_type_metas(term->ann_type, meta_ids,
                                                 meta_count, binder_depth));
    break;
  }

  if (result) {
    result->line = term->line;
    result->col = term->col;
    result->source_ast = term->source_ast;
  }
  return result;
}

static bool dep_abstract_miller_args(Term *term, const int *levels,
                                     const int *meta_ids, int arg_count,
                                     int quote_depth, int binder_depth) {
  if (!term)
    return true;
  switch (term->kind) {
  case TERM_BVAR: {
    if (term->bvar_index < binder_depth)
      return true;
    int free_index = term->bvar_index - binder_depth;
    if (free_index >= quote_depth)
      return false;
    int level = quote_depth - free_index - 1;
    for (int i = 0; i < arg_count; i++) {
      if (levels[i] == level) {
        term->bvar_index = binder_depth + arg_count - i - 1;
        return true;
      }
    }
    return false;
  }
  case TERM_META:
    for (int i = 0; i < arg_count; i++) {
      if (meta_ids[i] == term->meta_id) {
        term->kind = TERM_BVAR;
        term->bvar_index = binder_depth + arg_count - i - 1;
        term->meta_id = 0;
        return true;
      }
    }
    return true;
  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA:
    return dep_abstract_miller_args(term->binder_dom, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->binder_body, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth + 1);
  case TERM_LET:
    return dep_abstract_miller_args(term->let_type, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->let_val, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->binder_body, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth + 1);
  case TERM_APP:
    if (!dep_abstract_miller_args(term->app_fn, levels, meta_ids, arg_count,
                                  quote_depth, binder_depth))
      return false;
    for (int i = 0; i < term->app_argc; i++)
      if (!dep_abstract_miller_args(term->app_args[i], levels, meta_ids,
                                    arg_count, quote_depth, binder_depth))
        return false;
    return true;
  case TERM_PAIR:
    return dep_abstract_miller_args(term->pair_fst, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->pair_snd, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->pair_type, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth);
  case TERM_FST:
  case TERM_SND:
    return dep_abstract_miller_args(term->pair_fst, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth);
  case TERM_EQ:
    return dep_abstract_miller_args(term->eq_lhs, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->eq_rhs, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->eq_type, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth);
  case TERM_REFL:
    return dep_abstract_miller_args(term->refl_val, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth);
  case TERM_SUBST:
    return dep_abstract_miller_args(term->subst_proof, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->subst_motive, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->subst_base, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth);
  case TERM_SUCC_T:
    return dep_abstract_miller_args(term->succ_pred, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth);
  case TERM_NAT_ELIM:
    return dep_abstract_miller_args(term->nelim_motive, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->nelim_zero, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->nelim_succ, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->nelim_arg, levels, meta_ids,
                                    arg_count, quote_depth, binder_depth);
  case TERM_IF:
    return dep_abstract_miller_args(term->if_cond, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->if_then, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->if_else, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth);
  case TERM_ANN:
    return dep_abstract_miller_args(term->ann_term, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth) &&
           dep_abstract_miller_args(term->ann_type, levels, meta_ids, arg_count,
                                    quote_depth, binder_depth);
  case TERM_FVAR:
  case TERM_TYPE:
  case TERM_KIND:
  case TERM_LEVEL_UNIV:
  case TERM_NAT:
  case TERM_ZERO:
  case TERM_NUM_LIT:
  case TERM_HOLE:
  case TERM_EMBED:
    return true;
  }
  return false;
}

void term_free(Term *t) {
  if (!t)
    return;
  free(t->fvar_name);
  free(t->binder_name);
  level_free(t->type_level);
  term_free(t->binder_dom);
  term_free(t->binder_body);
  term_free(t->let_type);
  term_free(t->let_val);
  term_free(t->app_fn);
  if (t->app_args) {
    for (int i = 0; i < t->app_argc; i++)
      term_free(t->app_args[i]);
    free(t->app_args);
  }
  term_free(t->pair_fst);
  term_free(t->pair_snd);
  term_free(t->pair_type);
  term_free(t->eq_lhs);
  term_free(t->eq_rhs);
  term_free(t->eq_type);
  term_free(t->refl_val);
  term_free(t->subst_proof);
  term_free(t->subst_motive);
  term_free(t->subst_base);
  term_free(t->if_cond);
  term_free(t->if_then);
  term_free(t->if_else);
  term_free(t->succ_pred);
  term_free(t->nelim_motive);
  term_free(t->nelim_zero);
  term_free(t->nelim_succ);
  term_free(t->nelim_arg);
  term_free(t->ann_term);
  term_free(t->ann_type);
  // embed_type is not owned — it belongs to the type registry
  free(t);
}

const char *term_to_string(Term *t) {
  static char bufs[128][4096];
  static int buf_idx = 0;
  char *buf = bufs[buf_idx];
  buf_idx = (buf_idx + 1) % 128;
  if (!t) {
    return "?";
  }
  switch (t->kind) {
  case TERM_BVAR:
    snprintf(buf, 4096, "#%d", t->bvar_index);
    return buf;
  case TERM_FVAR:
    return t->fvar_name ? t->fvar_name : "?";
  case TERM_TYPE:
    snprintf(buf, 4096, "Type %s", level_to_string(t->type_level));
    return buf;
  case TERM_KIND:
    return "Kind";
  case TERM_LEVEL_UNIV:
    return "LevelUniv";
  case TERM_NAT:
    return "Nat";
  case TERM_ZERO:
    return "zero";
  case TERM_META:
    snprintf(buf, 4096, "?%d", t->meta_id);
    return buf;
  case TERM_HOLE:
    return "_";
  case TERM_EMBED:
    return type_to_string(t->embed_type);
  case TERM_PI:
    snprintf(buf, 4096, "Π(%s : %s). %s", t->binder_name ? t->binder_name : "_",
             term_to_string(t->binder_dom), term_to_string(t->binder_body));
    return buf;
  case TERM_LAM:
    snprintf(buf, 4096, "λ(%s : %s). %s", t->binder_name ? t->binder_name : "_",
             term_to_string(t->binder_dom), term_to_string(t->binder_body));
    return buf;
  case TERM_SIGMA:
    snprintf(buf, 4096, "Σ(%s : %s). %s", t->binder_name ? t->binder_name : "_",
             term_to_string(t->binder_dom), term_to_string(t->binder_body));
    return buf;
  case TERM_APP: {
    int offset = snprintf(buf, 4096, "(%s", term_to_string(t->app_fn));
    if (offset < 0) {
      buf[0] = '\0';
      return buf;
    }
    for (int i = 0; i < t->app_argc && offset >= 0 && offset < 4095; i++) {
      int added = snprintf(buf + offset, (size_t)(4096 - offset), " %s",
                           term_to_string(t->app_args[i]));
      if (added < 0) {
        buf[0] = '\0';
        return buf;
      }
      offset += added;
    }
    if (offset >= 0 && offset < 4095)
      snprintf(buf + offset, (size_t)(4096 - offset), ")");
    return buf;
  }
  case TERM_PAIR:
    snprintf(buf, 4096, "⟨%s, %s⟩", term_to_string(t->pair_fst),
             term_to_string(t->pair_snd));
    return buf;
  case TERM_FST:
    snprintf(buf, 4096, "fst(%s)", term_to_string(t->pair_fst));
    return buf;
  case TERM_SND:
    snprintf(buf, 4096, "snd(%s)", term_to_string(t->pair_fst));
    return buf;
  case TERM_EQ:
    snprintf(buf, 4096, "%s ≡ %s", term_to_string(t->eq_lhs),
             term_to_string(t->eq_rhs));
    return buf;
  case TERM_REFL:
    snprintf(buf, 4096, "refl %s", term_to_string(t->refl_val));
    return buf;
  case TERM_SUCC_T: {
    int n = 0;
    Term *curr = t;
    while (curr->kind == TERM_SUCC_T) {
      n++;
      curr = curr->succ_pred;
    }
    if (curr->kind == TERM_ZERO) {
      snprintf(buf, 4096, "%d", n);
    } else {
      snprintf(buf, 4096, "%d + %s", n, term_to_string(curr));
    }
    return buf;
  }
  case TERM_NUM_LIT:
    snprintf(buf, 4096, "%llu", t->num_lit);
    return buf;
  case TERM_NAT_ELIM:
    snprintf(buf, 4096, "Nat-elim(%s, %s, %s, %s)",
             term_to_string(t->nelim_motive), term_to_string(t->nelim_zero),
             term_to_string(t->nelim_succ), term_to_string(t->nelim_arg));
    return buf;
  case TERM_IF:
    snprintf(buf, 4096, "if %s then %s else %s", term_to_string(t->if_cond),
             term_to_string(t->if_then), term_to_string(t->if_else));
    return buf;
  case TERM_LET:
    snprintf(buf, 4096, "let %s := %s in %s",
             t->binder_name ? t->binder_name : "_", term_to_string(t->let_val),
             term_to_string(t->binder_body));
    return buf;
  case TERM_SUBST:
    snprintf(buf, 4096, "subst(%s, %s, %s)", term_to_string(t->subst_proof),
             term_to_string(t->subst_motive), term_to_string(t->subst_base));
    return buf;
  case TERM_ANN:
    snprintf(buf, 4096, "(%s : %s)", term_to_string(t->ann_term),
             term_to_string(t->ann_type));
    return buf;
  }
  return "?";
}

bool terms_syntactically_equal(Term *a, Term *b) {
  if (!a && !b)
    return true;
  if (!a || !b)
    return false;
  if (a->kind != b->kind)
    return false;
  switch (a->kind) {
  case TERM_BVAR:
    return a->bvar_index == b->bvar_index;
  case TERM_FVAR:
    return strcmp(a->fvar_name, b->fvar_name) == 0;
  case TERM_TYPE:
    return levels_equal(a->type_level, b->type_level);
  case TERM_KIND:
  case TERM_LEVEL_UNIV:
    return true;
  case TERM_NAT:
    return true;
  case TERM_ZERO:
    return true;
  case TERM_META:
    return a->meta_id == b->meta_id;
  case TERM_HOLE:
    return false; // two holes are never the same
  case TERM_EMBED:
    return types_equal(a->embed_type, b->embed_type);
  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA:
    return terms_syntactically_equal(a->binder_dom, b->binder_dom) &&
           terms_syntactically_equal(a->binder_body, b->binder_body);
  case TERM_LET:
    return terms_syntactically_equal(a->let_type, b->let_type) &&
           terms_syntactically_equal(a->let_val, b->let_val) &&
           terms_syntactically_equal(a->binder_body, b->binder_body);
  case TERM_APP:
    if (a->app_argc != b->app_argc)
      return false;
    if (!terms_syntactically_equal(a->app_fn, b->app_fn))
      return false;
    for (int i = 0; i < a->app_argc; i++)
      if (!terms_syntactically_equal(a->app_args[i], b->app_args[i]))
        return false;
    return true;
  case TERM_PAIR:
    return terms_syntactically_equal(a->pair_fst, b->pair_fst) &&
           terms_syntactically_equal(a->pair_snd, b->pair_snd);
  case TERM_EQ:
    return terms_syntactically_equal(a->eq_lhs, b->eq_lhs) &&
           terms_syntactically_equal(a->eq_rhs, b->eq_rhs);
  case TERM_REFL:
    return terms_syntactically_equal(a->refl_val, b->refl_val);
  case TERM_IF:
    return terms_syntactically_equal(a->if_cond, b->if_cond) &&
           terms_syntactically_equal(a->if_then, b->if_then) &&
           terms_syntactically_equal(a->if_else, b->if_else);
  case TERM_SUCC_T:
    return terms_syntactically_equal(a->succ_pred, b->succ_pred);
  case TERM_NUM_LIT:
    return a->num_lit == b->num_lit;
  default:
    return true;
  }
}

/// Semantic environment

EvalEnv *eval_env_empty(void) {
  EvalEnv *e = calloc(1, sizeof(EvalEnv));
  e->head = NULL;
  e->level = 0;
  return e;
}

EvalEnv *eval_env_extend(EvalEnv *e, Value *v) {
  EvalEnv *ne = malloc(sizeof(EvalEnv));
  EvalEnvEntry *entry = malloc(sizeof(EvalEnvEntry));
  entry->val = v;
  entry->next = e ? e->head : NULL;
  ne->head = entry;
  ne->level = e ? e->level + 1 : 1;
  return ne;
}

Value *eval_env_lookup(EvalEnv *e, int index) {
  if (!e)
    return NULL;
  EvalEnvEntry *cur = e->head;
  for (int i = 0; i < index && cur; i++)
    cur = cur->next;
  return cur ? cur->val : NULL;
}

void eval_env_free(EvalEnv *e) {
  if (!e)
    return;
  EvalEnvEntry *cur = e->head;
  while (cur) {
    EvalEnvEntry *next = cur->next;
    free(cur);
    cur = next;
  }
  free(e);
}

void eval_env_discard_top(EvalEnv *e) {
  if (!e)
    return;
  if (e->head) {
    EvalEnvEntry *old = e->head;
    e->head = old->next;
    free(old);
  }
  free(e);
}

EvalEnv *eval_env_clone(EvalEnv *e) {
  if (!e)
    return eval_env_empty();
  EvalEnv *ne = malloc(sizeof(EvalEnv));
  ne->level = e->level;
  ne->head = NULL;
  EvalEnvEntry **tail = &ne->head;
  for (EvalEnvEntry *cur = e->head; cur; cur = cur->next) {
    EvalEnvEntry *entry = malloc(sizeof(EvalEnvEntry));
    entry->val = cur->val;
    entry->next = NULL;
    *tail = entry;
    tail = &entry->next;
  }
  return ne;
}

/// Values and closures

typedef struct DepValueArena {
  Value **items;
  size_t count;
  size_t capacity;
  Term **retained_terms;
  size_t retained_term_count;
  size_t retained_term_capacity;
} DepValueArena;

static MONAD_THREAD_LOCAL DepValueArena *g_dep_value_arena;

static void dep_value_arena_retain_term(Term *term) {
  DepValueArena *arena = g_dep_value_arena;
  if (!arena || !term)
    return;
  if (arena->retained_term_count == arena->retained_term_capacity) {
    size_t capacity =
        arena->retained_term_capacity ? arena->retained_term_capacity * 2 : 128;
    Term **terms = realloc(arena->retained_terms, capacity * sizeof(*terms));
    if (!terms)
      return;
    arena->retained_terms = terms;
    arena->retained_term_capacity = capacity;
  }
  arena->retained_terms[arena->retained_term_count++] = term;
}

static Value *val_alloc(ValKind kind) {
  Value *v = calloc(1, sizeof(Value));
  if (v && g_dep_value_arena) {
    if (g_dep_value_arena->count == g_dep_value_arena->capacity) {
      size_t capacity =
          g_dep_value_arena->capacity ? g_dep_value_arena->capacity * 2 : 1024;
      Value **items =
          realloc(g_dep_value_arena->items, capacity * sizeof(*items));
      if (items) {
        g_dep_value_arena->items = items;
        g_dep_value_arena->capacity = capacity;
      }
    }
    if (g_dep_value_arena->count < g_dep_value_arena->capacity)
      g_dep_value_arena->items[g_dep_value_arena->count++] = v;
  }
  v->kind = kind;
  return v;
}

Value *val_universe(Level *level) {
  Value *v = val_alloc(VAL_UNIVERSE);
  v->level = level;
  return v;
}

Value *val_universe_n(int n) { return val_universe(level_const(n)); }

Value *val_level_univ(void) { return val_alloc(VAL_LEVEL_UNIV); }

Value *val_pi(const char *name, Value *dom, Closure body, Implicitness impl) {
  Value *v = val_alloc(VAL_PI);
  v->binder_name = name ? strdup(name) : strdup("_");
  v->domain = dom;
  body.binder_name = v->binder_name;
  v->closure = body;
  v->implicit = impl;
  return v;
}

Value *val_sigma(const char *name, Value *dom, Closure body) {
  Value *v = val_alloc(VAL_SIGMA);
  v->binder_name = name ? strdup(name) : strdup("_");
  v->domain = dom;
  body.binder_name = v->binder_name;
  v->closure = body;
  return v;
}

Value *val_lam(const char *name, Value *dom, Closure body) {
  Value *v = val_alloc(VAL_LAM);
  v->binder_name = name ? strdup(name) : strdup("_");
  v->domain = dom;
  body.binder_name = v->binder_name;
  v->closure = body;
  return v;
}

Value *val_pair(Value *fst, Value *snd) {
  Value *v = val_alloc(VAL_PAIR);
  v->fst = fst;
  v->snd = snd;
  return v;
}

Value *val_nat(void) { return val_alloc(VAL_NAT); }
Value *val_zero(void) { return val_alloc(VAL_ZERO); }

Value *val_succ(Value *pred) {
  Value *v = val_alloc(VAL_SUCC);
  v->pred = pred;
  return v;
}

Value *val_num_lit(unsigned long long n) {
  Value *v = val_alloc(VAL_NUM_LIT);
  v->num_lit = n;
  return v;
}

Value *val_eq(Value *lhs, Value *rhs, Value *type) {
  Value *v = val_alloc(VAL_EQ);
  v->eq_lhs = lhs;
  v->eq_rhs = rhs;
  v->eq_type_val = type;
  return v;
}

Value *val_refl(Value *v_) {
  Value *v = val_alloc(VAL_REFL);
  v->refl_val = v_;
  return v;
}

Value *val_if(Value *c, Value *t, Value *e) {
  Value *v = val_alloc(VAL_IF);
  v->if_cond_val = c;
  v->if_then_val = t;
  v->if_else_val = e;
  return v;
}

Spine val_spine_empty(void) {
  Spine sp = {.args = NULL, .count = 0, .cap = 0};
  return sp;
}

void val_spine_push(Spine *sp, Value *arg) {
  if (sp->count >= sp->cap) {
    sp->cap = sp->cap ? sp->cap * 2 : 4;
    sp->args = realloc(sp->args, sizeof(Value *) * sp->cap);
  }
  sp->args[sp->count++] = arg;
}

Spine val_spine_clone(Spine sp) {
  Spine ns = val_spine_empty();
  for (int i = 0; i < sp.count; i++)
    val_spine_push(&ns, sp.args[i]);
  return ns;
}

void val_spine_free(Spine sp) { free(sp.args); }

Value *val_neutral(const char *name, int level, Spine spine) {
  Value *v = val_alloc(VAL_NEUTRAL);
  v->neutral_name = strdup(name ? name : "?null");
  v->neutral_level = level;
  v->spine = spine;
  return v;
}

Value *val_meta(int id, Spine spine) {
  Value *v = val_alloc(VAL_META);
  v->meta_id = id;
  v->spine = spine;
  return v;
}

Value *val_embed(Type *t) {
  Value *v = val_alloc(VAL_EMBED);
  v->embed_type = t;
  return v;
}

void val_free(Value *v) {
  if (!v)
    return;
  if (g_dep_value_arena) {
    for (size_t i = 0; i < g_dep_value_arena->count; i++) {
      if (g_dep_value_arena->items[i] == v) {
        g_dep_value_arena->items[i] =
            g_dep_value_arena->items[--g_dep_value_arena->count];
        break;
      }
    }
  }
  free(v->binder_name);
  free(v->neutral_name);
  level_free(v->level);
  free(v->spine.args);
  /* NOTE: We do NOT recursively free Values because they are shared
   * across the semantic environment.  The allocator/GC is responsible.
   * For now (single-pass compilation) we accept the leak; a precise
   * ref-counted or arena allocator is the correct production solution. */
  free(v);
}

Value *dep_closure_apply(Closure c, Value *arg) {
  if (arg && c.binder_is_level)
    arg->is_level_value = true;
  int quote_depth = c.env ? c.env->level : 0;
  if (arg && arg->kind == VAL_NEUTRAL && arg->neutral_level >= quote_depth)
    quote_depth = arg->neutral_level + 1;
  Term *argument = c.binder_name ? dep_quote(arg, quote_depth, NULL) : NULL;
  Term *body = argument ? dep_subst_fvar(c.body, c.binder_name, argument)
                        : term_clone(c.body);
  EvalEnv *new_env = eval_env_extend(c.env, arg);
  Value *result = dep_eval(body, new_env, NULL);
  eval_env_discard_top(new_env);
  term_free(argument);
  dep_value_arena_retain_term(body);
  return result;
}

/// Metavariable context

MetaCtx *meta_ctx_create(void) {
  MetaCtx *m = calloc(1, sizeof(MetaCtx));
  m->cap = 64;
  m->entries = calloc(m->cap, sizeof(MetaEntry));
  m->next_level_var_id = INT_MIN;
  m->count = 0;
  return m;
}

void meta_ctx_free(MetaCtx *mctx) {
  if (!mctx)
    return;
  for (int i = 0; i < mctx->count; i++) {
    free(mctx->entries[i].hint);
    term_free(mctx->entries[i].solution);
    level_free(mctx->entries[i].level_solution);
    eval_env_free(mctx->entries[i].environment);
  }
  free(mctx->entries);
  free(mctx);
}

static int meta_fresh_in_environment(MetaCtx *mctx, Value *type, int depth,
                                     EvalEnv *environment, const char *hint) {
  if (mctx->count >= mctx->cap) {
    mctx->cap *= 2;
    mctx->entries = realloc(mctx->entries, sizeof(MetaEntry) * mctx->cap);
  }
  int id = mctx->count++;
  MetaEntry *e = &mctx->entries[id];
  e->id = id;
  e->state = META_UNSOLVED;
  e->type = type;
  e->solution = NULL;
  e->level_solution = NULL;
  e->environment = environment ? eval_env_clone(environment) : NULL;
  e->depth = depth;
  e->scope_depth = depth;
  e->hint = hint ? strdup(hint) : NULL;
  if (getenv("MONAD_DEP_DEBUG"))
    fprintf(stderr, "[dep-meta-new] ?%d depth=%d hint=%s\n", id, depth,
            hint ? hint : "(none)");
  return id;
}

int meta_fresh(MetaCtx *mctx, Value *type, int depth, const char *hint) {
  return meta_fresh_in_environment(mctx, type, depth, NULL, hint);
}

static int dep_meta_fresh(DepCtx *ctx, Value *type, const char *hint) {
  return meta_fresh_in_environment(ctx->mctx, type, ctx->depth, ctx->env, hint);
}

MetaEntry *meta_lookup(MetaCtx *mctx, int id) {
  if (!mctx || id < 0 || id >= mctx->count)
    return NULL;
  return &mctx->entries[id];
}

static Level *level_resolve_metas(Level *level, MetaCtx *mctx, unsigned depth) {
  if (!level || depth > 1024)
    return level_clone(level);
  if (level->kind == LEVEL_META) {
    MetaEntry *entry = meta_lookup(mctx, level->var_id);
    if (entry && entry->level_solution)
      return level_resolve_metas(entry->level_solution, mctx, depth + 1);
    return level_meta(level->var_id);
  }
  if (level->kind == LEVEL_MAX)
    return level_max(level_resolve_metas(level->left, mctx, depth + 1),
                     level_resolve_metas(level->right, mctx, depth + 1));
  if (level->kind == LEVEL_SUCC) {
    Level *base = level_resolve_metas(level->left, mctx, depth + 1);
    if (base && base->kind == LEVEL_CONST && base->value >= 0 &&
        level->value >= 0 && level->value <= INT_MAX - base->value) {
      int value = base->value + level->value;
      level_free(base);
      return level_const(value);
    }
    Level *successor = level_alloc(LEVEL_SUCC);
    successor->left = base;
    successor->value = level->value;
    return successor;
  }
  return level_clone(level);
}

static bool level_contains_meta(Level *level, int meta_id, MetaCtx *mctx,
                                unsigned depth) {
  if (!level || depth > 1024)
    return false;
  if (level->kind == LEVEL_META) {
    if (level->var_id == meta_id)
      return true;
    MetaEntry *entry = meta_lookup(mctx, level->var_id);
    return entry && entry->level_solution &&
           level_contains_meta(entry->level_solution, meta_id, mctx, depth + 1);
  }
  return level_contains_meta(level->left, meta_id, mctx, depth + 1) ||
         level_contains_meta(level->right, meta_id, mctx, depth + 1);
}

static bool level_assign_meta(MetaCtx *mctx, int meta_id, Level *solution) {
  MetaEntry *entry = meta_lookup(mctx, meta_id);
  if (!entry || entry->state != META_UNSOLVED || entry->level_solution ||
      !entry->type || entry->type->kind != VAL_LEVEL_UNIV || !solution ||
      level_contains_meta(solution, meta_id, mctx, 0))
    return false;
  entry->level_solution = level_clone(solution);
  return entry->level_solution != NULL;
}

static bool level_unify(MetaCtx *mctx, Level *left, Level *right) {
  Level *resolved_left = level_resolve_metas(left, mctx, 0);
  Level *resolved_right = level_resolve_metas(right, mctx, 0);
  bool unified = false;
  if (resolved_left && resolved_left->kind == LEVEL_META && resolved_right &&
      resolved_right->kind == LEVEL_META &&
      resolved_left->var_id == resolved_right->var_id) {
    unified = true;
  } else if (resolved_left && resolved_left->kind == LEVEL_META) {
    unified = level_assign_meta(mctx, resolved_left->var_id, resolved_right);
  } else if (resolved_right && resolved_right->kind == LEVEL_META) {
    unified = level_assign_meta(mctx, resolved_right->var_id, resolved_left);
  } else {
    unified = levels_equal(resolved_left, resolved_right);
  }
  level_free(resolved_left);
  level_free(resolved_right);
  return unified;
}

static bool level_constrain_leq(MetaCtx *mctx, Level *left, Level *right) {
  Level *resolved_left = level_resolve_metas(left, mctx, 0);
  Level *resolved_right = level_resolve_metas(right, mctx, 0);
  bool constrained;
  if (resolved_left && resolved_left->kind == LEVEL_META && resolved_right &&
      resolved_right->kind == LEVEL_META &&
      resolved_left->var_id == resolved_right->var_id) {
    constrained = true;
  } else if (resolved_left && resolved_left->kind == LEVEL_META) {
    constrained =
        level_assign_meta(mctx, resolved_left->var_id, resolved_right);
  } else if (resolved_right && resolved_right->kind == LEVEL_META) {
    constrained =
        level_assign_meta(mctx, resolved_right->var_id, resolved_left);
  } else {
    constrained = level_leq(resolved_left, resolved_right);
  }
  level_free(resolved_left);
  level_free(resolved_right);
  return constrained;
}

static Level *level_substitute_env(Level *level, EvalEnv *env, MetaCtx *mctx,
                                   unsigned depth) {
  if (!level || depth > 1024)
    return level_clone(level);
  if (level->kind == LEVEL_VAR) {
    Value *value = eval_env_lookup(env, level->var_id);
    if (!value || !value->is_level_value)
      return level_clone(level);
    if (value->kind == VAL_META) {
      MetaEntry *entry = meta_lookup(mctx, value->meta_id);
      if (entry && entry->level_solution)
        return level_resolve_metas(entry->level_solution, mctx, 0);
      return level_meta(value->meta_id);
    }
    if (value->kind == VAL_NEUTRAL && value->neutral_level >= 0)
      return level_var(value->neutral_level);
    if (value->kind == VAL_NUM_LIT && value->num_lit <= INT_MAX)
      return level_const((int)value->num_lit);
    return level_clone(level);
  }
  if (level->kind == LEVEL_MAX)
    return level_max(level_substitute_env(level->left, env, mctx, depth + 1),
                     level_substitute_env(level->right, env, mctx, depth + 1));
  if (level->kind == LEVEL_SUCC) {
    Level *base = level_substitute_env(level->left, env, mctx, depth + 1);
    if (base && base->kind == LEVEL_CONST && base->value >= 0 &&
        level->value >= 0 && level->value <= INT_MAX - base->value) {
      int value = base->value + level->value;
      level_free(base);
      return level_const(value);
    }
    Level *successor = level_alloc(LEVEL_SUCC);
    successor->left = base;
    successor->value = level->value;
    return successor;
  }
  return level_clone(level);
}

static bool term_has_free_bvar(Term *term, int binder_depth);

bool meta_solve(MetaCtx *mctx, int id, Term *solution) {
  MetaEntry *e = meta_lookup(mctx, id);
  if (!e || e->state == META_SOLVED || e->level_solution || !solution)
    return false;
  if (e->environment)
    return meta_solve_scoped(mctx, id, solution, e->depth);
  // Solved metas are re-evaluated in an empty environment. Do not store
  // solutions that capture local De Bruijn variables or the meta itself.
  if (term_has_free_bvar(solution, 0) || term_occurs_meta(id, solution))
    return false;
  EvalEnv *empty = eval_env_empty();
  bool occurs = meta_occurs(mctx, id, dep_eval(solution, empty, mctx));
  eval_env_free(empty);
  if (occurs)
    return false;
  e->state = META_SOLVED;
  e->solution = term_clone(solution);
  return true;
}

bool term_occurs_meta(int id, Term *t) {
  if (!t)
    return false;
  switch (t->kind) {
  case TERM_META:
    return t->meta_id == id;
  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA:
    return term_occurs_meta(id, t->binder_dom) ||
           term_occurs_meta(id, t->binder_body);
  case TERM_APP:
    if (term_occurs_meta(id, t->app_fn))
      return true;
    for (int i = 0; i < t->app_argc; i++) {
      if (term_occurs_meta(id, t->app_args[i]))
        return true;
    }
    return false;
  case TERM_LET:
    return term_occurs_meta(id, t->let_type) ||
           term_occurs_meta(id, t->let_val) ||
           term_occurs_meta(id, t->binder_body);
  case TERM_PAIR:
    return term_occurs_meta(id, t->pair_fst) ||
           term_occurs_meta(id, t->pair_snd) ||
           term_occurs_meta(id, t->pair_type);
  case TERM_FST:
  case TERM_SND:
    return term_occurs_meta(id, t->pair_fst);
  case TERM_EQ:
    return term_occurs_meta(id, t->eq_lhs) || term_occurs_meta(id, t->eq_rhs) ||
           term_occurs_meta(id, t->eq_type);
  case TERM_REFL:
    return term_occurs_meta(id, t->refl_val);
  case TERM_SUBST:
    return term_occurs_meta(id, t->subst_proof) ||
           term_occurs_meta(id, t->subst_motive) ||
           term_occurs_meta(id, t->subst_base);
  case TERM_IF:
    return term_occurs_meta(id, t->if_cond) ||
           term_occurs_meta(id, t->if_then) || term_occurs_meta(id, t->if_else);
  case TERM_SUCC_T:
    return term_occurs_meta(id, t->succ_pred);
  case TERM_NAT_ELIM:
    return term_occurs_meta(id, t->nelim_motive) ||
           term_occurs_meta(id, t->nelim_zero) ||
           term_occurs_meta(id, t->nelim_succ) ||
           term_occurs_meta(id, t->nelim_arg);
  case TERM_ANN:
    return term_occurs_meta(id, t->ann_term) ||
           term_occurs_meta(id, t->ann_type);
  default:
    return false;
  }
}

static bool term_has_free_bvar(Term *term, int binder_depth) {
  if (!term)
    return false;
  switch (term->kind) {
  case TERM_BVAR:
    return term->bvar_index >= binder_depth;
  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA:
    return term_has_free_bvar(term->binder_dom, binder_depth) ||
           term_has_free_bvar(term->binder_body, binder_depth + 1);
  case TERM_APP:
    if (term_has_free_bvar(term->app_fn, binder_depth))
      return true;
    for (int i = 0; i < term->app_argc; i++)
      if (term_has_free_bvar(term->app_args[i], binder_depth))
        return true;
    return false;
  case TERM_LET:
    return term_has_free_bvar(term->let_type, binder_depth) ||
           term_has_free_bvar(term->let_val, binder_depth) ||
           term_has_free_bvar(term->binder_body, binder_depth + 1);
  case TERM_PAIR:
    return term_has_free_bvar(term->pair_fst, binder_depth) ||
           term_has_free_bvar(term->pair_snd, binder_depth) ||
           term_has_free_bvar(term->pair_type, binder_depth);
  case TERM_FST:
  case TERM_SND:
    return term_has_free_bvar(term->pair_fst, binder_depth);
  case TERM_EQ:
    return term_has_free_bvar(term->eq_lhs, binder_depth) ||
           term_has_free_bvar(term->eq_rhs, binder_depth) ||
           term_has_free_bvar(term->eq_type, binder_depth);
  case TERM_REFL:
    return term_has_free_bvar(term->refl_val, binder_depth);
  case TERM_SUBST:
    return term_has_free_bvar(term->subst_proof, binder_depth) ||
           term_has_free_bvar(term->subst_motive, binder_depth) ||
           term_has_free_bvar(term->subst_base, binder_depth);
  case TERM_IF:
    return term_has_free_bvar(term->if_cond, binder_depth) ||
           term_has_free_bvar(term->if_then, binder_depth) ||
           term_has_free_bvar(term->if_else, binder_depth);
  case TERM_SUCC_T:
    return term_has_free_bvar(term->succ_pred, binder_depth);
  case TERM_NAT_ELIM:
    return term_has_free_bvar(term->nelim_motive, binder_depth) ||
           term_has_free_bvar(term->nelim_zero, binder_depth) ||
           term_has_free_bvar(term->nelim_succ, binder_depth) ||
           term_has_free_bvar(term->nelim_arg, binder_depth);
  case TERM_ANN:
    return term_has_free_bvar(term->ann_term, binder_depth) ||
           term_has_free_bvar(term->ann_type, binder_depth);
  default:
    return false;
  }
}

static bool term_has_free_bvar_range(Term *term, int binder_depth, int lower,
                                     int upper) {
  if (!term)
    return false;
  switch (term->kind) {
  case TERM_BVAR: {
    int index = term->bvar_index - binder_depth;
    return term->bvar_index >= binder_depth && index >= lower && index < upper;
  }
  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA:
    return term_has_free_bvar_range(term->binder_dom, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->binder_body, binder_depth + 1, lower,
                                    upper);
  case TERM_APP:
    if (term_has_free_bvar_range(term->app_fn, binder_depth, lower, upper))
      return true;
    for (int i = 0; i < term->app_argc; i++)
      if (term_has_free_bvar_range(term->app_args[i], binder_depth, lower,
                                   upper))
        return true;
    return false;
  case TERM_LET:
    return term_has_free_bvar_range(term->let_type, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->let_val, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->binder_body, binder_depth + 1, lower,
                                    upper);
  case TERM_PAIR:
    return term_has_free_bvar_range(term->pair_fst, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->pair_snd, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->pair_type, binder_depth, lower,
                                    upper);
  case TERM_FST:
  case TERM_SND:
    return term_has_free_bvar_range(term->pair_fst, binder_depth, lower, upper);
  case TERM_EQ:
    return term_has_free_bvar_range(term->eq_lhs, binder_depth, lower, upper) ||
           term_has_free_bvar_range(term->eq_rhs, binder_depth, lower, upper) ||
           term_has_free_bvar_range(term->eq_type, binder_depth, lower, upper);
  case TERM_REFL:
    return term_has_free_bvar_range(term->refl_val, binder_depth, lower, upper);
  case TERM_SUBST:
    return term_has_free_bvar_range(term->subst_proof, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->subst_motive, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->subst_base, binder_depth, lower,
                                    upper);
  case TERM_IF:
    return term_has_free_bvar_range(term->if_cond, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->if_then, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->if_else, binder_depth, lower, upper);
  case TERM_SUCC_T:
    return term_has_free_bvar_range(term->succ_pred, binder_depth, lower,
                                    upper);
  case TERM_NAT_ELIM:
    return term_has_free_bvar_range(term->nelim_motive, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->nelim_zero, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->nelim_succ, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->nelim_arg, binder_depth, lower,
                                    upper);
  case TERM_ANN:
    return term_has_free_bvar_range(term->ann_term, binder_depth, lower,
                                    upper) ||
           term_has_free_bvar_range(term->ann_type, binder_depth, lower, upper);
  default:
    return false;
  }
}

//  meta_occurs: check whether meta `id` appears in value `v`.
//  Uses dep_quote to expand closures and check full spines safely.
//
bool meta_occurs(MetaCtx *mctx, int id, Value *v) {
  if (!v)
    return false;
  Term *quoted = dep_quote(v, 0, mctx);
  bool occurs = term_occurs_meta(id, quoted);
  term_free(quoted);
  return occurs;
}

static bool term_metas_constrain_scope(MetaCtx *mctx, Term *term,
                                       int maximum_depth, int *scope_limits) {
  if (!term)
    return true;
  switch (term->kind) {
  case TERM_META: {
    MetaEntry *entry = meta_lookup(mctx, term->meta_id);
    if (!entry)
      return false;
    int limit =
        maximum_depth < entry->scope_depth ? maximum_depth : entry->scope_depth;
    if (limit > entry->depth)
      limit = entry->depth;
    if (scope_limits[entry->id] <= limit)
      return true;
    scope_limits[entry->id] = limit;

    int out_of_scope_binders = entry->depth - limit;
    if (entry->type) {
      Term *type = dep_quote(entry->type, entry->depth, mctx);
      bool escapes =
          !type || term_has_free_bvar_range(type, 0, 0, out_of_scope_binders);
      if (escapes) {
        term_free(type);
        return false;
      }
      bool type_dependencies =
          term_metas_constrain_scope(mctx, type, limit, scope_limits);
      term_free(type);
      if (!type_dependencies)
        return false;
    } else if (out_of_scope_binders > 0) {
      return false;
    }

    if (entry->state == META_SOLVED) {
      if (!entry->solution ||
          term_has_free_bvar_range(entry->solution, 0, 0, out_of_scope_binders))
        return false;
      return term_metas_constrain_scope(mctx, entry->solution, limit,
                                        scope_limits);
    }
    return true;
  }
  case TERM_PI:
  case TERM_LAM:
  case TERM_SIGMA:
    return term_metas_constrain_scope(mctx, term->binder_dom, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->binder_body, maximum_depth,
                                      scope_limits);
  case TERM_APP:
    if (!term_metas_constrain_scope(mctx, term->app_fn, maximum_depth,
                                    scope_limits))
      return false;
    for (int i = 0; i < term->app_argc; i++)
      if (!term_metas_constrain_scope(mctx, term->app_args[i], maximum_depth,
                                      scope_limits))
        return false;
    return true;
  case TERM_LET:
    return term_metas_constrain_scope(mctx, term->let_type, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->let_val, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->binder_body, maximum_depth,
                                      scope_limits);
  case TERM_PAIR:
    return term_metas_constrain_scope(mctx, term->pair_fst, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->pair_snd, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->pair_type, maximum_depth,
                                      scope_limits);
  case TERM_FST:
  case TERM_SND:
    return term_metas_constrain_scope(mctx, term->pair_fst, maximum_depth,
                                      scope_limits);
  case TERM_EQ:
    return term_metas_constrain_scope(mctx, term->eq_lhs, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->eq_rhs, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->eq_type, maximum_depth,
                                      scope_limits);
  case TERM_REFL:
    return term_metas_constrain_scope(mctx, term->refl_val, maximum_depth,
                                      scope_limits);
  case TERM_SUBST:
    return term_metas_constrain_scope(mctx, term->subst_proof, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->subst_motive, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->subst_base, maximum_depth,
                                      scope_limits);
  case TERM_IF:
    return term_metas_constrain_scope(mctx, term->if_cond, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->if_then, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->if_else, maximum_depth,
                                      scope_limits);
  case TERM_SUCC_T:
    return term_metas_constrain_scope(mctx, term->succ_pred, maximum_depth,
                                      scope_limits);
  case TERM_NAT_ELIM:
    return term_metas_constrain_scope(mctx, term->nelim_motive, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->nelim_zero, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->nelim_succ, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->nelim_arg, maximum_depth,
                                      scope_limits);
  case TERM_ANN:
    return term_metas_constrain_scope(mctx, term->ann_term, maximum_depth,
                                      scope_limits) &&
           term_metas_constrain_scope(mctx, term->ann_type, maximum_depth,
                                      scope_limits);
  default:
    return true;
  }
}

static bool meta_solve_scoped(MetaCtx *mctx, int id, Term *solution,
                              int current_depth) {
  MetaEntry *entry = meta_lookup(mctx, id);
  if (!entry || entry->state == META_SOLVED || entry->level_solution ||
      !solution || current_depth < entry->depth || !entry->environment ||
      entry->environment->level != entry->depth)
    return false;

  if (current_depth < entry->scope_depth ||
      term_has_free_bvar_range(solution, 0, 0,
                               current_depth - entry->scope_depth) ||
      term_has_free_bvar(solution, current_depth) ||
      term_occurs_meta(id, solution))
    return false;

  int *scope_limits =
      mctx->count ? malloc((size_t)mctx->count * sizeof(*scope_limits)) : NULL;
  if (mctx->count && !scope_limits)
    return false;
  for (int i = 0; i < mctx->count; i++)
    scope_limits[i] = INT_MAX;
  if (!term_metas_constrain_scope(mctx, solution, entry->scope_depth,
                                  scope_limits)) {
    free(scope_limits);
    return false;
  }

  int added_binders = current_depth - entry->depth;
  Term *scoped_solution = dep_shift(solution, -added_binders, 0);
  if (!scoped_solution) {
    free(scope_limits);
    return false;
  }
  EvalEnv *environment = eval_env_clone(entry->environment);
  Value *value = dep_eval(scoped_solution, environment, mctx);
  eval_env_free(environment);
  if (!value || meta_occurs(mctx, id, value)) {
    term_free(scoped_solution);
    free(scope_limits);
    return false;
  }

  for (int i = 0; i < mctx->count; i++)
    if (scope_limits[i] < mctx->entries[i].scope_depth)
      mctx->entries[i].scope_depth = scope_limits[i];
  entry->solution = scoped_solution;
  entry->state = META_SOLVED;
  free(scope_limits);
  return true;
}

static Value *meta_eval_solution(MetaEntry *entry, MetaCtx *mctx) {
  if (!entry || !entry->solution)
    return NULL;
  EvalEnv *environment = eval_env_clone(entry->environment);
  Value *value = dep_eval(entry->solution, environment, mctx);
  eval_env_free(environment);
  return value;
}

bool meta_all_solved(MetaCtx *mctx) {
  for (int i = 0; i < mctx->count; i++)
    if (mctx->entries[i].state == META_UNSOLVED &&
        !mctx->entries[i].level_solution)
      return false;
  return true;
}

/// Evaluation — NbE  (Normalisation by Evaluation)

//  dep_force: if v is a solved meta applied to a spine, substitute and
//  reduce.  Otherwise return v unchanged.  This is the "forcing" step
//  that drives the conversion check forward when metas are solved.
//
Value *dep_force(Value *v, MetaCtx *mctx) {
  if (!v || !mctx)
    return v;
  if (v->kind != VAL_META)
    return v;
  MetaEntry *e = meta_lookup(mctx, v->meta_id);
  if (!e || e->state != META_SOLVED)
    return v;
  // Re-evaluate the solution in its creation environment, then apply spine.
  Value *result = meta_eval_solution(e, mctx);
  if (!result)
    return v;
  for (int i = 0; i < v->spine.count; i++) {
    if (result->kind == VAL_LAM) {
      result = dep_closure_apply(result->closure, v->spine.args[i]);
    } else {
      // Neutral application: rebuild a neutral spine
      Spine sp = val_spine_empty();
      val_spine_push(&sp, v->spine.args[i]);
      /* This path means the meta solved to a non-function — the
       * type checker should catch this as a type error separately  */
      return result;
    }
  }
  return result;
}

//  dep_eval: evaluate term t in environment env to a Value.
//  env maps De Bruijn indices to Values via eval_env_lookup.
//  mctx may be NULL (no metavariable resolution during pure evaluation).
//
static bool dep_source_nat_constructor(Value *value, const char *name,
                                       int arity) {
  if (!value || value->kind != VAL_NEUTRAL || !value->neutral_name ||
      value->spine.count != arity)
    return false;
  char internal_name[64];
  snprintf(internal_name, sizeof(internal_name), "__ctor_%s", name);
  return strcmp(value->neutral_name, name) == 0 ||
         strcmp(value->neutral_name, internal_name) == 0;
}

static Value *dep_source_nat_constructor_value(const char *name, Value *arg) {
  Spine spine = val_spine_empty();
  if (arg)
    val_spine_push(&spine, arg);
  char internal_name[64];
  snprintf(internal_name, sizeof(internal_name), "__ctor_%s", name);
  return val_neutral(internal_name, -1, spine);
}

static Value *dep_binary_neutral(const char *name, Value *left, Value *right) {
  Spine spine = val_spine_empty();
  val_spine_push(&spine, left);
  val_spine_push(&spine, right);
  return val_neutral(name, -1, spine);
}

static Value *dep_reduce_source_nat_arithmetic(Value *value, unsigned depth) {
  if (!value || value->kind != VAL_NEUTRAL || !value->neutral_name ||
      value->spine.count != 2 || depth > 1024)
    return NULL;

  Value *left = value->spine.args[0];
  Value *right = value->spine.args[1];
  if (strcmp(value->neutral_name, "+") == 0) {
    if (dep_source_nat_constructor(left, "Z", 0))
      return right;
    if (dep_source_nat_constructor(left, "S", 1)) {
      Value *sum = dep_binary_neutral("+", left->spine.args[0], right);
      Value *reduced = dep_reduce_source_nat_arithmetic(sum, depth + 1);
      return dep_source_nat_constructor_value("S", reduced ? reduced : sum);
    }
  } else if (strcmp(value->neutral_name, "*") == 0) {
    if (dep_source_nat_constructor(left, "Z", 0))
      return dep_source_nat_constructor_value("Z", NULL);
    if (dep_source_nat_constructor(left, "S", 1)) {
      Value *product = dep_binary_neutral("*", left->spine.args[0], right);
      Value *reduced_product =
          dep_reduce_source_nat_arithmetic(product, depth + 1);
      Value *sum = dep_binary_neutral(
          "+", right, reduced_product ? reduced_product : product);
      Value *reduced = dep_reduce_source_nat_arithmetic(sum, depth + 1);
      return reduced ? reduced : sum;
    }
  }
  return NULL;
}

static Value *dep_reduce_integer_primitive(Value *value) {
  if (value && value->kind == VAL_NEUTRAL && value->neutral_name &&
      value->spine.count == 1 && value->spine.args[0] &&
      value->spine.args[0]->kind == VAL_NUM_LIT) {
    if (strcmp(value->neutral_name, "__cast_Int_to_Char") == 0)
      return val_num_lit(value->spine.args[0]->num_lit & 0xff);
    if (strcmp(value->neutral_name, "__cast_Char_to_Int") == 0)
      return value->spine.args[0];
  }
  if (!value || value->kind != VAL_NEUTRAL || !value->neutral_name ||
      value->spine.count != 2)
    return value;
  Value *left = value->spine.args[0];
  Value *right = value->spine.args[1];
  if (strcmp(value->neutral_name, "+") == 0 ||
      strcmp(value->neutral_name, "*") == 0) {
    Value *reduced = dep_reduce_source_nat_arithmetic(value, 0);
    if (reduced)
      return reduced;
  }
  if (!left || !right || left->kind != VAL_NUM_LIT ||
      right->kind != VAL_NUM_LIT)
    return value;
  unsigned long long a = left->num_lit;
  unsigned long long b = right->num_lit;
  if (strcmp(value->neutral_name, "+") == 0)
    return val_num_lit(a + b);
  if (strcmp(value->neutral_name, "-") == 0 && a >= b)
    return val_num_lit(a - b);
  if (strcmp(value->neutral_name, "*") == 0)
    return val_num_lit(a * b);
  if (strcmp(value->neutral_name, "/") == 0 && b != 0)
    return val_num_lit(a / b);
  return value;
}

Value *dep_eval(Term *t, EvalEnv *env, MetaCtx *mctx) {
  if (!t)
    return val_universe_n(0);

  switch (t->kind) {

  // ── Atoms ────────────────────────────────────────────────────
  case TERM_BVAR: {
    Value *v = eval_env_lookup(env, t->bvar_index);
    return v ? v : val_neutral("?bvar", -1, val_spine_empty());
  }

  case TERM_FVAR: {
    /* Free variables evaluate to themselves as neutrals.
     * Conversion consults the global environment for transparent δ-reduction;
     * opaque definitions deliberately remain neutral. */
    return val_neutral(t->fvar_name, -1, val_spine_empty());
  }

  case TERM_TYPE:
    return val_universe(level_substitute_env(t->type_level, env, mctx, 0));

  case TERM_KIND:
    return val_level_univ();

  case TERM_LEVEL_UNIV:
    return val_level_univ();

  case TERM_NAT:
    return val_nat();
  case TERM_ZERO:
    return val_zero();
  case TERM_EMBED:
    return val_embed(t->embed_type);

  case TERM_META: {
    if (mctx) {
      MetaEntry *e = meta_lookup(mctx, t->meta_id);
      if (e && e->state == META_SOLVED) {
        return meta_eval_solution(e, mctx);
      }
    }
    return val_meta(t->meta_id, val_spine_empty());
  }

  case TERM_HOLE:
    return val_meta(-1, val_spine_empty());

  // ── Binders — create closures ─────────────────────────────────
  case TERM_PI: {
    Value *dom = dep_eval(t->binder_dom, env, mctx);
    bool binder_is_level = t->binder_dom && t->binder_dom->kind == TERM_FVAR &&
                           t->binder_dom->fvar_name &&
                           strcmp(t->binder_dom->fvar_name, "Level") == 0;
    Closure body = {.env = eval_env_clone(env),
                    .body = t->binder_body,
                    .binder_is_level = binder_is_level};
    return val_pi(t->binder_name, dom, body, t->implicit);
  }

  case TERM_LAM: {
    Value *dom = dep_eval(t->binder_dom, env, mctx);
    bool binder_is_level = t->binder_dom && t->binder_dom->kind == TERM_FVAR &&
                           t->binder_dom->fvar_name &&
                           strcmp(t->binder_dom->fvar_name, "Level") == 0;
    Closure body = {.env = eval_env_clone(env),
                    .body = t->binder_body,
                    .binder_is_level = binder_is_level};
    return val_lam(t->binder_name, dom, body);
  }

  case TERM_SIGMA: {
    Value *dom = dep_eval(t->binder_dom, env, mctx);
    bool binder_is_level = t->binder_dom && t->binder_dom->kind == TERM_FVAR &&
                           t->binder_dom->fvar_name &&
                           strcmp(t->binder_dom->fvar_name, "Level") == 0;
    Closure body = {.env = eval_env_clone(env),
                    .body = t->binder_body,
                    .binder_is_level = binder_is_level};
    return val_sigma(t->binder_name, dom, body);
  }

  // ── Application — β-reduction ─────────────────────────────────
  case TERM_APP: {
    Value *fn = dep_eval(t->app_fn, env, mctx);
    for (int i = 0; i < t->app_argc; i++) {
      Value *arg = dep_eval(t->app_args[i], env, mctx);
      fn = dep_force(fn, mctx);
      if (fn->kind == VAL_LAM) {
        if (fn->closure.binder_is_level)
          arg->is_level_value = true;
        /* Surface terms retain names until this boundary. Perform
         * capture-avoiding named substitution before NbE evaluation;
         * core terms that already use BVAR continue through the
         * semantic environment in the ordinary way. */
        Term *argument =
            dep_quote(arg, fn->closure.env ? fn->closure.env->level : 0, mctx);
        Term *body =
            dep_subst_fvar(fn->closure.body, fn->binder_name, argument);
        EvalEnv *applied = eval_env_extend(fn->closure.env, arg);
        fn = dep_eval(body, applied, mctx);
        eval_env_discard_top(applied);
        term_free(argument);
        /* The result may be a closure whose body points into this
         * substitution tree. Keep it alive with the dependent context's
         * value arena instead of freeing it at the end of beta reduction. */
        dep_value_arena_retain_term(body);
      } else if (fn->kind == VAL_NEUTRAL) {
        Spine spine = val_spine_clone(fn->spine);
        val_spine_push(&spine, arg);
        fn = val_neutral(fn->neutral_name, fn->neutral_level, spine);
      } else if (fn->kind == VAL_META) {
        Spine spine = val_spine_clone(fn->spine);
        val_spine_push(&spine, arg);
        fn = val_meta(fn->meta_id, spine);
      } else {
        /* Type ERROR: applying a non-function.  The type checker
         * should have caught this; produce a neutral to continue. */
        Spine sp = val_spine_empty();
        val_spine_push(&sp, arg);
        fn = val_neutral("!not-a-function", -1, sp);
      }
    }
    return dep_reduce_integer_primitive(fn);
  }

  // ── Pairs ─────────────────────────────────────────────────────
  case TERM_PAIR:
    return val_pair(dep_eval(t->pair_fst, env, mctx),
                    dep_eval(t->pair_snd, env, mctx));

  case TERM_FST: {
    Value *p = dep_eval(t->pair_fst, env, mctx);
    p = dep_force(p, mctx);
    if (p->kind == VAL_PAIR)
      return p->fst;
    // Neutral fst
    Spine sp = val_spine_empty();
    char name[64];
    snprintf(name, 64, "fst!");
    return val_neutral(name, -1, sp);
  }

  case TERM_SND: {
    Value *p = dep_eval(t->pair_fst, env, mctx);
    p = dep_force(p, mctx);
    if (p->kind == VAL_PAIR)
      return p->snd;
    Spine sp = val_spine_empty();
    return val_neutral("snd!", -1, sp);
  }

  // ── Equality ──────────────────────────────────────────────────
  case TERM_EQ:
    return val_eq(dep_eval(t->eq_lhs, env, mctx),
                  dep_eval(t->eq_rhs, env, mctx),
                  dep_eval(t->eq_type, env, mctx));

  case TERM_REFL:
    return val_refl(dep_eval(t->refl_val, env, mctx));

  case TERM_SUBST: {
    // subst h P pa :  if h reduces to refl then result is pa
    Value *h = dep_eval(t->subst_proof, env, mctx);
    h = dep_force(h, mctx);
    if (h->kind == VAL_REFL) {
      return dep_eval(t->subst_base, env, mctx);
    }
    return val_neutral("subst!", -1, val_spine_empty());
  }

  case TERM_IF: {
    Value *cond = dep_eval(t->if_cond, env, mctx);
    cond = dep_force(cond, mctx);
    // We lack runtime evaluation of True/False currently. It stays stuck as
    // VAL_IF.
    return val_if(cond, dep_eval(t->if_then, env, mctx),
                  dep_eval(t->if_else, env, mctx));
  }

  // ── Nat ───────────────────────────────────────────────────────
  case TERM_SUCC_T:
    return val_succ(dep_eval(t->succ_pred, env, mctx));

  case TERM_NUM_LIT:
    return val_num_lit(t->num_lit);

  case TERM_NAT_ELIM: {
    //  Nat-elim P pz ps n  reduces when n is a concrete numeral.
    Value *n = dep_eval(t->nelim_arg, env, mctx);
    n = dep_force(n, mctx);
    if (n->kind == VAL_ZERO || (n->kind == VAL_NUM_LIT && n->num_lit == 0)) {
      return dep_eval(t->nelim_zero, env, mctx);
    }
    if (n->kind == VAL_SUCC || (n->kind == VAL_NUM_LIT && n->num_lit > 0)) {
      //  ps  :  Π(n:Nat). P n → P (succ n)
      //  Result = ((ps pred) (Nat-elim P pz ps pred))
      Value *ps = dep_eval(t->nelim_succ, env, mctx);
      Value *pz = dep_eval(t->nelim_zero, env, mctx);
      Value *moti = dep_eval(t->nelim_motive, env, mctx);

      Value *pred_val;
      Term *pred_term;
      if (n->kind == VAL_SUCC) {
        pred_val = n->pred;
        pred_term = dep_quote(n->pred, env ? env->level : 0, mctx);
      } else {
        pred_val = val_num_lit(n->num_lit - 1);
        pred_term = term_num_lit(n->num_lit - 1);
      }

      // Build the recursive call on the predecessor
      Term *rec_call =
          term_nat_elim(term_clone(t->nelim_motive), term_clone(t->nelim_zero),
                        term_clone(t->nelim_succ), pred_term);
      Value *rec_val = dep_eval(rec_call, env, mctx);
      term_free(rec_call);
      // Apply ps to predecessor, then to recursive result
      Value *step1 = dep_closure_apply(ps->closure, pred_val);
      Value *step2 = dep_closure_apply(step1->closure, rec_val);

      if (n->kind == VAL_NUM_LIT) {
        val_free(pred_val);
      }

      (void)moti;
      (void)pz;
      return step2;
    }
    // Stuck: n is neutral
    return val_neutral("Nat-elim!", -1, val_spine_empty());
  }

  // ── Let ───────────────────────────────────────────────────────
  case TERM_LET: {
    Value *v = dep_eval(t->let_val, env, mctx);
    EvalEnv *ne = eval_env_extend(env, v);
    Value *res = dep_eval(t->binder_body, ne, mctx);
    eval_env_discard_top(ne);
    return res;
  }

  // ── Annotation — transparent ──────────────────────────────────
  case TERM_ANN: {
    Value *value = dep_eval(t->ann_term, env, mctx);
    if (t->ann_integral_cast && t->ann_type &&
        t->ann_type->kind == TERM_EMBED && t->ann_type->embed_type) {
      Spine arguments = val_spine_empty();
      val_spine_push(&arguments, value);
      return dep_reduce_integer_primitive(val_neutral(
          t->ann_type->embed_type->kind == TYPE_CHAR ? "__cast_Int_to_Char"
                                                     : "__cast_Char_to_Int",
          -1, arguments));
    }
    return value;
  }
  }

  return val_universe_n(0);
}

//  dep_quote: reify a value back into a term at binding depth `depth`.
//  Fresh variables are introduced for binders to ensure the result is
//  in β-normal η-long form.
//
//  The η-expansion rules are:
//    · Functions:  quote(v) = λ(x:A). quote(v (neutral x))
//    · Pairs:      quote(v) = ⟨quote(fst v), quote(snd v)⟩
//  These ensure that all values are quoting-consistent.
//
Term *dep_quote(Value *v, int depth, MetaCtx *mctx) {
  if (!v)
    return term_type_n(0);
  v = dep_force(v, mctx);

  switch (v->kind) {

  case VAL_UNIVERSE:
    return term_type(level_resolve_metas(v->level, mctx, 0));

  case VAL_LEVEL_UNIV:
    return term_level_univ();

  case VAL_NAT:
    return term_nat();
  case VAL_ZERO:
    return term_zero();
  case VAL_EMBED:
    return term_embed(v->embed_type);

  case VAL_SUCC:
    return term_succ(dep_quote(v->pred, depth, mctx));

  case VAL_NUM_LIT:
    return term_num_lit(v->num_lit);

  // η-expand lambda values into explicit lambdas
  case VAL_LAM: {
    Term *dom = dep_quote(v->domain, depth, mctx);
    // Fresh neutral variable at this depth
    char fresh_name[32];
    snprintf(fresh_name, sizeof(fresh_name), "x%d", depth);
    Value *fresh_var = val_neutral(fresh_name, depth, val_spine_empty());
    Value *body_val = dep_closure_apply(v->closure, fresh_var);
    Term *body_term = dep_quote(body_val, depth + 1, mctx);
    return term_lam(v->binder_name, dom, body_term);
  }

  // η-expand Π-types
  case VAL_PI: {
    Term *dom = dep_quote(v->domain, depth, mctx);
    char fresh_name[32];
    snprintf(fresh_name, sizeof(fresh_name), "x%d", depth);
    Value *fresh_var = val_neutral(fresh_name, depth, val_spine_empty());
    Value *codom_val = dep_closure_apply(v->closure, fresh_var);
    Term *codom_term = dep_quote(codom_val, depth + 1, mctx);
    return term_pi(v->binder_name, dom, codom_term, v->implicit);
  }

  case VAL_SIGMA: {
    Term *dom = dep_quote(v->domain, depth, mctx);
    char fresh_name[32];
    snprintf(fresh_name, sizeof(fresh_name), "x%d", depth);
    Value *fresh_var = val_neutral(fresh_name, depth, val_spine_empty());
    Value *codom_val = dep_closure_apply(v->closure, fresh_var);
    Term *codom_term = dep_quote(codom_val, depth + 1, mctx);
    return term_sigma(v->binder_name, dom, codom_term);
  }

  // η-expand pairs: always expand to ⟨fst v, snd v⟩
  case VAL_PAIR:
    return term_pair(dep_quote(v->fst, depth, mctx),
                     dep_quote(v->snd, depth, mctx),
                     NULL); // type will be re-inferred

  case VAL_EQ:
    return term_eq(dep_quote(v->eq_lhs, depth, mctx),
                   dep_quote(v->eq_rhs, depth, mctx),
                   dep_quote(v->eq_type_val, depth, mctx));

  case VAL_REFL: {
    Term *r = term_alloc(TERM_REFL);
    r->refl_val = dep_quote(v->refl_val, depth, mctx);
    return r;
  }

  case VAL_IF:
    return term_if(dep_quote(v->if_cond_val, depth, mctx),
                   dep_quote(v->if_then_val, depth, mctx),
                   dep_quote(v->if_else_val, depth, mctx));

  /* Neutral: a free variable applied to a spine of arguments.
   * With neutral_level, we can now emit perfectly valid De Bruijn
   * indices (TERM_BVAR) for mathematically sound scope checking! */
  case VAL_NEUTRAL: {
    Term *head;
    if (v->neutral_level >= 0) {
      head = term_bvar(depth - v->neutral_level - 1);
    } else {
      head = term_fvar(v->neutral_name);
    }
    if (v->spine.count == 0)
      return head;
    Term **args = malloc(sizeof(Term *) * v->spine.count);
    for (int i = 0; i < v->spine.count; i++)
      args[i] = dep_quote(v->spine.args[i], depth, mctx);
    return term_app(head, args, v->spine.count);
  }

  case VAL_META: {
    MetaEntry *e = mctx ? meta_lookup(mctx, v->meta_id) : NULL;
    if (e && e->state == META_SOLVED) {
      Value *sol = meta_eval_solution(e, mctx);
      if (!sol)
        return term_meta(v->meta_id);
      for (int i = 0; i < v->spine.count; i++) {
        sol = dep_force(sol, mctx);
        if (!sol || sol->kind != VAL_LAM)
          return term_meta(v->meta_id);
        sol = dep_closure_apply(sol->closure, v->spine.args[i]);
      }
      return dep_quote(sol, depth, mctx);
    }
    Term *head = term_meta(v->meta_id);
    if (v->spine.count == 0)
      return head;
    Term **args = calloc((size_t)v->spine.count, sizeof(*args));
    if (!args) {
      term_free(head);
      return NULL;
    }
    for (int i = 0; i < v->spine.count; i++)
      args[i] = dep_quote(v->spine.args[i], depth, mctx);
    return term_app(head, args, v->spine.count);
  }
  }

  return term_type_n(0);
}

Term *dep_normalise(Term *t, EvalEnv *env, MetaCtx *mctx) {
  Value *v = dep_eval(t, env, mctx);
  return dep_quote(v, env ? env->level : 0, mctx);
}

/// Definitional equality  — conversion checking

ConvCtx conv_ctx_make(DepCtx *dctx, int depth) {
  ConvCtx c;
  c.dctx = dctx;
  c.depth = depth;
  c.fuel = DEP_CONV_FUEL;
  c.had_error = false;
  c.error_msg[0] = '\0';
  return c;
}

//  dep_conv_vals: the core conversion algorithm.
//
//  Algorithm (following Coquand's algorithm for intensional type theory):
//    1. Force both values (resolve solved metas).
//    2. If either is a λ, η-expand both and recurse under a fresh variable.
//    3. If both are Π or Σ, check domains then codomain under a fresh var.
//    4. If both are neutrals with the same head, zip their spines.
//    5. If one is an unsolved meta, attempt to unify.
//    6. Otherwise, fail.
//
static bool dep_conv_vals(ConvCtx *cctx, Value *v1, Value *v2, Value *ty);

static bool embedded_type_arg_compatible(Type *a, Type *b) {
  if (!a || !b)
    return true;
  if (a->kind == TYPE_UNKNOWN || b->kind == TYPE_UNKNOWN)
    return true;
  if (a->kind == TYPE_VAR || b->kind == TYPE_VAR)
    return true;
  return types_equal(a, b);
}

static Type *embedded_collection_elem(Type *t) {
  if (!t)
    return NULL;
  if (t->kind == TYPE_COLL)
    return t->element_type;
  if (t->kind == TYPE_ARR)
    return t->arr_element_type;
  if (t->kind == TYPE_PTR)
    return t->element_type;
  if (t->kind == TYPE_LIST && t->list_count == 1)
    return t->list_elem;
  return NULL;
}

static bool embedded_coll_compatible(Type *a, Type *b) {
  if (!a || !b)
    return false;

  if (a->kind == TYPE_COLL && b->kind == TYPE_COLL) {
    return embedded_type_arg_compatible(a->element_type, b->element_type);
  }

  if (a->kind == TYPE_COLL &&
      (b->kind == TYPE_ARR || b->kind == TYPE_LIST || b->kind == TYPE_STRING)) {
    return embedded_type_arg_compatible(a->element_type,
                                        embedded_collection_elem(b));
  }

  if (b->kind == TYPE_COLL &&
      (a->kind == TYPE_ARR || a->kind == TYPE_LIST || a->kind == TYPE_STRING)) {
    return embedded_type_arg_compatible(b->element_type,
                                        embedded_collection_elem(a));
  }

  return false;
}

static const char *dep_unwrap_layout_name(const char *name) {
  return name && strncmp(name, "__type_", 7) == 0 ? name + 7 : name;
}

static bool dep_named_type_is_subtype(const char *sub_name,
                                      const char *super_name) {
  const char *sub = dep_unwrap_layout_name(sub_name);
  const char *super = dep_unwrap_layout_name(super_name);
  return sub && super &&
         (type_name_is_subtype(sub, super) ||
          type_alias_target_head_matches(sub, super) ||
          type_alias_target_head_matches(super, sub));
}

static bool embedded_adt_type_compatible(Type *a, Type *b) {
  if (!a || !b)
    return false;
  if (types_equal(a, b))
    return true;
  if (embedded_coll_compatible(a, b))
    return true;
  if (a->kind == TYPE_LAYOUT && b->kind == TYPE_LAYOUT && a->layout_name &&
      b->layout_name) {
    if (dep_named_type_is_subtype(a->layout_name, b->layout_name))
      return true;
  }

  if (a->kind == TYPE_APP && b->kind == TYPE_LAYOUT) {
    if (a->app_constructor && b->layout_name &&
        strcmp(a->app_constructor, b->layout_name) == 0)
      return true;
    const char *bname = b->layout_name ? b->layout_name : "";
    if (strncmp(bname, "__type_", 7) == 0 && a->app_constructor &&
        strcmp(a->app_constructor, bname + 7) == 0)
      return true;
  }

  if (b->kind == TYPE_APP && a->kind == TYPE_LAYOUT) {
    if (b->app_constructor && a->layout_name &&
        strcmp(b->app_constructor, a->layout_name) == 0)
      return true;
    const char *aname = a->layout_name ? a->layout_name : "";
    if (strncmp(aname, "__type_", 7) == 0 && b->app_constructor &&
        strcmp(b->app_constructor, aname + 7) == 0)
      return true;
  }

  return false;
}

static bool dep_embedded_indexed_type_compatible(const DepCtx *ctx, Type *a,
                                                 Type *b);
static bool dep_embedded_indexed_value_compatible(DepCtx *ctx,
                                                  const Type *expected,
                                                  Value *actual);
static bool dep_embedded_indexed_argument_compatible(DepCtx *ctx,
                                                     const Type *expected,
                                                     Value *actual);
static bool dep_indexed_type_argument_count(const DepCtx *ctx, const char *name,
                                            size_t total, size_t *index_count);
static const Type *dep_embedded_application_argument(const Type *type,
                                                     size_t index,
                                                     size_t *count);
static Term *dep_term_of_embedded_index(DepCtx *ctx, const Type *type);

static bool embedded_adt_matches_neutral(DepCtx *ctx, Type *embed_type,
                                         Value *neutral, bool embed_is_actual) {
  if (!embed_type || !neutral)
    return false;
  if (neutral->kind != VAL_NEUTRAL)
    return false;
  if (neutral->spine.count != 0 && embed_type->kind != TYPE_APP)
    return false;
  if (!neutral->neutral_name)
    return false;

  const char *name = neutral->neutral_name;
  if (strncmp(name, "__type_", 7) == 0) {
    name += 7;
  }

  if (embed_type->kind == TYPE_APP && embed_type->app_constructor &&
      (strcmp(embed_type->app_constructor, name) == 0 ||
       type_alias_target_head_matches(embed_type->app_constructor, name) ||
       type_alias_target_head_matches(name, embed_type->app_constructor))) {
    if (neutral->spine.count == 0)
      return true;
    size_t expected_count = 0;
    (void)dep_embedded_application_argument(embed_type, 0, &expected_count);
    if (neutral->spine.count < 0 ||
        (size_t)neutral->spine.count != expected_count)
      return false;
    for (size_t i = 0; i < expected_count; i++) {
      const Type *argument =
          dep_embedded_application_argument(embed_type, i, &expected_count);
      Term *argument_term = dep_term_of_embedded_index(ctx, argument);
      if (!argument_term)
        return false;
      Value *argument_value = dep_eval(argument_term, ctx->env, ctx->mctx);
      term_free(argument_term);
      ConvCtx conversion = conv_ctx_make(ctx, ctx->depth);
      if (!dep_conv_vals(&conversion, argument_value, neutral->spine.args[i],
                         NULL))
        return false;
    }
    return true;
  }

  if (embed_type->kind == TYPE_LAYOUT && embed_type->layout_name) {
    const char *layout_name = embed_type->layout_name;
    if (strncmp(layout_name, "__type_", 7) == 0) {
      layout_name += 7;
    }
    if (strcmp(layout_name, name) == 0) {
      return true;
    }
    if (embed_is_actual ? (dep_named_type_is_subtype(layout_name, name) ||
                           type_alias_target_head_matches(layout_name, name))
                        : (dep_named_type_is_subtype(name, layout_name) ||
                           type_alias_target_head_matches(name, layout_name)))
      return true;
  }

  return false;
}

//  Apply a fresh neutral at depth `cctx->depth` to extend the context
static Value *fresh_neutral(ConvCtx *cctx, const char *hint) {
  char name[64];
  snprintf(name, sizeof(name), "%s!%d", hint ? hint : "x", cctx->depth);
  return val_neutral(name, cctx->depth, val_spine_empty());
}

static bool dep_conv_vals_internal(ConvCtx *cctx, Value *v1, Value *v2,
                                   Value *ty);

static bool dep_conv_vals(ConvCtx *cctx, Value *v1, Value *v2, Value *ty) {
  if (cctx->had_error)
    return false;

  MetaCtx *mctx = cctx->dctx ? cctx->dctx->mctx : NULL;
  if (g_trace_enabled) {
    Term *q1 = dep_quote(v1, cctx->depth, mctx);
    Term *q2 = dep_quote(v2, cctx->depth, mctx);
    shared_trace_indent();
    fprintf(stderr, "├─ \033[35mConv \033[0m %s ≡ %s\n", term_to_string(q1),
            term_to_string(q2));
    term_free(q1);
    term_free(q2);
    g_trace_depth++;
  }

  bool res = dep_conv_vals_internal(cctx, v1, v2, ty);

  if (g_trace_enabled) {
    g_trace_depth--;
    shared_trace_indent();
    if (res) {
      fprintf(stderr, "└─ \033[32mOK\033[0m\n");
    } else {
      fprintf(stderr, "└─ \033[31mFAIL\033[0m\n");
    }
  }
  return res;
}

static Value *dep_delta_reduce_neutral(ConvCtx *cctx, Value *neutral) {
  if (!cctx->dctx || !neutral || neutral->kind != VAL_NEUTRAL)
    return NULL;

  DepEnvEntry *entry =
      dep_env_lookup(cctx->dctx->globals, neutral->neutral_name);
  if (!entry || !entry->def_val || entry->opaque)
    return NULL;

  if (neutral->spine.count == 0)
    return entry->def_val;
  if (!entry->def_term)
    return NULL;

  Term **arguments = calloc((size_t)neutral->spine.count, sizeof(*arguments));
  if (!arguments)
    return NULL;
  for (int i = 0; i < neutral->spine.count; i++)
    arguments[i] =
        dep_quote(neutral->spine.args[i], cctx->depth, cctx->dctx->mctx);
  Term *application =
      term_app(term_clone(entry->def_term), arguments, neutral->spine.count);
  Value *unfolded = dep_eval(application, cctx->dctx->env, cctx->dctx->mctx);
  term_free(application);
  return unfolded == neutral ? NULL : unfolded;
}

static bool dep_solve_miller_meta(ConvCtx *cctx, Value *meta, Value *rhs) {
  MetaCtx *mctx = cctx->dctx ? cctx->dctx->mctx : NULL;
  MetaEntry *entry = mctx ? meta_lookup(mctx, meta->meta_id) : NULL;
  int argc = meta->spine.count;
  if (!entry || entry->state != META_UNSOLVED || argc <= 0)
    return false;
  if (getenv("MONAD_DEP_DEBUG")) {
    Term *type_term = dep_quote(entry->type, cctx->depth, mctx);
    fprintf(stderr, "[dep-miller] ?%d(%s) %s\n", meta->meta_id,
            entry->hint ? entry->hint : "",
            type_term ? term_to_string(type_term) : "<null>");
    term_free(type_term);
  }
  int *levels = calloc((size_t)argc, sizeof(*levels));
  int *meta_ids = calloc((size_t)argc, sizeof(*meta_ids));
  Term **domains = calloc((size_t)argc, sizeof(*domains));
  if (!levels || !meta_ids || !domains) {
    free(levels);
    free(meta_ids);
    free(domains);
    snprintf(cctx->error_msg, sizeof(cctx->error_msg),
             "dep: out of memory solving applied metavariable ?%d",
             meta->meta_id);
    cctx->had_error = true;
    return false;
  }

  bool valid = true;
  for (int i = 0; i < argc && valid; i++) {
    Value *argument = dep_force(meta->spine.args[i], mctx);
    levels[i] = -1;
    meta_ids[i] = -1;
    if (argument && argument->kind == VAL_NEUTRAL &&
        argument->neutral_level >= 0 && argument->spine.count == 0 &&
        argument->neutral_level < cctx->depth) {
      levels[i] = argument->neutral_level;
    } else if (argument && argument->kind == VAL_META &&
               argument->spine.count == 0) {
      MetaEntry *argument_meta = meta_lookup(mctx, argument->meta_id);
      if (!argument_meta || argument_meta->state != META_UNSOLVED) {
        valid = false;
        break;
      }
      meta_ids[i] = argument->meta_id;
    } else {
      Term *rigid_argument = dep_quote(argument, cctx->depth, mctx);
      if (!rigid_argument || term_has_free_bvar(rigid_argument, 0)) {
        term_free(rigid_argument);
        valid = false;
        break;
      }
      term_free(rigid_argument);
    }
    for (int j = 0; j < i; j++) {
      if ((levels[i] >= 0 && levels[j] == levels[i]) ||
          (meta_ids[i] >= 0 && meta_ids[j] == meta_ids[i])) {
        valid = false;
        break;
      }
    }
  }

  Term *solution = valid ? dep_quote(rhs, cctx->depth, mctx) : NULL;
  if (valid)
    valid = solution && dep_abstract_miller_args(solution, levels, meta_ids,
                                                 argc, cctx->depth, 0);

  Value *function_type = entry->type;
  for (int i = 0; i < argc && valid; i++) {
    function_type = dep_force(function_type, mctx);
    if (!function_type || function_type->kind != VAL_PI) {
      valid = false;
      break;
    }
    domains[i] = dep_quote(function_type->domain, cctx->depth, mctx);
    if (!domains[i] ||
        !dep_abstract_miller_args(domains[i], levels, meta_ids, i, cctx->depth,
                                  0) ||
        term_has_free_bvar(domains[i], 0)) {
      valid = false;
      break;
    }
    function_type =
        dep_closure_apply(function_type->closure, meta->spine.args[i]);
  }

  if (valid) {
    for (int i = argc - 1; i >= 0; i--) {
      char binder_name[48];
      snprintf(binder_name, sizeof(binder_name), "meta_arg_%d", i);
      solution = term_lam(binder_name, domains[i], solution);
      domains[i] = NULL;
      if (!solution) {
        valid = false;
        break;
      }
    }
  }

  if (valid && cctx->dctx && !dep_check(cctx->dctx, solution, entry->type))
    valid = false;
  if (getenv("MONAD_DEP_DEBUG") && !valid) {
    Term *solution_term = solution ? term_clone(solution) : NULL;
    fprintf(stderr, "[dep-miller-failed] ?%d candidate=%s\n", meta->meta_id,
            solution_term ? term_to_string(solution_term) : "<null>");
    term_free(solution_term);
  }

  if (valid && !meta_solve(mctx, meta->meta_id, solution))
    valid = false;

  for (int i = 0; i < argc; i++)
    term_free(domains[i]);
  free(domains);
  free(levels);
  free(meta_ids);
  term_free(solution);

  if (!valid) {
    snprintf(cctx->error_msg, sizeof(cctx->error_msg),
             "dep: cannot solve applied metavariable ?%d as a well-scoped "
             "Miller pattern",
             meta->meta_id);
    cctx->had_error = true;
  }
  return valid;
}

static bool dep_conv_vals_internal(ConvCtx *cctx, Value *v1, Value *v2,
                                   Value *ty) {
  if (--cctx->fuel <= 0) {
    snprintf(
        cctx->error_msg, sizeof(cctx->error_msg),
        "dep: conversion check ran out of fuel (possible non-termination)");
    cctx->had_error = true;
    return false;
  }

  MetaCtx *mctx = cctx->dctx ? cctx->dctx->mctx : NULL;

  v1 = dep_force(v1, mctx);
  v2 = dep_force(v2, mctx);

  /* Hole sentinel (-1): always succeeds — it is an intentional wildcard */
  if (v1 && v1->kind == VAL_META && v1->meta_id == -1)
    return true;
  if (v2 && v2->kind == VAL_META && v2->meta_id == -1)
    return true;

  /* Fast-path and occurs-check bypass for identical metavariables */
  if (v1 && v2 && v1->kind == VAL_META && v2->kind == VAL_META &&
      v1->meta_id == v2->meta_id) {
    if (v1->spine.count != v2->spine.count) {
      snprintf(cctx->error_msg, sizeof(cctx->error_msg),
               "dep: spine length mismatch for meta ?%d", v1->meta_id);
      cctx->had_error = true;
      return false;
    }
    for (int i = 0; i < v1->spine.count; i++) {
      if (!dep_conv_vals(cctx, v1->spine.args[i], v2->spine.args[i], NULL))
        return false;
    }
    return true;
  }

  /* Solve an applied meta only when its arguments are distinct local
   * variables and the right-hand side abstracts over exactly those levels. */
  if (v1 && v1->kind == VAL_META) {
    MetaEntry *e = mctx ? meta_lookup(mctx, v1->meta_id) : NULL;
    MetaEntry *opposite =
        v2 && v2->kind == VAL_META ? meta_lookup(mctx, v2->meta_id) : NULL;
    bool defer_to_narrower_meta = e && opposite && e->depth < opposite->depth &&
                                  opposite->state == META_UNSOLVED;
    if (e && e->state == META_UNSOLVED && !defer_to_narrower_meta) {
      Term *sol =
          v1->spine.count == 0 ? dep_quote(v2, cctx->depth, mctx) : NULL;
      bool ok = v1->spine.count == 0
                    ? meta_solve_scoped(mctx, v1->meta_id, sol, cctx->depth)
                    : dep_solve_miller_meta(cctx, v1, v2);
      if (!ok) {
        if (getenv("MONAD_DEP_DEBUG") && v1->spine.count == 0) {
          fprintf(
              stderr, "[dep-meta-direct-failed] ?%d depth=%d candidate=%s\n",
              v1->meta_id, cctx->depth, sol ? term_to_string(sol) : "<null>");
        }
        if (!cctx->had_error) {
          snprintf(cctx->error_msg, sizeof(cctx->error_msg),
                   "dep: metavariable ?%d solution fails occurs or scope "
                   "check",
                   v1->meta_id);
          cctx->had_error = true;
        }
      }
      term_free(sol);
      return ok;
    }
  }
  if (v2 && v2->kind == VAL_META) {
    MetaEntry *e = mctx ? meta_lookup(mctx, v2->meta_id) : NULL;
    if (e && e->state == META_UNSOLVED) {
      Term *sol =
          v2->spine.count == 0 ? dep_quote(v1, cctx->depth, mctx) : NULL;
      bool ok = v2->spine.count == 0
                    ? meta_solve_scoped(mctx, v2->meta_id, sol, cctx->depth)
                    : dep_solve_miller_meta(cctx, v2, v1);
      if (!ok) {
        if (getenv("MONAD_DEP_DEBUG") && v2->spine.count == 0) {
          fprintf(
              stderr, "[dep-meta-direct-failed] ?%d depth=%d candidate=%s\n",
              v2->meta_id, cctx->depth, sol ? term_to_string(sol) : "<null>");
        }
        if (!cctx->had_error) {
          snprintf(cctx->error_msg, sizeof(cctx->error_msg),
                   "dep: metavariable ?%d solution fails occurs or scope "
                   "check",
                   v2->meta_id);
          cctx->had_error = true;
        }
      }
      term_free(sol);
      return ok;
    }
  }

  if (!v1 || !v2)
    return v1 == v2;

  /* Delta-reduce transparent globals before comparing unlike value forms.
   * This covers constants, embedded aliases, and applications of transparent
   * functions; opaque globals remain neutrals at every application depth. */
  if (v1->kind != v2->kind && v1->kind == VAL_NEUTRAL) {
    Value *unfolded = dep_delta_reduce_neutral(cctx, v1);
    if (unfolded)
      return dep_conv_vals(cctx, unfolded, v2, ty);
  }
  if (v1->kind != v2->kind && v2->kind == VAL_NEUTRAL) {
    Value *unfolded = dep_delta_reduce_neutral(cctx, v2);
    if (unfolded)
      return dep_conv_vals(cctx, v1, unfolded, ty);
  }

  // η-expand functions: compare (λx.v1 x) and (λx.v2 x)
  if (v1->kind == VAL_LAM || v2->kind == VAL_LAM) {
    Value *var = fresh_neutral(cctx, "η");
    // η-expand whichever side is not already a lambda
    Value *body1;
    if (v1->kind == VAL_LAM) {
      body1 = dep_closure_apply(v1->closure, var);
    } else {
      Spine sp = val_spine_clone(v1->spine);
      val_spine_push(&sp, var);
      body1 = val_neutral(v1->neutral_name, v1->neutral_level, sp);
    }

    Value *body2;
    if (v2->kind == VAL_LAM) {
      body2 = dep_closure_apply(v2->closure, var);
    } else {
      Spine sp = val_spine_clone(v2->spine);
      val_spine_push(&sp, var);
      body2 = val_neutral(v2->neutral_name, v2->neutral_level, sp);
    }
    // The return type is the codomain applied to `var
    Value *codom = NULL;
    if (ty && ty->kind == VAL_PI)
      codom = dep_closure_apply(ty->closure, var);
    cctx->depth++;
    bool ok = dep_conv_vals(cctx, body1, body2, codom);
    cctx->depth--;
    return ok;
  }

  // η-expand pairs
  if (v1->kind == VAL_PAIR || v2->kind == VAL_PAIR) {
    Value *fst1 = (v1->kind == VAL_PAIR)
                      ? v1->fst
                      : val_neutral("fst!", -1, val_spine_empty());
    Value *snd1 = (v1->kind == VAL_PAIR)
                      ? v1->snd
                      : val_neutral("snd!", -1, val_spine_empty());
    Value *fst2 = (v2->kind == VAL_PAIR)
                      ? v2->fst
                      : val_neutral("fst!", -1, val_spine_empty());
    Value *snd2 = (v2->kind == VAL_PAIR)
                      ? v2->snd
                      : val_neutral("snd!", -1, val_spine_empty());
    Value *fst_ty = NULL, *snd_ty = NULL;
    if (ty && ty->kind == VAL_SIGMA) {
      fst_ty = ty->domain;
      snd_ty = dep_closure_apply(ty->closure, fst1);
    }
    return dep_conv_vals(cctx, fst1, fst2, fst_ty) &&
           dep_conv_vals(cctx, snd1, snd2, snd_ty);
  }

  if (v1->kind != v2->kind) {
    if (v1->kind == VAL_NAT && v2->kind == VAL_EMBED &&
        dep_value_has_structural_nat_layout(cctx->dctx, v2->embed_type))
      return true;
    if (v2->kind == VAL_NAT && v1->kind == VAL_EMBED &&
        dep_value_has_structural_nat_layout(cctx->dctx, v1->embed_type))
      return true;
    if (v1->kind == VAL_EMBED && v2->kind == VAL_NEUTRAL &&
        embedded_adt_matches_neutral(cctx->dctx, v1->embed_type, v2, true)) {
      return true;
    }
    if (v1->kind == VAL_EMBED && v2->kind == VAL_NEUTRAL &&
        dep_embedded_indexed_value_compatible(cctx->dctx, v1->embed_type, v2))
      return true;
    if (v2->kind == VAL_EMBED && v1->kind == VAL_NEUTRAL &&
        embedded_adt_matches_neutral(cctx->dctx, v2->embed_type, v1, false)) {
      return true;
    }
    if (v2->kind == VAL_EMBED && v1->kind == VAL_NEUTRAL &&
        dep_embedded_indexed_value_compatible(cctx->dctx, v2->embed_type, v1))
      return true;

    // Unify numbers across representations
    if (v1->kind == VAL_NUM_LIT && v1->num_lit == 0 && v2->kind == VAL_ZERO)
      return true;
    if (v2->kind == VAL_NUM_LIT && v2->num_lit == 0 && v1->kind == VAL_ZERO)
      return true;
    if (v1->kind == VAL_NUM_LIT && v1->num_lit > 0 && v2->kind == VAL_SUCC) {
      Value *pred1 = val_num_lit(v1->num_lit - 1);
      bool ok = dep_conv_vals(cctx, pred1, v2->pred, val_nat());
      val_free(pred1);
      return ok;
    }
    if (v2->kind == VAL_NUM_LIT && v2->num_lit > 0 && v1->kind == VAL_SUCC) {
      Value *pred2 = val_num_lit(v2->num_lit - 1);
      bool ok = dep_conv_vals(cctx, v1->pred, pred2, val_nat());
      val_free(pred2);
      return ok;
    }

    // Embed vs ground — compare underlying types
    if (v1->kind == VAL_EMBED && v2->kind == VAL_EMBED) {
      if (embedded_adt_type_compatible(v1->embed_type, v2->embed_type))
        return true;
      return false;
    }

    // Allow String to act as Coll in the dependent checker (HM handles the
    // exact element types)
    if (v1->kind == VAL_EMBED && v1->embed_type &&
        v1->embed_type->kind == TYPE_STRING && v2->kind == VAL_NEUTRAL &&
        v2->neutral_name && strcmp(v2->neutral_name, "Coll") == 0)
      return true;
    if (v2->kind == VAL_EMBED && v2->embed_type &&
        v2->embed_type->kind == TYPE_STRING && v1->kind == VAL_NEUTRAL &&
        v1->neutral_name && strcmp(v1->neutral_name, "Coll") == 0)
      return true;

    snprintf(cctx->error_msg, sizeof(cctx->error_msg),
             "Structural mismatch between '%s' and '%s'",
             term_to_string(dep_quote(v1, cctx->depth, mctx)),
             term_to_string(dep_quote(v2, cctx->depth, mctx)));
    cctx->had_error = true;
    return false;
  }

  switch (v1->kind) {
  case VAL_UNIVERSE:
    if (!level_unify(mctx, v1->level, v2->level)) {
      snprintf(cctx->error_msg, sizeof(cctx->error_msg),
               "dep: universe level mismatch: Type %s ≠ Type %s",
               level_to_string(v1->level), level_to_string(v2->level));
      cctx->had_error = true;
      return false;
    }
    return true;

  case VAL_LEVEL_UNIV:
    return true;

  case VAL_NAT:
  case VAL_ZERO:
    return true;

  case VAL_SUCC:
    return dep_conv_vals(cctx, v1->pred, v2->pred, val_nat());

  case VAL_NUM_LIT:
    return v1->num_lit == v2->num_lit;

  case VAL_PI:
  case VAL_SIGMA: {
    // Check domains, then codomains under a fresh variable
    bool dom_ok = dep_conv_vals(cctx, v1->domain, v2->domain, NULL);
    if (!dom_ok)
      return false;
    Value *var = fresh_neutral(cctx, v1->binder_name);
    Value *cod1 = dep_closure_apply(v1->closure, var);
    Value *cod2 = dep_closure_apply(v2->closure, var);
    cctx->depth++;
    bool cod_ok = dep_conv_vals(cctx, cod1, cod2, NULL);
    cctx->depth--;
    return cod_ok;
  }

  case VAL_EQ:
    return dep_conv_vals(cctx, v1->eq_lhs, v2->eq_lhs, v1->eq_type_val) &&
           dep_conv_vals(cctx, v1->eq_rhs, v2->eq_rhs, v1->eq_type_val) &&
           dep_conv_vals(cctx, v1->eq_type_val, v2->eq_type_val, NULL);

  case VAL_REFL:
    return dep_conv_vals(cctx, v1->refl_val, v2->refl_val, NULL);

  case VAL_IF:
    return dep_conv_vals(cctx, v1->if_cond_val, v2->if_cond_val,
                         val_embed(type_bool())) &&
           dep_conv_vals(cctx, v1->if_then_val, v2->if_then_val, ty) &&
           dep_conv_vals(cctx, v1->if_else_val, v2->if_else_val, ty);

  case VAL_EMBED: {
    if (embedded_adt_type_compatible(v1->embed_type, v2->embed_type) ||
        dep_embedded_indexed_type_compatible(cctx->dctx, v1->embed_type,
                                             v2->embed_type))
      return true;
    if (!v1->embed_type || !v2->embed_type)
      return false;
    if (type_is_subtype(v1->embed_type, v2->embed_type) &&
        type_is_subtype(v2->embed_type, v1->embed_type))
      return true;
    if ((v1->embed_type->kind == TYPE_UNION ||
         v1->embed_type->kind == TYPE_OPTIONAL) &&
        !type_is_subtype(v1->embed_type, v2->embed_type)) {
      if (v1->embed_type->kind == TYPE_OPTIONAL) {
        snprintf(cctx->error_msg, sizeof(cctx->error_msg),
                 "cannot use %s as %s; narrow the optional value before "
                 "applying an operation that requires the inner type",
                 type_to_string(v1->embed_type),
                 type_to_string(v2->embed_type));
      } else {
        snprintf(cctx->error_msg, sizeof(cctx->error_msg),
                 "cannot use %s as %s; narrow the union value before applying "
                 "an operation that requires one alternative",
                 type_to_string(v1->embed_type),
                 type_to_string(v2->embed_type));
      }
      cctx->had_error = true;
      return false;
    }

    /* Pointer :: ? unifies with Pointer :: T when ? is an unknown pointee.
     * This happens when *U8 on a parameter resolves to Pointer :: unknown
     * because the inner type annotation was lost. Accept structurally. */
    if (v1->embed_type->kind == TYPE_PTR && v2->embed_type->kind == TYPE_PTR) {
      Type *p1 = v1->embed_type->element_type;
      Type *p2 = v2->embed_type->element_type;
      if (!p1 || p1->kind == TYPE_UNKNOWN)
        return true;
      if (!p2 || p2->kind == TYPE_UNKNOWN)
        return true;
      return types_equal(p1, p2);
    }

    return false;
  }

  case VAL_NEUTRAL: {
    // Both neutral: heads must match, spines must match element-wise
    const char *n1 = v1->neutral_name ? v1->neutral_name : "";
    const char *n2 = v2->neutral_name ? v2->neutral_name : "";
    if (strcmp(n1, n2) != 0) {
      const char *head1 = dep_unwrap_layout_name(n1);
      const char *head2 = dep_unwrap_layout_name(n2);
      bool same_alias_head = type_alias_target_head_matches(head1, head2) ||
                             type_alias_target_head_matches(head2, head1);
      if (!same_alias_head && v1->spine.count == 0 && v2->spine.count == 0 &&
          dep_named_type_is_subtype(n1, n2))
        return true;
      if (!same_alias_head) {
        Value *unfolded1 = dep_delta_reduce_neutral(cctx, v1);
        if (unfolded1)
          return dep_conv_vals(cctx, unfolded1, v2, ty);
        Value *unfolded2 = dep_delta_reduce_neutral(cctx, v2);
        if (unfolded2)
          return dep_conv_vals(cctx, v1, unfolded2, ty);
        snprintf(cctx->error_msg, sizeof(cctx->error_msg),
                 "dep: cannot unify %s with %s",
                 v1->neutral_name ? v1->neutral_name : "?null",
                 v2->neutral_name ? v2->neutral_name : "?null");
        cctx->had_error = true;
        return false;
      }
    }
    if (v1->spine.count != v2->spine.count) {
      snprintf(cctx->error_msg, sizeof(cctx->error_msg),
               "dep: spine length mismatch for %s: %d vs %d", v1->neutral_name,
               v1->spine.count, v2->spine.count);
      cctx->had_error = true;
      return false;
    }
    size_t compare_count = (size_t)v1->spine.count;
    size_t index_count = compare_count;
    if (dep_indexed_type_argument_count(cctx->dctx, v1->neutral_name,
                                        compare_count, &index_count))
      compare_count = index_count;
    for (size_t i = 0; i < compare_count; i++) {
      if (!dep_conv_vals(cctx, v1->spine.args[i], v2->spine.args[i], NULL))
        return false;
    }
    return true;
  }

  default:
    return true;
  }
}

bool dep_conv(ConvCtx *cctx, Value *v1, Value *v2, Value *ty) {
  return dep_conv_vals(cctx, v1, v2, ty);
}

bool dep_conv_terms(DepCtx *dctx, Term *t1, Term *t2, int depth) {
  Value *v1 = dep_eval(t1, dctx->env, dctx->mctx);
  Value *v2 = dep_eval(t2, dctx->env, dctx->mctx);
  ConvCtx cc = conv_ctx_make(dctx, depth);
  bool ok = dep_conv(&cc, v1, v2, NULL);
  if (!ok && !dctx->had_error)
    dep_error_set_id(dctx, MON_DIAG_DEPENDENT_CONVERSION_FAILED, t1->line,
                     t1->col, "terms are not definitionally equal: %s",
                     cc.error_msg);
  return ok;
}

/// Global environment

static size_t dep_env_hash(const char *name) {
  if (!name)
    return 0;
  size_t h = 5381;
  for (; *name; name++)
    h = h * 33 ^ (unsigned char)*name;
  return h % DEP_ENV_BUCKETS;
}

DepEnv *dep_env_create(void) {
  DepEnv *e = calloc(1, sizeof(DepEnv));
  e->buckets = calloc(DEP_ENV_BUCKETS, sizeof(DepEnvEntry *));
  e->size = DEP_ENV_BUCKETS;
  e->parent = NULL;
  return e;
}

DepEnv *dep_env_create_child(DepEnv *parent) {
  DepEnv *e = dep_env_create();
  e->parent = parent;
  return e;
}

void dep_env_free(DepEnv *env) {
  if (!env)
    return;
  for (size_t i = 0; i < env->size; i++) {
    DepEnvEntry *e = env->buckets[i];
    while (e) {
      DepEnvEntry *next = e->next;
      free(e->name);
      term_free(e->def_term);
      free(e);
      e = next;
    }
  }
  free(env->buckets);
  free(env);
}

void dep_env_declare(DepEnv *env, const char *name, Value *type) {
  dep_env_define(env, name, type, NULL, NULL, false);
}

void dep_env_define(DepEnv *env, const char *name, Value *type, Term *def_term,
                    Value *def_val, bool opaque) {
  size_t idx = dep_env_hash(name);
  /* Overwrite if present */
  for (DepEnvEntry *e = env->buckets[idx]; e; e = e->next) {
    if (strcmp(e->name, name) == 0) {
      e->type = type;
      e->def_term = def_term;
      e->def_val = def_val;
      e->opaque = opaque;
      e->compiler_owned_primitive = false;
      e->forward_signature = false;
      return;
    }
  }
  DepEnvEntry *e = calloc(1, sizeof(DepEnvEntry));
  e->name = strdup(name);
  e->type = type;
  e->def_term = def_term;
  e->def_val = def_val;
  e->opaque = opaque;
  e->next = env->buckets[idx];
  env->buckets[idx] = e;
}

DepEnvEntry *dep_env_lookup(DepEnv *env, const char *name) {
  if (!env || !name)
    return NULL;
  for (DepEnv *cur = env; cur; cur = cur->parent) {
    size_t idx = dep_env_hash(name);
    for (DepEnvEntry *e = cur->buckets[idx]; e; e = e->next)
      if (e->name && strcmp(e->name, name) == 0)
        return e;
  }
  return NULL;
}

static void dep_mark_compiler_owned_primitive(DepEnv *env, const char *name) {
  DepEnvEntry *entry = dep_env_lookup(env, name);
  if (entry)
    entry->compiler_owned_primitive = true;
}

/// Typing context

struct DepAdtType {
  char *name;
  char *type_operator_name;
  bool indexed_family;
  size_t nat_index_count;
  char **constructors;
  char **constructor_results;
  size_t *constructor_field_counts;
  size_t constructor_count;
  /* Shape metadata owns no borrowed AST pointers; valid for this registry's
   * lifetime, including after the declaring module's AST is released. */
  bool unary_recursive;
  size_t zero_constructor;
  size_t successor_constructor;
  struct DepAdtType *next;
};

typedef struct DepGadtType {
  char *head;
  struct DepGadtType **args;
  size_t arg_count;
} DepGadtType;
static size_t dep_gadt_kind_arity(const char *kind);
static DepGadtType *dep_gadt_parse(const char *text);
static void dep_gadt_type_free(DepGadtType *type);
static const DepAdtType *dep_adt_type_lookup(const DepCtx *ctx,
                                             const char *name);

bool dep_is_indexed_family(const DepCtx *ctx, const char *name) {
  const DepAdtType *type = dep_adt_type_lookup(ctx, name);
  return type && (type->indexed_family || type->nat_index_count > 0);
}

static void dep_adt_types_free(DepAdtType *type) {
  while (type) {
    DepAdtType *next = type->next;
    free(type->name);
    free(type->type_operator_name);
    for (size_t i = 0; i < type->constructor_count; i++)
      free(type->constructors[i]);
    for (size_t i = 0; i < type->constructor_count; i++)
      free(type->constructor_results[i]);
    free(type->constructor_field_counts);
    free(type->constructors);
    free(type->constructor_results);
    free(type);
    type = next;
  }
}

static const DepAdtType *dep_adt_type_lookup(const DepCtx *ctx,
                                             const char *name) {
  if (!ctx || !name)
    return NULL;
  if (strncmp(name, "__type_", 7) == 0)
    name += 7;
  for (const DepAdtType *type = ctx->adt_types; type; type = type->next)
    if (strcmp(type->name, name) == 0)
      return type;
  return NULL;
}

static const DepAdtType *dep_adt_type_lookup_operator(const DepCtx *ctx,
                                                      const char *token) {
  if (!ctx || !token || !token[0])
    return NULL;
  size_t token_length = strlen(token);
  const DepAdtType *match = NULL;
  for (const DepAdtType *type = ctx->adt_types; type; type = type->next) {
    const char *name = type->type_operator_name;
    if (!name)
      continue;
    size_t name_length = strlen(name);
    if (name_length != token_length + 2 || name[0] != '_' ||
        name[name_length - 1] != '_' ||
        memcmp(name + 1, token, token_length) != 0)
      continue;
    if (match && match != type)
      return NULL;
    match = type;
  }
  return match;
}

static bool dep_indexed_type_argument_count(const DepCtx *ctx, const char *name,
                                            size_t total, size_t *index_count) {
  const DepAdtType *family = dep_adt_type_lookup(ctx, name);
  if (!family || (!family->nat_index_count && !family->indexed_family))
    return false;
  if (index_count)
    *index_count = total;
  return true;
}

static size_t dep_kind_nat_index_count(const char *kind) {
  const char *cursor = kind;
  size_t count = 0;
  while (cursor && *cursor) {
    while (isspace((unsigned char)*cursor) || *cursor == '(')
      cursor++;
    if (strncmp(cursor, "Nat", 3) != 0 ||
        (isalnum((unsigned char)cursor[3]) || cursor[3] == '_'))
      break;
    cursor += 3;
    while (isspace((unsigned char)*cursor))
      cursor++;
    if (cursor[0] != '-' || cursor[1] != '>')
      break;
    cursor += 2;
    count++;
  }
  return count;
}

static bool dep_embedded_indexed_type_compatible(const DepCtx *ctx, Type *a,
                                                 Type *b) {
  if (!ctx || !a || !b || a->kind != TYPE_APP || b->kind != TYPE_APP ||
      !a->app_constructor || !b->app_constructor ||
      strcmp(a->app_constructor, b->app_constructor) != 0)
    return false;
  const DepAdtType *family = dep_adt_type_lookup(ctx, a->app_constructor);

  if (!family || (!family->nat_index_count && !family->indexed_family))
    return false;

  Type *a_args = a->app_arg;
  Type *b_args = b->app_arg;
  if (!a_args || !b_args)
    return a_args == b_args;
  if (a_args->kind != TYPE_LIST || b_args->kind != TYPE_LIST)
    return types_equal(a_args, b_args);
  if (a_args->list_count != b_args->list_count)
    return false;
  if (a_args->list_count < 0)
    return false;

  size_t app_count = (size_t)a_args->list_count;
  /* A dependent family application is equal only when every concrete
   * argument agrees. HM variables remain wildcards here; HM resolves them
   * independently at the ordinary type boundary. */
  for (size_t i = 0; i < app_count; i++) {
    Type *a_index = a_args->list_types[i];
    Type *b_index = b_args->list_types[i];
    if (!embedded_type_arg_compatible(a_index, b_index))
      return false;
  }
  return true;
}

static const Type *dep_embedded_application_argument(const Type *type,
                                                     size_t index,
                                                     size_t *count) {
  const Type *arguments = type ? type->app_arg : NULL;
  if (!arguments) {
    *count = 0;
    return NULL;
  }
  if (arguments->kind == TYPE_LIST) {
    *count = (size_t)arguments->list_count;
    return index < *count ? arguments->list_types[index] : NULL;
  }
  *count = 1;
  return index == 0 ? arguments : NULL;
}

static const char *dep_embedded_index_name(const char *name) {
  if (name && strncmp(name, "__type_", 7) == 0)
    return name + 7;
  if (name && strncmp(name, "__ctor_", 7) == 0)
    return name + 7;
  return name;
}

static Term *dep_term_of_embedded_index(DepCtx *ctx, const Type *type) {
  if (!type)
    return NULL;

  if (type->kind == TYPE_APP && type->app_constructor) {
    char constructor[320];
    char family[320];
    snprintf(constructor, sizeof(constructor), "__ctor_%s",
             type->app_constructor);
    snprintf(family, sizeof(family), "__type_%s", type->app_constructor);
    const char *head = dep_env_lookup(ctx->globals, constructor) ? constructor
                       : dep_env_lookup(ctx->globals, family)    ? family
                                                                 : NULL;
    if (!head)
      return NULL;

    size_t argument_count = 0;
    (void)dep_embedded_application_argument(type, 0, &argument_count);
    Term **arguments =
        argument_count ? calloc(argument_count, sizeof(*arguments)) : NULL;
    if (argument_count && !arguments)
      return NULL;
    for (size_t i = 0; i < argument_count; i++) {
      const Type *argument =
          dep_embedded_application_argument(type, i, &argument_count);
      arguments[i] = dep_term_of_embedded_index(ctx, argument);
      if (!arguments[i]) {
        for (size_t j = 0; j < i; j++)
          term_free(arguments[j]);
        free(arguments);
        return NULL;
      }
    }
    return term_app(term_fvar(head), arguments, (int)argument_count);
  }

  if (type->kind == TYPE_LAYOUT && type->layout_name) {
    char constructor[320];
    char family[320];
    snprintf(constructor, sizeof(constructor), "__ctor_%s", type->layout_name);
    snprintf(family, sizeof(family), "__type_%s", type->layout_name);
    if (dep_env_lookup(ctx->globals, constructor))
      return term_fvar(constructor);
    if (dep_env_lookup(ctx->globals, family))
      return term_fvar(family);
  }

  if (type->kind == TYPE_VAR || type->kind == TYPE_UNKNOWN)
    return NULL;
  return term_embed(type_clone((Type *)type));
}

static bool dep_embedded_indexed_argument_compatible(DepCtx *ctx,
                                                     const Type *expected,
                                                     Value *actual) {
  if (!ctx || !expected || !actual)
    return false;
  if (expected->kind == TYPE_VAR || expected->kind == TYPE_UNKNOWN)
    return true;

  actual = dep_force(actual, ctx->mctx);
  if (actual->kind == VAL_META) {
    MetaEntry *entry = meta_lookup(ctx->mctx, actual->meta_id);
    if (!entry || entry->state != META_UNSOLVED)
      return false;
    Term *term = dep_term_of_embedded_index(ctx, expected);
    if (!term)
      return false;
    Value *value = dep_eval(term, ctx->env, ctx->mctx);
    term_free(term);
    ConvCtx conversion = conv_ctx_make(ctx, ctx->depth);
    return dep_conv_vals(&conversion, actual, value, NULL);
  }

  if (expected->kind == TYPE_APP && expected->app_constructor) {
    if (actual->kind != VAL_NEUTRAL || !actual->neutral_name ||
        strcmp(dep_embedded_index_name(actual->neutral_name),
               expected->app_constructor) != 0)
      return false;
    size_t expected_count = 0;
    (void)dep_embedded_application_argument(expected, 0, &expected_count);
    if (actual->spine.count < 0 ||
        (size_t)actual->spine.count != expected_count)
      return false;
    for (size_t i = 0; i < expected_count; i++) {
      const Type *argument =
          dep_embedded_application_argument(expected, i, &expected_count);
      if (!dep_embedded_indexed_argument_compatible(ctx, argument,
                                                    actual->spine.args[i]))
        return false;
    }
    return true;
  }

  if (expected->kind == TYPE_LAYOUT && expected->layout_name) {
    if (actual->kind == VAL_NEUTRAL && actual->neutral_name &&
        actual->spine.count == 0 &&
        strcmp(dep_embedded_index_name(actual->neutral_name),
               expected->layout_name) == 0)
      return true;
  }

  if (actual->kind == VAL_EMBED && actual->embed_type)
    return types_equal((Type *)expected, actual->embed_type);
  return false;
}

static bool dep_embedded_indexed_value_compatible(DepCtx *ctx,
                                                  const Type *expected,
                                                  Value *actual) {
  if (!ctx || !expected || expected->kind != TYPE_APP ||
      !expected->app_constructor ||
      !dep_is_indexed_family(ctx, expected->app_constructor))
    return false;

  actual = dep_force(actual, ctx->mctx);
  if (actual->kind == VAL_META) {
    MetaEntry *entry = meta_lookup(ctx->mctx, actual->meta_id);
    if (!entry || entry->state != META_UNSOLVED)
      return false;
    Term *term = dep_term_of_embedded_index(ctx, expected);
    if (!term)
      return false;
    Value *value = dep_eval(term, ctx->env, ctx->mctx);
    term_free(term);
    ConvCtx conversion = conv_ctx_make(ctx, ctx->depth);
    return dep_conv_vals(&conversion, actual, value, NULL);
  }

  if (actual->kind != VAL_NEUTRAL || !actual->neutral_name ||
      strcmp(dep_embedded_index_name(actual->neutral_name),
             expected->app_constructor) != 0)
    return false;

  size_t expected_count = 0;
  (void)dep_embedded_application_argument(expected, 0, &expected_count);
  if (actual->spine.count < 0 || (size_t)actual->spine.count != expected_count)
    return false;
  for (size_t i = 0; i < expected_count; i++) {
    const Type *argument =
        dep_embedded_application_argument(expected, i, &expected_count);
    if (!dep_embedded_indexed_argument_compatible(ctx, argument,
                                                  actual->spine.args[i]))
      return false;
  }
  return true;
}

void dep_register_data_type(DepCtx *ctx, const AST *ast) {
  if (!ctx || !ast || ast->type != AST_DATA || !ast->data.name)
    return;
  DepAdtType *type = (DepAdtType *)dep_adt_type_lookup(ctx, ast->data.name);
  if (!type) {
    type = calloc(1, sizeof(*type));
    type->name = strdup(ast->data.name);
    type->next = ctx->adt_types;
    ctx->adt_types = type;
  }
  if (!type->type_operator_name && ast->data.type_operator_name)
    type->type_operator_name = strdup(ast->data.type_operator_name);
  if (!type->nat_index_count)
    type->nat_index_count = dep_kind_nat_index_count(ast->data.kind_signature);
  if (!type->constructor_count && ast->data.constructor_count > 0) {
    type->constructor_count = (size_t)ast->data.constructor_count;
    type->constructors = calloc(type->constructor_count, sizeof(char *));
    type->constructor_results = calloc(type->constructor_count, sizeof(char *));
    type->constructor_field_counts =
        calloc(type->constructor_count, sizeof(size_t));
    for (size_t i = 0; i < type->constructor_count; i++) {
      type->constructors[i] = strdup(ast->data.constructors[i].name);
      type->constructor_results[i] =
          ast->data.constructors[i].result_type
              ? strdup(ast->data.constructors[i].result_type)
              : NULL;
      type->constructor_field_counts[i] =
          (size_t)ast->data.constructors[i].field_count;
    }
    if (type->constructor_count == 2) {
      for (size_t i = 0; i < 2; i++) {
        const ASTDataConstructor *zero = &ast->data.constructors[i];
        const ASTDataConstructor *successor = &ast->data.constructors[1 - i];
        if (zero->field_count == 0 && successor->field_count == 1 &&
            successor->field_types && successor->field_types[0] &&
            strcmp(successor->field_types[0], type->name) == 0) {
          type->unary_recursive = true;
          type->zero_constructor = i;
          type->successor_constructor = 1 - i;
        }
      }
    }
  }
  /* A kind signature alone does not make ordinary parameters into indices.
   * `Producer e a`, for example, uses an existential constructor state but
   * returns the family at two plain parameters. Only constructor results
   * that refine an argument with structure require dependent family checking.
   */
  if (ast->data.kind_signature) {
    for (int i = 0; i < ast->data.constructor_count; i++) {
      DepGadtType *result =
          dep_gadt_parse(ast->data.constructors[i].result_type);
      if (!result)
        continue;
      for (size_t arg = 0; arg < result->arg_count; arg++) {
        const DepGadtType *index = result->args[arg];
        if (!index || index->arg_count != 0 ||
            !(index->head[0] >= 'a' && index->head[0] <= 'z')) {
          type->indexed_family = true;
          break;
        }
      }
      dep_gadt_type_free(result);
      if (type->indexed_family)
        break;
    }
  }
}

static Term *dep_term_of_imported_type(DepCtx *ctx, const Type *type) {
  if (!type)
    return term_hole();
  if (type->kind == TYPE_LAYOUT && type->layout_name) {
    char internal_name[320];
    snprintf(internal_name, sizeof(internal_name), "__type_%s",
             type->layout_name);
    if (dep_env_lookup(ctx->globals, internal_name))
      return term_fvar(internal_name);
  }
  return term_embed(type_clone((Type *)type));
}

void dep_register_imported_constructor(DepCtx *ctx,
                                       const struct EnvEntry *entry) {
  if (!ctx || !entry || entry->kind != ENV_ADT_CTOR || !entry->name ||
      !entry->return_type)
    return;

  if (getenv("MONAD_DEP_DEBUG") &&
      (strcmp(entry->name, "FZ") == 0 || strcmp(entry->name, "FS") == 0))
    fprintf(stderr,
            "[dep-import-fin] name=%s module=%s result-kind=%d "
            "result=%s\n",
            entry->name, entry->module_name ? entry->module_name : "<local>",
            (int)entry->return_type->kind, type_to_string(entry->return_type));

  for (int i = 0; i < entry->param_count; i++)
    if (entry->params[i].type && entry->params[i].type->kind == TYPE_VAR)
      return;

  if (getenv("MONAD_DEP_DEBUG") &&
      (strcmp(entry->name, "Either") == 0 || strcmp(entry->name, "Left") == 0 ||
       strcmp(entry->name, "Right") == 0))
    fprintf(stderr,
            "[dep-import-ctor] name=%s kind=%d module=%s params=%d "
            "result=%s\n",
            entry->name, (int)entry->kind,
            entry->module_name ? entry->module_name : "<local>",
            entry->param_count, type_to_string(entry->return_type));

  char constructor_name[512];
  snprintf(constructor_name, sizeof(constructor_name), "__ctor_%s",
           entry->name);
  if (dep_env_lookup(ctx->globals, constructor_name))
    return;

  Term *constructor_type = dep_term_of_imported_type(ctx, entry->return_type);
  for (int i = entry->param_count - 1; i >= 0; i--) {
    char binder_name[32];
    snprintf(binder_name, sizeof(binder_name), "__imported_p%d", i);
    Term *domain = dep_term_of_imported_type(ctx, entry->params[i].type);
    constructor_type =
        term_pi(binder_name, domain, constructor_type, IMPLICIT_EXPLICIT);
  }

  EvalEnv *empty_env = eval_env_empty();
  Value *constructor_value_type =
      dep_eval(constructor_type, empty_env, ctx->mctx);
  eval_env_free(empty_env);
  dep_env_declare(ctx->globals, constructor_name, constructor_value_type);
  /* constructor_value_type's Pi closures retain constructor_type. */
}

static bool dep_type_mentions_indexed_family(DepCtx *ctx, const char *text);

static bool dep_imported_type_is_monomorphic(const Type *type) {
  if (!type)
    return false;
  switch (type->kind) {
  case TYPE_VAR:
  case TYPE_UNKNOWN:
    return false;
  case TYPE_ARROW:
    return dep_imported_type_is_monomorphic(type->arrow_param) &&
           dep_imported_type_is_monomorphic(type->arrow_ret);
  case TYPE_FN:
    for (int i = 0; i < type->param_count; i++)
      if (!dep_imported_type_is_monomorphic(type->params[i].type))
        return false;
    return dep_imported_type_is_monomorphic(type->return_type);
  case TYPE_LIST:
  case TYPE_UNION:
  case TYPE_INTERSECTION:
    for (int i = 0; i < type->list_count; i++)
      if (!dep_imported_type_is_monomorphic(type->list_types[i]))
        return false;
    return true;
  case TYPE_VARIADIC:
  case TYPE_COLL:
  case TYPE_PTR:
  case TYPE_OPTIONAL:
    return dep_imported_type_is_monomorphic(type->element_type);
  case TYPE_ARR:
    return dep_imported_type_is_monomorphic(type->arr_element_type);
  case TYPE_MAP:
    return dep_imported_type_is_monomorphic(type->map_key_type) &&
           dep_imported_type_is_monomorphic(type->map_value_type);
  case TYPE_APP:
    return dep_imported_type_is_monomorphic(type->app_arg);
  default:
    return true;
  }
}

static AST *dep_imported_function_lambda(AST *source) {
  if (!source)
    return NULL;
  if (source->type == AST_LAMBDA)
    return source;
  if (source->type != AST_LIST)
    return NULL;

  AST *lambda = NULL;
  for (size_t i = 0; i < source->list.count; i++) {
    AST *candidate = source->list.items[i];
    if (!candidate || candidate->type != AST_LAMBDA)
      continue;
    if (lambda)
      return NULL;
    lambda = candidate;
  }
  return lambda;
}

void dep_register_imported_function(DepCtx *ctx, const struct EnvEntry *entry) {
  if (!ctx || !entry || entry->kind != ENV_FUNC || !entry->name)
    return;
  if (dep_env_lookup(ctx->globals, entry->name))
    return;
  if (!entry->is_opaque && !entry->is_primitive)
    return;

  Term *signature = NULL;
  AST *source = dep_imported_function_lambda(entry->source_ast);
  bool complete_telescope = source && source->lambda.return_type;
  bool has_indexed_family =
      complete_telescope &&
      dep_type_mentions_indexed_family(ctx, source->lambda.return_type);
  for (int parameter = 0;
       complete_telescope && parameter < source->lambda.param_count;
       parameter++) {
    const char *parameter_type = source->lambda.params[parameter].type_name;
    if (!parameter_type)
      complete_telescope = false;
    if (dep_type_mentions_indexed_family(ctx, parameter_type))
      has_indexed_family = true;
  }
  bool has_dependent_telescope =
      complete_telescope && (has_indexed_family || entry->is_opaque);
  if (entry->is_primitive && entry->source_ast &&
      entry->source_ast->type == AST_JUDGMENT &&
      entry->source_ast->judgment.claimed_type) {
    AST *primitive_name = entry->source_ast->judgment.expression;
    const char *primitive_contract =
        primitive_name && primitive_name->type == AST_SYMBOL
            ? dep_imported_primitive_signature(primitive_name->symbol)
            : NULL;
    if (primitive_contract) {
      AST *contract_ast = dep_parse_type_text(primitive_contract);
      signature = contract_ast ? dep_term_of_type_ast(ctx, contract_ast) : NULL;
      ast_free(contract_ast);
    }
    if (!signature)
      signature =
          dep_term_of_type_ast(ctx, entry->source_ast->judgment.claimed_type);
  } else if (has_dependent_telescope) {
    Term *annotated = dep_term_of_ast(ctx, source);
    if (annotated && annotated->kind == TERM_ANN)
      signature = term_clone(annotated->ann_type);
    term_free(annotated);
  }

  if (!signature) {
    if (!dep_imported_type_is_monomorphic(entry->return_type))
      return;
    for (int i = 0; i < entry->param_count; i++)
      if (!dep_imported_type_is_monomorphic(entry->params[i].type))
        return;
    signature = dep_term_of_imported_type(ctx, entry->return_type);
    for (int i = entry->param_count - 1; i >= 0; i--) {
      char binder_name[32];
      snprintf(binder_name, sizeof(binder_name), "__imported_p%d", i);
      Term *domain = dep_term_of_imported_type(ctx, entry->params[i].type);
      signature = term_pi(binder_name, domain, signature, IMPLICIT_EXPLICIT);
    }
  }
  if (!signature)
    return;

  EvalEnv *empty_env = eval_env_empty();
  Value *function_type = dep_eval(signature, empty_env, ctx->mctx);
  eval_env_free(empty_env);
  /* Imported interfaces carry a type, not a reducible body. Retain the
   * signature term for Pi-closure lifetime; a NULL def_val prevents delta
   * reduction while `opaque` preserves the source contract. */
  dep_env_define(ctx->globals, entry->name, function_type, signature, NULL,
                 entry->is_opaque);
}

void dep_register_imported_constructor_placeholder(DepCtx *ctx,
                                                   const char *name,
                                                   int field_count) {
  if (!ctx || !name || field_count < 0)
    return;

  char constructor_name[512];
  snprintf(constructor_name, sizeof(constructor_name), "__ctor_%s", name);
  if (dep_env_lookup(ctx->globals, constructor_name))
    return;

  Term *constructor_type = term_hole();
  for (int i = field_count - 1; i >= 0; i--) {
    char binder_name[32];
    snprintf(binder_name, sizeof(binder_name), "__imported_p%d", i);
    constructor_type =
        term_pi(binder_name, term_hole(), constructor_type, IMPLICIT_EXPLICIT);
  }

  EvalEnv *empty_env = eval_env_empty();
  Value *constructor_value_type =
      dep_eval(constructor_type, empty_env, ctx->mctx);
  eval_env_free(empty_env);
  dep_env_declare(ctx->globals, constructor_name, constructor_value_type);
  /* The second import pass replaces this arity-preserving placeholder with
   * the constructor's source signature. */
}

DepCtx *dep_ctx_create(const char *filename) {
  DepCtx *ctx = calloc(1, sizeof(DepCtx));
  ctx->locals = NULL;
  ctx->depth = 0;
  ctx->globals = dep_env_create();
  ctx->mctx = meta_ctx_create();
  ctx->owns_globals = true;
  ctx->owns_mctx = true;
  DepValueArena *arena = calloc(1, sizeof(*arena));
  ctx->value_arena = arena;
  g_dep_value_arena = arena;
  ctx->env = eval_env_empty();
  ctx->adt_types = NULL;
  ctx->owns_adt_types = true;
  ctx->reject_unbound = false;
  ctx->filename = filename ? filename : "<unknown>";
  mon_diag_policy_init(&ctx->diagnostic_policy);
  ctx->had_error = false;
  return ctx;
}

DepCtx *dep_ctx_child(DepCtx *parent) {
  // Shallow child: shares globals, mctx, and env; gets fresh locals
  DepCtx *ctx = calloc(1, sizeof(DepCtx));
  ctx->locals = NULL;
  ctx->depth = parent->depth;
  ctx->globals = parent->globals; // shared
  ctx->mctx = parent->mctx;       // shared
  ctx->owns_globals = false;
  ctx->owns_mctx = false;
  ctx->value_arena = parent->value_arena;
  ctx->env = eval_env_clone(parent->env);
  ctx->adt_types = parent->adt_types;
  ctx->owns_adt_types = false;
  ctx->reject_unbound = parent->reject_unbound;
  ctx->allow_implicit_type_vars = parent->allow_implicit_type_vars;
  ctx->filename = parent->filename;
  ctx->diagnostic_policy = parent->diagnostic_policy;
  ctx->diagnostic_failed = parent->diagnostic_failed;
  ctx->had_error = false;
  return ctx;
}

void dep_ctx_set_diagnostic_policy(DepCtx *ctx,
                                   const MonDiagnosticPolicy *policy,
                                   bool *diagnostic_failed) {
  if (ctx && policy) {
    ctx->diagnostic_policy = *policy;
    ctx->diagnostic_failed = diagnostic_failed;
  }
}

/* NbE values form a graph, not a tree: closures retain cloned environments,
 * environments share values, and neutral spines can point back into either.
 * The old cleanup intentionally freed only the outer shells, which made a
 * persistent batch compiler retain every value produced by dependent
 * elaboration.  Collect the reachable graph once, then release all value and
 * environment shells without attempting to free borrowed source Terms. */
typedef struct {
  Value **values;
  size_t value_count, value_cap;
  EvalEnv **envs;
  size_t env_count, env_cap;
} DepOwnedGraph;

static bool dep_graph_has_value(const DepOwnedGraph *g, Value *v) {
  for (size_t i = 0; i < g->value_count; i++)
    if (g->values[i] == v)
      return true;
  return false;
}

static bool dep_graph_has_env(const DepOwnedGraph *g, EvalEnv *e) {
  for (size_t i = 0; i < g->env_count; i++)
    if (g->envs[i] == e)
      return true;
  return false;
}

static void dep_graph_visit_value(DepOwnedGraph *g, Value *v);

static void dep_graph_visit_env(DepOwnedGraph *g, EvalEnv *env) {
  if (!env || dep_graph_has_env(g, env))
    return;
  if (g->env_count == g->env_cap) {
    size_t cap = g->env_cap ? g->env_cap * 2 : 64;
    EvalEnv **items = realloc(g->envs, cap * sizeof(*items));
    if (!items)
      return;
    g->envs = items;
    g->env_cap = cap;
  }
  g->envs[g->env_count++] = env;
  for (EvalEnvEntry *entry = env->head; entry; entry = entry->next)
    dep_graph_visit_value(g, entry->val);
}

static void dep_graph_visit_spine(DepOwnedGraph *g, Spine spine) {
  for (int i = 0; i < spine.count; i++)
    dep_graph_visit_value(g, spine.args[i]);
}

static void dep_graph_visit_value(DepOwnedGraph *g, Value *v) {
  if (!v || dep_graph_has_value(g, v))
    return;
  if (g->value_count == g->value_cap) {
    size_t cap = g->value_cap ? g->value_cap * 2 : 256;
    Value **items = realloc(g->values, cap * sizeof(*items));
    if (!items)
      return;
    g->values = items;
    g->value_cap = cap;
  }
  g->values[g->value_count++] = v;
  switch (v->kind) {
  case VAL_PI:
  case VAL_SIGMA:
  case VAL_LAM:
    dep_graph_visit_value(g, v->domain);
    dep_graph_visit_env(g, v->closure.env);
    break;
  case VAL_PAIR:
    dep_graph_visit_value(g, v->fst);
    dep_graph_visit_value(g, v->snd);
    break;
  case VAL_SUCC:
    dep_graph_visit_value(g, v->pred);
    break;
  case VAL_EQ:
    dep_graph_visit_value(g, v->eq_lhs);
    dep_graph_visit_value(g, v->eq_rhs);
    dep_graph_visit_value(g, v->eq_type_val);
    break;
  case VAL_REFL:
    dep_graph_visit_value(g, v->refl_val);
    break;
  case VAL_IF:
    dep_graph_visit_value(g, v->if_cond_val);
    dep_graph_visit_value(g, v->if_then_val);
    dep_graph_visit_value(g, v->if_else_val);
    break;
  case VAL_NEUTRAL:
  case VAL_META:
    dep_graph_visit_spine(g, v->spine);
    break;
  default:
    break;
  }
}

static void dep_graph_release(DepOwnedGraph *g) {
  if (!g)
    return;
  for (size_t i = 0; i < g->env_count; i++) {
    EvalEnv *env = g->envs[i];
    EvalEnvEntry *entry = env->head;
    while (entry) {
      EvalEnvEntry *next = entry->next;
      free(entry);
      entry = next;
    }
    free(env);
  }
  free(g->values);
  free(g->envs);
  memset(g, 0, sizeof(*g));
}

static void dep_value_arena_release(DepValueArena *arena) {
  if (!arena)
    return;
  for (size_t i = 0; i < arena->count; i++) {
    Value *v = arena->items[i];
    free(v->binder_name);
    free(v->neutral_name);
    level_free(v->level);
    free(v->spine.args);
    free(v);
  }
  for (size_t i = 0; i < arena->retained_term_count; i++)
    term_free(arena->retained_terms[i]);
  free(arena->retained_terms);
  free(arena->items);
  free(arena);
}

static void dep_ctx_release_owned_graph(DepCtx *ctx) {
  if (!ctx || (!ctx->owns_globals && !ctx->owns_mctx))
    return;
  DepOwnedGraph graph = {0};
  if (ctx->owns_globals && ctx->globals) {
    for (size_t i = 0; i < ctx->globals->size; i++) {
      for (DepEnvEntry *entry = ctx->globals->buckets[i]; entry;
           entry = entry->next) {
        dep_graph_visit_value(&graph, entry->type);
        dep_graph_visit_value(&graph, entry->def_val);
      }
    }
  }
  if (ctx->owns_mctx && ctx->mctx) {
    for (int i = 0; i < ctx->mctx->count; i++)
      dep_graph_visit_value(&graph, ctx->mctx->entries[i].type);
  }
  dep_graph_visit_env(&graph, ctx->env);
  for (DepCtxEntry *entry = ctx->locals; entry; entry = entry->next) {
    dep_graph_visit_value(&graph, entry->type);
    dep_graph_visit_value(&graph, entry->val);
  }
  dep_graph_release(&graph);
}

void dep_ctx_free(DepCtx *ctx) {
  if (!ctx)
    return;
  DepCtxEntry *e = ctx->locals;
  while (e) {
    DepCtxEntry *next = e->next;
    free(e->name);
    free(e);
    e = next;
  }
  if (ctx->owns_globals || ctx->owns_mctx) {
    dep_ctx_release_owned_graph(ctx);
    DepValueArena *arena = ctx->value_arena;
    if (g_dep_value_arena == arena)
      g_dep_value_arena = NULL;
    dep_value_arena_release(arena);
    ctx->value_arena = NULL;
    if (ctx->owns_globals) {
      dep_env_free(ctx->globals);
      ctx->globals = NULL;
    }
    if (ctx->owns_mctx) {
      meta_ctx_free(ctx->mctx);
      ctx->mctx = NULL;
    }
  } else {
    eval_env_free(ctx->env);
  }
  dep_derivation_free(ctx->last_derivation);
  if (ctx->owns_adt_types)
    dep_adt_types_free(ctx->adt_types);
  // globals and mctx are either shared or freed by the caller
  free(ctx);
}

void dep_ctx_push(DepCtx *ctx, const char *name, Value *type) {
  DepCtxEntry *e = calloc(1, sizeof(DepCtxEntry));
  e->name = strdup(name);
  e->type = type;
  e->val = NULL;
  e->next = ctx->locals;
  ctx->locals = e;

  // Extend the semantic environment with a fresh neutral
  char fresh[64];
  snprintf(fresh, sizeof(fresh), "%s!%d", name, ctx->depth);
  EvalEnv *old_env = ctx->env;
  ctx->env = eval_env_extend(old_env,
                             val_neutral(fresh, ctx->depth, val_spine_empty()));
  free(old_env);
  ctx->depth++;
}

void dep_ctx_push_def(DepCtx *ctx, const char *name, Value *type, Value *val) {
  DepCtxEntry *e = calloc(1, sizeof(DepCtxEntry));
  e->name = strdup(name);
  e->type = type;
  e->val = val;
  e->next = ctx->locals;
  ctx->locals = e;

  EvalEnv *old_env = ctx->env;
  ctx->env = eval_env_extend(old_env, val);
  free(old_env);
  ctx->depth++;
}

void dep_ctx_pop(DepCtx *ctx) {
  if (!ctx->locals)
    return;
  DepCtxEntry *e = ctx->locals;
  ctx->locals = e->next;
  free(e->name);
  free(e);
  // Shrink env: rebuild without the head entry
  if (ctx->env && ctx->env->head) {
    EvalEnvEntry *old_head = ctx->env->head;
    ctx->env->head = old_head->next;
    ctx->env->level--;
    free(old_head);
  }
  if (ctx->depth > 0)
    ctx->depth--;
}

DepCtxEntry *dep_ctx_lookup_local(DepCtx *ctx, const char *name) {
  for (DepCtxEntry *e = ctx->locals; e; e = e->next)
    if (strcmp(e->name, name) == 0)
      return e;
  return NULL;
}

static int dep_ctx_local_index(DepCtx *ctx, const char *name) {
  int index = 0;
  for (DepCtxEntry *entry = ctx ? ctx->locals : NULL; entry;
       entry = entry->next, index++)
    if (strcmp(entry->name, name) == 0)
      return index;
  return -1;
}

static DepCtxEntry *dep_type_predicate_local(DepCtx *ctx, Term *condition,
                                             bool false_branch,
                                             Type **narrowed_type) {
  AST *source = condition ? condition->source_ast : NULL;
  if (!ctx || !source || source->type != AST_LIST || source->list.count != 2 ||
      !source->list.items[0] || !source->list.items[1] ||
      source->list.items[0]->type != AST_SYMBOL ||
      source->list.items[1]->type != AST_SYMBOL)
    return NULL;
  const char *predicate = source->list.items[0]->symbol;
  Type *target = NULL;
  if (strcmp(predicate, "Int?") == 0)
    target = type_int();
  else if (strcmp(predicate, "Bool?") == 0)
    target = type_bool();
  else if (strcmp(predicate, "nil?") == 0 || strcmp(predicate, "__is-nil") == 0)
    target = type_nil();
  if (!target)
    return NULL;
  DepCtxEntry *entry = dep_ctx_lookup_local(ctx, source->list.items[1]->symbol);
  Type *original = entry && entry->type && entry->type->kind == VAL_EMBED
                       ? entry->type->embed_type
                       : NULL;
  if (getenv("MONAD_DEP_DEBUG") && strcmp(predicate, "__is-nil") == 0 &&
      strncmp(source->list.items[1]->symbol, "__monad_match_target_", 21) == 0)
    fprintf(stderr,
            "[dep-match-narrow] name=%s found=%d original=%s false=%d\n",
            source->list.items[1]->symbol, entry != NULL,
            original ? type_to_string(original) : "<unknown>",
            false_branch ? 1 : 0);
  if (!original ||
      (original->kind != TYPE_UNION && original->kind != TYPE_OPTIONAL &&
       original->kind != TYPE_ANY) ||
      (!false_branch &&
       (target->kind == TYPE_NIL || !type_is_subtype(target, original)))) {
    type_free(target);
    return NULL;
  }
  if (false_branch) {
    Type *remainder = NULL;
    if (original->kind == TYPE_OPTIONAL && original->element_type &&
        type_is_subtype(original->element_type, target)) {
      remainder = type_nil();
    } else if (original->kind == TYPE_OPTIONAL && original->element_type &&
               target->kind == TYPE_NIL) {
      remainder = type_clone(original->element_type);
    } else if (original->kind == TYPE_UNION) {
      Type **members = calloc((size_t)original->list_count, sizeof(*members));
      if (members) {
        size_t count = 0;
        for (int i = 0; i < original->list_count; i++)
          if (!type_is_subtype(original->list_types[i], target))
            members[count++] = original->list_types[i];
        if (count == 1)
          remainder = type_clone(members[0]);
        else if (count > 1)
          remainder = type_union(members, count);
        free(members);
      }
    }
    type_free(target);
    target = remainder;
    if (!target)
      return NULL;
  }
  *narrowed_type = target;
  return entry;
}

Value *dep_ctx_type_at_level(DepCtx *ctx, int level) {
  int i = 0;
  for (DepCtxEntry *e = ctx->locals; e; e = e->next, i++)
    if (i == (ctx->depth - 1 - level))
      return e->type;
  return NULL;
}

/// Bidirectional type checker
//
//  dep_infer — Γ ⊢ t ⇒ A
//
//  Returns the synthesised type Value, or NULL on ERROR.
//  Annotates ctx->had_error on failure.
//
// dep_freshen_type: walk a Term (already quoted from a Value) and replace
// every TERM_META node with a brand-new fresh meta. This implements
// let-polymorphism: each call site to a polymorphic global gets its own
// independent unification variables, so (id "ciao") and (id 3) never
// interfere with each other's solutions.
//
// We pass a small parallel arrays of (old_id -> new_id) mappings so that
// the same meta appearing multiple times in one type (e.g. Π(x:?0).?0)
// gets consistently renamed to the same fresh meta throughout.
//
/* dep_freshen_type_val was removed; dep_freshen_term drives freshening now. */

static Term *dep_freshen_term(DepCtx *ctx, Term *t, int *old_ids, int *new_ids,
                              int *count, int cap, const char **old_names,
                              int *name_ids, int *name_count) {
  if (!t)
    return NULL;
  switch (t->kind) {
  case TERM_META: {
    int id = t->meta_id;
    // Look for an existing mapping
    for (int i = 0; i < *count; i++) {
      if (old_ids[i] == id)
        return term_meta(new_ids[i]);
    }
    MetaEntry *old_meta = meta_lookup(ctx->mctx, id);
    int fresh_id = dep_meta_fresh(
        ctx, old_meta && old_meta->type ? old_meta->type : val_universe_n(0),
        "?inst");
    if (*count < cap) {
      old_ids[(*count)] = id;
      new_ids[(*count)] = fresh_id;
      (*count)++;
    }
    if (old_meta && old_meta->type) {
      Term *old_type = dep_quote(old_meta->type, old_meta->depth, ctx->mctx);
      if (!old_type)
        return NULL;
      Term *fresh_type =
          dep_freshen_term(ctx, old_type, old_ids, new_ids, count, cap,
                           old_names, name_ids, name_count);
      term_free(old_type);
      if (!fresh_type)
        return NULL;
      EvalEnv *empty = eval_env_empty();
      Value *fresh_type_value = dep_eval(fresh_type, empty, ctx->mctx);
      eval_env_free(empty);
      MetaEntry *new_meta = meta_lookup(ctx->mctx, fresh_id);
      if (new_meta)
        new_meta->type = fresh_type_value;
      /* The evaluated Pi may retain its quoted type as a closure body. */
    }
    return term_meta(fresh_id);
  }
  case TERM_FVAR:
    /* Uppercase names that are not registered types are implicit type
     * variables in HM signatures.  Give each call site a fresh metavariable,
     * preserving equality between repeated occurrences in this one type. */
    if (t->fvar_name && strcmp(t->fvar_name, "Level") != 0 &&
        t->fvar_name[0] >= 'A' && t->fvar_name[0] <= 'Z') {
      char type_name[256];
      snprintf(type_name, sizeof(type_name), "__type_%s", t->fvar_name);
      char constructor_name[256];
      snprintf(constructor_name, sizeof(constructor_name), "__ctor_%s",
               t->fvar_name);
      if (!dep_env_lookup(ctx->globals, type_name) &&
          !dep_env_lookup(ctx->globals, constructor_name)) {
        for (int i = 0; i < *name_count; i++) {
          if (strcmp(old_names[i], t->fvar_name) == 0)
            return term_meta(name_ids[i]);
        }
        int fresh_id = dep_meta_fresh(ctx, val_universe_n(0), t->fvar_name);
        if (*name_count < cap) {
          old_names[*name_count] = t->fvar_name;
          name_ids[*name_count] = fresh_id;
          (*name_count)++;
        }
        return term_meta(fresh_id);
      }
    }
    return term_fvar(t->fvar_name);
  case TERM_BVAR:
    return term_bvar(t->bvar_index);
  case TERM_TYPE:
    return term_type(level_clone(t->type_level));
  case TERM_KIND:
    return term_kind();
  case TERM_LEVEL_UNIV:
    return term_level_univ();
  case TERM_NAT:
    return term_nat();
  case TERM_ZERO:
    return term_zero();
  case TERM_HOLE:
    return term_hole();
  case TERM_EMBED:
    return term_embed(t->embed_type);
  case TERM_NUM_LIT:
    return term_num_lit(t->num_lit);
  case TERM_PI: {
    Term *dom = dep_freshen_term(ctx, t->binder_dom, old_ids, new_ids, count,
                                 cap, old_names, name_ids, name_count);
    Term *body = dep_freshen_term(ctx, t->binder_body, old_ids, new_ids, count,
                                  cap, old_names, name_ids, name_count);
    return term_pi(t->binder_name, dom, body, t->implicit);
  }
  case TERM_LAM: {
    Term *dom = dep_freshen_term(ctx, t->binder_dom, old_ids, new_ids, count,
                                 cap, old_names, name_ids, name_count);
    Term *body = dep_freshen_term(ctx, t->binder_body, old_ids, new_ids, count,
                                  cap, old_names, name_ids, name_count);
    return term_lam(t->binder_name, dom, body);
  }
  case TERM_SIGMA: {
    Term *dom = dep_freshen_term(ctx, t->binder_dom, old_ids, new_ids, count,
                                 cap, old_names, name_ids, name_count);
    Term *body = dep_freshen_term(ctx, t->binder_body, old_ids, new_ids, count,
                                  cap, old_names, name_ids, name_count);
    return term_sigma(t->binder_name, dom, body);
  }
  case TERM_APP: {
    bool nat_successor = t->app_fn && t->app_fn->kind == TERM_FVAR &&
                         t->app_fn->fvar_name &&
                         (strcmp(t->app_fn->fvar_name, "S") == 0 ||
                          strcmp(t->app_fn->fvar_name, "succ") == 0);
    Term *fn = nat_successor
                   ? term_fvar(t->app_fn->fvar_name)
                   : dep_freshen_term(ctx, t->app_fn, old_ids, new_ids, count,
                                      cap, old_names, name_ids, name_count);
    Term **args = malloc(sizeof(Term *) * t->app_argc);
    for (int i = 0; i < t->app_argc; i++)
      args[i] = dep_freshen_term(ctx, t->app_args[i], old_ids, new_ids, count,
                                 cap, old_names, name_ids, name_count);
    return term_app(fn, args, t->app_argc);
  }
  default:
    return term_clone(t);
  }
}

Value *dep_freshen_type(DepCtx *ctx, Term *quoted_type) {
  int old_ids[256], new_ids[256], count = 0;
  const char *old_names[256];
  int name_ids[256], name_count = 0;
  Term *fresh_term =
      dep_freshen_term(ctx, quoted_type, old_ids, new_ids, &count, 256,
                       old_names, name_ids, &name_count);
  EvalEnv *ee = eval_env_empty();
  Value *v = dep_eval(fresh_term, ee, ctx->mctx);
  eval_env_free(ee);
  // fresh_term is intentionally not freed: v's closures may reference it
  return v;
}

static bool dep_term_numeric_index(Term *t, int *out_index);

static Value *dep_infer_internal(DepCtx *ctx, Term *t);

Value *dep_infer(DepCtx *ctx, Term *t) {
  if (!t)
    return val_universe_n(0);
  if (ctx->had_error)
    return NULL;

  if (g_trace_enabled) {
    shared_trace_indent();
    fprintf(stderr, "├─ \033[36mInfer\033[0m %s\n", term_to_string(t));
    g_trace_depth++;
  }

  Value *res = dep_infer_internal(ctx, t);

  if (res && t && t->source_ast) {
    Type *hm_ty = dep_ground_of_value_env(res, ctx->mctx, ctx->globals);
    if (hm_ty) {
      if (t->source_ast->inferred_type)
        type_free(t->source_ast->inferred_type);
      t->source_ast->inferred_type = hm_ty;
    }
  }

  if (g_trace_enabled) {
    g_trace_depth--;
    shared_trace_indent();
    if (res) {
      Term *q = dep_quote(res, ctx->depth, ctx->mctx);
      fprintf(stderr, "└─ \033[32mOK\033[0m: %s : %s\n", term_to_string(t),
              term_to_string(q));
      term_free(q);
    } else {
      fprintf(stderr, "└─ \033[31mFAIL\033[0m\n");
    }
  }
  return res;
}

static Value *dep_infer_sort(DepCtx *ctx, Term *type) {
  Value *sort = dep_force(dep_infer(ctx, type), ctx->mctx);
  if (!sort)
    return NULL;
  if (sort->kind == VAL_LEVEL_UNIV)
    return sort;
  if (sort->kind != VAL_UNIVERSE) {
    dep_error_set_id(ctx, MON_DIAG_EXPECTED_UNIVERSE_TYPE,
                     type ? type->line : 0, type ? type->col : 0,
                     "expected a type (universe), got %s",
                     term_to_string(dep_quote(sort, ctx->depth, ctx->mctx)));
    return NULL;
  }
  LevelNormalForm normal;
  if (!level_normal_form(sort->level, &normal)) {
    dep_error_set_id(ctx, MON_DIAG_UNIVERSE_LEVEL_TOO_LARGE,
                     type ? type->line : 0, type ? type->col : 0,
                     "invalid or overflowing dependent universe level");
    return NULL;
  }
  level_normal_free(&normal);
  return sort;
}

static Value *dep_sort_join(Value *left, Value *right) {
  if (left->kind == VAL_LEVEL_UNIV && right->kind == VAL_LEVEL_UNIV)
    return val_level_univ();
  if (left->kind == VAL_LEVEL_UNIV || right->kind == VAL_LEVEL_UNIV)
    return val_level_univ();
  return val_universe(
      level_max(level_clone(left->level), level_clone(right->level)));
}

static bool dep_value_has_structural_nat_layout(const DepCtx *ctx,
                                                const Type *type) {
  if (!ctx || !type || type->kind != TYPE_LAYOUT || !type->layout_name ||
      strcmp(type->layout_name, "Nat") != 0)
    return false;
  const DepAdtType *adt = dep_adt_type_lookup(ctx, "Nat");
  if (!adt || !adt->unary_recursive || adt->constructor_count != 2)
    return false;
  bool has_zero = false;
  bool has_successor = false;
  for (size_t i = 0; i < adt->constructor_count; i++) {
    has_zero |= adt->constructors[i] && strcmp(adt->constructors[i], "Z") == 0;
    has_successor |=
        adt->constructors[i] && strcmp(adt->constructors[i], "S") == 0;
  }
  return has_zero && has_successor;
}

static bool dep_value_is_nat_type(DepCtx *ctx, Value *type, MetaCtx *mctx) {
  type = dep_force(type, mctx);
  return type && (type->kind == VAL_NAT ||
                  (type->kind == VAL_NEUTRAL && type->neutral_name &&
                   strcmp(type->neutral_name, "__type_Nat") == 0 &&
                   type->spine.count == 0) ||
                  (type->kind == VAL_EMBED &&
                   dep_value_has_structural_nat_layout(ctx, type->embed_type)));
}

static Value *dep_local_term_type(DepCtx *ctx, Term *term) {
  if (!ctx || !term)
    return NULL;
  if (term->kind == TERM_FVAR) {
    DepCtxEntry *local = dep_ctx_lookup_local(ctx, term->fvar_name);
    return local ? local->type : NULL;
  }
  if (term->kind == TERM_BVAR)
    return dep_ctx_type_at_level(ctx, term->bvar_index);
  return NULL;
}

static Value *dep_infer_internal(DepCtx *ctx, Term *t) {
  switch (t->kind) {

  // ── Universes ──────────────────────────────────────────────────
  case TERM_TYPE: {
    // Type u : Type (u+1)  — the universe formation rule
    LevelNormalForm normal;
    if (!level_normal_form(t->type_level, &normal)) {
      dep_error_set_id(ctx, MON_DIAG_UNIVERSE_LEVEL_TOO_LARGE, t->line, t->col,
                       "invalid or overflowing dependent universe level");
      return NULL;
    }
    level_normal_free(&normal);
    return val_universe(level_succ(level_clone(t->type_level)));
  }

  case TERM_KIND:
    return val_level_univ();

  case TERM_LEVEL_UNIV:
    return val_level_univ();

  case TERM_NAT:
    return val_universe_n(0);

  case TERM_ZERO:
    return val_nat();

  case TERM_NUM_LIT:
    return val_nat();

  case TERM_EMBED:
    // Ground types live at universe 0 by convention
    return val_universe_n(0);

  // ── Variables ──────────────────────────────────────────────────
  case TERM_BVAR: {
    Value *ty = t->bvar_index >= 0 && t->bvar_index < ctx->depth
                    ? dep_ctx_type_at_level(ctx, ctx->depth - t->bvar_index - 1)
                    : NULL;
    if (!ty) {
      dep_error_set_id(ctx, MON_DIAG_DEPENDENT_INDEX_OUT_OF_RANGE, t->line,
                       t->col, "De Bruijn index %d out of range (depth %d)",
                       t->bvar_index, ctx->depth);
      return NULL;
    }
    return ty;
  }

  case TERM_FVAR: {
    // Check local context first, then globals
    DepCtxEntry *local = dep_ctx_lookup_local(ctx, t->fvar_name);
    if (local)
      return local->type;
    DepEnvEntry *global = dep_env_lookup(ctx->globals, t->fvar_name);
    if (global) {
      // Instantiate the global's type by quoting it and re-evaluating
      // with fresh metavariables. This is the core of let-polymorphism:
      // every call site gets an independent copy of the type variables
      // so that e.g. (id "ciao") and (id 3) can each solve ?0 freely
      // without the first call permanently specializing the function.
      Term *quoted = dep_quote(global->type, 0, ctx->mctx);
      Value *instantiated = dep_freshen_type(ctx, quoted);
      term_free(quoted);
      return instantiated;
    }

    if (ctx->reject_unbound) {
      dep_error_set_id(ctx, MON_DIAG_UNBOUND_DEPENDENT_VARIABLE, t->line,
                       t->col, "unbound variable '%s' in explicit context",
                       t->fvar_name);
      return NULL;
    }

    // TEMPORARY SHADOW PASS HACK:
    // Automatically invent a hole for any unbound global function (like 'show'
    // or 'if')
    int id = dep_meta_fresh(ctx, val_universe_n(0), t->fvar_name);
    return val_meta(id, val_spine_empty());
  }

  // ── Annotation — explicit type ascription ─────────────────────
  case TERM_ANN: {
    Value *ann_ty = dep_eval(t->ann_type, ctx->env, ctx->mctx);
    if (t->ann_integral_cast) {
      Value *source = dep_infer(ctx, t->ann_term);
      source = source ? dep_force(source, ctx->mctx) : NULL;
      if (!source)
        return NULL;
      if (source->kind == VAL_EMBED && source->embed_type &&
          (source->embed_type->kind == TYPE_INT ||
           source->embed_type->kind == TYPE_CHAR) &&
          ann_ty && ann_ty->kind == VAL_EMBED && ann_ty->embed_type &&
          (ann_ty->embed_type->kind == TYPE_INT ||
           ann_ty->embed_type->kind == TYPE_CHAR)) {
        t->ann_integral_cast =
            source->embed_type->kind != ann_ty->embed_type->kind;
        return ann_ty;
      }
    }
    // Check the term against the ascribed type
    if (!dep_check(ctx, t->ann_term, ann_ty))
      return NULL;
    return ann_ty;
  }

  // ── Lambda (Fallback Inference) ────────────────────────────────
  case TERM_LAM: {
    // If no domain annotation, generate a fresh metavariable for the
    // parameter type. This supports let-as-lambda and other unannotated
    // lambdas where the argument type is determined from the call site.
    Value *dom_val;
    Term *dom_term;
    if (!t->binder_dom || t->binder_dom->kind == TERM_HOLE) {
      int meta_id = dep_meta_fresh(ctx, val_universe_n(0),
                                   t->binder_name ? t->binder_name : "?lam");
      dom_val = val_meta(meta_id, val_spine_empty());
      dom_term = term_meta(meta_id);
    } else {
      dom_val = dep_eval(t->binder_dom, ctx->env, ctx->mctx);
      dom_term = term_clone(t->binder_dom);
    }
    dep_ctx_push(ctx, t->binder_name, dom_val);
    Value *body_ty = dep_infer(ctx, t->binder_body);

    if (!body_ty) {
      dep_ctx_pop(ctx);
      return NULL;
    }
    Term *body_ty_term = dep_quote(body_ty, ctx->depth, ctx->mctx);
    dep_ctx_pop(ctx);

    Term *pi_term =
        term_pi(t->binder_name, dom_term, body_ty_term, IMPLICIT_EXPLICIT);
    Value *pi_val = dep_eval(pi_term, ctx->env, ctx->mctx);
    /* DO NOT FREE pi_term: pi_val captures its body in a closure! */
    return pi_val;
  }

  // ── Π-type formation ───────────────────────────────────────────
  case TERM_PI: {
    if (getenv("MONAD_DEP_DEBUG") && t->binder_dom &&
        t->binder_dom->kind == TERM_FVAR && t->binder_dom->fvar_name &&
        strcmp(t->binder_dom->fvar_name, "__ctor_Z") == 0) {
      fprintf(stderr, "[dep-pi-zero-domain] binder=%s pi=%s\n",
              t->binder_name ? t->binder_name : "_", term_to_string(t));
    }
    if (getenv("MONAD_DEP_DEBUG") && t->binder_body &&
        t->binder_body->kind == TERM_FVAR && t->binder_body->fvar_name &&
        strcmp(t->binder_body->fvar_name, "__ctor_Z") == 0) {
      fprintf(stderr, "[dep-pi-zero-body] binder=%s pi=%s\n",
              t->binder_name ? t->binder_name : "_", term_to_string(t));
    }
    Value *domain_sort = dep_infer_sort(ctx, t->binder_dom);
    if (!domain_sort)
      return NULL;
    // Check body under extended context
    Value *dom_val = dep_eval(t->binder_dom, ctx->env, ctx->mctx);
    dep_ctx_push(ctx, t->binder_name, dom_val);
    Value *body_sort = dep_infer_sort(ctx, t->binder_body);
    dep_ctx_pop(ctx);
    if (!body_sort)
      return NULL;
    return dep_sort_join(domain_sort, body_sort);
  }

  // ── Pair synthesis ────────────────────────────────────────────
  case TERM_PAIR: {
    Value *fst_ty = dep_infer(ctx, t->pair_fst);
    if (!fst_ty)
      return NULL;
    Value *snd_ty = dep_infer(ctx, t->pair_snd);
    if (!snd_ty)
      return NULL;
    Term *sigma_term = term_sigma("_", dep_quote(fst_ty, ctx->depth, ctx->mctx),
                                  dep_quote(snd_ty, ctx->depth, ctx->mctx));
    /* The resulting value closes over sigma_term's codomain. */
    return dep_eval(sigma_term, ctx->env, ctx->mctx);
  }

  // ── Σ-type formation ───────────────────────────────────────────
  case TERM_SIGMA: {
    Value *domain_sort = dep_infer_sort(ctx, t->binder_dom);
    if (!domain_sort)
      return NULL;
    Value *dom_val = dep_eval(t->binder_dom, ctx->env, ctx->mctx);
    dep_ctx_push(ctx, t->binder_name, dom_val);
    Value *body_sort = dep_infer_sort(ctx, t->binder_body);
    dep_ctx_pop(ctx);
    if (!body_sort)
      return NULL;
    return dep_sort_join(domain_sort, body_sort);
  }

  // ── Application ───────────────────────────────────────────────
  case TERM_APP: {
    if (t->app_argc == 2 && t->app_fn && t->app_fn->kind == TERM_FVAR &&
        t->app_fn->fvar_name &&
        (strcmp(t->app_fn->fvar_name, "+") == 0 ||
         strcmp(t->app_fn->fvar_name, "*") == 0)) {
      Value *left_type = dep_local_term_type(ctx, t->app_args[0]);
      Value *right_type = dep_local_term_type(ctx, t->app_args[1]);
      if (dep_value_is_nat_type(ctx, left_type, ctx->mctx) &&
          dep_value_is_nat_type(ctx, right_type, ctx->mctx))
        return left_type;
    }

    Value *fn_ty = dep_infer(ctx, t->app_fn);
    if (!fn_ty)
      return NULL;

    for (int i = 0; i < t->app_argc; i++) {
      fn_ty = dep_force(fn_ty, ctx->mctx);
      // Insert implicit arguments automatically
      while (fn_ty && fn_ty->kind == VAL_PI &&
             fn_ty->implicit == IMPLICIT_IMPLICIT) {
        int meta_id = dep_meta_fresh(ctx, fn_ty->domain, "?impl");
        Value *meta_val = val_meta(meta_id, val_spine_empty());
        fn_ty = dep_closure_apply(fn_ty->closure, meta_val);
        fn_ty = dep_force(fn_ty, ctx->mctx);
      }
      if (fn_ty && fn_ty->kind == VAL_META) {
        // If it's a hole (like our dummy stdlib functions), we cannot check
        // domain types. We just assume the argument is fine and return another
        // hole as the result type.
        fn_ty = val_meta(dep_meta_fresh(ctx, val_universe_n(0), "?ret"),
                         val_spine_empty());
        continue;
      }
      // Protect against eager Peano coercion masquerading as a function type
      if (fn_ty && (fn_ty->kind == VAL_NAT || fn_ty->kind == VAL_SUCC ||
                    fn_ty->kind == VAL_ZERO || fn_ty->kind == VAL_NUM_LIT)) {
        fn_ty = val_embed(type_int()); // Safely collapse numeric constants back
                                       // to structural bounds
      }

      // Handle collections acting as functions (indexing)
      if (fn_ty && fn_ty->kind == VAL_EMBED && fn_ty->embed_type) {
        int k = fn_ty->embed_type->kind;
        if (k == TYPE_COLL || k == TYPE_LIST || k == TYPE_ARR ||
            k == TYPE_PTR || k == TYPE_STRING || k == TYPE_MAP) {
          if (k != TYPE_MAP) {
            if (!dep_check(ctx, t->app_args[i], val_embed(type_int())))
              return NULL;
          }
          Type *elem_type = NULL;
          if (k == TYPE_COLL)
            elem_type = fn_ty->embed_type->element_type;
          else if (k == TYPE_LIST && fn_ty->embed_type->list_count == 1)
            elem_type = fn_ty->embed_type->list_elem;
          else if (k == TYPE_ARR)
            elem_type = fn_ty->embed_type->arr_element_type;
          else if (k == TYPE_PTR)
            elem_type = fn_ty->embed_type->element_type;
          else if (k == TYPE_STRING)
            elem_type = type_char();

          if (elem_type) {
            fn_ty = val_embed(type_clone(elem_type));
          } else {
            fn_ty = val_meta(dep_meta_fresh(ctx, val_universe_n(0), "?elem"),
                             val_spine_empty());
          }
          continue;
        }
      }

      if (fn_ty && fn_ty->kind == VAL_SIGMA) {
        int index_value = -1;
        if (dep_term_numeric_index(t->app_args[i], &index_value)) {
          if (index_value == 0) {
            return fn_ty->domain;
          }

          if (index_value == 1) {
            Term *fst_term = term_fst(term_clone(t->app_fn));
            Value *fst_val = dep_eval(fst_term, ctx->env, ctx->mctx);
            term_free(fst_term);
            return dep_closure_apply(fn_ty->closure, fst_val);
          }
        }
      }

      if (!fn_ty || fn_ty->kind != VAL_PI) {
        /* Tuple/product formation: (A b c ...) where A is not a Pi.
         * This implements the "lists and tuples are the same" semantic:
         * (JNull r) is a 2-tuple of (Json, String), not a function call.
         * We accept remaining args as tuple elements and return a LIST type
         * whose elements are the types of all components.              */
        if (fn_ty && (fn_ty->kind == VAL_EMBED || fn_ty->kind == VAL_NEUTRAL ||
                      fn_ty->kind == VAL_UNIVERSE)) {
          /* Consume all remaining args as tuple elements, infer each */
          for (int j = i; j < t->app_argc; j++) {
            dep_infer(ctx, t->app_args[j]);
          }
          /* Return unknown — HM will resolve the tuple type from context */
          int meta_id = dep_meta_fresh(ctx, val_universe_n(0), "?tuple");
          return val_meta(meta_id, val_spine_empty());
        }
        dep_error_set_id(
            ctx, MON_DIAG_DEPENDENT_FUNCTION_OVERAPPLICATION, t->line, t->col,
            "\n"
            "    • Applied too many arguments to function\n"
            "    • Expected a function type (Pi) for argument %d, but got:\n"
            "        %s\n"
            "    • In the expression: %s\n"
            "    - Hint: Check the arity of the function you are calling.",
            i + 1,
            fn_ty ? term_to_string(dep_quote(fn_ty, ctx->depth, ctx->mctx))
                  : "unknown",
            term_to_string(t));
        return NULL;
      }
      /* Retain the closest application frame. If checking this premise
       * fails, it is the mathematical parent needed for the bounded
       * derivation slice; later premises are definitionally skipped. */
      ctx->trace_application = t;
      ctx->trace_argument_index = i;
      if (!dep_check(ctx, t->app_args[i], fn_ty->domain))
        return NULL;
      Value *arg_val = dep_eval(t->app_args[i], ctx->env, ctx->mctx);
      fn_ty = dep_closure_apply(fn_ty->closure, arg_val);
    }
    return fn_ty;
  }

  // ── Projections ───────────────────────────────────────────────
  case TERM_FST: {
    Value *pair_ty = dep_infer(ctx, t->pair_fst);
    if (!pair_ty)
      return NULL;
    pair_ty = dep_force(pair_ty, ctx->mctx);
    if (pair_ty->kind != VAL_SIGMA) {
      dep_error_set_id(
          ctx, MON_DIAG_FST_REQUIRES_DEPENDENT_PAIR, t->line, t->col,
          "fst: expected Σ-type, got %s",
          term_to_string(dep_quote(pair_ty, ctx->depth, ctx->mctx)));
      return NULL;
    }
    return pair_ty->domain;
  }

  case TERM_SND: {
    Value *pair_ty = dep_infer(ctx, t->pair_fst);
    if (!pair_ty)
      return NULL;
    pair_ty = dep_force(pair_ty, ctx->mctx);
    if (pair_ty->kind != VAL_SIGMA) {
      dep_error_set_id(
          ctx, MON_DIAG_SND_REQUIRES_DEPENDENT_PAIR, t->line, t->col,
          "snd: expected Σ-type, got %s",
          term_to_string(dep_quote(pair_ty, ctx->depth, ctx->mctx)));
      return NULL;
    }
    // snd p : B[fst p / x]
    Value *fst_val =
        dep_eval(term_fst(term_clone(t->pair_fst)), ctx->env, ctx->mctx);
    return dep_closure_apply(pair_ty->closure, fst_val);
  }

  // ── Nat successor ─────────────────────────────────────────────
  case TERM_SUCC_T: {
    if (!dep_check(ctx, t->succ_pred, val_nat()))
      return NULL;
    return val_nat();
  }

  // ── Nat eliminator ────────────────────────────────────────────
  case TERM_NAT_ELIM: {
    /*  Nat-elim : Π(P : Nat → Type u). P zero → (Π(n:Nat). P n → P (succ n))
     *             → Π(n : Nat). P n
     *
     *  We synthesise by checking each piece against its expected type.
     */
    Value *nat_to_type =
        val_pi("n", val_nat(),
               (Closure){.env = eval_env_empty(), .body = term_type_n(0)},
               IMPLICIT_EXPLICIT);
    if (!dep_check(ctx, t->nelim_motive, nat_to_type))
      return NULL;

    Value *P = dep_eval(t->nelim_motive, ctx->env, ctx->mctx);
    Value *Pz = dep_closure_apply(P->closure, val_zero());
    if (!dep_check(ctx, t->nelim_zero, Pz))
      return NULL;

    // ps : Π(n:Nat). P n → P (succ n)
    Term *ps_type_term = term_pi(
        "n", term_nat(),
        term_pi("ih", term_app1(term_clone(t->nelim_motive), term_bvar(0)),
                term_app1(term_clone(t->nelim_motive), term_succ(term_bvar(1))),
                IMPLICIT_EXPLICIT),
        IMPLICIT_EXPLICIT);
    Value *ps_type = dep_eval(ps_type_term, ctx->env, ctx->mctx);
    /* DO NOT FREE ps_type_term: ps_type captures its body in a closure! */
    if (!dep_check(ctx, t->nelim_succ, ps_type))
      return NULL;

    if (!dep_check(ctx, t->nelim_arg, val_nat()))
      return NULL;
    Value *n_val = dep_eval(t->nelim_arg, ctx->env, ctx->mctx);
    return dep_closure_apply(P->closure, n_val);
  }

  case TERM_IF: {
    if (!dep_check(ctx, t->if_cond, val_embed(type_bool())))
      return NULL;
    Type *narrowed_type = NULL;
    DepCtxEntry *narrowed_entry =
        dep_type_predicate_local(ctx, t->if_cond, false, &narrowed_type);
    Value *original_type = narrowed_entry ? narrowed_entry->type : NULL;
    Value *narrowed_value = narrowed_entry ? val_embed(narrowed_type) : NULL;
    if (narrowed_entry && narrowed_value)
      narrowed_entry->type = narrowed_value;
    Value *then_ty = dep_infer(ctx, t->if_then);
    if (narrowed_entry)
      narrowed_entry->type = original_type;
    if (narrowed_value)
      val_free(narrowed_value);
    if (!then_ty)
      return NULL;
    Type *else_narrowed_type = NULL;
    DepCtxEntry *else_narrowed_entry =
        dep_type_predicate_local(ctx, t->if_cond, true, &else_narrowed_type);
    Value *else_original_type =
        else_narrowed_entry ? else_narrowed_entry->type : NULL;
    Value *else_narrowed_value =
        else_narrowed_entry ? val_embed(else_narrowed_type) : NULL;
    if (else_narrowed_entry && else_narrowed_value)
      else_narrowed_entry->type = else_narrowed_value;
    bool else_ok = dep_check(ctx, t->if_else, then_ty);
    if (else_narrowed_entry)
      else_narrowed_entry->type = else_original_type;
    if (else_narrowed_value)
      val_free(else_narrowed_value);
    if (!else_ok)
      return NULL;
    return then_ty;
  }

  // ── Equality type ─────────────────────────────────────────────
  case TERM_EQ: {
    Value *declared_ty = dep_eval(t->eq_type, ctx->env, ctx->mctx);
    if (!dep_check(ctx, t->eq_lhs, declared_ty))
      return NULL;
    if (!dep_check(ctx, t->eq_rhs, declared_ty))
      return NULL;
    // a ≡ b : A  lives in Type u where A : Type u
    return dep_infer(ctx, t->eq_type);
  }

  // ── Equality elimination / transport ─────────────────────────
  case TERM_SUBST: {
    Value *proof_ty = dep_infer(ctx, t->subst_proof);
    proof_ty = dep_force(proof_ty, ctx->mctx);
    if (!proof_ty || proof_ty->kind != VAL_EQ) {
      dep_error_set_id(ctx, MON_DIAG_SUBST_REQUIRES_EQUALITY_PROOF, t->line,
                       t->col, "subst: first argument must prove an equality");
      return NULL;
    }
    Value *motive_ty =
        val_pi("x", proof_ty->eq_type_val,
               (Closure){.env = eval_env_empty(), .body = term_type_n(0)},
               IMPLICIT_EXPLICIT);
    if (!dep_check(ctx, t->subst_motive, motive_ty))
      return NULL;
    Value *motive = dep_eval(t->subst_motive, ctx->env, ctx->mctx);
    motive = dep_force(motive, ctx->mctx);
    if (!motive || motive->kind != VAL_LAM) {
      dep_error_set_id(ctx, MON_DIAG_SUBST_MOTIVE_NOT_FUNCTION, t->line, t->col,
                       "subst: motive must elaborate to a dependent function");
      return NULL;
    }
    Value *source_ty = dep_closure_apply(motive->closure, proof_ty->eq_lhs);
    if (!dep_check(ctx, t->subst_base, source_ty))
      return NULL;
    return dep_closure_apply(motive->closure, proof_ty->eq_rhs);
  }

  // ── Meta ──────────────────────────────────────────────────────
  case TERM_HOLE: {
    /* Hole in infer position: mint a fresh meta of unknown type.
     * This mirrors dep_check's TERM_HOLE handling and is required
     * for array literals (which return term_hole() to defer to HM)
     * and any other unannotated wildcard in synthesis position.    */
    int id = dep_meta_fresh(ctx, val_universe_n(0), "_hole_infer");
    return val_meta(id, val_spine_empty());
  }

  case TERM_META: {
    MetaEntry *e = meta_lookup(ctx->mctx, t->meta_id);
    if (!e) {
      dep_error_set_id(ctx, MON_DIAG_UNKNOWN_METAVARIABLE, t->line, t->col,
                       "unknown metavariable ?%d", t->meta_id);
      return NULL;
    }
    return e->type;
  }

  // ── Let ───────────────────────────────────────────────────────
  case TERM_LET: {
    Value *ty_val = dep_eval(t->let_type, ctx->env, ctx->mctx);
    if (!dep_check(ctx, t->let_val, ty_val))
      return NULL;
    Value *val_val = dep_eval(t->let_val, ctx->env, ctx->mctx);
    dep_ctx_push_def(ctx, t->binder_name, ty_val, val_val);
    Value *body_ty = dep_infer(ctx, t->binder_body);
    dep_ctx_pop(ctx);
    return body_ty;
  }

  default:
    dep_error_set_id(ctx, MON_DIAG_CANNOT_INFER_DEPENDENT_TERM, t->line, t->col,
                     "cannot infer type of %s", term_to_string(t));
    return NULL;
  }
}

//  dep_check — Γ ⊢ t ⇐ A
//
//  Check term t against known type ty.  Returns true on success.
//  This is the "push" direction of bidirectional checking: the type
//  flows *in* from the context.
//
static bool dep_check_internal(DepCtx *ctx, Term *t, Value *expected_type);

bool dep_check(DepCtx *ctx, Term *t, Value *expected_type) {
  if (!t || !expected_type)
    return false;
  if (ctx->had_error)
    return false;

  if (g_trace_enabled) {
    Term *q_exp = dep_quote(expected_type, ctx->depth, ctx->mctx);
    shared_trace_indent();
    fprintf(stderr, "├─ \033[33mCheck\033[0m %s ⇐ %s\n", term_to_string(t),
            term_to_string(q_exp));
    term_free(q_exp);
    g_trace_depth++;
  }

  bool res = dep_check_internal(ctx, t, expected_type);

  if (res && t && t->source_ast) {
    Type *hm_ty =
        dep_ground_of_value_env(expected_type, ctx->mctx, ctx->globals);
    if (hm_ty) {
      if (t->source_ast->inferred_type)
        type_free(t->source_ast->inferred_type);
      t->source_ast->inferred_type = hm_ty;
    }
  }

  if (g_trace_enabled) {
    g_trace_depth--;
    shared_trace_indent();
    if (res) {
      fprintf(stderr, "└─ \033[32mOK\033[0m\n");
    } else {
      fprintf(stderr, "└─ \033[31mFAIL\033[0m\n");
    }
  }
  return res;
}

/* Outside a judgment, `:` is also reader sugar for an anonymous annotation
 * lambda. Inside Gamma, recognize that existing AST encoding as the
 * declaration separator so whitespace does not alter the telescope. */
static AST *dep_surface_colon_lambda_type(AST *ast) {
  if (!ast || ast->type != AST_LAMBDA || ast->lambda.param_count != 1 ||
      !ast->lambda.params || !ast->lambda.params[0].name ||
      strcmp(ast->lambda.params[0].name, ":") != 0)
    return NULL;
  return ast->lambda.body;
}

static bool dep_surface_gamma_push_scoped(DepCtx *ctx, AST *gamma,
                                          DepTypeVarMap **type_vars) {
  if (!ctx || !gamma || gamma->type != AST_SET)
    return false;
  for (size_t i = 0; i < gamma->set.element_count;) {
    AST *name = gamma->set.elements[i++];
    if (name && name->type == AST_JUDGMENT && name->judgment.context &&
        name->judgment.context->type == AST_SET &&
        name->judgment.context->set.element_count == 0 &&
        !name->judgment.equal_to && name->judgment.expression &&
        name->judgment.expression->type == AST_SYMBOL) {
      AST *annotation = name->judgment.claimed_type;
      const char *plain_name = name->judgment.expression->symbol;
      if (dep_ctx_lookup_local(ctx, plain_name)) {
        dep_error_set_id(
            ctx, MON_DIAG_DUPLICATE_DEPENDENT_BINDER, name->line, name->column,
            "duplicate binder '%s' in explicit context", plain_name);
        return false;
      }
      Term *type_term = dep_term_of_type_ast_scoped(ctx, annotation, type_vars);
      if (!type_term || !dep_infer_sort(ctx, type_term)) {
        term_free(type_term);
        return false;
      }
      dep_ctx_push(ctx, plain_name, dep_eval(type_term, ctx->env, ctx->mctx));
      if (type_vars &&
          !dep_type_var_map_bind_context(
              type_vars, plain_name, dep_ast_is_level_type(annotation),
              dep_ast_is_level_type(annotation) ? dep_fresh_level_var(ctx->mctx)
                                                : 0)) {
        dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, name->line,
                         name->column,
                         "out of memory tracking dependent context binder");
        return false;
      }
      continue;
    }
    if (!name || name->type != AST_SYMBOL || !name->symbol)
      return false;
    size_t name_length = strlen(name->symbol);
    if (!name_length)
      return false;
    const char *inline_colon = strchr(name->symbol, ':');
    bool inline_annotation = inline_colon && inline_colon[1] != '\0';
    AST compact_annotation = {0};
    AST *annotation = NULL;
    size_t plain_length = name_length;
    if (inline_annotation) {
      plain_length = (size_t)(inline_colon - name->symbol);
      compact_annotation.type = AST_SYMBOL;
      compact_annotation.symbol = (char *)inline_colon + 1;
      compact_annotation.line = name->line;
      compact_annotation.column = name->column + (int)plain_length + 1;
      compact_annotation.end_column = name->end_column;
      annotation = &compact_annotation;
    } else {
      if (i >= gamma->set.element_count)
        return false;
      annotation = gamma->set.elements[i++];
      bool separated_colon = name->symbol[name_length - 1] == ':';
      bool compact_colon =
          !separated_colon && annotation && annotation->type == AST_KEYWORD;
      bool standalone_colon =
          !separated_colon && annotation && annotation->type == AST_SYMBOL &&
          annotation->symbol && strcmp(annotation->symbol, ":") == 0;
      AST *colon_lambda_type = dep_surface_colon_lambda_type(annotation);
      bool colon_lambda_encoded = !separated_colon && colon_lambda_type;
      if (!separated_colon && colon_lambda_type) {
        standalone_colon = true;
        annotation = colon_lambda_type;
      }
      if (standalone_colon && !colon_lambda_encoded) {
        if (i >= gamma->set.element_count)
          return false;
        annotation = gamma->set.elements[i++];
      }
      if (!separated_colon && !compact_colon && !standalone_colon)
        return false;
      plain_length = separated_colon ? name_length - 1 : name_length;
      if (compact_colon) {
        compact_annotation.type = AST_SYMBOL;
        compact_annotation.symbol = annotation->keyword;
        compact_annotation.line = annotation->line;
        compact_annotation.column = annotation->column;
        compact_annotation.end_column = annotation->end_column;
        annotation = &compact_annotation;
      }
    }
    char *plain_name = strndup(name->symbol, plain_length);
    if (dep_ctx_lookup_local(ctx, plain_name)) {
      dep_error_set_id(ctx, MON_DIAG_DUPLICATE_DEPENDENT_BINDER, name->line,
                       name->column,
                       "duplicate binder '%s' in explicit context; a context "
                       "extension requires the binder to be fresh",
                       plain_name);
      free(plain_name);
      return false;
    }
    Term *type_term = dep_term_of_type_ast_scoped(ctx, annotation, type_vars);
    if (!type_term || !dep_infer_sort(ctx, type_term)) {
      free(plain_name);
      term_free(type_term);
      return false;
    }
    Value *type_value = dep_eval(type_term, ctx->env, ctx->mctx);
    dep_ctx_push(ctx, plain_name, type_value);
    if (type_vars &&
        !dep_type_var_map_bind_context(
            type_vars, plain_name, dep_ast_is_level_type(annotation),
            dep_ast_is_level_type(annotation) ? dep_fresh_level_var(ctx->mctx)
                                              : 0)) {
      dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, name->line,
                       name->column,
                       "out of memory tracking dependent context binder");
      free(plain_name);
      return false;
    }
    free(plain_name);
    /* Values may close over the type term, matching the ownership rule
     * used by dependent Π/Σ binders; the child context owns the lifetime. */
  }
  return true;
}

static bool dep_surface_gamma_push(DepCtx *ctx, AST *gamma) {
  DepTypeVarMap *type_vars = NULL;
  bool valid = dep_surface_gamma_push_scoped(ctx, gamma, &type_vars);
  dep_type_var_map_free(type_vars);
  return valid;
}

static bool dep_surface_gamma_binds(AST *gamma, const char *name) {
  if (!gamma || gamma->type != AST_SET || !name)
    return false;
  for (size_t i = 0; i < gamma->set.element_count; i++) {
    AST *entry = gamma->set.elements[i];
    if (entry && entry->type == AST_JUDGMENT && entry->judgment.expression &&
        entry->judgment.expression->type == AST_SYMBOL &&
        strcmp(entry->judgment.expression->symbol, name) == 0)
      return true;
    if (!entry || entry->type != AST_SYMBOL || !entry->symbol)
      continue;
    size_t length = strlen(entry->symbol);
    const char *colon = strchr(entry->symbol, ':');
    if (colon && colon[1] != '\0' &&
        strlen(name) == (size_t)(colon - entry->symbol) &&
        strncmp(entry->symbol, name, (size_t)(colon - entry->symbol)) == 0)
      return true;
    if (length && entry->symbol[length - 1] == ':' &&
        strlen(name) == length - 1 &&
        strncmp(entry->symbol, name, length - 1) == 0)
      return true;
    if (length && i + 1 < gamma->set.element_count &&
        gamma->set.elements[i + 1] &&
        gamma->set.elements[i + 1]->type == AST_KEYWORD &&
        strlen(name) == length && strncmp(entry->symbol, name, length) == 0)
      return true;
    if (length && i + 2 < gamma->set.element_count &&
        gamma->set.elements[i + 1] &&
        gamma->set.elements[i + 1]->type == AST_SYMBOL &&
        gamma->set.elements[i + 1]->symbol &&
        strcmp(gamma->set.elements[i + 1]->symbol, ":") == 0 &&
        strlen(name) == length && strncmp(entry->symbol, name, length) == 0)
      return true;
    if (length && i + 1 < gamma->set.element_count &&
        dep_surface_colon_lambda_type(gamma->set.elements[i + 1]) &&
        strlen(name) == length && strncmp(entry->symbol, name, length) == 0)
      return true;
  }
  return false;
}

typedef struct DepSurfaceLambdaScope {
  AST *lambda;
  const struct DepSurfaceLambdaScope *parent;
} DepSurfaceLambdaScope;

static bool dep_surface_term_scoped(DepCtx *ctx, AST *term, AST *gamma,
                                    const DepSurfaceLambdaScope *lambda_scopes,
                                    bool call_head) {
  if (!term)
    return true;
  if (term->type == AST_SYMBOL) {
    if (strcmp(term->symbol, "LevelUniv") == 0 ||
        strcmp(term->symbol, "Sort") == 0)
      return true;
    if (dep_surface_gamma_binds(gamma, term->symbol) ||
        dep_env_lookup(ctx->globals, term->symbol))
      return true;
    for (const DepSurfaceLambdaScope *scope = lambda_scopes; scope;
         scope = scope->parent) {
      if (!scope->lambda || scope->lambda->type != AST_LAMBDA)
        continue;
      for (int i = 0; i < scope->lambda->lambda.param_count; i++)
        if (strcmp(scope->lambda->lambda.params[i].name, term->symbol) == 0)
          return true;
    }
    /* Constructors and literal sentinels are resolved by elaboration. */
    if ((term->symbol[0] >= 'A' && term->symbol[0] <= 'Z') ||
        strcmp(term->symbol, "nil") == 0 ||
        strcmp(term->symbol, "undefined") == 0)
      return true;
    (void)call_head;
    return false;
  }
  if (term->type == AST_LAMBDA) {
    DepSurfaceLambdaScope nested_scope = {term, lambda_scopes};
    for (int i = 0; i < term->lambda.body_count; i++)
      if (!dep_surface_term_scoped(ctx, term->lambda.body_exprs[i], gamma,
                                   &nested_scope, false))
        return false;
    return true;
  }
  if (term->type == AST_LIST) {
    for (size_t i = 0; i < term->list.count; i++)
      if (!dep_surface_term_scoped(ctx, term->list.items[i], gamma,
                                   lambda_scopes, i == 0))
        return false;
  } else if (term->type == AST_ARRAY) {
    for (size_t i = 0; i < term->array.element_count; i++)
      if (!dep_surface_term_scoped(ctx, term->array.elements[i], gamma,
                                   lambda_scopes, false))
        return false;
  }
  return true;
}

struct DepDerivation {
  uint64_t kernel_seal;
  char *conclusion;
  Term *term;
  Term *type;
  Term *equality_rhs;
};

enum { DEP_DERIVATION_SEAL = UINT64_C(0x4d4f4e4144505246) };

DepDerivation *dep_take_surface_derivation(DepCtx *ctx) {
  if (!ctx)
    return NULL;
  DepDerivation *result = ctx->last_derivation;
  ctx->last_derivation = NULL;
  return result;
}

const char *dep_derivation_conclusion(const DepDerivation *derivation) {
  return derivation && derivation->kernel_seal == DEP_DERIVATION_SEAL
             ? derivation->conclusion
             : NULL;
}

void dep_derivation_free(DepDerivation *derivation) {
  if (!derivation)
    return;
  derivation->kernel_seal = 0;
  free(derivation->conclusion);
  term_free(derivation->term);
  term_free(derivation->type);
  term_free(derivation->equality_rhs);
  free(derivation);
}

static void dep_surface_context_string(AST *gamma, const char *focus_local,
                                       char *out, size_t size) {
  size_t used = 0;
  if (!out || size == 0)
    return;
  out[0] = '\0';
#define GAMMA_ADD(...)                                                         \
  do {                                                                         \
    if (used < size) {                                                         \
      int _written = snprintf(out + used, size - used, __VA_ARGS__);           \
      if (_written > 0)                                                        \
        used +=                                                                \
            (size_t)_written < size - used ? (size_t)_written : size - used;   \
    }                                                                          \
  } while (0)
  GAMMA_ADD("{");
  if (gamma && gamma->type == AST_SET) {
    for (size_t i = 0, binding = 0; i < gamma->set.element_count; binding++) {
      AST *name = gamma->set.elements[i++];
      if (name && name->type == AST_JUDGMENT && name->judgment.expression &&
          name->judgment.expression->type == AST_SYMBOL) {
        if (binding)
          GAMMA_ADD(", ");
        GAMMA_ADD("%s : ", name->judgment.expression->symbol);
        AST *annotation = name->judgment.claimed_type;
        if (annotation && annotation->type == AST_SYMBOL)
          GAMMA_ADD("%s", annotation->symbol);
        else
          GAMMA_ADD("?");
        continue;
      }
      AST *type = i < gamma->set.element_count ? gamma->set.elements[i] : NULL;
      const char *inline_colon =
          name && name->type == AST_SYMBOL && name->symbol
              ? strchr(name->symbol, ':')
              : NULL;
      bool inline_annotation = inline_colon && inline_colon[1] != '\0';
      if (!inline_annotation && type) {
        i++;
        AST *colon_lambda_type = dep_surface_colon_lambda_type(type);
        if (colon_lambda_type) {
          type = colon_lambda_type;
        } else if (type->type == AST_SYMBOL && type->symbol &&
                   strcmp(type->symbol, ":") == 0 &&
                   i < gamma->set.element_count)
          type = gamma->set.elements[i++];
      }
      if (binding)
        GAMMA_ADD(", ");
      if (name && name->type == AST_SYMBOL && name->symbol) {
        const char *colon = inline_colon;
        size_t name_length =
            colon ? (size_t)(colon - name->symbol) : strlen(name->symbol);
        if (focus_local && strlen(focus_local) == name_length &&
            strncmp(name->symbol, focus_local, name_length) == 0)
          GAMMA_ADD("%s : ", focus_local);
        else
          GAMMA_ADD("%.*s : ", (int)name_length, name->symbol);
      } else
        GAMMA_ADD("? : ");
      if (inline_annotation)
        GAMMA_ADD("%s", inline_colon + 1);
      else if (type && type->type == AST_SYMBOL && type->symbol)
        GAMMA_ADD("%s", type->symbol);
      else if (type && type->type == AST_KEYWORD && type->keyword)
        GAMMA_ADD("%s", type->keyword);
      else
        GAMMA_ADD("?");
    }
  }
  GAMMA_ADD("}");
#undef GAMMA_ADD
}

/* Render the bounded primary-cause slice specified by the contextual
 * judgments design.  This consumes structured provenance captured during
 * checking; it never participates in deciding whether the judgment holds. */
static void dep_render_surface_failure(DepCtx *ctx, AST *gamma,
                                       AST *claimed_ast) {
  if (!ctx || !ctx->failure_term || !ctx->failure_expected ||
      !ctx->failure_actual)
    return;
  char gamma_text[256];
  dep_surface_context_string(gamma, ctx->failure_local_name, gamma_text,
                             sizeof(gamma_text));
  const char *expected =
      term_to_string(dep_quote(ctx->failure_expected, ctx->depth, ctx->mctx));
  const char *actual =
      term_to_string(dep_quote(ctx->failure_actual, ctx->depth, ctx->mctx));
  const char *focus = term_to_string(ctx->failure_term);
  const char *whole = ctx->failure_application
                          ? term_to_string(ctx->failure_application)
                          : focus;
  char surface_whole[512];
  if (ctx->failure_application && ctx->failure_application->kind == TERM_APP &&
      ctx->failure_application->app_argc == 2 &&
      ctx->failure_application->app_fn->kind == TERM_FVAR) {
    snprintf(surface_whole, sizeof(surface_whole), "%s %s %s",
             term_to_string(ctx->failure_application->app_args[0]),
             ctx->failure_application->app_fn->fvar_name,
             term_to_string(ctx->failure_application->app_args[1]));
  } else {
    snprintf(surface_whole, sizeof(surface_whole), "%s", whole);
  }
  const char *claimed = claimed_ast && claimed_ast->type == AST_SYMBOL
                            ? claimed_ast->symbol
                            : expected;
  const char *fn = "?";
  if (ctx->failure_application && ctx->failure_application->kind == TERM_APP &&
      ctx->failure_application->app_fn &&
      ctx->failure_application->app_fn->kind == TERM_FVAR)
    fn = ctx->failure_application->app_fn->fvar_name;
  const char *fn_type = strcmp(fn, "+") == 0 || strcmp(fn, "-") == 0 ||
                                strcmp(fn, "*") == 0 || strcmp(fn, "/") == 0
                            ? "Int → Int → Int"
                            : "?";
  int skipped =
      ctx->failure_application && ctx->failure_argument_index + 1 <
                                      ctx->failure_application->app_argc
          ? ctx->failure_argument_index + 3
          : 0;
  char hint[384];
  if (ctx->failure_local_name) {
    snprintf(
        hint, sizeof(hint),
        "Γ explicitly fixes %s : %s; explicit assumptions are not inferred.",
        ctx->failure_local_name, ctx->failure_local_type ? actual : "?");
  } else if (strncmp(actual, "Π(", 2) == 0 &&
             strncmp(expected, "Coll ::", 7) == 0) {
    snprintf(hint, sizeof(hint),
             "A lambda has a function type such as A -> B; [A] denotes a "
             "collection type.");
  } else {
    snprintf(hint, sizeof(hint),
             "The expression must inhabit the claimed type before a proof can "
             "be constructed.");
  }

  snprintf(ctx->error_msg, sizeof(ctx->error_msg),
           "%s:%d:%d: Dependent Type Error\n"
           "  Couldn't match:\n"
           "    expected: %s\n"
           "    actual:   %s\n\n"
           "  while checking:\n"
           "    %s ⊢ %s ⇐ %s\n\n"
           "  derivation:\n"
           "    check %s ⇐ %s\n"
           "    ├─ infer (%s) ⇒ %s\n"
           "    ├─ check %s ⇐ %s\n"
           "    │  ├─ lookup %s in Γ ⇒ %s\n"
           "    │  └─ mismatch: %s ≠ %s\n"
           "%s"
           "\n  Hint: %s",
           ctx->filename, ctx->failure_term->line, ctx->failure_term->col,
           expected, actual, gamma_text, surface_whole, claimed, whole, claimed,
           fn, fn_type, focus, expected,
           ctx->failure_local_name ? ctx->failure_local_name : focus,
           ctx->failure_local_type ? actual : "?", actual, expected,
           skipped ? "    └─ argument 3 skipped after failure\n" : "", hint);
}

bool dep_check_surface_judgment(DepCtx *base, AST *judgment, char *error,
                                size_t error_size) {
  if (!base || !judgment || judgment->type != AST_JUDGMENT)
    return false;
  /* A failed check must never leave a previously issued proof available to
   * its caller. Each derivation belongs to exactly one successful request. */
  dep_derivation_free(base->last_derivation);
  base->last_derivation = NULL;
  DepCtx *ctx = dep_ctx_child(base);
  ctx->reject_unbound = true;
  AST *gamma = judgment->judgment.context;
  AST *left_ast = judgment->judgment.expression;
  AST *right_ast = judgment->judgment.equal_to;
  AST *claimed_ast = judgment->judgment.claimed_type;
  bool ok = dep_surface_gamma_push(ctx, gamma);
  if (!ok && !ctx->had_error)
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_ASSUMPTION, gamma->line,
                     gamma->column,
                     "invalid assumption in explicit dependent context");
  if (ok && (!dep_surface_term_scoped(ctx, left_ast, gamma, NULL, false) ||
             (right_ast &&
              !dep_surface_term_scoped(ctx, right_ast, gamma, NULL, false)))) {
    if (getenv("MONAD_DEP_DEBUG")) {
      fprintf(stderr, "[dep-scope-debug] left=");
      ast_print(left_ast);
      fprintf(stderr, " right=");
      ast_print(right_ast);
      fprintf(stderr, " gamma=");
      ast_print(gamma);
      fputc('\n', stderr);
    }
    ok = false;
    dep_error_set_id(ctx, MON_DIAG_INCOMPLETE_DEPENDENT_CONTEXT, judgment->line,
                     judgment->column,
                     "explicit context does not bind every free variable");
  }

  bool universe_judgment = claimed_ast->type == AST_SYMBOL &&
                           strcmp(claimed_ast->symbol, "Type") == 0;
  Term *claimed = NULL;
  Term *left = NULL;
  Term *right = NULL;
  Value *expected = NULL;
  if (ok && universe_judgment) {
    left = dep_term_of_type_ast(ctx, left_ast);
    ok = left && dep_infer_sort(ctx, left);
    if (ok && right_ast) {
      right = dep_term_of_type_ast(ctx, right_ast);
      ok = right && dep_infer_sort(ctx, right);
    }
  } else if (ok) {
    claimed = dep_term_of_type_ast(ctx, claimed_ast);
    if (!claimed || !dep_infer_sort(ctx, claimed))
      ok = false;
    if (ok)
      expected = dep_eval(claimed, ctx->env, ctx->mctx);
    if (ok) {
      left = dep_term_of_ast(ctx, left_ast);
      ok = left && dep_check(ctx, left, expected);
    }
    if (ok && right_ast) {
      right = dep_term_of_ast(ctx, right_ast);
      ok = right && dep_check(ctx, right, expected);
    }
  }
  if (ok && right_ast) {
    ConvCtx conversion = conv_ctx_make(ctx, ctx->depth);
    Value *left_value = dep_eval(left, ctx->env, ctx->mctx);
    Value *right_value = dep_eval(right, ctx->env, ctx->mctx);
    ok = dep_conv(&conversion, left_value, right_value,
                  universe_judgment ? NULL : expected);
    if (!ok && !ctx->had_error)
      dep_error_set_id(ctx, MON_DIAG_UNEQUAL_DEPENDENT_JUDGMENT, judgment->line,
                       judgment->column,
                       "terms are not definitionally equal: %s",
                       conversion.error_msg);
  }
  if (!ok && ctx->failure_term)
    dep_render_surface_failure(ctx, gamma, claimed_ast);
  if (ok) {
    char gamma_text[256];
    dep_surface_context_string(gamma, NULL, gamma_text, sizeof(gamma_text));
    const char *left_text = term_to_string(left);
    const char *type_text =
        universe_judgment ? "Type" : term_to_string(claimed);
    const char *right_text = right ? term_to_string(right) : NULL;
    DepDerivation *derivation = calloc(1, sizeof(*derivation));
    derivation->kernel_seal = DEP_DERIVATION_SEAL;
    if (right_text)
      asprintf(&derivation->conclusion, "%s ⊢ %s ≡ %s : %s", gamma_text,
               left_text, right_text, type_text);
    else
      asprintf(&derivation->conclusion, "%s ⊢ %s : %s", gamma_text, left_text,
               type_text);
    derivation->term = term_clone(left);
    derivation->type = claimed ? term_clone(claimed) : term_type_n(0);
    derivation->equality_rhs = right ? term_clone(right) : NULL;
    dep_derivation_free(base->last_derivation);
    base->last_derivation = derivation;
  }
  if (!ok && ctx->had_error && !base->had_error) {
    base->had_error = true;
    base->error_id = ctx->error_id;
    base->error_line = ctx->error_line;
    base->error_column = ctx->error_column;
    snprintf(base->error_msg, sizeof(base->error_msg), "%s", ctx->error_msg);
  }
  if (!ok && error && error_size)
    snprintf(error, error_size, "%s",
             ctx->error_msg[0] ? ctx->error_msg
                               : "explicit judgment is not derivable");
  term_free(claimed);
  term_free(left);
  term_free(right);
  dep_ctx_free(ctx);
  return ok;
}

static Term *dep_term_of_embedded_arrow(Type *type) {
  if (!type)
    return term_hole();
  if (type->kind != TYPE_ARROW)
    return term_embed(type_clone(type));
  return term_pi("_", dep_term_of_embedded_arrow(type->arrow_param),
                 dep_term_of_embedded_arrow(type->arrow_ret),
                 IMPLICIT_EXPLICIT);
}

static bool dep_type_accepts_numeric_literal(const Type *type) {
  if (!type)
    return false;
  if (type->kind == TYPE_OPTIONAL)
    return dep_type_accepts_numeric_literal(type->element_type);
  if (type->kind == TYPE_UNION) {
    for (int i = 0; i < type->list_count; i++)
      if (dep_type_accepts_numeric_literal(type->list_types[i]))
        return true;
    return false;
  }
  if (type->kind == TYPE_INTERSECTION) {
    if (type->list_count == 0)
      return false;
    for (int i = 0; i < type->list_count; i++)
      if (!dep_type_accepts_numeric_literal(type->list_types[i]))
        return false;
    return true;
  }
  switch (type->kind) {
  case TYPE_INT:
  case TYPE_INT_ARBITRARY:
  case TYPE_FLOAT:
  case TYPE_F80:
  case TYPE_F32:
  case TYPE_CHAR:
  case TYPE_BYTE:
  case TYPE_HEX:
  case TYPE_BIN:
  case TYPE_OCT:
  case TYPE_I8:
  case TYPE_U8:
  case TYPE_I16:
  case TYPE_U16:
  case TYPE_I32:
  case TYPE_U32:
  case TYPE_I64:
  case TYPE_U64:
  case TYPE_I128:
  case TYPE_U128:
    return true;
  default:
    return false;
  }
}

static bool dep_check_explicit_indexed_match(DepCtx *ctx, Term *term,
                                             Value *expected_type,
                                             bool *handled);

static bool dep_check_application_result(DepCtx *ctx, Term *term,
                                         Value *expected_type, bool *handled) {
  *handled = false;
  if (!term || term->kind != TERM_APP || term->app_argc == 0)
    return false;
  if (term->app_argc == 1) {
    bool match_handled = false;
    bool match_checked = dep_check_explicit_indexed_match(
        ctx, term, expected_type, &match_handled);
    if (match_handled) {
      *handled = true;
      return match_checked;
    }
  }
  Term *lambda_body = term->app_fn;
  bool direct_lambda_application = lambda_body != NULL;
  for (int i = 0; direct_lambda_application && i < term->app_argc; i++) {
    if (lambda_body->kind != TERM_LAM) {
      direct_lambda_application = false;
      break;
    }
    lambda_body = lambda_body->binder_body;
  }
  if (direct_lambda_application) {
    Term *lambda = term->app_fn;
    int pushed = 0;
    for (int i = 0; i < term->app_argc; i++) {
      Value *domain =
          lambda->binder_dom && lambda->binder_dom->kind != TERM_HOLE
              ? dep_eval(lambda->binder_dom, ctx->env, ctx->mctx)
              : dep_infer(ctx, term->app_args[i]);
      if (!domain || !dep_check(ctx, term->app_args[i], domain)) {
        while (pushed-- > 0)
          dep_ctx_pop(ctx);
        *handled = true;
        return false;
      }
      Value *argument = dep_eval(term->app_args[i], ctx->env, ctx->mctx);
      dep_ctx_push_def(ctx,
                       lambda->binder_name ? lambda->binder_name
                                           : "__dependent_lambda_arg",
                       domain, argument);
      pushed++;
      lambda = lambda->binder_body;
    }
    bool checked = dep_check(ctx, lambda, expected_type);
    while (pushed-- > 0)
      dep_ctx_pop(ctx);
    *handled = true;
    return checked;
  }
  if (expected_type->kind == VAL_EMBED && expected_type->embed_type &&
      (expected_type->embed_type->kind == TYPE_INT ||
       expected_type->embed_type->kind == TYPE_CHAR))
    return false;
  if (term->app_argc == 2 && term->app_fn && term->app_fn->kind == TERM_FVAR &&
      term->app_fn->fvar_name &&
      (strcmp(term->app_fn->fvar_name, "+") == 0 ||
       strcmp(term->app_fn->fvar_name, "*") == 0) &&
      dep_value_is_nat_type(ctx, expected_type, ctx->mctx) &&
      dep_value_is_nat_type(ctx, dep_local_term_type(ctx, term->app_args[0]),
                            ctx->mctx) &&
      dep_value_is_nat_type(ctx, dep_local_term_type(ctx, term->app_args[1]),
                            ctx->mctx)) {
    *handled = true;
    return true;
  }

  Value *fn_type = dep_infer(ctx, term->app_fn);
  if (!fn_type)
    return false;
  fn_type = dep_force(fn_type, ctx->mctx);
  if (!fn_type || fn_type->kind == VAL_META)
    return false;
  bool debug_substitution_application =
      getenv("MONAD_DEP_DEBUG") && term->app_fn &&
      term->app_fn->kind == TERM_FVAR && term->app_fn->fvar_name &&
      (strcmp(term->app_fn->fvar_name, "shift-substitution") == 0 ||
       strstr(term->app_fn->fvar_name, "CMConsSubstitution") != NULL);
  if (debug_substitution_application) {
    Term *type = dep_quote(fn_type, ctx->depth, ctx->mctx);
    fprintf(stderr, "[dep-application-type] %s %s\n", term->app_fn->fvar_name,
            type ? term_to_string(type) : "<null>");
    term_free(type);
  }

  Value **domains = calloc((size_t)term->app_argc, sizeof(*domains));
  if (!domains) {
    dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, term->line,
                     term->col, "out of memory checking dependent application");
    *handled = true;
    return false;
  }

  for (int i = 0; i < term->app_argc; i++) {
    fn_type = dep_force(fn_type, ctx->mctx);
    while (fn_type && fn_type->kind == VAL_PI &&
           fn_type->implicit == IMPLICIT_IMPLICIT) {
      if (debug_substitution_application) {
        Term *domain = dep_quote(fn_type->domain, ctx->depth, ctx->mctx);
        fprintf(stderr, "[dep-application-implicit] %s arg=%d domain=%s\n",
                term->app_fn->fvar_name, i,
                domain ? term_to_string(domain) : "<null>");
        term_free(domain);
      }
      int id = dep_meta_fresh(ctx, fn_type->domain, "?impl");
      fn_type =
          dep_closure_apply(fn_type->closure, val_meta(id, val_spine_empty()));
      fn_type = dep_force(fn_type, ctx->mctx);
    }
    if (!fn_type || fn_type->kind != VAL_PI) {
      free(domains);
      return false;
    }
    domains[i] = fn_type->domain;
    if (debug_substitution_application) {
      Term *domain = dep_quote(fn_type->domain, ctx->depth, ctx->mctx);
      fprintf(stderr, "[dep-application-domain] %s arg=%d domain=%s\n",
              term->app_fn->fvar_name, i,
              domain ? term_to_string(domain) : "<null>");
      term_free(domain);
    }
    Value *argument = dep_eval(term->app_args[i], ctx->env, ctx->mctx);
    fn_type = dep_closure_apply(fn_type->closure, argument);
  }
  if (debug_substitution_application) {
    Term *type = dep_quote(fn_type, ctx->depth, ctx->mctx);
    fprintf(stderr, "[dep-application-result] %s %s\n", term->app_fn->fvar_name,
            type ? term_to_string(type) : "<null>");
    term_free(type);
  }
  *handled = true;

  ConvCtx result_conversion = conv_ctx_make(ctx, ctx->depth);
  bool result_compatible =
      dep_conv(&result_conversion, fn_type, expected_type, NULL);
  if (!result_compatible && fn_type->kind == VAL_EMBED && fn_type->embed_type &&
      expected_type->kind == VAL_EMBED && expected_type->embed_type)
    result_compatible =
        type_is_subtype(fn_type->embed_type, expected_type->embed_type) ||
        dep_embedded_indexed_type_compatible(ctx, fn_type->embed_type,
                                             expected_type->embed_type);
  if (!result_compatible && fn_type->kind == VAL_UNIVERSE &&
      expected_type->kind == VAL_UNIVERSE)
    result_compatible =
        level_constrain_leq(ctx->mctx, fn_type->level, expected_type->level);
  if (!result_compatible) {
    dep_error_set_id(
        ctx, MON_DIAG_DEPENDENT_TYPE_MISMATCH, term->line, term->col,
        "\n"
        "    • Couldn't match expected type:  %s\n"
        "    • with actual type:              %s\n"
        "    • While checking the expression: %s\n"
        "   - Hint: %s",
        term_to_string(dep_quote(expected_type, ctx->depth, ctx->mctx)),
        term_to_string(dep_quote(fn_type, ctx->depth, ctx->mctx)),
        term_to_string(term),
        result_conversion.error_msg[0]
            ? result_conversion.error_msg
            : "Ensure your type annotations align with the values.");
    free(domains);
    return false;
  }

  bool checked = true;
  for (int i = 0; i < term->app_argc; i++) {
    ctx->trace_application = term;
    ctx->trace_argument_index = (size_t)i;
    if (!dep_check(ctx, term->app_args[i], domains[i])) {
      checked = false;
      break;
    }
  }
  free(domains);
  return checked;
}

static bool dep_check_pattern_match_clauses(DepCtx *ctx, AST *lambda,
                                            Value *expected_type);

static bool dep_lambda_has_indexed_scrutinee(DepCtx *ctx, const AST *lambda) {
  if (!ctx || !lambda || lambda->type != AST_LAMBDA ||
      lambda->lambda.pattern_match_expression ||
      lambda->lambda.param_count != 1 || !lambda->lambda.params[0].name)
    return false;
  DepCtxEntry *entry = dep_ctx_lookup_local(ctx, lambda->lambda.params[0].name);
  Value *type = entry && entry->type ? dep_force(entry->type, ctx->mctx) : NULL;
  if (!type || type->kind != VAL_NEUTRAL || !type->neutral_name)
    return false;
  const DepAdtType *adt = dep_adt_type_lookup(ctx, type->neutral_name);
  return adt && (adt->indexed_family || adt->nat_index_count > 0);
}

static bool dep_check_internal(DepCtx *ctx, Term *t, Value *expected_type) {
  expected_type = dep_force(expected_type, ctx->mctx);

  /* An unresolved expected type is an inference hole, not a concrete set
   * that can reject an inhabitant. HM/core inference will supply the ground
   * type later; accepting the term here preserves bidirectional checking for
   * aliases and refinement-bound definitions. */
  if (expected_type->kind == VAL_META) {
    MetaEntry *meta = meta_lookup(ctx->mctx, expected_type->meta_id);
    if (expected_type->meta_id == -1 || !meta || meta->state == META_UNSOLVED)
      return true;
  }
  if (expected_type->kind == VAL_EMBED && expected_type->embed_type &&
      (expected_type->embed_type->kind == TYPE_UNKNOWN ||
       expected_type->embed_type->kind == TYPE_VAR))
    return true;

  /* Numeric literals are overloaded during checking: their expected ground
   * type is the elaborated type. This is not a conversion between already
   * typed values; inferred literals remain Nat below. */
  if (t->kind == TERM_NUM_LIT) {
    if (dep_value_is_nat_type(ctx, expected_type, ctx->mctx))
      return true;
    if (expected_type->kind == VAL_EMBED && expected_type->embed_type) {
      if (dep_type_accepts_numeric_literal(expected_type->embed_type))
        return true;
    }
  }

  switch (t->kind) {

  // ── Lambda — check against Π ──────────────────────────────────
  case TERM_LAM: {
    if (expected_type->kind == VAL_EMBED && expected_type->embed_type &&
        expected_type->embed_type->kind == TYPE_ARROW) {
      Term *pi_term = dep_term_of_embedded_arrow(expected_type->embed_type);
      Value *pi_value = dep_eval(pi_term, ctx->env, ctx->mctx);
      bool checked = dep_check_internal(ctx, t, pi_value);
      term_free(pi_term);
      return checked;
    }
    if (expected_type->kind != VAL_PI) {
      goto check_default;
    }
    // Check domain annotation (if provided and not a hole) matches the expected
    // Π
    if (t->binder_dom && t->binder_dom->kind != TERM_HOLE) {
      Value *ann_dom = dep_eval(t->binder_dom, ctx->env, ctx->mctx);
      ConvCtx cc = conv_ctx_make(ctx, ctx->depth);
      if (!dep_conv(&cc, ann_dom, expected_type->domain, NULL)) {
        dep_error_set_id(ctx, MON_DIAG_DEPENDENT_PARAMETER_TYPE_MISMATCH,
                         t->line, t->col, "lambda parameter type mismatch: %s",
                         cc.error_msg);
        return false;
      }
    }
    // Extend context with the bound variable
    char fresh[64];
    snprintf(fresh, sizeof(fresh), "%s!%d", t->binder_name, ctx->depth);
    Value *var = val_neutral(fresh, ctx->depth, val_spine_empty());
    dep_ctx_push(ctx, t->binder_name, expected_type->domain);
    Value *body_ty = dep_closure_apply(expected_type->closure, var);
    bool ok = dep_check(ctx, t->binder_body, body_ty);
    dep_ctx_pop(ctx);
    return ok;
  }

  // ── Pair — check against Σ ────────────────────────────────────
  case TERM_PAIR: {
    if (expected_type->kind != VAL_SIGMA) {
      if (expected_type->kind == VAL_META)
        goto check_default;
      dep_error_set_id(
          ctx, MON_DIAG_PAIR_REQUIRES_DEPENDENT_PAIR, t->line, t->col,
          "pair in non-Σ position: expected %s",
          term_to_string(dep_quote(expected_type, ctx->depth, ctx->mctx)));
      return false;
    }
    if (!dep_check(ctx, t->pair_fst, expected_type->domain))
      return false;
    Value *fst_val = dep_eval(t->pair_fst, ctx->env, ctx->mctx);
    Value *snd_ty = dep_closure_apply(expected_type->closure, fst_val);
    return dep_check(ctx, t->pair_snd, snd_ty);
  }

  case TERM_IF: {
    if (!dep_check(ctx, t->if_cond, val_embed(type_bool())))
      return false;
    Type *narrowed_type = NULL;
    DepCtxEntry *narrowed_entry =
        dep_type_predicate_local(ctx, t->if_cond, false, &narrowed_type);
    Value *original_type = narrowed_entry ? narrowed_entry->type : NULL;
    Value *narrowed_value = narrowed_entry ? val_embed(narrowed_type) : NULL;
    if (narrowed_entry && narrowed_value)
      narrowed_entry->type = narrowed_value;
    if (!dep_check(ctx, t->if_then, expected_type)) {
      if (narrowed_entry)
        narrowed_entry->type = original_type;
      if (narrowed_value)
        val_free(narrowed_value);
      return false;
    }
    if (narrowed_entry)
      narrowed_entry->type = original_type;
    if (narrowed_value)
      val_free(narrowed_value);
    Type *else_narrowed_type = NULL;
    DepCtxEntry *else_narrowed_entry =
        dep_type_predicate_local(ctx, t->if_cond, true, &else_narrowed_type);
    Value *else_original_type =
        else_narrowed_entry ? else_narrowed_entry->type : NULL;
    Value *else_narrowed_value =
        else_narrowed_entry ? val_embed(else_narrowed_type) : NULL;
    if (else_narrowed_entry && else_narrowed_value)
      else_narrowed_entry->type = else_narrowed_value;
    bool else_ok = dep_check(ctx, t->if_else, expected_type);
    if (else_narrowed_entry)
      else_narrowed_entry->type = else_original_type;
    if (else_narrowed_value)
      val_free(else_narrowed_value);
    if (!else_ok)
      return false;
    return true;
  }

  // ── Refl — check against equality type ───────────────────────
  case TERM_REFL: {
    if (expected_type->kind != VAL_EQ) {
      dep_error_set_id(
          ctx, MON_DIAG_REFL_REQUIRES_EQUALITY_TYPE, t->line, t->col,
          "refl: expected equality type, got %s",
          term_to_string(dep_quote(expected_type, ctx->depth, ctx->mctx)));
      return false;
    }
    /* Check that the two sides are definitionally equal            */
    ConvCtx cc = conv_ctx_make(ctx, ctx->depth);
    if (!dep_conv(&cc, expected_type->eq_lhs, expected_type->eq_rhs,
                  expected_type->eq_type_val)) {
      dep_error_set_id(ctx, MON_DIAG_REFLEXIVITY_SIDES_NOT_EQUAL, t->line,
                       t->col, "refl: sides not definitionally equal: %s",
                       cc.error_msg);
      return false;
    }
    return true;
  }

  // ── Hole / meta — generate a fresh metavariable ───────────────
  case TERM_HOLE: {
    if (t->source_ast && t->source_ast->type == AST_LAMBDA &&
        t->source_ast->lambda.pattern_match &&
        !t->source_ast->lambda.pattern_match_expression &&
        dep_lambda_has_indexed_scrutinee(ctx, t->source_ast))
      return dep_check_pattern_match_clauses(ctx, t->source_ast, expected_type);
    if (t->source_ast && t->source_ast->type == AST_ARRAY &&
        t->source_ast->array.element_count == 0) {
      DepEnvEntry *nil_ctor = dep_env_lookup(ctx->globals, "__ctor_[]");
      if (nil_ctor && nil_ctor->type) {
        Term *nil_term = term_fvar("__ctor_[]");
        Value *nil_type = dep_infer(ctx, nil_term);
        term_free(nil_term);
        nil_type = nil_type ? dep_force(nil_type, ctx->mctx) : NULL;
        while (nil_type && nil_type->kind == VAL_PI &&
               nil_type->implicit == IMPLICIT_IMPLICIT) {
          int id = dep_meta_fresh(ctx, nil_type->domain, "?nil-index");
          nil_type = dep_closure_apply(nil_type->closure,
                                       val_meta(id, val_spine_empty()));
          nil_type = dep_force(nil_type, ctx->mctx);
        }
        if (!nil_type)
          return false;
        ConvCtx cc = conv_ctx_make(ctx, ctx->depth);
        if (!dep_conv(&cc, nil_type, expected_type, NULL)) {
          dep_error_set_id(
              ctx, MON_DIAG_INDEXED_LIST_TYPE_MISMATCH, t->line, t->col,
              "indexed constructor [] has type %s, expected %s",
              term_to_string(dep_quote(nil_type, ctx->depth, ctx->mctx)),
              term_to_string(dep_quote(expected_type, ctx->depth, ctx->mctx)));
          return false;
        }
        return true;
      }
    }
    int id = dep_meta_fresh(ctx, expected_type, "_");
    (void)id;    // The hole is now represented as ?id in the mctx
    return true; // Always succeeds; solver fills it later
  }

  case TERM_META: {
    MetaEntry *e = meta_lookup(ctx->mctx, t->meta_id);
    if (!e) {
      dep_error_set_id(ctx, MON_DIAG_UNKNOWN_METAVARIABLE, t->line, t->col,
                       "unknown metavariable ?%d", t->meta_id);
      return false;
    }
    if (e->state == META_SOLVED) {
      Value *sol_val = meta_eval_solution(e, ctx->mctx);
      if (!sol_val)
        return false;
      ConvCtx cc = conv_ctx_make(ctx, ctx->depth);
      return dep_conv(&cc, sol_val,
                      dep_eval(term_meta(t->meta_id), ctx->env, ctx->mctx),
                      expected_type);
    }
    // Unsolved meta: set its expected type and succeed
    if (!e->type)
      e->type = expected_type;
    return true;
  }

  check_default:
  // ── Default: infer and compare ────────────────────────────────
  default: {
    bool source_is_symbol_member =
        t->source_ast && t->source_ast->type == AST_SYMBOL &&
        finite_type_set_member_type_count(t->source_ast->symbol) > 0;
    if (source_is_symbol_member && expected_type->kind == VAL_EMBED &&
        expected_type->embed_type &&
        expected_type->embed_type->kind == TYPE_FINITE_SET) {
      if (finite_type_set_contains_symbol(
              expected_type->embed_type->finite_name, t->source_ast->symbol,
              NULL)) {
        return true;
      }
      dep_error_set_id(
          ctx, MON_DIAG_FINITE_SINGLETON_NOT_MEMBER, t->line, t->col,
          "singleton '%s' is not an inhabitant of finite type '%s'",
          t->source_ast->symbol, expected_type->embed_type->finite_name);
      return false;
    }
    bool source_is_literal =
        t->source_ast &&
        (t->source_ast->type == AST_NUMBER ||
         t->source_ast->type == AST_STRING || t->source_ast->type == AST_CHAR ||
         t->source_ast->type == AST_KEYWORD);
    if (source_is_literal && expected_type->kind == VAL_EMBED &&
        expected_type->embed_type &&
        expected_type->embed_type->kind == TYPE_FINITE_SET) {
      size_t ordinal = 0;
      if (finite_type_set_contains_literal(
              expected_type->embed_type->finite_name, t->source_ast, &ordinal))
        return true;
      const char *literal =
          t->source_ast->literal_str ? t->source_ast->literal_str : "value";
      dep_error_set_id(ctx, MON_DIAG_FINITE_LITERAL_NOT_MEMBER, t->line, t->col,
                       "literal %s is not an inhabitant of finite type '%s'",
                       literal, expected_type->embed_type->finite_name);
      return false;
    }
    if (t->kind == TERM_APP) {
      bool application_handled = false;
      bool application_checked = dep_check_application_result(
          ctx, t, expected_type, &application_handled);
      if (application_handled)
        return application_checked;
    }
    Value *inferred = dep_infer(ctx, t);
    if (!inferred)
      return false;
    if (!(expected_type->kind == VAL_PI &&
          expected_type->implicit == IMPLICIT_IMPLICIT)) {
      inferred = dep_force(inferred, ctx->mctx);
      while (inferred && inferred->kind == VAL_PI &&
             inferred->implicit == IMPLICIT_IMPLICIT) {
        int implicit_meta = dep_meta_fresh(ctx, inferred->domain, "?implicit");
        inferred = dep_closure_apply(
            inferred->closure, val_meta(implicit_meta, val_spine_empty()));
        inferred = dep_force(inferred, ctx->mctx);
      }
    }
    /* The native scalar boundary permits Int/Char conversion. Retain the
     * operation in the kernel term instead of equating their types. */
    if (inferred->kind == VAL_EMBED && inferred->embed_type &&
        expected_type->kind == VAL_EMBED && expected_type->embed_type &&
        ((inferred->embed_type->kind == TYPE_INT &&
          expected_type->embed_type->kind == TYPE_CHAR) ||
         (inferred->embed_type->kind == TYPE_CHAR &&
          expected_type->embed_type->kind == TYPE_INT))) {
      Term *operand = malloc(sizeof(*operand));
      if (!operand)
        return false;
      *operand = *t;
      memset(t, 0, sizeof(*t));
      t->kind = TERM_ANN;
      t->ann_term = operand;
      t->ann_type = term_embed(type_clone(expected_type->embed_type));
      t->ann_integral_cast = true;
      t->source_ast = operand->source_ast;
      t->line = operand->line;
      t->col = operand->col;
      return true;
    }

    if (inferred->kind == VAL_EMBED && inferred->embed_type &&
        expected_type->kind == VAL_EMBED && expected_type->embed_type &&
        (type_is_subtype(inferred->embed_type, expected_type->embed_type) ||
         dep_embedded_indexed_type_compatible(ctx, inferred->embed_type,
                                              expected_type->embed_type)))
      return true;
    /* Universe cumulativity is a checking relation, not definitional
     * equality: a type in Type u may be used where Type v is expected when
     * the normalized symbolic level order proves u <= v. */
    if (inferred->kind == VAL_UNIVERSE && expected_type->kind == VAL_UNIVERSE &&
        level_constrain_leq(ctx->mctx, inferred->level, expected_type->level))
      return true;
    ConvCtx cc = conv_ctx_make(ctx, ctx->depth);
    if (!dep_conv(&cc, inferred, expected_type, NULL)) {
      if (!ctx->failure_term) {
        ctx->failure_term = t;
        ctx->failure_application = ctx->trace_application;
        ctx->failure_argument_index = ctx->trace_argument_index;
        ctx->failure_expected = expected_type;
        ctx->failure_actual = inferred;
        if (t->kind == TERM_FVAR) {
          DepCtxEntry *origin = dep_ctx_lookup_local(ctx, t->fvar_name);
          if (origin) {
            ctx->failure_local_name = origin->name;
            ctx->failure_local_type = origin->type;
          }
        }
      }
      dep_error_set_id(
          ctx, MON_DIAG_DEPENDENT_TYPE_MISMATCH, t->line, t->col,
          "\n"
          "    • Couldn't match expected type:  %s\n"
          "    • with actual type:              %s\n"
          "    • While checking the expression: %s\n"
          "   - Hint: %s",
          term_to_string(dep_quote(expected_type, ctx->depth, ctx->mctx)),
          term_to_string(dep_quote(inferred, ctx->depth, ctx->mctx)),
          term_to_string(t),
          cc.error_msg[0]
              ? cc.error_msg
              : "Ensure your type annotations align with the values.");
      return false;
    }
    return true;
  }
  }
}

int dep_infer_level(DepCtx *ctx, Term *ty) {
  Value *sort = dep_infer(ctx, ty);
  if (!sort)
    return -1;
  sort = dep_force(sort, ctx->mctx);
  if (sort->kind == VAL_LEVEL_UNIV)
    return -1;
  if (sort->kind != VAL_UNIVERSE) {
    if (getenv("MONAD_DEP_DEBUG")) {
      fprintf(stderr, "[dep-level-debug] term=%s line=%d\n", term_to_string(ty),
              ty ? ty->line : 0);
      fprintf(stderr, "[dep-level-debug] sort=%s\n",
              term_to_string(dep_quote(sort, ctx->depth, ctx->mctx)));
      if (ty && ty->kind == TERM_FVAR) {
        DepEnvEntry *entry = dep_env_lookup(ctx->globals, ty->fvar_name);
        if (entry && entry->type)
          fprintf(stderr, "[dep-level-debug] global-type=%s\n",
                  term_to_string(dep_quote(entry->type, 0, ctx->mctx)));
      }
    }
    dep_error_set_id(ctx, MON_DIAG_EXPECTED_UNIVERSE_TYPE, ty ? ty->line : 0,
                     ty ? ty->col : 0, "expected a type (universe), got %s",
                     term_to_string(dep_quote(sort, ctx->depth, ctx->mctx)));
    return -1;
  }
  return level_eval(sort->level);
}

/// Interop: ground types <-> core terms

Term *dep_term_of_ground(Type *ground_type) { return term_embed(ground_type); }

Type *dep_ground_of_value(Value *v, MetaCtx *mctx) {
  return dep_ground_of_value_env(v, mctx, NULL);
}

Type *dep_ground_of_value_env(Value *v, MetaCtx *mctx, DepEnv *globals) {
  if (!v)
    return NULL;
  v = dep_force(v, mctx);

  if (v->kind == VAL_EMBED) {
    return type_clone(v->embed_type);
  }
  if (v->kind == VAL_PI) {
    // Skip implicit compile-time arguments entirely.
    if (v->implicit != IMPLICIT_EXPLICIT) {
      Value *dummy = val_neutral("hm_impl", -1, val_spine_empty());
      Value *codom = dep_closure_apply(v->closure, dummy);
      return dep_ground_of_value_env(codom, mctx, globals);
    }

    // Skip explicit universe-level (Type u) arguments - compile-time
    // type parameters. We pass a VAL_EMBED(unknown) as the dummy so
    // that when the body refers to this type variable it resolves to
    // TYPE_UNKNOWN rather than a neutral that produces NULL.
    if (v->domain && v->domain->kind == VAL_UNIVERSE) {
      Value *dummy = val_embed(type_unknown());
      Value *codom = dep_closure_apply(v->closure, dummy);
      Type *result = dep_ground_of_value_env(codom, mctx, globals);
      return result;
    }

    Type *param = dep_ground_of_value_env(v->domain, mctx, globals);
    Value *dummy = val_neutral("hm_arg", -1, val_spine_empty());
    Value *codom = dep_closure_apply(v->closure, dummy);
    Type *ret = dep_ground_of_value_env(codom, mctx, globals);

    if (param && ret)
      return type_arrow(param, ret);
    if (param)
      type_free(param);
    if (ret)
      type_free(ret);
    return type_unknown();
  }
  if (v->kind == VAL_NAT || v->kind == VAL_SUCC || v->kind == VAL_ZERO ||
      v->kind == VAL_NUM_LIT) {
    return type_int();
  }

  /* VAL_NEUTRAL introduced as a type-arg dummy resolves to unknown.
   * EXCEPT: if the neutral is a known ADT type constructor (__type_X)
   * applied to a spine, we can recover a TYPE_APP. This is the bridge
   * that lets (Maybe a) in dep produce TYPE_APP("Maybe", unknown) in HM,
   * which the HM unifier can then unify against bare Maybe (TYPE_LAYOUT).
   * REFINEMENT TYPES: if __type_X resolves to a VAL_EMBED in globals
   * (i.e. it is a refinement type over a base ground type like Int),
   * return that base type directly. This prevents Even from becoming
   * TYPE_APP("Even", unknown) which HM cannot unify against Int. */
  if (v->kind == VAL_NEUTRAL && v->neutral_name) {
    const char *name = v->neutral_name;
    /* First: try to resolve via globals — handles refinement type aliases */
    if (globals && v->spine.count == 0) {
      DepEnvEntry *e = dep_env_lookup(globals, name);
      if (e && e->def_val && e->def_val->kind == VAL_EMBED) {
        return type_clone(e->def_val->embed_type);
      }
    }
    /* Strip __type_ prefix to get the constructor name */
    const char *ctor = NULL;
    if (strncmp(name, "__type_", 7) == 0) {
      ctor = name + 7;
      /* Try globals lookup for __type_X with empty spine too */
      if (globals && v->spine.count == 0) {
        DepEnvEntry *e = dep_env_lookup(globals, name);
        if (e && e->def_val && e->def_val->kind == VAL_EMBED) {
          return type_clone(e->def_val->embed_type);
        }
      }
    }
    if (ctor) {
      /* If there is one spine argument, it is the type parameter */
      Type *arg = NULL;
      if (v->spine.count == 1) {
        arg = dep_ground_of_value_env(v->spine.args[0], mctx, globals);
      }
      if (!arg)
        arg = type_unknown();
      return type_app(ctor, arg);
    }
  }
  /* VAL_META that is unsolved also resolves to unknown. */
  return type_unknown();
}

static char *dep_type_parse_source(const char *type_name) {
  if (!type_name)
    return NULL;

  const char *start = strstr(type_name, "=>");
  if (start) {
    start += 2;
  } else {
    start = type_name;
  }

  while (*start == ' ' || *start == '\t' || *start == '\n')
    start++;

  /* `IO T` is a surface alias for an effectful computation returning T.
   * Dependent checking validates the value payload here; the ordinary type
   * and effect passes retain the canonical arrow separately.  Strip only
   * the nullary effect wrapper so the body is checked against T rather than
   * against a phantom type constructor named IO. */
  if (strncmp(start, "IO", 2) == 0 && (start[2] == ' ' || start[2] == '\t')) {
    start += 2;
    while (*start == ' ' || *start == '\t')
      start++;
  } else if (start[0] == '-') {
    const char *effect_end = strstr(start + 1, "->");
    if (effect_end && effect_end > start + 1) {
      start = effect_end + 2;
      while (*start == ' ' || *start == '\t')
        start++;
    }
  }

  const char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n'))
    end--;

  int paren_depth = 0;
  int bracket_depth = 0;
  const char *refinement = NULL;
  for (const char *at = start; at < end; at++) {
    if (*at == '(')
      paren_depth++;
    else if (*at == ')' && paren_depth > 0)
      paren_depth--;
    else if (*at == '[')
      bracket_depth++;
    else if (*at == ']' && bracket_depth > 0)
      bracket_depth--;
    else if (*at == '{' && paren_depth == 0 && bracket_depth == 0 &&
             at > start && !isspace((unsigned char)at[-1])) {
      refinement = at;
      break;
    }
  }
  if (refinement) {
    int brace_depth = 0;
    const char *close = NULL;
    bool has_predicate_operator = false;
    for (const char *at = refinement; at < end; at++) {
      if (*at == '{')
        brace_depth++;
      else if (*at == '}' && --brace_depth == 0) {
        close = at;
        break;
      }
      if (*at == '=' || *at == '<' || *at == '>')
        has_predicate_operator = true;
      else if ((unsigned char)*at == 0xE2 && at + 2 < end &&
               (memcmp(at, "≠", 3) == 0 || memcmp(at, "≤", 3) == 0 ||
                memcmp(at, "≥", 3) == 0 || memcmp(at, "∈", 3) == 0))
        has_predicate_operator = true;
    }
    if (close && has_predicate_operator) {
      const char *after = close + 1;
      while (after < end && isspace((unsigned char)*after))
        after++;
      if (after == end) {
        end = refinement;
        while (end > start && isspace((unsigned char)end[-1]))
          end--;
      }
    }
  }

  return strndup(start, (size_t)(end - start));
}

typedef struct {
  char *data;
  size_t length;
  size_t capacity;
} DepTextBuffer;

static bool dep_text_buffer_append(DepTextBuffer *buffer, const char *text,
                                   size_t length) {
  if (!buffer || (!text && length))
    return false;
  if (length > SIZE_MAX - buffer->length - 1)
    return false;
  size_t needed = buffer->length + length + 1;
  if (needed > buffer->capacity) {
    size_t capacity = buffer->capacity ? buffer->capacity : 64;
    while (capacity < needed) {
      if (capacity > SIZE_MAX / 2) {
        capacity = needed;
        break;
      }
      capacity *= 2;
    }
    char *data = realloc(buffer->data, capacity);
    if (!data)
      return false;
    buffer->data = data;
    buffer->capacity = capacity;
  }
  if (length)
    memcpy(buffer->data + buffer->length, text, length);
  buffer->length += length;
  buffer->data[buffer->length] = '\0';
  return true;
}

static const char *dep_skip_type_space(const char *text, const char *end) {
  while (text < end && isspace((unsigned char)*text))
    text++;
  return text;
}

/* Elaborate a leading sequence of implicit telescope groups into named Pi
 * binders. The parser's ordinary arrow AST is shared with explicit function
 * types; the marker is removed when the Pi is built, where implicitness is
 * retained in the kernel term. */
static char *dep_expand_implicit_binder_prefix(const char *source) {
  if (!source)
    return NULL;
  DepTextBuffer output = {0};
  const char *cursor = source;
  bool expanded = false;

  while (true) {
    cursor = dep_skip_type_space(cursor, source + strlen(source));
    if (*cursor != '{')
      break;

    const char *group_start = cursor;
    int brace_depth = 0;
    const char *group_end = NULL;
    for (const char *at = cursor; *at; at++) {
      if (*at == '{')
        brace_depth++;
      else if (*at == '}' && --brace_depth == 0) {
        group_end = at;
        break;
      }
    }
    if (!group_end)
      break;

    const char *content = group_start + 1;
    const char *content_end = group_end;
    content = dep_skip_type_space(content, content_end);
    while (content_end > content && isspace((unsigned char)content_end[-1]))
      content_end--;
    if (content < content_end && *content == '{' && content_end[-1] == '}') {
      content++;
      content_end--;
      content = dep_skip_type_space(content, content_end);
      while (content_end > content && isspace((unsigned char)content_end[-1]))
        content_end--;
    }

    int nested = 0;
    const char *colon = NULL;
    for (const char *at = content; at < content_end; at++) {
      if (*at == '{' || *at == '(' || *at == '[')
        nested++;
      else if ((*at == '}' || *at == ')' || *at == ']') && nested > 0)
        nested--;
      else if (*at == ':' && nested == 0 &&
               (at + 1 == content_end || at[1] != ':') &&
               (at == content || at[-1] != ':')) {
        colon = at;
        break;
      }
    }
    if (!colon)
      break;

    const char *domain = dep_skip_type_space(colon + 1, content_end);
    const char *domain_end = content_end;
    while (domain_end > domain && isspace((unsigned char)domain_end[-1]))
      domain_end--;
    if (domain == domain_end)
      break;

    const char *name = content;
    bool any_name = false;
    while (name < colon) {
      name = dep_skip_type_space(name, colon);
      while (name < colon && *name == ',')
        name = dep_skip_type_space(name + 1, colon);
      if (name == colon)
        break;
      const char *name_end = name;
      while (name_end < colon && !isspace((unsigned char)*name_end) &&
             *name_end != ',')
        name_end++;
      if (name_end == name)
        break;
      if (!dep_text_buffer_append(&output, "(__implicit_", 12) ||
          !dep_text_buffer_append(&output, name, (size_t)(name_end - name)) ||
          !dep_text_buffer_append(&output, " : ", 3) ||
          !dep_text_buffer_append(&output, domain,
                                  (size_t)(domain_end - domain)) ||
          !dep_text_buffer_append(&output, ") -> ", 5)) {
        free(output.data);
        return NULL;
      }
      any_name = true;
      name = name_end;
    }
    if (!any_name)
      break;

    expanded = true;
    cursor = group_end + 1;
    cursor = dep_skip_type_space(cursor, source + strlen(source));
    if (cursor[0] == '-' && cursor[1] == '>') {
      cursor += 2;
    } else if (strncmp(cursor, "→", strlen("→")) == 0) {
      cursor += strlen("→");
    }
  }

  if (!expanded) {
    free(output.data);
    return strdup(source);
  }
  if (!dep_text_buffer_append(&output, cursor, strlen(cursor))) {
    free(output.data);
    return NULL;
  }
  return output.data;
}

/* parse() returns one top-level form. Type annotations such as `Vec n t`
 * therefore need grouping when they originate from declaration strings;
 * otherwise only the head symbol is retained and all dependent indices are
 * silently lost. */
static AST *dep_parse_type_text(const char *text) {
  char *trimmed = dep_type_parse_source(text);
  if (!trimmed)
    return NULL;
  char *expanded = reader_type_syntax_expand(trimmed);
  if (expanded) {
    free(trimmed);
    trimmed = expanded;
  }
  expanded = dep_expand_implicit_binder_prefix(trimmed);
  if (!expanded) {
    free(trimmed);
    return NULL;
  }
  free(trimmed);
  trimmed = expanded;
  const char *start = trimmed;
  size_t length = strlen(start);
  /* Reader annotations may already carry one or more grouping layers.
   * Collapse only wrappers that enclose the entire source, then add exactly
   * one group so multi-token applications remain one parse form. */
  while (length >= 2 && start[0] == '(' && start[length - 1] == ')') {
    int depth = 0;
    bool wraps_all = true;
    for (size_t i = 0; i < length; i++) {
      if (start[i] == '(')
        depth++;
      else if (start[i] == ')')
        depth--;
      if (depth == 0 && i + 1 < length) {
        wraps_all = false;
        break;
      }
    }
    if (!wraps_all)
      break;
    start++;
    length -= 2;
    while (length && isspace((unsigned char)*start)) {
      start++;
      length--;
    }
    while (length && isspace((unsigned char)start[length - 1]))
      length--;
  }
  int binder_depth = 0;
  const char *binder_separator = NULL;
  size_t binder_separator_length = 0;
  for (size_t i = 0; i < length; i++) {
    if (start[i] == '(' || start[i] == '[' || start[i] == '{') {
      binder_depth++;
    } else if (start[i] == ')' || start[i] == ']' || start[i] == '}') {
      if (binder_depth > 0)
        binder_depth--;
    } else if (start[i] == ':' && binder_depth == 0 &&
               (i + 1 >= length || start[i + 1] != ':') &&
               (i == 0 || start[i - 1] != ':')) {
      binder_separator = start + i;
      binder_separator_length = 1;
      break;
    }
  }
  if (binder_separator) {
    const char *name_start = start;
    const char *name_end = binder_separator;
    while (name_start < name_end && isspace((unsigned char)*name_start))
      name_start++;
    while (name_end > name_start && isspace((unsigned char)name_end[-1]))
      name_end--;
    bool valid_name =
        name_start < name_end &&
        (isalpha((unsigned char)*name_start) || *name_start == '_');
    for (const char *name_char = name_start + (valid_name ? 1 : 0);
         valid_name && name_char < name_end; name_char++) {
      valid_name = isalnum((unsigned char)*name_char) || *name_char == '_' ||
                   *name_char == '-' || *name_char == '?' || *name_char == '!';
    }
    if (valid_name) {
      const char *annotation_end = start + length;
      start = binder_separator + binder_separator_length;
      length = (size_t)(annotation_end - start);
      while (length && isspace((unsigned char)*start)) {
        start++;
        length--;
      }
      while (length && isspace((unsigned char)start[length - 1]))
        length--;
    }
  }
  bool atomic = length > 0;
  for (size_t i = 0; i < length && atomic; i++)
    atomic = isalnum((unsigned char)start[i]) || start[i] == '_' ||
             start[i] == '?' || start[i] == '*';
  if (atomic) {
    char *single = strndup(start, length);
    AST *ast = parse_type_ast(single);
    free(single);
    free(trimmed);
    return ast;
  }
  char *grouped = malloc(length + 3);
  grouped[0] = '(';
  memcpy(grouped + 1, start, length);
  grouped[length + 1] = ')';
  grouped[length + 2] = '\0';
  AST *ast = parse_type_ast(grouped);
  free(grouped);
  free(trimmed);
  return ast;
}

static bool dep_type_mentions_dependent_family(DepCtx *ctx, const char *text) {
  if (!ctx || !text)
    return false;
  for (const char *at = text; *at;) {
    if (!(isalpha((unsigned char)*at) || *at == '_')) {
      at++;
      continue;
    }
    const char *start = at++;
    while (isalnum((unsigned char)*at) || *at == '_')
      at++;
    size_t length = (size_t)(at - start);
    if (length >= 240)
      continue;
    char internal[256] = "__type_";
    memcpy(internal + 7, start, length);
    internal[7 + length] = '\0';
    DepEnvEntry *family = dep_env_lookup(ctx->globals, internal);
    if (family && family->type && family->type->kind == VAL_PI)
      return true;
  }
  return false;
}

static bool dep_type_mentions_parameterized_alias(const char *text) {
  if (!text)
    return false;
  for (const char *at = text; *at;) {
    if (!(isalpha((unsigned char)*at) || *at == '_')) {
      at++;
      continue;
    }
    const char *start = at++;
    while (isalnum((unsigned char)*at) || *at == '_')
      at++;
    size_t length = (size_t)(at - start);
    if (length >= 240)
      continue;
    char alias_name[240];
    memcpy(alias_name, start, length);
    alias_name[length] = '\0';
    if (type_alias_is_parameterized(alias_name))
      return true;
  }
  return false;
}

static bool dep_type_mentions_indexed_family(DepCtx *ctx, const char *text) {
  if (!ctx || !text)
    return false;
  for (const char *at = text; *at;) {
    if (!(isalpha((unsigned char)*at) || *at == '_')) {
      at++;
      continue;
    }
    const char *start = at++;
    while (isalnum((unsigned char)*at) || *at == '_')
      at++;
    size_t length = (size_t)(at - start);
    if (length >= 240)
      continue;
    char name[240];
    memcpy(name, start, length);
    name[length] = '\0';
    if (dep_is_indexed_family(ctx, name))
      return true;
  }
  return false;
}

static bool dep_type_is_bare_sort(const char *text) {
  if (!text)
    return false;
  const char *start = text;
  while (isspace((unsigned char)*start))
    start++;
  const char *end = start + strlen(start);
  while (end > start && isspace((unsigned char)end[-1]))
    end--;
  if (end - start >= 2 && *start == '(' && end[-1] == ')') {
    start++;
    end--;
    while (isspace((unsigned char)*start))
      start++;
    while (end > start && isspace((unsigned char)end[-1]))
      end--;
  }
  size_t length = (size_t)(end - start);
  return (length == 3 && memcmp(start, "Set", 3) == 0) ||
         (length == 4 && memcmp(start, "Type", 4) == 0) ||
         (length == 4 && memcmp(start, "Sort", 4) == 0);
}

static bool dep_ast_numeric_index(AST *ast, int *out_index) {
  if (!ast || ast->type != AST_NUMBER)
    return false;

  long long n = (long long)ast->number;
  if ((double)n != ast->number)
    return false;

  if (out_index)
    *out_index = (int)n;
  return true;
}

static bool dep_term_numeric_index(Term *t, int *out_index) {
  if (!t || t->kind != TERM_NUM_LIT)
    return false;

  if (t->num_lit > 2147483647ULL)
    return false;

  if (out_index)
    *out_index = (int)t->num_lit;
  return true;
}

static bool dep_ast_was_postfix_index(AST *call, AST *receiver) {
  if (!call || !receiver)
    return false;

  return call->line == receiver->line && call->column == receiver->end_column;
}

static bool dep_type_contains_float(const Type *type) {
  if (!type)
    return false;
  if (type->kind == TYPE_FLOAT || type->kind == TYPE_F32 ||
      type->kind == TYPE_F80)
    return true;
  if (type->kind == TYPE_ARROW)
    return dep_type_contains_float(type->arrow_param) ||
           dep_type_contains_float(type->arrow_ret);
  if (type->kind == TYPE_FN) {
    for (int i = 0; i < type->param_count; i++)
      if (dep_type_contains_float(type->params[i].type))
        return true;
    return dep_type_contains_float(type->return_type);
  }
  if (type->kind == TYPE_APP)
    return dep_type_contains_float(type->app_arg);
  if (type->kind == TYPE_LIST)
    for (int i = 0; i < type->list_count; i++)
      if (dep_type_contains_float(type->list_types[i]))
        return true;
  return dep_type_contains_float(type->element_type) ||
         dep_type_contains_float(type->arr_element_type);
}

static bool dep_lambda_annotation_contains_float(const AST *ast) {
  if (!ast || ast->type != AST_LAMBDA)
    return false;
  for (int i = 0; i < ast->lambda.param_count; i++) {
    const char *name = ast->lambda.params[i].type_name;
    if (name &&
        (strstr(name, "Float") || strstr(name, "F32") || strstr(name, "F80")))
      return true;
  }
  return ast->lambda.return_type && (strstr(ast->lambda.return_type, "Float") ||
                                     strstr(ast->lambda.return_type, "F32") ||
                                     strstr(ast->lambda.return_type, "F80"));
}

static Term *dep_term_of_ast_internal(DepCtx *ctx, AST *ast) {
  if (!ast)
    return term_hole();
  if (ast->type == AST_LIST && ast->list.count == 2 && ast->list.items[0] &&
      ast->list.items[0]->type == AST_SYMBOL && ast->list.items[1] &&
      (strcmp(ast->list.items[0]->symbol, "Set") == 0 ||
       strcmp(ast->list.items[0]->symbol, "Sort") == 0)) {
    Level *level = dep_level_of_ast(ctx, ast->list.items[1], NULL, 0);
    if (level)
      return term_type(level);
  }

  /* Bypass Dependent Checker for value-level Arrays.
   * This allows polymorphic collections to pass cleanly as holes to the
   * HM checker which natively handles the Coll interfaces and exact types. */
  if (ast->type == AST_ARRAY) {
    return term_hole();
  }
  switch (ast->type) {
  case AST_NUMBER: {
    /* Float literals must stay as embedded Float, not Nat.
     * Check the literal string first — if it contains '.' or 'e'/'E'
     * it is a float and must be embedded as TYPE_FLOAT so the dep
     * checker's conversion rules handle it correctly (Float ≠ Nat).
     * Negative integers also go through as embedded Int.           */
    bool is_float = false;
    if (ast->literal_str) {
      bool radix_literal =
          ast->literal_str[0] == '0' &&
          (ast->literal_str[1] == 'x' || ast->literal_str[1] == 'X' ||
           ast->literal_str[1] == 'b' || ast->literal_str[1] == 'B' ||
           ast->literal_str[1] == 'o' || ast->literal_str[1] == 'O');
      if (!radix_literal) {
        for (const char *_p = ast->literal_str; *_p; _p++) {
          if (*_p == '.' || *_p == 'e' || *_p == 'E') {
            is_float = true;
            break;
          }
        }
      }
    } else {
      is_float = (ast->number != (double)(long long)ast->number);
    }
    if (is_float) {
      return term_ann(term_hole(), term_embed(type_float()));
    }
    long long n = (long long)ast->number;
    if (n >= 0) {
      return term_num_lit((unsigned long long)n);
    }
    /* Negative integer: annotate a hole as Int so it passes as a
     * VALUE of type Int, not as the TYPE Int itself. */
    return term_ann(term_hole(), term_embed(type_int()));
  }
  case AST_STRING:
    return term_ann(term_hole(), term_embed(type_string()));
  case AST_PATH:
    return term_ann(term_hole(), term_embed(type_path()));
  case AST_CHAR: {
    long long n = (long long)ast->character;
    if (n >= 0) {
      return term_num_lit((unsigned long long)n);
    }
    return term_ann(term_hole(), term_embed(type_char()));
  }
  case AST_KEYWORD:
    return term_ann(term_hole(), term_embed(type_keyword()));
  case AST_SYMBOL:
    /* Reflection is a value, not a kernel environment. Its existential
     * telescope is checked when a function opens the value. */
    if (strcmp(ast->symbol, "*context*") == 0) {
      return term_ann(term_hole(),
                      term_embed(type_app("Bindings", type_unknown())));
    }
    /* Lexical binders shadow type constructors and builtins regardless of
     * capitalization. Pattern synonyms and generated eliminators commonly
     * use uppercase value names; resolving those as universe-level types
     * loses the binder's dependent type. */
    int local_index = dep_ctx_local_index(ctx, ast->symbol);
    if (local_index >= 0)
      return term_bvar(local_index);
    // Explicit hole — ? and generated undefined sentinels in any position
    if (strcmp(ast->symbol, "?") == 0 ||
        strcmp(ast->symbol, "undefined") == 0) {
      Term *h = term_hole();
      h->line = ast->line;
      h->col = ast->column;
      return h;
    }
    if (strcmp(ast->symbol, "LevelUniv") == 0)
      return term_level_univ();
    if (strcmp(ast->symbol, "Level") == 0)
      return term_fvar("Level");
    // Check if it is a universe literal "Type" or "Type N"
    if (strcmp(ast->symbol, "Type") == 0)
      return term_type_n(0);
    if (strcmp(ast->symbol, "Set") == 0 &&
        !dep_env_lookup(ctx->globals, "__type_Set"))
      return term_type_n(0);
    if (strcmp(ast->symbol, "Nat") == 0)
      return term_nat();
    if (strcmp(ast->symbol, "zero") == 0)
      return term_zero();
    if (ast->symbol[0] >= 'A' && ast->symbol[0] <= 'Z') {
      char ctor_name[256];
      snprintf(ctor_name, sizeof(ctor_name), "__ctor_%s", ast->symbol);
      if (dep_env_lookup(ctx->globals, ctor_name)) {
        return term_fvar(ctor_name);
      }

      Type *ground = type_from_name(ast->symbol);
      if (ground &&
          (ground->kind != TYPE_VAR || !ctx->allow_implicit_type_vars))
        return term_embed(ground);
      type_free(ground);
      if (ctx->allow_implicit_type_vars) {
        int id = dep_meta_fresh(ctx, val_universe_n(0), ast->symbol);
        Term *variable = term_meta(id);
        variable->line = ast->line;
        variable->col = ast->column;
        return variable;
      }
    }
    return term_fvar(ast->symbol);
  case AST_LIST:
    if (ast->list.count == 0)
      return term_ann(term_hole(), term_embed(type_unit()));
    {
      AST *head = ast->list.items[0];
      if (head->type == AST_SYMBOL && ast->list.count == 2 &&
          (!strcmp(head->symbol, "Int") || !strcmp(head->symbol, "Float") ||
           !strcmp(head->symbol, "Char") || !strcmp(head->symbol, "String"))) {
        Type *cast_type = type_from_name(head->symbol);
        if (!cast_type)
          cast_type = type_unknown();
        Term *cast = term_ann(dep_term_of_ast(ctx, ast->list.items[1]),
                              term_embed(cast_type));
        cast->ann_integral_cast = strcmp(head->symbol, "Int") == 0 ||
                                  strcmp(head->symbol, "Char") == 0;
        return cast;
      }
      if (getenv("MONAD_MAT_DEP_DEBUG") && head && head->type == AST_SYMBOL &&
          strcmp(head->symbol, "Mat.matrix") == 0)
        fprintf(stderr, "[matrix-scope] Mat.matrix inferred=%s\n",
                ast->inferred_type ? type_to_string(ast->inferred_type)
                                   : "(none)");
      // (Π [x : A] -> B)
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "Pi") == 0 &&
          ast->list.count == 3) {
        Term *dom = dep_term_of_ast(ctx, ast->list.items[1]);
        Term *body = dep_term_of_ast(ctx, ast->list.items[2]);
        return term_pi("x", dom, body, IMPLICIT_EXPLICIT);
      }
      // (Sigma [x : A] B)
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "Sigma") == 0 &&
          ast->list.count == 3) {
        Term *dom = dep_term_of_ast(ctx, ast->list.items[1]);
        Term *body = dep_term_of_ast(ctx, ast->list.items[2]);
        return term_sigma("x", dom, body);
      }
      // (= A a b) — equality type
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "=") == 0 &&
          ast->list.count == 4) {
        Term *ty = dep_term_of_ast(ctx, ast->list.items[1]);
        Term *lhs = dep_term_of_ast(ctx, ast->list.items[2]);
        Term *rhs = dep_term_of_ast(ctx, ast->list.items[3]);
        return term_eq(lhs, rhs, ty);
      }
      // (<: A B) — compile-time subtype predicate, value-level Bool
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "<:") == 0 &&
          ast->list.count == 3) {
        return term_ann(term_hole(), term_embed(type_bool()));
      }
      // (refl t)
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "refl") == 0 &&
          ast->list.count == 2)
        return term_refl(dep_term_of_ast(ctx, ast->list.items[1]));
      // (subst equality motive base) — transport along propositional equality
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "subst") == 0 &&
          ast->list.count == 4)
        return term_subst(dep_term_of_ast(ctx, ast->list.items[1]),
                          dep_term_of_ast(ctx, ast->list.items[2]),
                          dep_term_of_ast(ctx, ast->list.items[3]));
      // (nat-elim motive zero-case successor-case scrutinee)
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "nat-elim") == 0 &&
          ast->list.count == 5)
        return term_nat_elim(dep_term_of_ast(ctx, ast->list.items[1]),
                             dep_term_of_ast(ctx, ast->list.items[2]),
                             dep_term_of_ast(ctx, ast->list.items[3]),
                             dep_term_of_ast(ctx, ast->list.items[4]));
      // (if cond then else)
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "if") == 0 &&
          ast->list.count >= 3) {
        bool infix_subtype_cond = ast->list.count >= 5 &&
                                  ast->list.items[2]->type == AST_SYMBOL &&
                                  strcmp(ast->list.items[2]->symbol, "<:") == 0;
        Term *cond = infix_subtype_cond
                         ? term_ann(term_hole(), term_embed(type_bool()))
                         : dep_term_of_ast(ctx, ast->list.items[1]);
        size_t then_idx = infix_subtype_cond ? 4 : 2;
        size_t else_idx = infix_subtype_cond ? 5 : 3;
        Term *t = ast->list.count > then_idx
                      ? dep_term_of_ast(ctx, ast->list.items[then_idx])
                      : term_hole();
        Term *e = ast->list.count > else_idx
                      ? dep_term_of_ast(ctx, ast->list.items[else_idx])
                      : term_hole();
        return term_if(cond, t, e);
      }
      // Variadic logical operators: (and a b c) -> (and a (and b c))
      if (head->type == AST_SYMBOL && (strcmp(head->symbol, "and") == 0 ||
                                       strcmp(head->symbol, "or") == 0)) {
        if (ast->list.count == 1) {
          return term_fvar(strcmp(head->symbol, "and") == 0 ? "True" : "False");
        }
        if (ast->list.count == 2) {
          return dep_term_of_ast(ctx, ast->list.items[1]);
        }
        Term *result =
            dep_term_of_ast(ctx, ast->list.items[ast->list.count - 1]);
        for (int i = (int)ast->list.count - 2; i >= 1; i--) {
          Term *elem = dep_term_of_ast(ctx, ast->list.items[i]);
          Term **args = malloc(sizeof(Term *) * 2);
          args[0] = elem;
          args[1] = result;
          result = term_app(term_fvar(head->symbol), args, 2);
        }
        return result;
      }
      // (lambda (x : A) body) or (λ x body)
      if (head->type == AST_SYMBOL &&
          (strcmp(head->symbol, "lambda") == 0 ||
           strcmp(head->symbol, "λ") == 0) &&
          ast->list.count >= 3) {
        const char *param = "_";
        Term *dom = term_hole();
        AST *param_ast = ast->list.items[1];
        if (param_ast->type == AST_SYMBOL) {
          param = param_ast->symbol;
        } else if (param_ast->type == AST_LIST && param_ast->list.count == 3) {
          /* (x : T) */
          if (param_ast->list.items[0]->type == AST_SYMBOL)
            param = param_ast->list.items[0]->symbol;
          dom = dep_term_of_ast(ctx, param_ast->list.items[2]);
        }
        Term *body = dep_term_of_ast(ctx, ast->list.items[ast->list.count - 1]);
        return term_lam(param, dom, body);
      }
      // (succ n)
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "succ") == 0 &&
          ast->list.count == 2)
        return term_succ(dep_term_of_ast(ctx, ast->list.items[1]));
      // (let [x : T = val] body) — simplified form
      if (head->type == AST_SYMBOL && strcmp(head->symbol, "let") == 0 &&
          ast->list.count == 4)
        return term_let(ast->list.items[1]->type == AST_SYMBOL
                            ? ast->list.items[1]->symbol
                            : "_",
                        term_hole(), dep_term_of_ast(ctx, ast->list.items[2]),
                        dep_term_of_ast(ctx, ast->list.items[3]));
      /* Postfix tuple index:
       *
       *   pair[0]  -> fst(pair)
       *   pair[1]  -> snd(pair)
       *
       * The reader currently represents postfix index as the same
       * list shape as a normal call, but it preserves source columns:
       * the list column is the '[' column, which is also the receiver's
       * end_column. Use that to avoid changing normal calls like
       * (f 0).
       */
      bool receiver_is_product = head->inferred_type &&
                                 head->inferred_type->kind == TYPE_LIST &&
                                 head->inferred_type->list_count > 1;
      if (receiver_is_product && ast->list.count == 2 &&
          dep_ast_was_postfix_index(ast, head)) {
        int index_value = -1;
        if (dep_ast_numeric_index(ast->list.items[1], &index_value)) {
          Term *receiver = dep_term_of_ast(ctx, head);
          if (index_value == 0)
            return term_fst(receiver);
          if (index_value == 1)
            return term_snd(receiver);
        }
      }

      /* Tuple value:
       *
       *   (x, y)  -> TERM_PAIR(x, y)
       *
       * The reader represents tuple syntax as a list containing a comma
       * symbol. Lower it here before the generic function application
       * path, otherwise (x, y) looks like a call whose head is x.
       */
      {
        size_t comma_idx = 0;
        bool is_tuple_value = false;

        for (size_t i = 0; i < ast->list.count; i++) {
          AST *item = ast->list.items[i];
          if (item && item->type == AST_SYMBOL && item->symbol &&
              strcmp(item->symbol, ",") == 0) {
            comma_idx = i;
            is_tuple_value = true;
            break;
          }
        }

        if (is_tuple_value && comma_idx > 0 &&
            comma_idx + 1 < ast->list.count) {
          AST *lhs_ast = NULL;
          AST *rhs_ast = NULL;

          if (comma_idx == 1) {
            lhs_ast = ast->list.items[0];
          } else {
            lhs_ast = ast_new_list();
            lhs_ast->line = ast->line;
            lhs_ast->column = ast->column;
            for (size_t i = 0; i < comma_idx; i++)
              ast_list_append(lhs_ast, ast_clone(ast->list.items[i]));
          }

          if (ast->list.count - comma_idx - 1 == 1) {
            rhs_ast = ast->list.items[comma_idx + 1];
          } else {
            rhs_ast = ast_new_list();
            rhs_ast->line = ast->list.items[comma_idx + 1]->line;
            rhs_ast->column = ast->list.items[comma_idx + 1]->column;
            for (size_t i = comma_idx + 1; i < ast->list.count; i++)
              ast_list_append(rhs_ast, ast_clone(ast->list.items[i]));
          }

          return term_pair(dep_term_of_ast(ctx, lhs_ast),
                           dep_term_of_ast(ctx, rhs_ast), NULL);
        }
      }

      /* An immediately applied unannotated lambda is a local binding.
       * Infer its value before checking branch-local narrowing; inferring
       * the lambda first can constrain an optional to its payload type. */
      if (head->type == AST_LAMBDA && ast->list.count == 2 &&
          head->lambda.param_count == 1 && !head->lambda.params[0].type_name &&
          head->lambda.params[0].name && !head->lambda.return_type &&
          !head->lambda.pattern_match_expression) {
        const char *name = head->lambda.params[0].name;
        Term *value = dep_term_of_ast(ctx, ast->list.items[1]);
        bool binds_name = strcmp(name, "_") != 0;
        if (binds_name)
          dep_ctx_push(ctx, name, NULL);
        Term *body = dep_term_of_ast(ctx, head->lambda.body);
        if (binds_name)
          dep_ctx_pop(ctx);
        return term_let(name, term_hole(), value, body);
      }
      // Function application: (f a1 a2 ... an)
      Term *fn = dep_term_of_ast(ctx, head);
      Term **args = malloc(sizeof(Term *) * (ast->list.count - 1));
      for (size_t i = 1; i < ast->list.count; i++)
        args[i - 1] = dep_term_of_ast(ctx, ast->list.items[i]);
      return term_app(fn, args, (int)(ast->list.count - 1));
    }
  case AST_ARRAY: {
    // Empty array
    if (ast->array.element_count == 0) {
      return term_app1(term_fvar("Nil"), term_hole());
    }
    // Desugar [a, b, c] into Cons a (Cons b (Cons c Nil))
    Term *result = term_app1(term_fvar("Nil"), term_hole());
    for (int i = (int)ast->array.element_count - 1; i >= 0; i--) {
      Term *elem = dep_term_of_ast(ctx, ast->array.elements[i]);
      Term **args = malloc(sizeof(Term *) * 2);
      args[0] = elem;
      args[1] = result;
      result = term_app(term_fvar("Cons"), args, 2);
    }
    return result;
  }
  case AST_LAMBDA: {
    if (ast->lambda.hidden_index_count > 0 && getenv("MONAD_DEP_DEBUG")) {
      fprintf(stderr, "[dep-hidden-lambda] line=%d hidden=%d return=%s\n",
              ast->line, ast->lambda.hidden_index_count,
              ast->lambda.return_type ? ast->lambda.return_type : "(none)");
      for (int i = 0; i < ast->lambda.param_count; i++)
        fprintf(stderr, "[dep-hidden-lambda] param%d=%s:%s\n", i,
                ast->lambda.params[i].name ? ast->lambda.params[i].name : "_",
                ast->lambda.params[i].type_name
                    ? ast->lambda.params[i].type_name
                    : "(inferred)");
    }
    /* Pattern clauses keep their source matrix for coverage and dependent
     * checking.  The erased decision tree cannot express branch refinement. */
    bool pattern_match_body = !ast->lambda.pattern_match_expression &&
                              ast->lambda.pattern_match &&
                              ast->lambda.pattern_match->type == AST_PMATCH;
    int translated_binders = 0;
    if (!pattern_match_body) {
      for (int i = 0; i < ast->lambda.param_count; i++) {
        const char *name = ast->lambda.params[i].name;
        if (name && strcmp(name, "_") != 0) {
          dep_ctx_push(ctx, name, NULL);
          translated_binders++;
        }
      }
    }
    Term *body = pattern_match_body ? term_hole()
                                    : dep_term_of_ast(ctx, ast->lambda.body);
    if (pattern_match_body) {
      body->source_ast = ast;
      body->line = ast->line;
      body->col = ast->column;
    }
    while (translated_binders-- > 0)
      dep_ctx_pop(ctx);
    Term *ty = NULL;
    DepTypeVarMap *implicit_type_vars = NULL;
    int param_count = ast->lambda.param_count;
    Term **domains =
        param_count > 0 ? calloc((size_t)param_count, sizeof(*domains)) : NULL;
    if (param_count > 0 && !domains) {
      term_free(body);
      dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                       ast->column,
                       "out of memory elaborating dependent lambda binders");
      return NULL;
    }
    for (int i = 0; i < param_count; i++) {
      ASTParam *p = &ast->lambda.params[i];
      domains[i] = term_hole();
      if (p->type_name) {
        char *tname = dep_type_parse_source(p->type_name);
        if (ctx->diagnostic_policy.format != MON_DIAGNOSTIC_FORMAT_JSON &&
            getenv("MONAD_DEP_DEBUG"))
          fprintf(stderr, "[dep-lambda-param] name=%s type='%s'\n",
                  p->name ? p->name : "_", tname ? tname : "<null>");
        AST *ty_ast = dep_type_mentions_dependent_family(ctx, tname) ||
                              dep_type_mentions_parameterized_alias(tname)
                          ? dep_parse_type_text(tname)
                          : parse(tname);
        if (ty_ast) {
          Term *domain = dep_term_of_type_ast_scoped_depth(
              ctx, ty_ast, &implicit_type_vars, i);
          if (domain) {
            term_free(domains[i]);
            domains[i] = domain;
          }
        }
        free(tname);
      }
      if (p->name && strcmp(p->name, "_") != 0) {
        DepTypeVarMap *binding =
            dep_type_var_map_bind_term(&implicit_type_vars, p->name, i, false);
        if (!binding) {
          for (int j = 0; j <= i; j++)
            term_free(domains[j]);
          free(domains);
          dep_type_var_map_free(implicit_type_vars);
          term_free(body);
          dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                           ast->column,
                           "out of memory tracking dependent lambda binders");
          return NULL;
        }
        binding->term_type = term_clone(domains[i]);
        if (!binding->term_type) {
          for (int j = 0; j <= i; j++)
            term_free(domains[j]);
          free(domains);
          dep_type_var_map_free(implicit_type_vars);
          term_free(body);
          dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                           ast->column,
                           "out of memory recording dependent lambda types");
          return NULL;
        }
      }
    }

    if (ast->lambda.return_type) {
      char *rname = dep_type_parse_source(ast->lambda.return_type);

      AST *ret_ast = (dep_type_mentions_dependent_family(ctx, rname) ||
                      dep_type_mentions_parameterized_alias(rname))
                         ? dep_parse_type_text(rname)
                         : parse(rname);
      if (ret_ast) {
        ty = dep_term_of_type_ast_scoped_depth(
            ctx, ret_ast, &implicit_type_vars, ast->lambda.param_count);
        /* Intentional leak to prevent UAF in HM phase */
      }
      free(rname);
    }

    for (int i = param_count - 1; i >= 0; i--) {
      ASTParam *p = &ast->lambda.params[i];
      Term *dom = domains[i];
      domains[i] = NULL;
      body = term_lam(p->name, term_clone(dom), body);
      body->source_ast = ast;
      body->line = ast->line;
      body->col = ast->column;
      if (ty) {
        Implicitness implicit =
            p->is_implicit || i < ast->lambda.hidden_index_count
                ? IMPLICIT_IMPLICIT
                : IMPLICIT_EXPLICIT;
        ty = term_pi(p->name, dom, ty, implicit);
      } else {
        term_free(dom);
      }
    }
    free(domains);
    dep_type_var_map_free(implicit_type_vars);

    if (ty) {
      return term_ann(body, ty);
    }
    return body;
  }
  case AST_TESTS:
  case AST_DATA:
  case AST_CLASS:
  case AST_INSTANCE:
  case AST_LAYOUT:
    /* Bypass top-level definitions that the dependent checker doesn't fully
     * intercept yet */
    return term_fvar("True");
  case AST_ASM:
    /* asm blocks are opaque to the type checker — trust the declared signature.
     * term_hole() defers to whatever type is expected (check position: always
     * OK, infer position: mints a fresh meta). This is the correct "trust the
     * sig" semantics. */
    return term_hole();
  default:
    return term_hole();
  }
}

Term *dep_term_of_ast(DepCtx *ctx, AST *ast) {
  Term *t = dep_term_of_ast_internal(ctx, ast);
  if (t) {
    t->source_ast = ast;
    if (ast) {
      t->line = ast->line;
      t->col = ast->column;
    }
  }
  return t;
}

static bool dep_type_ast_append_text(const AST *ast, char *buffer,
                                     size_t capacity, size_t *length) {
  if (!ast || !buffer || !length)
    return false;
  if (ast->type == AST_NUMBER) {
    char number[64];
    const char *text = ast->literal_str;
    if (!text) {
      int written = snprintf(number, sizeof(number), "%.17g", ast->number);
      if (written < 0 || (size_t)written >= sizeof(number))
        return false;
      text = number;
    }
    size_t text_length = strlen(text);
    if (*length + text_length + 1 >= capacity)
      return false;
    memcpy(buffer + *length, text, text_length);
    *length += text_length;
    buffer[*length] = '\0';
    return true;
  }
  if (ast->type == AST_SYMBOL && ast->symbol) {
    size_t text_length = strlen(ast->symbol);
    if (*length + text_length + 1 >= capacity)
      return false;
    memcpy(buffer + *length, ast->symbol, text_length);
    *length += text_length;
    buffer[*length] = '\0';
    return true;
  }
  if (ast->type != AST_LIST)
    return false;
  if (*length + 2 >= capacity)
    return false;
  buffer[(*length)++] = '(';
  buffer[*length] = '\0';
  for (size_t i = 0; i < ast->list.count; i++) {
    if (i > 0) {
      if (*length + 2 >= capacity)
        return false;
      buffer[(*length)++] = ' ';
      buffer[*length] = '\0';
    }
    if (!dep_type_ast_append_text(ast->list.items[i], buffer, capacity, length))
      return false;
  }
  if (*length + 2 >= capacity)
    return false;
  buffer[(*length)++] = ')';
  buffer[*length] = '\0';
  return true;
}

static AST *dep_annotation_dependent_type_ast(DepCtx *ctx,
                                              const AST *annotation) {
  if (!ctx || !annotation || annotation->type != AST_LIST)
    return NULL;

  for (size_t i = 0; i + 1 < annotation->list.count; i++) {
    AST *separator = annotation->list.items[i];
    if (!separator || separator->type != AST_SYMBOL || !separator->symbol ||
        strcmp(separator->symbol, "::") != 0)
      continue;

    char source[4096] = {0};
    size_t length = 0;
    for (size_t j = i + 1; j < annotation->list.count; j++) {
      if (j > i + 1) {
        if (length + 1 >= sizeof(source))
          return NULL;
        source[length++] = ' ';
        source[length] = '\0';
      }
      if (!dep_type_ast_append_text(annotation->list.items[j], source,
                                    sizeof(source), &length))
        return NULL;
    }
    char *expanded = reader_type_syntax_expand(source);
    const char *type_source = expanded ? expanded : source;
    if (!dep_type_mentions_dependent_family(ctx, type_source) &&
        !dep_type_mentions_parameterized_alias(type_source) &&
        !dep_type_is_bare_sort(type_source)) {
      free(expanded);
      return NULL;
    }
    char grouped[4099];
    int written = snprintf(grouped, sizeof(grouped), "(%s)", type_source);
    if (written < 0 || (size_t)written >= sizeof(grouped)) {
      free(expanded);
      return NULL;
    }
    AST *type_ast = parse_type_ast(grouped);
    free(expanded);
    if (type_ast) {
      type_ast->line = annotation->list.items[i + 1]->line;
      type_ast->column = annotation->list.items[i + 1]->column;
    }
    return type_ast;
  }
  return NULL;
}

static int dep_type_variable_meta_with_type(DepCtx *ctx, const char *name,
                                            DepTypeVarMap **type_vars,
                                            Value *meta_type) {
  if (type_vars) {
    for (DepTypeVarMap *entry = *type_vars; entry; entry = entry->next)
      if (!entry->is_term_binder && strcmp(entry->name, name) == 0)
        return entry->meta_id;
    DepTypeVarMap *entry = calloc(1, sizeof(*entry));
    if (!entry)
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory tracking dependent type variables");
    entry->name = strdup(name);
    if (!entry->name) {
      free(entry);
      READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, 1, 1,
                      "out of memory tracking dependent type variables");
    }
    entry->meta_id =
        dep_meta_fresh(ctx, meta_type ? meta_type : val_universe_n(0), name);
    entry->next = *type_vars;
    *type_vars = entry;
    return entry->meta_id;
  }
  return dep_meta_fresh(ctx, meta_type ? meta_type : val_universe_n(0), name);
}

static int dep_type_variable_meta(DepCtx *ctx, const char *name,
                                  DepTypeVarMap **type_vars) {
  return dep_type_variable_meta_with_type(ctx, name, type_vars, NULL);
}

static Value *dep_type_constructor_kind(DepCtx *ctx, int arity) {
  Term *kind = term_type_n(0);
  for (int i = 0; i < arity; i++)
    kind = term_pi("_", term_type_n(0), kind, IMPLICIT_EXPLICIT);
  return dep_eval(kind, ctx->env, ctx->mctx);
}

void dep_register_type_constructor(DepCtx *ctx, const char *name, int arity) {
  if (!ctx || !name || arity < 0)
    return;

  char internal_name[320];
  snprintf(internal_name, sizeof(internal_name), "__type_%s", name);
  dep_env_declare(ctx->globals, internal_name,
                  dep_type_constructor_kind(ctx, arity));
}

void dep_register_type_constructor_with_result_kind(DepCtx *ctx,
                                                    const char *name, int arity,
                                                    const char *result_kind) {
  if (!ctx || !name || arity < 0)
    return;
  if (!result_kind || !result_kind[0]) {
    dep_register_type_constructor(ctx, name, arity);
    return;
  }

  AST *kind_ast = dep_parse_type_text(result_kind);
  Term *kind_term =
      kind_ast ? dep_term_of_type_ast(ctx, kind_ast) : term_type_n(0);
  for (int i = 0; i < arity; i++)
    kind_term = term_pi("_", term_type_n(0), kind_term, IMPLICIT_EXPLICIT);

  char internal_name[256];
  snprintf(internal_name, sizeof(internal_name), "__type_%s", name);
  EvalEnv *empty_env = eval_env_empty();
  Value *kind = dep_eval(kind_term, empty_env, ctx->mctx);
  eval_env_free(empty_env);
  dep_env_declare(ctx->globals, internal_name, kind);
  /* Keep kind_ast and kind_term alive: evaluated Pi closures retain them. */
}

static void dep_type_var_map_free(DepTypeVarMap *type_vars) {
  while (type_vars) {
    DepTypeVarMap *next = type_vars->next;
    free(type_vars->name);
    term_free(type_vars->term_type);
    free(type_vars);
    type_vars = next;
  }
}

static Term *dep_generalize_type_signature(DepCtx *ctx, Term *signature,
                                           DepTypeVarMap *type_vars) {
  int count = 0;
  for (DepTypeVarMap *entry = type_vars; entry; entry = entry->next) {
    if (getenv("MONAD_DEP_DEBUG") && entry->name &&
        strcmp(entry->name, "expression") == 0) {
      MetaEntry *debug_meta = !entry->is_term_binder
                                  ? meta_lookup(ctx->mctx, entry->meta_id)
                                  : NULL;
      fprintf(stderr,
              "[dep-generalize-expression] term=%d context=%d meta=%d "
              "state=%d\n",
              entry->is_term_binder, entry->is_context_binder, entry->meta_id,
              debug_meta ? (int)debug_meta->state : -1);
    }
    MetaEntry *meta =
        !entry->is_term_binder ? meta_lookup(ctx->mctx, entry->meta_id) : NULL;
    if (meta && meta->state == META_UNSOLVED)
      count++;
  }
  if (!count)
    return signature;

  int *meta_ids = calloc((size_t)count, sizeof(*meta_ids));
  const char **names = calloc((size_t)count, sizeof(*names));
  Term **domains = calloc((size_t)count, sizeof(*domains));
  int *order = calloc((size_t)count, sizeof(*order));
  bool *ordered = calloc((size_t)count, sizeof(*ordered));
  if (!meta_ids || !names || !domains || !order || !ordered)
    goto failure;

  int next = 0;
  for (DepTypeVarMap *entry = type_vars; entry; entry = entry->next) {
    MetaEntry *meta =
        !entry->is_term_binder ? meta_lookup(ctx->mctx, entry->meta_id) : NULL;
    if (!meta || meta->state != META_UNSOLVED)
      continue;
    meta_ids[next] = entry->meta_id;
    names[next] = entry->name;
    domains[next] = dep_quote(meta->type, 0, ctx->mctx);
    if (!domains[next] || term_has_free_bvar(domains[next], 0))
      goto failure;
    next++;
  }

  for (int position = 0; position < count; position++) {
    int selected = -1;
    for (int candidate = 0; candidate < count; candidate++) {
      if (ordered[candidate])
        continue;
      bool dependencies_ready = true;
      for (int dependency = 0; dependency < count; dependency++)
        if (!ordered[dependency] &&
            term_occurs_meta(meta_ids[dependency], domains[candidate])) {
          dependencies_ready = false;
          break;
        }
      if (dependencies_ready) {
        selected = candidate;
        break;
      }
    }
    if (selected < 0)
      goto failure;
    ordered[selected] = true;
    order[position] = selected;
  }

  int *ordered_meta_ids = calloc((size_t)count, sizeof(*ordered_meta_ids));
  if (!ordered_meta_ids)
    goto failure;
  for (int i = 0; i < count; i++)
    ordered_meta_ids[i] = meta_ids[order[i]];
  Term *generalized =
      dep_abstract_type_metas(signature, ordered_meta_ids, count, 0);
  if (!generalized) {
    free(ordered_meta_ids);
    goto failure;
  }
  for (int i = count - 1; i >= 0; i--) {
    int source_index = order[i];
    Term *domain =
        dep_abstract_type_metas(domains[source_index], ordered_meta_ids, i, 0);
    if (!domain) {
      term_free(generalized);
      free(ordered_meta_ids);
      goto failure;
    }
    generalized =
        term_pi(names[source_index], domain, generalized, IMPLICIT_IMPLICIT);
  }
  free(ordered_meta_ids);
  term_free(signature);
  for (int i = 0; i < count; i++)
    term_free(domains[i]);
  free(meta_ids);
  free(names);
  free(domains);
  free(order);
  free(ordered);
  return generalized;

failure:
  if (domains)
    for (int i = 0; i < count; i++)
      term_free(domains[i]);
  free(meta_ids);
  free(names);
  free(domains);
  free(order);
  free(ordered);
  return signature;
}

static DepTypeVarMap *dep_type_var_map_bind_term(DepTypeVarMap **type_vars,
                                                 const char *name,
                                                 int binder_depth,
                                                 bool is_level_binder) {
  if (!type_vars || !name)
    return NULL;
  DepTypeVarMap *entry = calloc(1, sizeof(*entry));
  if (!entry)
    return NULL;
  entry->name = strdup(name);
  if (!entry->name) {
    free(entry);
    return NULL;
  }
  entry->is_term_binder = true;
  entry->binder_depth = binder_depth;
  entry->is_level_binder = is_level_binder;
  entry->next = *type_vars;
  *type_vars = entry;
  return entry;
}

static DepTypeVarMap *dep_type_var_map_bind_context(DepTypeVarMap **type_vars,
                                                    const char *name,
                                                    bool is_level_binder,
                                                    int level_id) {
  DepTypeVarMap *entry =
      dep_type_var_map_bind_term(type_vars, name, -1, is_level_binder);
  if (entry) {
    entry->is_context_binder = true;
    entry->level_id = level_id;
  }
  return entry;
}

static bool dep_ast_is_level_type(AST *ast) {
  if (!ast)
    return false;
  if (ast->type == AST_LIST && ast->list.count == 1)
    return dep_ast_is_level_type(ast->list.items[0]);
  return ast->type == AST_SYMBOL && ast->symbol &&
         strcmp(ast->symbol, "Level") == 0;
}

static bool dep_type_symbol_starts_greek_uppercase(const char *symbol) {
  if (!symbol || !symbol[0])
    return false;
  const unsigned char *bytes = (const unsigned char *)symbol;
  /* Dependent signatures use Greek capitals such as Γ, Δ, and Σ for
   * implicit type variables. The lexer preserves their UTF-8 bytes, so
   * classify the basic Greek uppercase block without depending on the
   * process locale or changing it globally. */
  return bytes[0] == 0xce && bytes[1] >= 0x91 && bytes[1] <= 0xab;
}

static bool dep_type_symbol_starts_uppercase(const char *symbol) {
  if (!symbol || !symbol[0])
    return false;
  const unsigned char first = (const unsigned char)symbol[0];
  return (first >= 'A' && first <= 'Z') ||
         dep_type_symbol_starts_greek_uppercase(symbol);
}

static bool dep_is_implicit_type_variable_name(const char *name) {
  if (!name || !*name)
    return false;
  unsigned char first = (unsigned char)name[0];
  if ((first >= 'a' && first <= 'z') ||
      dep_type_symbol_starts_greek_uppercase(name))
    return true;
  /* Core universe parameters use U+2113 SCRIPT SMALL L, including names
   * such as ℓₚ. Treat those like lowercase type variables; uppercase
   * mathematical type constructors remain ordinary global names. */
  static const unsigned char script_small_l[] = {0xE2, 0x84, 0x93};
  return strncmp(name, (const char *)script_small_l, sizeof(script_small_l)) ==
         0;
}

static bool dep_is_universe_level_variable_name(const char *name) {
  static const unsigned char script_small_l[] = {0xE2, 0x84, 0x93};
  return name && strncmp(name, (const char *)script_small_l,
                         sizeof(script_small_l)) == 0;
}

static Level *dep_level_of_ast(DepCtx *ctx, AST *ast, DepTypeVarMap **type_vars,
                               int binder_depth) {
  if (!ast)
    return NULL;
  int natural_literal = -1;
  if (dep_ast_numeric_index(ast, &natural_literal) && natural_literal >= 0)
    return level_const(natural_literal);
  if (ast->type == AST_SYMBOL) {
    for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL; entry;
         entry = entry->next) {
      if (strcmp(entry->name, ast->symbol) != 0)
        continue;
      if (entry->is_level_meta)
        return level_meta(entry->meta_id);
      if (!entry->is_level_binder)
        return NULL;
      if (entry->is_context_binder)
        return level_var(entry->level_id);
      int level_id = binder_depth - entry->binder_depth - 1;
      return level_id >= 0 ? level_var(level_id) : NULL;
    }
    if (strcmp(ast->symbol, "lzero") == 0)
      return level_const(0);
    return NULL;
  }
  if (ast->type != AST_LIST)
    return NULL;
  if (ast->list.count == 1)
    return dep_level_of_ast(ctx, ast->list.items[0], type_vars, binder_depth);
  if (ast->list.count == 2 && ast->list.items[0] &&
      ast->list.items[0]->type == AST_SYMBOL && ast->list.items[0]->symbol &&
      strcmp(ast->list.items[0]->symbol, "lsuc") == 0) {
    Level *base =
        dep_level_of_ast(ctx, ast->list.items[1], type_vars, binder_depth);
    return base ? level_succ(base) : NULL;
  }
  if (ast->list.count == 3) {
    AST *left_ast = NULL;
    AST *right_ast = NULL;
    if (ast->list.items[0] && ast->list.items[0]->type == AST_SYMBOL &&
        ast->list.items[0]->symbol &&
        (strcmp(ast->list.items[0]->symbol, "_⊔_") == 0 ||
         strcmp(ast->list.items[0]->symbol, "⊔") == 0)) {
      left_ast = ast->list.items[1];
      right_ast = ast->list.items[2];
    } else if (ast->list.items[1] && ast->list.items[1]->type == AST_SYMBOL &&
               ast->list.items[1]->symbol &&
               strcmp(ast->list.items[1]->symbol, "⊔") == 0) {
      left_ast = ast->list.items[0];
      right_ast = ast->list.items[2];
    }
    if (left_ast) {
      Level *left = dep_level_of_ast(ctx, left_ast, type_vars, binder_depth);
      Level *right = dep_level_of_ast(ctx, right_ast, type_vars, binder_depth);
      if (left && right)
        return level_max(left, right);
      level_free(left);
      level_free(right);
      return NULL;
    }
  }
  (void)ctx;
  return NULL;
}

static Level *dep_implicit_level_of_ast(DepCtx *ctx, AST *ast,
                                        DepTypeVarMap **type_vars) {
  while (ast && ast->type == AST_LIST && ast->list.count == 1)
    ast = ast->list.items[0];
  if (!ctx || !ast || ast->type != AST_SYMBOL ||
      !dep_is_universe_level_variable_name(ast->symbol))
    return NULL;

  for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL; entry;
       entry = entry->next) {
    if (strcmp(entry->name, ast->symbol) != 0)
      continue;
    if (entry->is_level_meta)
      return level_meta(entry->meta_id);
    if (entry->is_term_binder || entry->is_context_binder ||
        entry->is_level_binder)
      return NULL;

    MetaEntry *meta = meta_lookup(ctx->mctx, entry->meta_id);
    if (!meta || meta->state != META_UNSOLVED)
      return NULL;
    meta->type = val_level_univ();
    entry->is_level_binder = true;
    entry->is_level_meta = true;
    return level_meta(entry->meta_id);
  }

  int id = dep_meta_fresh(ctx, val_level_univ(), ast->symbol);
  if (type_vars) {
    DepTypeVarMap *entry = calloc(1, sizeof(*entry));
    if (!entry)
      return NULL;
    entry->name = strdup(ast->symbol);
    if (!entry->name) {
      free(entry);
      return NULL;
    }
    entry->meta_id = id;
    entry->is_level_binder = true;
    entry->is_level_meta = true;
    entry->next = *type_vars;
    *type_vars = entry;
  }
  return level_meta(id);
}

static void dep_type_var_map_unbind_term(DepTypeVarMap **type_vars,
                                         DepTypeVarMap *binding) {
  if (!type_vars || !binding)
    return;
  DepTypeVarMap **link = type_vars;
  while (*link && *link != binding)
    link = &(*link)->next;
  if (*link == binding) {
    *link = binding->next;
    free(binding->name);
    term_free(binding->term_type);
    free(binding);
  }
}

static void dep_term_clear_source_asts(Term *term) {
  if (!term)
    return;
  term->source_ast = NULL;
  dep_term_clear_source_asts(term->binder_dom);
  dep_term_clear_source_asts(term->binder_body);
  dep_term_clear_source_asts(term->let_type);
  dep_term_clear_source_asts(term->let_val);
  dep_term_clear_source_asts(term->app_fn);
  if (term->app_args)
    for (int i = 0; i < term->app_argc; i++)
      dep_term_clear_source_asts(term->app_args[i]);
  dep_term_clear_source_asts(term->pair_fst);
  dep_term_clear_source_asts(term->pair_snd);
  dep_term_clear_source_asts(term->pair_type);
  dep_term_clear_source_asts(term->eq_lhs);
  dep_term_clear_source_asts(term->eq_rhs);
  dep_term_clear_source_asts(term->eq_type);
  dep_term_clear_source_asts(term->refl_val);
  dep_term_clear_source_asts(term->subst_proof);
  dep_term_clear_source_asts(term->subst_motive);
  dep_term_clear_source_asts(term->subst_base);
  dep_term_clear_source_asts(term->succ_pred);
  dep_term_clear_source_asts(term->if_cond);
  dep_term_clear_source_asts(term->if_then);
  dep_term_clear_source_asts(term->if_else);
  dep_term_clear_source_asts(term->nelim_motive);
  dep_term_clear_source_asts(term->nelim_zero);
  dep_term_clear_source_asts(term->nelim_succ);
  dep_term_clear_source_asts(term->nelim_arg);
  dep_term_clear_source_asts(term->ann_term);
  dep_term_clear_source_asts(term->ann_type);
}

static Term *dep_term_of_type_ast_scoped_depth_expected(
    DepCtx *ctx, AST *ast, DepTypeVarMap **type_vars, int binder_depth,
    Value *expected_type) {
  static MONAD_THREAD_LOCAL int alias_expansion_depth;
  if (!ast)
    return term_meta(dep_meta_fresh(ctx, val_universe_n(0), "?ty"));

  if (ast->type == AST_LIST && ast->list.count == 1 && ast->list.items[0])
    return dep_term_of_type_ast_scoped_depth_expected(
        ctx, ast->list.items[0], type_vars, binder_depth, expected_type);

  if (ast->type == AST_LIST && ast->list.count > 1) {
    char source[4096] = {0};
    size_t length = 0;
    bool valid = true;
    bool has_top_level_arrow = false;
    for (size_t i = 0; i < ast->list.count; i++) {
      AST *item = ast->list.items[i];
      if (item && item->type == AST_SYMBOL && item->symbol &&
          (strcmp(item->symbol, "->") == 0 || strcmp(item->symbol, "→") == 0))
        has_top_level_arrow = true;
      if (i) {
        if (length + 1 >= sizeof(source)) {
          valid = false;
          break;
        }
        source[length++] = ' ';
        source[length] = '\0';
      }
      if (!dep_type_ast_append_text(ast->list.items[i], source, sizeof(source),
                                    &length)) {
        valid = false;
        break;
      }
    }
    /* Expand aliases on application forms, not across a function-type
     * boundary. Expanding `List Char → String` as one application rewrites
     * the arrow inside the List argument, turning the domain into
     * `List (Char → String)` instead of `(List Char) → String`. The recursive
     * arrow conversion below expands each domain/codomain application in its
     * own context. */
    char *expanded = valid && !has_top_level_arrow
                         ? type_alias_expand_application(source)
                         : NULL;
    if (expanded) {
      if (alias_expansion_depth >= 64) {
        free(expanded);
        dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                         ast->line, ast->column,
                         "type alias expansion exceeds 64 nested aliases");
        return NULL;
      }
      char grouped[4099];
      int written = snprintf(grouped, sizeof(grouped), "(%s)", expanded);
      free(expanded);
      if (written < 0 || (size_t)written >= sizeof(grouped)) {
        dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                         ast->line, ast->column,
                         "expanded type alias exceeds the type parser limit");
        return NULL;
      }
      AST *expanded_ast = parse(grouped);
      if (!expanded_ast)
        return NULL;
      expanded_ast->line = ast->line;
      expanded_ast->column = ast->column;
      alias_expansion_depth++;
      Term *expanded_term = dep_term_of_type_ast_scoped_depth_expected(
          ctx, expanded_ast, type_vars, binder_depth, expected_type);
      alias_expansion_depth--;
      if (expanded_term) {
        dep_term_clear_source_asts(expanded_term);
        expanded_term->source_ast = ast;
      }
      ast_free(expanded_ast);
      return expanded_term;
    }
    /* `List a` is the builtin collection spelling even when the optional
     * Builtin.List alias module is not imported. Keep dependent and HM
     * annotations on the same collection representation. */
    if (!has_top_level_arrow && ast->list.items[0] &&
        ast->list.items[0]->type == AST_SYMBOL &&
        strcmp(ast->list.items[0]->symbol, "List") == 0) {
      Type *list_type = type_from_name(source);
      if (list_type && list_type->kind == TYPE_COLL)
        return term_embed(list_type);
      type_free(list_type);
    }
  }

  /* Type text is reparsed with one outer grouping pair. If the source type
   * already groups a single expression, the reader's nested-form-list
   * rewrite turns that extra pair into `(list expression)`. In type position
   * this is grouping, not a value-level list constructor. */
  if (ast->type == AST_LIST && ast->list.count == 2 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "list") == 0 &&
      ast->list.items[1]->type == AST_LIST)
    return dep_term_of_type_ast_scoped_depth_expected(
        ctx, ast->list.items[1], type_vars, binder_depth, expected_type);

  int natural_literal = -1;
  if (dep_ast_numeric_index(ast, &natural_literal) && natural_literal >= 0 &&
      dep_env_lookup(ctx->globals, "__type_Nat") &&
      dep_env_lookup(ctx->globals, "__ctor_Z") &&
      dep_env_lookup(ctx->globals, "__ctor_S")) {
    Term *value = term_fvar("__ctor_Z");
    for (int i = 0; i < natural_literal; i++) {
      Term **argument = malloc(sizeof(*argument));
      argument[0] = value;
      value = term_app(term_fvar("__ctor_S"), argument, 1);
    }
    return value;
  }

  Term *res = NULL;

  if (ast->type == AST_SYMBOL) {
    if (strcmp(ast->symbol, "LevelUniv") == 0)
      return term_level_univ();
    if (strcmp(ast->symbol, "Level") == 0)
      return term_fvar("Level");
    if (strcmp(ast->symbol, "Set") == 0 &&
        !dep_env_lookup(ctx->globals, "__type_Set"))
      return term_type_n(0);
    if (strcmp(ast->symbol, "Type") == 0)
      return term_type_n(0);
    for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL; entry;
         entry = entry->next) {
      if (!entry->is_term_binder || entry->is_context_binder || !entry->name ||
          strcmp(entry->name, ast->symbol) != 0)
        continue;
      int index = binder_depth - entry->binder_depth - 1;
      if (index >= 0)
        return term_bvar(index);
      break;
    }
    /* Pointer sugar: *U8 -> Pointer :: U8 */
    if (ast->symbol[0] == '*' &&
        ((ast->symbol[1] >= 'A' && ast->symbol[1] <= 'Z') ||
         (ast->symbol[1] >= 'a' && ast->symbol[1] <= 'z'))) {
      const char *base = ast->symbol + 1;
      while (*base == '*')
        base++;
      Type *g = type_from_name(base);
      if (g)
        return term_embed(type_ptr(g));
      if (base[0] >= 'a' && base[0] <= 'z')
        return term_embed(type_ptr(type_unknown()));
      return term_meta(dep_meta_fresh(ctx, val_universe_n(0), ast->symbol));
    }
    /* Explicit hole in type position: (a) -> (? a) or define f :: ? */
    if (strcmp(ast->symbol, "?") == 0) {
      int id = dep_meta_fresh(ctx, val_universe_n(0), "?");
      Term *t = term_meta(id);
      t->line = ast->line;
      t->col = ast->column;
      return t;
    }
    if (strcmp(ast->symbol, "Fn") == 0) {
      int id = dep_meta_fresh(ctx, val_universe_n(0), "?fn");
      Term *t = term_meta(id);
      t->line = ast->line;
      t->col = ast->column;
      return t;
    }
    if (dep_is_implicit_type_variable_name(ast->symbol)) {
      /* A previously introduced signature type variable keeps its identity
       * when a later term parameter happens to use the same spelling. */
      for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL; entry;
           entry = entry->next)
        if (strcmp(entry->name, ast->symbol) == 0) {
          if (entry->is_term_binder) {
            if (entry->is_context_binder)
              continue;
            int index = binder_depth - entry->binder_depth - 1;
            if (index >= 0)
              return term_bvar(index);
            break;
          }
          return term_meta(entry->meta_id);
        }
      if (dep_env_lookup(ctx->globals, ast->symbol))
        return term_fvar(ast->symbol);
      return term_meta(dep_type_variable_meta_with_type(
          ctx, ast->symbol, type_vars, expected_type));
    }
    if (strcmp(ast->symbol, "List") == 0 || strcmp(ast->symbol, "Coll") == 0) {
      return term_meta(dep_meta_fresh(ctx, val_universe_n(0), "?coll"));
    }
    if (dep_type_symbol_starts_uppercase(ast->symbol)) {
      char type_name[256];
      snprintf(type_name, sizeof(type_name), "__type_%s", ast->symbol);

      if (dep_env_lookup(ctx->globals, type_name)) {
        return term_fvar(type_name);
      }
      if (type_alias_is_registered(ast->symbol)) {
        Type *alias_type = type_from_name(ast->symbol);
        if (alias_type)
          return term_embed(alias_type);
      }
      const char *qualified_separator = strrchr(ast->symbol, '.');
      if (qualified_separator && qualified_separator[1]) {
        const char *short_name = qualified_separator + 1;
        char short_type_name[256];
        snprintf(short_type_name, sizeof(short_type_name), "__type_%s",
                 short_name);
        if (dep_env_lookup(ctx->globals, short_type_name))
          return term_fvar(short_type_name);
        Type *short_ground = type_from_name(short_name);
        if (short_ground)
          return term_embed(short_ground);
      }
      Type *ground = type_from_name(ast->symbol);
      Value *expected =
          expected_type ? dep_force(expected_type, ctx->mctx) : NULL;
      bool type_argument_position = !expected ||
                                    expected->kind == VAL_UNIVERSE ||
                                    expected->kind == VAL_META;
      if (ground && ground->kind == TYPE_VAR && type_argument_position) {
        type_free(ground);
        return term_meta(dep_type_variable_meta(ctx, ast->symbol, type_vars));
      }
      char constructor_name[256];
      snprintf(constructor_name, sizeof(constructor_name), "__ctor_%s",
               ast->symbol);
      if (dep_env_lookup(ctx->globals, constructor_name)) {
        type_free(ground);
        return term_fvar(constructor_name);
      }
      if (ground && ground->kind == TYPE_VAR) {
        type_free(ground);
        return term_meta(dep_type_variable_meta(ctx, ast->symbol, type_vars));
      }
      if (ground)
        return term_embed(ground);
    }
  } else if (ast->type == AST_SET && ast->set.element_count == 1) {
    Term *element = dep_term_of_type_ast_scoped_depth(ctx, ast->set.elements[0],
                                                      type_vars, binder_depth);
    Type *scalar = element && element->kind == TERM_EMBED
                       ? type_clone(element->embed_type)
                       : type_unknown();
    res = term_embed(type_app("Set", scalar));
  } else if (ast->type == AST_ARRAY) {
    if (ast->array.element_count == 3 &&
        ast->array.elements[0]->type == AST_SYMBOL &&
        strcmp(ast->array.elements[0]->symbol, "Fn") == 0 &&
        ast->array.elements[1]->type == AST_SYMBOL &&
        strcmp(ast->array.elements[1]->symbol, "::") == 0) {
      res = dep_term_of_type_ast_scoped_depth(ctx, ast->array.elements[2],
                                              type_vars, binder_depth);
    } else if (ast->array.element_count == 0) {
      res = term_embed(type_arr_fat(type_unknown()));
    } else if (ast->array.element_count == 1) {
      AST *elem_ast = ast->array.elements[0];

      Type *coll = type_coll();

      if (elem_ast->type == AST_SYMBOL && elem_ast->symbol[0] >= 'a' &&
          elem_ast->symbol[0] <= 'z') {
        coll->element_type = type_unknown();
        res = term_embed(coll);
      } else if (elem_ast->type == AST_SYMBOL) {
        Type *elem = type_from_name(elem_ast->symbol);
        coll->element_type = elem ? elem : type_layout_ref(elem_ast->symbol);
        res = term_embed(coll);
      } else {
        Term *elem_term = dep_term_of_type_ast_scoped_depth(
            ctx, elem_ast, type_vars, binder_depth);
        if (elem_term && elem_term->kind == TERM_EMBED &&
            elem_term->embed_type) {
          coll->element_type = type_clone(elem_term->embed_type);
        } else {
          coll->element_type = type_unknown();
        }
        res = term_embed(coll);
      }
    } else {
      char type_buf[512] = {0};

      for (size_t i = 0; i < ast->array.element_count; i++) {
        AST *elem = ast->array.elements[i];
        if (!elem || elem->type != AST_SYMBOL || !elem->symbol) {
          type_buf[0] = '\0';
          break;
        }
        if (type_buf[0]) {
          strncat(type_buf, " ", sizeof(type_buf) - strlen(type_buf) - 1);
        }
        strncat(type_buf, elem->symbol,
                sizeof(type_buf) - strlen(type_buf) - 1);
      }

      Type *coll = type_coll();
      if (type_buf[0]) {
        Type *elem = type_from_name(type_buf);
        coll->element_type = elem ? elem : type_unknown();
      } else {
        coll->element_type = type_unknown();
      }
      res = term_embed(coll);
    }

  } else if (ast->type == AST_LIST) {
    if (ast->list.count == 2 && ast->list.items[0] &&
        ast->list.items[0]->type == AST_SYMBOL && ast->list.items[1]) {
      bool sort_head = strcmp(ast->list.items[0]->symbol, "Sort") == 0;
      bool set_head = strcmp(ast->list.items[0]->symbol, "Set") == 0;
      if (sort_head || set_head) {
        Level *level =
            dep_level_of_ast(ctx, ast->list.items[1], type_vars, binder_depth);
        if (!level && set_head)
          level = dep_implicit_level_of_ast(ctx, ast->list.items[1], type_vars);
        if (level)
          return term_type(level);
        if (sort_head) {
          dep_error_set_id(ctx, MON_DIAG_NON_CONCRETE_UNIVERSE_LEVEL, ast->line,
                           ast->column, "expected a universe level in Sort");
          return NULL;
        }
      }
    }
    bool has_union_operator = false;
    char union_type_text[512] = {0};
    size_t union_type_len = 0;
    for (size_t i = 0; i < ast->list.count; i++) {
      AST *item = ast->list.items[i];
      if (item && item->type == AST_SYMBOL && item->symbol &&
          strcmp(item->symbol, "|") == 0)
        has_union_operator = true;
      if (i > 0) {
        if (union_type_len + 2 >= sizeof(union_type_text)) {
          has_union_operator = false;
          break;
        }
        union_type_text[union_type_len++] = ' ';
        union_type_text[union_type_len] = '\0';
      }
      if (!dep_type_ast_append_text(item, union_type_text,
                                    sizeof(union_type_text), &union_type_len)) {
        has_union_operator = false;
        break;
      }
    }
    if (has_union_operator) {
      Type *union_type = type_from_name(union_type_text);
      if (union_type && (union_type->kind == TYPE_UNION ||
                         union_type->kind == TYPE_INTERSECTION ||
                         union_type->kind == TYPE_OPTIONAL))
        return term_embed(union_type);
      type_free(union_type);
    }

    if (ast->list.count == 2 && ast->list.items[0]->type == AST_SYMBOL &&
        (!strcmp(ast->list.items[0]->symbol, "Int") ||
         !strcmp(ast->list.items[0]->symbol, "Float") ||
         !strcmp(ast->list.items[0]->symbol, "Char") ||
         !strcmp(ast->list.items[0]->symbol, "String"))) {
      Type *cast_type = type_from_name(ast->list.items[0]->symbol);
      if (!cast_type)
        cast_type = type_unknown();
      Term *value = dep_term_of_type_ast_scoped_depth(ctx, ast->list.items[1],
                                                      type_vars, binder_depth);
      res = term_ann(value, term_embed(cast_type));
    }

    /* `()` is the Unit type in annotations.  The empty list-shaped AST
     * must not fall through to the generic type-application path, where it
     * becomes an unconstrained collection (`Coll :: f`). */
    if (ast->list.count == 0) {
      return term_embed(type_unit());
    }
    if (ast->list.count == 2 && ast->list.items[0]->type == AST_SYMBOL &&
        strcmp(ast->list.items[0]->symbol, "*") == 0) {
      Term *pointee = dep_term_of_type_ast_scoped_depth(
          ctx, ast->list.items[1], type_vars, binder_depth);
      if (pointee && pointee->kind == TERM_EMBED && pointee->embed_type)
        res = term_embed(type_ptr(type_clone(pointee->embed_type)));
      else
        res = term_embed(type_ptr(type_unknown()));
    }

    bool is_arrow = false;
    for (size_t i = 0; i < ast->list.count; i++) {
      if (ast->list.items[i]->type == AST_SYMBOL &&
          (strcmp(ast->list.items[i]->symbol, "->") == 0 ||
           strcmp(ast->list.items[i]->symbol, "→") == 0)) {
        is_arrow = true;
        break;
      }
    }
    const DepAdtType *type_operator_family = NULL;
    size_t type_operator_index = 0;
    if (!is_arrow) {
      for (size_t i = 1; i + 1 < ast->list.count; i++) {
        AST *item = ast->list.items[i];
        if (!item || item->type != AST_SYMBOL || !item->symbol)
          continue;
        const DepAdtType *candidate =
            dep_adt_type_lookup_operator(ctx, item->symbol);
        if (!candidate)
          continue;
        if (type_operator_family) {
          type_operator_family = NULL;
          break;
        }
        type_operator_family = candidate;
        type_operator_index = i;
      }
    }
    if (res) {
      /* Prefix pointer sugar was fully elaborated above. */
    } else if (is_arrow) {
      size_t arrow_idx = 0;
      for (size_t i = 0; i < ast->list.count; i++) {
        if (ast->list.items[i]->type == AST_SYMBOL &&
            (strcmp(ast->list.items[i]->symbol, "->") == 0 ||
             strcmp(ast->list.items[i]->symbol, "→") == 0)) {
          arrow_idx = i;
          break;
        }
      }

      AST *lhs_ast = NULL;
      if (arrow_idx == 1) {
        lhs_ast = ast->list.items[0];
      } else if (arrow_idx > 1) {
        lhs_ast = ast_new_list();
        lhs_ast->line = ast->list.items[0]->line;
        lhs_ast->column = ast->list.items[0]->column;
        for (size_t i = 0; i < arrow_idx; i++)
          ast_list_append(lhs_ast, ast_clone(ast->list.items[i]));
      }
      AST *domain_ast = lhs_ast;
      const char *binder_name = NULL;
      bool implicit_binder = false;
      typedef struct {
        const char *name;
        DepTypeVarMap *binding;
        bool implicit;
      } GroupedTypeBinder;
      GroupedTypeBinder *grouped_binders = NULL;
      size_t grouped_binder_count = 0;
      AST *named_binder = lhs_ast;
      if (named_binder && named_binder->type == AST_LIST &&
          named_binder->list.count == 1 &&
          named_binder->list.items[0]->type == AST_JUDGMENT)
        named_binder = named_binder->list.items[0];
      if (getenv("MONAD_DEP_DEBUG") && lhs_ast) {
        fprintf(stderr, "[dep-arrow-lhs] depth=%d lhs-kind=%d", binder_depth,
                (int)lhs_ast->type);
        if (lhs_ast->type == AST_JUDGMENT) {
          AST *expression = lhs_ast->judgment.expression;
          fprintf(stderr, " judgment-expression-kind=%d symbol=%s",
                  expression ? (int)expression->type : -1,
                  expression && expression->type == AST_SYMBOL &&
                          expression->symbol
                      ? expression->symbol
                      : "(none)");
        } else if (lhs_ast->type == AST_LIST) {
          fprintf(stderr, " lhs-count=%zu child-kind=", lhs_ast->list.count);
          if (lhs_ast->list.count)
            fprintf(stderr, "%d", (int)lhs_ast->list.items[0]->type);
          else
            fprintf(stderr, "empty");
        }
        fprintf(stderr, "\n");
      }
      if (named_binder && named_binder->type == AST_JUDGMENT &&
          named_binder->judgment.expression &&
          named_binder->judgment.expression->type == AST_SYMBOL &&
          named_binder->judgment.expression->symbol &&
          (islower(
               (unsigned char)named_binder->judgment.expression->symbol[0]) ||
           (unsigned char)named_binder->judgment.expression->symbol[0] >=
               0x80 ||
           named_binder->judgment.expression->symbol[0] == '_') &&
          named_binder->judgment.claimed_type) {
        binder_name = named_binder->judgment.expression->symbol;
        if (strncmp(binder_name, "__implicit_", 11) == 0) {
          binder_name += 11;
          implicit_binder = true;
        }
        domain_ast = named_binder->judgment.claimed_type;
      } else if (lhs_ast && lhs_ast->type == AST_LIST &&
                 lhs_ast->list.count >= 3 &&
                 lhs_ast->list.items[0]->type == AST_SYMBOL &&
                 lhs_ast->list.items[1]->type == AST_SYMBOL &&
                 strcmp(lhs_ast->list.items[1]->symbol, ":") == 0) {
        binder_name = lhs_ast->list.items[0]->symbol;
        if (strncmp(binder_name, "__implicit_", 11) == 0) {
          binder_name += 11;
          implicit_binder = true;
        }
        if (lhs_ast->list.count == 3) {
          domain_ast = lhs_ast->list.items[2];
        } else {
          domain_ast = ast_new_list();
          if (domain_ast) {
            domain_ast->line = lhs_ast->list.items[2]->line;
            domain_ast->column = lhs_ast->list.items[2]->column;
            for (size_t i = 2; i < lhs_ast->list.count; i++)
              ast_list_append(domain_ast, ast_clone(lhs_ast->list.items[i]));
          }
        }
      } else if (lhs_ast && lhs_ast->type == AST_LIST &&
                 lhs_ast->list.count >= 2) {
        AST *last = lhs_ast->list.items[lhs_ast->list.count - 1];
        AST *last_name = last && last->type == AST_JUDGMENT
                             ? last->judgment.expression
                             : NULL;
        bool grouped_form = last && last->type == AST_JUDGMENT &&
                            last->judgment.claimed_type && last_name &&
                            last_name->type == AST_SYMBOL && last_name->symbol;
        for (size_t i = 0; grouped_form && i + 1 < lhs_ast->list.count; i++)
          grouped_form = lhs_ast->list.items[i] &&
                         lhs_ast->list.items[i]->type == AST_SYMBOL &&
                         lhs_ast->list.items[i]->symbol;
        if (grouped_form) {
          grouped_binder_count = lhs_ast->list.count;
          grouped_binders =
              calloc(grouped_binder_count, sizeof(*grouped_binders));
          if (!grouped_binders)
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                            ast->column,
                            "out of memory tracking grouped dependent binders");
          for (size_t i = 0; i < grouped_binder_count; i++) {
            const char *name = i + 1 < grouped_binder_count
                                   ? lhs_ast->list.items[i]->symbol
                                   : last_name->symbol;
            grouped_binders[i].implicit = strncmp(name, "__implicit_", 11) == 0;
            grouped_binders[i].name =
                grouped_binders[i].implicit ? name + 11 : name;
          }
          domain_ast = last->judgment.claimed_type;
        }
      }
      if (getenv("MONAD_DEP_DEBUG") && lhs_ast && lhs_ast->type == AST_LIST &&
          lhs_ast->list.count > 0 &&
          lhs_ast->list.items[0]->type == AST_SYMBOL &&
          lhs_ast->list.items[0]->symbol &&
          strcmp(lhs_ast->list.items[0]->symbol, "expression") == 0) {
        fprintf(stderr,
                "[dep-arrow-expression] recognized=%s count=%zu "
                "second=%s third-kind=%d depth=%d\n",
                binder_name ? binder_name : "(none)", lhs_ast->list.count,
                lhs_ast->list.count > 1 &&
                        lhs_ast->list.items[1]->type == AST_SYMBOL
                    ? lhs_ast->list.items[1]->symbol
                    : "(not-symbol)",
                lhs_ast->list.count > 2 ? (int)lhs_ast->list.items[2]->type
                                        : -1,
                binder_depth);
      }
      if (getenv("MONAD_DEP_DEBUG") && named_binder &&
          named_binder->type == AST_JUDGMENT &&
          named_binder->judgment.expression &&
          named_binder->judgment.expression->type == AST_SYMBOL &&
          named_binder->judgment.expression->symbol &&
          strcmp(named_binder->judgment.expression->symbol, "expression") ==
              0) {
        fprintf(stderr,
                "[dep-arrow-binder] recognized=%s depth=%d lhs=%d "
                "domain=%d judgment-expression=%s judgment-type=%d\n",
                binder_name ? binder_name : "(none)", binder_depth,
                lhs_ast ? (int)lhs_ast->type : -1,
                domain_ast ? (int)domain_ast->type : -1,
                named_binder->judgment.expression->symbol,
                named_binder->judgment.claimed_type
                    ? (int)named_binder->judgment.claimed_type->type
                    : -1);
      }
      Term *dom =
          domain_ast
              ? dep_term_of_type_ast_scoped_depth(ctx, domain_ast, type_vars,
                                                  binder_depth)
              : term_meta(dep_meta_fresh(ctx, val_universe_n(0), "?dom"));
      /* Intentional leak of lhs_ast to prevent UAF in HM phase */

      AST *rhs_ast = NULL;
      if (ast->list.count - arrow_idx - 1 == 1) {
        rhs_ast = ast->list.items[arrow_idx + 1];
      } else if (ast->list.count - arrow_idx - 1 > 1) {
        rhs_ast = ast_new_list();
        rhs_ast->line = ast->list.items[arrow_idx + 1]->line;
        rhs_ast->column = ast->list.items[arrow_idx + 1]->column;
        for (size_t i = arrow_idx + 1; i < ast->list.count; i++)
          ast_list_append(rhs_ast, ast_clone(ast->list.items[i]));
      }
      DepTypeVarMap *binding = NULL;
      if (grouped_binder_count) {
        for (size_t i = 0; i < grouped_binder_count; i++) {
          grouped_binders[i].binding = dep_type_var_map_bind_term(
              type_vars, grouped_binders[i].name, binder_depth + (int)i,
              dep_ast_is_level_type(domain_ast));
          if (!grouped_binders[i].binding) {
            for (size_t j = i; j > 0; j--)
              dep_type_var_map_unbind_term(type_vars,
                                           grouped_binders[j - 1].binding);
            free(grouped_binders);
            term_free(dom);
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                            ast->column,
                            "out of memory tracking grouped dependent binders");
          }
          grouped_binders[i].binding->term_type = term_clone(dom);
        }
      } else {
        binding = binder_name ? dep_type_var_map_bind_term(
                                    type_vars, binder_name, binder_depth,
                                    dep_ast_is_level_type(domain_ast))
                              : NULL;
      }
      if (binder_name && !binding)
        READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line, ast->column,
                        "out of memory tracking dependent term binders");
      if (binding)
        binding->term_type = term_clone(dom);
      Term *ret =
          rhs_ast
              ? dep_term_of_type_ast_scoped_depth(
                    ctx, rhs_ast, type_vars,
                    binder_depth +
                        (grouped_binder_count ? (int)grouped_binder_count : 1))
              : term_meta(dep_meta_fresh(ctx, val_universe_n(0), "?ret"));
      if (grouped_binder_count) {
        for (size_t i = grouped_binder_count; i > 0; i--)
          dep_type_var_map_unbind_term(type_vars,
                                       grouped_binders[i - 1].binding);
      } else {
        dep_type_var_map_unbind_term(type_vars, binding);
      }
      /* Intentional leak of rhs_ast to prevent UAF in HM phase */

      if (grouped_binder_count) {
        for (size_t i = grouped_binder_count; i > 0; i--) {
          Term *group_domain = term_clone(dom);
          if (!group_domain) {
            term_free(ret);
            term_free(dom);
            free(grouped_binders);
            READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                            ast->column,
                            "out of memory lowering grouped dependent binders");
          }
          size_t binder = i - 1;
          ret = term_pi(grouped_binders[binder].name, group_domain, ret,
                        grouped_binders[binder].implicit ? IMPLICIT_IMPLICIT
                                                         : IMPLICIT_EXPLICIT);
        }
        term_free(dom);
        free(grouped_binders);
        res = ret;
      } else {
        res = term_pi(binder_name ? binder_name : "_", dom, ret,
                      implicit_binder ? IMPLICIT_IMPLICIT : IMPLICIT_EXPLICIT);
      }
    } else if (type_operator_family) {
      AST *lhs_ast = NULL;
      if (type_operator_index == 1) {
        lhs_ast = ast->list.items[0];
      } else {
        lhs_ast = ast_new_list();
        lhs_ast->line = ast->line;
        lhs_ast->column = ast->column;
        for (size_t i = 0; i < type_operator_index; i++)
          ast_list_append(lhs_ast, ast_clone(ast->list.items[i]));
      }

      size_t rhs_start = type_operator_index + 1;
      size_t rhs_count = ast->list.count - rhs_start;
      AST *rhs_ast = NULL;
      if (rhs_count == 1) {
        rhs_ast = ast->list.items[rhs_start];
      } else {
        rhs_ast = ast_new_list();
        rhs_ast->line = ast->list.items[rhs_start]->line;
        rhs_ast->column = ast->list.items[rhs_start]->column;
        for (size_t i = rhs_start; i < ast->list.count; i++)
          ast_list_append(rhs_ast, ast_clone(ast->list.items[i]));
      }

      Term *lhs = dep_term_of_type_ast_scoped_depth(ctx, lhs_ast, type_vars,
                                                    binder_depth);
      Term *rhs = dep_term_of_type_ast_scoped_depth(ctx, rhs_ast, type_vars,
                                                    binder_depth);
      if (lhs && rhs) {
        Term **arguments = malloc(2 * sizeof(*arguments));
        if (!arguments) {
          term_free(lhs);
          term_free(rhs);
          dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                           ast->column,
                           "out of memory elaborating a type operator");
          return NULL;
        }
        arguments[0] = lhs;
        arguments[1] = rhs;
        char internal_name[320];
        snprintf(internal_name, sizeof(internal_name), "__type_%s",
                 type_operator_family->name);
        res = term_app(term_fvar(internal_name), arguments, 2);
      } else {
        term_free(lhs);
        term_free(rhs);
      }
    } else {
      size_t comma_idx = 0;
      bool is_tuple_type = false;

      for (size_t i = 0; i < ast->list.count; i++) {
        AST *item = ast->list.items[i];
        if (item && item->type == AST_SYMBOL && item->symbol &&
            strcmp(item->symbol, ",") == 0) {
          comma_idx = i;
          is_tuple_type = true;
          break;
        }
      }

      if (is_tuple_type && comma_idx > 0 && comma_idx + 1 < ast->list.count) {
        AST *lhs_ast = NULL;
        AST *rhs_ast = NULL;

        if (comma_idx == 1) {
          lhs_ast = ast->list.items[0];
        } else {
          lhs_ast = ast_new_list();
          lhs_ast->line = ast->line;
          lhs_ast->column = ast->column;
          for (size_t i = 0; i < comma_idx; i++)
            ast_list_append(lhs_ast, ast_clone(ast->list.items[i]));
        }

        if (ast->list.count - comma_idx - 1 == 1) {
          rhs_ast = ast->list.items[comma_idx + 1];
        } else {
          rhs_ast = ast_new_list();
          rhs_ast->line = ast->list.items[comma_idx + 1]->line;
          rhs_ast->column = ast->list.items[comma_idx + 1]->column;
          for (size_t i = comma_idx + 1; i < ast->list.count; i++)
            ast_list_append(rhs_ast, ast_clone(ast->list.items[i]));
        }

        Term *dom = dep_term_of_type_ast_scoped_depth(ctx, lhs_ast, type_vars,
                                                      binder_depth);
        Term *cod = dep_term_of_type_ast_scoped_depth(ctx, rhs_ast, type_vars,
                                                      binder_depth);
        res = term_sigma("_", dom, cod);

        /* lhs_ast/rhs_ast may alias ast children, so intentionally
         * do not free them here. This file already uses intentional
         * leaks in type elaboration to avoid closure UAF. */
      } else {
        /* Dependent type application, e.g. Vec (S n) t. Type
         * constructors live under __type_Name; their indices are
         * ordinary terms, not erased HM type arguments. */
        if (ast->list.count > 0 && ast->list.items[0]->type == AST_SYMBOL) {
          const char *head_name = ast->list.items[0]->symbol;
          char internal[256];
          snprintf(internal, sizeof(internal), "__type_%s", head_name);
          DepEnvEntry *family = dep_env_lookup(ctx->globals, internal);
          char constructor_name[256];
          snprintf(constructor_name, sizeof(constructor_name), "__ctor_%s",
                   head_name);
          DepEnvEntry *constructor =
              family ? NULL : dep_env_lookup(ctx->globals, constructor_name);
          bool term_binder_function = false;
          for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL; entry;
               entry = entry->next)
            if (entry->is_term_binder && !entry->is_context_binder &&
                strcmp(entry->name, head_name) == 0) {
              term_binder_function = true;
              break;
            }
          if (getenv("MONAD_DEP_DEBUG") && strcmp(head_name, "Either") == 0) {
            fprintf(stderr,
                    "[dep-type-either] family=%p family-kind=%d ctor=%p "
                    "ctor-kind=%d\n",
                    (void *)family,
                    family && family->type ? (int)family->type->kind : -1,
                    (void *)constructor,
                    constructor && constructor->type
                        ? (int)constructor->type->kind
                        : -1);
            if (family && family->type)
              dep_print_value(family->type, ctx->mctx);
            if (constructor && constructor->type)
              dep_print_value(constructor->type, ctx->mctx);
          }
          if (getenv("MONAD_DEP_DEBUG") && strcmp(head_name, "S") == 0)
            fprintf(stderr,
                    "[dep-type-constructor] S family=%d constructor=%d "
                    "implicit=%d\n",
                    family != NULL, constructor != NULL,
                    head_name[0] >= 'a' && head_name[0] <= 'z' &&
                        !dep_ctx_lookup_local(ctx, head_name) &&
                        !dep_env_lookup(ctx->globals, head_name));
          int argc = (int)ast->list.count - 1;
          bool implicit_constructor =
              !family && !constructor && !term_binder_function &&
              head_name[0] >= 'a' && head_name[0] <= 'z' &&
              !dep_env_lookup(ctx->globals, head_name);
          int implicit_constructor_meta = -1;
          Value *inferred_function_type = NULL;
          if (implicit_constructor) {
            Term *codomain = expected_type ? dep_quote(expected_type,
                                                       binder_depth, ctx->mctx)
                                           : NULL;
            Term **domains =
                argc > 0 ? calloc((size_t)argc, sizeof(*domains)) : NULL;
            bool can_infer_function =
                codomain && domains && !term_has_free_bvar(codomain, 0);
            for (int i = 0; can_infer_function && i < argc; i++) {
              AST *argument = ast->list.items[i + 1];
              while (argument && argument->type == AST_LIST) {
                if (argument->list.count == 1) {
                  argument = argument->list.items[0];
                } else if (argument->list.count == 2 &&
                           argument->list.items[0]->type == AST_SYMBOL &&
                           strcmp(argument->list.items[0]->symbol, "list") ==
                               0) {
                  argument = argument->list.items[1];
                } else {
                  break;
                }
              }
              DepTypeVarMap *argument_binder = NULL;
              if (argument->type == AST_SYMBOL)
                for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL;
                     entry; entry = entry->next)
                  if (entry->is_term_binder && !entry->is_context_binder &&
                      strcmp(entry->name, argument->symbol) == 0) {
                    argument_binder = entry;
                    break;
                  }
              if (!argument_binder || !argument_binder->term_type ||
                  term_has_free_bvar(argument_binder->term_type, 0)) {
                can_infer_function = false;
                break;
              }
              domains[i] = term_clone(argument_binder->term_type);
            }
            if (can_infer_function) {
              Term *function_type = codomain;
              codomain = NULL;
              for (int i = argc - 1; i >= 0; i--) {
                function_type =
                    term_pi("_", domains[i], function_type, IMPLICIT_EXPLICIT);
                domains[i] = NULL;
              }
              EvalEnv *function_type_env = eval_env_empty();
              inferred_function_type =
                  dep_eval(function_type, function_type_env, ctx->mctx);
              eval_env_free(function_type_env);
              implicit_constructor_meta = dep_type_variable_meta_with_type(
                  ctx, head_name, type_vars, inferred_function_type);
              /* The evaluated Pi closures retain function_type. */
            } else {
              Value *kind = dep_type_constructor_kind(ctx, argc);
              implicit_constructor_meta = dep_type_variable_meta_with_type(
                  ctx, head_name, type_vars, kind);
            }
            term_free(codomain);
            if (domains) {
              for (int i = 0; i < argc; i++)
                term_free(domains[i]);
              free(domains);
            }
          }
          Term *fn =
              family        ? term_fvar(internal)
              : constructor ? term_fvar(constructor_name)
              : term_binder_function
                  ? dep_term_of_type_ast_scoped_depth(ctx, ast->list.items[0],
                                                      type_vars, binder_depth)
              : implicit_constructor ? term_meta(implicit_constructor_meta)
                                     : dep_term_of_ast(ctx, ast->list.items[0]);
          Value *function_type =
              family && family->type && family->type->kind == VAL_PI
                  ? family->type
              : constructor && constructor->type &&
                      constructor->type->kind == VAL_PI
                  ? constructor->type
              : implicit_constructor
                  ? inferred_function_type
                        ? inferred_function_type
                        : meta_lookup(ctx->mctx, implicit_constructor_meta)
                              ->type
                  : NULL;
          if (!function_type && !implicit_constructor) {
            DepEnvEntry *global = dep_env_lookup(ctx->globals, head_name);
            if (global && global->type && global->type->kind == VAL_PI)
              function_type = global->type;
          }
          if (argc && function_type) {
            size_t args_capacity = (size_t)argc + 4;
            size_t args_count = 0;
            Term **args = malloc(sizeof(Term *) * args_capacity);
            if (!args) {
              dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                               ast->column,
                               "out of memory elaborating dependent type "
                               "arguments");
              return NULL;
            }
            Value *parameter = function_type;
            for (int i = 0; i < argc; i++) {
              parameter = dep_force(parameter, ctx->mctx);
              while (parameter && parameter->kind == VAL_PI &&
                     parameter->implicit == IMPLICIT_IMPLICIT) {
                Value *implicit_domain =
                    dep_force(parameter->domain, ctx->mctx);
                int implicit_meta =
                    dep_meta_fresh(ctx, implicit_domain, "?implicit");
                /* Keep source applications explicit-only. dep_infer inserts
                 * implicit Pi arguments when it checks the resulting TERM_APP;
                 * these local metas only expose the expected domain while
                 * elaborating the following written argument. */
                parameter = dep_closure_apply(
                    parameter->closure,
                    val_meta(implicit_meta, val_spine_empty()));
                parameter = dep_force(parameter, ctx->mctx);
              }
              if (args_count == args_capacity) {
                size_t grown_capacity = args_capacity * 2;
                Term **grown = realloc(args, sizeof(*args) * grown_capacity);
                if (!grown) {
                  free(args);
                  dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY,
                                   ast->line, ast->column,
                                   "out of memory elaborating dependent type "
                                   "arguments");
                  return NULL;
                }
                args = grown;
                args_capacity = grown_capacity;
              }
              Value *domain = parameter && parameter->kind == VAL_PI
                                  ? dep_force(parameter->domain, ctx->mctx)
                                  : NULL;
              AST *argument = ast->list.items[i + 1];
              bool term_binder_argument = false;
              bool context_binder_argument = false;
              for (DepTypeVarMap *entry = type_vars ? *type_vars : NULL; entry;
                   entry = entry->next)
                if (entry->is_term_binder && entry->name &&
                    argument->type == AST_SYMBOL &&
                    strcmp(entry->name, argument->symbol) == 0) {
                  if (!entry->is_context_binder) {
                    term_binder_argument = true;
                  } else {
                    DepCtxEntry *local =
                        dep_ctx_lookup_local(ctx, argument->symbol);
                    bool local_type_argument =
                        local && local->type &&
                        local->type->kind == VAL_UNIVERSE;
                    bool expected_type_argument =
                        domain && domain->kind == VAL_UNIVERSE;
                    context_binder_argument =
                        local && local_type_argument == expected_type_argument;
                  }
                  break;
                }
              DepCtxEntry *local =
                  argument->type == AST_SYMBOL
                      ? dep_ctx_lookup_local(ctx, argument->symbol)
                      : NULL;
              bool local_type_argument =
                  local && local->type && local->type->kind == VAL_UNIVERSE;
              bool expected_type_argument =
                  domain && domain->kind == VAL_UNIVERSE;
              bool local_argument =
                  !term_binder_argument && !context_binder_argument &&
                  !implicit_constructor && local &&
                  argument->type == AST_SYMBOL && argument->symbol[0] >= 'a' &&
                  argument->symbol[0] <= 'z' &&
                  (!domain || local_type_argument == expected_type_argument);
              Type *argument_ground =
                  argument->type == AST_SYMBOL && argument->symbol
                      ? type_from_name(argument->symbol)
                      : NULL;
              bool uppercase_type_variable =
                  argument_ground && argument_ground->kind == TYPE_VAR;
              type_free(argument_ground);
              bool implicit_argument =
                  !term_binder_argument && !implicit_constructor &&
                  !context_binder_argument && argument->type == AST_SYMBOL &&
                  (dep_is_implicit_type_variable_name(argument->symbol) ||
                   uppercase_type_variable) &&
                  !dep_ctx_lookup_local(ctx, argument->symbol) &&
                  !dep_env_lookup(ctx->globals, argument->symbol);
              if (term_binder_argument) {
                args[args_count] = dep_term_of_type_ast_scoped_depth(
                    ctx, argument, type_vars, binder_depth);
              } else if (context_binder_argument) {
                args[args_count] = term_fvar(argument->symbol);
              } else if (local_argument) {
                args[args_count] = term_fvar(argument->symbol);
              } else if (implicit_argument && domain) {
                /* A free type variable's kind comes from its application
                 * position. This also covers higher-kinded variables such as
                 * Sigma's family parameter B : A -> Set ℓ. Reuse the same
                 * meta in later occurrences so dependent results preserve it.
                 */
                int meta_id = dep_type_variable_meta_with_type(
                    ctx, argument->symbol, type_vars, domain);
                args[args_count] = term_meta(meta_id);
              } else {
                args[args_count] = dep_term_of_type_ast_scoped_depth_expected(
                    ctx, argument, type_vars, binder_depth, domain);
              }
              args_count++;
              if (args[args_count - 1] && parameter &&
                  parameter->kind == VAL_PI)
                parameter = dep_closure_apply(
                    parameter->closure,
                    dep_eval(args[args_count - 1], ctx->env, ctx->mctx));
            }
            res = term_app(fn, args, (int)args_count);
          } else if (argc && term_binder_function) {
            Term **args = calloc((size_t)argc, sizeof(*args));
            if (!args) {
              dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                               ast->column,
                               "out of memory elaborating dependent function "
                               "application");
              return NULL;
            }
            for (int i = 0; i < argc; i++)
              args[i] = dep_term_of_type_ast_scoped_depth(
                  ctx, ast->list.items[i + 1], type_vars, binder_depth);
            res = term_app(fn, args, argc);
          } else {
            res = fn;
          }
        } else {
          res = term_meta(dep_meta_fresh(ctx, val_universe_n(0), "?ty"));
        }
      }
    }
  }

  if (!res)
    res = dep_term_of_ast_internal(ctx, ast);
  if (res) {
    res->source_ast = ast;
    res->line = ast->line;
    res->col = ast->column;
  }
  return res;
}

static Term *dep_term_of_type_ast_scoped_depth(DepCtx *ctx, AST *ast,
                                               DepTypeVarMap **type_vars,
                                               int binder_depth) {
  return dep_term_of_type_ast_scoped_depth_expected(ctx, ast, type_vars,
                                                    binder_depth, NULL);
}

static Term *dep_term_of_type_ast_scoped(DepCtx *ctx, AST *ast,
                                         DepTypeVarMap **type_vars) {
  return dep_term_of_type_ast_scoped_depth(ctx, ast, type_vars, 0);
}

Term *dep_term_of_type_ast(DepCtx *ctx, AST *ast) {
  DepTypeVarMap *type_vars = NULL;
  Term *type = dep_term_of_type_ast_scoped(ctx, ast, &type_vars);
  dep_type_var_map_free(type_vars);
  return type;
}

Term *dep_elab_term(DepCtx *ctx, AST *ast, Value *expected_type) {
  Term *t = dep_term_of_ast(ctx, ast);
  if (expected_type) {
    if (!dep_check(ctx, t, expected_type))
      return NULL;
  } else {
    if (!dep_infer(ctx, t))
      return NULL;
  }
  return t;
}

Term *dep_elab_type(DepCtx *ctx, AST *ast) {
  Term *t = dep_term_of_ast(ctx, ast);
  if (!dep_infer_sort(ctx, t))
    return NULL;
  return t;
}

Value *dep_elab_and_infer(DepCtx *ctx, AST *ast) {
  Term *t = dep_term_of_ast(ctx, ast);
  return dep_infer(ctx, t);
}

/// Top-level pipeline

static bool dep_finite_pattern_matches(const FiniteTypeMember *member,
                                       const ASTPattern *pattern) {
  if (pattern->kind == PAT_WILDCARD || pattern->kind == PAT_VAR)
    return true;
  if (pattern->kind == PAT_CONSTRUCTOR && member->kind == FINITE_MEMBER_SYMBOL)
    return strcmp(pattern->var_name, member->spelling) == 0;
  if ((pattern->kind == PAT_LITERAL_INT ||
       pattern->kind == PAT_LITERAL_FLOAT) &&
      member->kind == FINITE_MEMBER_NUMBER)
    return pattern->lit_value == member->number;
  if (pattern->kind == PAT_LITERAL_INT && member->kind == FINITE_MEMBER_CHAR)
    return (unsigned int)(unsigned char)pattern->lit_value == member->character;
  if (pattern->kind == PAT_LITERAL_STRING &&
      member->kind == FINITE_MEMBER_STRING)
    return strcmp(pattern->var_name, member->spelling) == 0;
  return false;
}

typedef struct {
  const char *text;
  size_t at;
} DepGadtParser;

static void dep_gadt_skip_space(DepGadtParser *p) {
  while (p->text[p->at] && isspace((unsigned char)p->text[p->at]))
    p->at++;
}

static DepGadtType *dep_gadt_parse_expr(DepGadtParser *p, bool stop_at_close);

static DepGadtType *dep_gadt_parse_atom(DepGadtParser *p) {
  dep_gadt_skip_space(p);
  if (p->text[p->at] == '(') {
    p->at++;
    DepGadtType *inside = dep_gadt_parse_expr(p, true);
    dep_gadt_skip_space(p);
    if (p->text[p->at] == ')')
      p->at++;
    return inside;
  }
  size_t start = p->at;
  while (p->text[p->at] && !isspace((unsigned char)p->text[p->at]) &&
         p->text[p->at] != '(' && p->text[p->at] != ')')
    p->at++;
  if (p->at == start)
    return NULL;
  DepGadtType *type = calloc(1, sizeof(*type));
  size_t head_start = start;
  if (p->at - head_start > 7 &&
      strncmp(p->text + head_start, "__type_", 7) == 0)
    head_start += 7;
  else if (p->at - head_start > 7 &&
           strncmp(p->text + head_start, "__ctor_", 7) == 0)
    head_start += 7;
  type->head = strndup(p->text + head_start, p->at - head_start);
  return type;
}

static DepGadtType *dep_gadt_parse_expr(DepGadtParser *p, bool stop_at_close) {
  DepGadtType *head = dep_gadt_parse_atom(p);
  if (!head)
    return NULL;
  while (true) {
    dep_gadt_skip_space(p);
    if (!p->text[p->at] || (stop_at_close && p->text[p->at] == ')'))
      break;
    DepGadtType *arg = dep_gadt_parse_atom(p);
    if (!arg)
      break;
    head->args =
        realloc(head->args, sizeof(*head->args) * (head->arg_count + 1));
    head->args[head->arg_count++] = arg;
  }
  return head;
}

static DepGadtType *dep_gadt_parse(const char *text) {
  if (!text)
    return NULL;
  DepGadtParser parser = {.text = text, .at = 0};
  return dep_gadt_parse_expr(&parser, false);
}

static void dep_gadt_type_free(DepGadtType *type) {
  if (!type)
    return;
  for (size_t i = 0; i < type->arg_count; i++)
    dep_gadt_type_free(type->args[i]);
  free(type->args);
  free(type->head);
  free(type);
}

static DepGadtType *dep_gadt_type_substitute(const DepGadtType *type,
                                             const char *name,
                                             const DepGadtType *replacement) {
  if (!type)
    return NULL;
  if (type->arg_count == 0 && name && strcmp(type->head, name) == 0) {
    DepGadtType *copy = calloc(1, sizeof(*copy));
    if (!copy)
      return NULL;
    copy->head = strdup(replacement->head);
    copy->arg_count = replacement->arg_count;
    if (copy->arg_count) {
      copy->args = calloc(copy->arg_count, sizeof(*copy->args));
      if (!copy->args) {
        dep_gadt_type_free(copy);
        return NULL;
      }
      for (size_t i = 0; i < copy->arg_count; i++) {
        copy->args[i] =
            dep_gadt_type_substitute(replacement->args[i], NULL, NULL);
        if (!copy->args[i]) {
          dep_gadt_type_free(copy);
          return NULL;
        }
      }
    }
    return copy;
  }

  DepGadtType *copy = calloc(1, sizeof(*copy));
  if (!copy)
    return NULL;
  copy->head = strdup(type->head);
  copy->arg_count = type->arg_count;
  if (copy->arg_count) {
    copy->args = calloc(copy->arg_count, sizeof(*copy->args));
    if (!copy->args) {
      dep_gadt_type_free(copy);
      return NULL;
    }
    for (size_t i = 0; i < copy->arg_count; i++) {
      copy->args[i] =
          dep_gadt_type_substitute(type->args[i], name, replacement);
      if (!copy->args[i]) {
        dep_gadt_type_free(copy);
        return NULL;
      }
    }
  }
  return copy;
}

static bool dep_gadt_heads_definitionally_equal(const DepGadtType *a,
                                                const DepGadtType *b) {
  if (!a || !b || a->arg_count != b->arg_count)
    return false;
  if (strcmp(a->head, b->head) == 0)
    return true;
  if (a->arg_count == 0) {
    bool a_zero = strcmp(a->head, "0") == 0 || strcmp(a->head, "Z") == 0 ||
                  strcmp(a->head, "zero") == 0;
    bool b_zero = strcmp(b->head, "0") == 0 || strcmp(b->head, "Z") == 0 ||
                  strcmp(b->head, "zero") == 0;
    return a_zero && b_zero;
  }
  if (a->arg_count == 1) {
    bool a_succ = strcmp(a->head, "S") == 0 || strcmp(a->head, "succ") == 0;
    bool b_succ = strcmp(b->head, "S") == 0 || strcmp(b->head, "succ") == 0;
    return a_succ && b_succ;
  }
  return false;
}

static bool dep_gadt_type_equal(const DepGadtType *a, const DepGadtType *b) {
  if (!dep_gadt_heads_definitionally_equal(a, b))
    return false;
  for (size_t i = 0; i < a->arg_count; i++)
    if (!dep_gadt_type_equal(a->args[i], b->args[i]))
      return false;
  return true;
}

typedef struct DepGadtBinding {
  char *name;
  const DepGadtType *value;
  bool owns_value;
  struct DepGadtBinding *next;
} DepGadtBinding;

static void dep_gadt_bindings_free(DepGadtBinding *bindings) {
  while (bindings) {
    DepGadtBinding *next = bindings->next;
    free(bindings->name);
    if (bindings->owns_value)
      dep_gadt_type_free((DepGadtType *)bindings->value);
    free(bindings);
    bindings = next;
  }
}

static bool dep_gadt_unify_result(const DepGadtType *constructor,
                                  const DepGadtType *scrutinee,
                                  DepGadtBinding **bindings) {
  if (!constructor || !scrutinee)
    return false;
  if (constructor->head[0] >= 'a' && constructor->head[0] <= 'z' &&
      constructor->arg_count == 0) {
    for (DepGadtBinding *b = *bindings; b; b = b->next)
      if (strcmp(b->name, constructor->head) == 0)
        return dep_gadt_type_equal(b->value, scrutinee) ||
               (scrutinee->head[0] >= 'a' && scrutinee->head[0] <= 'z');
    DepGadtBinding *binding = calloc(1, sizeof(*binding));
    if (!binding)
      return false;
    binding->name = strdup(constructor->head);
    if (!binding->name) {
      free(binding);
      return false;
    }
    binding->value = scrutinee;
    binding->next = *bindings;
    *bindings = binding;
    return true;
  }
  if (scrutinee->head[0] >= 'a' && scrutinee->head[0] <= 'z' &&
      scrutinee->arg_count == 0) {
    if (constructor->arg_count == 0 &&
        strcmp(constructor->head, scrutinee->head) == 0)
      return true;
    for (DepGadtBinding *b = *bindings; b; b = b->next)
      if (strcmp(b->name, scrutinee->head) == 0)
        return dep_gadt_type_equal(b->value, constructor) ||
               (constructor->head[0] >= 'a' && constructor->head[0] <= 'z' &&
                constructor->arg_count == 0);
    DepGadtBinding *binding = calloc(1, sizeof(*binding));
    if (!binding)
      return false;
    binding->name = strdup(scrutinee->head);
    binding->value = dep_gadt_type_substitute(constructor, NULL, NULL);
    binding->owns_value = true;
    if (!binding->name || !binding->value) {
      free(binding->name);
      dep_gadt_type_free((DepGadtType *)binding->value);
      free(binding);
      return false;
    }
    binding->next = *bindings;
    *bindings = binding;
    return true;
  }
  if (!dep_gadt_heads_definitionally_equal(constructor, scrutinee))
    return false;
  for (size_t i = 0; i < constructor->arg_count; i++)
    if (!dep_gadt_unify_result(constructor->args[i], scrutinee->args[i],
                               bindings))
      return false;
  return true;
}

static bool dep_gadt_constructor_possible(const char *result,
                                          const DepGadtType *scrutinee,
                                          DepGadtBinding **out_bindings) {
  DepGadtType *constructor = dep_gadt_parse(result);
  DepGadtBinding *bindings = NULL;
  bool possible = dep_gadt_unify_result(constructor, scrutinee, &bindings);
  dep_gadt_type_free(constructor);
  if (possible && out_bindings) {
    *out_bindings = bindings;
    return true;
  }
  dep_gadt_bindings_free(bindings);
  return possible;
}

static const DepAdtType *dep_adt_type_of_value(DepCtx *ctx, Value *value) {
  value = dep_force(value, ctx->mctx);
  if (!value || value->kind != VAL_NEUTRAL || !value->neutral_name)
    return NULL;
  return dep_adt_type_lookup(ctx, value->neutral_name);
}

static bool dep_gadt_pattern_possible(DepCtx *ctx, const ASTPattern *pattern,
                                      Value *scrutinee_type, bool *possible) {
  *possible = true;
  Term *quoted_type = dep_quote(scrutinee_type, ctx->depth, ctx->mctx);
  DepGadtType *scrutinee =
      quoted_type ? dep_gadt_parse(term_to_string(quoted_type)) : NULL;
  term_free(quoted_type);
  const DepAdtType *adt =
      scrutinee ? dep_adt_type_lookup(ctx, scrutinee->head) : NULL;
  if (adt && adt->constructor_results) {
    for (size_t i = 0; i < adt->constructor_count; i++) {
      if (adt->constructors[i] &&
          strcmp(adt->constructors[i], pattern->var_name) == 0 &&
          adt->constructor_results[i]) {
        *possible = dep_gadt_constructor_possible(adt->constructor_results[i],
                                                  scrutinee, NULL);
        break;
      }
    }
  }
  dep_gadt_type_free(scrutinee);
  return true;
}

static bool dep_check_nil_pattern(DepCtx *ctx, Value *scrutinee_type,
                                  bool *possible) {
  if (!ctx || !scrutinee_type || !possible)
    return false;
  *possible = true;
  Value *type = dep_force(scrutinee_type, ctx->mctx);
  if (type && type->kind == VAL_EMBED && type->embed_type) {
    Type *nil_type = type_nil();
    *possible = nil_type && type_is_subtype(nil_type, type->embed_type);
    type_free(nil_type);
  }
  return true;
}

static bool dep_check_gadt_constructor_pattern(DepCtx *ctx,
                                               const ASTPattern *pattern,
                                               Value *scrutinee_type,
                                               int *pushed, bool *possible) {
  ASTPattern normalized_pattern;
  if (pattern && pattern->kind == PAT_LIST_EMPTY) {
    normalized_pattern = *pattern;
    normalized_pattern.kind = PAT_CONSTRUCTOR;
    normalized_pattern.var_name = "[]";
    normalized_pattern.ctor_fields = NULL;
    normalized_pattern.ctor_field_count = 0;
    pattern = &normalized_pattern;
  }
  *possible = true;
  if (!pattern || pattern->kind != PAT_CONSTRUCTOR || !pattern->var_name) {
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, 0, 0,
                     "expected a constructor pattern in indexed match");
    return false;
  }
  if (!dep_gadt_pattern_possible(ctx, pattern, scrutinee_type, possible))
    return false;
  if (!*possible)
    return true;

  char internal_name[320];
  snprintf(internal_name, sizeof(internal_name), "__ctor_%s",
           pattern->var_name);
  DepEnvEntry *constructor = dep_env_lookup(ctx->globals, internal_name);
  if (!constructor || !constructor->type) {
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, 0, 0,
                     "constructor '%s' has no dependent signature",
                     pattern->var_name);
    return false;
  }

  Value *constructor_type = dep_force(constructor->type, ctx->mctx);
  int explicit_fields = 0;
  while (constructor_type && constructor_type->kind == VAL_PI) {
    constructor_type = dep_force(constructor_type, ctx->mctx);
    if (constructor_type->kind != VAL_PI)
      break;

    if (constructor_type->implicit == IMPLICIT_IMPLICIT) {
      int id = dep_meta_fresh(ctx, constructor_type->domain, "?case-index");
      Value *argument = val_meta(id, val_spine_empty());
      constructor_type = dep_closure_apply(constructor_type->closure, argument);
      continue;
    }
    const ASTPattern *field_pattern = NULL;
    if (explicit_fields < pattern->ctor_field_count)
      field_pattern = &pattern->ctor_fields[explicit_fields];
    else if (pattern->ctor_field_count > 0) {
      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, 0, 0,
                       "constructor pattern '%s' has too few field patterns",
                       pattern->var_name);
      return false;
    }

    char fresh_name[64];
    snprintf(fresh_name, sizeof(fresh_name), "__dep_case_%d_%d", ctx->depth,
             explicit_fields);
    Value *field_value = val_neutral(fresh_name, ctx->depth, val_spine_empty());
    if (field_pattern && field_pattern->kind == PAT_VAR &&
        field_pattern->var_name && strcmp(field_pattern->var_name, "_") != 0) {
      dep_ctx_push_def(ctx, field_pattern->var_name, constructor_type->domain,
                       field_value);
      (*pushed)++;
    } else if (field_pattern && field_pattern->kind == PAT_LITERAL_NIL) {
      bool field_possible = true;
      if (!dep_check_nil_pattern(ctx, constructor_type->domain,
                                 &field_possible))
        return false;
      if (!field_possible) {
        *possible = false;
        return true;
      }
    } else if (field_pattern && (field_pattern->kind == PAT_CONSTRUCTOR ||
                                 field_pattern->kind == PAT_LIST_EMPTY)) {
      bool field_possible = true;
      if (!dep_check_gadt_constructor_pattern(ctx, field_pattern,
                                              constructor_type->domain, pushed,
                                              &field_possible))
        return false;
      if (!field_possible) {
        *possible = false;
        return true;
      }
    } else if (field_pattern && field_pattern->kind != PAT_WILDCARD) {
      dep_error_set_id(
          ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, 0, 0,
          "indexed match supports constructor, variable, and wildcard fields");
      return false;
    }

    constructor_type =
        dep_closure_apply(constructor_type->closure, field_value);
    explicit_fields++;
  }

  if (pattern->ctor_field_count > 0 &&
      explicit_fields != pattern->ctor_field_count) {
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, 0, 0,
                     "constructor pattern '%s' has the wrong field count",
                     pattern->var_name);
    return false;
  }

  ConvCtx conversion = conv_ctx_make(ctx, ctx->depth);
  if (!dep_conv(&conversion, constructor_type, scrutinee_type, NULL)) {
    dep_error_set_id(ctx, MON_DIAG_DEPENDENT_TYPE_MISMATCH, 0, 0,
                     "constructor '%s' does not inhabit the matched indexed "
                     "type: %s",
                     pattern->var_name,
                     conversion.error_msg[0] ? conversion.error_msg
                                             : "index mismatch");
    return false;
  }
  return true;
}

static bool dep_check_pattern_match_clauses(DepCtx *ctx, AST *lambda,
                                            Value *expected_type) {
  AST *pm = lambda ? lambda->lambda.pattern_match : NULL;
  if (!pm || pm->type != AST_PMATCH || pm->pmatch.clause_count == 0 ||
      lambda->lambda.param_count <= 0) {
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                     lambda ? lambda->line : 0, lambda ? lambda->column : 0,
                     "indexed match has no clauses or scrutinee parameter");
    return false;
  }

  for (int ci = 0; ci < pm->pmatch.clause_count; ci++) {
    ASTPMatchClause *clause = &pm->pmatch.clauses[ci];
    int pushed = 0;
    bool possible = true;
    bool checked = true;

    if (clause->pattern_count != lambda->lambda.param_count) {
      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                       lambda->line, lambda->column,
                       "indexed match clause has the wrong pattern arity");
      return false;
    }

    for (int column = 0; column < lambda->lambda.param_count; column++) {
      ASTParam *parameter = &lambda->lambda.params[column];
      ASTPattern *pattern = &clause->patterns[column];
      DepCtxEntry *scrutinee =
          parameter->name ? dep_ctx_lookup_local(ctx, parameter->name) : NULL;
      if (!scrutinee || !scrutinee->type) {
        dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                         lambda->line, lambda->column,
                         "indexed match scrutinee '%s' has no checked type",
                         parameter->name ? parameter->name : "_");
        checked = false;
        break;
      }

      if (pattern->kind == PAT_WILDCARD)
        continue;
      if (pattern->kind == PAT_VAR) {
        if (pattern->var_name && strcmp(pattern->var_name, "_") != 0 &&
            strcmp(pattern->var_name, parameter->name) != 0) {
          Term *scrutinee_term = term_fvar(parameter->name);
          Value *scrutinee_value =
              dep_eval(scrutinee_term, ctx->env, ctx->mctx);
          term_free(scrutinee_term);
          dep_ctx_push_def(ctx, pattern->var_name, scrutinee->type,
                           scrutinee_value);
          pushed++;
        }
        continue;
      }
      if (pattern->kind == PAT_LITERAL_NIL) {
        bool nil_possible = true;
        if (!dep_check_nil_pattern(ctx, scrutinee->type, &nil_possible)) {
          checked = false;
          break;
        }
        if (!nil_possible) {
          possible = false;
          break;
        }
        continue;
      }
      if (pattern->kind == PAT_CONSTRUCTOR || pattern->kind == PAT_LIST_EMPTY) {
        bool constructor_possible = true;
        if (!dep_check_gadt_constructor_pattern(ctx, pattern, scrutinee->type,
                                                &pushed,
                                                &constructor_possible)) {
          checked = false;
          break;
        }
        if (!constructor_possible) {
          possible = false;
          break;
        }
        continue;
      }

      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                       lambda->line, lambda->column,
                       "indexed match supports constructor, variable, and "
                       "wildcard patterns");
      checked = false;
      break;
    }

    if (checked && possible && clause->guard_count == 0) {
      if (!clause->body) {
        dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                         lambda->line, lambda->column,
                         "indexed match clause has no body");
        checked = false;
      } else {
        Term *body = dep_term_of_ast(ctx, clause->body);
        checked = body && dep_check(ctx, body, expected_type);
        term_free(body);
      }
    } else if (checked && possible) {
      if (!clause->guard_conds || !clause->guard_bodies) {
        dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                         lambda->line, lambda->column,
                         "indexed match guard has no condition or body");
        checked = false;
      }
      for (int guard = 0; checked && guard < clause->guard_count; guard++) {
        AST *condition = clause->guard_conds[guard];
        AST *guard_body = clause->guard_bodies[guard];
        bool unconditional = condition && condition->type == AST_SYMBOL &&
                             condition->symbol &&
                             (strcmp(condition->symbol, "otherwise") == 0 ||
                              strcmp(condition->symbol, "True") == 0);
        if (!condition || !guard_body) {
          dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                           lambda->line, lambda->column,
                           "indexed match guard has no condition or body");
          checked = false;
          break;
        }
        if (!unconditional) {
          Term *guard_term = dep_term_of_ast(ctx, condition);
          checked =
              guard_term && dep_check(ctx, guard_term, val_embed(type_bool()));
          term_free(guard_term);
        }
        if (checked) {
          Term *body_term = dep_term_of_ast(ctx, guard_body);
          checked = body_term && dep_check(ctx, body_term, expected_type);
          term_free(body_term);
        }
      }
    }

    while (pushed-- > 0)
      dep_ctx_pop(ctx);
    if (!checked)
      return false;
  }
  return true;
}

static bool dep_optional_match_needs_nil_branch(const AST *lambda) {
  const AST *pmatch = lambda && lambda->type == AST_LAMBDA
                          ? lambda->lambda.pattern_match
                          : NULL;
  if (!lambda || !lambda->lambda.pattern_match_expression || !pmatch ||
      pmatch->type != AST_PMATCH || pmatch->pmatch.clause_count == 0)
    return false;

  bool has_variable_pattern = false;
  for (int i = 0; i < pmatch->pmatch.clause_count; i++) {
    const ASTPMatchClause *clause = &pmatch->pmatch.clauses[i];
    if (clause->pattern_count != 1 ||
        clause->patterns[0].kind == PAT_LITERAL_NIL)
      return false;
    if (clause->patterns[0].kind == PAT_VAR)
      has_variable_pattern = true;
  }
  return has_variable_pattern;
}

static bool dep_optional_match_wrap_nil(AST *lambda) {
  if (!lambda || lambda->lambda.param_count != 1 ||
      !lambda->lambda.params[0].name || lambda->lambda.body_count <= 0)
    return false;

  AST *old_body = lambda->lambda.body_exprs[lambda->lambda.body_count - 1];
  AST *nil_test = ast_new_list();
  AST *wrapped = ast_new_list();
  AST *test_name = ast_new_symbol("__is-nil");
  AST *parameter = ast_new_symbol(lambda->lambda.params[0].name);
  AST *if_name = ast_new_symbol("if");
  AST *nil_value = ast_new_symbol("nil");
  if (!old_body || !nil_test || !wrapped || !test_name || !parameter ||
      !if_name || !nil_value) {
    ast_free(nil_test);
    ast_free(wrapped);
    ast_free(test_name);
    ast_free(parameter);
    ast_free(if_name);
    ast_free(nil_value);
    return false;
  }

  ast_list_append(nil_test, test_name);
  ast_list_append(nil_test, parameter);
  ast_list_append(wrapped, if_name);
  ast_list_append(wrapped, nil_test);
  ast_list_append(wrapped, nil_value);
  ast_list_append(wrapped, old_body);
  lambda->lambda.body_exprs[lambda->lambda.body_count - 1] = wrapped;
  lambda->lambda.body = wrapped;
  lambda->inferred_type = NULL;
  return true;
}

static bool dep_check_explicit_indexed_match(DepCtx *ctx, Term *term,
                                             Value *expected_type,
                                             bool *handled) {
  *handled = false;
  if (!ctx || !term || term->kind != TERM_APP || term->app_argc != 1 ||
      !term->app_fn || term->app_fn->kind != TERM_LAM)
    return false;

  AST *lambda = term->app_fn->source_ast;
  if (!lambda || lambda->type != AST_LAMBDA ||
      !lambda->lambda.pattern_match_expression ||
      lambda->lambda.param_count != 1 || !lambda->lambda.params[0].name)
    return false;

  Value *scrutinee_type = dep_infer(ctx, term->app_args[0]);
  if (!scrutinee_type)
    return false;
  Value *forced_scrutinee_type = dep_force(scrutinee_type, ctx->mctx);
  if (forced_scrutinee_type && forced_scrutinee_type->kind == VAL_EMBED &&
      forced_scrutinee_type->embed_type &&
      forced_scrutinee_type->embed_type->kind == TYPE_OPTIONAL &&
      !lambda->lambda.params[0].type_name &&
      dep_optional_match_needs_nil_branch(lambda)) {
    Type *optional_type = type_clone(forced_scrutinee_type->embed_type);
    const char *type_name = type_to_string(optional_type);
    char *annotation = type_name ? strdup(type_name) : NULL;
    Term *domain = term_embed(type_clone(optional_type));
    bool wrapped = dep_optional_match_wrap_nil(lambda);
    Term *body = wrapped ? dep_term_of_ast(ctx, lambda->lambda.body) : NULL;
    type_free(optional_type);
    if (!annotation || !domain || !body) {
      free(annotation);
      term_free(domain);
      term_free(body);
      *handled = true;
      dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, lambda->line,
                       lambda->column, "out of memory lowering optional match");
      return false;
    }
    lambda->lambda.params[0].type_name = annotation;
    term_free(term->app_fn->binder_dom);
    term->app_fn->binder_dom = domain;
    term_free(term->app_fn->binder_body);
    term->app_fn->binder_body = body;
    return false;
  }
  const DepAdtType *adt = dep_adt_type_of_value(ctx, scrutinee_type);
  if (!adt || (!adt->indexed_family && adt->nat_index_count == 0))
    return false;

  *handled = true;
  Value *scrutinee_value = dep_eval(term->app_args[0], ctx->env, ctx->mctx);
  dep_ctx_push_def(ctx, lambda->lambda.params[0].name, scrutinee_type,
                   scrutinee_value);
  bool checked = dep_check_pattern_match_clauses(ctx, lambda, expected_type);
  dep_ctx_pop(ctx);
  return checked;
}

static bool dep_gadt_type_has_constructor(const DepCtx *ctx,
                                          const DepGadtType *type) {
  const DepAdtType *adt = type ? dep_adt_type_lookup(ctx, type->head) : NULL;
  if (!adt || !adt->constructor_results)
    return true;
  for (size_t ctor = 0; ctor < adt->constructor_count; ctor++)
    if (adt->constructor_results[ctor] &&
        dep_gadt_constructor_possible(adt->constructor_results[ctor], type,
                                      NULL))
      return true;
  return false;
}

static bool dep_gadt_argument_tuple_possible(const DepCtx *ctx,
                                             const AST *lambda, int column,
                                             size_t constructor) {
  DepGadtType *scrutinee =
      dep_gadt_parse(lambda->lambda.params[column].type_name);
  const DepAdtType *adt =
      scrutinee ? dep_adt_type_lookup(ctx, scrutinee->head) : NULL;
  const char *binder = lambda->lambda.params[column].name;
  if (!adt || !binder || !adt->constructor_field_counts ||
      constructor >= adt->constructor_count ||
      adt->constructor_field_counts[constructor] != 0) {
    dep_gadt_type_free(scrutinee);
    return true;
  }

  DepGadtType value = {.head = adt->constructors[constructor]};
  DepGadtBinding *index_bindings = NULL;
  if (!adt->constructor_results[constructor] ||
      !dep_gadt_constructor_possible(adt->constructor_results[constructor],
                                     scrutinee, &index_bindings)) {
    dep_gadt_type_free(scrutinee);
    return true;
  }
  for (int dependent_column = column + 1;
       dependent_column < lambda->lambda.param_count; dependent_column++) {
    const char *annotation = lambda->lambda.params[dependent_column].type_name;
    DepGadtType *dependent = dep_gadt_parse(annotation);
    if (!dependent)
      continue;
    for (DepGadtBinding *binding = index_bindings; binding;
         binding = binding->next) {
      DepGadtType *specialized =
          dep_gadt_type_substitute(dependent, binding->name, binding->value);
      dep_gadt_type_free(dependent);
      dependent = specialized;
      if (!dependent)
        break;
    }
    if (!dependent)
      continue;
    DepGadtType *specialized =
        dep_gadt_type_substitute(dependent, binder, &value);
    dep_gadt_type_free(dependent);
    if (!specialized)
      continue;
    bool inhabited = dep_gadt_type_has_constructor(ctx, specialized);
    dep_gadt_type_free(specialized);
    if (!inhabited) {
      dep_gadt_bindings_free(index_bindings);
      dep_gadt_type_free(scrutinee);
      return false;
    }
  }
  dep_gadt_bindings_free(index_bindings);
  dep_gadt_type_free(scrutinee);
  return true;
}

static bool dep_clause_has_total_guards(const ASTPMatchClause *clause) {
  if (!clause || clause->guard_count == 0)
    return true;
  for (int i = 0; i < clause->guard_count; i++) {
    AST *guard = clause->guard_conds[i];
    if (guard && guard->type == AST_SYMBOL && guard->symbol &&
        (strcmp(guard->symbol, "otherwise") == 0 ||
         strcmp(guard->symbol, "True") == 0))
      return true;
  }
  return false;
}

static bool dep_check_indexed_adt_coverage(DepCtx *ctx, AST *lambda) {
  AST *pm = lambda->lambda.pattern_match;
  if (!pm || pm->type != AST_PMATCH || pm->pmatch.clause_count == 0)
    return true;
  for (int column = 0; column < lambda->lambda.param_count; column++) {
    const char *annotation = lambda->lambda.params[column].type_name;
    DepGadtType *scrutinee = dep_gadt_parse(annotation);
    if (!scrutinee)
      continue;
    const DepAdtType *adt = dep_adt_type_lookup(ctx, scrutinee->head);
    if (!adt || (!adt->indexed_family && adt->nat_index_count == 0) ||
        !adt->constructor_results || !adt->constructor_results[0]) {
      dep_gadt_type_free(scrutinee);
      continue;
    }
    for (size_t ctor = 0; ctor < adt->constructor_count; ctor++) {
      bool possible = dep_gadt_constructor_possible(
          adt->constructor_results[ctor], scrutinee, NULL);
      if (!possible)
        continue;
      if (!dep_gadt_argument_tuple_possible(ctx, lambda, column, ctor))
        continue;
      bool covered = false;
      for (int row = 0; row < pm->pmatch.clause_count && !covered; row++) {
        ASTPMatchClause *clause = &pm->pmatch.clauses[row];
        if (column >= clause->pattern_count ||
            !dep_clause_has_total_guards(clause))
          continue;
        ASTPattern *pattern = &clause->patterns[column];
        covered = pattern->kind == PAT_WILDCARD || pattern->kind == PAT_VAR ||
                  (pattern->kind == PAT_CONSTRUCTOR && pattern->var_name &&
                   strcmp(pattern->var_name, adt->constructors[ctor]) == 0) ||
                  (pattern->kind == PAT_LIST_EMPTY &&
                   strcmp(adt->constructors[ctor], "[]") == 0);
      }
      if (!covered) {
        dep_error_set_id(ctx, MON_DIAG_NON_EXHAUSTIVE_DEPENDENT_ADT_PATTERNS,
                         lambda->line, lambda->column,
                         "non-exhaustive patterns for %s; missing: %s",
                         adt->name, adt->constructors[ctor]);
        dep_gadt_type_free(scrutinee);
        return false;
      }
    }
    dep_gadt_type_free(scrutinee);
  }
  return true;
}

static void dep_gadt_kind_depth_step(char c, int *parens, int *brackets,
                                     int *braces) {
  if (c == '(')
    (*parens)++;
  else if (c == ')')
    (*parens)--;
  else if (c == '[')
    (*brackets)++;
  else if (c == ']')
    (*brackets)--;
  else if (c == '{')
    (*braces)++;
  else if (c == '}')
    (*braces)--;
}

static bool dep_gadt_kind_range_wrapped(const char *kind, size_t start,
                                        size_t end) {
  if (end - start < 2)
    return false;
  char open = kind[start];
  char close = kind[end - 1];
  if (!((open == '(' && close == ')') || (open == '[' && close == ']') ||
        (open == '{' && close == '}')))
    return false;

  int parens = 0;
  int brackets = 0;
  int braces = 0;
  for (size_t i = start; i < end; i++) {
    dep_gadt_kind_depth_step(kind[i], &parens, &brackets, &braces);
    if (parens == 0 && brackets == 0 && braces == 0 && i + 1 < end)
      return false;
  }
  return parens == 0 && brackets == 0 && braces == 0;
}

/* A dependent binder group contributes one kind argument per name:
 * `(t A : Term n)` is two indices, while an ordinary arrow domain such as
 * `Nat` contributes one.  Counting arrows alone silently undercounts grouped
 * binders and rejects valid indexed constructors at their first use. */
static size_t dep_gadt_kind_domain_arity(const char *kind, size_t start,
                                         size_t end) {
  while (start < end && isspace((unsigned char)kind[start]))
    start++;
  while (end > start && isspace((unsigned char)kind[end - 1]))
    end--;
  while (dep_gadt_kind_range_wrapped(kind, start, end)) {
    start++;
    end--;
    while (start < end && isspace((unsigned char)kind[start]))
      start++;
    while (end > start && isspace((unsigned char)kind[end - 1]))
      end--;
  }

  size_t colon = end;
  int parens = 0;
  int brackets = 0;
  int braces = 0;
  for (size_t i = start; i < end; i++) {
    if (kind[i] == ':' && parens == 0 && brackets == 0 && braces == 0) {
      colon = i;
      break;
    }
    dep_gadt_kind_depth_step(kind[i], &parens, &brackets, &braces);
  }
  if (colon == end)
    return 1;

  size_t names = 0;
  bool in_name = false;
  for (size_t i = start; i < colon; i++) {
    char c = kind[i];
    bool separator = isspace((unsigned char)c) || c == '(' || c == ')' ||
                     c == '[' || c == ']' || c == '{' || c == '}' || c == ',';
    if (separator) {
      in_name = false;
    } else if (!in_name) {
      names++;
      in_name = true;
    }
  }
  return names ? names : 1;
}

static size_t dep_gadt_kind_arity(const char *kind) {
  size_t arity = 0;
  size_t domain_start = 0;
  int parens = 0;
  int brackets = 0;
  int braces = 0;
  if (!kind)
    return 0;
  size_t length = strlen(kind);
  for (size_t i = 0; i < length; i++) {
    if (parens == 0 && brackets == 0 && braces == 0 &&
        ((kind[i] == '-' && i + 1 < length && kind[i + 1] == '>') ||
         ((unsigned char)kind[i] == 0xE2 && i + 2 < length &&
          (unsigned char)kind[i + 1] == 0x86 &&
          (unsigned char)kind[i + 2] == 0x92))) {
      arity += dep_gadt_kind_domain_arity(kind, domain_start, i);
      if (kind[i] == '-')
        i++;
      else
        i += 2;
      domain_start = i + 1;
      continue;
    }
    dep_gadt_kind_depth_step(kind[i], &parens, &brackets, &braces);
  }
  return arity;
}

static bool dep_identifier_occurs(const char *text, const char *name) {
  size_t length = strlen(name);
  for (const char *at = text; (at = strstr(at, name)) != NULL; at++) {
    bool left =
        at == text || !(isalnum((unsigned char)at[-1]) || at[-1] == '_');
    bool right = !(isalnum((unsigned char)at[length]) || at[length] == '_');
    if (left && right)
      return true;
  }
  return false;
}

static void dep_type_text_trim(const char **text, size_t *length) {
  while (*length && isspace((unsigned char)**text)) {
    (*text)++;
    (*length)--;
  }
  while (*length && isspace((unsigned char)(*text)[*length - 1]))
    (*length)--;
  while (*length >= 2 && (*text)[0] == '(' && (*text)[*length - 1] == ')') {
    int depth = 0;
    bool wraps = true;
    for (size_t i = 0; i < *length; i++) {
      if ((*text)[i] == '(')
        depth++;
      else if ((*text)[i] == ')')
        depth--;
      if (depth == 0 && i + 1 < *length) {
        wraps = false;
        break;
      }
    }
    if (!wraps)
      break;
    (*text)++;
    *length -= 2;
    while (*length && isspace((unsigned char)**text)) {
      (*text)++;
      (*length)--;
    }
    while (*length && isspace((unsigned char)(*text)[*length - 1]))
      (*length)--;
  }
}

static bool dep_family_occurs_nonpositive(const char *text, size_t length,
                                          const char *family, bool positive) {
  dep_type_text_trim(&text, &length);
  int depth = 0;
  for (size_t i = 0; i + 1 < length; i++) {
    if (text[i] == '(' || text[i] == '[')
      depth++;
    else if (text[i] == ')' || text[i] == ']')
      depth--;
    else if (depth == 0 && text[i] == '-' && text[i + 1] == '>') {
      /* Strict positivity is stronger than net covariance: entering a
       * function domain forbids recursion even under another domain. */
      return dep_family_occurs_nonpositive(text, i, family, false) ||
             dep_family_occurs_nonpositive(text + i + 2, length - i - 2, family,
                                           positive);
    } else if (depth == 0 && text[i] == ',') {
      return dep_family_occurs_nonpositive(text, i, family, positive) ||
             dep_family_occurs_nonpositive(text + i + 1, length - i - 1, family,
                                           positive);
    }
  }
  char *atom = strndup(text, length);
  bool occurs = dep_identifier_occurs(atom, family);
  if (!occurs) {
    free(atom);
    return false;
  }
  if (!positive) {
    free(atom);
    return true;
  }

  /* For an unapplied family or direct recursive application `F indices`,
   * positivity is preserved. An occurrence nested as an argument of an
   * unknown constructor has unknown variance, so reject conservatively. */
  const char *head = atom;
  while (*head && isspace((unsigned char)*head))
    head++;
  size_t family_len = strlen(family);
  size_t head_len = strlen(head);
  bool direct =
      head_len >= family_len && strncmp(head, family, family_len) == 0 &&
      !(isalnum((unsigned char)head[family_len]) || head[family_len] == '_');
  bool list_argument = head_len >= 4 && strncmp(head, "List", 4) == 0 &&
                       !(isalnum((unsigned char)head[4]) || head[4] == '_');
  if (list_argument) {
    const char *arguments = head + 4;
    bool nonpositive = dep_family_occurs_nonpositive(
        arguments, strlen(arguments), family, positive);
    free(atom);
    return nonpositive;
  }
  free(atom);
  return !direct;
}

static bool dep_validate_indexed_data(DepCtx *ctx, const AST *ast) {
  if (!ast || ast->type != AST_DATA || !ast->data.kind_signature)
    return true;
  size_t expected_arity = dep_gadt_kind_arity(ast->data.kind_signature);
  for (int i = 0; i < ast->data.parameter_count; i++)
    if (!ast->data.parameters[i].is_implicit)
      expected_arity++;
  for (int i = 0; i < ast->data.constructor_count; i++) {
    const ASTDataConstructor *ctor = &ast->data.constructors[i];
    for (int field = 0; field < ctor->field_count; field++) {
      const char *field_type = ctor->field_types[field];
      if (field_type &&
          dep_family_occurs_nonpositive(field_type, strlen(field_type),
                                        ast->data.name, true)) {
        dep_error_set_id(
            ctx, MON_DIAG_NON_STRICTLY_POSITIVE_CONSTRUCTOR, ast->line,
            ast->column,
            "constructor %s is not strictly positive: %s occurs negatively "
            "in %s",
            ctor->name ? ctor->name : "<unnamed>", ast->data.name, field_type);
        return false;
      }
    }
    char *expanded_result = reader_type_syntax_expand(ctor->result_type);
    DepGadtType *result =
        dep_gadt_parse(expanded_result ? expanded_result : ctor->result_type);
    free(expanded_result);
    bool valid = result && strcmp(result->head, ast->data.name) == 0 &&
                 result->arg_count == expected_arity;
    if (!valid) {
      dep_error_set_id(
          ctx, MON_DIAG_INVALID_INDEXED_CONSTRUCTOR_RESULT, ast->line,
          ast->column,
          "constructor %s must return %s applied to %zu indices; got %s",
          ctor->name ? ctor->name : "<unnamed>", ast->data.name, expected_arity,
          ctor->result_type ? ctor->result_type : "<missing>");
      dep_gadt_type_free(result);
      return false;
    }
    dep_gadt_type_free(result);
  }
  return true;
}

/* Unary recursive carriers have an exact finite observation partition at
 * any pattern depth d: zero, successor zero, ..., and successor^d(_).
 * The last cell contains every remaining value, not a guessed finite sample.
 * Other ADT shapes retain their existing constructor-head coverage path. */
static size_t dep_unary_pattern_depth(const DepAdtType *type,
                                      const ASTPattern *pattern, size_t depth) {
  if (pattern->kind == PAT_LITERAL_INT) {
    /* Integer literals on builtin Nat are syntax for the corresponding
     * successor chain. Include that depth in the finite projection used to
     * check a set of literal equations. */
    if (!(pattern->lit_value >= 0.0))
      return depth;
    if (pattern->lit_value >= 64.0)
      return 1048577; /* Reuse the finite-matrix resource diagnostic. */
    /* Keep one extra successor cell for every value larger than the
     * literal. Without it, a preceding `0` or `1` clause falsely covers the
     * whole Nat domain and makes a following wildcard appear redundant. */
    size_t literal_depth = (size_t)pattern->lit_value + 1;
    return literal_depth > depth ? literal_depth : depth;
  }
  if (pattern->kind != PAT_CONSTRUCTOR || !pattern->var_name)
    return depth;
  if (depth >= 64)
    return 1048577; /* Reuse the finite-matrix resource diagnostic. */
  if (strcmp(pattern->var_name,
             type->constructors[type->successor_constructor]) == 0 &&
      pattern->ctor_field_count == 1)
    return dep_unary_pattern_depth(type, &pattern->ctor_fields[0], depth + 1);
  return depth + 1;
}

static size_t dep_adt_coverage_member_count(const DepAdtType *type,
                                            const AST *lambda, int column) {
  if (!type->unary_recursive)
    return type->constructor_count;
  size_t depth = 0;
  const AST *pm = lambda->lambda.pattern_match;
  for (int row = 0; row < pm->pmatch.clause_count; row++) {
    const ASTPMatchClause *clause = &pm->pmatch.clauses[row];
    if (column < clause->pattern_count) {
      size_t row_depth =
          dep_unary_pattern_depth(type, &clause->patterns[column], 0);
      if (row_depth > depth)
        depth = row_depth;
    }
  }
  return depth + 1;
}

static bool dep_adt_pattern_matches(const DepAdtType *type, size_t ordinal,
                                    const ASTPattern *pattern) {
  if (pattern->kind == PAT_WILDCARD || pattern->kind == PAT_VAR)
    return true;
  if (type->unary_recursive && pattern->kind == PAT_LITERAL_INT) {
    if (!(pattern->lit_value >= 0.0) || pattern->lit_value >= 64.0)
      return false;
    size_t literal_depth = (size_t)pattern->lit_value;
    return (double)literal_depth == pattern->lit_value &&
           ordinal == literal_depth;
  }
  if (type->unary_recursive && pattern->kind == PAT_CONSTRUCTOR &&
      pattern->var_name) {
    if (strcmp(pattern->var_name, type->constructors[type->zero_constructor]) ==
        0)
      return ordinal == 0;
    if (strcmp(pattern->var_name,
               type->constructors[type->successor_constructor]) == 0) {
      if (ordinal == 0)
        return false;
      return pattern->ctor_field_count == 0 ||
             (pattern->ctor_field_count == 1 &&
              dep_adt_pattern_matches(type, ordinal - 1,
                                      &pattern->ctor_fields[0]));
    }
    return false;
  }
  return pattern->kind == PAT_CONSTRUCTOR && pattern->var_name &&
         ordinal < type->constructor_count &&
         strcmp(pattern->var_name, type->constructors[ordinal]) == 0;
}

static bool dep_union_guard_covers_type(const AST *guard, const char *name,
                                        Type *alternative) {
  if (!guard || guard->type != AST_LIST || guard->list.count != 2 ||
      !guard->list.items[0] || !guard->list.items[1] ||
      guard->list.items[0]->type != AST_SYMBOL ||
      guard->list.items[1]->type != AST_SYMBOL ||
      strcmp(guard->list.items[1]->symbol, name) != 0)
    return false;
  const char *predicate = guard->list.items[0]->symbol;
  Type *target = NULL;
  if (strcmp(predicate, "Int?") == 0)
    target = type_int();
  else if (strcmp(predicate, "Bool?") == 0)
    target = type_bool();
  else if (strcmp(predicate, "nil?") == 0 || strcmp(predicate, "__is-nil") == 0)
    target = type_nil();
  bool covers = target && type_is_subtype(alternative, target);
  type_free(target);
  return covers;
}

static bool dep_check_union_patterns_for_domain(DepCtx *ctx, AST *lambda,
                                                Type *domain) {
  AST *pm = lambda->lambda.pattern_match;
  if (!pm || pm->type != AST_PMATCH || pm->pmatch.clause_count == 0)
    return true;
  if (!domain || domain->kind != TYPE_UNION)
    return true;
  if (lambda->lambda.param_count != 1) {
    const char *domain_name = type_to_string(domain);
    dep_error_set_id(
        ctx, MON_DIAG_UNION_PATTERNS_MULTIPLE_PARAMETERS, lambda->line,
        lambda->column,
        "checked matching of union type %s is not supported for functions "
        "with multiple parameters",
        domain_name);
    return false;
  }

  for (int i = 0; i < domain->list_count; i++) {
    Type *alternative = domain->list_types[i];
    bool covered = false;
    for (int clause_index = 0;
         clause_index < pm->pmatch.clause_count && !covered; clause_index++) {
      ASTPMatchClause *clause = &pm->pmatch.clauses[clause_index];
      if (clause->pattern_count < 1)
        continue;
      ASTPattern *pattern = &clause->patterns[0];
      if (pattern->kind != PAT_VAR && pattern->kind != PAT_WILDCARD)
        continue;
      if (dep_clause_has_total_guards(clause)) {
        covered = true;
        continue;
      }
      for (int guard_index = 0; guard_index < clause->guard_count && !covered;
           guard_index++)
        covered = dep_union_guard_covers_type(clause->guard_conds[guard_index],
                                              lambda->lambda.params[0].name,
                                              alternative);
    }
    if (!covered) {
      const char *domain_name = type_to_string(domain);
      const char *missing_name = type_to_string(alternative);
      dep_error_set_id(ctx, MON_DIAG_NON_EXHAUSTIVE_UNION_PATTERNS,
                       lambda->line, lambda->column,
                       "non-exhaustive union patterns for %s; missing: %s",
                       domain_name, missing_name);
      return false;
    }
  }
  return true;
}

static bool dep_check_single_union_coverage(DepCtx *ctx, AST *lambda) {
  if (!lambda->lambda.pattern_match)
    return true;
  for (int i = 0; i < lambda->lambda.param_count; i++) {
    if (!lambda->lambda.params[i].type_name)
      continue;
    char *source = dep_type_parse_source(lambda->lambda.params[i].type_name);
    Type *domain = source ? type_from_name(source) : NULL;
    free(source);
    bool valid = dep_check_union_patterns_for_domain(ctx, lambda, domain);
    type_free(domain);
    if (!valid)
      return false;
  }
  return true;
}

static bool dep_check_nested_union_patterns(DepCtx *ctx, AST *ast,
                                            Type *domain) {
  if (!ast)
    return true;
  if (ast->type == AST_LAMBDA && ast->lambda.pattern_match)
    return dep_check_union_patterns_for_domain(ctx, ast, domain);
  if (ast->type == AST_LIST) {
    for (size_t i = 0; i < ast->list.count; i++)
      if (!dep_check_nested_union_patterns(ctx, ast->list.items[i], domain))
        return false;
  } else if (ast->type == AST_ARRAY) {
    for (size_t i = 0; i < ast->array.element_count; i++)
      if (!dep_check_nested_union_patterns(ctx, ast->array.elements[i], domain))
        return false;
  }
  return true;
}

static bool dep_check_finite_coverage(DepCtx *ctx, AST *lambda) {
  AST *pm = lambda->lambda.pattern_match;
  if (!pm || pm->type != AST_PMATCH || pm->pmatch.clause_count == 0)
    return true;

  const FiniteTypeSetEntry **domains =
      calloc((size_t)lambda->lambda.param_count, sizeof(*domains));
  const DepAdtType **adt_domains =
      calloc((size_t)lambda->lambda.param_count, sizeof(*adt_domains));
  size_t *member_counts =
      calloc((size_t)lambda->lambda.param_count, sizeof(*member_counts));
  bool *coverage_columns =
      calloc((size_t)lambda->lambda.param_count, sizeof(*coverage_columns));
  for (int ci = 0; ci < pm->pmatch.clause_count; ci++) {
    ASTPMatchClause *clause = &pm->pmatch.clauses[ci];
    for (int pi = 0;
         pi < clause->pattern_count && pi < lambda->lambda.param_count; pi++) {
      PatternKind kind = clause->patterns[pi].kind;
      if (kind != PAT_WILDCARD && kind != PAT_VAR)
        coverage_columns[pi] = true;
    }
  }
  size_t tuple_count = 1;
  int finite_columns = 0;
  for (int i = 0; i < lambda->lambda.param_count; i++) {
    if (!coverage_columns[i])
      continue;
    const char *type_name = lambda->lambda.params[i].type_name;
    char *expanded_type =
        type_name ? reader_type_syntax_expand(type_name) : NULL;
    const char *lookup_name = expanded_type ? expanded_type : type_name;
    if (expanded_type) {
      char *application = strchr(expanded_type, ' ');
      if (application)
        *application = '\0';
    }
    domains[i] = lookup_name ? finite_type_set_lookup(lookup_name) : NULL;
    if (finite_type_set_is_integer_family(domains[i]))
      domains[i] = NULL;
    adt_domains[i] =
        domains[i] || !type_name ? NULL : dep_adt_type_lookup(ctx, lookup_name);
    free(expanded_type);
    if (adt_domains[i] && !adt_domains[i]->unary_recursive) {
      bool has_nested_pattern = false;
      for (int ci = 0; ci < pm->pmatch.clause_count; ci++) {
        ASTPMatchClause *clause = &pm->pmatch.clauses[ci];
        if (i < clause->pattern_count &&
            clause->patterns[i].kind == PAT_CONSTRUCTOR &&
            clause->patterns[i].ctor_field_count > 0) {
          has_nested_pattern = true;
          break;
        }
      }
      /* This finite projection tracks constructor heads, not the domains of
       * arbitrary ADT fields. Treating nested fields as if they matched the
       * whole constructor marks later, distinct clauses as redundant. */
      if (has_nested_pattern) {
        /* Keep this column refutable so the conservative projection check
         * below sees its unsupported nested field constraints. */
        adt_domains[i] = NULL;
        continue;
      }
    }
    if (!domains[i] && !adt_domains[i])
      continue;
    finite_columns++;
    size_t member_count =
        domains[i] ? domains[i]->member_count
                   : dep_adt_coverage_member_count(adt_domains[i], lambda, i);
    member_counts[i] = member_count;
    if (member_count > 0 && tuple_count <= 1048576 / member_count)
      tuple_count *= member_count;
    else {
      dep_error_set_id(ctx, MON_DIAG_DEPENDENT_PATTERN_MATRIX_TOO_LARGE,
                       lambda->line, lambda->column,
                       "finite pattern matrix is too large to check");
      free(coverage_columns);
      free(member_counts);
      free(adt_domains);
      free(domains);
      return false;
    }
  }
  if (finite_columns == 0) {
    free(coverage_columns);
    free(member_counts);
    free(adt_domains);
    free(domains);
    return true;
  }

  /* A finite projection cannot prove usefulness when another column has
   * refutable patterns over an unknown/infinite domain. Defer until that
   * domain also has a set semantics instead of emitting false positives. */
  for (int ci = 0; ci < pm->pmatch.clause_count; ci++) {
    ASTPMatchClause *clause = &pm->pmatch.clauses[ci];
    for (int pi = 0;
         pi < clause->pattern_count && pi < lambda->lambda.param_count; pi++) {
      if (!domains[pi] && !adt_domains[pi] && coverage_columns[pi]) {
        free(coverage_columns);
        free(member_counts);
        free(adt_domains);
        free(domains);
        return true;
      }
    }
  }

  bool *covered = calloc(tuple_count, sizeof(bool));
  for (int ci = 0; ci < pm->pmatch.clause_count; ci++) {
    ASTPMatchClause *clause = &pm->pmatch.clauses[ci];
    bool useful = false;
    for (size_t tuple = 0; tuple < tuple_count; tuple++) {
      size_t cursor = tuple;
      bool matches = true;
      for (int pi = lambda->lambda.param_count - 1; pi >= 0; pi--) {
        const FiniteTypeSetEntry *domain = domains[pi];
        const DepAdtType *adt_domain = adt_domains[pi];
        if (!coverage_columns[pi] || (!domain && !adt_domain))
          continue;
        size_t member_count = member_counts[pi];
        size_t ordinal = cursor % member_count;
        cursor /= member_count;
        if (pi >= clause->pattern_count ||
            (domain ? !dep_finite_pattern_matches(&domain->members[ordinal],
                                                  &clause->patterns[pi])
                    : !dep_adt_pattern_matches(adt_domain, ordinal,
                                               &clause->patterns[pi]))) {
          matches = false;
          break;
        }
      }
      if (matches && !covered[tuple]) {
        useful = true;
        /* Guarded clauses are not total unless an unguarded clause
         * proves the same row; conservatively leave them uncovered. */
        if (dep_clause_has_total_guards(clause))
          covered[tuple] = true;
      }
    }
    if (!useful && dep_clause_has_total_guards(clause)) {
      if (getenv("MONAD_DEP_DEBUG")) {
        char *lambda_json = ast_to_json(lambda);
        fprintf(stderr, "[dep-coverage-debug] line=%d params=%d clause=%d\n",
                lambda->line, lambda->lambda.param_count, ci + 1);
        if (lambda_json) {
          fprintf(stderr, "  lambda=%s\n", lambda_json);
          free(lambda_json);
        }
        for (int parameter = 0; parameter < lambda->lambda.param_count;
             parameter++)
          fprintf(stderr, "  param%d=%s:%s\n", parameter,
                  lambda->lambda.params[parameter].name
                      ? lambda->lambda.params[parameter].name
                      : "_",
                  lambda->lambda.params[parameter].type_name
                      ? lambda->lambda.params[parameter].type_name
                      : "<none>");
        for (int clause_index = 0; clause_index < pm->pmatch.clause_count;
             clause_index++) {
          ASTPMatchClause *debug_clause = &pm->pmatch.clauses[clause_index];
          fprintf(stderr, "  clause%d:", clause_index + 1);
          for (int pattern_index = 0;
               pattern_index < debug_clause->pattern_count; pattern_index++)
            fprintf(stderr, " [%d:%s]",
                    debug_clause->patterns[pattern_index].kind,
                    debug_clause->patterns[pattern_index].var_name
                        ? debug_clause->patterns[pattern_index].var_name
                        : "_");
          fputc('\n', stderr);
        }
      }
      const char *type_name = "finite product";
      if (finite_columns == 1)
        for (int pi = 0; pi < lambda->lambda.param_count; pi++)
          if (domains[pi] || adt_domains[pi]) {
            type_name = domains[pi] ? domains[pi]->name : adt_domains[pi]->name;
            break;
          }
      const char *pattern_name =
          clause->patterns[0].var_name ? clause->patterns[0].var_name : "_";
      dep_error_set_id(ctx, MON_DIAG_REDUNDANT_DEPENDENT_PATTERN_CLAUSE,
                       lambda->line, lambda->column,
                       "redundant pattern clause %d for %s: %s", ci + 1,
                       type_name, pattern_name);
      free(covered);
      free(coverage_columns);
      free(member_counts);
      free(adt_domains);
      free(domains);
      return false;
    }
  }

  for (size_t tuple = 0; tuple < tuple_count; tuple++) {
    if (covered[tuple])
      continue;
    if (finite_columns == 1) {
      int column = 0;
      while (column < lambda->lambda.param_count && !coverage_columns[column])
        column++;
      const FiniteTypeSetEntry *domain = domains[column];
      const DepAdtType *adt_domain = adt_domains[column];
      MonDiagnosticId id = adt_domain
                               ? MON_DIAG_NON_EXHAUSTIVE_DEPENDENT_ADT_PATTERNS
                               : MON_DIAG_NON_EXHAUSTIVE_FINITE_PATTERNS;
      dep_error_set_id(
          ctx, id, lambda->line, lambda->column,
          "non-exhaustive patterns for %s; missing: %s",
          domain ? domain->name : adt_domain->name,
          domain ? domain->members[tuple].spelling
                 : adt_domain->constructors
                       [adt_domain->unary_recursive
                            ? (tuple == 0 ? adt_domain->zero_constructor
                                          : adt_domain->successor_constructor)
                            : tuple]);
    } else {
      dep_error_set_id(ctx, MON_DIAG_NON_EXHAUSTIVE_FINITE_PRODUCT_PATTERNS,
                       lambda->line, lambda->column,
                       "non-exhaustive patterns for finite product");
    }
    free(covered);
    free(coverage_columns);
    free(member_counts);
    free(adt_domains);
    free(domains);
    return false;
  }
  free(covered);
  free(coverage_columns);
  free(member_counts);
  free(adt_domains);
  free(domains);
  return true;
}

static bool dep_pattern_lambda_binds_parameter(const AST *lambda, int index,
                                               const char *name) {
  if (!lambda || lambda->type != AST_LAMBDA || !lambda->lambda.pattern_match ||
      lambda->lambda.pattern_match->type != AST_PMATCH ||
      lambda->lambda.pattern_match->pmatch.clause_count == 0 || !name)
    return false;
  const ASTPMatchClause *clause =
      &lambda->lambda.pattern_match->pmatch.clauses[0];
  if (index < 0 || index >= clause->pattern_count)
    return false;
  const ASTPattern *pattern = &clause->patterns[index];
  return pattern->kind == PAT_VAR && pattern->var_name &&
         strcmp(pattern->var_name, name) == 0;
}

static bool dep_validate_pattern_coverage(DepCtx *ctx, AST *ast) {
  if (!ast)
    return true;
  if (ast->type == AST_LAMBDA) {
    if (getenv("MONAD_DEP_DEBUG") && ast->line == 1232) {
      fprintf(stderr, "[dep-function-debug] params=%d return=%s\n",
              ast->lambda.param_count,
              ast->lambda.return_type ? ast->lambda.return_type : "(none)");
      for (int i = 0; i < ast->lambda.param_count; i++)
        fprintf(stderr, "[dep-function-debug] param%d=%s:%s\n", i,
                ast->lambda.params[i].name ? ast->lambda.params[i].name : "_",
                ast->lambda.params[i].type_name
                    ? ast->lambda.params[i].type_name
                    : "(none)");
    }
    /* A function signature and an explicit Gamma are the same telescope.
     * Reuse its universe check and fresh-name invariant rather than letting
     * arbitrary value expressions masquerade as parameter annotations. */
    AST *gamma = ast_new_set();
    for (int i = 0; i < ast->lambda.param_count; i++) {
      ASTParam *parameter = &ast->lambda.params[i];
      if (!parameter->type_name)
        continue;
      char generated_name[64];
      const char *context_name = parameter->name;
      for (int j = 0; j < i; j++)
        if (ast->lambda.params[j].type_name &&
            strcmp(parameter->name, ast->lambda.params[j].name) == 0) {
          if (!ast->lambda.pattern_match ||
              dep_pattern_lambda_binds_parameter(ast, i, parameter->name)) {
            dep_error_set_id(ctx, MON_DIAG_DUPLICATE_DEPENDENT_BINDER,
                             ast->line, ast->column,
                             "duplicate binder '%s' in function context",
                             parameter->name);
            ast_free(gamma);
            return false;
          }
          /* Pattern-derived lambda parameters can inherit the same spelling
           * from distinct refutable patterns (for example `nil nil`). Those
           * spellings are not binders in the function telescope. Give only
           * the shadowed context slot a fresh internal name; source pattern
           * bindings remain governed by the PMatch tree. */
          snprintf(generated_name, sizeof(generated_name),
                   "__dep_pattern_arg_%d", i);
          context_name = generated_name;
          break;
        }
      if (strncmp(parameter->type_name, "Bindings ", 9) == 0) {
        Type *bindings = type_from_name(parameter->type_name);
        bool valid_bindings =
            type_is_bindings(bindings) && bindings->app_arg->kind == TYPE_LIST;
        for (int field_index = 0;
             valid_bindings && field_index < bindings->app_arg->list_count;
             field_index++) {
          Type *field = bindings->app_arg->list_types[field_index];
          if (!field || field->kind != TYPE_APP || !field->app_constructor ||
              strncmp(field->app_constructor, "Binding_", 8) != 0 ||
              !field->app_arg) {
            valid_bindings = false;
            break;
          }
          const char *field_name = field->app_constructor + 8;
          for (size_t previous = 0; previous < gamma->set.element_count;
               previous++) {
            AST *declaration = gamma->set.elements[previous];
            if (declaration && declaration->type == AST_JUDGMENT &&
                declaration->judgment.expression &&
                declaration->judgment.expression->type == AST_SYMBOL &&
                strcmp(declaration->judgment.expression->symbol, field_name) ==
                    0) {
              valid_bindings = false;
              break;
            }
          }
          const char *field_type = type_to_string(field->app_arg);
          AST *annotation = field_type ? dep_parse_type_text(field_type) : NULL;
          if (!valid_bindings || !annotation) {
            ast_free(annotation);
            valid_bindings = false;
            break;
          }
          AST *declaration = ast_new_judgment(
              ast_new_set(), ast_new_symbol(field_name), NULL, annotation);
          declaration->line = ast->line;
          declaration->column = ast->column;
          if (gamma->set.element_count == gamma->set.element_capacity) {
            gamma->set.element_capacity *= 2;
            gamma->set.elements =
                realloc(gamma->set.elements, gamma->set.element_capacity *
                                                 sizeof(*gamma->set.elements));
            if (!gamma->set.elements)
              READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                              ast->column,
                              "out of memory checking parameter context");
          }
          gamma->set.elements[gamma->set.element_count++] = declaration;
        }
        type_free(bindings);
        if (!valid_bindings) {
          ast_free(gamma);
          dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_BINDING_CONTEXT,
                           ast->line, ast->column,
                           "invalid binding context in function parameter '%s'",
                           parameter->name);
          return false;
        }
        continue;
      }
      char *source = dep_type_parse_source(parameter->type_name);
      AST *annotation = dep_parse_type_text(source);
      free(source);
      if (!annotation) {
        ast_free(gamma);
        dep_error_set_id(ctx, MON_DIAG_DEPENDENT_BINDING_NEEDS_TYPE, ast->line,
                         ast->column, "binding '%s' requires an actual type",
                         parameter->name);
        return false;
      }
      AST *declaration = ast_new_judgment(
          ast_new_set(), ast_new_symbol(context_name), NULL, annotation);
      declaration->line = ast->line;
      declaration->column = ast->column;
      if (gamma->set.element_count == gamma->set.element_capacity) {
        gamma->set.element_capacity *= 2;
        gamma->set.elements =
            realloc(gamma->set.elements,
                    gamma->set.element_capacity * sizeof(*gamma->set.elements));
        if (!gamma->set.elements)
          READER_ERROR_ID(MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                          ast->column,
                          "out of memory checking parameter context");
      }
      gamma->set.elements[gamma->set.element_count++] = declaration;
    }
    DepCtx *signature = dep_ctx_child(ctx);
    signature->reject_unbound = true;
    signature->allow_implicit_type_vars = true;
    bool valid = dep_surface_gamma_push(signature, gamma);
    if (getenv("MONAD_DEP_DEBUG") && !valid) {
      for (int i = 0; i < ast->lambda.param_count; i++)
        fprintf(stderr, "[dep-gamma-debug] %s : %s\n",
                ast->lambda.params[i].name ? ast->lambda.params[i].name : "_",
                ast->lambda.params[i].type_name
                    ? ast->lambda.params[i].type_name
                    : "(none)");
      if (!valid)
        fprintf(stderr, "[dep-gamma-debug] error=%s\n", signature->error_msg);
    }
    if (!valid)
      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_FUNCTION_CONTEXT,
                       ast->line, ast->column,
                       "invalid function binding context: %s",
                       signature->had_error ? signature->error_msg
                                            : "annotation is not a type");
    dep_ctx_free(signature);
    ast_free(gamma);
    if (!valid)
      return false;
    Type *signature_union = NULL;
    if (ast->lambda.param_count == 1 && ast->lambda.params[0].type_name) {
      char *source = dep_type_parse_source(ast->lambda.params[0].type_name);
      signature_union = source ? type_from_name(source) : NULL;
      free(source);
      if (signature_union && signature_union->kind != TYPE_UNION) {
        type_free(signature_union);
        signature_union = NULL;
      }
    }
    if (signature_union && !ast->lambda.pattern_match) {
      for (int i = 0; i < ast->lambda.body_count; i++) {
        if (!dep_check_nested_union_patterns(ctx, ast->lambda.body_exprs[i],
                                             signature_union)) {
          type_free(signature_union);
          return false;
        }
      }
    }
    type_free(signature_union);
    if (!dep_check_indexed_adt_coverage(ctx, ast))
      return false;
    if (!dep_check_single_union_coverage(ctx, ast))
      return false;
    if (!dep_check_finite_coverage(ctx, ast))
      return false;
    for (int i = 0; i < ast->lambda.body_count; i++)
      if (!dep_validate_pattern_coverage(ctx, ast->lambda.body_exprs[i]))
        return false;
  }
  if (ast->type == AST_LIST)
    for (size_t i = 0; i < ast->list.count; i++)
      if (!dep_validate_pattern_coverage(ctx, ast->list.items[i]))
        return false;
  return true;
}

static void dep_warning_message_append(char *message, size_t capacity,
                                       size_t *length, const char *format,
                                       ...) {
  if (*length >= capacity)
    return;

  va_list args;
  va_start(args, format);
  int written = vsnprintf(message + *length, capacity - *length, format, args);
  va_end(args);
  if (written < 0)
    return;

  size_t remaining = capacity - *length;
  *length += (size_t)written < remaining ? (size_t)written : remaining - 1;
}

static void dep_report_unsolved_metavariables(DepCtx *ctx, int unsolved) {
  bool legacy_enabled = getenv("MONAD_DEP_WARNINGS") != NULL;
  MonDiagnosticPolicy policy = ctx->diagnostic_policy;
  if (legacy_enabled)
    policy.categories_enabled |= MON_WARNING_CATEGORY_UNSOLVED_METAVARIABLES;
  if (!mon_diag_warning_enabled(&policy, MON_DIAG_UNSOLVED_METAVARIABLES))
    return;

  char message[4096];
  size_t length = 0;
  message[0] = '\0';
  dep_warning_message_append(message, sizeof(message), &length,
                             "%d unsolved metavariable(s) remain", unsolved);

  for (int i = 0; i < ctx->mctx->count; i++) {
    if (ctx->mctx->entries[i].state != META_UNSOLVED ||
        ctx->mctx->entries[i].level_solution)
      continue;

    MetaEntry *entry = &ctx->mctx->entries[i];
    dep_warning_message_append(
        message, sizeof(message), &length, "\n  ?%d [%s] at depth %d",
        entry->id, entry->hint ? entry->hint : "unknown", entry->depth);
  }

  if (mon_diag_emit(stderr, &policy, MON_DIAG_UNSOLVED_METAVARIABLES,
                    ctx->filename, 0, 0, 0, 0, message) &&
      ctx->diagnostic_failed)
    *ctx->diagnostic_failed = true;
}

static const char *dep_toplevel_definition_name(const AST *ast) {
  if (!ast)
    return NULL;
  if (ast->type == AST_LAMBDA)
    return ast->lambda.alias_name;
  if (ast->type != AST_LIST || ast->list.count < 2 || !ast->list.items[0] ||
      ast->list.items[0]->type != AST_SYMBOL)
    return NULL;

  const AST *name = ast->list.items[0];
  if (strcmp(name->symbol, "define") == 0) {
    if (ast->list.count < 3)
      return NULL;
    name = ast->list.items[1];
    if (name && name->type == AST_LIST && name->list.count > 0)
      name = name->list.items[0];
  } else if (strcmp(name->symbol, "var") == 0) {
    name = ast->list.items[1];
  }
  return name && name->type == AST_SYMBOL ? name->symbol : NULL;
}

bool dep_register_toplevel_signature(DepCtx *ctx, AST *signature, AST **unit,
                                     size_t unit_count,
                                     size_t signature_index) {
  if (!ctx || !signature || signature->is_primitive ||
      signature->type != AST_JUDGMENT || !signature->judgment.context ||
      signature->judgment.context->type != AST_SET ||
      signature->judgment.context->set.element_count != 0 ||
      signature->judgment.equal_to || !signature->judgment.expression ||
      signature->judgment.expression->type != AST_SYMBOL ||
      !signature->judgment.expression->symbol ||
      !signature->judgment.claimed_type || !unit ||
      signature_index >= unit_count)
    return true;

  const char *name = signature->judgment.expression->symbol;
  bool has_later_definition = false;
  for (size_t i = signature_index + 1; i < unit_count; i++) {
    const char *definition_name = dep_toplevel_definition_name(unit[i]);
    if (definition_name && strcmp(definition_name, name) == 0) {
      has_later_definition = true;
      break;
    }
  }
  if (!has_later_definition)
    return true;

  DepTypeVarMap *type_vars = NULL;
  Term *type_term = dep_term_of_type_ast_scoped(
      ctx, signature->judgment.claimed_type, &type_vars);
  if (type_term)
    type_term = dep_generalize_type_signature(ctx, type_term, type_vars);
  dep_type_var_map_free(type_vars);
  if (!type_term || !dep_infer_sort(ctx, type_term)) {
    if (!ctx->had_error)
      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                       signature->line, signature->column,
                       "top-level signature for '%s' is not a type", name);
    return false;
  }

  Value *type = dep_eval(type_term, ctx->env, ctx->mctx);
  dep_env_declare(ctx->globals, name, type);
  DepEnvEntry *entry = dep_env_lookup(ctx->globals, name);
  if (!entry) {
    dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, signature->line,
                     signature->column,
                     "could not register top-level signature for '%s'", name);
    return false;
  }
  entry->forward_signature = true;
  /* Π closures in the type value retain type_term, matching the ownership
   * convention used by the other dependent global-signature registrations. */
  return true;
}

static const char *dep_core_primitive_signature(const char *name) {
  static const struct {
    const char *name;
    const char *signature;
  } signatures[] = {
      {"primFloatInequality", "Float → Float → Bool"},
      {"primFloatEquality", "Float → Float → Bool"},
      {"primFloatLess", "Float → Float → Bool"},
      {"primFloatIsInfinite", "Float → Bool"},
      {"primFloatIsNaN", "Float → Bool"},
      {"primFloatIsNegativeZero", "Float → Bool"},
      {"primFloatIsSafeInteger", "Float → Bool"},
      {"primFloatToWord64", "Float → Data.Maybe.Maybe Word64"},
      {"primNatToFloat", "Nat → Float"},
      {"primIntToFloat", "Int → Float"},
      {"primFloatRound", "Float → Data.Maybe.Maybe Int"},
      {"primFloatFloor", "Float → Data.Maybe.Maybe Int"},
      {"primFloatCeiling", "Float → Data.Maybe.Maybe Int"},
      {"primFloatToRatio", "Float → Σ Int (λ _ → Int)"},
      {"primRatioToFloat", "Int → Int → Float"},
      {"primFloatDecode", "Float → Data.Maybe.Maybe (Σ Int (λ _ → Int))"},
      {"primFloatEncode", "Int → Int → Data.Maybe.Maybe Float"},
      {"primShowFloat", "Float → String"},
      {"primFloatPlus", "Float → Float → Float"},
      {"primFloatMinus", "Float → Float → Float"},
      {"primFloatTimes", "Float → Float → Float"},
      {"primFloatDiv", "Float → Float → Float"},
      {"primFloatPow", "Float → Float → Float"},
      {"primFloatNegate", "Float → Float"},
      {"primFloatSqrt", "Float → Float"},
      {"primFloatExp", "Float → Float"},
      {"primFloatLog", "Float → Float"},
      {"primFloatSin", "Float → Float"},
      {"primFloatCos", "Float → Float"},
      {"primFloatTan", "Float → Float"},
      {"primFloatASin", "Float → Float"},
      {"primFloatACos", "Float → Float"},
      {"primFloatATan", "Float → Float"},
      {"primFloatATan2", "Float → Float → Float"},
      {"primFloatSinh", "Float → Float"},
      {"primFloatCosh", "Float → Float"},
      {"primFloatTanh", "Float → Float"},
      {"primFloatASinh", "Float → Float"},
      {"primFloatACosh", "Float → Float"},
      {"primFloatATanh", "Float → Float"},
      {"primByteCharToNat", "Char → Nat"},
      {"primNatToChar", "Nat → Char"},
      {"primNonnegativeIntToNat", "Int → Nat"},
      {"primCharEquality", "Char → Char → Bool"},
      {"primIsLower", "Char → Bool"},
      {"primIsDigit", "Char → Bool"},
      {"primIsAlpha", "Char → Bool"},
      {"primIsSpace", "Char → Bool"},
      {"primIsAscii", "Char → Bool"},
      {"primIsLatin1", "Char → Bool"},
      {"primIsPrint", "Char → Bool"},
      {"primIsHexDigit", "Char → Bool"},
      {"primToUpper", "Char → Char"},
      {"primToLower", "Char → Char"},
      {"primCharToNatInjective", "(a : Char) → (b : Char) → "
                                 "primCharToNat a ≡ primCharToNat b → a ≡ b"},
      {"primStringUncons", "String → Maybe (Σ Char (λ _ → String))"},
      {"primStringToList", "String → List Char"},
      {"primStringFromList", "List Char → String"},
      {"primStringToListInjective", "(a : String) → (b : String) → "
                                    "primStringToList a ≡ "
                                    "primStringToList b → a ≡ b"},
      {"primStringFromListInjective",
       "(a : List Char) → (b : List Char) → "
       "primStringFromList a ≡ primStringFromList b → a ≡ b"},
      {"primStringAppend", "String → String → String"},
      {"primStringEquality", "String → String → Bool"},
      {"primShowChar", "Char → String"},
      {"primShowString", "String → String"},
      {"primShowNat", "Nat → String"},
      {"primShowInteger", "Int → String"},
      {"primWord64ToNat", "Word64 → Nat"},
      {"primWord64FromNat", "Nat → Word64"},
      {"primWord64ToNatInjective",
       "(a : Word64) → (b : Word64) → "
       "primWord64ToNat a ≡ primWord64ToNat b → a ≡ b"},
  };
  for (size_t i = 0; i < sizeof(signatures) / sizeof(signatures[0]); i++)
    if (strcmp(name, signatures[i].name) == 0)
      return signatures[i].signature;
  return NULL;
}

static const char *dep_imported_primitive_signature(const char *name) {
  if (name && strcmp(name, "primStringUncons") == 0)
    return "String → Data.Maybe.Maybe (Σ Char (λ _ → String))";
  return dep_core_primitive_signature(name);
}

static bool dep_validate_primitive_contract(DepCtx *ctx, AST *ast) {
  AST *name_ast = ast->judgment.expression;
  if (!name_ast || name_ast->type != AST_SYMBOL || !name_ast->symbol ||
      !ast->judgment.claimed_type) {
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, ast->line,
                     ast->column,
                     "primitive declaration requires a name and type");
    return false;
  }

  const char *name = name_ast->symbol;
  Term *declared_term = dep_term_of_type_ast(ctx, ast->judgment.claimed_type);
  if (!declared_term) {
    dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, ast->line,
                     ast->column, "primitive '%s' has an invalid type contract",
                     name);
    return false;
  }

  Value *declared_type = dep_eval(declared_term, ctx->env, ctx->mctx);
  Value *implemented_type = NULL;
  Term *set_type_term = NULL;
  EvalEnv *empty_env = NULL;
  AST *implementation_ast = NULL;
  Term *implementation_term = NULL;
  if (strcmp(name, "Set") == 0) {
    set_type_term =
        term_pi("ℓ", term_fvar("Level"), term_type(level_succ(level_var(0))),
                IMPLICIT_EXPLICIT);
    empty_env = eval_env_empty();
    implemented_type = dep_eval(set_type_term, empty_env, ctx->mctx);
  } else {
    DepEnvEntry *entry = dep_env_lookup(ctx->globals, name);
    if (entry && entry->compiler_owned_primitive)
      implemented_type = entry->type;
    else if (dep_core_primitive_signature(name)) {
      implementation_ast =
          dep_parse_type_text(dep_core_primitive_signature(name));
      implementation_term = implementation_ast
                                ? dep_term_of_type_ast(ctx, implementation_ast)
                                : NULL;
      if (implementation_term)
        implemented_type = dep_eval(implementation_term, ctx->env, ctx->mctx);
    }
  }

  bool implemented = implemented_type != NULL;
  ConvCtx conversion = conv_ctx_make(ctx, ctx->depth);
  bool exact = implemented &&
               dep_conv(&conversion, implemented_type, declared_type, NULL);
  if (!exact) {
    if (!implemented)
      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                       ast->line, ast->column,
                       "primitive '%s' has no compiler-owned implementation",
                       name);
    else
      dep_error_set_id(
          ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, ast->line,
          ast->column,
          "primitive '%s' declaration does not match its compiler-owned type: "
          "%s",
          name,
          conversion.error_msg[0] ? conversion.error_msg
                                  : "types are not definitionally equal");
  }

  if (exact && !dep_env_lookup(ctx->globals, name)) {
    /* A valid primitive is also a dependent global for later declarations in
     * this module. The declared type was checked against the compiler-owned
     * implementation above; keep the source term alive because Pi closures
     * in the evaluated Value retain it. */
    dep_env_declare(ctx->globals, name, declared_type);
    dep_mark_compiler_owned_primitive(ctx->globals, name);
    declared_term = NULL;
  }

  /* The compiled-in signature is independent of the source declaration and
   * prevents a primitive from self-authorizing its type. Source terms not
   * retained by the validated global binding can now be released. */
  ast_free(implementation_ast);
  term_free(implementation_term);
  eval_env_free(empty_env);
  term_free(set_type_term);
  term_free(declared_term);
  return exact;
}

static char *dep_host_type_alias_target(DepCtx *ctx, const char *alias_name,
                                        const char *target_name) {
  if (!ctx || !alias_name || !target_name)
    return NULL;

  const char *atom_start = target_name;
  while (*atom_start == ' ' || *atom_start == '\t' || *atom_start == '(')
    atom_start++;
  const char *atom_end = atom_start;
  while (*atom_end && *atom_end != ' ' && *atom_end != '\t' &&
         *atom_end != ')' && *atom_end != ']' && *atom_end != ',' &&
         *atom_end != '(')
    atom_end++;
  const char *last_separator = NULL;
  for (const char *at = atom_start; at < atom_end; at++)
    if (*at == '.')
      last_separator = at;
  if (!last_separator || last_separator + 1 == atom_end)
    return NULL;

  size_t short_name_length = (size_t)(atom_end - last_separator - 1);
  if (strlen(alias_name) == short_name_length &&
      memcmp(alias_name, last_separator + 1, short_name_length) == 0)
    return NULL;
  static const char prefix[] = "__type_";
  size_t internal_name_length = sizeof(prefix) - 1 + short_name_length;
  char *internal_name = malloc(internal_name_length + 1);
  if (!internal_name)
    return NULL;
  memcpy(internal_name, prefix, sizeof(prefix) - 1);
  memcpy(internal_name + sizeof(prefix) - 1, last_separator + 1,
         short_name_length);
  internal_name[internal_name_length] = '\0';
  bool imported = dep_env_lookup(ctx->globals, internal_name) != NULL;
  free(internal_name);
  if (!imported)
    return NULL;

  size_t source_atom_length = (size_t)(atom_end - atom_start);
  size_t target_length = strlen(target_name);
  size_t rewritten_length =
      target_length - source_atom_length + short_name_length;
  char *rewritten = malloc(rewritten_length + 1);
  if (!rewritten)
    return NULL;
  size_t leading_length = (size_t)(atom_start - target_name);
  memcpy(rewritten, target_name, leading_length);
  memcpy(rewritten + leading_length, last_separator + 1, short_name_length);
  memcpy(rewritten + leading_length + short_name_length, atom_end,
         target_length - leading_length - source_atom_length);
  rewritten[rewritten_length] = '\0';
  return rewritten;
}

Term *dep_toplevel(DepCtx *ctx, AST *ast, Term **out_type) {
  if (!ast)
    return NULL;

  if (ast->type == AST_JUDGMENT && ast->is_primitive) {
    if (!dep_validate_primitive_contract(ctx, ast))
      return NULL;
    Type *unit_type = type_unit();
    if (out_type)
      *out_type = term_embed(type_clone(unit_type));
    return term_embed(unit_type);
  }

  if (ast->type == AST_JUDGMENT) {
    AST *name = ast->judgment.expression;
    if (!ast->is_primitive && ast->judgment.context &&
        ast->judgment.context->type == AST_SET &&
        ast->judgment.context->set.element_count == 0 &&
        !ast->judgment.equal_to && name && name->type == AST_SYMBOL) {
      DepEnvEntry *signature = dep_env_lookup(ctx->globals, name->symbol);
      if (signature && signature->forward_signature) {
        Type *unit_type = type_unit();
        if (out_type)
          *out_type = term_embed(type_clone(unit_type));
        return term_embed(unit_type);
      }
    }

    char error[2048] = {0};
    if (!dep_check_surface_judgment(ctx, ast, error, sizeof(error))) {
      if (!ctx->had_error)
        dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                         ast->line, ast->column, "%s",
                         error[0] ? error : "typing judgment is not derivable");
      return NULL;
    }
    DepDerivation *checked = dep_take_surface_derivation(ctx);
    dep_derivation_free(checked);
    Type *proof = type_app("Proof", type_unknown());
    if (out_type)
      *out_type = term_embed(type_clone(proof));
    return term_embed(proof);
  }

  if (ast->type == AST_DATA)
    dep_register_data_type(ctx, ast);

  if (ast->type == AST_DATA && !dep_validate_indexed_data(ctx, ast))
    return NULL;

  if (!dep_validate_pattern_coverage(ctx, ast))
    return NULL;

  if (ast->type == AST_TYPE_SET) {
    if (!finite_type_set_register_ast(ast->type_set.name, ast->type_set.members,
                                      ast->type_set.member_count)) {
      return NULL;
    }

    Type *finite =
        type_finite_set(ast->type_set.name, ast->type_set.member_count);
    dep_env_define(ctx->globals, ast->type_set.name, val_universe_n(0),
                   term_embed(type_clone(finite)),
                   val_embed(type_clone(finite)), true);
    for (size_t i = 0; i < ast->type_set.member_count; i++) {
      if (ast->type_set.members[i]->type != AST_SYMBOL)
        continue;
      const char *member = ast->type_set.members[i]->symbol;
      dep_env_define(ctx->globals, member, val_embed(type_clone(finite)),
                     term_embed(type_clone(finite)),
                     val_embed(type_clone(finite)), true);
    }
    if (out_type)
      *out_type = term_type_n(0);
    Term *witness = ast->type_set.members[0]->type == AST_SYMBOL
                        ? term_fvar(ast->type_set.members[0]->symbol)
                        : term_embed(type_clone(finite));
    type_free(finite);
    return witness;
  }

  /* Intercept top-level (type Name { x in T | pred }) refinement definitions */
  if (ast->type == AST_REFINEMENT) {
    Type *declared_representation = type_from_name(ast->refinement.name);
    bool fixed_integer_representation =
        declared_representation &&
        (declared_representation->kind == TYPE_I8 ||
         declared_representation->kind == TYPE_U8 ||
         declared_representation->kind == TYPE_I16 ||
         declared_representation->kind == TYPE_U16 ||
         declared_representation->kind == TYPE_I32 ||
         declared_representation->kind == TYPE_U32 ||
         declared_representation->kind == TYPE_I64 ||
         declared_representation->kind == TYPE_U64 ||
         declared_representation->kind == TYPE_I128 ||
         declared_representation->kind == TYPE_U128);
    if (fixed_integer_representation) {
      char internal_name[320];
      snprintf(internal_name, sizeof(internal_name), "__type_%s",
               ast->refinement.name);
      if (!dep_env_lookup(ctx->globals, internal_name))
        dep_env_declare(ctx->globals, internal_name, val_universe_n(0));
      if (out_type)
        *out_type = term_type_n(0);
      type_free(declared_representation);
      return term_fvar("True");
    }
    type_free(declared_representation);

    /*
     * The HM declaration pass runs after dependent checking but before
     * refinement codegen.  Publish the refinement's ground-type bridge
     * here so annotations using the new name are resolvable during that
     * intervening pass.
     */
    char *host_alias_target = dep_host_type_alias_target(
        ctx, ast->refinement.name, ast->refinement.base_type);
    type_alias_register_parameterized(
        ast->refinement.name,
        (const char *const *)ast->refinement.type_parameters,
        ast->refinement.type_parameter_count,
        host_alias_target ? host_alias_target : ast->refinement.base_type);
    free(host_alias_target);
    if (ast->refinement.alias_name && ast->refinement.alias_name[0])
      type_alias_register(ast->refinement.alias_name, ast->refinement.name);

    /* A simple `type A = B` declaration is a transparent dependent alias,
     * not a refinement over the embedded Int fallback. Preserve B's actual
     * kernel identity so later primitive contracts and dependent signatures
     * cannot silently treat an opaque ADT alias as an unrelated scalar. */
    if (!ast->refinement.predicate &&
        ast->refinement.type_parameter_count == 0) {
      AST *target_ast = dep_parse_type_text(ast->refinement.base_type);
      Term *target_term =
          target_ast ? dep_term_of_type_ast(ctx, target_ast) : NULL;
      Value *target_sort =
          target_term ? dep_infer_sort(ctx, target_term) : NULL;
      Value *target_value =
          target_term ? dep_eval(target_term, ctx->env, ctx->mctx) : NULL;
      if (!target_term || !target_sort || !target_value) {
        ast_free(target_ast);
        term_free(target_term);
        if (!ctx->had_error)
          dep_error_set_id(
              ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT, ast->line,
              ast->column, "type alias '%s' has an invalid target '%s'",
              ast->refinement.name,
              ast->refinement.base_type ? ast->refinement.base_type : "?");
        return NULL;
      }

      char internal_name[320];
      snprintf(internal_name, sizeof(internal_name), "__type_%s",
               ast->refinement.name);
      dep_env_define(ctx->globals, internal_name, target_sort, target_term,
                     target_value, false);
      dep_env_define(ctx->globals, ast->refinement.name, target_sort,
                     term_fvar(internal_name), target_value, false);
      type_alias_mark_transparent(ast->refinement.name);
      if (ast->refinement.alias_name && ast->refinement.alias_name[0]) {
        dep_env_define(ctx->globals, ast->refinement.alias_name, target_sort,
                       term_fvar(internal_name), target_value, false);
        type_alias_mark_transparent(ast->refinement.alias_name);
      }
      if (out_type)
        *out_type = dep_quote(target_sort, ctx->depth, ctx->mctx);
      /* target_term retains target_ast as source provenance and may contain
       * closures referencing its subterms. The dependent environment owns the
       * term; keep its parsed source alive for the same lifetime. */
      return term_fvar("True");
    }

    if (ast->refinement.predicate &&
        !refinement_pred_name(ast->refinement.name)) {
      char pred_name[256];
      snprintf(pred_name, sizeof(pred_name), "%s?", ast->refinement.name);
      refinement_register(ast->refinement.name, pred_name,
                          ast->refinement.base_type, ast->refinement.predicate,
                          ast->refinement.var);
    }

    Type *base_ground = type_from_name(ast->refinement.base_type);
    if (!base_ground)
      base_ground = type_int();
    Term *base_term = term_embed(base_ground);
    Value *base_val = val_embed(base_ground);

    /* Register __type_Name so field type lookups work */
    char type_name[256];
    snprintf(type_name, sizeof(type_name), "__type_%s", ast->refinement.name);
    dep_env_define(ctx->globals, type_name, val_universe_n(0),
                   term_clone(base_term), val_embed(type_clone(base_ground)),
                   true);

    /* Register the full name (e.g. "Natural") as the base embed type */
    dep_env_define(ctx->globals, ast->refinement.name, val_universe_n(0),
                   term_clone(base_term), base_val, true);

    /* Register the alias (e.g. "N") as the same base embed type */
    if (ast->refinement.alias_name && strlen(ast->refinement.alias_name) > 0) {
      dep_env_define(ctx->globals, ast->refinement.alias_name,
                     val_universe_n(0), term_clone(base_term),
                     val_embed(type_clone(base_ground)), true);
    }

    if (out_type)
      *out_type = term_type_n(0);
    return term_fvar("True");
  }

  /* Intercept top-level (layout ...) */
  if (ast->type == AST_LAYOUT) {
    char type_name[256];
    snprintf(type_name, sizeof(type_name), "__type_%s", ast->layout.name);
    dep_env_declare(ctx->globals, type_name, val_universe_n(0));

    Term *ctor_ty = term_fvar(type_name);
    for (int i = ast->layout.field_count - 1; i >= 0; i--) {
      ASTLayoutField *f = &ast->layout.fields[i];
      Term *dom = NULL;
      if (f->is_array) {
        dom = term_hole();
      } else {
        AST *tast = parse(f->type_name);
        dom = dep_term_of_type_ast(ctx, tast);
        ast_free(tast);
      }

      char acc_name[256];
      snprintf(acc_name, sizeof(acc_name), "__field_%s_%d", ast->layout.name,
               i);

      Term *acc_ty = term_pi("v", term_fvar(type_name), term_clone(dom),
                             IMPLICIT_EXPLICIT);
      EvalEnv *empty_env1 = eval_env_empty();
      Value *acc_val_ty = dep_eval(acc_ty, empty_env1, ctx->mctx);
      eval_env_free(empty_env1);
      dep_env_declare(ctx->globals, acc_name, acc_val_ty);
      /* DO NOT FREE acc_ty: acc_val_ty captures its body in a closure! */

      /* Use purely synthetic internal variable names to prevent shadowing user
       * variables */
      char synthetic_pname[64];
      snprintf(synthetic_pname, sizeof(synthetic_pname), "__ctor_p%d", i);
      ctor_ty = term_pi(synthetic_pname, dom, ctor_ty, IMPLICIT_EXPLICIT);
    }

    char ctor_name[256];
    snprintf(ctor_name, sizeof(ctor_name), "__ctor_%s", ast->layout.name);

    EvalEnv *empty_env2 = eval_env_empty();
    Value *ctor_val_ty = dep_eval(ctor_ty, empty_env2, ctx->mctx);
    eval_env_free(empty_env2);

    dep_env_declare(ctx->globals, ctor_name, ctor_val_ty);
    /* DO NOT FREE ctor_ty: ctor_val_ty captures its body in a closure! */

    return term_fvar("True");
  }

  /* Intercept top-level (data ...) */
  if (ast->type == AST_DATA) {
    char type_name[256];
    snprintf(type_name, sizeof(type_name), "__type_%s", ast->data.name);
    Value *data_kind = val_universe_n(0);
    if (ast->data.kind_signature) {
      AST *kind_ast = dep_parse_type_text(ast->data.kind_signature);
      Term *kind_term = NULL;
      bool bare_level_zero_sort = kind_ast && ast->data.parameter_count == 0 &&
                                  kind_ast->type == AST_SYMBOL &&
                                  kind_ast->symbol &&
                                  strcmp(kind_ast->symbol, "Set") == 0;
      if (bare_level_zero_sort) {
        /* A bare Set in a datatype kind is the level-zero sort, even when
         * the imported namespace also contains the parameterized Data.Set
         * family. */
        kind_term = term_type_n(0);
      } else if (kind_ast && ast->data.parameter_count > 0) {
        DepTypeVarMap *type_vars = NULL;
        Term **domains =
            calloc((size_t)ast->data.parameter_count, sizeof(*domains));
        if (!domains) {
          dep_error_set_id(ctx, MON_DIAG_FRONTEND_OUT_OF_MEMORY, ast->line,
                           ast->column,
                           "out of memory elaborating datatype telescope");
          return NULL;
        }
        bool telescope_valid = true;
        for (int i = 0; i < ast->data.parameter_count; i++) {
          AST *domain_ast =
              dep_parse_type_text(ast->data.parameters[i].type_name);
          domains[i] = domain_ast ? dep_term_of_type_ast_scoped_depth(
                                        ctx, domain_ast, &type_vars, i)
                                  : NULL;
          bool is_level = dep_ast_is_level_type(domain_ast);
          DepTypeVarMap *binding =
              domains[i]
                  ? dep_type_var_map_bind_term(
                        &type_vars, ast->data.parameters[i].name, i, is_level)
                  : NULL;
          if (!domains[i] || !binding) {
            telescope_valid = false;
            if (!ctx->had_error)
              dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_TYPING_JUDGMENT,
                               ast->line, ast->column,
                               "invalid datatype parameter '%s'",
                               ast->data.parameters[i].name);
            break;
          }
          binding->term_type = term_clone(domains[i]);
        }
        if (telescope_valid)
          kind_term = dep_term_of_type_ast_scoped_depth(
              ctx, kind_ast, &type_vars, ast->data.parameter_count);
        if (kind_term) {
          for (int i = ast->data.parameter_count - 1; i >= 0; i--)
            kind_term = term_pi(
                ast->data.parameters[i].name, domains[i], kind_term,
                ast->data.parameters[i].is_implicit ? IMPLICIT_IMPLICIT
                                                    : IMPLICIT_EXPLICIT);
        }
        free(domains);
        dep_type_var_map_free(type_vars);
      } else if (kind_ast) {
        kind_term = dep_term_of_type_ast(ctx, kind_ast);
      }
      if (kind_term) {
        EvalEnv *kind_env = eval_env_empty();
        data_kind = dep_eval(kind_term, kind_env, ctx->mctx);
        eval_env_free(kind_env);
        /* data_kind closures retain kind_term/kind_ast. */
      }
    }
    dep_env_declare(ctx->globals, type_name, data_kind);

    for (int i = 0; i < ast->data.constructor_count; i++) {
      ASTDataConstructor *c = &ast->data.constructors[i];
      if (!c->name)
        continue;
      if (c->type_signature) {
        AST *signature_ast = dep_parse_type_text(c->type_signature);
        DepTypeVarMap *type_vars = NULL;
        Term *constructor_type = signature_ast
                                     ? dep_term_of_type_ast_scoped_depth(
                                           ctx, signature_ast, &type_vars, 0)
                                     : NULL;
        if (constructor_type) {
          constructor_type =
              dep_generalize_type_signature(ctx, constructor_type, type_vars);
          char ctor_name[256];
          snprintf(ctor_name, sizeof(ctor_name), "__ctor_%s", c->name);
          EvalEnv *constructor_env = eval_env_empty();
          Value *constructor_value_type =
              dep_eval(constructor_type, constructor_env, ctx->mctx);
          eval_env_free(constructor_env);
          dep_env_declare(ctx->globals, ctor_name, constructor_value_type);
          /* Constructor closures retain their parsed source signature. */
        }
        dep_type_var_map_free(type_vars);
        if (constructor_type)
          continue;
      }
      /* Build result type: if data has type params, apply them.
       * data Maybe a => __type_Maybe applied to fresh meta for a */
      Term *ctor_result = term_fvar(type_name);
      bool indexed_constructor = dep_is_indexed_family(ctx, ast->data.name);
      if (c->result_type) {
        AST *result_ast = dep_parse_type_text(c->result_type);
        if (result_ast) {
          term_free(ctor_result);
          ctor_result = dep_term_of_type_ast(ctx, result_ast);
          /* Result terms retain source pointers in this elaborator;
           * keep the tiny parsed AST alive with the term. */
        }
      }
      /* For parameterized types, the constructor returns the applied type.
       * We represent Maybe a as __type_Maybe for now (monomorphic codegen). */
      Term *ctor_ty = ctor_result;
      for (int j = c->field_count - 1; j >= 0; j--) {
        const char *ftype_str = c->field_types[j];
        Term *dom = NULL;
        /* Check if the field type is a type parameter of the data type */
        bool is_type_param = false;
        if (ftype_str) {
          for (int tp = 0; tp < ast->data.type_param_count; tp++) {
            if (ast->data.type_params[tp] &&
                strcmp(ftype_str, ast->data.type_params[tp]) == 0) {
              is_type_param = true;
              break;
            }
          }
        }
        if (is_type_param) {
          /* Type parameter 'a' is erased to Universe at the dep level.
           * Codegen handles it via pointer indirection (opaque/generic).
           * We do NOT call meta_fresh here — the meta would be immediately
           * unsolved and term_pi wrapping it causes dep_eval to return a
           * VAL_META domain, which is correct but unnecessary overhead.
           * A TERM_HOLE is lighter and has identical semantics here. */
          dom = term_hole();
        } else {
          if (!ftype_str) {
            dom = term_hole();
          } else {
            AST *tast = ast->data.kind_signature
                            ? dep_parse_type_text(ftype_str)
                            : parse(ftype_str);
            dom = dep_term_of_type_ast(ctx, tast);
            ast_free(tast);
          }
        }

        char acc_name[256];
        pmatch_field_accessor_name(acc_name, sizeof(acc_name), c->name, j);
        /* A GADT field projection is only available from values in
         * this constructor's indexed result, not from the bare family
         * head. Keeping that domain is the equality refinement used
         * when a pattern branch projects its fields. */
        /* Every projection belongs to its constructor's family. Preserve
         * the refined result for indexed families and the family head for
         * ordinary ADTs; an unconstrained hole lets one constructor's field
         * accessor accept values from an unrelated type. */
        Term *accessor_domain = term_clone(ctor_result);
        Term *acc_ty =
            term_pi("v", accessor_domain, term_clone(dom), IMPLICIT_EXPLICIT);
        EvalEnv *empty_env1 = eval_env_empty();
        Value *acc_val_ty = dep_eval(acc_ty, empty_env1, ctx->mctx);
        eval_env_free(empty_env1);
        dep_env_declare(ctx->globals, acc_name, acc_val_ty);
        /* DO NOT FREE acc_ty: acc_val_ty captures its body in a closure! */

        char pname[32];
        snprintf(pname, sizeof(pname), "__ctor_p%d", j);
        ctor_ty = term_pi(pname, dom, ctor_ty, IMPLICIT_EXPLICIT);
      }
      /* Full binder names matter when the result indices are refined.
       * Unrefined kind-indexed families still retain their parsed field
       * domains and result application above; their implicit parameters
       * are not runtime constructor arguments. */
      if (indexed_constructor && c->type_signature) {
        AST *signature_ast = dep_parse_type_text(c->type_signature);
        Term *signature_ty =
            signature_ast ? dep_term_of_type_ast(ctx, signature_ast) : NULL;
        if (signature_ty)
          ctor_ty = signature_ty;
        /* The dependent value below may close over this syntax tree. */
      }
      char ctor_name[256];
      snprintf(ctor_name, sizeof(ctor_name), "__ctor_%s", c->name);
      EvalEnv *empty_env2 = eval_env_empty();
      Value *ctor_val_ty = dep_eval(ctor_ty, empty_env2, ctx->mctx);
      eval_env_free(empty_env2);
      dep_env_declare(ctx->globals, ctor_name, ctor_val_ty);
      /* DO NOT FREE ctor_ty: ctor_val_ty captures its body in a closure! */
    }
    return term_fvar("True");
  }

  /* Intercept top-level (define name value) */
  if (ast->type == AST_LIST && ast->list.count >= 3 &&
      ast->list.items[0]->type == AST_SYMBOL &&
      strcmp(ast->list.items[0]->symbol, "define") == 0) {

    AST *name_ast = ast->list.items[1];
    AST *val_ast = ast->list.items[2];

    /* Support typed variable binding: (define [name :: Type] value)
     * The bracket list has the name at position 0 and, when present,
     * an explicit "::"-chain type annotation (e.g. Arr :: 16384 :: U8)
     * in the remaining positions. Capture that annotation BEFORE we
     * collapse name_ast down to the bare symbol, otherwise the type
     * is silently discarded and the variable's type gets inferred
     * from the value expression instead (e.g. [] becomes a zero-size
     * array of an unconstrained element type, which later collapses
     * to Int — breaking 'count' and any other Arr-specific codegen). */
    Type *declared_type = NULL;
    AST *dependent_type_ast = NULL;
    if (name_ast->type == AST_LIST && name_ast->list.count >= 1 &&
        name_ast->list.items[0]->type == AST_SYMBOL) {
      declared_type = parse_type_annotation(name_ast);
      dependent_type_ast = dep_annotation_dependent_type_ast(ctx, name_ast);
      name_ast = name_ast->list.items[0];
    }

    if (name_ast->type != AST_SYMBOL) {
      dep_error_set_id(ctx, MON_DIAG_INVALID_DEPENDENT_DEFINITION_NAME,
                       name_ast->line, name_ast->column,
                       "expected symbol for define");
      return NULL;
    }
    DepEnvEntry *forward_signature =
        dep_env_lookup(ctx->globals, name_ast->symbol);
    bool check_forward_signature =
        forward_signature && forward_signature->forward_signature;

    Term *val_term = dep_term_of_ast(ctx, val_ast);
    if (!val_term)
      return NULL;

    Value *ty;
    if (declared_type) {
      Value *declared_val = val_embed(declared_type);
      Value *check_type = declared_val;
      if (dependent_type_ast) {
        Term *dependent_type_term =
            dep_term_of_type_ast(ctx, dependent_type_ast);
        if (dependent_type_term)
          check_type = dep_eval(dependent_type_term, ctx->env, ctx->mctx);
      }
      /* The dependent kernel's arithmetic primitive is intentionally
       * Int-specific; Float arithmetic is validated by HM/codegen and
       * already has explicit coercion rules there.  Keep typed Float
       * definitions on that established path instead of rejecting
       * valid signatures such as Float -> Float. */
      bool skip_float_check = dep_type_contains_float(declared_type);
      if (!skip_float_check &&
          (!dep_check(ctx, val_term, check_type) || ctx->had_error)) {
        term_free(val_term);
        return NULL;
      }
      if (!skip_float_check && val_ast->type == AST_LAMBDA)
        val_ast->lambda.dependent_signature_validated = true;
      /* Keep the kernel representation for dependent annotations in the
       * global environment. Storing the HM nominal type here discards the
       * family application, so later references cannot inhabit dependent
       * constructor fields even though the definition was checked against
       * the exact dependent type above. */
      ty = dependent_type_ast ? check_type : declared_val;
    } else if (check_forward_signature &&
               !dep_lambda_annotation_contains_float(val_ast)) {
      if (!dep_check(ctx, val_term, forward_signature->type) ||
          ctx->had_error) {
        term_free(val_term);
        return NULL;
      }
      ty = forward_signature->type;
    } else if (dep_lambda_annotation_contains_float(val_ast)) {
      /* Float arithmetic is owned by HM/codegen (the dependent
       * bootstrap primitive remains Int-shaped).  Preserve the
       * definition as an opaque dependent value while its annotated
       * source type is checked by the ordinary inference pass. */
      ty = val_embed(type_unknown());
    } else {
      ty = dep_infer(ctx, val_term);
      if (!ty || ctx->had_error) {
        term_free(val_term);
        return NULL;
      }
      if (val_ast->type == AST_LAMBDA) {
        for (int parameter = 0; parameter < val_ast->lambda.param_count;
             parameter++) {
          if (val_ast->lambda.params[parameter].type_name) {
            val_ast->lambda.dependent_signature_validated = true;
            break;
          }
        }
        if (val_ast->lambda.return_type)
          val_ast->lambda.dependent_signature_validated = true;
      }
    }

    /* Evaluate to resolve metas, then quote to get the fully elaborated core
     * term */
    Value *raw_val = dep_eval(val_term, ctx->env, ctx->mctx);
    Term *elaborated_term = dep_quote(raw_val, 0, ctx->mctx);

    /* Evaluate the elaborated term so closures point to safe, persistent memory
     * owned by the DepEnv, instead of the transient val_term that main.c will
     * free. */
    Value *elaborated_val = dep_eval(elaborated_term, ctx->env, ctx->mctx);

    /* Re-base the inferred type onto a persistent term so closures survive
     * val_term being freed */
    Term *ty_term = dep_quote(ty, 0, ctx->mctx);
    EvalEnv *empty_env = eval_env_empty();
    Value *persistent_ty = dep_eval(ty_term, empty_env, ctx->mctx);
    eval_env_free(empty_env);

    /* Define the actual elaborated term in the environment */
    dep_env_define(ctx->globals, name_ast->symbol, persistent_ty,
                   elaborated_term, elaborated_val, ast->is_opaque);

    if (out_type) {
      Term *ty_term = dep_quote(ty, ctx->depth, ctx->mctx);
      *out_type = dep_normalise(ty_term, ctx->env, ctx->mctx);
      term_free(ty_term);
    }

    return val_term;
  }

  // 1. Surface → pre-term
  Term *t = dep_term_of_ast(ctx, ast);
  if (!t)
    return NULL;

  // 2. Bidirectional inference
  Value *ty = dep_infer(ctx, t);
  if (!ty || ctx->had_error) {
    return NULL;
  }

  // 3. Verify all metavariables were solved
  if (!meta_all_solved(ctx->mctx)) {
    int unsolved = 0;
    for (int i = 0; i < ctx->mctx->count; i++)
      if (ctx->mctx->entries[i].state == META_UNSOLVED &&
          !ctx->mctx->entries[i].level_solution)
        unsolved++;

    dep_report_unsolved_metavariables(ctx, unsolved);
  }

  // 4. (HM Bridging is now natively executed during elaboration!)

  // 5. Normalise the result type for output
  if (out_type) {
    Term *ty_term = dep_quote(ty, ctx->depth, ctx->mctx);
    Term *nf = dep_normalise(ty_term, ctx->env, ctx->mctx);
    term_free(ty_term);
    *out_type = nf;
  }

  return t;
}

/// Builtins bootstrap

void dep_register_builtins(DepCtx *ctx) {
  DepEnv *env = ctx->globals;

  // Level : LevelUniv; level expressions have a distinct kernel sort rather
  // than being represented as ordinary Type 0 data.
  dep_env_declare(env, "Level", val_level_univ());
  dep_mark_compiler_owned_primitive(env, "Level");

  EvalEnv *level_env = eval_env_empty();
  Term *level_term = term_fvar("Level");
  Value *level_type = dep_eval(level_term, level_env, ctx->mctx);
  term_free(level_term);
  dep_env_declare(env, "lzero", level_type);
  dep_mark_compiler_owned_primitive(env, "lzero");

  Term *level_successor_type =
      term_pi("_", term_fvar("Level"), term_fvar("Level"), IMPLICIT_EXPLICIT);
  dep_env_declare(env, "lsuc",
                  dep_eval(level_successor_type, level_env, ctx->mctx));
  dep_mark_compiler_owned_primitive(env, "lsuc");

  Term *level_join_type = term_pi(
      "ℓ", term_fvar("Level"),
      term_pi("κ", term_fvar("Level"), term_fvar("Level"), IMPLICIT_EXPLICIT),
      IMPLICIT_EXPLICIT);
  dep_env_declare(env, "_⊔_", dep_eval(level_join_type, level_env, ctx->mctx));
  dep_mark_compiler_owned_primitive(env, "_⊔_");

  eval_env_free(level_env);

  // Nat : Type 0
  dep_env_define(env, "Nat", val_universe_n(0), term_nat(), val_nat(), true);

  // zero : Nat
  dep_env_define(env, "zero", val_nat(), term_zero(), val_zero(), true);

  // succ : Nat → Nat
  {
    Value *succ_ty = val_pi(
        "n", val_nat(), (Closure){.env = eval_env_empty(), .body = term_nat()},
        IMPLICIT_EXPLICIT);
    dep_env_declare(env, "succ", succ_ty);
  }

  // Embed all ground types from types.h at universe 0
  const char *ground_names[] = {"Int", "Float", "Char",   "String",  "I8",
                                "U8",  "I16",   "U16",    "I32",     "U32",
                                "I64", "U64",   "I128",   "U128",    "F32",
                                "F80", "Ratio", "Symbol", "Keyword", NULL};
  for (int i = 0; ground_names[i]; i++) {
    Type *g = type_from_name(ground_names[i]);
    if (g) {
      dep_env_define(env, ground_names[i], val_universe_n(0), term_embed(g),
                     val_embed(g), true);
    }
  }
  dep_mark_compiler_owned_primitive(env, "Float");

  // fst : Π{A: Type u}. Π{B: A → Type u}. Σ(x:A).B x → A
  // snd : Π{A: Type u}. Π{B: A → Type u}. Π(p: Σ(x:A).B x). B (fst p)
  // (These are axiomatic; their type is checked at call sites)
  dep_env_declare(env, "fst", val_universe_n(0)); // placeholder
  dep_env_declare(env, "snd", val_universe_n(0)); // placeholder

  // List Bootstrap (for Array Desugaring)
  dep_env_declare(env, "Nil", val_universe_n(0));  // placeholder
  dep_env_declare(env, "Cons", val_universe_n(0)); // placeholder

  // refl : Π{A: Type u}. Π{a: A}. a ≡ a
  dep_env_declare(env, "refl", val_universe_n(0)); // placeholder

  /* subst : Π{A: Type u}. Π{a b: A}. a ≡ b → Π(P: A→Type u). P a → P b */
  dep_env_declare(env, "subst", val_universe_n(0)); // placeholder

  // sym : Π{A:Type}. Π{a b:A}. a≡b → b≡a
  dep_env_declare(env, "sym", val_universe_n(0)); // placeholder

  // trans : Π{A:Type}. Π{a b c:A}. a≡b → b≡c → a≡c
  dep_env_declare(env, "trans", val_universe_n(0)); // placeholder

  // cong : Π{A B:Type}. Π(f:A→B). Π{a b:A}. a≡b → f a≡f b
  dep_env_declare(env, "cong", val_universe_n(0)); // placeholder

  // ── Standard Library Bootstrapping ─────────────────────────────
  Term *t_bool = term_embed(type_bool());
  Term *t_str = term_embed(type_string());
  Term *t_int = term_embed(type_int());

// Helper to generate A -> B
#define ARROW(a, b) term_pi("_", (a), (b), IMPLICIT_EXPLICIT)

  Term *bool_bool_bool =
      ARROW(term_clone(t_bool), ARROW(term_clone(t_bool), term_clone(t_bool)));
  Term *int_int_int =
      ARROW(term_clone(t_int), ARROW(term_clone(t_int), term_clone(t_int)));

  Term *poly_poly_bool = term_pi(
      "A", term_type_n(0),
      term_pi("_", term_bvar(0),
              term_pi("_", term_bvar(1), term_clone(t_bool), IMPLICIT_EXPLICIT),
              IMPLICIT_EXPLICIT),
      IMPLICIT_IMPLICIT);

  Term *poly_poly_poly = term_pi(
      "A", term_type_n(0),
      term_pi("_", term_bvar(0),
              term_pi("_", term_bvar(1), term_bvar(2), IMPLICIT_EXPLICIT),
              IMPLICIT_EXPLICIT),
      IMPLICIT_IMPLICIT);

  /* Π{A : Type}. A -> A */
  Term *poly_identity =
      term_pi("A", term_type_n(0),
              term_pi("_", term_bvar(0), term_bvar(1), IMPLICIT_EXPLICIT),
              IMPLICIT_IMPLICIT);

  /* Π{A : Type}. A -> Bool */
  Term *poly_bool =
      term_pi("A", term_type_n(0),
              term_pi("_", term_bvar(0), term_clone(t_bool), IMPLICIT_EXPLICIT),
              IMPLICIT_IMPLICIT);

  /* Π{A : Type}. A -> Int */
  Term *poly_int =
      term_pi("A", term_type_n(0),
              term_pi("_", term_bvar(0), term_clone(t_int), IMPLICIT_EXPLICIT),
              IMPLICIT_IMPLICIT);

  /* Π{A : Type}. A -> Int -> A */
  Term *poly_drop = term_pi(
      "A", term_type_n(0),
      term_pi("_", term_bvar(0),
              term_pi("_", term_clone(t_int), term_bvar(2), IMPLICIT_EXPLICIT),
              IMPLICIT_EXPLICIT),
      IMPLICIT_IMPLICIT);

  EvalEnv *ee = eval_env_empty();

  // Math & Logic
  /* Arithmetic is not unconstrained polymorphism.  Until dependent
   * typeclass dictionaries are represented here, give these primitives
   * their honest kernel type; otherwise Bool + Int is derivable. */
  dep_env_declare(env, "+", dep_eval(int_int_int, ee, NULL));
  dep_env_declare(env, "-", dep_eval(int_int_int, ee, NULL));
  dep_env_declare(env, "*", dep_eval(int_int_int, ee, NULL));
  dep_env_declare(env, "/", dep_eval(int_int_int, ee, NULL));
  Term *int_to_char = term_pi("_", term_embed(type_int()),
                              term_embed(type_char()), IMPLICIT_EXPLICIT);
  Term *char_to_int = term_pi("_", term_embed(type_char()),
                              term_embed(type_int()), IMPLICIT_EXPLICIT);
  dep_env_declare(env, "__cast_Int_to_Char", dep_eval(int_to_char, ee, NULL));
  dep_env_declare(env, "__cast_Char_to_Int", dep_eval(char_to_int, ee, NULL));
  /* Private representation primitive used by the core Semigroup Coll
   * instance.  Its public meaning and laws live in Data.Semigroup; the
   * dependent checker only needs the exact same-shaped append boundary. */
  dep_env_declare(env, "__rt_concat", dep_eval(poly_poly_poly, ee, NULL));
  dep_env_declare(env, "rt_coll_drop", dep_eval(poly_drop, ee, NULL));
  dep_env_declare(env, "rt_coll_head", dep_eval(poly_identity, ee, NULL));
  dep_env_declare(env, "rt_coll_empty", dep_eval(poly_identity, ee, NULL));
  dep_env_declare(env, "rt_coll_is_empty", dep_eval(poly_bool, ee, NULL));
  dep_env_declare(env, "__rt_count", dep_eval(poly_int, ee, NULL));
  dep_env_declare(env, "__rt_set_singleton", dep_eval(poly_bool, ee, NULL));
  /* The HM layer preserves the shared element index.  The dependent bridge
   * records the representation shape rather than pretending this is an
   * unconstrained A -> A primitive. */
  Type *set_elements_list = type_coll();
  set_elements_list->element_type = type_unknown();
  Term *set_elements_ty =
      ARROW(term_fvar("__type_Set"), term_embed(set_elements_list));
  dep_env_declare(env, "__rt_set_elements",
                  dep_eval(set_elements_ty, ee, NULL));
  dep_env_declare(env, "__rt_coll_map_closure",
                  dep_eval(poly_poly_poly, ee, NULL));
  dep_env_declare(env, "and", dep_eval(bool_bool_bool, ee, NULL));
  dep_env_declare(env, "or", dep_eval(bool_bool_bool, ee, NULL));

  dep_env_declare(env, ">=", dep_eval(poly_poly_bool, ee, NULL));
  dep_env_declare(env, "<=", dep_eval(poly_poly_bool, ee, NULL));
  dep_env_declare(env, ">", dep_eval(poly_poly_bool, ee, NULL));
  dep_env_declare(env, "<", dep_eval(poly_poly_bool, ee, NULL));
  dep_env_declare(env, "<:", dep_eval(poly_poly_bool, ee, NULL));
  dep_env_declare(env, "=", dep_eval(poly_poly_bool, ee, NULL));
  dep_env_declare(env, "!=", dep_eval(poly_poly_bool, ee, NULL));

  // show : Π{A : Type 0}. A -> String
  Term *show_ty =
      term_pi("A", term_type_n(0), ARROW(term_bvar(0), term_clone(t_str)),
              IMPLICIT_IMPLICIT);
  dep_env_declare(env, "show", dep_eval(show_ty, ee, NULL));

  eval_env_free(ee);

/*
 * TEMPORARY SHADOW PASS HACK:
 * We intentionally do NOT free the type terms (int_int_int, if_ty, etc.) here.
 * The NbE 'Closure' struct holds direct C pointers to these Term ASTs for lazy
 * evaluation. Freeing them causes a Use-After-Free memory corruption when the
 * type checker evaluates standard library calls later on!
 */
#undef ARROW
}

/// Error reporting

void dep_error_set_id(DepCtx *ctx, MonDiagnosticId id, int line, int col,
                      const char *fmt, ...) {
  if (!ctx || ctx->had_error)
    return;
  ctx->had_error = true;
  ctx->error_id = id;
  ctx->error_line = line;
  ctx->error_column = col;
  va_list args;
  va_start(args, fmt);
  vsnprintf(ctx->error_msg, sizeof(ctx->error_msg), fmt, args);
  va_end(args);
}

void dep_report_holes(DepCtx *ctx) {
  if (!ctx || !ctx->mctx)
    return;
  int hole_count = 0;
  for (int i = 0; i < ctx->mctx->count; i++) {
    MetaEntry *e = &ctx->mctx->entries[i];
    /* Only report metas that came from explicit ? holes */
    if (!e->hint)
      continue;
    bool is_hole = (strcmp(e->hint, "_") == 0 || strcmp(e->hint, "?") == 0);
    if (!is_hole)
      continue;
    hole_count++;
  }
  if (hole_count == 0)
    return;

  for (int i = 0; i < ctx->mctx->count; i++) {
    MetaEntry *e = &ctx->mctx->entries[i];
    if (!e->hint)
      continue;
    bool is_hole = (strcmp(e->hint, "_") == 0 || strcmp(e->hint, "?") == 0);
    if (!is_hole)
      continue;

    int line = 0, col = 0;
    const char *file = ctx->filename ? ctx->filename : "<unknown>";
    /* Try to recover source location from the meta's source term */
    /* We use depth as a proxy for now; real location needs Term->line */

    if (e->state == META_SOLVED) {
      Term *sol = e->solution;
      const char *sol_str = sol ? term_to_string(sol) : "?";
      char message[1024];
      snprintf(message, sizeof(message), "hole ?%d filled: %s", e->id, sol_str);
      (void)mon_diag_emit(stderr, &ctx->diagnostic_policy,
                          MON_DIAG_DEPENDENT_HOLE_SOLVED, file, (uint32_t)line,
                          (uint32_t)col, 0, 0, message);
    } else {
      /* Unsolved hole — show what type was expected */
      const char *ty_str = "unknown";
      if (e->type) {
        Term *qt = dep_quote(e->type, 0, ctx->mctx);
        ty_str = term_to_string(qt);
      }
      char message[1024];
      snprintf(message, sizeof(message), "hole ?%d has type: %s", e->id,
               ty_str);
      (void)mon_diag_emit(stderr, &ctx->diagnostic_policy,
                          MON_DIAG_DEPENDENT_HOLE_UNSOLVED, file,
                          (uint32_t)line, (uint32_t)col, 0, 0, message);
    }
  }
}

void dep_error_print(DepCtx *ctx) {
  if (!ctx || !ctx->had_error)
    return;
  MonDiagnosticId id = ctx->error_id;
  const char *message = ctx->error_msg;
  if (id == MON_DIAG_NONE) {
    id = MON_DIAG_INTERNAL_UNCLASSIFIED_DEPENDENT_ERROR;
    message =
        "the dependent checker recorded an error without diagnostic identity";
  }
  uint32_t line = ctx->error_line > 0 ? (uint32_t)ctx->error_line : 0;
  uint32_t column = ctx->error_column > 0 ? (uint32_t)ctx->error_column : 0;
  if (mon_diag_emit(stderr, &ctx->diagnostic_policy, id, ctx->filename, line,
                    column, line, 0, message) &&
      ctx->diagnostic_failed)
    *ctx->diagnostic_failed = true;
}

/// Pretty printing

void dep_print_term(Term *t) { printf("%s", term_to_string(t)); }

void dep_print_value(Value *v, MetaCtx *mctx) {
  if (!v) {
    printf("?");
    return;
  }
  Term *t = dep_quote(v, 0, mctx);
  printf("%s", term_to_string(t));
  term_free(t);
}

void dep_print_ctx(DepCtx *ctx) {
  printf("[dep context — depth %d]\n", ctx->depth);
  int i = ctx->depth - 1;
  for (DepCtxEntry *e = ctx->locals; e; e = e->next, i--) {
    printf("  %d  %s : ", i, e->name);
    dep_print_value(e->type, ctx->mctx);
    printf("\n");
  }
}

void dep_print_meta_ctx(MetaCtx *mctx) {
  if (!mctx)
    return;
  printf("[metavariables — %d total]\n", mctx->count);
  for (int i = 0; i < mctx->count; i++) {
    MetaEntry *e = &mctx->entries[i];
    printf("  ?%d [%s]", e->id,
           e->state == META_SOLVED ? "solved" : "UNSOLVED");
    if (e->hint)
      printf(" (%s)", e->hint);
    if (e->state == META_SOLVED) {
      printf(" = %s", term_to_string(e->solution));
    }
    printf("\n");
  }
}
