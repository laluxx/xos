# Cycle 47 — local validation recovery and wallpaper preview

- Start `awww-daemon` from the saved format, layer, namespace, cache and quiet settings; query the same namespace before starting to avoid duplicates.
- Restore explicit reload profiling through the shell generation IPC. Reload and cache benchmark commands require `--apply`; timings distinguish request-to-ready time from the shell's initialization metric.
- Start the wallpaper transition preview at 100% revealed. Each loop swaps the underlay at the matching endpoint, then advances from 0% to 100%.
- Load the optional Quickshell shader probe only when the GPU renderer is requested. The standalone contour policy test no longer loads Quickshell services.
- Allow the isolated headless smoke test to use an externally extracted Sway runtime through `SWAY_ROOT`; packages remain outside the configuration tree and are mounted read-only.
- Reconcile inherited inventory drift against the frozen Cycle 46 tree. The obsolete Cycle 32 wallpaper-settings export and unavailable original Cycle 29 tests are marked audit-only retired paths; the overlay still does not delete files.
