import QtQuick
import "../theme"

// Adapt Caelestia StyledText's exit / PropertyAction / entrance pattern.
// A replacement is committed only while invisible. Retargeting interrupts
// from the current opacity, and never queues old titles.
Text {
    id: root
    property string value: ""
    property bool initialized: false
    property string shownValue: ""
    readonly property bool motionEnabled: Theme.motion > 0

    text: shownValue
    textFormat: Text.PlainText
    opacity: 1

    function retarget(): void {
        if (!initialized) return
        if (!motionEnabled) {
            out.stop()
            enter.stop()
            shownValue = value
            opacity = 1
            return
        }
        if (out.running) {
            if (shownValue === value) {
                out.stop()
                enter.restart()
            }
            return
        }
        if (shownValue === value) return
        enter.stop()
        out.restart()
    }

    onValueChanged: retarget()
    onMotionEnabledChanged: retarget()
    Component.onCompleted: {
        shownValue = value
        initialized = true
    }

    MotionNumber {
        id: out
        target: root
        property: "opacity"
        to: 0
        motionRole: "exit"
        legacyDuration: Theme.durationFast
        legacyEasing: Easing.InCubic
        onFinished: {
            root.shownValue = root.value
            if (root.motionEnabled) enter.restart()
            else root.opacity = 1
        }
    }
    MotionNumber {
        id: enter
        target: root
        property: "opacity"
        to: 1
        motionRole: "enter"
        legacyDuration: Theme.durationMedium
        legacyEasing: Easing.OutCubic
    }
}
