# Cycle 04 — visual language and shared controls

Base: original archive + Cycles 01, 02, 03. The nested `caelestia/` reference is read-only. No file removals or external configuration changes.

## Source and integration policy

`caelestia/config/AppearanceConfig.qml` defines 4 rounding, 5 spacing, 5 padding, 6 font-size and 4 font-family tokens. `theme/VisualTokens.js` stores these exactly. The active layout uses logical pixels rather than the reference's `StyledText.font.pointSize`; the original numbers are mapped to logical pixels deliberately, not converted to physical points. Fixed geometry (bar reserve, desktop grid, monitor and compositor rounding, special icon sizes) is unchanged. Font families remain controlled by the existing font settings: the original Rubik/CaskaydiaCove NF/Material Symbols names are captured as reference, not forcibly applied. No new font dependency.

Open **Settings → Appearance → Type → Visual language**. Caelestia is the default for profiles without a visual preset; explicit visual fields are persisted and restored by the existing profile system. Impasto is an alternate vocabulary, not an exact historical UI rollback: shared activation, focus, bounded geometry and some row/control improvements apply to both. Each independent scale is clamped; 100% is the reference value. Rounding 0 makes the token-based corners square, not every structurally circular graphic. The live specimen is interactive but does not write the demo values into a profile.

Source components studied: `StyledText.qml`, `StyledRect.qml`, `StateLayer.qml`, `controls/StyledSwitch.qml`, `controls/StyledSlider.qml`, `controls/FilledSlider.qml`, `controls/StyledTextField.qml`. This cycle ports the pressed/hover state alpha, split slider, morphing switch, and shared geometry. It does not port Caelestia's masked ripple or text-swap animation; those need dedicated native rendering checks. The existing adaptive palette, glass surface styles, launcher behavior, Spotify artwork and compositor configuration remain separate.

## Shared controls

- ActionSurface: focus ring, Tab focus, Space/Return activation, autorepeat rejection, accessibility action. Mouse activation is still handled by StateLayer. ToggleSwitch retains the controlled `checked` / `toggled(bool)` API. No implicit mutation on clicks.
- ValueSlider: native QtQuick.Templates Slider for drag and native keyboard movement. Split track follows `visualPosition` and mirrors correctly. Mouse wheel uses the existing explicit step behavior. C-f/C-b nudge when focused. Numeric entry remains available.
- SegmentedControl and TabStrip: bounded C-f/C-b and Left/Right selection, skip disabled choices, accessibility metadata and shared pointer layer. Other Ctrl chords are not swallowed by these controls.
- SettingRow, SettingField, SettingSlider, SettingGroup, SettingsSection: shared insets/gaps and row heights. Token-derived negative radius offsets are clamped.

## Verify before applying

From a Cycle 03 installation, extract only the Cycle 04 manifest to a temporary directory and run the previous cycle verifier against it:

```sh
mkdir -p /tmp/qs-cycle04-preflight
tar -xzf ~/Downloads/quickshell-cycle-04.tar.gz -C /tmp/qs-cycle04-preflight quickshell/docs/cycle-04-manifest.json
cd ~/.config/quickshell
python3 scripts/cycle_delta.py --manifest /tmp/qs-cycle04-preflight/quickshell/docs/cycle-04-manifest.json --stage before
```

If this reports a mismatch, reconcile the local edit before extracting the overlay. It is not safe to overwrite an edited file just because tests pass. Cycle 03's checker understands the hashes; Cycle 04 also verifies executable-mode metadata and rejects duplicate and symlinked paths.

```sh
tar -xzf ~/Downloads/quickshell-cycle-04.tar.gz -C ~/.config
cd ~/.config/quickshell
make check && make verify-cycle
make lint-visual
qs -p "$PWD/shell.qml" ipc call shell reload
make doctor
make bind  # only if runtime shortcut installation is needed
```

Native smoke test: try both presets at default scales, switch to 0% rounding and maximum typography, navigate the live specimen with Tab, Shift+Tab, C-f/C-b, Space and Enter, drag and wheel the slider, edit the numeric value, toggle the switch, and check settings at a small monitor size. Check the launcher still accepts C-n/C-p/C-f/C-b and that music wallpaper controls still apply. Test game mode and reduced motion. Native rendering, focus delivery, text fit and frame timings are not certified by the portable test suite.

## Reproducibility

The archive contains only additions and modifications relative to Cycle 03. `make verify-cycle` validates its manifest; `make snapshot` captures the current release manifest fingerprint. `python3 scripts/cycle_delta.py --pack /tmp/cycle04.tar.gz` rebuilds the release deterministically from the installed, unchanged files. Hashes cover bytes, and normalized executable modes are checked. This is reproducible source distribution, not yet a pinned Qt/Quickshell/Hyprland build.
