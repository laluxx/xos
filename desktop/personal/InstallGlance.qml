import QtQuick
import "../../services"
import "../../theme"

// The closed island. Its own edge is the progress, see ProgressEdge.
Item {
    id: root
    signal requested()
    readonly property bool installing: XosInstallService.installing
    readonly property bool stopped: ["failed", "blocked"].includes(XosInstallService.state)
    readonly property bool done: XosInstallService.state === "complete"
    ProgressBadge {
        id: badge
        x: 9; width: 18; height: 18; anchors.verticalCenter: parent.verticalCenter
        visible: root.installing || root.done || root.stopped
        done: root.done; stopped: root.stopped
        ink: XosInstallService.toneColor(root.stopped ? "danger" : "success")
    }
    Text {
        id: percent
        visible: root.installing
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right; anchors.rightMargin: 16
        text: XosInstallService.percent + "%"
        color: XosInstallService.toneColor("success")
        font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Bold
    }
    Text {
        anchors.verticalCenter: parent.verticalCenter
        x: badge.visible ? 36 : 14
        width: parent.width - x - (root.installing ? percent.width + 28 : 14)
        horizontalAlignment: badge.visible ? Text.AlignLeft : Text.AlignHCenter
        elide: Text.ElideRight
        textFormat: Text.PlainText
        font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium
        color: root.stopped ? XosInstallService.toneColor("danger") : Theme.text
        text: root.installing ? XosInstallService.phaseTitle
            : root.done ? (XosInstallService.welcome ? "Your desktop is ready" : "Installed · Reboot")
            : XosInstallService.state === "failed" ? "Install stopped"
            : XosInstallService.state === "blocked" ? "Cannot install"
            : "Install XOS"
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.requested() }
}
