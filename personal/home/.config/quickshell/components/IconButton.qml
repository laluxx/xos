// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   I C O N   B U T T O N                                                  │
// │   square icon action                                                     │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick

import Quickshell
import "../theme"

// Square icon button, transparent until hovered.
ActionSurface {
    id: root

    property string icon: ""
    property int iconSize: 13
    property color iconColor: Theme.text
    property bool active: false
    accessibleName: root.icon
    accessibleCheckable: false


    implicitWidth: 32
    implicitHeight: 28
    radius: Theme.radiusSmall

    color: root.active ? Theme.accent
        : (mouse.containsMouse ? Theme.surfaceHoverIn(QsWindow.window) : Qt.alpha(Theme.surfaceHoverIn(QsWindow.window), 0))
    border.color: root.active ? Theme.accent
        : (mouse.containsMouse ? Theme.borderIn(QsWindow.window) : Qt.alpha(Theme.borderIn(QsWindow.window), 0))
    border.width: 1

    Behavior on color { MotionColor { motionRole: "feedback" } }
    Behavior on border.color { MotionColor { motionRole: "feedback" } }

    Text {
        anchors.centerIn: parent
        text: root.icon
        font.family: Theme.fontMono
        font.pixelSize: root.iconSize
        color: root.active ? Theme.accentText
            : (mouse.containsMouse ? Theme.accent : root.iconColor)

        Behavior on color { MotionColor { motionRole: "feedback" } }
    }

    StateLayer {
        id: mouse
        cornerRadius: root.radius
        ink: root.active ? Theme.accentText : root.iconColor
        onClicked: root.clicked()
    }
}
