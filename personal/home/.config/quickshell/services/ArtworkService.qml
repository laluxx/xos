pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io
import "../theme"
import "../components/ArtworkPalette.js" as Policy
import "../desktop/SpectrumPolicy.js" as Spectrum

// One bounded worker and session-only histogram cache, shared across screens.
// The wallpaper remains independently loadable even when extraction fails.
QtObject {
    id: root
    readonly property var options: Spectrum.normalise(SettingsService.perimeterSpectrum)
    readonly property bool enabled: !LockService.locked && !SettingsService.gameMode
        && (options.palette === "artwork" || options.artworkTint > 0 || options.artworkMediaAccent || options.artworkShellAccent)
    readonly property string wanted: enabled ? MediaService.spotifyArtUrl : ""
    property var cache: []
    property string job: ""
    property bool completed: false
    property bool cancelled: false
    property string result: ""
    readonly property var currentRecord: Policy.find(cache, wanted)
    readonly property string status: wanted === "" ? "idle" : currentRecord
        ? (currentRecord.rows.length > 0 ? "ready" : "fallback") : "pending"
    function rgb(c: color): var { return [c.r,c.g,c.b] }
    function colorOf(v: var): color { return Qt.rgba(v[0],v[1],v[2],1) }
    function blend(a: color, b: color, progress: real): color {
        return colorOf(Policy.mix(rgb(a),rgb(b),progress))
    }
    function inks(url: string): var {
        const fallback = [rgb(Theme.baseAccent),rgb(Theme.baseAccentHover)]
        const record = enabled && url !== "" ? Policy.find(cache,url) : null
        return Policy.select(record?.rows ?? [],fallback,rgb(Theme.island),
            options.artworkMix/100, options.artworkVividness/100).map(v=>colorOf(v))
    }
    // Retain the last committed color while the next extraction is pending.
    // Stop/disconnect clears it immediately; stale workers cannot publish it.
    property string presentedUrl: ""
    function commit(): void {
        presentedUrl = Policy.committed(cache,wanted,presentedUrl)
    }
    onCurrentRecordChanged: commit()
    readonly property var currentInks: inks(presentedUrl)
    readonly property bool shellAccentReady: enabled && options.artworkShellAccent && options.artworkMix > 0
        && (Policy.find(cache,presentedUrl)?.rows?.length ?? 0) > 0
    function syncShell(): void {
        if (completed) Theme.setArtworkAccent(shellAccentReady,currentInks[0],currentInks[1])
    }
    onCurrentInksChanged: syncShell()
    onShellAccentReadyChanged: syncShell()
    function retry(): void {
        if (wanted === "" || job !== "" || status !== "fallback") return
        cache = cache.filter(x => x.url !== wanted)
        debounce.restart()
    }
    property color primary: currentInks[0]
    property color secondary: currentInks[1]
    Behavior on primary { MotionColor { motionRole: "feedback" } }
    Behavior on secondary { MotionColor { motionRole: "feedback" } }

    onWantedChanged: {
        commit()
        if (completed) debounce.restart()
    }
    Component.onCompleted: { completed = true; commit(); syncShell(); debounce.restart() }
    readonly property Timer debounce: Timer {
        interval: 150
        onTriggered: root.pump()
    }
    onEnabledChanged: if (!enabled && job !== "") { cancelled = true; worker.running = false }
    function pump(): void {
        const next = Policy.nextJob(cache,wanted,job !== "")
        if (next === "") return
        job = next
        cancelled = false
        result = ""
        worker.command = ["python3", Quickshell.shellPath("scripts/artwork_palette.py"), job]
        worker.running = true
    }
    function finish(): void {
        if (job === "") return
        let rows = []
        try {
            const decoded = JSON.parse(result)
            if (decoded.ok && Array.isArray(decoded.colors))
                rows = decoded.colors.filter(x=>Policy.histogram([x]).length === 1).slice(0,12)
        } catch (error) { /* Theme fallback on malformed or missing output. */ }
        // Stale completions must never become the current track's palette.
        if (enabled && !cancelled) cache = Policy.put(cache,job,rows)
        job = ""
        result = ""
        debounce.restart()
    }
    readonly property Process worker: Process {
        stdout: StdioCollector { onStreamFinished: root.result = text }
        onExited: Qt.callLater(root.finish)
    }
}
