import QtQuick
import "../theme"

// One persistent plate moves between delegates instead of independently
// switching their backgrounds. Coordinates are supplied by the owning layout.
// Overshoot is deliberately suppressed for bounded selection geometry.
Rectangle {
    id: root

    property real targetX: 0
    property real targetWidth: 0
    property bool animated: true
    property string motionRole: "geometry"

    x: targetX
    width: Math.max(0, targetWidth)
    radius: Math.min(height, width) / 2
    color: Theme.accent

    readonly property int curve: Theme.easing === Easing.OutBack ? Easing.OutCubic : Theme.easing

    Behavior on x {
        enabled: root.animated
        MotionNumber { motionRole: root.motionRole; legacyDuration: Theme.durationMedium; legacyEasing: root.curve }
    }
    Behavior on width {
        enabled: root.animated
        MotionNumber { motionRole: root.motionRole; legacyDuration: Theme.durationMedium; legacyEasing: root.curve }
    }
}
