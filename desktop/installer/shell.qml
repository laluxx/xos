import QtQuick
import QtQuick.Layouts
import Quickshell
import Quickshell.Io

// The whole installer: one window on the stick, the same one on the first boot.
ShellRoot {
    id: root
    property var row: ({})
    property var net: ({})
    property string payload: ""
    property string error: ""
    property string picked: ""
    property string network: ""
    readonly property string mode: row.state ?? ""
    readonly property bool finishing: row.stage === "finish"
    readonly property var targets: row.targets ?? []
    readonly property var chosen: targets.find(disk => disk.id === picked) ?? targets[0] ?? null
    readonly property bool reviewing: mode === "review" && chosen !== null
    readonly property bool offline: net.online === false
    readonly property int percent: Math.max(0, Math.min(100, row.percent ?? 0))
    readonly property string phaseTitle: (row.phases ?? []).find(phase => phase.id === row.phase)?.title ?? ""
    readonly property color ink: "#cdd6f4"
    readonly property color dim: "#a6adc8"
    readonly property color field: "#1e1e2e"
    readonly property color accent: "#cba6f7"
    readonly property color good: tone("success")
    readonly property color bad: tone("danger")

    function tone(name): string { return (row.tones ?? {})[name] ?? "#a6adc8" }
    function prompt(kind): var { return (row.prompts ?? []).find(item => item.kind === kind) ?? ({}) }
    function describe(disk): string { return disk ? (disk.model || "Internal disk").trim() + " · " + Math.round(disk.size / 1073741824) + " GiB" : "" }
    function send(request): void {
        if (worker.running) return
        error = ""; payload = JSON.stringify(request); worker.running = true
    }

    FileView {
        path: "/run/xos-installer/laptop.json"
        watchChanges: true; printErrors: false
        onFileChanged: reload()
        onLoaded: { try { const next = JSON.parse(text()); if (next.schema === 1) root.row = next } catch (_) {} }
        onLoadFailed: retry.restart()
        id: status
    }
    FileView {
        path: "/run/xos-installer/network.json"
        watchChanges: true; printErrors: false
        onFileChanged: reload()
        onLoaded: { try { root.net = JSON.parse(text()) } catch (_) {} }
        onLoadFailed: retry.restart()
        id: connection
    }
    Timer { id: retry; interval: 700; onTriggered: { status.reload(); connection.reload() } }
    Process {
        id: worker
        command: ["xos-laptop-client"]
        stdinEnabled: true
        property bool started: false
        // A helper that cannot start produces no output to report.
        onRunningChanged: {
            if (running) started = false
            else if (!started) root.error = "The installer helper could not start."
        }
        onStarted: { started = true; write(root.payload + "\n"); root.payload = "" }
        stdout: StdioCollector {
            onStreamFinished: {
                try { const reply = JSON.parse(text); if (!reply.ok) root.error = reply.message || "The installer refused the request." }
                catch (_) { root.error = "The installer is not answering yet. Try again in a moment." }
            }
        }
    }

    component Label: Text {
        font.family: "Inter"; font.pixelSize: 15; color: root.ink
        textFormat: Text.PlainText; elide: Text.ElideRight
    }
    component Pill: Rectangle {
        id: pill
        property string text: ""
        property color tint: "#313244"
        property color on: root.ink
        signal triggered()
        implicitHeight: 46; radius: height / 2; implicitWidth: caption.implicitWidth + 44
        color: enabled ? tint : root.field
        border.width: activeFocus ? 2 : 0; border.color: root.ink
        scale: press.pressed ? 0.98 : 1
        Behavior on color { ColorAnimation { duration: 180 } }
        Behavior on scale { NumberAnimation { duration: 200; easing.type: Easing.OutBack } }
        activeFocusOnTab: true
        Keys.onReturnPressed: if (enabled) triggered()
        Keys.onEnterPressed: if (enabled) triggered()
        Keys.onSpacePressed: if (enabled) triggered()
        Label { id: caption; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 24); text: pill.text; color: pill.enabled ? pill.on : "#6c7086"; font.weight: Font.DemiBold }
        MouseArea { id: press; anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: pill.triggered() }
    }
    component Secret: Rectangle {
        id: secret
        property alias text: input.text
        property string hint: ""
        signal accepted()
        function clear(): void { input.clear() }
        function take(): void { input.forceActiveFocus() }
        implicitHeight: 48; radius: 24; color: root.field
        border.width: 2; border.color: input.activeFocus ? root.accent : "transparent"
        Behavior on border.color { ColorAnimation { duration: 180 } }
        MouseArea { anchors.fill: parent; cursorShape: Qt.IBeamCursor; onClicked: secret.take() }
        TextInput {
            id: input
            anchors.fill: parent; anchors.leftMargin: 20; anchors.rightMargin: 20
            verticalAlignment: TextInput.AlignVCenter; clip: true
            echoMode: TextInput.Password; passwordCharacter: "●"; passwordMaskDelay: 0; maximumLength: 256
            font.family: "Inter"; font.pixelSize: 15; color: root.ink
            selectionColor: root.accent; selectedTextColor: "#11111b"
            activeFocusOnTab: true
            onAccepted: secret.accepted()
            Label { anchors.verticalCenter: parent.verticalCenter; visible: input.text === ""; text: secret.hint; color: root.dim }
        }
    }

    FloatingWindow {
        id: window
        visible: true
        color: "#11111b"
        Image { anchors.fill: parent; source: "background.png"; fillMode: Image.PreserveAspectCrop }

        Image {
            id: mark
            source: "wordmark.png"
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(24, card.y - height - 34)
            opacity: 0
            Component.onCompleted: opacity = 1
            Behavior on opacity { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }
            scale: Math.min(1, parent.height / 1000)
        }

        Rectangle {
            id: card
            property real lift: 40
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height * 0.24 + lift
            width: Math.min(parent.width - 48, 820); height: parent.height * 0.68
            radius: 28; color: "#ee0b0b12"; border.width: 1; border.color: "#33cdd6f4"
            Component.onCompleted: lift = 0
            Behavior on lift { NumberAnimation { duration: 700; easing.type: Easing.OutQuint } }

            ColumnLayout {
                anchors.fill: parent; anchors.margins: 20
                spacing: 14

                Rectangle {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 80
                    radius: 16; color: root.field; clip: true
                    ListView {
                        id: lines
                        anchors.fill: parent; anchors.margins: 14
                        model: root.row.log ?? []
                        boundsBehavior: Flickable.StopAtBounds; spacing: 3
                        onModelChanged: positionViewAtEnd()
                        onHeightChanged: positionViewAtEnd()
                        delegate: Text {
                            required property var modelData
                            width: lines.width; text: modelData.text; color: root.tone(modelData.tone)
                            font.family: "JetBrains Mono"; font.pixelSize: 13
                            font.weight: modelData.tone === "phase" ? Font.Bold : Font.Normal
                            textFormat: Text.PlainText; elide: Text.ElideRight
                        }
                    }
                    Label { anchors.centerIn: parent; visible: lines.count === 0; text: "Looking at this machine…"; color: root.dim }
                }

                // ── WI-FI, only while there is no internet ──────────────────
                ColumnLayout {
                    visible: root.offline && (root.reviewing || root.finishing && root.mode === "installing")
                    Layout.fillWidth: true; spacing: 10
                    Label {
                        Layout.fillWidth: true; color: root.dim; font.pixelSize: 13
                        text: (root.prompt("network").title ?? "") + " · " + ((root.net.networks ?? []).length
                              ? root.prompt("network").detail ?? "" : "no network found yet, a cable works too")
                    }
                    Flow {
                        Layout.fillWidth: true; spacing: 8
                        Repeater {
                            model: (root.net.networks ?? []).slice(0, 8)
                            Pill {
                                required property var modelData
                                implicitHeight: 34; text: modelData.ssid
                                tint: root.network === modelData.ssid ? root.accent : "#313244"
                                on: root.network === modelData.ssid ? "#11111b" : root.ink
                                onTriggered: {
                                    root.network = modelData.ssid
                                    if (modelData.secure) wifi.take()
                                    else root.send({action: "wifi", ssid: modelData.ssid, password: ""})
                                }
                            }
                        }
                    }
                    Secret {
                        id: wifi
                        Layout.fillWidth: true; visible: root.network !== ""
                        hint: worker.running ? "Connecting…" : "Password for " + root.network + ", then Enter"
                        onAccepted: { root.send({action: "wifi", ssid: root.network, password: text}); clear() }
                    }
                }

                // ── ONE QUESTION ────────────────────────────────────────────
                ColumnLayout {
                    visible: root.reviewing
                    Layout.fillWidth: true; spacing: 10
                    Flow {
                        visible: root.targets.length > 1
                        Layout.fillWidth: true; spacing: 8
                        Repeater {
                            model: root.targets
                            Pill {
                                required property var modelData
                                implicitHeight: 34; text: root.describe(modelData)
                                tint: root.chosen?.id === modelData.id ? root.accent : "#313244"
                                on: root.chosen?.id === modelData.id ? "#11111b" : root.ink
                                onTriggered: { root.picked = modelData.id; password.take() }
                            }
                        }
                    }
                    Secret {
                        id: password
                        readonly property bool ready: text.length >= (root.row.minimum_password ?? 8) && !worker.running
                        function start(): void {
                            if (!ready) return
                            root.send({action: "install", target: root.chosen.id, erase: true, password: text}); clear()
                        }
                        Layout.fillWidth: true
                        hint: (root.prompt("secret").title ?? "") + " for " + (root.row.username ?? "") + " · " + (root.prompt("secret").detail ?? "")
                        onAccepted: start()
                        onVisibleChanged: if (visible) Qt.callLater(take)
                        Component.onCompleted: Qt.callLater(take)
                    }
                    Pill {
                        Layout.fillWidth: true; enabled: password.ready
                        tint: root.bad; on: "#11111b"
                        text: (root.prompt("confirm").title ?? "") + " · " + root.describe(root.chosen)
                        onTriggered: password.start()
                    }
                    Label {
                        Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; color: root.dim; font.pixelSize: 13
                        text: (root.prompt("confirm").detail ?? "") + " · " + (root.chosen?.path ?? "")
                    }
                }

                // ── GREEN BAR ───────────────────────────────────────────────
                ColumnLayout {
                    visible: root.mode === "installing" || root.mode === "complete"
                    Layout.fillWidth: true; spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true; font.pixelSize: 18; font.weight: Font.DemiBold
                            text: root.mode !== "complete" ? root.phaseTitle
                                  : root.finishing ? "Your desktop is ready. Restarting…" : "Ready. Reboot and remove the stick?"
                        }
                        Label {
                            readonly property var measured: root.row.measured ?? null
                            visible: root.mode === "installing" && measured !== null
                            text: measured ? measured.done + " / " + measured.total + (measured.unit ? " " + measured.unit : "") : ""; color: root.dim; font.pixelSize: 13
                        }
                        Label { text: root.percent + "%"; color: root.good; font.pixelSize: 18; font.weight: Font.Bold }
                    }
                    Rectangle {
                        Layout.fillWidth: true; implicitHeight: 14; radius: 7; color: root.field
                        Rectangle {
                            height: parent.height; radius: 7; color: root.good
                            width: Math.max(root.percent ? height : 0, parent.width * root.percent / 100)
                            Behavior on width { NumberAnimation { duration: 700; easing.type: Easing.OutQuint } }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3; color: root.bad
                    visible: text !== ""
                    text: root.error || (["failed", "blocked"].includes(root.mode) || root.mode === "review" && !root.reviewing ? root.row.message ?? "" : "")
                }
                Pill {
                    readonly property bool restart: root.mode === "complete" || root.finishing
                    visible: root.mode === "complete" && !root.finishing || root.mode === "failed" || root.mode === "review" && !root.reviewing
                    Layout.fillWidth: true
                    tint: root.mode === "complete" ? root.good : root.accent; on: "#11111b"
                    text: restart ? "Reboot" : root.mode === "failed" ? "Try again" : "Check disks again"
                    onTriggered: root.send({action: restart ? "reboot" : "refresh"})
                    onVisibleChanged: if (visible) Qt.callLater(forceActiveFocus)
                }
            }
        }
    }
}
