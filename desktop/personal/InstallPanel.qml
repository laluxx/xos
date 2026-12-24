import QtQuick
import QtQuick.Layouts
import "../../services"
import "../../theme"

// Log on top, one thing to do underneath: a password, a green bar, or Reboot.
FocusScope {
    id: root
    signal closed()
    property string picked: ""
    readonly property string mode: XosInstallService.state
    readonly property var targets: XosInstallService.targets
    readonly property var chosen: targets.find(row => row.id === picked) ?? targets[0] ?? null
    readonly property color good: XosInstallService.toneColor("success")
    readonly property color bad: XosInstallService.toneColor("danger")
    readonly property bool reviewing: mode === "review" && chosen !== null
    readonly property int minimum: XosInstallService.row.minimum_password ?? 1
    readonly property bool ready: reviewing && password.text.length >= minimum && !XosInstallService.working

    function describe(disk): string {
        return disk ? (disk.model || "Internal disk").trim() + " · " + Math.round(disk.size / 1073741824) + " GiB" : ""
    }
    function start(): void {
        if (!ready) return
        XosInstallService.install(chosen.id, password.text)
        password.clear()
    }
    function focusNext(): void {
        if (reviewing) password.forceActiveFocus()
        else if (primary.visible) primary.forceActiveFocus()
    }
    onEnabledChanged: if (enabled) Qt.callLater(focusNext)
    onModeChanged: Qt.callLater(focusNext)
    Component.onCompleted: Qt.callLater(focusNext)

    component Label: Text {
        font.family: Theme.fontFamily
        font.pixelSize: 14
        color: Theme.text
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
    component Pill: Rectangle {
        id: pill
        property string text: ""
        property color tint: Theme.surfaceHover
        property color ink: Theme.text
        signal triggered()
        implicitHeight: 42; radius: 21
        implicitWidth: caption.implicitWidth + 44
        color: enabled ? tint : Theme.surface
        border.width: activeFocus ? 2 : 0; border.color: Theme.text
        Behavior on color { ColorAnimation { duration: 160 } }
        scale: press.pressed ? 0.97 : press.containsMouse ? 1.015 : 1
        Behavior on scale { NumberAnimation { duration: 220; easing.type: Easing.OutBack } }
        Keys.onReturnPressed: if (enabled) triggered()
        Keys.onEnterPressed: if (enabled) triggered()
        Keys.onSpacePressed: if (enabled) triggered()
        Label { id: caption; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 24); text: pill.text; color: pill.enabled ? pill.ink : Theme.textMuted; font.weight: Font.DemiBold }
        MouseArea { id: press; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: pill.triggered() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        // ── WHERE IT IS, the island's edge shows how far ────────────────────
        RowLayout {
            visible: XosInstallService.installing || root.mode === "complete" || root.mode === "failed"
            Layout.fillWidth: true; Layout.leftMargin: 4; Layout.rightMargin: 6; spacing: 12
            ProgressBadge {
                implicitWidth: 30; implicitHeight: 30
                done: root.mode === "complete"; stopped: root.mode === "failed"
                ink: root.mode === "failed" ? root.bad : root.good
            }
            Label {
                Layout.fillWidth: true
                font.pixelSize: 17; font.weight: Font.DemiBold
                text: XosInstallService.welcome ? "Your desktop is ready" : root.mode === "complete" ? "XOS is installed. Reboot now?"
                      : root.mode === "failed" ? "It stopped" : XosInstallService.phaseTitle
            }
            Label {
                readonly property var measured: XosInstallService.row.measured ?? null
                visible: root.mode === "installing" && measured !== null
                text: measured ? measured.done + " / " + measured.total + (measured.unit ? " " + measured.unit : "") : ""
                color: Theme.textMuted; font.pixelSize: 12
            }
            Label { visible: root.mode === "installing"; text: XosInstallService.percent + "%"; color: root.good; font.pixelSize: 17; font.weight: Font.Bold }
        }

        // ── LOG ─────────────────────────────────────────────────────────────
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 14; color: Theme.surface; clip: true
            ListView {
                id: lines
                anchors.fill: parent; anchors.margins: 12
                model: XosInstallService.log
                interactive: contentHeight > height
                boundsBehavior: Flickable.StopAtBounds
                spacing: 2
                onCountChanged: positionViewAtEnd()
                onModelChanged: positionViewAtEnd()
                onHeightChanged: positionViewAtEnd()
                delegate: Text {
                    required property var modelData
                    width: lines.width
                    text: modelData.text
                    color: XosInstallService.toneColor(modelData.tone)
                    font.family: Theme.fontMono; font.pixelSize: 12
                    font.weight: modelData.tone === "phase" ? Font.Bold : Font.Normal
                    textFormat: Text.PlainText; elide: Text.ElideRight
                }
            }
        }

        // ── REVIEW: one screen, one Enter ───────────────────────────────────
        ColumnLayout {
            visible: root.reviewing
            Layout.fillWidth: true; spacing: 10
            Label {
                visible: root.targets.length > 1
                text: XosInstallService.prompt("choice").title ?? ""
                color: Theme.textMuted; font.pixelSize: 12
            }
            Flow {
                visible: root.targets.length > 1
                Layout.fillWidth: true; spacing: 8
                Repeater {
                    model: root.targets
                    Pill {
                        required property var modelData
                        implicitHeight: 34
                        text: root.describe(modelData)
                        tint: root.chosen?.id === modelData.id ? Theme.accent : Theme.surface
                        ink: root.chosen?.id === modelData.id ? Theme.accentText : Theme.text
                        onTriggered: { root.picked = modelData.id; password.forceActiveFocus() }
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true; implicitHeight: 46; radius: 23
                color: Theme.surface
                border.width: 1.5; border.color: password.activeFocus ? Theme.accent : "transparent"
                MouseArea { anchors.fill: parent; cursorShape: Qt.IBeamCursor; onClicked: password.forceActiveFocus() }
                TextInput {
                    id: password
                    anchors.fill: parent; anchors.leftMargin: 20; anchors.rightMargin: 20
                    verticalAlignment: TextInput.AlignVCenter
                    focus: true; clip: true
                    echoMode: TextInput.Password; passwordCharacter: "●"; passwordMaskDelay: 0
                    maximumLength: 256
                    font.family: Theme.fontFamily; font.pixelSize: 14
                    color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                    onAccepted: root.start()
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: password.text === ""
                        text: (XosInstallService.prompt("secret").title ?? "") + " for " + (XosInstallService.row.username ?? "")
                              + " · " + (XosInstallService.prompt("secret").detail ?? "")
                        color: Theme.textMuted
                    }
                }
            }
            Pill {
                Layout.fillWidth: true
                enabled: root.ready
                tint: root.bad; ink: "#11111b"
                text: (XosInstallService.prompt("confirm").title ?? "") + " · " + root.describe(root.chosen)
                onTriggered: root.start()
            }
            Label {
                Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
                text: (XosInstallService.prompt("confirm").detail ?? "") + " · " + (root.chosen?.path ?? "") + " · " + (XosInstallService.row.storage ?? "")
                color: Theme.textMuted; font.pixelSize: 12
            }
        }

        // ── STOPPED ─────────────────────────────────────────────────────────
        Label {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3
            visible: text !== ""
            color: root.bad
            text: XosInstallService.error || (["failed", "blocked"].includes(root.mode)
                || root.mode === "review" && !root.reviewing ? XosInstallService.row.message ?? "" : "")
        }

        RowLayout {
            Layout.fillWidth: true; spacing: 10
            visible: root.mode === "complete" || ["failed", "blocked"].includes(root.mode) || root.mode === "review" && !root.reviewing
            Pill {
                id: primary
                visible: root.mode !== "blocked"
                Layout.fillWidth: true
                tint: root.mode === "complete" ? root.good : Theme.accent
                ink: "#11111b"
                text: XosInstallService.welcome ? "Done" : root.mode === "complete" ? "Reboot" : root.mode === "failed" ? "Try again" : "Check disks again"
                onTriggered: XosInstallService.welcome ? (root.closed(), XosInstallService.dismissed = true) : root.mode === "complete" ? XosInstallService.reboot() : XosInstallService.refresh()
            }
            Pill { visible: !XosInstallService.welcome; text: root.mode === "blocked" ? "Keep using live" : "Later"; onTriggered: root.closed() }
        }
    }
}
