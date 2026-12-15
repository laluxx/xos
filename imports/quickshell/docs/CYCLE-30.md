# Cycle 30 — stabilization milestone

This release is an incremental overlay over Cycle 29. No profile settings are reset, no shader packages are replaced, and the original `caelestia/` is untouched. The cumulative recovery package includes all changed paths from Cycles 01–30, plus its integrity index. It is an overlay, **not** a replacement for the original archive. Stop Quickshell before installing; never reload through a partially applied archive.

## Workspace rendering

- Sparse model keyed by actual workspace ID; the seven visual styles share the same delegates. An ordinary style change does not rebuild the model. A group/occupancy change retains outgoing delegates until their fade completes, bounded to at most `max(10, desired.size)` outgoing slots. Extreme churn can force an immediate retirement to enforce this bound.
- One critically damped vector trajectory drives all seven style weights. Retargeting changes the destination without resetting position or velocity. The displayed weights are projected into the simplex; derivative continuity is not guaranteed at projection boundaries or at exact final settlement. Reduced motion and hidden presentation snap intentionally.
- One shape per slot, lazy text loaders, a sliding active plate and existing app icons, wheel, context menu, per-screen numbering, grouped workspaces and Super-held numbers. Roman/Kanji fall back to decimal outside 1–99. Preview tiles omit app icons to keep style selection cheap; the actual workspace app-icon setting is unchanged.
- Shape styles load no glyphs at rest. Written styles load one glyph per visible slot at rest. During a rapid alphabet transition, multiple glyphs can coexist until their weights settle. The style clock runs only while moving; per-slot focus and presence clocks remain dormant except for relevant transitions.
- Capsule shadow sizes are quantized to 64×16 logical-pixel buckets. This trades limited extra transparent pixels for fewer resize events during morphs; actual texture allocations are backend-dependent.
- Workspaces previews are loaded only on the corresponding settings tab.

The old model instantiated one delegate for every ID in the span `S`. The new steady-state delegate count is `V`, where `V` is the number of visible workspaces, plus bounded outgoing slots during transitions. Candidate discovery visits the fixed slots and occupied/active IDs rather than `1..S`. Sorting candidates costs O(C log C), where C is their count; sorted-model reconciliation is O(V + outgoing + new). Visibility predicates still use existing service lookups, so this is not a claim that all discovery is linear or that small spans are faster. Animation state itself has seven values and seven velocities, O(1) in workspace count; geometry and text layout remain O(V) per changed frame.

`make bench-workspaces` measures the pure ID discovery policies using equal JavaScript realms and synthetic spans. It is not QML construction, GPU frame timing, or startup latency. The small-span case can cost more in JavaScript because of the Set and sorting; the resource benefit is not constructing hidden delegates. `make performance-status` now reports each active workspace strip's delegate count and style-clock state. Hidden bar surfaces should have no workspace strips.

Workspace glyph faces are registered as a sibling QML type so delegates can resolve them during a reload. If a live configuration reload fails, click the island's “Reload failed · see log” message to expand a selectable, scrollable view of Quickshell's error details.

## Spotify Liked Songs

Open the island's Media player and use the heart button or `C-l`. Spotify's standard MPRIS controls do not provide library mutations; the optional service uses the official Web API, not automation of the Spotify UI, guessed song titles, or local-only favourites. Only selected Spotify tracks with a validated URI are eligible. A confirmed check is required before a toggle; the heart fills only after the API confirms success. A track change invalidates the known status; stale replies are discarded using URI and player track identity. The request worker is on-demand, single-flight, with no repeating poll. A failed check/mutation does not retry automatically. After a timeout, check the state before retrying a mutation. Reopen the panel or press the check button to refresh changes made in Spotify itself.

One-time setup (requires Spotify developer app access; development-mode app owner must have Premium and authorized account access under Spotify's current rules):

1. Go to https://developer.spotify.com/dashboard and create/select your application. Enable Web API access and add `http://127.0.0.1:8765/callback` exactly to its allowed redirect URIs.
2. From the configuration directory, run `make spotify-login CLIENT_ID=YOUR_CLIENT_ID`. Complete the browser authorization. The worker uses PKCE S256, random OAuth state and a loopback-only callback, and asks only for `user-library-read user-library-modify` scopes. No client secret is needed.
3. Reopen Media. Press Like or Ctrl+L once its saved state is known. Unknown state causes a check, not a mutation.
4. To remove local credentials, `make spotify-logout` (does not revoke the app's permission in your Spotify account; revoke it there separately if desired).

Tokens are stored outside the configuration and release archives in `$XDG_STATE_HOME/quickshell-spotify/tokens.json` (fallback `~/.local/state`), mode 0600 in a 0700 directory. This is private filesystem storage, not encrypted keyring storage. The worker never sends credentials to QML, writes them to command arguments, or follows HTTP redirects. It serializes local requests using a lock and refreshes expired credentials. Real account authorization, the remote API and the MPRIS metadata from your installed Spotify client require native validation. If Spotify access is unavailable, the normal media player remains fully usable; no misleading local favourite is recorded.

References: https://developer.spotify.com/documentation/web-api/tutorials/code-pkce-flow ; https://developer.spotify.com/documentation/web-api/concepts/redirect_uri ; https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide ; https://developer.spotify.com/documentation/web-api/concepts/quota-modes ; https://developer.spotify.com/documentation/web-api/reference/check-library-contains ; https://developer.spotify.com/documentation/web-api/reference/save-library-items ; https://developer.spotify.com/documentation/web-api/reference/remove-library-items .

## Dock edge visibility

With “Hide until pointed at” and “Only over windows” enabled, the dock stays revealed on an empty workspace and retracts only when a visible normal or currently shown special-workspace window intersects its capsule. Fullscreen windows still hide it independently.

## Desktop wallpaper cycling

Double-clicking an empty desktop area advances through the same wallpaper collection shown by the Appearance panel (`Super+T`). The `grow` transition originates at the pointer and uses the existing 144 FPS, 200-step reveal.

## Final local acceptance procedure

1. With Quickshell stopped: install the delta on a known Cycle 29 tree, or use the recovery installer with the cumulative overlay. Inspect the plan first if any local files differ. The installer refuses unknown modifications.
2. `make release-check` (portable tests, local import preflight, incremental and cumulative integrity). `make check-native` is mandatory for native QtTest and focused lint on the installed Qt/Quickshell environment. The development container has neither QtTest nor qmllint nor a running Wayland shell.
3. Start `qs -p "$PWD/shell.qml"`. Open settings with Super+comma from another workspace and confirm the same window relocates. Change each workspace style, hold/release Super repeatedly, scroll, click, change groups and switch screens. Check that `make performance-status` shows a settled style clock and only visible delegates. Toggle the bar and game mode; compare snapshots.
4. Open the media island, test the Spotify heart, change tracks rapidly, then hide the island. Verify ordinary playback, seeking and lyrics. If authorization is unavailable, check that the error state is shown and playback still works.
5. Verify Super+X, Super+C, Super+D, command minibuffer and Pomodoro; check wallpaper selection/transition; switch visualizer profiles and enter/leave game mode. These behaviors are covered by existing portable regression tests but need real compositor acceptance.
6. Run `make profile-shell` for idle and `python3 scripts/profile_shell.py --seconds 15 --label gaming` for gaming. The profiler now rejects a generation change during steady-state sampling. `make profile-reload` deliberately reloads the live shell; do not use it with unsaved edits or a running shell command. Run `make bench-workspaces` for a portable reference and compare native measurements under identical workloads.

No native startup, rendering, audio capture, Spotify requests or reload measurements were performed in the container. Do not interpret the passing portable suite as a native startup guarantee.
