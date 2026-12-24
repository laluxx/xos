# Cycle 39 — Launcher reliability, semantic navigation & file transactions

Incremental release against the supplied December 16 snapshot **after applying Cycle 38**. The first priority is the reported Super+Space open-then-close regression; the scheduled filesystem operations pass also advances.

## Launcher and focus

- Return to a single compositor focus mechanism: on-demand layer keyboard focus with the established Hyprland focus grab. Cycle 38's additional exclusive layer request could compete with that grab. Outside-click dismissal, lock/capture suspension and output ownership remain intact. This is a reasoned fix for a plausible source-level failure, not a confirmed live diagnosis.
- The native launcher global shortcut, `panel launch` and legacy `panel apps` now open rather than toggle. Duplicate opening events in the same mode preserve the current query, do not reconstruct the panel, and refocus its editor. Repeated Super+Space will no longer deliberately close the launcher: Escape, Ctrl+G, outside click, the dock toggle and explicit `panel toggle launcher` remain dismissal paths.
- Super tap requires a matching press timestamp, consumes the release once and is also open-only. A pending reset timer is stopped at the next press. The old unmatched-release fallback is intentionally removed; the Super-alone feature requires both workspaceNumber press and superTap release bindings if enabled.
- Search entry is enabled independently of animation and focus is explicitly restored at the loaded/navigation boundary and when the panel focus scope receives focus. The existing `panel focus` IPC now reports `entryFocused` (actual editor activeFocus), without exposing query text.
- New semantic mode rail for Apps, Universal, Windows, Desk, Clipboard, Calculator, Timer and Emoji. Clipboard respects its availability setting; narrow tiles show icons, wide tiles show labels. The rail shares mode-switch logic with Alt mode chords and is included in panel height math. Its surfaces and selection transition reuse theme motion and contrast-adjusted semantic inks; reduced motion remains authoritative. Highlight resize now uses the same motion policy as movement. Shared island panel headers have a consistent tinted icon tile.

## File transactions and interaction

- Selection, staged copy/cut and rename/trash confirmation capture the exact snapshot identity (device, inode, size, mtime and ctime) of regular files, directories and symlink objects. Preview eligibility remains restricted to regular files. Refresh drops selections whose identities changed; the mutation worker refuses missing/malformed identities or replaced operands. Paste never silently rebinds a previously staged path.
- Confirmation lists the first three filenames and a count for the rest, focuses Cancel for trash, and Escape dismisses the confirmation locally. Cut entries are dimmed; semantic file-type icon tiles, selected row tint, and keyboard focus border make selection and pending operations distinguishable. Operation progress is distinguished from directory reading. Clear staged copy/cut from the action strip or shortcut.
- Atomic no-replace destination publication, independent per-item results, unsupported special-file rejection and GIO trash (no permanent-delete fallback) are preserved. Cross-device moves remain refused. The new snapshot check protects against stale user selections, not adversarial concurrent filesystem writers: a path can still be changed between the check and a pathname-based syscall, directory descendant changes are not comprehensively pinned, and no security sandbox or general undo is claimed. Picker/portal integration remains Cycle 40.

## Keyboard map

The existing opt-in `make bind-workspace-plan` / `make bind-workspace` commands now offer these additional or consolidated chords. Occupied, repeating, device-specific or ambiguous bindings are reported and not replaced. Existing utility installer bindings for terminal and changelog use the same command identity.

| Global chord | Action |
| --- | --- |
| Super+Space | Launcher, open-only |
| Super+E | Files (existing) |
| Super+Alt+K / B | Keys / Board (existing) |
| Super+Alt+T / L | Terminal / Changelog (existing utility chords, consolidated) |
| Super+Alt+N / P | Notes / Pomodoro |
| Super+Alt+I | Control centre |
| Super+Alt+U / W | Universal / Window search |

| Local chord | Action |
| --- | --- |
| Ctrl+E / T / J in launcher | Files / Terminal / Keys |
| Alt+A/D/W/C/E/T/M/U in launcher | Apps / Desk / Windows / Clipboard / Emoji / Timer / Calculator / Universal |
| Ctrl+Shift+N in Files | New folder |
| Ctrl+Alt+N in Files | New file |
| Ctrl+D in file list | Toggle bookmark |
| Ctrl+Shift+X in file list | Clear staged clipboard |
| Alt+Home in Files | Home directory |
| Escape in confirmation | Cancel confirmation |

## Validation and application

- 457 JavaScript tests passed. 111 Python tests discovered: 110 passed, one optional Pillow test skipped. New tests exercise the production launcher opening function under repeated dispatch, matching and stale Super release, actual key dispatch, immutable mutation operands, stale replacement rejection, file/link/directory identity, and collision-safe shortcut recognition.
- Native Qt Quick Test, Quickshell and Hyprland are unavailable in this environment. No live reload, actual keyboard focus, rendered screenshot or frame-time claim is made. Six inherited Cycle 29 files remain missing (`scripts/awww_options.py`, `scripts/bench_reload_cache.py`, `scripts/profile_reload.py`, `settings/WallpaperDaemonSettings.qml`, `tests/cycle29.test.cjs`, `tests/test_cycle29.py`); restore them from trusted prior material before live reload. Unrelated inherited inventory differences are preserved.
- Back up your installed tree and verify before fingerprints against Cycle 38. Apply this overlay from the parent of `quickshell/`, then `make verify-cycle`, `make test`, `make preflight`. Resolve inherited preflight errors before live reload. Run `make bind-workspace-plan` and optionally `make bind-workspace` in the actual compositor session; this adds only free runtime chords and does not edit persistent configuration.
- Live acceptance: press Super+Space once, release both keys, immediately type a query and ensure it remains open; invoke the same chord again and ensure the query is unchanged. Check `qs -p "$PWD/shell.qml" ipc call panel focus` (expect `panel: launcher`, `focus.entryFocused: true`). Test Escape, outside click, dock toggle, capture, lock and monitor switch; confirm focus returns to the previous client. Inspect `hyprctl binds -j` if the chord uses a custom `panel toggle launcher` instead of `panel launch` or the native launcher action. The installer will not overwrite a custom binding. Test all mode tiles, narrow and wide layouts, light/dark themes and motion disabled before judging visual quality.
