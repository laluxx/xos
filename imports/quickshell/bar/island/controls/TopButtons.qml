// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   T O P   B U T T O N S                                                  │
// │   one side of the control centre's top row · session and panels          │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import QtQuick.Layouts
import Quickshell

import "../../../theme"
import "../../../services"
import "../../../components"
import "../../../components/SessionConfirmation.js" as Confirmation

// Small buttons, from `ControlsService.topCatalogue`: a session action runs
// (one that ends the session arms on the first click, red and labelled, and
// runs on the second), a door opens its panel or the settings.
RowLayout {
    id: root

    property var entries: []
    property string armed: ""
    property double armedAt: 0

    function clearConfirmation(): void {
        root.armed = ""
        root.armedAt = 0
        root.disarm.stop()
    }

    function activate(entry: var): void {
        if (!entry.session) {
            root.clearConfirmation()
            if (entry.panel === "") root.settingsRequested()
            else root.panelRequested(entry.panel)
            return
        }
        const now = Date.now()
        switch (Confirmation.request(entry, root.armed, root.armedAt, now)) {
        case "run":
            root.clearConfirmation()
            root.ran()
            SessionService.run(entry.id)
            break
        case "arm":
            root.armed = entry.id
            root.armedAt = now
            root.disarm.restart()
            break
        }
    }

    // The panel closes on any session action; lock would photograph it.
    signal ran()
    signal panelRequested(string panel)
    signal settingsRequested()

    spacing: 4

    readonly property Timer disarm: Timer {
        interval: 3000
        onTriggered: root.clearConfirmation()
    }

    Repeater {
        model: root.entries

        ActionSurface {
            id: button

            required property var modelData
            readonly property bool isArmed: root.armed !== "" && root.armed === button.modelData.id

            accessibleName: Tr.t(button.modelData.label)
            Accessible.description: button.modelData.destructive ? Tr.t("Requires confirmation") : ""
            onClicked: root.activate(button.modelData)
            onActiveFocusChanged: {
                if (!activeFocus && button.isArmed) root.clearConfirmation()
            }

            Layout.preferredWidth: button.isArmed ? label.implicitWidth + 34 : 32
            Layout.preferredHeight: 28
            radius: Theme.radiusSmall

            color: {
                if (button.isArmed)
                    return Theme.red
                return mouse.containsMouse ? Theme.surfaceHoverIn(QsWindow.window) : Qt.alpha(Theme.surfaceHoverIn(QsWindow.window), 0)
            }
            border.color: button.isArmed ? Theme.red
                : (mouse.containsMouse ? Theme.borderIn(QsWindow.window) : Qt.alpha(Theme.borderIn(QsWindow.window), 0))
            border.width: 1

            Behavior on Layout.preferredWidth {
                MotionNumber { motionRole: "feedback"; legacyEasing: Theme.easing }
            }
            Behavior on color { MotionColor { motionRole: "feedback" } }

            RowLayout {
                anchors.centerIn: parent
                spacing: 6

                Text {
                    text: button.modelData.icon
                    font.family: Theme.fontMono
                    font.pixelSize: 14
                    color: {
                        if (button.isArmed)
                            return Theme.accentText
                        return mouse.containsMouse ? Theme.accent : Theme.text
                    }
                }

                Text {
                    id: label
                    visible: button.isArmed
                    text: Tr.t(button.modelData.label)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    font.weight: Font.DemiBold
                    color: Theme.accentText
                }
            }

            MouseArea {
                id: mouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    button.forceActiveFocus(Qt.MouseFocusReason)
                    button.clicked()
                }
            }
        }
    }
}
