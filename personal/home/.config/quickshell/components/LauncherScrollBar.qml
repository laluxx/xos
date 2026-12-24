import QtQuick
import "../theme"
import "LauncherScroll.js" as Scroll

// Caelestia-inspired rail, independent of the list's model. It never takes
// keyboard focus or changes selection. Native wheel/touchpad scrolling over
// the view remains owned by Flickable; the rail owns only its own events.
Item {
    id: root

    required property Flickable flickable
    property real rowStep: 56
    property bool alwaysVisible: false
    property color ink: Theme.accent
    signal seekRequested()

    readonly property var metrics: Scroll.geometry(height, flickable.height,
        flickable.contentHeight, 28)
    readonly property bool overflow: metrics.range > 0.5 && metrics.travel > 0
    readonly property real offset: flickable.contentY - flickable.originY
    readonly property real thumbTop: Scroll.thumbTop(offset, metrics)
    property bool recentlyMoved: false
    property real grab: 0

    implicitWidth: 16
    enabled: overflow

    function showTemporarily(): void {
        recentlyMoved = true
        hideDelay.restart()
    }

    function seek(value: real): void {
        if (!overflow)
            return
        root.seekRequested()
        flickable.cancelFlick()
        flickable.contentY = flickable.originY + Scroll.clamp(value, 0, metrics.range)
        showTemporarily()
    }

    onOffsetChanged: showTemporarily()
    onOverflowChanged: if (overflow) showTemporarily()

    Timer {
        id: hideDelay
        interval: 600
        onTriggered: root.recentlyMoved = false
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: 4
        height: parent.height
        radius: width / 2
        color: Theme.textMuted
        opacity: root.overflow && (pointer.containsMouse || pointer.pressed) ? 0.18 : 0
        Behavior on opacity { MotionNumber { motionRole: "feedback" } }
    }

    Rectangle {
        id: thumb
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.thumbTop
        width: pointer.pressed ? 8 : pointer.containsMouse ? 7 : 4
        height: root.metrics.thumb
        radius: width / 2
        color: root.ink
        opacity: !root.overflow ? 0 : pointer.pressed ? 1
            : pointer.containsMouse ? 0.9
            : root.alwaysVisible || root.recentlyMoved || root.flickable.moving ? 0.65 : 0.18
        Behavior on width { MotionNumber { motionRole: "feedback"; legacyEasing: Theme.easing } }
        Behavior on opacity { MotionNumber { motionRole: "feedback" } }
    }

    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        preventStealing: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.PointingHandCursor

        onPressed: event => {
            root.grab = Scroll.grabOffset(event.y, root.thumbTop, root.metrics.thumb)
            root.seek(Scroll.contentOffset(event.y - root.grab, root.metrics))
        }
        onPositionChanged: event => {
            if (pressed)
                root.seek(Scroll.contentOffset(event.y - root.grab, root.metrics))
        }
        onReleased: root.showTemporarily()
        onCanceled: root.showTemporarily()
        onWheel: event => {
            const delta = Scroll.wheelOffset(event.pixelDelta.y, event.angleDelta.y, root.rowStep)
            if (delta !== 0) {
                root.seek(root.offset + delta)
                event.accepted = true
            } else {
                event.accepted = false
            }
        }
    }
}
