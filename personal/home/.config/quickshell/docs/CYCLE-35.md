# Cycle 35 — Connected Island & Shared Reader

The island now has an explicit navigation route and a common long-form reading experience, backed by reproducible release tooling.

## Highlights

- A bounded, output-local route remembers contextual visits and semantic focus without retaining panel trees.
- One `IslandReader` powers release notes, reload diagnostics, command output and archived notes. Search, zoom, copy and scrolling use the same controls.
- Exact Cycle 33 recovery is included in this delta because the live Cycle 34 installation had skipped those files.

## New features

- Files can open a new terminal in the validated current directory; Terminal can browse its launch folder. Back restores the previous panel, available session identity and saved directory/filter without replaying side effects.
- Launcher desk queries `cycle 35` or `changelog 35` open local release notes; the reader reports missing versions.
- Reader supports Markdown, plain text, monospace or caller-supplied fonts, literal case-sensitive/insensitive search, cyclic matches, copying, zoom, page scrolling and optional live tail following.
- Archived notes retain handwriting while gaining selectable text and find; editable notes and the PTY keep their specialized editors.

## Architecture

- `IslandNavigation.js` provides pure bounded route transitions and instance-scoped visit updates. `IslandState.qml` owns the route; `DynamicIsland.qml` applies context to the current loaded entry.
- `IslandActions.js` defines contextual action contracts and validates live capabilities and source identity.
- `IslandReader.qml` owns transient reading state; `ReaderPolicy.js` owns deterministic match and viewport calculations. Callers retain content ownership.
- File picker cancellation survives a lock without retaining selected paths. Terminal sessions retain their independent lifecycle.
- `release_cycle.py` derives strict before/after metadata and cumulative inventory, packages deterministic deltas and independently verifies payloads. `DEVELOPMENT.md` records the evolving task tree and workflow.

## Motion and interaction

- Geometry still uses the existing retargetable morph. The incoming content reveal stops on reduced motion or removal; a delayed navigation callback cannot intentionally reactivate an old entry.
- Outgoing visual trees are destroyed immediately for input and service ownership. A true outgoing/incoming crossfade and native frame profiling remain Cycle 36 work.
- Reader uses the existing themed controls and scrollbar, with selection-preserving tail follow and bounded viewport reveal.

## Performance

- Search is demand-driven, literal and capped at 2,000 matches. The reader bounds documents to 262,144 UTF-16 units, coalesces publication at 35 ms and debounces find at 100 ms; ordinary plain-text appends avoid replacing the entire document.
- `make bench-reader` measures the JS search policy only. On the development host, 262,144-unit inputs had median 0.049–0.174 ms and p95 0.073–0.464 ms in three scenarios. No native frame-time or compositor benchmark is claimed.

## Settings and shortcuts

- Island utilities: panel history limit (0–16, default 8), restore focus, contextual handoffs, log text size (10–24 px), follow live log output. Existing changelog text size remains the Markdown base.
- `Ctrl+Shift+Backspace` previous panel; `Ctrl+Shift+O` Files/Terminal contextual handoff; `Ctrl+F` find, `F3`/`Shift+F3` next/previous, `Ctrl+=`/`Ctrl+-` zoom, `Ctrl+0` reset, `Ctrl+Home`/`Ctrl+End` jump.
- `Super+Alt+T/F/L` terminal/files/changelog. The utility installer recognizes Hyprland 0.57's opaque exec dispatcher representation; all three descriptions were observed in the running compositor after installation. The bindings are runtime-only unless installed persistently by the user's compositor configuration.

## Bug fixes

- Recovered exact Cycle 33 terminal frame, panel, worker, test and metadata files from its archive; preserved the newer Cycle 34 overlapping versions.
- Command reader focus no longer routes search/selection keys through the command input's execution handler.
- Native lint targets prefer the Qt 6 executable where installed.

## Validation

- Recovered baseline: 416 Node tests passed; 84 Python tests ran, one skipped.
- Cycle 35: portable Node and Python suites, reader/navigation Qt Quick harnesses, focused Qt 6 lint and release verification. The full native suite has one reproduced baseline failure loading the Quickshell core plugin from `tst_contour.qml`; all other native cases pass (101 passed including test setup/teardown).
- Native harnesses exercise the actual Qt JavaScript engine, document offsets, read-only appends and the Loader/focus lifetime pattern; they do not constitute live shell interaction or visual verification.

## Known limitations

- Six historical Cycle 29 paths remain missing; inherited local inventory drift remains visible. The strict stack gate is not clean.
- Terminal folder handoff is the launch directory, not a live shell cwd. Cycle 37 will address supported shell integration.
- Search highlights the current match, not every match simultaneously. Live output is bounded upstream and a rolling replacement may invalidate a selection. Very large documents are capped explicitly. No native frame-time measurements yet.
- A live shell reload was not forced because inherited preflight errors remain. Live visual and compositor interaction checks are still required.
- The delta uses the original incomplete live Cycle 34 snapshot as its before fingerprint set, including the recovery changes. A fully reconstructed Cycle 33/34 tree may already contain those recovery payloads; compare exact files and use an overlay only after reviewing the manifest. The existing overlay format cannot express deletions.

## Installation

Archive: `quickshell-cycle-35.tar.gz`. Check the baseline against `docs/cycle-35-manifest.json`, back up local edits, apply the overlay to the active top-level configuration, then run `make verify-cycle` and `make preflight`. Do not overwrite the nested Caelestia reference. Resolve inherited preflight errors before a live reload.
