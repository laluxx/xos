pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io
import "../components/FileWorkspace.js" as Workspace

// Browsing is a latest-wins read transaction; writes are serialized separately.
// Dismissal invalidates reads and picker ownership, not an already accepted write.
Singleton {
    id: root
    property string directory: Quickshell.env("HOME")
    property string parentDirectory: directory
    property string query: ""
    property var entries: []
    property int count: 0
    property string error: ""
    property bool shown: false
    property int generation: 0
    property int launched: -1
    property bool pending: false
    property int directoryRevision: 0
    property var history: []
    property int cursor: -1
    property int historyTarget: -1
    readonly property bool canBack: cursor > 0
    readonly property bool canForward: cursor >= 0 && cursor < history.length - 1
    readonly property var bookmarks: Workspace.bookmarks(SettingsService.islandFilesBookmarks, "")
    property var clipboard: [] // immutable {path, identity} operands
    property string clipboardAction: "copy"
    property string operationMessage: ""
    property var operationRequest: null
    property bool discardOperationResult: false
    property string ticket: ""
    property string pickerMode: ""
    property var result: null
    property var completed: [] // bounded, explicitly acknowledged tickets
    readonly property bool picking: ticket !== "" && result === null
    readonly property bool writing: operationRequest !== null || mutation.running
    readonly property bool busy: pending || worker.running || writing
    readonly property bool writable: shown && !picking && !LockService.locked && !busy && !error

    function refresh(): void {
        generation++; pending = shown && !LockService.locked
        if (pending) delay.restart()
    }
    function navigate(path: string, target = -1): void {
        if (!shown || LockService.locked || writing || !path || path.length > 4096) return
        historyTarget = target
        directory = path.startsWith("/") || path.startsWith("~") ? path : directory + "/" + path
        query = ""; entries = []; count = 0; directoryRevision++; refresh()
    }
    // Panel history can restore a directory/filter without appending another
    // visit to the independent file browser history if it is still present.
    function restoreView(path: string, filter: string): void {
        if (!shown || picking || LockService.locked || writing || !path.startsWith("/") || path.length > 4096 || path.includes("\0")) return
        if (path !== directory) navigate(path, history.lastIndexOf(path))
        if (query !== filter) { query = filter.slice(0,1024); refresh() }
    }
    function travel(delta: int): void {
        const next = cursor + delta
        if (next >= 0 && next < history.length) navigate(history[next], next)
    }
    function toggleBookmark(): void {
        if (!writable || !SettingsService.arrived) return
        SettingsService.set("islandFilesBookmarks", Workspace.bookmarks(bookmarks, directory))
    }
    function attach(): void { shown = true; refresh() }
    function detach(): void {
        shown = false; generation++; pending = false; delay.stop(); entries = []; count = 0
        if (picking) cancel()
    }
    function begin(id: string, mode: string, path: string): bool {
        if (LockService.locked || writing || picking || id === ticket || completed.some(row => row.ticket === id) || completed.length >= 16 || path.includes("\0") || path.length > 4096 || !/^[A-Za-z0-9_-]{1,80}$/.test(id) || !["file","directory","files"].includes(mode)) return false
        if (ticket && result) completed = completed.concat([{ticket:ticket, result:result}])
        ticket = id; pickerMode = mode; result = null; historyTarget = -1
        if (path && path.length <= 4096) directory = path
        query = ""; entries = []; directoryRevision++; refresh(); return true
    }
    function cancel(): void { if (picking) result = {state:"cancelled"} }
    function choose(entry: var): bool {
        if (!shown || LockService.locked || busy || error || !entry) return false
        if (picking) {
            if ((pickerMode === "directory") !== entry.directory) return false
            if (!(pickerMode === "directory" && entry.path === directory) && !entries.some(row => row.path === entry.path && row.directory === entry.directory)) return false
            result = pickerMode === "files" ? {state:"selected", paths:[entry.path]} : {state:"selected", path:entry.path}; return true
        }
        if (entry.directory) { navigate(entry.path); return false }
        Quickshell.execDetached(["xdg-open", entry.path]); return true
    }
    function chooseMany(paths: var): bool {
        if (!picking || pickerMode !== "files" || !shown || LockService.locked || busy || error) return false
        const valid = Workspace.retain(entries.filter(e => !e.directory), paths)
        if (!valid.length || valid.length !== paths.length) return false
        result = {state:"selected", paths:valid}; return true
    }
    function chooseCurrent(): bool {
        return picking && pickerMode === "directory" && choose({directory:true,path:directory})
    }
    function activate(entry: var): bool {
        if (entry && entry.directory) { navigate(entry.path); return false }
        return choose(entry)
    }
    function status(id: string): var {
        if (!id) return {state:"unknown"}
        if (id === ticket) return result || {state:"pending"}
        return completed.find(row => row.ticket === id)?.result ?? {state:"unknown"}
    }
    function acknowledge(id: string): bool {
        if (!id || LockService.locked) return false
        if (id === ticket && result) { ticket = ""; result = null; pickerMode = ""; return true }
        const next = completed.filter(row => row.ticket !== id)
        if (next.length === completed.length) return false
        completed = next; return true
    }
    function clearClipboard(): void {
        if (!writable) return
        clipboard = []; operationMessage = ""
    }
    function stage(paths: var, action: string): void {
        if (!writable || !["copy","move"].includes(action)) return
        const captured = Workspace.operands(entries, paths)
        if (!captured || !captured.length) { operationMessage = "Select current files first"; return }
        clipboard = captured; clipboardAction = action
        operationMessage = clipboard.length ? `${clipboard.length} staged · ${action}` : ""
    }
    function operate(action: string, paths: var, name: string, expected = null): bool {
        if (!writable) return false
        const captured = action === "paste" ? clipboard : Workspace.operands(entries, paths)
        if (!captured || (expected !== null && !Workspace.sameOperands(captured, expected))) { operationMessage = "Selection changed; refresh and select again"; return false }
        const sources = captured.map(row => row.path)
        const identities = {}
        for (const row of captured) identities[row.path] = row.identity
        const kind = action === "paste" ? clipboardAction : action
        if (!["copy","move","trash","rename","mkdir","touch"].includes(kind)) return false
        if (!["mkdir","touch"].includes(kind) && !sources.length) return false
        const request = {action:kind, directory:directory, paths:sources, name:name, identities:identities}
        const payload = JSON.stringify(request)
        if (payload.length > 24000) { operationMessage = "Selection exceeds request limit"; return false }
        discardOperationResult = false; operationRequest = request; operationMessage = ""
        mutation.command = ["python3", Quickshell.shellPath("scripts/island_file_ops.py"), payload]
        mutation.running = true; return true
    }
    function completeOperation(data: var): void {
        const request = operationRequest
        if (!request) return
        operationRequest = null
        if (LockService.locked || discardOperationResult) { if (shown) refresh(); return }
        const done = Array.isArray(data.done) ? data.done : []
        if (request.action === "move") clipboard = clipboard.filter(p => !done.includes(p.path))
        const errors = Array.isArray(data.errors) ? data.errors : []
        operationMessage = `${done.length} completed` + (errors.length ? ` · ${errors.length} failed: ${errors[0].message}` : "")
        if (shown) refresh()
    }
    function launch(): void {
        if (!shown || !pending || worker.running || writing || LockService.locked) return
        pending = false; launched = generation; error = ""
        worker.command = ["python3", Quickshell.shellPath("scripts/island_files.py"), "--query=" + query, "--sort=" + (["name","modified","size"].includes(SettingsService.islandFilesSort) ? SettingsService.islandFilesSort : "name")]
            .concat(SettingsService.islandFilesHidden ? ["--hidden"] : []).concat(["--", directory])
        worker.running = true; deadline.restart()
    }
    readonly property Timer delay: Timer { interval: 100; onTriggered: root.launch() }
    readonly property Timer deadline: Timer {
        interval: 5000
        onTriggered: {
            if (!worker.running) return
            if (root.shown && root.launched === root.generation) { root.error = "Directory read timed out"; root.entries = []; root.count = 0; root.generation++ }
            worker.signal(15)
        }
    }
    readonly property Process worker: Process {
        stdout: StdioCollector {
            onStreamFinished: {
                if (!root.shown || root.launched !== root.generation || LockService.locked) return
                try {
                    const data = JSON.parse(text)
                    if (!data.ok) { root.error = String(data.message); root.entries = []; root.count = 0; return }
                    root.directory = data.path; root.parentDirectory = data.parent
                    if (root.historyTarget >= 0 && root.history[root.historyTarget] === data.path) root.cursor = root.historyTarget
                    else { const next = Workspace.visit(root.history, root.cursor, data.path); root.history = next.history; root.cursor = next.cursor }
                    root.historyTarget = -1
                    root.entries = data.entries; root.count = data.count
                } catch (_) { root.error = "Directory worker returned invalid data"; root.entries = []; root.count = 0 }
            }
        }
        onRunningChanged: if (!running) { root.deadline.stop(); if (root.pending) Qt.callLater(root.launch) }
    }
    readonly property Process mutation: Process {
        stdout: StdioCollector {
            onStreamFinished: {
                try { root.completeOperation(JSON.parse(text)) }
                catch (_) { root.completeOperation({done:[],errors:[{message:"Operation returned no valid result"}]}) }
            }
        }
        onRunningChanged: if (!running && root.pending) Qt.callLater(root.launch)
        onExited: code => {
            if (code !== 0) root.completeOperation({done:[],errors:[{message:"Operation worker exited: " + code}]})
        }
    }
    readonly property Connections prefs: Connections {
        target: SettingsService
        function onIslandFilesHiddenChanged(): void { root.refresh() }
        function onIslandFilesSortChanged(): void { root.refresh() }
    }
    readonly property Connections locking: Connections {
        target: LockService
        function onLockedChanged(): void {
            if (LockService.locked) { root.detach(); root.completed = []; root.ticket = ""; root.result = null; root.pickerMode = ""; root.directory = Quickshell.env("HOME"); root.query = ""; root.history = []; root.cursor = -1; root.historyTarget = -1; root.clipboard = []; root.operationMessage = ""; root.discardOperationResult = true }
        }
    }
}
