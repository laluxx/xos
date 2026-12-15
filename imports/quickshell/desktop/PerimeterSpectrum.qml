import QtQuick
import QtQuick.Effects
import "../theme"
import "../services"
import "SpectrumPolicy.js" as Policy
import "SpectrumDiagnostics.js" as Diagnostics
import "AudioDynamics.js" as Dynamics

// One subscription per live surface; all strips and optional passes consume
// the same published bands and peak envelope.
Item {
    id: root
    property var options: Policy.normalise(SettingsService.perimeterSpectrum)
    property bool listening: false
    property bool presentationEnabled: true
    property bool sample: false
    property bool animateSample: false
    property real samplePhase: 0
    property var sampleDynamics: Dynamics.create()
    property var sampleShaped: null
    Timer {
        interval: 33; repeat: true
        running: root.visible && root.sample && root.animateSample && Theme.lively && !LockService.locked
        onTriggered: {
            root.samplePhase = (root.samplePhase + 0.033) % 3600
            const next = Dynamics.advance(root.sampleDynamics,Policy.animatedSample(root.samplePhase),root.options,interval)
            root.sampleDynamics = next.state
            root.sampleShaped = next.bands
        }
    }
    property real scaleFactor: 1
    property var overrides: SettingsService.spectrumOverrides
    property string monitorName: ""
    readonly property var strips: Policy.studioBoxes(width, height, root.options, root.overrides, root.monitorName, root.scaleFactor)
    readonly property bool audible: root.sample || CavaService.perimeterAudible
    readonly property var specimen: !root.sample ? [] : Policy.response(root.animateSample && Theme.lively && root.sampleShaped !== null ? root.sampleShaped : Policy.sample(), Policy.zero(), Policy.zero(),
        Object.assign({}, root.options, {attack: 0}), 33).bands
    readonly property var specimenPeaks: root.specimen.map(value => Math.min(1, value + 0.12))
    property color artworkPrimary: ArtworkService.primary
    property color artworkSecondary: ArtworkService.secondary
    readonly property color firstColor: root.options.palette === "artwork" ? artworkPrimary
        : root.options.palette === "warm" ? "#f4a88e"
        : root.options.palette === "cool" ? "#85cbe8" : root.options.palette === "mono" ? "#ffffff" : Theme.accent
    readonly property color secondColor: root.options.palette === "artwork" ? artworkSecondary
        : root.options.palette === "warm" ? "#e779b2"
        : root.options.palette === "cool" ? "#a79bec" : root.options.palette === "mono" ? "#b0b0b0" : root.options.palette === "contrast" ? Theme.text : Theme.accentHover

    // Silence must not release the subscription: new audio has to be able
    // to wake the surface. Only its rendering passes are suspended.
    property real deviceScale: 1
    property bool mounted: false
    property int subscription: 0
    readonly property bool hearing: root.listening && root.visible && !root.sample && root.strips.length > 0
    readonly property bool rendering: root.visible && root.opacity > 0
    readonly property bool hasContour: Policy.contourAvailable(root.options,width,height,root.scaleFactor)
    readonly property bool showStrips: root.options.composition !== "contour" || !root.hasContour
    readonly property real stripVisibility: stripMotion.value
    readonly property real contourVisibility: contourMotion.value
    MotionScalar { id: stripMotion; destination: root.showStrips ? 1 : 0 }
    MotionScalar { id: contourMotion; destination: root.hasContour ? root.options.contourOpacity / 100 : 0 }
    readonly property var resourceReport: Object.assign(Diagnostics.resources(root.strips,
        root.rendering && root.stripVisibility > 0, root.deviceScale, Policy.effectPlan),
        {contours:root.rendering && root.contourVisibility > 0 ? 1 : 0,
            contourShapeSections: contourLoader.item ? contourLoader.item.shapeSections : 0,
            contourShaderTiles: contourLoader.item ? contourLoader.item.shaderTiles : 0,
            contourShaderReady: contourLoader.item && contourLoader.item.shaderReady ? 1 : 0})
    function syncSubscription(): void {
        if (!root.mounted) return
        if (root.hearing && !root.subscription)
            root.subscription = CavaService.registerPerimeter(root.resourceReport)
        else if (!root.hearing && root.subscription) {
            CavaService.unregisterPerimeter(root.subscription)
            root.subscription = 0
        }
    }
    onHearingChanged: root.syncSubscription()
    onResourceReportChanged: if (root.subscription) CavaService.updatePerimeterReport(root.subscription, root.resourceReport)
    Component.onCompleted: {
        root.mounted = true
        root.syncSubscription()
    }
    Component.onDestruction: if (root.subscription) CavaService.unregisterPerimeter(root.subscription)

    clip: true
    enabled: false
    opacity: visibilityMotion.value
    MotionScalar {
        id: visibilityMotion
        animateInitial: true
        destination: root.presentationEnabled && (!root.options.hideSilence || root.audible) ? 1 : 0
    }

    // Explicit configuration keeps pass components independent of delegate
    // identity. The top rotation's band order matches the original shader.
    component Pass: SpectrumBars {
        id: pass
        required property var config
        required property string screenEdge
        required property real factor
        required property color primaryInk
        required property color secondaryInk
        rotation: screenEdge === "top" ? 180 : 0
        edge: screenEdge === "top" ? "bottom" : screenEdge
        style: config.style
        fillStyle: config.fill
        color: primaryInk
        color2: secondaryInk
        barWidth: Math.max(1, config.bar * factor)
        gap: Math.max(1, config.gap * factor)
        floorLength: Math.min(screenEdge === "left" || screenEdge === "right" ? width : height,
            Math.max(0.01, config.floor * factor))
        lowsAt: config.mapping
        reverseBands: config.reverse !== (screenEdge === "top" && config.mapping === "along")
        curve: config.amplitudeCurve / 100
        base: config.baseInk / 100
        tip: config.tipInk / 100
        perimeter: true
        listening: false
    }

    Loader {
        id: contourLoader
        anchors.fill: parent
        active: root.rendering && root.contourVisibility > 0
        opacity: root.contourVisibility
        source: Qt.resolvedUrl("SpectrumContour.qml")
        onLoaded: {
            item.options = Qt.binding(() => root.options)
            item.bands = Qt.binding(() => root.sample ? root.specimen : CavaService.contourBands)
            item.ink = Qt.binding(() => root.options.contourColor === "primary" ? root.firstColor : root.secondColor)
            item.accent = Qt.binding(() => root.options.contourColor === "primary" ? root.secondColor : root.firstColor)
            item.factor = Qt.binding(() => root.scaleFactor)
        }
    }
    Repeater {
        model: ["top", "bottom", "left", "right"]
        delegate: Item {
            id: strip
            required property string modelData
            readonly property var box: root.strips.find(b => b.edge === modelData) ?? ({edge:modelData,x:0,y:0,width:0,height:0})
            readonly property var config: box.config ?? root.options
            readonly property var plan: Policy.effectPlan(box.edge, width, height, strip.config)
            MotionScalar { id: localMotion; destination: strip.config.opacity / 100 }
            opacity: localMotion.value * root.stripVisibility
            visible: width > 0 && height > 0 && opacity > 0
            x: box.x; y: box.y; width: box.width; height: box.height
            clip: true

            Item {
                id: composition
                x: strip.plan.main.x; y: strip.plan.main.y
                width: strip.plan.main.width; height: strip.plan.main.height
                // Restrict offscreen rendering to the main strip, not the desktop.
                // Zero offset shadow yields a soft halo from the actual alpha mask.
                layer.enabled: strip.plan.glow && strip.visible && root.visible && root.opacity > 0
                layer.smooth: true
                layer.textureSize: root.options.glowQuality === 100 ? Qt.size(0,0)
                    : Qt.size(Math.max(1, Math.ceil(width * root.options.glowQuality / 100)),
                        Math.max(1, Math.ceil(height * root.options.glowQuality / 100)))
                layer.effect: MultiEffect {
                    autoPaddingEnabled: false
                    shadowEnabled: true
                    shadowHorizontalOffset: 0
                    shadowVerticalOffset: 0
                    shadowColor: root.options.glowColor === "secondary" ? root.secondColor : root.firstColor
                    shadowOpacity: root.options.glowStrength / 100
                    blurMax: Math.max(2, Math.round(root.options.glowRadius * root.scaleFactor))
                    shadowBlur: 1
                }

                Loader {
                    anchors.fill: parent
                    active: strip.plan.trail && root.rendering && strip.visible
                    sourceComponent: Pass {
                        config: strip.config; screenEdge: strip.box.edge; factor: root.scaleFactor
                        primaryInk: root.secondColor; secondaryInk: root.firstColor
                        sample: root.sample
                        inputBands: root.sample ? root.specimenPeaks : CavaService.displayPeaks
                        floorLength: 0.01
                        opacity: root.options.trailStrength / 100
                        peaks: false
                    }
                }
                Loader {
                    anchors.fill: parent
                    active: root.rendering && strip.visible
                    sourceComponent: Pass {
                        config: strip.config; screenEdge: strip.box.edge; factor: root.scaleFactor
                        primaryInk: root.firstColor; secondaryInk: root.secondColor
                        peaks: root.options.peaks
                        sample: root.sample
                        sampleBands: root.specimen
                        listening: false
                    }
                }
                Loader {
                    anchors.fill: parent
                    active: strip.plan.ribbon && root.rendering && strip.visible
                    sourceComponent: Pass {
                        config: strip.config; screenEdge: strip.box.edge; factor: root.scaleFactor
                        primaryInk: root.options.ribbonColor === "secondary" ? root.secondColor : root.firstColor
                        secondaryInk: root.firstColor
                        style: "wave"
                        fillStyle: "fade"
                        sample: root.sample
                        inputBands: Policy.scaledBands(root.sample ? root.specimen : CavaService.displayBands,
                            root.options.ribbonScale, root.options.amplitudeCurve)
                        floorLength: 0.01
                        opacity: root.options.ribbonStrength / 100
                        peaks: false
                    }
                }
            }
            Loader {
                id: reflection
                x: strip.plan.mirror.x; y: strip.plan.mirror.y
                width: strip.plan.mirror.width; height: strip.plan.mirror.height
                active: strip.plan.reflect && root.rendering && strip.visible
                // Mirror the normal axis only, preserving frequency order.
                transform: Scale {
                    origin.x: reflection.width / 2; origin.y: reflection.height / 2
                    xScale: strip.plan.horizontal ? 1 : -1
                    yScale: strip.plan.horizontal ? -1 : 1
                }
                sourceComponent: Pass {
                    config: strip.config; screenEdge: strip.box.edge; factor: root.scaleFactor
                    primaryInk: root.firstColor; secondaryInk: root.secondColor
                    fillStyle: "fade"
                    tip: 0
                    sample: root.sample
                    sampleBands: root.specimen
                    floorLength: 0.01
                    opacity: root.options.reflectionStrength / 100
                    peaks: false
                }
            }
        }
    }
}
