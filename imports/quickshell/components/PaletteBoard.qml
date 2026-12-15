// XOS mark. Original component provenance: see THIRD_PARTY.org.
import QtQuick
import Quickshell
Item {
    id: root
    property real size: 64
    implicitWidth: size
    implicitHeight: size
    Image {
        anchors.fill: parent
        source: Qt.resolvedUrl("../assets/xos-mark.svg")
        fillMode: Image.PreserveAspectFit
        smooth: false
        SequentialAnimation on opacity {
            running: Quickshell.env("XOS_NO_ANIMATION") !== "1"
            loops: Animation.Infinite
            NumberAnimation { to: 0.65; duration: 1200 }
            NumberAnimation { to: 1; duration: 1200 }
        }
    }
}
