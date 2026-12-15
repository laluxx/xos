import QtQuick

// Semantic animation primitive. Legacy presets retain their original curve
// and duration; Caelestia chooses by purpose. Only timing is owned here.
NumberAnimation {
    id: root

    property string motionRole: "feedback"
    property int legacyDuration: Theme.durationFast
    property int legacyEasing: Easing.Linear

    duration: Theme.motionDuration(root.motionRole, root.legacyDuration)
    easing.type: Theme.motionType(root.motionRole, root.legacyEasing)
    easing.bezierCurve: Theme.motionSpline(root.motionRole)
}
