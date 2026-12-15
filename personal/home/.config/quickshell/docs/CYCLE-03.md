# Cycle 03 — a semantic motion foundation

The active top-level Impasto tree is the only target. The nested `caelestia/`
checkout is the immutable reference. Apply Cycles 01 and 02 first.

## Motion source and policy

`caelestia/config/AppearanceConfig.qml` is the exact reference for the nine
Bezier splines and seven unscaled durations. `theme/MotionTokens.js` preserves
all of them, including the two-segment emphasized spline and the two overshoot
splines. `MotionNumber` and `MotionColor` are reusable Qt Quick primitives.
They own timing only; the caller still owns state, geometry and lifecycle.

| Role | Curve | Base duration |
|---|---|---:|
| feedback | expressiveEffects | 200 ms |
| selection | standard | 350 ms |
| workspace | emphasized | 400 ms |
| geometry | emphasized | 500 ms |
| spatial | expressiveFastSpatial | 350 ms |
| spatialLarge | expressiveDefaultSpatial | 500 ms |
| enter | standardDecel | 400 ms |
| exit | standardAccel | 200 ms |
| emphasizedEnter | emphasizedDecel | 600 ms |
| emphasizedExit | emphasizedAccel | 400 ms |
| standard | standard | 400 ms |
| long | emphasized | 1000 ms |

The role mapping is an integration decision, not a claim that every upstream
component uses the same pair. Geometry, opacity, color and other bounded
properties do not use overshooting splines in the Caelestia preset. Scale
transforms can use them. The workspace active plate follows the reference's
emphasized normal timing; its optional upstream trailing effect is not yet
ported. Game mode and zero motion scale set the shared durations to zero.
Explicit gameplay timers, palette timing and specialized animations were left
alone; they require separate auditing. Spotify keeps its user-selected fade
duration and uses a non-overshooting spline in the Caelestia preset.

Select **Settings → Appearance → The shell → Caelestia**. Fresh configurations
use that preset by default. Saved profiles with an explicit old preset retain
it. The duration slider (0–200%) scales time, not speed; 50% is twice as fast.
Compositor animation presets remain separate from the Qt Quick shell.

## Workspace and session

Workspace dots can use a stable moving plate; the existing written and ring
styles remain. Optional fixed groups and wheel/touchpad movement are available
in Bar settings. Workspace application icons are disabled by default, matching
the local reference; explicit settings win. C-g dismisses the island. The session
menu shares keyboard and pointer activation, and destructive actions require a
second deliberate activation between 250 and 3000 ms; focus loss or changing
selection cancels confirmation.

## Validation on the target system

Before extracting, the included manifest/script can be unpacked into a scratch
directory and used with `--stage before --root ~/.config/quickshell` to identify
local conflicts (never overwritten automatically by the verifier). After applying:

```sh
cd ~/.config/quickshell
make check
make verify-cycle
make doctor
make lint-motion
qs -p "$PWD/shell.qml" ipc call shell reload
make bind
```

`make check` is the portable regression gate. `make lint-motion` is native lint,
not a substitute for compositor smoke tests. Check Super+x against the dock,
Super+c, keyboard movement, rapid panel toggles, switching workspaces using
wheel/touchpad, Spotify artwork updates, duration scale 0/50/100/200, and monitor
hotplug. Check Quickshell logs for import or binding errors. Do not actually
confirm shutdown during testing unless intended.

`make verify-cycle` verifies the exact changed-file payload, not the entire
runtime or personal profile. To rebuild the deterministic release locally:

```sh
python3 scripts/cycle_delta.py --pack /tmp/quickshell-cycle-03.tar.gz
```

The archive uses sorted entries, fixed ownership and timestamps, deterministic
gzip and normalized modes. The manifest contains both previous and current
SHA-256 hashes, and is intentionally not self-hashed. External Hyprland settings,
font installation, versions of Qt/Quickshell, and your external profile JSON
are not captured. This is a reproducible incremental source release, not yet a
fully pinned operating-system environment or pixel-identical shell snapshot.

For later comparisons, `make snapshot > shell-environment.json` records tool
versions, the reference commit and SHA-256 fingerprints of the motion source,
release manifest and profile/state files. It does not export profile contents
or session identifiers. Review the report before sharing it. Use the existing
profile export UI separately to preserve your actual preferences; hashes are
not backups.
