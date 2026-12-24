# Cycle 48 — Classic minimal OLED appearance

A focused visual correction based on the original Cycle 37 launcher and shared
island header, rather than a new design system. Global search, keyboard focus,
Emacs navigation, the 50-chord catalogue, and all search ranking remain unchanged.

- The original bottom-positioned, rounded 52px search capsule and 600px
  normal-density launcher proportions return as defaults. The top field is
  still available. Focus uses a quieter outline, labels retain normal weight,
  and the default selection tint is reduced from 13% to 10%.
- Plain result glyphs return; full-color application artwork and thumbnails
  are a separate opt-in. The artwork setting also gates icon lookup and image
  source requests. Emoji glyphs remain intrinsically colorful in emoji mode.
- Shared island headers use compact unboxed glyphs by default. Decorative
  accent tiles can be enabled in Settings > Island > Utilities.
- Existing saved values are not migrated or overwritten. Settings > Launcher
  > Appearance > Restore classic OLED appearance reapplies the visual defaults
  without changing global search, fuzzy matching, saved-folder search or web
  fallback. It does not reset dimensions or density selected separately.
- OLED remains enabled subject to the existing light-foreground contrast guard.
  The existing theme surface is available by disabling OLED. No colored launcher
  buttons, tiles, source rail or additional action buttons are enabled by default.

Portable validation: 495 JavaScript tests passed; Python 127 passed, 1 skipped.
Native headless startup was attempted and blocked by absent bwrap, sway and
Qt 6 Quickshell. No live rendering or reload success is claimed. Historical
missing files and unrelated inventory drift remain visible. Use the source
patch with git apply --check when merging with an independently repaired tree.
