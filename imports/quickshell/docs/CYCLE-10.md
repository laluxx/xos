# Cycle 10 — Recoverable releases and launcher context actions

## Startup recovery

The reported `SpatialNavigation.js unavailable / File not found` is an earlier-cycle
missing-script diagnostic. The file exists in the reference Cycle 09 tree and is
in the Cycle 05/07 archives. The exact cause on the live machine is not known:
the loaded tree might differ from the installed tree, or Quickshell might fail to
resolve a present file. Do not remove the import or stub out navigation.

Use the **cumulative recovery archive** and the standalone `quickshell-install-10.py`
from outside the watched configuration. Keep the strict delta for a verified
Cycle 09 installation. Stop the target Quickshell instance before applying either
archive: a file-by-file update is not a whole-tree atomic transaction.

```sh
python3 quickshell-install-10.py quickshell-recovery-10.tar.gz --root "$HOME/.config/quickshell"
# Review the plan and resolve unknown edits first. Then, with the shell stopped:
python3 quickshell-install-10.py quickshell-recovery-10.tar.gz --root "$HOME/.config/quickshell" --apply
cd ~/.config/quickshell
make check && make verify-cycle && make verify-stack
```

The installer verifies all payload hashes, rejects unexpected paths, duplicates,
nonregular members and symlinks, and never overwrites unknown local contents or
executable modes. It updates only missing files or exact recognized prior
versions. Existing files replaced by the installer are saved to a sibling
`quickshell-recovery-*` directory. Its install log records completed changes;
if interrupted, inspect the backup and rerun the dry run. It does not alter
profiles, the nested Caelestia reference, or unrelated files. The bundle contains
all paths delivered by the cycles, not the full original configuration. Use only
trusted copies: the index is a consistency check, not a signed authenticity proof.

If the missing script is still reported after verified installation, check the
exact root and restart the correct instance, rather than hot-reloading a broken
configuration generation:

```sh
cd ~/.config/quickshell
pwd -P
ls -l components/SpatialNavigation.js
sha256sum components/SpatialNavigation.js
make verify-stack
qs -p "$PWD/shell.qml"
```

Run the final command only when the old instance is stopped. If it still fails,
return the complete foreground error and `make doctor` output. `make check-native`
requires local Qt tooling; portable tests are not native startup certification.

## Launcher context actions

- Ctrl+K activates the selected entry through the existing Enter action.
- Ctrl+O pins/unpins a selected application through the existing DockService.
- The search capsule includes a pin control for application entries, with the
  live pinned state and an accessibility label. The row's pin indicator reads
  the same state, rather than waiting for the debounced profile write.
- Selection identity is remembered before pinning (which can reorder results).
- Command chords do not execute during IME composition or autorepeat. The
  launcher remains open when toggling a pin.

The recovery release deliberately limits new QML changes to the launcher; there
are no new mandatory dependencies or edits to Caelestia. Native loading and
visual timing still need verification on the actual compositor.
