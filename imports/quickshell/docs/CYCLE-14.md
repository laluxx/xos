# Cycle 14 — Local keymaps and contextual keyboard discovery

Apply over Cycle 13, or use the Cycle 14 cumulative recovery archive and installer.
No profile migrations, new runtime dependencies, or nested Caelestia changes.

## Interaction

- C-h or the keyboard icon opens a contextual, grouped shortcut guide in the
  launcher, dock context, session panel, executable key browser, or settings
  sidebar. Settings keyboard help is scoped to the sidebar search field, not
  arbitrary settings editors. C-g, Escape, C-h, or the close button dismisses it.
- C-n/C-p, arrows, PgUp/PgDn scroll the guide. The guide is read-only; activation
  commands are consumed while it is open. No second window or keyboard grab.
- C-k activates session actions using the existing confirmation guard. Opening
  help disarms confirmation. Session and launcher grow for help and restore
  their original geometry on dismissal.
- C-l selects launcher/key-browser search text; C-r opens recent actions even
  from another launcher mode. C-s and M-n/p operate in universal mode. Returning
  from an explicitly private universal source clears its search text rather
  than carrying it into another source.
- Existing Super+X (open applications), Super+C and optional binds unchanged.
  Existing Ctrl+N/P/F/B navigation retained. IME composition bypasses the
  launcher control-key dispatch. Settings text fields retain their own keys.

## Architecture

`components/Keymap.js` defines local descriptors (semantic ID, chord, scope,
capability gate, repeat policy and display label). The launcher, dock, session
and key browser consume them for control/meta dispatch and discovery. Settings
uses the descriptors for discovery and its help entry, retaining existing search
and tab handlers. Qt's dedicated arrow/Return handlers and older specialist
panel maps remain in place. `KeyGuide.qml` is URL-loaded only on demand; guide
rows come from the active keymap, including available numbered actions. It
uses existing theme colors and semantic entrance motion. This is not yet a
user-editable keymap or delayed prefix-sequence which-key implementation.

## Validate

```
make check && make verify-cycle && make verify-stack
make lint-keymap
make check-native
```

Portable checks cover collisions, repeat policy, IME matching, capability
filters, number bounds, guide isolation and missing static QML source URLs.
Four older source-contract tests were updated for the new dispatcher while
retaining the underlying behavioral assertions. Native QtTest is a policy
check using Qt constants; actual visual/focus behavior requires the live shell.

### Native smoke test

1. Start the top-level shell in foreground if stopped; otherwise reload it.
2. Super+X, type an application query, C-h, scroll, C-k (must do nothing), C-g.
   Query and result selection should remain. C-k now activates normally.
3. C-. then C-h: verify only current context shortcuts appear; C-g closes only
   help, a second C-g closes context. Test Alt+number on a harmless action.
4. Open universal search; C-s and M-n/p work. From an explicit private source,
   cycle away and verify the old search text is not carried over.
5. Super+C: C-h opens help, C-g returns. Select a destructive action with C-n,
   C-k once, then C-h/C-g. Confirmation must have cleared; do not actually
   confirm shutdown or logout during the smoke test.
6. Right-click dock app; test help with wheel, keyboard and mouse close.
7. Open key browser and settings; focus search then C-h. Type using an IME with
   preedit active; normal application editing must remain unaffected.
8. Verify short displays, narrow sidebars and rapid C-h/C-g retargeting.

Native Qt/Quickshell execution is not available in the packaging environment.
No claim is made about native loading, animation frame times or focus delivery.
