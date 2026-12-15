# Cycle 06 — Coordinated rendering and visual feedback

Applies after Cycle 05. The nested `caelestia/` remains a read-only reference.
No removed files or changes to saved user profiles. New preferences are added
with conservative defaults: workspace trails off (the original Caelestia
preference), wallpaper zoom 100%, render quality balanced.

## Design and integration

- `DynamicIsland` now sizes its loaded panel to destination geometry; the outer
  capsule animates and clips it. This avoids reflowing internal layouts on each
  morph frame. Panel content entrances run after Loader.loaded. The two top
  radii directly derive from the animated main radius, and the radius target
  depends on destination height rather than animated height. Collapsed content
  cannot receive pointer input while a panel is expanded. Closed panels are
  destroyed immediately, especially session/auth actions and service subscribers.
  No claim of a live old-panel exit crossfade: a future frozen snapshot may
  address this without retaining interactive state. The clip remains rectangular.
- Caelestia `components/StateLayer.qml` and `StyledClippingRect.qml` inspire a
  pointer-origin ripple using the existing Quickshell.Widgets ClippingRectangle.
  Radius reaches the farthest corner; the 0.08 opacity and two-stage expansion
  then fade use the shared semantic enter/feedback curves. The mask is visible
  only during the effect, and cancels on disabled feedback or zero motion. This
  does not introduce a new shader dependency. GPU allocation and batching need
  native profiling; the clipping item still exists while hidden.
- `modules/bar/components/workspaces/ActiveIndicator.qml` supplies the two-edge
  trail idea and double trailing duration. Horizontal geometry is clipped to the
  strip. This opt-in applies to stable sliding dot slots only; ordinary written
  and dot plates keep the non-trailing behavior. The original vertical text-mask
  colorization and previous-slot-specific clipping are not copied.
- `StyledText.qml` inspires `AnimatedLabel`: fade out, replace with the latest
  target, fade in. Rapid changes are coalesced; returning to the current label
  reverses the exit. Media title/subtitle and wallpaper status use this control;
  ticking clocks and counters do not. Hidden or unavailable cover artwork no
  longer spins, and zero motion disables spinning.
- The wallpaper uses the existing two-slot state machine. Presentation reports
  committed artwork separately from pending decode/transition and failure. Zero
  duration commits immediately (including a change to zero during an active
  fade). Zoom scales the composed effect, not the image decoder. Balanced uses
  half logical dimensions; Full uses full logical dimensions with blurMultiplier
  1 and the same blurMax 48. Qt's MultiEffect documentation describes the larger
  radius/lower-quality tradeoff of blurMultiplier; visual blur equivalence is
  approximate, not a measured match. A full-size effect has roughly four times
  the logical pixel area, not necessarily four times actual memory/time. The
  decoded image limit remains 1024x1024. The GPU mode changes only when explicitly
  selected; it does not automatically toggle as the blur slider moves.
- Settings and desktop share the same artwork renderer. Settings preview uses a
  rounded clipping rectangle, disables collapsed controls during its exit, and
  avoids showing a new track's title while its artwork is still pending. Saved
  wallpaper and palette are not changed. Existing Spotify metadata integration
  remains source-specific and opt-in; no new Web API or external service.

## Preflight and install

```sh
stage=$(mktemp -d)
tar -xzf quickshell-cycle-06.tar.gz -C "$stage"
python3 "$stage/quickshell/scripts/cycle_delta.py" \
    --root "$HOME/.config/quickshell" --stage before
```

If verification succeeds:

```sh
tar -xzf quickshell-cycle-06.tar.gz -C "$HOME/.config"
cd "$HOME/.config/quickshell"
make check && make verify-cycle && make doctor
make lint-render
qs -p "$PWD/shell.qml" ipc call shell reload
make bind
```

Native smoke-test matrix:

1. Super+X, Super+C, dock launcher and island transitions: rapidly open/close,
   switch panels, change launcher query, switch appearance/palette aliases.
   Inspect focus after each. Ensure no clipped child takes clicks outside the
   capsule, session confirms are cleared, and the notched upper corners land
   without a delayed second animation. Test on a narrow and a wide display.
2. Under Caelestia visual preset click a pill, button, switch, and tile at the
   edge and center; ripple stays inside the rounded shape, and the click still
   fires once. Disable motion during ripple. Impasto visual preset remains flat.
3. Settings > Bar: enable Workspace indicator trail with sliding dots. Switch
   adjacent and nonadjacent slots, rapidly reverse direction, change groups and
   test on multiple monitors. Disable the trail to recover the ordinary plate.
4. Settings > Appearance > Wallpaper > Music wallpaper: enable Spotify art,
   change track quickly, pause, stop, disconnect, and try a bad or missing URL.
   Adjust blur/brightness/saturation/zoom; compare Balanced and Full on actual
   monitors. Preview should report pending and failed artwork truthfully. Set
   motion to zero during a crossfade; it must commit without a running animation.
   Confirm desktop editing continues to show the ordinary wallpaper.
5. Open the full media panel; change tracks during the label exit and entrance.
   Verify only the latest title remains. Stop or hide a spinning cover, and
   verify reduced motion prevents rotation. Check typography with your fonts.

`make check` tests numeric policy and source integration, not the native QML
scene graph. No native Quickshell, qmllint, Wayland compositor or GPU benchmark
was available in the build environment. Run the smoke matrix locally before
assuming visual quality or timing. Settings/profile content is not exported.

Rebuild deterministically: `python3 scripts/cycle_delta.py --pack /tmp/cycle06.tar.gz`.
