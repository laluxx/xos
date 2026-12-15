#ifndef READER_H
#define READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifndef MONAD_THREAD_LOCAL
/* Thread-affine compiler sessions use a disjoint frontend working set.
 * GCC TLS storage model: https://gcc.gnu.org/onlinedocs/gcc/Thread-Local.html
 */
#if defined(_MSC_VER)
#define MONAD_THREAD_LOCAL __declspec(thread)
#else
#define MONAD_THREAD_LOCAL __thread
#endif
#endif
#include "reader_diagnostic.h"
#include "reader_lex.h"

/* Forward declarations */
struct Type;
struct AST;
struct ASTLayoutField;
typedef struct AST AST;

void reader_set_diagnostic_policy(const MonDiagnosticPolicy *policy);
bool reader_diagnostic_json_enabled(void);
void reader_emit_diagnostic_at_id(MonDiagnosticId id, const char *filename,
                                  int line, int column, int end_column,
                                  const char *message, const char *hint);
void reader_emit_warning_at_id(MonDiagnosticId id, const char *filename,
                               int line, int column, const char *message);
void reader_error_at_id(MonDiagnosticId id, int line, int column,
                        int end_column, const char *format, ...)
    __attribute__((noreturn));

/* Internal parse-transaction ledger. Nodes are registered at allocation time;
 * abort destroys every remaining graph exactly once, while commit transfers
 * ownership to the returned AST roots. */
typedef struct ReaderAstLedger {
  AST **nodes;
  size_t count;
  size_t capacity;
  struct ReaderAstLedger *previous;
  bool aborting;
} ReaderAstLedger;

void reader_ast_ledger_begin(ReaderAstLedger *ledger);
void reader_ast_ledger_commit(ReaderAstLedger *ledger);
void reader_ast_ledger_abort(void *ledger);
size_t reader_ast_ledger_live_count(const ReaderAstLedger *ledger);
AST *ast_allocate(void);
typedef struct ReaderPersistentState ReaderPersistentState;
ReaderPersistentState *reader_persistent_state_create(void);
void reader_persistent_state_destroy(ReaderPersistentState *state);
bool reader_persistent_state_enter(ReaderPersistentState *state);
void reader_persistent_state_leave(ReaderPersistentState *state);
void register_layout_fields(const char *name, struct ASTLayoutField *fields,
                            int count);
const char *layout_get_field_name(const char *layout_name, int index);
/* True iff any registered layout entry named layout_name declares field_name.
 * Unlike layout_get_field_name, this consults every entry with that name, so
 * layouts registered through several calls query correctly. */
bool layout_registry_has_field(const char *layout_name, const char *field_name);

extern MONAD_THREAD_LOCAL const char *current_filename;
extern MONAD_THREAD_LOCAL const char *current_source;
extern MONAD_THREAD_LOCAL const char *original_source;

void parser_set_original_source(const char *orig_source);

/* Replace all exit(1) calls in the reader/parser.
 * If a recovery point is set (we're inside repl_eval_line), longjmp back.
 * Otherwise fall back to real exit so the standalone compiler still works. */
#define READER_ERROR_ID(id, line, col, fmt, ...)                               \
  do {                                                                         \
    reader_error_at_id((id), (line), (col), (col), (fmt), ##__VA_ARGS__);      \
  } while (0)
/// AST

typedef enum {
  AST_NUMBER,
  AST_SYMBOL,
  AST_STRING,
  AST_PATH, // path literal (./file, ../file, /abs, ~/file)
  AST_CHAR,
  AST_LIST,
  AST_KEYWORD,    // :keyword
  AST_RATIO,      // ratio literal (1/3)
  AST_ARRAY,      // array literal [1 2 3]
  AST_LAMBDA,     // (lambda ([x :: T] -> ... -> Ret<T>) "doc" body)
  AST_ASM,        // (asm instruction operand1 operand2 ...)
  AST_REFINEMENT, // (type Positive { x ∈ Int | (> x 0) })
  AST_TESTS,      // (tests ...)
  AST_ADDRESS_OF, // &expr
  AST_RANGE,      // (0..10) [0..10] [1,3..40] (0..)
  AST_LAYOUT,     // (layout Name [field :: Type] ... :packed True :align 16)
  AST_SET,        // {val val val}
  AST_MAP,        // #{"key" val "key" val}
  AST_PMATCH,     // pattern matching clauses
  AST_DATA,       // (data Color Red | Green | Blue)
  AST_CLASS,      // (class Eq a where ...)
  AST_INSTANCE,   // (instance Eq TrafficLight where ...)
  TOK_LAMBDA_LIT, // λx. — pure lambda calculus literal
  AST_TYPE_SET,   // (type Bool {True False}) finite union of singleton types
  AST_JUDGMENT,   // first-class evidence for Gamma |- e (:|=) e? : T
} ASTType;

// A single parsed function parameter: name + optional type annotation
typedef struct ASTParam {
  char *name;         // parameter name (generated if is_anon)
  char *type_name;    // type annotation string, NULL if absent
  char *effect_name;  // effect label on the arrow following this parameter
  bool is_rest;       // Variadic . args
  bool is_anon;       // Name was generated, user wrote type only e.g. Int
  bool is_implicit;   // Agda-style implicit Pi binder
  uint64_t binder_id; // persistent lexical identity, 0 before resolution
} ASTParam;

/// Comment map — pre-scanned -| ... |- pairs

typedef struct CommentSpan {
  int open_pos;  /* position of '-' in '-|' */
  int close_pos; /* position of '-' in '|-', or -1 if paragraph */
  int para_end;  /* if paragraph: position after last comment char */
} CommentSpan;

extern MONAD_THREAD_LOCAL CommentSpan *g_comment_spans;
extern MONAD_THREAD_LOCAL int g_comment_count;
extern MONAD_THREAD_LOCAL int g_comment_cap;

void comment_map_build(const char *source);

/// Drawer map — pre-scanned :Name: ... :Name: spans

typedef struct DrawerSpan {
  int open_pos;  /* position of ':' in opening :Name: marker */
  int close_end; /* position after closing marker line */
} DrawerSpan;

extern MONAD_THREAD_LOCAL DrawerSpan *g_drawer_spans;
extern MONAD_THREAD_LOCAL int g_drawer_count;
extern MONAD_THREAD_LOCAL int g_drawer_cap;

void drawer_map_build(const char *source);

/// Pattern matching

typedef enum {
  PAT_WILDCARD,       // _
  PAT_VAR,            // x  (binds name)
  PAT_LITERAL_INT,    // 0, 42, -1
  PAT_RANGE_INT,      // 48..57 (inclusive, interpreted through Enum)
  PAT_LITERAL_FLOAT,  // 3.14
  PAT_LITERAL_STRING, // "abc"
  PAT_LITERAL_NIL,    // nil
  PAT_LIST_EMPTY,     // []
  PAT_LIST,           // [p1 p2 ... | tail?]
  PAT_CONSTRUCTOR,    // Red, Green, Circle, Rectangle ...
  PAT_VALUE_EXPR,     // expression evaluated and compared with the scrutinee
} PatternKind;

typedef struct ASTPattern {
  PatternKind kind;
  char *var_name;   // PAT_VAR: bound name
  double lit_value; // PAT_LITERAL_INT / PAT_LITERAL_FLOAT
  double range_end; // PAT_RANGE_INT inclusive upper endpoint
  // PAT_LIST:
  struct ASTPattern *elements; // per-element sub-patterns
  int element_count;
  struct ASTPattern *tail; // NULL or PAT_VAR/PAT_WILDCARD after |
  /* For PAT_CONSTRUCTOR: field sub-patterns */
  struct ASTPattern *ctor_fields;
  int ctor_field_count;
  // PAT_VALUE_EXPR: evaluate this expression and compare it with the scrutinee.
  struct AST *value_expr;
  uint64_t binder_id; // PAT_VAR declaration identity
} ASTPattern;

// One clause: patterns (one per param) + body
typedef struct ASTPMatchClause {
  ASTPattern *patterns; // one pattern per matched param
  int pattern_count;
  struct AST *body;
  // guarded clause: | cond -> body | cond -> body ...
  struct AST **guard_conds;
  struct AST **guard_bodies;
  int guard_count;
} ASTPMatchClause;

// A single constructor in a data definition
// e.g. Circle Float  or  Rectangle Float Float
typedef struct ASTDataConstructor {
  char *name;         // "Circle"
  char **field_types; // ["Float"] or ["Float", "Float"]
  int field_count;
  char *type_signature; // full GADT constructor type
  char *result_type;    // constructor codomain
} ASTDataConstructor;

typedef struct ASTDataParameter {
  char *name;
  char *type_name;
  bool is_implicit;
} ASTDataParameter;

// A single field in a layout definition
typedef struct ASTLayoutField {
  char *name;       // field name
  char *type_name;  // base type (e.g. "Float", "Point") — NULL if array
  bool is_array;    // true if [ElemType Size] sugar was used
  bool is_ptr;      // true if field used -> (pointer), false if :: (inline)
  char *array_elem; // element type name, NULL if not array
  int array_size;   // array size, -1 if not specified
} ASTLayoutField;

typedef struct AST {
  ASTType type;
  bool is_opaque;    // top-level opaque definition; body remains executable
  bool is_primitive; // compiler-owned primitive declaration; no runtime value
  union {
    double number;
    char *symbol;
    char *string;
    char character;
    char *keyword; // keyword name (without the ':')

    // AST_RATIO
    struct {
      long long numerator;
      long long denominator;
    } ratio;

    // AST_LIST
    struct {
      struct AST **items;
      size_t count;
      size_t capacity;
      bool is_postfix_index;
    } list;

    // AST_ARRAY
    struct {
      struct AST **elements;
      size_t element_count;
      size_t element_capacity;
      bool is_heap;   // true for heap array literal ~[...]
      bool is_matrix; // true for whitespace-grouped matrix literals
      bool is_vector; // true for #[...] homogeneous vector literals
    } array;

    // AST_LAMBDA
    struct {
      ASTParam *params; // parameter list
      int param_count;
      int hidden_index_count;        // trailing implicit Nat shape arguments
      int erased_hidden_index_count; // leading hidden indices unused at runtime
      bool dependent_signature_validated;
      char *return_type;   // return type name, NULL if absent
      char *class_context; // declared class predicates before =>
      char *docstring;     // NULL if absent
      char *alias_name;    // NULL if absent
      bool naked;
      bool has_effect_arrows;
      char **effect_qualifier_rows;
      char **effect_qualifier_traits;
      size_t effect_qualifier_count;
      struct AST
          *body; // last expression (return value) - kept for compatibility
      struct AST **body_exprs; // all body expressions
      int body_count;
      struct AST *pattern_match; // original clauses retained for dep coverage
      bool pattern_match_expression; // explicit (match target with ...) form
    } lambda;

    // AST_ASM - inline assembly block
    struct {
      struct AST **instructions; // list of AST lists (instruction + operands)
      size_t instruction_count;
    } asm_block;

    // AST_TYPE_ALIAS
    struct {
      char *alias_name;  // "Code"
      char *target_name; // "List"
    } type_alias;

    // AST_REFINEMENT
    struct {
      char *name;            // "Positive"
      char *var;             // "x"
      char *base_type;       // "Int"
      struct AST *predicate; // the expression after |
      char *docstring;       // NULL if absent
      char *alias_name;      // NULL if absent
      char **type_parameters;
      size_t type_parameter_count;
    } refinement;

    // AST_TYPE_SET
    struct {
      char *name;
      struct AST **members;
      size_t member_count;
    } type_set;

    struct {
      struct AST *context;      // explicit Gamma, or empty set
      struct AST *expression;   // subject being checked
      struct AST *equal_to;     // optional RHS for definitional equality
      struct AST *claimed_type; // proposition's type component
    } judgment;

    struct {
      struct AST **assertions;
      int count;
    } tests;

    // AST_RANGE
    struct {
      struct AST *start; // always present
      struct AST *step;  // NULL if not specified
      struct AST *end;   // NULL if infinite
      bool is_array;     // true = [...], false = (...)
    } range;

    // AST_LAYOUT
    struct {
      char *name;
      ASTLayoutField *fields;
      int field_count;
      bool packed; // :packed True/False
      int align;   // :align N, 0 = natural
    } layout;

    // AST_SET
    struct {
      struct AST **elements;
      size_t element_count;
      size_t element_capacity;
    } set;

    // AST_MAP
    struct {
      struct AST **keys;
      struct AST **vals;
      size_t count;
      size_t capacity;
    } map;

    // AST_PMATCH
    struct {
      ASTPMatchClause *clauses;
      int clause_count;
    } pmatch;

    // AST_DATA
    struct {
      char *name;               // "Maybe", "Color"
      char *kind_signature;     // e.g. "Nat -> Type -> Type"
      char *type_operator_name; // Optional binary spelling, e.g. "_≡_"
      ASTDataParameter *parameters;
      int parameter_count;
      char **type_params; // e.g. ["a"] for Maybe a
      int type_param_count;
      ASTDataConstructor *constructors;
      int constructor_count;
      char **deriving; // ["show", "eq", ...]
      int deriving_count;
    } data;

    // AST_CLASS
    struct {
      char *name;                  // "Eq"
      char *type_var;              // "a"
      char **superclass_names;     // ["Eq"] in (class Eq a => Ord a ...)
      char **superclass_type_vars; // ["a"]
      int superclass_count;
      char **assoc_types; // ["Result"]
      char **assoc_kinds; // optional result kinds, e.g. ["Type -> Type"]
      int assoc_count;
      // Method signatures: name + type string
      char **method_names; // ["=", "!="]
      char **method_types; // ["a -> a -> Bool", "a -> a -> Bool"]
      int method_count;
      // Default implementations: method name + pmatch body AST
      char **default_names; // ["!="]
      AST **default_bodies; // [lambda AST for default impl]
      int default_count;
      // Laws are executable property predicates attached to the class.
      // They are metadata, not dictionary methods.
      char **law_names;
      char **law_types;
      AST **law_bodies; // lambda ASTs
      int law_count;
    } class_decl;

    // AST_INSTANCE
    struct {
      char *class_name;            // "Eq"
      char *type_name;             // "TrafficLight"
      char **constraint_names;     // ["Eq"] in Eq a => Eq (Set a)
      char **constraint_type_vars; // ["a"]
      int constraint_count;
      char **assoc_names;  // ["Result"]
      char **assoc_values; // ["Float"]
      int assoc_count;
      // Method implementations: name + pmatch clauses as lambda
      char **method_names;
      AST **method_bodies; // lambda ASTs
      int method_count;
    } instance_decl;
  };

  char *literal_str; // original literal string for numbers (e.g. "0xFF")
  // Raw integer value for hex/bin/oct literals that exceed double precision
  uint64_t raw_int;
  bool has_raw_int;

  /* Immutable lexical context carried by compile-time Syntax values.
   * Contextualized identifiers retain their source spelling separately
   * from the compiler-safe materialized symbol name. */
  char *syntax_context;
  char *syntax_original_symbol;

  /* Compile-time marker used by Syntax transformers to distinguish an
   * explicit call-site quote from the temporary quote wrapper used while
   * substituting a Syntax parameter. */
  bool syntax_argument_quote;
  bool syntax_quoted;

  // HM type inference result — set by infer_zonk_ast, NULL before inference
  struct Type *inferred_type;

  /* For AST_SYMBOL occurrences and symbol-shaped local binding sites.
   * Zero means global, special-form, quoted, or not yet scope-resolved. */
  uint64_t resolved_binder_id;
  /* Deterministic preorder identity for QTT lambda/closure evidence. */
  uint64_t qtt_closure_id;

  // Location tracking
  int line;
  int column;
  int end_column;
} AST;

AST *ast_new_number(double value, const char *literal);
AST *ast_new_symbol(const char *name);
AST *ast_new_string(const char *value);
AST *ast_new_path(const char *value);
AST *ast_new_char(char value);
AST *ast_new_keyword(const char *name);
AST *ast_new_ratio(long long numerator, long long denominator);
AST *ast_new_array(void);
AST *ast_new_list(void);
AST *ast_new_lambda(ASTParam *params, int param_count, const char *return_type,
                    const char *docstring, const char *alias_name, bool naked,
                    AST *body, AST **body_exprs, int body_count);
AST *ast_new_asm(AST **instructions, size_t instruction_count);
AST *ast_new_type_alias(const char *alias_name, const char *target_name);
AST *ast_new_refinement(const char *name, const char *var,
                        const char *base_type, AST *predicate,
                        const char *docstring, const char *alias_name);
AST *ast_new_type_set(const char *name, AST **members, size_t member_count);
AST *ast_new_judgment(AST *context, AST *expression, AST *equal_to,
                      AST *claimed_type);
AST *ast_new_address_of(AST *operand);
AST *ast_new_range(AST *start, AST *step, AST *end, bool is_array);
AST *ast_new_layout(const char *name, ASTLayoutField *fields, int field_count,
                    bool packed, int align);
AST *ast_new_set(void);
AST *ast_new_map(void);
AST *ast_new_pmatch(ASTPMatchClause *clauses, int clause_count);
AST *ast_new_data(const char *name, const char *kind_signature,
                  ASTDataParameter *parameters, int parameter_count,
                  char **type_params, int type_param_count,
                  ASTDataConstructor *constructors, int constructor_count,
                  char **deriving, int deriving_count);
AST *ast_new_class(const char *name, const char *type_var,
                   char **superclass_names, char **superclass_type_vars,
                   int superclass_count, char **assoc_types, char **assoc_kinds,
                   int assoc_count, char **method_names, char **method_types,
                   int method_count, char **default_names, AST **default_bodies,
                   int default_count, char **law_names, char **law_types,
                   AST **law_bodies, int law_count);
AST *ast_new_instance(const char *class_name, const char *type_name,
                      char **assoc_names, char **assoc_values, int assoc_count,
                      char **method_names, AST **method_bodies,
                      int method_count);
void ast_pattern_free(ASTPattern *p);

void ast_list_append(AST *list, AST *item);
void ast_array_append(AST *array, AST *item);
AST *ast_clone(AST *ast);
void ast_free(AST *ast);
void ast_print(AST *ast);

/// Lexer

typedef enum {
  TOK_EOF,
  TOK_LPAREN,
  TOK_RPAREN,
  TOK_LBRACKET,
  TOK_RBRACKET,
  TOK_SYMBOL,
  TOK_NUMBER,
  TOK_STRING,
  TOK_PATH,
  TOK_CHAR,
  TOK_KEYWORD,
  TOK_QUOTE,          // '
  TOK_FUNCTION_QUOTE, // #'
  TOK_ARROW,          // ->
  TOK_EFFECT_ARROW,   // -e-> / -io.read->
  TOK_FEATURE_BEGIN,  // #+
  TOK_FEATURE_END,    // #---
  TOK_DOTDOT,         // ..
  TOK_DOT,            // .field  (postfix field access)
  TOK_LBRACE,         // {
  TOK_RBRACE,         // }
  TOK_HASH_LBRACE,    // #{
  TOK_PIPE,           // |
  TOK_COLON,          // :  (bare single colon, parameter type separator)
  TOK_LINE_DIRECTIVE, // #line N COL (internal, emitted by wisp, never reaches
                      // parser)
  TOK_QUASI_OPEN,     // U+231C  corner bracket open  (quasiquote sugar)
  TOK_QUASI_CLOSE,    // U+231D  corner bracket close
  TOK_UNQUOTE_OPEN,   // U+231E  bottom-left corner   (unquote hole open)
  TOK_UNQUOTE_CLOSE,  // U+231F  bottom-right corner  (unquote hole close)
  TOK_BACKTICK,       // ` — evaluated-list quasiquote
} TokenType;

typedef struct {
  TokenType type;
  char *value;
  int line;
  int column;
  bool is_vector_literal;
} Token;

typedef struct {
  const char *source;
  size_t pos;
  int line;
  int column;
} Lexer;

void lexer_init(Lexer *lex, const char *source);
Token lexer_next_token(Lexer *lex);

/// Parser

typedef struct {
  Lexer *lexer;
  Token current;
} Parser;

AST *parse_expr(Parser *p);

typedef struct {
  AST **exprs;
  size_t count;
} ASTList;

// Set the current file being parsed (for error messages)
void parser_set_context(const char *filename, const char *source);

// Parse all expressions from source
ASTList parse_all(const char *source);

// Parse a single expression (for REPL)
AST *parse(const char *source);
AST *parse_type_ast(const char *source);

const char *parser_get_filename(void);

AST *desugar_cond_ast(AST *cond_list);
AST *desugar_let_ast(AST *let_list);

// Parse an I<n>/U<n> type name. Returns true and fills *out_width and
// *out_signed when the name matches the pattern and the width is valid.
// Emits MON_DIAG_INVALID_INTEGER_TYPE_WIDTH when the pattern matches but the
// width is invalid.
// Returns false when the name does not match I/U at all.
bool parse_int_type(const char *name, int line, int col, int *out_width,
                    bool *out_signed);

/// String builder

typedef struct {
  char *data;
  size_t len;
  size_t cap;
  bool failed;
} SB;

void sb_init(SB *b);
void sb_free(SB *b);
char *sb_take(SB *b);
void sb_putc(SB *b, char c);
void sb_puts(SB *b, const char *s);

/// Ast -> Json

char *ast_to_json(AST *ast);

/// ERROR Handling

#include <setjmp.h>
#include <stdbool.h>
extern MONAD_THREAD_LOCAL jmp_buf g_reader_escape;
extern MONAD_THREAD_LOCAL bool g_reader_escape_set;
extern MONAD_THREAD_LOCAL char g_reader_error_msg[4096];

// Source map: set by the lexer when it sees a #line N COL directive
// emitted by the wisp transformer. Shifts all subsequent line/column
// reporting back to original source coordinates.
extern MONAD_THREAD_LOCAL int g_srcmap_line_bias;
extern MONAD_THREAD_LOCAL int g_srcmap_col_bias;
extern MONAD_THREAD_LOCAL int
    g_srcmap_abs_line; // when >0, overrides lex->line directly
extern MONAD_THREAD_LOCAL int
    g_quote_depth; // >0 means we are inside a quoted form
extern MONAD_THREAD_LOCAL int
    g_scope_depth; // >0 means we are inside a function body

// Param-kind lookup hook — set by wisp before parsing so the reader
// can decide whether a symbol in non-head position is infix or an argument.
// Returns 1 if the given argument slot of `func_name` expects a function
// (i.e. PARAM_FUNC), 0 otherwise. NULL = always return 0.
extern MONAD_THREAD_LOCAL int (*g_param_kind_is_func)(const char *func_name,
                                                      int arg_index);
extern MONAD_THREAD_LOCAL int (*g_is_known_function)(const char *name);

#endif
