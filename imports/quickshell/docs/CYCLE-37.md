# Cycle 37 — Terminal Workspace & Contextual Sessions

The island terminal is now a named, searchable workspace with verified current-directory handoffs, shared reading controls and a substantially cheaper sparse-update rendering path.

## Highlights

- Named terminal sessions with accessible tabs, state indicators, inline rename and keyboard navigation.
- On-demand scrollback snapshots in the shared IslandReader, with search, selection, copy and explicit refresh.
- Terminal → Files uses the actual session shell working directory on Linux, validated when requested. No prompt parsing or guessed directory.
- The terminal's optional pyte dependencies are available through an isolated project-local installer.

## New features

- Rename sessions through the tab toolbar or Ctrl+Shift+R. Session names are ephemeral and bounded to 48 UTF-16 units.
- Open searchable scrollback with Ctrl+Shift+F. The reader uses the common text selection, clipboard and find interactions; return to the live viewport without restarting the PTY.
- Ctrl+Shift+O requests the current shell directory and opens Files only after a matching response is validated. The displayed cached path is explicitly labeled last verified.
- Desk launcher queries `terminal` and `terminal <name>` discover existing named sessions without recording their names or IDs as recent actions.
- Cursor shape is configurable: underline, block or bar. The block is translucent so it does not obscure terminal glyphs.

## Architecture

- `TerminalSession.js` validates ephemeral names, request identities, directories and bounded transcript payloads. The service owns pending requests, deadlines and one-use directory grants.
- Switching sessions, hiding the panel, ending sessions or locking invalidates pending transcript/directory requests and clears transient transcript state. Late responses cannot navigate a different panel or publish another session's transcript.
- The PTY worker implements explicit `history` and `cwd` request/reply messages, with bounded positive request IDs and visible-only replies. Directory resolution checks the Linux `/proc/<shell-pid>/cwd` symlink against the directory inode. It reports the session shell's cwd rather than the foreground process's cwd.
- Transcript capture walks newest-first over retained physical rows, preserving wide characters and bounding the result to 262,144 UTF-16 units. It does not mutate the viewport or consume history.
- `terminal_dependencies.py` provides a pinned, isolated fallback to system pyte. Startup only probes existing dependencies; it never performs an installation automatically.

## Motion and interaction

- Terminal session tabs reuse the existing theme, state layer, semantic motion and shared header. The selected tab scrolls into view when necessary.
- The history reader is loaded on demand and retains its instance during refresh where possible. PTY keyboard input is disabled while the reader or rename editor owns focus.
- Returning from Files restores the selected terminal session through the existing navigation context.

## Performance

- Frame projection caches immutable cell snapshots and row defaults. Unchanged rows reuse styled runs; mutable terminal rows, changed defaults, scrolling and resize remain covered by regression tests.
- `make bench-terminal` compares full projection with cached projection under the same 120-column, 40-row workload. Seven runs each, 200 frames with sparse changes: median 1,698.00 ms before versus 62.60 ms after, with 239 identical changed-row counts. This is a synthetic Python projection benchmark, not a native rendering or frame-latency claim.
- Bounded transcript generation on a synthetic 5,000-row history produced 262,144 UTF-16 units in a median 29.26 ms across seven runs. Snapshots are generated only on demand.

## Settings and shortcuts

- Island utilities → Terminal cursor shape, searchable from Settings and the launcher. Existing terminal size, font, session limit, history and rate settings remain unchanged.
- Ctrl+Shift+F: history snapshot / live terminal. Ctrl+F inside the reader: find. Ctrl+Shift+R: rename. Ctrl+Shift+O: verified directory handoff.
- Existing Ctrl+Shift+T, Ctrl+Shift+Left/Right, Shift+PageUp/PageDown and Ctrl+Shift+V shortcuts are preserved in the live terminal.
- `make terminal-deps` installs pyte 0.8.2 and wcwidth 0.9.5 into `.terminal-python` if system pyte is absent. The private directory is excluded from release archives. It was installed successfully on the development host.

## Bug fixes

- Replaced the launch-folder approximation with a fresh shell-directory request and a one-use capability.
- Closed sessions expose the retained final viewport with a clear limitation instead of pretending full scrollback remains available.
- Optional dependency failure remains structured; dependency-aware tests now exercise the private fallback without changing system Python.

## Validation

- Portable suite: 443 Node tests and 100 Python tests passed, with no skips after private dependency installation.
- Real PTY test exercises a temporary shell, directory changes, retained scrollback, hidden publication suppression, re-show and invalid requests. The focused terminal suite passes 11 Python and 7 JavaScript tests.
- Full native Qt suite: 113 passes, one inherited failure loading the Quickshell core plugin through `tst_contour.qml`. The new terminal session policy native harness passes.
- Focused Qt 6 navigation lint completes; existing unrelated warnings are not suppressed.

## Known limitations

- Scrollback is a snapshot of retained terminal cells, not an exact stdout transcript. Overwritten or cleared content, discarded history and soft-wrap metadata are not recoverable. Refresh may invalidate a selection when the underlying snapshot is replaced.
- Current-directory lookup is Linux-specific and reports the session shell process's cwd, not that of a foreground application or nested shell. It is revalidated on every handoff.
- Live cell selection, splits, advanced terminal mouse reporting, alternate-screen compatibility, URL/path activation and full IME behavior remain future work. Keep Kitty available for full terminal compatibility.
- No live shell reload or compositor-level rendering benchmark was performed. Six inherited Cycle 29 missing paths and 20 unrelated local inventory differences remain unresolved.

## Installation

Apply `quickshell-cycle-37.tar.gz` to the verified Cycle 36 baseline after reviewing before fingerprints and backing up local changes. Run `make terminal-deps` when system pyte is unavailable, then `make test-terminal`, `make verify-cycle` and `make preflight`. Do not reload until inherited preflight errors have been resolved. Preserve the nested Caelestia reference and personal settings.
