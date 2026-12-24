pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import "../../theme"
import "../../services"
import "../../components"
import "../../components/AssistantPolicy.js" as Policy

FocusScope {
    id: root
    signal closed()
    signal navigationBack()
    property bool canGoBack: false
    readonly property var turn: AssistantService.current
    readonly property bool empty: !turn
    readonly property color ink: AssistantService.state === "error" ? Theme.indicatorBad : Theme.accent
    function forceSearchFocus(): void { composer.forceActiveFocus() }
    function submit(): void {
        if (AssistantService.ask(composer.text)) forceSearchFocus()
    }
    Component.onCompleted: { AssistantService.connect(); forceSearchFocus(); AgendaService.subscribe() }
    Component.onDestruction: AgendaService.release()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape || ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_G)) {
            event.accepted = true; root.closed()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        IslandPanelHeader {
            title: "Leonart"
            subtitle: "GPT 6.1 Sol"
            closeLabel: "Hide"
            canGoBack: root.canGoBack
            onBack: root.navigationBack()
            onClosed: root.closed()
            actions: [
                Rectangle { width: 5; height: 5; radius: 3; color: root.ink; opacity: AssistantService.ready ? 1 : .4 },
                Text {
                    text: AssistantService.busy ? (AssistantService.cancelling ? "Stopping…" : "Thinking…")
                        : AssistantService.ready ? "Ready" : AssistantService.state === "connecting" ? "Connecting…" : "Offline"
                    color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 11
                },
                Text {
                    text: AssistantService.gmailAvailable ? "Gmail connected" : "GPT only"
                    color: AssistantService.gmailAvailable ? Theme.accent : Theme.textMuted
                    font.family: Theme.fontFamily; font.pixelSize: 10
                },
                IconButton {
                    icon: AssistantVoiceService.speaking ? "󰓃" : "󰖁"
                    iconColor: AssistantVoiceService.speaking ? Theme.accent : Theme.textMuted
                    accessibleName: AssistantVoiceService.speaking ? "Stop Leonart speaking" : "Speak this answer"
                    enabled: !!(root.turn?.body)
                    onClicked: AssistantVoiceService.speaking
                        ? AssistantVoiceService.stopSpeaking() : AssistantVoiceService.speak(root.turn?.body ?? "")
                },
                IconButton {
                    icon: "＋"; iconSize: 19; accessibleName: "New conversation"
                    enabled: !AssistantService.busy
                    onClicked: { AssistantService.newChat(); root.forceSearchFocus() }
                }
            ]
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.islandBorder }

        // The first view has breathing room; the conversation takes it over.
        Item {
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: root.empty
            Column {
                anchors.centerIn: parent
                width: Math.min(420,parent.width)
                spacing: 12
                CodexMark { width: 34; height: 34; color: Theme.accent }
                Text {
                    text: "What do you need?"
                    color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: 32
                    font.weight: Font.DemiBold; lineHeight: 1.08
                }
                Text {
                    width: parent.width
                    text: "Search mail, plan your day, or get to the next step."
                    color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 13
                    lineHeight: 1.35; wrapMode: Text.WordWrap
                }
                Item { width: 1; height: 8 }
                Repeater {
                    model: [
                        {title:"Find failed CI emails", detail:"Search Gmail · open a message in one click", prompt:"Show me the last 10 failed CI emails, newest first. Include each subject, sender, and date, and add an open-email button for every result.", day:false},
                        {title:"Plan my day", detail:"Bring in tasks and today's calendar", prompt:"Help me decide what to do next today. Suggest a short practical plan using my tasks and calendar, and give me useful next-step buttons.", day:true},
                        {title:"Make a task from an idea", detail:"Talk it through, then add one clear next step", prompt:"Help me turn something I need to do into one clear next-step task. Ask me one question at a time, then give me an add-to-task button.", day:false}
                    ]
                    delegate: ActionSurface {
                        id: starter
                        required property var modelData
                        width: parent.width; height: 58
                        radius: Theme.radiusMedium
                        color: starterHover.hovered ? Theme.islandSurfaceHover : Theme.islandSurface
                        accessibleName: modelData.title + ". " + modelData.detail
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 12
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 4
                                Text { text: starter.modelData.title; color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Medium }
                                Text { text: starter.modelData.detail; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 11 }
                            }
                            Text { text: "↗"; color: starterHover.hovered ? Theme.accent : Theme.textMuted; font.pixelSize: 18 }
                        }
                        HoverHandler { id: starterHover }
                        TapHandler { onTapped: parent.clicked() }
                        onClicked: {
                            if (modelData.day) AssistantService.useDay = true
                            AssistantService.draft = modelData.prompt
                            root.forceSearchFocus()
                        }
                    }
                }
            }
        }

        RowLayout {
            visible: !root.empty
            Layout.fillWidth: true; spacing: 8
            Text { text: "YOU"; font.family: Theme.fontFamily; font.pixelSize: 9; font.letterSpacing: 1.3; color: Theme.textMuted }
            Text {
                Layout.fillWidth: true
                text: root.turn?.prompt ?? ""; textFormat: Text.PlainText
                color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: 12
                maximumLineCount: 2; wrapMode: Text.WordWrap; elide: Text.ElideRight
            }
            IconButton { icon:"‹"; accessibleName:"Previous request"; enabled:AssistantService.selected > 0; onClicked:AssistantService.selected-- }
            Text { text: (AssistantService.selected + 1) + "/" + AssistantService.turns.length; color:Theme.textMuted; font.family:Theme.fontMono; font.pixelSize:10 }
            IconButton { icon:"›"; accessibleName:"Next request"; enabled:AssistantService.selected < AssistantService.turns.length - 1; onClicked:AssistantService.selected++ }
        }
        Text {
            visible: !root.empty
            Layout.fillWidth: true
            text: root.turn?.title || (root.turn?.status === "cancelled" ? "Stopped" : root.turn?.status === "error" ? "Let’s try that again" : "Working on it…")
            color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: 20; font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        IslandReader {
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: !root.empty
            documentKey: "assistant-" + (root.turn?.id ?? 0)
            documentText: root.turn?.body || (root.turn?.status === "working" ? "Putting a useful answer together…" : "")
            markdown: true; streaming: root.turn?.status === "working"; followTail: true
            fontPixelSize: 14
        }

        QQC.ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(actionGrid.implicitHeight,
                (root.turn?.actions ?? []).some(action => action.kind === "email") ? 210 : 142)
            visible: (root.turn?.actions?.length ?? 0) > 0
            clip: true
            contentWidth: availableWidth
            QQC.ScrollBar.horizontal.policy: QQC.ScrollBar.AlwaysOff
            GridLayout {
                id: actionGrid
                width: parent.width
                columns: root.width < 460 || (root.turn?.actions ?? []).every(action => action.kind === "email") ? 1 : 2
                columnSpacing: 7; rowSpacing: 7
                Repeater {
                    model: root.turn?.actions ?? []
                    delegate: ActionSurface {
                        id: actionCard
                        required property var modelData
                        property bool used: false
                        Layout.fillWidth: true; Layout.preferredHeight: 64
                        radius: Theme.radiusMedium
                        color: actionHover.hovered ? Theme.islandSurfaceHover : Theme.islandSurface
                        border.width: 1
                        border.color: actionHover.hovered ? Qt.alpha(Theme.accent,.5) : Theme.islandBorder
                        enabled: !AssistantService.busy && !(used && modelData.kind === "task")
                        opacity: enabled ? 1 : .55
                        accessibleName: modelData.label + ". " + Policy.caption(modelData)
                        Behavior on color { MotionColor { motionRole:"feedback" } }
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 10; spacing: 10
                            Text { text: actionCard.used ? "✓" : Policy.icon(actionCard.modelData.kind); color: Theme.accent; font.pixelSize: 21 }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 4
                                Text {
                                    Layout.fillWidth: true
                                    text: actionCard.modelData.label; textFormat: Text.PlainText
                                    elide: Text.ElideRight; color: Theme.text; font.family: Theme.fontFamily
                                    font.pixelSize: 12; font.weight: Font.Medium
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: actionCard.used ? "Added" : actionCard.modelData.detail || Policy.caption(actionCard.modelData)
                                    textFormat: Text.PlainText; elide: Text.ElideRight
                                    color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 10
                                }
                            }
                        }
                        HoverHandler { id: actionHover }
                        TapHandler { onTapped: actionCard.clicked() }
                        onClicked: {
                            AssistantService.act(modelData)
                            if (modelData.kind === "task") used = true
                            if (modelData.kind === "email" || modelData.kind === "link") root.closed()
                        }
                    }
                }
            }
        }

        Rectangle {
            visible: AssistantService.error !== ""
            Layout.fillWidth: true; implicitHeight: errorLayout.implicitHeight + 20
            radius: Theme.radiusMedium; color: Qt.alpha(Theme.indicatorBad,.08)
            RowLayout {
                id: errorLayout
                anchors.fill: parent; anchors.margins: 10
                Text {
                    Layout.fillWidth: true; text: AssistantService.error; textFormat: Text.PlainText
                    wrapMode: Text.WordWrap; color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: 11
                }
                PillButton { text: "Reconnect"; enabled: !AssistantService.busy; onClicked: AssistantService.reconnect() }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 92
            radius: 19; color: Theme.islandSurface
            border.width: 1
            border.color: composer.activeFocus ? Qt.alpha(Theme.accent,.65) : Theme.islandBorder
            Behavior on border.color { MotionColor { motionRole:"feedback" } }
            QQC.ScrollView {
                anchors { left:parent.left; right:sendButton.left; top:parent.top; bottom:contextRow.top; margins:12; rightMargin:6; bottomMargin:4 }
                clip: true
                QQC.TextArea {
                    id: composer
                    placeholderText: AssistantService.busy ? "Your next thought…" : "Ask anything…"
                    text: AssistantService.draft
                    onTextChanged: if (AssistantService.draft !== text) AssistantService.draft = text
                    Connections { target:AssistantService; function onDraftChanged() { if (composer.text !== AssistantService.draft) composer.text = AssistantService.draft } }
                    color: Theme.text; placeholderTextColor: Theme.textMuted
                    selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                    font.family: Theme.fontFamily; font.pixelSize: 14
                    wrapMode: TextEdit.Wrap; selectByMouse: true
                    padding: 0
                    background: null
                    Accessible.name: "Message GPT 6.1 Sol"
                    Keys.onPressed: event => {
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & Qt.ShiftModifier) && !inputMethodComposing) {
                            event.accepted = true; if (!event.isAutoRepeat) root.submit()
                        }
                    }
                }
            }
            RowLayout {
                id: contextRow
                anchors { left:parent.left; bottom:parent.bottom; leftMargin:12; bottomMargin:9 }
                spacing: 6
                PillButton {
                    text: "My day"; icon:"󰃭"; active: AssistantService.useDay
                    accessibleName: "Include unfinished tasks and today's cached calendar events"
                    onClicked: AssistantService.useDay = !AssistantService.useDay
                }
                PillButton {
                    text: SettingsService.assistantVoiceEnabled ? "Voice on" : "Voice off"
                    active: SettingsService.assistantVoiceEnabled
                    accessibleName: SettingsService.assistantVoiceEnabled ? "Turn Leonart's spoken replies off" : "Turn Leonart's spoken replies on"
                    onClicked: SettingsService.set("assistantVoiceEnabled", !SettingsService.assistantVoiceEnabled)
                }
                Text {
                    text: AssistantService.useDay ? "Tasks + calendar included" : "Enter to send · Shift Enter for a new line"
                    color: Theme.textMuted
                    font.family:Theme.fontFamily; font.pixelSize:9; visible:root.width > 520
                }
            }
            ActionSurface {
                id: sendButton
                anchors { right:parent.right; bottom:parent.bottom; rightMargin:10; bottomMargin:10 }
                width: 34; height: 34; radius: 17
                enabled: AssistantService.busy ? !AssistantService.cancelling : AssistantService.ready && composer.text.trim().length > 0 && composer.text.length <= 8192
                color: enabled ? Theme.accent : Theme.islandSurfaceHover
                accessibleName: AssistantService.busy ? "Stop response" : "Send message"
                Text { anchors.centerIn:parent; text:AssistantService.busy ? "■" : "↑"; color:sendButton.enabled ? Theme.accentText : Theme.textMuted; font.pixelSize:20 }
                TapHandler { onTapped: sendButton.clicked() }
                onClicked: AssistantService.busy ? AssistantService.cancel() : root.submit()
            }
        }
        Text {
            Layout.fillWidth: true
            text: AssistantVoiceService.error || AssistantService.feedback || (composer.text.length > 8192 ? "Please shorten your message to 8,192 characters." : "Suggestions become actions when you click them.")
            horizontalAlignment: Text.AlignHCenter; color: AssistantVoiceService.error ? Theme.indicatorBad : AssistantService.feedback ? Theme.accent : Theme.textMuted
            font.family: Theme.fontFamily; font.pixelSize: 10
        }
    }
}
