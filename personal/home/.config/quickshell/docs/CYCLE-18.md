# Cycle 18 — Display-clock spectrum presentation

## Installation

Stop the running shell before applying the delta on top of Cycle 17, or use the
safe cumulative recovery installer if files are missing. The recovery archive
contains only the union of cycle patches, not a replacement for the original
configuration. Run `make check && make verify-cycle && make verify-stack`, then
`make check-native` and/or `make lint-visualizer` on the actual Qt installation.
Start `qs -p "$PWD/shell.qml"` from the top-level configuration. Super+X/C/D,
profile contents, original Caelestia, and the existing compiled shader are
unchanged. `make bind` retains the three explicit compositor bindings.

## Architecture and settings

The original Cava process still delivers 64 bands at 30 Hz. Its capture and
legacy island/grid consumers are unchanged. The existing time-based envelope
remains the signal target. A separate presentation state machine interpolates
between the most recently **published** spectrum and the newest envelope.
Retargeting never starts from an unseen previous target. Identical input does
not reset interpolation. One Qt Quick FrameAnimation (Qt >= 6.4) advances all
perimeter consumers, not one clock per monitor or edge. The elapsed time is
in seconds from Qt, converted to milliseconds before advancing the policy.
A settled transition stops the animation clock. The clock also stops when
perimeter consumers disappear or capture is disabled. Presentation bookkeeping
is separated from published shader data, so a skipped frame does not replace
shader uniforms. Peaks hidden by the user do not require independent visual
updates. Tail processing accounts for actual elapsed time when Cava pauses.

Settings → Widgets → Rendering and motion adds six stored preferences:

| Option | Default | Values |
| --- | --- | --- |
| Spectrum update rate | Display | Source, 60, 90, 120, Display |
| Frame interpolation | Linear | Direct, Linear, Smooth |
| Frame blend time | 32 ms | 0–80 ms |
| Amplitude exponent | 55% | 20–200% (shader exponent 0.2–2.0) |
| Base intensity | 95% | 0–100% |
| Fade tip intensity | 25% | 0–100% |

The new controls are normalized along with the 27 original preferences and
indexed in the settings catalogue. The existing profile map needs no migration.
Source, Direct, zero blend, or zero shell motion bypass presentation smoothing
and publish the 30 Hz envelope directly. Linear offers continuous movement;
Smooth is cubic smoothstep, not a spring, and cannot overshoot a valid level.
Rate choices are publication rate limits during interpolation, not a request to
change the compositor refresh rate, Cava sample rate, or GPU's swap interval.
Fractional scheduling credit avoids integer frame divisors; missed frames do
not trigger catch-up bursts. Rates are approximate, and actual cadence depends
on Qt's clock, retarget timing and the compositor. Long blends may soften or
lag transients. With a 32 ms blend, a 60 Hz display may show only one or two
intermediate values per source frame. The extra processing is deliberately
confined to perimeter consumers. Select Source for the lowest extra latency.
The amplitude exponent controls visual height, not gain or audible volume.
The base and tip are existing shader opacity strengths; tip applies to Fade.

No changes to .frag or .qsb: this cycle cannot claim a new antialiasing kernel,
bloom, or adaptive GPU resolution. Those require shader tools and native testing.
Existing shader edge shapes remain in use. The setting preview uses the same
renderer, and its live mode uses the same presentation clock as the desktop.

## Diagnostics and validation

`qs -p "$PWD/shell.qml" ipc call visualizer status` returns capture state,
perimeter subscription count (edge consumers), selected update rate, interpolation,
blend time, clock activity and band count. It does not export audio amplitudes.
`make bench-spectrum` simulates 30 Hz input with several display-clock rates
for 10 seconds; publication counts are deterministic, but measured JS policy
runtime varies across hosts. It is not a GPU, latency or audio benchmark.

Native smoke test:

- Play audio and compare Source, Display, 60, 90 and 120 on the same monitor.
- Switch rates and interpolation rapidly; check that peaks remain above bars.
- Pause playback, wait for the release tail and inspect `visualizer status`;
  clockRunning should become false even if Cava remains subscribed.
- Set shell motion to zero, or frame blend to zero; verify direct updates.
- Compare low/high exponents and base/tip intensity in the actual live preview.
- Open and close preview, toggle perimeter, game mode, lock, capture and S-d;
  verify no stale spectrum after the final consumer disappears.
- Verify that the old widget and island spectra still operate.
- Run the isolated native QtTest suite. Native test runner and real GPU/audio
  capture are not available in the delivery environment.
