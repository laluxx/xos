#ifndef REPL_TUI_H
#define REPL_TUI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*ReplTuiInitializeFn)(void *context);
typedef bool (*ReplTuiEvaluateFn)(void *context, const char *source,
                                  bool source_unit, bool *interrupted);
typedef void (*ReplTuiIdleFn)(void *context);

typedef struct {
  char label[96];
  char action[192];
} ReplTuiCommand;

typedef struct {
  char sequence[32];
  char action[192];
} ReplTuiKeyBinding;

typedef enum {
  REPL_TUI_STYLE_DEFAULT,
  REPL_TUI_STYLE_PROMPT,
  REPL_TUI_STYLE_OUTPUT,
  REPL_TUI_STYLE_STATUS,
  REPL_TUI_STYLE_STATUS_DIM,
  REPL_TUI_STYLE_STATUS_TEXT,
  REPL_TUI_STYLE_STATUS_ACCENT,
  REPL_TUI_STYLE_STATUS_GOOD,
  REPL_TUI_STYLE_STATUS_GIT,
  REPL_TUI_STYLE_STATUS_WARNING,
  REPL_TUI_STYLE_STATUS_ICON,
  REPL_TUI_STYLE_MENU_BORDER,
  REPL_TUI_STYLE_MENU_HEADER,
  REPL_TUI_STYLE_MENU_ITEM,
  REPL_TUI_STYLE_MENU_SELECTED,
  REPL_TUI_STYLE_MENU_CHECKED,
  REPL_TUI_STYLE_COUNT
} ReplTuiStyle;

#define REPL_TUI_COMMAND_LIMIT 32
#define REPL_TUI_KEY_BINDING_LIMIT 64

typedef struct {
  uint32_t foreground[REPL_TUI_STYLE_COUNT];
  uint32_t background[REPL_TUI_STYLE_COUNT];
  bool bold[REPL_TUI_STYLE_COUNT];
  ReplTuiCommand commands[REPL_TUI_COMMAND_LIMIT];
  size_t command_count;
  ReplTuiKeyBinding key_bindings[REPL_TUI_KEY_BINDING_LIMIT];
  size_t key_binding_count;
} ReplTuiConfig;

typedef void (*ReplTuiConfigureFn)(void *context, ReplTuiConfig *config);

typedef enum {
  REPL_TUI_UNAVAILABLE = -1,
  REPL_TUI_EXIT = 0,
  REPL_TUI_TO_READLINE = 1
} ReplTuiResult;

/* Run the alternate-screen REPL. Initialization and all evaluation callbacks
 * execute on one worker thread; the caller owns CONTEXT until this returns. */
ReplTuiResult repl_tui_run(void *context, ReplTuiInitializeFn initialize,
                           ReplTuiEvaluateFn evaluate, ReplTuiIdleFn idle,
                           ReplTuiConfigureFn configure);

#endif
