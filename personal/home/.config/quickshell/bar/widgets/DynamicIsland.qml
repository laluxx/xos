// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   D Y N A M I C   I S L A N D                                            │
// │   morphing centre capsule · hosts every island layer                     │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick

import Quickshell
import "../../theme"
import "../../services"
import "../island"
import "../modules"
import "../../components"
import "../../components/RenderGeometry.js" as Geometry
import "../../components/SpatialNavigation.js" as Spatial
import "../../components/MenuKeys.js" as MenuKeys
import "../../components/IslandActions.js" as Actions
import "../../theme/MorphGeometry.js" as Morph
import "../../components/IslandMotion.js" as PresentationMotion

// One capsule that changes shape to fit whatever it shows. IslandState picks
// the layer, this sizes the capsule for it, and a Loader swaps the contents;
// the shape retargets while the incoming content reveals. Outgoing panels
// are disposed immediately so their resource and input ownership ends.
Rectangle {
    id: root

    // Settings is a separate window owned by `shell.qml`; the request is
    // passed up.
    signal settingsRequested()
    signal settingRequested(string settingId)

    readonly property alias state: islandState
    readonly property bool expanded: islandState.expanded
    readonly property var focusStatus: ({
        allowed: root.keyboardAllowed,
        scopeActive: panelScope.activeFocus,
        entryFocused: islandState.openPanel === "launcher" && (panelLoader.item?.entryFocused ?? false),
        contentLoaded: panelLoader.item !== null,
        spatial: root.spatialNavigation,
        generation: panelScope.generation,
        navigationRevision: islandState.navigationRevision,
        transition: root.transitionPhase,
        canBack: islandState.canBack
    })

    // The island is drawn on every screen; one of them is the one being
    // worked on (`Bar.live`) and the rest are this shape at rest. Only the
    // live one opens anything, and `IslandState` is where that is enforced.
    property bool active: true
    // The bar may be unmapped; keep state/commands, release the visual subtree.
    property bool presentationDemand: true
    property bool keyboardAllowed: root.active && root.expanded
    readonly property bool spatialNavigation: islandState.openPanel === "controls"
        && !ControlsService.editing

    // While a note is open the island is the note: paper to the edge, with no
    // rim or padding.
    readonly property bool paper: islandState.openPanel === "notes" && NotesService.opened !== ""
    readonly property var paperNote: NotesService.entry(NotesService.opened)
    readonly property color paperColor: NotesService.paperOf(root.paperNote ? root.paperNote.tint : "yellow")
    // A module detail brings its own margins.
    readonly property int panelPad: root.paper
        ? 0 : (islandState.openPanel === "module" ? Theme.cardInset : Theme.panelPadding)

    // For the bar: attached, the notch fillets have to light with the island.
    readonly property bool hovered: hover.hovered
    // Lit where a click does something: the clock at rest. Not at rest in the
    // one-capsule style, where the band and the island are one shape and
    // cannot light separately; not the glance, which is drawn on the black
    // with a player's controls of its own; not over panels, which have their
    // own controls; and not while `landing` from one.
    readonly property bool lit: hover.hovered && !root.landing
        && islandState.layer === islandState.layerModules && !root.hosted
    // Solid, a floating island at rest is a shade off the black; on glass it
    // is the capsules' ground, since a lighter veil reads as another material.
    readonly property color surfaceColor: {
        if (islandState.openPanel === "launcher" && Theme.launcherOled) return Theme.launcherGround
        if (!Theme.solid)
            return root.lit ? Theme.islandGroundLit : Theme.islandGround
        if (root.lit)
            return Theme.islandSurfaceHover
        return SettingsService.notched ? Theme.islandGround : Theme.islandSurface
    }

    // ── HOSTED ──────────────────────────────────────────────────────────────
    //
    // In the one-capsule style the bar draws a band behind the island and puts
    // the sides on it. This flag only changes what the island paints at rest;
    // once it shows more than the clock, the band morphs into it
    // (`Bar.islandTaken`).
    property bool hosted: false

    // Width left between the bar's ends (`Bar.panelRoom`). Unconstrained by
    // default, so an island without a bar gets the size it asks for.
    property int roomForPanel: 100000
    property int roomForLauncher: 100000

    readonly property int overviewRows: Math.max(1, Math.min(HyprlandService.overviewRows, HyprlandService.overviewRowsShown))
    // The scratchpad tiles under the strip: a row of them and the gap before it
    // for every five.
    readonly property int overviewPadHeight: {
        const count = HyprlandService.overviewPads.length
        if (count === 0)
            return 0
        const rows = Math.ceil(count / HyprlandService.overviewColumns)
        return rows * HyprlandService.overviewRowHeight + 10
    }
    // The dashboard's height follows its tab (`DashboardPanel.heightWanted`).
    property int dashboardHeight: 560
    // The tab the dashboard opens on ("overview", "monitor", "system", "weather"), or "".
    property string dashboardStart: ""

    // ── PANEL SIZES ─────────────────────────────────────────────────────────
    //
    // Declared rather than measured: the island has to reach its final shape
    // before the panel inside it is loaded.
    readonly property var panelSizes: ({
        assistant: { width: 640, height: Math.min(670, root.roomForLauncher) },
        terminal: { width: Math.max(420, Math.min(1400, SettingsService.islandTerminalWidth)), height: Math.min(root.roomForLauncher, Math.max(250, Math.min(850, SettingsService.islandTerminalHeight))) },
        files: { width: Math.max(420, Math.min(1200, SettingsService.islandFilesWidth)), height: Math.min(root.roomForLauncher, Math.max(250, Math.min(850, SettingsService.islandFilesHeight))) },
        changelog: { width: Math.max(420, Math.min(1400, SettingsService.islandChangelogWidth)), height: Math.min(root.roomForLauncher, Math.max(250, Math.min(900, SettingsService.islandChangelogHeight))) },
        pomodoro: { width: 420, height: 230 },
        command:    { width: 740, height: Math.min(350, root.roomForLauncher) },
        reloadLog:  { width: 820, height: Math.min(460,root.roomForLauncher) },
        motionInspector: { width: 650, height: Math.min(400,root.roomForLauncher) },
        controls:   { width: ControlsService.panelWidth, height: ControlsService.panelHeight },
        appearance: root.appearanceSize,
        palette:    root.appearanceSize,
        stats:      { width: 940,  height: 614 },
        // Depends on the results when `launcherFits` is on.
        launcher:   { width: LauncherService.requestedPanelWidth,
                      height: Math.min(LauncherService.panelHeight, root.roomForLauncher) },
        wifi:       { width: 420,  height: 500 + root.connectivityTabsHeight },
        // The control centre's volume, opened out.
        sound:      { width: AudioService.panelWidth,
                      height: AudioService.panelHeight + root.connectivityTabsHeight },
        microphone: { width: AudioService.panelWidth, height: AudioService.microphoneHeight },
        nightlight: { width: SunsetService.panelWidth, height: SunsetService.panelHeight },
        power:      { width: SystemService.panelWidth, height: SystemService.panelHeight },
        record:     { width: RecorderService.panelWidth, height: RecorderService.panelHeight },
        brightness: { width: BrightnessService.panelWidth, height: BrightnessService.panelHeight },
        bluetooth:  { width: 420,  height: 500 + root.connectivityTabsHeight },
        session:    { width: 720,  height: SessionService.helpOpen ? Math.min(370, root.roomForLauncher) : 180 },
        // A program asking for root (`PolkitService`).
        auth:       { width: 460,  height: 236 },
        machines:   { width: 860,  height: 580 },
        // A row per server, from two to six before it scrolls.
        servers:    { width: ServersService.panelWidth, height: ServersService.panelHeight },
        screentime: { width: 940,  height: 614 },
        camera:     { width: CameraService.panelWidth, height: CameraService.panelHeight },
        player:     { width: SettingsService.mediaPanelLyrics && SettingsService.lyrics ? 980 : SettingsService.mediaPanelArtwork ? 620 : 420, height: 330 },
        // A row per creature, plus one for the next egg.
        pet:        { width: 560,  height: 205 + 62 * PetService.family.length },
        // The shelf of cards, or the game being played at its own size.
        games:      GamesService.playing !== ""
            ? GamesService.panelSize(GamesService.playing)
            : { width: GamesService.shelfWidth, height: GamesService.shelfHeight },
        // Declared by their services, which the panels read back for layout.
        notes:      { width: NotesService.panelWidth, height: NotesService.panelHeight },
        board:      { width: TasksService.panelWidth, height: TasksService.panelHeight },
        // The key sheet's columns come from the compositor's bind list.
        keys:       { width: ShortcutService.sheetWidth, height: ShortcutService.sheetHeight },
        packages:   { width: PackagesService.panelWidth, height: PackagesService.panelHeight },
        module:     root.moduleSize,
        // A tray item's menu, a row per entry.
        tray:       { width: TrayService.menuWidth, height: TrayService.menuHeight },
        overview:   { width: 1560, height: 72 + root.overviewRows * HyprlandService.overviewRowHeight
                                      + root.overviewPadHeight }
    })

    // The strip over Bluetooth, Wi-Fi and Sound (`ConnectivityTabs`): the
    // tab and the gap under it. Each of the three keeps its own size.
    readonly property int connectivityTabsHeight: Theme.segmentHeight + Theme.detailGap

    // One panel under two names (its two strips), so switching between them
    // slides instead of rebuilding. Fits five strip tiles and the large one.
    readonly property var appearanceSize: ({ width: 940, height: 196 })

    // A module's detail, sized from the catalogue.
    readonly property var moduleSize: ModuleService.openSize(ModuleService.openId)

    readonly property var panelSize:
        root.panelSizes[islandState.openPanel] ?? root.panelSizes.controls

    // The bar's limit: the whole bar, or a spread bar's room between its
    // sides, which hide instead for a panel wider than that (`Bar.crowded`).
    readonly property int panelWidth: Math.min(root.panelSize.width, root.roomForPanel)
    readonly property int panelHeight: root.panelSize.height

    // One entry per layer: the capsule's size and the padding inside it.
    readonly property var layerSizes: ({
        modules:      { width: ModuleService.restWidth, height: Theme.capsuleHeight, padding: 0 },
        summary:      { width: ModuleService.summaryWidth,
                        height: ModuleService.summaryHeight,
                        padding: 0 },
        osd:          { width: islandState.showingReload ? 320 : 260, height: Theme.capsuleHeight, padding: 10 },
        // Taller when the notification brings buttons.
        notification: { width: NotificationService.toastWidth,
                        height: NotificationService.toastHeight,
                        padding: NotificationService.toastPadding },
        panel:        { width: root.panelWidth, height: root.panelHeight, padding: Theme.panelPadding }
    })

    readonly property var size: root.layerSizes[islandState.layer] ?? root.layerSizes.modules

    // Off for the first frame so the island does not animate in from nothing
    // at startup.
    property bool animated: false

    // Attached, only the shape reaches up to the screen edge; the contents keep
    // their padding, so nothing already drawn moves.
    readonly property int notchPad: SettingsService.notched ? Theme.barTopMargin : 0

    readonly property var layerComponents: ({
        modules: restLayer,
        summary: summaryLayer,
        osd: osdLayer,
        notification: notificationLayer
    })

    readonly property var panelComponents: ({
        assistant: assistantPanel,
        terminal: terminalPanel, files: filesPanel, changelog: changelogPanel, pomodoro: pomodoroPanel,
        command: commandPanel,
        controls: controlsPanel,
        appearance: appearancePanel,
        palette: appearancePanel,
        launcher: launcherPanel,
        wifi: networkDetail,
        sound: soundDetail,
        microphone: microphoneDetail,
        nightlight: nightLightDetail,
        power: powerDetail,
        record: recordDetail,
        brightness: brightnessDetail,
        bluetooth: bluetoothDetail,
        stats: statsPanel,
        overview: overviewPanel,
        session: sessionPanel,
        auth: authPanel,
        machines: machinesPanel,
        servers: serversPanel,
        screentime: screenTimePanel,
        camera: cameraPanel,
        player: mediaPanel,
        pet: petPanel,
        games: gamesPanel,
        notes: notesPanel,
        board: boardPanel,
        keys: keysPanel,
        packages: packagesPanel,
        module: moduleDetail,
        reloadLog: reloadLogPanel,
        motionInspector: motionInspectorPanel,
        tray: trayMenu
    })

    // Only reconstructible panels enter history. Privileged prompts, module
    // details and a pending external picker must never be resurrected.
    readonly property var historyPanels: ["assistant", "controls", "launcher", "terminal", "files", "changelog", "motionInspector", "command", "appearance", "palette", "wifi", "bluetooth", "sound", "microphone", "brightness", "nightlight", "power", "player", "stats", "overview", "pomodoro", "keys", "packages", "machines", "servers", "screentime", "pet", "board"]
    readonly property bool canGoBack: islandState.canBack && !IslandFilesService.picking
    readonly property string transitionPhase: PresentationMotion.phase(islandState.expanded, !root.settled, root.contentMoving, panelLoader.item !== null, islandState.navigationFromExpanded)
    property int appliedNavigationRevision: -1

    function captureNavigationFocus(): void {
        const item = panelLoader.item
        if (!item) return
        const key = SettingsService.islandRestoreFocus && typeof item.navigationFocusKey === "function" ? item.navigationFocusKey() : ""
        const context = typeof item.navigationContext === "function" ? item.navigationContext() : {}
        islandState.rememberVisit(key, context)
    }

    function navigate(panel: string, kind: string, context: var): bool {
        if (LockService.locked || !root.active) return false
        if (["terminal", "files", "changelog"].includes(panel) && HyprlandService.superAt > 0) HyprlandService.superAt = -1
        // A card in the island asking for its piece's detail.
        if (panel === "media" || panel === "weather") {
            ModuleService.activate(panel)
            return true
        }
        if (!Object.prototype.hasOwnProperty.call(root.panelComponents, panel)) return false
        if (panel === "terminal" && context.sessionId && !IslandTerminalService.sessions.some(s => s.number === context.sessionId)) return false
        if (IslandFilesService.picking) {
            if (panel !== "files") IslandFilesService.cancel()
            islandState.clearHistory()
            kind = "open"
        }
        if (!root.historyPanels.includes(panel) || !root.historyPanels.includes(islandState.openPanel)) kind = "open"
        if (DesktopService.desktopFocused) DesktopService.leaveFocus()
        if (kind === "push") root.captureNavigationFocus()
        return islandState.open(panel, kind, context)
    }

    function open(panel: string): void { root.navigate(panel, "open", {}) }
    function push(panel: string, context = {}): bool { return root.navigate(panel, "push", context) }
    function replace(panel: string, context = {}): bool { return root.navigate(panel, "replace", context) }
    function back(): bool {
        if (LockService.locked || !root.active || !root.canGoBack) return false
        return islandState.back()
    }
    function backToControls(): void { if (!root.back()) root.open("controls") }

    function contextualActionAvailable(id: string, context: var): bool {
        const session = IslandTerminalService.selected
        const state = {panel:islandState.openPanel, locked:LockService.locked, enabled:SettingsService.islandContextActions && root.active,
            picking:IslandFilesService.picking, directory:IslandFilesService.directory,
            filesReady:IslandFilesService.shown && !IslandFilesService.busy && !IslandFilesService.error,
            filesWriting:IslandFilesService.writing, canStartTerminal:IslandTerminalService.canStart,
            hasSession:session !== null, verifiedDirectory:session?.cwd ?? "", directoryGrant:IslandTerminalService.directoryGrant !== ""}
        return Actions.available(id, state, context)
    }
    function contextualAction(id: string, context: var): bool {
        if (!root.contextualActionAvailable(id, context)) return false
        if (id === "files.openTerminal") {
            if (!IslandTerminalService.start(context.directory)) return false
            return root.push("terminal", {directory:context.directory, sessionId:IslandTerminalService.selected.number})
        }
        if (id !== "terminal.browseDirectory" || !IslandTerminalService.takeDirectory(context.directory)) return false
        return root.push("files", {directory:context.directory})
    }

    // Apply one-shot context only to the currently loaded entry. Back restores
    // focus and the saved view; it never replays a terminal start or a file
    // operation. A superseded request has no visual owner.
    function focusPanelEntry(): void {
        const item = panelLoader.item
        if (!root.keyboardAllowed || !panelLoader.enabled || panelLoader.status !== Loader.Ready || !item || !root.presentationDemand) return
        if (typeof item.focusEntry === "function") item.focusEntry()
    }

    function applyNavigation(): void {
        const entry = islandState.entry, item = panelLoader.item, revision = islandState.navigationRevision
        if (!entry || !item || panelLoader.status !== Loader.Ready || !panelLoader.enabled || !root.presentationDemand || !root.keyboardAllowed || revision === root.appliedNavigationRevision) return
        root.appliedNavigationRevision = revision
        if (entry.panelId === "files" && entry.context.directory && !IslandFilesService.picking)
            IslandFilesService.restoreView(entry.context.directory, entry.context.query ?? "")
        if (entry.panelId === "launcher" && islandState.navigationKind === "back" && entry.context.query && LauncherService.modeFor(entry.context.query).id === "desk")
            LauncherService.query = entry.context.query
        if (entry.panelId === "terminal" && entry.context.sessionId) {
            const session = IslandTerminalService.sessions.find(s => s.number === entry.context.sessionId)
            if (session) IslandTerminalService.select(session)
        }
        if (islandState.navigationKind === "back" && SettingsService.islandRestoreFocus && typeof item.restoreNavigationFocus === "function")
            item.restoreNavigationFocus(entry.focusKey)
        else root.focusPanelEntry()
    }

    function close(): void {
        if (IslandFilesService.picking && islandState.openPanel === "files") IslandFilesService.cancel()
        islandState.close()
    }

    function openLauncherMode(mode: string): bool {
        if (LockService.locked || !LauncherService.modes.some(item => item.id === mode)) return false
        if (mode === "clipboard" && !SettingsService.clipboardHistory) return false
        // A direct Super chord can arrive before the Super-release callback.
        // Mark this press consumed so the tap handler cannot undo the opening.
        if (HyprlandService.superAt > 0) HyprlandService.superAt = -1
        // Repeated native/IPC events must neither close the panel nor erase
        // text the user has already started typing.
        if (islandState.openPanel === "launcher" && LauncherService.inMode(mode)) {
            root.focusPanelEntry()
            return true
        }
        LauncherService.contextRequest = ""
        LauncherService.helpOpen = false
        LauncherService.contextOpen = false
        LauncherService.query = LauncherService.queryForMode(mode)
        root.open("launcher")
        Qt.callLater(() => { if (islandState.openPanel === "launcher") root.focusPanelEntry() })
        return islandState.openPanel === "launcher"
    }

    function openDefaultLauncher(): bool {
        if (LockService.locked || !root.active) return false
        if (HyprlandService.superAt > 0) HyprlandService.superAt = -1
        if (islandState.openPanel === "launcher") { root.focusPanelEntry(); return true }
        return root.openLauncherMode(LauncherService.defaultMode)
    }

    function openObjectContext(source: string, key: string): void {
        if (LockService.locked || !["workspaces", "notifications", "media"].includes(source)) return
        if (!root.openLauncherMode("universal")) return
        LauncherService.query = SettingsService.launcherPrefix("universal") + source + ": "
        LauncherService.contextRequest = key
    }

    function toggleApps(): void {
        if (LockService.locked) return
        if (HyprlandService.superAt > 0) HyprlandService.superAt = -1
        if (islandState.openPanel === "launcher") root.close()
        else root.openDefaultLauncher()
    }

    // Shortcuts toggle: the same key opens and closes.
    function toggle(panel: string): void {
        if (panel === "launcher") {
            root.toggleApps()
            return
        }
        if (islandState.openPanel === panel)
            root.close()
        else
            root.open(panel)
    }

    // Under everything the island holds; a note's paper is not glass.
    GlassSheen {
        shape: root
        visible: Theme.glass && !root.paper && !root.hosted && !(islandState.openPanel === "launcher" && Theme.launcherOled)
        edges: !SettingsService.notched
    }

    IslandState {
        id: islandState

        active: root.active
        onNavigationRevisionChanged: Qt.callLater(root.applyNavigation)
    }
    onKeyboardAllowedChanged: if (keyboardAllowed) Qt.callLater(root.applyNavigation)
    Shortcut {
        sequence: "Ctrl+Shift+Backspace"
        context: Qt.WindowShortcut
        enabled: root.keyboardAllowed && root.canGoBack
        autoRepeat: false
        onActivated: root.back()
    }

    // ── GLANCE ──────────────────────────────────────────────────────────────
    //
    // Hovering opens the summary after a short intent delay, leaving closes it
    // after a grace period, and a click opens the control centre. 80 ms is
    // under a perceptible wait but longer than a moving pointer spends
    // crossing the clock; the grace period stops a pointer on the edge from
    // flapping it open and shut.
    //
    // Re-entering cancels the close. A click holds the glance off until the
    // pointer leaves, so a just-dismissed panel is not replaced by the summary.
    // A HoverHandler rather than the MouseArea because it stays hovered over
    // the sides' own click targets.
    HoverHandler {
        id: hover
    }

    property bool summaryHeld: false

    readonly property bool restBusy: islandState.layer === islandState.layerModules
        && (collapsedLoader.item?.busy ?? false)

    readonly property bool canSummarise: root.presentationDemand && SettingsService.islandSummary
        && root.active
        && !root.summaryHeld
        && !root.landing
        && ModuleService.openId === ""
        && (islandState.layer === islandState.layerModules
            || islandState.layer === islandState.layerSummary)

    onCanSummariseChanged: {
        if (!root.canSummarise)
            islandState.summary = false
    }

    onRestBusyChanged: {
        if (root.restBusy)
            dwell.stop()
        else if (hover.hovered && !islandState.summary)
            dwell.restart()
    }

    Timer {
        id: dwell
        interval: 80
        onTriggered: {
            if (hover.hovered && root.canSummarise && !root.restBusy)
                islandState.summary = true
        }
    }

    // Set while the island shrinks back to rest from a panel, detail,
    // notification or OSD: opening the glance mid-morph would turn the shape
    // round halfway. The glance's own close is not a landing, since re-entering
    // should reverse it.
    property bool landing: false
    property string lastLayer: islandState.layerModules

    Connections {
        target: islandState

        function onLayerChanged(): void {
            if (islandState.layer === islandState.layerModules
                    && root.lastLayer !== islandState.layerSummary
                    && root.lastLayer !== islandState.layerModules) {
                root.landing = true
                Qt.callLater(root.checkLanded)
            }
            root.lastLayer = islandState.layer
        }
    }

    onSettledChanged: root.checkLanded()

    // Also called deferred: with motion off `settled` never changes, and the
    // glance would stay blocked.
    function checkLanded(): void {
        if (!root.landing || !root.settled || islandState.layer !== islandState.layerModules)
            return
        root.landing = false
        if (hover.hovered && !islandState.summary)
            dwell.restart()
    }

    Timer {
        id: grace
        interval: 260
        onTriggered: {
            if (!hover.hovered)
                islandState.summary = false
        }
    }

    Connections {
        target: hover

        function onHoveredChanged(): void {
            if (hover.hovered) {
                grace.stop()
                if (!islandState.summary)
                    dwell.restart()
            } else {
                dwell.stop()
                grace.restart()
                root.summaryHeld = false
            }
        }
    }

    // The destination stays declarative; a single clock drives both axes.
    readonly property size morphTarget: Qt.size(root.size.width, root.size.height + root.notchPad)
    readonly property int morphBudget: Theme.motionDuration("geometry", Theme.durationMorph)
    property var morphSegment: Morph.stationary({width:0,height:0})
    width: root.animated ? root.morphSegment.shown.width : root.morphTarget.width
    height: root.animated ? root.morphSegment.shown.height : root.morphTarget.height

    // A single output-local clock samples geometry and both visual tracks.
    // Only the live loader owns input; outgoing panel objects are destroyed.
    property var capsuleTrack: PresentationMotion.settled(1)
    property var panelTrack: PresentationMotion.settled(0)
    property var layerTrack: PresentationMotion.settled(1)
    property int panelDirection: 0
    readonly property bool contentMoving: capsuleTrack.running || panelTrack.running || layerTrack.running
    readonly property var morphCurve: Theme.motionSpline("geometry")
    readonly property string morphCurveKey: JSON.stringify([morphCurve,SettingsService.motionCurve])
    readonly property int revealBudget: Theme.motionDuration("enter", Math.round(160 * Theme.motion))
    readonly property int concealBudget: Theme.motionDuration("exit", Math.round(100 * Theme.motion))
    property bool profileMotion: false
    onActiveChanged: if (!active) profileMotion=false
    Connections {
        target: LockService
        function onLockedChanged(): void { if (LockService.locked) { root.profileMotion=false; root.motionProfile(true) } }
    }
    property var motionSamples: ({values:[],cursor:0,count:0})
    function motionProfile(reset: bool): var {
        if (reset) motionSamples={values:[],cursor:0,count:0}
        return PresentationMotion.statistics(motionSamples)
    }
    function syncCapsule(): void {
        if (!root.animated) return
        const target=islandState.expanded ? 0 : 1
        const time=root.presentationDemand ? (target ? revealBudget : concealBudget) : 0
        capsuleTrack=PresentationMotion.start(capsuleTrack,target,time,false)
    }
    function revealPanel(): void {
        panelDirection=islandState.navigationKind === "back" ? -1 : islandState.navigationFromExpanded ? 1 : 0
        panelTrack=PresentationMotion.start(panelTrack,1,root.animated && root.presentationDemand ? revealBudget : 0,true)
    }
    function settleContent(): void {
        capsuleTrack=PresentationMotion.settled(islandState.expanded ? 0 : 1)
        panelTrack=PresentationMotion.settled(panelLoader.active ? 1 : 0)
        layerTrack=PresentationMotion.settled(1)
    }
    onExpandedChanged: syncCapsule()
    onMorphTargetChanged: if (root.animated) Qt.callLater(root.retargetMorph)
    onPresentationDemandChanged: if (root.animated && !root.presentationDemand) {
        root.morphSegment = Morph.stationary({width:root.morphTarget.width,height:root.morphTarget.height})
        root.settleContent()
    }
    onMorphBudgetChanged: if (root.animated) {
        if (root.morphBudget === 0) root.retargetMorph()
        else Qt.callLater(root.retargetMorph)
    }
    onMorphCurveKeyChanged: if (root.animated) Qt.callLater(root.retargetMorph)
    onRevealBudgetChanged: if (root.animated) {
        if (revealBudget === 0) { panelTrack=PresentationMotion.settled(panelLoader.active?1:0); layerTrack=PresentationMotion.settled(1) }
        else {
            if (panelTrack.running) panelTrack=PresentationMotion.start(panelTrack,1,revealBudget,false)
            if (layerTrack.running) layerTrack=PresentationMotion.start(layerTrack,1,revealBudget,false)
        }
        if (!islandState.expanded) syncCapsule()
    }
    onConcealBudgetChanged: if (root.animated && islandState.expanded) syncCapsule()

    function retargetMorph(): void {
        const target = {width:root.morphTarget.width,height:root.morphTarget.height}
        const old = root.morphSegment
        root.morphSegment = Morph.retarget(old,target,root.presentationDemand ? root.morphBudget : 0,root.morphCurve,SettingsService.motionCurve)
        if (!root.morphSegment.pending) root.checkLanded()
    }

    // True once the morph has reached its target size.
    readonly property bool settled: !root.morphSegment.pending && root.width === root.size.width
        && root.height === root.size.height + root.notchPad
    // A pill at capsule height, a rounded card once a module makes it taller.
    radius: islandState.expanded && islandState.openPanel !== "module"
        ? Theme.radiusLarge
        : Math.min((root.size.height + root.notchPad) / 2, Theme.radiusLarge + 4)

    // In one capsule the band behind is the ground and covers the island
    // whole; a see-through island painted over it would double the glass.
    color: {
        if (root.paper)
            return root.paperColor
        if (islandState.openPanel === "launcher" && Theme.launcherOled)
            return Theme.launcherGround
        if (root.hosted && !Theme.solid)
            return "transparent"
        return islandState.expanded ? Theme.islandGround : root.surfaceColor
    }
    border.color: islandState.openPanel === "launcher" && Theme.launcherOled ? "#292929" : Theme.islandRim

    // No hairline in the one-capsule style: at rest the island's edges run
    // through the band's interior, and while growing the band is the outer
    // edge. `Bar.qml` draws the outline over both. Attached, `Bar.qml` draws
    // it too, down the fillets and open along the screen edge.
    readonly property bool inBand: root.hosted
    border.width: root.paper || root.inBand || SettingsService.notched ? 0 : 1
    clip: true

    // Attached, the upper corners go square: the curve is added outside the
    // island by NotchFillet, flaring away from it rather than cutting into it.
    topLeftRadius: SettingsService.notched ? 0 : root.radius
    topRightRadius: SettingsService.notched ? 0 : root.radius

    // These corners derive from the animated radius; animating them again
    // would restart a second animation on every frame.

    Component.onCompleted: {
        root.morphSegment = Morph.stationary({width:root.morphTarget.width,height:root.morphTarget.height})
        root.animated = true
        root.settleContent()
    }

    FrameAnimation {
        id: morphClock
        running: root.presentationDemand && root.animated && (root.morphSegment.pending || root.contentMoving)
        onTriggered: {
            const dt=frameTime*1000
            if (root.profileMotion) PresentationMotion.record(root.motionSamples,dt,512)
            if (root.morphSegment.pending) root.morphSegment = Morph.tick(root.morphSegment,dt)
            if (root.capsuleTrack.running) root.capsuleTrack=PresentationMotion.advance(root.capsuleTrack,dt)
            if (root.panelTrack.running) root.panelTrack=PresentationMotion.advance(root.panelTrack,dt)
            if (root.layerTrack.running) root.layerTrack=PresentationMotion.advance(root.layerTrack,dt)
            if (!root.morphSegment.pending) root.checkLanded()
        }
    }
    Behavior on radius {
        enabled: root.animated
        MotionNumber { motionRole: "selection"; legacyDuration: Theme.durationMedium; legacyEasing: Theme.easing }
    }
    Behavior on color { MotionColor { motionRole: "feedback" } }

    // ── COLLAPSED ───────────────────────────────────────────────────────────

    // An Item, not a second rounded rectangle, so the hover light and the
    // click target cover the whole island.
    Item {
        id: capsule

        anchors.fill: parent
        opacity: root.capsuleTrack.value
        visible: opacity > 0
        enabled: !islandState.expanded && root.presentationDemand

        // Declared before the layer so the layer's own controls (the media
        // play button) get clicks first; this still gets hover and the rest.
        MouseArea {
            id: capsuleMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                root.summaryHeld = true
                root.open("controls")
            }
        }

        Item {
            id: middle

            anchors.fill: parent

            // Fades each new layer in.
            Loader {
                id: collapsedLoader

                anchors.fill: parent
                // Attached, the contents are centred in the full height,
                // matching the bar's raised midline (`Bar.laneY`).
                anchors.topMargin: root.size.padding + root.notchPad / 2
                anchors.leftMargin: root.size.padding
                anchors.rightMargin: root.size.padding
                anchors.bottomMargin: root.size.padding + root.notchPad / 2
                active: root.presentationDemand && capsule.opacity > 0
                sourceComponent: active ? (root.layerComponents[islandState.layer] ?? restLayer) : null

                opacity: root.layerTrack.value
                onLoaded: root.layerTrack=PresentationMotion.start(root.layerTrack,1,root.animated && !islandState.expanded ? root.revealBudget : 0,true)
                onActiveChanged: if (!active) root.layerTrack=PresentationMotion.settled(1)
            }
        }
    }

    // ── EXPANDED ────────────────────────────────────────────────────────────

    // Keep the startup-critical focus boundary a native Qt type. The shared
    // policy is also used by components/PanelFocus.qml, but the island no
    // longer depends on discovery of that optional QML directory export.
    FocusScope {
        id: panelScope

        anchors.fill: parent
        readonly property bool keyboardAllowed: root.keyboardAllowed
        readonly property bool spatialEnabled: root.spatialNavigation
        readonly property Item contentRoot: panelLoader.item
        property int generation: 0
        focus: keyboardAllowed

        onContentRootChanged: Spatial.scheduleFallback(panelScope, Qt)
        onKeyboardAllowedChanged: Spatial.scheduleFallback(panelScope, Qt)
        onActiveFocusChanged: {
            Spatial.scheduleFallback(panelScope, Qt)
            if (activeFocus && islandState.openPanel === "launcher")
                Qt.callLater(() => { if (panelScope.activeFocus && islandState.openPanel === "launcher") root.focusPanelEntry() })
        }

        Keys.priority: Keys.AfterItem
        Keys.onEscapePressed: event => {
            if (panelScope.keyboardAllowed) root.close()
            else event.accepted = false
        }
        Keys.onPressed: event => {
            if (!panelScope.keyboardAllowed) return
            if (MenuKeys.dismiss(event, Qt)) {
                event.accepted = true
                root.close()
                return
            }
            const direction = MenuKeys.direction(event.key, event.modifiers, Qt)
            if (direction && Spatial.focusStep(panelScope, direction, Qt)) event.accepted = true
        }

        Loader {
            id: panelLoader

            // Layout uses the destination geometry, not the changing outer
            // capsule size. The outer clip reveals a stable panel instead of
            // resizing every delegate on every animation frame.
            readonly property var destination: Geometry.inner(root.panelWidth,
                root.panelHeight + root.notchPad, root.panelPad, root.notchPad)
            width: destination.width
            height: destination.height
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: root.panelPad + root.notchPad
            active: root.presentationDemand && islandState.expanded
            // Keyboard entry must not wait for the reveal animation.
            enabled: root.keyboardAllowed && active && (islandState.openPanel === "launcher" || root.panelTrack.value > 0.08)
            opacity: root.panelTrack.value
            transform: Translate {
                x: SettingsService.islandContentSlide ? PresentationMotion.offset(root.panelTrack.value,root.panelDirection,Math.min(16,Theme.panelPadding)) : 0
                y: SettingsService.islandContentSlide && root.panelDirection === 0 ? PresentationMotion.offset(root.panelTrack.value,-1,8) : 0
            }
            sourceComponent: active ? (root.panelComponents[islandState.openPanel] ?? controlsPanel) : null

            // Destroy closed panels immediately: session/auth actions and
            // service subscriptions must not survive merely for decoration.
            // Replacements enter only after their component has loaded.
            onLoaded: {
                root.revealPanel()
                Qt.callLater(root.applyNavigation)
            }
            onActiveChanged: if (!active) root.panelTrack=PresentationMotion.settled(0)
            onEnabledChanged: if (enabled) {
                Spatial.scheduleFallback(panelScope,Qt)
                Qt.callLater(root.applyNavigation)
            }
        }
    }

    // Swallows clicks on the panel background so they do not reach the
    // dismiss area covering the rest of the bar. On the control centre's
    // margin the right button arranges it, as it does between its blocks.
    MouseArea {
        anchors.fill: parent
        enabled: islandState.expanded
        acceptedButtons: Qt.AllButtons
        z: -1
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton && islandState.openPanel === "controls")
                ControlsService.edit(!ControlsService.editing)
        }
    }

    // ── LAYERS ──────────────────────────────────────────────────────────────

    Component {
        id: restLayer
        IslandRest {}
    }

    Component {
        id: summaryLayer
        IslandSummary {}
    }

    Component {
        id: moduleDetail
        DetailFace {
            moduleId: ModuleService.openId
            onClosed: root.close()
        }
    }

    Component {
        id: notificationLayer
        NotificationLayer {}
    }

    Component {
        id: osdLayer
        Item {
            OsdLayer {
                anchors.fill: parent
                icon: islandState.showingReload ? (islandState.reloadError ? "󰅚" : "󰑓") : islandState.transientIcon
                label: islandState.showingReload ? (islandState.reloadError ? Tr.t("Reload failed · see log") : Tr.t("Configuration reloaded")) : islandState.transientLabel
                progress: islandState.showingReload ? -1 : islandState.transientProgress
                warning: islandState.showingReload && islandState.reloadError
            }

            MouseArea {
                anchors.fill: parent
                enabled: islandState.showingReload && islandState.reloadError
                hoverEnabled: true
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: root.open("reloadLog")
            }
        }
    }

    Component {
        id: reloadLogPanel
        ReloadLogPanel {
            details: islandState.reloadLog
            onClosed: root.close()
        }
    }

    Component {
        id: controlsPanel
        ControlsPanel {
            onClosed: root.close()
            onPanelRequested: panel => root.push(panel)
            // Settings is a window, not a panel: close the island, then pass
            // the request up.
            onSettingsRequested: {
                root.close()
                root.settingsRequested()
            }
        }
    }

    Component {
        id: appearancePanel
        AppearancePanel {
            page: islandState.openPanel === "palette" ? "palette" : "wallpaper"
            onClosed: root.close()
            // Up and Down switch strips by panel name, so `page` follows
            // `openPanel`.
            onPanelRequested: panel => root.replace(panel)
        }
    }

    Component {
        id: terminalPanel
        TerminalPanel {
            canGoBack: root.canGoBack
            directoryAvailable: root.active && root.presentationDemand && root.keyboardAllowed && SettingsService.islandContextActions && !IslandFilesService.picking && !IslandFilesService.writing && IslandTerminalService.canRequestDirectory
            onClosed: root.close()
            onNavigationBack: root.back()
            onFilesRequested: directory => root.contextualAction("terminal.browseDirectory", {directory:directory})
        }
    }
    Component {
        id: filesPanel
        FilesPanel {
            canGoBack: root.canGoBack
            terminalAvailable: root.contextualActionAvailable("files.openTerminal", {directory:IslandFilesService.directory})
            onClosed: root.close()
            onNavigationBack: root.back()
            onTerminalRequested: directory => root.contextualAction("files.openTerminal", {directory:directory})
        }
    }
    Component {
        id: changelogPanel
        ChangelogPanel {
            canGoBack: root.canGoBack
            requestedCycle: islandState.entry?.context.cycle ?? 0
            onClosed: root.close()
            onNavigationBack: root.back()
        }
    }
    Component { id: pomodoroPanel; PomodoroPanel { onClosed: root.close() } }
    Component {
        id: assistantPanel
        AssistantPanel { canGoBack: root.canGoBack; onNavigationBack: root.back(); onClosed: root.close() }
    }
    Component {
        id: commandPanel
        CommandPanel { canGoBack: root.canGoBack; onNavigationBack: root.back(); onClosed: root.close() }
    }
    Component {
        id: motionInspectorPanel
        MotionInspectorPanel {
            id: inspector
            canGoBack: root.canGoBack
            profiling: root.profileMotion
            phase: root.transitionPhase
            onNavigationBack: root.back()
            onClosed: root.close()
            onStartRequested: { root.motionProfile(true); root.profileMotion=true }
            onStopRequested: root.profileMotion=false
            onRefreshRequested: reset => inspector.snapshot=root.motionProfile(reset)
        }
    }

    Component {
        id: launcherPanel
        LauncherPanel {
            onClosed: root.close()
            onSettingRequested: settingId => {
                root.close()
                root.settingRequested(settingId)
            }
            // `>` lists every panel, so the launcher hands the island over the
            // same way the control centre does.
            onPanelRequested: panel => root.push(panel)
            onContextPanelRequested: (panel, context) => root.push(panel, context)
            onSettingsRequested: {
                root.close()
                root.settingsRequested()
            }
        }
    }

    // Wi-Fi and Bluetooth are panels of their own rather than views inside the
    // control centre, because a panel's size is keyed on `openPanel`.
    Component {
        id: networkDetail
        NetworkDetail {
            onBack: root.backToControls()
            onPageRequested: panel => root.replace(panel)
        }
    }

    Component {
        id: soundDetail
        SoundDetail {
            onBack: root.backToControls()
            onPageRequested: panel => root.replace(panel)
        }
    }

    Component {
        id: microphoneDetail
        MicrophoneDetail { onBack: root.backToControls() }
    }

    Component {
        id: brightnessDetail
        BrightnessDetail { onBack: root.backToControls() }
    }

    Component {
        id: nightLightDetail
        NightLightDetail { onBack: root.backToControls() }
    }

    Component {
        id: powerDetail
        PowerDetail { onBack: root.backToControls() }
    }

    Component {
        id: recordDetail
        RecordDetail {
            onBack: root.backToControls()
            onDone: root.close()
        }
    }

    Component {
        id: bluetoothDetail
        BluetoothDetail {
            onBack: root.backToControls()
            onPageRequested: panel => root.replace(panel)
        }
    }

    Component {
        id: trayMenu
        TrayMenuPanel { onClosed: root.close() }
    }

    Component {
        id: statsPanel
        StatsPanel { onClosed: root.close() }
    }

    Component {
        id: mediaPanel
        MediaPanel { onClosed: root.close() }
    }

    Component {
        id: overviewPanel
        OverviewPanel { onClosed: root.close() }
    }

    Component {
        id: sessionPanel
        SessionPanel { onClosed: root.close() }
    }

    Component {
        id: authPanel
        AuthPanel {}
    }

    Component {
        id: machinesPanel
        MachinesPanel { onClosed: root.close() }
    }

    Component {
        id: serversPanel
        ServersPanel { onClosed: root.close() }
    }

    Component {
        id: screenTimePanel
        ScreenTimePanel { onClosed: root.close() }
    }

    Component {
        id: cameraPanel
        CameraPanel { onClosed: root.close() }
    }

    Component {
        id: petPanel
        PetPanel { onClosed: root.close() }
    }

    Component {
        id: gamesPanel
        GamesPanel { onClosed: root.close() }
    }

    Component {
        id: notesPanel
        NotesPanel { onClosed: root.close() }
    }

    Component {
        id: boardPanel
        BoardPanel { onClosed: root.close() }
    }

    Component {
        id: keysPanel
        KeysPanel { onClosed: root.close() }
    }

    Component {
        id: packagesPanel
        PackagesPanel { onClosed: root.close() }
    }

    // A module asking for a panel: the arcade's detail opening the arcade.
    Connections {
        target: ModuleService

        function onPanelRequested(panel: string): void {
            root.open(panel)
        }
    }
}
