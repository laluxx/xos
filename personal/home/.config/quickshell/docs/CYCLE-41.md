# Cycle 41 — Precision annotation and quiet launcher controls

Incremental overlay against Cycle 40. The annotation milestone advances the existing transparent vector overlay, rather than introducing a second drawing or capture service. The launcher retains the open-only Super+Space contract and immediate search focus from Cycle 39.

## Annotation workspace

- Compact icon-first toolbar by default, with tooltips and accessible names, optional text labels, quieter dark chrome and theme fallback for low-contrast palettes. Existing shared motion tokens govern entrance and button feedback. Palette and help use the same chrome. The toolbar remains horizontally scrollable at narrow widths.
- Erasing checks the entire segment between pointer events, not just individual samples. It removes intersecting objects in one undoable gesture, using the existing chunk bounds to prune distant stroke geometry. Ellipses use a conservative 64-segment approximation; text uses its estimated bounds. This is object erasing, not partial stroke slicing. Crossing overlapping objects can remove all of them.
- Selection supports duplicate, pixel nudge, and bringing an object to front or sending it to back. Edits use the existing bounded immutable history; unchanged geometry is shared. Repeating shortcuts are suppressed except brush width adjustment. One nudge per deliberate key press avoids flooding undo history.
- Four brush presets preserve the chosen color. Marker opacity and shape fill are independently adjustable in the palette, persisted with Save defaults. Filled shapes also support interior hit testing. No background clock, new network request, screenshot capture or persistent drawing storage is added. Existing lock/capture lifecycle remains unchanged.
- Settings → Island → Utilities → Screen annotation adds four searchable profile options: OLED toolbar (on), text tool labels (off), toolbar on open (on), keyboard hints (on). The OLED setting is independent of the launcher setting and falls back on palettes with insufficient foreground contrast.

## Launcher configuration

Settings → Launcher → Appearance adds Result icons, Universal source labels, Pinned application marks (all on), and Selection tint strength (4–30%, default 13%). Hiding result icons also stops those delegate image requests. Reset restores these new defaults alongside the previous appearance settings. Existing semantic colors, OLED surfaces, density, selection duration and reduced motion remain intact. No changes to the compositor focus path in this cycle; no native frame-time or smoothness claim is made.

## Shortcuts

The optional workspace installer adds/consolidates Super+A (annotation), Super+Alt+O (overview), G (appearance), Q (emoji), R (timer), C (command runner). Existing occupied chords, including those installed by the older extended-bindings tool, are reported and left untouched. Run `make bind-workspace-plan` first. The Keys workspace recognizes the new direct IPC descriptions.

In annotation: 1–4 Fine/Ink/Bold/Highlight presets; Ctrl+D duplicate; Ctrl+PageUp/PageDown front/back; arrow keys move the selected object one pixel, Shift+arrows ten pixels. Existing tool, brush width, Undo/Redo, export, presentation and Escape bindings remain. Select with V before object operations. H/F1 opens the updated help.

## Validation and limitations

468 JavaScript tests passed; 114 Python tests discovered (113 pass, one optional skip). New regression tests cover swept crossing, chunk culling, shape fill, history, bounds and integration. Native Qt/Quickshell/Hyprland are unavailable; visual quality, actual focus, keyboard grabs and real frame timing still need live validation. Six inherited Cycle 29 files are still missing and 19 inherited local inventory differences remain; the edited file with prior drift is explicitly adopted in this cycle. No historical repair has been fabricated. The preflight therefore still fails on those missing paths. Run `make verify-cycle`, `make test`, `make preflight`, and when those prerequisites are restored `make check-native` on the actual machine.

Live acceptance: open Super+Space and type immediately; repeat opening without losing query; toggle new launcher settings on light and dark themes. Open annotation, drag across multiple shapes quickly, undo one gesture, select an object and nudge/duplicate/reorder, change fill and marker opacity, export PNG, present and return, hide toolbar, then verify lock clears the overlay. Verify narrow/high-DPI outputs and reduced motion. Check shortcut plan before installing, and leave occupied chords unchanged.
