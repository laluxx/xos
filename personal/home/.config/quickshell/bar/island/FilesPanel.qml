import QtQuick
import QtQuick.Layouts
import Quickshell
import "../../theme"
import "../../services"
import "../../components"
import "../../components/FileWorkspace.js" as Workspace

FocusScope {
    id: root
    signal closed()
    signal terminalRequested(string directory)
    signal navigationBack()
    property bool canGoBack: false
    property bool terminalAvailable: false
    property string lastNavigationFocus: "search"
    function navigationFocusKey(): string { return lastNavigationFocus }
    function navigationContext(): var { return {directory:IslandFilesService.directory, query:IslandFilesService.query} }
    Shortcut { sequence: "Ctrl+Shift+O"; enabled: root.activeFocus && root.terminalAvailable; autoRepeat: false; onActivated: root.terminalRequested(IslandFilesService.directory) }
    function restoreNavigationFocus(key: string): void {
        if (key === "list") list.forceActiveFocus()
        else if (key === "path") path.forceActiveFocus()
        else forceSearchFocus()
    }
    property var selection: []
    property int anchorIndex: -1
    property string promptAction: ""
    property bool revealPending: true
    readonly property bool browsing: !IslandFilesService.picking
    readonly property bool ready: !IslandFilesService.busy && !IslandFilesService.error
    readonly property bool editable: IslandFilesService.writable && !promptAction
    readonly property bool multi: browsing || IslandFilesService.pickerMode === "files"
    function forceSearchFocus(): void { search.forceActiveFocus() }
    function select(index: int, modifiers = 0): void {
        const next = Workspace.select(IslandFilesService.entries, selection, index, anchorIndex,
            multi && !!(modifiers & Qt.ControlModifier), multi && !!(modifiers & Qt.ShiftModifier))
        selection = next.paths; anchorIndex = next.anchor; list.currentIndex = index
    }
    function activate(row: var): void { if (IslandFilesService.activate(row)) root.closed() }
    function openSelection(): void {
        if (!ready) return
        if (!browsing && IslandFilesService.pickerMode === "files" && selection.length) {
            if (IslandFilesService.chooseMany(selection)) { root.closed(); return }
            if (selection.length > 1) return
        }
        if (list.currentItem) activate(list.currentItem.modelData)
    }
    function prompt(action: string): void {
        if (!editable) return
        if (action === "rename" && selection.length !== 1 || action === "trash" && !selection.length) return
        promptAction = action
        nameField.text = action === "rename" ? selection[0].split("/").pop() : ""
        if (action !== "trash") { nameField.forceActiveFocus(); nameField.selectAll() }
    }
    function submit(): void {
        if (!promptAction || !IslandFilesService.operate(promptAction, ["mkdir","touch"].includes(promptAction) ? [] : selection, nameField.text)) return
        promptAction = ""; list.forceActiveFocus()
    }
    function dismissPrompt(): void { promptAction = ""; list.forceActiveFocus() }
    function selectAll(): void {
        if (multi && ready) selection = IslandFilesService.entries.slice(0, Workspace.selectionLimit()).map(e => e.path)
    }
    function stage(action: string): void { if (editable) IslandFilesService.stage(selection, action) }
    function paste(): void { if (editable) IslandFilesService.operate("paste", [], "") }
    function resetSelection(): void { selection = []; anchorIndex = -1; promptAction = ""; list.currentIndex = 0 }
    function fileUrl(path: string): string { return "file://" + path.split("/").map(p => encodeURIComponent(p)).join("/") }
    Component.onCompleted: { IslandFilesService.attach(); forceSearchFocus() }
    Component.onDestruction: IslandFilesService.detach()
    Connections {
        target: IslandFilesService
        function onDirectoryRevisionChanged(): void {
            root.resetSelection(); list.contentY = 0; root.revealPending = true
        }
        function onEntriesChanged(): void {
            root.selection = Workspace.retain(IslandFilesService.entries, root.selection)
            root.anchorIndex = -1
            if (list.count && list.currentIndex < 0) list.currentIndex = 0
            if (root.promptAction) root.dismissPrompt()
            if (root.revealPending && IslandFilesService.entries.length) { root.revealPending = false; root.reveal() }
        }
        function onPickingChanged(): void { root.resetSelection() }
    }
    Connections {
        target: Theme
        function onMotionChanged(): void { if (Theme.motion <= 0) { enter.stop(); list.opacity = 1 } }
    }
    function reveal(): void { enter.stop(); list.opacity = Theme.motion > 0 ? 0 : 1; if (Theme.motion > 0) enter.start() }
    ColumnLayout {
        anchors.fill: parent; spacing: 8
        IslandPanelHeader {
            title: root.browsing ? Tr.t("Files") : Tr.t("Choose a file or folder")
            icon: "󰉋"
            canGoBack: root.canGoBack && root.browsing
            onBack: root.navigationBack()
            onClosed: root.closed()
            actions: [
                PillButton { text: "←"; accessibleName: Tr.t("Back"); enabled: IslandFilesService.canBack && !IslandFilesService.writing; onClicked: IslandFilesService.travel(-1) },
                PillButton { text: "→"; accessibleName: Tr.t("Forward"); enabled: IslandFilesService.canForward && !IslandFilesService.writing; onClicked: IslandFilesService.travel(1) },
                PillButton { icon: "󰋜"; text: root.width < 550 ? "" : Tr.t("Home"); accessibleName: Tr.t("Home"); onClicked: IslandFilesService.navigate(Quickshell.env("HOME")) },
                PillButton { text: root.width < 550 ? "↑" : Tr.t("Up"); accessibleName: Tr.t("Up"); onClicked: IslandFilesService.navigate(IslandFilesService.parentDirectory) },
                PillButton { icon: "󰆍"; text: root.width < 550 ? "" : Tr.t("Terminal"); accessibleName: Tr.t("Terminal"); visible: root.browsing && SettingsService.islandContextActions; enabled: root.terminalAvailable; onClicked: root.terminalRequested(IslandFilesService.directory) }
            ]
        }
        RowLayout {
            Layout.fillWidth: true
            Rectangle {
                Layout.fillWidth: true; Layout.preferredHeight: 36; radius: Theme.radiusSmall; color: Theme.surface; border.color: path.activeFocus ? Theme.accent : Theme.border
                TextInput { id: path; onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "path"; anchors.fill: parent; anchors.margins: 8; text: IslandFilesService.directory; color: Theme.text; font.family: Theme.fontMono; selectByMouse: true; clip: true; onAccepted: { IslandFilesService.navigate(text); search.forceActiveFocus() } }
            }
            PillButton { text: IslandFilesService.bookmarks.includes(IslandFilesService.directory) ? "★" : "☆"; accessibleName: Tr.t("Toggle bookmark"); visible: root.browsing; enabled: root.editable; onClicked: IslandFilesService.toggleBookmark() }
        }
        ListView {
            Layout.fillWidth: true; Layout.preferredHeight: visible ? 32 : 0; visible: count > 0
            orientation: ListView.Horizontal; spacing: 5; clip: true; model: IslandFilesService.bookmarks
            delegate: PillButton {
                required property string modelData
                text: modelData.split("/").pop() || "/"; active: modelData === IslandFilesService.directory
                onClicked: IslandFilesService.navigate(modelData)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Rectangle {
                Layout.fillWidth: true; Layout.preferredHeight: 36; radius: Theme.radiusSmall; color: Theme.surface; border.color: search.activeFocus ? Theme.accent : Theme.border
                Text { anchors.fill: parent; anchors.margins: 8; text: Tr.t("Filter this folder…"); visible: !search.text; color: Theme.textMuted }
                TextInput {
                    id: search; onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "search"; anchors.fill: parent; anchors.margins: 8; text: IslandFilesService.query; color: Theme.text; font.family: Theme.fontFamily; selectByMouse: true; clip: true
                    onTextEdited: { root.resetSelection(); IslandFilesService.query = text; IslandFilesService.refresh() }
                    Keys.onDownPressed: { list.forceActiveFocus(); if (list.count) root.select(Math.max(0,list.currentIndex)) }
                    onAccepted: root.openSelection()
                }
            }
            PillButton { text: Tr.t(SettingsService.islandFilesSort); onClicked: { const sorts = ["name","modified","size"]; SettingsService.set("islandFilesSort", sorts[(sorts.indexOf(SettingsService.islandFilesSort)+1)%sorts.length]) } }
            PillButton { text: Tr.t("Hidden"); active: SettingsService.islandFilesHidden; onClicked: SettingsService.set("islandFilesHidden", !SettingsService.islandFilesHidden) }
            PillButton { text: Tr.t("Refresh"); onClicked: IslandFilesService.refresh() }
        }
        // A horizontal strip remains usable at the minimum panel width.
        Flickable {
            Layout.fillWidth: true; Layout.preferredHeight: visible ? 32 : 0; visible: root.browsing; clip: true
            contentWidth: actions.width; contentHeight: height; boundsBehavior: Flickable.StopAtBounds
            Row {
                id: actions; spacing: 5
                PillButton { text: Tr.t("New folder"); enabled: root.editable; onClicked: root.prompt("mkdir") }
                PillButton { text: Tr.t("New file"); enabled: root.editable; onClicked: root.prompt("touch") }
                PillButton { text: Tr.t("Rename"); enabled: root.editable && root.selection.length === 1; onClicked: root.prompt("rename") }
                PillButton { text: Tr.t("Copy"); enabled: root.editable && root.selection.length > 0; onClicked: root.stage("copy") }
                PillButton { text: Tr.t("Cut"); enabled: root.editable && root.selection.length > 0; onClicked: root.stage("move") }
                PillButton { text: Tr.t("Paste") + (IslandFilesService.clipboard.length ? ` (${IslandFilesService.clipboard.length})` : ""); enabled: root.editable && IslandFilesService.clipboard.length > 0; onClicked: root.paste() }
                PillButton { text: Tr.t("Trash"); enabled: root.editable && root.selection.length > 0; onClicked: root.prompt("trash") }
            }
        }
        RowLayout {
            Layout.fillWidth: true; visible: root.promptAction !== ""
            Text { text: root.promptAction === "trash" ? `${Tr.t("Move to Trash?")} (${root.selection.length})` : Tr.t("Name"); color: Theme.text; Layout.fillWidth: root.promptAction === "trash" }
            Rectangle {
                visible: root.promptAction !== "trash"; Layout.fillWidth: true; Layout.preferredHeight: 32; color: Theme.surface; radius: Theme.radiusSmall; border.color: Theme.accent
                TextInput { id: nameField; anchors.fill: parent; anchors.margins: 6; color: Theme.text; selectByMouse: true; clip: true; onAccepted: root.submit(); Keys.onEscapePressed: root.dismissPrompt() }
            }
            PillButton { text: Tr.t("Cancel"); onClicked: root.dismissPrompt() }
            PillButton { text: Tr.t("Confirm"); enabled: root.ready && (root.promptAction === "trash" || !!nameField.text); onClicked: root.submit() }
        }
        ListView {
            id: list
            onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "list"
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 3
            model: IslandFilesService.entries; currentIndex: 0; reuseItems: true; keyNavigationEnabled: false
            enabled: root.ready && !root.promptAction
            MotionNumber { id: enter; target: list; property: "opacity"; from: 0; to: 1; motionRole: "emphasizedEnter" }
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                    if (count) { const index = Math.max(0, Math.min(count-1, currentIndex+(event.key === Qt.Key_Down ? 1 : -1))); if (event.modifiers & Qt.ControlModifier && !(event.modifiers & Qt.ShiftModifier)) currentIndex = index; else root.select(index, event.modifiers); positionViewAtIndex(index,ListView.Contain) }
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) root.openSelection()
                else if (event.key === Qt.Key_Space) root.select(currentIndex, Qt.ControlModifier)
                else if (event.key === Qt.Key_A && (event.modifiers & Qt.ControlModifier)) root.selectAll()
                else if (event.key === Qt.Key_C && (event.modifiers & Qt.ControlModifier)) root.stage("copy")
                else if (event.key === Qt.Key_X && (event.modifiers & Qt.ControlModifier)) root.stage("move")
                else if (event.key === Qt.Key_V && (event.modifiers & Qt.ControlModifier)) root.paste()
                else if (event.key === Qt.Key_F2) root.prompt("rename")
                else if (event.key === Qt.Key_Delete) root.prompt("trash")
                else if (event.key === Qt.Key_Left && (event.modifiers & Qt.AltModifier)) IslandFilesService.travel(-1)
                else if (event.key === Qt.Key_Right && (event.modifiers & Qt.AltModifier)) IslandFilesService.travel(1)
                else return
                event.accepted = true
            }
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool selected: root.selection.includes(modelData.path)
                width: list.width; height: 38; radius: Theme.radiusSmall
                color: selected || list.currentIndex === index ? Theme.surfaceHover : hover.hovered ? Theme.surface : "transparent"
                border.width: selected ? 1 : 0; border.color: Theme.accent
                Behavior on color { MotionColor { motionRole: "feedback" } }
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                    Item {
                        Layout.preferredWidth: 30; Layout.preferredHeight: 30
                        Text { anchors.centerIn: parent; visible: thumbnail.status !== Image.Ready; text: row.modelData.directory ? "󰉋" : "󰈔"; color: Theme.accent; font.family: Theme.fontMono; font.pixelSize: 19 }
                        Image {
                            id: thumbnail; anchors.fill: parent; asynchronous: true; cache: false; fillMode: Image.PreserveAspectFit; sourceSize.width: 64; sourceSize.height: 64
                            source: SettingsService.islandFilesThumbnails && !row.modelData.directory && !row.modelData.symlink && /\.(png|jpe?g|webp)$/i.test(row.modelData.name) && row.modelData.size <= 16000000 ? root.fileUrl(row.modelData.path) : ""
                        }
                    }
                    Text { Layout.fillWidth: true; text: row.modelData.name; textFormat: Text.PlainText; elide: Text.ElideMiddle; color: Theme.text; font.family: Theme.fontFamily }
                    Text { visible: SettingsService.islandFilesDetails && !row.modelData.directory; text: Workspace.sizeLabel(row.modelData.size); color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall }
                    Text { visible: SettingsService.islandFilesDetails && root.width >= 650; text: Qt.formatDate(new Date(row.modelData.modified * 1000), "yyyy-MM-dd"); color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall }
                    Text { text: row.modelData.symlink ? "↗" : row.modelData.directory ? "›" : ""; color: Theme.textMuted }
                }
                HoverHandler { id: hover }
                MouseArea { anchors.fill: parent; onClicked: mouse => { root.select(row.index, mouse.modifiers); list.forceActiveFocus() }; onDoubleClicked: mouse => root.activate(row.modelData) }
            }
            Text { anchors.centerIn: parent; visible: !list.count; text: IslandFilesService.busy ? Tr.t("Reading folder…") : IslandFilesService.error || Tr.t("No matching files"); color: Theme.textMuted; textFormat: Text.PlainText; width: parent.width; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
        }
        Text { Layout.fillWidth: true; visible: IslandFilesService.writing || !!IslandFilesService.operationMessage; text: IslandFilesService.writing ? Tr.t("File operation in progress…") : IslandFilesService.operationMessage; textFormat: Text.PlainText; color: Theme.textMuted; elide: Text.ElideRight }
        RowLayout {
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: IslandFilesService.busy ? Tr.t("Working…") : IslandFilesService.error || `${root.selection.length} selected · ${list.count} / ${IslandFilesService.count}`; textFormat: Text.PlainText; color: Theme.textMuted; elide: Text.ElideRight }
            PillButton { text: Tr.t("Choose this folder"); visible: !root.browsing && IslandFilesService.pickerMode === "directory"; enabled: root.ready; onClicked: if (IslandFilesService.chooseCurrent()) root.closed() }
            PillButton { text: root.browsing ? Tr.t("Open") : Tr.t("Choose"); enabled: list.currentItem !== null && root.ready && !root.promptAction; onClicked: root.openSelection() }
        }
    }
}
