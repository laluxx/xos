# Cycle 13 — Contextual actions on desktop surfaces

This is the second of the five launcher-focused cycles. It retains the active
Impasto configuration and the nested Caelestia reference without modifying
profiles or compositor bindings. Super+X still uses the open-only launcher
from Cycle 11; Super+C remains the session menu.

## Dock

Right-click an application. The existing dock surface now hosts a bounded,
virtualized action list, with the shared Caelestia scrollbar and state layers.
Ctrl+N/P/F/B or arrows move; Ctrl+K or Enter activates; Alt+1…9 selects an
exact visible action; Ctrl+G or Escape dismisses. Pointer clicks work as before.
The layer requests on-demand keyboard focus only while a menu is open. A menu
closes on focus loss (after acquiring focus), target disappearance, lock,
desktop editing or dock hiding. This focus behavior requires compositor testing.
The menu can launch, pin/unpin, copy the desktop ID, focus or restore a window,
minimize a single window and close the application's windows. Close requires a
second activation after 250 ms and before 3 s, tied to the exact window set.
Changing the window set invalidates confirmation. The live window list is
rechecked before dispatch. Mouse hover does not scroll the list to reveal rows.

## Workspace, media and notification contexts

* Right-click a workspace dot to open its context in the live island. The
  existing launcher provides switch, copy ID, overview and, when a focused
  window is known, move that window to the workspace. The focused address is
  captured on opening and checked again before dispatch. No move is issued if
  the address changed. Ordinary left-click and wheel behavior are unchanged.
* Right-click the artwork in the media panel, or search `?music:` then Ctrl+.
  Play/pause and track navigation are capability-gated; track/artist copy and
  the player panel are available. A changed track/player invalidates context.
* Right-click a notification in the control centre history, or explicitly
  search `?notif: text`. Open (when available), copy summary/body, or remove
  with confirmation. Notification search is not part of aggregate search,
  automatic source cycling, or recent actions. The body copy is raw text,
  including markup if present. Identity combines the notification ID and time;
  a persisted entry cannot dismiss a different live toast with a reused ID.
* Window results now offer minimize/restore, float and confirmed close, using
  the existing Hyprland service. A minimized window's primary action restores it.

The context request travels through ModuleService to the live island only.
It is consumed once by the launcher, using the stable result identity rather
than a delegate index. No synthetic key presses or second popup are used.
The regular bar notification history and system tray do not yet expose these
new context menus; their original functionality is retained.

## Install and verify

Apply the strict incremental archive atop Cycle 12, or use the cumulative
recovery archive and safe installer if any earlier files are missing. Stop the
shell before recovery. Inspect the installer plan first. Run:

    make check && make verify-cycle && make verify-stack
    make check-native
    make lint-surfaces

Restart/reload the top-level shell. If needed, `make bind` restores Super+X/C.
Native smoke tests: right-click dock applications in all three dock placements;
use keyboard navigation and cancel; open a long list of windows and scroll;
change a window set while close is armed; test workspace move with a known
focused window; switch tracks with a context open; right-click a notification
and remove a historical record; test lock and monitor switches while menus
are open. Native Wayland, Qt loading and focus delivery were not available in
the build environment. The QtTest suite is a policy test, not a compositor test.

The full perimeter audio visualizer remains planned after the launcher-focused
cycles. No new runtime dependencies or modifications to Caelestia are required.
