pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io
import "../components/AssistantPolicy.js" as Policy

// Panel lifetime never owns an inference turn. No polling or network at startup.
Singleton {
    id: root
    readonly property string model: "gpt-6.1-sol"
    property string state: "offline"
    property string error: ""
    property string draft: ""
    property bool useDay: false
    property bool ready: false
    property bool gmailAvailable: false
    property bool busy: false
    property bool cancelling: false
    property bool reconnectPending: false
    property int serial: 0
    property int selected: -1
    property var turns: []
    property string pendingRaw: ""
    property string feedback: ""
    readonly property var current: selected >= 0 ? turns[selected] ?? null : null

    function connect(): void {
        if (worker.running || LockService.locked) return
        ready = false; error = ""; state = "connecting"
        worker.running = true
    }
    function reconnect(): void {
        if (busy) return
        if (worker.running) { reconnectPending = true; worker.running = false }
        else connect()
    }
    function send(row: var): void { worker.write(JSON.stringify(row) + "\n") }
    function context(): var {
        const now = new Date()
        const day = Qt.formatDate(now, "yyyy-MM-dd")
        const data = {localTime:Qt.formatDateTime(now, Qt.ISODate)}
        if (useDay) {
            data.tasks = TasksService.tasks.filter(t => t.state !== "done").slice(0,32)
                .map(t => ({title:t.text.slice(0,300), due:t.due, state:t.state}))
            data.events = (AgendaService.byDay[day] ?? []).slice(0,24)
            data.calendarNote = "Cached local calendar events; an empty list may mean the calendar is not configured or loaded."
        }
        return data
    }
    function ask(text: string): bool {
        if (!ready || busy || LockService.locked || !text.trim() || text.length > 8192) return false
        serial++; busy = true; cancelling = false; error = ""; feedback = ""; pendingRaw = ""; state = "working"
        turns = turns.concat([{id:serial, prompt:text.trim(), title:"", body:"", actions:[], status:"working"}]).slice(-20)
        selected = turns.length - 1; draft = ""
        send({kind:"ask", id:serial, text:text.trim(), context:context()})
        return true
    }
    function updateTurn(values: var): void {
        const index = turns.findIndex(t => t.id === serial)
        if (index < 0) return
        const next = turns.slice(); next[index] = Object.assign({}, next[index], values); turns = next
    }
    function cancel(): void {
        if (!busy || cancelling) return
        cancelling = true; state = "stopping"; send({kind:"cancel"})
    }
    function newChat(): void {
        if (busy) return
        if (worker.running && ready) send({kind:"reset"})
        turns = []; selected = -1; draft = ""; error = ""; feedback = ""
    }
    function notify(text: string): void { feedback = text; feedbackTimer.restart() }
    function act(raw: var): void {
        const row = Policy.action(raw)
        if (!row || busy || LockService.locked) return
        if (row.kind === "email") Qt.openUrlExternally("https://mail.google.com/mail/u/0/#all/" + encodeURIComponent(row.value))
        else if (row.kind === "link") Qt.openUrlExternally(row.value)
        else if (row.kind === "copy") { Quickshell.clipboardText = row.value; notify("Copied") }
        else if (row.kind === "prompt") ask(row.value)
        else if (row.kind === "task") { TasksService.add(row.value); notify("Added to your tasks") }
        else if (row.kind === "panel") {
            if (row.value === "calendar") ModuleService.activate("calendar")
            else ModuleService.togglePanel(row.value)
        }
    }
    function accept(line: string): void {
        let row
        try { row = JSON.parse(line) } catch (_) { return }
        if (row.kind === "ready") { ready = true; gmailAvailable = row.gmailAvailable === true; state = "ready"; error = ""; return }
        if (row.id && row.id !== serial) return
        if (row.kind === "delta" && busy && !cancelling) {
            pendingRaw = String(row.raw ?? "").slice(0,262144)
            if (!streamTimer.running) streamTimer.start()
        } else if (row.kind === "answer" && busy && !cancelling) {
            streamTimer.stop(); pendingRaw = ""
            updateTurn({title:String(row.title ?? "").slice(0,120), body:String(row.body ?? "").slice(0,32768),
                actions:(row.actions ?? []).map(Policy.action).filter(x => x !== null).slice(0,10), status:"complete"})
            busy = false; state = "ready"
            if (SettingsService.assistantVoiceEnabled) AssistantVoiceService.speak(row.body)
        } else if (row.kind === "cancelled") {
            streamTimer.stop(); updateTurn({status:"cancelled", actions:[]})
            busy = false; cancelling = false; state = "ready"
        } else if (row.kind === "error") {
            streamTimer.stop(); error = String(row.message ?? "Assistant failed")
            updateTurn({status:"error", actions:[]}); busy = false; cancelling = false; state = "error"
        }
    }
    Timer { id: streamTimer; interval: 80; onTriggered: if (root.busy && !root.cancelling) root.updateTurn({body:Policy.partialBody(root.pendingRaw)}) }
    Timer { id: feedbackTimer; interval: 2400; onTriggered: root.feedback = "" }
    Process {
        id: worker
        command: ["python3", Quickshell.shellPath("scripts/island_assistant.py")]
        stdinEnabled: true
        stdout: SplitParser { onRead: line => root.accept(line) }
        onExited: {
            root.ready = false
            if (root.busy) { root.updateTurn({status:"error", actions:[]}); root.busy = false; root.cancelling = false }
            if (root.state !== "error") { root.state = "offline"; root.error = "Assistant disconnected. Reconnect to continue." }
            if (root.reconnectPending) { root.reconnectPending = false; Qt.callLater(root.connect) }
        }
    }
}
