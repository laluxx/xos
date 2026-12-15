# Cycle 02 — Caelestia launcher interaction and verified shortcut routing

## Scope and baseline

Incremental overlay on the supplied top-level `quickshell/` plus Cycle 01.
The nested `caelestia/` source, local edits, build products and Git history are
left byte-for-byte unchanged. This cycle does not replace the music wallpaper
or the current profile, theme, history or favourites.

The Caelestia checkout has local Git changes in these files:

- `config/LauncherConfig.qml`: action prefix changed from `>` to `/`.
- `modules/launcher/Content.qml`: Ctrl+n/p/g enabled independently of Vim mode.
- `config/GeneralConfig.qml`: terminal changed from foot to Kitty. The active
  launcher already uses Kitty for its explicit terminal command fallback.
- `config/BarConfig.qml`: workspace-window previews disabled; occupied
  workspace label changed to the same dot as the idle label. Retained as
  a reference for a later workspace/bar cycle, not blindly migrated here.

Other old launcher references: `modules/launcher/AppList.qml` (shared moving
highlight, list transitions); `Content.qml` (bottom search pill and clear
button); `components/controls/StyledScrollBar.qml` (drag, jump, wheel and
animated state); `modules/launcher/services/Apps.qml` (field qualifiers);
`config/LauncherConfig.qml` (600px width, 57px rows, 7 visible by default,
literal search, no dangerous actions).

The external `shell.json` read by Caelestia and the active user profile were
not present in the archive. This is a source-grounded port of the visible
preferences, not a claim to have migrated every effective setting.

## Install and exercise the shortcut

```sh
cp -a ~/.config/quickshell ~/.config/quickshell.before-cycle-02
tar -xzf quickshell-cycle-02.tar.gz -C ~/.config
cd ~/.config/quickshell
make check
qs -p "$PWD/shell.qml" ipc call shell reload
```

Once the existing instance has reloaded (do not launch another instance), run:

```sh
make doctor
make bind
```

`make doctor` is read-only and shows the state of the *top-level* shell IPC,
then the actual compositor entries for exact Super+X and Super+C. It reports
missing or conflicting bindings rather than inferring them from the presence
of the `GlobalShortcut` objects. `make bind` explicitly replaces the two
requested chords in the current Hyprland session using path-qualified IPC.
It probes the Lua provider first and falls back to legacy keyword commands
only if the Lua probe is unavailable. It then re-reads `hyprctl binds -j` and
checks the result. If a chord also occurs in a named submap, it refuses to
modify bindings to protect modal maps. The runtime installer does not edit
any persistent compositor configuration; a reload may restore old bindings.
A registered binding is not proof that a physical key press reached Qt.

For persistence, the original keys.tsv bridge remains intact. If your
external config consumes it, use the existing profile editor to remove any
conflicts. Otherwise add the two IPC commands to the actual keybind source,
or load the appropriate supplied fragment **after** your normal bindings.
For Lua, for a standard configuration path:

```lua
dofile(os.getenv("HOME") .. "/.config/quickshell/docs/hyprland-cycle2.lua")
```

For legacy hyprlang:

```ini
source = ~/.config/quickshell/docs/hyprland-cycle2.conf
```

If your config uses a custom XDG path or named submaps, adapt the fragment
rather than assuming the standard paths. The Lua fragment honours
`XDG_CONFIG_HOME`; the hyprlang example assumes `~/.config`.

The button at the bottom dock, Super tap, the native launcher shortcut,
bar-panel toggle and `panel apps` IPC now share `DynamicIsland.toggleApps()`.
The panel itself still expands from the top island, exactly where the dock
button opens it. The session shortcut still uses the existing confirmation
flow, not a direct logout command.

Read-only and interactive diagnostics:

```sh
qs -p "$PWD/shell.qml" ipc call panel state
qs -p "$PWD/shell.qml" ipc call panel apps
qs -p "$PWD/shell.qml" ipc call panel state
qs -p "$PWD/shell.qml" ipc call panel close
hyprctl binds -j
hyprctl globalshortcuts
```

`panel state` reports the actual open panel and launcher mode/query. A
missing live island now returns an error rather than reporting success.

## Launcher interaction

The search field moves to the bottom of the top island; it is a rounded
search pill with a clear button and the mode glyph. The result list uses
57px rows, larger icons and a single animated moving highlight. The old
600px panel width is adopted, and 7 rows is the default for new settings;
existing explicit result counts still win. The height calculation shares
these metrics with the service and clamps to the current output's available
height. The existing A–Z index, frecency, favourite icons, all current
launcher modes and adaptive theme remain in place.

- Ctrl+n/p: next/previous row, or vertical grid movement.
- Ctrl+f/b: next/previous row, or horizontal grid movement.
- Ctrl+g and Escape: dismiss. Enter activates once (no autorepeat).
- Tab/Shift+Tab: next/previous result, except emoji group navigation which
  retains its existing behavior. Ordinary left/right in text mode still
  edits the query.
- Mouse movement selects the hovered result; click activates that exact row.
  Scrolling under a stationary pointer should not change the keyboard
  selection. Actual pointer coordinates and moving-state are checked.
- Scroll wheel/touchpad over the list stays native to ListView. The separate
  rail supports wheel, track click-to-centre, thumb drag with a preserved grab
  offset, visible grab affordance, and animated opacity/width. When idle it
  fades to a faint thumb rather than disappearing entirely. It does not own
  keyboard focus or selection. The scrollbar is for the linear result list;
  the emoji grid retains its native scrolling.

Settings → Launcher → Results exposes always-visible scrollbar and two
independent Caelestia search compatibility toggles. `/` is accepted as a
second desk prefix if not explicitly assigned to another mode; existing `>`
and profile-specific prefixes continue to work. This is not a complete clone
of Caelestia's action engine (e.g. slash commands are not all direct aliases).
The following exact tokens followed by a space select application fields:

| Token | Search field |
|---|---|
| `@i ` | desktop ID |
| `@c ` | categories |
| `@d ` | description/comment |
| `@e ` | Exec string |
| `@w ` | startup WM class |
| `@g ` | generic name |
| `@k ` | keywords |
| `@t ` | terminal applications, searched by name |

Other `@` queries remain window searches under the default active profile.
An explicitly configured non-window `@` mode takes precedence over these
qualifiers. Field searches do not generate web or arbitrary shell command
fallbacks. Literal matching is retained; the active frecency ordering is
preserved rather than replacing it with Caelestia's SQLite frequency DB.

## Validation

`make check` runs Cycle 01 and Cycle 02 JavaScript tests, plus Python
metadata and mocked compositor-binding tests. `make lint` invokes your
locally installed qmllint on the changed core QML, separate from portable
checks. The delivery container has no Quickshell, qmllint or compositor;
visual/Wayland behavior and real Hyprland bind installation are **not**
verified there.

Local smoke test:

1. Open the dock launcher, close it, then press Super+X. Both must open the
   same top island. Press Super+X again to close. Test from an emoji/window
   mode to confirm it returns to the app list. Press Super+C to open the
   session menu; use Escape to leave without activating anything.
2. Scroll from top to bottom with wheel, touchpad, track click and thumb drag.
   Test very long and short lists; scrollbar must be at its endpoint at the
   last row, with no accidental application launch or selection change.
3. Use Ctrl+n/p/f/b, Tab/Shift+Tab, Ctrl+g, Escape and Enter. Type a query,
   scroll, type again and verify Enter activates the visibly selected row.
   Test the clear button, search keyboard focus, and native text editing.
4. Type `/`, `>`, `@firefox`, `@c Network`, `@t ` and other qualifiers. Check
   profile prefixes and hidden/empty result states. Verify emoji/clipboard,
   calculator and other existing modes have not regressed.
5. Test on each monitor at your actual scale and smaller screen heights.
   Check the Cycle 01 music wallpaper remains unchanged.
6. If anything fails, collect `make doctor`, `make lint`, and the recent
   Quickshell log (`qs -p "$PWD/shell.qml" log`), including any QML errors.

References for the compositor/IPC integration:
- https://wiki.hypr.land/configuring/core/binds/
- https://wiki.hypr.land/configuring/core/advanced-configuration/using-hyprctl/
- https://manpages.debian.org/unstable/quickshell/qs.1.en.html
