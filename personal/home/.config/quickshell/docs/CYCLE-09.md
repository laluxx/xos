# Cycle 09 — integrated feedback, settings discoverability and motion

Apply only after Cycle 08. Back up the active tree first. The nested `caelestia/`
reference and profile data are not part of this delta.

## Hot reloads

The root handles Quickshell's documented `reloadCompleted` / `reloadFailed`
signals and calls `inhibitReloadPopup()` synchronously only if the live island
accepts the status. No global environment override is used: if there is no
live island, or the shell is locked, the built-in notification remains a
fallback. An initial broken installation cannot present its own failure. The
first upgrade may still show a legacy popup. Failure details go to the log.
A success dwells for 2.6 s, a failure for 5 s. Panels and application
notifications outrank reload feedback; a pending status expires after 30 s or
when island ownership changes. New reloads replace older ones. No fake reload
completion from Component.onCompleted or a timer.

## Dock and bar

The launcher button follows the authoritative island state (including Super+X
and IPC), receives accent feedback, suppresses its hover tooltip while the
launcher is open and releases magnification. Grouped/spread/one-island style
placements use animated bounded weights instead of switching x coordinates in
one frame. The band width and opacity follow the same style weights; existing
per-frame island geometry remains authoritative. Bezel/notch compositor
geometry and layer-surface changes are not fully interpolated. This is not a
cross-surface shared-element animation.

## Settings

Ctrl+L focuses search, Ctrl+N/P moves results, Ctrl+K or Enter opens a result,
Ctrl+G clears search (or closes settings when empty); click to open. Search
matches translated labels, English keywords, page names and tabs. 73 exact
control anchors are registered. Other settings are discoverable by page/tab;
this is not yet an exhaustive index of every individual control. Hidden
Spotify controls reveal the enable row, never enable the feature themselves.
A single temporary outline marks the destination, and scrolling is interruptible
by user input. Two shared scrollbar instances replace bespoke scroll behavior.
Disabled controls remain disabled. Esc no longer erases a live text preference.

IPC: `qs -p "$PWD/shell.qml" ipc call settings open music-blur` (request
accepted, not a guarantee that a conditionally hidden control became visible).

All settings QML files were scanned for animation callsites. Page entrances
are coalesced across Loader/tab changes and begin on the destination; size
reveals use geometry, preview selection uses selection, and appearance effects
use the appropriate bounded semantic role. Existing user-defined motion and
visual presets remain authoritative. No broad animation is added to every
layout property, which would continually retarget during live slider edits.

## Local acceptance

```sh
python3 scripts/cycle_delta.py --stage before  # run with the new manifest against the pre-patch tree
make check && make verify-cycle && make verify-stack
make check-native
make lint-settings
```

Run `qs -p "$PWD/shell.qml" ipc call shell reload` from a running instance;
otherwise start `qs -p "$PWD/shell.qml"` in the foreground. After startup,
`make bind` restores the requested runtime shortcuts if necessary.

Smoke test: valid reload, deliberate failure in an isolated copy (not the live
configuration), repeated reloads, reload while launcher is open, dock button
and Super+X, style switching and rapid reversals, reduced motion, high DPI,
settings Ctrl+L/C-n/C-p/C-k, wheel/rail during reveal, Spotify disabled fallback,
unknown IPC ID, multi-output focus, and all settings tabs. No native run or GPU
benchmark has been performed in the build environment. QtTest is a separate
native gate; portable tests do not certify Quickshell loading.

References:
- https://quickshell.org/docs/v0.3.2/types/Quickshell/Quickshell/
- Local Caelestia `AppearanceConfig.qml`, `Anim.qml` and original shell pragma.
