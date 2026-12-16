import QtQuick
import "../../services"
import "../../theme"

Item {
    signal requested()
    Text {
        anchors.centerIn: parent
        color: Theme.accent
        font.family: Theme.fontFamily
        font.pixelSize: 12
        text: XosInstallService.state === "complete" ? "XOS ready · Reboot"
            : XosInstallService.state === "installing" ? "Installing · " + Math.round(XosInstallService.fraction * 100) + "%"
            : "Install XOS"
    }
    Rectangle {
        anchors.bottom: parent.bottom
        height: 2; radius: 1; color: Theme.accent
        width: parent.width * XosInstallService.fraction
        Behavior on width { NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }
        visible: XosInstallService.state === "installing"
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.requested() }
}
