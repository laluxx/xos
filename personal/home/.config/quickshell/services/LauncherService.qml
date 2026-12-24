// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   L A U N C H E R   S E R V I C E                                        │
// │   application index · search and activation                              │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

pragma Singleton

import QtQuick
import Quickshell
import Quickshell.Io

import "../theme"
import "../components/LauncherNavigation.js" as Navigation
import "../components/SettingsSearch.js" as SettingSearch
import "../components/IslandActions.js" as IslandActions
import "../components/UniversalSearch.js" as Universal
import "../components/LauncherMetrics.js" as Metrics
import "../components/LauncherPreview.js" as Preview
import "../components/SurfaceActions.js" as SurfaceActions

// Application index and launcher query logic.
//
// Plain text searches across the desktop by default; a configured sigil
// switches to calculator, shell entries (`>`), windows, timer,
// clipboard or emoji. Modes are explicit so `100` or `5:30` is never misread as a sum
// or a duration.
QtObject {
    id: root

    readonly property int maxResults: SettingsService.launcherResults

    // The prefix-less mode must be last. Sigils come from the settings
    // (`SettingsService.launcherPrefixDefaults`).
    readonly property var modes: [
        { id: "calculate", prefix: SettingsService.launcherPrefix("calculate"),
          label: Tr.t("Calculate"), icon: "󰃬",
          hint: Tr.t("Work something out"), empty: Tr.t("An expression — 12 * 34, (5 + 5) / 2") },
        { id: "desk",      prefix: SettingsService.launcherPrefix("desk"),
          label: Tr.t("Desk"), icon: "󰍜",
          hint: Tr.t("Open a panel or an action"),
          empty: Tr.t("Nothing on the desk by that name") },
        { id: "windows",   prefix: SettingsService.launcherPrefix("windows"),
          label: Tr.t("Windows"), icon: "󰖯",
          hint: Tr.t("Find an open window"), empty: Tr.t("No window by that name is open") },
        { id: "timer",     prefix: SettingsService.launcherPrefix("timer"),
          label: Tr.t("Timer"), icon: "󰔟",
          hint: Tr.t("Start a countdown"), empty: Tr.t("A duration — 25m, 90s, 1:30") },
        { id: "clipboard", prefix: SettingsService.launcherPrefix("clipboard"),
          label: Tr.t("Clipboard"), icon: "󰅍",
          hint: Tr.t("Copy something again"),
          empty: ClipboardService.entries.length === 0
              ? Tr.t("Nothing has been copied yet") : Tr.t("Nothing copied says that") },
        { id: "emoji",     prefix: SettingsService.launcherPrefix("emoji"),
          label: Tr.t("Emoji"), icon: "󰇲",
          hint: Tr.t("Copy an emoji"), empty: Tr.t("No emoji by that name") },
        { id: "universal", prefix: SettingsService.launcherPrefix("universal"),
          label: Tr.t("Universal"), icon: "󰍉", hint: Tr.t("Search across the desktop"),
          empty: Tr.t("No matching desktop objects") },
        { id: "apps",      prefix: "",  label: Tr.t("Apps"), icon: "󰀻",
          hint: Tr.t("Search applications"),
          empty: Tr.t("No application matches. Type %1 for what the shell itself can do.").arg(SettingsService.launcherPrefix("desk")) }
    ]

    function modeFor(query: string): var {
        return Navigation.modeFor(query ?? "", root.modes, SettingsService.launcherLegacyActions, SettingsService.launcherLegacyFilters, SettingsService.launcherGlobalDefault)
    }

    function termFor(query: string): string {
        return Navigation.termFor(query ?? "", root.modes, SettingsService.launcherLegacyActions, SettingsService.launcherLegacyFilters, SettingsService.launcherGlobalDefault)
    }

    readonly property string defaultMode: SettingsService.launcherGlobalDefault ? "universal" : "apps"
    function queryForMode(mode: string): string {
        if (SettingsService.launcherGlobalDefault && mode === "universal") return ""
        if (SettingsService.launcherGlobalDefault && mode === "apps") return "apps: "
        return SettingsService.launcherPrefix(mode)
    }
    function inMode(mode: string): bool {
        return mode === "apps" && SettingsService.launcherGlobalDefault
            ? root.universalMode && root.universalRequest.source === "apps"
            : root.modeFor(root.query).id === mode && (mode !== "universal" || root.universalRequest.source === "all")
    }

    // ── QUERY AND SIZE ──────────────────────────────────────────────────────
    //
    // The query lives here, not in the panel, because with `launcherFits` the
    // panel height depends on the results and the island must know its size
    // before the panel exists. Cleared when the panel closes.
    signal annotationRequested()
    property string query: ""
    // Transient presentation only; never persisted in the user profile.
    property bool contextOpen: false
    property bool helpOpen: false
    property string contextRequest: ""

    property bool paletteActive: false
    readonly property var results: root.paletteActive ? root.search(root.query) : []
    readonly property var universalRequest: Universal.parse(root.termFor(root.query))
    readonly property bool universalMode: root.modeFor(root.query).id === "universal"
    property var recentActions: []
    property bool recentLoaded: false
    property bool recentReady: false

    function syncRecent(): void {
        if (!root.recentLoaded || !SettingsService.arrived) return
        if (!root.recentReady) {
            root.recentReady = true
            if (SettingsService.launcherKeepRecent) {
                root.recentActions = Universal.cleanRecent(root.recentActions.concat(history.recent ?? []))
                if (JSON.stringify(history.recent) !== JSON.stringify(root.recentActions))
                    history.recent = root.recentActions.slice()
            }
        }
        if (!SettingsService.launcherKeepRecent && JSON.stringify(history.recent) !== "[]")
            history.recent = []
    }

    readonly property Connections recentSettings: Connections {
        target: SettingsService
        function onArrivedChanged(): void { root.syncRecent() }
        function onLauncherKeepRecentChanged(): void {
            root.syncRecent()
            if (!root.recentReady) return
            history.recent = SettingsService.launcherKeepRecent ? Universal.cleanRecent(root.recentActions) : []
        }
    }
    readonly property int universalStripHeight: 30
    readonly property bool universalStripVisible: root.universalMode && (SettingsService.launcherSourceBar || root.universalRequest.source !== "all") && !root.helpOpen && !root.contextOpen
    readonly property string universalSource: root.paletteActive && root.universalMode ? root.universalRequest.source : ""
    function usesSource(source: string): bool {
        return Universal.selectedSources(root.universalSource).includes(source)
    }
    readonly property var universalApps: root.usesSource("apps") ? root.rank("", "") : []
    readonly property var universalSettings: root.usesSource("settings")
        ? SettingSearch.launcherMatches("", value => Tr.t(value), true) : []
    readonly property var universalCommands: root.usesSource("commands") ? root.desk("") : []
    readonly property var universalWindows: root.usesSource("windows") ? root.windows("", 1024) : []
    readonly property var universalWorkspaces: root.usesSource("workspaces") ? root.workspaceEntries() : []
    readonly property var universalNotifications: root.universalSource === "notifications" ? root.notificationEntries() : []
    readonly property var universalFiles: root.usesSource("files") && (root.universalSource === "files" || SettingsService.launcherSearchLocations) ? root.locationEntries() : []
    readonly property var universalMedia: root.usesSource("media") ? root.mediaEntries() : []
    readonly property var universalClipboard: root.usesSource("clipboard") && SettingsService.clipboardHistory
        ? root.clipboard("", 256) : []


    // ── INDEX ───────────────────────────────────────────────────────────────
    //
    // A phone book's A–Z down the side of the whole list: alphabetical order,
    // nothing typed, and more applications than fit.
    readonly property bool indexed: root.order === "alphabetical"
        && root.query === "" && root.results.length > root.maxResults

    // The letter an application files under: its first letter without an
    // accent, or # for anything else.
    function letterOf(name: string): string {
        const first = (name ?? "").normalize("NFD").charAt(0).toUpperCase()
        return first >= "A" && first <= "Z" ? first : "#"
    }

    // Each letter present, once, with the row it starts at.
    readonly property var letters: {
        if (!root.indexed)
            return []
        const out = []
        root.results.forEach((entry, index) => {
            const letter = root.letterOf(entry.name)
            if (!out.some(known => known.letter === letter))
                out.push({ letter: letter, index: index })
        })
        return out
    }

    // Panel metrics, shared with the layout so the height math stays in sync.
    readonly property int fieldHeight: 52
    readonly property var metrics: Metrics.density(SettingsService.launcherDensity)
    readonly property int rowHeight: root.metrics.row
    readonly property int rowSpacing: root.metrics.spacing
    readonly property int gap: 10
    readonly property bool modeRailVisible: SettingsService.launcherModeRail && !root.helpOpen && !root.contextOpen
    readonly property int selectionDuration: Math.round(Theme.motionDuration("feedback", Theme.durationFast) * Math.max(.5, Math.min(1.5, SettingsService.launcherMotionSpeed / 100)))

    // The emoji mode's row of groups, under the field.
    readonly property int modeStripHeight: 32
    readonly property int stripHeight: 30
    readonly property bool showsStrip: root.modeFor(root.query).id === "emoji"

    // The emoji mode is a grid of glyphs rather than rows: square cells, as
    // many to a line as the panel holds.
    readonly property int emojiCell: 52
    readonly property int emojiColumns:
        Math.floor((root.panelWidth - 2 * Theme.panelPadding) / root.emojiCell)

    // Bottom search capsule and the gap above it, plus the emoji group strip.
    readonly property int chromeHeight: root.fieldHeight + root.gap
        + (root.modeRailVisible ? root.modeStripHeight + root.gap : 0)
        + (root.showsStrip ? root.stripHeight + root.gap : 0)
        + (root.universalStripVisible ? root.universalStripHeight + root.gap : 0)

    // At least one row, for the "no results" line. The grid counts lines of
    // glyphs, capped at the same number as a list of rows.
    readonly property int rows: root.showsStrip
        ? Math.max(1, Math.min(Math.ceil(root.results.length / root.emojiColumns),
                               root.maxResults))
        : Math.max(1, Math.min(root.results.length, root.maxResults))

    function listHeight(rows: int): int {
        return rows * root.rowHeight + (rows - 1) * root.rowSpacing
    }

    // A full grid stops where a full list does, strip included, so the two
    // modes open to one height; the grid scrolls under its last partial line.
    function heightFor(rows: int): int {
        const list = root.showsStrip
            ? Math.min(rows * root.emojiCell,
                       root.listHeight(root.maxResults) - root.stripHeight - root.gap)
            : root.listHeight(rows)
        return root.chromeHeight + list + 2 * Theme.panelPadding
    }

    readonly property int panelWidth: Metrics.width(SettingsService.launcherWidth)
    // Session-local override: inspecting a result must not edit a profile.
    property int previewOverride: -1
    readonly property bool previewRequested: Preview.requested(SettingsService.launcherPreviewMode,
        root.previewOverride, root.modeFor(root.query).id, root.helpOpen, root.contextOpen)
    readonly property int requestedPanelWidth: root.previewRequested
        ? Math.max(root.panelWidth, 760, Math.min(1080, SettingsService.launcherPreviewWidth)) : root.panelWidth

    // Fixed height with a scrolling list, or (`launcherFits`) sized to the
    // results up to `maxResults` rows.
    readonly property int panelHeight:
        Math.max(root.helpOpen ? root.fieldHeight + root.gap + root.listHeight(5) + 2 * Theme.panelPadding : 0,
            root.contextOpen ? root.fieldHeight + root.gap * 2 + 28 + root.listHeight(3) + 2 * Theme.panelPadding : 0,
            SettingsService.launcherFits ? root.heightFor(root.rows) : root.heightFor(root.maxResults))

    // Whitelist: the expression is passed to a JavaScript evaluator.
    readonly property var arithmetic: /^[0-9+\-*/(). %]+$/

    property var applications: []

    // ── LAUNCH HISTORY ──────────────────────────────────────────────────────
    //
    // Results are ranked by a launch count with exponential decay (frecency),
    // stored in the state directory.
    readonly property string order: SettingsService.launcherOrder

    readonly property real halfLife: 30 * 24 * 3600 * 1000

    // Mirrors the adapter; reading a JsonAdapter back in the same turn as a
    // write returns the old value.
    property var launches: ({})

    readonly property FileView historyFile: FileView {
        path: `${SettingsService.stateDirectory}/launcher-history.json`
        watchChanges: true

        onFileChanged: reload()
        onAdapterUpdated: writeAdapter()
        onLoaded: {
            root.launches = history.launches ?? ({})
            root.recentLoaded = true
            root.syncRecent()
        }
        onLoadFailed: error => {
            if (error === FileViewError.FileNotFound) {
                root.recentLoaded = true
                root.syncRecent()
                writeAdapter()
            }
        }

        JsonAdapter {
            id: history

            // Desktop id -> { count, last }. Decay is applied on read.
            property var launches: ({})
            property var recent: []
        }
    }

    function scoreOf(id: string): real {
        const row = root.launches[id]
        if (!row || !row.count)
            return 0
        const age = Date.now() - (row.last ?? 0)
        return row.count * Math.pow(0.5, age / root.halfLife)
    }

    function record(id: string): void {
        if (!id)
            return
        const next = Object.assign({}, root.launches)
        next[id] = { count: root.scoreOf(id) + 1, last: Date.now() }
        root.launches = next
        history.launches = next
    }

    // ── FAVOURITES ──────────────────────────────────────────────────────────
    //
    // The dock's pinned apps, read from the settings rather than `DockService`
    // (which depends on this service). They get a bonus of one launch.
    readonly property var favourites: SettingsService.dockPinned ?? []

    function weightOf(app: var): real {
        return root.scoreOf(app.id)
            + (root.favourites.indexOf(app.id) >= 0 ? 1 : 0)
    }

    readonly property Process applicationsProcess: Process {
        command: [Quickshell.shellPath("scripts/applications.py")]
        running: true
        stdout: StdioCollector {
            onStreamFinished: {
                if (!text || text.trim() === "")
                    return
                try {
                    root.applications = JSON.parse(text)
                } catch (error) {
                    console.warn("Cannot parse the application list:", error)
                }
            }
        }
    }

    // Launches use execDetached, not Process: a Process child dies with a
    // config reload, and gtk-launch run that way exits 0 without launching.

    function refresh(): void {
        root.applicationsProcess.running = true
    }

    function search(query: string): var {
        const filter = Navigation.qualifier(query ?? "", root.modes, SettingsService.launcherLegacyFilters)
        const mode = root.modeFor(query)
        const raw = root.termFor(query)
        const term = raw.toLowerCase()

        if (filter !== "")
            return root.rank(term, filter)

        switch (mode.id) {
        case "universal": {
            const request = Universal.parse(raw)
            const rows = root.universal(raw)
            if (request.source !== "all") return rows
            const sum = /^[\d\s+\-*/%.()]+$/.test(raw) && /\d/.test(raw) && /[+\-*/%]/.test(raw) ? root.calculate(raw) : []
            return sum.concat(rows)
        }
        case "calculate":
            return root.calculate(raw)
        case "desk":
            return root.desk(term)
        case "windows":
            return root.windows(term)
        case "timer":
            return root.timer(raw)
        case "clipboard":
            return root.clipboard(term)
        case "emoji":
            return root.emoji(term)
        }

        // A sum typed without the calculator's prefix, first. It needs a
        // digit and an operator, so a bare number or a name is not taken for
        // one.
        const sum = /\d/.test(raw) && /[+\-*/%]/.test(raw)
            ? root.calculate(raw) : []
        // Every match: the panel caps its visible height at `maxResults`
        // rows and the rest scrolls, as the doors' list does.
        const applications = sum.concat(root.rank(term, ""))
        return applications.concat(root.fallbacks(raw))
    }

    // ── FALLBACK ROWS ───────────────────────────────────────────────────────
    //
    // Under the applications: open what looks
    // like an address, search the web, or run the text as a command, in the
    // background or in a terminal that stays open. Each row carries its
    // `argv`, not a function, which a model would drop on the way to a click.
    readonly property string defaultSearchUrl: "https://www.google.com/search?q="

    // Optional scheme, a dotted host, optional port and path, no spaces.
    readonly property var addressPattern: /^(https?:\/\/)?[\w-]+(\.[\w-]+)+(:\d+)?(\/\S*)?$/

    function fallbacks(text: string): var {
        const query = text.trim()
        if (query === "")
            return []
        const searchUrl = SettingsService.launcherSearchUrl || root.defaultSearchUrl
        const searchHost = (searchUrl.match(/^https?:\/\/([^\/?#]+)/) ?? [])[1] ?? ""
        const rows = []
        if (root.addressPattern.test(query))
            rows.push({ kind: "command", id: "open", icon: "󰖟",
                        name: Tr.t("Open %1").arg(query), subtitle: Tr.t("In the browser"),
                        argv: ["xdg-open", /^https?:\/\//.test(query) ? query : `https://${query}`] })
        rows.push({ kind: "command", id: "web", icon: "󰜏",
                    name: Tr.t("Search the web for “%1”").arg(query),
                    subtitle: searchHost || Tr.t("Web search"),
                    argv: ["xdg-open", searchUrl + encodeURIComponent(query)] })
        rows.push({ kind: "command", id: "run", icon: "󰆍",
                    name: Tr.t("Run %1").arg(query), subtitle: Tr.t("As a command, in the background"),
                    argv: ["sh", "-c", query] })
        // The command is an argument, never part of the script; `--hold`
        // keeps the window and its output once it ends.
        rows.push({ kind: "command", id: "terminal", icon: "󰞷",
                    name: Tr.t("Run %1 in a terminal").arg(query), subtitle: Tr.t("Stays open at the end"),
                    argv: ["kitty", "--hold", "sh", "-c", query] })
        return rows
    }

    // All applications matching `term`, sorted by:
    //
    //   1. name starts with the term (applies in every order)
    //   2. weight: decayed launches plus the favourite bonus
    //   3. dock order, between two favourites of equal weight
    //   4. name
    //
    // With `order` set to alphabetical only 1 and 4 apply.
    function rank(term: string, filter: string): var {
        const found = []
        for (const app of root.applications) {
            if (!Navigation.matches(app, term, filter))
                continue
            found.push(app)
        }

        const byUse = root.order !== "alphabetical"
        found.sort((a, b) => {
            if (term !== "") {
                const leadA = a.name.toLowerCase().startsWith(term) ? 0 : 1
                const leadB = b.name.toLowerCase().startsWith(term) ? 0 : 1
                if (leadA !== leadB)
                    return leadA - leadB
            }
            if (byUse) {
                const weight = root.weightOf(b) - root.weightOf(a)
                if (Math.abs(weight) > 0.0001)
                    return weight
                const keptA = root.favourites.indexOf(a.id)
                const keptB = root.favourites.indexOf(b.id)
                if (keptA >= 0 && keptB >= 0 && keptA !== keptB)
                    return keptA - keptB
            }
            // Accents and case aside, so Á files under A as the index does.
            return a.name.localeCompare(b.name, undefined, { sensitivity: "base" })
        })
        return found
    }

    function calculate(expression: string): var {
        if (expression === "" || !root.arithmetic.test(expression))
            return []
        const value = root.evaluate(expression)
        if (value === null)
            return []
        return [{
            kind: "calculation", id: "", icon: "󰃬",
            name: `${value}`, subtitle: Tr.t("%1  ·  Enter copies it").arg(expression)
        }]
    }

    // ── DESK MODE ───────────────────────────────────────────────────────────
    //
    // The `>` list: the control centre's doors, the other launcher modes, and
    // one-shot actions and live controls from the same catalogue. Unavailable
    // tiles and the launcher itself are omitted. Matches on label and subtitle.
    function desk(term: string): var {
        // Explicit namespace for browsing every settings destination.
        if (term === "settings" || term.startsWith("settings "))
            return SettingSearch.launcherMatches(term.slice(8).trim(), text => Tr.t(text), true)
        const lead = []
        const rest = []
        // Explicit version lookup is cheap and does not read the notes until
        // the changelog owns the island. Missing versions are reported there.
        const cycle = IslandActions.releaseQuery(term)
        if (cycle > 0) {
            lead.push({kind:"panel", id:"changelog-cycle-" + cycle, panel:"changelog", cycle:cycle, icon:"󰋚", name:Tr.t("Cycle %1").arg(cycle), subtitle:Tr.t("Open local release notes")})
        }

        function offer(entry) {
            if (term === "") {
                rest.push(entry)
                return
            }
            const name = entry.name.toLowerCase()
            if (name.startsWith(term))
                lead.push(entry)
            else if (term.split(/\s+/).every(word => (name + " " + entry.subtitle.toLowerCase() + " " + entry.id.toLowerCase() + " " + (entry.searchText || "").toLowerCase()).includes(word)))
                rest.push(entry)
        }

        // Ephemeral session names are discoverable only through an explicit
        // terminal query. Never persist names or IDs in recent actions.
        if (term === "terminal" || term.startsWith("terminal ")) {
            for (const session of IslandTerminalService.sessions) {
                offer({kind:"panel", id:"terminal-session-"+session.number, panel:"terminal", sessionId:session.number,
                    name:Tr.t("Terminal")+" · "+session.name, subtitle:Tr.t("Session %1").arg(session.number), icon:"󰆍"})
            }
        }
        offer({kind:"action",id:"annotation",icon:"󰏫",name:Tr.t("Screen annotation"),subtitle:Tr.t("Draw and write over the desktop"), searchText: Universal.actionKeywords("annotation")})
        for (const door of ControlsService.doors) {
            if (door.id === "launcher")
                continue
            offer({
                kind: "panel", id: door.id, icon: door.icon,
                name: door.label, subtitle: door.detail, panel: door.panel, searchText: Universal.actionKeywords(door.id)
            })
        }

        for (const door of [
            {id:"terminal", label:Tr.t("Island terminal"), icon:"󰆍"},
            {id:"files", label:Tr.t("Island files"), icon:"󰉋"},
            {id:"changelog", label:Tr.t("Changelog"), icon:"󰋚"},
            {id:"motionInspector", label:Tr.t("Motion inspector"), icon:"󰄪"},
            {id:"pomodoro", label:Tr.t("Pomodoro"), icon:"󰔟"},
            {id:"controls", label:Tr.t("Control centre"), icon:"󰒓"},
            {id:"player", label:Tr.t("Media player"), icon:"󰎈"},
            {id:"palette", label:Tr.t("Palette"), icon:"󰏘"},
            {id:"machines", label:Tr.t("Virtual machines"), icon:"󰍹"},
            {id:"wifi", label:Tr.t("Wi-Fi details"), icon:"󰖩"},
            {id:"bluetooth", label:Tr.t("Bluetooth details"), icon:"󰂯"},
            {id:"sound", label:Tr.t("Audio output"), icon:"󰕾"},
            {id:"microphone", label:Tr.t("Microphone details"), icon:"󰍬"},
            {id:"brightness", label:Tr.t("Brightness"), icon:"󰃠"},
            {id:"nightlight", label:Tr.t("Night light details"), icon:"󰖔"},
            {id:"power", label:Tr.t("Power profiles"), icon:"󰐥"}
        ]) {
            if (ControlsService.doors.some(existing => existing.id === door.id)) continue
            offer({kind:"panel", id:door.id, panel:door.id, name:door.label,
                icon:door.icon, subtitle:Tr.t("Open panel"), searchText: Universal.actionKeywords(door.id)})
        }

        for (const mode of root.modes) {
            // Skip the current mode and the plain-text one.
            if (mode.id === "desk" || mode.prefix === "")
                continue
            // Not advertised while history is off; the sigil still works.
            if (mode.id === "clipboard" && !SettingsService.clipboardHistory)
                continue
            offer({
                kind: "mode", id: mode.id, icon: mode.icon,
                name: mode.label, subtitle: mode.hint, sigil: mode.prefix
            })
        }

        // Indexed: `toggleCatalogue` is a QML list, not a JS array.
        for (let index = 0; index < ControlsService.toggleCatalogue.length; index++) {
            const tile = ControlsService.toggleCatalogue[index]
            if (!tile.listed || !tile.available)
                continue
            offer({
                kind: tile.closes ? "action" : "toggle", id: tile.key, icon: tile.icon,
                name: tile.key === "annotate" ? Tr.t("Annotate screenshot") : tile.label, searchText: Universal.actionKeywords(tile.key), subtitle: tile.closes ? tile.detail
                    : (tile.active ? Tr.t("Active") : Tr.t("Inactive")) + " · " + tile.detail,
                active: tile.active, panel: tile.expandable ? tile.panel : ""
            })
        }

        // Not truncated to `maxResults`: the list is short, and cutting it
        // would hide the actions behind the doors. The panel still caps its
        // visible height; the rest scrolls.
        // The same exact destination catalogue as Settings search. Only show
        // these on a typed query, so the short default desk menu stays intact.
        const settings = SettingSearch.launcherMatches(term, text => Tr.t(text))
        const browse = term === "" ? [{kind:"mode", id:"settings-catalogue", icon:"󰒓",
            name:Tr.t("Browse all settings"), subtitle:Tr.t("Every indexed preference"),
            sigil:SettingsService.launcherPrefix("desk") + "settings "}] : []
        return lead.concat(browse, settings, rest)
    }

    function timer(text: string): var {
        const milliseconds = TimerService.parse(text)
        if (milliseconds <= 0)
            return []
        return [{
            kind: "timer", id: "", icon: "󰔟",
            name: Tr.t("Start a %1 timer").arg(root.spell(milliseconds)),
            subtitle: Tr.t("Counts down on the island"),
            milliseconds: milliseconds
        }]
    }

    // Clipboard history, newest first (ordering is `ClipboardService`'s).
    function clipboard(term: string, limit = root.maxResults): var {
        const found = []
        for (const entry of ClipboardService.search(term, limit)) {
            found.push({
                kind: "clip", id: entry.key, icon: "󰅍",
                name: ClipboardService.title(entry),
                subtitle: ClipboardService.describe(entry),
                // Images show a thumbnail instead of a glyph, and can be
                // opened in imv.
                picture: entry.kind === "image" ? `file://${entry.file}` : "",
                file: entry.kind === "image" ? entry.file : ""
            })
        }
        return found
    }

    // Recent picks first when the term is empty; the glyph, in the chosen
    // skin tone, is the whole cell, and the name is only searched. Not cut to
    // `maxResults`: a group is browsed as much as searched, and the list only
    // builds the cells in view.
    function emoji(term: string): var {
        return EmojiService.search(term).map(item => ({
            kind: "emoji", id: item.glyph, icon: "", item: item,
            glyph: EmojiService.glyphOf(item), name: item.name, subtitle: ""
        }))
    }

    // Open windows filtered by title or class. The client list is loaded when
    // the launcher opens.
    function windows(term: string, limit = root.maxResults): var {
        const found = []
        for (const client of HyprlandService.clients) {
            if (found.length >= limit)
                break
            const title = (client.title ?? "").toLowerCase()
            const cls = (client.class ?? "").toLowerCase()
            if (term !== "" && !title.includes(term) && !cls.includes(term))
                continue
            found.push({
                kind: "window", id: client.address, icon: "󰖯",
                appIcon: DockService.entryOf(DockService.idFor(client.class ?? ""))?.icon ?? "",
                name: client.title || client.class,
                windowActions: SurfaceActions.addressValid(client.address),
                minimized: client.workspace?.name === HyprlandService.minimizedWorkspace,
                subtitle: Tr.t("%1  ·  workspace %2").arg(client.class).arg(client.workspace.id)
            })
        }
        return found
    }

    // Universal mode powers the default command palette and explicit scopes.
    function universal(text: string): var {
        const request = Universal.parse(text)
        const catalogues = ({})
        for (const source of Universal.selectedSources(request.source)) {
            switch (source) {
            case "apps": catalogues.apps = root.universalApps; break
            case "windows": catalogues.windows = root.universalWindows; break
            case "settings": catalogues.settings = root.universalSettings; break
            case "commands": catalogues.commands = root.universalCommands; break
            case "workspaces": catalogues.workspaces = root.universalWorkspaces; break
            case "media": catalogues.media = root.universalMedia; break
            case "files": catalogues.files = root.universalFiles; break
            case "clipboard": catalogues.clipboard = root.universalClipboard; break
            case "notifications": catalogues.notifications = root.universalNotifications; break
            }
        }
        const limit = Math.max(2, Math.min(24, SettingsService.launcherUniversalLimit))
        if (request.source === "all") {
            // Global relevance, not app-first blocks. No arbitrary shell fallback.
            const rows = Universal.collectRanked(catalogues, request, root.recentActions, limit, SettingsService.launcherGlobalFuzzy)
            if (SettingsService.launcherGlobalWeb && request.term && !rows.length)
                return root.fallbacks(request.term).filter(row => row.id === "web" || row.id === "open")
            return rows
        }
        return Universal.collect(catalogues, request, root.recentActions, limit)
    }

    // Only explicit local destinations, never an unsolicited recursive file index.
    function locationEntries(): var {
        const home = Quickshell.env("HOME")
        const paths = Array.from(new Set([home].concat(IslandFilesService.bookmarks))).filter(path => typeof path === "string" && path.startsWith("/") && path.length <= 4096 && !path.includes("\0"))
        return paths.map(path => ({kind:"location", id:path, icon:"󰉋", name:path === home ? Tr.t("Home folder") : path.split("/").filter(Boolean).pop() || "/", subtitle:Tr.t("Folder · %1").arg(path), searchText:"files folder directory bookmark"}))
    }

    function workspaceEntries(): var {
        const ids = Array.from(new Set(HyprlandService.overviewIds.concat(HyprlandService.namedIds)))
        return ids.filter(id => Number.isInteger(id) && id > 0).map(id => ({
            kind: "workspace", id: String(id), icon: "󰕰", name: Tr.t("Workspace %1").arg(id),
            subtitle: [HyprlandService.monitorOf(id), id === HyprlandService.activeId ? Tr.t("Active")
                : HyprlandService.isOccupied(id) ? Tr.t("Occupied") : Tr.t("Empty")].filter(Boolean).join(" · "),
            canMove: HyprlandService.clients.some(client => client.address === HyprlandService.focusedAddress && client.workspace?.id !== id && SurfaceActions.addressValid(client.address)),
            moveAddress: HyprlandService.focusedAddress,
            searchText: HyprlandService.clientsOn(id).map(client => client.class ?? "").join(" ")
        }))
    }

    function notificationEntries(): var {
        return NotificationService.history.map(entry => ({kind:"notification", id:SurfaceActions.notificationKey(entry),
            icon:"󰂚", name:entry.summary || entry.appName || Tr.t("Notification"),
            subtitle:entry.appName || "", searchText:entry.body || "", opens:NotificationService.opens(entry)})).filter(entry => entry.id !== "")
    }

    function mediaKey(): string {
        return MediaService.available ? JSON.stringify([MediaService.active.dbusName ?? "", MediaService.title, MediaService.artist, MediaService.album, MediaService.artUrl]) : ""
    }

    function mediaEntries(): var {
        if (!MediaService.available) return []
        const key = root.mediaKey()
        const rows = [{kind: "panel", id: "now-playing", panel: "player", icon: "󰎈",
            name: MediaService.title || Tr.t("Media player"), subtitle: [MediaService.artist, MediaService.identity,
                MediaService.playing ? Tr.t("Playing") : Tr.t("Paused")].filter(Boolean).join(" · "),
            mediaKey: key, playing: MediaService.playing, canToggle: MediaService.canToggle,
            canPrevious: MediaService.canPrevious, canNext: MediaService.canNext,
            searchText: "music audio spotify media player " + MediaService.album}]
        function offer(enabled, id, name, icon, keywords) {
            if (enabled) rows.push({kind:"action", id:id, name:name, icon:icon, subtitle:Tr.t("Media player"), mediaKey:key, searchText:keywords})
        }
        offer(MediaService.canToggle, "media-play-pause", MediaService.playing ? Tr.t("Pause music") : Tr.t("Play music"), "󰐊", "play pause resume toggle audio playback")
        offer(MediaService.canNext, "media-next-track", Tr.t("Next track"), "󰒭", "skip song music forward next playback")
        offer(MediaService.canPrevious, "media-previous-track", Tr.t("Previous track"), "󰒮", "previous song music back playback")
        offer(MediaService.canSeek, "media-seek-forward", Tr.t("Seek forward"), "󰒭", "fast forward scrub music audio")
        offer(MediaService.canSeek, "media-seek-back", Tr.t("Seek backward"), "󰒮", "rewind scrub music audio")
        return rows
    }

    function rememberAction(entry: var): void {
        const next = Universal.remember(root.recentActions, entry)
        if (next === root.recentActions) return
        root.recentActions = next
        if (root.recentReady && SettingsService.launcherKeepRecent)
            history.recent = Universal.cleanRecent(next)
    }

    function clearRecent(): void {
        root.recentActions = []
        if (root.recentReady) history.recent = []
    }

    function spell(milliseconds: real): string {
        const total = Math.round(milliseconds / 1000)
        const hours = Math.floor(total / 3600)
        const minutes = Math.floor((total % 3600) / 60)
        const seconds = total % 60
        const parts = []
        if (hours > 0) parts.push(`${hours}h`)
        if (minutes > 0) parts.push(`${minutes}m`)
        if (seconds > 0) parts.push(`${seconds}s`)
        return parts.join(" ") || "0s"
    }

    function evaluate(expression: string): var {
        try {
            const value = Function(`"use strict"; return (${expression})`)()
            return Number.isFinite(value) ? value : null
        } catch (error) {
            return null
        }
    }

    function activate(entry: var): void {
        if (!entry)
            return
        if (entry.kind === "app") {
            // Recorded here, not in `launchDesktop`, so dock launches do not
            // count towards the ranking.
            root.record(entry.id)
            root.launchDesktop(entry.id)
        }
        else if (entry.kind === "action" && entry.id === "annotation") root.annotationRequested()
        else if (entry.kind === "action" && entry.id.startsWith("media-")) {
            if (!LockService.locked && entry.mediaKey && entry.mediaKey === root.mediaKey()) MediaService.action(entry.id)
        }
        else if (entry.kind === "action" || entry.kind === "toggle") {
            const tile = ControlsService.tileOf(entry.id)
            if (tile)
                tile.activate()
        }
        else if (entry.kind === "timer")
            TimerService.start(entry.milliseconds, entry.subtitle ?? "")
        else if (entry.kind === "window") {
            const client = HyprlandService.clients.find(client => client.address === entry.id)
            if (client && SurfaceActions.addressValid(entry.id)) {
                if (client.workspace?.name === HyprlandService.minimizedWorkspace) HyprlandService.restoreWindow(entry.id)
                else HyprlandService.focusWindow(entry.id)
            }
        } else if (entry.kind === "notification") {
            const notification = SurfaceActions.notificationTarget(NotificationService.history, entry.id)
            if (notification) NotificationService.open(notification)
        }
        else if (entry.kind === "workspace") {
            const id = Number(entry.id)
            if (root.workspaceEntries().some(row => row.id === entry.id))
                HyprlandService.focus(id)
        }
        else if (entry.kind === "calculation")
            root.copy(entry.name)
        else if (entry.kind === "clip")
            ClipboardService.copy(entry.id)
        else if (entry.kind === "emoji")
            EmojiService.copy(entry.item)
        else if (entry.kind === "command")
            Quickshell.execDetached(entry.argv)
        // `panel` and `mode` entries are handled by the launcher panel: the
        // service does not know about the island, and a mode row keeps the
        // launcher open.
    }

    function copy(text: string): void {
        Quickshell.execDetached(["wl-copy", "--", text])
    }

    function launchDesktop(desktopId: string): void {
        if (!desktopId)
            return
        Quickshell.execDetached(["gtk-launch", desktopId])
    }
}
