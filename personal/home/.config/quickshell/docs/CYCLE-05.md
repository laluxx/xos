# Cycle 05 — Focus and interaction architecture

Applies after Cycle 04. The nested `caelestia/` checkout is a read-only design
reference, including the user's local modifications. No settings defaults or
explicit user preferences change. There are no removed paths.

## Design

Caelestia's `modules/drawers/Drawers.qml` couples on-demand layer keyboard focus
with a compositor focus grab; its `modules/launcher/Content.qml` gives its search
field explicit focus and restores it on session dismissal. Preserve those
principles, but do not replace Impasto's per-monitor ownership arbitration or
its distinct capture/lock behavior. The live bar remains the only owner.

`PanelFocus` is a single loaded-panel boundary. It routes cancellation and,
when enabled, unhandled directional chords. Child handlers take priority;
specialized launcher, game, media and editing keys are not replaced. Deferred
fallback requests carry a generation that becomes stale on content/ownership
changes. A fallback is allowed only inside the active focus scope and only when
no loaded descendant owns focus. Releasing a focus grab intentionally during
capture or lock must not be treated as an outside click. The actual compositor
focus-grab event ordering still requires runtime validation.

Generic spatial routing is intentionally enabled only in the control centre,
when not arranging it. It works with visible, enabled, tab-focusable controls,
intersects clipped ancestor bounds, prefers overlapping directional lanes, and
never wraps across panel edges. It does not automatically scroll offscreen
controls into view. Focused text editors are exempt from fallback traversal.
Specialized child controls (e.g. sliders) retain their own keys. `QuickTile`
uses Return for its primary action (open details or toggle), and Space toggles.
Top-row session actions use the same 250–3000 ms confirmation policy as the
session panel; focus loss disarms, and repeated keyboard presses are ignored.

Launcher grid movement no longer crosses row boundaries. Down into an incomplete
row clamps to its last cell; subsequent up uses the current column. List movement
still wraps. A result identity is `(kind,id)`, restored on same-query refresh
only if unique; changes of query, missing or duplicate identities select the
first row. Anonymous results do not claim a stable identity. Pointer selection
uses scene coordinates so stationary pointer events during delegate movement
are less likely to overwrite keyboard selection. Actual Wayland pointer/focus
behavior needs native testing.

## Verify, install, and exercise locally

Before installing, extract the delta into a temporary directory and use its
verifier against the existing configuration:

```sh
stage=$(mktemp -d)
tar -xzf quickshell-cycle-05.tar.gz -C "$stage"
python3 "$stage/quickshell/scripts/cycle_delta.py" \
    --root "$HOME/.config/quickshell" --stage before
```

Only if the verifier succeeds, extract the delta under `~/.config` and run:

```sh
cd ~/.config/quickshell
make check && make verify-cycle && make doctor
make lint-interaction
qs -p "$PWD/shell.qml" ipc call shell reload
make bind
qs -p "$PWD/shell.qml" ipc call panel focus
```

`panel focus` reports panel name, keyboard ownership, scope focus, loaded content,
spatial routing status and generation only; no search term, artwork or track data.

Native smoke tests:

- Super+X opens the same launcher as the dock button; search immediately, then
  move via Ctrl+N/P/F/B. Ctrl+G closes. Open again and check search focus.
- In an emoji grid move across the last column and into a partial bottom row.
- Hold the pointer stationary while moving selection or changing the query.
  Physically moving the pointer should again select a hovered result.
- Open controls; use Ctrl+N/P/F/B to move between visible focusable controls.
  On sliders, left/right should change the value rather than leave the slider.
  Test Enter and Space on expandable and nonexpandable tiles.
- Enter arranging mode; Ctrl+G should first leave arranging, not close the island.
- Open session and controls power buttons; do not actually confirm shutdown.
  A rapid double press must not execute; moving focus away must disarm.
- Open a panel, start capture, cancel it, and verify focus is restored. Try a
  monitor handoff and an outside click. The focus diagnostic should agree with
  the visible panel. Test lock behavior in a disposable session if available.
- Settings search: Escape/Ctrl+G clear a nonempty search; a second press closes.

Portable Node and Python tests exercise policy and source wiring only. Qt/QML
runtime, native focus and layer surface behavior, actual global shortcut dispatch,
and timing remain local verification tasks. No native execution is asserted.

Rebuild the deterministic delta with `python3 scripts/cycle_delta.py --pack /tmp/cycle05.tar.gz`.
