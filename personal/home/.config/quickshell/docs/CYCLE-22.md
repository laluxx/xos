# Cycle 22 — rendering lifecycle and observability

## Contracts

- One live perimeter surface owns one audio subscription, independent of its
  enabled edges. Sample previews never subscribe. A live surface with no
  usable strips releases its subscription. Silence does not release it: the
  next audio frame must be able to wake the renderer.
- Optional afterimage, ribbon and reflection loaders are active only during
  visible presentation (including the opacity fade). The primary shader stays
  resident. Glow layers follow the same visibility policy. No shader ABI change.
- Capture linger is cancelled when another consumer arrives. Queued stdout
  frames received while capture is inactive are discarded. ASCII frame parsing
  rejects oversized lines before splitting; this does not bound SplitParser's
  upstream buffering.
- Diagnostic counters are mutable and sampled via IPC rather than exposed as
  per-frame reactive QML properties. No amplitude history, output names or
  artwork identities are collected. A fixed histogram records QML frame-clock
  intervals; its p95 is a bucket upper bound (null for no samples or overflow).
- Resource counts describe planned visible shader passes and glow source
  textures, not GPU draw calls, allocation, or intermediate MultiEffect buffers.
  DPR is used for the automatic texture estimate; explicit reduced-resolution
  texture dimensions are expressed in pixels. A live settings preview is counted
  if subscribed; synthetic previews and legacy strips are excluded.

## Local verification

Stop the running shell, apply the delta over Cycle 21, then run:

```
make check && make verify-cycle && make verify-stack
make check-native
qs -p "$PWD/shell.qml"
```

From another terminal, play music, then inspect:

```
qs -p "$PWD/shell.qml" ipc call visualizer status
make probe-spectrum
```

The probe samples twice, rejects counter resets or a changed epoch and reports
rates per second. It does not record audio or screenshots, change settings, or
start/reload the shell. It is not a GPU or compositor FPS benchmark.

Suggested manual matrix: all edges / one edge / none; two monitors; live and
sample previews; all effects enabled; silence after decay; game mode; lock;
rapid toggling of settings and Super+D. Check that subscriptions follow live
surfaces, effect pass estimates go to zero after a hide-in-silence fade, and
playback resumes without a capture restart solely due to silence. `hideSilence`
false intentionally keeps the visual presentation active. Compare native
screenshots manually; no automated GPU screenshot baseline is supplied.

Native Qt/Wayland/Cava are unavailable in the release-building environment.
The isolated QtTest added here exercises the JS diagnostics in Qt when run
locally; it is not an end-to-end shell or GPU rendering test.
