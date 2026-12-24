import QtQuick
import QtQuick.Layouts
import Quickshell
import "../../theme"
import "../../services"
import "../../components"
import "../../components/FileWorkspace.js" as Workspace
import "../../components/FilePreview.js" as Preview
import "../../components/MenuKeys.js" as MenuKeys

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
    property var selectedOperands: []
    property int anchorIndex: -1
    property string promptAction: ""
    property var promptOperands: []
    property bool revealPending: true
    readonly property bool browsing: !IslandFilesService.picking
    readonly property bool ready: !IslandFilesService.busy && !IslandFilesService.error
    readonly property bool editable: IslandFilesService.writable && !promptAction
    readonly property bool multi: browsing || IslandFilesService.pickerMode === "files"
    property var previewEntry: null
    property var previewRequest: null
    readonly property bool previewOpen: previewRequest !== null
    readonly property var currentRow: IslandFilesService.entries[list.currentIndex] ?? null
    readonly property bool canPreview: ready && !promptAction && !LockService.locked && selection.length <= 1 && (!selection.length || selection[0] === currentRow?.path) && Preview.request(currentRow, IslandFilesService.entries) !== null
    function closePreview(restore = false): void {
        const wasOpen = previewOpen
        previewRequest = null; previewEntry = null
        if (wasOpen && restore) Qt.callLater(() => { if (!root.previewOpen && list.enabled) list.forceActiveFocus() })
    }
    function togglePreview(): void {
        if (previewOpen) { closePreview(true); return }
        if (!canPreview) return
        previewEntry = currentRow
        previewRequest = Preview.request(currentRow, IslandFilesService.entries)
    }
    function moveFile(delta: int, fromSearch: bool): void {
        if (!list.enabled || !list.count) return
        const index = Math.max(0, Math.min(list.count - 1, fromSearch ? (delta > 0 ? 0 : list.count - 1) : list.currentIndex + delta))
        root.select(index)
        list.forceActiveFocus()
        list.positionViewAtIndex(index, ListView.Contain)
    }
    function focusEntry(): void { forceSearchFocus() }
    function forceSearchFocus(): void { search.forceActiveFocus() }
    onReadyChanged: if (!ready && previewOpen) { closePreview(); forceSearchFocus() }
    onBrowsingChanged: closePreview()
    onCurrentRowChanged: if (previewOpen && !Preview.current(currentRow, IslandFilesService.entries, previewRequest)) closePreview()
    Connections { target: LockService; function onLockedChanged(): void { if (LockService.locked) root.closePreview() } }
    Shortcut { sequence: "Ctrl+L"; enabled: root.activeFocus && !root.promptAction; autoRepeat: false; onActivated: { root.closePreview(); path.forceActiveFocus(); path.selectAll() } }
    Shortcut { sequence: "Ctrl+Shift+F"; enabled: root.activeFocus && !root.promptAction; autoRepeat: false; onActivated: { root.closePreview(); root.forceSearchFocus() } }
    Shortcut { sequence: "F5"; enabled: root.activeFocus && !root.promptAction; autoRepeat: false; onActivated: IslandFilesService.refresh() }
    Shortcut { sequence: "Alt+Up"; enabled: root.activeFocus && !root.promptAction; autoRepeat: false; onActivated: IslandFilesService.navigate(IslandFilesService.parentDirectory) }
    Shortcut { sequence: "Ctrl+Shift+P"; enabled: root.activeFocus && (root.previewOpen || root.canPreview); autoRepeat: false; onActivated: root.togglePreview() }
    Shortcut { sequence: "Ctrl+Return"; enabled: root.activeFocus && !root.browsing && root.ready; autoRepeat: false; onActivated: { if (IslandFilesService.pickerMode === "directory") { if (IslandFilesService.chooseCurrent()) root.closed() } else root.openSelection() } }
    Shortcut { sequence: "Alt+Left"; enabled: root.activeFocus && !root.promptAction && !list.activeFocus; autoRepeat: false; onActivated: IslandFilesService.travel(-1) }
    Shortcut { sequence: "Alt+Right"; enabled: root.activeFocus && !root.promptAction && !list.activeFocus; autoRepeat: false; onActivated: IslandFilesService.travel(1) }
    Keys.priority: Keys.AfterItem
    Keys.onEscapePressed: event => { if (root.promptAction) { root.dismissPrompt(); event.accepted = true } else if (root.previewOpen) { root.closePreview(true); event.accepted = true } else event.accepted = false }
    Keys.onPressed: event => {
        if (!MenuKeys.dismiss(event, Qt)) return
        if (root.promptAction) { root.dismissPrompt(); event.accepted = true }
        else if (root.previewOpen) { root.closePreview(true); event.accepted = true }
    }

    Shortcut { sequence: "Ctrl+Shift+N"; enabled: root.activeFocus && root.editable; autoRepeat: false; onActivated: root.prompt("mkdir") }
    Shortcut { sequence: "Ctrl+Alt+N"; enabled: root.activeFocus && root.editable; autoRepeat: false; onActivated: root.prompt("touch") }
    Shortcut { sequence: "Ctrl+D"; enabled: root.activeFocus && root.editable && list.activeFocus; autoRepeat: false; onActivated: IslandFilesService.toggleBookmark() }
    Shortcut { sequence: "Ctrl+Shift+X"; enabled: root.editable && list.activeFocus && IslandFilesService.clipboard.length > 0; autoRepeat: false; onActivated: IslandFilesService.clearClipboard() }
    Shortcut { sequence: "Alt+Home"; enabled: root.activeFocus && !root.promptAction; autoRepeat: false; onActivated: IslandFilesService.navigate(Quickshell.env("HOME")) }
    function select(index: int, modifiers = 0): void {
        closePreview()
        const next = Workspace.select(IslandFilesService.entries, selection, index, anchorIndex,
            multi && !!(modifiers & Qt.ControlModifier), multi && !!(modifiers & Qt.ShiftModifier))
        const paths = browsing ? next.paths : Workspace.pickerPaths(IslandFilesService.entries, next.paths, IslandFilesService.pickerMode)
        const captured = Workspace.operands(IslandFilesService.entries, paths)
        selection = captured ? paths : []; selectedOperands = captured ?? []; anchorIndex = next.anchor; list.currentIndex = index
    }
    function activate(row: var): void { if (IslandFilesService.activate(row)) root.closed() }
    function openSelection(): void {
        if (!ready) return
        if (!browsing && IslandFilesService.pickerMode === "files" && selection.length) {
            if (IslandFilesService.chooseMany(selection)) { root.closed(); return }
            if (selection.length > 1) return
        }
        if (currentRow) activate(currentRow)
    }
    function prompt(action: string): void {
        if (!editable) return
        if (action === "rename" && selection.length !== 1 || action === "trash" && !selection.length) return
        closePreview()
        const captured = Workspace.operands(IslandFilesService.entries, ["mkdir","touch"].includes(action) ? [] : selection)
        if (!captured) return
        promptOperands = captured
        promptAction = action
        nameField.text = action === "rename" ? selection[0].split("/").pop() : ""
        if (action !== "trash") { nameField.forceActiveFocus(); nameField.selectAll() }
        else cancelOperation.forceActiveFocus()
    }
    function submit(): void {
        if (!promptAction || !IslandFilesService.operate(promptAction, promptOperands.map(row => row.path), nameField.text, promptOperands)) return
        promptAction = ""; promptOperands = []; list.forceActiveFocus()
    }
    function dismissPrompt(): void { promptAction = ""; promptOperands = []; list.forceActiveFocus() }
    function selectAll(): void {
        closePreview()
        if (multi && ready) {
            const rows = browsing ? IslandFilesService.entries : IslandFilesService.entries.filter(e => !e.directory)
            const paths = rows.slice(0, Workspace.selectionLimit()).map(e => e.path)
            selectedOperands = Workspace.operands(IslandFilesService.entries, paths) ?? []
            selection = selectedOperands.map(row => row.path)
        }
    }
    function stage(action: string): void { if (editable) IslandFilesService.stage(selection, action) }
    function paste(): void { if (editable) IslandFilesService.operate("paste", [], "") }
    function resetSelection(): void { closePreview(); selection = []; selectedOperands = []; anchorIndex = -1; promptAction = ""; promptOperands = []; list.currentIndex = 0 }
    function fileUrl(path: string): string { return "file://" + path.split("/").map(p => encodeURIComponent(p)).join("/") }
    Component.onCompleted: { IslandFilesService.attach(); forceSearchFocus() }
    Component.onDestruction: IslandFilesService.detach()
    Connections {
        target: IslandFilesService
        function onDirectoryRevisionChanged(): void {
            root.resetSelection(); list.contentY = 0; root.revealPending = true
        }
        function onEntriesChanged(): void {
            root.selectedOperands = Workspace.retainOperands(IslandFilesService.entries, root.selectedOperands)
            root.selection = root.selectedOperands.map(row => row.path)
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
            title: root.browsing ? Tr.t("Files") : IslandFilesService.pickerMode === "directory" ? Tr.t("Choose a folder") : IslandFilesService.pickerMode === "files" ? Tr.t("Choose files") : Tr.t("Choose a file")
            icon: "󰉋"
            subtitle: IslandFilesService.writing ? Tr.t("Applying file operation…") : IslandFilesService.busy ? Tr.t("Reading folder…") : `${IslandFilesService.count} ${Tr.t("items")}`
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
                    Keys.priority: Keys.BeforeItem
                    Keys.onPressed: event => {
                        if (search.inputMethodComposing) return
                        MenuKeys.handle(event, Qt, {down: () => root.moveFile(1, true), up: () => root.moveFile(-1, true)})
                    }
                    Keys.onDownPressed: { root.closePreview(); list.forceActiveFocus(); if (list.count) root.select(Math.max(0,list.currentIndex)) }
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
                PillButton { text: Tr.t("Clear staged"); visible: IslandFilesService.clipboard.length > 0; enabled: root.editable; onClicked: IslandFilesService.clearClipboard() }
                PillButton { text: Tr.t("Trash"); enabled: root.editable && root.selection.length > 0; onClicked: root.prompt("trash") }
            }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: visible ? 28 : 0; visible: root.promptAction === "trash"
            radius: Theme.radiusSmall; color: Qt.alpha(Theme.red, .10); border.color: Qt.alpha(Theme.red, .35)
            Text {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; verticalAlignment: Text.AlignVCenter
                text: root.promptOperands.slice(0, 3).map(row => row.path.split("/").pop()).join(" · ") + (root.promptOperands.length > 3 ? ` +${root.promptOperands.length - 3}` : "")
                textFormat: Text.PlainText; elide: Text.ElideRight; color: Theme.text; font.pixelSize: Theme.fontSizeSmall
            }
        }
        RowLayout {
            Layout.fillWidth: true; visible: root.promptAction !== ""
            Text { text: root.promptAction === "trash" ? `${Tr.t("Move to Trash?")} (${root.promptOperands.length})` : Tr.t("Name"); color: Theme.text; Layout.fillWidth: root.promptAction === "trash" }
            Rectangle {
                visible: root.promptAction !== "trash"; Layout.fillWidth: true; Layout.preferredHeight: 32; color: Theme.surface; radius: Theme.radiusSmall; border.color: Theme.accent
                TextInput { id: nameField; anchors.fill: parent; anchors.margins: 6; color: Theme.text; selectByMouse: true; clip: true; onAccepted: root.submit(); Keys.onEscapePressed: root.dismissPrompt() }
            }
            PillButton { id: cancelOperation; text: Tr.t("Cancel"); onClicked: root.dismissPrompt() }
            PillButton { text: root.promptAction === "trash" ? Tr.t("Move to Trash") : Tr.t("Confirm"); enabled: root.ready && (root.promptAction === "trash" || !!nameField.text); onClicked: root.submit() }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10
            ListView {
                id: list
                onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "list"
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 0; Layout.preferredWidth: root.previewOpen ? root.width * 0.52 : root.width; clip: true; spacing: 3
                visible: !root.previewOpen || root.width >= 650
                model: IslandFilesService.entries; currentIndex: 0; reuseItems: true; keyNavigationEnabled: false
                enabled: visible && root.ready && !root.promptAction
                MotionNumber { id: enter; target: list; property: "opacity"; from: 0; to: 1; motionRole: "emphasizedEnter" }
                Keys.priority: Keys.BeforeItem
                Keys.onPressed: event => {
                    if (MenuKeys.handle(event, Qt, {down: () => root.moveFile(1, false), up: () => root.moveFile(-1, false),
                            right: () => { if (!event.isAutoRepeat && root.currentRow?.directory) IslandFilesService.navigate(root.currentRow.path) },
                            left: () => { if (!event.isAutoRepeat && IslandFilesService.parentDirectory !== IslandFilesService.directory) IslandFilesService.navigate(IslandFilesService.parentDirectory) }})) return
                    if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                        if (count) { const index = Math.max(0, Math.min(count-1, currentIndex+(event.key === Qt.Key_Down ? 1 : -1))); if (event.modifiers & Qt.ControlModifier && !(event.modifiers & Qt.ShiftModifier)) currentIndex = index; else root.select(index, event.modifiers); positionViewAtIndex(index,ListView.Contain) }
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) root.openSelection()
                    else if (event.key === Qt.Key_Space && event.modifiers === Qt.NoModifier && root.canPreview) { if (!event.isAutoRepeat) root.togglePreview() }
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
                    readonly property bool cut: IslandFilesService.clipboardAction === "move" && IslandFilesService.clipboard.some(item => item.path === modelData.path)
                    readonly property color ink: Theme.launcherInk(Preview.role(modelData), "", Preview.role(modelData) === "media" ? "media" : "")
                    width: list.width; height: 38; radius: Theme.radiusSmall
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.modelData.name
                    Accessible.selected: selected
                    color: selected ? Qt.alpha(row.ink, .14) : list.currentIndex === index ? Theme.surfaceHover : hover.hovered ? Theme.surface : "transparent"
                    border.width: selected || (list.activeFocus && list.currentIndex === index) ? 1 : 0; border.color: Qt.alpha(row.ink, .65)
                    Behavior on color { MotionColor { motionRole: "feedback" } }
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                        Rectangle {
                            Layout.preferredWidth: 30; Layout.preferredHeight: 30
                            radius: Theme.radiusSmall; color: Qt.alpha(row.ink, .12); opacity: row.cut ? .5 : 1
                            Text { anchors.centerIn: parent; visible: thumbnail.status !== Image.Ready; text: Preview.icon(row.modelData); color: row.ink; font.family: Theme.fontMono; font.pixelSize: 18 }
                            Image {
                                id: thumbnail; anchors.fill: parent; asynchronous: true; cache: false; fillMode: Image.PreserveAspectFit; sourceSize.width: 64; sourceSize.height: 64
                                source: SettingsService.islandFilesThumbnails && !row.modelData.directory && !row.modelData.symlink && /\.(png|jpe?g|webp)$/i.test(row.modelData.name) && row.modelData.size <= 16000000 ? root.fileUrl(row.modelData.path) : ""
                            }
                        }
                        Text { Layout.fillWidth: true; text: row.modelData.name; textFormat: Text.PlainText; elide: Text.ElideMiddle; color: row.cut ? Theme.textMuted : Theme.text; font.family: Theme.fontFamily; font.weight: row.selected ? Font.DemiBold : Font.Normal }
                        Text { visible: SettingsService.islandFilesDetails && !row.modelData.directory; text: Workspace.sizeLabel(row.modelData.size); color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall }
                        Text { visible: SettingsService.islandFilesDetails && list.width >= 600; text: Qt.formatDate(new Date(row.modelData.modified * 1000), "yyyy-MM-dd"); color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall }
                        Text { text: row.modelData.symlink ? "↗" : row.modelData.directory ? "›" : ""; color: Theme.textMuted }
                    }
                    HoverHandler { id: hover }
                    MouseArea { anchors.fill: parent; onClicked: mouse => { root.select(row.index, mouse.modifiers); list.forceActiveFocus() }; onDoubleClicked: mouse => root.activate(row.modelData) }
                }
                Text { anchors.centerIn: parent; visible: !list.count; text: IslandFilesService.busy ? Tr.t("Reading folder…") : IslandFilesService.error || Tr.t("No matching files"); color: Theme.textMuted; textFormat: Text.PlainText; width: parent.width; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
            }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 0
                Layout.preferredWidth: root.width >= 650 ? root.width * 0.48 : root.width
                visible: root.previewOpen; color: Theme.surface; radius: Theme.radiusSmall; border.color: Theme.border; clip: true
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: Tr.t("QUICK LOOK"); color: Theme.accent; font.pixelSize: Theme.fontSizeSmall; font.weight: Font.DemiBold }
                        PillButton { text: Tr.t("Close"); accessibleName: Tr.t("Close preview"); onClicked: root.closePreview(true) }
                    }
                    Loader {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        active: root.previewOpen
                        sourceComponent: IslandFilePreview { entry: root.previewEntry; request: root.previewRequest }
                        onLoaded: item.focusDocument()
                    }
                }
            }
        }
        Text { Layout.fillWidth: true; visible: IslandFilesService.writing || !!IslandFilesService.operationMessage; text: IslandFilesService.writing ? Tr.t("File operation in progress…") : IslandFilesService.operationMessage; textFormat: Text.PlainText; color: Theme.textMuted; elide: Text.ElideRight }
        RowLayout {
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: IslandFilesService.busy ? Tr.t("Working…") : IslandFilesService.error || `${root.selection.length} selected · ${list.count} / ${IslandFilesService.count}`; textFormat: Text.PlainText; color: Theme.textMuted; elide: Text.ElideRight }
            PillButton { text: Tr.t("Choose this folder"); visible: !root.browsing && IslandFilesService.pickerMode === "directory"; enabled: root.ready; onClicked: if (IslandFilesService.chooseCurrent()) root.closed() }
            PillButton { icon: "󰈈"; text: Tr.t("Preview"); accessibleName: Tr.t("Preview · Space"); visible: true; enabled: root.previewOpen || root.canPreview; active: root.previewOpen; onClicked: root.togglePreview() }
            PillButton { text: root.browsing || root.currentRow?.directory && (IslandFilesService.pickerMode === "directory" || !root.selection.length) ? Tr.t("Open") : IslandFilesService.pickerMode === "files" ? `${Tr.t("Choose")} (${root.selection.length || 1})` : Tr.t("Choose"); enabled: root.currentRow !== null && root.ready && !root.promptAction && (root.browsing || IslandFilesService.pickerMode !== "directory" || root.currentRow.directory); onClicked: root.openSelection() }
        }
    }
}
