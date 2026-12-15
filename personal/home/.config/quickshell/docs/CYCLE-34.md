# Cycle 34 — File Workspace

A directory is now a workspace, not just a list of launch targets.

## Files, selection and navigation

- Back/forward history records successful directory visits; bookmarks are explicitly saved in the existing settings store.
- Ctrl-click toggles paths, Shift-click extends a range, Ctrl+A selects up to 64 visible entries. Keyboard selection follows the same policy.
- Sort folders-first by name, newest modified, or largest file. Show optional byte-size labels and asynchronously loaded raster thumbnails (disabled by default).
- Directory entrance fades use the shared motion role and respect reduced motion.

## File operations

- Create folders or empty files, rename, copy, cut, paste, and confirm moves to Trash. Clipboard staging is internal to the file workspace, not the system clipboard.
- The independent worker serializes batches, reports partial success, preserves symlinks and refuses replacement, self-copy and special-file copies. Copies are staged before atomic no-replace publication; moves use Linux renameat2 and refuse cross-device transfers. Trash uses `gio trash`, without permanent-delete fallback.
- A running operation survives panel dismissal; locking clears selection, navigation history, clipboard and picker state, suppresses its result, and prevents new operations. Already accepted operations may finish.
- Copying does not preserve extended attributes, ownership, hardlink relationships or timestamps. There is no progress/cancellation or protection against concurrent filesystem writers; use a full file manager for those workflows.

## Picker and system integration

- Super+Alt+F opens Files; Super+Alt+L opens the versioned changelog.
- Ctrl+C/X/V stage and paste; F2 renames; Delete prompts for Trash. Alt+Left/Right navigate history while the list owns focus.
- `qs ipc call files pick ticket files "$HOME"` opens multi-file mode; `qs ipc call files result ticket` returns a selected `paths` array (single-file and directory modes retain `path`). The picker remains shell-native, not an XDG portal replacement.
- Three searchable settings: file sort order, file details and image thumbnails. Bookmarks are stored in the existing profile settings adapter.

## Validation and limitations

Portable tests cover selection, history, bookmarks, sort, no-clobber operations, symlink identity, partial failures and missing trash support. Native Qt/Hyprland validation is required on the target desktop. The six missing historical Cycle 29 files remain reported by preflight.
