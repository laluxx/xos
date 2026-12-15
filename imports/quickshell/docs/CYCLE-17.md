# Cycle 17 — Audio-reactive desktop: perimeter foundation

## Apply

With the shell stopped, extract `quickshell-cycle-17.tar.gz` into `~/.config`
(on top of Cycle 16). Use the cumulative recovery bundle and safe installer if
prior files are missing. Run `make check && make verify-cycle && make verify-stack`,
then `make check-native` or `make lint-visualizer` on the real Qt installation.
Start with `qs -p "$PWD/shell.qml"` from `~/.config/quickshell`; `make bind`
retains Super+X/C/D. No changes to the compositor configuration or nested
Caelestia reference are required.

## Defaults and interaction

Settings → Widgets → Audio visualizer. Search `?settings: visualizer` or
`/settings visualizer`; `/audio visualizer` exposes a live quick toggle.
Perimeter mode is enabled by default on all monitors, with all four edges,
100 logical px maximum depth, 5 px inset, 4 px bars, 3 px gaps, 80% opacity,
rounded columns, a fade fill and theme accent. The visualizer uses the current
output audio, not Spotify alone. A missing Cava binary or unsupported PulseAudio
source means no live data; `make doctor` reports the binary. The existing Cava
config captures the default output through PulseAudio (including PipeWire-Pulse).
No microphone capture or new audio daemon is introduced.

The global perimeter temporarily replaces manually placed *edge strips* on
selected screens. Their rows are not modified, and they are visible again in
widget arrangement or when perimeter mode is disabled. Grid spectra remain
independent. Existing spectrum-on-empty, desktop-hidden, game-mode and fullscreen
policies are respected. Super+D reveals the visualizer in the usable desktop area,
not over the interactive bar/dock; it may change the perimeter geometry on focus.
Lock and capture suppress the perimeter. No additional input surface is created.

## Implementation

`SpectrumPolicy.js` owns normalization, screen selection, nonoverlapping strip
geometry, frame parsing, frequency weights and time-based response. `CavaService`
shares one processed 64-band envelope among perimeter consumers and leaves the
existing island/grid consumers on their established raw stream. The tail timer
only runs when frames stop and a nonzero envelope remains. The GPU shader ABI
and existing .qsb remain unchanged; a 180-degree quad rotation supplies the top
edge. The floor control uses a 0.01-pixel minimum inside the old shader to avoid
division by zero. The current renderer has the existing five styles and three
fills; color palettes are theme or fixed selections, not newly extracted artwork
colors. Palette affects the two-color fill where applicable. Cava still runs at
its existing 30 FPS; smoothing is time-based but no independent display-rate
interpolation is introduced in this cycle.

The settings preview starts with a static synthetic spectrum and can opt in to
actual audio for the current settings session. All 27 stored preferences use a
normalized map through existing profile infrastructure; individual controls can
be located from the launcher and their values appear in the inspector. Reset
restores only the perimeter options. The preview scales the logical geometry;
it intentionally does not simulate a whole monitor pixel-for-pixel.

## Native smoke tests

- Launch with no audio; perimeter is hidden with default hide-in-silence.
- Play music through the default output; check all four inward-facing strips.
- Change every edge, monitor scope, style, fill, palette and density; verify
  no overlap or off-screen geometry on narrow and portrait outputs.
- Adjust gain, gate, attack/release and peak decay; pause and resume music.
- Toggle Super+D, switch workspace, lock, capture and game mode.
- Enable live preview, then leave the settings page; verify it releases its
  subscription. Switch profiles and restore visualizer defaults.
- Disable perimeter mode; check that individually arranged edge strips return.
- Check the shell log for missing shader or QML errors. `make check` exercises
  portable policy/source tests; native startup and rendering are separate.

Future work: display-rate interpolation, adaptive quality and FPS, dedicated
artwork color extraction, richer shader effects (glow/trails/ribbons), named
presets and independently tuned per-monitor/per-edge parameters.
