// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   C A V A   S E R V I C E                                                │
// │   audio spectrum from cava                                               │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

pragma Singleton

import QtQuick
import Quickshell
import Quickshell.Io
import "../desktop/SpectrumPolicy.js" as Spectrum
import "../desktop/SpectrumDiagnostics.js" as Diagnostics
import "../desktop/AudioDynamics.js" as Dynamics

// Audio spectrum of the output stream, from cava. Runs only while something
// is subscribed.
Singleton {
    id: root

    // Lows first, as cava sends them. The edges draw every band.
    readonly property int bandCount: 64
    property var bands: new Array(root.bandCount).fill(0)

    // The highest each band has been lately, falling `peakFall` a frame: about
    // a second from the top, so a peak is down before cava goes to sleep.
    readonly property real peakFall: 0.035
    property var peaks: new Array(root.bandCount).fill(0)

    // The island's eight: four groups of bands, mirrored so the lows meet in
    // the middle.
    readonly property int barCount: 8
    readonly property var values: {
        const half = root.barCount / 2
        const size = root.bandCount / half
        const groups = []
        for (let group = 0; group < half; group++) {
            let total = 0
            for (let index = 0; index < size; index++)
                total += root.bands[group * size + index]
            groups.push(total / size)
        }
        return groups.slice().reverse().concat(groups)
    }

    property int watchers: 0
    property int perimeterWatchers: 0
    readonly property int legacyWatchers: Math.max(0, root.watchers - root.perimeterWatchers)
    readonly property var perimeterOptions: Spectrum.normalise(SettingsService.perimeterSpectrum)
    property var perimeterBands: Spectrum.zero()
    property var perimeterPeaks: Spectrum.zero()
    property var presentation: Spectrum.settled()
    // Publish independently of scheduler bookkeeping. A skipped frame must
    // not invalidate shader bindings just because its elapsed time changed.
    property var publishedFrame: Spectrum.frame(Spectrum.zero(), Spectrum.zero(), false)
    readonly property var displayBands: root.publishedFrame.bands
    readonly property var displayPeaks: root.publishedFrame.peaks
    property var contourBands: Spectrum.zero()
    property double lastContourPublication: 0
    function publishContour(finalFrame: bool): void {
        const now = Date.now()
        if (root.contourBands === root.displayBands) return
        if (!Spectrum.publishContour(root.lastContourPublication || null,now,root.perimeterOptions.contourRate,finalFrame)) return
        root.contourBands = root.displayBands
        root.lastContourPublication = now
    }
    readonly property bool perimeterAudible: root.publishedFrame.audible || root.presentation.target.audible
    readonly property bool presentationMotion: SettingsService.motionScale > 0
    readonly property string presentationKey: JSON.stringify([root.perimeterOptions.renderRate,
        root.perimeterOptions.interpolation, root.perimeterOptions.blendTime,
        Spectrum.tracksPeaks(root.perimeterOptions), root.presentationMotion])
    property double lastFrame: 0
    property var audioDynamics: Dynamics.create()

    // Mutable counters deliberately do not invalidate QML bindings on every
    // audio or animation frame. IPC takes a detached snapshot on demand.
    readonly property var diagnostics: Diagnostics.create()
    readonly property double diagnosticsEpoch: Date.now()
    function statusSnapshot(): var {
        return Object.assign({epoch: root.diagnosticsEpoch}, Diagnostics.summary(root.diagnostics, Date.now()))
    }
    function registerPerimeter(report: var): int {
        const token = Diagnostics.register(root.diagnostics, report)
        root.subscribe(true)
        return token
    }
    function updatePerimeterReport(token: int, report: var): void {
        Diagnostics.update(root.diagnostics, token, report)
    }
    function unregisterPerimeter(token: int): void {
        if (!Object.prototype.hasOwnProperty.call(root.diagnostics.surfaces, token)) return
        Diagnostics.remove(root.diagnostics, token)
        root.release(true)
    }

    // Qt's animation clock (seconds), not a second polling Timer. The
    // driver stops when the final frame is published or the last consumer
    // leaves. Rate caps limit data publication, not compositor refresh.
    readonly property FrameAnimation presenter: FrameAnimation {
        running: root.active && root.perimeterWatchers > 0 && root.presentation.pending
        onTriggered: {
            Diagnostics.observeClock(root.diagnostics, frameTime * 1000)
            const before = root.publishedFrame
            root.commitPresentation(Spectrum.advance(root.presentation,
                frameTime * 1000, root.perimeterOptions, root.presentationMotion))
            if (before !== root.publishedFrame)
                Diagnostics.count(root.diagnostics, "clockPublications")
        }
    }
    onPresentationKeyChanged: {
        if (root.presentation && root.publishedFrame && root.perimeterBands && root.perimeterPeaks)
            root.commitPresentation(Spectrum.reconfigure(root.presentation, Spectrum.frame(root.perimeterBands,
                root.perimeterPeaks, Spectrum.tracksPeaks(root.perimeterOptions)), root.perimeterOptions, root.presentationMotion))
    }

    function commitPresentation(next: var): void {
        if (next === root.presentation) return
        if (!Spectrum.sameFrame(root.publishedFrame, next.shown)) {
            root.publishedFrame = next.shown
            Diagnostics.count(root.diagnostics, "publications")
        }
        root.presentation = next
        root.publishContour(!next.pending)
    }

    // Cava sleeps after silence. Only run a tail clock when frames stop
    // arriving and an envelope remains. No continuous animation while idle.
    readonly property Timer stale: Timer {
        interval: 120
        onTriggered: {
            if (root.perimeterWatchers > 0 && root.perimeterHasTail())
                root.tail.start()
            else root.clearPerimeter()
        }
    }
    readonly property Timer tail: Timer {
        interval: 33
        repeat: true
        onTriggered: {
            Diagnostics.count(root.diagnostics, "tailTicks")
            const now = Date.now()
            root.applyEnvelope(Spectrum.zero(), root.lastFrame ? now - root.lastFrame : interval, false)
            root.lastFrame = now
            if (!root.perimeterHasTail()) root.clearPerimeter()
        }
    }
    function perimeterHasTail(): bool {
        return root.perimeterBands.some(v => v > 0) || (Spectrum.tracksPeaks(root.perimeterOptions) && root.perimeterPeaks.some(v => v > 0))
    }
    function clearPerimeter(): void {
        root.stale?.stop()
        root.tail?.stop()
        root.lastFrame = 0
        root.audioDynamics = Dynamics.create()
        if (root.perimeterBands.some(v => v !== 0)) root.perimeterBands = Spectrum.zero()
        if (root.perimeterPeaks.some(v => v !== 0)) root.perimeterPeaks = Spectrum.zero()
        if (root.presentation.pending || root.presentation.shown.bands.some(v => v !== 0)
                || root.presentation.shown.peaks.some(v => v !== 0))
            root.commitPresentation(Spectrum.settled())
    }
    function applyEnvelope(frame: var, elapsed: real, sourceFrame = true): void {
        const shaped = Dynamics.advance(root.audioDynamics, frame, root.perimeterOptions, elapsed, sourceFrame)
        root.audioDynamics = shaped.state
        const next = Spectrum.response(shaped.bands, root.perimeterBands, root.perimeterPeaks,
            root.perimeterOptions, elapsed)
        if (!next.bands.every((v, i) => v === root.perimeterBands[i])) root.perimeterBands = next.bands
        if (!next.peaks.every((v, i) => v === root.perimeterPeaks[i])) root.perimeterPeaks = next.peaks
        const target = Spectrum.frame(root.perimeterBands, root.perimeterPeaks, Spectrum.tracksPeaks(root.perimeterOptions))
        const updated = Spectrum.retarget(root.presentation, target, root.perimeterOptions, root.presentationMotion)
        root.commitPresentation(updated)
    }
    function updatePerimeter(frame: var): void {
        if (root.perimeterWatchers === 0 || !root.active) return
        const now = Date.now()
        root.applyEnvelope(frame, !root.lastFrame ? 1000 / 30 : now - root.lastFrame)
        root.lastFrame = now
        root.tail.stop()
        root.stale.restart()
    }

    // Kept running a moment after the last watcher leaves, so a spectrum
    // that is rebuilt does not restart cava. Game mode stops it at once.
    // Stopped, the bars fall flat rather than freeze.
    readonly property bool active: (root.watchers > 0 || root.linger.running) && !SettingsService.gameMode

    readonly property Timer linger: Timer {
        interval: 2000
    }

    onActiveChanged: {
        if (!root.active) {
            root.linger.stop()
            root.clearPerimeter()
            root.bands = new Array(root.bandCount).fill(0)
            root.peaks = new Array(root.bandCount).fill(0)
        }
    }

    // Mean of the bars as a single level, for the player's ring chip. Raised
    // to 0.55 because cava reports linear amplitude and loudness is perceived
    // roughly logarithmically.
    readonly property real level: {
        if (root.values.length === 0)
            return 0
        let total = 0
        for (const value of root.values)
            total += Math.max(0, value)
        return Math.pow(total / root.values.length, 0.55)
    }

    readonly property Process process: Process {
        command: ["cava", "-p", Quickshell.shellPath("scripts/cava.conf")]
        running: root.active

        stdout: SplitParser {
            splitMarker: "\n"
            onRead: line => root.parse(line)
        }
    }

    function parse(line: string): void {
        // A queued stdout callback can arrive after game mode or shutdown.
        if (!root.active) {
            Diagnostics.count(root.diagnostics, "inactiveFrames")
            return
        }
        const next = Spectrum.parseFrame(line)
        if (!next) {
            Diagnostics.count(root.diagnostics, "invalidFrames")
            return
        }
        Diagnostics.count(root.diagnostics, "sourceFrames")
        root.diagnostics.lastSource = Date.now()
        root.updatePerimeter(next)
        if (root.legacyWatchers === 0) return
        const fallen = next.map((value, index) =>
            Math.max(value, root.peaks[index] - root.peakFall, 0))
        // Silence is the same line thirty times a second; once the peaks are
        // down, nothing downstream needs to hear it again.
        if (next.every((value, index) => value === root.bands[index])
                && fallen.every((value, index) => value === root.peaks[index]))
            return
        root.bands = next
        root.peaks = fallen
    }

    function subscribe(perimeter = false): void {
        if (perimeter) root.perimeterWatchers += 1
        root.watchers += 1
        root.linger.stop()
    }

    function release(perimeter = false): void {
        if (root.watchers <= 0 || (perimeter && root.perimeterWatchers <= 0)
                || (!perimeter && root.legacyWatchers <= 0)) return
        if (root.watchers === 1 && !SettingsService.gameMode) root.linger.restart()
        if (perimeter) {
            root.perimeterWatchers = Math.max(0, root.perimeterWatchers - 1)
            if (root.perimeterWatchers === 0) root.clearPerimeter()
        }
        root.watchers = Math.max(0, root.watchers - 1)
        if (root.legacyWatchers === 0) {
            if (root.bands.some(v => v !== 0)) root.bands = Spectrum.zero()
            if (root.peaks.some(v => v !== 0)) root.peaks = Spectrum.zero()
        }
    }
}
