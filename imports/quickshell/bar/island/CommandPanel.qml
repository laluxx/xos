import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import "../../theme"
import "../../services"
import "../../components"
import "../../components/CommandCompletion.js" as Completion

// Noninteractive shell command minibuffer. Its job is owned by CommandService.
FocusScope {
    id: root
    signal closed()
    signal navigationBack()
    property bool canGoBack: false
    readonly property color ink: CommandService.state === "success" ? Theme.indicatorGood
        : CommandService.state === "failed" ? Theme.indicatorBad
        : CommandService.state === "stopping" || CommandService.state === "cancelled" ? Theme.indicatorWarn
        : Theme.accent
    property color animatedInk: ink
    Behavior on animatedInk { MotionColor { motionRole: "feedback" } }
    function forceSearchFocus(): void { field.forceActiveFocus() }
    readonly property var suggestions: CommandService.busy ? [] : Completion.matches(field.text, CommandService.executables, 5)
    property int completionIndex: 0
    onSuggestionsChanged: completionIndex = 0
    Component.onCompleted: { CommandService.panelVisible = true; CommandService.loadIndex(); forceSearchFocus() }
    Component.onDestruction: { CommandService.panelVisible = false; if (CommandService.busy) CommandService.background = true }
    function complete(): void {
        if (suggestions.length === 0) return
        CommandService.draft = suggestions[completionIndex] + " "
        field.cursorPosition = field.length
        field.forceActiveFocus()
    }
    function launch(background: bool): void {
        if (CommandService.start(field.text, background) && background) root.closed()
        else field.forceActiveFocus()
    }
    Keys.priority: Keys.BeforeItem
    Keys.onPressed: event => root.handleKey(event)
    function handleKey(event: var): void {
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0
        if (!field.activeFocus || field.inputMethodComposing) return
        if (event.key === Qt.Key_Escape || (ctrl && event.key === Qt.Key_G)) {
            event.accepted = true; root.closed(); return
        }
        if (ctrl && event.key === Qt.Key_C && CommandService.busy && field.selectedText === "") {
            event.accepted = true; if (!event.isAutoRepeat) CommandService.cancel(); return
        }
        if (event.key === Qt.Key_Tab && suggestions.length > 0) {
            event.accepted = true; root.complete(); return
        }
        if ((event.key === Qt.Key_Up || event.key === Qt.Key_Down) && suggestions.length > 0) {
            event.accepted = true
            completionIndex = (completionIndex + (event.key === Qt.Key_Up ? -1 : 1) + suggestions.length) % suggestions.length
            return
        }
        if ((ctrl && (event.key === Qt.Key_P || event.key === Qt.Key_N)) || event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
            event.accepted = true
            CommandService.recall(event.key === Qt.Key_P || event.key === Qt.Key_Up ? 1 : -1)
            return
        }
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || (ctrl && event.key === Qt.Key_K)) {
            event.accepted = true
            if (!event.isAutoRepeat) root.launch(shift || (ctrl && event.key !== Qt.Key_K))
        }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 9
        IslandPanelHeader {
            title: Tr.t("Shell command")
            icon: "󰆍"
            closeLabel: Tr.t("Hide")
            canGoBack: root.canGoBack
            onBack: root.navigationBack()
            onClosed: root.closed()
            actions: [Text {
                text: CommandService.state === "success" ? "Success · exit 0" : CommandService.state === "failed" ? "Failed · " + CommandService.exitCode : CommandService.state
                color: root.animatedInk; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
            }]
        }
        QQC.TextField {
            id: field
            Keys.priority: Keys.BeforeItem
            Keys.onPressed: event => root.handleKey(event)
            Layout.fillWidth: true
            placeholderText: "Shell command…"
            text: CommandService.draft
            onTextEdited: CommandService.draft = text
            Connections { target: CommandService; function onDraftChanged() { if (field.text !== CommandService.draft) field.text = CommandService.draft } }
            readOnly: CommandService.busy
            maximumLength: 8192
            selectByMouse: true
            color: Theme.text
            font.family: Theme.fontMono
            background: Rectangle { radius: 12; color: Theme.surface; border.color: root.animatedInk; border.width: 1 }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: root.suggestions.length > 0
            Repeater {
                model: root.suggestions
                delegate: PillButton {
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData.length > 16 ? modelData.slice(0, 14) + "…" : modelData
                    active: index === root.completionIndex
                    onClicked: { root.completionIndex = index; root.complete() }
                }
            }
        }
        IslandReader {
            Layout.fillWidth: true; Layout.fillHeight: true
            documentText: CommandService.output || (CommandService.busy ? "Waiting for output…" : "Command output appears here.")
            fontPixelSize: SettingsService.islandReaderLogSize
            streaming: true
            followTail: SettingsService.islandReaderFollowTail
        }
        RowLayout {
            Layout.fillWidth: true
            PillButton { text: "Run"; active: enabled; enabled: !CommandService.busy && field.text.trim() !== ""; onClicked: root.launch(false) }
            PillButton { text: "Background"; enabled: !CommandService.busy && field.text.trim() !== ""; onClicked: root.launch(true) }
            PillButton { text: "Stop"; enabled: CommandService.busy && !CommandService.stopRequested; onClicked: { CommandService.cancel(); field.forceActiveFocus() } }
            PillButton { text: "Clear"; enabled: !CommandService.busy; onClicked: { CommandService.clear(); field.forceActiveFocus() } }
            Item { Layout.fillWidth: true }
            Text { visible: CommandService.discarded > 0; text: "Output truncated"; color: Theme.textMuted; font.pixelSize: 11 }
        }
        Text { Layout.fillWidth: true; color: Theme.textMuted; font.pixelSize: 11; wrapMode: Text.WordWrap; text: "Enter / C-k Run · C-Enter Background · C-c Stop · C-p/n History · Tab Complete · C-g Hide" }
    }
}
