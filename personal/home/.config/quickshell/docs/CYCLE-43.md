# Cycle 43 — Media interaction and global transport

A quieter media workspace, with less optional chrome by default. Artwork, lyrics,
cover rotation, artwork accents, advanced actions, remaining time and keyboard
seek increment are independent persistent settings in Settings → Modules → Media
player. Artwork decode and panel-specific lyrics subscription are demand-driven;
other visible shell surfaces may still independently request lyrics. The artwork
and lyrics columns disappear in narrow layouts, and the island becomes narrower
when lyrics are disabled. Motion obeys the existing theme policy.

The seek track now previews the pointer position locally and commits exactly once
on release, rejecting invalid coordinates or a changed track identity. Streams
without a duration remain unseekable. Transport controls are keyboard-focusable;
player chips support keyboard activation and long identities elide. The time display
supports hours and optional remaining time. Stale lyric responses are rejected.

The existing global palette can execute Play/Pause music, Next track, Previous
track, Seek forward and Seek backward when supported by the active player.
Activation checks the current media identity and capability. Transient media
operations are not persisted as recent actions. Super+Space continues to open the
idempotent global palette introduced in Cycle 42.

Local player keys: Space play/pause; arrows left/right seek (configured 1–30 s,
default 5); Shift+arrows seek three times the increment; Up/Down previous/next;
Ctrl+Left/Right switch player; Ctrl+C copy title/artist; Home/End seek endpoints;
Ctrl+L Spotify library when supported. Existing Ctrl+N/P/F/B navigation retained.
Optional global Super+Alt+Shift+F9/F10/F11 previous/play-pause/next, installed
only on free chords via make bind-workspace. This avoids the visualizer F-key bank.

Validation: portable tests include actual QML function bodies for catalogue and
capability dispatch, interaction edge cases and configuration wiring. Native QtTest
adds the same interaction policies; isolated headless smoke now opens the media
panel as well as checking startup, global search and file panel transitions.
Native test execution is blocked in the release build environment: Qt 6 Quick
Test, Quickshell, Sway and bubblewrap are missing. No live MPRIS, compositor focus,
rendering or frame timing result is claimed. This is a release candidate.
Unrelated missing Cycle 29 files and baseline drift are preserved.
