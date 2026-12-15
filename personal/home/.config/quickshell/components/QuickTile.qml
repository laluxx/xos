// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   Q U I C K   T I L E                                                    │
// │   a control centre toggle · icon, name and current state                 │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import Quickshell
import QtQuick.Layouts

import "../theme"
import "../services"

// A toggle that states what it is doing ("Bluetooth · WH-1000XM4", not
// "On"). The on state shows on the icon badge; filling the whole tile would
// turn a panel of toggles into blocks of accent.
ActionSurface {
    id: root

    property string icon: ""
    property string label: ""
    property string detail: ""
    property bool active: false
    property bool available: true

    // Tiles with a detail view get a chevron that opens it; the rest of the
    // tile still toggles.
    property bool expandable: false
    // An expandable tile opens its menu from anywhere on it but the icon,
    // which is what toggles.
    readonly property bool labelOpens: root.expandable

    signal toggled()
    signal expanded()

    keyboardFocusable: root.available
    accessibleName: root.label
    accessibleCheckable: !root.labelOpens
    accessibleChecked: root.active
    onClicked: {
        if (root.available) {
            if (root.labelOpens) root.expanded()
            else root.toggled()
        }
    }
    // Enter opens details (matching a click); Space toggles even when the
    // label opens a detail. Keep navigation chords for the owning scope.
    separateSpaceAction: true
    onSpaceClicked: { if (root.available) root.toggled() }

    radius: Theme.radiusMedium
    opacity: root.available ? 1 : 0.45

    color: mouse.containsMouse ? Theme.surfaceHoverIn(QsWindow.window) : Theme.surfaceIn(QsWindow.window)
    border.color: root.active ? Theme.accent : Theme.borderIn(QsWindow.window)
    border.width: 1

    Behavior on color { MotionColor { motionRole: "feedback" } }
    Behavior on border.color { MotionColor { motionRole: "feedback" } }
    Behavior on opacity { MotionNumber { motionRole: "feedback" } }

    // Above the tile-wide click area, so the icon's own area under it takes
    // the icon's clicks; the texts take none, and a click on them falls through.
    RowLayout {
        z: 1
        anchors.fill: parent
        anchors.margins: 12
        spacing: 11

        Rectangle {
            Layout.preferredWidth: 34
            Layout.preferredHeight: 34
            Layout.alignment: Qt.AlignVCenter
            radius: width / 2
            color: root.active ? Theme.accent : Theme.surfaceHoverIn(QsWindow.window)

            Behavior on color { MotionColor { motionRole: "feedback" } }

            MouseArea {
                anchors.fill: parent
                enabled: root.available && root.labelOpens
                cursorShape: Qt.PointingHandCursor
                onClicked: root.toggled()
            }

            Text {
                anchors.centerIn: parent
                text: root.icon
                font.family: Theme.fontMono
                font.pixelSize: 16
                color: root.active ? Theme.accentText : Theme.textMuted

                Behavior on color { MotionColor { motionRole: "feedback" } }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 1
            // Room for the chevron, which sits above this row rather than in
            // the layout so it can have its own hit area.
            Layout.rightMargin: root.expandable ? 16 : 0

            Text {
                Layout.fillWidth: true
                text: root.label
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
                font.weight: Font.DemiBold
                color: Theme.text
            }

            Text {
                Layout.fillWidth: true
                text: root.detail
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLabel
                color: root.active ? Theme.accent : Theme.textMuted

                Behavior on color { MotionColor { motionRole: "feedback" } }
            }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.available
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    // Declared last so it sits above the tile's own mouse area.
    Item {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 28
        visible: root.expandable

        Text {
            anchors.centerIn: parent
            text: "󰅂"
            font.family: Theme.fontMono
            font.pixelSize: 13
            color: chevron.containsMouse ? Theme.accent : Theme.textMuted

            Behavior on color { MotionColor { motionRole: "feedback" } }
        }

        MouseArea {
            id: chevron
            anchors.fill: parent
            hoverEnabled: true
            enabled: root.available
            cursorShape: Qt.PointingHandCursor
            onClicked: root.expanded()
        }
    }
}
