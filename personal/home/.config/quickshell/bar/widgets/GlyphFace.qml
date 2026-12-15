import QtQuick

import "../../theme"

// A separate type so workspace Repeater delegates can resolve the glyph
// loader during a live reload.
Loader {
    id: root

    required property string alphabet
    required property string selectedStyle
    required property string label
    required property color ink
    required property real weight
    required property real minimumWidth
    required property real horizontalPadding

    readonly property real naturalWidth: item
        ? Math.max(root.minimumWidth, item.implicitWidth + 2 * root.horizontalPadding)
        : root.minimumWidth

    anchors.centerIn: parent
    active: root.weight > 0 || root.selectedStyle === root.alphabet
    visible: root.weight > 0
    opacity: root.weight

    sourceComponent: Text {
        text: root.label
        textFormat: Text.PlainText
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeSmall
        font.weight: Font.DemiBold
        font.features: { "tnum": 1 }
        color: root.ink
    }
}
