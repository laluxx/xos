// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   S E T T I N G S   W I N D O W                                          │
// │   settings window · a regular, movable window                            │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import Quickshell
import Quickshell.Io
import "../services"

import "../components"
import "../components/SettingsSearch.js" as Search
import "../components/SettingsSummon.js" as Summon
import "../theme"

// Settings is a window rather than an island panel, so the bar and island stay
// visible and react live while their own settings change.
//
// It is an xdg-shell toplevel, not a layer surface: Hyprland moves, resizes,
// focuses and closes it like any other window, and draws its rounding and
// shadow. `windowrules.lua` floats and sizes it, matched on the title.
FloatingWindow {
    id: root
    CornerGuard {}

    // Kept in sync with `visible` both ways, so closing the window from the
    // compositor resets it and it can be opened again.
    property bool shown: false

    property string pendingSetting: ""
    function openSetting(id: string): bool {
        if (!Search.destination(id)) return false
        root.pendingSetting = id
        root.open()
        if (content.item) root.deliverSetting()
        return true
    }
    function deliverSetting(): void {
        if (!content.item || root.pendingSetting === "") return
        const id = root.pendingSetting
        root.pendingSetting = ""
        content.item.openSetting(id)
    }
    signal summonRequested()
    property string summonStatus: "idle"
    function open(): void { root.present(false) }
    function present(toggleHere: bool): void {
        if (LockService.locked) return
        root.summonRequested()
        if (!root.shown) { root.shown = true; return }
        if (summoner.running) return
        root.summonStatus = "pending"
        const request = Summon.request(Number(Quickshell.processId), toggleHere)
        if (!request) { root.summonStatus = "failed"; return }
        summoner.command = ["hyprctl", "eval", request]
        summoner.running = true
    }
    Process {
        id: summoner
        stdout: StdioCollector {
            onStreamFinished: {
                root.summonStatus = text.trim().toLowerCase() === "ok" ? "requested" : "failed"
            }
        }
        onExited: Qt.callLater(() => { if (!summoner.running && root.summonStatus === "pending") root.summonStatus = "failed" })
    }
    function close(): void { root.shown = false; if (summoner.running) summoner.running = false }
    function toggle(): void { root.present(true) }

    // Island panels are opened by the shell, not by this window.
    signal panelRequested(string panel)

    // Matched by the window rule in `windowrules.lua`.
    title: "Settings"

    implicitWidth: 980
    implicitHeight: 680

    color: Theme.island
    visible: root.shown

    onVisibleChanged: {
        if (!root.visible && root.shown)
            root.close()
    }

    // Built on open and destroyed on close, so pages query state when created
    // and release their subscriptions when gone.
    Loader {
        id: content
        onLoaded: root.deliverSetting()
        anchors.fill: parent
        active: root.visible
        sourceComponent: panel
    }

    Component {
        id: panel

        SettingsPanel {
            onClosed: root.close()
            onPanelRequested: name => root.panelRequested(name)
        }
    }
}
