import QtQuick
import QtQuick.Layouts
import "../../theme"
import "../../components"

// The island owns its bounded telemetry ring. This panel requests snapshots
// explicitly: reading diagnostics never starts an idle polling loop.
FocusScope {
    id: root
    property bool canGoBack: false
    property bool profiling: false
    property string phase: "compact"
    property var snapshot: ({count:0,medianMs:0,p95Ms:0,p99Ms:0,maxMs:0})
    signal navigationBack()
    signal closed()
    signal startRequested()
    signal stopRequested()
    signal refreshRequested(bool reset)
    function reading(): string {
        if (!snapshot.count) return Tr.t("No animation frames collected yet.")
        return [Tr.t("Active frame intervals"),"",Tr.t("Sample count")+": "+snapshot.count,
            "Median: "+snapshot.medianMs.toFixed(2)+" ms", "P95: "+snapshot.p95Ms.toFixed(2)+" ms",
            "P99: "+snapshot.p99Ms.toFixed(2)+" ms",Tr.t("Maximum")+": "+snapshot.maxMs.toFixed(2)+" ms"].join("\n")
    }
    Component.onCompleted: refreshRequested(false)
    ColumnLayout {
        anchors.fill: parent; spacing: Theme.padding.normal
        IslandPanelHeader {
            title: Tr.t("Motion inspector")
            subtitle: root.profiling ? Tr.t("Recording active animation frames") : Tr.t("Recording stopped")
            icon: "󰄪"; canGoBack: root.canGoBack
            onBack: root.navigationBack(); onClosed: root.closed()
            actions: [
                PillButton { text: root.profiling ? Tr.t("Stop") : Tr.t("Record"); active: root.profiling; onClicked: { if (root.profiling) root.stopRequested(); else root.startRequested(); root.refreshRequested(false) } },
                PillButton { text: Tr.t("Refresh"); onClicked: root.refreshRequested(false) },
                PillButton { text: Tr.t("Reset"); onClicked: { root.refreshRequested(true); root.refreshRequested(false) } }
            ]
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
            text: Tr.t("Record, switch between island panels, then return to inspect the last 512 active frame intervals. These are Qt animation intervals, not GPU or compositor render times.") }
        IslandReader {
            Layout.fillWidth: true; Layout.fillHeight: true
            documentText: root.reading(); monospace: true
        }
        Text { Layout.fillWidth: true; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall; text: Tr.t("Phase: %1").arg(root.phase) }
    }
}
