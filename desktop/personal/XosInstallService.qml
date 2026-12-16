pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

QtObject {
    id: root
    property var row: ({})
    property string payload: ""
    property string error: ""
    readonly property bool active: row.schema === 1
    readonly property string state: row.state ?? ""
    readonly property var targets: row.targets ?? []
    readonly property real fraction: Math.max(0, Math.min(1, (row.completed ?? 0) / Math.max(1, row.total ?? 8)))
    readonly property bool working: state === "installing" || worker.running
    signal attention()
    readonly property IpcHandler observer: IpcHandler {
        target: "xosInstall"
        function status(): string { return JSON.stringify({state:root.state, active:root.active, completed:root.row.completed ?? 0}) }
    }
    readonly property FileView reader: FileView {
        path: Quickshell.env("XOS_LAPTOP_STATUS") || "/run/xos-installer/laptop.json"
        watchChanges: true
        onFileChanged: reload()
        onLoaded: {
            try {
                const next = JSON.parse(text())
                if (next.schema !== 1 || !["review", "installing", "complete", "failed"].includes(next.state)) return
                const attention = next.state !== root.state && ["review", "complete", "failed"].includes(next.state)
                root.row = next
                if (attention) root.attention()
            } catch (_) { root.error = "Installer status is temporarily unavailable" }
        }
    }
    readonly property Process worker: Process {
        command: ["python3", "-B", "-m", "xos.laptop", "client"]
        stdinEnabled: true
        onStarted: { write(root.payload + "\n"); root.payload = "" }
        stdout: StdioCollector {
            onStreamFinished: {
                try { if (!JSON.parse(text).ok) root.error = "Request refused. Refresh the disk list and review the selection." }
                catch (_) { root.error = "The installer connection closed. Check its journal." }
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
