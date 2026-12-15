# Cycle 16 — desktop focus and launcher consolidation

## Install and verify

Stop the running shell before applying the incremental archive (on verified
Cycle 15) or use the cumulative recovery installer. Never extract the recovery
archive over an unknown edited installation. Run `make check`, `make
verify-cycle` and `make verify-stack`, then `make check-native` on the real Qt
installation. Start the top-level instance explicitly with `qs -p "$PWD/shell.qml"`.
Run `make bind` from another terminal to install the requested Super+X/C/D
bindings. The installer replaces only these three default-submap chords and
refuses changes when they also occur in named submaps. Runtime changes can be
lost on compositor reload; source `docs/hyprland-cycle16.lua` (or the legacy
`.conf` fragment) after the existing bindings, replacing earlier fragments.

## Desktop focus

`Super+D` or `qs -p "$PWD/shell.qml" ipc call panel desktop` toggles foreground
inspection of the desktop on the focused monitor (primary fallback). The same
action is accessible in the key browser and `/focus desktop` command. It uses
the existing raised desktop and backdrop surfaces; it does not change the
workspace, move/minimize clients, enable widget editing, or persist focus mode.
It keeps the music artwork and current widgets. In the foreground the visible
artwork and input region are restricted to the desktop board; the existing
reserved bar/dock bands are not intentionally covered. If conventional wallpaper
loading fails a solid backdrop is used. Escape/C-g, opening an island panel,
losing the focus grab, changing workspace/monitor, opening a new window, capture,
lock and unplugging the raised monitor leave desktop focus. Editing and capture
are mutually exclusive with entering focus. Actual layer order and focus-grab
behavior depend on the compositor and must be tested in the native session.
This is not a universal show-desktop protocol or a change to window layout.

## Launcher preferences

Settings > Launcher > Results: width 480–800 logical px, density Compact /
Normal / Roomy. Normal retains 57 px rows, 38 px icons and 4 px spacing. The
same metrics are consumed by island sizing and list delegates; icon decode
requests use the actual output's device pixel ratio, bounded to 1–4. Inspector
width never requests less than the ordinary launcher width. Settings search
IDs: `launcher-width`, `launcher-density`, `launcher-keep-recent`.

Opt-in `Remember recent public actions` is machine-local and excluded from
profiles. It stores at most 40 canonical public identities in the existing
launcher-history.json, not entire rows, query text, window titles, clipboard,
notifications, current track or shell command contents. History is session-only
by default; switching persistence off removes its stored IDs while retaining
session history. Clear removes both session and stored recent IDs, not the
separate historical application launch counts. Only currently resolvable IDs
appear in search. No native file adapter timing was verified in the container.

Universal search shares a prepared query and lazily normalizes metadata; the
previous scoring policy is covered by an oracle comparison. `make bench-launcher`
reports synthetic 10,000-row scoring p50/p95 versus per-result query preparation.
This is not a rendering or input latency benchmark.

## Native acceptance checks

- Start the shell without missing files or types. `make check-native` includes
  isolated policy tests and focused lint, not full compositor startup.
- From a tiled and a fullscreen window, press Super+D. Verify the desktop shows
  without editing grid, window relocation or minimize; press again to return.
- Check Ctrl+G, Escape, Super+X, workspace switches, lock and capture release it.
- On multiple monitors, ensure only the focused board is revealed and unplugging
  it releases focus. Verify dock and bar remain accessible and layering works
  with the selected autohide/zen options. Check default wallpaper, unavailable
  wallpaper and live Spotify artwork.
- Check width/density at small and large outputs, fractional scaling, context
  menus, search and inspector. Try repeated rapid changes and reduced motion.
- Enable history persistence, activate a public action, reload, then C-r.
  Search private sources, verify no private entries are persisted, disable and
  clear history; reload again. Existing frequency counts must remain intact.

Native Qt/Quickshell/Wayland execution was unavailable during this release.
