import QtQuick
import QtQuick.Shapes
import Quickshell
import "../theme"

// Caelestia's expanding thumb and morphing check/cross, on the existing
// controlled-value API. Neither pointer nor keyboard writes `checked`.
ActionSurface {
    id: root

    property bool checked: false
    signal toggled(bool checked)

    accessibleName: parent?.controlLabel || qsTr("Toggle")
    accessibleRole: Accessible.CheckBox
    accessibleCheckable: true
    accessibleChecked: checked
    onClicked: root.toggled(!root.checked)
    Accessible.onToggleAction: { if (root.enabled) root.clicked() }

    implicitHeight: Theme.caelestiaVisual ? Math.max(24, Theme.type.normal + 2 * Theme.padding.smaller) : 22
    implicitWidth: Theme.caelestiaVisual ? Math.round(implicitHeight * 1.7) : 40
    radius: Math.min(height / 2, Theme.radiusPill)
    opacity: enabled ? 1 : 0.45
    color: checked ? Theme.accent : Theme.surfaceHoverIn(QsWindow.window)
    border.color: checked ? Theme.accent : Theme.borderIn(QsWindow.window)
    border.width: 1

    Behavior on opacity { MotionNumber { motionRole: "feedback" } }
    Behavior on color { MotionColor { motionRole: "feedback" } }
    Behavior on border.color { MotionColor { motionRole: "feedback" } }

    Rectangle {
        id: thumb
        readonly property real inset: Theme.caelestiaVisual ? Theme.padding.small / 2 : 3
        readonly property real restWidth: Math.max(0, root.height - 2 * inset)
        // Bound the thumb at every interpolated position, even on a narrow
        // caller-specified switch or at the highest visual scale.
        readonly property real targetWidth: Math.max(0, Math.min(root.width - 2 * inset,
            restWidth * (Theme.caelestiaVisual && pointer.pressed ? 1.3 : 1)))
        property real travel: root.checked ? 1 : 0
        property real stretch: targetWidth
        width: Math.max(0, Math.min(stretch, root.width - 2 * inset))
        height: restWidth
        x: inset + Math.max(0, root.width - width - 2 * inset) * Math.max(0, Math.min(1, travel))
        anchors.verticalCenter: parent.verticalCenter
        radius: Math.min(height / 2, Theme.radiusPill)
        color: root.checked ? Theme.accentText : Theme.textMuted

        Behavior on travel { MotionNumber { motionRole: "standard"; legacyDuration: Theme.durationFast; legacyEasing: Theme.easing } }
        Behavior on stretch { MotionNumber { motionRole: "standard" } }
        Behavior on color { MotionColor { motionRole: "feedback" } }

        Shape {
            id: glyph
            anchors.centerIn: parent
            width: Math.max(0, Math.min(thumb.width, thumb.height) - 2 * Theme.padding.small)
            height: width
            visible: Theme.caelestiaVisual && width > 0
            // All intermediate coordinates remain inside the glyph's bounds.
            readonly property real p: Math.max(0, Math.min(1, thumb.travel))
            property real press: pointer.pressed ? 1 : 0
            function blend(a, b) { return a + (b - a) * p }
            function flat(v) { return v + (0.5 - v) * press }
            Behavior on press { MotionNumber { motionRole: "feedback" } }
            ShapePath {
                fillColor: "transparent"
                strokeColor: root.checked ? Theme.accent : Theme.surfaceHoverIn(QsWindow.window)
                strokeWidth: Math.max(1, glyph.width * 0.15)
                capStyle: Theme.radiusPill > 0 ? ShapePath.RoundCap : ShapePath.SquareCap
                startX: glyph.width * 0.15
                startY: glyph.height * glyph.flat(glyph.blend(0.15, 0.5))
                PathLine { x: glyph.width * glyph.blend(0.85, 0.4); y: glyph.height * glyph.flat(glyph.blend(0.85, 0.7)) }
                PathMove { x: glyph.width * glyph.blend(0.15, 0.4); y: glyph.height * glyph.flat(glyph.blend(0.85, 0.7)) }
                PathLine { x: glyph.width * 0.85; y: glyph.height * glyph.flat(glyph.blend(0.15, 0.2)) }
                Behavior on strokeColor { MotionColor { motionRole: "feedback" } }
            }
        }
    }

    StateLayer {
        id: pointer
        ink: root.checked ? Theme.accentText : Theme.text
        cornerRadius: root.radius
        onClicked: root.clicked()
    }
}
