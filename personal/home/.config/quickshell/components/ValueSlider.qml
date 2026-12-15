import QtQuick
import QtQuick.Templates as T
import Quickshell
import "../theme"
import "SliderGeometry.js" as Geometry
import "MenuKeys.js" as MenuKeys

// Native Slider owns drag, keyboard, range and direction semantics. The skin
// is a faithful split-track adaptation of Caelestia's StyledSlider, retaining
// a compact legacy skin. Values remain controlled by the caller.
T.Slider {
    id: root
    property string accessibleName: ""
    implicitHeight: Theme.caelestiaVisual ? 24 : 16
    implicitWidth: 240
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    wheelEnabled: false
    Accessible.name: root.accessibleName

    function nudge(direction: int): void {
        const increment = root.stepSize > 0 ? root.stepSize : Math.abs(root.to - root.from) / 100
        root.moved(Geometry.step(root.value, root.from, root.to, increment, direction))
    }
    Keys.onPressed: event => MenuKeys.handle(event, Qt, {
        left: () => root.nudge(root.mirrored ? 1 : -1),
        right: () => root.nudge(root.mirrored ? -1 : 1)
    })

    readonly property real knobWidth: Theme.caelestiaVisual
        ? Math.max(4, implicitHeight / 4.5) : 16
    readonly property var geometry: Geometry.layout(availableWidth, knobWidth,
        Theme.caelestiaVisual ? implicitHeight / 6 : 0, visualPosition)

    background: Item {
        x: root.leftPadding
        y: root.topPadding
        width: root.availableWidth
        height: root.availableHeight

        // Legacy skin: continuous track behind a round thumb.
        Rectangle {
            visible: !Theme.caelestiaVisual
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 4
            radius: 2
            color: Theme.surfaceHoverIn(QsWindow.window)
            Rectangle {
                width: parent.width * root.position
                height: parent.height
                x: root.mirrored ? parent.width - width : 0
                radius: parent.radius
                color: Theme.accent
            }
        }

        // Caelestia skin: two track segments with a narrow upright thumb.
        Rectangle {
            visible: Theme.caelestiaVisual
            anchors.verticalCenter: parent.verticalCenter
            width: root.geometry.left
            height: parent.height / 3
            radius: Math.min(height / 2, Theme.radiusPill)
            topRightRadius: Math.min(radius, parent.height / 15)
            bottomRightRadius: topRightRadius
            color: root.mirrored ? Theme.surfaceHoverIn(QsWindow.window) : Theme.accent
        }
        Rectangle {
            visible: Theme.caelestiaVisual
            anchors.verticalCenter: parent.verticalCenter
            x: root.geometry.right
            width: root.geometry.rightWidth
            height: parent.height / 3
            radius: Math.min(height / 2, Theme.radiusPill)
            topLeftRadius: Math.min(radius, parent.height / 15)
            bottomLeftRadius: topLeftRadius
            color: root.mirrored ? Theme.accent : Theme.surfaceHoverIn(QsWindow.window)
        }
    }

    handle: Item {
        x: root.leftPadding + root.geometry.x
        y: root.topPadding
        width: root.geometry.thumb
        height: root.availableHeight
        implicitWidth: root.knobWidth
        implicitHeight: root.implicitHeight

        Rectangle {
            anchors.centerIn: parent
            width: Theme.caelestiaVisual ? parent.width : Math.min(parent.width, root.pressed || root.hovered ? 16 : 13)
            height: Theme.caelestiaVisual ? parent.height : width
            radius: Math.min(width / 2, Theme.radiusPill)
            color: Theme.caelestiaVisual ? Theme.accent : Theme.accentText
            border.width: Theme.caelestiaVisual ? 0 : 3
            border.color: Theme.accent
            Behavior on width { MotionNumber { motionRole: "feedback" } }
            Behavior on color { MotionColor { motionRole: "feedback" } }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: Math.min(width / 2, Theme.radiusPill)
            border.width: 1
            border.color: Theme.accent
            color: "transparent"
            visible: root.activeFocus
        }
    }
}
