# Cycle 01 — keyboard-first shell and Spotify backdrop

## Install

This is an incremental overlay rooted at `quickshell/`. Back up the active
configuration, then extract into its parent directory (usually `~/.config`).
The nested `caelestia/` checkout and build are intentionally untouched.

```sh
cp -a ~/.config/quickshell ~/.config/quickshell.before-cycle-01
tar -xzf quickshell-cycle-01.tar.gz -C ~/.config
cd ~/.config/quickshell
make check
make doctor
```

Reload the active top-level Quickshell instance using your normal launcher or
service. Do not start a second instance against the same settings file.

## Global shortcuts

`ShortcutService` now supplies `SUPER + X` for `Shell · Open the launcher` and
`SUPER + C` for `Session · Session menu` through the existing profile keys.tsv
bridge. Explicit stored profile overrides are retained. In Settings → Keys,
change those two entries if your profile already overrides them; resolve any
conflicts there rather than allowing two Hyprland actions to fire.

The external Hyprland configuration was not included in the supplied archive.
If the keys.tsv bridge is not connected to your configuration, bind the IPC
commands explicitly instead. Verify the instance first:

```sh
qs ipc call panel apps
qs ipc call panel toggle session
hyprctl binds
```

For legacy Hyprland configuration, the optional `docs/hyprland-cycle1.conf`
fragment removes only the two requested combinations before binding them.
For a Lua configuration, use your existing `hl.bind`/dispatcher convention
and bind the same two commands, removing conflicting X/C assignments first.
For other compositors, assign the same IPC commands to Super+X and Super+C
using their native shortcut configuration. This does not make the rest of
Impasto compositor-independent: it still imports Hyprland services.

## Keyboard navigation

Ctrl+n/p: next/previous row, or down/up in a grid.
Ctrl+f/b: right/left in grids and carousels; next/previous in linear launchers
and horizontal session menus; enter/back out of tray submenus. Connectivity
uses these keys for tabs. Settings uses the chords while its search field has
focus: n/p moves sections, f/b moves tabs. Media uses n/p for next/previous
track and f/b for seeking. Existing arrow, Enter and Escape behavior remains.
Only exact Ctrl chords are recognized. Text editors outside the explicitly
wired menu fields retain their editing behavior. Pointer-only context menus,
games in progress and other specialized panels are not globally remapped.

Session actions retain two-press confirmation where marked destructive;
selection changes disarm, and held Enter/number keys cannot confirm via repeat.

## Wallpaper

Settings → Appearance → Wallpaper → Music wallpaper. Enable the feature,
then tune blur, saturation, brightness and transition duration in the animated
section. The media island also offers a Music wallpaper toggle while Spotify
is available (or the feature is enabled and another player is visible).

The feature defaults off. Use artwork only where you have the appropriate
rights/permissions. It reads Spotify's MPRIS artwork metadata directly using
the existing media service, independently of the currently selected media
player. No Spotify Web API credentials, external downloads script or new
wallpaper process. Pausing holds the cover, stopping/disconnecting or a failed
image fades back to the base wallpaper. The base wallpaper and palette are
not replaced. Artwork is hidden while desktop editing raises the desktop
surface; it resumes afterwards. All outputs share the profile's settings.

Qt Quick MultiEffect renders half-size effect targets, with two slots per
instance for transitions. The newest URL supersedes pending requests; requests
arriving during a fade are coalesced until that fade completes. Qt's normal
image cache and network handling are used; no persistent artwork cache or
custom shader pipeline is introduced yet. No continuous position polling is
required. Theme motion scaling also governs transition duration.

## Validation

`make check` runs the Node tests for the actual JavaScript menu and artwork
policy helpers plus static wiring checks. It does not claim to compile QML.
The delivery environment lacks Quickshell, Qt QML runtime/linter and a Wayland
session. Run these local smoke checks after installation:

1. Open Super+X; type an application, select it with Ctrl+n/p, Enter; open an
   emoji launcher mode, then use Super+X to return to applications.
2. Open Super+C; navigate with all four chords, use Escape to dismiss. To test
   destructive confirmation without executing it, arm then move away or wait
   three seconds; never press Enter a second time on an action you don't want.
3. Open appearance, overview, tray, packages, notes and board; exercise their
   existing arrow movements and Ctrl equivalents. Test settings sidebar tabs.
4. Enable the wallpaper; change song, change album rapidly, pause, stop,
   disconnect/reconnect Spotify, test a failed or missing cover, and disable.
5. Test on all displays, including hotplug, different scale factors and desktop
   edit mode. Confirm that awww/mpvpaper remains visible when the effect is off.
6. Drag each slider, verify live wallpaper and preview, restart Quickshell and
   verify settings persist. Inspect the shell logs for QML binding warnings.

The runtime, GPU cost, compositor stacking with the user's existing wallpaper
daemons, and external shortcut integration remain to be verified locally.
