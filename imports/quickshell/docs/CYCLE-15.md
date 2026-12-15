# Cycle 15 — Result inspector and annotations

This delta extends Cycle 14; the nested Caelestia checkout remains a reference,
not a runtime dependency or a patch target. No local profiles are rewritten.

## Interaction

- `Super+X` continues to open applications, not toggle the launcher. `Super+C`
  continues to open the session menu. Run `make bind` if needed.
- `M-u` or `?` opens universal search. Its default inspector occupies a side
  column when the destination content width is at least 720 logical pixels.
- At narrower sizes the inspector becomes a compact bottom card, provided
  the result region has at least 200 logical pixels of height. If space is
  insufficient the list wins; emoji grid, help and contextual actions also
  take precedence. The usual search field always retains keyboard ownership.
- `M-i` or the info button toggles previews for this launcher session. Closing
  the launcher resets that override, not the saved preference. `C-h` discovers
  the shortcut; `C-.` opens actions for the current result. `C-k` still invokes
  the primary action. Clicking the inspector's action button is equivalent
  to opening the contextual menu for the current result.
- Settings → Launcher → Results → Result inspector: Off / Universal / Always,
  expanded island width (760–1080 px), and annotations. Search `?settings:
  preview` or `?settings: annotations` for exact destinations.

The expanded width is a request to the existing island geometry policy, not
an independently positioned window. Existing saved profile values win.

## Data and rendering boundaries

The pure `LauncherPreview.js` policy projects selected catalogue entries. The
owner enriches only the selected result from existing service properties. App
metadata includes desktop ID, category, Exec (display only), dock pin state
and known windows. Window details use existing compositor metadata, not live
capture. Workspace details show known occupancy and application classes.
Media art is tied to the current track identity; private previews require an
explicit source and disappear with the inspector on lock. Clipboard text uses
the already stored bounded preview, not a new read of the clipboard file.
Notification body is shown as plain text. No private data is added to history.
Settings show live values only for explicitly mapped controls; other settings
still show a destination and open the real control. The inspector is read-only,
not a second settings editor. Compact mode shows the first detail where
available; full facts are scrollable in side mode.

The inspector loads asynchronously decoded artwork after 110 ms of stable
image selection. It clears the previous URL immediately when the picture
changes, reuses identical public artwork, and disables Image caching for
clipboard pictures. Text changes immediately with selection (no stale-title
crossfade). A bounded semantic opacity animation provides feedback; disabled
motion stops that animation. The existing island controls outer geometry.
No new background audio or capture process is introduced.

## Verification

From the installed root:

```
make check && make verify-cycle && make verify-stack
make check-native
make lint-preview
```

`make check` is portable policy + source audit plus opportunistic native tests;
`make check-native` requires a Qt Quick Test runner and `qmllint`. Actual
Quickshell startup and visual verification are separate. Stop the old instance
before applying cumulative recovery; use `qs -p "$PWD/shell.qml"` to start
in the foreground if it is not running.

Native smoke matrix:

1. Super+X opens the dock's top launcher. Ordinary app results remain narrow.
2. M-i expands it; use C-n/p rapidly, then C-. and C-g. Selection and query
   should remain intact; the preview must not take keyboard focus.
3. M-u, search for Spotify, a workspace, a window, and a music setting.
   Verify live readings match the actual settings and artwork matches its title.
4. On a narrow output, inspect a result; compact mode must not overlap the
   list. On a short output the list should remain usable without preview.
5. Select an explicit clipboard or notification source, then leave it. Private
   details must vanish. Lock while a preview is open; no preview may remain.
6. Enable reduced motion, retarget quickly and switch to help/context.
7. Check the foreground log for missing types, binding loops and layout errors.

Native Qt/Wayland execution is not available in the build container. Policy
and packaging tests do not establish frame timing, rendering or focus delivery.
Window thumbnails, interactive settings edits, full clipboard-file reading,
animated category headers and persistent recent actions are deliberately
outside this cycle.
