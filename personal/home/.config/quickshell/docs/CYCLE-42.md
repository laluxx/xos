# Cycle 42 — Global command palette and startup recovery

## Recovery first

Cycle 40 introduced an invalid JavaScript statement in the QML lock callback of
`IslandFilesService.qml`: `root.pickerMode = "" root.directory = ...`.
The missing separator is restored; the regression test compiles the actual
callback body and rejects the broken variant. This is a confirmed syntax defect,
not proof that no other native startup issues remain.

## Global palette

Super+Space opens the global palette by default. Opening an already open palette
preserves the query; Escape dismisses it. Plain text ranks applications, public
desktop actions, workspace doors, settings, windows, media and saved locations.
For example `annotatite` finds the executable Screen annotation action, rather
than an annotation settings page. This is inspired by the supplied documentation
site's command palette, with a single search field, result-type cues and direct
keyboard activation. Saved locations include Home and bookmarks; this is not a
recursive filesystem or file-content index. Clipboard and notification contents
are available only in explicitly selected scopes. Ordinary global search does
not execute arbitrary shell commands or automatically send queries to the web.

Use Alt+A for applications, Ctrl+Space to return to all sources, Alt+X for
annotation, Ctrl+S for source selection, Ctrl+R for recents, and Enter to execute
the selected result. Existing scoped modes, configured prefixes and file navigation
remain available. Search uses bounded typo matching with transposition support,
semantic aliases and a capped empty-query suggestion list. Hidden palettes do not
compute their global result catalogue.

Seven new persistent controls: global default, fuzzy matching, source rail,
web fallback, saved locations, top search field and selected Enter hint. Defaults
are global, fuzzy, locations, top field and Enter hint on; source rail and web
fallback off. The prior OLED and reduced-motion choices remain intact.

## Validation and release gate

Portable tests: 474 JavaScript passed; 113 Python passed, one optional skipped.
`make check-headless` starts the actual shell on isolated headless Sway with
software rendering, a private D-Bus session and temporary home. It checks startup,
IPC, the annotation search, duplicate open and file panel transitions, and prints
logs on failure. `make release-check-native` requires the existing native Qt Quick
suite, headless startup and inventory verification. Missing tools fail closed.

Native execution is **not validated** in the release build environment: Qt 6
Quickshell, bubblewrap, Sway and the Qt 6 Quick Test runner are unavailable;
package retrieval failed due to DNS. Sway cannot establish Hyprland focus-grab
behavior or native frame times. Treat this as a candidate until the native gate
passes. Six inherited missing Cycle 29 files and existing unrelated inventory
drift are intentionally not fabricated or overwritten.

On an installation with the dependencies:

```sh
make test
make check-headless
make check-native
```

Live diagnostics after a successful reload:

```sh
qs -p "$PWD/shell.qml" ipc call panel palette annotatite
qs -p "$PWD/shell.qml" ipc call panel focus
```

The palette diagnostic reports a public action identifier, not private search
result text. Expected first result: `{"kind":"action","id":"annotation"}`.
