// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   T A B   S T R I P                                                      │
// │   tabs within a settings page                                            │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import Quickshell
import QtQuick.Layouts

import "../theme"
import "MenuKeys.js" as MenuKeys
import "ChoiceNavigation.js" as Choices

// Pills naming the parts of a settings page, all visible, the current one
// filled. A page with a single part gets no strip.
Item {
    id: root

    // Entries of { id, label }.
    property var tabs: []
    property string current: ""

    signal picked(string id)

    activeFocusOnTab: visible && enabled
    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr("Settings tabs")

    function advance(delta: int): void {
        const next = Choices.adjacent(root.tabs, root.current, delta)
        if (next !== null && next !== root.current) root.picked(next)
    }
    Keys.onPressed: event => {
        if (MenuKeys.handle(event, Qt, { left: () => root.advance(-1), right: () => root.advance(1) })) return
        if (event.modifiers !== Qt.NoModifier) return
        if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
            event.accepted = true
            root.advance(event.key === Qt.Key_Left ? -1 : 1)
        }
    }

    Layout.fillWidth: true
    implicitHeight: root.tabs.length > 1 ? 30 : 0
    visible: root.tabs.length > 1

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 2
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.caelestiaVisual ? Theme.spacing.small : 4

        Repeater {
            model: root.tabs

            Rectangle {
                id: pill

                required property var modelData

                readonly property bool active: pill.modelData.id === root.current

                width: caption.implicitWidth + 2 * Theme.padding.larger
                height: 26
                radius: Math.min(height / 2, Theme.radiusPill)
                color: pill.active ? Theme.accent
                    : (pillMouse.containsMouse ? Theme.surfaceHoverIn(QsWindow.window) : Theme.surfaceIn(QsWindow.window))
                border.color: root.activeFocus && pill.active ? Theme.accentText : pill.active ? Theme.accent : Theme.borderIn(QsWindow.window)
                border.width: root.activeFocus && pill.active ? 2 : 1

                Behavior on color { MotionColor { motionRole: "feedback" } }
                Behavior on border.color { MotionColor { motionRole: "feedback" } }

                Text {
                    id: caption

                    anchors.centerIn: parent
                    text: pill.modelData.label
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    font.weight: pill.active ? Font.DemiBold : Font.Normal
                    color: pill.active ? Theme.accentText : Theme.textMuted

                    Behavior on color { MotionColor { motionRole: "feedback" } }
                }

                Accessible.role: Accessible.PageTab
                Accessible.name: pill.modelData.label
                Accessible.selectable: true
                Accessible.selected: pill.active
                Accessible.onPressAction: { if (root.enabled) root.picked(pill.modelData.id) }

                StateLayer {
                    id: pillMouse
                    cornerRadius: pill.radius
                    ink: pill.active ? Theme.accentText : Theme.text
                    onClicked: root.picked(pill.modelData.id)
                }
            }
        }
    }
}
