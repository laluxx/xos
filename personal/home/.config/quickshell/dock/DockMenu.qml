import QtQuick
import QtQuick.Layouts
import Quickshell
import "../theme"
import "../services"
import "../components"
import "../components/SurfaceActions.js" as Actions
import "../components/SessionConfirmation.js" as Confirmation
import "../components/LauncherContext.js" as Context
import "../components/Keymap.js" as Keymap

// The dock keeps its original surface and input mask. Only the open menu
// owns keyboard focus. Rows are resolved against the live service on activation.
FocusScope {
    id: root
    required property var item
    property real maximumHeight: 420
    property real maximumWidth: Theme.dockMenuWidth
    property bool hadFocus: false
    signal closed()
    readonly property var rows: Actions.dockRows(root.item)
    property string selectedId: ""
    property string armed: ""
    property double armedAt: 0
    property bool ready: false
    property var pointerPoint: null
    readonly property int rowHeight: Math.max(38, Theme.dockMenuRow)
    implicitWidth: Math.min(Theme.dockMenuWidth, root.maximumWidth)
    implicitHeight: Math.min(root.maximumHeight, heading.implicitHeight + 2 * Theme.dockMenuPadding + Math.max(root.helpOpen ? 5 : 0, root.rows.length) * (root.rowHeight + 2) + footerRow.implicitHeight + 12)
    width: implicitWidth
    height: implicitHeight
    focus: true

    property bool helpOpen: false
    readonly property var keyRows: Keymap.layout("dock", ({count:root.rows.length}))
    function toggleHelp(): void {
        root.clearConfirmation()
        root.helpOpen = !root.helpOpen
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

    function clearConfirmation(): void {
        root.armed = ""
        root.armedAt = 0
        timeout.stop()
    }
    Timer { id: timeout; interval: Confirmation.timeoutMs(); onTriggered: root.clearConfirmation() }
    function select(index: int, reveal: bool): void {
        const row = root.rows[index]
        if (!row) return
        if (root.selectedId !== row.id) root.clearConfirmation()
        root.selectedId = row.id
        list.currentIndex = index
        if (reveal) list.positionViewAtIndex(index, ListView.Contain)
    }
    function reconcile(): void {
        if (root.armed !== "" && !root.rows.some(row => Actions.confirmationKey(row) === root.armed))
            root.clearConfirmation()
        const index = Actions.restore(root.rows, root.selectedId)
        if (index < 0) { root.closed(); return }
        root.select(index, true)
    }
    onRowsChanged: if (root.ready) root.reconcile()
    Component.onCompleted: {
        root.ready = true
        root.reconcile()
        root.forceActiveFocus()
    }
    onActiveFocusChanged: {
        if (activeFocus) root.hadFocus = true
        else {
            root.clearConfirmation()
            if (root.ready && root.hadFocus) root.closed()
        }
    }

    function run(id: string): void {
        if (!root.item || LockService.locked) return
        const current = DockService.items.filter(item => item.key === root.item.key)
        if (current.length !== 1) { root.closed(); return }
        const target = current[0]
        const row = Actions.exact(Actions.dockRows(target), id)
        if (!row) { root.reconcile(); return }
        const key = Actions.confirmationKey(row)
        const decision = Confirmation.request({id:key, destructive:row.destructive}, root.armed, root.armedAt, Date.now())
        if (decision === "arm") { root.armed = key; root.armedAt = Date.now(); timeout.restart(); return }
        if (decision !== "run") return
        root.clearConfirmation()
        if (row.address && !HyprlandService.clients.some(client => client.address === row.address)) return
        if (id === "pin") { DockService.togglePin(target.id); return }
        // Release focus before asking the compositor to focus a client.
        root.closed()
        if (id.startsWith("window:")) {
            const window = target.windows.find(w => w.address === row.address)
            if (window.minimized) HyprlandService.restoreWindow(row.address)
            else HyprlandService.focusWindow(row.address)
        } else if (id === "launch") DockService.launch(target)
        else if (id === "copy-id") LauncherService.copy(target.id)
        else if (id === "close") {
            for (const window of target.windows)
                if (Actions.addressValid(window.address) && HyprlandService.clients.some(client => client.address === window.address))
                    HyprlandService.closeWindow(window.address)
        }
        else if (id === "minimize") HyprlandService.minimizeWindow(row.address)
        else if (id === "restore") HyprlandService.restoreWindow(row.address)
    }
    Keys.onPressed: event => {
        if (root.helpOpen) { root.handleHelp(event); return }
        const result = Keymap.match(root.keyRows, event, Qt)
        if (result) {
            event.accepted = true
            if (!result.run) return
            const id = result.id
            if (id === "help") root.toggleHelp()
            else if (id === "cancel") root.closed()
            else if (id === "activate") root.run(root.selectedId)
            else if (id.startsWith("number:")) {
                const index = Number(id.slice(7))
                root.select(index, true)
                if (root.rows[index]) root.run(root.rows[index].id)
            } else if (["up","down","left","right"].includes(id))
                root.select(Context.step(root.rows, list.currentIndex, id === "up" || id === "left" ? -1 : 1), true)
            return
        }
        if (event.modifiers === Qt.NoModifier && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
            root.select(Context.step(root.rows, list.currentIndex, event.key === Qt.Key_Up ? -1 : 1), true)
            event.accepted = true
        } else if ((event.modifiers === Qt.NoModifier || event.modifiers === Qt.KeypadModifier) && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
            event.accepted = true
            if (!event.isAutoRepeat) root.run(root.selectedId)
        }
    }

    Rectangle {
        id: ground
        anchors.fill: parent
        radius: Theme.radiusMedium
        color: Theme.groundOf(Theme.dockStyle)
        border.color: Theme.rimOf(Theme.dockStyle)
        border.width: 1
        GlassSheen { shape: ground; style: Theme.dockStyle; visible: Theme.dockGlass }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.dockMenuPadding
        spacing: 6
        RowLayout {
            id: heading
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: root.item?.name ?? ""; elide: Text.ElideRight; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeRegular; font.weight: Font.DemiBold; color: Theme.text }
            Text { text: root.rows.length; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeLabel; color: Theme.textMuted }
        }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.helpOpen
            ListView {
                id: list
                anchors.fill: parent
                anchors.rightMargin: rail.width + 4
                clip: true
                keyNavigationEnabled: false
                model: root.rows
                spacing: 2
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: Theme.durationMedium
                highlightMoveVelocity: -1
                highlight: Rectangle { radius: Theme.radiusSmall; color: Theme.veilHoverOf(Theme.dockStyle) }
                delegate: Item {
                    id: delegate
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: root.rowHeight
                    Accessible.role: Accessible.Button
                    Accessible.name: Tr.t(modelData.label)
                    Accessible.onPressAction: { root.select(index, true); root.run(modelData.id) }
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 6
                        spacing: 8
                        Text { text: delegate.modelData.icon; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeRegular; color: delegate.modelData.destructive ? Theme.red : Theme.accent }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text { Layout.fillWidth: true; text: root.armed === Actions.confirmationKey(delegate.modelData) ? Tr.t("Activate again to confirm") : Tr.t(delegate.modelData.label); elide: Text.ElideRight; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall; color: delegate.modelData.destructive ? Theme.red : Theme.text }
                            Text { Layout.fillWidth: true; visible: text !== ""; text: delegate.modelData.subtitle ?? ""; elide: Text.ElideRight; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeLabel; color: Theme.textMuted }
                        }
                        Text { visible: delegate.index < 9; text: "M-" + (delegate.index + 1); font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeLabel; color: Theme.textMuted }
                    }
                    StateLayer {
                        cornerRadius: Theme.radiusSmall
                        onPositionChanged: event => {
                            const p = mapToItem(null, event.x, event.y)
                            const last = root.pointerPoint
                            root.pointerPoint = p
                            if (!list.moving && (!last || Math.abs(p.x-last.x)+Math.abs(p.y-last.y)>0.5)) root.select(delegate.index, false)
                        }
                        onClicked: { root.select(delegate.index, true); root.run(delegate.modelData.id) }
                    }
                }
            }
            LauncherScrollBar { id: rail; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: implicitWidth; flickable: list; rowStep: root.rowHeight + 2 }
        }
        Loader {
            id: keyGuide
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: root.helpOpen
            active: root.helpOpen
            source: "../components/KeyGuide.qml"
            onLoaded: {
                item.rows = Qt.binding(() => Keymap.guideRows(root.keyRows))
                item.dismissed.connect(root.toggleHelp)
                item.focusGuide()
            }
        }
        RowLayout {
            id: footerRow
            Layout.fillWidth: true
            Text {
                id: footer
            Layout.fillWidth: true
            text: root.helpOpen ? "C-n/p  ·  C-g" : "C-n/p  ·  C-k  ·  C-h"
            font.family: Theme.fontMono
            font.pixelSize: Theme.fontSizeLabel
            color: Theme.textMuted
            horizontalAlignment: Text.AlignHCenter
            }
            IconButton { icon: "󰌶"; accessibleName: Tr.t("Keyboard help · C-h"); keyboardFocusable: false; active: root.helpOpen; onClicked: root.toggleHelp() }
        }
    }
}
