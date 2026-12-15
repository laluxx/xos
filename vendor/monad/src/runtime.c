#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define TokenType WindowsTokenType
#include <windows.h>
#undef TokenType
#ifdef RT_STRING
#undef RT_STRING
#endif
#else
#include <dirent.h>
#include <sys/wait.h>
#endif
#include "arena.h"
#include "compiler_diagnostic.h"
#include "runtime.h"
#include "embed/include/monad/process.h"

static uint64_t rt_hash_value(RuntimeValue *v);

typedef struct RuntimeProof {
  uint64_t seal;
  char *conclusion;
} RuntimeProof;

static inline ConsCell *heap_cons_cell(void) {
  return malloc(sizeof(ConsCell));
}
static inline RuntimeList *heap_list_wrapper(void) {
  return malloc(sizeof(RuntimeList));
}
static inline RuntimeValue *heap_value(void) {
  return malloc(sizeof(RuntimeValue));
}

volatile int rt_interrupted = 0;

static int process_argc;
static char **process_argv;

void monad_process_init(int argc, char **argv) {
  process_argc = argc > 0 && argv ? argc : 0;
  process_argv = argv;
}

int64_t monad_process_argument_count(void) { return process_argc; }

const char *monad_process_argument(int64_t index) {
  return index >= 0 && index < process_argc ? process_argv[index] : NULL;
}

static int64_t process_io_error(void) { return -(errno ? errno : EIO); }

int64_t monad_text_read_file(const char *path, int64_t limit, char **text) {
  if (!text)
    return -EINVAL;
  *text = NULL;
  if (!path || limit < 0)
    return -EINVAL;
  FILE *file = fopen(path, "rb");
  if (!file)
    return process_io_error();
  int64_t status = 0;
  char *buffer = NULL;
  if (fseek(file, 0, SEEK_END) != 0) {
    status = process_io_error();
  } else {
    long size = ftell(file);
    if (size < 0)
      status = process_io_error();
    else if ((uint64_t)size > (uint64_t)limit || (uint64_t)size >= SIZE_MAX)
      status = -EFBIG;
    else if (fseek(file, 0, SEEK_SET) != 0)
      status = process_io_error();
    else {
      buffer = malloc((size_t)size + 1);
      if (!buffer)
        status = -ENOMEM;
      else if (fread(buffer, 1, (size_t)size, file) != (size_t)size)
        status = process_io_error();
      else if (memchr(buffer, '\0', (size_t)size))
        status = -EILSEQ;
      else
        buffer[size] = '\0';
    }
  }
  if (fclose(file) != 0 && status == 0)
    status = process_io_error();
  if (status != 0)
    free(buffer);
  else
    *text = buffer;
  return status;
}

int64_t monad_text_write_file(const char *path, const char *text) {
  if (!path || !text)
    return -EINVAL;
  FILE *file = fopen(path, "wb");
  if (!file)
    return process_io_error();
  size_t length = strlen(text);
  int64_t status = fwrite(text, 1, length, file) == length ? 0 : process_io_error();
  if (fclose(file) != 0 && status == 0)
    status = process_io_error();
  return status;
}

int64_t monad_process_shell(const char *command) {
  if (!command)
    return -EINVAL;
  int status = system(command);
  if (status < 0)
    return process_io_error();
#ifndef _WIN32
  if (WIFEXITED(status))
    return WEXITSTATUS(status);
  if (WIFSIGNALED(status))
    return 128 + WTERMSIG(status);
#endif
  return status;
}

void monad_process_exit(int64_t status) { exit((int)status); }

char *__rt_join_path(const char *parent, const char *child) {
  if (!parent)
    parent = "";
  if (!child)
    child = "";
  size_t parent_length = strlen(parent);
  size_t child_offset = 0;
  while (child[child_offset] == '/' || child[child_offset] == '\\')
    child_offset++;
  size_t child_length = strlen(child + child_offset);
  if (parent_length == 0)
    return strdup(child + child_offset);
  if (child_length == 0)
    return strdup(parent);
  bool has_separator =
      parent[parent_length - 1] == '/' || parent[parent_length - 1] == '\\';
#ifdef _WIN32
  const char separator = '\\';
#else
  const char separator = '/';
#endif
  char *joined =
      malloc(parent_length + (has_separator ? 0 : 1) + child_length + 1);
  if (!joined)
    return NULL;
  memcpy(joined, parent, parent_length);
  size_t offset = parent_length;
  if (!has_separator)
    joined[offset++] = separator;
  memcpy(joined + offset, child + child_offset, child_length + 1);
  return joined;
}

RuntimeValue *__rt_directory_names(const char *path, int64_t *status) {
  RuntimeList *names = rt_list_new();
  if (status)
    *status = 0;
#ifdef _WIN32
  size_t n = strlen(path);
  char *pattern = malloc(n + 3);
  if (!pattern) {
    if (status)
      *status = -8;
    return rt_value_list(names);
  }
  memcpy(pattern, path, n);
  if (n > 0 && path[n - 1] != '/' && path[n - 1] != '\\')
    pattern[n++] = '\\';
  pattern[n++] = '*';
  pattern[n] = '\0';
  WIN32_FIND_DATAA entry;
  HANDLE handle = FindFirstFileA(pattern, &entry);
  free(pattern);
  if (handle == INVALID_HANDLE_VALUE) {
    if (status)
      *status = -(int64_t)GetLastError();
    return rt_value_list(names);
  }
  do {
    const char *name = entry.cFileName;
    if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0)
      rt_list_append(names, rt_value_string(name));
  } while (FindNextFileA(handle, &entry));
  DWORD error = GetLastError();
  FindClose(handle);
  if (error != ERROR_NO_MORE_FILES && status)
    *status = -(int64_t)error;
#else
  DIR *directory = opendir(path);
  if (!directory) {
    if (status)
      *status = -(int64_t)errno;
    return rt_value_list(names);
  }
  errno = 0;
  struct dirent *entry;
  while ((entry = readdir(directory)) != NULL) {
    const char *name = entry->d_name;
    if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0)
      rt_list_append(names, rt_value_string(name));
  }
  int read_error = errno;
  if (closedir(directory) != 0 && read_error == 0)
    read_error = errno;
  if (read_error != 0 && status)
    *status = -(int64_t)read_error;
#endif
  return rt_value_list(names);
}

// Layout pointer registry — used by FFI color/struct constants at runtime
static void *g_layout_ptrs[256];
static char g_layout_names[256][256];
static int g_layout_count = 0;

void __layout_ptr_set(const char *name, void *ptr) {
  for (int i = 0; i < g_layout_count; i++) {
    if (strcmp(g_layout_names[i], name) == 0) {
      g_layout_ptrs[i] = ptr;
      return;
    }
  }
  if (g_layout_count < 256) {
    strncpy(g_layout_names[g_layout_count], name, 255);
    g_layout_ptrs[g_layout_count++] = ptr;
  }
}

void *__layout_ptr_get(const char *name) {
  for (int i = 0; i < g_layout_count; i++)
    if (strcmp(g_layout_names[i], name) == 0)
      return g_layout_ptrs[i];
  return NULL;
}

///  Global evaluation arena
//
//  All hot-path allocations (thunks, list cells, env structs, int/float/char
//  RuntimeValues) come from here.  The REPL resets this after every expression
//  so memory is reclaimed in bulk — zero per-object free overhead.
//
//  Initialised by:
//    repl_init()          -> arena_init(&g_eval_arena, 4 * 1024 * 1024)
//    compile_one()        -> arena_init(&g_eval_arena, 4 * 1024 * 1024)
//
//  Reset by:
//    repl_eval_line()     -> arena_reset(&g_eval_arena)  (all 4 call sites)
//    repl_sigint_handler  -> arena_reset(&g_eval_arena)
//
Arena g_eval_arena;

///  Step 2 — Integer interning cache
//
//  For the extremely common case of small integers (0..INT_CACHE_MAX inclusive)
//  we return a pointer into a static array that is initialised once.
//  rt_value_int() for these values does zero allocations.
//
#define INT_CACHE_MIN 0
#define INT_CACHE_MAX 65536
#define INT_CACHE_SIZE (INT_CACHE_MAX - INT_CACHE_MIN + 1)

static RuntimeValue g_int_cache_storage[INT_CACHE_SIZE];
static int g_int_cache_ready = 0;

static void int_cache_init(void) {
  if (g_int_cache_ready)
    return;
  for (int i = 0; i < INT_CACHE_SIZE; i++) {
    g_int_cache_storage[i].type = RT_INT;
    g_int_cache_storage[i].data.int_val = (int64_t)(i + INT_CACHE_MIN);
  }
  g_int_cache_ready = 1;
}

///  Step 3 — Fused ConsCell
//
//  Instead of:
//    RuntimeList  (2 pointers)  ->  malloc
//    RuntimeThunk (head)        ->  malloc
//    RuntimeThunk (tail)        ->  malloc
//    FromEnv / RangeEnv         ->  malloc
//    RuntimeValue (int result)  ->  malloc
//
//  We allocate ONE ConsCell per cons node (two inlined thunks) from the arena.
//  RuntimeList becomes a thin wrapper: just a ConsCell pointer.
//
//  NULL cell  =>  empty list.
//
// Forward declarations needed by ConsCell forcing helpers
//
static RuntimeValue *_force_head(ConsCell *c);
static RuntimeValue *_force_tail(ConsCell *c);

//  Empty list singleton — stack allocated, never freed, never in arena.
static RuntimeList _empty_list_val = {NULL};
static RuntimeList *_empty_list = &_empty_list_val;

///  Internal allocation helpers

static inline ConsCell *alloc_cons_cell(void) {
  return arena_alloc(&g_eval_arena, sizeof(ConsCell));
}

static inline RuntimeList *alloc_list_wrapper(void) {
  return arena_alloc(&g_eval_arena, sizeof(RuntimeList));
}

static inline RuntimeValue *alloc_value(void) {
  return arena_alloc(&g_eval_arena, sizeof(RuntimeValue));
}

/// Closure

RuntimeValue *rt_value_closure(void *fn_ptr, void **env, int env_size,
                               int arity) {
  RuntimeClosure *c = malloc(sizeof(RuntimeClosure));
  c->fn_ptr = fn_ptr;
  c->env_size = env_size;
  c->arity = arity;
  c->name = NULL;
  c->opaque_env = NULL;
  if (env_size > 0 && env) {
    c->env = malloc(sizeof(void *) * env_size);
    memcpy(c->env, env, sizeof(void *) * env_size);
  } else {
    c->env = NULL;
  }
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_CLOSURE;
  v->data.closure_val = c;
  return v;
}

RuntimeValue *rt_value_closure_named(void *fn_ptr, void **env, int env_size,
                                     int arity, const char *name) {
  RuntimeValue *v = rt_value_closure(fn_ptr, env, env_size, arity);
  if (name)
    v->data.closure_val->name = strdup(name);
  return v;
}

RuntimeValue *rt_value_closure_with_context(void *fn_ptr, void *context,
                                            int arity) {
  RuntimeValue *v = rt_value_closure(fn_ptr, NULL, 0, arity);
  if (v)
    v->data.closure_val->opaque_env = context;
  return v;
}

RuntimeValue *rt_value_closure_with_context_named(void *fn_ptr, void *context,
                                                  int arity, const char *name) {
  RuntimeValue *v = rt_value_closure_with_context(fn_ptr, context, arity);
  if (v && name)
    v->data.closure_val->name = strdup(name);
  return v;
}

static _Thread_local RuntimeValue *g_current_call_closure;
enum { RT_PROFILE_CALL_STACK_CAPACITY = 256 };
static _Thread_local const char
    *g_profile_call_stack[RT_PROFILE_CALL_STACK_CAPACITY];
static _Thread_local volatile sig_atomic_t g_profile_call_stack_depth;
static _Thread_local volatile sig_atomic_t g_profile_call_stack_sequence;
volatile sig_atomic_t rt_profile_call_stack_enabled;

RuntimeValue *rt_current_call_closure(void) { return g_current_call_closure; }

void rt_profile_call_stack_enable(bool enabled) {
  rt_profile_call_stack_enabled = enabled ? 1 : 0;
  if (!enabled) {
    g_profile_call_stack_sequence++;
    g_profile_call_stack_depth = 0;
    g_profile_call_stack_sequence++;
  }
}

void rt_profile_call_enter(const char *name) {
  if (!rt_profile_call_stack_enabled)
    return;
  sig_atomic_t depth = g_profile_call_stack_depth;
  if (depth >= RT_PROFILE_CALL_STACK_CAPACITY)
    return;
  g_profile_call_stack_sequence++;
  g_profile_call_stack[(size_t)depth] = name && name[0] ? name : "<anonymous>";
  g_profile_call_stack_depth = depth + 1;
  g_profile_call_stack_sequence++;
}

void rt_profile_call_exit(void) {
  if (!rt_profile_call_stack_enabled)
    return;
  sig_atomic_t depth = g_profile_call_stack_depth;
  if (depth <= 0)
    return;
  g_profile_call_stack_sequence++;
  g_profile_call_stack_depth = depth - 1;
  g_profile_call_stack_sequence++;
}

size_t rt_profile_call_stack_snapshot(char (*frames)[64], size_t capacity) {
  if (!frames || capacity == 0 || !rt_profile_call_stack_enabled)
    return 0;
  sig_atomic_t sequence = g_profile_call_stack_sequence;
  if (sequence & 1)
    return 0;
  sig_atomic_t depth = g_profile_call_stack_depth;
  if (depth < 0)
    return 0;
  size_t count = (size_t)depth;
  if (count > capacity)
    count = capacity;
  for (size_t i = 0; i < count; i++) {
    const char *name = g_profile_call_stack[(size_t)depth - i - 1];
    if (!name || !name[0])
      name = "<anonymous>";
    size_t j = 0;
    while (j < 63 && name[j]) {
      frames[i][j] = name[j];
      j++;
    }
    frames[i][j] = '\0';
  }
  return sequence == g_profile_call_stack_sequence ? count : 0;
}

RuntimeValue *rt_closure_calln(RuntimeValue *closure, int n,
                               RuntimeValue **args) {
  if (!closure || closure->type != RT_CLOSURE)
    return rt_value_nil();
  RuntimeClosure *c = closure->data.closure_val;
  typedef RuntimeValue *(*Fn)(void *, int, RuntimeValue **);
  RuntimeValue *previous = g_current_call_closure;
  g_current_call_closure = closure;
  void *environment = c->opaque_env ? c->opaque_env : (void *)c->env;
  RuntimeValue *result = ((Fn)c->fn_ptr)(environment, n, args);
  g_current_call_closure = previous;
  return result;
}

void *rt_closure_get_env(RuntimeValue *closure) {
  if (!closure || closure->type != RT_CLOSURE)
    return NULL;
  return closure->data.closure_val->env;
}

void *rt_closure_get_fn_ptr(RuntimeValue *closure) {
  if (!closure || closure->type != RT_CLOSURE)
    return NULL;
  return closure->data.closure_val->fn_ptr;
}

void rt_closure_destroy_unique(RuntimeValue *closure, uint64_t moved_fields) {
  if (!closure || closure->type != RT_CLOSURE || !closure->data.closure_val)
    return;
  RuntimeClosure *runtime_closure = closure->data.closure_val;
  for (int i = 0; i < runtime_closure->env_size; i++) {
    RuntimeValue *field = runtime_closure->env[i];
    if (!field)
      continue;
    bool moved = i < 64 && (moved_fields & (UINT64_C(1) << i));
    if (!moved)
      rt_value_free(field);
    /* This certified entry point currently accepts only heap-boxed owned
     * fields.  A moved field evacuates its payload but not its box. */
    free(field);
  }
  free(runtime_closure->env);
  free(runtime_closure->name);
  free(runtime_closure);
  free(closure);
}

///  Thunk forcing
// two specialised versions for head and tail (Step 3)

static RuntimeValue *_force_head(ConsCell *c) {
  if (c->head_forced)
    return c->head_val;
  RuntimeValue *result = c->head_fn(c->head_env);
  // Unwrap nested RT_THUNK wrappers
  while (result && result->type == RT_THUNK) {
    RuntimeThunk *inner = result->data.thunk_val;
    if (inner->forced) {
      result = inner->value;
      break;
    }
    result = inner->fn(inner->env);
    inner->value = result;
    inner->forced = 1;
  }
  c->head_val = result;
  c->head_forced = 1;
  return result;
}

static RuntimeValue *_force_tail(ConsCell *c) {
  if (c->tail_forced)
    return c->tail_val;
  RuntimeValue *result = c->tail_fn(c->tail_env);
  while (result && result->type == RT_THUNK) {
    RuntimeThunk *inner = result->data.thunk_val;
    if (inner->forced) {
      result = inner->value;
      break;
    }
    result = inner->fn(inner->env);
    inner->value = result;
    inner->forced = 1;
  }
  c->tail_val = result;
  c->tail_forced = 1;
  return result;
}

//  Legacy RuntimeThunk API  (used by rt_force, rt_thunk_of_value, etc.)
//  These are kept for compatibility with generated code that calls rt_force().
RuntimeThunk *rt_thunk_of_value(RuntimeValue *val) {
  RuntimeThunk *t = arena_alloc(&g_eval_arena, sizeof(RuntimeThunk));
  t->fn = NULL;
  t->env = NULL;
  t->value = val;
  t->forced = 1;
  return t;
}

RuntimeThunk *rt_thunk_create(ThunkFn fn, void *env) {
  RuntimeThunk *t = arena_alloc(&g_eval_arena, sizeof(RuntimeThunk));
  t->fn = fn;
  t->env = env;
  t->value = NULL;
  t->forced = 0;
  return t;
}

RuntimeValue *rt_force(RuntimeThunk *thunk) {
  if (!thunk)
    return rt_value_nil();
  if (thunk->forced)
    return thunk->value;

  RuntimeValue *result = thunk->fn(thunk->env);

  while (result && result->type == RT_THUNK) {
    RuntimeThunk *inner = result->data.thunk_val;
    if (inner->forced) {
      result = inner->value;
      break;
    }
    result = inner->fn(inner->env);
    inner->value = result;
    inner->forced = 1;
  }

  thunk->value = result;
  thunk->forced = 1;
  return result;
}

///  Lazy list public API

RuntimeList *rt_list_empty(void) { return _empty_list; }

RuntimeList *rt_list_new(void) {
  RuntimeList *lst = heap_list_wrapper();
  lst->cell = NULL;
  return lst;
}

int rt_list_is_empty_list(RuntimeList *list) {
  return (!list || list->cell == NULL) ? 1 : 0;
}

int rt_is_pair(RuntimeValue *v) {
  if ((uintptr_t)v < 0x10000)
    return 0;
  if (!v)
    return 0;
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  if (!v || v->type != RT_LIST)
    return 0;
  RuntimeList *l = v->data.list_val;
  return !rt_list_is_empty_list(l);
}

// Public: takes pre-built legacy RuntimeThunk* for compatibility with codegen
// that still calls rt_list_lazy_cons directly.
RuntimeList *rt_list_lazy_cons(RuntimeThunk *head_thunk,
                               RuntimeThunk *tail_thunk) {
  ConsCell *c = alloc_cons_cell();

  // Head — if already forced, short-circuit
  if (head_thunk && head_thunk->forced) {
    c->head_fn = NULL;
    c->head_env = NULL;
    c->head_val = head_thunk->value;
    c->head_forced = 1;
  } else if (head_thunk) {
    c->head_fn = head_thunk->fn;
    c->head_env = head_thunk->env;
    c->head_val = NULL;
    c->head_forced = 0;
  } else {
    c->head_fn = NULL;
    c->head_env = NULL;
    c->head_val = NULL;
    c->head_forced = 0;
  }

  // Tail
  if (tail_thunk && tail_thunk->forced) {
    c->tail_fn = NULL;
    c->tail_env = NULL;
    c->tail_val = tail_thunk->value;
    c->tail_forced = 1;
  } else if (tail_thunk) {
    c->tail_fn = tail_thunk->fn;
    c->tail_env = tail_thunk->env;
    c->tail_val = NULL;
    c->tail_forced = 0;
  } else {
    c->tail_fn = NULL;
    c->tail_env = NULL;
    c->tail_val = NULL;
    c->tail_forced = 1; // NULL tail = end of list
  }

  RuntimeList *lst = alloc_list_wrapper();
  lst->cell = c;
  return lst;
}

// Strict cons: head is already evaluated, tail is already a RuntimeList*.
RuntimeList *rt_list_cons(RuntimeValue *head_val, RuntimeList *tail_list) {
  ConsCell *c = heap_cons_cell();
  c->head_fn = NULL;
  c->head_env = NULL;
  c->head_val = head_val;
  c->head_forced = 1;
  c->tail_fn = NULL;
  c->tail_env = NULL;

  RuntimeValue *tv = heap_value();
  tv->type = RT_LIST;
  tv->data.list_val = tail_list;
  c->tail_val = tv;
  c->tail_forced = 1;

  RuntimeList *lst = heap_list_wrapper();
  lst->cell = c;
  return lst;
}

RuntimeValue *rt_list_car(RuntimeList *list) {
  if (rt_list_is_empty_list(list))
    return rt_value_nil();
  return _force_head(list->cell);
}

RuntimeList *rt_list_cdr(RuntimeList *list) {
  if (rt_list_is_empty_list(list))
    return rt_list_empty();

  RuntimeValue *tv = _force_tail(list->cell);
  if (!tv || tv->type == RT_NIL)
    return rt_list_empty();
  if (tv->type == RT_LIST)
    return tv->data.list_val;
  return rt_list_empty();
}

RuntimeValue *rt_list_cdr_value(RuntimeList *list) {
  if (rt_list_is_empty_list(list))
    return rt_value_nil();
  RuntimeValue *tail = _force_tail(list->cell);
  return tail ? tail : rt_value_nil();
}

RuntimeValue *rt_value_cons(RuntimeValue *head, RuntimeValue *tail) {
  ConsCell *cell = alloc_cons_cell();
  cell->head_fn = NULL;
  cell->head_env = NULL;
  cell->head_val = head ? head : rt_value_nil();
  cell->head_forced = 1;
  cell->tail_fn = NULL;
  cell->tail_env = NULL;
  cell->tail_val = tail ? tail : rt_value_nil();
  cell->tail_forced = 1;
  RuntimeList *list = alloc_list_wrapper();
  list->cell = cell;
  return rt_value_list(list);
}

RuntimeValue *rt_list_nth(RuntimeList *list, int64_t index) {
  if (!list)
    return rt_value_nil();
  if (index < 0)
    return rt_value_nil();
  /* Auto-unbox RuntimeValue* → RuntimeList* */
  {
    int tag = (int)((RuntimeValue *)list)->type;
    if (tag == RT_LIST)
      list = ((RuntimeValue *)list)->data.list_val;
    else if (tag == RT_NIL ||
             (tag >= 0 && tag < RT_VALUE_TYPE_COUNT && tag != RT_LIST))
      return rt_value_nil();
  }
  RuntimeList *cur = list;
  for (int64_t i = 0; i < index; i++) {
    if (rt_list_is_empty_list(cur))
      return rt_value_nil();
    cur = rt_list_cdr(cur);
  }
  return rt_list_car(cur);
}

int64_t rt_list_length(RuntimeList *list) {
  /* Guard: if the pointer looks like a RuntimeValue* (has a valid RT_LIST
   * tag at offset 0), unbox it first so callers that pass a RuntimeValue*
   * directly don't crash.                                                 */
  if (list) {
    int tag = (int)((RuntimeValue *)list)->type;
    if (tag == RT_LIST)
      list = ((RuntimeValue *)list)->data.list_val;
    else if (tag == RT_NIL ||
             (tag >= 0 && tag < RT_VALUE_TYPE_COUNT && tag != RT_LIST))
      return 0;
  }
  int64_t len = 0;
  RuntimeList *cur = list;
  while (!rt_list_is_empty_list(cur)) {
    len++;
    cur = rt_list_cdr(cur);
  }
  return len;
}

// Destructive append of an already-evaluated value.
// Walks the spine and attaches a new strict cons cell at the end.
// Used by printing helpers and rt_list_take.
static RuntimeValue *rt_list_owned_copy_depth(RuntimeValue *value,
                                              unsigned depth);

static RuntimeValue *rt_list_owned_copy(RuntimeValue *value) {
  return rt_list_owned_copy_depth(value, 0);
}

static RuntimeValue *rt_list_owned_copy_depth(RuntimeValue *value,
                                              unsigned depth) {
  if (!value)
    return rt_value_nil();
  switch (value->type) {
  case RT_STRING:
    return rt_value_string(value->data.string_val);
  case RT_SYMBOL:
    return rt_value_symbol(value->data.symbol_val);
  case RT_KEYWORD:
    return rt_value_keyword(value->data.keyword_val);
  case RT_INT:
    return rt_value_int(value->data.int_val);
  case RT_BOOL:
    return rt_value_bool(value->data.int_val != 0);
  case RT_FLOAT:
    return rt_value_float(value->data.float_val);
  case RT_CHAR:
    return rt_value_char(value->data.char_val);
  case RT_NIL:
    return rt_value_nil();
  case RT_LIST: {
    if (depth >= 256)
      return rt_value_nil();
    RuntimeValue **heads = NULL;
    size_t count = 0, capacity = 0;
    RuntimeValue *cursor = value;
    while (cursor && cursor->type == RT_LIST &&
           !rt_list_is_empty_list(cursor->data.list_val)) {
      if (count == capacity) {
        size_t next_capacity = capacity ? capacity * 2 : 16;
        RuntimeValue **next = realloc(heads, next_capacity * sizeof(*heads));
        if (!next) {
          free(heads);
          return rt_value_nil();
        }
        heads = next;
        capacity = next_capacity;
      }
      RuntimeList *list = cursor->data.list_val;
      heads[count++] = rt_list_owned_copy_depth(rt_list_car(list), depth + 1);
      cursor = rt_list_cdr_value(list);
    }
    RuntimeValue *copy = rt_list_owned_copy_depth(cursor, depth + 1);
    while (count)
      copy = rt_value_cons(heads[--count], copy);
    free(heads);
    return copy;
  }
  default:
    return value;
  }
}

void rt_list_append(RuntimeList *list, RuntimeValue *value) {
  if (!list)
    return;

  /* List construction takes ownership of its element.  Generated code may
   * release the temporary box immediately after append, so copy the scalar
   * payloads here instead of retaining a pointer whose string buffer is
   * about to be reclaimed. */
  value = rt_list_owned_copy(value);

  ConsCell *new_c = heap_cons_cell();
  new_c->head_fn = NULL;
  new_c->head_env = NULL;
  new_c->head_val = value;
  new_c->head_forced = 1;
  new_c->tail_fn = NULL;
  new_c->tail_env = NULL;
  new_c->tail_val = NULL;
  new_c->tail_forced = 1;

  RuntimeList *new_cell = heap_list_wrapper();
  new_cell->cell = new_c;

  // If list is empty (cell == NULL), seed it in-place.
  // IMPORTANT: callers must NEVER pass the global _empty_list singleton here —
  // they must pass their own heap_list_wrapper() with cell=NULL.
  if (list->cell == NULL) {
    list->cell = new_c;
    return;
  }

  RuntimeList *cur = list;
  while (1) {
    ConsCell *cc = cur->cell;
    if (!cc)
      break;

    if (!cc->tail_forced) {
      RuntimeValue *tv = _force_tail(cc);
      if (!tv || tv->type == RT_NIL ||
          (tv->type == RT_LIST && rt_list_is_empty_list(tv->data.list_val))) {
        RuntimeValue *link = heap_value();
        link->type = RT_LIST;
        link->data.list_val = new_cell;
        cc->tail_val = link;
        cc->tail_forced = 1;
        return;
      }
      if (tv->type == RT_LIST) {
        cur = tv->data.list_val;
        continue;
      }
      RuntimeValue *link = heap_value();
      link->type = RT_LIST;
      link->data.list_val = new_cell;
      cc->tail_val = link;
      cc->tail_forced = 1;
      return;
    }

    RuntimeValue *tv = cc->tail_val;
    if (!tv || tv->type == RT_NIL ||
        (tv->type == RT_LIST && rt_list_is_empty_list(tv->data.list_val))) {
      RuntimeValue *link = heap_value();
      link->type = RT_LIST;
      link->data.list_val = new_cell;
      cc->tail_val = link;
      cc->tail_forced = 1;
      return;
    }
    if (tv->type == RT_LIST) {
      cur = tv->data.list_val;
      continue;
    }
    RuntimeValue *link = heap_value();
    link->type = RT_LIST;
    link->data.list_val = new_cell;
    cc->tail_val = link;
    cc->tail_forced = 1;
    return;
  }
}

///  Pure lazy append

typedef struct {
  RuntimeList *rest;
  RuntimeList *b;
} AppendEnv;
static RuntimeValue *_rt_append_tail_fn(void *e);

// Internal: both a and b are guaranteed raw RuntimeList* — no unboxing needed.
static RuntimeList *_rt_list_append_lists_raw(RuntimeList *a, RuntimeList *b) {
  if (rt_list_is_empty_list(a))
    return b;

  ConsCell *c = alloc_cons_cell();
  c->head_fn = NULL;
  c->head_env = NULL;
  c->head_val = _force_head(a->cell);
  c->head_forced = 1;

  AppendEnv *env = arena_alloc(&g_eval_arena, sizeof(AppendEnv));
  env->rest = rt_list_cdr(a);
  env->b = b;
  c->tail_fn = _rt_append_tail_fn;
  c->tail_env = env;
  c->tail_val = NULL;
  c->tail_forced = 0;

  RuntimeList *lst = alloc_list_wrapper();
  lst->cell = c;
  return lst;
}

// Public: accepts either RuntimeValue*(RT_LIST) or raw RuntimeList*.
RuntimeList *rt_list_append_lists(RuntimeList *a, RuntimeList *b) {
  a = rt_unbox_list((RuntimeValue *)a);
  b = rt_unbox_list((RuntimeValue *)b);
  return _rt_list_append_lists_raw(a, b);
}

static RuntimeValue *_rt_append_tail_fn(void *e) {
  AppendEnv *env = (AppendEnv *)e;
  // env->rest and env->b are raw RuntimeList* from rt_list_cdr — use raw
  // version.
  RuntimeList *result = _rt_list_append_lists_raw(env->rest, env->b);
  RuntimeValue *rv = alloc_value();
  rv->type = RT_LIST;
  rv->data.list_val = result;
  return rv;
}

RuntimeList *rt_list_copy(RuntimeList *src) {
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  RuntimeList *cur = src;
  while (!rt_list_is_empty_list(cur)) {
    rt_list_append(out, rt_list_car(cur));
    cur = rt_list_cdr(cur);
  }
  return out;
}

RuntimeList *rt_make_list(int64_t n, RuntimeValue *fill_val) {
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  for (int64_t i = 0; i < n; i++)
    rt_list_append(out, fill_val);
  return out;
}

// --- [lo .. hi] range ---
typedef struct {
  int64_t lo;
  int64_t hi;
} RangeEnv;

static RuntimeValue *_rt_range_tail_fn(void *e) {
  RangeEnv *env = (RangeEnv *)e;
  RuntimeValue *rv = malloc(sizeof(RuntimeValue)); // was: alloc_value()
  rv->type = RT_LIST;
  rv->data.list_val = rt_list_range(env->lo, env->hi);
  return rv;
}

RuntimeList *rt_list_range(int64_t lo, int64_t hi) {
  if (lo > hi)
    return rt_list_empty();
  RuntimeValue *head_val = rt_value_int(lo);

  ConsCell *c = heap_cons_cell();
  c->head_fn = NULL;
  c->head_env = NULL;
  c->head_val = head_val;
  c->head_forced = 1;

  RangeEnv *env = malloc(sizeof(RangeEnv)); // was: arena_alloc
  env->lo = lo + 1;
  env->hi = hi;
  c->tail_fn = _rt_range_tail_fn;
  c->tail_env = env;
  c->tail_val = NULL;
  c->tail_forced = 0;

  RuntimeList *lst = heap_list_wrapper();
  lst->cell = c;
  return lst;
}

// --- [lo ..] infinite ---
typedef struct {
  int64_t n;
} FromEnv;

static RuntimeValue *_rt_from_tail_fn(void *e) {
  FromEnv *env = (FromEnv *)e;
  RuntimeList *result = rt_list_from(env->n); // now heap-allocates recursively
  RuntimeValue *rv = malloc(sizeof(RuntimeValue)); // was: alloc_value()
  rv->type = RT_LIST;
  rv->data.list_val = result;
  return rv;
}

// --- [lo ..] infinite ---
RuntimeList *rt_list_from(int64_t lo) {
  RuntimeValue *head_val = rt_value_int(lo);

  ConsCell *c = heap_cons_cell(); // was: alloc_cons_cell()
  c->head_fn = NULL;
  c->head_env = NULL;
  c->head_val = head_val;
  c->head_forced = 1;

  FromEnv *env = malloc(sizeof(FromEnv)); // was: arena_alloc(...)
  env->n = lo + 1;
  c->tail_fn = _rt_from_tail_fn;
  c->tail_env = env;
  c->tail_val = NULL;
  c->tail_forced = 0;

  RuntimeList *lst = heap_list_wrapper(); // was: alloc_list_wrapper()
  lst->cell = c;
  return lst;
}

// --- [lo, next ..] arithmetic sequence ---
typedef struct {
  int64_t n;
  int64_t step;
} FromStepEnv;

static RuntimeValue *_rt_from_step_tail_fn(void *e) {
  FromStepEnv *env = (FromStepEnv *)e;
  RuntimeValue *rv = malloc(sizeof(RuntimeValue)); // was: alloc_value()
  rv->type = RT_LIST;
  rv->data.list_val = rt_list_from_step(env->n, env->step);
  return rv;
}

RuntimeList *rt_list_from_step(int64_t lo, int64_t step) {
  RuntimeValue *head_val = rt_value_int(lo);

  ConsCell *c = heap_cons_cell();
  c->head_fn = NULL;
  c->head_env = NULL;
  c->head_val = head_val;
  c->head_forced = 1;

  FromStepEnv *env = malloc(sizeof(FromStepEnv)); // was: arena_alloc
  env->n = lo + step;
  env->step = step;
  c->tail_fn = _rt_from_step_tail_fn;
  c->tail_env = env;
  c->tail_val = NULL;
  c->tail_forced = 0;

  RuntimeList *lst = heap_list_wrapper();
  lst->cell = c;
  return lst;
}

// --- take / drop ---

RuntimeList *rt_list_take(RuntimeList *list, int64_t n) {
  if (n <= 0 || rt_list_is_empty_list(list))
    return rt_list_empty();
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  RuntimeList *cur = list;
  for (int64_t i = 0; i < n && !rt_list_is_empty_list(cur); i++) {
    rt_list_append(out, rt_list_car(cur));
    cur = rt_list_cdr(cur);
  }
  return out;
}

char *rt_string_take(const char *s, int64_t n) {
  if (!s)
    return strdup("");
  int64_t len = (int64_t)strlen(s);
  if (n < 0)
    n = 0;
  if (n > len)
    n = len;
  char *result = malloc(n + 1);
  memcpy(result, s, n);
  result[n] = '\0';
  return result;
}

char *rt_string_drop(const char *s, int64_t n) {
  if (!s)
    return strdup("");
  int64_t len = (int64_t)strlen(s);
  if (n < 0)
    n = 0;
  if (n > len)
    n = len;
  return strdup(s + n);
}

int64_t rt_string_byte(const char *s, int64_t index) {
  if (!s || index < 0 || index >= (int64_t)strlen(s))
    return -1;
  return (unsigned char)s[index];
}

char *rt_char_string(int64_t codepoint) {
  char *result = malloc(2);
  result[0] = (char)(unsigned char)codepoint;
  result[1] = '\0';
  return result;
}

char *rt_int_to_string(int64_t value) {
  int needed = snprintf(NULL, 0, "%lld", (long long)value);
  if (needed < 0)
    return strdup("");
  char *result = malloc((size_t)needed + 1);
  if (!result)
    return NULL;
  snprintf(result, (size_t)needed + 1, "%lld", (long long)value);
  return result;
}

char *rt_string_concat(const char *a, const char *b) {
  if (!a)
    a = "";
  if (!b)
    b = "";
  size_t la = strlen(a);
  size_t lb = strlen(b);
  char *result = malloc(la + lb + 1);
  memcpy(result, a, la);
  memcpy(result + la, b, lb + 1);
  return result;
}

RuntimeList *rt_string_to_list(const char *s) {
  RuntimeList *result = rt_list_new();
  if (!s)
    return result;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++)
    rt_list_append(result, rt_value_char((char)*p));
  return result;
}

typedef struct {
  uint32_t tag;
  uint32_t padding;
  uintptr_t fields[2];
} CorePrimitiveAdt;

static CorePrimitiveAdt *core_primitive_adt(uint32_t tag) {
  CorePrimitiveAdt *value = calloc(1, sizeof(*value));
  if (value)
    value->tag = tag;
  return value;
}

void *rt_nat_from_int(int64_t value) {
  if (value < 0)
    return NULL;
  uint64_t node_count = (uint64_t)value + 1;
  if (node_count > SIZE_MAX / sizeof(CorePrimitiveAdt))
    return NULL;

  CorePrimitiveAdt *nodes = calloc((size_t)node_count, sizeof(*nodes));
  if (!nodes)
    return NULL;
  for (uint64_t index = 1; index < node_count; index++) {
    nodes[index].tag = 1;
    nodes[index].fields[0] = (uintptr_t)&nodes[index - 1];
  }
  return &nodes[value];
}

static bool core_utf8_decode(const unsigned char *text, uint32_t *scalar,
                             size_t *width) {
  unsigned char first = text[0];
  if (first <= 0x7f) {
    *scalar = first;
    *width = 1;
    return true;
  }
  if (first >= 0xc2 && first <= 0xdf && (text[1] & 0xc0) == 0x80) {
    *scalar = ((uint32_t)(first & 0x1f) << 6) | (text[1] & 0x3f);
    *width = 2;
    return true;
  }
  if (first >= 0xe0 && first <= 0xef && text[1] && text[2] &&
      (text[1] & 0xc0) == 0x80 && (text[2] & 0xc0) == 0x80 &&
      !(first == 0xe0 && text[1] < 0xa0) &&
      !(first == 0xed && text[1] >= 0xa0)) {
    *scalar = ((uint32_t)(first & 0x0f) << 12) |
              ((uint32_t)(text[1] & 0x3f) << 6) | (text[2] & 0x3f);
    *width = 3;
    return true;
  }
  if (first >= 0xf0 && first <= 0xf4 && text[1] && text[2] && text[3] &&
      (text[1] & 0xc0) == 0x80 && (text[2] & 0xc0) == 0x80 &&
      (text[3] & 0xc0) == 0x80 && !(first == 0xf0 && text[1] < 0x90) &&
      !(first == 0xf4 && text[1] >= 0x90)) {
    *scalar = ((uint32_t)(first & 0x07) << 18) |
              ((uint32_t)(text[1] & 0x3f) << 12) |
              ((uint32_t)(text[2] & 0x3f) << 6) | (text[3] & 0x3f);
    *width = 4;
    return true;
  }
  return false;
}

static bool core_utf8_encode(uint32_t scalar, char bytes[4], size_t *width) {
  if (scalar <= 0x7f) {
    bytes[0] = (char)scalar;
    *width = 1;
  } else if (scalar <= 0x7ff) {
    bytes[0] = (char)(0xc0 | (scalar >> 6));
    bytes[1] = (char)(0x80 | (scalar & 0x3f));
    *width = 2;
  } else if (scalar <= 0xffff && !(scalar >= 0xd800 && scalar <= 0xdfff)) {
    bytes[0] = (char)(0xe0 | (scalar >> 12));
    bytes[1] = (char)(0x80 | ((scalar >> 6) & 0x3f));
    bytes[2] = (char)(0x80 | (scalar & 0x3f));
    *width = 3;
  } else if (scalar <= 0x10ffff) {
    bytes[0] = (char)(0xf0 | (scalar >> 18));
    bytes[1] = (char)(0x80 | ((scalar >> 12) & 0x3f));
    bytes[2] = (char)(0x80 | ((scalar >> 6) & 0x3f));
    bytes[3] = (char)(0x80 | (scalar & 0x3f));
    *width = 4;
  } else {
    return false;
  }
  return true;
}

static void *core_unicode_scalar(uint32_t scalar) {
  CorePrimitiveAdt *value = core_primitive_adt(0);
  if (value)
    value->fields[0] = scalar;
  return value;
}

static bool core_scalar_from_value(RuntimeValue *value, uint32_t *scalar) {
  if (!value)
    return false;
  if (value->type == RT_OPAQUE) {
    CorePrimitiveAdt *character = value->data.opaque_val;
    if (!character || character->tag != 0)
      return false;
    *scalar = (uint32_t)character->fields[0];
    return *scalar <= 0x10ffff && !(*scalar >= 0xd800 && *scalar <= 0xdfff);
  }
  if (value->type == RT_CHAR) {
    *scalar = (unsigned char)value->data.char_val;
    return true;
  }
  return false;
}

void *primStringUncons(const char *text) {
  if (!text)
    text = "";
  uint32_t scalar = 0;
  size_t width = 0;
  CorePrimitiveAdt *maybe = NULL;
  if (!text[0] ||
      !core_utf8_decode((const unsigned char *)text, &scalar, &width)) {
    return core_primitive_adt(0); /* Nothing */
  }

  CorePrimitiveAdt *pair = core_primitive_adt(0); /* SigmaPair */
  char *rest = strdup(text + width);
  void *character = core_unicode_scalar(scalar);
  maybe = core_primitive_adt(1); /* Just */
  if (!pair || !rest || !character || !maybe) {
    free(pair);
    free(rest);
    free(character);
    free(maybe);
    return NULL;
  }
  pair->fields[0] = (uintptr_t)character;
  pair->fields[1] = (uintptr_t)rest;
  maybe->fields[0] = (uintptr_t)pair;
  return maybe;
}

RuntimeList *primStringToList(const char *text) {
  RuntimeList *characters = rt_list_new();
  if (!characters || !text)
    return characters;
  const unsigned char *cursor = (const unsigned char *)text;
  while (*cursor) {
    uint32_t scalar = 0;
    size_t width = 0;
    if (!core_utf8_decode(cursor, &scalar, &width))
      break;
    void *character = core_unicode_scalar(scalar);
    if (!character)
      return characters;
    rt_list_append(characters, rt_value_opaque(character));
    cursor += width;
  }
  return characters;
}

char *primStringFromList(RuntimeList *characters) {
  size_t capacity = 32;
  size_t length = 0;
  char *text = malloc(capacity);
  if (!text)
    return NULL;
  /* Core's generic collection ABI boxes list values, while direct runtime
   * callers pass RuntimeList*. Normalize both at this primitive boundary. */
  RuntimeList *list = rt_unbox_list((RuntimeValue *)characters);
  for (RuntimeList *cursor = list; cursor && !rt_list_is_empty_list(cursor);
       cursor = rt_list_cdr(cursor)) {
    uint32_t scalar = 0;
    size_t width = 0;
    char bytes[4];
    if (!core_scalar_from_value(rt_list_car(cursor), &scalar) ||
        !core_utf8_encode(scalar, bytes, &width)) {
      free(text);
      return NULL;
    }
    if (length + width + 1 > capacity) {
      size_t next_capacity = capacity;
      while (next_capacity < length + width + 1)
        next_capacity *= 2;
      char *next = realloc(text, next_capacity);
      if (!next) {
        free(text);
        return NULL;
      }
      text = next;
      capacity = next_capacity;
    }
    memcpy(text + length, bytes, width);
    length += width;
  }
  text[length] = '\0';
  return text;
}

char *primStringAppend(const char *left, const char *right) {
  return rt_string_concat(left, right);
}

int primStringEquality(const char *left, const char *right) {
  return strcmp(left ? left : "", right ? right : "") == 0;
}

int primFloatInequality(double left, double right) { return left != right; }

int primFloatEquality(double left, double right) { return left == right; }

int primFloatLess(double left, double right) { return left < right; }

int primFloatIsInfinite(double value) { return isinf(value); }

int primFloatIsNaN(double value) { return isnan(value); }

int primFloatIsNegativeZero(double value) {
  return value == 0.0 && signbit(value);
}

int primFloatIsSafeInteger(double value) {
  return isfinite(value) && trunc(value) == value &&
         fabs(value) <= 9007199254740991.0;
}

double primFloatPlus(double left, double right) { return left + right; }

double primFloatMinus(double left, double right) { return left - right; }

double primFloatTimes(double left, double right) { return left * right; }

double primFloatDiv(double left, double right) { return left / right; }

double primFloatPow(double left, double right) { return pow(left, right); }

double primFloatNegate(double value) { return -value; }

double primFloatSqrt(double value) { return sqrt(value); }

double primFloatExp(double value) { return exp(value); }

double primFloatLog(double value) { return log(value); }

double primFloatSin(double value) { return sin(value); }

double primFloatCos(double value) { return cos(value); }

double primFloatTan(double value) { return tan(value); }

double primFloatASin(double value) { return asin(value); }

double primFloatACos(double value) { return acos(value); }

double primFloatATan(double value) { return atan(value); }

double primFloatATan2(double y, double x) { return atan2(y, x); }

double primFloatSinh(double value) { return sinh(value); }

double primFloatCosh(double value) { return cosh(value); }

double primFloatTanh(double value) { return tanh(value); }

double primFloatASinh(double value) { return asinh(value); }

double primFloatACosh(double value) { return acosh(value); }

double primFloatATanh(double value) { return atanh(value); }

static uint32_t core_scalar_payload(void *character) {
  CorePrimitiveAdt *value = character;
  return value && value->tag == 0 ? (uint32_t)value->fields[0] : 0xfffd;
}

void *Builtin_Char__primByteCharToNat(uint8_t character) {
  return rt_nat_from_int((int64_t)character);
}

void *primByteCharToNat(uint8_t character) {
  return Builtin_Char__primByteCharToNat(character);
}

void *primNonnegativeIntToNat(int64_t value) { return rt_nat_from_int(value); }

/* Builtin.Char.Char is represented by the one-field UnicodeScalar ADT.
 * Codegen stores the tag in the first word and its Int payload at byte 8. */
int primCharEquality(const void *left, const void *right) {
  if (!left || !right)
    return left == right;
  int64_t left_scalar;
  int64_t right_scalar;
  const size_t payload_offset = sizeof(uint64_t);
  memcpy(&left_scalar, (const unsigned char *)left + payload_offset,
         sizeof(left_scalar));
  memcpy(&right_scalar, (const unsigned char *)right + payload_offset,
         sizeof(right_scalar));
  return left_scalar == right_scalar;
}

RuntimeValue *primWord64ToNat(RuntimeValue *word_value) {
  uint64_t word = (uint64_t)rt_unbox_int(word_value);
  if (word >= SIZE_MAX)
    return NULL;
  size_t node_count = (size_t)word + 1;
  if (node_count > SIZE_MAX / sizeof(CorePrimitiveAdt))
    return NULL;

  CorePrimitiveAdt *natural = calloc(node_count, sizeof(*natural));
  if (!natural)
    return NULL;
  natural[word].tag = 0;
  for (size_t i = (size_t)word; i > 0; i--) {
    natural[i - 1].tag = 1;
    natural[i - 1].fields[0] = (uintptr_t)&natural[i];
  }
  return rt_value_opaque(natural);
}

RuntimeValue *primWord64FromNat(void *natural) {
  CorePrimitiveAdt *current = natural;
  if (current && current->tag == RT_OPAQUE)
    current = rt_unbox_opaque((RuntimeValue *)current);
  uint64_t word = 0;
  while (current && current->tag == 1) {
    word++;
    current = (CorePrimitiveAdt *)current->fields[0];
    if (current && current->tag == RT_OPAQUE)
      current = rt_unbox_opaque((RuntimeValue *)current);
  }
  if (!current || current->tag != 0)
    word = 0;
  int64_t signed_word;
  memcpy(&signed_word, &word, sizeof(signed_word));
  return rt_value_int(signed_word);
}

static char *core_quote_text(const char *text, char quote) {
  size_t length = text ? strlen(text) : 0;
  char *result = malloc(length * 2 + 3);
  if (!result)
    return NULL;
  size_t out = 0;
  result[out++] = quote;
  for (size_t i = 0; i < length; i++) {
    unsigned char byte = (unsigned char)text[i];
    if (byte == (unsigned char)quote || byte == '\\') {
      result[out++] = '\\';
      result[out++] = (char)byte;
    } else if (byte == '\n' || byte == '\r' || byte == '\t') {
      result[out++] = '\\';
      result[out++] = byte == '\n' ? 'n' : byte == '\r' ? 'r' : 't';
    } else {
      result[out++] = (char)byte;
    }
  }
  result[out++] = quote;
  result[out] = '\0';
  return result;
}

char *primShowChar(void *character) {
  uint32_t scalar = core_scalar_payload(character);
  char bytes[4];
  size_t width = 0;
  if (scalar == '\n')
    return strdup("'\\n'");
  if (scalar == '\r')
    return strdup("'\\r'");
  if (scalar == '\t')
    return strdup("'\\t'");
  if (scalar == '\\')
    return strdup("'\\\\'");
  if (scalar == '\'')
    return strdup("'\\''");
  if (!core_utf8_encode(scalar, bytes, &width))
    return strdup("'�'");
  char *result = malloc(width + 3);
  if (!result)
    return NULL;
  result[0] = '\'';
  memcpy(result + 1, bytes, width);
  result[width + 1] = '\'';
  result[width + 2] = '\0';
  return result;
}

char *primShowString(const char *text) {
  return core_quote_text(text ? text : "", '"');
}

static bool core_primitive_nat_value(void *natural, size_t *result) {
  if (!result)
    return false;
  size_t value = 0;
  CorePrimitiveAdt *current = natural;
  while (current && current->tag == 1) {
    if (value == SIZE_MAX)
      return false;
    value++;
    current = (CorePrimitiveAdt *)current->fields[0];
  }
  *result = value;
  return true;
}

char *primShowNat(void *natural) {
  size_t value = 0;
  if (!core_primitive_nat_value(natural, &value))
    return NULL;
  int needed = snprintf(NULL, 0, "%zu", value);
  if (needed < 0)
    return NULL;
  char *text = malloc((size_t)needed + 1);
  if (text)
    snprintf(text, (size_t)needed + 1, "%zu", value);
  return text;
}

char *primShowInteger(void *integer) {
  CorePrimitiveAdt *value = integer;
  if (!value || value->tag > 1)
    return NULL;

  size_t magnitude = 0;
  if (!core_primitive_nat_value((void *)value->fields[0], &magnitude) ||
      (value->tag == 1 && magnitude == SIZE_MAX))
    return NULL;

  bool negative = value->tag == 1;
  if (negative)
    magnitude++;
  const char *format = negative ? "-%zu" : "%zu";
  int needed = snprintf(NULL, 0, format, magnitude);
  if (needed < 0)
    return NULL;
  char *result = malloc((size_t)needed + 1);
  if (!result)
    return NULL;
  snprintf(result, (size_t)needed + 1, format, magnitude);
  return result;
}

void *rt_arr_concat(void *d1, int64_t l1, void *d2, int64_t l2,
                    int64_t elem_size) {
  if (l1 <= 0 && l2 <= 0)
    return NULL;
  void *result = calloc(l1 + l2, elem_size);
  if (l1 > 0 && d1)
    memcpy(result, d1, l1 * elem_size);
  if (l2 > 0 && d2)
    memcpy((char *)result + (l1 * elem_size), d2, l2 * elem_size);
  return result;
}

RuntimeValue *rt_coll_wrap(RuntimeValue *coll, RuntimeValue *item) {
  if (!coll)
    return rt_value_list(rt_list_cons(item, rt_list_empty()));
  if (coll->type == RT_STRING) {
    char buf[2] = {(char)rt_unbox_char(item), '\0'};
    return rt_value_string(buf);
  }
  if (coll->type == RT_ARRAY) {
    RuntimeValue *arr = rt_value_array(1);
    rt_array_set(arr, 0, item);
    return arr;
  }
  return rt_value_list(rt_list_cons(item, rt_list_empty()));
}

RuntimeValue *rt_coll_empty(RuntimeValue *coll) {
  if (!coll)
    return rt_value_list(rt_list_empty());
  if ((uintptr_t)coll >= 0x10000) {
    int _tag = (int)coll->type;
    if (_tag < 0 || _tag >= RT_VALUE_TYPE_COUNT)
      return rt_value_list(rt_list_empty());
  }
  if (coll->type == RT_STRING)
    return rt_value_string("");
  if (coll->type == RT_ARRAY)
    return rt_value_array(0);
  return rt_value_list(rt_list_empty());
}

int rt_coll_is_empty(RuntimeValue *coll) {
  if (!coll)
    return 1;
  if ((uintptr_t)coll >= 0x10000) {
    int tag = (int)coll->type;
    if (tag < 0 || tag >= RT_VALUE_TYPE_COUNT)
      return rt_list_is_empty_list((RuntimeList *)coll);
  }
  if (coll->type == RT_STRING)
    return coll->data.string_val[0] == '\0';
  if (coll->type == RT_ARRAY)
    return coll->data.array_val.length == 0;
  if (coll->type == RT_LIST)
    return rt_list_is_empty_list(coll->data.list_val);
  return 1;
}

RuntimeValue *rt_coll_lazy_cons(RuntimeValue *head, RuntimeThunk *tail_thunk) {
  /* Force the tail immediately so we can inspect its type and dispatch
   * to the correct collection concat, preserving String and Array types. */
  RuntimeValue *tail = rt_force(tail_thunk);
  return rt_coll_concat(head, tail);
}

RuntimeValue *rt_coll_concat(RuntimeValue *a, RuntimeValue *b) {
  if (!a)
    return b;
  if (!b)
    return a;

  /* Coerce RT_CHAR to single-char RT_STRING */
  if (a->type == RT_CHAR) {
    char buf[2] = {a->data.char_val, '\0'};
    a = rt_value_string(buf);
  }
  if (b->type == RT_CHAR) {
    char buf[2] = {b->data.char_val, '\0'};
    b = rt_value_string(buf);
  }

  /* String + String */
  if (a->type == RT_STRING && b->type == RT_STRING) {
    char *s = rt_string_concat(a->data.string_val, b->data.string_val);
    RuntimeValue *v = rt_value_string(s);
    free(s);
    return v;
  }

  /* Array context: if either side is an array, produce an array */
  if (a->type == RT_ARRAY || b->type == RT_ARRAY) {
    /* Coerce non-array side to single-element array */
    RuntimeValue *av = a, *bv = b;
    if (a->type != RT_ARRAY) {
      av = rt_value_array(1);
      av->data.array_val.elements[0] = a;
    }
    if (b->type != RT_ARRAY) {
      bv = rt_value_array(1);
      bv->data.array_val.elements[0] = b;
    }
    size_t la = av->data.array_val.length;
    size_t lb = bv->data.array_val.length;
    RuntimeValue *v = rt_value_array(la + lb);
    for (size_t i = 0; i < la; i++)
      v->data.array_val.elements[i] = av->data.array_val.elements[i];
    for (size_t i = 0; i < lb; i++)
      v->data.array_val.elements[la + i] = bv->data.array_val.elements[i];
    return v;
  }

  /* List fallback: coerce scalars to single-element lists.
   * BUT: if the right side is an Array or String, preserve that type
   * so prepending a single element doesn't silently downcast to List. */

  /* Scalar ++ Array → Array */
  if (b->type == RT_ARRAY) {
    size_t lb = b->data.array_val.length;
    RuntimeValue *v = rt_value_array(1 + lb);
    v->data.array_val.elements[0] = a;
    for (size_t i = 0; i < lb; i++)
      v->data.array_val.elements[1 + i] = b->data.array_val.elements[i];
    return v;
  }

  /* Scalar ++ String → String: a must be RT_CHAR */
  if (b->type == RT_STRING) {
    char prefix[2] = {
        (a->type == RT_CHAR) ? a->data.char_val : (char)rt_unbox_int(a), '\0'};
    char *s = rt_string_concat(prefix, b->data.string_val);
    RuntimeValue *v = rt_value_string(s);
    free(s);
    return v;
  }

  /* Scalar ++ List → lazy cons */
  if (a->type != RT_LIST && b->type == RT_LIST)
    return rt_value_list(rt_list_cons(a, b->data.list_val));

  /* List ++ List → lazy append */
  if (a->type == RT_LIST && b->type == RT_LIST)
    return rt_value_list(
        _rt_list_append_lists_raw(a->data.list_val, b->data.list_val));

  /* List fallback: coerce scalars to single-element lists */
  RuntimeList *la_list, *lb_list;

  if (a->type == RT_LIST) {
    la_list = a->data.list_val;
  } else {
    la_list = heap_list_wrapper();
    la_list->cell = NULL;
    rt_list_append(la_list, a);
  }

  if (b->type == RT_LIST) {
    lb_list = b->data.list_val;
  } else {
    lb_list = heap_list_wrapper();
    lb_list->cell = NULL;
    rt_list_append(lb_list, b);
  }

  return rt_value_list(_rt_list_append_lists_raw(la_list, lb_list));
}

RuntimeValue *rt_coll_prepend(RuntimeValue *item, RuntimeValue *coll) {
  if (!coll)
    return rt_value_list(rt_list_cons(item, rt_list_empty()));

  if (coll->type == RT_LIST)
    return rt_value_list(rt_list_cons(item, coll->data.list_val));

  if (coll->type == RT_ARRAY) {
    size_t length = coll->data.array_val.length;
    RuntimeValue *result = rt_value_array(length + 1);
    rt_array_set(result, 0, item);
    for (size_t i = 0; i < length; i++)
      rt_array_set(result, i + 1, coll->data.array_val.elements[i]);
    return result;
  }

  if (coll->type == RT_STRING && item && item->type == RT_CHAR)
    return rt_coll_concat(item, coll);

  return rt_coll_concat(item, coll);
}

RuntimeValue *rt_coll_drop(RuntimeValue *coll, int64_t n) {
  if (!coll)
    return rt_value_list(rt_list_empty());
  if (n < 0)
    n = 0;
  if ((uintptr_t)coll >= 0x10000) {
    int _tag = (int)coll->type;
    if (_tag < 0 || _tag >= RT_VALUE_TYPE_COUNT)
      return rt_value_list(rt_list_drop((RuntimeList *)coll, n));
  }
  if (coll->type == RT_STRING) {
    int64_t len = strlen(coll->data.string_val);
    if (n >= len)
      return rt_value_string("");
    return rt_value_string(coll->data.string_val + n);
  }
  if (coll->type == RT_ARRAY) {
    int64_t len = coll->data.array_val.length;
    if (n >= len)
      return rt_value_array(0);
    size_t new_len = len - n;
    RuntimeValue *v = rt_value_array(new_len);
    for (size_t i = 0; i < new_len; i++)
      v->data.array_val.elements[i] = coll->data.array_val.elements[n + i];
    return v;
  }
  return rt_value_list(rt_list_drop(rt_unbox_list(coll), n));
}

int64_t rt_coll_count(RuntimeValue *coll) {
  if (!coll)
    return 0;
  if ((uintptr_t)coll >= 0x10000) {
    int tag = (int)coll->type;
    if (tag < 0 || tag >= RT_VALUE_TYPE_COUNT)
      return rt_list_length((RuntimeList *)coll);
  }
  if (coll->type == RT_STRING)
    return strlen(coll->data.string_val);
  if (coll->type == RT_ARRAY)
    return coll->data.array_val.length;
  if (coll->type == RT_MAP)
    return rt_map_count(coll->data.map_val);
  if (coll->type == RT_SET)
    return rt_set_count(coll->data.set_val);
  if (coll->type == RT_LIST)
    return rt_list_length(coll->data.list_val);
  return 0;
}

/* Sequence methods are compiled against the raw list representation, while
 * the collection primitives normally receive a boxed RuntimeValue.  Normalize
 * those raw pointers at the ABI boundary before inspecting their type tag. */
static RuntimeValue *rt_coll_box_raw_list(RuntimeValue *value,
                                          RuntimeValue *storage) {
  if (!value)
    return value;
  if ((uintptr_t)value >= 0x10000) {
    int tag = (int)value->type;
    /* An empty raw RuntimeList has a NULL first field, which reads as
     * RT_NIL.  Sequence's raw-list ABI still needs that pointer boxed. */
    /* Empty raw lists (and the empty C-string representation passed by
     * generic String collection methods) begin with a NULL word.  A NULL
     * first field is not a valid boxed RuntimeValue payload, so normalize
     * it before treating the pointer as a value. */
    if (*(void **)value == NULL || tag == RT_NIL || tag < 0 ||
        tag >= RT_VALUE_TYPE_COUNT) {
      storage->type = RT_LIST;
      storage->data.list_val = (RuntimeList *)value;
      return storage;
    }
  }
  return value;
}

/* Linkable form of Sequence's private cardinality primitive. Codegen may
 * specialize literal calls, while separately compiled core modules use this
 * stable representation-level ABI. */
int64_t __rt_count(RuntimeValue *coll) { return rt_coll_count(coll); }

bool __rt_set_singleton(RuntimeValue *set) {
  return set && set->type == RT_SET && rt_set_count(set->data.set_val) == 1;
}

int rt_coll_contains(RuntimeValue *coll, RuntimeValue *value) {
  RuntimeValue coll_storage;
  coll = rt_coll_box_raw_list(coll, &coll_storage);
  if (!coll)
    return 0;
  if (coll->type == RT_SET)
    return rt_set_contains(coll->data.set_val, value);
  if (coll->type == RT_MAP)
    return rt_map_contains(coll->data.map_val, value);
  if (coll->type == RT_ARRAY) {
    for (size_t i = 0; i < coll->data.array_val.length; i++)
      if (rt_equal_p(coll->data.array_val.elements[i], value))
        return 1;
    return 0;
  }
  if (coll->type == RT_LIST) {
    RuntimeList *xs = coll->data.list_val;
    RuntimeValue *first = rt_list_is_empty_list(xs) ? NULL : rt_list_car(xs);
    /* Erased strings can cross the collection ABI as character lists.
     * Keep substring semantics only for that representation; a list of
     * strings must compare each complete string as an element. An empty
     * erased string has no first-character tag, so an empty string needle
     * still identifies it through the substring identity law. */
    if (value && value->type == RT_STRING &&
        (!first || first->type == RT_CHAR)) {
      size_t needle_len = strlen(value->data.string_val);
      size_t hay_len = (size_t)rt_list_length(xs);
      if (needle_len == 0)
        return 1;
      if (needle_len > hay_len)
        return 0;
      for (size_t i = 0; i + needle_len <= hay_len; i++) {
        bool match = true;
        for (size_t j = 0; j < needle_len; j++) {
          RuntimeValue *item = rt_list_nth(xs, (int64_t)(i + j));
          if (!item || item->type != RT_CHAR ||
              item->data.char_val != value->data.string_val[j]) {
            match = false;
            break;
          }
        }
        if (match)
          return 1;
      }
      return 0;
    }
    while (!rt_list_is_empty_list(xs)) {
      if (rt_equal_p(rt_list_car(xs), value))
        return 1;
      xs = rt_list_cdr(xs);
    }
    return 0;
  }
  if (coll->type == RT_STRING && value && value->type == RT_STRING)
    return strstr(coll->data.string_val, value->data.string_val) != NULL;
  if (coll->type == RT_STRING && value && value->type == RT_CHAR)
    return strchr(coll->data.string_val, value->data.char_val) != NULL;
  return 0;
}

static RuntimeValue *rt_coll_nth_value(RuntimeValue *coll, size_t index) {
  if (!coll)
    return NULL;
  if (coll->type == RT_ARRAY)
    return index < coll->data.array_val.length
               ? coll->data.array_val.elements[index]
               : NULL;
  if (coll->type == RT_LIST)
    return rt_list_nth(coll->data.list_val, (int64_t)index);
  if (coll->type == RT_STRING) {
    size_t length = strlen(coll->data.string_val);
    return index < length ? rt_value_char(coll->data.string_val[index]) : NULL;
  }
  if (index == 0)
    return coll;
  return NULL;
}

static int rt_coll_affix(RuntimeValue *coll, RuntimeValue *affix, int at_end) {
  RuntimeValue coll_storage, affix_storage;
  coll = rt_coll_box_raw_list(coll, &coll_storage);
  affix = rt_coll_box_raw_list(affix, &affix_storage);
  int64_t coll_count = rt_coll_count(coll);
  int64_t affix_count = rt_coll_count(affix);
  if (affix && affix_count == 0 && affix->type != RT_LIST &&
      affix->type != RT_ARRAY && affix->type != RT_STRING)
    affix_count = 1;
  if (coll_count < affix_count)
    return 0;
  size_t offset = at_end ? (size_t)(coll_count - affix_count) : 0;
  for (size_t i = 0; i < (size_t)affix_count; i++) {
    RuntimeValue *left = rt_coll_nth_value(coll, offset + i);
    RuntimeValue *right = rt_coll_nth_value(affix, i);
    if (!left || !right || !rt_equal_p(left, right))
      return 0;
  }
  return 1;
}

int rt_coll_starts_with(RuntimeValue *coll, RuntimeValue *prefix) {
  return rt_coll_affix(coll, prefix, 0);
}

int rt_coll_ends_with(RuntimeValue *coll, RuntimeValue *suffix) {
  return rt_coll_affix(coll, suffix, 1);
}

RuntimeList *rt_list_drop(RuntimeList *list, int64_t n) {
  RuntimeList *cur = list;
  for (int64_t i = 0; i < n && !rt_list_is_empty_list(cur); i++)
    cur = rt_list_cdr(cur);
  return cur;
}

/// Map

#define MAP_INITIAL_CAP 8
#define MAP_LOAD_NUM 7
#define MAP_LOAD_DEN 10

static RuntimeMapEntry MAP_TOMBSTONE_ENTRY = {NULL, NULL};
#define MAP_TOMBSTONE (&MAP_TOMBSTONE_ENTRY)

static RuntimeMap *map_alloc(size_t cap) {
  RuntimeMap *m = malloc(sizeof(RuntimeMap));
  m->buckets = calloc(cap, sizeof(RuntimeMapEntry));
  m->capacity = cap;
  m->count = 0;
  m->tombstones = 0;
  return m;
}

static size_t map_probe(RuntimeMap *m, RuntimeValue *key) {
  uint64_t h = rt_hash_value(key);
  size_t mask = m->capacity - 1;
  return (size_t)(h & mask);
}

static void map_insert_noresize(RuntimeMap *m, RuntimeValue *key,
                                RuntimeValue *val) {
  size_t mask = m->capacity - 1;
  size_t idx = map_probe(m, key);
  size_t first_tomb = SIZE_MAX;

  for (size_t i = 0; i < m->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeMapEntry *e = &m->buckets[slot];

    if (!e->key) {
      size_t write = (first_tomb != SIZE_MAX) ? first_tomb : slot;
      m->buckets[write].key = key;
      m->buckets[write].val = val;
      m->count++;
      if (first_tomb != SIZE_MAX)
        m->tombstones--;
      return;
    }
    if (e == MAP_TOMBSTONE) {
      if (first_tomb == SIZE_MAX)
        first_tomb = slot;
      continue;
    }
    if (rt_equal_p(e->key, key)) {
      e->val = val; /* update existing */
      return;
    }
  }
  if (first_tomb != SIZE_MAX) {
    m->buckets[first_tomb].key = key;
    m->buckets[first_tomb].val = val;
    m->count++;
    m->tombstones--;
  }
}

static void map_resize(RuntimeMap *m) {
  size_t new_cap = m->capacity * 2;
  RuntimeMapEntry *old = m->buckets;
  size_t old_cap = m->capacity;

  m->buckets = calloc(new_cap, sizeof(RuntimeMapEntry));
  m->capacity = new_cap;
  m->count = 0;
  m->tombstones = 0;

  for (size_t i = 0; i < old_cap; i++) {
    RuntimeMapEntry *e = &old[i];
    if (e->key && e != MAP_TOMBSTONE)
      map_insert_noresize(m, e->key, e->val);
  }
  free(old);
}

static RuntimeMap *map_insert(RuntimeMap *m, RuntimeValue *key,
                              RuntimeValue *val) {
  if (!key || key->type == RT_NIL)
    return m;
  if ((m->count + m->tombstones + 1) * MAP_LOAD_DEN >=
      m->capacity * MAP_LOAD_NUM)
    map_resize(m);
  map_insert_noresize(m, key, val);
  return m;
}

static RuntimeMap *map_remove(RuntimeMap *m, RuntimeValue *key) {
  if (!m || !key)
    return m;
  size_t mask = m->capacity - 1;
  size_t idx = map_probe(m, key);

  for (size_t i = 0; i < m->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeMapEntry *e = &m->buckets[slot];
    if (!e->key)
      return m;
    if (e == MAP_TOMBSTONE)
      continue;
    if (rt_equal_p(e->key, key)) {
      e->key = MAP_TOMBSTONE->key;
      e->val = MAP_TOMBSTONE->val;
      m->buckets[slot] = *MAP_TOMBSTONE;
      m->count--;
      m->tombstones++;
      return m;
    }
  }
  return m;
}

static RuntimeMap *map_copy(RuntimeMap *m) {
  RuntimeMap *copy = map_alloc(m->capacity);
  for (size_t i = 0; i < m->capacity; i++) {
    RuntimeMapEntry *e = &m->buckets[i];
    if (e->key && e != MAP_TOMBSTONE)
      map_insert_noresize(copy, e->key, e->val);
  }
  return copy;
}

RuntimeMap *rt_map_new(void) { return map_alloc(MAP_INITIAL_CAP); }

RuntimeMap *rt_map_assoc(RuntimeMap *m, RuntimeValue *key, RuntimeValue *val) {
  RuntimeMap *copy = map_copy(m);
  return map_insert(copy, key, val);
}

RuntimeMap *rt_map_assoc_mut(RuntimeMap *m, RuntimeValue *key,
                             RuntimeValue *val) {
  return map_insert(m, key, val);
}

RuntimeMap *rt_map_dissoc(RuntimeMap *m, RuntimeValue *key) {
  if (!rt_map_contains(m, key))
    return m;
  return map_remove(map_copy(m), key);
}

RuntimeMap *rt_map_dissoc_mut(RuntimeMap *m, RuntimeValue *key) {
  return map_remove(m, key);
}

RuntimeValue *rt_map_get(RuntimeMap *m, RuntimeValue *key,
                         RuntimeValue *default_val) {
  if (!m || !key)
    return default_val ? default_val : rt_value_nil();
  size_t mask = m->capacity - 1;
  size_t idx = map_probe(m, key);

  for (size_t i = 0; i < m->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeMapEntry *e = &m->buckets[slot];
    if (!e->key)
      return default_val ? default_val : rt_value_nil();
    if (e == MAP_TOMBSTONE)
      continue;
    if (rt_equal_p(e->key, key))
      return e->val;
  }
  return default_val ? default_val : rt_value_nil();
}

int rt_map_contains(RuntimeMap *m, RuntimeValue *key) {
  if (!m || !key)
    return 0;
  size_t mask = m->capacity - 1;
  size_t idx = map_probe(m, key);

  for (size_t i = 0; i < m->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeMapEntry *e = &m->buckets[slot];
    if (!e->key)
      return 0;
    if (e == MAP_TOMBSTONE)
      continue;
    if (rt_equal_p(e->key, key))
      return 1;
  }
  return 0;
}

RuntimeValue *rt_map_find(RuntimeMap *m, RuntimeValue *key) {
  if (!m || !key)
    return rt_value_nil();
  size_t mask = m->capacity - 1;
  size_t idx = map_probe(m, key);
  for (size_t i = 0; i < m->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeMapEntry *e = &m->buckets[slot];
    if (!e->key)
      return rt_value_nil();
    if (e == MAP_TOMBSTONE)
      continue;
    if (rt_equal_p(e->key, key)) {
      RuntimeList *pair = heap_list_wrapper();
      pair->cell = NULL;
      rt_list_append(pair, e->key);
      rt_list_append(pair, e->val);
      RuntimeValue *v = malloc(sizeof(RuntimeValue));
      v->type = RT_LIST;
      v->data.list_val = pair;
      return v;
    }
  }
  return rt_value_nil();
}

int64_t rt_map_count(RuntimeMap *m) { return m ? (int64_t)m->count : 0; }

RuntimeList *rt_map_keys(RuntimeMap *m) {
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  if (!m)
    return out;
  for (size_t i = 0; i < m->capacity; i++) {
    RuntimeMapEntry *e = &m->buckets[i];
    if (e->key && e != MAP_TOMBSTONE)
      rt_list_append(out, e->key);
  }
  return out;
}

RuntimeList *rt_map_vals(RuntimeMap *m) {
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  if (!m)
    return out;
  for (size_t i = 0; i < m->capacity; i++) {
    RuntimeMapEntry *e = &m->buckets[i];
    if (e->key && e != MAP_TOMBSTONE)
      rt_list_append(out, e->val);
  }
  return out;
}

RuntimeMap *rt_map_merge(RuntimeMap *a, RuntimeMap *b) {
  RuntimeMap *out = map_copy(a);
  for (size_t i = 0; i < b->capacity; i++) {
    RuntimeMapEntry *e = &b->buckets[i];
    if (e->key && e != MAP_TOMBSTONE)
      map_insert(out, e->key, e->val);
  }
  return out;
}

RuntimeMap *rt_map_merge_with(RuntimeMap *a, RuntimeMap *b,
                              RuntimeValue *(*fn)(RuntimeValue *,
                                                  RuntimeValue *)) {
  RuntimeMap *out = map_copy(a);
  for (size_t i = 0; i < b->capacity; i++) {
    RuntimeMapEntry *e = &b->buckets[i];
    if (!e->key || e == MAP_TOMBSTONE)
      continue;
    RuntimeValue *existing = rt_map_get(out, e->key, NULL);
    if (existing && existing->type != RT_NIL)
      map_insert(out, e->key, fn(existing, e->val));
    else
      map_insert(out, e->key, e->val);
  }
  return out;
}

int rt_map_equal(RuntimeMap *a, RuntimeMap *b) {
  if (!a && !b)
    return 1;
  if (!a || !b)
    return 0;
  if (a->count != b->count)
    return 0;
  for (size_t i = 0; i < a->capacity; i++) {
    RuntimeMapEntry *e = &a->buckets[i];
    if (!e->key || e == MAP_TOMBSTONE)
      continue;
    RuntimeValue *bval = rt_map_get(b, e->key, NULL);
    if (!bval || bval->type == RT_NIL)
      return 0;
    if (!rt_equal_p(e->val, bval))
      return 0;
  }
  return 1;
}

void rt_map_free(RuntimeMap *m) {
  if (!m)
    return;
  free(m->buckets);
  free(m);
}

RuntimeValue *rt_value_map(RuntimeMap *m) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_MAP;
  v->data.map_val = m;
  return v;
}

RuntimeMap *rt_unbox_map(RuntimeValue *v) {
  if (!v || v->type != RT_MAP)
    return rt_map_new();
  return v->data.map_val;
}

/// Set — heap-allocated open-addressing hash set

// Sentinel: a static TOMBSTONE pointer marks deleted slots.
// Load factor threshold: 0.7 (count + tombstones).
// Capacity is always a power of two so slot = hash & (cap-1).

#define SET_INITIAL_CAP 8
#define SET_LOAD_NUM 7
#define SET_LOAD_DEN 10

static RuntimeValue _tombstone_val = {.type = RT_NIL};
static RuntimeValue *TOMBSTONE = &_tombstone_val;

static uint64_t fnv1a(const char *s) {
  uint64_t h = 14695981039346656037ULL;
  for (; *s; s++) {
    h ^= (uint8_t)*s;
    h *= 1099511628211ULL;
  }
  return h;
}

static uint64_t rt_hash_value(RuntimeValue *v) {
  if (!v || v->type == RT_NIL)
    return 0;

  switch (v->type) {

  case RT_INT:
  case RT_BOOL:
    return (uint64_t)v->data.int_val * 2654435761ULL;

  case RT_FLOAT: {
    uint64_t bits;
    memcpy(&bits, &v->data.float_val, sizeof(bits));
    return bits * 2654435761ULL;
  }

  case RT_CHAR:
    return (uint64_t)(unsigned char)v->data.char_val * 2654435761ULL;

  case RT_STRING:
    return fnv1a(v->data.string_val);

  case RT_SYMBOL:
    return fnv1a(v->data.symbol_val);

  case RT_KEYWORD:
    return fnv1a(v->data.keyword_val);

  case RT_BINDING:
    return fnv1a(v->data.binding.name) ^ (fnv1a(v->data.binding.type) * 31) ^
           rt_hash_value(v->data.binding.value);

  case RT_RATIO:
    return (uint64_t)v->data.ratio_val.numerator * 2654435761ULL ^
           (uint64_t)v->data.ratio_val.denominator * 40503ULL;

  case RT_LIST: {
    uint64_t h = 0;
    RuntimeList *cur = v->data.list_val;
    int limit = 8;
    while (!rt_list_is_empty_list(cur) && limit-- > 0) {
      h = h * 31 + rt_hash_value(rt_list_car(cur));
      cur = rt_list_cdr(cur);
    }
    return h;
  }

  case RT_SET: {
    uint64_t h = 0;
    RuntimeSet *s = v->data.set_val;
    if (!s)
      return 0;
    for (size_t i = 0; i < s->capacity; i++) {
      RuntimeValue *elem = s->buckets[i];
      if (elem && elem != TOMBSTONE)
        h ^= rt_hash_value(elem);
    }
    return h;
  }

  case RT_MAP: {
    uint64_t h = 0;
    RuntimeMap *m = v->data.map_val;
    if (!m)
      return 0;
    for (size_t i = 0; i < m->capacity; i++) {
      RuntimeMapEntry *e = &m->buckets[i];
      if (e->key && e != MAP_TOMBSTONE)
        h ^= rt_hash_value(e->key) * 31 + rt_hash_value(e->val);
    }
    return h;
  }

  default:
    return (uint64_t)(uintptr_t)v;
  }
}

static RuntimeSet *set_alloc(size_t cap) {
  RuntimeSet *s = malloc(sizeof(RuntimeSet));
  s->buckets = calloc(cap, sizeof(RuntimeValue *));
  s->capacity = cap;
  s->count = 0;
  s->tombstones = 0;
  s->is_integer_range = false;
  s->range_has_end = false;
  s->range_start = 0;
  s->range_step = 1;
  s->range_end = 0;
  s->membership_predicate = NULL;
  return s;
}

RuntimeSet *rt_set_range(int64_t start, int64_t step, int64_t end,
                         int has_end) {
  RuntimeSet *set = rt_set_new();
  set->is_integer_range = true;
  set->range_has_end = has_end != 0;
  set->range_start = start;
  set->range_step = step == 0 ? 1 : step;
  set->range_end = end;
  return set;
}

static void set_insert_noresize(RuntimeSet *s, RuntimeValue *val) {
  uint64_t h = rt_hash_value(val);
  size_t mask = s->capacity - 1;
  size_t idx = (size_t)(h & mask);
  size_t first_tomb = SIZE_MAX;

  for (size_t i = 0; i < s->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeValue *cur = s->buckets[slot];

    if (!cur) {
      /* empty slot */
      size_t write = (first_tomb != SIZE_MAX) ? first_tomb : slot;
      s->buckets[write] = val;
      s->count++;
      if (first_tomb != SIZE_MAX)
        s->tombstones--;
      return;
    }
    if (cur == TOMBSTONE) {
      if (first_tomb == SIZE_MAX)
        first_tomb = slot;
      continue;
    }
    int equal = rt_equal_p(cur, val);
    if (equal)
      return; /* already present */
  }
  /* table full (shouldn't happen if resize works) */
  if (first_tomb != SIZE_MAX) {
    s->buckets[first_tomb] = val;
    s->count++;
    s->tombstones--;
  }
}

static void set_resize(RuntimeSet *s) {
  size_t new_cap = s->capacity * 2;
  RuntimeValue **old = s->buckets;
  size_t old_cap = s->capacity;

  s->buckets = calloc(new_cap, sizeof(RuntimeValue *));
  s->capacity = new_cap;
  s->count = 0;
  s->tombstones = 0;

  for (size_t i = 0; i < old_cap; i++) {
    RuntimeValue *v = old[i];
    if (v && v != TOMBSTONE)
      set_insert_noresize(s, v);
  }
  free(old);
}

RuntimeSet *rt_set_new(void) { return set_alloc(SET_INITIAL_CAP); }

RuntimeSet *rt_set_from_predicate(RuntimeValue *predicate) {
  RuntimeSet *set = rt_set_new();
  if (predicate && predicate->type == RT_CLOSURE)
    set->membership_predicate = predicate;
  return set;
}

int rt_set_contains(RuntimeSet *s, RuntimeValue *val) {
  if (!s || !val)
    return 0;
  if (s->is_integer_range) {
    if (val->type != RT_INT)
      return 0;
    int64_t n = val->data.int_val;
    if ((s->range_step > 0 && n < s->range_start) ||
        (s->range_step < 0 && n > s->range_start))
      return 0;
    if (s->range_has_end && ((s->range_step > 0 && n > s->range_end) ||
                             (s->range_step < 0 && n < s->range_end)))
      return 0;
    return (n - s->range_start) % s->range_step == 0;
  }
  if (s->membership_predicate) {
    RuntimeValue *args[] = {val};
    RuntimeValue *result = rt_closure_calln(s->membership_predicate, 1, args);
    if (rt_unbox_int(result) != 0)
      return 1;
  }
  uint64_t h = rt_hash_value(val);
  size_t mask = s->capacity - 1;
  size_t idx = (size_t)(h & mask);

  for (size_t i = 0; i < s->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeValue *cur = s->buckets[slot];
    if (!cur)
      return 0;
    if (cur == TOMBSTONE)
      continue;
    if (rt_equal_p(cur, val))
      return 1;
  }
  return 0;
}

RuntimeValue *rt_set_get(RuntimeSet *s, RuntimeValue *key) {
  if (!s || !key)
    return rt_value_nil();
  uint64_t h = rt_hash_value(key);
  size_t mask = s->capacity - 1;
  size_t idx = (size_t)(h & mask);

  for (size_t i = 0; i < s->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeValue *cur = s->buckets[slot];
    if (!cur)
      return rt_value_nil();
    if (cur == TOMBSTONE)
      continue;
    if (rt_equal_p(cur, key))
      return cur;
  }
  return rt_value_nil();
}

/* Internal: insert val into s without copying. Resizes in place if needed.
 * Returns s. Caller owns s.                                               */
static RuntimeSet *set_insert(RuntimeSet *s, RuntimeValue *val) {
  if (!val || val->type == RT_NIL)
    return s;
  if ((s->count + s->tombstones + 1) * SET_LOAD_DEN >=
      s->capacity * SET_LOAD_NUM)
    set_resize(s);
  set_insert_noresize(s, val);
  return s;
}

/* Internal: remove val from s without copying.
 * Returns s. Caller owns s.                                               */
static RuntimeSet *set_remove(RuntimeSet *s, RuntimeValue *val) {
  if (!s || !val)
    return s;
  uint64_t h = rt_hash_value(val);
  size_t mask = s->capacity - 1;
  size_t idx = (size_t)(h & mask);
  for (size_t i = 0; i < s->capacity; i++) {
    size_t slot = (idx + i) & mask;
    RuntimeValue *cur = s->buckets[slot];
    if (!cur)
      return s;
    if (cur == TOMBSTONE)
      continue;
    if (rt_equal_p(cur, val)) {
      s->buckets[slot] = TOMBSTONE;
      s->count--;
      s->tombstones++;
      return s;
    }
  }
  return s;
}

/* Internal: shallow copy of s into a new set of the same capacity. */
static RuntimeSet *set_copy(RuntimeSet *s) {
  RuntimeSet *copy = set_alloc(s->capacity);
  copy->membership_predicate = s->membership_predicate;
  copy->is_integer_range = s->is_integer_range;
  copy->range_has_end = s->range_has_end;
  copy->range_start = s->range_start;
  copy->range_step = s->range_step;
  copy->range_end = s->range_end;
  for (size_t i = 0; i < s->capacity; i++) {
    RuntimeValue *v = s->buckets[i];
    if (v && v != TOMBSTONE)
      set_insert_noresize(copy, v);
  }
  return copy;
}

/* Immutable — return a new set */
RuntimeSet *rt_set_conj(RuntimeSet *s, RuntimeValue *val) {
  return set_insert(set_copy(s), val);
}

RuntimeSet *rt_set_disj(RuntimeSet *s, RuntimeValue *val) {
  if (!rt_set_contains(s, val))
    return s;
  return set_remove(set_copy(s), val);
}

/* Mutable — modify in place, return s */
RuntimeSet *rt_set_conj_mut(RuntimeSet *s, RuntimeValue *val) {
  return set_insert(s, val);
}

RuntimeSet *rt_set_disj_mut(RuntimeSet *s, RuntimeValue *val) {
  return set_remove(s, val);
}

int64_t rt_set_count(RuntimeSet *s) {
  if (!s)
    return 0;
  if (s->is_integer_range) {
    if (!s->range_has_end)
      return -1;
    if ((s->range_step > 0 && s->range_start > s->range_end) ||
        (s->range_step < 0 && s->range_start < s->range_end))
      return 0;
    return (s->range_end - s->range_start) / s->range_step + 1;
  }
  if (s->membership_predicate)
    return -1;
  return (int64_t)s->count;
}

RuntimeList *rt_set_seq(RuntimeSet *s) {
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  if (!s)
    return out;
  if (s->is_integer_range) {
    if (!s->range_has_end)
      return s->range_step == 1
                 ? rt_list_from(s->range_start)
                 : rt_list_from_step(s->range_start, s->range_step);
    RuntimeList *range =
        s->range_step == 1
            ? rt_list_range(s->range_start, s->range_end)
            : rt_list_take(rt_list_from_step(s->range_start, s->range_step),
                           rt_set_count(s));
    return range;
  }
  for (size_t i = 0; i < s->capacity; i++) {
    RuntimeValue *v = s->buckets[i];
    if (v && v != TOMBSTONE) {
      rt_list_append(out, v);
    }
  }
  return out;
}

RuntimeValue *__rt_set_intersection(RuntimeValue *left, RuntimeValue *right) {
  if (!left || !right || left->type != RT_SET || right->type != RT_SET)
    return rt_value_set(rt_set_new());

  RuntimeSet *result = rt_set_new();
  RuntimeSet *source = left->data.set_val;
  RuntimeSet *membership = right->data.set_val;
  if (!source || !membership)
    return rt_value_set(result);

  for (size_t i = 0; i < source->capacity; i++) {
    RuntimeValue *value = source->buckets[i];
    if (value && value != TOMBSTONE && rt_set_contains(membership, value))
      rt_set_conj_mut(result, value);
  }
  return rt_value_set(result);
}

int rt_set_equal(RuntimeSet *a, RuntimeSet *b) {
  if (!a && !b)
    return 1;
  if (!a || !b)
    return 0;
  if (a->membership_predicate || b->membership_predicate)
    return a == b;
  if (a->count != b->count)
    return 0;
  for (size_t i = 0; i < a->capacity; i++) {
    RuntimeValue *v = a->buckets[i];
    if (v && v != TOMBSTONE)
      if (!rt_set_contains(b, v))
        return 0;
  }
  return 1;
}

RuntimeSet *rt_set_of(RuntimeValue **vals, size_t n) {
  RuntimeSet *s = rt_set_new();
  for (size_t i = 0; i < n; i++)
    rt_set_conj(s, vals[i]);
  return s;
}

RuntimeSet *rt_set_from_list(RuntimeList *list) {
  RuntimeSet *s = rt_set_new();
  RuntimeList *cur = list;
  while (!rt_list_is_empty_list(cur)) {
    RuntimeValue *value = rt_list_car(cur);
    set_insert(s, value);
    cur = rt_list_cdr(cur);
  }
  return s;
}

RuntimeSet *rt_set_from_array(RuntimeValue *array_rv) {
  RuntimeSet *s = rt_set_new();
  if (!array_rv || array_rv->type != RT_ARRAY)
    return s;
  for (size_t i = 0; i < array_rv->data.array_val.length; i++) {
    RuntimeValue *v = array_rv->data.array_val.elements[i];
    if (v)
      set_insert(s, v);
  }
  return s;
}

/// Set — higher-order operations

RuntimeValue *rt_set_foldl(RuntimeSet *s, RuntimeValue *init, void *env,
                           RT_BinaryFn fn) {
  RuntimeValue *acc = init;
  if (!s)
    return acc;
  for (size_t i = 0; i < s->capacity; i++) {
    RuntimeValue *v = s->buckets[i];
    if (v && v != TOMBSTONE) {
      RuntimeValue *_a[] = {acc, v};
      acc = fn(env, 2, _a);
    }
  }
  return acc;
}

RuntimeList *rt_set_map(RuntimeSet *s, void *env, RT_UnaryFn fn) {
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  if (!s)
    return out;
  for (size_t i = 0; i < s->capacity; i++) {
    RuntimeValue *v = s->buckets[i];
    if (v && v != TOMBSTONE) {
      RuntimeValue *_a[] = {v};
      rt_list_append(out, fn(env, 1, _a));
    }
  }
  return out;
}

RuntimeSet *rt_set_filter(RuntimeSet *s, void *env, RT_UnaryFn pred) {
  RuntimeSet *out = rt_set_new();
  if (!s)
    return out;
  for (size_t i = 0; i < s->capacity; i++) {
    RuntimeValue *v = s->buckets[i];
    if (v && v != TOMBSTONE) {
      RuntimeValue *_pa[] = {v};
      RuntimeValue *result = pred(env, 1, _pa);
      if (rt_unbox_int(result) != 0)
        set_insert(out, v);
    }
  }
  return out;
}

void rt_set_free(RuntimeSet *s) {
  if (!s)
    return;
  free(s->buckets);
  free(s);
}

RuntimeValue *rt_value_set(RuntimeSet *s) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_SET;
  v->data.set_val = s;
  return v;
}

RuntimeSet *rt_unbox_set(RuntimeValue *v) {
  if (!v || v->type != RT_SET)
    return rt_set_new();
  return v->data.set_val;
}

///  Equality

int rt_equal_p(RuntimeValue *a, RuntimeValue *b) {
  if (!a && !b)
    return 1;
  if (!a || !b)
    return 0;
  // Normalize: if a pointer has an out-of-range type tag, treat as raw
  // RuntimeList*
  {
    int ta = (int)a->type;
    if (ta < 0 || ta >= RT_VALUE_TYPE_COUNT) {
      RuntimeValue tmp_a = {.type = RT_LIST,
                            .data = {.list_val = (RuntimeList *)a}};
      return rt_equal_p(&tmp_a, b);
    }
    int tb = (int)b->type;
    if (tb < 0 || tb >= RT_VALUE_TYPE_COUNT) {
      RuntimeValue tmp_b = {.type = RT_LIST,
                            .data = {.list_val = (RuntimeList *)b}};
      return rt_equal_p(a, &tmp_b);
    }
  }
  if (a->type == RT_THUNK)
    a = rt_force(a->data.thunk_val);
  if (b->type == RT_THUNK)
    b = rt_force(b->data.thunk_val);
  if (a->type == RT_NIL && b->type == RT_NIL)
    return 1;
  if (a->type == RT_ARRAY && b->type == RT_LIST) {
    RuntimeList *lb = b->data.list_val;
    for (size_t i = 0; i < a->data.array_val.length; i++) {
      if (rt_list_is_empty_list(lb))
        return 0;
      if (!rt_equal_p(a->data.array_val.elements[i], rt_list_car(lb)))
        return 0;
      lb = rt_list_cdr(lb);
    }
    return rt_list_is_empty_list(lb);
  }
  if (a->type == RT_LIST && b->type == RT_ARRAY) {
    return rt_equal_p(b, a);
  }
  if (a->type != b->type)
    return 0;
  switch (a->type) {
  case RT_INT:
    return a->data.int_val == b->data.int_val;
  case RT_BOOL:
    return a->data.int_val == b->data.int_val;
  case RT_FLOAT:
    return a->data.float_val == b->data.float_val;
  case RT_CHAR:
    return a->data.char_val == b->data.char_val;
  case RT_STRING:
    return strcmp(a->data.string_val, b->data.string_val) == 0;
  case RT_SYMBOL:
    return strcmp(a->data.symbol_val, b->data.symbol_val) == 0;
  case RT_KEYWORD:
    return strcmp(a->data.keyword_val, b->data.keyword_val) == 0;
  case RT_NIL:
    return 1;
  case RT_SET:
    return rt_set_equal(a->data.set_val, b->data.set_val);
  case RT_MAP:
    if (b->type != RT_MAP)
      return 0;
    return rt_map_equal(a->data.map_val, b->data.map_val);
  case RT_OPAQUE:
    return a->data.opaque_val == b->data.opaque_val;
  case RT_PROOF:
    return a->data.proof_val && b->data.proof_val &&
           strcmp(a->data.proof_val->conclusion,
                  b->data.proof_val->conclusion) == 0;
  case RT_BINDING:
    return strcmp(a->data.binding.name, b->data.binding.name) == 0 &&
           strcmp(a->data.binding.type, b->data.binding.type) == 0 &&
           rt_equal_p(a->data.binding.value, b->data.binding.value);
  case RT_ARRAY: {
    if (b->type != RT_ARRAY)
      return 0;
    if (a->data.array_val.length != b->data.array_val.length)
      return 0;
    for (size_t i = 0; i < a->data.array_val.length; i++) {
      if (!rt_equal_p(a->data.array_val.elements[i],
                      b->data.array_val.elements[i]))
        return 0;
    }
    return 1;
  }
  case RT_LIST: {
    RuntimeList *la = a->data.list_val;
    RuntimeList *lb = b->data.list_val;
    while (!rt_list_is_empty_list(la) && !rt_list_is_empty_list(lb)) {
      if (!rt_equal_p(rt_list_car(la), rt_list_car(lb)))
        return 0;
      la = rt_list_cdr(la);
      lb = rt_list_cdr(lb);
    }
    return rt_list_is_empty_list(la) && rt_list_is_empty_list(lb);
  }
  default:
    return 0;
  }
}

///  Unboxing

// TODO UNBOX BIGNUM
int64_t rt_unbox_int(RuntimeValue *v) {
  /* Raw integer values (e.g. I4, U15) are passed directly as iN —
   * any pointer below the minimum heap address is the value itself. */
  if ((uintptr_t)v < 0x10000)
    return (int64_t)(uintptr_t)v;
  if (!v || v->type == RT_NIL)
    return 0;
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  if (v->type == RT_INT || v->type == RT_BOOL)
    return v->data.int_val;
  if (v->type == RT_FLOAT)
    return (int64_t)v->data.float_val;
  if (v->type == RT_CHAR)
    return (int64_t)v->data.char_val;
  return 0;
}

double rt_unbox_float(RuntimeValue *v) {
  if (!v || v->type == RT_NIL)
    return 0.0;
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  if (v->type == RT_FLOAT)
    return v->data.float_val;
  if (v->type == RT_INT || v->type == RT_BOOL)
    return (double)v->data.int_val;
  if (v->type == RT_CHAR)
    return (double)v->data.char_val;
  return 0.0;
}

char rt_unbox_char(RuntimeValue *v) {
  if (!v || v->type == RT_NIL)
    return 0;
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  if (v->type == RT_CHAR)
    return v->data.char_val;
  if (v->type == RT_OPAQUE) {
    CorePrimitiveAdt *character = v->data.opaque_val;
    if (character && character->tag == 0 && character->fields[0] <= UINT8_MAX)
      return (char)character->fields[0];
    return 0;
  }
  if (v->type == RT_INT || v->type == RT_BOOL)
    return (char)v->data.int_val;
  return 0;
}

char *rt_unbox_string(RuntimeValue *v) {
  if (!v || (uintptr_t)v < 0x10000)
    return "";
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  if (v->type == RT_STRING)
    return v->data.string_val;
  /* Dynamic Lisp casts may carry a scalar through the RuntimeValue lane.
   * Return a thread-local rendering for those values rather than treating
   * the value object's address as a C string.  Native String values still
   * take the zero-copy branch above. */
  static _Thread_local char scalar_text[128];
  switch (v->type) {
  case RT_CHAR:
    scalar_text[0] = v->data.char_val;
    scalar_text[1] = '\0';
    return scalar_text;
  case RT_INT:
    snprintf(scalar_text, sizeof(scalar_text), "%lld",
             (long long)v->data.int_val);
    return scalar_text;
  case RT_BOOL:
    return v->data.int_val ? "true" : "false";
  case RT_FLOAT:
    snprintf(scalar_text, sizeof(scalar_text), "%g", v->data.float_val);
    return scalar_text;
  case RT_NIL:
    scalar_text[0] = '\0';
    return scalar_text;
  default:
    break;
  }
  /* Concrete String functions use a native byte pointer, while erased
   * generic paths use RT_STRING.  At a declared String boundary accept the
   * already-native representation instead of silently replacing it with
   * empty text. */
  return (char *)v;
}

RuntimeList *rt_unbox_list(RuntimeValue *v) {
  if (!v)
    return rt_list_empty();
  if ((uintptr_t)v < 0x10000)
    return rt_list_empty(); /* Protect against unboxed integers */
  int tag = (int)v->type;
  if (tag < 0 || tag > RT_CLOSURE) {
    /* Treat as raw RuntimeList* */
    return (RuntimeList *)v;
  }
  if (v->type == RT_NIL)
    return rt_list_empty();
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  if (v->type == RT_LIST)
    return v->data.list_val;

  if (v->type == RT_SET)
    return rt_set_seq(v->data.set_val);
  if (v->type == RT_ARRAY) {
    /* Array slots can contain native layout pointers as well as tagged
     * RuntimeValues. rt_list_append copies by inspecting the first word as a
     * RuntimeValue tag, which misreads an ADT constructor tag as RT_LIST.
     * Preserve each slot pointer while adapting the collection shape. */
    RuntimeList *lst = rt_list_empty();
    for (size_t i = v->data.array_val.length; i > 0; i--) {
      RuntimeValue *element = v->data.array_val.elements[i - 1];
      lst = rt_list_cons(element ? element : rt_value_nil(), lst);
    }
    return lst;
  }
  return rt_list_empty();
}

int rt_value_is_nil(RuntimeValue *v) {
  return (!v || v->type == RT_NIL) ? 1 : 0;
}

int rt_value_is_nil_or_empty_list(RuntimeValue *v) {
  if (!v)
    return 1;
  if ((uintptr_t)v < 0x10000)
    return 0;

  int tag = (int)v->type;
  if (tag == RT_NIL)
    return 1;
  if (tag == RT_LIST)
    return rt_list_is_empty_list(v->data.list_val);

  /* This entry point accepts tagged values only. Native RuntimeList*
   * calls use rt_list_is_empty_list after compiler-selected normalization. */
  return 0;
}

int rt_value_truthy(RuntimeValue *v) {
  /* Monad's boxed values cross the live embedding boundary as pointers, but
   * Scheme truth is about the value, not the address.  In particular, a
   * non-empty list/symbol/string is true even though rt_unbox_int would
   * return zero for it. */
  if ((uintptr_t)v < 0x10000)
    return (uintptr_t)v != 0;
  if (!v || v->type == RT_NIL)
    return 0;
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  switch (v->type) {
  case RT_INT:
    return v->data.int_val != 0;
  case RT_BOOL:
    return v->data.int_val != 0;
  case RT_FLOAT:
    return v->data.float_val != 0.0;
  case RT_CHAR:
    return v->data.char_val != 0;
  default:
    return 1;
  }
}

void rt_print_value_newline(RuntimeValue *v) {
  rt_print_value(v);
  printf("\n");
}

///  Value construction
//
//  HOT PATH (arena):  int, float, char, list, nil, thunk
//  LONG-LIVED (heap): string, symbol, keyword, ratio, array
//
RuntimeValue *rt_value_int(int64_t val) {
  // Step 2: integer interning — zero allocations for 0..65536
  int_cache_init();
  if (val >= INT_CACHE_MIN && val <= INT_CACHE_MAX)
    return &g_int_cache_storage[val - INT_CACHE_MIN];
  RuntimeValue *v = alloc_value();
  v->type = RT_INT;
  v->data.int_val = val;
  return v;
}

RuntimeValue *rt_value_bool(int val) {
  RuntimeValue *v = alloc_value();
  v->type = RT_BOOL;
  v->data.int_val = val ? 1 : 0;
  return v;
}

RuntimeValue *rt_value_float(double val) {
  RuntimeValue *v = alloc_value();
  v->type = RT_FLOAT;
  v->data.float_val = val;
  return v;
}

RuntimeValue *rt_value_char(char val) {
  RuntimeValue *v = alloc_value();
  v->type = RT_CHAR;
  v->data.char_val = val;
  return v;
}

RuntimeValue *rt_value_opaque(void *p) {
  /* Opaque host handles are persisted in REPL globals and may outlive the
   * arena generation that produced the call result.  Keep the wrapper on
   * the heap instead of the transient value arena; the host owns the handle
   * payload and the wrapper is intentionally retained for the image life. */
  RuntimeValue *v = calloc(1, sizeof(*v));
  if (!v)
    return NULL;
  v->type = RT_OPAQUE;
  v->data.opaque_val = p;
  return v;
}

RuntimeValue *rt_value_proof(const char *conclusion) {
  RuntimeProof *proof = malloc(sizeof(*proof));
  proof->seal = UINT64_C(0x4d4f4e4144505246);
  proof->conclusion = strdup(conclusion ? conclusion : "?");
  RuntimeValue *value = alloc_value();
  value->type = RT_PROOF;
  value->data.proof_val = proof;
  return value;
}

RuntimeValue *rt_value_binding(const char *name, const char *type,
                               RuntimeValue *value) {
  RuntimeValue *binding = alloc_value();
  binding->type = RT_BINDING;
  binding->data.binding.name = strdup(name);
  binding->data.binding.type = strdup(type);
  binding->data.binding.value = value;
  if (!binding->data.binding.name || !binding->data.binding.type) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_COMPILER_OUT_OF_MEMORY, NULL, 0,
                        0, 0, 0, "out of memory creating runtime binding");
    exit(1);
  }
  return binding;
}

RuntimeValue *rt_binding_get(RuntimeValue *context, const char *name,
                             const char *type) {
  if (context && context->type == RT_SET && context->data.set_val) {
    RuntimeSet *set = context->data.set_val;
    for (size_t i = 0; i < set->capacity; i++) {
      RuntimeValue *entry = set->buckets[i];
      if (entry && entry != TOMBSTONE && entry->type == RT_BINDING &&
          strcmp(entry->data.binding.name, name) == 0 &&
          entry->data.binding.value) {
        bool same_type = strcmp(entry->data.binding.type, type) == 0;
        bool floating =
            (strcmp(type, "F32") == 0 || strcmp(type, "Float") == 0) &&
            (strcmp(entry->data.binding.type, "F32") == 0 ||
             strcmp(entry->data.binding.type, "Float") == 0);
        if (same_type || floating || strcmp(type, "?") == 0)
          return entry->data.binding.value;
        char message[256];
        snprintf(message, sizeof(message),
                 "binding '%s' has type %s, expected %s", name,
                 entry->data.binding.type, type);
        (void)mon_diag_emit(stderr, NULL,
                            MON_DIAG_RUNTIME_BINDING_TYPE_MISMATCH, NULL, 0, 0,
                            0, 0, message);
        exit(1);
      }
    }
  }
  char message[192];
  snprintf(message, sizeof(message), "binding context has no value for '%s'",
           name);
  (void)mon_diag_emit(stderr, NULL, MON_DIAG_RUNTIME_BINDING_NOT_FOUND, NULL, 0,
                      0, 0, 0, message);
  exit(1);
}

/* Values produced by a JIT form normally live in g_eval_arena, which is
 * reset after each REPL submission.  Live-image globals need an explicit heap
 * snapshot instead.  This deliberately copies the data-bearing Lisp kinds
 * used by the editor (scalars, strings, symbols, and lists); closures and
 * opaque host handles already have process lifetime and can be shared. */
static RuntimeValue *persist_value_depth(RuntimeValue *value, unsigned depth);

static RuntimeList *persist_list_depth(RuntimeList *source, unsigned depth) {
  RuntimeList *copy = calloc(1, sizeof(*copy));
  if (!copy || !source || depth > 128)
    return copy;
  /* The empty-list singleton is represented by a wrapper whose cell is
   * NULL.  It is a valid list value and is the tail of every proper list;
   * there is no cons payload to copy in that case.  The old code
   * dereferenced `cell` unconditionally, so persisting a live-image list
   * such as a timer record walked into NULL and left the published value
   * malformed. */
  if (!source->cell)
    return copy;
  ConsCell *cell = source->cell;
  ConsCell *next = calloc(1, sizeof(*next));
  if (!next)
    return copy;
  next->head_fn = cell->head_fn;
  next->head_env = cell->head_env;
  next->head_forced = cell->head_forced;
  next->head_val =
      cell->head_forced ? persist_value_depth(cell->head_val, depth + 1) : NULL;
  next->tail_fn = cell->tail_fn;
  next->tail_env = cell->tail_env;
  next->tail_forced = cell->tail_forced;
  next->tail_val =
      cell->tail_forced ? persist_value_depth(cell->tail_val, depth + 1) : NULL;
  copy->cell = next;
  return copy;
}

static RuntimeValue *persist_value_depth(RuntimeValue *value, unsigned depth) {
  if (!value || depth > 128)
    return NULL;
  RuntimeValue *copy = calloc(1, sizeof(*copy));
  if (!copy)
    return NULL;
  copy->type = value->type;
  switch (value->type) {
  case RT_STRING:
    copy->data.string_val =
        strdup(value->data.string_val ? value->data.string_val : "");
    break;
  case RT_SYMBOL:
    copy->data.symbol_val =
        strdup(value->data.symbol_val ? value->data.symbol_val : "");
    break;
  case RT_KEYWORD:
    copy->data.keyword_val =
        strdup(value->data.keyword_val ? value->data.keyword_val : "");
    break;
  case RT_BINDING:
    copy->data.binding.name = strdup(value->data.binding.name);
    copy->data.binding.type = strdup(value->data.binding.type);
    copy->data.binding.value =
        persist_value_depth(value->data.binding.value, depth + 1);
    break;
  case RT_SET: {
    RuntimeSet *source = value->data.set_val;
    RuntimeSet *set = rt_set_new();
    if (source) {
      set->membership_predicate = source->membership_predicate;
      set->is_integer_range = source->is_integer_range;
      set->range_has_end = source->range_has_end;
      set->range_start = source->range_start;
      set->range_step = source->range_step;
      set->range_end = source->range_end;
      for (size_t i = 0; i < source->capacity; i++)
        if (source->buckets[i] && source->buckets[i] != TOMBSTONE)
          set = rt_set_conj_mut(
              set, persist_value_depth(source->buckets[i], depth + 1));
    }
    copy->data.set_val = set;
    break;
  }
  case RT_LIST:
    copy->data.list_val = persist_list_depth(value->data.list_val, depth + 1);
    break;
  case RT_ARRAY:
    copy->data.array_val.length = value->data.array_val.length;
    if (copy->data.array_val.length) {
      copy->data.array_val.elements = calloc(
          copy->data.array_val.length, sizeof(*copy->data.array_val.elements));
      if (!copy->data.array_val.elements) {
        free(copy);
        return NULL;
      }
      for (size_t i = 0; i < copy->data.array_val.length; ++i)
        copy->data.array_val.elements[i] =
            persist_value_depth(value->data.array_val.elements[i], depth + 1);
    }
    break;
  case RT_BIGNUM:
    mpz_init_set(copy->data.bignum_val, value->data.bignum_val);
    break;
  default:
    /* Integers, floats, chars, nil, opaque handles, and compiled
     * closures contain no arena-owned payload at this boundary. */
    copy->data = value->data;
    break;
  }
  return copy;
}

RuntimeValue *rt_value_persist(RuntimeValue *value) {
  return persist_value_depth(value, 0);
}

void *rt_unbox_opaque(RuntimeValue *v) {
  if (!v || (uintptr_t)v < 0x10000)
    return NULL;
  if (v->type == RT_THUNK)
    v = rt_force(v->data.thunk_val);
  return v && v->type == RT_OPAQUE ? v->data.opaque_val : (void *)v;
}

RuntimeValue *rt_value_list(RuntimeList *val) {
  RuntimeValue *v = alloc_value();
  v->type = RT_LIST;
  v->data.list_val = val;
  return v;
}

RuntimeValue *rt_value_nil(void) {
  RuntimeValue *v = alloc_value();
  v->type = RT_NIL;
  return v;
}

RuntimeValue *rt_value_thunk(RuntimeThunk *thunk) {
  RuntimeValue *v = alloc_value();
  v->type = RT_THUNK;
  v->data.thunk_val = thunk;
  return v;
}

// Heap-allocated (long-lived)
RuntimeValue *rt_value_string(const char *val) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_STRING;
  v->data.string_val = strdup(val);
  return v;
}
RuntimeValue *rt_value_string_take(char *val) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_STRING;
  v->data.string_val = val;
  return v;
}
RuntimeValue *rt_value_symbol(const char *val) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_SYMBOL;
  v->data.symbol_val = strdup(val);
  return v;
}
RuntimeValue *rt_value_keyword(const char *val) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_KEYWORD;
  v->data.keyword_val = strdup(val);
  return v;
}

///  Printing

// Forward declarations
static void rt_print_value_indent(RuntimeValue *val, int indent);
static void rt_print_list_indent(RuntimeList *list, int indent);

static void rt_print_i64_grouped(int64_t value) {
  char raw[64];
  snprintf(raw, sizeof(raw), "%" PRId64, value);
  const char *digits = raw;
  if (*digits == '-') {
    putchar('-');
    digits++;
  }
  size_t length = strlen(digits);
  if (length <= 7) {
    fputs(digits, stdout);
    return;
  }
  size_t first = length % 3;
  if (first == 0)
    first = 3;
  fwrite(digits, 1, first, stdout);
  for (size_t i = first; i < length; i += 3) {
    putchar('_');
    fwrite(digits + i, 1, 3, stdout);
  }
}

void rt_print_int_grouped(int64_t value, int newline) {
  rt_print_i64_grouped(value);
  if (newline)
    putchar('\n');
}

void rt_print_uint_grouped(uint64_t value, int newline) {
  char raw[64];
  snprintf(raw, sizeof(raw), "%" PRIu64, value);
  size_t length = strlen(raw);
  if (length <= 7)
    fputs(raw, stdout);
  else {
    size_t first = length % 3;
    if (first == 0)
      first = 3;
    fwrite(raw, 1, first, stdout);
    for (size_t i = first; i < length; i += 3) {
      putchar('_');
      fwrite(raw + i, 1, 3, stdout);
    }
  }
  if (newline)
    putchar('\n');
}

static void rt_print_list_indent(RuntimeList *list, int indent) {
  if (rt_list_is_empty_list(list)) {
    printf("()");
    return;
  }

  printf("(");
  RuntimeList *cur = list;
  int first = 1;
  int count = 0;

  while (cur && cur->cell) {
    if (rt_interrupted) {
      printf(" ...");
      break;
    }

    if (!first)
      printf(" ");
    first = 0;

    // Force and print the head
    RuntimeValue *h = _force_head(cur->cell);
    rt_print_value_indent(h, indent + 2);

    // Force and inspect the tail
    RuntimeValue *tail_v = _force_tail(cur->cell);

    if (!tail_v || tail_v->type == RT_NIL) {
      // Proper list end
      break;
    } else if (tail_v->type == RT_LIST) {
      // Continue traversal for proper lists
      cur = tail_v->data.list_val;
    } else {
      // Improper list (dotted pair) reached
      printf(" . ");
      rt_print_value_indent(tail_v, indent + 2);
      break;
    }

    count++;
    // Flush periodically so output appears while printing long lists
    if (count % 64 == 0)
      fflush(stdout);
  }

  printf(")");
}

static void rt_print_value_indent(RuntimeValue *val, int indent) {
  if (!val) {
    printf("nil");
    return;
  }
  if (val->type == RT_THUNK) {
    val = rt_force(val->data.thunk_val);
    if (!val) {
      printf("nil");
      return;
    }
  }
  switch (val->type) {
  case RT_INT:
    rt_print_i64_grouped(val->data.int_val);
    break;
  case RT_BOOL:
    printf(val->data.int_val ? "true" : "false");
    break;
  case RT_FLOAT:
    printf("%g", val->data.float_val);
    break;
  case RT_CHAR:
    printf("'%c'", val->data.char_val);
    break;
  case RT_STRING:
    printf("\"%s\"", val->data.string_val);
    break;
  case RT_SYMBOL:
    printf("%s", val->data.symbol_val);
    break;
  case RT_KEYWORD:
    printf(":%s", val->data.keyword_val);
    break;
  case RT_NIL:
    printf("nil");
    break;
  case RT_LIST:
    rt_print_list_indent(val->data.list_val, indent);
    break;
  case RT_CLOSURE:
    if (val->data.closure_val->name)
      printf("%s/%d", val->data.closure_val->name,
             val->data.closure_val->arity);
    else
      printf("#<function/%d>", val->data.closure_val->arity);
    break;
  case RT_OPAQUE:
    printf("#<opaque:%p>", val->data.opaque_val);
    break;
  case RT_PROOF:
    printf("proof : %s",
           val->data.proof_val ? val->data.proof_val->conclusion : "?");
    break;
  case RT_BINDING:
    printf("%s : %s", val->data.binding.name, val->data.binding.type);
    break;
  case RT_RATIO:
    if (val->data.ratio_val.denominator == 1)
      printf("%ld", val->data.ratio_val.numerator);
    else
      printf("%ld/%ld", val->data.ratio_val.numerator,
             val->data.ratio_val.denominator);
    break;
  case RT_ARRAY:
    printf("[");
    for (size_t i = 0; i < val->data.array_val.length; i++) {
      if (i > 0)
        printf(" ");
      rt_print_value_indent(val->data.array_val.elements[i]
                                ? val->data.array_val.elements[i]
                                : rt_value_nil(),
                            indent);
    }
    printf("]");
    break;
  case RT_SET: {
    RuntimeSet *s = val->data.set_val;
    printf("{");
    if (s && s->is_integer_range) {
      int64_t count = rt_set_count(s);
      if (s->range_has_end && count > 255) {
        rt_print_i64_grouped(s->range_start);
        if (s->range_step != 1) {
          putchar(',');
          rt_print_i64_grouped(s->range_start + s->range_step);
        }
        printf("..");
        rt_print_i64_grouped(s->range_end);
      } else {
        int first = 1;
        int64_t current = s->range_start;
        while (!rt_interrupted &&
               (!s->range_has_end ||
                (s->range_step > 0 ? current <= s->range_end
                                   : current >= s->range_end))) {
          if (!first)
            putchar(' ');
          rt_print_i64_grouped(current);
          first = 0;
          if ((current - s->range_start) % (s->range_step * 64) == 0)
            fflush(stdout);
          if ((s->range_step > 0 && current > INT64_MAX - s->range_step) ||
              (s->range_step < 0 && current < INT64_MIN - s->range_step))
            break;
          current += s->range_step;
        }
      }
      printf("}");
      break;
    }
    int first = 1;
    for (size_t i = 0; i < s->capacity; i++) {
      RuntimeValue *elem = s->buckets[i];
      if (elem && elem != TOMBSTONE) {
        if (!first)
          printf(" ");
        rt_print_value_indent(elem, indent);
        first = 0;
      }
    }
    printf("}");
    break;
  }
  case RT_MAP: {
    RuntimeMap *m = val->data.map_val;
    if (!m || m->count == 0) {
      printf("#{}");
      break;
    }

    /* Collect live entries */
    RuntimeMapEntry *entries[4096];
    int count = 0;
    for (size_t i = 0; i < m->capacity && count < 4095; i++) {
      RuntimeMapEntry *e = &m->buckets[i];
      if (e->key && e != MAP_TOMBSTONE)
        entries[count++] = e;
    }

    /* Measure max key width using snprintf into a scratch buffer */
    int max_key_w = 0;
    for (int i = 0; i < count; i++) {
      char buf[256];
      int w = 0;
      RuntimeValue *k = entries[i]->key;
      switch (k->type) {
      case RT_STRING:
        w = snprintf(buf, sizeof(buf), "\"%s\"", k->data.string_val);
        break;
      case RT_KEYWORD:
        w = snprintf(buf, sizeof(buf), "%s", k->data.keyword_val);
        break;
      case RT_SYMBOL:
        w = snprintf(buf, sizeof(buf), "%s", k->data.symbol_val);
        break;
      case RT_INT:
        w = snprintf(buf, sizeof(buf), "%ld", k->data.int_val);
        break;
      case RT_BOOL:
        w = snprintf(buf, sizeof(buf), "%s",
                     k->data.int_val ? "true" : "false");
        break;
      case RT_FLOAT:
        w = snprintf(buf, sizeof(buf), "%g", k->data.float_val);
        break;
      default:
        w = 4;
        break;
      }
      if (w > max_key_w)
        max_key_w = w;
    }

    /* Print: first entry on same line as #{, rest indented to align */
    printf("#{");
    for (int i = 0; i < count; i++) {
      if (i > 0) {
        printf("\n  ");
      }
      RuntimeValue *k = entries[i]->key;
      int w = 0;
      switch (k->type) {
      case RT_STRING:
        w = printf("\"%s\"", k->data.string_val);
        break;
      case RT_KEYWORD:
        w = printf("%s", k->data.keyword_val);
        break;
      case RT_SYMBOL:
        w = printf("%s", k->data.symbol_val);
        break;
      case RT_INT:
        w = printf("%ld", k->data.int_val);
        break;
      case RT_BOOL:
        w = printf("%s", k->data.int_val ? "true" : "false");
        break;
      case RT_FLOAT:
        w = printf("%g", k->data.float_val);
        break;
      default:
        rt_print_value_indent(k, indent);
        w = 4;
        break;
      }
      /* Pad key to max_key_w for value alignment */
      for (int s = w; s < max_key_w; s++)
        printf(" ");
      printf(" ");
      rt_print_value_indent(entries[i]->val, indent + max_key_w + 3);
    }
    printf("}");
    break;
  }

  case RT_BIGNUM: {
    char *s = mpz_get_str(NULL, 10, val->data.bignum_val);
    printf("%s", s);
    free(s);
    break;
  }
  case RT_THUNK:
    printf("<thunk>");
    break;
  case RT_VALUE_TYPE_COUNT:
    printf("#<invalid-runtime-value>");
    break;
  }
}

void rt_print_value(RuntimeValue *val) { rt_print_value_indent(val, 0); }

void rt_print_list_unbounded(RuntimeList *list) {
  rt_print_list_indent(rt_unbox_list((RuntimeValue *)list), 0);
  printf("\n");
}

void rt_print_list(RuntimeList *list) {
  rt_print_list_unbounded(rt_unbox_list((RuntimeValue *)list));
}

void rt_print_expanded(RuntimeValue *val) {
  rt_print_value_indent(val, 0);
  printf("\n");
}

///  Memory management
//
//  With the arena, hot-path objects are reclaimed wholesale on arena_reset().
//  The free() functions below only need to handle heap-allocated data that
//  lives OUTSIDE the arena (string contents, array element arrays, etc.).
//  They are kept for API compatibility but are mostly no-ops on the hot path.
//
void rt_thunk_free(RuntimeThunk *thunk) {
  // Arena-allocated — no-op. Kept for API compatibility.
  (void)thunk;
}

void rt_value_free(RuntimeValue *val) {
  if (!val)
    return;
  // Only free the heap-allocated payload inside the value.
  // The RuntimeValue struct itself is arena memory — do NOT free(val).
  switch (val->type) {
  case RT_STRING:
    free(val->data.string_val);
    break;
  case RT_SYMBOL:
    free(val->data.symbol_val);
    break;
  case RT_KEYWORD:
    free(val->data.keyword_val);
    break;
  case RT_ARRAY:
    if (val->data.array_val.elements) {
      for (size_t i = 0; i < val->data.array_val.length; i++)
        rt_value_free(val->data.array_val.elements[i]);
      free(val->data.array_val.elements);
    }
    break;
  case RT_MAP:
    rt_map_free(val->data.map_val);
    break;
  case RT_BIGNUM:
    mpz_clear(val->data.bignum_val);
    free(val); // bignum is always heap-allocated
    break;
  case RT_PROOF:
    if (val->data.proof_val) {
      free(val->data.proof_val->conclusion);
      free(val->data.proof_val);
      val->data.proof_val = NULL;
    }
    break;
  case RT_BINDING:
    free(val->data.binding.name);
    free(val->data.binding.type);
    break;
  default:
    break;
  }
  // Do NOT free(val) — arena owns the struct
}

void rt_list_free(RuntimeList *list) {
  // Arena-allocated — no-op. Kept for API compatibility.
  (void)list;
}

/// Bignum

RuntimeValue *rt_value_bignum_from_i64(int64_t n) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_BIGNUM;
  mpz_init_set_si(v->data.bignum_val, n);
  return v;
}

RuntimeValue *rt_value_bignum_from_str(const char *s) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_BIGNUM;
  mpz_init_set_str(v->data.bignum_val, s, 10);
  return v;
}

static inline RuntimeValue *rt_int_add_safe(RuntimeValue *a, RuntimeValue *b) {
  // both RT_INT: check overflow via __builtin_add_overflow
  int64_t result;
  if (!__builtin_add_overflow(a->data.int_val, b->data.int_val, &result))
    return rt_value_int(result);
  // overflow — promote both to bignum and add
  RuntimeValue *ba = rt_value_bignum_from_i64(a->data.int_val);
  RuntimeValue *bb = rt_value_bignum_from_i64(b->data.int_val);
  return rt_bignum_add(ba, bb);
}

RuntimeValue *rt_bignum_add(RuntimeValue *a, RuntimeValue *b) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_BIGNUM;
  mpz_init(v->data.bignum_val);
  mpz_add(v->data.bignum_val, a->data.bignum_val, b->data.bignum_val);
  return v;
}

/// Higher-order list operations

typedef struct {
  RuntimeList *rest;
  RT_UnaryFn fn;
  void *env;
} LazyMapEnv;
static RuntimeValue *_rt_lazy_map_tail_fn(void *e);

RuntimeList *rt_list_map(RuntimeList *list, void *env, RT_UnaryFn fn) {
  /* Accept RuntimeValue*(RT_LIST) or raw RuntimeList* */
  {
    int _tag = (int)((RuntimeValue *)list)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      list = ((RuntimeValue *)list)->data.list_val;
  }
  if (rt_list_is_empty_list(list))
    return rt_list_empty();

  ConsCell *c = heap_cons_cell();
  c->head_fn = NULL;
  c->head_env = NULL;
  {
    RuntimeValue *_a[] = {rt_list_car(list)};
    c->head_val = fn(env, 1, _a);
  }
  c->head_forced = 1;

  LazyMapEnv *lenv = malloc(sizeof(LazyMapEnv));
  lenv->rest = rt_list_cdr(list);
  lenv->fn = fn;
  lenv->env = env;
  c->tail_fn = _rt_lazy_map_tail_fn;
  c->tail_env = lenv;
  c->tail_val = NULL;
  c->tail_forced = 0;

  RuntimeList *lst = heap_list_wrapper();
  lst->cell = c;
  return lst;
}

static RuntimeValue *rt_apply_unary_closure(void *closure, int n,
                                            RuntimeValue **args) {
  return rt_closure_calln((RuntimeValue *)closure, n, args);
}

RuntimeValue *__rt_coll_map_closure(RuntimeValue *closure,
                                    RuntimeValue *collection) {
  if (!collection)
    return rt_value_nil();
  if (collection->type == RT_ARRAY) {
    RuntimeValue *out = rt_value_array(collection->data.array_val.length);
    for (size_t i = 0; i < collection->data.array_val.length; i++) {
      RuntimeValue *args[] = {collection->data.array_val.elements[i]};
      rt_array_set(out, i, rt_closure_calln(closure, 1, args));
    }
    return out;
  }
  if (collection->type == RT_LIST)
    return rt_value_list(rt_list_map(collection->data.list_val, closure,
                                     rt_apply_unary_closure));
  return rt_value_nil();
}

static RuntimeValue *_rt_lazy_map_tail_fn(void *e) {
  LazyMapEnv *env = (LazyMapEnv *)e;
  RuntimeValue *rv = malloc(sizeof(RuntimeValue));
  rv->type = RT_LIST;
  rv->data.list_val = rt_list_map(env->rest, env->env, env->fn);
  return rv;
}

RuntimeValue *rt_list_foldl(RuntimeList *list, RuntimeValue *init, void *env,
                            RT_BinaryFn fn) {
  {
    int _tag = (int)((RuntimeValue *)list)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      list = ((RuntimeValue *)list)->data.list_val;
  }
  RuntimeValue *acc = init;
  RuntimeList *cur = list;
  while (!rt_list_is_empty_list(cur)) {
    {
      RuntimeValue *_a[] = {acc, rt_list_car(cur)};
      acc = fn(env, 2, _a);
    }
    cur = rt_list_cdr(cur);
  }
  return acc;
}

RuntimeValue *rt_list_foldr(RuntimeList *list, RuntimeValue *init, void *env,
                            RT_BinaryFn fn) {
  RuntimeValue **stack = NULL;
  size_t count = 0, cap = 0;
  RuntimeList *cur = list;
  while (!rt_list_is_empty_list(cur)) {
    if (count >= cap) {
      cap = cap ? cap * 2 : 16;
      stack = realloc(stack, cap * sizeof(RuntimeValue *));
    }
    stack[count++] = rt_list_car(cur);
    cur = rt_list_cdr(cur);
  }
  RuntimeValue *acc = init;
  for (size_t i = count; i-- > 0;) {
    RuntimeValue *_a[] = {stack[i], acc};
    acc = fn(env, 2, _a);
  }
  free(stack);
  return acc;
}

typedef struct {
  RuntimeList *rest;
  RT_UnaryFn fn;
  void *env;
} LazyFilterEnv;
static RuntimeValue *_rt_lazy_filter_tail_fn(void *e);

RuntimeList *rt_list_filter(RuntimeList *list, void *env, RT_UnaryFn pred) {
  {
    int _tag = (int)((RuntimeValue *)list)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      list = ((RuntimeValue *)list)->data.list_val;
  }
  RuntimeList *cur = list;
  while (!rt_list_is_empty_list(cur)) {
    RuntimeValue *val = rt_list_car(cur);
    RuntimeValue *_pa[] = {val};
    RuntimeValue *result = pred(env, 1, _pa);
    if (rt_unbox_int(result) != 0) {
      ConsCell *c = heap_cons_cell();
      c->head_fn = NULL;
      c->head_env = NULL;
      c->head_val = val;
      c->head_forced = 1;

      LazyFilterEnv *fenv = malloc(sizeof(LazyFilterEnv));
      fenv->rest = rt_list_cdr(cur);
      fenv->fn = pred;
      fenv->env = env;
      c->tail_fn = _rt_lazy_filter_tail_fn;
      c->tail_env = fenv;
      c->tail_val = NULL;
      c->tail_forced = 0;

      RuntimeList *lst = heap_list_wrapper();
      lst->cell = c;
      return lst;
    }
    cur = rt_list_cdr(cur);
  }
  return rt_list_empty();
}

static RuntimeValue *_rt_lazy_filter_tail_fn(void *e) {
  LazyFilterEnv *fenv = (LazyFilterEnv *)e;
  RuntimeValue *rv = malloc(sizeof(RuntimeValue));
  rv->type = RT_LIST;
  rv->data.list_val = rt_list_filter(fenv->rest, fenv->env, fenv->fn);
  return rv;
}

RuntimeList *rt_list_zip(RuntimeList *a, RuntimeList *b) {
  {
    int _tag = (int)((RuntimeValue *)a)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      a = ((RuntimeValue *)a)->data.list_val;
  }
  {
    int _tag = (int)((RuntimeValue *)b)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      b = ((RuntimeValue *)b)->data.list_val;
  }
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  RuntimeList *ca = a, *cb = b;
  while (!rt_list_is_empty_list(ca) && !rt_list_is_empty_list(cb)) {
    // each element is a 2-element list: (a_i b_i)
    RuntimeList *pair = heap_list_wrapper();
    pair->cell = NULL;
    rt_list_append(pair, rt_list_car(ca));
    rt_list_append(pair, rt_list_car(cb));
    rt_list_append(out, rt_value_list(pair));
    ca = rt_list_cdr(ca);
    cb = rt_list_cdr(cb);
  }
  return out;
}

RuntimeList *rt_list_zipwith(RuntimeList *a, RuntimeList *b, void *env,
                             RT_BinaryFn fn) {
  {
    int _tag = (int)((RuntimeValue *)a)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      a = ((RuntimeValue *)a)->data.list_val;
  }
  {
    int _tag = (int)((RuntimeValue *)b)->type;
    if (_tag >= 0 && _tag <= RT_CLOSURE && _tag == RT_LIST)
      b = ((RuntimeValue *)b)->data.list_val;
  }
  RuntimeList *out = heap_list_wrapper();
  out->cell = NULL;
  RuntimeList *ca = a, *cb = b;
  while (!rt_list_is_empty_list(ca) && !rt_list_is_empty_list(cb)) {
    RuntimeValue *_a[] = {rt_list_car(ca), rt_list_car(cb)};
    RuntimeValue *val = fn(env, 2, _a);
    rt_list_append(out, val);
    ca = rt_list_cdr(ca);
    cb = rt_list_cdr(cb);
  }
  return out;
}

///  Ratio / Array
// (heap-allocated — long-lived, not on hot path)

static int64_t gcd(int64_t a, int64_t b) {
  if (a < 0)
    a = -a;
  if (b < 0)
    b = -b;
  while (b) {
    int64_t t = b;
    b = a % b;
    a = t;
  }
  return a;
}

RuntimeValue *rt_value_ratio(int64_t n, int64_t d) {
  if (d == 0) {
    (void)mon_diag_emit(stderr, NULL, MON_DIAG_RUNTIME_DIVISION_BY_ZERO, NULL,
                        0, 0, 0, 0, "division by zero");
    exit(1);
  }
  if (d < 0) {
    n = -n;
    d = -d;
  }
  int64_t g = gcd(n, d);
  if (g > 1) {
    n /= g;
    d /= g;
  }
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_RATIO;
  v->data.ratio_val.numerator = n;
  v->data.ratio_val.denominator = d;
  return v;
}

RuntimeValue *rt_value_array(size_t length) {
  RuntimeValue *v = malloc(sizeof(RuntimeValue));
  v->type = RT_ARRAY;
  v->data.array_val.length = length;
  v->data.array_val.elements = calloc(length, sizeof(RuntimeValue *));
  return v;
}

void rt_array_set(RuntimeValue *array, size_t index, RuntimeValue *value) {
  if (!array || array->type != RT_ARRAY)
    return;
  if (index >= array->data.array_val.length) {
    (void)mon_diag_emit(stderr, NULL,
                        MON_DIAG_RUNTIME_ARRAY_INDEX_OUT_OF_BOUNDS, NULL, 0, 0,
                        0, 0, "array index out of bounds");
    exit(1);
  }
  array->data.array_val.elements[index] = value;
}

RuntimeValue *rt_array_get(RuntimeValue *array, size_t index) {
  if (!array || array->type != RT_ARRAY)
    return rt_value_nil();
  if (index >= array->data.array_val.length)
    return rt_value_nil();
  RuntimeValue *v = array->data.array_val.elements[index];
  return v ? v : rt_value_nil();
}

int64_t rt_array_length(RuntimeValue *array) {
  if (!array || array->type != RT_ARRAY)
    return 0;
  return (int64_t)array->data.array_val.length;
}

static RuntimeValue *rt_matrix_generate_level(const int64_t *dimensions,
                                              size_t rank, size_t axis,
                                              RuntimeValue *callback,
                                              RuntimeValue **indices) {
  if (axis == rank)
    return rt_closure_calln(callback, (int)rank, indices);

  RuntimeList *items = rt_list_new();
  if (!items)
    return rt_value_nil();
  for (int64_t index = 0; index < dimensions[axis]; index++) {
    indices[axis] = rt_value_int(index);
    RuntimeValue *item =
        rt_matrix_generate_level(dimensions, rank, axis + 1, callback, indices);
    if (!item)
      return rt_value_nil();
    rt_list_append(items, item);
  }
  return rt_value_list(items);
}

RuntimeValue *rt_matrix_generate(RuntimeValue *dimensions,
                                 RuntimeValue *callback) {
  if (!dimensions || !callback || (callback->type != RT_CLOSURE) ||
      (dimensions->type != RT_ARRAY && dimensions->type != RT_LIST))
    return rt_value_nil();

  int64_t rank = dimensions->type == RT_ARRAY
                     ? rt_array_length(dimensions)
                     : rt_list_length(rt_unbox_list(dimensions));
  if (rank <= 0 || rank > 32)
    return rt_value_nil();

  int64_t *extents = malloc((size_t)rank * sizeof(*extents));
  RuntimeValue **indices = malloc((size_t)rank * sizeof(*indices));
  if (!extents || !indices) {
    free(extents);
    free(indices);
    return rt_value_nil();
  }
  RuntimeList *dimension_list =
      dimensions->type == RT_LIST ? rt_unbox_list(dimensions) : NULL;
  for (int64_t axis = 0; axis < rank; axis++) {
    RuntimeValue *extent = dimensions->type == RT_ARRAY
                               ? rt_array_get(dimensions, (size_t)axis)
                               : rt_list_nth(dimension_list, axis);
    if (!extent) {
      free(extents);
      free(indices);
      return rt_value_nil();
    }
    extents[axis] = rt_unbox_int(extent);
    if (extents[axis] < 0) {
      free(extents);
      free(indices);
      return rt_value_nil();
    }
  }

  RuntimeValue *result =
      rt_matrix_generate_level(extents, (size_t)rank, 0, callback, indices);
  free(extents);
  free(indices);
  return result;
}

RuntimeValue *rt_ratio_from_int(int64_t n) { return rt_value_ratio(n, 1); }

RuntimeValue *rt_ratio_add(RuntimeValue *a, RuntimeValue *b) {
  int64_t n = a->data.ratio_val.numerator * b->data.ratio_val.denominator +
              b->data.ratio_val.numerator * a->data.ratio_val.denominator;
  int64_t d = a->data.ratio_val.denominator * b->data.ratio_val.denominator;
  return rt_value_ratio(n, d);
}
RuntimeValue *rt_ratio_sub(RuntimeValue *a, RuntimeValue *b) {
  int64_t n = a->data.ratio_val.numerator * b->data.ratio_val.denominator -
              b->data.ratio_val.numerator * a->data.ratio_val.denominator;
  int64_t d = a->data.ratio_val.denominator * b->data.ratio_val.denominator;
  return rt_value_ratio(n, d);
}
RuntimeValue *rt_ratio_mul(RuntimeValue *a, RuntimeValue *b) {
  return rt_value_ratio(
      a->data.ratio_val.numerator * b->data.ratio_val.numerator,
      a->data.ratio_val.denominator * b->data.ratio_val.denominator);
}
RuntimeValue *rt_ratio_div(RuntimeValue *a, RuntimeValue *b) {
  return rt_value_ratio(
      a->data.ratio_val.numerator * b->data.ratio_val.denominator,
      a->data.ratio_val.denominator * b->data.ratio_val.numerator);
}
int64_t rt_ratio_to_int(RuntimeValue *r) {
  return r->data.ratio_val.numerator / r->data.ratio_val.denominator;
}
double rt_ratio_to_float(RuntimeValue *r) {
  return (double)r->data.ratio_val.numerator /
         (double)r->data.ratio_val.denominator;
}

static void _print_i128_digits(__int128 v) {
  if (v > 9)
    _print_i128_digits(v / 10);
  printf("%d", (int)(v % 10));
}

static void _print_u128_digits(unsigned __int128 v) {
  if (v > 9)
    _print_u128_digits(v / 10);
  printf("%d", (int)(v % 10));
}

void __print_i128(__int128 v) {
  if (v < 0) {
    printf("-");
    _print_i128_digits(-v);
  } else {
    _print_i128_digits(v);
  }
  printf("\n");
}

void __print_u128(unsigned __int128 v) {
  _print_u128_digits(v);
  printf("\n");
}

// Called directly from JIT code — builds a RuntimeValue* list from an AST*
// entirely in C so all allocations use heap (survive arena reset).

#define HEAP_VAL() ((RuntimeValue *)malloc(sizeof(RuntimeValue)))
#define HEAP_LIST()                                                            \
  ({                                                                           \
    RuntimeList *_l = malloc(sizeof(RuntimeList));                             \
    _l->cell = NULL;                                                           \
    _l;                                                                        \
  })
#define WRAP_LIST(lst)                                                         \
  ({                                                                           \
    RuntimeValue *_v = HEAP_VAL();                                             \
    _v->type = RT_LIST;                                                        \
    _v->data.list_val = (lst);                                                 \
    _v;                                                                        \
  })
#define HEAP_SYM(s)                                                            \
  ({                                                                           \
    RuntimeValue *_v = HEAP_VAL();                                             \
    _v->type = RT_SYMBOL;                                                      \
    _v->data.symbol_val = strdup(s);                                           \
    _v;                                                                        \
  })

static void heap_list_append(RuntimeList *list, RuntimeValue *value) {
  ConsCell *new_c = malloc(sizeof(ConsCell));
  new_c->head_fn = NULL;
  new_c->head_env = NULL;
  new_c->head_val = value;
  new_c->head_forced = 1;
  new_c->tail_fn = NULL;
  new_c->tail_env = NULL;
  new_c->tail_val = NULL;
  new_c->tail_forced = 1;

  if (list->cell == NULL) {
    list->cell = new_c;
    return;
  }

  RuntimeList *cur = list;
  while (1) {
    ConsCell *cc = cur->cell;
    if (!cc)
      break;
    RuntimeValue *tv = cc->tail_val;
    if (!tv || tv->type == RT_NIL ||
        (tv->type == RT_LIST && rt_list_is_empty_list(tv->data.list_val))) {
      RuntimeValue *link = malloc(sizeof(RuntimeValue));
      link->type = RT_LIST;
      link->data.list_val = malloc(sizeof(RuntimeList));
      link->data.list_val->cell = new_c;
      cc->tail_val = link;
      cc->tail_forced = 1;
      return;
    }
    if (tv->type == RT_LIST) {
      cur = tv->data.list_val;
      continue;
    }
    break;
  }
}

RuntimeValue *rt_ast_to_runtime_value(AST *ast) {
  if (!ast) {
    RuntimeValue *v = HEAP_VAL();
    v->type = RT_NIL;
    return v;
  }

  switch (ast->type) {
  case AST_NUMBER: {
    bool is_float = false;
    if (ast->literal_str) {
      const char *s = ast->literal_str;
      while (*s) {
        if (*s == '.' || *s == 'e' || *s == 'E') {
          is_float = true;
          break;
        }
        s++;
      }
    } else {
      is_float = (ast->number != (double)(int64_t)ast->number);
    }
    RuntimeValue *v = HEAP_VAL();
    if (is_float) {
      v->type = RT_FLOAT;
      v->data.float_val = ast->number;
    } else {
      v->type = RT_INT;
      v->data.int_val = (int64_t)ast->number;
    }
    return v;
  }
  case AST_SYMBOL:
    return HEAP_SYM(ast->symbol);
  case AST_STRING: {
    RuntimeValue *v = HEAP_VAL();
    v->type = RT_STRING;
    v->data.string_val = strdup(ast->string);
    return v;
  }
  case AST_CHAR: {
    RuntimeValue *v = HEAP_VAL();
    v->type = RT_CHAR;
    v->data.char_val = ast->character;
    return v;
  }
  case AST_KEYWORD: {
    RuntimeValue *v = HEAP_VAL();
    v->type = RT_KEYWORD;
    v->data.keyword_val = strdup(ast->keyword);
    return v;
  }
  case AST_RATIO: {
    RuntimeValue *v = HEAP_VAL();
    v->type = RT_RATIO;
    v->data.ratio_val.numerator = ast->ratio.numerator;
    v->data.ratio_val.denominator = ast->ratio.denominator;
    return v;
  }
  case AST_LIST: {
    RuntimeList *lst = HEAP_LIST();
    for (size_t i = 0; i < ast->list.count; i++)
      heap_list_append(lst, rt_ast_to_runtime_value(ast->list.items[i]));
    return WRAP_LIST(lst);
  }
  case AST_ARRAY: {
    RuntimeValue *v = rt_value_array(ast->array.element_count);
    for (size_t i = 0; i < ast->array.element_count; i++)
      rt_array_set(v, i, rt_ast_to_runtime_value(ast->array.elements[i]));
    return v;
  }
  case AST_LAMBDA: {
    RuntimeList *lst = HEAP_LIST();
    heap_list_append(lst, HEAP_SYM("lambda"));

    // params sublist
    RuntimeList *params = HEAP_LIST();
    for (int i = 0; i < ast->lambda.param_count; i++)
      heap_list_append(params, HEAP_SYM(ast->lambda.params[i].name));
    heap_list_append(lst, WRAP_LIST(params));

    // body exprs
    for (int i = 0; i < ast->lambda.body_count; i++)
      heap_list_append(lst, rt_ast_to_runtime_value(ast->lambda.body_exprs[i]));
    return WRAP_LIST(lst);
  }

  case AST_LAYOUT: {
    RuntimeList *lst = HEAP_LIST();
    heap_list_append(lst, HEAP_SYM("layout"));
    heap_list_append(lst, HEAP_SYM(ast->layout.name));
    for (int i = 0; i < ast->layout.field_count; i++) {
      ASTLayoutField *f = &ast->layout.fields[i];
      RuntimeList *field = HEAP_LIST();
      heap_list_append(field, HEAP_SYM(f->name));
      heap_list_append(field, HEAP_SYM("::"));
      if (f->is_array) {
        RuntimeList *arr = HEAP_LIST();
        heap_list_append(arr, HEAP_SYM(f->array_elem ? f->array_elem : "?"));
        char size_buf[32];
        snprintf(size_buf, sizeof(size_buf), "%d", f->array_size);
        heap_list_append(arr, HEAP_SYM(size_buf));
        heap_list_append(field, WRAP_LIST(arr));
      } else {
        heap_list_append(field, HEAP_SYM(f->type_name ? f->type_name : "?"));
      }
      heap_list_append(lst, WRAP_LIST(field));
    }
    if (ast->layout.packed) {
      heap_list_append(lst, HEAP_SYM(":packed"));
      heap_list_append(lst, HEAP_SYM("True"));
    }
    if (ast->layout.align) {
      char align_buf[32];
      snprintf(align_buf, sizeof(align_buf), "%d", ast->layout.align);
      heap_list_append(lst, HEAP_SYM(":align"));
      heap_list_append(lst, HEAP_SYM(align_buf));
    }
    return WRAP_LIST(lst);
  }

  case AST_PMATCH: {
    // Represent pmatch as a list of (pattern -> body) pairs
    RuntimeList *lst = HEAP_LIST();
    for (int i = 0; i < ast->pmatch.clause_count; i++) {
      ASTPMatchClause *cl = &ast->pmatch.clauses[i];
      RuntimeList *clause = HEAP_LIST();
      // patterns
      for (int j = 0; j < cl->pattern_count; j++) {
        ASTPattern *pat = &cl->patterns[j];
        if (pat->kind == PAT_VALUE_EXPR) {
          RuntimeList *value_pattern = HEAP_LIST();
          heap_list_append(value_pattern, HEAP_SYM("="));
          heap_list_append(value_pattern,
                           rt_ast_to_runtime_value(pat->value_expr));
          heap_list_append(clause, WRAP_LIST(value_pattern));
          continue;
        }
        RuntimeValue *pv = HEAP_VAL();
        pv->type = RT_SYMBOL;
        switch (pat->kind) {
        case PAT_WILDCARD:
          pv->data.symbol_val = strdup("_");
          break;
        case PAT_VAR:
          pv->data.symbol_val = strdup(pat->var_name);
          break;
        case PAT_LITERAL_INT: {
          char buf[32];
          snprintf(buf, sizeof(buf), "%lld", (long long)pat->lit_value);
          pv->data.symbol_val = strdup(buf);
          break;
        }
        case PAT_LITERAL_NIL:
          pv->data.symbol_val = strdup("nil");
          break;
        case PAT_LIST_EMPTY:
          pv->data.symbol_val = strdup("[]");
          break;
        default:
          pv->data.symbol_val = strdup("_");
          break;
        }
        heap_list_append(clause, pv);
      }
      heap_list_append(clause, HEAP_SYM("->"));
      heap_list_append(clause, rt_ast_to_runtime_value(cl->body));
      heap_list_append(lst, WRAP_LIST(clause));
    }
    return WRAP_LIST(lst);
  }

  default: {
    return HEAP_SYM("<unknown>");
  }
  }
}

#undef HEAP_VAL
#undef HEAP_LIST
#undef WRAP_LIST
#undef HEAP_SYM

///  LLVM Integration — declare_runtime_functions

void declare_runtime_functions(CodegenContext *ctx) {
  LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
  LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->context);
  LLVMTypeRef i32 = LLVMInt32TypeInContext(ctx->context);
  LLVMTypeRef i8 = LLVMInt8TypeInContext(ctx->context);
  LLVMTypeRef dbl = LLVMDoubleTypeInContext(ctx->context);
  LLVMTypeRef void_t = LLVMVoidTypeInContext(ctx->context);

#define DECL(name, ret, ...)                                                   \
  do {                                                                         \
    LLVMTypeRef _p[] = {__VA_ARGS__};                                          \
    int _n = sizeof(_p) / sizeof(_p[0]);                                       \
    LLVMAddFunction(ctx->module, name,                                         \
                    LLVMFunctionType(ret, _n ? _p : NULL, _n, 0));             \
  } while (0)
#define DECL0(name, ret)                                                       \
  LLVMAddFunction(ctx->module, name, LLVMFunctionType(ret, NULL, 0, 0))

  DECL("rt_ast_to_runtime_value", ptr, ptr);
  DECL("__rt_directory_names", ptr, ptr, ptr);
  DECL("__rt_join_path", ptr, ptr, ptr);

  // --- Closure ---
  DECL("rt_value_closure", ptr, ptr, ptr, i32,
       i32); // fn_ptr, env, env_size, arity
  DECL("rt_value_closure_named", ptr, ptr, ptr, i32, i32,
       ptr); // fn_ptr, env, env_size, arity, name
  DECL("rt_value_closure_with_context", ptr, ptr, ptr,
       i32); // fn_ptr, host context, arity
  DECL("rt_value_closure_with_context_named", ptr, ptr, ptr, i32, ptr);
  DECL("rt_closure_calln", ptr, ptr, i32, ptr); // closure, n, args_array
  DECL("rt_closure_destroy_unique", void_t, ptr, i64);
  DECL("rt_closure_get_env", ptr, ptr);    // closure -> env ptr
  DECL("rt_closure_get_fn_ptr", ptr, ptr); // closure -> function ptr

  // --- Thunks ---
  DECL("rt_thunk_of_value", ptr, ptr);
  DECL("rt_thunk_create", ptr, ptr, ptr);
  DECL("rt_force", ptr, ptr);

  // --- List constructors ---
  DECL0("rt_list_new", ptr);
  DECL0("rt_list_empty", ptr);
  DECL("rt_list_lazy_cons", ptr, ptr, ptr);
  DECL("rt_list_cons", ptr, ptr, ptr);
  DECL("rt_list_is_empty_list", i32, ptr);
  DECL("rt_is_pair", i32, ptr);

  // --- List accessors ---
  DECL("rt_list_car", ptr, ptr);
  DECL("rt_list_cdr", ptr, ptr);
  DECL("rt_list_cdr_value", ptr, ptr);
  DECL("rt_value_cons", ptr, ptr, ptr);
  DECL("rt_list_nth", ptr, ptr, i64);
  DECL("rt_list_length", i64, ptr);

  // --- List mutation/construction ---
  DECL("rt_list_append", void_t, ptr, ptr);
  DECL("rt_list_append_lists", ptr, ptr, ptr);
  DECL("rt_list_copy", ptr, ptr);
  DECL("rt_make_list", ptr, i64, ptr);

  // --- Range / infinite lists ---
  DECL("rt_list_range", ptr, i64, i64);
  DECL("rt_list_from", ptr, i64);
  DECL("rt_list_from_step", ptr, i64, i64);
  DECL("rt_list_take", ptr, ptr, i64);
  DECL("rt_list_drop", ptr, ptr, i64);

  // --- Higher-order list ops ---
  DECL("rt_list_map", ptr, ptr, ptr, ptr);          /* list, env, fn */
  DECL("__rt_coll_map_closure", ptr, ptr, ptr);     /* closure, collection */
  DECL("rt_list_foldl", ptr, ptr, ptr, ptr, ptr);   /* list, init, env, fn */
  DECL("rt_list_foldr", ptr, ptr, ptr, ptr, ptr);   /* list, init, env, fn */
  DECL("rt_list_filter", ptr, ptr, ptr, ptr);       /* list, env, pred */
  DECL("rt_list_zipwith", ptr, ptr, ptr, ptr, ptr); /* a, b, env, fn */
  DECL("rt_list_zip", ptr, ptr, ptr);               // (a, b) -> list

  // --- Equality ---
  DECL("rt_equal_p", i32, ptr, ptr);

  // --- Unboxing ---
  DECL("rt_unbox_int", i64, ptr);
  DECL("rt_unbox_float", dbl, ptr);
  DECL("rt_unbox_char", i8, ptr);
  DECL("rt_unbox_string", ptr, ptr);
  DECL("rt_unbox_list", ptr, ptr);
  DECL("rt_unbox_opaque", ptr, ptr);
  DECL("rt_value_is_nil", i32, ptr);
  DECL("rt_value_is_nil_or_empty_list", i32, ptr);
  DECL("rt_value_truthy", i32, ptr);
  DECL("rt_print_value_newline", void_t, ptr);

  // --- Value construction ---
  DECL("rt_value_int", ptr, i64);
  DECL("rt_value_bool", ptr, i32);
  DECL("rt_value_float", ptr, dbl);
  DECL("rt_value_char", ptr, i8);
  DECL("rt_value_string", ptr, ptr);
  DECL("rt_value_string_take", ptr, ptr);
  DECL("rt_value_symbol", ptr, ptr);
  DECL("rt_value_keyword", ptr, ptr);
  DECL("rt_value_list", ptr, ptr);
  DECL0("rt_value_nil", ptr);
  DECL("rt_value_thunk", ptr, ptr);
  DECL("rt_value_proof", ptr, ptr);
  DECL("rt_value_binding", ptr, ptr, ptr, ptr);
  DECL("rt_binding_get", ptr, ptr, ptr, ptr);

  // --- Ratio ---
  DECL("rt_value_ratio", ptr, i64, i64);
  DECL("rt_ratio_from_int", ptr, i64);
  DECL("rt_ratio_add", ptr, ptr, ptr);
  DECL("rt_ratio_sub", ptr, ptr, ptr);
  DECL("rt_ratio_mul", ptr, ptr, ptr);
  DECL("rt_ratio_div", ptr, ptr, ptr);
  DECL("rt_ratio_to_int", i64, ptr);
  DECL("rt_ratio_to_float", dbl, ptr);

  // --- Array ---
  DECL("rt_value_array", ptr, i64);
  DECL("rt_value_opaque", ptr, ptr);
  DECL("rt_array_set", void_t, ptr, i64, ptr);
  DECL("rt_array_get", ptr, ptr, i64);
  DECL("rt_array_length", i64, ptr);

  // --- Set ---
  DECL0("rt_set_new", ptr);
  DECL("rt_set_from_predicate", ptr, ptr);
  DECL("rt_set_of", ptr, ptr, i64);
  DECL("rt_set_from_list", ptr, ptr);
  DECL("rt_set_from_array", ptr, ptr);
  DECL("rt_set_contains", i32, ptr, ptr);
  DECL("rt_set_conj", ptr, ptr, ptr);
  DECL("rt_set_disj", ptr, ptr, ptr);
  DECL("rt_set_conj_mut", ptr, ptr, ptr);
  DECL("rt_set_disj_mut", ptr, ptr, ptr);
  DECL("rt_set_get", ptr, ptr, ptr);
  DECL("rt_set_count", i64, ptr);
  DECL("rt_set_seq", ptr, ptr);
  DECL("rt_set_range", ptr, i64, i64, i64, i32);
  DECL("rt_value_set", ptr, ptr);
  DECL("rt_unbox_set", ptr, ptr);
  DECL("rt_set_foldl", ptr, ptr, ptr, ptr, ptr); /* set, init, env, fn */
  DECL("rt_set_map", ptr, ptr, ptr, ptr);        /* set, env, fn */
  DECL("rt_set_filter", ptr, ptr, ptr, ptr);     /* set, env, pred */

  // --- Map ---
  DECL0("rt_map_new", ptr);
  DECL("rt_map_assoc", ptr, ptr, ptr, ptr);
  DECL("rt_map_assoc_mut", ptr, ptr, ptr, ptr);
  DECL("rt_map_dissoc", ptr, ptr, ptr);
  DECL("rt_map_dissoc_mut", ptr, ptr, ptr);
  DECL("rt_map_get", ptr, ptr, ptr, ptr);
  DECL("rt_map_contains", i32, ptr, ptr);
  DECL("rt_map_find", ptr, ptr, ptr);
  DECL("rt_map_count", i64, ptr);
  DECL("rt_map_keys", ptr, ptr);
  DECL("rt_map_vals", ptr, ptr);
  DECL("rt_map_merge", ptr, ptr, ptr);
  DECL("rt_value_map", ptr, ptr);
  DECL("rt_unbox_map", ptr, ptr);

  // --- Print ---
  DECL("rt_print_value", void_t, ptr);
  DECL("rt_print_int_grouped", void_t, i64, i32);
  DECL("rt_print_uint_grouped", void_t, i64, i32);
  DECL("rt_print_list", void_t, ptr);

  // --- String & Array Helpers ---
  DECL("rt_string_concat", ptr, ptr, ptr);
  DECL("rt_char_string", ptr, i64);
  DECL("rt_int_to_string", ptr, i64);
  DECL("rt_arr_concat", ptr, ptr, i64, ptr, i64, i64);
  DECL("rt_coll_wrap", ptr, ptr, ptr);
  DECL("rt_coll_empty", ptr, ptr);
  DECL("rt_coll_concat", ptr, ptr, ptr);
  DECL("rt_coll_prepend", ptr, ptr, ptr);
  DECL("rt_coll_lazy_cons", ptr, ptr, ptr);
  DECL("rt_coll_drop", ptr, ptr, i64);
  DECL("rt_coll_count", i64, ptr);
  DECL("rt_coll_contains", i32, ptr, ptr);
  DECL("rt_coll_starts_with", i32, ptr, ptr);
  DECL("rt_coll_ends_with", i32, ptr, ptr);
  DECL("rt_coll_is_empty", i32, ptr);

  // --- Assert ---
  {
    LLVMTypeRef ft = LLVMFunctionType(void_t, &ptr, 1, 0);
    LLVMAddFunction(ctx->module, "__monad_assert_fail", ft);
  }

#undef DECL
#undef DECL0
}

LLVMValueRef get_rt_string_take(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "rt_string_take");
  if (!fn) {
    LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->context);
    LLVMTypeRef args[] = {ptr, i64};
    LLVMTypeRef ft = LLVMFunctionType(ptr, args, 2, 0);
    fn = LLVMAddFunction(ctx->module, "rt_string_take", ft);
  }
  return fn;
}

LLVMValueRef get_rt_string_drop(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "rt_string_drop");
  if (!fn) {
    LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->context);
    LLVMTypeRef args[] = {ptr, i64};
    LLVMTypeRef ft = LLVMFunctionType(ptr, args, 2, 0);
    fn = LLVMAddFunction(ctx->module, "rt_string_drop", ft);
  }
  return fn;
}

LLVMValueRef get_rt_string_byte(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "rt_string_byte");
  if (!fn) {
    LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->context);
    LLVMTypeRef args[] = {ptr, i64};
    LLVMTypeRef ft = LLVMFunctionType(i64, args, 2, 0);
    fn = LLVMAddFunction(ctx->module, "rt_string_byte", ft);
  }
  return fn;
}

LLVMValueRef get_rt_char_string(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "rt_char_string");
  if (!fn) {
    LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->context);
    LLVMTypeRef ft = LLVMFunctionType(ptr, &i64, 1, 0);
    fn = LLVMAddFunction(ctx->module, "rt_char_string", ft);
  }
  return fn;
}

LLVMValueRef get_rt_int_to_string(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "rt_int_to_string");
  if (!fn) {
    LLVMTypeRef ptr = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
    LLVMTypeRef i64 = LLVMInt64TypeInContext(ctx->context);
    LLVMTypeRef ft = LLVMFunctionType(ptr, &i64, 1, 0);
    fn = LLVMAddFunction(ctx->module, "rt_int_to_string", ft);
  }
  return fn;
}

///  GET_RUNTIME_FUNCTION macro + definitions

#define GET_RUNTIME_FUNCTION(name)                                             \
  LLVMValueRef get_##name(CodegenContext *ctx) {                               \
    LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, #name);                \
    if (!fn) {                                                                 \
      (void)mon_diag_emit(                                                     \
          stderr, NULL, MON_DIAG_INTERNAL_RUNTIME_FUNCTION_MISSING, NULL, 0,   \
          0, 0, 0, "required runtime function " #name " is not defined");      \
      exit(1);                                                                 \
    }                                                                          \
    return fn;                                                                 \
  }

GET_RUNTIME_FUNCTION(rt_thunk_of_value)
GET_RUNTIME_FUNCTION(rt_thunk_create)
GET_RUNTIME_FUNCTION(rt_force)

GET_RUNTIME_FUNCTION(rt_list_new)
GET_RUNTIME_FUNCTION(rt_list_empty)
GET_RUNTIME_FUNCTION(rt_list_lazy_cons)
GET_RUNTIME_FUNCTION(rt_list_cons)
GET_RUNTIME_FUNCTION(rt_list_is_empty_list)
GET_RUNTIME_FUNCTION(rt_is_pair)

LLVMValueRef get_rt_list_is_empty(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "rt_list_is_empty_list");
  if (!fn) {
    (void)mon_diag_emit(
        stderr, NULL, MON_DIAG_INTERNAL_RUNTIME_FUNCTION_MISSING, NULL, 0, 0, 0,
        0, "required runtime function rt_list_is_empty_list is not defined");
    exit(1);
  }
  return fn;
}

GET_RUNTIME_FUNCTION(rt_ast_to_runtime_value)

GET_RUNTIME_FUNCTION(rt_value_closure)
GET_RUNTIME_FUNCTION(rt_value_closure_named)
GET_RUNTIME_FUNCTION(rt_value_closure_with_context)
GET_RUNTIME_FUNCTION(rt_value_closure_with_context_named)
GET_RUNTIME_FUNCTION(rt_closure_calln)
GET_RUNTIME_FUNCTION(rt_closure_get_fn_ptr)

GET_RUNTIME_FUNCTION(rt_list_car)
GET_RUNTIME_FUNCTION(rt_list_cdr)
GET_RUNTIME_FUNCTION(rt_list_cdr_value)
GET_RUNTIME_FUNCTION(rt_list_nth)
GET_RUNTIME_FUNCTION(rt_list_length)
GET_RUNTIME_FUNCTION(rt_list_append)
GET_RUNTIME_FUNCTION(rt_list_append_lists)
GET_RUNTIME_FUNCTION(rt_list_copy)
GET_RUNTIME_FUNCTION(rt_make_list)

GET_RUNTIME_FUNCTION(rt_list_range)
GET_RUNTIME_FUNCTION(rt_list_from)
GET_RUNTIME_FUNCTION(rt_list_from_step)
GET_RUNTIME_FUNCTION(rt_list_take)
GET_RUNTIME_FUNCTION(rt_list_drop)

GET_RUNTIME_FUNCTION(rt_equal_p)

GET_RUNTIME_FUNCTION(rt_unbox_int)
GET_RUNTIME_FUNCTION(rt_unbox_float)
GET_RUNTIME_FUNCTION(rt_unbox_char)
GET_RUNTIME_FUNCTION(rt_unbox_string)
GET_RUNTIME_FUNCTION(rt_unbox_list)
GET_RUNTIME_FUNCTION(rt_value_is_nil)
GET_RUNTIME_FUNCTION(rt_value_is_nil_or_empty_list)
GET_RUNTIME_FUNCTION(rt_value_truthy)
GET_RUNTIME_FUNCTION(rt_print_value_newline)

GET_RUNTIME_FUNCTION(rt_value_int)
GET_RUNTIME_FUNCTION(rt_value_bool)
GET_RUNTIME_FUNCTION(rt_value_float)
GET_RUNTIME_FUNCTION(rt_value_char)
GET_RUNTIME_FUNCTION(rt_value_string)
GET_RUNTIME_FUNCTION(rt_value_string_take)
GET_RUNTIME_FUNCTION(rt_value_symbol)
GET_RUNTIME_FUNCTION(rt_value_keyword)
GET_RUNTIME_FUNCTION(rt_value_list)
GET_RUNTIME_FUNCTION(rt_value_nil)
GET_RUNTIME_FUNCTION(rt_value_thunk)
GET_RUNTIME_FUNCTION(rt_value_proof)
GET_RUNTIME_FUNCTION(rt_value_binding)
GET_RUNTIME_FUNCTION(rt_binding_get)

GET_RUNTIME_FUNCTION(rt_print_value)
GET_RUNTIME_FUNCTION(rt_print_int_grouped)
GET_RUNTIME_FUNCTION(rt_print_uint_grouped)
GET_RUNTIME_FUNCTION(rt_print_list)

GET_RUNTIME_FUNCTION(rt_value_ratio)
GET_RUNTIME_FUNCTION(rt_ratio_from_int)
GET_RUNTIME_FUNCTION(rt_ratio_add)
GET_RUNTIME_FUNCTION(rt_ratio_sub)
GET_RUNTIME_FUNCTION(rt_ratio_mul)
GET_RUNTIME_FUNCTION(rt_ratio_div)
GET_RUNTIME_FUNCTION(rt_ratio_to_int)
GET_RUNTIME_FUNCTION(rt_ratio_to_float)

GET_RUNTIME_FUNCTION(rt_value_array)
GET_RUNTIME_FUNCTION(rt_value_opaque)
GET_RUNTIME_FUNCTION(rt_unbox_opaque)
GET_RUNTIME_FUNCTION(rt_array_set)
GET_RUNTIME_FUNCTION(rt_array_get)
GET_RUNTIME_FUNCTION(rt_array_length)

GET_RUNTIME_FUNCTION(rt_list_map)
GET_RUNTIME_FUNCTION(__rt_coll_map_closure)
GET_RUNTIME_FUNCTION(rt_list_foldl)
GET_RUNTIME_FUNCTION(rt_list_foldr)
GET_RUNTIME_FUNCTION(rt_list_filter)
GET_RUNTIME_FUNCTION(rt_list_zip)
GET_RUNTIME_FUNCTION(rt_list_zipwith)

GET_RUNTIME_FUNCTION(rt_set_new)
GET_RUNTIME_FUNCTION(rt_set_from_predicate)
GET_RUNTIME_FUNCTION(rt_set_of)
GET_RUNTIME_FUNCTION(rt_set_from_list)
GET_RUNTIME_FUNCTION(rt_set_from_array)
GET_RUNTIME_FUNCTION(rt_set_contains)
GET_RUNTIME_FUNCTION(rt_set_conj)
GET_RUNTIME_FUNCTION(rt_set_disj)
GET_RUNTIME_FUNCTION(rt_set_conj_mut)
GET_RUNTIME_FUNCTION(rt_set_disj_mut)
GET_RUNTIME_FUNCTION(rt_set_get)
GET_RUNTIME_FUNCTION(rt_set_count)
GET_RUNTIME_FUNCTION(rt_set_seq)
GET_RUNTIME_FUNCTION(rt_set_range)
GET_RUNTIME_FUNCTION(rt_value_set)
GET_RUNTIME_FUNCTION(rt_unbox_set)
GET_RUNTIME_FUNCTION(rt_set_foldl)
GET_RUNTIME_FUNCTION(rt_set_map)
GET_RUNTIME_FUNCTION(rt_set_filter)
GET_RUNTIME_FUNCTION(rt_map_new)
GET_RUNTIME_FUNCTION(rt_map_assoc)
GET_RUNTIME_FUNCTION(rt_map_assoc_mut)
GET_RUNTIME_FUNCTION(rt_map_dissoc)
GET_RUNTIME_FUNCTION(rt_map_dissoc_mut)
GET_RUNTIME_FUNCTION(rt_map_get)
GET_RUNTIME_FUNCTION(rt_map_contains)
GET_RUNTIME_FUNCTION(rt_map_find)
GET_RUNTIME_FUNCTION(rt_map_count)
GET_RUNTIME_FUNCTION(rt_map_keys)
GET_RUNTIME_FUNCTION(rt_map_vals)
GET_RUNTIME_FUNCTION(rt_map_merge)
GET_RUNTIME_FUNCTION(rt_value_map)
GET_RUNTIME_FUNCTION(rt_unbox_map)

GET_RUNTIME_FUNCTION(rt_string_concat)
GET_RUNTIME_FUNCTION(rt_arr_concat)
GET_RUNTIME_FUNCTION(rt_coll_wrap)
GET_RUNTIME_FUNCTION(rt_coll_empty)
GET_RUNTIME_FUNCTION(rt_coll_concat)
GET_RUNTIME_FUNCTION(rt_coll_prepend)
GET_RUNTIME_FUNCTION(rt_coll_lazy_cons)
GET_RUNTIME_FUNCTION(rt_coll_drop)
GET_RUNTIME_FUNCTION(rt_coll_count)
GET_RUNTIME_FUNCTION(rt_coll_contains)
GET_RUNTIME_FUNCTION(rt_coll_starts_with)
GET_RUNTIME_FUNCTION(rt_coll_ends_with)
GET_RUNTIME_FUNCTION(rt_coll_is_empty)

LLVMValueRef get___monad_runtime_error(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "__monad_runtime_error");
  if (!fn) {
    LLVMTypeRef ptr_t = LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
    LLVMTypeRef i64_t = LLVMInt64TypeInContext(ctx->context);
    LLVMTypeRef params[] = {ptr_t, i64_t, i64_t, ptr_t};
    LLVMTypeRef ft =
        LLVMFunctionType(LLVMVoidTypeInContext(ctx->context), params, 4, 0);
    fn = LLVMAddFunction(ctx->module, "__monad_runtime_error", ft);
    LLVMSetLinkage(fn, LLVMExternalLinkage);
  }
  return fn;
}

LLVMValueRef get___print_i128(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "__print_i128");
  if (!fn) {
    LLVMTypeRef i128 = LLVMInt128TypeInContext(ctx->context);
    LLVMTypeRef ft =
        LLVMFunctionType(LLVMVoidTypeInContext(ctx->context), &i128, 1, 0);
    fn = LLVMAddFunction(ctx->module, "__print_i128", ft);
    LLVMSetLinkage(fn, LLVMExternalLinkage);
  }
  return fn;
}

LLVMValueRef get___print_u128(CodegenContext *ctx) {
  LLVMValueRef fn = LLVMGetNamedFunction(ctx->module, "__print_u128");
  if (!fn) {
    LLVMTypeRef i128 = LLVMInt128TypeInContext(ctx->context);
    LLVMTypeRef ft =
        LLVMFunctionType(LLVMVoidTypeInContext(ctx->context), &i128, 1, 0);
    fn = LLVMAddFunction(ctx->module, "__print_u128", ft);
    LLVMSetLinkage(fn, LLVMExternalLinkage);
  }
  return fn;
}

LLVMTypeRef get_rt_value_type(CodegenContext *ctx) {
  return LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
}

LLVMTypeRef get_rt_list_type(CodegenContext *ctx) {
  return LLVMPointerType(LLVMInt8TypeInContext(ctx->context), 0);
}
