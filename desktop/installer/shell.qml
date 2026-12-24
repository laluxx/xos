import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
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
    readonly property string joining: net.joining ?? ""
    readonly property bool offline: net.online === false && joining === ""
    property string sent: ""
    // A Wi-Fi mistake is history once there is internet.
    onNetChanged: if (net.online === true && network !== "") { network = ""; if (sent === "wifi") error = "" }
    readonly property int percent: Math.max(0, Math.min(100, row.percent ?? 0))
    readonly property string phaseTitle: (row.phases ?? []).find(phase => phase.id === row.phase)?.title ?? ""
    readonly property color ink: "#cdd6f4"
    readonly property color dim: "#a6adc8"
    readonly property color field: "#1e1e2e"
    readonly property color accent: "#cba6f7"
    readonly property color good: tone("success")
    readonly property color bad: tone("danger")

    // The island rests as a pill while it works. Hovering, tapping or any key
    // opens the log again; a question, a problem or lost internet keeps it open.
    readonly property bool working: mode === "installing" || mode === "complete"
    readonly property bool canRest: working && error === "" && !(finishing && offline && mode === "installing")
    property bool resting: false
    // After its first rest the island lives at the top, where the desktop has it.
    property bool docked: false
    // The Wi-Fi field may still hold the keyboard after it is hidden.
    onRestingChanged: if (resting) { docked = true; if (mode === "installing") keys.forceActiveFocus() }
    readonly property bool open: !canRest || !resting || hover.hovered
    onModeChanged: { resting = false; rest.interval = mode === "complete" ? 12000 : 7000; rest.restart(); if (mode === "installing") keys.forceActiveFocus() }
    function peek(): void { resting = false; rest.interval = 5000; rest.restart() }
    Timer { id: rest; interval: 7000; running: root.canRest && !hover.hovered && !root.resting; onTriggered: if (root.canRest && !hover.hovered) root.resting = true }
    IpcHandler {
        target: "installer"
        function status(): string { return JSON.stringify({open: root.open, state: root.mode, percent: root.percent, docked: root.docked, height: Math.round(card.height)}) }
    }

    function tone(name): string { return (row.tones ?? {})[name] ?? "#a6adc8" }
    function prompt(kind): var { return (row.prompts ?? []).find(item => item.kind === kind) ?? ({}) }
    function describe(disk): string { return disk ? (disk.model || "Internal disk").trim() + " · " + Math.round(disk.size / 1073741824) + " GiB" : "" }
    function send(request): void {
        if (worker.running) return
        error = ""; sent = request.action ?? ""; payload = JSON.stringify(request); worker.running = true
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
                try { const reply = JSON.parse(text); if (!reply.ok) root.error = reply.message || "The installer refused the request."; else if (root.sent === "wifi") root.network = "" }
                catch (_) { root.error = "The installer is not answering yet. Try again in a moment." }
            }
        }
    }

    component Label: Text {
        font.family: "Inter"; font.pixelSize: 15; color: root.ink
        textFormat: Text.PlainText; elide: Text.ElideRight
    }
    // The network in one line: three arcs that ripple while connecting and
    // turn green once there is internet.
    component WifiState: Row {
        id: wifiState
        readonly property bool busy: root.joining !== ""
        readonly property string text: busy ? "Connecting to " + root.joining + "…"
            : root.net.online === true ? "Connected" + (root.net.ssid ? " to " + root.net.ssid : "") : ""
        spacing: 12
        Item {
            width: 26; height: 22; anchors.verticalCenter: parent.verticalCenter
            Rectangle { x: 11; y: 17; width: 4; height: 4; radius: 2; color: arcs.tint }
            Repeater {
                id: arcs
                readonly property color tint: wifiState.busy ? root.accent : root.good
                model: 3
                Shape {
                    id: arc
                    required property int index
                    anchors.fill: parent; opacity: 1
                    ShapePath {
                        strokeColor: arcs.tint; strokeWidth: 2.4; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                        PathAngleArc { centerX: 13; centerY: 19; radiusX: 6 + arc.index * 5; radiusY: radiusX; startAngle: 225; sweepAngle: 90 }
                    }
                    SequentialAnimation on opacity {
                        running: wifiState.busy; loops: Animation.Infinite; alwaysRunToEnd: true
                        PauseAnimation { duration: arc.index * 160 }
                        NumberAnimation { to: 0.2; duration: 380; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1; duration: 380; easing.type: Easing.InOutSine }
                        PauseAnimation { duration: (2 - arc.index) * 160 }
                    }
                }
            }
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter; text: wifiState.text
            color: wifiState.busy ? root.ink : root.good; font.weight: Font.DemiBold
            Behavior on color { ColorAnimation { duration: 400 } }
        }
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

        // Cage draws one pixel per pixel. Keep text readable on dense panels.
        Item {
            readonly property real zoom: Math.max(1, Math.min(3, Math.min(window.height / 900, window.width / 1100)))
            width: window.width / zoom; height: window.height / zoom
            scale: zoom; transformOrigin: Item.TopLeft

            Image {
                id: mark
                source: "wordmark.png"
                anchors.horizontalCenter: parent.horizontalCenter
                y: root.docked ? (parent.height - height) / 2 : Math.max(24, parent.height * 0.24 - height - 34)
                Behavior on y { NumberAnimation { duration: 900; easing.type: Easing.OutQuint } }
                opacity: 0
                Component.onCompleted: opacity = 1
                Behavior on opacity { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }
                scale: Math.min(1, parent.height / 1000)
            }

            Item { id: keys; focus: true; Keys.onPressed: root.peek() }

            Rectangle {
                id: card
                property real lift: 40
                readonly property real openWidth: Math.min(parent.width - 48, 820)
                readonly property real openHeight: parent.height * 0.68
                anchors.horizontalCenter: parent.horizontalCenter
                y: (root.docked ? 14 : parent.height * 0.24) + lift
                Behavior on y { enabled: card.lift === 0; NumberAnimation { duration: 620; easing.type: Easing.OutQuint } }
                width: root.open ? openWidth : Math.min(openWidth, 460)
                height: root.open ? openHeight : 72
                radius: root.open ? 30 : 36
                color: "#f20b0b12"
                Component.onCompleted: lift = 0
                Behavior on lift { NumberAnimation { duration: 700; easing.type: Easing.OutQuint } }
                Behavior on width { NumberAnimation { duration: 460; easing.type: Easing.OutQuint } }
                Behavior on height { NumberAnimation { duration: 460; easing.type: Easing.OutQuint } }
                Behavior on radius { NumberAnimation { duration: 460; easing.type: Easing.OutQuint } }
                HoverHandler { id: hover; onHoveredChanged: { root.resting = false; rest.interval = 900; rest.restart() } }
                TapHandler { onTapped: root.peek() }

                // ── HEADER, which is all the pill shows ─────────────────────
                Item {
                    id: header
                    visible: root.working || root.mode === "failed"
                    width: parent.width; height: visible ? 72 : 0
                    ProgressBadge {
                        x: 22; width: 34; height: 34; anchors.verticalCenter: parent.verticalCenter
                        done: root.mode === "complete"; stopped: root.mode === "failed"
                        ink: root.mode === "failed" ? root.bad : root.good
                    }
                    Label {
                        id: amount
                        anchors.right: parent.right; anchors.rightMargin: 26; anchors.verticalCenter: parent.verticalCenter
                        visible: root.mode === "installing"
                        text: root.percent + "%"; color: root.good; font.pixelSize: 19; font.weight: Font.Bold
                    }
                    Column {
                        x: 70; width: parent.width - x - (amount.visible ? amount.width + 40 : 26); spacing: 2
                        anchors.verticalCenter: parent.verticalCenter
                        Label {
                            width: parent.width; font.pixelSize: 17; font.weight: Font.DemiBold
                            text: root.mode === "installing" ? root.phaseTitle : root.mode === "failed" ? "It stopped"
                                  : root.finishing ? "Your desktop is ready" : "XOS is installed"
                        }
                        Label {
                            readonly property var measured: root.row.measured ?? null
                            readonly property var latest: (root.row.log ?? []).slice(-1)[0] ?? null
                            width: parent.width; font.pixelSize: 12; color: root.dim; visible: text !== ""
                            text: root.mode === "complete" ? (root.finishing ? "Restarting…" : "Remove the stick and press Enter to reboot")
                                  : root.mode !== "installing" ? ""
                                  : root.finishing && root.joining !== "" ? "Connecting to " + root.joining + "…"
                                  : measured && (root.open || measured.unit) ? measured.done + " / " + measured.total + " " + (measured.unit ?? "packages")
                                  : latest ? latest.text : ""
                        }
                    }
                }

                // Fixed at its open size, so the log never reflows while it moves.
                Item {
                    anchors.fill: parent; anchors.topMargin: header.height; clip: card.height < card.openHeight - 1
                    opacity: root.open ? 1 : 0
                    visible: opacity > 0 || root.mode === "complete"
                    Behavior on opacity { NumberAnimation { duration: root.open ? 380 : 160; easing.type: Easing.OutCubic } }

                ColumnLayout {
                    x: (card.width - width) / 2; y: header.visible ? 0 : 20
                    width: card.openWidth - 40; height: card.openHeight - header.height - y - 20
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

                    WifiState {
                        visible: (root.reviewing || root.finishing && root.mode === "installing") && text !== ""
                        Layout.fillWidth: true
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
                                    implicitHeight: 34; text: modelData.ssid + (modelData.saved ? " · saved" : "")
                                    tint: root.network === modelData.ssid ? root.accent : "#313244"
                                    on: root.network === modelData.ssid ? "#11111b" : root.ink
                                    onTriggered: {
                                        root.network = modelData.ssid
                                        if (modelData.secure && !modelData.saved) wifi.take()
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
                            readonly property bool ready: text.length >= (root.row.minimum_password ?? 1) && !worker.running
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

            ProgressEdge {
                anchors.fill: card
                visible: root.working || root.mode === "failed"
                radius: card.radius; thickness: 3.5
                progress: root.percent / 100
                ink: root.mode === "failed" ? root.bad : root.good
            }
        }
    }
}
