# Cycle 49 — strict local validation and wallpaper preview

- Preserve the applied Cycle 48 appearance changes and reconcile their inventory against the active tree.
- Keep the wallpaper preview at 100% on first paint; each fade resets only after swapping to the same visible image.
- Keep current wallpaper daemon and reload tooling. Do not recreate the Cycle 32 wallpaper-settings export, unavailable original Cycle 29 tests or orphaned Cycle 47 staging helper/test; record those already-absent paths as audit-only retired history.
- Run the contour geometry policy independently of Quickshell-only services. Keep the optional shader probe lazy so the Shapes backend remains usable.
- Permit the isolated Sway smoke test to use a signature-verified package extracted outside the configuration through `SWAY_ROOT`.
- Pin Caelestia reference values in local test fixtures so clean worktrees do not depend on the nested checkout.

## Validation

- `make test`: 498 JavaScript tests and 127 Python tests passed.
- Native Qt Quick: 127 passed, 0 failed. Headless Quickshell startup, palette IPC, and file/media panel smoke passed in isolated Sway.
- `make verify-stack`: 487 cumulative paths, 0 errors, 0 local changes.
- Cycle 49 archive: 9 paths verified against the frozen Cycle 48 baseline. The broader QML lint targets completed with nonfatal warnings in inherited files.
