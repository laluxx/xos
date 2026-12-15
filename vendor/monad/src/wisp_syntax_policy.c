#include "wisp_syntax_policy.h"

#include "compat.h"

#include <string.h>

#define WISP_FIXITY_CAPACITY 128
#define WISP_OPERATOR_NAME_CAPACITY 128

typedef struct {
  char name[WISP_OPERATOR_NAME_CAPACITY];
  int precedence;
  bool right_associative;
} WispFixity;

static MONAD_THREAD_LOCAL WispFixity registered_fixities[WISP_FIXITY_CAPACITY];
static MONAD_THREAD_LOCAL size_t registered_fixity_count;

static const WispFixity *registered_fixity(const char *name) {
  if (!name)
    return NULL;
  for (size_t i = registered_fixity_count; i > 0; i--)
    if (strcmp(registered_fixities[i - 1].name, name) == 0)
      return &registered_fixities[i - 1];
  return NULL;
}

const char *wisp_syntax_canonical_operator(const char *name) {
  if (!name)
    return NULL;
  if (strcmp(name, "&&") == 0)
    return "and";
  if (strcmp(name, "≠") == 0 || strcmp(name, "/=") == 0)
    return "!=";
  return name;
}

bool wisp_syntax_register_fixity(const char *name, int precedence,
                                 bool right_associative) {
  if (!name || !name[0] || precedence < 0 || precedence > 100 ||
      strlen(name) >= WISP_OPERATOR_NAME_CAPACITY)
    return false;
  for (size_t i = 0; i < registered_fixity_count; i++) {
    if (strcmp(registered_fixities[i].name, name) != 0)
      continue;
    registered_fixities[i].precedence = precedence;
    registered_fixities[i].right_associative = right_associative;
    return true;
  }
  if (registered_fixity_count == WISP_FIXITY_CAPACITY)
    return false;
  WispFixity *entry = &registered_fixities[registered_fixity_count++];
  size_t name_length = strlen(name);
  memcpy(entry->name, name, name_length + 1);
  entry->precedence = precedence;
  entry->right_associative = right_associative;
  return true;
}

void wisp_syntax_clear_registered_fixities(void) {
  registered_fixity_count = 0;
}

int wisp_syntax_operator_precedence(const char *name) {
  if (!name)
    return -1;
  name = wisp_syntax_canonical_operator(name);
  const WispFixity *fixity = registered_fixity(name);
  if (fixity)
    return fixity->precedence;
  if (strcmp(name, "$") == 0)
    return 0;
  if (strcmp(name, "<-") == 0)
    return 1;
  if (strcmp(name, "|>") == 0)
    return 1;
  if (strcmp(name, "or") == 0)
    return 1;
  if (strcmp(name, "and") == 0)
    return 2;
  if (strcmp(name, "=") == 0 || strcmp(name, "!=") == 0 ||
      strcmp(name, "≠") == 0 || strcmp(name, "<") == 0 ||
      strcmp(name, ">") == 0 || strcmp(name, "<=") == 0 ||
      strcmp(name, ">=") == 0 || strcmp(name, "∈") == 0 ||
      strcmp(name, "∉") == 0 || strcmp(name, "∋") == 0 ||
      strcmp(name, "⊆") == 0 || strcmp(name, "⊈") == 0 ||
      strcmp(name, "⊂") == 0 || strcmp(name, "⊄") == 0 ||
      strcmp(name, "⊇") == 0 || strcmp(name, "⊉") == 0 ||
      strcmp(name, "⊃") == 0 || strcmp(name, "⊅") == 0)
    return 3;
  if (strcmp(name, "+") == 0 || strcmp(name, "-") == 0 ||
      strcmp(name, "mod") == 0 || strcmp(name, "%") == 0 ||
      strcmp(name, "∪") == 0 || strcmp(name, "△") == 0 ||
      strcmp(name, "⊎") == 0)
    return 4;
  if (strcmp(name, "*") == 0 || strcmp(name, "/") == 0 ||
      strcmp(name, "∩") == 0 || strcmp(name, "∖") == 0 ||
      strcmp(name, "×") == 0)
    return 5;
  if (strcmp(name, "∷") == 0 || strcmp(name, "++") == 0)
    return 5;
  if (strcmp(name, ",") == 0)
    return 4;
  return 6;
}

bool wisp_syntax_token_can_call_group(const char *text) {
  if (!text || !text[0])
    return false;

  unsigned char c = (unsigned char)text[0];
  if ((c >= '0' && c <= '9') ||
      (text[0] == '-' && text[1] >= '0' && text[1] <= '9') || text[0] == '"' ||
      text[0] == '\'')
    return false;

  return true;
}

bool wisp_syntax_group_contains_quote(const char *text) {
  if (!text)
    return false;

  for (const char *p = text; p[0] && p[1]; p++) {
    if (p[0] != '\'')
      continue;
    if ((p[1] == '(' || p[1] == '[' || p[1] == '{') && p[2] != '\'')
      return true;

    const char *q = p + 1;
    bool closes_char = false;
    while (*q && *q != ' ' && *q != '\t' && *q != '\n' && *q != ')' &&
           *q != ']' && *q != '}') {
      if (*q == '\\' && q[1]) {
        q += 2;
        continue;
      }
      if (*q == '\'') {
        closes_char = true;
        break;
      }
      q++;
    }
    if (!closes_char)
      return true;
  }
  return false;
}

bool wisp_syntax_is_infix_operator(const char *text) {
  if (!text)
    return false;
  if (registered_fixity(wisp_syntax_canonical_operator(text)))
    return true;
  return strcmp(text, "&") == 0 || strcmp(text, "+") == 0 ||
         strcmp(text, "-") == 0 || strcmp(text, "*") == 0 ||
         strcmp(text, "/") == 0 || strcmp(text, "%") == 0 ||
         strcmp(text, "=") == 0 || strcmp(text, "!=") == 0 ||
         strcmp(text, "≠") == 0 || strcmp(text, "/=") == 0 ||
         strcmp(text, "<") == 0 ||
         strcmp(text, ">") == 0 || strcmp(text, "<=") == 0 ||
         strcmp(text, ">=") == 0 || strcmp(text, "<-") == 0 ||
         strcmp(text, "++") == 0 || strcmp(text, ".") == 0 ||
         strcmp(text, "∈") == 0 || strcmp(text, "∉") == 0 ||
         strcmp(text, "∋") == 0 || strcmp(text, "∪") == 0 ||
         strcmp(text, "∩") == 0 || strcmp(text, "∖") == 0 ||
         strcmp(text, "△") == 0 || strcmp(text, "⊆") == 0 ||
         strcmp(text, "⊈") == 0 || strcmp(text, "⊂") == 0 ||
         strcmp(text, "⊄") == 0 || strcmp(text, "⊇") == 0 ||
         strcmp(text, "⊉") == 0 || strcmp(text, "⊃") == 0 ||
         strcmp(text, "⊅") == 0 || strcmp(text, "×") == 0 ||
         strcmp(text, "⊎") == 0 || strcmp(text, "&&") == 0 ||
         strcmp(text, "$") == 0 || strcmp(text, "and") == 0 ||
         strcmp(text, "or") == 0 || strcmp(text, "mod") == 0 ||
         strcmp(text, "⊔") == 0 || strcmp(text, "∷") == 0 ||
         strcmp(text, ",") == 0;
}

bool wisp_syntax_is_right_associative(const char *text) {
  if (!text)
    return false;
  const char *canonical = wisp_syntax_canonical_operator(text);
  const WispFixity *fixity = registered_fixity(canonical);
  if (fixity)
    return fixity->right_associative;
  return strcmp(canonical, "<-") == 0 || strcmp(canonical, "++") == 0 ||
         strcmp(canonical, ".") == 0 || strcmp(canonical, "$") == 0 ||
         strcmp(canonical, "∷") == 0 || strcmp(canonical, ",") == 0;
}
