import QtQuick
import "../theme"
import "RenderGeometry.js" as Geometry

// Caelestia's two independently timed edges, adapted to a horizontal strip.
// The ordinary indicator still uses a single moving position when trails
// are disabled. No extra timer, texture or scene graph layer is required.
Rectangle {
    id: root

    property real targetX: 0
    property real targetWidth: 0
    property bool animated: true
    property bool trailEnabled: false
    property string motionRole: "workspace"
    property real limit: parent ? parent.width : 0
    property real leading: targetX
    property real trailing: targetX
    property real extent: Math.max(0, targetWidth)
    readonly property int boundedEasing: Theme.easing === Easing.OutBack ? Easing.OutCubic : Theme.easing
    readonly property var shape: Geometry.trail(leading, trailEnabled ? trailing : leading, extent, limit)

    x: shape.x
    width: shape.width
    radius: Math.min(height, width) / 2
    color: Theme.accent

    Behavior on leading {
        enabled: root.animated
        MotionNumber { motionRole: root.motionRole; legacyDuration: Theme.durationMedium; legacyEasing: root.boundedEasing }
    }
    Behavior on trailing {
        enabled: root.animated
        MotionNumber {
            motionRole: root.motionRole
            duration: Theme.motionDuration(root.motionRole, Theme.durationMedium) * (root.trailEnabled ? 2 : 1)
            legacyEasing: root.boundedEasing
        }
    }
    Behavior on extent {
        enabled: root.animated
        MotionNumber { motionRole: root.motionRole; legacyDuration: Theme.durationMedium; legacyEasing: root.boundedEasing }
    }
}
