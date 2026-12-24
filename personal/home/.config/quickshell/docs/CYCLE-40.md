# Cycle 40 — Quiet OLED launcher, keyboard navigation and native picker

Incremental overlay against the supplied December snapshot with Cycles 38 and 39 applied. The launcher defaults to less chrome without removing advanced actions. The scheduled picker milestone is delivered as an improved shell-native picker, not an XDG Desktop Portal backend.

## Launcher appearance and motion

- OLED black (`#000000`) with a near-black search surface (`#111111`) and restrained rim. Dark-foreground or low-contrast palettes retain the theme ground instead of becoming unreadable. The OLED override applies while the launcher is open, including the hosted/unified band and notch; theme glass sheen is suppressed on that surface. Other panels retain their existing style.
- New **Settings → Launcher → Appearance** tab with ten switches and a duration slider: OLED, mode rail, extra action buttons, subtitles, semantic color, tinted icon tiles, selection outline, selection marker, pointer-motion selection, pill-shaped search field and selection duration (50–150% of the shared motion policy, default 85%). Each is independently searchable and stored through the normal profile settings. Reset restores these eleven appearance defaults, without altering unrelated preferences. Existing width, density, results, inspector width, annotations, fit, prefixes and other controls remain. New default inspector policy is off (Alt+I still opens it); existing explicit preferences are not forcibly rewritten.
- Real app icons are kept; semantic fallback glyphs have no tile by default. Mode rail, preview/pin/context buttons and selection outline are opt-in. Files and keyboard help remain visible; context/preview can still be entered by keyboard or right-click when their buttons are hidden. Optional monochrome accents do not recolor actual application icons. Search field has a quiet focus border; selection retains its moving tint and optional marker. Mode rail's presence is part of the same height calculation as the island. Selection move and resize use the same duration, with reduced-motion/game-mode zero duration inherited from Theme. No measured GPU/frame-time improvement or native rendering is claimed.
- Cycle 39 open-only Super+Space and explicit focus handoff are preserved, not reworked. Native keyboard grab still needs compositor testing.

## Keybinds

New local launcher keys: Ctrl+U clears the search while retaining its mode, Ctrl+Home/End first/last result, PageUp/PageDown page by viewport (also supports emoji grid). All use the shared keymap/help and reject repeated non-navigation actions. Existing Alt mode keys and Ctrl+E/T/J remain active. New optional global Super+Alt+V clipboard, Y calculator, D desktop actions, M media, S system stats. The installer will report and preserve existing conflicts, including earlier extra bindings. In Files, Alt+Left/Right navigate history even when the path/filter editor is focused; Ctrl+Enter confirms a picker result/current directory, and Space or Ctrl+Shift+P can preview an eligible picker file. No write operation is exposed in picker mode.

## Shell-native picker

- One pending ticket, with completed results retained in memory until explicit acknowledgement (up to 16 archived tickets plus the current one). New requests cannot silently overwrite a result; duplicate tickets and capacity exhaustion are refused. Lock clears results and requests; paths are not persisted. A picker that cannot be displayed does not leave a pending ticket. File-only and folder-only selection are separated; multi-file selection and Select All exclude folders while folder activation remains navigation. Single selection must come from the current snapshot (or the current folder in folder mode). Paths are not security capabilities; no guarantee against external filesystem changes after selection.
- Command-line client uses argument arrays, random tickets, bounded polling, JSON output, explicit acknowledgement, cancellation/timeout cleanup, and a 64-path maximum. It uses the installed shell's path-qualified IPC and is suitable for local scripts, not untrusted sandboxed applications.

```sh
python3 scripts/island_pick.py file "$HOME"
python3 scripts/island_pick.py files "$HOME/Downloads" --timeout 120
python3 scripts/island_pick.py directory "$HOME"
```

Exit 0 selected, 1 cancelled, 2 error/timeout, 130 interrupted. Direct IPC clients should call `files acknowledge TICKET` after reading a selected/cancelled result, and use unique ticket IDs. No DBus FileChooser portal registration, permissions bridge, save dialog, or sandbox document export is implemented.

## Validation / apply

460 JavaScript tests passed; 114 Python tests discovered (113 pass, one optional skip). Tests cover production picker lifecycle, selection, client cleanup, settings and keymap integration. Qt Quick/Quickshell/Hyprland are unavailable in the build environment; there is no native screenshot, compositor focus verification, or frame timing. Six inherited Cycle 29 files remain missing and inherited inventory drift is preserved. Restore those trusted files before reload; run `make verify-cycle`, `make test`, `make preflight`, and `make check-native` on the actual installation when available. Run `make bind-workspace-plan` before optionally applying `make bind-workspace`.

Live acceptance: open Super+Space, release keys, type immediately, open again without losing query, dismiss via Escape/outside click; test light/dark palette, unified/notched/floating geometry, rail off/on, slider at 50/100/150 and disabled global motion. Confirm first/last/page actions and Ctrl+U; select multiple files interspersed with folders, cancel, open another request before polling the first, acknowledge both, and lock during a pending request.
