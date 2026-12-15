import QtQuick
import Quickshell
import "SpectrumPolicy.js" as Policy

// Optional analytic renderer. Each non-overlapping tile evaluates the same
// global radial field, so the four GPU draws agree at their boundaries.
Item {
    id: root
    property var options: Policy.normalise({})
    property var bands: Policy.zero()
    property color ink: "white"
    property color accent: "white"
    property real factor: 1
    property real innerWeight: 0
    property real fillWeight: 0
    property real haloWeight: 0
    property var edgeWeights: [1,1,1,1]
    readonly property var filtered: Policy.filteredContourBands(bands,options.contourSmoothing)
    readonly property var tiles: Policy.contourTiles(width,height,options,factor)
    property int generation: 0
    readonly property bool ready: allCompiled(generation)
    readonly property bool failed: anyFailed(generation)
    function allCompiled(revision: int): bool {
        if (!tiles.length) return false
        for (let i=0;i<tiles.length;i++) {
            const item=draws.itemAt(i)
            if (!item || item.status !== ShaderEffect.Compiled) return false
        }
        return true
    }
    function anyFailed(revision: int): bool {
        for (let i=0;i<tiles.length;i++) {
            const item=draws.itemAt(i)
            if (item && item.status === ShaderEffect.Error) return true
        }
        return false
    }
    function four(index: int): vector4d {
        return Qt.vector4d(filtered[index],filtered[index+1],filtered[index+2],filtered[index+3])
    }
    readonly property vector4d packed0: four(0)
    readonly property vector4d packed1: four(4)
    readonly property vector4d packed2: four(8)
    readonly property vector4d packed3: four(12)
    readonly property vector4d packed4: four(16)
    readonly property vector4d packed5: four(20)
    readonly property vector4d packed6: four(24)
    readonly property vector4d packed7: four(28)
    readonly property vector4d packed8: four(32)
    readonly property vector4d packed9: four(36)
    readonly property vector4d packed10: four(40)
    readonly property vector4d packed11: four(44)
    readonly property vector4d packed12: four(48)
    readonly property vector4d packed13: four(52)
    readonly property vector4d packed14: four(56)
    readonly property vector4d packed15: four(60)
    Repeater {
        id: draws
        model: root.tiles.length
        onItemAdded: (index, item) => root.generation++
        onItemRemoved: (index, item) => root.generation++
        delegate: ShaderEffect {
            id: tile
            required property int index
            readonly property var box: root.tiles[index] ?? ({x:0,y:0,width:0,height:0})
            x: box.x; y: box.y; width: box.width; height: box.height
            readonly property vector2d screenSize: Qt.vector2d(root.width,root.height)
            readonly property vector2d tileOrigin: Qt.vector2d(x,y)
            readonly property vector2d tileSize: Qt.vector2d(width,height)
            readonly property real margin: (root.options.inset+root.options.contourWidth)*root.factor
            readonly property real radius: root.options.contourRadius*root.factor
            readonly property real depth: Math.min(root.options.contourDepth*root.factor,Math.min(root.width,root.height)*.36)
            readonly property real lineWidth: Math.max(.5,root.options.contourWidth*root.factor)
            readonly property real exponent: root.options.amplitudeCurve/100
            readonly property real phase: root.options.contourPhase/100
            readonly property real cycles: root.options.contourMapping === "mirror" ? 2 : 1
            readonly property real floorLevel: root.options.contourFloor/100
            readonly property real innerReach: root.options.contourInnerReach/100
            readonly property real innerWeight: root.innerWeight
            readonly property real fillWeight: root.fillWeight
            readonly property real haloWeight: root.haloWeight
            readonly property real haloWidth: root.options.contourHaloWidth*root.factor
            readonly property color ink: root.ink
            readonly property color accent: root.accent
            readonly property vector4d edgeWeights: Qt.vector4d(root.edgeWeights[0],root.edgeWeights[1],root.edgeWeights[2],root.edgeWeights[3])
            readonly property vector4d b0: root.packed0
            readonly property vector4d b1: root.packed1
            readonly property vector4d b2: root.packed2
            readonly property vector4d b3: root.packed3
            readonly property vector4d b4: root.packed4
            readonly property vector4d b5: root.packed5
            readonly property vector4d b6: root.packed6
            readonly property vector4d b7: root.packed7
            readonly property vector4d b8: root.packed8
            readonly property vector4d b9: root.packed9
            readonly property vector4d b10: root.packed10
            readonly property vector4d b11: root.packed11
            readonly property vector4d b12: root.packed12
            readonly property vector4d b13: root.packed13
            readonly property vector4d b14: root.packed14
            readonly property vector4d b15: root.packed15
            fragmentShader: "file://" + Quickshell.shellPath("desktop/.generated/contour-25.frag.qsb").split("/").map(part => encodeURIComponent(part)).join("/")
            onStatusChanged: root.generation++
        }
    }
}
