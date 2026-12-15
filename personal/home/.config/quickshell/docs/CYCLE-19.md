# Cycle 19 — Composable spectrum effects

Apply the strict delta on top of Cycle 18, with the running shell stopped.
`make check && make verify-cycle && make verify-stack` checks the portable
suite and cumulative files; `make check-native` requires a real Qt installation.
Start `qs -p "$PWD/shell.qml"`. No binding changes are required. For an
incomplete installation, use the matching Cycle 19 cumulative recovery overlay
and standalone installer (dry-run first, `--apply` only after reviewing it).

## Rendering

The perimeter now has four optional, composable effects. Clean is the default,
so existing installations do not silently gain expensive offscreen passes.
Each main strip retains the existing shader and its sole audio subscription.
Secondary passes bind the same display bands/peaks; their Loaders are inactive
when intensity is zero. No new capture process or shader binary is required.

- Glow uses Qt Quick Effects' zero-offset colored shadow on the main strip's
  composited alpha. Its texture is strip-local; padding is disabled and the
  enclosing strip clips all effects. This is a soft halo, not HDR bloom.
  At reduced glow resolution the composited foreground is downsampled too,
  trading sharpness for texture size. The radius is a blur setting, not a
  measured physical halo radius. Glow stays active through the silence fade
  and is released at zero perimeter opacity.
- Afterimage draws a secondary spectrum from the existing linearly decaying
  peak envelope, independently of peak markers. It uses the configured peak
  decay and the shared Cycle 18 interpolation. It is not a temporal framebuffer
  trail or a series of delayed waveform snapshots.
- Reflection reserves 10–45% of the original strip depth at the screen-facing
  side of its baseline. It mirrors the normal axis only, retaining along-edge
  frequency order and tapering alpha toward the screen edge. Very small strip
  depths omit the reflection. The main spectrum becomes shorter by design.
- Ribbon overlays a wave with a selectable primary/secondary tint. Its reach
  is a percentage of the original spectrum reach (with the shader's exponent
  inverted before scaling). It is not an independent frequency source.

## Settings

Widgets → Spectrum effects offers ten saved preferences, in addition to the
33 already available. All ten are indexed for universal settings search and
have live inspector readings. Clean/Halo/Echo/Glass/Ribbon are built-in recipes
that reset only these ten effect values; geometry, audio response, monitor
scope, palette and other preferences are untouched. A modified recipe displays
Custom. Full visualizer reset continues to reset the whole group.

| Preference | Default | Range |
| --- | --- | --- |
| Glow intensity | 0% | 0–100% |
| Glow radius | 24 px | 4–64 px |
| Glow color | primary | primary, secondary |
| Glow resolution | 100% | 100, 50, 25% |
| Peak afterimage | 0% | 0–100% |
| Reflection opacity | 0% | 0–100% |
| Reflection depth | 25% | 10–45% |
| Ribbon opacity | 0% | 0–100% |
| Ribbon reach | 65% | 10–100% |
| Ribbon color | secondary | primary, secondary |

`qs -p "$PWD/shell.qml" ipc call visualizer status` exposes the configured
intensities and glow resolution, not measured GPU pass counts or audio data.

## Verification

The portable tests exercise recipe isolation, effect activation, reflection
geometry, peak tracking with markers disabled, interpolation, and ribbon
reach. The existing settings-count and source-contract tests were updated for
the expanded catalogue and reusable shader pass. The native QtTest policy
file adds reflection, recipe and ribbon cases, but was not run in the build
environment. The original `.qsb` is byte-identical. Native QML loading,
GPU rendering, visual quality, texture allocation and actual frame timing
require a live local session; no native or GPU benchmark results are claimed.

Qt reference: https://doc.qt.io/qt-6/qml-qtquick-effects-multieffect.html
