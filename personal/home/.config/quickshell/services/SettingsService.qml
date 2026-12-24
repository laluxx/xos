// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   S E T T I N G S   S E R V I C E                                        │
// │   user preferences · defaults here, overrides on disk                    │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

pragma Singleton

import QtQuick
import Quickshell
import Quickshell.Io
import "../desktop/SpectrumPolicy.js" as Spectrum

// Every user preference. Defaults are the initialisers in `Store`; changes go
// to $XDG_STATE_HOME/quickshell/settings.json, outside the files `./setup`
// manages. JsonAdapter writes the file back on every change.
Singleton {
    id: root

    readonly property string stateDirectory:
        `${Quickshell.env("XDG_STATE_HOME") || Quickshell.env("HOME") + "/.local/state"}/quickshell`

    // ── ACCESS ──────────────────────────────────────────────────────────────

    readonly property alias islandReaderLogSize: config.islandReaderLogSize
    readonly property alias islandReaderFollowTail: config.islandReaderFollowTail
    readonly property alias islandContentSlide: config.islandContentSlide
    readonly property alias islandNavigationHistory: config.islandNavigationHistory
    readonly property alias islandRestoreFocus: config.islandRestoreFocus
    readonly property alias islandContextActions: config.islandContextActions
    readonly property alias islandTerminalSessions: config.islandTerminalSessions
    readonly property alias islandTerminalHistory: config.islandTerminalHistory
    readonly property alias islandTerminalColors: config.islandTerminalColors
    readonly property alias islandTerminalKeep: config.islandTerminalKeep
    readonly property alias islandTerminalCursor: config.islandTerminalCursor
    readonly property alias islandTerminalFont: config.islandTerminalFont
    readonly property alias islandTerminalRate: config.islandTerminalRate
    readonly property alias islandTerminalWidth: config.islandTerminalWidth
    readonly property alias islandTerminalHeight: config.islandTerminalHeight
    readonly property alias islandFilesHidden: config.islandFilesHidden
    readonly property alias islandFilesSort: config.islandFilesSort
    readonly property alias islandFilesDetails: config.islandFilesDetails
    readonly property alias islandFilesThumbnails: config.islandFilesThumbnails
    readonly property alias islandFilesBookmarks: config.islandFilesBookmarks
    readonly property alias islandFilesWidth: config.islandFilesWidth
    readonly property alias islandFilesHeight: config.islandFilesHeight
    readonly property alias islandChangelogFont: config.islandChangelogFont
    readonly property alias islandChangelogWidth: config.islandChangelogWidth
    readonly property alias islandChangelogHeight: config.islandChangelogHeight
    readonly property alias annotationOled: config.annotationOled
    readonly property alias annotationToolLabels: config.annotationToolLabels
    readonly property alias annotationToolbar: config.annotationToolbar
    readonly property alias annotationHints: config.annotationHints
    readonly property alias launcherSelectionStrength: config.launcherSelectionStrength
    readonly property alias launcherResultIcons: config.launcherResultIcons
    readonly property alias launcherArtwork: config.launcherArtwork
    readonly property alias islandHeaderTiles: config.islandHeaderTiles
    readonly property alias launcherSourceLabels: config.launcherSourceLabels
    readonly property alias launcherPinnedMarks: config.launcherPinnedMarks
    readonly property alias annotationBrush: config.annotationBrush
    readonly property alias clockFormat: config.clockFormat
    readonly property alias clockShowsDate: config.clockShowsDate
    readonly property alias clockShowsSeconds: config.clockShowsSeconds
    readonly property alias barHeight: config.barHeight
    readonly property alias barMargin: config.barMargin
    readonly property alias islandAttached: config.islandAttached
    readonly property alias barSideMargin: config.barSideMargin
    readonly property alias barStyle: config.barStyle
    readonly property alias barEverywhere: config.barEverywhere
    readonly property alias barHidden: config.barHidden
    readonly property alias barAutohide: config.barAutohide
    readonly property alias screenCorners: config.screenCorners
    readonly property alias gameMode: config.gameMode
    readonly property alias barLeft: config.barLeft
    readonly property alias barRight: config.barRight
    readonly property alias islandSummary: config.islandSummary
    readonly property alias lyrics: config.lyrics
    readonly property alias mediaCover: config.mediaCover
    readonly property alias mediaPanelArtwork: config.mediaPanelArtwork
    readonly property alias mediaPanelLyrics: config.mediaPanelLyrics
    readonly property alias mediaPanelSpin: config.mediaPanelSpin
    readonly property alias mediaPanelAccent: config.mediaPanelAccent
    readonly property alias mediaPanelExtras: config.mediaPanelExtras
    readonly property alias mediaPanelSeekStep: config.mediaPanelSeekStep
    readonly property alias mediaPanelRemaining: config.mediaPanelRemaining
    // "card" (the piece's card) or "panel" (the wide media panel).
    readonly property alias islandActivities: config.islandActivities
    readonly property alias chipShape: config.chipShape
    readonly property alias chipFigure: config.chipFigure
    readonly property alias chipHover: config.chipHover
    readonly property alias desktopWidgets: config.desktopWidgets
    readonly property alias desktopTheme: config.desktopTheme
    readonly property alias desktopOpacity: config.desktopOpacity
    readonly property alias desktopHidden: config.desktopHidden
    readonly property alias centreButtons: config.centreButtons
    readonly property alias centreTop: config.centreTop
    readonly property alias centreBlocks: config.centreBlocks
    readonly property alias centreColumns: config.centreColumns
    readonly property alias centreRows: config.centreRows
    readonly property alias centreToggles: config.centreToggles
    readonly property alias dockEnabled: config.dockEnabled
    readonly property alias dockPinned: config.dockPinned
    readonly property alias dockEdge: config.dockEdge
    readonly property alias dockAlignment: config.dockAlignment
    readonly property alias dockIconSize: config.dockIconSize
    readonly property alias dockMagnify: config.dockMagnify
    readonly property alias dockOpacity: config.dockOpacity
    readonly property alias dockGround: config.dockGround
    readonly property alias terminalGround: config.terminalGround
    readonly property alias superTapLauncher: config.superTapLauncher
    readonly property alias workspaceNumbersOnSuper: config.workspaceNumbersOnSuper
    readonly property alias volumeMax: config.volumeMax
    readonly property alias trayHidden: config.trayHidden
    readonly property alias notificationRules: config.notificationRules
    readonly property alias themeTargets: config.themeTargets
    readonly property alias calendarLinks: config.calendarLinks
    readonly property alias islandSpectrum: config.islandSpectrum
    readonly property alias weatherUnits: config.weatherUnits
    readonly property alias osk: config.osk
    readonly property alias dockRunning: config.dockRunning
    readonly property alias dockEverywhere: config.dockEverywhere
    readonly property alias dockAutohide: config.dockAutohide
    readonly property alias dockAutohideWindows: config.dockAutohideWindows
    readonly property alias dockLauncher: config.dockLauncher
    readonly property alias weatherPlace: config.weatherPlace
    readonly property alias wallpaperFavourites: config.wallpaperFavourites
    readonly property alias githubUser: config.githubUser
    readonly property alias markets: config.markets
    readonly property alias petStyle: config.petStyle
    readonly property alias launcherResults: config.launcherResults
    readonly property alias launcherOrder: config.launcherOrder
    readonly property alias launcherSearchUrl: config.launcherSearchUrl
    readonly property alias launcherFits: config.launcherFits
    readonly property alias launcherLegacyActions: config.launcherLegacyActions
    readonly property alias launcherLegacyFilters: config.launcherLegacyFilters
    readonly property alias launcherUniversalLimit: config.launcherUniversalLimit
    readonly property alias launcherPreviewMode: config.launcherPreviewMode
    readonly property alias launcherPreviewWidth: config.launcherPreviewWidth
    readonly property alias launcherAnnotations: config.launcherAnnotations
    readonly property alias launcherWidth: config.launcherWidth
    readonly property alias launcherDensity: config.launcherDensity
    readonly property alias launcherGlobalDefault: config.launcherGlobalDefault
    readonly property alias launcherGlobalFuzzy: config.launcherGlobalFuzzy
    readonly property alias launcherSourceBar: config.launcherSourceBar
    readonly property alias launcherGlobalWeb: config.launcherGlobalWeb
    readonly property alias launcherSearchLocations: config.launcherSearchLocations
    readonly property alias launcherSearchTop: config.launcherSearchTop
    readonly property alias launcherEnterHint: config.launcherEnterHint
    readonly property alias launcherOled: config.launcherOled
    readonly property alias launcherModeRail: config.launcherModeRail
    readonly property alias launcherExtraActions: config.launcherExtraActions
    readonly property alias launcherSubtitles: config.launcherSubtitles
    readonly property alias launcherButtonColors: config.launcherButtonColors
    readonly property alias launcherHelpButton: config.launcherHelpButton
    readonly property alias launcherClearButton: config.launcherClearButton
    readonly property alias launcherSemanticColors: config.launcherSemanticColors
    readonly property alias launcherIconTiles: config.launcherIconTiles
    readonly property alias launcherSelectionOutline: config.launcherSelectionOutline
    readonly property alias launcherSelectionMarker: config.launcherSelectionMarker
    readonly property alias launcherHoverSelect: config.launcherHoverSelect
    readonly property alias launcherSearchRound: config.launcherSearchRound
    readonly property alias launcherMotionSpeed: config.launcherMotionSpeed
    readonly property alias launcherKeepRecent: config.launcherKeepRecent
    readonly property alias launcherScrollbarAlways: config.launcherScrollbarAlways
    readonly property alias emojiTone: config.emojiTone
    readonly property alias cameraEnabled: config.cameraEnabled
    readonly property alias cameraEffect: config.cameraEffect
    readonly property alias cameraReactions: config.cameraReactions
    readonly property alias clipboardHistory: config.clipboardHistory
    readonly property alias clipboardKeep: config.clipboardKeep
    readonly property alias clipboardImages: config.clipboardImages
    readonly property alias clipboardWipeOnLock: config.clipboardWipeOnLock
    readonly property alias lockBlur: config.lockBlur
    readonly property alias lockClock: config.lockClock
    readonly property alias lockMusic: config.lockMusic
    readonly property alias lockMusicGround: config.lockMusicGround
    readonly property alias userName: config.userName
    readonly property alias userAvatar: config.userAvatar
    readonly property alias doNotDisturb: config.doNotDisturb
    readonly property alias osdStyle: config.osdStyle
    readonly property alias recorderAudio: config.recorderAudio
    readonly property alias captureNames: config.captureNames
    readonly property alias assistantVoiceEnabled: config.assistantVoiceEnabled
    // What a saved capture's name has after its time.
    readonly property string captureSuffix: root.captureNames === "time" ? "" : "_impasto"
    readonly property alias captureShape: config.captureShape
    readonly property alias captureKind: config.captureKind
    readonly property alias notesHandwriting: config.notesHandwriting
    readonly property alias deckOnEmpty: config.deckOnEmpty
    readonly property alias spectrumOnEmpty: config.spectrumOnEmpty
    readonly property alias perimeterSpectrum: config.perimeterSpectrum
    readonly property alias spectrumOverrides: config.spectrumOverrides
    readonly property alias spectrumPresets: config.spectrumPresets
    readonly property alias workspaceCount: config.workspaceCount
    readonly property alias workspaceMax: config.workspaceMax
    readonly property alias workspaceMode: config.workspaceMode
    readonly property alias workspaceNumbers: config.workspaceNumbers
    readonly property alias workspaceStyle: config.workspaceStyle
    readonly property alias workspaceApps: config.workspaceApps
    readonly property alias workspaceGrouped: config.workspaceGrouped
    readonly property alias workspaceWheel: config.workspaceWheel
    readonly property alias workspaceTrail: config.workspaceTrail
    readonly property alias workspaceSlidingIndicator: config.workspaceSlidingIndicator
    readonly property alias overviewScratchpads: config.overviewScratchpads
    readonly property alias motionScale: config.motionScale
    readonly property alias motionCurve: config.motionCurve
    readonly property alias motionOverrides: config.motionOverrides
    readonly property alias animationPreset: config.animationPreset
    readonly property alias windowShadow: config.windowShadow
    readonly property alias barShadow: config.barShadow
    readonly property alias dockShadow: config.dockShadow
    readonly property alias widgetShadow: config.widgetShadow
    readonly property alias windowGlass: config.windowGlass
    readonly property alias surfaceStyle: config.surfaceStyle
    readonly property alias desktopGround: config.desktopGround
    readonly property alias barSides: config.barSides
    readonly property alias awwwFormat: config.awwwFormat
    readonly property alias awwwLayer: config.awwwLayer
    readonly property alias awwwNamespace: config.awwwNamespace
    readonly property alias awwwNoCache: config.awwwNoCache
    readonly property alias awwwQuiet: config.awwwQuiet
    readonly property alias awwwDuration: config.awwwDuration
    readonly property alias awwwFps: config.awwwFps
    readonly property alias awwwStep: config.awwwStep
    readonly property alias awwwAngle: config.awwwAngle
    readonly property alias awwwBezier: config.awwwBezier
    readonly property alias awwwPosition: config.awwwPosition
    readonly property alias awwwInvertY: config.awwwInvertY
    readonly property alias awwwWaveWidth: config.awwwWaveWidth
    readonly property alias awwwWaveHeight: config.awwwWaveHeight
    readonly property alias awwwResize: config.awwwResize
    readonly property alias awwwFilter: config.awwwFilter
    readonly property alias awwwGravity: config.awwwGravity
    readonly property alias awwwFill: config.awwwFill
    readonly property alias pomodoroFocus: config.pomodoroFocus
    readonly property alias pomodoroBreak: config.pomodoroBreak
    readonly property alias pomodoroLong: config.pomodoroLong
    readonly property alias pomodoroRounds: config.pomodoroRounds
    readonly property alias pomodoroAuto: config.pomodoroAuto
    readonly property alias pomodoroSound: config.pomodoroSound
    readonly property alias wallpaperTransition: config.wallpaperTransition
    readonly property alias musicWallpaper: config.musicWallpaper
    readonly property alias musicWallpaperBlur: config.musicWallpaperBlur
    readonly property alias musicWallpaperSaturation: config.musicWallpaperSaturation
    readonly property alias musicWallpaperBrightness: config.musicWallpaperBrightness
    readonly property alias musicWallpaperZoom: config.musicWallpaperZoom
    readonly property alias musicWallpaperQuality: config.musicWallpaperQuality
    readonly property alias musicWallpaperDuration: config.musicWallpaperDuration
    readonly property alias greeting: config.greeting
    readonly property alias visualPreset: config.visualPreset
    readonly property alias roundingScale: config.roundingScale
    readonly property alias spacingScale: config.spacingScale
    readonly property alias paddingScale: config.paddingScale
    readonly property alias typeScale: config.typeScale
    readonly property alias fontFamily: config.fontFamily
    readonly property alias fontMono: config.fontMono
    readonly property alias notificationTimeout: config.notificationTimeout
    readonly property alias compositor: config.compositor
    readonly property alias keyboard: config.keyboard
    readonly property alias displays: config.displays
    readonly property alias keys: config.keys
    readonly property alias launcherPrefixes: config.launcherPrefixes
    readonly property alias cursorColor: config.cursorColor
    readonly property alias cursorSize: config.cursorSize
    readonly property alias shakeToFind: config.shakeToFind
    readonly property alias nightLight: config.nightLight
    readonly property alias nightTemperature: config.nightTemperature
    readonly property alias powerTileProfile: config.powerTileProfile
    readonly property alias brightnessBelowFloor: config.brightnessBelowFloor
    readonly property alias lidPolicy: config.lidPolicy
    readonly property alias idleLock: config.idleLock
    readonly property alias idleScreen: config.idleScreen
    readonly property alias idleSuspend: config.idleSuspend
    readonly property alias language: config.language

    // ── LAUNCHER PREFIXES ───────────────────────────────────────────────────
    //
    // The first character that selects each launcher mode. Stored as
    // overrides keyed by mode id, so a new mode needs no new key.
    readonly property var launcherPrefixDefaults: ({
        calculate: "=", desk: ">", windows: "@", timer: "!", clipboard: "'",
        emoji: ":", universal: "?"
    })

    function launcherPrefix(id: string): string {
        const kept = config.launcherPrefixes ?? ({})
        const chosen = kept[id]
        if (id === "universal") {
            // Adding a mode must not steal an existing profile's sigil.
            const occupied = Object.keys(root.launcherPrefixDefaults)
                .filter(other => other !== id).map(other => root.launcherPrefix(other))
            const candidates = [chosen, root.launcherPrefixDefaults[id], "#", ";", "%", "&", "+", "~", "^"]
            return candidates.find(value => typeof value === "string" && value.length === 1
                && !/[A-Za-z0-9\s]/.test(value) && !occupied.includes(value)) ?? "?"
        }
        if (typeof chosen === "string" && chosen.length === 1)
            return chosen
        return root.launcherPrefixDefaults[id] ?? ""
    }

    function setLauncherPrefix(id: string, sigil: string): void {
        const next = Object.assign({}, config.launcherPrefixes ?? ({}))
        if (sigil === "" || sigil === root.launcherPrefixDefaults[id])
            delete next[id]
        else
            next[id] = sigil
        config.launcherPrefixes = next
    }

    readonly property var clockFormats: [
        { id: "HH:mm", label: "24-hour", sample: "17:04" },
        { id: "hh:mm AP", label: "12-hour", sample: "05:04 PM" }
    ]

    // ── BAR LAYOUT ──────────────────────────────────────────────────────────
    //
    // The style is how the bar is drawn; the layout is what is on it, as two
    // lists either side of the island. Changing style keeps the layout.
    readonly property var barStyles: [
        { id: "grouped", label: "Grouped",    note: "The workspaces, the island and the modules together in the middle." },
        { id: "spread",  label: "Spread",     note: "The workspaces at one edge, the modules at the other, the island between them." },
        { id: "island",  label: "One island", note: "Everything inside a single capsule." },
        { id: "bezel",   label: "Bezel",      note: "A band across the whole top edge, with the island dropping out of its middle." }
    ]

    // The island is cut into the top edge: chosen, or the bezel, which is
    // always cut in.
    readonly property bool notched: config.islandAttached || config.barStyle === "bezel"

    // Used while `barLeft`/`barRight` are null. `workspaces` is the strip,
    // `tray` the applications' icons and `split` starts a new capsule; none is
    // a module. The tray is not drawn while it is empty.
    readonly property var barDefaults: ({
        left: ["workspaces"],
        right: ["assistant", "tray", "notifications", "network", "bluetooth", "volume", "battery"]
    })

    // An entry is a bare id, or `{ id, shape, figure, when }` when the piece
    // has its own look. Empty shape/figure follow `chipShape`/`chipFigure`;
    // `when: "running"` shows it only while active (`ModuleService.shows`).
    //
    // Copied out: JsonAdapter returns lists as Qt sequences, which fail
    // `Array.isArray` and would be mutated in place by a caller's filter.
    function barItems(side: string): var {
        const kept = side === "left" ? config.barLeft : config.barRight
        const list = kept ? Array.from(kept) : root.barDefaults[side]
        return list.map(entry => typeof entry === "string"
            ? { id: entry, shape: "", figure: "", when: "" }
            : { id: entry.id, shape: entry.shape ?? "", figure: entry.figure ?? "",
                when: entry.when ?? "" })
    }

    function barZone(side: string): var {
        return root.barItems(side).map(item => item.id)
    }

    function onBar(id: string): bool {
        return root.barZone("left").indexOf(id) >= 0
            || root.barZone("right").indexOf(id) >= 0
    }

    // Drops splits at either end or next to another split, which would draw
    // an empty capsule.
    function tidy(items: var): var {
        const out = []
        const idOf = item => typeof item === "string" ? item : item.id
        for (const item of items) {
            if (idOf(item) === "split" && (out.length === 0 || idOf(out[out.length - 1]) === "split"))
                continue
            out.push(item)
        }
        while (out.length > 0 && idOf(out[out.length - 1]) === "split")
            out.pop()
        return out
    }

    // Accepts ids or items; stores a bare id for any piece without its own
    // look.
    function setBarZone(side: string, items: var): void {
        const packed = root.tidy(items).map(item => {
            if (typeof item === "string")
                return item
            if ((item.shape ?? "") === "" && (item.figure ?? "") === "" && (item.when ?? "") === "")
                return item.id
            const out = { id: item.id }
            if (item.shape)
                out.shape = item.shape
            if (item.figure)
                out.figure = item.figure
            if (item.when)
                out.when = item.when
            return out
        })
        root.set(side === "left" ? "barLeft" : "barRight", packed)
    }

    // What may sit beside the time on the island while it runs. A module left
    // out still works on the bar; it just doesn't take a side of the island.
    // `privacy` is the microphone, camera or screen in use, which has no
    // module. A recording is always there, and is not on this list.
    readonly property var besideDefaults: ["privacy", "timer", "media", "machine"]
    // Every one the settings offer; the workspace is off until chosen.
    readonly property var besideChoices: ["privacy", "timer", "media", "machine", "workspace"]

    // A kept list predates any choice added since: one that is on by default
    // joins it once, and stays off if it is taken off after that. A list kept
    // before this was remembered saw the first four.
    function welcomeActivities(): void {
        const kept = config.islandActivities
        if (!kept)
            return
        const seen = config.islandActivitiesSeen
            ? Array.from(config.islandActivitiesSeen) : ["privacy", "timer", "media", "workspace"]
        const fresh = root.besideDefaults.filter(id => seen.indexOf(id) < 0 && Array.from(kept).indexOf(id) < 0)
        if (fresh.length === 0 && seen.length === root.besideChoices.length)
            return
        config.islandActivities = Array.from(kept).concat(fresh)
        config.islandActivitiesSeen = root.besideChoices.slice()
    }

    function beside(id: string): bool {
        const kept = config.islandActivities
        return (kept ? Array.from(kept) : root.besideDefaults).indexOf(id) >= 0
    }

    function setBeside(id: string, on: bool): void {
        const kept = config.islandActivities
        const next = (kept ? Array.from(kept) : root.besideDefaults.slice())
            .filter(other => other !== id)
        if (on)
            next.push(id)
        root.set("islandActivities", next)
        root.set("islandActivitiesSeen", root.besideChoices.slice())
    }

    // ── CHIPS ───────────────────────────────────────────────────────────────
    //
    // One shape and one figure mode for the whole bar; a piece may override
    // both (`barItems`). A module without a gauge draws its symbol in either
    // shape (`ModuleService.shapeOf`).
    readonly property var chipShapes: [
        { id: "icon", label: "Icon", note: "The symbol alone, small." },
        { id: "ring", label: "Ring", note: "The gauge, in a circle." }
    ]

    // How the workspace strip draws a workspace: shapes first, then the
    // number written out.
    readonly property var workspaceStyles: [
        { id: "dots", label: "Dots" },
        { id: "bars", label: "Bars" },
        { id: "rings", label: "Rings" },
        { id: "numbers", label: "Numbers" },
        { id: "roman", label: "Roman" },
        { id: "kanji", label: "Kanji" },
        { id: "greek", label: "Greek" }
    ]

    readonly property var chipFigures: [
        { id: "off",   label: "No",       note: "No figure beside it" },
        { id: "hover", label: "On hover", note: "The figure opens under the pointer" },
        { id: "on",    label: "Always",   note: "The figure always beside it" }
    ]

    // What resting the pointer on a piece does while its figure is "On hover":
    // the piece widens, or a small card drops from the bar under it.
    readonly property var chipHovers: [
        { id: "widen", label: "Inline", note: "The figure opens beside the piece" },
        { id: "card", label: "Pill", note: "A small pill drops from the bar under the piece" }
    ]

    // No writes until the file has been read: `onAdapterUpdated` writes the
    // whole adapter, so an early `set` would overwrite every stored preference
    // with defaults. A second shell instance sharing the file makes the race
    // easy to hit. Refused writes are dropped, not queued, since a queue could
    // replay over a file another instance has written since.
    property bool arrived: false

    // No settings file existed at startup; `ProfileService` then starts on
    // the first bundled profile.
    property bool fresh: false

    function set(key: string, value: var): void {
        if (config[key] === undefined) {
            console.warn("Unknown setting:", key)
            return
        }
        if (!root.arrived) {
            console.warn("Settings not read yet; refusing to write", key)
            return
        }
        if (key === "islandNavigationHistory") {
            if (typeof value !== "number" || !Number.isFinite(value)) return
            value = Math.max(0, Math.min(16, Math.round(value)))
        }
        if (key === "islandReaderLogSize") {
            if (typeof value !== "number" || !Number.isFinite(value)) return
            value = Math.max(10, Math.min(24, Math.round(value)))
        }
        if (key === "islandTerminalCursor" && !["underline", "block", "bar"].includes(value)) return
        if (key === "mediaPanelSeekStep") {
            if (typeof value !== "number" || !Number.isFinite(value)) return
            value = Math.max(1, Math.min(30, Math.round(value)))
        }
        if (key === "launcherMotionSpeed") {
            if (typeof value !== "number" || !Number.isFinite(value)) return
            value = Math.max(50, Math.min(150, Math.round(value)))
        }
        config[key] = value
    }

    // Visualizer-only quick profiles. No shell profile switch, no override
    // changes, and no persistent second copy of the live configuration.
    property var visualizerUndo: null
    readonly property string visualizerProfile: Spectrum.activeProfile(root.perimeterSpectrum)
    readonly property string namedVisualizerProfile: Spectrum.namedProfile(root.perimeterSpectrum,root.spectrumOverrides,root.spectrumPresets)
    readonly property string visualizerProfileLabel: root.namedVisualizerProfile || root.visualizerProfile
    readonly property bool canUndoVisualizer: root.arrived && root.visualizerUndo !== null
        && Spectrum.sameSnapshot(root.visualizerUndo.after, Spectrum.snapshot(root.perimeterSpectrum,root.spectrumOverrides))
    function visualizerProfileAction(action: string): bool {
        if (!root.arrived) return false
        if (action === "profile-undo") {
            if (!root.canUndoVisualizer) return false
            const previous = root.visualizerUndo.before
            root.visualizerUndo = null
            root.set("perimeterSpectrum", previous.base)
            root.set("spectrumOverrides", previous.overrides)
            return true
        }
        const current = Spectrum.snapshot(root.perimeterSpectrum,root.spectrumOverrides)
        const id = action === "profile-next" ? Spectrum.nextProfile(current.base,1)
            : action === "profile-previous" ? Spectrum.nextProfile(current.base,-1) : action.slice(8)
        const next = Spectrum.profileOptions(current.base,id)
        if (!next) return false
        return root.commitVisualizerProfile(Spectrum.snapshot(next,current.overrides))
    }
    function commitVisualizerProfile(next: var): bool {
        if (!root.arrived || !next) return false
        const current = Spectrum.snapshot(root.perimeterSpectrum,root.spectrumOverrides)
        const after = Spectrum.snapshot(next.base,next.overrides)
        if (Spectrum.sameSnapshot(current,after)) return true
        root.visualizerUndo = {before:current,after:after}
        root.set("perimeterSpectrum",after.base)
        if (JSON.stringify(current.overrides) !== JSON.stringify(after.overrides))
            root.set("spectrumOverrides",after.overrides)
        return true
    }
    function applyVisualizerPreset(name: string): bool {
        const entry = Spectrum.presetLibrary(root.spectrumPresets).find(p => p.name === name)
        return entry ? root.commitVisualizerProfile(entry) : false
    }

    // ── PROFILES ────────────────────────────────────────────────────────────
    //
    // A profile is every key except these, which belong to the machine or
    // the person: kept across switches, left out of exports and untouched by
    // Reset. The recorder and capture entries are last-used state.
    readonly property var machineKeys: [
        "displays", "lidPolicy", "workspaceMode", "workspaceNumbers",
        "userName", "userAvatar", "language", "keyboard", "weatherPlace", "githubUser", "markets",
        "emojiTone", "launcherKeepRecent", "spectrumPresets",
        "doNotDisturb", "nightLight", "nightTemperature", "barHidden", "desktopHidden",
        "gameMode", "powerTileProfile", "brightnessBelowFloor", "themeTargets", "calendarLinks",
        "cameraEnabled", "cameraEffect", "cameraReactions", "wallpaperFavourites",
        "recorderAudio", "captureShape", "captureKind", "awwwFormat", "awwwLayer", "awwwNamespace", "awwwNoCache", "awwwQuiet"
    ]

    // A Store never read from disk: its initialisers are the defaults.
    readonly property Store pristine: Store {}

    // Enumerating a QML object yields its properties, methods and `objectName`.
    readonly property var storedKeys: {
        const out = []
        for (const key in root.pristine) {
            if (key !== "objectName" && typeof root.pristine[key] !== "function")
                out.push(key)
        }
        return out
    }

    readonly property var profileKeys:
        root.storedKeys.filter(key => root.machineKeys.indexOf(key) < 0)

    // Type tag for matching a loaded value against its default. Lists come
    // back as Qt sequences (see `barItems`), so test the JSON form.
    function shapeOf(value: var): string {
        if (value === null || value === undefined)
            return "null"
        if (typeof value !== "object")
            return typeof value
        return JSON.stringify(value).charAt(0) === "[" ? "list" : "map"
    }

    // Whether `value` can replace this key's default. A null default (an
    // unarranged layout) accepts null, a list or a map; numbers must be finite.
    function accepts(key: string, value: var): bool {
        const wanted = root.shapeOf(root.pristine[key])
        const given = root.shapeOf(value)
        if (wanted === "null")
            return given === "null" || given === "list" || given === "map"
        if (given === "number" && !Number.isFinite(value))
            return false
        return wanted === given
    }

    // Deep copy as plain data, so callers never hold the store's objects.
    function copy(value: var): var {
        return value === undefined ? null : JSON.parse(JSON.stringify(value))
    }

    // Every profile key, from `values` where valid and from the defaults
    // otherwise, so a switch never inherits the previous profile's values.
    function complete(values: var): var {
        const given = values ?? ({})
        const out = {}
        for (const key of root.profileKeys) {
            const taken = Object.prototype.hasOwnProperty.call(given, key)
                && root.accepts(key, given[key])
            const value = taken ? given[key] : root.pristine[key]
            out[key] = key === "islandNavigationHistory" ? Math.max(0, Math.min(16, Math.round(value)))
                : key === "islandReaderLogSize" ? Math.max(10, Math.min(24, Math.round(value)))
                : key === "islandTerminalCursor" && !["underline","block","bar"].includes(value) ? "underline" : root.copy(value)
        }
        return out
    }

    // The active profile, as plain data.
    function snapshot(): var {
        const out = {}
        for (const key of root.profileKeys)
            out[key] = root.copy(config[key])
        return out
    }

    // Applies a profile in one turn so the file is written once (`saver`).
    // Hyprland keeps the previous profile's values until reloaded; the caller
    // handles that (`CompositorService.reassert`).
    function adopt(values: var): bool {
        if (!root.arrived) {
            console.warn("Settings not read yet; refusing to adopt a profile")
            return false
        }
        root.visualizerUndo = null
        const next = root.complete(values)
        for (const key of root.profileKeys)
            config[key] = next[key]
        return true
    }

    // Resets the active profile to defaults; machine keys are kept.
    function reset(): void {
        root.adopt({})
    }

    // A new desk types in the machine's layout, the one systemd-localed wrote
    // for the console and the login screen, rather than in input.lua's `us`.
    // Read into the first write, so nothing can reload over it.
    readonly property FileView machineKeyboard: FileView {
        path: "/etc/X11/xorg.conf.d/00-keyboard.conf"
        blockLoading: true
        printErrors: false
    }

    function machineLayout(): var {
        const text = root.machineKeyboard.text()
        const layout = /^\s*Option\s+"XkbLayout"\s+"([^"]+)"/m.exec(text)
        if (!layout)
            return ({})
        const found = { "input:kb_layout": layout[1] }
        const options = /^\s*Option\s+"XkbOptions"\s+"([^"]*)"/m.exec(text)
        const switches = options ? options[1].split(",").filter(o => o.startsWith("grp:")) : []
        if (switches.length > 0)
            found["input:kb_options"] = switches.join(",")
        return found
    }

    // ── STORAGE ─────────────────────────────────────────────────────────────

    readonly property FileView file: FileView {
        path: `${root.stateDirectory}/settings.json`
        watchChanges: true

        onFileChanged: reload()
        // Deferred to the end of the turn: calling `writeAdapter()` twice in
        // one turn reads back a stale `var` value and loses the second
        // change. Coalescing also means one write per turn (`adopt()`).
        onAdapterUpdated: saver.restart()
        onLoaded: {
            root.arrived = true
            root.welcomeActivities()
            // A ground named "frosted" is read as glass, and an empty one,
            // which followed the bar's, takes the bar's.
            for (const key of ["surfaceStyle", "desktopGround", "dockGround"])
                if (config[key] === "frosted")
                    config[key] = "glass"
            for (const key of ["desktopGround", "dockGround"])
                if (config[key] === "")
                    config[key] = config.surfaceStyle
            // The dock shared the bar's shadow before it had its own.
            if (!/"dockShadow"/.test(file.text()))
                config.dockShadow = config.barShadow
            // One island spanning the screen is the bezel now.
            if (/"barFullWidth":\s*true/.test(file.text()) && config.barStyle === "island")
                config.barStyle = "bezel"
        }
        // First run: write the defaults, which then count as read.
        onLoadFailed: error => {
            if (error === FileViewError.FileNotFound) {
                root.fresh = true
                config.keyboard = root.machineLayout()
                root.arrived = true
                writeAdapter()
            }
        }

        readonly property Timer saver: Timer {
            interval: 0
            onTriggered: root.file.writeAdapter()
        }

        Store {
            id: config
        }
    }

    // ── SCHEMA ──────────────────────────────────────────────────────────────
    //
    // Declared once, instantiated twice: `config` is read from the file and
    // `pristine` holds the defaults.
    component Store: JsonAdapter {
        // Saved only on an explicit brush-default action, not during drags.
        property int islandReaderLogSize: 12
        property bool islandReaderFollowTail: true
        property bool islandContentSlide: true
        property int islandNavigationHistory: 8
        property bool islandRestoreFocus: true
        property bool islandContextActions: true
        property int islandTerminalSessions: 4
        property int islandTerminalHistory: 1000
        property bool islandTerminalColors: true
        property bool islandTerminalKeep: true
        property string islandTerminalCursor: "underline"
        property int islandTerminalFont: 14
        property int islandTerminalRate: 30
        property int islandTerminalWidth: 900
        property int islandTerminalHeight: 480
        property bool islandFilesHidden: false
        property string islandFilesSort: "name"
        property bool islandFilesDetails: true
        property bool islandFilesThumbnails: false
        property var islandFilesBookmarks: []
        property int islandFilesWidth: 720
        property int islandFilesHeight: 520
        property int islandChangelogFont: 15
        property int islandChangelogWidth: 840
        property int islandChangelogHeight: 570
        property bool annotationOled: true
        property bool annotationToolLabels: false
        property bool annotationToolbar: true
        property bool annotationHints: true
        property int launcherSelectionStrength: 10
        property bool launcherResultIcons: true
        property bool launcherArtwork: false
        property bool islandHeaderTiles: false
        property bool launcherSourceLabels: false
        property bool launcherPinnedMarks: false
        property var annotationBrush: ({})
        property string clockFormat: "HH:mm"
        property bool clockShowsDate: false
        property bool clockShowsSeconds: false

        // Capsule height and distance from the top edge. Every other bar
        // metric derives from `barHeight`.
        property int barHeight: 32
        property int barMargin: 16

        // A notch flush with the top edge instead of a floating capsule.
        property bool islandAttached: false

        property int barSideMargin: 18

        // A bar on every screen, or only on the one being worked on. The
        // surface is on every screen either way: this is whether it paints.
        property bool barEverywhere: true

        // Zen: the bar off the screen and its band given to the windows; the
        // island still comes down for what it has to show.
        property bool barHidden: false
        // Hide until pointed at: the bar waits above the screen and the top
        // edge brings it down.
        property bool barAutohide: false

        // Every screen's four corners rounded off in black.
        property bool screenCorners: false

        // Game mode: no animations, blur, shadow or glass on the compositor,
        // over whatever the rest of the settings say.
        property bool gameMode: false

        // Four shadows, one per layer: Hyprland's under the windows, the
        // shell's under the bar, the dock and the desk's widgets.
        property bool windowShadow: false
        property bool barShadow: false
        property bool dockShadow: false
        property bool widgetShadow: false

        // hyprglass. Dimmed in the settings when the plugin is not built;
        // `CompositorService` pushes it at login and after every reload.
        property bool windowGlass: false

        // The island's and the bar's ground: "classic" solid black,
        // "glass", the terminal's ground over the compositor's blur, or
        // "liquid", a clear frost over it (`Theme.islandGround`).
        property string surfaceStyle: "classic"

        // The desktop widgets' ground, as above.
        property string desktopGround: "classic"

        // The bar's sides: "capsule", each group in a capsule, or "bare",
        // the icons on the wallpaper. The one-capsule style has its band.
        property string barSides: "capsule"

        // Row id from `WallpaperService.transitions`; `random` picks anew on
        // each change.
        property string awwwFormat: "argb"
        property string awwwLayer: "background"
        property string awwwNamespace: ""
        property bool awwwNoCache: false
        property bool awwwQuiet: false
        property real awwwDuration: 1.2
        property int awwwFps: 60
        property int awwwStep: 8
        property real awwwAngle: 45
        property string awwwBezier: "0.54,0,0.34,0.99"
        property string awwwPosition: "center"
        property bool awwwInvertY: false
        property int awwwWaveWidth: 20
        property int awwwWaveHeight: 20
        property string awwwResize: "crop"
        property string awwwFilter: "Lanczos3"
        property string awwwGravity: "center"
        property string awwwFill: "000000"
        property int pomodoroFocus: 25
        property int pomodoroBreak: 5
        property int pomodoroLong: 15
        property int pomodoroRounds: 4
        property bool pomodoroAuto: false
        property bool pomodoroSound: true
        property string wallpaperTransition: "wipe"

        // Opt-in, profile-scoped artwork backdrop; the normal wallpaper is retained.
        property bool musicWallpaper: false
        property real musicWallpaperBlur: 0.72
        property real musicWallpaperSaturation: 0.15
        property real musicWallpaperBrightness: -0.22
        property real musicWallpaperZoom: 1.0
        property string musicWallpaperQuality: "balanced"
        property int musicWallpaperDuration: 850

        // Row id from `ThemeService.greetings`; `random` is picked by `fa` on
        // each run.
        property string greeting: "random"

        // One of `barStyles`.
        property string barStyle: "grouped"

        // Ids either side of the island; null means `barDefaults`.
        property var barLeft: null
        property var barRight: null

        // Hovering the island opens the glance; a click still opens the
        // control centre.
        property bool islandSummary: true

        // The playing track's lyrics, looked up on lrclib.net while
        // something on screen shows them.
        property bool lyrics: true

        // The cover's shape everywhere: "rectangle" or "circle".
        property string mediaCover: "rectangle"
        property bool mediaPanelArtwork: true
        property bool mediaPanelLyrics: true
        property bool mediaPanelSpin: false
        property bool mediaPanelAccent: true
        property bool mediaPanelExtras: false
        property int mediaPanelSeekStep: 5
        property bool mediaPanelRemaining: false

        // Null means `besideDefaults`.
        property var islandActivities: null
        // The choices there were when that list was kept, so one added since
        // can join it once (`welcomeActivities`).
        property var islandActivitiesSeen: null

        // One of `chipShapes` and one of `chipFigures`.
        property string chipShape: "icon"
        property string chipFigure: "on"
        // One of `chipHovers`.
        property string chipHover: "widen"

        property int launcherResults: 7

        // Order with an empty query: `recent` ranks by launch count with
        // decay; otherwise alphabetical.
        property string launcherOrder: "recent"
        // The web search row opens this followed by the text, URL-encoded.
        property string launcherSearchUrl: "https://www.google.com/search?q="

        // Fit the island to the number of results instead of a fixed-height
        // list. Off by default: a list that holds still is easier to aim at.
        // `launcherResults` caps it either way.
        property bool launcherFits: false
        property bool launcherLegacyActions: true
        property bool launcherLegacyFilters: true
        property bool launcherScrollbarAlways: false
        property int launcherUniversalLimit: 8
        property string launcherPreviewMode: "off"
        property int launcherPreviewWidth: 900
        property bool launcherAnnotations: true
        property int launcherWidth: 600
        property string launcherDensity: "normal"
        property bool launcherGlobalDefault: true
        property bool launcherGlobalFuzzy: true
        property bool launcherSourceBar: false
        property bool launcherGlobalWeb: false
        property bool launcherSearchLocations: true
        property bool launcherSearchTop: false
        property bool launcherEnterHint: false
        property bool launcherOled: true
        property bool launcherModeRail: false
        property bool launcherExtraActions: false
        property bool launcherSubtitles: true
        property bool launcherButtonColors: false
        property bool launcherHelpButton: false
        property bool launcherClearButton: false
        property bool launcherSemanticColors: false
        property bool launcherIconTiles: false
        property bool launcherSelectionOutline: false
        property bool launcherSelectionMarker: false
        property bool launcherHoverSelect: true
        property bool launcherSearchRound: true
        property int launcherMotionSpeed: 85
        property bool launcherKeepRecent: false

        // Skin tone for emoji that have one: 0 is the default yellow, 1 to 5
        // light to dark. The person's, so it stays with the machine.
        property int emojiTone: 0

        // ── CAMERA ──────────────────────────────────────────────────
        //
        // Off takes the virtual camera away from every program. Off until
        // switched on, since a call with effects costs a core.
        property bool cameraEnabled: false

        // One of `CameraService.effects`.
        property string cameraEffect: "natural"

        // The gestures that set off a reaction, by `CameraService.reactions` id.
        property var cameraReactions: ["thumbsup", "heart", "peace", "thumbsdown", "horns", "ok"]

        // ── CLIPBOARD ───────────────────────────────────────────────
        //
        // Off stops the watcher, not just the list.
        property bool clipboardHistory: true

        // Payloads are stored as separate files, so the index stays small.
        property int clipboardKeep: 200

        property bool clipboardImages: true

        // Password-manager copies are never stored regardless
        // (`clipboard.py`).
        property bool clipboardWipeOnLock: false

        // Enough to make text unreadable, no more.
        property int lockBlur: 32

        // "stacked", hours over minutes as the login screen draws them, or
        // "inline".
        property string lockClock: "stacked"

        // What is playing on the lock: "lyrics" (the player and its lyrics),
        // "player" or "off". Behind the lock: the "cover" blurred while music
        // plays and the desktop otherwise, the "desktop" (a screenshot,
        // blurred), or the "wallpaper", so nothing that was open shows.
        property string lockMusic: "lyrics"
        property string lockMusicGround: "cover"

        // Empty means read from the system: the passwd full name and
        // `~/.face` (`AccountService`).
        property string userName: ""
        property string userAvatar: ""

        // Persisted so silent mode survives a restart.
        property bool doNotDisturb: false

        // Where a change of state is announced: "island" (the island's
        // readout), "notification" (a notification, with levels such as the
        // volume staying on the island) or "off".
        property string osdStyle: "island"

        property bool recorderAudio: false
        // Saved screenshots, recordings and photos: "impasto" names them
        // by their time and `_impasto`, "time" by their time alone.
        property string captureNames: "impasto"
        // Spoken answers for the Ask island.
        property bool assistantVoiceEnabled: true

        // The capture surface reopens on its last shape and kind. The
        // destination is not stored: it resets to saving a file.
        property string captureShape: "region"
        property string captureKind: "photo"

        // Note bodies in the handwriting font instead of the UI font.
        property bool notesHandwriting: true

        // Show edge note decks only on empty workspaces.
        property bool deckOnEmpty: false

        // Show the spectrum only on empty workspaces.
        property bool spectrumOnEmpty: false
        // Partial maps from older profiles are normalized by SpectrumPolicy.
        property var perimeterSpectrum: ({ enabled: true })
        property var spectrumOverrides: []
        property var spectrumPresets: []

        // Dots always shown, and the total number of workspaces. Workspaces
        // past `workspaceCount` still show while occupied.
        property int workspaceCount: 5
        property int workspaceMax: 10
        // `shared`: every screen shares the same workspaces. `screen`: each
        // has ten of its own, the main screen 1–10 and the rest after it.
        property string workspaceMode: "shared"
        // "block": a screen numbers its own ten from 1; "real": every workspace
        // shows its own number, so 23 reads as 23.
        property string workspaceNumbers: "block"
        // How the strip draws each workspace: a shape (`dots`, `bars`, `rings`)
        // or its number written out (`numbers`, `roman`, `kanji`, `greek`).
        property string workspaceStyle: "dots"
        // The focused workspace's applications after its mark, in any style.
        property bool workspaceApps: false
        // Keep the existing adaptive strip unless the fixed Caelestia grouping is selected.
        property bool workspaceGrouped: false
        property bool workspaceWheel: true
        property bool workspaceTrail: false
        property bool workspaceSlidingIndicator: true

        // Tiles under the overview's special strip, one per scratchpad:
        // `{ name, label, keys, glyph, command }`. `name` is the special
        // workspace, `keys` the hint shown on the tile, `glyph` what it shows
        // while empty, and `command` a shell command that opens it (starting
        // its app the first time); empty, a click toggles the workspace. A
        // window dropped on a tile is sent there. Edit in settings.json.
        property var overviewScratchpads: []

        // Percentage. 100 is the designed speed; 0 disables animation.
        property int motionScale: 100

        // Named in Theme.easingCurves.
        property string motionCurve: "Caelestia"
        property var motionOverrides: ({})

        // Hyprland's animation preset, from Motion.presets (the two above
        // are the shell's own). `CompositorService` pushes it at startup and
        // after every reload; `animations.lua` deliberately has no preset.
        property string animationPreset: "macos"

        // Independent visual tokens; existing font choices and surface styles stay intact.
        property string visualPreset: "caelestia"
        property int roundingScale: 100
        property int spacingScale: 100
        property int paddingScale: 100
        property int typeScale: 100

        property string fontFamily: "Inter, Cantarell, SF Pro Text, sans-serif"
        property string fontMono: "JetBrainsMono Nerd Font Mono, monospace"

        property int notificationTimeout: 5000

        // ── COMPOSITOR ──────────────────────────────────────────────────
        //
        // Hyprland options changed from the settings window, keyed by
        // option path. Absent keys are left to the Lua config. The option
        // whitelist lives in `compositor.py`.
        property var compositor: ({})

        // The keyboard's own options (`input:kb_*`), kept apart from
        // `compositor` because the keyboard is the machine's, not the desk's.
        property var keyboard: ({})

        // ── DISPLAYS ────────────────────────────────────────────────────
        //
        // Arrangements keyed by the set of connected monitors (their
        // descriptions, sorted and joined). Without one, Hyprland's `auto`
        // applies.
        //
        //   <profile> primary   description of the screen the shell's
        //                       surfaces go on; "" means Quickshell's
        //                       first, where an unset
        //                       `PanelWindow.screen` lands anyway
        //             monitors  per description: mode, position, scale,
        //                       transform, mirror, vrr, disabled — each
        //                       optional, absent when unchanged
        //
        // Fields are defined by `monitors.py`.
        property var displays: ({})

        // ── KEYS ────────────────────────────────────────────────────────
        //
        // A combination per bind in `hypr/keybinds.lua`, keyed by its
        // description; "" leaves it unbound. Empty until the first change,
        // then complete. `ShortcutService` writes it to keys.tsv, which the
        // Lua config reads.
        property var keys: ({})

        // Launcher sigil overrides, keyed by mode id; absent means the
        // default in `launcherPrefixDefaults`.
        property var launcherPrefixes: ({})

        // ── DESKTOP ─────────────────────────────────────────────────────
        //
        // Desktop widgets in placement order; a module may appear more than
        // once:
        //
        //   key      this widget — "clock-1"; a row without one is keyed
        //            by its module on the way in
        //   id       the module, the same id the catalogue uses
        //   screen   the monitor's description; absent means the main screen
        //   col, row the square its top left corner is on
        //   family   "2x2", "4x2", "4x4" or "8x2" — which face it wears
        //   theme    "modern", "analogue" or "sticker"; absent means the
        //            desktop's
        //   style    how its capsule is drawn; absent means the desktop's
        //   opacity  how solid it is; absent means the desktop's
        //   note     for a notes widget, which note; absent means the
        //            front of the deck
        //
        // Or a deck of notes on a screen edge:
        //
        //   key      "notes-2"
        //   id       "notes"
        //   screen   as above
        //   edge     "left", "right" or "bottom"
        //   notes    the note keys on it, in order along the edge
        //   along    where on the edge, 0 to 1 from its first corner
        //   takesNew true on the one deck new notes land on
        property var desktopWidgets: []

        // The theme for widgets without their own, from
        // `DesktopService.themes`. Colours always come from the palette, and
        // the capsule's ground is the island's (`surfaceStyle`).
        property string desktopTheme: "modern"

        // Capsule opacity in percent; below 100 the desktop layer's blur
        // rule (`windowrules.lua`) shows through. Widgets may override it.
        property int desktopOpacity: 100

        // Every widget off the picture for a while; arranging shows them.
        property bool desktopHidden: false

        // ── CONTROL CENTRE ──────────────────────────────────────────────
        //
        // The top row's doors before `centreTop`, ids from
        // `ControlsService.doors`; read only as that row's default.
        property var centreButtons: null

        // The top row's buttons: `{ left, right }`, session action and door
        // ids, read as one list, left first. Null is the session's actions
        // and the doors above.
        property var centreTop: null

        // The grid's columns and rows; 0 is the default the default layout
        // fills.
        property int centreColumns: 0
        property int centreRows: 0

        // The blocks on the control centre's grid, one row each:
        //
        //   id    the block, from `ControlsService.catalogue`
        //   col   which column its top left cell is in
        //   row   and which row
        //   size  "2x3": columns by rows, one of the sizes the block offers
        //
        // Null means the default layout.
        property var centreBlocks: null

        // Toggles on the tile block, in order, from
        // `ControlsService.toggleCatalogue`. Null is the default six;
        // overflow becomes a second page.
        property var centreToggles: null

        // ── DOCK ────────────────────────────────────────────────────────
        //
        // An empty dock is not drawn, so enabling it by default costs
        // nothing on a fresh install.
        property bool dockEnabled: true

        // Pinned desktop entry ids, in order. Name, icon and command are
        // read from the entry.
        property var dockPinned: []

        // Any edge but the top, which is the bar's.
        property string dockEdge: "bottom"

        property string dockAlignment: "center"

        // Every other dock metric derives from the icon size.
        property int dockIconSize: 44

        // The icons swell under the pointer and the neighbours make room.
        property bool dockMagnify: true

        // Percent; the compositor blurs behind the layer.
        property int dockOpacity: 100

        // The capsule's ground, as `surfaceStyle`.
        property string dockGround: "classic"

        // kitty's ground, as `surfaceStyle`.
        property string terminalGround: "glass"

        // A tap of Super alone opens the launcher.
        property bool superTapLauncher: false
        // The workspace strip shows plain numbers while Super is held.
        property bool workspaceNumbersOnSuper: false

        // The most the volume reaches, in percent: 100, or 150 for quiet
        // sources. The volume key reads it from this file (`keybinds.lua`).
        property int volumeMax: 100

        // Tray items left out of the bar, by the id the application gives
        // them (`TrayService.all`). Empty shows every one.
        property var trayHidden: []

        // Per application, by the name it notifies as: "mute", "silent" or
        // "popup" (see `NotificationService.ruleFor`). None is the default.
        property var notificationRules: ({})

        // The applications the palette is written to, by the names in
        // `theme_manager.py` (`PALETTE_WRITERS`). Null is all of them.
        property var themeTargets: null

        // Calendars the calendar card reads, by their iCalendar address:
        // `{ name, url }` each (`AgendaService`).
        property var calendarLinks: []

        // The resting island shows the playing music as moving bars (the
        // audio analyser runs for them); off, a still note.
        property bool islandSpectrum: true

        // "m" for °C or "u" for °F. A change is read at once.
        property string weatherUnits: "m"

        // An on-screen keyboard along the bottom edge, shown by its key or
        // `qs ipc call osk toggle`. It types through ydotool.
        property bool osk: false

        // Also show running applications that aren't pinned.
        property bool dockRunning: true

        // A dock on every screen, or only on the one being worked on.
        property bool dockEverywhere: true

        property bool dockAutohide: false

        // With autohide, out on a screen whose workspace holds no window.
        property bool dockAutohideWindows: false

        // Launcher button at the start of the row.
        property bool dockLauncher: true

        // Anything wttr.in accepts: a city, postcode or airport code. Empty
        // lets wttr.in geolocate by IP, which can be tens of kilometres off.
        property string weatherPlace: ""
        // The wallpapers kept on the picker's favourites page, by path.
        property var wallpaperFavourites: []

        // GitHub user for the contributions widget; empty draws nothing.
        property string githubUser: ""

        // The markets widget's pairs, BASE/QUOTE or a coin alone (in US
        // dollars), separated by commas.
        property string markets: "BTC, ETH, EUR/USD"

        // One of `PetService.styles`: how the pet is drawn, everywhere it is
        // drawn.
        property string petStyle: "creature"

        // Idle timeouts in minutes, 0 = never; all off by default.
        // `IdleService` runs one monitor per value.
        property int idleLock: 0
        property int idleScreen: 0
        property int idleSuspend: 0

        // Kelvin. Persisted, unlike keep-awake, so a restart comes back
        // warm. `SunsetService` drives hyprsunset.
        property bool nightLight: false
        property int nightTemperature: 4000

        // The profile the power tile's press goes to from balanced: the last
        // one picked that is not balanced. Saver first, the one a laptop
        // leaves the house in.
        property string powerTileProfile: "power-saver"

        // Past the backlight's floor the picture dims further, through the
        // gamma (`BrightnessService`, `SunsetService`).
        property bool brightnessBelowFloor: false

        // Closing the lid with another screen connected: `off` disables the
        // panel and moves its workspaces, `keep` leaves it on, `system`
        // defers to logind. The result is written into the display profile
        // so it survives hotplug. With no other screen, logind decides.
        property string lidPolicy: "off"

        // "palette" follows the accent; otherwise a fixed #rrggbb. Built and
        // applied by compositor.py.
        property string cursorColor: "palette"
        property int cursorSize: 24

        // hypr-dynamic-cursors' shake magnification (`shake.enabled`).
        property bool shakeToFind: true

        // Translations live in `theme/Tr.qml`; missing strings fall back to
        // English.
        property string language: "en"
    }
}
