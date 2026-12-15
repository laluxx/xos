pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

// The process survives panel destruction. No timer, polling or rendering at idle.
QtObject {
    id: root
    property string draft: ""
    property string commandText: ""
    property string output: ""
    property string state: "idle"
    property int exitCode: 0
    property real discarded: 0
    property bool background: false
    property bool panelVisible: false
    property bool ready: false
    property bool stopRequested: false
    property bool finishing: false
    property bool busy: finishing || state === "starting" || state === "running" || state === "stopping" || worker.running
    readonly property int limit: 16384
    property var history: []
    property int historyIndex: -1
    property string savedDraft: ""
    property var executables: []
    property bool indexReady: false
    function loadIndex(): void {
        if (indexReady || indexer.running || LockService.locked) return
        indexer.running = true
    }
    readonly property Process indexer: Process {
        command: ["python3", Quickshell.shellPath("scripts/command_index.py")]
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    const result = JSON.parse(text)
                    if (Array.isArray(result)) { root.executables = result.slice(0,4096); root.indexReady = true }
                } catch (error) {}
            }
        }
    }

    function start(text: string, backgroundRun: bool): bool {
        if (LockService.locked || busy || !text.trim() || text.length > 8192) return false
        commandText = text; draft = text; output = ""; discarded = 0
        background = backgroundRun; ready = false; stopRequested = false; exitCode = 0
        history = [text].concat(history.filter(x => x !== text)).slice(0, 32)
        historyIndex = -1
        state = "starting"; finishing = true
        worker.command = ["python3", Quickshell.shellPath("scripts/command_job.py"), text]
        worker.running = true
        Qt.callLater(root.finishIfStopped)
        return true
    }
    function recall(delta: int): void {
        if (!history.length || busy) return
        if (historyIndex === -1) savedDraft = draft
        historyIndex = Math.max(-1, Math.min(history.length - 1, historyIndex + delta))
        draft = historyIndex < 0 ? savedDraft : history[historyIndex]
    }
    function cancel(): void {
        if (!busy || stopRequested) return
        stopRequested = true; state = "stopping"
        if (ready && worker.running) worker.signal(15)
    }
    function clear(): void {
        if (busy) return
        draft = ""; commandText = ""; output = ""; discarded = 0; state = "idle"; historyIndex = -1
    }
    function append(text: string, lost: int): void {
        const next = output + text
        discarded += Math.max(0, next.length - limit) + Math.max(0, lost)
        output = next.slice(-limit)
    }
    function accept(line: string): void {
        try {
            const event = JSON.parse(line)
            if (event.kind === "started") {
                ready = true
                if (stopRequested) worker.signal(15)
                else state = "running"
            } else if (event.kind === "output") append(String(event.text ?? ""), Number(event.dropped) || 0)
            else if (event.kind === "finished") {
                exitCode = event.code
                state = event.cancelled ? "cancelled" : event.code === 0 ? "success" : "failed"
            } else if (event.kind === "failed") { append(String(event.message), 0); state = "failed" }
        } catch (error) { /* only the worker's JSON protocol is interpreted */ }
    }
    function snapshot(): var {
        return {busy:busy, state:state, background:background, panelVisible:panelVisible, outputCharacters:output.length,
            discardedCharacters:discarded, historyEntries:history.length, indexEntries:executables.length, indexRunning:indexer.running}
    }
    function finishIfStopped(): void {
        if (!finishing || worker.running) return
        if (state === "starting" || state === "running" || state === "stopping")
            state = stopRequested ? "cancelled" : "failed"
        ready = false; finishing = false
    }
    readonly property Process worker: Process {
        stdinEnabled: true
        stdout: SplitParser { onRead: line => root.accept(line) }
        onRunningChanged: if (!running) Qt.callLater(root.finishIfStopped)
        onExited: Qt.callLater(root.finishIfStopped)
    }
}
