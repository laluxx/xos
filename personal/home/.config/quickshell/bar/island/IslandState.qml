// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   I S L A N D   S T A T E                                                │
// │   decides which layer the island is showing                              │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick

import "../../services"
import "../../components/IslandPresentation.js" as Presentation
import "../../components/IslandNavigation.js" as Navigation

// Arbitration for the island, separate from how any layer looks. Layers are
// ranked, and the island shows the highest one that currently wants the
// screen:
//
//     panel         opened by the user      until dismissed
//     notification  something arrived       until it expires or is closed
//     transient     volume, brightness…     shown, then expires
//     summary       the pointer rests on it  until it leaves
//     modules       nothing happening       always available
//
// A notification outranks a transient, which only confirms something the user
// just did. The summary sits just above rest because it only restates what was
// already true. Adding a layer means giving it a rank.
//
// There is one of these per screen, and only the live one arbitrates: an
// island that is not stays at rest, whatever arrives.
QtObject {
    id: root

    // Whether this island is the one being worked on (`Bar.live`). A panel, a
    // notification or an OSD on two screens at once is one thing shown twice,
    // so every layer above rest belongs to the live island alone.
    property bool active: true

    // "transient" on its own is a reserved QML keyword, hence the prefix.
    readonly property string layerModules: "modules"
    readonly property string layerNotification: "notification"
    readonly property string layerOsd: "osd"
    readonly property string layerPanel: "panel"
    readonly property string layerSummary: "summary"

    // How long a transient event holds the island before it falls away.
    readonly property int transientDuration: 1800

    // Reload feedback is independent of the volume OSD preference. A busy
    // panel never loses its keyboard or content to a developer notification.
    property bool reloadPending: false
    property bool reloadError: false
    property string reloadLog: ""
    readonly property bool showingReload: root.layer === root.layerOsd && root.reloadPending
    property bool transientActive: false

    property string transientIcon: ""
    property string transientLabel: ""
    property real transientProgress: -1

    // Output-local navigation owns plain entries only. Panels and workers are
    // never retained by history; losing this output revokes every entry.
    property var navigation: Navigation.initial()
    readonly property var entry: navigation.current
    readonly property string openPanel: entry?.panelId ?? ""
    readonly property bool canBack: navigation.history.length > 0
    readonly property int historyLimit: Math.max(0, Math.min(16, SettingsService.islandNavigationHistory))
    property int navigationRevision: 0
    property string navigationKind: "close"
    property bool navigationFromExpanded: false
    onHistoryLimitChanged: navigation = Navigation.reduce(navigation, {type:"trim"}, historyLimit)

    // Set by the island while the pointer has rested on it long enough.
    property bool summary: false

    readonly property string layer: Presentation.layer(root.active,
        root.openPanel !== "", !SettingsService.gameMode && NotificationService.active, root.reloadPending,
        root.transientActive, root.summary)

    readonly property bool expanded: root.openPanel !== ""

    // Handing the island to another screen puts this one back to rest at once:
    // the layer is already forced above, and what is left is the state behind
    // it, which would otherwise come back when the island returned.
    onActiveChanged: {
        if (root.active)
            return
        if (root.openPanel === "files" && IslandFilesService.picking) IslandFilesService.cancel()
        root.close()
        root.summary = false
        root.transientActive = false
        root.expiry.stop()
        root.reloadPending = false
        root.reloadExpiry.stop()
        root.reloadDeadline.stop()
    }

    // A queued success/failure is shown for a full dwell after the panel or
    // application notification clears. Bound its total lifetime as well.
    onShowingReloadChanged: {
        if (root.showingReload) root.reloadExpiry.restart()
        else root.reloadExpiry.stop()
    }
    readonly property Timer reloadExpiry: Timer {
        interval: root.reloadError ? 5000 : 2600
        onTriggered: root.reloadPending = false
    }
    readonly property Timer reloadDeadline: Timer {
        interval: 30000
        onTriggered: root.reloadPending = false
    }
    function requestReload(failed: bool): bool {
        if (!root.active) return false
        root.transientActive = false
        root.expiry.stop()
        root.reloadError = failed
        root.reloadPending = true
        root.reloadDeadline.restart()
        if (root.showingReload) root.reloadExpiry.restart()
        return true
    }

    readonly property Timer expiry: Timer {
        interval: root.transientDuration
        onTriggered: root.transientActive = false
    }

    // A transient event arriving while a panel is open is dropped rather than
    // queued: by the time the panel closes the value would be stale, and
    // showing it then would look like a ghost.
    readonly property Connections osd: Connections {
        target: OsdService
        enabled: root.active

        function onRequested(icon: string, label: string, progress: real): void {
            if (root.openPanel !== "" || root.reloadPending || !OsdService.showsOnIsland(progress))
                return
            root.transientIcon = icon
            root.transientLabel = label
            root.transientProgress = progress
            root.transientActive = true
            root.expiry.restart()
        }
    }

    function navigate(action: var): bool {
        if (!root.active && action.type !== "close") return false
        const next = Navigation.reduce(root.navigation, action, root.historyLimit)
        if (next === root.navigation) return false
        if (action.type === "focus" || action.type === "trim") { root.navigation = next; return true }
        root.navigationFromExpanded = root.expanded
        root.navigationKind = action.type
        root.navigation = next
        root.navigationRevision++
        return true
    }

    function open(panel: string, kind = "open", context = {}): bool {
        if (!root.active || !root.navigate({type:kind, panelId:panel, context:context})) return false
        // A panel takes over immediately; whatever was flashing is now noise.
        root.transientActive = false
        root.expiry.stop()
        // The notification goes too, without being marked as acted on: opening
        // a panel is not the same as answering what was on screen.
        NotificationService.dismiss()
        root.summary = false
        return true
    }

    function close(): void { root.navigate({type:"close"}) }
    function back(): bool { return root.navigate({type:"back"}) }
    function rememberVisit(key: string, context: var): void {
        if (root.entry) root.navigate({type:"focus", instanceId:root.entry.instanceId, focusKey:key, context:context})
    }
    function clearHistory(): void { root.navigation = Navigation.reduce(root.navigation, {type:"trim"}, 0) }
}
