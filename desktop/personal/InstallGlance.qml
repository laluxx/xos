import QtQuick
import "../../services"
import "../../theme"

// The closed island: the newest log line in its color over a thin green bar.
Item {
    id: root
    signal requested()
    readonly property bool installing: XosInstallService.installing
    Text {
        id: percent
        visible: root.installing
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right; anchors.rightMargin: 14
        text: XosInstallService.percent + "%"
        color: XosInstallService.toneColor("success")
        font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold
    }
    Text {
        anchors.verticalCenter: parent.verticalCenter
        x: 14
        width: parent.width - 28 - (root.installing ? percent.width + 10 : 0)
        horizontalAlignment: root.installing ? Text.AlignLeft : Text.AlignHCenter
        elide: Text.ElideRight
        textFormat: Text.PlainText
        font.family: root.installing ? Theme.fontMono : Theme.fontFamily
        font.pixelSize: 12
        color: root.installing ? XosInstallService.toneColor(XosInstallService.latest?.tone ?? "muted")
            : XosInstallService.state === "complete" ? XosInstallService.toneColor("success")
            : XosInstallService.state === "failed" || XosInstallService.state === "blocked" ? XosInstallService.toneColor("danger")
            : Theme.accent
        text: root.installing ? (XosInstallService.latest?.text ?? XosInstallService.phaseTitle)
            : XosInstallService.state === "complete" ? "Installed · Reboot"
            : XosInstallService.state === "failed" ? "Install stopped"
            : XosInstallService.state === "blocked" ? "Cannot install"
            : "Install XOS"
    }
    Rectangle {
        anchors.bottom: parent.bottom
        visible: root.installing
        height: 2; radius: 1
        color: XosInstallService.toneColor("success")
        width: parent.width * XosInstallService.percent / 100
        Behavior on width { NumberAnimation { duration: 600; easing.type: Easing.OutQuint } }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.requested() }
}
