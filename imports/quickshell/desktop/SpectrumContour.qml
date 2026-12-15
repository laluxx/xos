import QtQuick
import QtQuick.Shapes
import Quickshell
import Quickshell.Io
import "../theme"
import "SpectrumPolicy.js" as Policy

// The mesh topology stays stable across style and edge changes. Each section
// owns one continuous range of the same closed basis, with shared endpoints.
Item {
    id: root
    property var options: Policy.normalise({})
    property var bands: Policy.zero()
    property color ink: "white"
    property color accent: "white"
    property real factor: 1
    readonly property bool wantsShader: options.contourBackend === "shader" && GraphicsInfo.api !== GraphicsInfo.Software
    property bool shaderFileReady: false
    property bool mounted: false
    readonly property bool shaderReady: shaderLoader.item !== null && shaderLoader.item.ready
    readonly property bool shaderFailed: shaderLoader.item !== null && shaderLoader.item.failed
    readonly property real shaderWeight: backendMotion.value
    readonly property int shaderTiles: shaderLoader.item ? shaderLoader.item.tiles.length : 0
    readonly property int shapeSections: drawShape && basis.length ? edgeWeights.filter(v => v > 0).length : 0
    readonly property real requestedPhase: options.contourPhase
    property real phaseDestination: requestedPhase
    onRequestedPhaseChanged: if (mounted) phaseDestination = Policy.phaseTarget(phaseMotion.value, requestedPhase)
    readonly property var renderOptions: Object.assign({}, options, {
        contourDepth: depthMotion.value, contourWidth: widthMotion.value,
        contourInnerReach: reachMotion.value, contourHaloWidth: haloWidthMotion.value,
        contourRadius: radiusMotion.value, inset: insetMotion.value,
        contourPhase: ((phaseMotion.value % 100)+100)%100,
        contourSmoothing: smoothMotion.value, amplitudeCurve: exponentMotion.value,
        contourFloor: floorMotion.value
    })
    readonly property var edgeWeights: [topMotion.value,rightMotion.value,bottomMotion.value,leftMotion.value]
    readonly property color blendedInk: Qt.rgba(ink.r+(accent.r-ink.r)*colorMotion.value/100,
        ink.g+(accent.g-ink.g)*colorMotion.value/100, ink.b+(accent.b-ink.b)*colorMotion.value/100, 1)
    // Only geometry and frequency-coordinate changes rebuild this basis.
    readonly property string basisKey: JSON.stringify([width,height,factor,insetMotion.value,widthMotion.value,
        radiusMotion.value,options.contourDetail,renderOptions.contourPhase,options.contourMapping])
    readonly property var basis: {
        const k=JSON.parse(basisKey)
        return Policy.contourBasis(k[0],k[1],{inset:k[3],contourWidth:k[4],contourRadius:k[5],
            contourDetail:k[6],contourPhase:k[7],contourMapping:k[8]},k[2])
    }
    readonly property var meshOptions: Object.assign({},renderOptions,{
        contourStyle: innerMotion.value > 0 || fillMotion.value > 0 ? "double" : "line"
    })
    readonly property var sections: Policy.contourSections(basis)
    readonly property bool drawShape: shaderWeight < 1 || !shaderReady
    readonly property var mesh: basis.length && visible && drawShape
        ? Policy.contourMesh(basis,width,height,bands,meshOptions,factor)
        : ({outer:[],inner:[],ribbon:[]})
    function points(input: var): var { return input.map(p => Qt.point(p.x,p.y)) }
    function checkShader(): void {
        if (mounted && wantsShader && !probe.running) probe.running = true
    }
    onWantsShaderChanged: checkShader()
    Component.onCompleted: { phaseDestination = requestedPhase; mounted = true; checkShader() }
    Process {
        id: probe
        command: ["test", "-s", Quickshell.shellPath("desktop/.generated/contour-25.frag.qsb")]
        onExited: (code, status) => root.shaderFileReady = code === 0
    }
    MotionScalar { id: radiusMotion; minimum: 8; maximum: 180; destination: root.options.contourRadius }
    MotionScalar { id: insetMotion; minimum: 0; maximum: 80; destination: root.options.inset }
    MotionScalar { id: smoothMotion; minimum: 0; maximum: 100; destination: root.options.contourSmoothing }
    MotionScalar { id: exponentMotion; minimum: 20; maximum: 200; destination: root.options.amplitudeCurve }
    MotionScalar { id: floorMotion; minimum: 0; maximum: 30; destination: root.options.contourFloor }
    MotionScalar { id: phaseMotion; minimum: -1000000000; maximum: 1000000000; destination: root.phaseDestination }
    MotionScalar { id: depthMotion; minimum: 0; maximum: 240; destination: root.options.contourDepth }
    MotionScalar { id: widthMotion; minimum: 1; maximum: 12; destination: root.options.contourWidth }
    MotionScalar { id: reachMotion; minimum: 0; maximum: 100; destination: root.options.contourInnerReach }
    MotionScalar { id: haloWidthMotion; minimum: 2; maximum: 48; destination: root.options.contourHaloWidth }
    MotionScalar { id: colorMotion; minimum: 0; maximum: 100; destination: root.options.contourColorMix }
    MotionScalar { id: backendMotion; destination: root.wantsShader && root.shaderReady && !root.shaderFailed ? 1 : 0 }
    MotionScalar { id: innerMotion; destination: root.options.contourStyle === "line" ? 0 : 1 }
    MotionScalar { id: fillMotion; destination: root.options.contourStyle === "ribbon" ? root.options.contourFillOpacity/100 : 0 }
    MotionScalar { id: haloMotion; destination: root.options.contourHaloStrength/100 }
    MotionScalar { id: topMotion; destination: root.options.top ? 1 : 0 }
    MotionScalar { id: rightMotion; destination: root.options.right ? 1 : 0 }
    MotionScalar { id: bottomMotion; destination: root.options.bottom ? 1 : 0 }
    MotionScalar { id: leftMotion; destination: root.options.left ? 1 : 0 }

    // Keep the shader alive until a backend reversal has faded out. A missing
    // package never instantiates the ShaderEffect; Shapes remains functional.
    Loader {
        id: shaderLoader
        anchors.fill: parent
        active: root.shaderFileReady && (root.wantsShader || root.shaderWeight > 0)
        opacity: root.shaderReady && !root.shaderFailed ? Math.max(0.001,root.shaderWeight) : 0.001
        source: Qt.resolvedUrl("ContourShader.qml")
        onLoaded: {
            item.options = Qt.binding(() => root.renderOptions)
            item.bands = Qt.binding(() => root.bands)
            item.ink = Qt.binding(() => root.blendedInk)
            item.accent = Qt.binding(() => root.accent)
            item.factor = Qt.binding(() => root.factor)
            item.innerWeight = Qt.binding(() => innerMotion.value)
            item.fillWeight = Qt.binding(() => fillMotion.value)
            item.haloWeight = Qt.binding(() => haloMotion.value)
            item.edgeWeights = Qt.binding(() => root.edgeWeights)
        }
    }
    Repeater {
        model: ["top","right","bottom","left"]
        delegate: Loader {
            id: section
            required property int index
            required property string modelData
            anchors.fill: parent
            active: root.drawShape && root.edgeWeights[index] > 0 && root.basis.length > 0
            opacity: root.edgeWeights[index] * (root.shaderFailed ? 1 : 1-root.shaderWeight)
            sourceComponent: Shape {
                id: shape
                readonly property var part: Policy.sectionMesh(root.mesh,root.sections[section.modelData],fillMotion.value > 0)
                readonly property var outerPoints: root.points(part.outer)
                readonly property var innerPoints: root.points(part.inner)
                ShapePath {
                    fillColor: Qt.rgba(root.accent.r,root.accent.g,root.accent.b,fillMotion.value)
                    strokeWidth: -1
                    PathPolyline { path: fillMotion.value > 0 ? root.points(shape.part.ribbon) : [] }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: Qt.rgba(root.blendedInk.r,root.blendedInk.g,root.blendedInk.b,haloMotion.value*0.25)
                    strokeWidth: haloMotion.value > 0 ? (widthMotion.value+haloWidthMotion.value)*root.factor : -1
                    joinStyle: ShapePath.RoundJoin
                    capStyle: ShapePath.FlatCap
                    PathPolyline { path: haloMotion.value > 0 ? shape.outerPoints : [] }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: root.blendedInk
                    strokeWidth: Math.max(0.5,widthMotion.value*root.factor)
                    joinStyle: ShapePath.RoundJoin
                    capStyle: ShapePath.FlatCap
                    PathPolyline { path: shape.outerPoints }
                }
                ShapePath {
                    fillColor: "transparent"
                    strokeColor: Qt.rgba(root.accent.r,root.accent.g,root.accent.b,innerMotion.value*0.6)
                    strokeWidth: innerMotion.value > 0 ? Math.max(0.5,widthMotion.value*root.factor*0.55) : -1
                    joinStyle: ShapePath.RoundJoin
                    capStyle: ShapePath.FlatCap
                    PathPolyline { path: innerMotion.value > 0 ? shape.innerPoints : [] }
                }
            }
        }
    }
}
