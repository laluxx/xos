# Developing the active Quickshell configuration

The top-level Impasto configuration is the implementation. The nested
`caelestia/` checkout is a read-only visual and interaction reference.
Keep personal profile settings and unrelated local changes intact. Port
reference behavior into the active services and QML components.

## Task tree and acceptance gates

- [ ] Release foundation
  - [x] Recover the exact available Cycle 33 files and preserve their history.
  - [x] Derive strict before/after manifests from frozen snapshots.
  - [x] Generate cumulative inventories without hiding inherited drift.
  - [x] Verify archive contents independently and make packaging reproducible.
  - [ ] Recover the six missing Cycle 29 paths from their original source or
        archives; do not invent replacements and mark them historical.
  - [ ] Reconcile each inherited inventory mismatch against provenance and
        intended personal changes. A strict stack check is the acceptance gate.
- [ ] Island interaction
  - [x] Cycle 35: bounded route history, contextual actions, shared reader and release lookup.
  - [x] Cycle 36: shared active-frame driver, bounded motion inspector, retarget configuration, native interruption harness.
  - [x] Cycle 37: named terminal sessions, demand-driven transcript reader, one-use verified cwd handoffs and session discovery.
  - [x] Cycle 38: bounded read-only Quick Look, launcher entry focus, file navigation chords and optional workspace bindings.
  - [x] Cycle 39: idempotent launcher open, single compositor grab, mode rail, snapshot-checked file operations and workspace shortcuts.
  - [x] Cycle 40: OLED-first configurable launcher, selection motion and keyboard navigation, acknowledged picker tickets and CLI; external XDG portal backend remains deferred.
  - [x] Cycle 41: compact annotation tools, swept erasing, transactional object editing and additional launcher appearance controls.
  - [x] Cycle 42: global command palette, Cycle 40 syntax recovery and isolated native smoke-test harness (native execution pending).
  - [ ] Future: live compositor profiling and privacy-safe outgoing visual snapshots if justified.
  - Consolidate navigation, focus restoration, keyboard behavior, dismissal,
    lock transitions and panel replacement into shared policies.
  - Exercise back/forward and rapid panel switching, including switching while
    an operation is running. Keep panel-local state and service-owned state
    distinct.
  - Make the changelog reachable by its dedicated binding and keep every
    release's visible changes documented in `docs/CYCLE-NN.md`.
- [ ] Motion and performance
  - [x] Reader search policy benchmark (`make bench-reader`); measure native layout separately.
  - Reuse theme motion roles and easing tokens. Measure interrupted transitions,
    frame cost and allocations before adjusting durations or curves.
  - Test reduced motion, multiple refresh rates, scaling and panel geometry.
    Keep expensive work outside animation bindings and use asynchronous loads
    with bounded caches when appropriate.
  - Add focused native harnesses for behavior that portable JS tests cannot
    establish.
- [ ] System integration
  - Validate Hyprland bindings and IPC contracts against the actual compositor
    configuration. Preserve profile-specific commands and defaults.
  - Keep subprocess lifetimes, stale callbacks, cancellation and error state
    explicit. Use isolated fixtures for file, terminal and network services.
  - Test startup, monitor changes, lock/unlock and service failures in an
    isolated instance before applying live changes.

The release foundation is a dependency for each later cycle. Island work can
proceed with portable tests while the historical recovery is investigated,
but a missing historical file is still a release-stack defect. Native checks
and measurements are required before declaring desktop behavior correct.

## Cycle workflow

1. Freeze the active tree before modifying it. For example, from the top-level
   configuration, create a snapshot outside the watched tree:

   ```sh
   baseline=$(mktemp -d)
   tar --exclude='./caelestia' --exclude='./caelestia.tar.gz' \
     --exclude='./.git' --exclude='./.terminal-python' \
     --exclude='./.terminal-python-stage-*' --exclude='__pycache__' -cf - . |
     tar -xf - -C "$baseline"
   ```

   Retain the previous release inventory. If historical repair is necessary,
   keep an original pre-repair snapshot and a second snapshot after exact
   recovery; use the recovered one as the development baseline. Do not change
   either snapshot during the cycle.

2. Inspect the existing callers and service boundaries, assign file ownership
   for concurrent work, then implement and test each branch of the task tree.
   Run targeted portable tests while iterating. Add a cycle changelog covering
   behavior, verification and unresolved limitations.

3. Run portable and native checks as appropriate. `make test` runs Node and
   Python suites; `make preflight` checks structural consistency;
   `make verify-stack` additionally rejects inventory drift. Run
   `make check-native` on a suitable Qt/Quickshell installation. These
   checks do not authorize a live reload.

4. Generate metadata after all intended edits are complete. The first command
   is read-only. Replace the cycle identifier with the next cycle number.

   ```sh
   python3 scripts/release_cycle.py generate --cycle 35 --baseline "$baseline"
   python3 scripts/release_cycle.py generate --cycle 35 --baseline "$baseline" --write
   ```

   The manifest lists additions and changes including executable-bit changes
   and the generated inventory. The inventory retains original introduction
   cycles and the expected fingerprints of unchanged historical files.
   Review all warnings. A changed path with prior local drift is explicitly
   reported; untouched drift and missing paths retain their old fingerprints.
   The current manifest cannot hash itself, and the cumulative inventory
   cannot hash itself or the current manifest. Existing later historical
   manifest files are carried in the delta when changed or recovered.

   To include exact recovery in the delta, pass
   `--recovery-baseline "$original"` to both generate commands.
   The generator verifies recovered tracked files against the prior inventory;
   the original snapshot provides the archive's before fingerprints. Verify
   against that original snapshot in the next step. The prior inventory must
   be identical across the original and recovered snapshots.

5. Package outside the active tree and independently verify both sides:

   ```sh
   python3 scripts/release_cycle.py pack --cycle 35 \
     --output ../quickshell-cycle-35.tar.gz
   python3 scripts/release_cycle.py verify --archive ../quickshell-cycle-35.tar.gz \
     --baseline "$baseline" --root .
   ```

   For an included recovery delta, substitute the original snapshot for
   `$baseline` in the verify command. Verification checks canonical archive
   paths and metadata, duplicate members, exact manifest membership, payload
   SHA-256 and executable modes, inventory consistency and (with both trees)
   that no changed file has been omitted. Packing writes a temporary archive,
   validates it, then publishes it with an atomic rename. Repeated packing of
   the same inputs yields identical bytes with the same Python/zlib version.

   `make verify-cycle` remains a useful independent check of the live
   after fingerprints. A valid incremental archive does not prove a clean
   cumulative installation: the latter requires `make verify-stack`.

## Release protocol boundaries

The overlay protocol does not represent deletions. The generator refuses to
package one; define and test a removal-aware installer before introducing
tombstones. `retired` inventory entries are audit-only: a path can be
classified retired only when it is already absent from both the frozen
baseline and live tree. They never instruct an installer to delete a file.
Hidden files, Python bytecode caches, the nested reference checkout and its
ignored `caelestia.tar.gz` snapshot are excluded from the active release scan.
Visible symlinks and special files are refused. The release tool expects a
stable tree while scanning and writing metadata; the two metadata files are
replaced separately, so an interrupted write requires regenerating before
packaging.

Cycle 47 restores the current `awww_options.py`, `bench_reload_cache.py` and
`profile_reload.py` contracts. The Cycle 32 removal of
`settings/WallpaperDaemonSettings.qml` and the unavailable original Cycle 29
tests remain retired historical paths; current reload-tool behavior is
covered by `tests/test_reload_tools.py`. Their original Cycle 29 contents were
not reconstructed.

Cycle 49 also retires the absent Cycle 47 `scripts/stage_release.py` helper
and `tests/test_stage_release.py`: no active Makefile, script, documentation
or test caller exists, and neither source is in the supplied release archives.

## Shared reading surface

Use `components/IslandReader.qml` for long-form read-only text. Set
`documentText`, `documentKey` for document identity, `markdown` for trusted
local Markdown, and `streaming`/`followTail` for live logs. The caller owns
the data; the reader owns selection, search and scrolling. Do not use the
reader for interactive PTYs or mutable note/task editors. The default text
limit is 262,144 UTF-16 units and search stores at most 2,000 match ranges.
Use `make test-navigation` and `make bench-reader` when changing its policy.

Cycles 42–50 document their workflows and validation in `docs/CYCLE-*.md`.
Reuse the same reader for new document and log surfaces.

## Island motion and diagnostics

`MorphGeometry.js` owns bounded geometry interpolation and the retarget
contract. `IslandMotion.js` owns pure opacity tracks and fixed-capacity
frame interval statistics. `DynamicIsland.qml` samples all island tracks
on a single demand-driven clock. Panel objects are destroyed immediately
on replacement; only the new panel owns input when its reveal begins.
Use `make bench-motion BASELINE=/path/to/frozen/previous/tree` for comparable
policy benchmarks. `make check-reader-native` stages the actual reader
with lightweight chrome and theme stubs for stock Qt Quick Test.

For real desktop animation intervals after a verified live reload, open
Motion inspector from the desk launcher. Record, exercise transitions,
return, stop and refresh. Alternatively use `qs ipc call panel motionProfile
start` / `status` / `stop` / `reset`. The ring retains the last 512 active
intervals; it is output-local, stops recording on monitor handoff or lock,
and never runs a polling timer. It does not measure GPU rendering latency.

Use `IslandPanelHeader` for panels that need consistent navigation and
responsive action overflow. The reader outline supports ordinary Markdown
headings; verify layout with native tests before claiming new rendering
performance.

## Terminal sessions and diagnostics

`IslandTerminalService` owns PTY sessions and ephemeral labels. The worker
projects terminal cells; `TerminalSession.js` validates request identity and
payload limits. Scrollback is a bounded, selectable snapshot of retained
physical rows, not an original stdout log. The shared reader owns search,
selection and scrolling. Directory handoffs explicitly read the session
shell's Linux `/proc` working directory and consume a one-use grant; never
parse prompts or infer a foreground application's directory.

`make terminal-deps` installs pinned optional dependencies into the hidden
project-local `.terminal-python` directory when system pyte is unavailable.
The worker only probes existing packages at startup. `make test-terminal`
exercises the real PTY when pyte is available; `make bench-terminal` compares
full row projection with cached projection and measures bounded snapshots.
Keep full-screen terminal compatibility, alternate screen, live cell
selection, IME and splits on the roadmap until they have reliable tests.

## Files Quick Look and launcher polish

`FilePreview.js` binds a request to the selected regular-file snapshot;
`island_preview.py` reads a bounded snapshot without following a final
symlink, and `IslandFilePreview` discards stale results and stops its
worker on teardown. Text uses IslandReader. Raster decoding is optional
(Pillow), bounded, and strips metadata. Do not send preview content to
search history or persist it in settings.

`LauncherVisual.js` centralizes semantic roles and adjusts ink against
the island ground. The active mode, selection plate, icon tile, source
label and inspector share the same role policy. Motion uses the existing
semantic tokens and the search input owns keyboard focus before reveal.
`make bind-workspace-plan` is read-only; `make bind-workspace` adds only
free runtime compositor chords. Native or conflicting binds are left alone.
