// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   S E S S I O N   P A N E L                                              │
// │   session menu · lock, suspend, log out, reboot, shut down               │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import "../../components/Keymap.js" as Keymap
import "../../components/LauncherNavigation.js" as PointerPolicy
import "../../components/SessionConfirmation.js" as Confirmation
import QtQuick
import Quickshell
import QtQuick.Layouts

import "../../theme"
import "../../services"
import "../../components"

// The session menu. The same actions (`SessionService.actions`) and the same
// two-press guard as the control centre's power row, in a larger,
// keyboard-first layout: arrows or Ctrl+N/P/F/B move, Enter commits, and the pointer drives
// the same selection.
FocusScope {
    id: root

    signal closed()

    property int selected: 0
    property string armed: ""
    property double armedAt: 0
    property var pointerPoint: null

    readonly property bool helpOpen: SessionService.helpOpen
    readonly property var keyRows: Keymap.layout("session", ({count:SessionService.actions.length}))
    function toggleHelp(): void {
        root.clearConfirmation()
        SessionService.helpOpen = !SessionService.helpOpen
        if (root.helpOpen && keyGuide.item) keyGuide.item.focusGuide()
        else root.forceActiveFocus()
    }
    function handleHelp(event: var): void {
        const result = Keymap.match(Keymap.layout("help"), event, Qt)
        event.accepted = true
        if (!result || !result.run) return
        if (result.id === "help" || result.id === "cancel") root.toggleHelp()
        else if (keyGuide.item) keyGuide.item.scroll(result.id === "up" || result.id === "page-up" ? -1 : 1,
            result.id === "page-up" || result.id === "page-down")
    }

    function hoverTile(tile: Item, event: var, index: int): void {
        const point = tile.mapToItem(null, event.x, event.y)
        const decision = PointerPolicy.pointerMoved(root.pointerPoint, point.x, point.y, false)
        root.pointerPoint = decision.point
        if (decision.select) root.selected = index
    }

    function clearConfirmation(): void {
        root.armed = ""
        root.armedAt = 0
        disarm.stop()
    }

    onSelectedChanged: root.clearConfirmation()
    onActiveFocusChanged: if (!activeFocus) root.clearConfirmation()
    Component.onCompleted: { SessionService.helpOpen = false; root.forceActiveFocus() }
    Component.onDestruction: SessionService.helpOpen = false

    Timer {
        id: disarm
        interval: 3000
        onTriggered: root.clearConfirmation()
    }

    function move(delta: int): void {
        const count = SessionService.actions.length
        if (count === 0)
            return
        root.selected = ((root.selected + delta) % count + count) % count
        root.clearConfirmation()
    }

    // The policy is shared by pointer, number shortcuts and Return. A
    // too-early second press cannot run a destructive command; a delayed
    // timer cannot extend the deadline.
    function activate(action: var): void {
        const now = Date.now()
        switch (Confirmation.request(action, root.armed, root.armedAt, now)) {
        case "run":
            root.clearConfirmation()
            root.closed()
            SessionService.run(action.id)
            break
        case "arm":
            root.armed = action.id
            root.armedAt = now
            disarm.restart()
            break
        }
    }

    Keys.onLeftPressed: event => { if (root.helpOpen) root.handleHelp(event); else root.move(-1) }
    Keys.onRightPressed: event => { if (root.helpOpen) root.handleHelp(event); else root.move(1) }
    Keys.onUpPressed: event => { if (root.helpOpen) root.handleHelp(event); else root.move(-1) }
    Keys.onDownPressed: event => { if (root.helpOpen) root.handleHelp(event); else root.move(1) }
    Keys.onReturnPressed: event => { if (!root.helpOpen && !event.isAutoRepeat) root.activate(SessionService.actions[root.selected]) }
    Keys.onEnterPressed: event => { if (!root.helpOpen && !event.isAutoRepeat) root.activate(SessionService.actions[root.selected]) }
    // Tab moves too, and 1 to 5 pick an action at once (a destructive one
    // still asks).
    Keys.onTabPressed: if (!root.helpOpen) root.move(1)
    Keys.onBacktabPressed: if (!root.helpOpen) root.move(-1)
    Keys.onPressed: event => {
        if (root.helpOpen) { root.handleHelp(event); return }
        const result = Keymap.match(root.keyRows, event, Qt)
        if (!result) return
        event.accepted = true
        if (!result.run) return
        const id = result.id
        if (id === "help") root.toggleHelp()
        else if (id === "cancel") { root.clearConfirmation(); root.closed() }
        else if (id === "activate") root.activate(SessionService.actions[root.selected])
        else if (id.startsWith("number:")) {
            root.selected = Number(id.slice(7))
            root.activate(SessionService.actions[root.selected])
        } else if (["up","down","left","right"].includes(id)) root.move(id === "up" || id === "left" ? -1 : 1)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: Tr.t("Session")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMedium
                font.weight: Font.DemiBold
                color: Theme.text
            }
            Item { Layout.fillWidth: true }
            Text {
                text: "C-n / C-p   ·   C-k   ·   C-h"
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.textMuted
            }
            IconButton { icon: "󰌶"; accessibleName: Tr.t("Keyboard help · C-h"); keyboardFocusable: false; active: root.helpOpen; onClicked: root.toggleHelp() }
        }

        Loader {
            id: keyGuide
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: root.helpOpen
            active: root.helpOpen
            source: "../../components/KeyGuide.qml"
            onLoaded: {
                item.rows = Qt.binding(() => Keymap.guideRows(root.keyRows))
                item.dismissed.connect(root.toggleHelp)
                item.focusGuide()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            visible: !root.helpOpen

            // The selection plate travels as one object, like Caelestia's
            // active indicator. Only the confirmation is painted separately.
            SelectionPlate {
                readonly property Item tile: tiles.itemAt(root.selected)
                targetX: tile ? tile.x : 0
                targetWidth: tile ? tile.width : 0
                height: parent.height
                radius: Theme.radiusLarge
                color: Qt.alpha(Theme.accent, 0.20)
                border.color: Theme.accent
                border.width: 1
                visible: tile !== null && root.armed === ""
            }

            RowLayout {
                anchors.fill: parent
                spacing: 8

                Repeater {
                    id: tiles
                    model: SessionService.actions

                    Rectangle {
                        id: tile

                        required property var modelData
                        required property int index

                        readonly property bool isSelected: root.selected === tile.index
                        readonly property bool isArmed: root.armed === tile.modelData.id

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumWidth: 0
                        radius: Theme.radiusLarge
                        color: tile.isArmed ? Theme.red : Qt.alpha(Theme.text, 0.035)
                        border.color: tile.isArmed ? Theme.red : Theme.borderIn(QsWindow.window)
                        border.width: tile.isSelected ? 0 : 1

                        Behavior on color { MotionColor { motionRole: "feedback" } }

                        Accessible.role: Accessible.Button
                        Accessible.name: Tr.t(tile.modelData.label)
                        Accessible.description: tile.modelData.destructive ? Tr.t("Requires confirmation") : ""
                        Accessible.onPressAction: {
                            root.selected = tile.index
                            root.activate(tile.modelData)
                        }

                        Column {
                            anchors.centerIn: parent
                            spacing: 5
                            scale: pointer.pressed ? 0.94 : 1
                            Behavior on scale {
                                MotionNumber { motionRole: "spatialLarge"; legacyEasing: Easing.OutCubic }
                            }

                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: tile.modelData.icon
                                font.family: Theme.fontMono
                                font.pixelSize: 28
                                color: tile.isArmed ? Theme.accentText
                                    : tile.isSelected ? Theme.accent : Theme.text
                                Behavior on color { MotionColor { motionRole: "feedback" } }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: Math.min(implicitWidth, Math.max(0, tile.width - 8))
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                                text: Tr.t(tile.isArmed ? "Confirm" : tile.modelData.label)
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                                font.weight: tile.isSelected ? Font.DemiBold : Font.Normal
                                color: tile.isArmed ? Theme.accentText : Theme.textMuted
                                Behavior on color { MotionColor { motionRole: "feedback" } }
                            }
                        }

                        StateLayer {
                            id: pointer
                            cornerRadius: tile.radius
                            ink: tile.isArmed ? Theme.accentText : Theme.text
                            onPositionChanged: event => root.hoverTile(tile, event, tile.index)
                            onClicked: {
                                root.selected = tile.index
                                root.activate(tile.modelData)
                            }
                        }
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: root.armed !== "" ? Tr.t("Press again to confirm · Esc or C-g to cancel")
                : Tr.t("Lock or suspend safely · session-ending actions ask for confirmation")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
            color: root.armed !== "" ? Theme.red : Theme.textMuted
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            Behavior on color { MotionColor { motionRole: "feedback" } }
        }
    }
}
