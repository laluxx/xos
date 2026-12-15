# Cycle 26 — Visualizer profiles and audio dynamics

## Installation and scope

Strict delta over Cycle 25, rooted at `quickshell/`. Stop the shell before extraction,
then `make check && make verify-cycle && make verify-stack`. `make check-native`
requires the local Qt Quick Test runner and qmllint. The Shapes backend is still
safe default; the optional Cycle 25 shader package is unchanged. No profile files
or nested Caelestia files are shipped. No new mandatory runtime dependencies.

## Profiles

Settings → Widgets → Visualizer profiles offers Aurora, Minimal, Pulse, Ambient,
Classic and Economy. Preview stages an independent Studio draft. Direct Apply
changes only the visualizer's normalized base preferences, preserving enabled
state, selected edges, monitor scope and valid saved overrides. These are complete
looks, not incremental recipes: individual audio, color and effects values reset
to the selected recipe's values or defaults. No auto-application on startup.

Named user presets are complete snapshots (including overrides) and remain in the
existing shared library. Apply from the preset row or use `qs -p "$PWD/shell.qml"
ipc call visualizer applyPreset 'My spectrum'`. The name must match a saved entry.
Undo is one level, session-local; it checks the exact normalized post-apply
snapshot and is cleared on shell-profile adoption/reset. The studio retains its
own draft/undo workflow. Identical named snapshots display the first match.

`panel visualizer profile-aurora` (or minimal, pulse, ambient, classic, economy),
`profile-next`, `profile-previous`, `profile-undo` are also available from the `/`
command catalogue. `make bind-visualizer-plan` and `make bind-visualizer` inspect
and install the optional Super+Alt+F1–F11 bank (F1–F6 profiles, F7/F8 next/previous,
F9 undo, F10 adaptive gain, F11 transient emphasis). Existing bindings remain.

## Audio dynamics

`AudioDynamics.js` consumes normalized mono Cava bands, not PCM. Optional visual
AGC estimates gated RMS, clamps gain to [0.35, configured maximum], uses quicker
attenuation than recovery, and tends toward unity in silence. Positive log-band
spectral flux uses an exponentially tracked mean/deviation, 250 ms warmup,
180 ms refractory period and configurable decaying pulse. Synthetic release-tail
frames cannot trigger an onset. A normalized-coordinate power remap preserves
endpoints; it is not a calibrated Hz scale. All options feed the existing shared
attack/release envelope and presentation clock. Default features disabled: exact
pass-through, no per-band allocation in this stage. Cava's own autosensitivity
remains unchanged. This is a visual heuristic, not a beat/BPM tracker, and cannot
recover stereo information from the current mono stream.

Nine saved fields: adaptive gain, target energy, adaptation time, maximum gain,
transient emphasis, threshold, decay, frequency focus and remap exponent.
The synthetic animated studio preview uses the same shaping stage; static preview
remains a fixed sample. `visualizer status` reports profile identity and gain/onset
state (reset on capture teardown), without reporting raw audio bands.

## Motion

Contour radius, inset, smoothing, amplitude exponent and minimum displacement now
use the existing bounded velocity-aware MotionScalar. Phase uses the shortest
cyclic path from the displayed phase, normalized at presentation. Geometry basis
continues to be cached when these values settle. Discrete profile changes to
palette, classic strip style, sample topology and frequency mapping still may
change immediately; no claim of fully continuous profile crossfades. Existing
classic and experimental shader renderers are unchanged at the binary level.

## Verification

`make check` runs portable JS and Python suites and isolated QtTest when available.
New tests cover default pass-through, gated gain, frame-time invariance, transient
refractory behavior, 9720 stress frames, profile topology, exact named snapshots,
legacy import migration, 1701 cyclic phase pairs and wiring contracts. Native
Quickshell/Wayland, audio capture, GPU behavior and qsb remain unverified in the
build environment. See `tests/native/tst_audio26.qml` for isolated QtTest cases.

References for positive log spectral flux and Cava input constraints:
- https://www.audiolabs-erlangen.de/resources/MIR/FMP/C6/C6S1_NoveltySpectral.html
- https://github.com/karlstav/cava/blob/master/example_files/config
