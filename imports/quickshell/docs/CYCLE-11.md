# Cycle 11 — Contextual actions, command catalogue and keyboard integration

## Install and recover

The original Caelestia tree is a reference, not an installation target. Use the
cumulative recovery overlay if any previous-cycle file is missing or startup has
failed. It is not a full standalone shell. Stop the old instance before applying.

```sh
python3 quickshell-install-11.py quickshell-recovery-11.tar.gz --root "$HOME/.config/quickshell"
# Review the plan first. Unknown local modifications are refused.
python3 quickshell-install-11.py quickshell-recovery-11.tar.gz --root "$HOME/.config/quickshell" --apply
cd ~/.config/quickshell
make check && make verify-cycle && make verify-stack
make check-native
qs -p "$PWD/shell.qml"
```

`make check-native` requires a Qt 6 Quick Test runner, qmllint and the local
Quickshell modules. If the native tools are unavailable, `make check` reports
that limitation. Start the shell in one terminal, then in another:

```sh
cd ~/.config/quickshell
make bind
qs -p "$PWD/shell.qml" ipc call panel launch
qs -p "$PWD/shell.qml" ipc call panel state
make bind-plan
make bind-more
```

`make bind` explicitly replaces only Super+X and Super+C. X now uses `panel launch`,
which opens the application launcher without toggling it shut. It clears a stale
context menu and marks a pending Super tap consumed. The dock button still toggles
the same island launcher. The native `panel apps` IPC and old toggle remain
compatible. The new `panel search <mode>` IPC opens a specific launcher mode.

The runtime bindings may be reset by Hyprland reload. To persist the requested
pair, load `docs/hyprland-cycle11.lua` after your own Lua bindings, or source the
legacy `.conf` fragment if using hyprlang. Inspect named submaps first. These
fragments do not automatically modify your external compositor configuration.

`make bind-plan` inspects sixteen proposed Super+Shift chords; `make bind-more`
only installs free chords and checks the compositor's returned inventory after
each change. Existing chords (including named submaps) are skipped. Code-based
bindings can alias symbolic keys; the installer declines extras conservatively
when it cannot resolve them. No extra bind is unbound. The plan and installer
require a running Hyprland instance and the exact top-level shell IPC.

| Super+Shift | Destination |
|---|---|
| A | Appearance |
| B | Task board |
| D | Desk/action catalogue |
| E | Emoji |
| F | Open windows search |
| I | Control centre |
| K | Key browser |
| M | Media player |
| N | Notes |
| O | Workspace overview |
| P | Palette |
| S | System statistics |
| T | Timer |
| V | Clipboard |
| W | Wi-Fi |
| Y | Calculator |

The key browser recognizes the explicit descriptions of these direct IPC binds.
No arbitrary Lua callback is reconstructed. Additional keybindings are opt-in and
runtime-only; the external compositor profile is not rewritten.

## Launcher interaction

`C-.` or right click opens the current result's contextual actions in the same
island surface; no second popup or grab is needed. `C-n/p/f/b` navigate the menu,
`C-k`/Enter activate, and `C-g`/Escape return to the original result. `Alt+1..9`
activate numbered actions. Stale or ambiguous identities cannot dispatch. Pinning
uses DockService; copy uses the existing clipboard service; clearing clipboard
history requires the confirmation guard in the launcher. Mode and panel actions
reuse the existing dispatch. Local shortcuts: Alt+A apps, Alt+D desk, Alt+W
windows, Alt+C clipboard, Alt+E emoji, Alt+T timer, Alt+M calculator. They do not
fire during input-method composition and are not global Emacs shortcuts.

The desk catalogue (`/` if the Caelestia alias is enabled, otherwise the configured
prefix) includes existing doors, launcher modes, additional island panels, live
quick controls and the music-wallpaper toggle. State and availability come from
ControlsService. Toggles stay in the launcher; their details can open the native
panel. `/settings` browses the 73 registered exact control destinations; append
words to narrow them. A normal desk search also includes matching destinations.
Explicit preferences and existing layout selections are not rewritten. The music
wallpaper toggle is available to the control-centre catalogue but not forced into
a customized layout.

## Native acceptance checks

- Verify `make bind` reports both requested chords and press Super+X repeatedly;
  it should stay on applications, while the dock button still toggles.
- Open a context menu, press Super+X, then verify ordinary app results and search
  focus. Repeat with clipboard, emoji, desk and window mode changes.
- Right click a result and navigate with C-n/p, C-k, C-g and Alt+1..9. Test
  switching search results during a database update and check stale entries.
- Toggle music wallpaper and focus mode from desk; check the live subtitle,
  persisted setting and corresponding desktop/control-centre state.
- Test `/settings music blur`; ensure a disabled music wallpaper exposes its
  existing enable control without automatically changing it.
- Test free and conflicting proposed global bindings; reload Hyprland and check
  runtime-only bindings are not mistaken for permanent ones.
- Native popup, focus, compositor timing and keyboard behavior require the real
  session. Portable source contracts and QtTest harness do not certify startup.
