import QtQuick
import QtQuick.Shapes

// A filled circle whose checkmark draws itself, or a mark that something stopped.
Item {
    id: root
    property bool done: false
    property bool stopped: false
    property color ink: stopped ? "#f38ba8" : "#a6e3a1"
    Rectangle {
        anchors.fill: parent; radius: width / 2; color: root.ink
        opacity: root.done || root.stopped ? 1 : 0.18
        scale: root.done || root.stopped ? 1 : 0.8
        Behavior on opacity { NumberAnimation { duration: 400 } }
        Behavior on scale { NumberAnimation { duration: 520; easing.type: Easing.OutBack; easing.overshoot: 2.4 } }
    }
    Rectangle {
        anchors.centerIn: parent; width: parent.width * 0.3; height: width; radius: width / 2
        color: root.ink; visible: !root.done && !root.stopped
    }
    Text { anchors.centerIn: parent; visible: root.stopped; text: "!"; color: "#11111b"; font.pixelSize: root.height * 0.62; font.weight: Font.Bold }
    Shape {
        width: 34; height: 34; scale: root.width / 34; transformOrigin: Item.TopLeft
        visible: tick.trim.end > 0.01; preferredRendererType: Shape.CurveRenderer
        ShapePath {
            id: tick
            strokeColor: "#11111b"; strokeWidth: 3.6; fillColor: "transparent"
            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            trim.end: root.drawn
            startX: 10; startY: 17.5
            PathLine { x: 15; y: 22.5 }
            PathLine { x: 24.5; y: 12.5 }
        }
    }
    property real drawn: done ? 1 : 0
    Behavior on drawn { SequentialAnimation { PauseAnimation { duration: 240 } NumberAnimation { duration: 420; easing.type: Easing.OutCubic } } }
}
