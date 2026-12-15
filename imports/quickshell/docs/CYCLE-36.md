# Cycle 36 — Motion, Reading & Adaptive Island

The island's visual transitions now share one demand-driven frame clock. Reading and navigation have gained a consistent responsive toolbar, while a motion inspector provides bounded timing diagnostics for future optimization.

## Highlights

- Geometry, capsule opacity, collapsed layer reveal and expanded panel reveal share a single island frame driver.
- Active motion can be reconfigured without snapping to its destination; geometry samples use an analytic derivative instead of three curve solves.
- Shared document outline, reading progress, retained viewport anchors and improved live log selection.
- A responsive panel header provides consistent back/close actions and accessible overflow.
- A new Motion inspector is discoverable from the desk launcher.

## New features

- Changelog release filtering by version and title, keyboard navigation and quick Latest reset.
- The shared header is used by Terminal, Files, Changelog, Command, reload diagnostics and the Motion inspector.
- The reader offers a bounded outline for ordinary Markdown headings, reading progress and responsive search/outline controls. Live log publication retains a selection and viewport position when the corresponding suffix survives truncation.
- Motion inspector records the most recent 512 active Qt animation frame intervals on the current output. Record, stop, refresh and reset are explicit actions. The reader makes the report selectable and copyable.

## Architecture

- `MorphGeometry.js` owns the configuration-aware retarget contract for both geometry and `MotionScalar.qml` consumers. Cubic tangent bounds preserve velocity where feasible and exact endpoints always settle.
- `IslandMotion.js` owns content tracks, presentation phase, directional offsets and bounded interval statistics. The visual loader remains the sole owner of panel content.
- `IslandPanelHeader.qml` owns responsive action placement and keyboard reveal of overflow controls. Individual panels own their actions and service lifetimes.
- `ReaderPolicy.js` handles rendered-text outline offsets, bounded search, rolling overlap and viewport progress. `IslandReader.qml` owns transient reader state.

## Motion and interaction

- Rapid capsule reversals preserve opacity and feasible outgoing velocity. New panel reveals use short directional displacement; Back moves in the opposite direction.
- Animation preference changes retarget active geometry and scalar tracks even when their destination does not change. Reduced motion and hidden presentation settle immediately.
- Incoming panel input is gated until its reveal begins; outgoing panels are destroyed immediately. No privileged or service-owning outgoing view is retained for animation.
- Scroll anchors survive text zoom and reflow. Passive log search updates no longer intentionally jump the viewport or replace an unrelated selection.

## Performance

The same 10,000 independent Caelestia geometry samples were benchmarked against frozen Cycle 35 using alternating runs (15 each): median 134.63 ms before, 72.53 ms after; p95 169.43 ms before, 81.50 ms after. Sampled position checksums matched. This is a JavaScript policy benchmark, not a GPU or compositor measurement.

The native Qt harness exercises the frame clock through interruption and verifies it stops when tracks settle. Runtime instrumentation is disabled by default; only active animation intervals are recorded when explicitly enabled.

## Settings and shortcuts

- Island utilities → Directional panel reveal is a persisted, searchable preference (default on). The existing reduced-motion preference overrides animated reveals.
- Desk launcher: search `motion inspector` to open the new utility.
- IPC: `qs ipc call panel motionProfile start`, `status`, `stop`, `reset`; `qs ipc call panel open motionInspector`.
- Existing reader and previous-panel shortcuts are preserved.

## Bug fixes

- Fixed same-endpoint motion preference changes being ignored by active scalar and island geometry segments.
- Fixed reader search navigation on publication, backward initial match selection and retained log selection/scroll anchors.
- Responsive header avoids overlapping title and actions, keeps close/back stable and reveals keyboard-focused overflow actions.
- Command panel now participates in contextual panel history, with a shared header and explicit back action.

## Validation

- Portable suite: 439 Node tests passed; 93 Python cases ran, one skipped.
- Full native suite: 109 passes (including setup/teardown), one inherited failure in `tst_contour.qml` because the installed standalone Qt runner cannot load Quickshell's core plugin.
- Isolated reader harness: 5 passes using actual reader source and lightweight theme/control test doubles; responsive header geometry/focus tested similarly by the Python suite.
- Focused Qt 6 lint targets completed with existing warnings. `make bench-motion`, `make bench-reader`, `make test-navigation`, `make check-reader-native` are repeatable tools.

## Known limitations

- No full live compositor reload, rendering verification or GPU/frame-time comparison was performed. The inspector reports Qt animation intervals only; use it after repairing the historical stack and reloading.
- Outgoing panels are released immediately for lifecycle and privacy correctness. This release uses fade-through and directional entry, not a retained outgoing panel crossfade. A privacy-safe bounded snapshot approach remains future work if justified.
- The reader outline is conservative and heuristic for unusual Markdown or duplicate body lines; it does not claim a full Markdown AST.
- Six historical Cycle 29 files and existing unrelated inventory drift remain unresolved. Strict preflight and stack verification are therefore not clean.

## Installation

Apply `quickshell-cycle-36.tar.gz` over the verified Cycle 35 tree after checking the manifest's before fingerprints and backing up local changes. Run `make verify-cycle`, `make test`, and `make preflight`. Do not reload until historical preflight errors are resolved. The nested Caelestia reference and personal settings are preserved.
