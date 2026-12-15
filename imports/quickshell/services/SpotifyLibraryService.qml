pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io
import "../components/SpotifyTrack.js" as Track

// No recurring polls or worker at startup. A visible media control owns
// demand; a mutation retains its captured URI even if playback changes.
Singleton {
    id: root
    readonly property bool supported: !LockService.locked && MediaService.active !== null && MediaService.spotifyPlayers.indexOf(MediaService.active) >= 0
    readonly property string uri: supported ? Track.uri(MediaService.active.metadata) : ""
    readonly property string identity: uri ? String(MediaService.active.dbusName) + ":" + String(MediaService.active.uniqueId) + ":" + uri : ""
    property int watchers: 0
    property string requested: ""
    property string requestedIdentity: ""
    property string resolved: ""
    property string status: "unknown"
    property string error: ""
    property string response: ""
    readonly property bool busy: requested !== ""
    readonly property bool known: resolved === identity && (status === "saved" || status === "unsaved")
    readonly property bool saved: known && status === "saved"
    property bool blocked: false
    function subscribe(): void {
        watchers++
        if (watchers === 1) { blocked = false; resolved = ""; debounce.restart() }
    }
    function release(): void {
        watchers = Math.max(0,watchers-1)
        if (!watchers) debounce.stop()
    }
    onIdentityChanged: {
        resolved = ""
        error = ""
        status = "unknown"
        if (watchers && !blocked) debounce.restart()
    }
    function start(action: string): void {
        if (!uri || busy || worker.running || !watchers || LockService.locked) return
        requested = uri
        requestedIdentity = identity
        response = ""
        error = ""
        status = "pending"
        worker.command = ["python3", Quickshell.shellPath("scripts/spotify_library.py"),action,requested]
        worker.running = true
    }
    function activate(): void {
        if (busy || !uri) return
        blocked = false
        start(known ? (saved ? "remove" : "save") : "check")
    }
    function complete(): void {
        if (!requested) return
        let result = null
        try { result = JSON.parse(response) } catch (_) {}
        const same = requested === uri && requestedIdentity === identity
        requested = ""
        if (same) {
            if (result?.ok === true && typeof result.saved === "boolean") {
                resolved = identity
                status = result.saved ? "saved" : "unsaved"
                error = ""
            } else {
                resolved = ""
                status = "error"
                error = result?.error || "Spotify request failed"
                blocked = true
            }
        } else if (watchers && uri) debounce.restart()
    }
    readonly property Timer debounce: Timer {
        interval: 180
        onTriggered: if (!root.blocked && !root.known) root.start("check")
    }
    readonly property Timer timeout: Timer {
        interval: 25000
        running: root.busy
        onTriggered: {
            root.response = JSON.stringify({ok:false,error:"Spotify request timed out; check status before retrying"})
            worker.running = false
            root.complete()
        }
    }
    readonly property Process worker: Process {
        stdout: StdioCollector { onStreamFinished: root.response = text }
        onExited: Qt.callLater(root.complete)
    }
}
