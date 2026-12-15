import QtQuick
import "../services"
import "MorphGeometry.js" as Motion

// Bounded first-order continuous scalar transitions. The driver is dormant
// when the value is settled; reversing an in-flight fade carries its speed.
Item {
    id: root
    visible: false
    width: 0; height: 0
    property real destination: 0
    property bool animateInitial: false
    property real minimum: 0
    property real maximum: 1
    property string role: "feedback"
    property int legacyDuration: Theme.durationFast
    property bool animate: true
    readonly property int budget: animate ? Theme.motionDuration(role, legacyDuration) : 0
    readonly property var curve: Theme.motionSpline(role)
    readonly property string curveKey: JSON.stringify([curve,SettingsService.motionCurve])
    readonly property real targetValue: Math.max(minimum,Math.min(maximum,destination))
    property var state: Motion.stationary({width:0,height:0})
    readonly property real value: state.shown.width
    property bool ready: false
    function retarget(): void {
        if (!ready) return
        const target = {width:targetValue,height:0}
        state = Motion.retarget(state,target,budget,curve,SettingsService.motionCurve)
    }
    onTargetValueChanged: retarget()
    onBudgetChanged: retarget()
    onCurveKeyChanged: retarget()
    Component.onCompleted: {
        state = Motion.stationary({width:animateInitial ? minimum : targetValue,height:0})
        ready = true
        if (animateInitial) retarget()
    }
    FrameAnimation {
        running: root.ready && root.state.pending
        onTriggered: root.state = Motion.tick(root.state,frameTime*1000)
    }
}
