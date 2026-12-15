#include "lint.h"
#include "lsp.h"

#include "../codegen.h"
#include "../compiler_diagnostic.h"
#include "../embed/frontend_transaction.h"
#include "../env.h"
#include "../infer.h"
#include "../module.h"
#include "../types.h"
#include "../wisp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static __attribute__((noreturn)) void analysis_out_of_memory(void) {
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0, 0,
                      0, 0, "out of memory during LSP analysis");
  abort();
}

static __attribute__((noreturn)) void analysis_internal_failure(void) {
  (void)mon_diag_emit(
      stderr, NULL, MON_DIAG_INTERNAL_LSP_ANALYSIS_FAILED, NULL, 0, 0, 0, 0,
      "LSP analysis encountered an invalid diagnostic identity");
  abort();
}

static char *analysis_strdup(const char *text) {
  if (!text)
    return NULL;
  size_t length = strlen(text) + 1;
  char *copy = malloc(length);
  if (!copy)
    analysis_out_of_memory();
  memcpy(copy, text, length);
  return copy;
}

static char *analysis_strndup(const char *text, size_t length) {
  char *copy = malloc(length + 1);
  if (!copy)
    analysis_out_of_memory();
  memcpy(copy, text, length);
  copy[length] = '\0';
  return copy;
}

static bool register_parser_builtins(void) {
  Env *environment = env_create();
  if (!environment)
    return false;
  CodegenContext context = {0};
  context.env = environment;
  register_builtins(&context);
  wisp_register_arities_from_env(environment);
  env_free(environment);
  return true;
}

static char *read_module_source(const char *path) {
  FILE *file = fopen(path, "rb");
  if (!file)
    return NULL;
  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    return NULL;
  }
  long length = ftell(file);
  if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
    fclose(file);
    return NULL;
  }
  char *source = malloc((size_t)length + 1);
  if (!source)
    analysis_out_of_memory();
  size_t read_count = fread(source, 1, (size_t)length, file);
  fclose(file);
  if (read_count != (size_t)length) {
    free(source);
    return NULL;
  }
  source[read_count] = '\0';
  return source;
}

static void register_imported_arities(const char *source) {
  const char *line = source;
  while (*line) {
    const char *end = strchr(line, '\n');
    if (!end)
      end = line + strlen(line);
    const char *cursor = line;
    while (cursor < end && isspace((unsigned char)*cursor))
      cursor++;
    if (end - cursor >= 7 && memcmp(cursor, "import ", 7) == 0) {
      cursor += 7;
      while (cursor < end && isspace((unsigned char)*cursor))
        cursor++;
      const char *module_start = cursor;
      while (cursor < end && !isspace((unsigned char)*cursor) &&
             *cursor != '[' && *cursor != ';')
        cursor++;
      if (cursor > module_start) {
        char *module_name =
            analysis_strndup(module_start, (size_t)(cursor - module_start));
        char *module_path = module_name_to_path(module_name);
        free(module_name);
        if (module_path) {
          char *module_source = read_module_source(module_path);
          free(module_path);
          if (module_source) {
            wisp_register_arities_from_source(module_source);
            free(module_source);
          }
        }
      }
    }
    line = *end ? end + 1 : end;
  }
}

static LspPosition source_position(const char *source, int line_number,
                                   int byte_column) {
  LspPosition position = {0, 0};
  const char *line_start = source;
  int line = 1;
  while (*line_start && line < line_number) {
    if (*line_start++ == '\n')
      line++;
  }
  position.line = line > 0 ? (uint32_t)(line - 1) : 0;

  uint32_t column = byte_column > 0 ? (uint32_t)(byte_column - 1) : 0;
  uint32_t line_length = 0;
  while (line_start[line_length] && line_start[line_length] != '\n')
    line_length++;
  if (column > line_length)
    column = 0;
  size_t bytes = column;
  position.character += lsp_utf8_to_utf16(line_start, (uint32_t)bytes);
  return position;
}

static bool is_word_start(unsigned char c) {
  return c == '_' || isalpha(c) || c >= 0x80;
}

static bool is_word_continue(unsigned char c) {
  return c == '_' || c == '-' || c == '\'' || c == '?' || c == '!' ||
         isalnum(c) || c >= 0x80;
}

static bool is_keyword(const char *text, size_t length) {
  static const char *const keywords[] = {
      "define", "def",      "let",    "if",     "then",   "else",   "match",
      "with",   "case",     "module", "import", "export", "where",  "do",
      "class",  "instance", "method", "type",   "data",   "forall", "return"};
  for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++)
    if (strlen(keywords[i]) == length && memcmp(text, keywords[i], length) == 0)
      return true;
  return false;
}

static void semantic_token_append(LspSemanticTokens *tokens, size_t *capacity,
                                  uint32_t line, uint32_t character,
                                  uint32_t length, uint32_t type,
                                  uint32_t modifiers, uint32_t *previous_line,
                                  uint32_t *previous_start) {
  if (*capacity - tokens->count < 5) {
    size_t new_capacity = *capacity ? *capacity * 2 : 80;
    uint32_t *grown = realloc(tokens->data, new_capacity * sizeof(*grown));
    if (!grown)
      analysis_out_of_memory();
    tokens->data = grown;
    *capacity = new_capacity;
  }
  uint32_t delta_line = line - *previous_line;
  uint32_t delta_start =
      delta_line == 0 ? character - *previous_start : character;
  tokens->data[tokens->count++] = delta_line;
  tokens->data[tokens->count++] = delta_start;
  tokens->data[tokens->count++] = length;
  tokens->data[tokens->count++] = type;
  tokens->data[tokens->count++] = modifiers;
  *previous_line = line;
  *previous_start = character;
}

static LspSemanticTokens *build_semantic_tokens(const char *source) {
  LspSemanticTokens *tokens = calloc(1, sizeof(*tokens));
  if (!tokens)
    analysis_out_of_memory();
  size_t capacity = 0;
  uint32_t line = 0;
  uint32_t character = 0;
  uint32_t previous_line = 0;
  uint32_t previous_start = 0;
  bool declaration_name = false;
  const char *cursor = source;
  while (*cursor) {
    unsigned char c = (unsigned char)*cursor;
    if (c == '\n') {
      cursor++;
      line++;
      character = 0;
      declaration_name = false;
      continue;
    }
    if (isspace(c)) {
      cursor++;
      character++;
      continue;
    }

    const char *start = cursor;
    uint32_t start_character = character;
    uint32_t type = LSP_TOKEN_OPERATOR;
    uint32_t modifiers = 0;
    if (c == ';') {
      type = LSP_TOKEN_COMMENT;
      while (*cursor && *cursor != '\n')
        cursor++;
    } else if (c == '"') {
      type = LSP_TOKEN_STRING;
      cursor++;
      while (*cursor) {
        if (*cursor == '\n')
          break;
        if (*cursor == '\\' && cursor[1] && cursor[1] != '\n') {
          cursor += 2;
          continue;
        }
        if (*cursor++ == '"')
          break;
      }
    } else if (isdigit(c)) {
      type = LSP_TOKEN_NUMBER;
      cursor++;
      while (isalnum((unsigned char)*cursor) || *cursor == '_')
        cursor++;
    } else if (is_word_start(c)) {
      cursor++;
      while (is_word_continue((unsigned char)*cursor))
        cursor++;
      size_t word_length = (size_t)(cursor - start);
      if (declaration_name) {
        type = LSP_TOKEN_FUNCTION;
        modifiers = LSP_MOD_DECLARATION | LSP_MOD_DEFINITION;
        declaration_name = false;
      } else if (is_keyword(start, word_length)) {
        type = LSP_TOKEN_KEYWORD;
        declaration_name = word_length == 6 && memcmp(start, "define", 6) == 0;
        if (!declaration_name)
          declaration_name =
              word_length == 6 && memcmp(start, "method", 6) == 0;
      } else if (isupper(c)) {
        type = LSP_TOKEN_TYPE;
      } else {
        type = LSP_TOKEN_VARIABLE;
      }
    } else {
      cursor++;
      while (*cursor && strchr("+-*/=<>!&|^~:$%\\", *cursor))
        cursor++;
    }

    size_t byte_length = (size_t)(cursor - start);
    uint32_t character_length = lsp_utf8_to_utf16(start, (uint32_t)byte_length);
    semantic_token_append(tokens, &capacity, line, start_character,
                          character_length, type, modifiers, &previous_line,
                          &previous_start);
    character += character_length;
  }
  return tokens;
}

static void collect_inlay_hints(LspAnalysisResult *result) {
  for (size_t i = 0; i < result->symbol_count; i++) {
    const LspSymbol *symbol = result->symbols[i];
    if (!symbol->detail || !*symbol->detail)
      continue;
    LspInlayHint *grown = realloc(result->inlay_hints,
                                  (result->inlay_count + 1) * sizeof(*grown));
    if (!grown)
      analysis_out_of_memory();
    result->inlay_hints = grown;
    LspInlayHint *hint = &result->inlay_hints[result->inlay_count++];
    memset(hint, 0, sizeof(*hint));
    hint->position = symbol->selection_range.end;
    size_t label_length = strlen(symbol->detail) + 3;
    hint->label = malloc(label_length);
    if (!hint->label)
      analysis_out_of_memory();
    snprintf(hint->label, label_length, ": %s", symbol->detail);
    hint->kind = LSP_INLAY_TYPE;
    hint->padding_left = true;
  }
}

static void add_fold_range(LspAnalysisResult *result, size_t start_line,
                           size_t end_line, LspFoldKind kind) {
  if (end_line <= start_line)
    return;
  LspFoldRange *grown =
      realloc(result->folds, (result->fold_count + 1) * sizeof(*grown));
  if (!grown)
    analysis_out_of_memory();
  result->folds = grown;
  result->folds[result->fold_count++] = (LspFoldRange){
      .start_line = (uint32_t)start_line,
      .end_line = (uint32_t)end_line,
      .kind = kind,
      .collapsed_text = NULL,
  };
}

static void collect_folding_ranges(LspAnalysisResult *result,
                                   const char *source) {
  typedef struct SourceLine {
    int indent;
    bool blank;
    bool comment;
  } SourceLine;
  size_t line_count = 1;
  for (const char *p = source; *p; p++)
    if (*p == '\n')
      line_count++;
  SourceLine *lines = calloc(line_count, sizeof(*lines));
  if (!lines)
    analysis_out_of_memory();

  const char *start = source;
  for (size_t i = 0; i < line_count; i++) {
    const char *end = strchr(start, '\n');
    if (!end)
      end = start + strlen(start);
    const char *content = start;
    while (content < end && (*content == ' ' || *content == '\t')) {
      lines[i].indent += *content == '\t' ? 4 : 1;
      content++;
    }
    lines[i].blank = content == end || *content == '\r';
    lines[i].comment = content < end && *content == ';';
    start = *end == '\n' ? end + 1 : end;
  }

  for (size_t i = 0; i + 1 < line_count; i++) {
    if (lines[i].comment && lines[i + 1].comment) {
      size_t end = i + 1;
      while (end + 1 < line_count && lines[end + 1].comment)
        end++;
      add_fold_range(result, i, end, LSP_FOLD_COMMENT);
      i = end;
      continue;
    }
    if (lines[i].blank)
      continue;
    size_t first_child = i + 1;
    while (first_child < line_count && lines[first_child].blank)
      first_child++;
    if (first_child >= line_count ||
        lines[first_child].indent <= lines[i].indent)
      continue;

    size_t last_child = first_child;
    while (last_child + 1 < line_count &&
           (lines[last_child + 1].blank ||
            lines[last_child + 1].indent > lines[i].indent))
      last_child++;
    add_fold_range(result, i, last_child, LSP_FOLD_REGION);
  }
  free(lines);
}

static void add_diagnostic(LspAnalysisResult *result, const char *source,
                           Diagnostic *value) {
  LspDiagnostic *grown =
      realloc(result->diagnostics, (result->diag_count + 1) * sizeof(*grown));
  if (!grown)
    analysis_out_of_memory();
  result->diagnostics = grown;

  LspDiagnostic *diagnostic = &result->diagnostics[result->diag_count++];
  memset(diagnostic, 0, sizeof(*diagnostic));
  diagnostic->range.start =
      source_position(source, (int)value->line, (int)value->column);
  diagnostic->range.end =
      source_position(source, (int)value->end_line, (int)value->end_column);
  diagnostic->diagnostic = *value;
  memset(value, 0, sizeof(*value));
}

static void add_internal_analysis_diagnostic(LspAnalysisResult *result,
                                             const char *source,
                                             const char *path,
                                             const char *message) {
  Diagnostic diagnostic = {0};
  diagnostic.id = MON_DIAG_INTERNAL_LSP_ANALYSIS_FAILED;
  diagnostic.severity = DIAGNOSTIC_ERROR;
  diagnostic.phase = DIAGNOSTIC_PHASE_BACKEND;
  diagnostic.origin = DIAGNOSTIC_ORIGIN_COMPILER;
  diagnostic.complete = true;
  diagnostic.path = analysis_strdup(path ? path : "<buffer>");
  diagnostic.source = "monad";
  diagnostic.line = 1;
  diagnostic.column = 1;
  diagnostic.end_line = 1;
  diagnostic.end_column = 1;
  diagnostic.message = analysis_strdup(
      message ? message : "compiler-backed LSP analysis failed");
  add_diagnostic(result, source, &diagnostic);
}

static const char *definition_name(const AST *definition,
                                   const AST **name_node) {
  if (name_node)
    *name_node = NULL;
  if (!definition || definition->type != AST_LIST ||
      definition->list.count < 3 || !definition->list.items[0] ||
      definition->list.items[0]->type != AST_SYMBOL ||
      strcmp(definition->list.items[0]->symbol, "define") != 0)
    return NULL;

  const AST *binding = definition->list.items[1];
  if (!binding)
    return NULL;
  if (binding->type == AST_SYMBOL) {
    if (name_node)
      *name_node = binding;
    return binding->symbol;
  }
  if (binding->type == AST_LIST && binding->list.count &&
      binding->list.items[0] && binding->list.items[0]->type == AST_SYMBOL) {
    if (name_node)
      *name_node = binding->list.items[0];
    return binding->list.items[0]->symbol;
  }
  return NULL;
}

static void add_symbol(LspAnalysisResult *result, const char *source,
                       const char *name, const AST *name_node,
                       const AST *definition, const char *detail,
                       const char *documentation) {
  if (!name || !name_node)
    return;
  LspSymbol *symbol = calloc(1, sizeof(*symbol));
  if (!symbol)
    analysis_out_of_memory();
  symbol->name = analysis_strdup(name);
  symbol->detail = analysis_strdup(detail);
  symbol->kind = LSP_SYMBOL_FUNCTION;
  symbol->range.start =
      source_position(source, definition->line, definition->column);
  symbol->range.end =
      source_position(source, definition->line, definition->end_column);
  symbol->selection_range.start =
      source_position(source, name_node->line, name_node->column);
  symbol->selection_range.end = symbol->selection_range.start;
  symbol->selection_range.end.character +=
      lsp_utf8_to_utf16(name, (uint32_t)strlen(name));
  const char *short_name = strrchr(name, '.');
  if (short_name && name_node->column > 0) {
    short_name++;
    const char *line = source;
    uint32_t line_number = 0;
    while (*line) {
      const char *end = strchr(line, '\n');
      if (!end)
        end = line + strlen(line);
      const char *token = line;
      while (token < end && (*token == ' ' || *token == '\t'))
        token++;
      static const char prefix[] = "method ";
      if ((size_t)(end - token) > sizeof(prefix) - 1 &&
          memcmp(token, prefix, sizeof(prefix) - 1) == 0) {
        token += sizeof(prefix) - 1;
        if ((size_t)(end - token) >= strlen(short_name) &&
            memcmp(token, short_name, strlen(short_name)) == 0 &&
            (token + strlen(short_name) == end ||
             token[strlen(short_name)] == ' ' ||
             token[strlen(short_name)] == ':')) {
          symbol->selection_range.start = (LspPosition){
              line_number, lsp_utf8_to_utf16(line, (uint32_t)(token - line))};
          symbol->selection_range.end = symbol->selection_range.start;
          symbol->selection_range.end.character +=
              lsp_utf8_to_utf16(short_name, (uint32_t)strlen(short_name));
          break;
        }
      }
      line = *end == '\n' ? end + 1 : end;
      line_number++;
    }
  }
  (void)documentation;

  LspSymbol **grown =
      realloc(result->symbols, (result->symbol_count + 1) * sizeof(*grown));
  if (!grown)
    analysis_out_of_memory();
  result->symbols = grown;
  result->symbols[result->symbol_count++] = symbol;
}

static void collect_symbols(LspAnalysisResult *result, const char *source,
                            MonadCompilationUnit *unit, bool inferred) {
  size_t definition_index = 0;
  for (size_t i = 0; i < monad_compilation_unit_ast_count(unit); i++) {
    const AST *ast = monad_compilation_unit_ast_at(unit, i);
    const AST *name_node = NULL;
    const char *name = definition_name(ast, &name_node);
    if (!name)
      continue;

    const char *detail = NULL;
    const char *documentation = NULL;
    const TypeScheme *scheme = NULL;
    if (inferred &&
        monad_compilation_unit_definition_at(unit, definition_index, NULL,
                                             &scheme, NULL, &documentation) &&
        scheme && scheme->type)
      detail = type_to_string(scheme->type);

    add_symbol(result, source, name, name_node, ast, detail, documentation);
    definition_index++;
  }
}

static void add_frontend_diagnostic(LspAnalysisResult *result,
                                    const char *source, const char *path,
                                    const MonadFrontendResult *frontend,
                                    MonDiagnosticId fallback_id,
                                    DiagnosticPhase phase) {
  if (!frontend->has_diagnostic)
    return;
  Diagnostic diagnostic = {0};
  diagnostic.id = frontend->diagnostic.id != MON_DIAG_NONE
                      ? frontend->diagnostic.id
                      : fallback_id;
  const MonDiagnosticDescriptor *descriptor = mon_diag_lookup(diagnostic.id);
  if (!descriptor)
    analysis_internal_failure();
  diagnostic.severity =
      descriptor->default_severity == MON_DIAG_WARNING ? DIAGNOSTIC_WARNING
      : descriptor->default_severity == MON_DIAG_INFORMATION ||
              descriptor->default_severity == MON_DIAG_NOTE
          ? DIAGNOSTIC_INFORMATION
      : descriptor->default_severity == MON_DIAG_HINT ? DIAGNOSTIC_HINT
                                                      : DIAGNOSTIC_ERROR;
  diagnostic.phase = phase;
  diagnostic.origin = DIAGNOSTIC_ORIGIN_COMPILER;
  diagnostic.complete = true;
  diagnostic.path = analysis_strdup(path ? path : "<buffer>");
  diagnostic.source = "monad";
  diagnostic.line =
      frontend->diagnostic.line > 0 ? (size_t)frontend->diagnostic.line : 1;
  diagnostic.column =
      frontend->diagnostic.column > 0 ? (size_t)frontend->diagnostic.column : 1;
  diagnostic.end_line = diagnostic.line;
  diagnostic.end_column = frontend->diagnostic.end_column > 0
                              ? (size_t)frontend->diagnostic.end_column
                              : diagnostic.column;
  diagnostic.message = analysis_strdup(frontend->diagnostic.message[0]
                                           ? frontend->diagnostic.message
                                           : descriptor->summary);
  add_diagnostic(result, source, &diagnostic);
}

static LspAnalysisResult *analyze_file(const char *path, const char *source,
                                       LspWorkspace *workspace, char **ast_json,
                                       bool *parsed_out, bool *inferred_out) {
  (void)workspace;
  const char *text = source ? source : "";
  LspAnalysisResult *result = calloc(1, sizeof(*result));
  if (!result)
    analysis_out_of_memory();
  result->tokens = build_semantic_tokens(text);
  collect_folding_ranges(result, text);
  bool infrastructure_failed = false;

  MonadFrontendState *state = monad_frontend_state_create();
  MonadCompilationUnit *unit =
      state ? monad_compilation_unit_begin(state) : NULL;
  if (!state || !unit) {
    result->success = false;
    infrastructure_failed = true;
    add_internal_analysis_diagnostic(
        result, text, path, "could not create Monad compiler analysis session");
    if (state)
      monad_frontend_state_destroy(state);
  } else {
    if (!register_parser_builtins()) {
      result->success = false;
      infrastructure_failed = true;
      add_internal_analysis_diagnostic(
          result, text, path, "could not initialize Monad parser builtins");
    } else {
      register_imported_arities(text);
      wisp_register_arities_from_source(text);
    }
    MonadFrontendResult frontend = {0};
    bool parsed =
        infrastructure_failed
            ? false
            : monad_compilation_unit_parse(unit, text, path, &frontend);
    if (parsed_out)
      *parsed_out = parsed;
    if (!parsed) {
      add_frontend_diagnostic(result, text, path, &frontend,
                              MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING,
                              DIAGNOSTIC_PHASE_SYNTAX);
    } else {
      monad_frontend_result_destroy(&frontend);
      collect_symbols(result, text, unit, false);

      MonadFrontendResult inferred = {0};
      if (!monad_compilation_unit_infer(unit, &inferred)) {
        add_frontend_diagnostic(result, text, path, &inferred,
                                MON_DIAG_INTERNAL_FRONTEND_DIAGNOSTIC_MISSING,
                                DIAGNOSTIC_PHASE_TYPED);
      } else {
        if (inferred_out)
          *inferred_out = true;
        /* Replace syntax-only symbol details with inferred schemes. */
        for (size_t i = 0; i < result->symbol_count; i++)
          lsp_symbol_free(result->symbols[i]);
        free(result->symbols);
        result->symbols = NULL;
        result->symbol_count = 0;
        collect_symbols(result, text, unit, true);
        collect_inlay_hints(result);
      }
      monad_frontend_result_destroy(&inferred);
      if (ast_json) {
        size_t count = monad_compilation_unit_ast_count(unit);
        char **nodes = calloc(count ? count : 1, sizeof(*nodes));
        if (!nodes)
          analysis_out_of_memory();
        size_t length = 3;
        for (size_t i = 0; i < count; ++i) {
          nodes[i] = ast_to_json((AST *)monad_compilation_unit_ast_at(unit, i));
          length += strlen(nodes[i]) + (i != 0);
        }
        char *json = malloc(length);
        if (!json)
          analysis_out_of_memory();
        char *cursor = json;
        *cursor++ = '[';
        for (size_t i = 0; i < count; ++i) {
          if (i)
            *cursor++ = ',';
          size_t node_length = strlen(nodes[i]);
          memcpy(cursor, nodes[i], node_length);
          cursor += node_length;
          free(nodes[i]);
        }
        free(nodes);
        *cursor++ = ']';
        *cursor = '\0';
        *ast_json = json;
      }
    }
    monad_frontend_result_destroy(&frontend);
    monad_compilation_unit_destroy(unit);
    monad_frontend_state_destroy(state);
  }

  LintResult lint;
  lint_result_init(&lint);
  if (!lint_source(path ? path : "<buffer>", text, &lint)) {
    result->success = false;
    infrastructure_failed = true;
    add_internal_analysis_diagnostic(result, text, path,
                                     "lint analysis failed");
    lint_result_dispose(&lint);
    return result;
  }

  for (size_t i = 0; i < lint.count; i++) {
    Diagnostic *source_diagnostic = &lint.items[i];
    source_diagnostic->source = "monad-lint";
    add_diagnostic(result, text, source_diagnostic);
    LspDiagnostic *diagnostic = &result->diagnostics[result->diag_count - 1];
    if (diagnostic->diagnostic.edit_count) {
      const DiagnosticEdit *edit = &diagnostic->diagnostic.edits[0];
      diagnostic->fix_title =
          analysis_strdup(diagnostic->diagnostic.explanation);
      diagnostic->fix_replacement = analysis_strdup(edit->replacement);
      diagnostic->fix_range.start =
          source_position(text, edit->span.line, edit->span.column);
      diagnostic->fix_range.end =
          source_position(text, edit->span.end_line, edit->span.end_column);
      diagnostic->fix_preferred =
          edit->applicability == DIAGNOSTIC_EDIT_MACHINE_APPLICABLE;
    }
  }
  lint_result_dispose(&lint);
  if (!infrastructure_failed)
    result->success = true;
  return result;
}

LspAnalysisResult *lsp_analyze_file(const char *path, const char *source,
                                    LspWorkspace *workspace) {
  return analyze_file(path, source, workspace, NULL, NULL, NULL);
}

char *lsp_inspect_file(const char *path, const char *source,
                       LspWorkspace *workspace) {
  char *ast_json = NULL;
  bool parsed = false, inferred = false;
  LspAnalysisResult *result =
      analyze_file(path, source, workspace, &ast_json, &parsed, &inferred);
  char *diagnostics =
      lsp_json_diagnostic_list(result->diagnostics, result->diag_count);
  char *symbols = lsp_json_symbol_list(result->symbols, result->symbol_count);
  const char *format = "{\"parsed\":%s,\"inferred\":%s,\"ast\":%s,"
                       "\"symbols\":%s,\"diagnostics\":%s}";
  int length = snprintf(NULL, 0, format, parsed ? "true" : "false",
                        inferred ? "true" : "false", ast_json ? ast_json : "[]",
                        symbols, diagnostics);
  char *json = malloc((size_t)length + 1);
  if (!json)
    analysis_out_of_memory();
  snprintf(json, (size_t)length + 1, format, parsed ? "true" : "false",
           inferred ? "true" : "false", ast_json ? ast_json : "[]", symbols,
           diagnostics);
  free(ast_json);
  free(diagnostics);
  free(symbols);
  lsp_analysis_result_free(result);
  return json;
}
