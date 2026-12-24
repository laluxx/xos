# Cycle 38 — Quick Look & Launcher Interaction

This incremental release develops the read-only Files workspace and improves the launcher’s keyboard ownership, icon treatment, semantic colour, and interaction feedback. It uses the supplied December 16 snapshot as its exact baseline, not an assumed clean Cycle 37 tree.

## Files workspace

- Select a regular file and press Space (in the list), Ctrl+Shift+P, or Preview for Quick Look. Escape closes the preview; narrow islands show a full-width document while wide islands keep the file list alongside it.
- UTF-8 text uses the shared selectable, searchable IslandReader. PNG, JPEG, WebP, GIF and BMP use a single decoded raster frame when Pillow is installed. No metadata or animation is retained.
- File type glyphs distinguish common formats. Ctrl+L edits the path, Ctrl+Shift+F focuses search, F5 refreshes, Alt+Up goes to the parent, and list navigation retains existing selection behaviour.
- Preview requests identify the exact directory row using device, inode, size, mtime and ctime. The read-only worker rejects nonregular and changed files, does not follow final symlinks, bounds output, and is destroyed on dismissal. Lock, refresh and selection changes invalidate its results. Text is limited to 128 KiB, raster input to 16 MiB and 16 megapixels, output to 960 px per edge and 4 MiB PNG; timeout is five seconds. This is not a general document sandbox or an archive/PDF decoder.
- Filesystem mutation and picker/portal expansion remain separate roadmap cycles.

## Launcher & shared visual language

- Super+Space uses the launcher’s exclusive keyboard layer and the search editor receives explicit focus without waiting for the reveal animation. A consumed Super chord cannot be interpreted as a second Super-tap toggle. Focus restoration does not override an already focused child.
- Ctrl+E opens the island Files workspace directly from the launcher. A folder icon exposes the same action without taking search focus. The keyboard guide discovers the shortcut from the shared keymap.
- Semantic colour roles carry across the search mode emblem, focused field outline, selected result plate, row indicator, fallback icon tile, source label, keycap and inspector. Colour remains secondary to text labels; ink is adjusted against the theme ground. Translucent wallpaper composites are not certified for contrast.
- Window results resolve the existing desktop-entry icon mapping rather than showing only a generic glyph. Missing or unavailable artwork retains a visible fallback. App icons preserve their aspect ratio and use device-pixel-aware sources.
- The selected row has a clearer border, restrained tint, leading indicator and typographic emphasis. Highlight motion uses the shared feedback duration, while mode and selection colours animate using semantic tokens. Shared icon buttons give the glyph a small press response without moving its hit target. Motion-off and game-mode settings remain authoritative.
- This is a targeted launcher, Files and shared icon-control design pass, not a finished restyling of every shell surface.

## Runtime shortcuts

`make bind-workspace-plan` inspects existing bindings; `make bind-workspace` explicitly installs free chords, verifies them and leaves native or conflicting bindings untouched. This does not rewrite persistent Hyprland configuration.

| Shortcut | Action |
| --- | --- |
| Super+Space | Launcher |
| Super+E | Island Files |
| Super+Alt+K | Keyboard workspace |
| Super+Alt+B | Board workspace |
| Ctrl+E (launcher) | Island Files |

## Validation and release limitations

- Portable tests: 451 JavaScript passes; 107 Python tests discovered (106 passed, one optional Pillow-dependent test skipped). Regression coverage includes identity, stale responses, focus fallback, shortcut collision handling, semantic contrast against representative opaque light/dark grounds and local Files dispatch.
- Native Qt Quick Test, Quickshell and the Hyprland compositor are unavailable in this environment. No live reload, screenshot review, actual compositor focus test, or frame-time measurement was performed. Verify Super+Space by typing immediately after opening and check keyboard focus returns to the previous client on dismissal. Exercise Files and the previews with a real Qt/Wayland installation.
- Six inherited Cycle 29 files are absent in the supplied baseline: `scripts/awww_options.py`, `scripts/bench_reload_cache.py`, `scripts/profile_reload.py`, `settings/WallpaperDaemonSettings.qml`, `tests/cycle29.test.cjs`, `tests/test_cycle29.py`. Restore these from the original Cycle 29 archive or a trusted complete recovery tree before a live reload. The inventory intentionally preserves these historical gaps rather than fabricating replacements. Other local inventory drift is also retained.

## Applying

Stop the live shell before editing and back up the tree. Check the archive’s before fingerprints against your exact baseline before extracting. Use `make verify-cycle` and `make test` after extraction; `make preflight` must pass before starting or reloading. The delta does not contain nested Caelestia, personal settings, virtual environments, caches or unchanged files.
