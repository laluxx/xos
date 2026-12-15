#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif
#include "repl_tui.h"

#if defined(_WIN32)

ReplTuiResult repl_tui_run(void *context, ReplTuiInitializeFn initialize,
                           ReplTuiEvaluateFn evaluate, ReplTuiIdleFn idle,
                           ReplTuiConfigureFn configure) {
  (void)context;
  (void)initialize;
  (void)evaluate;
  (void)idle;
  (void)configure;
  return REPL_TUI_UNAVAILABLE;
}

#else

#include "../wisp.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/utsname.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#define TUI_EDIT_CAP 8192
#define TUI_ACCUM_CAP 65536
#define TUI_QUEUE_LIMIT 256
#define TUI_HISTORY_LIMIT 128
#define TUI_MENU_ITEMS 6
#define TUI_MENU_WIDTH 42
#define TUI_PALETTE_QUERY_CAP 96
#define TUI_PALETTE_VISIBLE_ROWS 6
#define TUI_WINDOW_LIMIT 16
#define TUI_WINDOW_MIN_COLUMNS 9
#define TUI_WINDOW_MIN_ROWS 3
#define TUI_CELL_GLYPH_CAP 16
#define TUI_MAX_FRAME_CELLS 262144u
#define TUI_OUTPUT_DRAIN_LIMIT 65536
#define TUI_RENDER_INTERVAL_MS 16
#define TUI_TICK_INTERVAL_MS 80

static const char tui_startup_banner[] =
    "                            ████████████\n"
    "                            ██  ██       █▀▄▀▄ ▄▀▀▄ █▀▄\n"
    "                            ██  ██       █ █ █ ▀▄▄▀ █ █\n"
    "                            ▒▒  ██\n"
    "                                ██       v18.13.3\n"
    "\n"
    "      Tip: With default keybindings, Ctrl+D deletes the character under "
    "the\n"
    "      cursor instead of quitting your draft — see /hotkeys for your exit "
    "key\n"
    "\n";

typedef struct TuiEvent {
  char *line;
  bool cancel;
  struct TuiEvent *next;
} TuiEvent;

#define TUI_STYLE_DEFAULT REPL_TUI_STYLE_DEFAULT
#define TUI_STYLE_PROMPT REPL_TUI_STYLE_PROMPT
#define TUI_STYLE_OUTPUT REPL_TUI_STYLE_OUTPUT
#define TUI_STYLE_STATUS REPL_TUI_STYLE_STATUS
#define TUI_STYLE_STATUS_DIM REPL_TUI_STYLE_STATUS_DIM
#define TUI_STYLE_STATUS_TEXT REPL_TUI_STYLE_STATUS_TEXT
#define TUI_STYLE_STATUS_ACCENT REPL_TUI_STYLE_STATUS_ACCENT
#define TUI_STYLE_STATUS_GOOD REPL_TUI_STYLE_STATUS_GOOD
#define TUI_STYLE_STATUS_GIT REPL_TUI_STYLE_STATUS_GIT
#define TUI_STYLE_STATUS_WARNING REPL_TUI_STYLE_STATUS_WARNING
#define TUI_STYLE_STATUS_ICON REPL_TUI_STYLE_STATUS_ICON
#define TUI_STYLE_MENU_BORDER REPL_TUI_STYLE_MENU_BORDER
#define TUI_STYLE_MENU_HEADER REPL_TUI_STYLE_MENU_HEADER
#define TUI_STYLE_MENU_ITEM REPL_TUI_STYLE_MENU_ITEM
#define TUI_STYLE_MENU_SELECTED REPL_TUI_STYLE_MENU_SELECTED
#define TUI_STYLE_MENU_CHECKED REPL_TUI_STYLE_MENU_CHECKED
#define TUI_STYLE_COUNT REPL_TUI_STYLE_COUNT
typedef ReplTuiStyle TuiStyle;

typedef struct {
  char glyph[TUI_CELL_GLYPH_CAP];
  uint8_t glyph_length;
  uint8_t style;
  uint8_t width;
} TuiCell;

typedef enum {
  TUI_SPLIT_NONE,
  TUI_SPLIT_VERTICAL,
  TUI_SPLIT_HORIZONTAL
} TuiSplitType;

typedef struct TuiWindow {
  struct TuiWindow *parent;
  struct TuiWindow *left;
  struct TuiWindow *right;
  TuiSplitType split_type;
  float split_ratio;
  int x;
  int y;
  int width;
  int height;
  int scroll_offset;
} TuiWindow;

typedef struct {
  void *context;
  ReplTuiInitializeFn initialize;
  ReplTuiEvaluateFn evaluate;
  ReplTuiIdleFn idle;
  ReplTuiConfigureFn configure;

  int terminal_fd;
  int saved_stdout;
  int saved_stderr;
  int output_fd;
  pthread_mutex_t output_mutex;
  struct termios saved_termios;
  bool termios_saved;
  bool raw_active;
  bool screen_active;
  bool streams_redirected;
  bool worker_started;
  bool metadata_started;
  pthread_t worker;
  pthread_t metadata_worker;
  pthread_mutex_t mutex;
  pthread_cond_t work_ready;
  pthread_cond_t metadata_ready;

  TuiEvent *queue_head;
  TuiEvent *queue_tail;
  size_t queue_count;
  bool worker_busy;
  bool worker_done;
  bool initialized;
  bool partial_form;
  bool stop_worker;
  bool stop_metadata;
  bool exit_requested;
  bool switch_requested;
  bool last_eval_ok;
  bool discard_output;

  char accum[TUI_ACCUM_CAP];
  size_t accum_length;
  bool multiline;
  bool source_unit;

  char input[TUI_EDIT_CAP];
  size_t input_length;
  size_t input_cursor;
  char *history[TUI_HISTORY_LIMIT];
  size_t history_count;
  int history_cursor;
  char history_draft[TUI_EDIT_CAP];

  int rows;
  int columns;
  int output_top;
  int output_bottom;
  int output_row;
  int output_column;
  int input_row;
  int status_row;
  int settings_column;
  int frame_top_row;
  int frame_rows;
  int frame_columns;
  int output_rows;
  int cursor_column;
  TuiWindow *window_root;
  TuiWindow *window_selected;
  size_t window_count;
  TuiCell *output_cells;
  TuiCell *frame_cells;
  TuiCell *presented_cells;
  uint8_t *dirty_rows;
  size_t output_cell_count;
  size_t frame_cell_count;
  ReplTuiConfig config;
  ReplTuiConfig pending_config;
  uint64_t config_generation;
  uint64_t applied_config_generation;
  char style_sequences[TUI_STYLE_COUNT][80];
  bool output_dirty;
  bool window_layout_dirty;
  bool rendered_menu_open;
  bool frame_dirty;
  bool cursor_dirty;
  int ansi_state;
  char utf8_pending[4];
  size_t utf8_pending_length;
  size_t utf8_pending_expected;
  char escape[64];
  size_t escape_length;
  uint64_t escape_deadline_ms;
  char key_prefix[32];
  uint64_t key_prefix_deadline_ms;

  bool menu_open;
  int menu_selection;
  bool palette_open;
  char palette_query[TUI_PALETTE_QUERY_CAP];
  size_t palette_query_length;
  int palette_selection;
  int palette_match_indices[REPL_TUI_COMMAND_LIMIT];
  int palette_match_scores[REPL_TUI_COMMAND_LIMIT];
  size_t palette_match_count;
  bool show_spinner;
  bool show_context;
  bool mouse_enabled;
  bool nerd_icons;
  char notice[160];

  uint64_t session_started_ms;
  uint64_t last_draw_ms;
  uint64_t last_status_ms;
  uint64_t last_git_refresh_ms;
  char os_name[96];
  char cwd[PATH_MAX];
  char branch[96];
  size_t modified_count;
  size_t staged_count;
  size_t untracked_count;
  bool git_available;
} ReplTui;

static uint64_t tui_now_ms(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

static void tui_deadline(struct timespec *deadline, int milliseconds) {
  clock_gettime(CLOCK_REALTIME, deadline);
  deadline->tv_sec += milliseconds / 1000;
  deadline->tv_nsec += (long)(milliseconds % 1000) * 1000000L;
  if (deadline->tv_nsec >= 1000000000L) {
    deadline->tv_sec++;
    deadline->tv_nsec -= 1000000000L;
  }
}

static bool tui_write_all(int fd, const char *data, size_t length) {
  while (length) {
    ssize_t written = write(fd, data, length);
    if (written < 0 && errno == EINTR)
      continue;
    if (written <= 0)
      return false;
    data += (size_t)written;
    length -= (size_t)written;
  }
  return true;
}

static void tui_write_literal(int fd, const char *text) {
  tui_write_all(fd, text, strlen(text));
}

static uint32_t tui_utf8_decode(const char *text, size_t length,
                                size_t *consumed) {
  const unsigned char *bytes = (const unsigned char *)text;
  unsigned char first = bytes[0];
  if (first < 0x80) {
    *consumed = 1;
    return first;
  }

  size_t count;
  uint32_t codepoint;
  uint32_t minimum;
  if ((first & 0xe0) == 0xc0) {
    count = 2;
    codepoint = first & 0x1f;
    minimum = 0x80;
  } else if ((first & 0xf0) == 0xe0) {
    count = 3;
    codepoint = first & 0x0f;
    minimum = 0x800;
  } else if ((first & 0xf8) == 0xf0) {
    count = 4;
    codepoint = first & 0x07;
    minimum = 0x10000;
  } else {
    *consumed = 1;
    return 0xfffd;
  }
  if (count > length) {
    *consumed = 1;
    return 0xfffd;
  }
  for (size_t i = 1; i < count; ++i) {
    if ((bytes[i] & 0xc0) != 0x80) {
      *consumed = 1;
      return 0xfffd;
    }
    codepoint = (codepoint << 6) | (bytes[i] & 0x3f);
  }
  if (codepoint < minimum || codepoint > 0x10ffff ||
      (codepoint >= 0xd800 && codepoint <= 0xdfff)) {
    *consumed = 1;
    return 0xfffd;
  }
  *consumed = count;
  return codepoint;
}

static size_t tui_utf8_encode(uint32_t codepoint, char bytes[4]) {
  if (codepoint <= 0x7f) {
    bytes[0] = (char)codepoint;
    return 1;
  }
  if (codepoint <= 0x7ff) {
    bytes[0] = (char)(0xc0 | (codepoint >> 6));
    bytes[1] = (char)(0x80 | (codepoint & 0x3f));
    return 2;
  }
  if (codepoint <= 0xffff) {
    bytes[0] = (char)(0xe0 | (codepoint >> 12));
    bytes[1] = (char)(0x80 | ((codepoint >> 6) & 0x3f));
    bytes[2] = (char)(0x80 | (codepoint & 0x3f));
    return 3;
  }
  bytes[0] = (char)(0xf0 | (codepoint >> 18));
  bytes[1] = (char)(0x80 | ((codepoint >> 12) & 0x3f));
  bytes[2] = (char)(0x80 | ((codepoint >> 6) & 0x3f));
  bytes[3] = (char)(0x80 | (codepoint & 0x3f));
  return 4;
}

static int tui_codepoint_width(uint32_t codepoint) {
  if (codepoint == 0 || codepoint == 0x200d ||
      (codepoint >= 0x300 && codepoint <= 0x36f) ||
      (codepoint >= 0x1ab0 && codepoint <= 0x1aff) ||
      (codepoint >= 0x1dc0 && codepoint <= 0x1dff) ||
      (codepoint >= 0x20d0 && codepoint <= 0x20ff) ||
      (codepoint >= 0xfe20 && codepoint <= 0xfe2f))
    return 0;
  if (codepoint < 0x20 || (codepoint >= 0x7f && codepoint < 0xa0))
    return 0;
  if ((codepoint >= 0x1100 && codepoint <= 0x115f) || codepoint == 0x2329 ||
      codepoint == 0x232a || (codepoint >= 0x2e80 && codepoint <= 0xa4cf) ||
      (codepoint >= 0xac00 && codepoint <= 0xd7a3) ||
      (codepoint >= 0xf900 && codepoint <= 0xfaff) ||
      (codepoint >= 0xfe10 && codepoint <= 0xfe6f) ||
      (codepoint >= 0xff00 && codepoint <= 0xff60) ||
      (codepoint >= 0xffe0 && codepoint <= 0xffe6) ||
      (codepoint >= 0x1f300 && codepoint <= 0x1faff) ||
      (codepoint >= 0x20000 && codepoint <= 0x3fffd))
    return 2;
  return 1;
}

static void tui_cell_set(TuiCell *cell, const char *glyph, size_t length,
                         uint8_t style, uint8_t width) {
  if (length >= sizeof(cell->glyph))
    length = sizeof(cell->glyph) - 1;
  memcpy(cell->glyph, glyph, length);
  cell->glyph[length] = '\0';
  cell->glyph_length = (uint8_t)length;
  cell->style = style;
  cell->width = width;
}

static void tui_cell_blank(TuiCell *cell, uint8_t style) {
  cell->glyph[0] = ' ';
  cell->glyph[1] = '\0';
  cell->glyph_length = 1;
  cell->style = style;
  cell->width = 1;
}

static bool tui_cell_equal(const TuiCell *left, const TuiCell *right) {
  return left->style == right->style && left->width == right->width &&
         left->glyph_length == right->glyph_length &&
         memcmp(left->glyph, right->glyph, left->glyph_length) == 0;
}

static bool tui_cell_append(TuiCell *cell, const char *glyph, size_t length) {
  size_t used = cell->glyph_length;
  if (length >= sizeof(cell->glyph) - used)
    return false;
  memcpy(cell->glyph + used, glyph, length);
  cell->glyph[used + length] = '\0';
  cell->glyph_length = (uint8_t)(used + length);
  return true;
}

static void tui_cells_fill(TuiCell *cells, size_t count, uint8_t style) {
  for (size_t i = 0; i < count; ++i)
    tui_cell_blank(&cells[i], style);
}

static void tui_terminal_dimensions(const ReplTui *tui, int *rows,
                                    int *columns) {
  struct winsize size;
  *rows = 24;
  *columns = 80;
  if (ioctl(tui->terminal_fd, TIOCGWINSZ, &size) == 0) {
    if (size.ws_row > 0)
      *rows = size.ws_row;
    if (size.ws_col > 0)
      *columns = size.ws_col;
  }
  if (*rows < 8)
    *rows = 8;
  if (*columns < 24)
    *columns = 24;
}

static void tui_update_layout(ReplTui *tui) {
  int banner_lines = tui->rows >= 14 ? 9 : 0;
  tui->output_top = banner_lines + 1;
  tui->input_row = tui->palette_open ? tui->rows : tui->rows - 1;
  tui->status_row = tui->palette_open ? tui->rows - 1 : tui->rows;
  tui->output_bottom = tui->rows - 2;
  if (tui->output_bottom < tui->output_top)
    tui->output_bottom = tui->output_top;
}

static void tui_terminal_size(ReplTui *tui) {
  tui_terminal_dimensions(tui, &tui->rows, &tui->columns);
  tui_update_layout(tui);
}

static TuiWindow *tui_window_create(TuiWindow *parent) {
  TuiWindow *window = calloc(1, sizeof(*window));
  if (!window)
    return NULL;
  window->parent = parent;
  window->split_ratio = 0.5f;
  return window;
}

static void tui_window_free_tree(TuiWindow *window) {
  if (!window)
    return;
  tui_window_free_tree(window->left);
  tui_window_free_tree(window->right);
  free(window);
}

static void tui_window_free_except(TuiWindow *window, const TuiWindow *keep) {
  if (!window || window == keep)
    return;
  tui_window_free_except(window->left, keep);
  tui_window_free_except(window->right, keep);
  free(window);
}

static bool tui_window_is_leaf(const TuiWindow *window) {
  return window && !window->left && !window->right;
}

static bool tui_window_contains(const TuiWindow *tree,
                                const TuiWindow *target) {
  if (!tree)
    return false;
  if (tree == target)
    return true;
  return tui_window_contains(tree->left, target) ||
         tui_window_contains(tree->right, target);
}

static size_t tui_window_leaf_count(const TuiWindow *window) {
  if (!window)
    return 0;
  if (tui_window_is_leaf(window))
    return 1;
  return tui_window_leaf_count(window->left) +
         tui_window_leaf_count(window->right);
}

static TuiWindow *tui_window_leaf_at(TuiWindow *window, size_t index) {
  if (!window)
    return NULL;
  if (tui_window_is_leaf(window))
    return index == 0 ? window : NULL;
  size_t left_count = tui_window_leaf_count(window->left);
  if (index < left_count)
    return tui_window_leaf_at(window->left, index);
  return tui_window_leaf_at(window->right, index - left_count);
}

static size_t tui_window_selected_index(const TuiWindow *window,
                                        const TuiWindow *selected) {
  if (!window || !selected)
    return 0;
  if (tui_window_is_leaf(window))
    return 0;
  if (tui_window_contains(window->left, selected))
    return tui_window_selected_index(window->left, selected);
  return tui_window_leaf_count(window->left) +
         tui_window_selected_index(window->right, selected);
}

static void tui_window_layout(TuiWindow *window, int x, int y, int width,
                              int height) {
  if (!window)
    return;
  window->x = x;
  window->y = y;
  window->width = width;
  window->height = height;
  if (tui_window_is_leaf(window))
    return;
  if (window->split_type == TUI_SPLIT_VERTICAL) {
    int available = width > 0 ? width - 1 : 0;
    int first = (int)(available * window->split_ratio + 0.5f);
    if (available >= 2) {
      if (first < 1)
        first = 1;
      if (first >= available)
        first = available - 1;
    } else if (first > available) {
      first = available;
    }
    tui_window_layout(window->left, x, y, first, height);
    tui_window_layout(window->right, x + first + 1, y, available - first,
                      height);
  } else {
    int available = height > 0 ? height - 1 : 0;
    int first = (int)(available * window->split_ratio + 0.5f);
    if (available >= 2) {
      if (first < 1)
        first = 1;
      if (first >= available)
        first = available - 1;
    } else if (first > available) {
      first = available;
    }
    tui_window_layout(window->left, x, y, width, first);
    tui_window_layout(window->right, x, y + first + 1, width,
                      available - first);
  }
}

static void tui_window_layout_changed(ReplTui *tui) {
  if (tui->window_root)
    tui_window_layout(tui->window_root, 0, 0, tui->columns, tui->output_rows);
  tui->window_layout_dirty = true;
  tui->output_dirty = true;
  tui->frame_dirty = true;
  tui->last_status_ms = 0;
}

static bool tui_window_split(ReplTui *tui, TuiSplitType split_type) {
  TuiWindow *selected = tui->window_selected;
  if (!tui_window_is_leaf(selected) || tui->window_count >= TUI_WINDOW_LIMIT)
    return false;
  if ((split_type == TUI_SPLIT_VERTICAL &&
       selected->width < TUI_WINDOW_MIN_COLUMNS * 2 + 1) ||
      (split_type == TUI_SPLIT_HORIZONTAL &&
       selected->height < TUI_WINDOW_MIN_ROWS * 2 + 1))
    return false;
  TuiWindow *left = tui_window_create(selected);
  TuiWindow *right = tui_window_create(selected);
  if (!left || !right) {
    free(left);
    free(right);
    return false;
  }
  left->scroll_offset = selected->scroll_offset;
  right->scroll_offset = selected->scroll_offset;
  selected->left = left;
  selected->right = right;
  selected->split_type = split_type;
  selected->split_ratio = 0.5f;
  tui->window_selected = left;
  tui->window_count++;
  tui_window_layout_changed(tui);
  return true;
}

static bool tui_window_delete_selected(ReplTui *tui) {
  TuiWindow *selected = tui->window_selected;
  TuiWindow *parent = selected ? selected->parent : NULL;
  if (!parent)
    return false;
  TuiWindow *sibling = parent->left == selected ? parent->right : parent->left;
  TuiWindow *grandparent = parent->parent;
  if (grandparent) {
    if (grandparent->left == parent)
      grandparent->left = sibling;
    else
      grandparent->right = sibling;
  } else {
    tui->window_root = sibling;
  }
  sibling->parent = grandparent;
  free(selected);
  free(parent);
  tui->window_selected = sibling;
  while (!tui_window_is_leaf(tui->window_selected)) {
    TuiWindow *next = tui->window_selected->left ? tui->window_selected->left
                                                 : tui->window_selected->right;
    tui->window_selected = next;
  }
  tui->window_count--;
  tui_window_layout_changed(tui);
  return true;
}

static void tui_window_delete_others(ReplTui *tui) {
  if (!tui->window_selected || tui->window_count <= 1)
    return;
  TuiWindow *selected = tui->window_selected;
  tui_window_free_except(tui->window_root, selected);
  selected->parent = NULL;
  selected->left = NULL;
  selected->right = NULL;
  selected->split_type = TUI_SPLIT_NONE;
  selected->split_ratio = 0.5f;
  tui->window_root = selected;
  tui->window_count = 1;
  tui_window_layout_changed(tui);
}

static void tui_window_balance(TuiWindow *window) {
  if (!window || tui_window_is_leaf(window))
    return;
  window->split_ratio = 0.5f;
  tui_window_balance(window->left);
  tui_window_balance(window->right);
}

static void tui_window_reset_scroll(TuiWindow *window) {
  if (!window)
    return;
  if (tui_window_is_leaf(window))
    window->scroll_offset = 0;
  else {
    tui_window_reset_scroll(window->left);
    tui_window_reset_scroll(window->right);
  }
}

static bool tui_window_adjust_selected(ReplTui *tui, int direction) {
  TuiWindow *selected = tui->window_selected;
  TuiWindow *parent = selected ? selected->parent : NULL;
  if (!parent || parent->split_type == TUI_SPLIT_NONE)
    return false;
  float adjustment = tui_window_contains(parent->left, selected)
                         ? 0.05f * (float)direction
                         : -0.05f * (float)direction;
  parent->split_ratio += adjustment;
  if (parent->split_ratio < 0.1f)
    parent->split_ratio = 0.1f;
  else if (parent->split_ratio > 0.9f)
    parent->split_ratio = 0.9f;
  tui_window_layout_changed(tui);
  return true;
}

static bool tui_window_select_other(ReplTui *tui) {
  size_t count = tui_window_leaf_count(tui->window_root);
  if (count < 2)
    return false;
  size_t current =
      tui_window_selected_index(tui->window_root, tui->window_selected);
  tui->window_selected =
      tui_window_leaf_at(tui->window_root, (current + 1) % count);
  tui->frame_dirty = true;
  tui->last_status_ms = 0;
  return true;
}

static void tui_window_scroll(ReplTui *tui, bool older) {
  TuiWindow *window = tui->window_selected;
  if (!window || !tui_window_is_leaf(window))
    return;
  int available_rows = tui->output_row - tui->output_top + 1;
  int max_offset = available_rows - window->height;
  if (max_offset < 0)
    max_offset = 0;
  int step = window->height > 1 ? window->height - 1 : 1;
  if (older) {
    window->scroll_offset += step;
    if (window->scroll_offset > max_offset)
      window->scroll_offset = max_offset;
  } else {
    window->scroll_offset -= step;
    if (window->scroll_offset < 0)
      window->scroll_offset = 0;
  }
  tui->window_layout_dirty = true;
  tui->output_dirty = true;
  tui->frame_dirty = true;
}

static TuiWindow *tui_window_at(TuiWindow *window, int x, int y) {
  if (!window || x < window->x || y < window->y ||
      x >= window->x + window->width || y >= window->y + window->height)
    return NULL;
  if (tui_window_is_leaf(window))
    return window;
  TuiWindow *leaf = tui_window_at(window->left, x, y);
  return leaf ? leaf : tui_window_at(window->right, x, y);
}

static bool tui_resize_cells(ReplTui *tui) {
  int frame_rows = tui->rows - tui->output_top + 1;
  int output_rows = tui->output_bottom - tui->output_top + 1;
  if (frame_rows <= 0 || output_rows <= 0 || tui->columns <= 0)
    return false;
  if (frame_rows == tui->frame_rows && tui->output_top == tui->frame_top_row &&
      tui->columns == tui->frame_columns)
    return true;

  size_t columns = (size_t)tui->columns;
  if (columns > TUI_MAX_FRAME_CELLS / (size_t)frame_rows)
    return false;
  size_t frame_count = columns * (size_t)frame_rows;
  if (columns > SIZE_MAX / (size_t)output_rows)
    return false;
  size_t output_count = columns * (size_t)output_rows;
  if (frame_count > SIZE_MAX / sizeof(TuiCell) ||
      output_count > SIZE_MAX / sizeof(TuiCell))
    return false;

  TuiCell *output = malloc(output_count * sizeof(*output));
  TuiCell *frame = malloc(frame_count * sizeof(*frame));
  TuiCell *presented = malloc(frame_count * sizeof(*presented));
  uint8_t *dirty_rows = malloc((size_t)frame_rows * sizeof(*dirty_rows));
  if (!output || !frame || !presented || !dirty_rows) {
    free(output);
    free(frame);
    free(presented);
    free(dirty_rows);
    return false;
  }
  tui_cells_fill(output, output_count, TUI_STYLE_OUTPUT);
  tui_cells_fill(frame, frame_count, TUI_STYLE_DEFAULT);
  memset(presented, 0xff, frame_count * sizeof(*presented));
  memset(dirty_rows, 1, (size_t)frame_rows * sizeof(*dirty_rows));

  if (tui->output_cells && tui->output_rows > 0 && tui->frame_columns > 0) {
    int copy_rows =
        tui->output_rows < output_rows ? tui->output_rows : output_rows;
    int copy_columns =
        tui->frame_columns < tui->columns ? tui->frame_columns : tui->columns;
    int old_first = tui->output_rows - copy_rows;
    int new_first = output_rows - copy_rows;
    for (int row = 0; row < copy_rows; ++row) {
      const TuiCell *source =
          tui->output_cells +
          (size_t)(old_first + row) * (size_t)tui->frame_columns;
      TuiCell *destination = output + (size_t)(new_first + row) * columns;
      memcpy(destination, source, (size_t)copy_columns * sizeof(*destination));
      if (copy_columns < tui->frame_columns && copy_columns > 0) {
        TuiCell *last = &destination[copy_columns - 1];
        if (last->width == 2)
          tui_cell_blank(last, TUI_STYLE_OUTPUT);
        else if (last->width == 0)
          tui_cell_blank(copy_columns > 1 ? last - 1 : last, TUI_STYLE_OUTPUT);
      }
    }
    int row_offset = tui->output_row - tui->frame_top_row;
    if (row_offset < 0)
      row_offset = 0;
    if (row_offset >= output_rows)
      row_offset = output_rows - 1;
    tui->output_row = tui->output_top + row_offset;
    if (tui->output_column > tui->columns)
      tui->output_column = tui->columns;
  } else {
    tui->output_row = tui->output_top;
    tui->output_column = 1;
  }

  free(tui->output_cells);
  free(tui->frame_cells);
  free(tui->presented_cells);
  free(tui->dirty_rows);
  tui->output_cells = output;
  tui->frame_cells = frame;
  tui->presented_cells = presented;
  tui->dirty_rows = dirty_rows;
  tui->output_cell_count = output_count;
  tui->frame_cell_count = frame_count;
  tui->frame_top_row = tui->output_top;
  tui->frame_rows = frame_rows;
  tui->frame_columns = tui->columns;
  tui->output_rows = output_rows;
  tui->output_dirty = true;
  tui->window_layout_dirty = true;
  tui->rendered_menu_open = !tui->menu_open;
  tui->frame_dirty = true;
  tui->cursor_dirty = true;
  if (tui->window_root)
    tui_window_layout(tui->window_root, 0, 0, tui->columns, tui->output_rows);
  return true;
}

static void tui_advance_output_row(ReplTui *tui) {
  if (tui->output_row < tui->output_bottom) {
    tui->output_row++;
  } else {
    size_t row_bytes = (size_t)tui->frame_columns * sizeof(TuiCell);
    if (tui->output_rows > 1)
      memmove(tui->output_cells, tui->output_cells + tui->frame_columns,
              (size_t)(tui->output_rows - 1) * row_bytes);
    tui_cells_fill(tui->output_cells + (size_t)(tui->output_rows - 1) *
                                           (size_t)tui->frame_columns,
                   (size_t)tui->frame_columns, TUI_STYLE_OUTPUT);
  }
  tui->output_column = 1;
  tui->output_dirty = true;
  tui->frame_dirty = true;
}

static void tui_set_notice(ReplTui *tui, const char *message);
static void tui_discard_pending_output(ReplTui *tui);

static void tui_output_put_glyph(ReplTui *tui, int width, const char *glyph,
                                 size_t length) {
  if (width == 0) {
    if (tui->output_column > 1) {
      int column = tui->output_column - 2;
      size_t row_offset = (size_t)(tui->output_row - tui->output_top);
      TuiCell *previous = tui->output_cells +
                          row_offset * (size_t)tui->frame_columns +
                          (size_t)column;
      if (previous->width == 0 && column > 0)
        previous--;
      if (tui_cell_append(previous, glyph, length)) {
        tui->output_dirty = true;
        tui->frame_dirty = true;
      }
    }
    return;
  }
  if (tui->output_column > tui->columns - width + 1)
    tui_advance_output_row(tui);

  size_t row_offset = (size_t)(tui->output_row - tui->output_top);
  int column = tui->output_column - 1;
  TuiCell *cell = tui->output_cells + row_offset * (size_t)tui->frame_columns +
                  (size_t)column;
  if (cell->width == 0 && column > 0)
    tui_cell_blank(cell - 1, TUI_STYLE_OUTPUT);
  if (cell->width == 2 && column + 1 < tui->frame_columns)
    tui_cell_blank(cell + 1, TUI_STYLE_OUTPUT);
  tui_cell_set(cell, glyph, length, TUI_STYLE_OUTPUT, (uint8_t)width);
  if (width == 2 && column + 1 < tui->frame_columns) {
    TuiCell *continuation = cell + 1;
    continuation->glyph[0] = '\0';
    continuation->glyph_length = 0;
    continuation->style = TUI_STYLE_OUTPUT;
    continuation->width = 0;
  }
  tui->output_column += width;
  tui->output_dirty = true;
  tui->frame_dirty = true;
}

static void tui_output_put_codepoint(ReplTui *tui, uint32_t codepoint,
                                     const char *glyph, size_t length) {
  tui_output_put_glyph(tui, tui_codepoint_width(codepoint), glyph, length);
}

static void tui_output_put_ascii(ReplTui *tui, unsigned char value) {
  char glyph = (char)value;
  tui_output_put_glyph(tui, 1, &glyph, 1);
}

static void tui_output_put_replacement(ReplTui *tui) {
  static const char replacement[] = "\xef\xbf\xbd";
  tui_output_put_codepoint(tui, 0xfffd, replacement, sizeof(replacement) - 1);
}

static size_t tui_utf8_expected(unsigned char value) {
  if (value >= 0xc2 && value <= 0xdf)
    return 2;
  if (value >= 0xe0 && value <= 0xef)
    return 3;
  if (value >= 0xf0 && value <= 0xf4)
    return 4;
  return 0;
}

static void tui_output_put_utf8_byte(ReplTui *tui, unsigned char value) {
  if (tui->utf8_pending_length) {
    if ((value & 0xc0) == 0x80) {
      tui->utf8_pending[tui->utf8_pending_length++] = (char)value;
      if (tui->utf8_pending_length == tui->utf8_pending_expected) {
        size_t consumed = 0;
        uint32_t codepoint = tui_utf8_decode(
            tui->utf8_pending, tui->utf8_pending_length, &consumed);
        if (consumed == tui->utf8_pending_length)
          tui_output_put_codepoint(tui, codepoint, tui->utf8_pending,
                                   tui->utf8_pending_length);
        else
          tui_output_put_replacement(tui);
        tui->utf8_pending_length = 0;
        tui->utf8_pending_expected = 0;
      }
      return;
    }
    tui_output_put_replacement(tui);
    tui->utf8_pending_length = 0;
    tui->utf8_pending_expected = 0;
  }

  if (value < 0x80) {
    tui_output_put_ascii(tui, value);
    return;
  }
  size_t expected = tui_utf8_expected(value);
  if (!expected) {
    tui_output_put_replacement(tui);
    return;
  }
  tui->utf8_pending[0] = (char)value;
  tui->utf8_pending_length = 1;
  tui->utf8_pending_expected = expected;
}

static void tui_log_bytes(ReplTui *tui, const char *data, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    unsigned char value = (unsigned char)data[i];
    if (tui->ansi_state == 1) {
      if (value == '[')
        tui->ansi_state = 2;
      else if (value == ']')
        tui->ansi_state = 3;
      else {
        tui->ansi_state = 0;
        tui_output_put_ascii(tui, '^');
        tui_output_put_ascii(tui, '[');
      }
      if (tui->ansi_state)
        continue;
    }
    if (tui->ansi_state == 2) {
      if (value >= 0x40 && value <= 0x7e)
        tui->ansi_state = 0;
      continue;
    }
    if (tui->ansi_state == 3) {
      if (value == 0x07)
        tui->ansi_state = 0;
      else if (value == 0x1b)
        tui->ansi_state = 4;
      continue;
    }
    if (tui->ansi_state == 4) {
      if (value == '\\')
        tui->ansi_state = 0;
      else if (value != 0x1b)
        tui->ansi_state = 3;
      continue;
    }
    if (value == 0x1b) {
      if (tui->utf8_pending_length) {
        tui_output_put_replacement(tui);
        tui->utf8_pending_length = 0;
        tui->utf8_pending_expected = 0;
      }
      tui->ansi_state = 1;
      continue;
    }
    if (value == '\n') {
      tui->utf8_pending_length = 0;
      tui->utf8_pending_expected = 0;
      tui_advance_output_row(tui);
      continue;
    }
    if (value == '\r') {
      tui->output_column = 1;
      continue;
    }
    if (value == '\t') {
      int spaces = 4 - ((tui->output_column - 1) % 4);
      while (spaces--)
        tui_output_put_ascii(tui, ' ');
      continue;
    }
    if (value < 0x20 || value == 0x7f) {
      tui_output_put_ascii(tui, '^');
      tui_output_put_ascii(tui, value == 0x7f ? '?' : value + '@');
      continue;
    }
    tui_output_put_utf8_byte(tui, value);
  }
}

static void tui_log_text(ReplTui *tui, const char *text) {
  tui_log_bytes(tui, text, strlen(text));
}

static size_t tui_utf8_previous(const char *text, size_t cursor) {
  if (!cursor)
    return 0;
  cursor--;
  while (cursor && (((unsigned char)text[cursor] & 0xc0) == 0x80))
    cursor--;
  return cursor;
}

static size_t tui_utf8_next(const char *text, size_t length, size_t cursor) {
  if (cursor >= length)
    return length;
  size_t consumed = 1;
  (void)tui_utf8_decode(text + cursor, length - cursor, &consumed);
  return cursor + consumed;
}

static int tui_text_width(const char *text, size_t length) {
  int width = 0;
  for (size_t i = 0; i < length;) {
    size_t consumed = 1;
    uint32_t codepoint = tui_utf8_decode(text + i, length - i, &consumed);
    width += tui_codepoint_width(codepoint);
    i += consumed;
  }
  return width;
}

static void tui_set_busy(ReplTui *tui, bool busy) {
  pthread_mutex_lock(&tui->mutex);
  tui->worker_busy = busy;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
}

static void tui_set_partial(ReplTui *tui, bool partial) {
  pthread_mutex_lock(&tui->mutex);
  tui->partial_form = partial;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
}

static void tui_set_notice(ReplTui *tui, const char *message) {
  pthread_mutex_lock(&tui->mutex);
  snprintf(tui->notice, sizeof(tui->notice), "%s", message ? message : "");
  pthread_mutex_unlock(&tui->mutex);
}

static void tui_build_style_sequences(ReplTui *tui);

static void tui_normalize_config(ReplTuiConfig *config) {
  if (config->command_count > REPL_TUI_COMMAND_LIMIT)
    config->command_count = REPL_TUI_COMMAND_LIMIT;
  if (config->key_binding_count > REPL_TUI_KEY_BINDING_LIMIT)
    config->key_binding_count = REPL_TUI_KEY_BINDING_LIMIT;
  for (size_t i = 0; i < REPL_TUI_STYLE_COUNT; ++i) {
    config->foreground[i] &= 0xFFFFFFu;
    config->background[i] &= 0xFFFFFFu;
  }
  for (size_t i = 0; i < config->command_count; ++i) {
    config->commands[i].label[sizeof(config->commands[i].label) - 1] = '\0';
    config->commands[i].action[sizeof(config->commands[i].action) - 1] = '\0';
  }
  for (size_t i = 0; i < config->key_binding_count; ++i) {
    config->key_bindings[i]
        .sequence[sizeof(config->key_bindings[i].sequence) - 1] = '\0';
    config->key_bindings[i].action[sizeof(config->key_bindings[i].action) - 1] =
        '\0';
  }
}

static void tui_refresh_palette_matches(ReplTui *tui);

static void tui_refresh_config(ReplTui *tui) {
  if (!tui->configure)
    return;
  ReplTuiConfig updated;
  pthread_mutex_lock(&tui->mutex);
  updated = tui->pending_config;
  pthread_mutex_unlock(&tui->mutex);
  tui->configure(tui->context, &updated);
  tui_normalize_config(&updated);
  pthread_mutex_lock(&tui->mutex);
  tui->pending_config = updated;
  tui->config_generation++;
  pthread_mutex_unlock(&tui->mutex);
}

static void tui_apply_pending_config(ReplTui *tui) {
  pthread_mutex_lock(&tui->mutex);
  if (tui->applied_config_generation == tui->config_generation) {
    pthread_mutex_unlock(&tui->mutex);
    return;
  }
  tui->config = tui->pending_config;
  tui->applied_config_generation = tui->config_generation;
  pthread_mutex_unlock(&tui->mutex);
  tui_build_style_sequences(tui);
  tui_refresh_palette_matches(tui);
  tui->output_dirty = true;
  tui->frame_dirty = true;
  tui->cursor_dirty = true;
  tui->last_status_ms = 0;
}

static bool tui_line_blank(const char *line) {
  const unsigned char *cursor = (const unsigned char *)line;
  while (*cursor == ' ' || *cursor == '\t')
    cursor++;
  return *cursor == '\0' || *cursor == ';';
}

static void tui_clear_accum(ReplTui *tui) {
  tui->accum_length = 0;
  tui->accum[0] = '\0';
  tui->multiline = false;
  tui->source_unit = false;
  tui_set_partial(tui, false);
}

static void tui_evaluate(ReplTui *tui, bool source_unit) {
  bool interrupted = false;
  tui_set_busy(tui, true);
  bool succeeded =
      tui->evaluate(tui->context, tui->accum, source_unit, &interrupted);
  tui_refresh_config(tui);
  fflush(stdout);
  fflush(stderr);
  if (interrupted) {
    clearerr(stdout);
    clearerr(stderr);
    tui_discard_pending_output(tui);
  }
  pthread_mutex_lock(&tui->mutex);
  tui->last_eval_ok = succeeded || interrupted;
  tui->worker_busy = false;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
  if (interrupted)
    tui_clear_accum(tui);
  else {
    tui->accum_length = 0;
    tui->accum[0] = '\0';
    tui->multiline = false;
    tui->source_unit = false;
    tui_set_partial(tui, false);
  }
}

static void tui_process_line(ReplTui *tui, const char *line) {
  if (!tui->source_unit && tui->accum_length == 0 &&
      strncmp(line, ";;;", 3) == 0 && strstr(line, "---"))
    tui->source_unit = true;

  bool blank = tui_line_blank(line);
  if (!tui->source_unit && !tui->multiline && blank) {
    tui_set_busy(tui, false);
    return;
  }

  size_t length = strlen(line);
  size_t separator = tui->accum_length ? 1 : 0;
  if (tui->accum_length + separator + length + 1 >= sizeof(tui->accum)) {
    fprintf(stderr, "REPL input exceeds %u bytes; form discarded.\n",
            (unsigned)(sizeof(tui->accum) - 1));
    tui_clear_accum(tui);
    tui_set_busy(tui, false);
    return;
  }
  if (separator)
    tui->accum[tui->accum_length++] = '\n';
  memcpy(tui->accum + tui->accum_length, line, length + 1);
  tui->accum_length += length;

  if (tui->source_unit) {
    tui_set_partial(tui, true);
    tui_set_busy(tui, false);
    return;
  }

  WispInputStatus input_status =
      wisp_classify_input(tui->accum, tui->multiline && blank);
  if (input_status == WISP_INPUT_INCOMPLETE) {
    tui->multiline = true;
    tui_set_partial(tui, true);
    tui_set_busy(tui, false);
    return;
  }

  tui->multiline = false;
  pthread_mutex_lock(&tui->mutex);
  bool stopping = tui->stop_worker;
  pthread_mutex_unlock(&tui->mutex);
  if (!stopping && tui->accum_length)
    tui_evaluate(tui, false);
  else {
    tui_clear_accum(tui);
    tui_set_busy(tui, false);
  }
}

static TuiEvent *tui_pop_event(ReplTui *tui, int timeout_ms, bool *timed_out,
                               bool *stopping) {
  TuiEvent *event = NULL;
  struct timespec deadline;
  tui_deadline(&deadline, timeout_ms);
  *timed_out = false;
  pthread_mutex_lock(&tui->mutex);
  while (!tui->queue_head && !tui->stop_worker) {
    int result =
        pthread_cond_timedwait(&tui->work_ready, &tui->mutex, &deadline);
    if (result == ETIMEDOUT) {
      *timed_out = true;
      break;
    }
  }
  *stopping = tui->stop_worker;
  if (tui->queue_head) {
    event = tui->queue_head;
    tui->queue_head = event->next;
    if (!tui->queue_head)
      tui->queue_tail = NULL;
    tui->queue_count--;
    event->next = NULL;
    if (!event->cancel)
      tui->worker_busy = true;
  }
  pthread_mutex_unlock(&tui->mutex);
  return event;
}

static void tui_process_cancel(ReplTui *tui) {
  tui_clear_accum(tui);
  tui_set_busy(tui, false);
}

static void *tui_worker_main(void *opaque) {
  ReplTui *tui = opaque;
  tui->initialize(tui->context);
  tui_refresh_config(tui);
  pthread_mutex_lock(&tui->mutex);
  tui->initialized = true;
  tui->worker_busy = false;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);

  for (;;) {
    pthread_mutex_lock(&tui->mutex);
    bool waiting_for_source = tui->source_unit;
    pthread_mutex_unlock(&tui->mutex);
    bool timed_out = false;
    bool stopping = false;
    TuiEvent *event = tui_pop_event(tui, waiting_for_source ? 140 : 400,
                                    &timed_out, &stopping);
    if (!event) {
      if (stopping)
        break;
      if (timed_out && waiting_for_source) {
        tui_evaluate(tui, true);
      } else if (timed_out && tui->idle) {
        tui->idle(tui->context);
      }
      continue;
    }

    if (event->cancel)
      tui_process_cancel(tui);
    else
      tui_process_line(tui, event->line ? event->line : "");
    free(event->line);
    free(event);
  }

  tui_clear_accum(tui);
  pthread_mutex_lock(&tui->mutex);
  tui->worker_busy = false;
  tui->worker_done = true;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
  return NULL;
}

static void tui_safe_copy(char *destination, size_t capacity,
                          const char *source) {
  if (!capacity)
    return;
  size_t used = 0;
  for (const unsigned char *cursor = (const unsigned char *)source;
       *cursor && used + 1 < capacity; ++cursor) {
    if (*cursor < 0x20 || *cursor == 0x7f)
      continue;
    destination[used++] = (char)*cursor;
  }
  destination[used] = '\0';
}

static void tui_read_os_name(char *result, size_t capacity) {
#if defined(__linux__)
  FILE *file = fopen("/etc/os-release", "r");
  if (file) {
    char line[256];
    bool found = false;
    while (fgets(line, sizeof(line), file)) {
      if (strncmp(line, "PRETTY_NAME=", 12) != 0)
        continue;
      char *value = line + 12;
      size_t length = strlen(value);
      while (length && (value[length - 1] == '\n' || value[length - 1] == '\r'))
        value[--length] = '\0';
      if (length >= 2 && value[0] == '"' && value[length - 1] == '"') {
        value[length - 1] = '\0';
        value++;
      }
      tui_safe_copy(result, capacity, value);
      found = true;
      break;
    }
    fclose(file);
    if (found && result[0])
      return;
  }
#endif
  struct utsname system_info;
  if (uname(&system_info) == 0)
    tui_safe_copy(result, capacity, system_info.sysname);
  else
    snprintf(result, capacity, "Unix");
}

static void tui_read_repo_status(char *branch, size_t branch_capacity,
                                 size_t *modified, size_t *staged,
                                 size_t *untracked, bool *available) {
  FILE *git = popen("git status --porcelain=v1 --branch 2>/dev/null", "r");
  *available = git != NULL;
  *modified = 0;
  *staged = 0;
  *untracked = 0;
  branch[0] = '\0';
  if (!git)
    return;
  char line[2048];
  while (fgets(line, sizeof(line), git)) {
    if (strncmp(line, "## ", 3) == 0) {
      char *name = line + 3;
      char *end = strstr(name, "...");
      if (!end)
        end = strpbrk(name, "\r\n");
      if (end)
        *end = '\0';
      if (strcmp(name, "HEAD (no branch)") == 0)
        name = "HEAD";
      tui_safe_copy(branch, branch_capacity, name);
      continue;
    }
    if (line[0] == '?' && line[1] == '?') {
      (*untracked)++;
      continue;
    }
    if (line[0] != ' ' && line[0] != '\0')
      (*staged)++;
    if (line[1] != ' ' && line[1] != '\0')
      (*modified)++;
  }
  pclose(git);
}

static void tui_refresh_metadata(ReplTui *tui) {
  char os_name[sizeof(tui->os_name)] = "";
  char cwd[sizeof(tui->cwd)] = "";
  char branch[sizeof(tui->branch)] = "";
  size_t modified = 0, staged = 0, untracked = 0;
  bool available = false;
  tui_read_os_name(os_name, sizeof(os_name));
  if (getcwd(cwd, sizeof(cwd))) {
    const char *home = getenv("HOME");
    if (home && *home && strncmp(cwd, home, strlen(home)) == 0 &&
        (cwd[strlen(home)] == '/' || cwd[strlen(home)] == '\0')) {
      char abbreviated[sizeof(cwd)];
      snprintf(abbreviated, sizeof(abbreviated), "~%s", cwd + strlen(home));
      snprintf(cwd, sizeof(cwd), "%s", abbreviated);
    }
  }
  tui_read_repo_status(branch, sizeof(branch), &modified, &staged, &untracked,
                       &available);
  pthread_mutex_lock(&tui->mutex);
  snprintf(tui->os_name, sizeof(tui->os_name), "%s", os_name);
  snprintf(tui->cwd, sizeof(tui->cwd), "%s", cwd);
  snprintf(tui->branch, sizeof(tui->branch), "%s", branch);
  tui->modified_count = modified;
  tui->staged_count = staged;
  tui->untracked_count = untracked;
  tui->git_available = available && branch[0] != '\0';
  tui->last_git_refresh_ms = tui_now_ms();
  pthread_mutex_unlock(&tui->mutex);
}

static void *tui_metadata_main(void *opaque) {
  ReplTui *tui = opaque;
  for (;;) {
    tui_refresh_metadata(tui);
    struct timespec deadline;
    tui_deadline(&deadline, 5000);
    pthread_mutex_lock(&tui->mutex);
    while (!tui->stop_metadata) {
      int result =
          pthread_cond_timedwait(&tui->metadata_ready, &tui->mutex, &deadline);
      if (result == ETIMEDOUT)
        break;
    }
    bool stop = tui->stop_metadata;
    pthread_mutex_unlock(&tui->mutex);
    if (stop)
      break;
  }
  return NULL;
}

static void tui_draw_banner(ReplTui *tui) {
  const char *cursor = tui_startup_banner;
  while (*cursor) {
    const char *newline = strchr(cursor, '\n');
    size_t length = newline ? (size_t)(newline - cursor) : strlen(cursor);
    tui_write_all(tui->terminal_fd, cursor, length);
    tui_write_all(tui->terminal_fd, "\r\n", 2);
    cursor += length + (newline ? 1 : 0);
  }
}

typedef struct {
  char bytes[8192];
  size_t length;
  bool failed;
} TuiRenderBuffer;

static void tui_config_set_style(ReplTuiConfig *config, ReplTuiStyle style,
                                 uint32_t foreground, uint32_t background,
                                 bool bold) {
  config->foreground[style] = foreground;
  config->background[style] = background;
  config->bold[style] = bold;
}

static void tui_config_add_command(ReplTuiConfig *config, const char *label,
                                   const char *action) {
  if (config->command_count >= REPL_TUI_COMMAND_LIMIT)
    return;
  ReplTuiCommand *command = &config->commands[config->command_count++];
  snprintf(command->label, sizeof(command->label), "%s", label);
  snprintf(command->action, sizeof(command->action), "%s", action);
}

static void tui_config_add_binding(ReplTuiConfig *config, const char *sequence,
                                   const char *action) {
  if (config->key_binding_count >= REPL_TUI_KEY_BINDING_LIMIT)
    return;
  ReplTuiKeyBinding *binding =
      &config->key_bindings[config->key_binding_count++];
  snprintf(binding->sequence, sizeof(binding->sequence), "%s", sequence);
  snprintf(binding->action, sizeof(binding->action), "%s", action);
}

static void tui_config_defaults(ReplTuiConfig *config) {
  memset(config, 0, sizeof(*config));
  tui_config_set_style(config, TUI_STYLE_DEFAULT, 0xBEBEC4, 0x1A191E, false);
  tui_config_set_style(config, TUI_STYLE_PROMPT, 0x9587DD, 0x1A191E, false);
  tui_config_set_style(config, TUI_STYLE_OUTPUT, 0xE6E6E8, 0x1A191E, false);
  tui_config_set_style(config, TUI_STYLE_STATUS, 0xE6E6E8, 0x1D1C21, false);
  tui_config_set_style(config, TUI_STYLE_STATUS_DIM, 0x615B75, 0x1D1C21, false);
  tui_config_set_style(config, TUI_STYLE_STATUS_TEXT, 0xBEBEC4, 0x1D1C21,
                       false);
  tui_config_set_style(config, TUI_STYLE_STATUS_ACCENT, 0x9587DD, 0x1D1C21,
                       true);
  tui_config_set_style(config, TUI_STYLE_STATUS_GOOD, 0x6DD797, 0x1D1C21, true);
  tui_config_set_style(config, TUI_STYLE_STATUS_GIT, 0x709688, 0x1D1C21, true);
  tui_config_set_style(config, TUI_STYLE_STATUS_WARNING, 0xEF6787, 0x45282F,
                       true);
  tui_config_set_style(config, TUI_STYLE_STATUS_ICON, 0xCEA2CA, 0x1D1C21,
                       false);
  tui_config_set_style(config, TUI_STYLE_MENU_BORDER, 0x5E5C70, 0x191A1B,
                       false);
  tui_config_set_style(config, TUI_STYLE_MENU_HEADER, 0x41B0F3, 0x2A2931, true);
  tui_config_set_style(config, TUI_STYLE_MENU_ITEM, 0xBEBEC4, 0x191A1B, false);
  tui_config_set_style(config, TUI_STYLE_MENU_SELECTED, 0x9587DD, 0x2B2638,
                       true);
  tui_config_set_style(config, TUI_STYLE_MENU_CHECKED, 0x65E6A7, 0x191A1B,
                       true);
  tui_config_add_command(config, "Open REPL settings", "@settings");
  tui_config_add_command(config, "Toggle activity spinner", "@menu-0");
  tui_config_add_command(config, "Toggle project status", "@menu-1");
  tui_config_add_command(config, "Toggle mouse support", "@menu-2");
  tui_config_add_command(config, "Toggle Nerd Font icons", "@menu-3");
  tui_config_add_command(config, "Clear transcript", "@clear-transcript");
  tui_config_add_command(config, "Switch to Readline", "@switch-readline");
  tui_config_add_command(config, "Quit REPL", "@quit");
  tui_config_add_binding(config, "M-x", "@palette-open");
  tui_config_add_binding(config, "<up>", "@palette-previous");
  tui_config_add_binding(config, "<down>", "@palette-next");
  tui_config_add_binding(config, "C-c C-l", "@clear-transcript");
  tui_config_add_binding(config, "C-c C-r", "@switch-readline");
  tui_config_add_binding(config, "C-c C-q", "@quit");
}

static void tui_build_style_sequences(ReplTui *tui) {
  for (int style = 0; style < TUI_STYLE_COUNT; ++style) {
    uint32_t foreground = tui->config.foreground[style] & 0xFFFFFFu;
    uint32_t background = tui->config.background[style] & 0xFFFFFFu;
    unsigned bold = tui->config.bold[style] ? 1u : 0u;
    snprintf(tui->style_sequences[style], sizeof(tui->style_sequences[style]),
             "\033[0;48;2;%u;%u;%u;%s38;2;%u;%u;%um",
             (background >> 16) & 0xFFu, (background >> 8) & 0xFFu,
             background & 0xFFu, bold ? "1;" : "", (foreground >> 16) & 0xFFu,
             (foreground >> 8) & 0xFFu, foreground & 0xFFu);
  }
}

static const char *tui_style_sequence(const ReplTui *tui, uint8_t style) {
  if (style >= TUI_STYLE_COUNT)
    return "\033[0m";
  return tui->style_sequences[style];
}

static bool tui_render_flush(ReplTui *tui, TuiRenderBuffer *buffer) {
  if (buffer->failed)
    return false;
  if (!buffer->length)
    return true;
  if (!tui_write_all(tui->terminal_fd, buffer->bytes, buffer->length)) {
    buffer->failed = true;
    return false;
  }
  buffer->length = 0;
  return true;
}

static bool tui_render_append(ReplTui *tui, TuiRenderBuffer *buffer,
                              const char *bytes, size_t length) {
  if (buffer->failed)
    return false;
  if (length > sizeof(buffer->bytes)) {
    buffer->failed = true;
    return false;
  }
  if (length > sizeof(buffer->bytes) - buffer->length &&
      !tui_render_flush(tui, buffer))
    return false;
  memcpy(buffer->bytes + buffer->length, bytes, length);
  buffer->length += length;
  return true;
}

static TuiCell *tui_frame_line(ReplTui *tui, int screen_row) {
  if (screen_row < tui->frame_top_row ||
      screen_row >= tui->frame_top_row + tui->frame_rows)
    return NULL;
  size_t row = (size_t)(screen_row - tui->frame_top_row);
  tui->dirty_rows[row] = 1;
  return tui->frame_cells + row * (size_t)tui->frame_columns;
}

static void tui_frame_fill_line(ReplTui *tui, int screen_row, uint8_t style) {
  TuiCell *line = tui_frame_line(tui, screen_row);
  if (line)
    tui_cells_fill(line, (size_t)tui->frame_columns, style);
}

static int tui_frame_put_text(TuiCell *line, int column, int limit,
                              const char *text, size_t length, uint8_t style) {
  size_t offset = 0;
  while (offset < length && column < limit) {
    size_t consumed = 1;
    uint32_t codepoint =
        tui_utf8_decode(text + offset, length - offset, &consumed);
    char encoded[4];
    size_t encoded_length = tui_utf8_encode(codepoint, encoded);
    int width = tui_codepoint_width(codepoint);
    if (!width) {
      if (column > 0) {
        TuiCell *previous = &line[column - 1];
        if (previous->width == 0 && column > 1)
          previous--;
        (void)tui_cell_append(previous, encoded, encoded_length);
      }
      offset += consumed;
      continue;
    }
    if (width > limit - column)
      break;
    TuiCell *cell = &line[column];
    tui_cell_set(cell, encoded, encoded_length, style, (uint8_t)width);
    if (width == 2) {
      TuiCell *continuation = cell + 1;
      continuation->glyph[0] = '\0';
      continuation->glyph_length = 0;
      continuation->style = style;
      continuation->width = 0;
    }
    column += width;
    offset += consumed;
  }
  return column;
}

static int tui_frame_put_literal(ReplTui *tui, TuiCell *line, int column,
                                 int limit, const char *text, uint8_t style) {
  (void)tui;
  return tui_frame_put_text(line, column, limit, text, strlen(text), style);
}

static void tui_frame_put_cell(ReplTui *tui, TuiCell *line, int column,
                               const char *text, uint8_t style) {
  if (column >= 0 && column < tui->frame_columns)
    (void)tui_frame_put_literal(tui, line, column, tui->frame_columns, text,
                                style);
}

static void tui_draw_window_contents(ReplTui *tui, TuiWindow *window) {
  if (!window)
    return;
  if (!tui_window_is_leaf(window)) {
    tui_draw_window_contents(tui, window->left);
    tui_draw_window_contents(tui, window->right);
    return;
  }
  if (window->width <= 0 || window->height <= 0 || window->x < 0 ||
      window->x >= tui->frame_columns)
    return;
  int width = window->width;
  if (width > tui->frame_columns - window->x)
    width = tui->frame_columns - window->x;
  int source_end =
      tui->output_row - tui->output_top + 1 - window->scroll_offset;
  if (source_end < 0)
    source_end = 0;
  if (source_end > tui->output_rows)
    source_end = tui->output_rows;
  int source_first = source_end - window->height;
  if (source_first < 0)
    source_first = 0;
  for (int row_index = 0; row_index < window->height; ++row_index) {
    int screen_row = tui->output_top + window->y + row_index;
    TuiCell *destination = tui_frame_line(tui, screen_row);
    if (!destination)
      continue;
    destination += window->x;
    tui_cells_fill(destination, (size_t)width, TUI_STYLE_OUTPUT);
    int source_row = source_first + row_index;
    if (source_row < source_first || source_row >= source_end)
      continue;
    const TuiCell *source =
        tui->output_cells + (size_t)source_row * (size_t)tui->frame_columns;
    memcpy(destination, source, (size_t)width * sizeof(*destination));
    if (width > 0 && destination[width - 1].width == 2)
      tui_cell_blank(&destination[width - 1], TUI_STYLE_OUTPUT);
    else if (width > 0 && destination[width - 1].width == 0) {
      if (width > 1)
        tui_cell_blank(&destination[width - 2], TUI_STYLE_OUTPUT);
      tui_cell_blank(&destination[width - 1], TUI_STYLE_OUTPUT);
    }
  }
}

static bool tui_cell_has_glyph(const TuiCell *cell, const char *glyph) {
  size_t length = strlen(glyph);
  return cell->glyph_length == length &&
         memcmp(cell->glyph, glyph, length) == 0;
}

static void tui_draw_window_dividers(ReplTui *tui, TuiWindow *window) {
  if (!window || tui_window_is_leaf(window))
    return;
  tui_draw_window_dividers(tui, window->left);
  tui_draw_window_dividers(tui, window->right);
  if (window->split_type == TUI_SPLIT_VERTICAL) {
    int column = window->x + window->left->width;
    for (int row_index = 0; row_index < window->height; ++row_index) {
      TuiCell *row =
          tui_frame_line(tui, tui->output_top + window->y + row_index);
      if (!row || column < 0 || column >= tui->frame_columns)
        continue;
      const char *glyph = tui_cell_has_glyph(&row[column], "─") ? "┼" : "│";
      tui_frame_put_cell(tui, row, column, glyph, TUI_STYLE_MENU_BORDER);
    }
  } else {
    int screen_row = tui->output_top + window->y + window->left->height;
    TuiCell *row = tui_frame_line(tui, screen_row);
    if (!row)
      return;
    int start = window->x < 0 ? 0 : window->x;
    int end = window->x + window->width;
    if (end > tui->frame_columns)
      end = tui->frame_columns;
    for (int column = start; column < end; ++column) {
      const char *glyph = tui_cell_has_glyph(&row[column], "│") ? "┼" : "─";
      tui_frame_put_cell(tui, row, column, glyph, TUI_STYLE_MENU_BORDER);
    }
  }
}

static bool tui_render_frame(ReplTui *tui) {
  TuiRenderBuffer buffer = {{0}, 0, false};
  uint8_t active_style = UINT8_MAX;
  bool changed = false;
  for (int row = 0; row < tui->frame_rows; ++row) {
    if (!tui->dirty_rows[row])
      continue;
    TuiCell *frame_line =
        tui->frame_cells + (size_t)row * (size_t)tui->frame_columns;
    TuiCell *presented_line =
        tui->presented_cells + (size_t)row * (size_t)tui->frame_columns;
    int column = 0;
    while (column < tui->frame_columns) {
      if (tui_cell_equal(&frame_line[column], &presented_line[column])) {
        column++;
        continue;
      }
      int start = column;
      int end = column + 1;
      if (start > 0 &&
          (frame_line[start].width == 0 || presented_line[start].width == 0))
        start--;
      while (end < tui->frame_columns &&
             !tui_cell_equal(&frame_line[end], &presented_line[end]))
        end++;

      char position[48];
      int position_length = snprintf(position, sizeof(position), "\033[%d;%dH",
                                     tui->frame_top_row + row, start + 1);
      if (position_length <= 0 ||
          !tui_render_append(tui, &buffer, position, (size_t)position_length))
        break;
      for (int index = start; index < end; ++index) {
        TuiCell *cell = &frame_line[index];
        if (cell->width == 0)
          continue;
        if (active_style != cell->style) {
          const char *sequence = tui_style_sequence(tui, cell->style);
          if (!tui_render_append(tui, &buffer, sequence, strlen(sequence)))
            break;
          active_style = cell->style;
        }
        if (!tui_render_append(tui, &buffer, cell->glyph, cell->glyph_length))
          break;
      }
      if (buffer.failed)
        break;
      memcpy(presented_line + start, frame_line + start,
             (size_t)(end - start) * sizeof(*presented_line));
      changed = true;
      column = end;
    }
    if (buffer.failed)
      break;
    tui->dirty_rows[row] = 0;
  }

  if (!buffer.failed && active_style != UINT8_MAX) {
    static const char reset[] = "\033[0m";
    (void)tui_render_append(tui, &buffer, reset, sizeof(reset) - 1);
  }
  if (!buffer.failed && (changed || tui->cursor_dirty)) {
    char cursor[64];
    int cursor_length = snprintf(cursor, sizeof(cursor), "\033[%d;%dH\033[?25h",
                                 tui->input_row, tui->cursor_column);
    if (cursor_length > 0)
      (void)tui_render_append(tui, &buffer, cursor, (size_t)cursor_length);
  }
  if (!buffer.failed)
    (void)tui_render_flush(tui, &buffer);
  if (buffer.failed) {
    memset(tui->presented_cells, 0xff,
           tui->frame_cell_count * sizeof(*tui->presented_cells));
    memset(tui->dirty_rows, 1,
           (size_t)tui->frame_rows * sizeof(*tui->dirty_rows));
    tui->frame_dirty = true;
    tui->cursor_dirty = true;
    return false;
  }
  tui->frame_dirty = false;
  tui->cursor_dirty = false;
  return true;
}

static void tui_draw(ReplTui *tui);
static void tui_draw_screen(ReplTui *tui);

static void tui_clear_output(ReplTui *tui) {
  tui_cells_fill(tui->output_cells, tui->output_cell_count, TUI_STYLE_OUTPUT);
  tui->output_row = tui->output_top;
  tui->output_column = 1;
  tui_window_reset_scroll(tui->window_root);
  tui->output_dirty = true;
  tui->frame_dirty = true;
  tui->cursor_dirty = true;
  tui_draw(tui);
}

static void tui_draw_status(ReplTui *tui) {
  bool busy, good, initialized, switching, show_context;
  size_t queued, modified, staged, untracked;
  uint64_t session_started;
  char os_name[sizeof(tui->os_name)];
  char cwd[sizeof(tui->cwd)];
  char branch[sizeof(tui->branch)];
  bool git_available;
  char notice[sizeof(tui->notice)];
  pthread_mutex_lock(&tui->mutex);
  busy = tui->worker_busy;
  good = tui->last_eval_ok;
  initialized = tui->initialized;
  switching = tui->switch_requested;
  queued = tui->queue_count;
  show_context = tui->show_context;
  modified = tui->modified_count;
  staged = tui->staged_count;
  untracked = tui->untracked_count;
  git_available = tui->git_available;
  snprintf(os_name, sizeof(os_name), "%s", tui->os_name);
  snprintf(cwd, sizeof(cwd), "%s", tui->cwd);
  snprintf(branch, sizeof(branch), "%s", tui->branch);
  snprintf(notice, sizeof(notice), "%s", tui->notice);
  session_started = tui->session_started_ms;
  pthread_mutex_unlock(&tui->mutex);

  static const char *spinner[] = {"⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧"};
  uint64_t now = tui_now_ms();
  uint64_t elapsed = now - session_started;
  char time_label[32];
  if (elapsed >= 60000)
    snprintf(time_label, sizeof(time_label), "%llum",
             (unsigned long long)(elapsed / 60000));
  else
    snprintf(time_label, sizeof(time_label), "%llus",
             (unsigned long long)(elapsed / 1000));
  TuiCell *row = tui_frame_line(tui, tui->status_row);
  if (!row)
    return;
  tui_cells_fill(row, (size_t)tui->frame_columns, TUI_STYLE_STATUS);
  const char *gear = tui->nerd_icons ? "" : "⚙";
  int settings_width =
      tui_text_width(gear, strlen(gear)) + tui_text_width(" 1", 2);
  int settings_start = tui->frame_columns - settings_width;
  int limit = settings_start - 2;
  if (limit < 1)
    limit = 1;
  int column = 0;

  const char *activity =
      busy && tui->show_spinner ? spinner[(now / 100) % 8] : " ";
  column = tui_frame_put_literal(tui, row, column, limit, activity,
                                 busy ? TUI_STYLE_STATUS_ACCENT
                                      : TUI_STYLE_STATUS_DIM);
  column =
      tui_frame_put_literal(tui, row, column, limit, " ", TUI_STYLE_STATUS);
  column = tui_frame_put_literal(tui, row, column, limit, time_label,
                                 TUI_STYLE_STATUS_DIM);
  column = tui_frame_put_literal(tui, row, column, limit, "  ·  ",
                                 TUI_STYLE_STATUS_DIM);
  if (!notice[0] && show_context && os_name[0]) {
    const char *arch_icon = tui->nerd_icons ? "" : "OS";
    column = tui_frame_put_literal(tui, row, column, limit, arch_icon,
                                   TUI_STYLE_STATUS_ICON);
    column =
        tui_frame_put_literal(tui, row, column, limit, " ", TUI_STYLE_STATUS);
    column = tui_frame_put_text(row, column, limit, os_name, strlen(os_name),
                                TUI_STYLE_STATUS_TEXT);
    column = tui_frame_put_literal(tui, row, column, limit, "  ·  ",
                                   TUI_STYLE_STATUS_DIM);
  }
  column = tui_frame_put_literal(tui, row, column, limit, "Monad",
                                 TUI_STYLE_STATUS_ACCENT);
  if (tui->window_count > 1) {
    char window_label[32];
    size_t selected =
        tui_window_selected_index(tui->window_root, tui->window_selected) + 1;
    snprintf(window_label, sizeof(window_label), "  ·  W%zu/%zu", selected,
             tui->window_count);
    column = tui_frame_put_literal(tui, row, column, limit, window_label,
                                   TUI_STYLE_STATUS_DIM);
  }
  if (notice[0]) {
    column = tui_frame_put_literal(tui, row, column, limit, "  ·  ",
                                   TUI_STYLE_STATUS_DIM);
    column = tui_frame_put_text(row, column, limit, notice, strlen(notice),
                                TUI_STYLE_STATUS_WARNING);
  } else if (queued) {
    char queued_text[48];
    snprintf(queued_text, sizeof(queued_text), "  ·  queued %zu", queued);
    column = tui_frame_put_text(row, column, limit, queued_text,
                                strlen(queued_text), TUI_STYLE_STATUS_WARNING);
  } else {
    column = tui_frame_put_literal(tui, row, column, limit, "  ·  ",
                                   TUI_STYLE_STATUS_DIM);
    if (cwd[0]) {
      const char *folder_icon = tui->nerd_icons ? "" : "dir";
      column = tui_frame_put_literal(tui, row, column, limit, folder_icon,
                                     TUI_STYLE_STATUS_ICON);
      column =
          tui_frame_put_literal(tui, row, column, limit, " ", TUI_STYLE_STATUS);
      column = tui_frame_put_text(row, column, limit, cwd, strlen(cwd),
                                  TUI_STYLE_STATUS_TEXT);
    }
    if (show_context && git_available) {
      const char *branch_icon = tui->nerd_icons ? "" : "git";
      column = tui_frame_put_literal(tui, row, column, limit, "  ·  ",
                                     TUI_STYLE_STATUS_DIM);
      column = tui_frame_put_literal(tui, row, column, limit, branch_icon,
                                     TUI_STYLE_STATUS_GIT);
      column =
          tui_frame_put_literal(tui, row, column, limit, " ", TUI_STYLE_STATUS);
      column = tui_frame_put_text(row, column, limit, branch, strlen(branch),
                                  TUI_STYLE_STATUS_GIT);
      char counts[96];
      snprintf(counts, sizeof(counts), " *%zu +%zu ?%zu", modified, staged,
               untracked);
      column = tui_frame_put_text(row, column, limit, counts, strlen(counts),
                                  TUI_STYLE_STATUS_DIM);
    }
  }
  if (!notice[0] && switching)
    column = tui_frame_put_literal(tui, row, column, limit,
                                   "  ·  switching to Readline",
                                   TUI_STYLE_STATUS_WARNING);
  if (!busy && !good && initialized)
    (void)tui_frame_put_literal(tui, row, column, limit, "  ·  error",
                                TUI_STYLE_STATUS_WARNING);

  tui->settings_column = settings_start + 1;
  (void)tui_frame_put_literal(tui, row, settings_start, tui->frame_columns,
                              gear, TUI_STYLE_STATUS_ICON);
  (void)tui_frame_put_literal(tui, row, settings_start + 1, tui->frame_columns,
                              " 1", TUI_STYLE_STATUS_ACCENT);
}

static void tui_draw_input(ReplTui *tui) {
  TuiCell *row = tui_frame_line(tui, tui->input_row);
  if (!row)
    return;
  tui_cells_fill(row, (size_t)tui->frame_columns, TUI_STYLE_DEFAULT);
  if (tui->palette_open) {
    static const char prompt[] = "M-x ";
    int prompt_width = tui_text_width(prompt, sizeof(prompt) - 1);
    (void)tui_frame_put_literal(tui, row, 0, tui->frame_columns, prompt,
                                TUI_STYLE_PROMPT);
    if (tui->palette_query_length)
      (void)tui_frame_put_text(row, prompt_width, tui->frame_columns,
                               tui->palette_query, tui->palette_query_length,
                               TUI_STYLE_DEFAULT);
    tui->cursor_column =
        prompt_width +
        tui_text_width(tui->palette_query, tui->palette_query_length) + 1;
    if (tui->cursor_column > tui->frame_columns)
      tui->cursor_column = tui->frame_columns;
    return;
  }

  const char *input = tui->input;
  size_t length = tui->input_length;
  size_t cursor = tui->input_cursor;
  bool multiline, switching;
  pthread_mutex_lock(&tui->mutex);
  multiline = tui->partial_form;
  switching = tui->switch_requested;
  pthread_mutex_unlock(&tui->mutex);

  const char *prompt =
      multiline ? "  … " : (tui->nerd_icons ? " Monad λ > " : "Monad λ > ");
  int prompt_width = tui_text_width(prompt, strlen(prompt));
  (void)tui_frame_put_literal(tui, row, 0, tui->frame_columns, prompt,
                              TUI_STYLE_PROMPT);
  int available = tui->frame_columns - prompt_width - 1;
  if (available < 1)
    available = 1;
  size_t start = 0;
  int cursor_width = tui_text_width(input, cursor);
  while (cursor_width >= available && start < cursor) {
    size_t next = tui_utf8_next(input, length, start);
    size_t consumed = next - start;
    uint32_t codepoint = tui_utf8_decode(input + start, consumed, &consumed);
    cursor_width -= tui_codepoint_width(codepoint);
    start = next;
  }
  size_t shown_end = start;
  int shown_width = 0;
  while (shown_end < length) {
    size_t next = tui_utf8_next(input, length, shown_end);
    size_t consumed = next - shown_end;
    uint32_t codepoint =
        tui_utf8_decode(input + shown_end, consumed, &consumed);
    int width = tui_codepoint_width(codepoint);
    if (shown_width + width > available)
      break;
    shown_width += width;
    shown_end = next;
  }
  if (shown_end > start)
    (void)tui_frame_put_text(row, prompt_width, tui->frame_columns,
                             input + start, shown_end - start,
                             TUI_STYLE_DEFAULT);
  int cursor_column =
      prompt_width + tui_text_width(input + start, cursor - start) + 1;
  if (switching)
    cursor_column = prompt_width + 1;
  tui->cursor_column = cursor_column;
}

static const char *tui_menu_item(ReplTui *tui, int item, char *buffer,
                                 size_t capacity) {
  switch (item) {
  case 0:
    snprintf(buffer, capacity, "[%c] Activity spinner",
             tui->show_spinner ? 'x' : ' ');
    break;
  case 1:
    snprintf(buffer, capacity, "[%c] Project status",
             tui->show_context ? 'x' : ' ');
    break;
  case 2:
    snprintf(buffer, capacity, "[%c] Mouse support",
             tui->mouse_enabled ? 'x' : ' ');
    break;
  case 3:
    snprintf(buffer, capacity, "[%c] Nerd Font icons",
             tui->nerd_icons ? 'x' : ' ');
    break;
  case 4:
    snprintf(buffer, capacity, "Clear transcript");
    break;
  default:
    snprintf(buffer, capacity, "Switch to Readline");
    break;
  }
  return buffer;
}

static unsigned char tui_ascii_lower(unsigned char character) {
  if (character >= 'A' && character <= 'Z')
    return (unsigned char)(character + ('a' - 'A'));
  return character;
}

static bool tui_palette_component_score(const char *candidate,
                                        const char *component,
                                        size_t component_length,
                                        int *score_out) {
  size_t candidate_length = strlen(candidate);
  size_t candidate_index = 0;
  size_t component_index = 0;
  size_t last_match = 0;
  int score = 0;
  int streak = 0;
  while (candidate_index < candidate_length &&
         component_index < component_length) {
    unsigned char current = (unsigned char)candidate[candidate_index];
    unsigned char wanted = (unsigned char)component[component_index];
    if (tui_ascii_lower(current) == tui_ascii_lower(wanted)) {
      score += 8;
      if (candidate_index == component_index)
        score += 8;
      if (candidate_index == 0 || candidate[candidate_index - 1] == '-' ||
          candidate[candidate_index - 1] == '_' ||
          candidate[candidate_index - 1] == '.' ||
          candidate[candidate_index - 1] == '/' ||
          candidate[candidate_index - 1] == ' ' ||
          candidate[candidate_index - 1] == ':')
        score += 12;
      if (component_index > 0 && candidate_index == last_match + 1) {
        streak++;
        score += 4 * streak;
      } else {
        streak = 0;
      }
      last_match = candidate_index;
      component_index++;
    } else {
      score--;
    }
    candidate_index++;
  }
  if (component_index != component_length)
    return false;
  score -= (int)(candidate_length / 12);
  *score_out = score;
  return true;
}

static bool tui_palette_command_score(const ReplTuiCommand *command,
                                      const char *query, int *score_out) {
  const char *component = query;
  int total = 0;
  while (*component) {
    while (*component == ' ' || *component == '\t' || *component == '\r' ||
           *component == '\n')
      component++;
    if (!*component)
      break;
    const char *end = component;
    while (*end && *end != ' ' && *end != '\t' && *end != '\r' && *end != '\n')
      end++;
    size_t component_length = (size_t)(end - component);
    int label_score = 0, action_score = 0;
    bool label_matches = tui_palette_component_score(
        command->label, component, component_length, &label_score);
    bool action_matches = tui_palette_component_score(
        command->action, component, component_length, &action_score);
    if (!label_matches && !action_matches)
      return false;
    total += label_matches && action_matches
                 ? (label_score > action_score ? label_score : action_score)
                 : (label_matches ? label_score : action_score);
    component = end;
  }
  *score_out = total;
  return true;
}

static void tui_refresh_palette_matches(ReplTui *tui) {
  tui->palette_match_count = 0;
  for (size_t command_index = 0; command_index < tui->config.command_count &&
                                 command_index < REPL_TUI_COMMAND_LIMIT;
       ++command_index) {
    int score = 0;
    if (!tui_palette_command_score(&tui->config.commands[command_index],
                                   tui->palette_query, &score))
      continue;
    size_t insertion = tui->palette_match_count;
    while (insertion > 0 && tui->palette_match_scores[insertion - 1] < score) {
      tui->palette_match_indices[insertion] =
          tui->palette_match_indices[insertion - 1];
      tui->palette_match_scores[insertion] =
          tui->palette_match_scores[insertion - 1];
      insertion--;
    }
    tui->palette_match_indices[insertion] = (int)command_index;
    tui->palette_match_scores[insertion] = score;
    tui->palette_match_count++;
  }
  if (tui->palette_selection >= (int)tui->palette_match_count)
    tui->palette_selection =
        tui->palette_match_count ? (int)tui->palette_match_count - 1 : 0;
}

static int tui_palette_match_count(const ReplTui *tui) {
  return (int)tui->palette_match_count;
}

static int tui_palette_command_index(const ReplTui *tui, int match_index) {
  if (match_index < 0 || (size_t)match_index >= tui->palette_match_count)
    return -1;
  return tui->palette_match_indices[match_index];
}

static void tui_set_palette_open(ReplTui *tui, bool open) {
  if (tui->palette_open == open)
    return;
  tui->palette_open = open;
  tui->palette_query[0] = '\0';
  tui->palette_query_length = 0;
  tui->palette_selection = 0;
  tui_refresh_palette_matches(tui);
  tui->key_prefix[0] = '\0';
  if (open) {
    tui->menu_open = false;
  }
  tui_update_layout(tui);
  tui->output_dirty = true;
  tui->frame_dirty = true;
  tui->cursor_dirty = true;
  tui->last_status_ms = 0;
}

static void tui_palette_move_selection(ReplTui *tui, int direction) {
  int count = tui_palette_match_count(tui);
  if (!count) {
    tui->palette_selection = 0;
    return;
  }
  if (direction < 0 && tui->palette_selection > 0)
    tui->palette_selection--;
  else if (direction > 0 && tui->palette_selection + 1 < count)
    tui->palette_selection++;
  tui->frame_dirty = true;
}

static void tui_palette_select_first(ReplTui *tui) {
  tui->palette_selection = 0;
  tui->frame_dirty = true;
}

static void tui_palette_select_last(ReplTui *tui) {
  int count = tui_palette_match_count(tui);
  tui->palette_selection = count > 0 ? count - 1 : 0;
  tui->frame_dirty = true;
}

static void tui_dispatch_action(ReplTui *tui, const char *action);
static void tui_interrupt_or_cancel(ReplTui *tui);

static const char *tui_key_binding_action(const ReplTui *tui,
                                          const char *sequence) {
  for (size_t i = tui->config.key_binding_count; i > 0; --i) {
    const ReplTuiKeyBinding *binding = &tui->config.key_bindings[i - 1];
    if (strcmp(binding->sequence, sequence) == 0)
      return binding->action;
  }
  return NULL;
}

static bool tui_key_sequence_has_prefix(const ReplTui *tui,
                                        const char *prefix) {
  size_t length = strlen(prefix);
  for (size_t i = 0; i < tui->config.key_binding_count; ++i) {
    const char *sequence = tui->config.key_bindings[i].sequence;
    if (strncmp(sequence, prefix, length) == 0 && sequence[length] == ' ')
      return true;
  }
  return false;
}

static void tui_handle_key_name(ReplTui *tui, const char *key) {
  if (!key || !*key)
    return;
  if (!tui->key_prefix[0] && strcmp(key, "C-c") == 0 && !tui->palette_open) {
    const char *action = tui_key_binding_action(tui, key);
    if (action)
      tui_dispatch_action(tui, action);
    else
      tui_interrupt_or_cancel(tui);
    return;
  }
  if (tui->key_prefix[0]) {
    char candidate[sizeof(tui->key_prefix)];
    int length =
        snprintf(candidate, sizeof(candidate), "%s %s", tui->key_prefix, key);
    if (length < 0 || (size_t)length >= sizeof(candidate)) {
      tui->key_prefix[0] = '\0';
      tui_set_notice(tui, "key sequence too long");
      return;
    }
    const char *action = tui_key_binding_action(tui, candidate);
    if (action) {
      tui->key_prefix[0] = '\0';
      tui_dispatch_action(tui, action);
      return;
    }
    if (tui_key_sequence_has_prefix(tui, candidate)) {
      snprintf(tui->key_prefix, sizeof(tui->key_prefix), "%s", candidate);
      tui->key_prefix_deadline_ms = tui_now_ms() + 600;
      tui_set_notice(tui, candidate);
      return;
    }
    bool cancel = strcmp(tui->key_prefix, "C-c") == 0;
    tui->key_prefix[0] = '\0';
    if (cancel) {
      tui_set_palette_open(tui, false);
      tui_interrupt_or_cancel(tui);
    } else {
      tui_set_notice(tui, "unbound key sequence");
    }
    return;
  }

  if (tui_key_sequence_has_prefix(tui, key)) {
    snprintf(tui->key_prefix, sizeof(tui->key_prefix), "%s", key);
    tui->key_prefix_deadline_ms = tui_now_ms() + 600;
    tui_set_notice(tui, key);
    return;
  }
  const char *action = tui_key_binding_action(tui, key);
  if (action) {
    tui_dispatch_action(tui, action);
  } else if (strcmp(key, "C-c") == 0) {
    tui_set_palette_open(tui, false);
    tui_interrupt_or_cancel(tui);
  }
}

static bool tui_key_name_from_byte(unsigned char value, char *key,
                                   size_t capacity) {
  if (!capacity)
    return false;
  if (value == '\r' || value == '\n')
    return snprintf(key, capacity, "RET") < (int)capacity;
  if (value == '\t')
    return snprintf(key, capacity, "TAB") < (int)capacity;
  if (value == 0x7f)
    return snprintf(key, capacity, "DEL") < (int)capacity;
  if (value > 0 && value <= 0x1a) {
    char letter = (char)('a' + value - 1);
    return snprintf(key, capacity, "C-%c", letter) < (int)capacity;
  }
  if (value >= 0x20 && value < 0x7f) {
    key[0] = (char)value;
    key[1] = '\0';
    return capacity >= 2;
  }
  return false;
}

static void tui_request_exit(ReplTui *tui);
static void tui_interrupt_or_cancel(ReplTui *tui);
static void tui_choose_menu_item(ReplTui *tui, int item);
static void tui_dispatch_action(ReplTui *tui, const char *action);
static void tui_request_switch(ReplTui *tui);
static bool tui_queue_event(ReplTui *tui, const char *line, bool cancel);

static void tui_execute_palette_command(ReplTui *tui) {
  int command_index = tui_palette_command_index(tui, tui->palette_selection);
  if (command_index < 0)
    return;
  ReplTuiCommand command = tui->config.commands[command_index];
  tui_set_palette_open(tui, false);
  tui_dispatch_action(tui, command.action);
}

static void tui_handle_palette_byte(ReplTui *tui, unsigned char value) {
  if (value == 0x04) {
    if (tui->palette_query_length == 0)
      tui_set_palette_open(tui, false);
  } else if (value == 0x07) {
    tui_set_palette_open(tui, false);
  } else if (value == 0x15) {
    tui->palette_query[0] = '\0';
    tui->palette_query_length = 0;
    tui->palette_selection = 0;
  } else if (value == 0x7f || value == 0x08) {
    if (tui->palette_query_length) {
      tui->palette_query_length--;
      tui->palette_query[tui->palette_query_length] = '\0';
      tui->palette_selection = 0;
    }
  } else if (value == '\t') {
    tui_palette_move_selection(tui, 1);
  } else if (value >= 0x20 && value < 0x7f &&
             tui->palette_query_length + 1 < sizeof(tui->palette_query)) {
    tui->palette_query[tui->palette_query_length++] = (char)value;
    tui->palette_query[tui->palette_query_length] = '\0';
    tui->palette_selection = 0;
  }
  tui_refresh_palette_matches(tui);
  tui->frame_dirty = true;
  tui->cursor_dirty = true;
}

static int tui_menu_top(const ReplTui *tui) {
  int height = TUI_MENU_ITEMS + 2;
  int top = tui->status_row - height;
  return top < 1 ? 1 : top;
}

static int tui_menu_width(const ReplTui *tui) {
  return tui->frame_columns < TUI_MENU_WIDTH ? tui->frame_columns
                                             : TUI_MENU_WIDTH;
}

static void tui_draw_menu(ReplTui *tui) {
  if (!tui->menu_open)
    return;
  int width = tui_menu_width(tui);
  int left = tui->frame_columns - width + 1;
  if (left < 1)
    left = 1;
  int top = tui_menu_top(tui);
  for (int line = 0; line < TUI_MENU_ITEMS + 2; ++line) {
    int y = top + line;
    if (y >= tui->status_row)
      break;
    TuiCell *row = tui_frame_line(tui, y);
    if (!row)
      continue;
    tui_cells_fill(row + left - 1, (size_t)width, TUI_STYLE_MENU_BORDER);
    if (line == 0) {
      tui_frame_put_cell(tui, row, left - 1, "┌", TUI_STYLE_MENU_HEADER);
      (void)tui_frame_put_literal(tui, row, left, left + width - 2, "─ ",
                                  TUI_STYLE_MENU_HEADER);
      const char *gear = tui->nerd_icons ? "" : "⚙";
      int column = tui_frame_put_literal(tui, row, left + 2, left + width - 1,
                                         gear, TUI_STYLE_MENU_HEADER);
      column = tui_frame_put_literal(tui, row, column, left + width - 1,
                                     " REPL settings ", TUI_STYLE_MENU_HEADER);
      while (column < left + width - 1)
        column = tui_frame_put_literal(tui, row, column, left + width - 1, "─",
                                       TUI_STYLE_MENU_BORDER);
      tui_frame_put_cell(tui, row, left + width - 2, "┐",
                         TUI_STYLE_MENU_HEADER);
    } else if (line == TUI_MENU_ITEMS + 1) {
      tui_frame_put_cell(tui, row, left - 1, "└", TUI_STYLE_MENU_BORDER);
      (void)tui_frame_put_literal(tui, row, left, left + width - 1,
                                  "────────────────────────────────────────",
                                  TUI_STYLE_MENU_BORDER);
      tui_frame_put_cell(tui, row, left + width - 2, "┘",
                         TUI_STYLE_MENU_BORDER);
    } else {
      char item[96];
      tui_menu_item(tui, line - 1, item, sizeof(item));
      uint8_t item_style = line - 1 == tui->menu_selection
                               ? TUI_STYLE_MENU_SELECTED
                               : TUI_STYLE_MENU_ITEM;
      tui_frame_put_cell(tui, row, left - 1, "│", TUI_STYLE_MENU_BORDER);
      int column = tui_frame_put_literal(tui, row, left, left + width - 2, item,
                                         item_style);
      while (column < left + width - 2)
        column = tui_frame_put_literal(tui, row, column, left + width - 2, " ",
                                       item_style);
      tui_frame_put_cell(tui, row, left + width - 2, "│",
                         TUI_STYLE_MENU_BORDER);
    }
  }
}

static void tui_draw_palette(ReplTui *tui) {
  if (!tui->palette_open)
    return;
  int available_rows = tui->status_row - tui->output_top;
  if (available_rows <= 0)
    return;
  int visible_rows = available_rows < TUI_PALETTE_VISIBLE_ROWS
                         ? available_rows
                         : TUI_PALETTE_VISIBLE_ROWS;
  int match_count = tui_palette_match_count(tui);
  int visible_matches = match_count < visible_rows ? match_count : visible_rows;
  int first_match = tui->palette_selection - visible_matches / 2;
  if (first_match < 0)
    first_match = 0;
  if (first_match > match_count - visible_matches)
    first_match = match_count - visible_matches;
  int match_index = first_match;
  int top = tui->status_row - visible_rows;
  for (int row_index = 0; row_index < visible_rows; ++row_index) {
    TuiCell *row = tui_frame_line(tui, top + row_index);
    if (!row)
      continue;
    tui_cells_fill(row, (size_t)tui->frame_columns, TUI_STYLE_MENU_BORDER);
    if (match_count == 0) {
      if (row_index == 0)
        (void)tui_frame_put_literal(tui, row, 2, tui->frame_columns,
                                    "No matching commands",
                                    TUI_STYLE_MENU_ITEM);
      continue;
    }
    if (row_index >= visible_matches)
      continue;
    int command_index = tui_palette_command_index(tui, match_index);
    if (command_index < 0)
      continue;
    bool selected = match_index == tui->palette_selection;
    uint8_t style = selected ? TUI_STYLE_MENU_SELECTED : TUI_STYLE_MENU_ITEM;
    tui_cells_fill(row, (size_t)tui->frame_columns, style);
    int column = tui_frame_put_literal(tui, row, 1, tui->frame_columns,
                                       selected ? "› " : "  ", style);
    const char *label = tui->config.commands[command_index].label;
    (void)tui_frame_put_text(row, column, tui->frame_columns, label,
                             strlen(label), style);
    match_index++;
  }
}

static void tui_draw(ReplTui *tui) {
  if (!tui->frame_cells || !tui->output_cells || !tui->presented_cells)
    return;
  uint64_t now = tui_now_ms();
  bool status_due = now - tui->last_status_ms >= TUI_TICK_INTERVAL_MS;
  bool menu_changed = tui->menu_open != tui->rendered_menu_open;
  if (!tui->frame_dirty && !tui->cursor_dirty && !status_due && !menu_changed)
    return;
  if (tui->output_dirty || tui->window_layout_dirty || menu_changed) {
    if (tui->window_root)
      tui_window_layout(tui->window_root, 0, 0, tui->frame_columns,
                        tui->output_rows);
    for (int row_index = 0; row_index < tui->output_rows; ++row_index)
      tui_frame_fill_line(tui, tui->output_top + row_index, TUI_STYLE_OUTPUT);
    tui_draw_window_contents(tui, tui->window_root);
    tui_draw_window_dividers(tui, tui->window_root);
    memset(tui->dirty_rows, 1,
           (size_t)tui->output_rows * sizeof(*tui->dirty_rows));
    tui->output_dirty = false;
    tui->window_layout_dirty = false;
    tui->rendered_menu_open = tui->menu_open;
  }
  if (tui->frame_dirty || menu_changed) {
    tui_frame_fill_line(tui, tui->input_row, TUI_STYLE_DEFAULT);
    tui_draw_input(tui);
  }
  if (status_due) {
    tui_frame_fill_line(tui, tui->status_row, TUI_STYLE_STATUS);
    tui_draw_status(tui);
    tui->last_status_ms = now;
  }
  if (tui->frame_dirty || menu_changed) {
    tui_draw_menu(tui);
    tui_draw_palette(tui);
  }
  (void)tui_render_frame(tui);
}

static void tui_draw_screen(ReplTui *tui) {
  int old_rows = tui->rows;
  int old_columns = tui->columns;
  int old_output_top = tui->output_top;
  int old_output_bottom = tui->output_bottom;
  int old_input_row = tui->input_row;
  int old_status_row = tui->status_row;
  tui_terminal_size(tui);
  if (!tui_resize_cells(tui)) {
    tui->rows = old_rows;
    tui->columns = old_columns;
    tui->output_top = old_output_top;
    tui->output_bottom = old_output_bottom;
    tui->input_row = old_input_row;
    tui->status_row = old_status_row;
    tui_set_notice(tui, "terminal is too large to render");
    tui->frame_dirty = true;
    return;
  }
  tui_write_all(tui->terminal_fd, "\033[2J\033[H", 7);
  if (tui->rows >= 14)
    tui_draw_banner(tui);
  tui_write_literal(tui->terminal_fd, "\033[r");
  memset(tui->presented_cells, 0xff,
         tui->frame_cell_count * sizeof(*tui->presented_cells));
  tui->output_dirty = true;
  tui->frame_dirty = true;
  tui->cursor_dirty = true;
  tui_draw(tui);
  tui->last_draw_ms = tui_now_ms();
}

static void tui_history_add(ReplTui *tui, const char *line) {
  if (!line || !*line)
    return;
  if (tui->history_count &&
      strcmp(tui->history[tui->history_count - 1], line) == 0)
    return;
  if (tui->history_count == TUI_HISTORY_LIMIT) {
    free(tui->history[0]);
    memmove(tui->history, tui->history + 1,
            sizeof(tui->history[0]) * (TUI_HISTORY_LIMIT - 1));
    tui->history_count--;
  }
  tui->history[tui->history_count] = strdup(line);
  if (tui->history[tui->history_count])
    tui->history_count++;
}

static void tui_clear_queue_locked(ReplTui *tui) {
  TuiEvent *event = tui->queue_head;
  while (event) {
    TuiEvent *next = event->next;
    free(event->line);
    free(event);
    event = next;
  }
  tui->queue_head = NULL;
  tui->queue_tail = NULL;
  tui->queue_count = 0;
}

static bool tui_queue_event(ReplTui *tui, const char *line, bool cancel) {
  TuiEvent *event = calloc(1, sizeof(*event));
  if (!event)
    return false;
  if (line) {
    event->line = strdup(line);
    if (!event->line) {
      free(event);
      return false;
    }
  }
  event->cancel = cancel;
  pthread_mutex_lock(&tui->mutex);
  if (tui->queue_count >= TUI_QUEUE_LIMIT || tui->stop_worker) {
    pthread_mutex_unlock(&tui->mutex);
    free(event->line);
    free(event);
    return false;
  }
  if (tui->queue_tail)
    tui->queue_tail->next = event;
  else
    tui->queue_head = event;
  tui->queue_tail = event;
  tui->queue_count++;
  tui->notice[0] = '\0';
  pthread_cond_signal(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
  return true;
}

static void tui_submit_input(ReplTui *tui) {
  char line[TUI_EDIT_CAP];
  size_t length = tui->input_length;
  memcpy(line, tui->input, length);
  line[length] = '\0';
  pthread_mutex_lock(&tui->mutex);
  bool switching = tui->switch_requested;
  pthread_mutex_unlock(&tui->mutex);
  if (switching)
    return;
  tui_log_text(tui, "Monad λ > ");
  tui_log_text(tui, line);
  tui_log_text(tui, "\n");
  tui_history_add(tui, line);
  if (!tui_queue_event(tui, line, false))
    tui_set_notice(tui, "input queue full");
  tui->input_length = 0;
  tui->input_cursor = 0;
  tui->input[0] = '\0';
  tui->history_cursor = -1;
}

static void tui_request_switch(ReplTui *tui) {
  pthread_mutex_lock(&tui->mutex);
  bool busy = tui->worker_busy;
  bool partial = tui->partial_form;
  bool pending = tui->queue_count != 0;
  pthread_mutex_unlock(&tui->mutex);
  if (tui->input_length || partial) {
    tui_set_notice(tui, "submit or cancel the current form first");
    return;
  }
  pthread_mutex_lock(&tui->mutex);
  tui->switch_requested = true;
  tui->notice[0] = '\0';
  if (!busy && !pending)
    tui->stop_worker = true;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
}

static void tui_choose_menu_item(ReplTui *tui, int item) {
  switch (item) {
  case 0:
    tui->show_spinner = !tui->show_spinner;
    break;
  case 1:
    tui->show_context = !tui->show_context;
    break;
  case 2:
    tui->mouse_enabled = !tui->mouse_enabled;
    tui_write_literal(tui->terminal_fd, tui->mouse_enabled
                                            ? "\033[?1000h\033[?1006h"
                                            : "\033[?1000l\033[?1006l");
    break;
  case 3:
    tui->nerd_icons = !tui->nerd_icons;
    break;
  case 4:
    tui_clear_output(tui);
    break;
  case 5:
    tui->menu_open = false;
    tui_request_switch(tui);
    break;
  }
}

static void tui_dispatch_action(ReplTui *tui, const char *action) {
  if (!action || !*action)
    return;
  if (action[0] != '@') {
    if (!tui_queue_event(tui, action, false))
      tui_set_notice(tui, "command queue full");
    return;
  }

  if (strcmp(action, "@palette-open") == 0) {
    tui_set_palette_open(tui, !tui->palette_open);
  } else if (strcmp(action, "@palette-next") == 0) {
    if (tui->palette_open)
      tui_palette_move_selection(tui, 1);
  } else if (strcmp(action, "@palette-previous") == 0) {
    if (tui->palette_open)
      tui_palette_move_selection(tui, -1);
  } else if (strcmp(action, "@palette-first") == 0) {
    if (tui->palette_open)
      tui_palette_select_first(tui);
  } else if (strcmp(action, "@palette-last") == 0) {
    if (tui->palette_open)
      tui_palette_select_last(tui);
  } else if (strcmp(action, "@settings") == 0) {
    tui_set_palette_open(tui, false);
    tui->menu_open = true;
    tui->menu_selection = 0;
    tui->frame_dirty = true;
  } else if (strncmp(action, "@menu-", 6) == 0 && action[6] >= '0' &&
             action[6] <= '5' && action[7] == '\0') {
    tui_set_palette_open(tui, false);
    tui_choose_menu_item(tui, action[6] - '0');
  } else if (strcmp(action, "@clear-transcript") == 0) {
    tui_clear_output(tui);
  } else if (strcmp(action, "@window-split-below") == 0) {
    if (!tui_window_split(tui, TUI_SPLIT_HORIZONTAL))
      tui_set_notice(tui, "window split failed (size or window limit)");
  } else if (strcmp(action, "@window-split-right") == 0) {
    if (!tui_window_split(tui, TUI_SPLIT_VERTICAL))
      tui_set_notice(tui, "window split failed (size or window limit)");
  } else if (strcmp(action, "@window-delete") == 0) {
    if (!tui_window_delete_selected(tui))
      tui_set_notice(tui, "cannot delete the only window");
  } else if (strcmp(action, "@window-delete-others") == 0) {
    tui_window_delete_others(tui);
  } else if (strcmp(action, "@window-other") == 0) {
    if (!tui_window_select_other(tui))
      tui_set_notice(tui, "no other window");
  } else if (strcmp(action, "@window-balance") == 0) {
    tui_window_balance(tui->window_root);
    tui_window_layout_changed(tui);
  } else if (strcmp(action, "@window-enlarge") == 0) {
    if (!tui_window_adjust_selected(tui, 1))
      tui_set_notice(tui, "selected window has no split sibling");
  } else if (strcmp(action, "@window-shrink") == 0) {
    if (!tui_window_adjust_selected(tui, -1))
      tui_set_notice(tui, "selected window has no split sibling");
  } else if (strcmp(action, "@window-scroll-up") == 0) {
    tui_window_scroll(tui, true);
  } else if (strcmp(action, "@window-scroll-down") == 0) {
    tui_window_scroll(tui, false);
  } else if (strcmp(action, "@switch-readline") == 0) {
    tui_set_palette_open(tui, false);
    tui_request_switch(tui);
  } else if (strcmp(action, "@quit") == 0) {
    tui_request_exit(tui);
  } else {
    tui_set_notice(tui, "unknown TUI action");
  }
}

static void tui_handle_mouse(ReplTui *tui, const char *sequence) {
  if (!tui->mouse_enabled)
    return;
  int button = 0, column = 0, row = 0;
  char final = sequence[strlen(sequence) - 1];
  if (final != 'M' ||
      sscanf(sequence + 3, "%d;%d;%d", &button, &column, &row) != 3)
    return;
  if (tui->menu_open) {
    if ((button & 64) || (button & 3) != 0)
      return;
    int item_row = row - tui_menu_top(tui) - 1;
    int width = tui_menu_width(tui);
    int left = tui->columns - width + 1;
    if (item_row >= 0 && item_row < TUI_MENU_ITEMS && column >= left &&
        column < left + width)
      tui_choose_menu_item(tui, item_row);
    else
      tui->menu_open = false;
    return;
  }
  if (tui->palette_open)
    return;
  if (button & 64) {
    if (row < tui->output_top || row > tui->output_bottom)
      return;
    TuiWindow *window =
        tui_window_at(tui->window_root, column - 1, row - tui->output_top);
    if (!window)
      return;
    tui->window_selected = window;
    tui->last_status_ms = 0;
    tui->frame_dirty = true;
    tui_window_scroll(tui, (button & 1) == 0);
    return;
  }
  if ((button & 3) != 0)
    return;
  if (row == tui->status_row && column >= tui->settings_column) {
    tui_set_palette_open(tui, false);
    tui->menu_open = true;
    tui->menu_selection = 0;
    return;
  }
  if (row >= tui->output_top && row <= tui->output_bottom) {
    TuiWindow *window =
        tui_window_at(tui->window_root, column - 1, row - tui->output_top);
    if (window && window != tui->window_selected) {
      tui->window_selected = window;
      tui->last_status_ms = 0;
      tui->frame_dirty = true;
    }
  }
}

static void tui_history_move(ReplTui *tui, int direction) {
  if (!tui->history_count)
    return;
  if (tui->history_cursor < 0) {
    if (direction > 0)
      return;
    snprintf(tui->history_draft, sizeof(tui->history_draft), "%s", tui->input);
    tui->history_cursor = (int)tui->history_count;
  }
  int next = tui->history_cursor + direction;
  if (next < 0)
    next = 0;
  if (next > (int)tui->history_count)
    next = (int)tui->history_count;
  tui->history_cursor = next;
  const char *source =
      next == (int)tui->history_count ? tui->history_draft : tui->history[next];
  snprintf(tui->input, sizeof(tui->input), "%s", source);
  tui->input_length = strlen(tui->input);
  tui->input_cursor = tui->input_length;
}

static void tui_interrupt_or_cancel(ReplTui *tui) {
  tui->input_length = 0;
  tui->input_cursor = 0;
  tui->input[0] = '\0';
  tui->history_cursor = -1;
  pthread_mutex_lock(&tui->mutex);
  bool busy = tui->worker_busy;
  bool initialized = tui->initialized;
  pthread_t worker = tui->worker;
  if (busy && initialized)
    tui->discard_output = true;
  if (!busy) {
    tui_clear_queue_locked(tui);
    tui->notice[0] = '\0';
  }
  pthread_mutex_unlock(&tui->mutex);
  if (busy && initialized) {
    (void)tcflush(tui->terminal_fd, TCOFLUSH);
    int result = pthread_kill(worker, SIGINT);
    if (result != 0) {
      pthread_mutex_lock(&tui->mutex);
      tui->discard_output = false;
      pthread_mutex_unlock(&tui->mutex);
      tui_set_notice(tui, "interrupt signal failed");
    }
  } else if (busy) {
    tui_set_notice(tui, "initializing");
  } else {
    (void)tui_queue_event(tui, NULL, true);
  }
}

static void tui_request_exit(ReplTui *tui) {
  pthread_mutex_lock(&tui->mutex);
  tui->exit_requested = true;
  tui->stop_worker = true;
  tui_clear_queue_locked(tui);
  bool busy = tui->worker_busy;
  bool initialized = tui->initialized;
  pthread_t worker = tui->worker;
  pthread_cond_broadcast(&tui->work_ready);
  pthread_mutex_unlock(&tui->mutex);
  if (busy && initialized) {
    (void)pthread_kill(worker, SIGINT);
  }
}

static void tui_insert_byte(ReplTui *tui, unsigned char value) {
  pthread_mutex_lock(&tui->mutex);
  bool switching = tui->switch_requested;
  pthread_mutex_unlock(&tui->mutex);
  if (switching || tui->input_length + 1 >= sizeof(tui->input))
    return;
  memmove(tui->input + tui->input_cursor + 1, tui->input + tui->input_cursor,
          tui->input_length - tui->input_cursor + 1);
  tui->input[tui->input_cursor++] = (char)value;
  tui->input_length++;
}

static void tui_delete_previous(ReplTui *tui) {
  if (!tui->input_cursor)
    return;
  size_t previous = tui_utf8_previous(tui->input, tui->input_cursor);
  memmove(tui->input + previous, tui->input + tui->input_cursor,
          tui->input_length - tui->input_cursor + 1);
  tui->input_length -= tui->input_cursor - previous;
  tui->input_cursor = previous;
}

static void tui_handle_escape(ReplTui *tui) {
  if (tui->escape_length == 2 &&
      (tui->escape[1] == 'x' || tui->escape[1] == 'X')) {
    tui_handle_key_name(tui, "M-x");
    return;
  }
  if (tui->escape_length == 2 &&
      (tui->escape[1] == 'v' || tui->escape[1] == 'V')) {
    tui_handle_key_name(tui, "M-v");
    return;
  }
  if (tui->escape_length == 1) {
    if (tui->palette_open)
      tui_set_palette_open(tui, false);
    else
      tui->menu_open = false;
    return;
  }
  if (tui->escape_length >= 4 && tui->escape[1] == '[' &&
      tui->escape[2] == '<' &&
      (tui->escape[tui->escape_length - 1] == 'M' ||
       tui->escape[tui->escape_length - 1] == 'm')) {
    tui->escape[tui->escape_length] = '\0';
    tui_handle_mouse(tui, tui->escape);
    return;
  }
  if (tui->escape[1] != '[')
    return;
  char final = tui->escape[tui->escape_length - 1];
  if (tui->palette_open) {
    if (final == 'A')
      tui_handle_key_name(tui, "<up>");
    else if (final == 'B')
      tui_handle_key_name(tui, "<down>");
    return;
  }
  if (tui->menu_open) {
    if (final == 'A' && tui->menu_selection > 0)
      tui->menu_selection--;
    else if (final == 'B' && tui->menu_selection + 1 < TUI_MENU_ITEMS)
      tui->menu_selection++;
    else if (final == 'M' || final == 'm')
      tui->menu_open = false;
    return;
  }
  if (final == 'D' && tui->input_cursor)
    tui->input_cursor = tui_utf8_previous(tui->input, tui->input_cursor);
  else if (final == 'C' && tui->input_cursor < tui->input_length)
    tui->input_cursor =
        tui_utf8_next(tui->input, tui->input_length, tui->input_cursor);
  else if (final == 'A')
    tui_history_move(tui, -1);
  else if (final == 'B')
    tui_history_move(tui, 1);
  else if (final == 'H' ||
           (tui->escape_length >= 4 && tui->escape[2] == '1' && final == '~'))
    tui->input_cursor = 0;
  else if (final == 'F' ||
           (tui->escape_length >= 4 && tui->escape[2] == '4' && final == '~'))
    tui->input_cursor = tui->input_length;
  else if (tui->escape_length >= 4 && tui->escape[2] == '3' && final == '~' &&
           tui->input_cursor < tui->input_length) {
    size_t next =
        tui_utf8_next(tui->input, tui->input_length, tui->input_cursor);
    memmove(tui->input + tui->input_cursor, tui->input + next,
            tui->input_length - next + 1);
    tui->input_length -= next - tui->input_cursor;
  }
}

static void tui_handle_byte(ReplTui *tui, unsigned char value) {
  if (tui->key_prefix[0]) {
    char key[8];
    bool key_valid = tui_key_name_from_byte(value, key, sizeof(key));
    if (strcmp(tui->key_prefix, "C-c") == 0) {
      char candidate[sizeof(tui->key_prefix)];
      int length = key_valid ? snprintf(candidate, sizeof(candidate), "%s %s",
                                        tui->key_prefix, key)
                             : -1;
      bool matched = length > 0 && (size_t)length < sizeof(candidate) &&
                     (tui_key_binding_action(tui, candidate) ||
                      tui_key_sequence_has_prefix(tui, candidate));
      if (matched) {
        tui_handle_key_name(tui, key);
        return;
      }
      tui->key_prefix[0] = '\0';
      tui_set_palette_open(tui, false);
      tui_interrupt_or_cancel(tui);
    } else {
      if (key_valid)
        tui_handle_key_name(tui, key);
      else {
        tui->key_prefix[0] = '\0';
        tui_set_notice(tui, "unrecognized key sequence");
      }
      return;
    }
  }
  if (tui->escape_length) {
    if (tui->escape_length + 1 >= sizeof(tui->escape)) {
      tui->escape_length = 0;
      return;
    }
    tui->escape[tui->escape_length++] = (char)value;
    if (tui->escape_length == 2 && value != '[' && value != 'O') {
      tui->escape[tui->escape_length] = '\0';
      tui_handle_escape(tui);
      tui->escape_length = 0;
      return;
    }
    if (tui->escape_length >= 3 && tui->escape[1] == '[') {
      if (tui->escape[2] == '<') {
        if (value == 'M' || value == 'm') {
          tui->escape[tui->escape_length] = '\0';
          tui_handle_escape(tui);
          tui->escape_length = 0;
        }
      } else if (value >= 0x40 && value <= 0x7e) {
        tui->escape[tui->escape_length] = '\0';
        tui_handle_escape(tui);
        tui->escape_length = 0;
      }
    } else if (tui->escape_length >= 3 && tui->escape[1] == 'O') {
      tui->escape[tui->escape_length] = '\0';
      tui_handle_escape(tui);
      tui->escape_length = 0;
    }
    return;
  }

  if (value > 0 && value <= 0x1a) {
    char key[8];
    if (tui_key_name_from_byte(value, key, sizeof(key)) &&
        (tui_key_binding_action(tui, key) ||
         tui_key_sequence_has_prefix(tui, key))) {
      tui_handle_key_name(tui, key);
      return;
    }
  }

  if (value == 0x1b) {
    tui->escape[0] = 0x1b;
    tui->escape_length = 1;
    tui->escape_deadline_ms = tui_now_ms() + 40;
  } else if (value == 0x03 || value == 0x0e || value == 0x10 || value == 0x16 ||
             value == 0x18) {
    char key[8];
    if (tui_key_name_from_byte(value, key, sizeof(key)))
      tui_handle_key_name(tui, key);
  } else if (value == '\r' || value == '\n') {
    if (tui->palette_open)
      tui_execute_palette_command(tui);
    else if (tui->menu_open)
      tui_choose_menu_item(tui, tui->menu_selection);
    else
      tui_submit_input(tui);
  } else if (tui->palette_open) {
    tui_handle_palette_byte(tui, value);
  } else if (value == 0x03) {
    tui_interrupt_or_cancel(tui);
  } else if (value == 0x04) {
    if (!tui->input_length)
      tui_request_exit(tui);
    else if (tui->input_cursor < tui->input_length) {
      size_t next =
          tui_utf8_next(tui->input, tui->input_length, tui->input_cursor);
      memmove(tui->input + tui->input_cursor, tui->input + next,
              tui->input_length - next + 1);
      tui->input_length -= next - tui->input_cursor;
    }
  } else if (value == 0x01) {
    tui->input_cursor = 0;
  } else if (value == 0x05) {
    tui->input_cursor = tui->input_length;
  } else if (value == 0x15) {
    tui->input_length = 0;
    tui->input_cursor = 0;
    tui->input[0] = '\0';
  } else if (value == 0x0c) {
    tui_clear_output(tui);
  } else if (value == 0x07) {
    tui->menu_open = true;
    tui->menu_selection = 0;
  } else if (value == 0x7f || value == 0x08) {
    tui_delete_previous(tui);
  } else if (value == '\t') {
    tui_insert_byte(tui, ' ');
    tui_insert_byte(tui, ' ');
  } else if (value >= 0x20) {
    tui_insert_byte(tui, value);
  }
}

static void tui_handle_input(ReplTui *tui) {
  unsigned char bytes[512];
  bool received_input = false;
  for (;;) {
    ssize_t count = read(STDIN_FILENO, bytes, sizeof(bytes));
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0)
      break;
    received_input = true;
    for (ssize_t i = 0; i < count; ++i)
      tui_handle_byte(tui, bytes[i]);
  }
  if (received_input) {
    tui->frame_dirty = true;
    tui->cursor_dirty = true;
  }
}

static size_t tui_drain_output(ReplTui *tui) {
  char buffer[8192];
  size_t drained = 0;
  pthread_mutex_lock(&tui->output_mutex);
  pthread_mutex_lock(&tui->mutex);
  bool discard = tui->discard_output;
  pthread_mutex_unlock(&tui->mutex);
  while (drained < TUI_OUTPUT_DRAIN_LIMIT) {
    ssize_t count = read(tui->output_fd, buffer, sizeof(buffer));
    if (count < 0 && errno == EINTR)
      continue;
    if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
      break;
    if (count <= 0)
      break;
    if (!discard)
      tui_log_bytes(tui, buffer, (size_t)count);
    drained += (size_t)count;
  }
  pthread_mutex_unlock(&tui->output_mutex);
  return drained;
}

static void tui_drain_output_all(ReplTui *tui) {
  while (tui_drain_output(tui) == TUI_OUTPUT_DRAIN_LIMIT) {
  }
}

static void tui_discard_pending_output(ReplTui *tui) {
  char buffer[8192];
  pthread_mutex_lock(&tui->output_mutex);
  for (;;) {
    ssize_t count = read(tui->output_fd, buffer, sizeof(buffer));
    if (count < 0 && errno == EINTR)
      continue;
    if (count <= 0)
      break;
  }
  pthread_mutex_lock(&tui->mutex);
  tui->discard_output = false;
  pthread_mutex_unlock(&tui->mutex);
  tui->ansi_state = 0;
  tui->utf8_pending_length = 0;
  tui->utf8_pending_expected = 0;
  pthread_mutex_unlock(&tui->output_mutex);
}

static bool tui_resize_if_needed(ReplTui *tui) {
  int rows, columns;
  tui_terminal_dimensions(tui, &rows, &columns);
  if (rows == tui->rows && columns == tui->columns)
    return false;
  tui_draw_screen(tui);
  return true;
}

static bool tui_switch_ready(ReplTui *tui) {
  pthread_mutex_lock(&tui->mutex);
  bool ready = tui->switch_requested && !tui->worker_busy &&
               tui->queue_count == 0 && !tui->partial_form;
  if (ready) {
    tui->stop_worker = true;
    pthread_cond_broadcast(&tui->work_ready);
  }
  pthread_mutex_unlock(&tui->mutex);
  return ready;
}

static void tui_event_loop(ReplTui *tui) {
  while (true) {
    tui_apply_pending_config(tui);
    uint64_t now = tui_now_ms();
    int timeout = TUI_TICK_INTERVAL_MS;
    if (tui->frame_dirty) {
      uint64_t next_frame = tui->last_draw_ms + TUI_RENDER_INTERVAL_MS;
      if (now >= next_frame) {
        timeout = 0;
      } else {
        uint64_t remaining = next_frame - now;
        if (remaining < (uint64_t)timeout)
          timeout = (int)remaining;
      }
    }
    struct pollfd descriptors[2] = {
        {.fd = STDIN_FILENO, .events = POLLIN | POLLHUP, .revents = 0},
        {.fd = tui->output_fd, .events = POLLIN | POLLHUP, .revents = 0}};
    int ready = poll(descriptors, 2, timeout);
    if (ready < 0 && errno != EINTR)
      tui_request_exit(tui);
    tui_apply_pending_config(tui);
    if (descriptors[0].revents & POLLIN)
      tui_handle_input(tui);
    if (descriptors[1].revents & (POLLIN | POLLHUP))
      (void)tui_drain_output(tui);
    if (descriptors[0].revents & POLLHUP)
      tui_request_exit(tui);
    now = tui_now_ms();
    if (tui->escape_length == 1 && now >= tui->escape_deadline_ms) {
      tui->escape_length = 0;
      if (tui->palette_open)
        tui_set_palette_open(tui, false);
      else
        tui->menu_open = false;
    }
    if (tui->key_prefix[0] && now >= tui->key_prefix_deadline_ms) {
      char prefix[sizeof(tui->key_prefix)];
      snprintf(prefix, sizeof(prefix), "%s", tui->key_prefix);
      tui->key_prefix[0] = '\0';
      const char *action = tui_key_binding_action(tui, prefix);
      if (action)
        tui_dispatch_action(tui, action);
      else if (strcmp(prefix, "C-c") == 0) {
        tui_set_palette_open(tui, false);
        tui_interrupt_or_cancel(tui);
      } else
        tui_set_notice(tui, "");
    }
    tui_resize_if_needed(tui);
    if (tui_switch_ready(tui))
      break;
    pthread_mutex_lock(&tui->mutex);
    bool done = tui->worker_done;
    bool exiting = tui->exit_requested;
    pthread_mutex_unlock(&tui->mutex);
    if (done || exiting)
      break;
    if (now - tui->last_draw_ms >= TUI_TICK_INTERVAL_MS ||
        (tui->frame_dirty &&
         now - tui->last_draw_ms >= TUI_RENDER_INTERVAL_MS)) {
      tui_draw(tui);
      tui->last_draw_ms = now;
    }
  }
}

static bool tui_enter_terminal(ReplTui *tui) {
  const char *terminal_path = ttyname(STDOUT_FILENO);
  if (terminal_path)
    tui->terminal_fd = open(terminal_path, O_WRONLY | O_NONBLOCK | O_NOCTTY);
  tui->saved_stdout = dup(STDOUT_FILENO);
  tui->saved_stderr = dup(STDERR_FILENO);
  if (tui->terminal_fd < 0 || tui->saved_stdout < 0 || tui->saved_stderr < 0)
    return false;
  int output_pipe[2];
  if (pipe(output_pipe) != 0)
    return false;
  tui->output_fd = output_pipe[0];
  int flags = fcntl(tui->output_fd, F_GETFL, 0);
  if (flags < 0 || fcntl(tui->output_fd, F_SETFL, flags | O_NONBLOCK) < 0) {
    int saved_errno = errno;
    close(output_pipe[0]);
    close(output_pipe[1]);
    tui->output_fd = -1;
    errno = saved_errno;
    return false;
  }
  fflush(stdout);
  fflush(stderr);
  if (dup2(output_pipe[1], STDOUT_FILENO) < 0) {
    close(output_pipe[1]);
    return false;
  }
  tui->streams_redirected = true;
  if (dup2(output_pipe[1], STDERR_FILENO) < 0) {
    close(output_pipe[1]);
    return false;
  }
  close(output_pipe[1]);
  if (tcgetattr(STDIN_FILENO, &tui->saved_termios) != 0)
    return false;
  tui->termios_saved = true;
  struct termios raw = tui->saved_termios;
  raw.c_iflag &= (tcflag_t) ~(IXON | ICRNL | BRKINT | INPCK | ISTRIP);
  raw.c_lflag &= (tcflag_t) ~(ECHO | ICANON | IEXTEN | ISIG);
  raw.c_cflag |= CS8;
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0)
    return false;
  tui->raw_active = true;
  const char *enter = "\033[?1049h\033[?25l\033[2J\033[?1000h\033[?1006h";
  tui->screen_active = true;
  if (!tui_write_all(tui->saved_stdout, enter, strlen(enter)))
    return false;
  return true;
}

static void tui_restore_terminal(ReplTui *tui) {
  if (tui->streams_redirected) {
    fflush(stdout);
    fflush(stderr);
    (void)dup2(tui->saved_stdout, STDOUT_FILENO);
    (void)dup2(tui->saved_stderr, STDERR_FILENO);
    tui->streams_redirected = false;
  }
  if (tui->screen_active) {
    const char *leave =
        "\033[?1000l\033[?1006l\033[r\033[0m\033[?25h\033[?1049l";
    tui_write_all(tui->saved_stdout, leave, strlen(leave));
    tui->screen_active = false;
  }
  if (tui->raw_active && tui->termios_saved) {
    (void)tcsetattr(STDIN_FILENO, TCSAFLUSH, &tui->saved_termios);
    tui->raw_active = false;
  }
  if (tui->output_fd >= 0) {
    close(tui->output_fd);
    tui->output_fd = -1;
  }
  if (tui->terminal_fd >= 0) {
    close(tui->terminal_fd);
    tui->terminal_fd = -1;
  }
  if (tui->saved_stdout >= 0) {
    close(tui->saved_stdout);
    tui->saved_stdout = -1;
  }
  if (tui->saved_stderr >= 0) {
    close(tui->saved_stderr);
    tui->saved_stderr = -1;
  }
}

static void tui_dispose(ReplTui *tui) {
  pthread_mutex_lock(&tui->mutex);
  tui->stop_metadata = true;
  pthread_cond_broadcast(&tui->metadata_ready);
  pthread_mutex_unlock(&tui->mutex);
  if (tui->metadata_started)
    pthread_join(tui->metadata_worker, NULL);
  for (size_t i = 0; i < tui->history_count; ++i)
    free(tui->history[i]);
  tui_clear_queue_locked(tui);
  tui_window_free_tree(tui->window_root);
  tui->window_root = NULL;
  tui->window_selected = NULL;
  tui->window_count = 0;
  free(tui->output_cells);
  free(tui->frame_cells);
  free(tui->presented_cells);
  free(tui->dirty_rows);
  tui->output_cells = NULL;
  tui->frame_cells = NULL;
  tui->presented_cells = NULL;
  tui->dirty_rows = NULL;
  pthread_cond_destroy(&tui->metadata_ready);
  pthread_cond_destroy(&tui->work_ready);
  pthread_mutex_destroy(&tui->output_mutex);
  pthread_mutex_destroy(&tui->mutex);
}

ReplTuiResult repl_tui_run(void *context, ReplTuiInitializeFn initialize,
                           ReplTuiEvaluateFn evaluate, ReplTuiIdleFn idle,
                           ReplTuiConfigureFn configure) {
  ReplTui tui = {0};
  tui.context = context;
  tui.initialize = initialize;
  tui.evaluate = evaluate;
  tui.idle = idle;
  tui.configure = configure;
  tui_config_defaults(&tui.config);
  tui.pending_config = tui.config;
  tui_build_style_sequences(&tui);
  tui.terminal_fd = -1;
  tui.saved_stdout = -1;
  tui.saved_stderr = -1;
  tui.output_fd = -1;
  tui.session_started_ms = tui_now_ms();
  tui.last_eval_ok = true;
  tui.show_spinner = true;
  tui.show_context = true;
  tui.mouse_enabled = true;
  const char *nerd_setting = getenv("MONAD_TUI_NERD_ICONS");
  tui.nerd_icons = !nerd_setting || strcmp(nerd_setting, "0") != 0;
  tui.history_cursor = -1;
  pthread_mutex_init(&tui.mutex, NULL);
  pthread_mutex_init(&tui.output_mutex, NULL);
  pthread_cond_init(&tui.work_ready, NULL);
  pthread_cond_init(&tui.metadata_ready, NULL);
  if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO) ||
      !tui_enter_terminal(&tui)) {
    tui_restore_terminal(&tui);
    pthread_cond_destroy(&tui.metadata_ready);
    pthread_cond_destroy(&tui.work_ready);
    pthread_mutex_destroy(&tui.output_mutex);
    pthread_mutex_destroy(&tui.mutex);
    return REPL_TUI_UNAVAILABLE;
  }

  tui_terminal_size(&tui);
  if (!tui_resize_cells(&tui)) {
    tui_restore_terminal(&tui);
    pthread_cond_destroy(&tui.metadata_ready);
    pthread_cond_destroy(&tui.work_ready);
    pthread_mutex_destroy(&tui.output_mutex);
    pthread_mutex_destroy(&tui.mutex);
    return REPL_TUI_UNAVAILABLE;
  }
  tui.window_root = tui_window_create(NULL);
  if (!tui.window_root) {
    tui_dispose(&tui);
    tui_restore_terminal(&tui);
    return REPL_TUI_UNAVAILABLE;
  }
  tui.window_selected = tui.window_root;
  tui.window_count = 1;
  tui_window_layout(tui.window_root, 0, 0, tui.columns, tui.output_rows);
  tui.window_layout_dirty = true;
  pthread_mutex_lock(&tui.mutex);
  tui.worker_busy = true;
  pthread_mutex_unlock(&tui.mutex);
  tui_draw_screen(&tui);
  if (pthread_create(&tui.metadata_worker, NULL, tui_metadata_main, &tui) == 0)
    tui.metadata_started = true;
  if (pthread_create(&tui.worker, NULL, tui_worker_main, &tui) != 0) {
    tui_dispose(&tui);
    tui_restore_terminal(&tui);
    return REPL_TUI_UNAVAILABLE;
  }
  tui.worker_started = true;
  tui_event_loop(&tui);
  pthread_mutex_lock(&tui.mutex);
  if (!tui.stop_worker) {
    tui.stop_worker = true;
    pthread_cond_broadcast(&tui.work_ready);
  }
  pthread_mutex_unlock(&tui.mutex);
  if (tui.worker_started)
    pthread_join(tui.worker, NULL);
  tui_drain_output_all(&tui);
  tui_draw(&tui);
  bool use_readline = tui.switch_requested && !tui.exit_requested;
  tui_dispose(&tui);
  tui_restore_terminal(&tui);
  return use_readline ? REPL_TUI_TO_READLINE : REPL_TUI_EXIT;
}

#endif
