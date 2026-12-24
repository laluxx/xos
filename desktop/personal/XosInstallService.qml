pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

// Everything shown here arrives in one snapshot: the questions, phase titles
// and log colors are declared in install.mon, the log is real command output.
QtObject {
    id: root
    property var row: ({})
    property string payload: ""
    property string error: ""
    property bool dismissed: false
    property bool open: false
    readonly property bool active: row.schema === 1 && !dismissed
    // The finished installation, shown once on the new desktop.
    readonly property bool welcome: row.stage === "finish" && state === "complete"
    readonly property real progress: state === "failed" || state === "installing" || state === "complete" ? percent / 100 : 0
    readonly property string state: row.state ?? ""
    readonly property bool installing: state === "installing"
    readonly property var targets: row.targets ?? []
    readonly property var log: row.log ?? []
    readonly property var latest: log.length ? log[log.length - 1] : null
    readonly property int percent: Math.max(0, Math.min(100, row.percent ?? 0))
    readonly property string phaseTitle: (row.phases ?? []).find(phase => phase.id === row.phase)?.title ?? ""
    readonly property bool working: installing || worker.running
    signal attention()
    function toneColor(tone: string): string { return (root.row.tones ?? {})[tone] ?? "#9399b2" }
    function prompt(kind: string): var { return (root.row.prompts ?? []).find(prompt => prompt.kind === kind) ?? ({}) }
    readonly property IpcHandler observer: IpcHandler {
        target: "xosInstall"
        function status(): string { return JSON.stringify({state:root.state, active:root.active, completed:root.row.completed ?? 0, percent:root.percent, welcome:root.welcome, open:root.open}) }
    }
    readonly property FileView reader: FileView {
        path: Quickshell.env("XOS_LAPTOP_STATUS") || "/run/xos-installer/laptop.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()
        onLoaded: {
            try {
                const next = JSON.parse(text())
                if (next.schema !== 1 || !["review", "installing", "complete", "failed", "blocked"].includes(next.state)) return
                const attention = next.state !== root.state && next.state !== "installing"
                root.row = next
                if (attention) root.attention()
            } catch (_) { root.error = "Installer status is temporarily unavailable" }
        }
    }
    readonly property Process worker: Process {
        command: ["xos-laptop-client"]
        stdinEnabled: true
        onStarted: { write(root.payload + "\n"); root.payload = "" }
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    const reply = JSON.parse(text)
                    if (!reply.ok) root.error = reply.message || "The installer refused the request."
                } catch (_) { root.error = "The installer is not answering. See journalctl -u xos-laptop-installer" }
            }
        }
    }
    function send(request): void {
        if (worker.running) return
        error = ""
        payload = JSON.stringify(request)
        worker.running = true
    }
    function install(target, password): void { send({action:"install", target:target, erase:true, password:password}) }
    function refresh(): void { send({action:"refresh"}) }
    function reboot(): void { send({action:"reboot"}) }
}
