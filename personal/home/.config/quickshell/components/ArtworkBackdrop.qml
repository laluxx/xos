pragma ComponentBehavior: Bound

import QtQuick
import "../theme"
import "../services"
import "ArtworkPalette.js" as Palette
import QtQuick.Effects
import "ArtworkState.js" as ArtworkState
import "RenderGeometry.js" as Geometry

// Two bounded texture slots. A newly requested cover never replaces the
// visible cover until its decode succeeds. During a fade only the newest
// request is retained; the next fade starts from the completed scene.
Item {
    id: root

    property string artwork: ""
    property real blur: 0.72
    property real saturation: 0.15
    property real brightness: -0.22
    property int duration: 850
    property real zoom: 1
    property string quality: "balanced"
    property bool coordinated: false
    property bool presentationDemand: true
    property real tintStrength: 0
    property real pulseStrength: 0
    readonly property real pulse: root.presentationDemand && root.artwork !== "" && root.pulseStrength > 0 && Theme.motion > 0
        ? Palette.energy(CavaService.displayBands) * root.pulseStrength : 0
    readonly property color primaryInk: ArtworkService.blend(slots[front].primaryInk,
        slots[back].primaryInk, progress)
    readonly property color secondaryInk: ArtworkService.blend(slots[front].secondaryInk,
        slots[back].secondaryInk, progress)
    readonly property int renderDivisor: Geometry.artworkScale(quality)
    property int front: 0
    property real progress: 0
    property string failed: ""
    property bool initialized: false
    readonly property int back: 1 - front
    readonly property var slots: [first, second]
    readonly property var presentation: ArtworkState.presentation(artwork, failed,
        slots[front], slots[back], fade.running)
    readonly property string displayedArtwork: presentation.displayed
    readonly property bool hasArtwork: presentation.visible
    readonly property bool pending: presentation.pending
    readonly property bool loadFailed: presentation.error

    function request(): void {
        if (!initialized || !presentationDemand || fade.running)
            return
        const current = slots[front]
        const next = slots[back]
        switch (ArtworkState.plan(artwork, failed, current, next, fade.running)) {
        case "discard":
            next.requested = ""
            break
        case "fade-out":
            next.requested = ""
            startFade()
            break
        case "load":
            next.requested = artwork
            // Ready can be synchronous for a cached image.
            Qt.callLater(root.request)
            break
        case "fail":
            failed = next.requested
            request()
            break
        case "fade-in":
            startFade()
            break
        }
    }

    function startFade(): void {
        progress = 0
        if (root.duration <= 0) finishFade()
        else fade.start()
    }

    function finishFade(): void {
        const old = root.front
        root.front = root.back
        root.progress = 0
        root.slots[old].requested = ""
        Qt.callLater(root.request)
    }

    onPresentationDemandChanged: {
        if (!initialized) return
        if (!presentationDemand) {
            fade.stop()
            progress = 0
            slots[0].requested = ""
            slots[1].requested = ""
            failed = ""
        } else Qt.callLater(root.request)
    }

    onDurationChanged: {
        if (initialized && duration <= 0 && fade.running) {
            fade.stop()
            finishFade()
        }
    }

    onArtworkChanged: {
        failed = ""
        request()
    }
    Component.onCompleted: {
        initialized = true
        request()
    }

    NumberAnimation {
        id: fade
        target: root
        property: "progress"
        from: 0
        to: 1
        duration: Math.max(1, root.duration)
        easing.type: Theme.motionType("standard", Easing.InOutCubic)
        easing.bezierCurve: Theme.motionSpline("standard")
        onFinished: root.finishFade()
    }

    // Balanced renders at half logical resolution. Full uses the same
    // shader sample count with a larger blur multiplier. Quality changes
    // are explicit, never triggered by dragging the blur control.
    component Cover: Item {
        id: slot
        property string requested: ""
        required property int slotIndex
        readonly property bool ready: requested !== "" && image.status === Image.Ready
        readonly property bool failed: requested !== "" && image.status === Image.Error
        readonly property var inks: root.coordinated && requested !== "" ? ArtworkService.inks(requested)
            : [Theme.baseAccent, Theme.baseAccentHover]
        property color primaryInk: inks[0]
        property color secondaryInk: inks[1]
        Behavior on primaryInk { MotionColor { motionRole: "feedback" } }
        Behavior on secondaryInk { MotionColor { motionRole: "feedback" } }

        width: Math.ceil(root.width / root.renderDivisor)
        height: Math.ceil(root.height / root.renderDivisor)
        scale: root.renderDivisor
        transformOrigin: Item.TopLeft
        z: slotIndex === root.front ? 0 : 1
        opacity: slotIndex === root.front
            ? ((root.slots[root.back]?.ready ?? false) ? 1 : 1 - root.progress)
            : root.progress
        visible: ready && opacity > 0

        Image {
            id: image
            anchors.fill: parent
            source: slot.requested
            sourceSize: Qt.size(1024, 1024)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            visible: false
            onStatusChanged: Qt.callLater(root.request)
        }

        MultiEffect {
            anchors.fill: parent
            source: image
            blurEnabled: root.blur > 0
            blurMax: 48
            blurMultiplier: root.renderDivisor === 1 ? 1 : 0
            scale: Geometry.clamp(root.zoom, 1, 1.8, 1)
            transformOrigin: Item.Center
            visible: slot.ready && slot.opacity > 0
            blur: Math.max(0, Math.min(1, root.blur))
            brightness: Math.max(-1, Math.min(1, root.brightness + root.pulse))
            saturation: Math.max(-1, Math.min(1, root.saturation))
            autoPaddingEnabled: false
        }
        Rectangle {
            anchors.fill: parent
            visible: root.coordinated && slot.ready && root.tintStrength > 0
            color: slot.primaryInk
            opacity: root.tintStrength
        }
    }

    clip: true
    Cover { id: first; slotIndex: 0 }
    Cover { id: second; slotIndex: 1 }
}
