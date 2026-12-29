// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   L A U N C H E R   P A N E L                                            │
// │   launcher · apps, calculator, windows, timer, clipboard, emoji          │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import "../../components/Keymap.js" as Keymap
import "../../components/LauncherNavigation.js" as Navigation
import "../../components/UniversalSearch.js" as Universal
import "../../components/LauncherPreview.js" as Preview
import "../../components/LauncherMetrics.js" as Metrics
import "../../components/SpatialNavigation.js" as Spatial
import "../../components/LauncherContext.js" as Context
import "../../components/SurfaceActions.js" as SurfaceActions
import "../../components/SessionConfirmation.js" as Confirmation
import QtQuick
import QtQuick.Layouts
import Quickshell
import Quickshell.Widgets

import "../../theme"
import "../../services"
import "../../components"

// Application launcher. The first character picks the mode: arithmetic, open
// windows, a countdown, the clipboard history, emoji, or the shell's own
// actions.
ColumnLayout {
    id: root

    // The query lives in the service: with `launcherFits` on, the panel's
    // height depends on it, and the island needs that before the panel exists.
    readonly property var results: LauncherService.results
    readonly property var mode: LauncherService.modeFor(LauncherService.query)

    // Emoji are a grid of glyphs; every other mode is a list of rows.
    readonly property color modeInk: Theme.launcherResultInk(root.mode.id, "", "")
    readonly property bool grid: root.mode.id === "emoji"
    readonly property var view: root.grid ? emojiGrid : resultList
    readonly property var selectedEntry: root.view ? (root.results[root.view.currentIndex] ?? null) : null
    readonly property string selectedPinTarget: Navigation.pinTarget(root.selectedEntry)
    readonly property bool selectedPinned: DockService.isPinned(root.selectedPinTarget)
    readonly property int visibleEmojiColumns: Math.max(1, Math.floor(emojiGrid.width / LauncherService.emojiCell))

    // Loaded here rather than from the search, which runs inside a binding.
    onModeChanged: {
        if (root.mode.id === "emoji")
            EmojiService.load()
    }

    signal closed()
    // `>` lists panels as rows; picking one hands the island over.
    signal panelRequested(string panel)
    signal contextPanelRequested(string panel, var context)
    readonly property bool entryFocused: searchField.activeFocus
    function navigationFocusKey(): string { return "search" }
    // Desk commands are safe to reconstruct locally. App/clipboard searches
    // and arbitrary universal queries are intentionally not retained.
    function navigationContext(): var { return root.mode.id === "desk" ? {query:LauncherService.query} : {} }
    function focusEntry(): void {
        if (root.helpOpen && keyGuide.item) keyGuide.item.focusGuide()
        else searchField.forceActiveFocus(Qt.ShortcutFocusReason)
    }
    function restoreNavigationFocus(key: string): void { root.focusEntry() }
    signal settingsRequested()
    signal settingRequested(string settingId)

    // Context mode shares the launcher surface and search focus. No second
    // Wayland popup or exclusive keyboard grab is needed.
    property string contextKey: ""
    property string contextQuery: ""
    property int contextIndex: 0
    property string contextActionId: ""
    property bool contextReady: false
    property string contextMediaKey: ""
    property string contextMoveAddress: ""
    property string contextArmed: ""
    property double contextArmedAt: 0
    readonly property bool contextActive: contextKey !== ""
    readonly property var contextTarget: Context.resolve(root.results, contextKey)
    readonly property var contextRows: Context.actions(contextTarget,
        DockService.isPinned(Navigation.pinTarget(contextTarget)))
    readonly property bool contextAvailable: Context.actions(selectedEntry, selectedPinned).length > 0

    readonly property bool helpOpen: LauncherService.helpOpen
    readonly property var keyRows: Keymap.layout(root.contextActive ? "context" : "launcher", {
        count: root.contextRows.length, context: root.contextAvailable, pin: root.selectedPinTarget !== "",
        universal: LauncherService.universalMode, clipboard: SettingsService.clipboardHistory,
        preview: !root.grid, directAnnotation: true
    })
    function switchMode(modeId: string): void {
        if (LauncherService.inMode(modeId)) { root.focusEntry(); return }
        if (modeId === "clipboard" && !SettingsService.clipboardHistory) return
        LauncherService.query = LauncherService.queryForMode(modeId)
            + (modeId === "universal" && (root.mode.id === "apps" || LauncherService.universalRequest.source === "apps") ? (root.mode.id === "apps" ? LauncherService.termFor(LauncherService.query) : LauncherService.universalRequest.term) : "")
        root.focusEntry()
    }
    function togglePreview(): void {
        LauncherService.previewOverride = LauncherService.previewRequested ? 0 : 1
        searchField.forceActiveFocus()
    }

    // The catalogue remains authoritative. Only the selected row is enriched;
    // neither scrolling nor typing creates a capture or an external process.
    function settingReading(id: string): string {
        const onOff = value => Tr.t(value ? "Enabled" : "Off")
        const percent = value => Math.round(value) + "%"
        switch (id) {
        case "island-content-slide": return onOff(SettingsService.islandContentSlide)
        case "terminal-cursor": return SettingsService.islandTerminalCursor
        case "reader-log-size": return SettingsService.islandReaderLogSize + " px"
        case "reader-follow-tail": return onOff(SettingsService.islandReaderFollowTail)
        case "island-navigation-history": return String(SettingsService.islandNavigationHistory)
        case "island-restore-focus": return onOff(SettingsService.islandRestoreFocus)
        case "island-context-actions": return onOff(SettingsService.islandContextActions)
        case "music-wallpaper": return onOff(SettingsService.musicWallpaper)
        case "music-blur": return percent(SettingsService.musicWallpaperBlur * 100)
        case "music-saturation": return percent((1 + SettingsService.musicWallpaperSaturation) * 100)
        case "music-brightness": return percent((1 + SettingsService.musicWallpaperBrightness) * 100)
        case "music-zoom": return percent(SettingsService.musicWallpaperZoom * 100)
        case "music-quality": return SettingsService.musicWallpaperQuality
        case "music-transition": return SettingsService.musicWallpaperDuration + " ms"
        case "shell-rounding": return percent(SettingsService.roundingScale)
        case "shell-spacing": return percent(SettingsService.spacingScale)
        case "shell-padding": return percent(SettingsService.paddingScale)
        case "shell-type-size": return percent(SettingsService.typeScale)
        case "shell-motion-duration": return percent(SettingsService.motionScale)
        case "shell-motion-preset": return SettingsService.motionCurve
        case "workspace-trail": return onOff(SettingsService.workspaceTrail)
        case "workspace-apps": return onOff(SettingsService.workspaceApps)
        case "workspace-groups": return onOff(SettingsService.workspaceGrouped)
        case "workspace-sliding": return onOff(SettingsService.workspaceSlidingIndicator)
        case "workspace-wheel": return onOff(SettingsService.workspaceWheel)
        case "dock-magnify": return onOff(SettingsService.dockMagnify)
        case "launcher-order": return SettingsService.launcherOrder
        case "launcher-results": return String(SettingsService.launcherResults)
        case "launcher-fit": return onOff(SettingsService.launcherFits)
        case "launcher-scrollbar": return onOff(SettingsService.launcherScrollbarAlways)
        case "launcher-universal-limit": return String(SettingsService.launcherUniversalLimit)
        case "launcher-preview-mode": return SettingsService.launcherPreviewMode
        case "launcher-preview-width": return SettingsService.launcherPreviewWidth + " px"
        case "launcher-annotations": return onOff(SettingsService.launcherAnnotations)
        case "launcher-width": return SettingsService.launcherWidth + " px"
        case "launcher-density": return SettingsService.launcherDensity
        case "launcher-keep-recent": return onOff(SettingsService.launcherKeepRecent)
        case "visualizer-profiles": return SettingsService.visualizerProfileLabel
        case "visualizer-audioadaptive": return onOff(CavaService.perimeterOptions.audioAdaptive)
        case "visualizer-audiofocus": return CavaService.perimeterOptions.audioFocus
        case "visualizer-audiotarget": return String(CavaService.perimeterOptions.audioTarget) + "%"
        case "visualizer-audioadapttime": return String(CavaService.perimeterOptions.audioAdaptTime) + " ms"
        case "visualizer-audiomaxgain": return String(CavaService.perimeterOptions.audioMaxGain) + "%"
        case "visualizer-audiotransient": return String(CavaService.perimeterOptions.audioTransient) + "%"
        case "visualizer-audiothreshold": return String(CavaService.perimeterOptions.audioThreshold) + "%"
        case "visualizer-audiodecay": return String(CavaService.perimeterOptions.audioDecay) + " ms"
        case "visualizer-audioremap": return String(CavaService.perimeterOptions.audioRemap) + "%"
        case "visualizer-contourbackend": return String(CavaService.perimeterOptions.contourBackend)
        case "visualizer-contourinnerreach": return String(CavaService.perimeterOptions.contourInnerReach) + "%"
        case "visualizer-contourfillopacity": return String(CavaService.perimeterOptions.contourFillOpacity) + "%"
        case "visualizer-contourhalostrength": return String(CavaService.perimeterOptions.contourHaloStrength) + "%"
        case "visualizer-contourhalowidth": return String(CavaService.perimeterOptions.contourHaloWidth) + " px"
        case "visualizer-contourcolormix": return String(CavaService.perimeterOptions.contourColorMix) + "%"
        case "visualizer-contourfloor": return String(CavaService.perimeterOptions.contourFloor) + "%"
        case "visualizer-contourrate": return CavaService.perimeterOptions.contourRate
        case "visualizer-composition": return String(CavaService.perimeterOptions.composition)
        case "visualizer-contourstyle": return String(CavaService.perimeterOptions.contourStyle)
        case "visualizer-contourcolor": return String(CavaService.perimeterOptions.contourColor)
        case "visualizer-contourmapping": return String(CavaService.perimeterOptions.contourMapping)
        case "visualizer-contourradius": return String(CavaService.perimeterOptions.contourRadius) + " px"
        case "visualizer-contourdepth": return String(CavaService.perimeterOptions.contourDepth) + " px"
        case "visualizer-contourwidth": return String(CavaService.perimeterOptions.contourWidth) + " px"
        case "visualizer-contouropacity": return String(CavaService.perimeterOptions.contourOpacity) + "%"
        case "visualizer-contourdetail": return String(CavaService.perimeterOptions.contourDetail)
        case "visualizer-contourphase": return String(CavaService.perimeterOptions.contourPhase) + "%"
        case "visualizer-contoursmoothing": return String(CavaService.perimeterOptions.contourSmoothing) + "%"
        case "visualizer-studio":
        case "visualizer-studioedge":
        case "visualizer-studiomonitor": return String(SettingsService.spectrumOverrides?.length ?? 0) + " overrides"
        case "visualizer-studiopresets": return String(SettingsService.spectrumPresets?.length ?? 0) + " / 16"
        case "visualizer-studioimport": return "JSON · schema 1"
        case "visualizer-artworkmix": return percent(CavaService.perimeterOptions.artworkMix)
        case "visualizer-artworkvividness": return percent(CavaService.perimeterOptions.artworkVividness)
        case "visualizer-artworktint": return percent(CavaService.perimeterOptions.artworkTint)
        case "visualizer-artworkpulse": return percent(CavaService.perimeterOptions.artworkPulse)
        case "visualizer-artworkshellaccent": return onOff(CavaService.perimeterOptions.artworkShellAccent)
        case "visualizer-artworkmediaaccent": return onOff(CavaService.perimeterOptions.artworkMediaAccent)
        case "visualizer-glowstrength": return percent(CavaService.perimeterOptions.glowStrength)
        case "visualizer-glowradius": return CavaService.perimeterOptions.glowRadius + " px"
        case "visualizer-glowcolor": return CavaService.perimeterOptions.glowColor
        case "visualizer-glowquality": return percent(CavaService.perimeterOptions.glowQuality)
        case "visualizer-trailstrength": return percent(CavaService.perimeterOptions.trailStrength)
        case "visualizer-reflectionstrength": return percent(CavaService.perimeterOptions.reflectionStrength)
        case "visualizer-reflectiondepth": return percent(CavaService.perimeterOptions.reflectionDepth)
        case "visualizer-ribbonstrength": return percent(CavaService.perimeterOptions.ribbonStrength)
        case "visualizer-ribbonscale": return percent(CavaService.perimeterOptions.ribbonScale)
        case "visualizer-ribboncolor": return CavaService.perimeterOptions.ribbonColor
        case "visualizer-renderrate": return CavaService.perimeterOptions.renderRate
        case "visualizer-interpolation": return CavaService.perimeterOptions.interpolation
        case "visualizer-blendtime": return CavaService.perimeterOptions.blendTime + " ms"
        case "visualizer-amplitudecurve": return percent(CavaService.perimeterOptions.amplitudeCurve)
        case "visualizer-baseink": return percent(CavaService.perimeterOptions.baseInk)
        case "visualizer-tipink": return percent(CavaService.perimeterOptions.tipInk)
        case "visualizer-enabled": return onOff(CavaService.perimeterOptions.enabled)
        case "visualizer-top": return onOff(CavaService.perimeterOptions.top)
        case "visualizer-bottom": return onOff(CavaService.perimeterOptions.bottom)
        case "visualizer-left": return onOff(CavaService.perimeterOptions.left)
        case "visualizer-right": return onOff(CavaService.perimeterOptions.right)
        case "visualizer-scope": return CavaService.perimeterOptions.scope
        case "visualizer-style": return CavaService.perimeterOptions.style
        case "visualizer-fill": return CavaService.perimeterOptions.fill
        case "visualizer-palette": return CavaService.perimeterOptions.palette
        case "visualizer-depth": return CavaService.perimeterOptions.depth + " px"
        case "visualizer-inset": return CavaService.perimeterOptions.inset + " px"
        case "visualizer-bar": return CavaService.perimeterOptions.bar + " px"
        case "visualizer-gap": return CavaService.perimeterOptions.gap + " px"
        case "visualizer-opacity": return percent(CavaService.perimeterOptions.opacity)
        case "visualizer-floor": return CavaService.perimeterOptions.floor + " px"
        case "visualizer-peaks": return onOff(CavaService.perimeterOptions.peaks)
        case "visualizer-mapping": return CavaService.perimeterOptions.mapping
        case "visualizer-reverse": return onOff(CavaService.perimeterOptions.reverse)
        case "visualizer-gain": return percent(CavaService.perimeterOptions.gain)
        case "visualizer-bass": return percent(CavaService.perimeterOptions.bass)
        case "visualizer-mid": return percent(CavaService.perimeterOptions.mid)
        case "visualizer-treble": return percent(CavaService.perimeterOptions.treble)
        case "visualizer-gate": return percent(CavaService.perimeterOptions.gate)
        case "visualizer-attack": return CavaService.perimeterOptions.attack + " ms"
        case "visualizer-release": return CavaService.perimeterOptions.release + " ms"
        case "visualizer-peakdecay": return CavaService.perimeterOptions.peakDecay + " ms"
        case "visualizer-hidesilence": return onOff(CavaService.perimeterOptions.hideSilence)
        default: return ""
        }
    }

    function inspect(entry: var): var {
        const source = LauncherService.universalRequest.source
        if (LockService.locked || !Preview.permitted(entry, root.mode.id, source)) return null
        const extra = ({})
        if (entry.kind === "app") {
            extra.picture = entry.icon ? Theme.appIcon(entry.icon) : ""
            extra.pinned = DockService.isPinned(entry.id)
            extra.windows = DockService.groupFor(entry.id)?.windows?.length ?? 0
        } else if (entry.kind === "window") {
            const client = HyprlandService.clients.concat(HyprlandService.minimizedClients).find(c => c.address === entry.id)
            if (!client) return null
            extra.application = client.class ?? ""
            extra.workspace = client.workspace?.name ?? ""
            extra.windowState = client.floating ? Tr.t("Floating") : Tr.t("Tiled")
            const app = DockService.entryOf(DockService.idFor(client.class))
            extra.picture = app?.icon ? Theme.appIcon(app.icon) : ""
        } else if (entry.kind === "workspace") {
            const clients = HyprlandService.clientsOn(Number(entry.id))
            extra.windows = clients.length
            extra.applications = Array.from(new Set(clients.map(c => c.class ?? "").filter(Boolean))).join(" · ")
        } else if (entry.id === "now-playing") {
            if (entry.mediaKey !== LauncherService.mediaKey()) return null
            extra.picture = MediaService.artUrl
            extra.album = MediaService.album
            extra.player = MediaService.identity
        } else if (entry.kind === "setting") {
            extra.reading = root.settingReading(entry.id)
            extra.disabled = entry.id.startsWith("music-") && entry.id !== "music-wallpaper" && !SettingsService.musicWallpaper
        } else if (entry.kind === "clip") {
            const clip = ClipboardService.entries.find(c => c.key === entry.id)
            if (!clip) return null
            extra.picture = entry.picture ?? ""
            extra.body = clip.preview ?? ""
            extra.mime = clip.mime ?? ""
        }
        return Preview.model(entry, root.mode.id, source, extra)
    }

    function toggleHelp(): void {
        root.clearContextConfirmation()
        LauncherService.helpOpen = !LauncherService.helpOpen
        root.focusEntry()
    }
    function handleHelp(event: var): void {
        const result = Keymap.match(Keymap.layout("help"), event, Qt)
        event.accepted = true
        if (!result || !result.run) return
        if (result.id === "help" || result.id === "cancel") root.toggleHelp()
        else if (keyGuide.item) keyGuide.item.scroll(result.id === "up" || result.id === "page-up" ? -1 : 1,
            result.id === "page-up" || result.id === "page-down")
    }

    onResultsChanged: {
        const target = Context.resolve(root.results, root.contextKey)
        if (root.contextActive && (!target || (root.contextMediaKey !== "" && target.mediaKey !== root.contextMediaKey)))
            root.closeContext()
        root.consumeContextRequest()
    }
    Connections {
        target: LauncherService
        function onContextRequestChanged(): void { root.consumeContextRequest() }
        function onContextOpenChanged(): void {
            if (root.contextActive && !LauncherService.contextOpen) root.closeContext()
        }
    }
    onContextIndexChanged: {
        root.contextActionId = root.contextRows[root.contextIndex]?.id ?? ""
        root.clearContextConfirmation()
    }
    onContextRowsChanged: {
        if (root.contextActive && !root.contextRows.some(row => row.id === root.contextArmed)) root.clearContextConfirmation()
        const restored = root.contextRows.findIndex(row => row.id === root.contextActionId)
        root.contextIndex = restored >= 0 ? restored : 0
        root.contextActionId = root.contextRows[root.contextIndex]?.id ?? ""
    }

    Timer {
        id: contextTimeout
        interval: Confirmation.timeoutMs()
        onTriggered: root.clearContextConfirmation()
    }

    function clearContextConfirmation(): void {
        contextTimeout.stop()
        root.contextArmed = ""
        root.contextArmedAt = 0
    }

    // An external surface requests an exact identity, never a row index.
    function consumeContextRequest(): void {
        if (!root.contextReady || !LauncherService.contextRequest) return
        const target = Context.resolve(root.results, LauncherService.contextRequest)
        LauncherService.contextRequest = ""
        if (target) root.openContext(target)
    }

    function openContext(entry: var): void {
        const key = Context.identity(entry)
        const current = Context.resolve(root.results, key)
        if (!Context.actions(current, DockService.isPinned(Navigation.pinTarget(current))).length)
            return
        LauncherService.helpOpen = false
        root.contextQuery = LauncherService.query
        root.contextMediaKey = current.mediaKey ?? ""
        root.contextMoveAddress = current.moveAddress ?? ""
        root.contextIndex = 0
        root.contextActionId = ""
        root.clearContextConfirmation()
        root.contextKey = key
        LauncherService.contextOpen = true
        searchField.forceActiveFocus()
    }

    function closeContext(): void {
        const key = root.contextKey
        root.contextKey = ""
        LauncherService.contextOpen = false
        root.clearContextConfirmation()
        const target = Context.resolve(root.results, key)
        if (target && root.contextQuery === LauncherService.query) {
            const index = root.results.indexOf(target)
            if (index >= 0) {
                root.view.currentIndex = index
                root.remember(index)
                root.view.positionViewAtIndex(index, root.grid ? GridView.Contain : ListView.Contain)
            }
        }
        searchField.forceActiveFocus()
    }

    function contextMove(delta: int): void {
        root.contextIndex = Context.step(root.contextRows, root.contextIndex, delta)
        if (root.contextIndex >= 0)
            contextList.positionViewAtIndex(root.contextIndex, ListView.Contain)
    }

    function contextRun(id: string): void {
        if (!root.contextActive || root.contextQuery !== LauncherService.query || LockService.locked) return
        const chosen = Context.choose(root.results, root.contextKey, id,
            DockService.isPinned(Navigation.pinTarget(root.contextTarget)))
        if (!chosen) { root.closeContext(); return }
        if (root.contextMediaKey !== "" && root.contextMediaKey !== LauncherService.mediaKey()) { root.closeContext(); return }
        if (id === "move-window" && (root.contextMoveAddress !== chosen.action.target || root.contextMoveAddress !== HyprlandService.focusedAddress)) { root.closeContext(); return }
        const now = Date.now()
        const decision = Confirmation.request(chosen.action, root.contextArmed, root.contextArmedAt, now)
        if (decision === "arm") {
            root.contextArmed = id
            root.contextArmedAt = now
            contextTimeout.restart()
            return
        }
        if (decision !== "run") return
        root.clearContextConfirmation()
        const entry = chosen.entry
        // Pinning deliberately stays in the context menu; its live label
        // changes in response to DockService, including external pin edits.
        if (id === "pin") {
            DockService.togglePin(entry.id)
            return
        }
        if (id === "media-toggle" || id === "media-next" || id === "media-previous") {
            if (id === "media-toggle") MediaService.toggle()
            else if (id === "media-next") MediaService.next()
            else MediaService.previous()
            return
        }
        root.closeContext()
        switch (id) {
        case "primary": root.run(entry, true); break
        case "details": root.panelRequested(entry.panel); break
        case "overview": root.panelRequested("overview"); break
        case "move-window": {
            const address = root.contextMoveAddress
            const workspace = Number(entry.id)
            if (SurfaceActions.addressValid(address) && Number.isSafeInteger(workspace) && workspace > 0
                    && HyprlandService.clients.some(client => client.address === address)) {
                root.closed()
                HyprlandService.moveClient(address, workspace)
            }
            break
        }
        case "minimize-window": case "restore-window": case "float-window": case "close-window": {
            if (!SurfaceActions.addressValid(entry.id) || !HyprlandService.clients.some(client => client.address === entry.id)) break
            root.closed()
            if (id === "minimize-window") HyprlandService.minimizeWindow(entry.id)
            else if (id === "restore-window") HyprlandService.restoreWindow(entry.id)
            else if (id === "float-window") HyprlandService.toggleFloating(entry.id)
            else HyprlandService.closeWindow(entry.id)
            break
        }
        case "media-copy": LauncherService.copy([MediaService.title, MediaService.artist].filter(Boolean).join(" — ")); root.closed(); break
        case "notification-copy": case "notification-forget": {
            const target = SurfaceActions.notificationTarget(NotificationService.history, entry.id)
            if (!target) break
            if (id === "notification-forget") NotificationService.remove(target)
            else { LauncherService.copy([target.summary, target.body].filter(Boolean).join("\n")); root.closed() }
            break
        }
        case "copy-sigil": LauncherService.copy(entry.sigil); root.closed(); break
        case "copy-name": LauncherService.copy(entry.name); root.closed(); break
        case "copy-id": LauncherService.copy(entry.id); root.closed(); break
        case "open-image": root.confirm(entry, Qt.ControlModifier); break
        case "forget": ClipboardService.forget(entry.id); break
        }
    }

    spacing: LauncherService.gap

    Item {
        id: topSearchSlot
        visible: SettingsService.launcherSearchTop
        Layout.fillWidth: true
        Layout.preferredHeight: LauncherService.fieldHeight
    }

    // Track pointer motion in scene coordinates, not in moving delegates.
    // A scroll or model reset under a stationary mouse must not steal focus.
    property var pointerPoint: null
    property string selectionQuery: ""
    property string selectionKey: ""

    function remember(index: int): void {
        root.selectionQuery = LauncherService.query
        root.selectionKey = Navigation.resultKey(root.results[index])
    }

    // A changed query starts at the best result. A refresh of the same query
    // keeps the selected identity, not the old numeric model index.
    function reconcile(view: var, entries: var): void {
        if (view !== root.view || !entries) return
        const next = Navigation.restoreIndex(entries, root.selectionQuery,
            LauncherService.query, root.selectionKey)
        view.currentIndex = next
        if (next < 0 || next === 0) view.positionViewAtBeginning()
        else view.positionViewAtIndex(next, root.grid ? GridView.Contain : ListView.Contain)
        root.selectionQuery = LauncherService.query
        root.selectionKey = Navigation.resultKey(entries[next])
    }

    function hoverResult(item: Item, event: var, index: int, view: var): void {
        const point = item.mapToItem(null, event.x, event.y)
        const decision = Navigation.pointerMoved(root.pointerPoint, point.x, point.y, view.moving)
        root.pointerPoint = decision.point
        if (decision.select) {
            view.currentIndex = index
            root.remember(index)
        }
    }

    // Created on open, so this is where the field takes focus; otherwise the
    // window is focusable but nothing inside receives keys.
    //
    // The window list and the application index are refreshed here too. The
    // index is otherwise built once, when `LauncherService` is first touched,
    // and would miss anything installed since. Refreshing on open is cheaper
    // than watching the XDG directories; the new list lands about 50 ms later.
    Component.onCompleted: {
        root.focusEntry()
        HyprlandService.loadClients()
        LauncherService.refresh()
        EmojiService.fresh = false
        root.contextReady = true
        root.consumeContextRequest()
        if (root.mode.id === "emoji")
            EmojiService.load()
    }

    // Cleared on the way out, not on the way in: the island is sized from the
    // query a frame before this panel is built, so clearing it on open would
    // size the island for the last search and then resize it.
    Component.onDestruction: {
        root.contextKey = ""
        LauncherService.helpOpen = false
        LauncherService.contextOpen = false
        LauncherService.contextRequest = ""
        LauncherService.previewOverride = -1
        LauncherService.query = ""
        EmojiService.group = ""
    }

    function moveDirection(direction: string): void {
        const view = root.view
        const delta = direction === "up" || direction === "left" ? -1 : 1
        const next = root.grid
            ? Spatial.gridStep(view.currentIndex, view.count, root.visibleEmojiColumns, direction)
            : Navigation.next(view.currentIndex, delta, view.count, false)
        if (next < 0) return
        view.cancelFlick()
        view.currentIndex = next
        root.remember(next)
        view.positionViewAtIndex(next, root.grid ? GridView.Contain : ListView.Contain)
    }

    function sourceName(source: string): string {
        switch (source) {
        case "all": return Tr.t("All sources")
        case "apps": return Tr.t("Applications")
        case "windows": return Tr.t("Windows")
        case "settings": return Tr.t("Settings")
        case "commands": return Tr.t("Commands")
        case "workspaces": return Tr.t("Workspaces")
        case "media": return Tr.t("Media")
        case "files": return Tr.t("Folders")
        case "clipboard": return Tr.t("Clipboard")
        case "recent": return Tr.t("Recent actions")
        case "notifications": return Tr.t("Notifications")
        default: return ""
        }
    }

    function chooseSource(source: string): void {
        const request = LauncherService.universalRequest
        const privateSource = request.source === "clipboard" || request.source === "notifications"
        const privateExit = privateSource && source !== request.source
        LauncherService.query = LauncherService.queryForMode("universal")
            + Universal.format(source, privateExit ? "" : request.term, privateExit ? false : request.fuzzy)
        searchField.forceActiveFocus()
        searchField.cursorPosition = searchField.text.length
    }

    function nextGroup(delta: int): void {
        const next = Universal.groupStep(root.results, resultList.currentIndex, delta)
        if (next < 0) return
        resultList.cancelFlick()
        resultList.currentIndex = next
        root.remember(next)
        resultList.positionViewAtIndex(next, ListView.Contain)
    }



    // Two kinds are not handed to the service. Panels and settings go up to
    // the island. A mode switches the field to that mode and keeps the
    // launcher open. Everything else the service runs, and the launcher closes.
    function run(entry: var, confirmed: bool): void {
        if (!entry)
            return
        if (entry.kind === "notification" && !entry.opens) {
            root.openContext(entry)
            return
        }
        if (entry.kind === "action" && entry.id === "clearClipboard" && !confirmed) {
            root.openContext(entry)
            return
        }
        if (entry.kind === "location") {
            if (LauncherService.locationEntries().some(row => row.id === entry.id))
                root.contextPanelRequested("files", {directory:entry.id})
            return
        }
        if (!entry.sessionId) LauncherService.rememberAction(entry)
        if (entry.kind === "toggle") {
            LauncherService.activate(entry)
            return
        }
        if (entry.kind === "setting") {
            root.settingRequested(entry.id)
            return
        }
        if (entry.kind === "panel") {
            if (entry.panel === "")
                root.settingsRequested()
            else if (entry.panel === "terminal" && entry.sessionId > 0)
                root.contextPanelRequested(entry.panel, {sessionId:entry.sessionId})
            else if (entry.panel === "changelog" && entry.cycle > 0)
                root.contextPanelRequested(entry.panel, {cycle:entry.cycle})
            else
                root.panelRequested(entry.panel)
            return
        }
        if (entry.kind === "mode") {
            LauncherService.query = entry.sigil
            searchField.forceActiveFocus()
            return
        }
        LauncherService.activate(entry)
        root.closed()
    }

    // Shift or Ctrl with Enter opens a copied image in imv instead of copying
    // it; on any other row it is a plain Enter.
    function confirm(entry: var, modifiers: int): void {
        if (entry && entry.kind === "clip" && entry.file
                && (modifiers & (Qt.ShiftModifier | Qt.ControlModifier))) {
            Quickshell.execDetached(["imv", entry.file])
            root.closed()
            return
        }
        root.run(entry, false)
    }

    function toggleSelectedPin(): void {
        if (!root.selectedPinTarget) return
        root.remember(root.view.currentIndex)
        DockService.togglePin(root.selectedPinTarget)
        searchField.forceActiveFocus()
    }

    // Only clipboard entries can be forgotten: they are recorded without being
    // chosen, so a mistake needs a way out. The panel stays open, since
    // deleting usually means deleting several.
    function forgetSelected(): void {
        const entry = root.results[root.view.currentIndex]
        if (root.mode.id !== "clipboard")
            return
        if (entry?.kind === "clip")
            ClipboardService.forget(entry.id)
    }

    // Direct mode rail: all modes remain accessible by their Alt shortcuts.
    // Equal-width tiles maintain a stable layout on narrow launchers.
    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: LauncherService.modeStripHeight
        Layout.minimumHeight: LauncherService.modeStripHeight
        Layout.maximumHeight: LauncherService.modeStripHeight
        visible: LauncherService.modeRailVisible
        spacing: 4
        Repeater {
            model: ["apps", "universal", "windows", "desk", "clipboard", "calculate", "timer", "emoji"].filter(id => id !== "clipboard" || SettingsService.clipboardHistory)
            delegate: ActionSurface {
                id: modeTile
                required property string modelData
                readonly property var modeInfo: LauncherService.modes.find(m => m.id === modelData)
                readonly property bool chosen: LauncherService.inMode(modelData)
                readonly property color ink: SettingsService.launcherButtonColors ? Theme.launcherInk(modelData, "", "") : Theme.launcherNeutralInk
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: 0
                Layout.fillHeight: true
                clip: true
                radius: Theme.radiusSmall
                color: Qt.alpha(ink, chosen ? .17 : modeHover.containsMouse ? .10 : .035)
                border.width: 1
                border.color: Qt.alpha(ink, chosen ? .55 : .13)
                keyboardFocusable: false
                accessibleName: modeInfo.label
                accessibleCheckable: true
                accessibleChecked: chosen
                Behavior on color { MotionColor { motionRole: "feedback" } }
                Behavior on border.color { MotionColor { motionRole: "feedback" } }
                RowLayout {
                    anchors.centerIn: parent
                    spacing: 4
                    Text { text: modeTile.modeInfo.icon; color: modeTile.ink; font.family: Theme.fontMono; font.pixelSize: 16 }
                    Text {
                        visible: modeTile.width >= 100
                        text: modeTile.modeInfo.label; color: modeTile.chosen ? Theme.launcherText : Theme.launcherMuted
                        font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                        font.weight: modeTile.chosen ? Font.DemiBold : Font.Normal
                    }
                }
                StateLayer { id: modeHover; cornerRadius: modeTile.radius; ink: modeTile.ink; onClicked: modeTile.clicked() }
                onClicked: root.switchMode(modelData)
            }
        }
    }

    // A stable source toolbar consumes the same measured height as the island.
    // No second focus scope: the search field remains the keyboard owner.
    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: LauncherService.universalStripHeight
        visible: LauncherService.universalStripVisible
        spacing: 6

        PillButton {
            neutral: !SettingsService.launcherButtonColors
            text: root.sourceName(LauncherService.universalRequest.source) + "  ·  C-s"
            icon: "󰍉"
            keyboardFocusable: false
            active: true
            onClicked: root.chooseSource(Universal.cycle(LauncherService.universalRequest.source, SettingsService.clipboardHistory))
        }
        Text {
            Layout.fillWidth: true
            text: Tr.t("%1 results").arg(root.results.length) + (LauncherService.universalRequest.fuzzy ? " · " + Tr.t("Fuzzy") : "")
            elide: Text.ElideRight
            color: Theme.launcherMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }
        IconButton {
            neutral: !SettingsService.launcherButtonColors
            icon: "󰁍"
            accessibleName: Tr.t("Previous source group (Alt+P)")
            keyboardFocusable: false
            onClicked: root.nextGroup(-1)
        }
        IconButton {
            neutral: !SettingsService.launcherButtonColors
            icon: "󰁔"
            accessibleName: Tr.t("Next source group (Alt+N)")
            keyboardFocusable: false
            onClicked: root.nextGroup(1)
        }
    }

    // ── GROUPS ──────────────────────────────────────────────────────────────
    //
    // The emoji mode's nine groups and the recent picks, each marked by an
    // emoji and nothing else. Tab steps through them.
    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: LauncherService.stripHeight
        visible: !root.helpOpen && LauncherService.showsStrip && !root.contextActive
        spacing: 2

        Repeater {
            model: EmojiService.groups

            delegate: Rectangle {
                id: chip

                required property var modelData
                readonly property bool chosen: EmojiService.group === chip.modelData.id

                Layout.preferredWidth: LauncherService.stripHeight + 2
                Layout.preferredHeight: LauncherService.stripHeight
                radius: Theme.radiusSmall
                color: chip.chosen || chipMouse.containsMouse
                    ? (Theme.launcherOled ? Theme.launcherField : Theme.surfaceHoverIn(QsWindow.window)) : "transparent"

                Behavior on color { MotionColor { motionRole: "feedback" } }

                Text {
                    anchors.centerIn: parent
                    text: chip.modelData.mark
                    font.family: Theme.fontFamily
                    font.pixelSize: 16
                    opacity: chip.chosen ? 1 : 0.6
                }

                MouseArea {
                    id: chipMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        EmojiService.group = chip.modelData.id
                        searchField.forceActiveFocus()
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }
    }

    // Explicit empty state. In a sigil mode, usually only the sigil has been
    // typed so far.
    Text {
        Layout.fillWidth: true
        visible: !root.helpOpen && !root.contextActive && root.results.length === 0 && LauncherService.query !== ""
        text: root.mode.empty
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeSmall
        color: Theme.launcherMuted
    }

    // ── EMOJI ───────────────────────────────────────────────────────────────
    //
    // The glyphs alone, as many to a line as fit; the name is only searched.
    GridView {
        id: emojiGrid

        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: !root.helpOpen && root.grid && !root.contextActive
        clip: true
        cellWidth: LauncherService.emojiCell
        cellHeight: LauncherService.emojiCell
        model: ScriptModel {
            values: root.grid ? root.results : []

            onValuesChanged: root.reconcile(emojiGrid, values)
        }
        boundsBehavior: Flickable.StopAtBounds
        currentIndex: 0

        delegate: Rectangle {
            id: cell

            required property var modelData
            required property int index

            readonly property bool selected: GridView.view.currentIndex === cell.index

            width: LauncherService.emojiCell
            height: LauncherService.emojiCell
            radius: Theme.radiusSmall
            color: cell.selected ? (Theme.launcherOled ? Theme.launcherField : Theme.surfaceHoverIn(QsWindow.window)) : "transparent"

            Behavior on color { MotionColor { motionRole: "feedback" } }

            Text {
                anchors.centerIn: parent
                text: cell.modelData.glyph ?? ""
                font.family: Theme.fontFamily
                font.pixelSize: 28
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: event => { if (SettingsService.launcherHoverSelect) root.hoverResult(cell, event, cell.index, emojiGrid) }
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: event => {
                    emojiGrid.currentIndex = cell.index
                    root.remember(cell.index)
                    if (event.button === Qt.RightButton) root.openContext(cell.modelData)
                    else root.run(cell.modelData, false)
                }
            }
        }
    }

    Item {
        id: resultRegion
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: !root.helpOpen && !root.grid && !root.contextActive
        readonly property var inspectorGeometry: Preview.layout(width, height,
            visible && LauncherService.previewRequested && !LockService.locked, LauncherService.gap)

        Item {
            id: resultViewport
            anchors.fill: parent
            anchors.rightMargin: resultRegion.inspectorGeometry.right
            anchors.bottomMargin: resultRegion.inspectorGeometry.bottom

            ListView {
                id: resultList

                anchors.fill: parent
                anchors.rightMargin: scrollRail.width + 4 + (letterStrip.visible ? letterStrip.width + 6 : 0)
                clip: true
                spacing: LauncherService.rowSpacing
                model: ScriptModel {
                    values: root.grid ? [] : root.results

                    onValuesChanged: root.reconcile(resultList, values)
                }
                boundsBehavior: Flickable.StopAtBounds
                maximumFlickVelocity: 3000
                currentIndex: 0
                highlightFollowsCurrentItem: true
                highlightMoveDuration: LauncherService.selectionDuration
                highlightMoveVelocity: -1
                highlightResizeDuration: LauncherService.selectionDuration
                highlight: Rectangle {
                    width: resultList.width
                    height: LauncherService.rowHeight
                    radius: Theme.radiusMedium
                    color: Qt.alpha(root.selectedEntry ? Theme.launcherResultInk(root.selectedEntry.kind, root.selectedEntry.id ?? "", root.selectedEntry.source ?? "") : root.modeInk, Math.max(.04,Math.min(.30,SettingsService.launcherSelectionStrength/100)))
                    border.width: SettingsService.launcherSelectionOutline ? 1 : 0
                    border.color: Qt.alpha(root.selectedEntry ? Theme.launcherResultInk(root.selectedEntry.kind, root.selectedEntry.id ?? "", root.selectedEntry.source ?? "") : root.modeInk, .26)
                    Behavior on color { MotionColor { motionRole: "feedback" } }
                    Behavior on border.color { MotionColor { motionRole: "feedback" } }
                }

                delegate: Rectangle {
                    id: row

                    required property var modelData
                    required property int index

                    readonly property color ink: Theme.launcherResultInk(row.modelData.kind, row.modelData.id ?? "", row.modelData.source ?? "")
                    readonly property bool selected: ListView.isCurrentItem
                    width: ListView.view.width
                    height: LauncherService.rowHeight
                    radius: Theme.radiusMedium
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.modelData.name ?? ""
                    color: rowMouse.pressed ? Qt.alpha(row.ink, 0.15) : "transparent"

                    Behavior on color { MotionColor { motionRole: "feedback" } }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.leftMargin: 3
                        anchors.verticalCenter: parent.verticalCenter
                        width: 3; height: parent.height * .46; radius: width / 2
                        color: row.ink
                        opacity: SettingsService.launcherSelectionMarker && row.selected ? 1 : 0
                        Behavior on opacity { MotionNumber { motionRole: "feedback" } }
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: LauncherService.metrics.inset
                        anchors.rightMargin: LauncherService.metrics.inset
                        spacing: LauncherService.metrics.gap

                        // Applications get their themed icon; other kinds get a glyph
                        // in a tinted disc.
                        Item {
                            id: badge

                            // Named rather than reached through `parent`, which inside
                            // this binding is the row.
                            readonly property bool isApp: row.modelData.kind === "app"
                            readonly property bool artwork: badge.visible && SettingsService.launcherArtwork
                            readonly property string iconSource: !badge.artwork ? "" : badge.isApp && row.modelData.icon
                                ? Theme.appIcon(row.modelData.icon) : (row.modelData.appIcon ? Theme.appIcon(row.modelData.appIcon) : "")
                            readonly property int iconPixels: Metrics.iconPixels(
                                LauncherService.metrics.icon,
                                QsWindow.window?.screen?.devicePixelRatio ?? 1)

                            // Copied images show a thumbnail: two screenshots often
                            // share a name and a size.
                            readonly property string picture: row.modelData.picture ?? ""

                            // An emoji is its own mark, drawn in colour.
                            readonly property string glyph: row.modelData.glyph ?? ""

                            visible: Preview.showRowIcons(SettingsService.launcherResultIcons,
                                resultRegion.inspectorGeometry)
                            Layout.preferredWidth: LauncherService.metrics.icon
                            Layout.preferredHeight: LauncherService.metrics.icon
                            Layout.alignment: Qt.AlignVCenter

                            Image {
                                id: appIcon
                                anchors.fill: parent
                                source: badge.artwork ? badge.iconSource : ""
                                visible: badge.iconSource !== "" && status === Image.Ready
                                sourceSize: Qt.size(badge.iconPixels, badge.iconPixels)
                                asynchronous: true
                                fillMode: Image.PreserveAspectFit
                            }

                            // ClippingRectangle rather than `clip`, which is
                            // rectangular and would square off the corners.
                            ClippingRectangle {
                                anchors.fill: parent
                                visible: badge.picture !== "" && thumbnail.status === Image.Ready
                                radius: width * Theme.pictureCorner
                                color: (Theme.launcherOled ? Theme.launcherField : Theme.surfaceHoverIn(QsWindow.window))

                                Image {
                                    id: thumbnail

                                    anchors.fill: parent
                                    source: badge.artwork ? badge.picture : ""
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    sourceSize: Qt.size(badge.iconPixels, badge.iconPixels)
                                }
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: badge.glyph !== ""
                                text: badge.glyph
                                font.family: Theme.fontFamily
                                font.pixelSize: 22
                            }

                            Rectangle {
                                anchors.fill: parent
                                visible: !appIcon.visible && thumbnail.status !== Image.Ready && badge.glyph === ""
                                radius: Theme.radiusMedium
                                color: SettingsService.launcherIconTiles ? Qt.alpha(row.ink, row.selected ? .19 : .10) : "transparent"
                                border.width: SettingsService.launcherIconTiles ? 1 : 0
                                border.color: Qt.alpha(row.ink, .16)
                                Behavior on color { MotionColor { motionRole: "feedback" } }

                                Text {
                                    anchors.centerIn: parent
                                    text: badge.isApp ? "󰀻" : (row.modelData.icon || "󰍉")
                                    font.family: Theme.fontMono
                                    font.pixelSize: Math.round(badge.width * .46)
                                    color: row.ink
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1

                            Text {
                                Layout.fillWidth: true
                                text: row.modelData.name
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.family: row.modelData.kind === "calculation"
                                    ? Theme.fontMono : Theme.fontFamily
                                font.pixelSize: Theme.fontSizeRegular
                                font.weight: row.modelData.kind === "calculation"
                                    ? Font.DemiBold : Font.Normal
                                color: Theme.launcherText
                            }

                            Text {
                                Layout.fillWidth: true
                                text: row.modelData.subtitle
                                textFormat: Text.PlainText
                                visible: SettingsService.launcherSubtitles && row.modelData.subtitle !== ""
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeLabel
                                color: Theme.launcherMuted
                            }
                        }

                        // Compact source labels keep row height and the shared
                        // selection plate stable while grouped results update.
                        Text {
                            visible: SettingsService.launcherSourceLabels && LauncherService.universalMode
                            Layout.maximumWidth: 110
                            text: row.modelData.kind === "calculation" ? Tr.t("Calculator") : root.sourceName(row.modelData.source ?? "")
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                            color: row.ink
                        }

                        Text {
                            visible: SettingsService.launcherAnnotations && !LauncherService.universalMode && text !== ""
                            Layout.maximumWidth: 90
                            text: Tr.t(Preview.annotation(row.modelData))
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Theme.launcherMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        Text {
                            visible: SettingsService.launcherEnterHint && LauncherService.universalMode
                            Layout.preferredWidth: 18
                            horizontalAlignment: Text.AlignHCenter
                            text: "↵"
                            color: Theme.launcherMuted
                            opacity: row.selected ? 1 : 0
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                            Behavior on opacity { MotionNumber { motionRole: "feedback" } }
                        }

                        // Marks apps kept on the dock, which is why they rank near the
                        // top of an empty query.
                        Text {
                            Layout.alignment: Qt.AlignVCenter
                            visible: SettingsService.launcherPinnedMarks && row.modelData.kind === "app"
                                && DockService.isPinned(row.modelData.id)
                            text: "󱂩"
                            font.family: Theme.fontMono
                            font.pixelSize: 12
                            color: Theme.launcherMuted
                        }

                        // A mode row shows its sigil as a keycap, so it also teaches
                        // the shortcut. The box gives every character the same size
                        // and centre; bare, `'` is a thin stroke at the top of its
                        // line.
                        Rectangle {
                            Layout.alignment: Qt.AlignVCenter
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 20
                            visible: (row.modelData.sigil ?? "") !== ""
                            radius: Math.max(0, Theme.radiusSmall - 2)
                            color: Qt.alpha(row.ink, .08)
                            border.color: Qt.alpha(row.ink, .26)
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: row.modelData.sigil ?? ""
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontSizeSmall
                                font.weight: Font.DemiBold
                                color: row.ink
                            }
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        // On movement, not hover: a row appearing under a resting
                        // pointer would otherwise steal the selection on open.
                        onPositionChanged: event => { if (SettingsService.launcherHoverSelect) root.hoverResult(row, event, row.index, resultList) }
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: mouse => {
                            resultList.currentIndex = row.index
                            root.remember(row.index)
                            if (mouse.button === Qt.RightButton) root.openContext(row.modelData)
                            else root.confirm(row.modelData, mouse.modifiers)
                        }
                    }
                }
            }

            LauncherScrollBar {
                ink: root.modeInk
                id: scrollRail
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.rightMargin: letterStrip.visible ? letterStrip.width + 6 : 0
                width: implicitWidth
                flickable: resultList
                rowStep: LauncherService.rowHeight + LauncherService.rowSpacing
                alwaysVisible: SettingsService.launcherScrollbarAlways
            }

            // The phone book's A–Z, with the letter of the lit row large in
            // the accent. A press jumps to the first application under it.
            Column {
                id: letterStrip

                readonly property string current: resultList.currentIndex >= 0
                    && resultList.currentIndex < root.results.length
                    ? LauncherService.letterOf(root.results[resultList.currentIndex].name) : ""
                readonly property real cell: LauncherService.letters.length > 0
                    ? Math.min(Theme.fontSizeRegular + 4, height / LauncherService.letters.length) : 0

                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Theme.fontSizeRegular + 6
                visible: LauncherService.indexed && root.mode.id === "apps"

                Repeater {
                    model: LauncherService.letters

                    Text {
                        id: letter

                        required property var modelData
                        readonly property bool lit: letterStrip.current === letter.modelData.letter

                        width: letterStrip.width
                        height: letterStrip.cell
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: letter.modelData.letter
                        font.family: Theme.fontFamily
                        font.pixelSize: letter.lit ? Theme.fontSizeRegular + 2 : Theme.fontSizeLabel
                        font.weight: letter.lit ? Font.Bold : Font.Medium
                        color: letter.lit ? root.modeInk
                            : press.containsMouse ? Theme.launcherText : Theme.launcherMuted

                        Behavior on font.pixelSize { MotionNumber { motionRole: "feedback" } }

                        MouseArea {
                            id: press

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                resultList.cancelFlick()
                                resultList.currentIndex = letter.modelData.index
                                root.remember(letter.modelData.index)
                                resultList.positionViewAtIndex(letter.modelData.index, ListView.Beginning)
                            }
                        }
                    }
                }
            }
        }

        Loader {
            id: inspector
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            width: resultRegion.inspectorGeometry.width
            height: resultRegion.inspectorGeometry.height
            active: resultRegion.inspectorGeometry.kind !== "none"
            visible: active
            source: "../../components/LauncherInspector.qml"
            onLoaded: {
                item.compact = Qt.binding(() => resultRegion.inspectorGeometry.kind === "compact")
                item.detail = Qt.binding(() => root.inspect(root.selectedEntry))
                item.contextAvailable = Qt.binding(() => root.contextAvailable)
                item.ink = Qt.binding(() => root.selectedEntry ? Theme.launcherResultInk(root.selectedEntry.kind, root.selectedEntry.id ?? "", root.selectedEntry.source ?? "") : root.modeInk)
                item.actionsRequested.connect(() => root.openContext(root.selectedEntry))
            }
        }
    }

    // Context actions occupy the same destination-sized result region.
    // Keep the underlying models alive to restore identity on dismissal.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: !root.helpOpen && root.contextActive
        opacity: root.contextActive ? 1 : 0
        Behavior on opacity { MotionNumber { motionRole: "enter" } }
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            IconButton {
                neutral: !SettingsService.launcherButtonColors
                icon: "󰁍"
                accessibleName: Tr.t("Back to results (Ctrl+G)")
                keyboardFocusable: false
                onClicked: root.closeContext()
            }
            Text {
                Layout.fillWidth: true
                text: root.contextTarget?.name ?? ""
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeRegular
                font.weight: Font.DemiBold
                color: Theme.launcherText
                elide: Text.ElideRight
            }
            Text {
                text: Tr.t("Actions") + "  ·  M-1…9  ·  C-g"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.launcherMuted
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: contextList
                anchors.fill: parent
                anchors.rightMargin: contextRail.width + 4
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                spacing: LauncherService.rowSpacing
                model: root.contextRows
                currentIndex: root.contextIndex
                highlightFollowsCurrentItem: true
                highlightMoveDuration: Theme.durationMedium
                highlightMoveVelocity: -1
                highlight: Rectangle {
                    radius: Theme.radiusMedium
                    color: (Theme.launcherOled ? Theme.launcherField : Theme.surfaceHoverIn(QsWindow.window))
                }
                delegate: Rectangle {
                    id: contextRow
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    height: LauncherService.rowHeight
                    radius: Theme.radiusMedium
                    color: "transparent"
                    Accessible.role: Accessible.Button
                    Accessible.name: Tr.t(contextRow.modelData.label)
                    Accessible.onPressAction: {
                        root.contextIndex = contextRow.index
                        root.contextRun(contextRow.modelData.id)
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 12
                        Text {
                            text: contextRow.modelData.icon
                            font.family: Theme.fontMono
                            font.pixelSize: 20
                            color: contextRow.modelData.destructive && SettingsService.launcherSemanticColors ? Theme.red : root.modeInk
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.contextArmed === contextRow.modelData.id
                                ? Tr.t("Activate again to confirm") : Tr.t(contextRow.modelData.label)
                            color: contextRow.modelData.destructive && SettingsService.launcherSemanticColors ? Theme.red : Theme.launcherText
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeRegular
                            elide: Text.ElideRight
                        }
                        Text {
                            visible: contextRow.index < 9 || root.contextIndex === contextRow.index
                            text: contextRow.index < 9 ? "M-" + (contextRow.index + 1) : "C-k  ↵"
                            color: Theme.launcherMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                    StateLayer {
                        cornerRadius: contextRow.radius
                        onPositionChanged: event => {
                            const point = contextRow.mapToItem(null, event.x, event.y)
                            const decision = Navigation.pointerMoved(root.pointerPoint, point.x, point.y, contextList.moving)
                            root.pointerPoint = decision.point
                            if (decision.select) root.contextIndex = contextRow.index
                        }
                        onClicked: {
                            root.contextIndex = contextRow.index
                            root.contextRun(contextRow.modelData.id)
                        }
                    }
                }
            }
            LauncherScrollBar {
                ink: root.modeInk
                id: contextRail
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: implicitWidth
                flickable: contextList
                rowStep: LauncherService.rowHeight + LauncherService.rowSpacing
                alwaysVisible: SettingsService.launcherScrollbarAlways
            }
        }
    }

    Loader {
        id: keyGuide
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: root.helpOpen
        active: root.helpOpen
        source: "../../components/KeyGuide.qml"
        onLoaded: {
            item.rows = Qt.binding(() => Keymap.guideRows(root.keyRows))
            item.ink = Qt.binding(() => SettingsService.launcherButtonColors ? Theme.accent : Theme.launcherNeutralInk)
            item.dismissed.connect(root.toggleHelp)
            item.focusGuide()
        }
    }

    // ── FIELD ───────────────────────────────────────────────────────────────
    //
    // One editor, two layout slots. Repositioning never duplicates the field.
    Item {
        id: bottomSearchSlot
        visible: !SettingsService.launcherSearchTop
        Layout.fillWidth: true
        Layout.preferredHeight: LauncherService.fieldHeight
    }
    Rectangle {
        id: searchChrome
        parent: SettingsService.launcherSearchTop ? topSearchSlot : bottomSearchSlot
        anchors.fill: parent
        radius: SettingsService.launcherSearchRound ? height / 2 : Theme.radiusMedium
        color: Theme.launcherOled ? Theme.launcherField : Theme.surfaceHoverIn(QsWindow.window)
        border.width: 1
        border.color: searchField.activeFocus ? Qt.alpha(root.modeInk, .22) : Theme.launcherOled ? "#222222" : Theme.borderIn(QsWindow.window)
        Behavior on border.color { MotionColor { motionRole: "feedback" } }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 15
            anchors.rightMargin: 12
            spacing: LauncherService.gap

            // The current mode's glyph rather than a magnifier.
            Rectangle {
                Layout.preferredHeight: 34
                Layout.preferredWidth: SettingsService.launcherIconTiles ? 34 : 20
                radius: Theme.radiusMedium
                color: SettingsService.launcherIconTiles ? Qt.alpha(root.modeInk, .15) : "transparent"
                border.width: SettingsService.launcherIconTiles ? 1 : 0
                border.color: Qt.alpha(root.modeInk, .24)
                Behavior on color { MotionColor { motionRole: "feedback" } }
                Behavior on border.color { MotionColor { motionRole: "feedback" } }
                Text {
                    anchors.centerIn: parent
                    text: root.mode.icon
                    font.family: Theme.fontMono
                    font.pixelSize: 18
                    color: root.modeInk
                    Behavior on color { MotionColor { motionRole: "feedback" } }
                }
            }

            TextInput {
                id: searchField
                focus: true

                Layout.fillWidth: true
                text: LauncherService.query
                font.family: Theme.fontFamily
                font.pixelSize: 16
                color: Theme.launcherText
                clip: true
                selectByMouse: true
                readOnly: root.contextActive || root.helpOpen
                onActiveFocusChanged: if (!activeFocus) root.clearContextConfirmation()
                selectionColor: SettingsService.launcherSemanticColors ? Theme.accent : Theme.launcherNeutralInk
                selectedTextColor: SettingsService.launcherSemanticColors ? Theme.accentText : Theme.launcherGround

                onTextEdited: LauncherService.query = text
                Keys.priority: Keys.BeforeItem
                Keys.onShortcutOverride: event => {
                    const rows = root.helpOpen ? Keymap.layout("help") : root.keyRows
                    if (Keymap.match(rows, event, Qt, searchField.inputMethodComposing)) event.accepted = true
                }
                Keys.onPressed: event => {
                    if (searchField.inputMethodComposing) return
                    if (root.helpOpen) { root.handleHelp(event); return }
                    const result = Keymap.match(root.keyRows, event, Qt)
                    if (!result) return
                    event.accepted = true
                    if (!result.run) return
                    const id = result.id
                    if (id === "help") { root.toggleHelp(); return }
                    if (id === "cancel") {
                        if (root.contextActive) root.closeContext()
                        else root.closed()
                        return
                    }
                    if (id === "context") {
                        if (root.contextActive) root.closeContext()
                        else root.openContext(root.selectedEntry)
                        return
                    }
                    if (id.startsWith("number:")) {
                        const number = Number(id.slice(7))
                        root.contextIndex = number
                        root.contextRun(root.contextRows[number]?.id ?? "")
                        return
                    }
                    if (["up", "down", "left", "right"].includes(id)) {
                        if (root.contextActive) root.contextMove(id === "up" || id === "left" ? -1 : 1)
                        else root.moveDirection(id)
                        return
                    }
                    if (id === "activate") {
                        if (root.contextActive) root.contextRun(root.contextRows[root.contextIndex]?.id ?? "")
                        else root.confirm(root.selectedEntry, Qt.NoModifier)
                        return
                    }
                    if (id === "pin") root.toggleSelectedPin()
                    else if (id === "files") root.panelRequested("files")
                    else if (id === "global") { LauncherService.query = LauncherService.queryForMode("universal"); root.focusEntry() }
                    else if (id === "annotation") { LauncherService.annotationRequested(); root.closed() }
                    else if (id === "terminal" || id === "keys") root.panelRequested(id)
                    else if (id === "refine") searchField.selectAll()
                    else if (id === "clear-query") LauncherService.query = LauncherService.universalMode ? LauncherService.queryForMode("universal") + Universal.format(LauncherService.universalRequest.source, "", false) : LauncherService.queryForMode(root.mode.id)
                    else if (id === "page-up" || id === "page-down" || id === "first-result" || id === "last-result") {
                        const view = root.view
                        if (!view.count) return
                        const step = root.grid ? Math.max(1, Math.floor(view.height / LauncherService.emojiCell)) * root.visibleEmojiColumns : Math.max(1, Math.floor(view.height / (LauncherService.rowHeight + LauncherService.rowSpacing)))
                        const next = id === "first-result" ? 0 : id === "last-result" ? view.count - 1 : Math.max(0, Math.min(view.count - 1, view.currentIndex + (id === "page-up" ? -step : step)))
                        view.cancelFlick(); view.currentIndex = next; root.remember(next)
                        view.positionViewAtIndex(next, root.grid ? GridView.Contain : ListView.Contain)
                    }
                    else if (id === "preview") root.togglePreview()
                    else if (id === "source") root.chooseSource(Universal.cycle(LauncherService.universalRequest.source, SettingsService.clipboardHistory))
                    else if (id === "recent") {
                        if (!LauncherService.universalMode) LauncherService.query = LauncherService.queryForMode("universal") + "recent: "
                        else root.chooseSource(LauncherService.universalRequest.source === "recent" ? "all" : "recent")
                    } else if (id === "next-group" || id === "previous-group") root.nextGroup(id === "next-group" ? 1 : -1)
                    else if (id.startsWith("mode:")) {
                        root.switchMode(id.slice(5))
                    }
                }
                Keys.onReturnPressed: event => {
                    if (searchField.inputMethodComposing) { event.accepted = false; return }
                    if (!root.helpOpen && !event.isAutoRepeat) {
                        if (root.contextActive) root.contextRun(root.contextRows[root.contextIndex]?.id ?? "")
                        else root.confirm(root.selectedEntry, event.modifiers)
                    }
                }
                Keys.onEnterPressed: event => {
                    if (searchField.inputMethodComposing) { event.accepted = false; return }
                    if (!root.helpOpen && !event.isAutoRepeat) {
                        if (root.contextActive) root.contextRun(root.contextRows[root.contextIndex]?.id ?? "")
                        else root.confirm(root.selectedEntry, event.modifiers)
                    }
                }
                Keys.onUpPressed: event => { if (searchField.inputMethodComposing) { event.accepted = false; return }; if (root.helpOpen) root.handleHelp(event); else if (root.contextActive) root.contextMove(-1); else root.moveDirection("up") }
                Keys.onDownPressed: event => { if (searchField.inputMethodComposing) { event.accepted = false; return }; if (root.helpOpen) root.handleHelp(event); else if (root.contextActive) root.contextMove(1); else root.moveDirection("down") }
                // In the grid the arrows move along a line; the field is a search
                // term, rarely edited in the middle.
                Keys.onLeftPressed: event => {
                    if (searchField.inputMethodComposing) { event.accepted = false; return }
                    if (root.helpOpen) { root.handleHelp(event); return }
                    if (root.contextActive) {
                        root.contextMove(-1)
                        event.accepted = true
                        return
                    }
                    event.accepted = root.grid
                    if (root.grid)
                        root.moveDirection("left")
                }
                Keys.onRightPressed: event => {
                    if (searchField.inputMethodComposing) { event.accepted = false; return }
                    if (root.helpOpen) { root.handleHelp(event); return }
                    if (root.contextActive) {
                        root.contextMove(1)
                        event.accepted = true
                        return
                    }
                    event.accepted = root.grid
                    if (root.grid)
                        root.moveDirection("right")
                }
                // Preserve the emoji group shortcuts; in lists Tab/Backtab select.
                Keys.onTabPressed: {
                    if (root.helpOpen || searchField.inputMethodComposing) return
                    if (root.contextActive) root.contextMove(1)
                    else if (root.mode.id === "emoji")
                        EmojiService.stepGroup(1)
                    else
                        root.moveDirection("right")
                }
                Keys.onBacktabPressed: {
                    if (root.helpOpen || searchField.inputMethodComposing) return
                    if (root.contextActive) root.contextMove(-1)
                    else if (root.mode.id === "emoji")
                        EmojiService.stepGroup(-1)
                    else
                        root.moveDirection("left")
                }
                // Shift+Delete: plain Delete edits the text, and this cannot be
                // undone.
                Keys.onDeletePressed: event => {
                    if (searchField.inputMethodComposing) { event.accepted = false; return }
                    if (root.helpOpen) { root.handleHelp(event); return }
                    if (root.contextActive) {
                        event.accepted = true
                    } else if (event.modifiers & Qt.ShiftModifier) {
                        root.forgetSelected()
                        event.accepted = true
                    } else {
                        event.accepted = false
                    }
                }
                // Context mode consumes Escape before the island closes.
                Keys.onEscapePressed: event => {
                    if (searchField.inputMethodComposing) { event.accepted = false; return }
                    if (root.helpOpen) { root.handleHelp(event); return }
                    event.accepted = root.contextActive
                    if (root.contextActive) root.closeContext()
                }

                // The query can be set from outside (a key that opens the launcher
                // in a mode). Typing breaks the `text` binding, so it is resynced
                // here, or the field would show a stale query.
                Connections {
                    target: LauncherService

                    function onQueryChanged(): void {
                        if (root.contextActive && root.contextQuery !== LauncherService.query)
                            root.closeContext()
                        if (root.helpOpen) LauncherService.helpOpen = false
                        if (searchField.text !== LauncherService.query)
                            searchField.text = LauncherService.query
                    }
                }

                // Only while the field is empty; it would draw over a typed sigil.
                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    elide: Text.ElideRight
                    text: root.contextActive ? Tr.t("Choose an action · C-k")
                        : LauncherService.universalMode ? Tr.t("Search apps, actions, settings…") : Tr.t("Search applications…")
                    visible: searchField.text === ""
                    color: Theme.launcherMuted
                    font: searchField.font
                }
            }

            Text {
                visible: !root.helpOpen && !root.contextActive && root.mode.id !== "apps" && !(LauncherService.universalMode && LauncherService.universalRequest.source === "all")
                    && root.width >= 520
                text: root.mode.label
                color: root.modeInk
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
                font.weight: Font.DemiBold
                Layout.maximumWidth: 75
                elide: Text.ElideRight
            }
            IconButton {
                neutral: !SettingsService.launcherButtonColors
                visible: SettingsService.launcherExtraActions && !root.helpOpen && !root.contextActive
                enabled: visible
                icon: "󰉋"
                iconColor: Theme.launcherInk("panel", "files", "")
                iconSize: 17
                accessibleName: Tr.t("Open Files (Ctrl+E)")
                keyboardFocusable: false
                onClicked: root.panelRequested("files")
            }
            IconButton {
                neutral: !SettingsService.launcherButtonColors
                visible: SettingsService.launcherHelpButton || root.helpOpen
                enabled: visible
                icon: "󰌶"
                accessibleName: Tr.t("Keyboard help · C-h")
                active: root.helpOpen
                keyboardFocusable: false
                onClicked: root.toggleHelp()
            }

            IconButton {
                neutral: !SettingsService.launcherButtonColors
                visible: (SettingsService.launcherExtraActions || LauncherService.previewRequested) && !root.helpOpen && !root.contextActive && !root.grid
                enabled: visible
                icon: "󰋽"
                active: LauncherService.previewRequested
                accessibleName: Tr.t("Toggle result preview (Alt+I)")
                keyboardFocusable: false
                onClicked: root.togglePreview()
            }

            // The selected app's contextual action follows the same pin state
            // as the dock. It keeps the search field and selection intact.
            IconButton {
                neutral: !SettingsService.launcherButtonColors
                Layout.preferredWidth: 32
                Layout.preferredHeight: 30
                visible: SettingsService.launcherExtraActions && !root.helpOpen && (!root.contextActive && root.selectedPinTarget !== "")
                enabled: visible
                icon: root.selectedPinned ? "󰐃" : "󰐅"
                active: root.selectedPinned
                accessibleName: root.selectedPinned ? Tr.t("Unpin selected app (Ctrl+O)")
                    : Tr.t("Pin selected app (Ctrl+O)")
                keyboardFocusable: false
                onClicked: root.toggleSelectedPin()
            }

            IconButton {
                neutral: !SettingsService.launcherButtonColors
                Layout.preferredWidth: 32
                Layout.preferredHeight: 30
                visible: !root.helpOpen && (root.contextActive || SettingsService.launcherExtraActions && root.contextAvailable)
                enabled: visible
                active: root.contextActive
                icon: "󰇙"
                accessibleName: Tr.t("Context actions (Ctrl+.)")
                keyboardFocusable: false
                onClicked: {
                    if (root.contextActive) root.closeContext()
                    else root.openContext(root.selectedEntry)
                }
            }

            // The skin tone every emoji that takes one is shown and copied in.
            // Its mark is the tone itself, on a raised hand; a click steps it.
            Text {
                visible: !root.helpOpen && (!root.contextActive && root.mode.id === "emoji")
                text: EmojiService.toneMarks[EmojiService.tone]
                font.family: Theme.fontFamily
                font.pixelSize: 18

                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -6
                    cursorShape: Qt.PointingHandCursor
                    onClicked: EmojiService.stepTone()
                }
            }
            Item {
                visible: enabled
                Layout.preferredWidth: enabled ? 30 : 0
                Layout.preferredHeight: 30
                opacity: enabled ? 1 : 0
                enabled: SettingsService.launcherClearButton && !root.helpOpen && !root.contextActive && searchField.text !== ""
                clip: true
                Behavior on opacity { MotionNumber { motionRole: "feedback" } }
                Text {
                    anchors.centerIn: parent
                    text: "×"
                    font.pixelSize: 22
                    color: clearMouse.containsMouse ? Theme.launcherText : Theme.launcherMuted
                }
                MouseArea {
                    id: clearMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        LauncherService.query = ""
                        searchField.forceActiveFocus()
                    }
                }
            }
        }
    }

}
