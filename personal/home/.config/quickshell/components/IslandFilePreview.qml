import QtQuick
import QtQuick.Layouts
import Quickshell
import Quickshell.Io
import "../theme"
import "../services"
import "FilePreview.js" as Preview
import "FileWorkspace.js" as Workspace

// A single explicit preview owns one worker. Unloading destroys both the
// document and its process; no content is retained by the browsing service.
FocusScope {
    id: root
    required property var entry
    required property var request
    property var result: null
    property bool settled: false
    readonly property bool allowed: IslandFilesService.shown && !IslandFilesService.busy && !IslandFilesService.picking && !LockService.locked && Preview.current(entry, IslandFilesService.entries, request)
    function finish(reply: var): void {
        if (settled || !allowed) return
        settled = true; deadline.stop()
        result = Preview.valid(reply) ? reply : {kind:"error", message:Tr.t("Invalid preview response")}
    }
    function focusDocument(): void { if (reader.item) reader.item.focusDocument(); else root.forceActiveFocus() }
    onAllowedChanged: if (!allowed) { settled = true; result = null; deadline.stop(); if (worker.running) worker.signal(9) }
    Component.onCompleted: {
        if (!allowed) return
        worker.command = ["python3", Quickshell.shellPath("scripts/island_preview.py"), JSON.stringify(request)]
        worker.running = true; deadline.start(); root.forceActiveFocus()
    }
    Component.onDestruction: if (worker.running) worker.signal(9)
    Timer { id: deadline; interval: 5000; onTriggered: { root.finish({kind:"error",message:Tr.t("Preview timed out")}); if (worker.running) worker.signal(9) } }
    Process {
        id: worker
        stdout: StdioCollector {
            onStreamFinished: {
                if (root.settled || !root.allowed) return
                try { root.finish(JSON.parse(text)) }
                catch (_) { root.finish({kind:"error",message:Tr.t("Invalid preview response")}) }
            }
        }
        onExited: code => { if (code !== 0) root.finish({kind:"error",message:Tr.t("Preview worker failed")}) }
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 6
        Text {
            Layout.fillWidth: true; text: root.entry?.name ?? ""; textFormat: Text.PlainText
            color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeRegular; font.weight: Font.DemiBold; elide: Text.ElideMiddle
        }
        Text {
            Layout.fillWidth: true; textFormat: Text.PlainText; color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall; elide: Text.ElideRight
            text: Workspace.sizeLabel(root.entry?.size ?? -1) + (root.result?.kind === "image" ? ` · ${root.result.width} × ${root.result.height}` : "") + (root.result?.truncated ? " · " + Tr.t("First 128 KiB only") : "")
        }
        Loader {
            id: reader; Layout.fillWidth: true; Layout.fillHeight: true
            active: root.allowed && root.result?.kind === "text"; visible: active
            sourceComponent: IslandReader {
                documentText: root.result?.text ?? ""; documentKey: root.request?.path ?? ""
                markdown: false; monospace: true
                fontPixelSize: SettingsService.islandReaderLogSize
            }
            onLoaded: if (root.activeFocus) item.focusDocument()
        }
        Item {
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: root.allowed && root.result?.kind === "image"
            Image {
                id: picture; anchors.fill: parent; fillMode: Image.PreserveAspectFit
                asynchronous: true; cache: false
                source: parent.visible ? "data:image/png;base64," + root.result.png : ""
            }
            Text { anchors.centerIn: parent; visible: picture.status === Image.Error; text: Tr.t("Unable to display image preview"); color: Theme.textMuted }
        }
        Text {
            Layout.fillWidth: true; Layout.fillHeight: true; visible: !reader.active && root.result?.kind !== "image"
            text: root.result?.message ?? Tr.t("Reading preview…"); textFormat: Text.PlainText
            color: Theme.textMuted; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
    }
}
