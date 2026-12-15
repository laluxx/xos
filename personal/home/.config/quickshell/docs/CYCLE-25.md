# Cycle 25 — analytic perimeter and interruption-safe contour controls

This strict overlay assumes Cycle 24. The Shapes renderer is the default;
no new mandatory dependency or compiled shader package is shipped.

## Presentation contracts

The radial basis partitions the closed rounded rectangle at its four corner
midpoints. Each section receives at least two samples, the remaining budget
is allocated proportionally to arc length, and consecutive sections share
an exact endpoint. Sample count stays at the configured budget. Frequency
phase is measured against the same clockwise arc-length coordinate used by
the analytic shader, rather than against the sample index. Partial edge masks
no longer force a fallback to bars.

Independent bounded MotionScalar drivers control edge visibility, ribbon
fill, inner line, halo strength, depth, stroke width, inner reach, halo width,
and ink blend. A reversal inherits the currently displayed value and feasible
velocity. The topology remains resident until a fade completes. Changing
frequency phase, radius, detail, legacy strip styles or the input signal can
still change geometry directly; no claim of global C1 continuity is made.

The shape halo is a translucent broad stroke, not a blurred bloom. The
experimental shader uses analytic radial distance, derivative antialiasing,
and a soft halo. Its strokes use radial thickness, not exact Euclidean SDF
thickness. Corner edge fading differs slightly from the segmented Shapes path.

## Optional GPU path

Install the distribution's Qt 6 Shader Tools (qsb), matching the running Qt.
With the shell stopped, run `make build-contour-shader` (or set `QSB` to its
absolute executable path). This creates `desktop/.generated/contour-25.frag.qsb`
atomically after the baker can deserialize the result. Do not add that generated
binary to the incremental release. Restart Quickshell and select Shader
(experimental) in Settings → Widgets → Continuous perimeter → Contour renderer.

The new renderer evaluates the intersection of a ray from the screen center
with the rounded rectangle, recovers the clockwise arc-length coordinate and
interpolates the shared 64 bands. Up to four disjoint draw rectangles conservatively
cover the deformed perimeter, including corner inset and stroke/halo padding.
No new full-screen texture is allocated. The new shader source is uncompiled
in the delivery environment; actual backend support and GPU speed are unverified.

The optional loader checks for a nonempty local package and keeps Shapes active
until the tiles report Compiled. The software backend stays with Shapes. A
reported shader error restores Shapes, but Qt's offline shader status cannot
detect every driver or scenegraph failure. If the GPU path looks wrong, use:

    qs -p "$PWD/shell.qml" ipc call panel visualizer contour-shape

A bad or stale generated binary can also be removed with the shell stopped;
rebuild it before retrying. The existing spectrum.frag.qsb is unchanged.

Qt ShaderEffect documentation: https://doc.qt.io/qt-6/qml-qtquick-shadereffect.html

## Controls and diagnostics

Seven new saved preferences are indexed by SettingsSearch and exposed in the
inspector, including the renderer, inner reach, ribbon opacity, halo intensity
and width, ink blend and floor displacement. Older schema-1 presets inherit
missing extension fields; present invalid fields are still rejected.

Ten optional Super+Alt digit shortcuts can be inspected with
`make bind-visualizer-plan` and installed with `make bind-visualizer`.
The existing letter bank and required Super+X/C/D remain unchanged. Occupied
chords and unresolved keycode aliases are skipped, not overwritten.

`visualizer status` and `make probe-spectrum` include live section/tile counts
and a count of surfaces whose shader reports ready. These are QML observations,
not proof of native rendering or GPU timing. `make bench-contour` reports CPU
mesh policy timings and geometric dispatch area, not compositor frame rate.

## Verification

`make check && make verify-cycle && make verify-stack` runs the portable suite
and checks the release. `make check-native` runs isolated Qt tests and QML lint
on a machine with the required tooling. The isolated Qt policy tests do not
exercise the Wayland shell or the optional GPU shader.
