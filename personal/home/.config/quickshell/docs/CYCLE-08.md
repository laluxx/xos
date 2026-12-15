# Cycle 08 — Executable key browser and shortcut integration

Apply to the Cycle 07 tree. No profile or compositor configuration is rewritten.

## Interaction

Open the existing Keys island or floating Keys window. The Actions view is now
an executable browser. All / impasto / Yours filters include the actual
registered keys. Search by description, group or key. C-n / C-p or arrows move
selection, PageUp / PageDown move a viewport, C-k / Return activate, C-g closes; Escape clears the floating
window search first. C-f / C-b retain normal text-cursor behavior in the search
field. The rail shares the launcher's geometry and wheel behavior. Tap a row
with the mouse to execute; dragging the list never runs a row. The floating
window retains the compact read-only Overview mode. Settings > Keys remains a
rebind editor, not an executable menu.

Known shell actions use exactly the same handler as GlobalShortcut. Island
panel actions switch directly to the target, without a collapse/reopen cycle.
Unknown Lua callbacks (`__lua`) are intentionally unavailable. The compositor
only publishes opaque callback metadata: do not infer an action from its label.
Known shell descriptions are the existing Impasto contract; if you repurpose
those descriptions for different custom actions, give them unique names.
Release/hold/mouse/submap/device-specific and context-sensitive actions are not
replayed. Legacy `exec` and explicit numeric workspace dispatch are supported
on versions that implement the legacy dispatch API. Arbitrary configured
commands require a deliberate second activation after 250 ms and before 3 s.
Focus loss, changing selection, or expiry cancels confirmation. A compositor
error is reported in the browser, which stays open for external actions.

## Optional modern Hyprland bridge

For custom Lua shortcuts whose callbacks you own, load the included module once
from your external Hyprland configuration and replace the relevant `hl.bind`
with `actions.bind`. Only register context-independent actions (e.g. launch an
application), not actions targeting whichever window is focused or physical
press/release handlers. Registered actions require confirmation in the browser.
The callback remains the same for the physical key and browser. The existing
binding must be replaced, not duplicated. Example:

```lua
local actions = dofile(os.getenv("HOME") .. "/.config/quickshell/integrations/hyprland-actions.lua")
actions.bind("kitty", "SUPER + RETURN", function()
    hl.dispatch(hl.dsp.exec_cmd("kitty"))
end, { description = "Applications: Open Kitty" })
```

No external keybindings were supplied in the original archive, so the bridge
is not automatically installed. It is not a keyboard injector. It exposes
only explicitly registered callback identifiers in the compositor's own Lua
context. Unknown or duplicate registered IDs are rejected. Lua callbacks must
not block the compositor event loop. See the Hyprland Binds / Dispatchers docs:
https://wiki.hypr.land/configuring/core/binds/
https://wiki.hypr.land/configuring/core/dispatchers/

## Local validation

Before extraction, run the current release verifier with the Cycle 08 manifest
and `--stage before` if you have local edits. Then apply the incremental archive.

```
make check && make verify-cycle && make verify-stack
make check-native
make lint-keys
```

Native smoke tests: start or reload the top-level shell. Open Keys and search
for `launcher`; press C-k; confirm the same top panel as the dock button opens.
Use Super+X and Super+C, open Keys again, select the session action with C-n and
activate; verify no logout/reboot is triggered. Scroll with the wheel, drag the
rail, and ensure no action fires. Test filtering, empty results, a live bind
refresh and the floating window's Overview/Actions switch. On supported legacy
binds or opt-in Lua actions, verify confirmation, rapid click rejection and
errors for unavailable callbacks. Validate the optional bridge using a harmless
application launch first. Never test destructive actions simply to validate UI.

Portable policy and integration tests do not establish QML type resolution,
Wayland focus delivery, native performance, or the Lua bridge's runtime behavior.
The isolated QtTest checks real key dispatch if Qt Quick Test is installed; it
does not load the full Quickshell configuration. Native startup is still a
local acceptance gate. No new runtime dependency is mandatory.
