# Cycle 33 — Terminal workspace

A terminal is a workspace, not a disposable panel. Cycle 33 develops the island terminal into a multi-session utility while preserving the existing shell's visual language and personal profile.

## Multiple sessions

- Open up to four sessions by default (configurable from one to six).
- Switch sessions without killing their PTYs. Only the selected, visible session publishes screen frames.
- Open a fresh session in the file browser's current directory, even if another terminal is running.
- Closing a tab ends its session; locking clears and stops every session. Sessions being stopped still count against the resource limit.

## Terminal rendering

- ANSI foreground and background colors, bold, italic, underline, strike-through and reverse video are represented as terminal cell runs. Default colors follow the shell theme.
- Scrollback is configurable from zero to 5,000 lines, effective for new sessions. Use the wheel or Shift+Page Up/Down. Input returns to the live screen.
- Screen updates carry changed rows only; unchanged rows keep their identity. Visibility changes and resizes reset the projection, and sequence gaps request a fresh frame.
- The terminal continues advertising VT100; applications that choose color output can display supported SGR styles. This is not a complete xterm or Kitty emulator. Complex script shaping, alternate-screen semantics, mouse reporting, IME and exact wide-glyph alignment require native follow-up.

## Keyboard and settings

| Binding | Action |
|---|---|
| Super+Alt+T | Open terminal (existing opt-in global binding) |
| Ctrl+Shift+T | New session |
| Ctrl+Shift+Left/Right | Previous/next session |
| Ctrl+Shift+W | Hide island terminal |
| Ctrl+Shift+V | Paste |
| Shift+Page Up/Down | Scrollback |
| Super+Alt+L | Open changelog (existing opt-in global binding) |

Settings → Island → Utilities: Maximum terminal sessions, Terminal scrollback, Terminal ANSI colors. Existing dimensions, font, publication rate and keep-alive preferences remain supported. Reducing the session limit does not kill existing sessions.

## Integration and motion

The changelog avoids redundant animations when selecting the current version and explicitly resets interrupted entrances. Reduced motion keeps the note fully visible. The release delta verifier discovers its default manifest from the release inventory instead of requiring a source edit for every cycle.

## Validation and remaining work

Portable tests cover row styling, wide-character cell accounting, delta identity, sequence gaps, history bounds and settings discovery. The optional real-pyte test is skipped if pyte is not installed. Native Qt, Hyprland and interactive PTY validation remain necessary. The six unavailable historical Cycle 29 files remain unresolved; no missing release entry is suppressed.

Next: develop file-manager operations and richer picker behavior, with explicit filesystem safety and integration tests.
