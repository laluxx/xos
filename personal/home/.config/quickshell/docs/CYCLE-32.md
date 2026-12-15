# Cycle 32 — Island utilities

A connected workspace inside the island: an interactive terminal, a lightweight
file browser/picker and a versioned changelog. The existing command runner remains
separate. No personal settings, compositor configuration or nested Caelestia
source is overwritten by this delta.

## What's new

### Terminal

- A real interactive PTY, owned by a singleton rather than a panel delegate.
- Demand-limited VT screen publication; hidden sessions continue without visual
  updates when Keep terminal alive is enabled.
- Resizable character grid, monospace font, theme cursor and keyboard input.
- Ctrl+Shift+W hides the panel; Ctrl+Shift+V pastes; Ctrl+C interrupts. Escape is
  sent to the terminal rather than closing it. End terminates the session.
- Session contents are held only in memory; the terminal is terminated on lock.
- Optional Python `pyte` dependency. The first version displays the text/cursor
  grid, not full terminal colors, scrollback, mouse protocol, IME or graphics.
  It advertises a conservative VT100 baseline. Use Kitty for full fidelity.

### Files

- Browse folders, edit the path, go home/up, filter, refresh, and toggle hidden
  entries. Directories sort first; the list is virtualized and bounded to 1,500
  results, with the total count shown.
- Open files via `xdg-open` or start a new island terminal in the displayed folder.
- Read-only browsing: no rename, delete, copy/move or filesystem mutation.
- Single outstanding asynchronous file/folder picker with an explicit ticket.
  Switching away or dismissing the panel cancels it; lock clears retained results.
  This is a same-user shell IPC API, **not** an XDG Desktop Portal replacement.

### Changelog

- Latest release first, historical cycle sidebar, headings and body text at
  distinct sizes, scrollable selectable Markdown, keyboard version navigation,
  theme-aware transitions and adjustable text size.
- `docs/CYCLE-NN.md` is the canonical release note. Each subsequent cycle must
  ship a file using this naming convention; the island discovers it automatically.
  No secondary changelog database or network fetch is necessary.

## System integration

All three panels use the existing island morph, destination geometry, focus
boundary and motion tokens. Opening from another panel morphs directly. Settings
live in **Island → Utilities**, and each new setting is discoverable in launcher
settings search. The desk-action launcher lists each utility. New GlobalShortcut
names: `islandTerminal`, `islandFiles`, `changelog`.

### Quick-open keys

| Shortcut | Panel |
| --- | --- |
| Super+Alt+T | Terminal |
| Super+Alt+F | Files |
| Super+Alt+L | Changelog |

Run `make bind-utilities-plan` first, then `make bind-utilities` while the shell
is running. Occupied or ambiguous chords are refused. These are opt-in runtime
Hyprland bindings, not automatic edits to your persistent compositor profile.
For persistence, use your own existing Hyprland binding configuration, e.g.
`bind = SUPER ALT, L, exec, qs -p ~/.config/quickshell/shell.qml ipc call panel open changelog`
(or the equivalent Lua binding / registered global shortcut). Repeat with T and F.

### IPC

```sh
qs -p "$PWD/shell.qml" ipc call panel open terminal
qs -p "$PWD/shell.qml" ipc call panel open files
qs -p "$PWD/shell.qml" ipc call panel open changelog
qs -p "$PWD/shell.qml" ipc call files pick my-request file "$HOME"
qs -p "$PWD/shell.qml" ipc call files result my-request
qs -p "$PWD/shell.qml" ipc call files cancel my-request
```

Picker modes: `file` or `directory`. Poll with a reasonable interval; response
states are `pending`, `selected` (includes absolute path), `cancelled`, or
`unknown`. A new request replaces the previous completed result. Use a fresh
unique ticket for each request. No private access boundary is added beyond the
shell's existing same-user IPC and session-lock policy.

## Reconstructed compatibility

The input archive omitted Cycle 29. Cycle 32 restores the missing timer service
contracts and provides independently reconstructed Pomodoro code and settings.
`CYCLE-29.md` documents the reconstruction; it is not the original release note.
The unavailable historical wallpaper and reload tools/tests remain reported by
preflight. Their exact contents cannot be recovered from the input archive.
The obsolete missing WallpaperDaemonSettings export has been removed so it no
longer breaks the tooling module graph. No wallpaper behavior is fabricated.

## Validation and installation

The delta is based on the exact supplied snapshot, including its local edits.
Verify the manifest against your own tree before copying. See the companion
Cycle 32 installation instructions. Portable tests exercise pure policies and
worker boundaries; native Qt/Wayland/Hyprland validation is a separate gate.
Install `python-pyte` in the Python environment used by Quickshell before opening
Terminal; missing dependencies are reported in the panel, not at shell startup.
