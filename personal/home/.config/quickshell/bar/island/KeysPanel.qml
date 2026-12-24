// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   K E Y S   P A N E L                                                    │
// │   keybinding cheat sheet                                                 │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import "../../components/Keymap.js" as Keymap
import "../../components/ShortcutActions.js" as Actions
import "../../components/ShortcutSelection.js" as Selection
import QtQuick
import QtQuick.Layouts
import Quickshell

import "../../theme"
import "../../services"
import "../../components"

// The executable key sheet. Selection stays with the exact binding across
// asynchronous compositor refreshes. Pointer scrolling never activates a row.
ColumnLayout {
    id: root

    signal closed()
    property bool standalone: false
    spacing: 10
    readonly property var entries: ShortcutService.sheetFind(field.text)
    readonly property int shown: root.entries.filter(entry => !entry.heading).length
    property var selection: ({ id: "", armed: 0 })
    property string lastFilter: ""
    readonly property var selected: root.entries.find(row => !row.heading && row.id === root.selection?.id)
    readonly property string hint: root.selection.armed ? Tr.t("Activate again to run the configured action")
        : ShortcutService.executionBusy ? Tr.t("Running action…")
        : ShortcutService.executionMessage || (root.selected?.execution?.reason ?? Tr.t("C-k / Enter to run · C-n / C-p to move"))

    property bool helpOpen: false
    readonly property var keyRows: Keymap.layout("keys", ({}))
    function toggleHelp(): void {
        root.selection = { id: root.selection.id, armed: 0 }
        root.helpOpen = !root.helpOpen
        root.forceSearchFocus()
    }
    function handleHelp(event: var): void {
        const result = Keymap.match(Keymap.layout("help"), event, Qt)
        event.accepted = true
        if (!result || !result.run) return
        if (result.id === "help" || result.id === "cancel") root.toggleHelp()
        else if (keyGuide.item) keyGuide.item.scroll(result.id === "up" || result.id === "page-up" ? -1 : 1,
            result.id === "page-up" || result.id === "page-down")
    }

    function refresh(): void {
        const filter = JSON.stringify([field?.text ?? "", ShortcutService.sheetTab])
        const changed = filter !== root.lastFilter
        root.lastFilter = filter
        root.selection = Selection.choose(changed ? { id: "", armed: 0 } : (root.selection ?? { id: "", armed: 0 }),
            Actions.select(root.entries, root.selection?.id ?? "", changed))
        if (changed && list) list.positionViewAtBeginning()
    }
    onEntriesChanged: refresh()
    Component.onCompleted: {
        refresh()
        HyprlandService.loadBinds()
        if (root.visible) field.forceActiveFocus()
    }
    function forceSearchFocus(): void {
        if (root.helpOpen && keyGuide.item) keyGuide.item.focusGuide()
        else field.forceActiveFocus()
    }
    function clearSearch(): void { field.clear(); root.reset() }
    function reset(): void {
        root.selection = { id: Actions.select(root.entries, "", true), armed: 0 }
        list.positionViewAtBeginning()
    }
    function choose(id: string, reveal: bool): void {
        ShortcutService.executionMessage = ""
        root.selection = Selection.choose(root.selection, id)
        if (reveal) {
            const index = root.entries.findIndex(row => !row.heading && row.id === id)
            if (index >= 0) list.positionViewAtIndex(index, ListView.Contain)
        }
    }
    function move(delta: int): void { root.choose(Actions.step(root.entries, root.selection.id, delta), true) }
    function activate(row: var): void {
        if (!row || row.heading || ShortcutService.executionBusy) return
        root.choose(row.id, false)
        if (!row.execution.kind) return
        const result = Selection.request(root.selection, row.id, !!row.execution.confirm, Date.now())
        root.selection = result.state
        if (root.selection.armed) expiry.restart()
        if (result.run && ShortcutService.invoke(row.id, !!row.execution.confirm)) {
            // Shell actions own their panel lifecycle. Legacy actions leave the
            // browser visible so command failures can be reported accurately.
            if (row.execution.kind !== "shell") root.selection = { id: row.id, armed: 0 }
        }
    }
    Timer { id: expiry; interval: 3000; onTriggered: root.selection = { id: root.selection.id, armed: 0 } }

    // A key drawn as a keycap: the settings page's, one step smaller.
    component Cap: Rectangle {
        property string label: ""

        implicitWidth: Math.max(24, capText.implicitWidth + 14)
        implicitHeight: 22
        radius: Math.max(0, Theme.radiusSmall - 2)
        color: Theme.surfaceIn(QsWindow.window)
        border.color: Theme.borderIn(QsWindow.window)
        border.width: 1

        Text {
            id: capText
            anchors.centerIn: parent
            text: parent.label
            // An arrow is a glyph from the icon font, which only the mono
            // face carries; everything else is a word or a letter.
            readonly property bool glyph: parent.label.codePointAt(0) >= 0xE000
            font.family: capText.glyph ? Theme.fontMono : Theme.fontFamily
            font.pixelSize: capText.glyph ? Theme.fontSizeRegular : Theme.fontSizeSmall
            font.weight: Font.DemiBold
            color: Theme.text
        }
    }

    // ── FIELD ───────────────────────────────────────────────────────────────

    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: ShortcutService.sheetFieldHeight
        spacing: 12

        Text {
            text: "󰌌"
            font.family: Theme.fontMono
            font.pixelSize: 17
            color: Theme.accent
        }

        TextInput {
            id: field

            Layout.fillWidth: true
            font.family: Theme.fontFamily
            font.pixelSize: 16
            color: Theme.text
            clip: true
            selectByMouse: true
            selectionColor: Theme.accent
            selectedTextColor: Theme.accentText

            onTextChanged: if (list) root.reset()
            readOnly: root.helpOpen
            Keys.priority: Keys.BeforeItem
            Keys.onShortcutOverride: event => {
                const rows = root.helpOpen ? Keymap.layout("help") : root.keyRows
                if (Keymap.match(rows, event, Qt, field.inputMethodComposing)) event.accepted = true
            }
            Keys.onPressed: event => {
                if (field.inputMethodComposing) return
                if (root.helpOpen) { root.handleHelp(event); return }
                const command = Keymap.match(root.keyRows, event, Qt)
                if (command) {
                    event.accepted = true
                    if (!command.run) return
                    if (command.id === "help") root.toggleHelp()
                    else if (command.id === "activate") root.activate(root.selected)
                    else if (command.id === "cancel") {
                        if (event.key === Qt.Key_Escape && field.text !== "") field.clear()
                        else root.closed()
                    } else if (command.id === "refine") field.selectAll()
                    else if (command.id === "down" || command.id === "up") root.move(command.id === "up" ? -1 : 1)
                    else if (command.id === "page-up" || command.id === "page-down") {
                        const page = Math.max(1, Math.floor(list.height / ShortcutService.sheetRowHeight) - 1)
                        root.move(command.id === "page-up" ? -page : page)
                    }
                    return
                }
                if (Actions.activation(event, Qt)) {
                    event.accepted = true
                    if (!event.isAutoRepeat) root.activate(root.selected)
                    return
                }
                if (event.modifiers === Qt.NoModifier && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
                    root.move(event.key === Qt.Key_Up ? -1 : 1)
                    event.accepted = true
                }
            }
            onActiveFocusChanged: if (!activeFocus) root.selection = { id: root.selection.id, armed: 0 }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: field.text === ""
                text: Tr.t("Find a key, or what it does…")
                color: Theme.textMuted
                font: field.font
            }
        }

        IconButton { icon: "󰌶"; accessibleName: Tr.t("Keyboard help · C-h"); keyboardFocusable: false; active: root.helpOpen; onClicked: root.toggleHelp() }
        IconButton {
            visible: !root.helpOpen && field.text !== ""
            icon: "󰅖"; accessibleName: Tr.t("Clear search")
            onClicked: { root.clearSearch(); field.forceActiveFocus() }
        }
        IconButton {
            icon: "󰑐"; visible: !root.helpOpen; accessibleName: Tr.t("Refresh shortcuts")
            onClicked: { HyprlandService.loadBinds(); field.forceActiveFocus() }
        }
        Text {
            text: field.text === "" ? Tr.t("%1 keys").arg(ShortcutService.sheetCount)
                : Tr.t("%1 of %2").arg(root.shown).arg(ShortcutService.sheetCount)
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
            color: Theme.textMuted
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: Theme.borderIn(QsWindow.window)
    }

    // impasto's keys and the user's own, when there are any of the second.
    SegmentedControl {
        visible: !root.helpOpen && ShortcutService.sheetTabbed
        Layout.alignment: Qt.AlignHCenter
        options: ShortcutService.sheetTabs
        current: ShortcutService.sheetTab
        onSelected: id => {
            ShortcutService.sheetTab = id
            root.reset()
            field.forceActiveFocus()
        }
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

    // ── LIST ────────────────────────────────────────────────────────────────

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: !root.helpOpen

        Text {
            anchors.centerIn: parent
            visible: root.entries.length === 0
            text: HyprlandService.binds.length === 0 ? Tr.t("Reading the keys…") : Tr.t("No key does that.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeRegular
            color: Theme.textMuted
        }

        ListView {
            id: list
            anchors.fill: parent
            anchors.rightMargin: 16
            clip: true
            model: root.entries
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            delegate: Item {
                id: entry
                required property var modelData
                width: list.width
                height: modelData.heading ? ShortcutService.sheetHeadingHeight : ShortcutService.sheetRowHeight
                Text {
                    visible: entry.modelData.heading
                    anchors.left: parent.left; anchors.leftMargin: 10
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 6
                    text: entry.modelData.heading ? entry.modelData.name.toUpperCase() : ""
                    font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeLabel
                    font.weight: Font.DemiBold; font.letterSpacing: 0.8; color: Theme.accent
                }
                Rectangle {
                    id: plate
                    visible: !entry.modelData.heading
                    anchors.fill: parent
                    radius: Theme.radiusSmall
                    readonly property bool selected: !entry.modelData.heading && entry.modelData.id === root.selection.id
                    readonly property bool runnable: !!entry.modelData.execution?.kind
                    color: selected ? Qt.alpha(Theme.accent, 0.16) : rowHover.hovered
                        ? Theme.surfaceIn(QsWindow.window) : "transparent"
                    border.width: selected ? 1 : 0
                    border.color: Qt.alpha(Theme.accent, 0.45)
                    Behavior on color { MotionColor { motionRole: "feedback" } }
                    HoverHandler { id: rowHover; cursorShape: plate.runnable ? Qt.PointingHandCursor : Qt.ArrowCursor }
                    TapHandler {
                        enabled: plate.visible
                        onTapped: {
                            field.forceActiveFocus()
                            root.activate(entry.modelData)
                        }
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: entry.modelData.action ?? ""
                    Accessible.description: entry.modelData.execution?.reason ?? Tr.t("Run shortcut")
                    Accessible.onPressAction: if (plate.visible) root.activate(entry.modelData)
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 8
                        spacing: 10
                        Text {
                            Layout.fillWidth: true
                            text: entry.modelData.action ?? ""
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeRegular
                            color: plate.runnable ? Theme.text : Theme.textMuted
                        }
                        Row {
                            spacing: 4
                            Repeater {
                                model: entry.modelData.caps ?? []
                                Cap { required property string modelData; label: modelData }
                            }
                        }
                        Text {
                            Layout.preferredWidth: 16
                            text: plate.runnable ? "󰁔" : "·"
                            color: plate.selected && plate.runnable ? Theme.accent : Theme.textMuted
                            font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeRegular
                        }
                    }
                }
            }
        }
        LauncherScrollBar {
            anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: parent.right
            width: implicitWidth; flickable: list; rowStep: ShortcutService.sheetRowHeight
            alwaysVisible: true
        }
    }
    Text {
        Layout.fillWidth: true
        text: root.hint
        color: root.selection.armed ? Theme.accent : Theme.textMuted
        font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
        elide: Text.ElideRight
    }
}
