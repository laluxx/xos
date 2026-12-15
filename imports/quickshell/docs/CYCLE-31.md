# Cycle 31 — Live annotation overlay

Incremental release on top of Cycle 30. No modifications to the nested
Caelestia checkout, no font files bundled, no new mandatory runtime dependency.

## Installation

Stop the running shell, extract the delta into `~/.config`, then:

```sh
cd ~/.config/quickshell
make release-check
make check-native
qs -p "$PWD/shell.qml"
```

In another terminal, `make bind-annotation-plan` and `make bind-annotation`.
The installer refuses occupied Super+A, named submaps and ambiguous keycode
bindings. For a persistent Lua binding use your compositor's existing binding
configuration with `hl.bind("SUPER + A", hl.dsp.exec_cmd("qs -p ~/.config/quickshell/shell.qml ipc call panel annotation"), { description = "Quickshell · Annotation (direct IPC)" })` (resolve conflicts first). The runtime binding can be reset by a compositor reload.

`qs -p "$PWD/shell.qml" ipc call panel annotation` is the direct alternative.
The executable shortcut browser and desk-action launcher also know the action.

## Editing

- Super+A: open on focused output; close when editing; resume editing when in
  presentation mode. Drawings are retained in memory per output, for up to four
  outputs; a fifth output evicts the oldest retained output. Closing destroys
  the surface, not the document. Hot reload/restart discards documents.
- B pen, M highlighter, L line, A arrow, R rectangle, O ellipse, T text,
  E whole-object eraser, V select/move. Click to start text; Ctrl+Enter or
  Place text commits; Escape cancels. Shift constrains geometric tools.
- C opens a palette with presets, RGB sliders, hex input, width, opacity,
  streamline, pressure thinning and font size. Save defaults writes the
  brush settings to the current shell profile only on explicit request.
- [ / ] change width. Ctrl+Z undo, Ctrl+Shift+Z or Ctrl+Y redo. Delete deletes
  selection, Ctrl+Backspace clears the document (undoable). Right-click or
  Escape cancels a gesture. H/F1 help, Tab toolbar, P presentation mode.
- Ctrl+S writes the **transparent ink canvas only** (not the desktop or toolbar)
  to `$XDG_DATA_HOME/quickshell/annotations/annotation-<timestamp>.png` (default
  data home `~/.local/share`). Check the status message for success. Files are
  local and created only by explicit export.
- Escape or Ctrl+G closes after cancelling any active gesture/popup. Locking
  clears the in-memory drawings and capture activation closes the overlay.

## Excalifont

Excalifont is Excalidraw's official current hand-drawn font (OFL-1.1), successor
of Virgil. Official page: https://plus.excalidraw.com/excalifont .
Run `make annotation-font` once (optional Python fonttools and brotli).
If the CDN is unavailable, download from the official page and run
`python3 scripts/install_annotation_font.py --file /path/to/Excalifont-Regular.woff2`.
The installer checks the font family, converts to local TTF preserving name and
license tables, and writes atomically outside the configuration tree. No download
at shell startup. Close/reopen the annotation overlay to load the installed font.
The built-in fallback is the configured shell font. The development environment
could not retrieve the publisher's binary; no live font install claimed.

## Architecture and trade-offs

- One transparent Wayland overlay on the focused screen; no screenshots used
  for drawing. Exclusive keyboard while editing. Presentation mode removes the
  input region and drops the toolbar, palette and text editor; ink remains visible.
- The controller has no running timers. `Variants` creates a single surface only
  on demand. Toolbar, picker and help use bounded MotionScalar retargeting with
  the configured semantic enter role; outgoing widgets survive until a normal
  fade settles. Closing the entire overlay releases input and the canvas at once.
- Original brush implementation inspired by perfect-freehand's streamline and
  simulated pressure concepts; no dependency on its library. Time-based
  exponential filtering avoids event-count-dependent pressure and position
  response. Rounded connected disks/segments produce a variable-width stroke;
  one winding fill per stroke avoids alpha stacking inside the highlighter.
- New samples append incrementally; 32-point overlapping chunks give exact
  shared segment endpoints. Dirty rectangles and cached bounds cull unrelated
  objects and chunks; selection dragging translates the context rather than
  copying geometry on every movement. Full redraws on document transactions are
  intentional. Qt Canvas.Image can still upload a larger texture depending on
  its native backend. There is no claimed GPU speedup or native FPS measurement.
- History holds immutable object references, bounded by 64 undo entries and
  65,536 unique retained points per document. Up to 256 current objects and
  4,096 points per stroke; long strokes stop at the bound until release.
  Text is limited to 512 characters. No unbounded stroke history or idle clock.
- Simulated mouse pressure; true tablet-pressure and partial-pixel erasing are
  not included. This is an overlay, not an Excalidraw-compatible whiteboard file.

## Settings shortcut correction

`SettingsWindow.toggle()` uses a separate Lua operation from `open()` and
`openSetting()`. Resolve the exact PID/title client inside the compositor. If it
is mapped on the current normal workspace, dispatch close to that client.
Otherwise move it silently to the current normal workspace and focus it. When
closed, open normally. Explicit settings deep links and `settings summon`
remain open-only; `settings toggle` implements the new shortcut semantics.
Rapid repeat presses during a pending compositor operation are coalesced; no
blind second close or duplicate window is created. Special-workspace semantics
are not separately implemented; the active normal workspace is used.

## Profiling and acceptance

`make bench-annotation` compares full vs localized Canvas command generation in
one JS realm, not Qt paint or GPU timing. It also measures input append cost.
`make performance-status` now reports annotation active/mapped/passive flags,
object/point counts and paint counters without recording any drawing content.
Run `python3 scripts/profile_shell.py --seconds 15 --label annotation-idle`
with an open but settled canvas, then repeat while drawing and after closing.
The settled paint count should not grow absent actual redraw demand. After close,
`mapped` should be false; in presentation mode it should remain true but passive.
`make profile-reload` and all previous benchmarks remain supported.

Local acceptance: Super+A, draw a loop fast and slowly, test all tools, text
commit/cancel, undo/redo, move a large stroke, change brush defaults, rapid C/Tab
reversals, present and click through, Super+A resume, export PNG, close/reopen,
unplug active monitor, lock; test Super+, on same workspace and another workspace
and deep-link settings while already open. Confirm font loads when installed.

Native Quickshell/Qt/Wayland, live input regions, actual raster timing, visual
appearance and font download are not verified in the development container.
