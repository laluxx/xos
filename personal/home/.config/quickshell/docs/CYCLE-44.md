# Cycle 44 — monochrome OLED launcher defaults

Focused follow-up to Cycle 43 at the user's request; not the complete planned desktop experience milestone.

- Super+Space continues to open the existing global command palette. Search scopes, actions, fuzzy matching, keyboard help and keyboard shortcuts are unchanged.
- Fresh configurations use an OLED surface, grayscale selection and controls, with application artwork, source labels, pin marks, selection marker, Enter indicator, extra controls, mode rail and source bar off. Subtitles and smooth selection remain on. OLED retains the existing light-foreground compatibility guard.
- Semantic result colors and button colors are independent opt-ins. Keyboard help and clear-search buttons can be individually enabled. Optional glyph/image results, tiles and other chrome remain configurable. The reset action restores the default appearance and global search options. Existing explicitly stored settings are not silently rewritten.
- Shared controls preserve their previous visual behavior outside the launcher. Neutral ink chooses a contrast-safe grayscale value; tests sample 1,331 RGB backgrounds.

## Validation

`make test`: 483 JavaScript tests passed; 114 Python tests discovered, 113 passed, one optional skip. Native QML startup remains unverified because native dependencies are not installed. Run `make check-headless` on a machine with the dependencies before reloading. The existing six missing historical paths and unrelated inventory drift are not repaired by this focused patch.
