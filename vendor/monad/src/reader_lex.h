#ifndef MONAD_READER_LEX_H
#define MONAD_READER_LEX_H

#include <stdbool.h>

/* Shared lexical predicates for the reader and source-tooling token boundaries. */
static inline bool is_symbol_start(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' ||
         c == '+' || c == '*' || c == '/' || c == '<' || c == '>' || c == '=' ||
         c == '!' || c == '?' || c == '_' || c == ':' || c == '%' || c == '^' ||
         c == '~' || c == '|' || c == '$' || c > 127;
}

static inline bool is_symbol_char(unsigned char c) {
  return is_symbol_start(c) || (c >= '0' && c <= '9') || c == '.' || c == '\'';
}

#endif
