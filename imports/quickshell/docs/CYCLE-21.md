# Cycle 21 — Visualizer Studio

## Workflow

Settings → Widgets → Visualizer studio. Edit opens a private, synthetic
preview; it does not write preferences. Choose a connector (e.g. DP-1) or
leave blank, and select an edge or All. Blank + All edits the global draft
presentation fields. Blank + individual edge edits that edge on every
monitor. A connector + All edits that monitor; connector + edge is the most
specific scope. The exact connector is intentional: an unplugged monitor's
look survives reconnecting on the same connector, and imported connector
names may require editing on another machine.

Nine fields can be overridden: amplitude height, bar width, spacing, floor,
opacity, style, fill, frequency mapping, and reverse. Inherit one field or
Inherit all removes explicit values from the selected scope. Even a value
equal to its parent is stored explicitly until inherited. The global edge
visibility, inset, audio response, colors and effects remain shared.
Precedence is global base → global edge → monitor → monitor edge. If the
opposing strips exceed the available space, the pair is proportionally
compressed. Top and bottom own corners as before.

Apply writes the base and override settings synchronously through the
existing SettingsService; the adapter coalesces the disk write. Discard
throws away the draft. Undo restores the preceding studio apply once, only
if current values still match what the studio committed. Concurrent changes
to base or overrides prevent apply/undo. This is a value-based guard, not a
cross-process transaction or revision history. Closing the settings page may
discard drafts and undo state. The existing global controls remain live;
finish or discard a studio draft before editing those controls.

The studio sample uses the actual spectrum renderer with deterministic
synthetic input at about 30 Hz, not actual audio. It suspends on lock,
reduced-motion, game mode or when unloaded, and can be paused manually.
It previews geometry even if the saved perimeter is disabled; actual audio
processing and capture remain unchanged. The original live preview above
it remains available.

## Presets

Save or explicitly Replace a case-insensitive named look, maximum 16.
Preview loads it into a draft, never directly into the desktop. A delete
requires a second click within 2.5 seconds on the same preset contents.
Copy exports one line of versioned JSON via the existing wl-copy helper.
Paste that line into Import preset JSON, then Preview import. Import is
bounded to 65,536 characters and validates schema 1, all 49 base fields,
unique override targets, and nine allowed override fields. No script,
path, shell command or external image URL is accepted. Unknown base fields
are ignored; future schema versions are rejected. Presets are stored as a
machine preference shared across shell profiles, while applied overrides
belong to the active profile. Reset visualizer clears applied overrides but
keeps the library. Export includes monitor connector identifiers; review
before sharing. No new dependency beyond the existing wl-copy integration.

## Verification

`make check` runs portable tests and optional isolated QtTest. Run
`make check-native` and `make lint-visualizer` locally. Start the actual
shell with `qs -p "$PWD/shell.qml"`. Try all scopes, switch profiles while a
draft is open, save/preview/replace/delete, export and reimport, and inspect
`qs -p "$PWD/shell.qml" ipc call visualizer status`. Test on two displays
with different connector names. Native QML loading and rendering are not
established by the portable suite. The compiled shader is unchanged.
