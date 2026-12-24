import QtQuick
import QtQuick.Shapes

// Progress that travels around a rounded surface, clockwise from the top centre.
// Drawn inside the edge, so a clipped island shows all of it.
Item {
    id: root
    property real progress: 0
    property color ink: "#a6e3a1"
    property real radius: height / 2
    property real topRadius: radius
    property real thickness: 3
    property real shown: progress
    readonly property real inset: thickness / 2
    readonly property real rt: Math.max(0.01, Math.min(topRadius, height / 2) - inset)
    readonly property real rb: Math.max(0.01, Math.min(radius, height / 2) - inset)
    readonly property real farX: width - inset
    readonly property real farY: height - inset
    Behavior on shown { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }

    component Edge: ShapePath {
        fillColor: "transparent"; capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
        startX: root.width / 2; startY: root.inset
        PathLine { x: root.farX - root.rt; y: root.inset }
        PathArc { x: root.farX; y: root.inset + root.rt; radiusX: root.rt; radiusY: root.rt }
        PathLine { x: root.farX; y: root.farY - root.rb }
        PathArc { x: root.farX - root.rb; y: root.farY; radiusX: root.rb; radiusY: root.rb }
        PathLine { x: root.inset + root.rb; y: root.farY }
        PathArc { x: root.inset; y: root.farY - root.rb; radiusX: root.rb; radiusY: root.rb }
        PathLine { x: root.inset; y: root.inset + root.rt }
        PathArc { x: root.inset + root.rt; y: root.inset; radiusX: root.rt; radiusY: root.rt }
        PathLine { x: root.width / 2; y: root.inset }
    }
    Shape {
        anchors.fill: parent; preferredRendererType: Shape.CurveRenderer
        Edge { strokeWidth: root.thickness; strokeColor: Qt.alpha(root.ink, 0.14) }
    }
    Shape {
        anchors.fill: parent; preferredRendererType: Shape.CurveRenderer
        visible: root.shown > 0.002
        Edge { strokeWidth: root.thickness * 3.4; strokeColor: Qt.alpha(root.ink, 0.16); trim.end: Math.min(1, root.shown) }
        Edge { strokeWidth: root.thickness; strokeColor: root.ink; trim.end: Math.min(1, root.shown) }
    }
}
