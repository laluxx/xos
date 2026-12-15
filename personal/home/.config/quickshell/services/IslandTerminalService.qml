pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io
import "../theme"
import "../components/TerminalFrame.js" as Frame
import "../components/TerminalSession.js" as Session

// Session ownership is independent of the island. Exactly one session may
// publish frames; lock clears all visible state before requesting PTY teardown.
Singleton {
    id: root
    property var sessions: []
    property var selected: null
    property var retiring: []
    property int serial: 0
    property bool shown: false
    property int columns: 80
    property int rows: 24
    readonly property int limit: Math.max(1, Math.min(6, SettingsService.islandTerminalSessions))
    readonly property bool canStart: !LockService.locked && sessions.length + retiring.length < limit
    readonly property bool running: selected?.running ?? false
    readonly property string state: selected?.state ?? "idle"
    readonly property string error: selected?.error ?? ""
    readonly property var lines: selected?.lines ?? []
    readonly property int cursorX: selected?.cursorX ?? 0
    readonly property int cursorY: selected?.cursorY ?? 0
    readonly property bool cursorVisible: selected?.cursorVisible ?? false
    readonly property int offset: selected?.offset ?? 0
    readonly property int history: selected?.history ?? 0
    property int requestSerial: 0
    property var historyRequest: null
    property var directoryRequest: null
    property string historyText: ""
    property string historyError: ""
    property bool historyTruncated: false
    property string directoryError: ""
    property string directoryGrant: ""
    readonly property bool historyPending: historyRequest !== null
    readonly property bool directoryPending: directoryRequest !== null
    readonly property bool canRequestDirectory: shown && !LockService.locked && selected?.state === "ready" && !directoryPending
    signal directoryReady(string directory)

    function rename(value: string): bool {
        const name=Session.name(value)
        if (LockService.locked || !selected || !name) return false
        selected.name=name
        return true
    }
    function clearHistoryView(): void {
        historyRequest=null; historyDeadline.stop()
        historyText=""; historyError=""; historyTruncated=false
    }
    function revokeDirectory(): void {
        directoryRequest=null; directoryDeadline.stop(); directoryGrant=""; directoryError=""
    }
    function invalidateVisit(): void { clearHistoryView(); revokeDirectory() }
    function requestHistory(): bool {
        if (!shown || LockService.locked || !selected || historyPending) return false
        historyError=""
        if (selected.state === "closed") {
            // A reaped PTY has no history worker. Be explicit about the
            // retained final viewport rather than claiming full scrollback.
            historyText=Session.visibleText(selected.lines)
            historyTruncated=true; historyError=""
            return true
        }
        if (selected.state !== "ready") return false
        historyRequest=Session.ticket(requestSerial,selected.number); requestSerial=historyRequest.id
        selected.send({kind:"history",request:requestSerial}); historyDeadline.restart()
        return true
    }
    function requestDirectory(): bool {
        if (!canRequestDirectory) return false
        revokeDirectory()
        directoryRequest=Session.ticket(requestSerial,selected.number); requestSerial=directoryRequest.id
        selected.send({kind:"cwd",request:requestSerial}); directoryDeadline.restart()
        return true
    }
    // The contextual dispatcher consumes a one-use capability, synchronously
    // during directoryReady. Cached paths alone cannot authorize navigation.
    function takeDirectory(value: string): bool {
        const valid=shown && !LockService.locked && selected?.state === "ready" && directoryGrant !== "" && value===directoryGrant
        directoryGrant=""
        return valid
    }
    function acceptReply(session: var, value: var): void {
        if (session !== selected) return
        if (value.kind === "history" && Session.matches(historyRequest,session.number,value,shown,LockService.locked)) {
            historyRequest=null; historyDeadline.stop()
            if (!Session.transcript(value)) { historyError=Tr.t("Invalid scrollback response"); return }
            historyText=value.text; historyTruncated=value.truncated; historyError=""
        } else if (value.kind === "cwd" && Session.matches(directoryRequest,session.number,value,shown,LockService.locked)) {
            directoryRequest=null; directoryDeadline.stop()
            if (!Session.directory(value.directory) || value.error) {
                session.cwd=""; session.cwdStatus="unavailable"; directoryError=Tr.t("Current shell directory is unavailable")
                return
            }
            session.cwd=value.directory; session.cwdStatus="verified"; directoryGrant=value.directory
            directoryReady(value.directory)
            directoryGrant=""
        }
    }
    readonly property Timer historyDeadline: Timer {
        interval: 3000
        onTriggered: { root.historyRequest=null; root.historyError=Tr.t("Scrollback request timed out") }
    }
    readonly property Timer directoryDeadline: Timer {
        interval: 3000
        onTriggered: { root.directoryRequest=null; root.directoryError=Tr.t("Directory request timed out") }
    }

    function sync(): void {
        for (const session of sessions) session.setVisible(shown && session === selected && !LockService.locked)
        selected?.resize(columns, rows)
    }
    function select(session: var): void {
        if (LockService.locked || sessions.indexOf(session) < 0 || selected === session) return
        invalidateVisit(); selected = session; sync()
    }
    function step(direction: int): void {
        if (sessions.length < 2) return
        select(sessions[(sessions.indexOf(selected) + direction + sessions.length) % sessions.length])
    }
    function start(directory: string): bool {
        if (!canStart || (directory !== "" && (!directory.startsWith("/") || directory.length > 4096 || directory.includes("\0")))) return false
        const session = factory.createObject(root, {number: ++serial, directory: directory, name: Tr.t("Session %1").arg(serial)})
        if (!session) return false
        invalidateVisit(); sessions = [...sessions, session]; selected = session
        session.launch(columns, rows); sync(); return true
    }
    function size(cols: int, count: int): void {
        columns = Math.max(10, Math.min(180, cols)); rows = Math.max(4, Math.min(60, count))
        selected?.resize(columns, rows)
    }
    function input(text: string): void {
        if (shown && !LockService.locked && text.length <= 16384 && selected?.state === "ready")
            selected.send({kind:"input", text:text})
    }
    function scroll(amount: int): void {
        if (shown && !LockService.locked && selected?.state === "ready") selected.send({kind:"scroll",amount:amount})
    }
    function attach(): void {
        shown = true
        if (sessions.length === 0) start("")
        sync()
    }
    function detach(): void {
        shown = false; invalidateVisit(); sync()
        if (!SettingsService.islandTerminalKeep) stopAll()
    }
    function stop(): void {
        if (!selected) return
        invalidateVisit()
        const old = selected, index = sessions.indexOf(old)
        sessions = sessions.filter(item => item !== old)
        selected = sessions[Math.min(index, sessions.length - 1)] || null
        retire(old); sync()
    }
    function stopAll(): void {
        invalidateVisit()
        const old = sessions; selected = null; sessions = []
        for (const session of old) retire(session)
    }
    function retire(session: var): void {
        retiring = [...retiring, session]; session.dispose()
    }
    function released(session: var): void {
        retiring = retiring.filter(item => item !== session); session.destroy()
    }
    readonly property Component factory: Component {
        QtObject {
            id: session
            required property int number
            property string directory: ""
            property string name: ""
            property string cwd: ""
            property string cwdStatus: "unknown"
            property string state: "starting"
            property string error: ""
            property var lines: []
            property int cursorX: 0
            property int cursorY: 0
            property bool cursorVisible: false
            property int offset: 0
            property int history: 0
            property int sequence: 0
            // The worker starts visible. Synchronization must send an initial
            // hide when a contextual action creates a session offscreen.
            property bool publishing: true
            property bool disposing: false
            property int cols: 80
            property int count: 24
            readonly property bool running: worker.running
            function launch(c: int, r: int): void {
                cols = c; count = r
                worker.command = ["python3", Quickshell.shellPath("scripts/island_terminal.py"),
                    "--columns", String(c), "--rows", String(r), "--cwd=" + directory,
                    "--rate", String(SettingsService.islandTerminalRate), "--history", String(SettingsService.islandTerminalHistory)]
                worker.running = true
            }
            function send(event: var): void { if (worker.running) worker.write(JSON.stringify(event) + "\n") }
            function setVisible(value: bool): void {
                if (publishing === value) return
                publishing = value; send({kind:"visible",value:value})
            }
            function resize(c: int, r: int): void {
                if (cols === c && count === r) return
                cols = c; count = r; send({kind:"resize",columns:c,rows:r})
            }
            function dispose(): void {
                disposing = true; lines = []; cursorVisible = false; error = ""; cwd=""; name=""
                if (!worker.running) { root.released(session); return }
                send({kind:"stop"}); deadline.start()
            }
            function accept(line: string): void {
                if (disposing || LockService.locked) return
                try {
                    const v = JSON.parse(line)
                    if (v.kind === "ready") {
                        state = "ready"; send({kind:"visible",value:publishing}); send({kind:"resize",columns:cols,rows:count})
                    } else if (v.kind === "screen" && publishing) {
                        const next = Frame.apply(lines, sequence, v)
                        if (next === null) { send({kind:"resync"}); return }
                        lines = next; sequence = v.sequence; cursorX = v.cursorX; cursorY = v.cursorY
                        cursorVisible = v.cursorVisible; offset = v.offset; history = v.history
                    } else if (v.kind === "history" || v.kind === "cwd") { root.acceptReply(session,v) }
                    else if (v.kind === "error") { error = String(v.message); state = "error" }
                    else if (v.kind === "closed") { state = "closed"; cursorVisible = false }
                } catch (e) { console.warn("Terminal protocol:", e) }
            }
            readonly property Timer deadline: Timer {
                interval: 1200
                onTriggered: if (worker.running) worker.signal(15)
            }
            readonly property Process worker: Process {
                stdinEnabled: true
                stdout: SplitParser { onRead: line => session.accept(line) }
                onExited: {
                    session.deadline.stop()
                    if (session.disposing) root.released(session)
                    else if (session.state !== "error") { session.state = "closed"; session.cursorVisible = false }
                    if (root.selected === session) {
                        if (root.historyPending) { root.historyRequest=null; root.historyDeadline.stop(); root.historyError=Tr.t("Session ended before scrollback arrived") }
                        if (root.directoryPending) { root.revokeDirectory(); root.directoryError=Tr.t("Session ended before directory arrived") }
                    }
                }
            }
        }
    }
    readonly property Connections preferences: Connections {
        target: SettingsService
        function onIslandTerminalRateChanged(): void { for (const s of root.sessions) s.send({kind:"rate",value:SettingsService.islandTerminalRate}) }
        function onIslandTerminalKeepChanged(): void { if (!root.shown && !SettingsService.islandTerminalKeep) root.stopAll() }
    }
    readonly property Connections locking: Connections {
        target: LockService
        function onLockedChanged(): void { if (LockService.locked) root.stopAll() }
    }
}
