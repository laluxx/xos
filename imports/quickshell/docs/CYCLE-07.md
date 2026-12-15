# Cycle 07 — startup recovery and validation gate

The reported chain ends at `DynamicIsland.qml:530: PanelFocus is not a type`.
The reconstructed Cycle 06 release contains the file and its root qmldir
registration; the installed filesystem and live Quickshell type registry were
not available. The exact underlying cause is therefore not established.

The island now directly instantiates Qt Quick's built-in FocusScope. All
existing focus policy is retained in `SpatialNavigation.js`, shared with the
standalone `PanelFocus.qml` compatibility component. The policy rejects items
outside its scope, selects the actual focused leaf over a containing scope,
keeps clipped/disabled controls excluded, and invalidates stale deferred focus
requests. No panel visibility, session confirmation or wallpaper preferences
are changed. The nested Caelestia reference remains untouched.

## Install and recover

Apply on top of Cycle 06, from a terminal:

```sh
tar -xzf quickshell-cycle-07.tar.gz -C "$HOME/.config"
cd "$HOME/.config/quickshell"
make check
make verify-cycle
make verify-stack
```

`make check` runs a read-only cumulative installation audit, portable tests,
and isolated Qt Quick tests when a runner is available. `make verify-stack`
reports local changes as failures; ordinary preflight warns without rejecting
local edits. A missing earlier patch file is a failure even if the newest
manifest alone would pass. No user files are repaired automatically.

If the previous instance still accepts IPC, reload it:

```sh
qs -p "$PWD/shell.qml" ipc call shell reload
```

If there is no running instance, start the active root in the foreground:

```sh
qs -p "$PWD/shell.qml"
```

Do not start a second copy if one is already running. Use the existing service
manager if the shell is service-managed. On successful startup, run `make bind`
in another terminal if the requested Hyprland bindings need restoring.

## Native validation

```sh
make check-native
```

Requires a Qt 6 Quick Test runner (`QMLTESTRUNNER=/absolute/path/to/qmltestrunner`
can select it explicitly), plus qmllint. The isolated test uses actual Qt
items, focus and clipping with the offscreen software backend. The full
startup lint may report pre-existing import/tooling warnings, and is not a
substitute for Quickshell's native loading. The build environment does not have
Quickshell, qmllint or the Qt Quick Test runner. Native test results are not
claimed. Actual cold startup on the user's compositor is still the acceptance
gate. If it fails, send the complete new error chain rather than only its last
line. Do not launch multiple shell instances or reset profiles to work around
this error.

## Reproducibility

`docs/release-stack.json` inventories the final expected versions of all files
shipped by Cycles 01–07 except itself and the Cycle 07 manifest (self-reference).
Earlier manifests and files superseded by later overlays are covered. The
inventory is generated from actual archive member paths, and records normalized
mode and final SHA-256. This does not attest untouched baseline files or the
system dependency graph. The normal Cycle 07 manifest covers the inventory
itself and supports deterministic delta reconstruction.

The remaining visual/profile work is deliberately deferred until native
startup is confirmed. No further visual churn is introduced in this recovery
cycle.
