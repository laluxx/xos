# Cycle 20 — Artwork composition milestone

## Architecture and activation

In Settings → Widgets, choose Spectrum palette → Artwork. Under Artwork
composition, tune blend, vividness, wallpaper tint and audio pulse, and opt in
to the Spotify seek bar and/or temporary shell accent. Enable the Spotify
wallpaper separately in Appearance. Existing profiles retain their palette,
wallpaper and motion settings. New controls default to neutral/disabled,
except artwork blend and vividness (100%). All four edges remain enabled by
default in perimeter mode.

The artwork source is the existing `MediaService.spotifyArtUrl`: a paused
Spotify track retains its cover; stopping or disconnecting clears it. The
currently selected island player need not be Spotify. The media seek accent
is explicitly restricted to the selected Spotify player.

`ArtworkService` has one debounced, serialized worker and a 24-entry
session-only histogram cache (insertion-recency eviction). A result is keyed
by exact artwork source, not by whichever track happens to be active when
it completes. Pending extraction retains the last committed global palette;
failed extraction commits base theme fallback. The settings status offers a
manual retry for failures. Lock and game mode prevent new extraction work;
an already started worker can finish within its own bounded timeout.

`artwork_palette.py` uses the optional Python Pillow decoder. It supports
local regular files and an explicit list of HTTPS Spotify image CDN hosts;
redirects must also stay within the allowlist. Input is bounded to 8 MiB,
16 million decoded pixels, six seconds wall time, a 96px thumbnail and 12
weighted colors. No on-disk artwork cache, new daemon, arbitrary remote URL
fetch or theme-file write is introduced. Without Pillow, the palette falls
back to the selected base theme. Qt loads the wallpaper independently,
including unsupported extraction sources, as it did previously. Thus artwork
can display even if palette extraction fails. This can entail one additional
bounded download per uncached cover when artwork-driven options are enabled.

`ArtworkPalette.js` ranks histogram candidates using chroma, population and
OKLab separation, then adjusts vividness, mixes with the base theme in linear
light and enforces at least 3:1 contrast against the black island reference
for nonzero artwork strength. This is not a contrast guarantee against arbitrary
wallpaper pixels. Black/white foreground selection has at least 4.5:1 against
the corresponding opaque accent in the policy tests. Grayscale, fully
transparent, missing and malformed input have explicit fallbacks. Zero blend
preserves the original base colors exactly.

The desktop spectrum consumes the two wallpaper slots' colors and actual
crossfade progress whenever music wallpaper is enabled. Individual slots
animate late palette arrival; the wallpaper never waits for the optional
extractor. When music wallpaper is off, the spectrum uses the service's
animated committed colors. Preview and desktop use the same backdrop
component. Each monitor keeps its own existing decode/fade timing; extraction
is shared, not a hard global presentation barrier.

The optional shell accent overlays `Theme.accent` and `accentHover` while
retaining `baseAccent`, `baseAccentHover` and `baseAccentText` as authoritative
palette tokens. `Theme.apply` writes only the base tokens. No changes to
ThemeService's persistence or terminal palette dispatch. Fixed semantic status
colors are unchanged. Turning off the option or stopping Spotify restores
the selected base theme. Motion scale zero disables accent animation.

Wallpaper tint is a per-slot overlay; wallpaper audio pulse modulates
brightness using the mean of the first twelve already-published Cava bands.
It does not start a new capture subscription: audio pulse is inactive without
existing spectrum consumers and respects reduced motion. The compiled spectrum
shader and audio capture pipeline are unchanged.

## Validation

Run `make check && make verify-cycle && make verify-stack`; `make doctor`
reports optional Pillow availability. `make lint-artwork` and `make check-native`
require local Qt and Quickshell tooling. The read-only IPC diagnostic
`qs -p "$PWD/shell.qml" ipc call visualizer status` reports palette state and
cache count without disclosing URLs, track names or image content.

Native smoke test: start Spotify, enable music wallpaper and Artwork palette,
then switch between albums, pause, stop, switch profiles and test Super+D.
Try a cover that cannot be extracted, retry, toggle shell accent, and verify
that the saved wallpaper/theme and external terminal colors remain unchanged.
Inspect the spectrum and wallpaper on multiple monitors. Try lock/game mode,
reduced motion, and disabling the perimeter. Real remote loading, native QML
startup, compositor timing and GPU performance have not been tested here.

The portable suite exercises decoder fixtures, allowlists, bounds, exact
fallbacks, color math, 12,288 color/contrast cases, cache limits and stale
request policy. Four existing catalogue-count assertions were updated for six
new settings, without dropping their behavioral checks.
