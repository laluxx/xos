// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   P I L L   B U T T O N                                                  │
// │   capsule action · fills with the accent when active                     │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import Quickshell
import QtQuick.Layouts

import "../theme"

// Capsule action button. `active` fills it with the accent, which is how the
// Quick Controls show a radio or profile that is currently on.
ActionSurface {
    id: root

    property string text: ""
    property string icon: ""
    property bool active: false
    property bool neutral: false
    readonly property color buttonInk: neutral ? Theme.launcherNeutralInk : Theme.accent
    property int horizontalPadding: Theme.padding.normal
    accessibleName: root.text || root.icon


    readonly property bool filled: root.active
    readonly property color foreground: root.neutral ? Theme.launcherText : root.filled ? Theme.accentText : Theme.text

    implicitHeight: 28
    implicitWidth: layout.implicitWidth + root.horizontalPadding * 2
    radius: Theme.radiusPill
    opacity: root.enabled ? 1 : 0.4

    color: root.neutral ? Qt.alpha(root.buttonInk, root.filled ? (mouse.containsMouse ? .24 : .18) : (mouse.containsMouse ? .12 : .05)) : root.filled
        ? (mouse.containsMouse ? Theme.accentHover : Theme.accent)
        : (mouse.containsMouse ? Theme.surfaceHoverIn(QsWindow.window) : Theme.surfaceIn(QsWindow.window))
    border.color: root.neutral ? Qt.alpha(root.buttonInk, root.filled ? .35 : .18) : root.filled ? Theme.accent
        : (mouse.containsMouse ? Theme.accent : Theme.borderIn(QsWindow.window))
    border.width: 1

    Behavior on color { MotionColor { motionRole: "feedback" } }
    Behavior on border.color { MotionColor { motionRole: "feedback" } }
    Behavior on opacity { MotionNumber { motionRole: "feedback" } }

    RowLayout {
        id: layout
        anchors.centerIn: parent
        spacing: 6

        Text {
            visible: root.icon !== ""
            text: root.icon
            font.family: Theme.fontMono
            font.pixelSize: 12
            color: root.neutral ? root.buttonInk : root.filled ? Theme.accentText : Theme.accent
        }

        Text {
            visible: root.text !== ""
            text: root.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
            font.weight: root.filled ? Font.DemiBold : Font.Normal
            color: root.foreground
        }
    }

    StateLayer {
        id: mouse
        cornerRadius: root.radius
        ink: root.foreground
        onClicked: root.clicked()
    }
}
