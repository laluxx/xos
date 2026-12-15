pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import Quickshell
import "../../theme"
import "../../services"
import "../../components"
import "../../components/TerminalKeys.js" as TerminalKeys

FocusScope {
    id: root
    signal closed()
    signal navigationBack()
    signal filesRequested(string directory)
    property bool canGoBack: false
    property bool directoryAvailable: false
    readonly property bool hasSession: IslandTerminalService.selected !== null
    property bool historyOpen: false
    property bool renameOpen: false
    property string renameError: ""
    readonly property IslandReader historyReader: historyLoader.item as IslandReader
    readonly property bool canReadHistory: hasSession && (IslandTerminalService.state === "ready" || IslandTerminalService.state === "closed")
    readonly property bool canBrowse: directoryAvailable && IslandTerminalService.canRequestDirectory && !IslandTerminalService.directoryPending
    function navigationContext(): var { return IslandTerminalService.selected ? {sessionId:IslandTerminalService.selected.number} : {} }
    Shortcut { sequence: "Ctrl+Shift+O"; enabled: root.activeFocus && root.canBrowse; autoRepeat: false; onActivated: IslandTerminalService.requestDirectory() }
    Shortcut { sequence: "Ctrl+Shift+F"; enabled: root.activeFocus && (root.historyOpen || root.canReadHistory); autoRepeat: false; onActivated: root.toggleHistory() }
    Shortcut { sequence: "Ctrl+Shift+R"; enabled: root.activeFocus && root.hasSession; autoRepeat: false; onActivated: root.beginRename() }
    function navigationFocusKey(): string { return "terminal" }
    function restoreNavigationFocus(key: string): void { forceSearchFocus() }
    function forceSearchFocus(): void {
        if (renameOpen) nameField.forceActiveFocus()
        else if (historyOpen) {
            if (historyReader) historyReader.focusDocument()
            else historyPane.forceActiveFocus()
        } else viewport.forceActiveFocus()
    }
    function beginRename(): void {
        if (!hasSession) return
        renameError = ""
        renameOpen = true
        nameField.text = IslandTerminalService.selected.name
        nameField.forceActiveFocus()
        nameField.selectAll()
    }
    function finishRename(): void {
        if (!renameOpen || !hasSession) return
        if (!IslandTerminalService.rename(nameField.text.trim())) {
            renameError = Tr.t("Enter a valid session name")
            nameField.forceActiveFocus()
            return
        }
        dismissRename()
    }
    function dismissRename(): void {
        renameOpen = false; renameError = ""; nameField.text = ""
        forceSearchFocus()
    }
    function closeHistory(): void {
        historyOpen = false
        IslandTerminalService.clearHistoryView()
        forceSearchFocus()
    }
    function toggleHistory(): void {
        if (historyOpen) { closeHistory(); return }
        if (!canReadHistory) return
        if (renameOpen) dismissRename()
        if (!IslandTerminalService.requestHistory()) return
        historyOpen = true
        if (historyReader) historyReader.find()
        else historyPane.forceActiveFocus()
    }
    function changeSession(session: var): void {
        IslandTerminalService.select(session)
        forceSearchFocus()
    }
    Connections {
        target: IslandTerminalService
        function onSelectedChanged(): void {
            const restore = root.activeFocus
            root.renameOpen = false; root.renameError = ""; nameField.text = ""
            if (root.historyOpen) {
                root.historyOpen = false
                IslandTerminalService.clearHistoryView()
            }
            if (restore) root.forceSearchFocus()
        }
        function onDirectoryReady(directory: string): void {
            if (root.visible && root.hasSession && directory !== "") root.filesRequested(directory)
        }
    }
    Component.onCompleted: { geometryChanged(); IslandTerminalService.attach(); forceSearchFocus() }
    Component.onDestruction: { IslandTerminalService.clearHistoryView(); IslandTerminalService.detach() }
    Keys.onEscapePressed: event => {
        if (root.renameOpen) { event.accepted = true; root.dismissRename() }
        else if (root.historyOpen) { event.accepted = true; root.closeHistory() }
        else event.accepted = false
    }
    function geometryChanged(): void {
        if (viewport.width > 0 && viewport.height > 0) resizeDelay.restart()
    }
    Timer {
        id: resizeDelay
        interval: 80
        onTriggered: IslandTerminalService.size(Math.floor(viewport.width / metrics.advanceWidth), Math.floor(viewport.height / lineMetrics.height))
    }
    Connections { target: SettingsService; function onIslandTerminalFontChanged(): void { root.geometryChanged() } }
    FontMetrics { id: lineMetrics; font: metrics.font }
    TextMetrics {
        id: metrics
        text: "M"
        font.family: Theme.fontMono
        font.pixelSize: Math.max(10, Math.min(24, SettingsService.islandTerminalFont))
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        IslandPanelHeader {
            title: Tr.t("Terminal")
            icon: "󰆍"
            subtitle: root.hasSession ? IslandTerminalService.selected.name + " · " + IslandTerminalService.state : IslandTerminalService.state
            closeLabel: Tr.t("Hide")
            canGoBack: root.canGoBack
            onBack: root.navigationBack()
            onClosed: root.closed()
            actions: [
                PillButton { text: Tr.t("New session"); enabled: IslandTerminalService.canStart; onClicked: { IslandTerminalService.start(""); root.forceSearchFocus() } },
                PillButton { text: Tr.t("End"); enabled: IslandTerminalService.selected !== null; onClicked: { IslandTerminalService.stop(); root.forceSearchFocus() } },
                PillButton { icon: "󰉋"; text: root.width < 550 ? "" : IslandTerminalService.directoryPending ? Tr.t("Locating…") : Tr.t("Folder"); accessibleName: Tr.t("Browse current terminal folder"); visible: SettingsService.islandContextActions; enabled: root.canBrowse; onClicked: IslandTerminalService.requestDirectory() }
            ]
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 4
            ListView {
                id: tabs
                Layout.fillWidth: true; Layout.preferredHeight: 32
                visible: !root.renameOpen
                orientation: ListView.Horizontal; spacing: 4; clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: IslandTerminalService.sessions
                currentIndex: IslandTerminalService.sessions.indexOf(IslandTerminalService.selected)
                onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
                Accessible.role: Accessible.Grouping
                Accessible.name: Tr.t("Terminal sessions")
                delegate: ActionSurface {
                    id: sessionTab
                    required property int index
                    required property var modelData
                    readonly property bool selected: IslandTerminalService.selected === modelData
                    readonly property string sessionName: modelData.name || String(modelData.number)
                    width: Math.min(200, Math.max(88, tabName.implicitWidth + 36))
                    height: 28; y: 2; radius: Theme.radiusSmall
                    color: selected ? Theme.accent : hover.containsMouse ? Theme.surfaceHover : Theme.surface
                    border.color: selected ? Theme.accent : Theme.border
                    border.width: 1
                    Behavior on color { MotionColor { motionRole: "feedback" } }
                    Behavior on border.color { MotionColor { motionRole: "feedback" } }
                    accessibleRole: Accessible.PageTab
                    accessibleName: sessionName + " · " + modelData.state
                    Accessible.selectable: true
                    Accessible.selected: selected
                    Rectangle {
                        anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                        width: 7; height: 7; radius: 4
                        color: sessionTab.selected ? Theme.accentText : sessionTab.modelData.state === "ready" ? Theme.indicatorGood : sessionTab.modelData.state === "error" ? Theme.indicatorBad : Theme.textMuted
                        opacity: sessionTab.modelData.state === "closed" ? 0.45 : 1
                    }
                    Text {
                        id: tabName
                        anchors.left: parent.left; anchors.leftMargin: 23
                        anchors.right: parent.right; anchors.rightMargin: 9; anchors.verticalCenter: parent.verticalCenter
                        text: sessionTab.sessionName
                        textFormat: Text.PlainText; elide: Text.ElideRight
                        font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                        font.weight: sessionTab.selected ? Font.DemiBold : Font.Normal
                        color: sessionTab.selected ? Theme.accentText : Theme.text
                    }
                    StateLayer { id: hover; cornerRadius: sessionTab.radius; ink: tabName.color; onClicked: sessionTab.clicked() }
                    onActiveFocusChanged: if (activeFocus) tabs.positionViewAtIndex(index, ListView.Contain)
                    onClicked: root.changeSession(modelData)
                }
            }
            QQC.TextField {
                id: nameField
                visible: root.renameOpen
                Layout.fillWidth: true; Layout.preferredHeight: 32
                maximumLength: 48; selectByMouse: true
                placeholderText: Tr.t("Session name")
                Accessible.name: Tr.t("Rename terminal session")
                color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                background: Rectangle { color: Theme.surface; radius: Theme.radiusSmall; border.color: root.renameError ? Theme.indicatorBad : Theme.accent }
                onTextEdited: root.renameError = ""
                onAccepted: root.finishRename()
                Keys.onEscapePressed: event => { event.accepted = true; root.dismissRename() }
            }
            PillButton { visible: root.renameOpen; text: Tr.t("Save"); onClicked: root.finishRename() }
            PillButton { visible: root.renameOpen; text: "×"; accessibleName: Tr.t("Cancel rename"); onClicked: root.dismissRename() }
            PillButton { visible: !root.renameOpen; enabled: root.hasSession; icon: "󰏫"; accessibleName: Tr.t("Rename session (Ctrl+Shift+R)"); onClicked: root.beginRename() }
            PillButton { visible: !root.renameOpen; enabled: root.historyOpen || root.canReadHistory; icon: "󰍉"; text: root.width >= 550 ? Tr.t("History") : ""; active: root.historyOpen; accessibleName: Tr.t("Search scrollback (Ctrl+Shift+F)"); onClicked: root.toggleHistory() }
            PillButton {
                visible: !root.renameOpen && (IslandTerminalService.offset > 0 || root.historyOpen)
                text: Tr.t("Live") + " ↓"
                onClicked: { if (root.historyOpen) root.closeHistory(); IslandTerminalService.scroll(-5000); root.forceSearchFocus() }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: root.hasSession
            text: root.renameError || IslandTerminalService.directoryError || (IslandTerminalService.directoryPending ? Tr.t("Locating current directory…") : IslandTerminalService.selected?.cwdStatus === "verified" && IslandTerminalService.selected.cwd ? Tr.t("Last verified: %1").arg(IslandTerminalService.selected.cwd) : IslandTerminalService.selected?.cwdStatus === "unavailable" ? Tr.t("Current directory unavailable") : Tr.t("Current directory not yet verified"))
            color: root.renameError || IslandTerminalService.directoryError ? Theme.indicatorBad : Theme.textMuted
            font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeSmall
            textFormat: Text.PlainText; elide: Text.ElideMiddle
        }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            color: Theme.surface; radius: Theme.radiusMedium; clip: true
            border.color: viewport.activeFocus || historyPane.activeFocus ? Theme.accent : Theme.border
            Behavior on border.color { MotionColor { motionRole: "feedback" } }
            Item {
                id: viewport
                anchors.fill: parent; anchors.margins: 10
                visible: !root.historyOpen
                focus: true; activeFocusOnTab: visible; clip: true
                Accessible.role: Accessible.EditableText
                Accessible.name: Tr.t("Island terminal")
                onWidthChanged: root.geometryChanged()
                onHeightChanged: root.geometryChanged()
                Keys.priority: Keys.BeforeItem
                Keys.onPressed: event => {
                    if (root.historyOpen || root.renameOpen) return
                    const ctrl = Boolean(event.modifiers & Qt.ControlModifier)
                    const shift = Boolean(event.modifiers & Qt.ShiftModifier)
                    if (ctrl && shift && event.key === Qt.Key_W) { event.accepted = true; root.closed(); return }
                    if (ctrl && shift && event.key === Qt.Key_V) {
                        event.accepted = true; IslandTerminalService.input(Quickshell.clipboardText); return
                    }
                    if (ctrl && shift && event.key === Qt.Key_T) { event.accepted = true; IslandTerminalService.start(""); return }
                    if (ctrl && shift && event.key === Qt.Key_Left) { event.accepted = true; IslandTerminalService.step(-1); return }
                    if (ctrl && shift && event.key === Qt.Key_Right) { event.accepted = true; IslandTerminalService.step(1); return }
                    if (shift && (event.key === Qt.Key_PageUp || event.key === Qt.Key_PageDown)) {
                        event.accepted = true; IslandTerminalService.scroll((event.key === Qt.Key_PageUp ? 1 : -1) * IslandTerminalService.rows); return
                    }
                    const text = TerminalKeys.input(event, Qt)
                    if (text !== "") { event.accepted = true; IslandTerminalService.input(text) }
                }
                Column {
                    anchors.left: parent.left; anchors.top: parent.top
                    Repeater {
                        model: IslandTerminalService.rows
                        Item {
                            id: terminalRow
                            required property int index
                            readonly property var runs: IslandTerminalService.lines[index] || []
                            height: lineMetrics.height; width: viewport.width
                            Repeater {
                                model: terminalRow.runs
                                Rectangle {
                                    id: run
                                    required property var modelData
                                    readonly property color fg: SettingsService.islandTerminalColors && modelData[3] ? modelData[3] : Theme.text
                                    readonly property color bg: SettingsService.islandTerminalColors && modelData[4] ? modelData[4] : Theme.surface
                                    x: modelData[2] * metrics.advanceWidth
                                    width: modelData[0] * metrics.advanceWidth; height: terminalRow.height
                                    color: modelData[9] ? fg : (SettingsService.islandTerminalColors && modelData[4] ? bg : "transparent")
                                    clip: true
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: run.modelData[1]; textFormat: Text.PlainText
                                        color: run.modelData[9] ? run.bg : run.fg
                                        font.family: metrics.font.family; font.pixelSize: metrics.font.pixelSize
                                        font.bold: run.modelData[5]; font.italic: run.modelData[6]
                                        font.underline: run.modelData[7]; font.strikeout: run.modelData[8]
                                        renderType: Text.NativeRendering
                                    }
                                }
                            }
                        }
                    }
                }
                Rectangle {
                    readonly property string shape: SettingsService.islandTerminalCursor
                    x: IslandTerminalService.cursorX * metrics.advanceWidth
                    y: IslandTerminalService.cursorY * lineMetrics.height + (shape === "underline" ? lineMetrics.height - height : 0)
                    width: shape === "bar" ? 2 : Math.max(1, metrics.advanceWidth)
                    height: shape === "underline" ? 2 : lineMetrics.height
                    color: Theme.accent
                    opacity: shape === "block" ? 0.35 : 1
                    visible: viewport.activeFocus && IslandTerminalService.cursorVisible && IslandTerminalService.state === "ready"
                }
                Text {
                    anchors.centerIn: parent; width: parent.width - 24
                    horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
                    visible: IslandTerminalService.state === "error" || IslandTerminalService.state === "idle" || (IslandTerminalService.state === "closed" && IslandTerminalService.lines.length === 0)
                    text: IslandTerminalService.error || Tr.t("Start a new terminal session")
                    color: Theme.textMuted; font.family: Theme.fontFamily
                }
                WheelHandler {
                    onWheel: event => {
                        if (event.angleDelta.y !== 0) IslandTerminalService.scroll(Math.sign(event.angleDelta.y) * Math.max(1, Math.round(Math.abs(event.angleDelta.y) / 40)))
                        else if (event.pixelDelta.y !== 0) IslandTerminalService.scroll(Math.sign(event.pixelDelta.y))
                        event.accepted = true
                    }
                }
                TapHandler { onTapped: viewport.forceActiveFocus() }
            }
            FocusScope {
                id: historyPane
                anchors.fill: parent
                visible: root.historyOpen
                activeFocusOnTab: visible
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 8; spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: IslandTerminalService.historyPending ? Tr.t("Refreshing scrollback…") : IslandTerminalService.state === "closed" ? Tr.t("Final viewport snapshot") : IslandTerminalService.historyTruncated ? Tr.t("Scrollback snapshot · truncated") : Tr.t("Scrollback snapshot")
                            color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                            elide: Text.ElideRight
                        }
                        PillButton {
                            text: Tr.t("Refresh")
                            enabled: !IslandTerminalService.historyPending && root.canReadHistory
                            onClicked: {
                                if (IslandTerminalService.requestHistory() && !root.historyReader) historyPane.forceActiveFocus()
                            }
                        }
                        PillButton { text: Tr.t("Back to live"); onClicked: root.closeHistory() }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: historyLoader.active && (IslandTerminalService.state === "closed" || IslandTerminalService.historyError !== "")
                        text: IslandTerminalService.historyError || Tr.t("Session ended; only the final viewport is retained")
                        textFormat: Text.PlainText; elide: Text.ElideRight
                        color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall
                    }
                    Loader {
                        id: historyLoader
                        Layout.fillWidth: true; Layout.fillHeight: true
                        active: root.historyOpen && (IslandTerminalService.historyText !== "" || (!IslandTerminalService.historyPending && IslandTerminalService.historyError === ""))
                        visible: active
                        sourceComponent: IslandReader {
                            documentKey: String(IslandTerminalService.selected?.number ?? 0)
                            documentText: IslandTerminalService.historyText
                            fontPixelSize: metrics.font.pixelSize
                        }
                        onLoaded: if (root.historyOpen && !root.renameOpen && root.activeFocus) (item as IslandReader).find()
                    }
                    Text {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        visible: root.historyOpen && !historyLoader.active
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.Wrap; textFormat: Text.PlainText
                        text: IslandTerminalService.historyPending ? Tr.t("Reading terminal scrollback…") : IslandTerminalService.historyError || Tr.t("Scrollback unavailable")
                        color: Theme.textMuted; font.family: Theme.fontFamily
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true; text: root.historyOpen ? Tr.t("Ctrl+Shift+F  Live  ·  Ctrl+F  Find  ·  F3  Next")
                : Tr.t("Ctrl+Shift+T  New  ·  Ctrl+Shift+←/→  Switch  ·  Shift+PgUp/PgDn  Scroll  ·  Ctrl+Shift+F  History  ·  Ctrl+Shift+R  Rename")
            color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall; elide: Text.ElideRight
        }
    }
}
