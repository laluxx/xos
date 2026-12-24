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
    property bool neutral: false
    readonly property color buttonInk: neutral ? Theme.launcherNeutralInk : Theme.accent
    readonly property color activeInk: neutral ? Theme.launcherText : Theme.accentText
    readonly property color activeGround: neutral ? Qt.alpha(buttonInk, .18) : Theme.accent
    readonly property bool hovered: mouse.containsMouse
    accessibleName: root.icon
    accessibleCheckable: false


    implicitWidth: 32
    implicitHeight: 28
    radius: Theme.radiusSmall

    color: root.active ? root.activeGround
        : root.neutral ? Qt.alpha(root.buttonInk, mouse.containsMouse ? .12 : 0)
        : (mouse.containsMouse ? Theme.surfaceHoverIn(QsWindow.window) : Qt.alpha(Theme.surfaceHoverIn(QsWindow.window), 0))
    border.color: root.active ? (root.neutral ? Qt.alpha(root.buttonInk, .35) : Theme.accent)
        : root.neutral ? Qt.alpha(root.buttonInk, mouse.containsMouse ? .18 : 0)
        : (mouse.containsMouse ? Theme.borderIn(QsWindow.window) : Qt.alpha(Theme.borderIn(QsWindow.window), 0))
    border.width: 1

    Behavior on color { MotionColor { motionRole: "feedback" } }
    Behavior on border.color { MotionColor { motionRole: "feedback" } }

    Text {
        anchors.centerIn: parent
        // Animate the glyph, not the hit target or layout. This keeps the
        // entire shell's icon controls responsive without shifting neighbours.
        scale: mouse.pressed && Theme.motion > 0 ? 0.90 : 1
        Behavior on scale { MotionNumber { motionRole: "feedback"; legacyEasing: Easing.OutCubic } }
        text: root.icon
        font.family: Theme.fontMono
        font.pixelSize: root.iconSize
        color: root.active ? root.activeInk
            : (root.neutral ? (mouse.containsMouse ? Theme.launcherText : root.buttonInk) : (mouse.containsMouse ? Theme.accent : root.iconColor))

        Behavior on color { MotionColor { motionRole: "feedback" } }
    }

    StateLayer {
        id: mouse
        cornerRadius: root.radius
        ink: root.active ? root.activeInk : root.neutral ? root.buttonInk : root.iconColor
        onClicked: root.clicked()
    }
}
