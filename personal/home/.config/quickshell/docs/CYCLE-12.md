# Cycle 12 — Universal search

The first of the five launcher-focused cycles. The active top-level Impasto
configuration remains authoritative; the nested Caelestia reference is not
changed. Existing mode prefixes and profile settings are retained. Universal
mode uses `?` unless that is already occupied by an existing mode; a different
free punctuation character is selected in that case. The actual prefix is
shown in Settings → Launcher → Results and the prefixes editor.

## Using the catalogue

* `Super+X`: existing open-only applications launcher; no change to the dock toggle.
* `Alt+U`: enter universal mode, retaining the current application search text.
* `?spotify`: apps, windows, settings, commands, workspaces and current media.
* `?settings: spotify blur`: exact setting destinations (74 in this release).
* `?settings: audio visualizer`: the existing desktop Spectrum settings.
* `?app: ~ffx`: opt-in subsequence fuzzy matching; default is literal multiword.
* `?ws: 3`: workspace candidates, including the existing overview's slots.
* `?clip: text`: explicit clipboard-only scope; respects history being disabled.
* `?recent:`: up to 40 recent public-object activation requests, in process memory.
* `Ctrl+S`: cycle sources with the same query and fuzzy state; the toolbar button
  does the same. `Ctrl+R` toggles recent scope. `Alt+N/P` jumps between contiguous
  source groups. Ctrl+K/Enter activate; Ctrl+Period opens contextual actions;
  Ctrl+G/Escape dismiss or return from context. Existing modes remain unchanged.

`Super+Shift+U` is an additional optional binding (`make bind-plan`, then
`make bind-more`). Occupied chords are skipped. The same action is registered in
 the executable shortcut browser. Direct IPC:

    qs -p ~/.config/quickshell/shell.qml ipc call panel search universal

The universal list reuses the launcher row geometry, scrollbar, highlight,
context actions and island size computation. A compact source toolbar shows
scope and result count. Group labels are on rows; separate animated section
headers are not yet implemented. Aggregate groups are capped at 8 by default
(configurable 2–24). Scoped results are capped at 256; the window candidate
input is capped at 1024 and clipboard candidate input at 256. Apps retain the
existing usage/alphabetical rank as the tie-break. Existing application launch
history is unchanged. Recent actions are session-only and record requests, not
confirmation of external execution. Window, clipboard, arbitrary command,
destructive one-shot action and track metadata are excluded from recent history.
No clipboard candidates are constructed in aggregate search. No new shell command
fallback is introduced into universal mode. Settings and controls use existing
service methods; workspace entries are revalidated before focus dispatch.

## Audio visualizer design note

The existing `CavaService`, `desktop/SpectrumBars.qml`, `spectrum.frag.qsb`,
`EdgeSpectrum.qml` and desktop inspector are the starting point for a future
four-edge visualizer. Currently the existing desktop spectrum is an individual
widget/edge arrangement, with bottom/left/right support. The requested default
perimeter (including top), synchronized corner geometry, shared presets, expanded
controls, audio response and rendering-budget tuning are not implemented in
this launcher-focused cycle. Spectrum settings are now easier to discover via
universal search. Future work should preserve one Cava subscription pipeline,
non-interactive wallpaper surfaces, existing desktop arrangements, and explicit
per-monitor ownership instead of starting a competing visualizer process.

## Installation and validation

Stop the old shell for recovery or while applying the delta. If the Cycle 11
installation is complete, verify the incremental manifest before extraction:

    tar -xOf /path/to/quickshell-cycle-12.tar.gz quickshell/docs/cycle-12-manifest.json > /tmp/qs12-manifest.json
    python3 scripts/cycle_delta.py --manifest /tmp/qs12-manifest.json --stage before

Alternatively use the provided cumulative installer in plan mode first, then
`--apply`. It restores missing files, recognizes older release fingerprints,
backs up changed files and refuses unrecognized local modifications.

    make check && make verify-cycle && make verify-stack
    make check-native
    make lint-universal

Start the shell explicitly (`qs -p "$PWD/shell.qml"`) or reload the existing
instance, but do not start a duplicate. Use `make bind` for Super+X/Super+C.

Native smoke matrix: open app mode and switch to universal with a query;
cycle scopes, switch back to apps, resize island, scroll and jump groups;
verify Ctrl+K, Ctrl+Period, pin/unpin, and repeated rapid query edits. Search for
an existing setting and activate it; verify hidden controls are not enabled
implicitly. Test a workspace, a live media title and a disabled clipboard source;
verify recent list excludes private content and that changing scope cannot
activate a stale contextual target. Verify optional Super+Shift+U only if free.

Portable Node and Python tests and archive verification were run. Qt Quick Test,
actual QML loading and native Wayland/Hyprland rendering were unavailable in the
build environment. No frame-rate or latency measurements are claimed.
