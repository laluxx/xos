# Cycle 45 — keyboard-first desktop

Focused keyboard release candidate against Cycle 44. The separate reload/startup repair is deliberately not incorporated: no changes to `shell.qml`, `Commands.qml`, the reload handler, motion engine, or launcher appearance defaults. Existing local changes from another repair should be merged, not overwritten with a tar overlay.

## Global bindings

50 distinct proposed chords and IPC actions: 49 new chord slots relative to the preceding optional shell banks, plus the requested Super+Shift+U reassignment. Super+U is untouched. The requested usage panel is the existing `screentime` panel (foreground application use by day, week, month), not the `stats` panel. All actions refer to existing IPC endpoints. A player, capture tool, app or service may be unavailable at runtime.

`make bind-power-list` prints the offline catalogue. `make bind-power-plan` inspects the actual compositor. `make bind-power` installs only free chords, verifies each change, and skips occupied, duplicated, keycode-ambiguous, modal or flagged chords. It checks live IPC first and does not reload, write a persistent compositor file, or unbind anything. It reports exit status 2 when any requested chord was blocked. `make bind-usage` limits the operation to the requested usage chord. These are session bindings; for persistence, edit your own compositor config after reviewing conflicts. `python3 scripts/bind_power.py --emit lua` or `--emit hyprlang` produces reviewable configuration candidates; add `--usage-only` for just the one chord. Do not source the entire output without reviewing existing bindings. The older `bind-more` installer now also uses the usage action for Shift+U, preventing reinstalling the previous universal-search mapping.

If the old optional Super+Shift+U universal-search chord is installed, the new installer reports `legacy-usage-conflict` rather than layering two callbacks. Remove/replace only that existing chord in your compositor config (or use the native global action `screentime`) and rerun the usage installer. Universal search remains accessible through Super+Space and the other universal search chords. The old optional Lua callback is opaque; it is not automatically removed.

## Emacs-style navigation

- The shared C-h guide explicitly acquires local focus when opened and restores its owner when dismissed. No new compositor keyboard grab is created. C-n/C-p move through shortcut rows, skip group headings, clamp at both ends and reveal the selection; the highlight works even in a non-scrollable guide. C-v/M-v page, arrows and Page Up/Down work, C-g/Escape/C-h dismiss. Key-repeat is permitted for movement but not dismissal. Tab/Backtab move through guide rows.
- Launcher, Keys workspace, Session, dock context menu and Settings all use the same guide; the search fields reserve their mapped chords before competing Qt shortcuts, except during input-method composition. The normal launcher still gives its editor focus.
- Files: C-n/p from search enter the results list, C-n/p in the list select adjacent rows, C-f enters a directory, C-b goes to its parent. Directory navigation is not repeated on hold; C-f does not choose a file or execute it. C-g dismisses a file confirmation or Quick Look before it can dismiss the whole island.
- Changelog: C-n/p move through versions, C-f focuses the article, C-b focuses the version filter. Read-only reader: C-n/p scroll, C-v/M-v page. Floating Keys overview: C-n/p scroll, C-v/M-v page, C-g closes. Existing notes, board, media, overview and other existing Emacs-aware views retain their local mappings.
- No compositor-wide bare Control bindings: this deliberately leaves external applications, terminal sessions, password entry and ordinary text editing in control of their own Emacs shortcuts.

## Native test gates

`make check-keyguide-native` stages the actual KeyGuide and Keymap unchanged with lightweight theme tokens, then sends real Qt key events in an offscreen Qt Quick Test. Tests cover focus handoff, row movement when all rows fit, overflow, pagination, competing shortcuts and focus restoration. `make check-headless` exercises the full configuration in isolated Wayland. Both require native dependencies and must be run before reloading. The portable tests exercise the mapping, conflict checks and row movement, not live rendering or Hyprland events.

## Portable validation

487 JavaScript tests and 121 Python tests discovered; 120 Python tests passed and one optional test skipped. Native KeyGuide and full Wayland startup checks were attempted but unavailable (missing Qt 6 Quick Test, Quickshell, Sway and bubblewrap). Six inherited missing files and 18 unrelated inventory differences remain. No live compositor verification is claimed.

## Complete catalogue

```text
SUPER + SHIFT + U            Application usage history    panel open screentime
SUPER + CTRL + A             Appearance                   panel open appearance
SUPER + CTRL + B             Bluetooth                    panel open bluetooth
SUPER + CTRL + C             Controls                     panel open controls
SUPER + CTRL + D             Task board                   panel open board
SUPER + CTRL + E             Files                        panel open files
SUPER + CTRL + F             Packages                     panel open packages
SUPER + CTRL + G             Games                        panel open games
SUPER + CTRL + H             Keyboard help workspace      panel open keys
SUPER + CTRL + I             Motion inspector             panel open motionInspector
SUPER + CTRL + J             Changelog                    panel open changelog
SUPER + CTRL + K             Camera                       panel open camera
SUPER + CTRL + L             Night light                  panel open nightlight
SUPER + CTRL + M             Media player                 panel open player
SUPER + CTRL + N             Notes                        panel open notes
SUPER + CTRL + O             Overview                     panel open overview
SUPER + CTRL + P             Pomodoro                     panel open pomodoro
SUPER + CTRL + Q             Session                      panel open session
SUPER + CTRL + R             Recording controls           panel open record
SUPER + CTRL + S             Sound                        panel open sound
SUPER + CTRL + T             Terminal                     panel open terminal
SUPER + CTRL + U             System statistics            panel open stats
SUPER + CTRL + V             Virtual machines             panel open machines
SUPER + CTRL + W             Wi-Fi                        panel open wifi
SUPER + CTRL + X             Microphone                   panel open microphone
SUPER + CTRL + Y             Brightness                   panel open brightness
SUPER + CTRL + Z             Development servers          panel open servers
SUPER + CTRL + SHIFT + A     Application search           panel search apps
SUPER + CTRL + SHIFT + B     Clipboard search             panel search clipboard
SUPER + CTRL + SHIFT + C     Calculator search            panel search calculate
SUPER + CTRL + SHIFT + D     Desktop action search        panel search desk
SUPER + CTRL + SHIFT + E     Emoji search                 panel search emoji
SUPER + CTRL + SHIFT + F     Universal search             panel search universal
SUPER + CTRL + SHIFT + G     Timer search                 panel search timer
SUPER + CTRL + SHIFT + H     Window search                panel search windows
SUPER + CTRL + SHIFT + I     Screen annotation            panel annotation
SUPER + CTRL + SHIFT + J     Command runner               panel command
SUPER + CTRL + SHIFT + K     Previous track               panel mediaAction media-previous-track
SUPER + CTRL + SHIFT + L     Play or pause                panel mediaAction media-play-pause
SUPER + CTRL + SHIFT + M     Next track                   panel mediaAction media-next-track
SUPER + CTRL + SHIFT + N     Seek backward                panel mediaAction media-seek-back
SUPER + CTRL + SHIFT + O     Seek forward                 panel mediaAction media-seek-forward
SUPER + CTRL + SHIFT + P     Capture region               capture open region
SUPER + CTRL + SHIFT + Q     Capture window               capture open window
SUPER + CTRL + SHIFT + R     Capture screen               capture open screen
SUPER + CTRL + SHIFT + S     Settings                     settings summon
SUPER + CTRL + SHIFT + T     Launcher settings            settings open launcherOled
SUPER + CTRL + SHIFT + U     Theme palette                panel open palette
SUPER + CTRL + SHIFT + V     Power controls               panel open power
SUPER + CTRL + SHIFT + W     Pet workspace                panel open pet
```
