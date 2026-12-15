# Cycle 27 — Demand-driven rendering and game mode

This cycle is a performance and lifecycle pass over Cycle 26, not a new effect pack.
All visualizer presets, settings, action IDs, shortcut mappings and saved profile data remain supported. No shader binary or nested Caelestia source changes.

## Lifecycle contracts

- Bar controllers and their island state survive hiding, so existing IPC, panel, auth and readout requests can wake the bar. The visual face and shadow are hidden/unloaded after the outgoing slide and geometry are offscreen; rest content and side delegates are unloaded. Autohide retains a transparent edge input surface; explicit hide and covered screens do not need a passive mapped bar. Explicit panels are promoted above fullscreen windows.
- Bar shadow offscreen layers are restricted to a conservative vertical band containing current and destination geometry, with padding and 128-logical-pixel allocation buckets. Bare side shadows remain local to their zones, not a full-screen secondary effect. Actual GPU allocations depend on DPR and Qt's effect internals.
- Bar slide and dock slide now use the existing interruption-aware scalar policy. Full disable/zero motion snaps intentionally. The original semantic roles and profile pace remain in force. Position continuity is maintained within the valid interval; native frame pacing must be tested.
- A fully retracted dock has no icon delegates or shadow loader. Its edge sensor is retained. A covered or game-mode dock is unmapped. Menus close on hide.
- Desktop widget delegates and legacy edge strips exist only when demanded. Fullscreen coverage suppresses passive desktop rendering. Ordinary tiled/floating windows are **not** assumed opaque. Explicit Super+D and arrangement restore the desktop board. The conventional backdrop's image is decoded only while focused/arranging, not in the background. Its empty layer window is retained to preserve ordering beneath the raised board.
- Game mode adds passive bar/dock/deck/desktop suppression, disables spectrum, terminates in-flight palette extraction, pauses machine stats and suppresses visual notification toasts (history remains available). Explicit panels, authentication, OSD, focus/editing and settings remain available. Machine stats restart when System/control-centre/network-speed detail is requested, or game mode ends. Histories are cleared on suspension rather than drawing false uniform intervals. Essential session/lock/idle/polkit/notification and compositor state services remain enabled.
- No settings are overwritten on entering game mode; only the existing gameMode flag changes. The previously reserved bar band is released for game mode and restored on exit, which may cause one compositor re-tile at each boundary. Game mode is intentionally more aggressive than before.
- Perimeter strip shader instances exist only during their visible presentation; contour-only and settled silence do not update inactive primary shader uniforms. Synthetic preview processing is not run by live surfaces. Cava skips legacy peak/level processing with no legacy consumers, and its last-release grace starts before the last reference is dropped. Capture stops immediately in game mode. Contour geometry avoids per-point closures and skips unused ribbon assembly.

## Verify and install

Stop the shell, apply the strict Cycle 27 delta over Cycle 26, then run `make check && make verify-cycle && make verify-stack`. Alternatively use the safe recovery installer for an incomplete stack. Run `make check-native` on the actual Qt/Quickshell system. The portable tests are policy and source contracts, not a native startup test.

Start with `qs -p "$PWD/shell.qml"`. Existing Super+X, Super+C, Super+D and optional bindings remain intact; no need to reinstall them solely for this cycle.

## Live diagnostic commands

```
make performance-status
qs -p "$PWD/shell.qml" ipc call performance game on
qs -p "$PWD/shell.qml" ipc call performance status
qs -p "$PWD/shell.qml" ipc call performance game off
make probe-spectrum
```

The performance snapshot reports mapping, face/side demand, edge sensor, shadow source logical pixels, panel/morph status, dock icons, desktop demand, audio capture, consumer counts, animation clock and background polling. It is read-only except for the explicit game command. `shadowPixels` is a planned source area, not a total GPU allocation. It does not report monitor names, artwork URLs, window titles or audio samples.

Recommended local validation: compare normal, zen, autohide settled, game mode, then game mode with an explicit panel. Check that a hidden normal bar reports face=false/sides=false/shadow=false; an autohide bar can report mapped=true/edgeSensor=true. In game mode, capture/audioClock/statsSampling/artworkWorker should settle false unless the stats panel was explicitly opened (and artwork worker may take a short time to terminate). Confirm Super+X/C/D and auth/OSD wake paths on both monitors and fullscreen; check for visual clipping of shadows with extreme themes. Compare actual CPU/GPU utilization and frame pacing on the same workload. No native measurements are claimed here.
