/// hir_sexp.c — bounded S-expression serialization and parsing of typed HIR
//// Canonical notation and grammar
#include "hir_sexp.h"
#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool errorf(char *err, size_t size, const char *fmt, ...) {
  if (err && size) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, size, fmt, ap);
    va_end(ap);
  }
  return false;
}

typedef struct {
  hir_sem_kind_t kind;
  const char *word;
} operator_t;
static const operator_t operators[] = {
    {HIR_SEM_ADD, "add"}, {HIR_SEM_SUB, "sub"}, {HIR_SEM_MUL, "mul"},
    {HIR_SEM_DIV, "div"}, {HIR_SEM_EQ, "eq"},   {HIR_SEM_LT, "lt"},
    {HIR_SEM_LE, "le"},   {HIR_SEM_GT, "gt"},   {HIR_SEM_GE, "ge"}};

static const char *type_word(hir_sem_type_t type) {
  switch (type) {
  case HIR_SEM_I64:
    return "Int";
  case HIR_SEM_BOOL:
    return "Bool";
  case HIR_SEM_OPTION_I64:
    return "OptionInt";
  case HIR_SEM_RESULT_I64:
    return "ResultIntInt";
  }
  return NULL;
}

/* Every node of the structural projection is written recursively only after
 * the verifier has bounded both depth and total expansion. */
static bool write_node(FILE *f, const hir_sem_tree_t *t, int id) {
  const hir_sem_node_t *n = &t->nodes[id];
  const char *op = NULL;
  for (size_t k = 0; k < sizeof operators / sizeof operators[0]; ++k)
    if (n->kind == operators[k].kind)
      op = operators[k].word;
  if (op) {
    if (fprintf(f, "(%s ", op) < 0 || !write_node(f, t, n->lhs) ||
        fputc(' ', f) == EOF || !write_node(f, t, n->rhs))
      return false;
    return fputc(')', f) != EOF;
  }
  switch (n->kind) {
  case HIR_SEM_LITERAL:
    return fprintf(f, "(int %" PRId64 ")", n->literal) >= 0;
  case HIR_SEM_REFERENCE:
    return fprintf(f, "(ref %s %s)", n->name, type_word(n->type)) >= 0;
  case HIR_SEM_NONE:
    return fputs("(none)", f) >= 0;
  case HIR_SEM_SOME:
  case HIR_SEM_OK:
  case HIR_SEM_ERR:
    if (fprintf(f, "(%s ",
                n->kind == HIR_SEM_SOME ? "some"
                : n->kind == HIR_SEM_OK ? "ok"
                                        : "err") < 0 ||
        !write_node(f, t, n->lhs))
      return false;
    return fputc(')', f) != EOF;
  case HIR_SEM_REGION:
  case HIR_SEM_DEFINE:
    if (fprintf(f, "(%s %s ", n->kind == HIR_SEM_REGION ? "region" : "def",
                n->name) < 0 ||
        !write_node(f, t, n->lhs))
      return false;
    if (n->kind == HIR_SEM_DEFINE &&
        (fputc(' ', f) == EOF || !write_node(f, t, n->rhs)))
      return false;
    return fputc(')', f) != EOF;
  case HIR_SEM_GUARD:
    if (fputs("(guard ", f) < 0 || !write_node(f, t, n->lhs) ||
        fputc(' ', f) == EOF || !write_node(f, t, n->rhs) ||
        fputc(' ', f) == EOF || !write_node(f, t, n->otherwise))
      return false;
    return fputc(')', f) != EOF;
  case HIR_SEM_MATCH_OPTION:
  case HIR_SEM_MATCH_RESULT:
    if (fputs(n->kind == HIR_SEM_MATCH_OPTION ? "(match-option "
                                              : "(match-result ",
              f) < 0 ||
        !write_node(f, t, n->lhs) || fprintf(f, " %s ", n->name) < 0 ||
        !write_node(f, t, n->rhs))
      return false;
    if (n->kind == HIR_SEM_MATCH_RESULT && fprintf(f, " %s", n->alt_name) < 0)
      return false;
    if (fputc(' ', f) == EOF || !write_node(f, t, n->otherwise))
      return false;
    return fputc(')', f) != EOF;
  default:
    return false;
  }
}

static bool write_equation(FILE *out, const hir_sem_tree_t *t) {
  if (fprintf(out, "(equation %s (params", t->equation_name) < 0)
    return false;
  for (size_t p = 0; p < t->param_count; p++) {
    if (fprintf(out, " (%s %s)", t->params[p].name,
                type_word(t->params[p].type)) < 0)
      return false;
  }
  return fputs(") ", out) >= 0 && write_node(out, t, t->root) &&
         fputs(")\n", out) >= 0 && !ferror(out);
}
bool hir_sem_write_sexp(FILE *out, const hir_sem_tree_t *t, char *err,
                        size_t size) {
  if (!out || !hir_sem_verify(t, err, size))
    return false;
  /* Preflight before writing to the caller stream: a HIR DAG can be compact
   * but expand into larger Lisp notation. The published reader and writer
   * must share the same byte budget or round-trip ceases to be guaranteed. */
  FILE *temporary = tmpfile();
  if (!temporary)
    return errorf(err, size, "HIR Lisp staging stream unavailable");
  bool ok = write_equation(temporary, t);
  long length = ok ? ftell(temporary) : -1;
  if (!ok || length < 0 || (uintmax_t)length > HIR_SEXP_MAX_BYTES) {
    fclose(temporary);
    return errorf(err, size,
                  "HIR Lisp structural serialization budget exceeded");
  }
  if (fseek(temporary, 0, SEEK_SET) != 0) {
    fclose(temporary);
    return errorf(err, size, "HIR Lisp staging seek failed");
  }
  unsigned char chunk[4096];
  size_t left = (size_t)length;
  while (left) {
    size_t take = left < sizeof chunk ? left : sizeof chunk;
    if (fread(chunk, 1, take, temporary) != take ||
        fwrite(chunk, 1, take, out) != take) {
      fclose(temporary);
      return errorf(err, size, "HIR Lisp output failure");
    }
    left -= take;
  }
  fclose(temporary);
  return true;
}

//// Reader: bounded lexemes, stack and atomic construction

typedef struct {
  const char *source;
  size_t pos, len;
  char *err;
  size_t err_len;
  hir_sem_tree_t *tree;
  size_t forms;
} reader_t;

static int bad(reader_t *r, const char *message) {
  errorf(r->err, r->err_len, "HIR Lisp offset %zu: %s", r->pos, message);
  return -1;
}
static void skip_ws(reader_t *r) {
  while (r->pos < r->len &&
         (r->source[r->pos] == ' ' || r->source[r->pos] == '\t' ||
          r->source[r->pos] == '\n' || r->source[r->pos] == '\r'))
    r->pos++;
}
static bool char_is(reader_t *r, char ch) {
  skip_ws(r);
  if (r->pos < r->len && r->source[r->pos] == ch) {
    r->pos++;
    return true;
  }
  return false;
}
static bool atom(reader_t *r, char dest[128]) {
  skip_ws(r);
  size_t start = r->pos;
  while (r->pos < r->len) {
    unsigned char c = (unsigned char)r->source[r->pos];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '?' || c == '!')
      r->pos++;
    else
      break;
  }
  size_t n = r->pos - start;
  if (!n || n >= 128) {
    bad(r, "missing or oversized symbol");
    return false;
  }
  memcpy(dest, r->source + start, n);
  dest[n] = '\0';
  return true;
}
static bool expect(reader_t *r, char c) {
  if (char_is(r, c))
    return true;
  bad(r, c == '(' ? "expected '('" : "expected ')'");
  return false;
}
static hir_sem_type_t read_type(reader_t *r) {
  char tok[128];
  if (!atom(r, tok))
    return 0;
  for (int i = HIR_SEM_I64; i <= HIR_SEM_RESULT_I64; i++)
    if (!strcmp(tok, type_word((hir_sem_type_t)i)))
      return (hir_sem_type_t)i;
  bad(r, "unknown type");
  return 0;
}
static bool read_i64(reader_t *r, int64_t *value) {
  char tok[128];
  if (!atom(r, tok))
    return false;
  size_t offset = tok[0] == '-' ? 1 : 0;
  if (!tok[offset]) {
    bad(r, "missing integer digits");
    return false;
  }
  for (size_t i = offset; tok[i]; i++)
    if (tok[i] < '0' || tok[i] > '9') {
      bad(r, "invalid integer literal");
      return false;
    }
  /* strtoimax checks signed overflow; int64_t is used across the IR. */
  errno = 0;
  char *end = NULL;
  intmax_t parsed = strtoimax(tok, &end, 10);
  if (errno == ERANGE || !end || *end || parsed < INT64_MIN ||
      parsed > INT64_MAX) {
    bad(r, "integer literal outside signed 64-bit range");
    return false;
  }
  *value = (int64_t)parsed;
  return true;
}
static int read_node(reader_t *r, unsigned depth) {
  if (depth >= HIR_SEM_MAX_DEPTH || ++r->forms > HIR_SEM_MAX_EXPANSION)
    return bad(r, "HIR structural expansion budget exceeded");
  if (!expect(r, '('))
    return -1;
  char op[128];
  if (!atom(r, op))
    return -1;
  int out = -1, a = -1, b = -1, c = -1;
  char name[128], alt[128];
  if (!strcmp(op, "int")) {
    int64_t v = 0;
    if (!read_i64(r, &v))
      return -1;
    out = hir_sem_literal(r->tree, v);
  } else if (!strcmp(op, "ref")) {
    if (!atom(r, name))
      return -1;
    hir_sem_type_t type = read_type(r);
    if (!type)
      return -1;
    out = hir_sem_reference(r->tree, name, type);
  } else if (!strcmp(op, "none")) {
    out = hir_sem_none(r->tree);
  } else if (!strcmp(op, "some") || !strcmp(op, "ok") || !strcmp(op, "err")) {
    a = read_node(r, depth + 1);
    if (a < 0)
      return -1;
    out = !strcmp(op, "some") ? hir_sem_some(r->tree, a)
          : !strcmp(op, "ok") ? hir_sem_ok(r->tree, a)
                              : hir_sem_err(r->tree, a);
  } else if (!strcmp(op, "def") || !strcmp(op, "region")) {
    if (!atom(r, name))
      return -1;
    a = read_node(r, depth + 1);
    if (a < 0)
      return -1;
    if (!strcmp(op, "region"))
      out = hir_sem_region(r->tree, name, a);
    else {
      b = read_node(r, depth + 1);
      if (b < 0)
        return -1;
      out = hir_sem_define(r->tree, name, a, b);
    }
  } else if (!strcmp(op, "guard")) {
    a = read_node(r, depth + 1);
    if (a < 0)
      return -1;
    b = read_node(r, depth + 1);
    if (b < 0)
      return -1;
    c = read_node(r, depth + 1);
    if (c < 0)
      return -1;
    out = hir_sem_guard(r->tree, a, b, c);
  } else if (!strcmp(op, "match-option")) {
    a = read_node(r, depth + 1);
    if (a < 0 || !atom(r, name))
      return -1;
    b = read_node(r, depth + 1);
    if (b < 0)
      return -1;
    c = read_node(r, depth + 1);
    if (c < 0)
      return -1;
    out = hir_sem_match_option(r->tree, a, name, b, c);
  } else if (!strcmp(op, "match-result")) {
    a = read_node(r, depth + 1);
    if (a < 0 || !atom(r, name))
      return -1;
    b = read_node(r, depth + 1);
    if (b < 0 || !atom(r, alt))
      return -1;
    c = read_node(r, depth + 1);
    if (c < 0)
      return -1;
    out = hir_sem_match_result(r->tree, a, name, b, alt, c);
  } else {
    bool found = false;
    hir_sem_kind_t kind = HIR_SEM_LITERAL;
    for (size_t i = 0; i < sizeof operators / sizeof operators[0]; i++)
      if (!strcmp(op, operators[i].word)) {
        found = true;
        kind = operators[i].kind;
        break;
      }
    if (!found)
      return bad(r, "unknown HIR Lisp form");
    a = read_node(r, depth + 1);
    if (a < 0)
      return -1;
    b = read_node(r, depth + 1);
    if (b < 0)
      return -1;
    out = hir_sem_binary(r->tree, kind, a, b);
  }
  if (out < 0)
    return bad(r, "ill-typed HIR constructor or node budget exceeded");
  if (!expect(r, ')'))
    return -1;
  return out;
}

bool hir_sem_parse_sexp(const char *source, hir_sem_tree_t *dest, char *err,
                        size_t cap) {
  if (!source || !dest || dest->equation_name || dest->nodes || dest->count ||
      dest->param_count || dest->capacity || dest->root)
    return errorf(err, cap, "HIR Lisp requires text and empty destination");
  size_t len = strnlen(source, HIR_SEXP_MAX_BYTES + 1);
  if (len > HIR_SEXP_MAX_BYTES)
    return errorf(err, cap, "HIR Lisp source byte budget exceeded");
  hir_sem_tree_t temp = {0};
  reader_t r = {.source = source,
                .pos = 0,
                .len = len,
                .err = err,
                .err_len = cap,
                .tree = &temp};
  char word[128], name[128];
  bool ok = false;
  if (!expect(&r, '(') || !atom(&r, word) || strcmp(word, "equation") != 0) {
    bad(&r, "expected equation form");
    goto done;
  }
  if (!atom(&r, name) || !hir_sem_init(&temp, name)) {
    bad(&r, "invalid equation name");
    goto done;
  }
  if (!expect(&r, '(') || !atom(&r, word) || strcmp(word, "params") != 0) {
    bad(&r, "expected params form");
    goto done;
  }
  while (!char_is(&r, ')')) {
    if (temp.param_count >= HIR_SEM_MAX_PARAMS || !expect(&r, '(') ||
        !atom(&r, name))
      goto done;
    hir_sem_type_t type = read_type(&r);
    if (!type || !expect(&r, ')') || !hir_sem_param(&temp, name, type)) {
      bad(&r, "invalid or duplicate parameter");
      goto done;
    }
  }
  int root = read_node(&r, 0);
  if (root < 0 || !expect(&r, ')'))
    goto done;
  skip_ws(&r);
  if (r.pos != r.len) {
    bad(&r, "unexpected trailing input");
    goto done;
  }
  if (!hir_sem_set_root(&temp, root) || !hir_sem_verify(&temp, err, cap)) {
    if (err && cap && !err[0])
      bad(&r, "invalid semantic equation root");
    goto done;
  }
  *dest = temp;
  memset(&temp, 0, sizeof(temp));
  ok = true;
done:
  hir_sem_free(&temp);
  return ok;
}
