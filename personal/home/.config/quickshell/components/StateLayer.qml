import QtQuick
import Quickshell.Widgets
import "RenderGeometry.js" as Geometry
import "../theme"

// Caelestia-inspired pointer state layer, using the active shell's palette.
// It owns only pointer feedback; callers own focus, selection and activation.
// The expensive rounded clip exists only during a pointer ripple.
MouseArea {
    id: root

    property color ink: Theme.text
    property real cornerRadius: Theme.radiusMedium
    property bool visualFeedback: true

    readonly property bool rippleAllowed: enabled && visualFeedback && Theme.caelestiaVisual && Theme.motion > 0
    property var rippleShape: ({ x: 0, y: 0, diameter: 0 })

    function clearRipple(): void {
        pulse.stop()
        wave.opacity = 0
        wave.width = 0
    }

    onRippleAllowedChanged: if (!rippleAllowed) clearRipple()
    onPressed: event => {
        if (!root.rippleAllowed) return
        root.clearRipple()
        root.rippleShape = Geometry.ripple(root.width, root.height, event.x, event.y)
        wave.opacity = 0.08
        pulse.start()
    }

    anchors.fill: parent
    hoverEnabled: true
    acceptedButtons: Qt.LeftButton
    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor

    ClippingRectangle {
        anchors.fill: parent
        radius: Math.max(0, root.cornerRadius)
        color: "transparent"
        visible: root.rippleAllowed && wave.opacity > 0

        Rectangle {
            id: wave
            x: root.rippleShape.x - width / 2
            y: root.rippleShape.y - height / 2
            height: width
            radius: width / 2
            color: root.ink
            opacity: 0
        }
    }

    SequentialAnimation {
        id: pulse
        MotionNumber {
            target: wave
            property: "width"
            from: 0
            to: root.rippleShape.diameter
            motionRole: "enter"
        }
        MotionNumber {
            target: wave
            property: "opacity"
            to: 0
            motionRole: "feedback"
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Math.max(0, root.cornerRadius)
        color: root.ink
        opacity: Theme.stateOpacity(root.enabled && root.visualFeedback, root.pressed, root.containsMouse)
        Behavior on opacity { MotionNumber { motionRole: "feedback" } }
        Behavior on color { MotionColor { motionRole: "feedback" } }
    }
}
