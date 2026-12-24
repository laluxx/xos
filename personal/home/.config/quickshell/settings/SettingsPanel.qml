// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   S E T T I N G S   P A N E L                                            │
// │   sections on the left, one page at a time on the right                  │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import "../components/MenuKeys.js" as MenuKeys
import "../components/Keymap.js" as Keymap
import "../components/SettingsSearch.js" as Search
import "../components/ShortcutActions.js" as Actions
import QtQuick.Layouts

import "../theme"
import "../services"
import "../components"

// Sidebar and page. `SettingsWindow` owns the window; this owns the sections.
//
// Settings are filed by what they change, not by how they are applied, so the
// window rounding is under Appearance rather than on a compositor page. The
// sidebar is grouped into categories and a long section is split into parts
// (`TabStrip`): two levels of navigation, no more.
//
// Where an option is a shape, the control is a live miniature built from the
// real components (`PreviewTile`), so it follows the palette and cannot go
// stale the way a screenshot would.
Item {
    id: root

    signal closed()
    signal panelRequested(string panel)

    Keys.onEscapePressed: root.closed()
    Keys.onPressed: event => {
        if (MenuKeys.dismiss(event, Qt)) {
            event.accepted = true
            root.closed()
        }
    }

    readonly property int gap: Theme.caelestiaVisual ? Theme.spacing.normal : 12

    // ── THE GROUPS ──────────────────────────────────────────────────────────

    readonly property var categories: [
        { id: "shell",   label: Tr.t("THE SHELL") },
        { id: "desk",    label: Tr.t("THE DESK") },
        { id: "session", label: Tr.t("THE SESSION") }
    ]

    // ── THE SECTIONS ────────────────────────────────────────────────────────
    //
    // One row per page. `keywords` are extra search terms beyond the label.
    readonly property var sections: [
        { id: "bar", category: "shell", icon: "󰧨", label: Tr.t("Bar"),
          blurb: Tr.t("How the top bar is drawn, what it carries and its workspaces."),
          tabs: [{ id: "style", label: Tr.t("Style") },
                 { id: "layout", label: Tr.t("Layout") },
                 { id: "workspaces", label: Tr.t("Workspaces") }],
          keywords: "bar style grouped spread one capsule bezel frame rounded corners screen sides capsules wallpaper every screen monitors height margin scale ground glass classic liquid shadow layout left right split drag catalogue chip icon ring figure hover shape modules media claude battery timer volume brightness network wifi speed download upload traffic bluetooth weather stats cpu updates pet capture record screenshot buttons workspaces strip dots bars rings numbers roman kanji greek apps icons shown available shared per screen",
          page: barPage },

        { id: "island", category: "shell", icon: "󰌢", label: Tr.t("Island"),
          blurb: Tr.t("The island at rest, what runs beside the time, and notifications."),
          tabs: [{ id: "island", label: Tr.t("The island") },
                 { id: "notifications", label: Tr.t("Notifications") },
                 { id: "utilities", label: Tr.t("Utilities") }],
          keywords: "island notch floating glance hover clock time date seconds format beside running activities privacy microphone camera recording virtual machines workspace notification notifications toast do not disturb silence timeout history clear",
          page: islandPage },

        { id: "controls", category: "shell", icon: "󰕰", label: Tr.t("Control Centre"),
          blurb: Tr.t("What the island opens onto when you click it."),
          tabs: [],
          keywords: "controls control centre center panel doors buttons row pet games notes board tasks kanban stats blocks grid toggles tiles arrange edit tray wifi bluetooth airplane microphone focus song music recognise shazam keep awake caffeine clock time",
          page: controlsPage },

        { id: "launcher", category: "shell", icon: "󰍉", label: Tr.t("Launcher"),
          blurb: Tr.t("Search, sigils and the clipboard history."),
          tabs: [{ id: "results", label: Tr.t("Results") },
                 { id: "appearance", label: Tr.t("Appearance") },
                 { id: "sigils", label: Tr.t("Sigils") },
                 { id: "clipboard", label: Tr.t("Clipboard") }],
          keywords: "launcher OLED minimal appearance motion speed icons semantic color mode rail search apps results fallback fallbacks web address url browser terminal command calculate run window timer note task board prefix sigil order recent frequency clipboard history copy paste images wipe lock",
          page: launcherPage },

        { id: "dock", category: "shell", icon: "󱂩", label: Tr.t("Dock"),
          blurb: Tr.t("The dock and the applications kept on it."),
          tabs: [],
          keywords: "dock apps applications launcher pinned kept favourite favorite running edge bottom left right align icon size magnify ground glass classic liquid background opacity shadow autohide taskbar menu windows close every screen monitors",
          page: dockPage },

        { id: "widgets", category: "shell", icon: "󰕮", label: Tr.t("Desktop"),
          blurb: Tr.t("What sits on the wallpaper, under the windows."),
          tabs: [],
          keywords: "widgets desktop wallpaper widget place drag size shape arrange edit tray face theme analogue modern sticker ground glass classic liquid background opacity shadow edges deck notes spectrum empty workspace",
          page: widgetsPage },

        { id: "modules", category: "shell", icon: "󰆧", label: Tr.t("Modules"),
          blurb: Tr.t("What the modules know, on the bar, the desktop and the panels."),
          tabs: [],
          keywords: "modules weather location place city github contributions username markets crypto bitcoin price currency exchange rate pet creature plush paper pixel egg species style lyrics lrclib song music media card cover shape round circle captures screenshots recordings photos file names suffix calendar events google outlook icloud ics ical link agenda khal notes note handwriting",
          page: modulesPage },

        { id: "appearance", category: "desk", icon: "󰏘", label: Tr.t("Appearance"),
          blurb: Tr.t("Wallpaper, terminal, fonts and the shell's motion."),
          tabs: [{ id: "wallpaper", label: Tr.t("Wallpaper") },
                 { id: "terminal", label: Tr.t("Terminal") },
                 { id: "type", label: Tr.t("Type") },
                 { id: "motion", label: Tr.t("Motion") }],
          keywords: "appearance theme colour color palette wallpaper spotify music artwork blur saturation brightness transition fade wipe wave circle random terminal kitty ground glass greeting fastfetch fa scene lava lamp critters koi invaders font family sans mono nerd icons typeface animation speed pace curve easing motion game mode performance",
          page: appearancePage },

        { id: "windows", category: "desk", icon: "󰖯", label: Tr.t("Windows"),
          blurb: Tr.t("How Hyprland lays out, draws and animates windows."),
          tabs: [],
          keywords: "windows layout dwindle master scrolling rounding border gaps inner outer opacity inactive blur refraction glass hyprglass shadow animation preset hyprland",
          page: windowsPage },

        { id: "scratchpads", category: "desk", icon: "󰖲", label: Tr.t("Scratchpads"),
          blurb: Tr.t("Special workspaces with a name, a key, an icon and a command."),
          tabs: [],
          keywords: "scratchpad scratchpads special workspace named toggle key shortcut command script terminal app launch icon glyph",
          page: scratchpadsPage },

        { id: "monitors", category: "desk", icon: "󰍹", label: Tr.t("Displays"),
          blurb: Tr.t("Screen layout, modes and the laptop lid."),
          tabs: [{ id: "arrangement", label: Tr.t("Arrangement") },
                 { id: "screen", label: Tr.t("The screen") },
                 { id: "lid", label: Tr.t("The lid") }],
          keywords: "displays monitor screen resolution refresh scale rotate transform vrr mirror extend primary lid clamshell laptop close brightness dim darker below backlight floor",
          page: monitorsPage },

        { id: "input", category: "desk", icon: "󰍽", label: Tr.t("Input"),
          blurb: Tr.t("The keyboard, the pointer and the cursor."),
          tabs: [{ id: "keyboard", label: Tr.t("Keyboard") },
                 { id: "pointer", label: Tr.t("Pointer") }],
          keywords: "input keyboard layout repeat mouse sensitivity pointer cursor size colour color shake find",
          page: inputPage },

        { id: "keys", category: "desk", icon: "󰌌", label: Tr.t("Keys"),
          blurb: Tr.t("Every keybinding, the shell's and Hyprland's."),
          tabs: [{ id: "shell", label: Tr.t("The shell's own") },
                 { id: "compositor", label: Tr.t("The compositor's") }],
          keywords: "keys shortcut shortcuts binding hotkey super rebind zen hide widgets",
          page: keysPage },

        { id: "session", category: "session", icon: "󰌾", label: Tr.t("Session"),
          blurb: Tr.t("Your account, the lock screen, face unlock and idle behaviour."),
          tabs: [{ id: "lock", label: Tr.t("Lock screen") },
                 { id: "face", label: Tr.t("Face unlock") },
                 { id: "idle", label: Tr.t("When you leave") }],
          keywords: "session lock blur password suspend security idle timeout sleep screen off dpms away never lock after avatar picture name account clock stacked inline flip face unlock howdy camera infrared enrol enroll scan faces recognise music song lyrics cover now playing",
          page: sessionPage },

        { id: "system", category: "session", icon: "󰍛", label: Tr.t("System"),
          blurb: Tr.t("Profiles, updates, language and this machine."),
          tabs: [{ id: "profiles", label: Tr.t("Profiles") },
                 { id: "updates", label: Tr.t("Updates") },
                 { id: "machine", label: Tr.t("This machine") }],
          keywords: "system about version update updates upgrade changelog commits cpu memory uptime reset defaults language spanish english profile profiles switch rename duplicate delete import export backup file json changed files edited deleted restore wallpapers .new config dotfiles keep mine",
          page: systemPage }
    ]

    // ── THE GUIDE ───────────────────────────────────────────────────────────
    //
    // Where the help button takes each page, or one part of it, on the
    // documentation site. Keyed "section" or "section/part".
    readonly property string guideRoot: "https://andreumassanet.github.io/impasto-docs/"
    readonly property var guides: ({
        "bar": "shell/bar/",
        "bar/layout": "shell/bar/#arranging",
        "bar/workspaces": "shell/bar/#size-and-workspaces",
        "island": "shell/island/#settings",
        "island/notifications": "shell/island/#notifications",
        "widgets": "shell/desktop/#arranging",
        "modules": "shell/desktop/",
        "controls": "shell/control-centre/#arranging",
        "dock": "shell/dock/#settings",
        "launcher": "shell/launcher/#settings",
        "launcher/sigils": "shell/launcher/#modes",
        "launcher/clipboard": "shell/launcher/#the-clipboard",
        "appearance": "shell/settings/#the-pages",
        "appearance/wallpaper": "theming/palettes/",
        "windows": "shell/settings/#the-pages",
        "monitors": "shell/displays/",
        "monitors/arrangement": "shell/displays/#arrangement",
        "monitors/screen": "shell/displays/#the-screen",
        "monitors/lid": "shell/displays/#the-lid",
        "input": "shell/settings/#the-pages",
        "keys": "shell/keys-and-packages/#changing-a-key",
        "session": "shell/lock-and-login/",
        "session/lock": "shell/lock-and-login/#the-lock-screen",
        "session/idle": "shell/lock-and-login/#when-you-leave-it-alone",
        "system": "shell/settings/#profiles",
        "system/machine": "shell/settings/#language"
    })

    readonly property string guide: root.guideRoot
        + (root.guides[`${root.section}/${root.tab}`] ?? root.guides[root.section] ?? "")

    // ── NAVIGATION ──────────────────────────────────────────────────────────
    //
    // A history rather than a single id, so a page that links to another can
    // be left with the back button.
    property var trail: [{ section: "bar", tab: "style" }]
    property int cursor: 0

    readonly property string section: root.trail[root.cursor].section
    readonly property string tab: root.trail[root.cursor].tab

    readonly property var current:
        root.sections.find(entry => entry.id === root.section) ?? root.sections[0]

    function firstTab(id: string): string {
        const entry = root.sections.find(other => other.id === id)
        return entry && entry.tabs.length > 0 ? entry.tabs[0].id : ""
    }

    // The part each section was last left on.
    property var visited: ({})

    function go(id: string, wanted: string): void {
        root.cancelReveal()
        const part = wanted !== undefined && wanted !== ""
            ? wanted : (root.visited[id] ?? root.firstTab(id))
        if (id === root.section && part === root.tab)
            return
        const path = root.trail.slice(0, root.cursor + 1)
        path.push({ section: id, tab: part })
        root.trail = path
        root.cursor = path.length - 1
        page.contentY = 0
    }

    function show(part: string): void {
        root.cancelReveal()
        if (part === root.tab)
            return
        const kept = Object.assign({}, root.visited)
        kept[root.section] = part
        root.visited = kept
        const path = root.trail.slice()
        path[root.cursor] = { section: root.section, tab: part }
        root.trail = path
        page.contentY = 0
    }

    function back(): void {
        root.cancelReveal()
        if (root.cursor > 0) {
            root.cursor--
            page.contentY = 0
        }
    }

    function forward(): void {
        root.cancelReveal()
        if (root.cursor < root.trail.length - 1) {
            root.cursor++
            page.contentY = 0
        }
    }

    function stepSection(delta: int): void {
        const entries = root.sidebar.filter(row => !row.heading)
        if (entries.length === 0)
            return
        const current = entries.findIndex(row => row.id === root.section)
        const next = current < 0 ? (delta > 0 ? 0 : entries.length - 1)
            : (current + delta + entries.length) % entries.length
        root.go(entries[next].id, "")
        sidebarList.positionViewAtIndex(root.sidebar.findIndex(row => row.id === entries[next].id), ListView.Contain)
    }

    function stepTab(delta: int): void {
        const tabs = root.current.tabs
        if (tabs.length === 0)
            return
        const index = tabs.findIndex(tab => tab.id === root.tab)
        root.show(tabs[(index + delta + tabs.length) % tabs.length].id)
    }

    property string filter: ""
    readonly property bool searching: root.filter.trim() !== ""
    readonly property var results: Search.find(root.sections, root.filter, label => Tr.t(label))
    property string searchSelection: ""
    onResultsChanged: {
        root.searchSelection = Search.select(root.results, root.searchSelection)
        if (sidebarList && root.searching) sidebarList.positionViewAtBeginning()
    }
    property Item revealedItem: null
    property var pendingReveal: null
    property int revealAttempts: 0
    property string revealMessage: ""

    property bool helpOpen: false
    readonly property var keyRows: Keymap.layout(root.searching ? "settings-search" : "settings", {searching:root.searching})
    function toggleHelp(): void {
        root.helpOpen = !root.helpOpen
        if (root.helpOpen && keyGuide.item) keyGuide.item.focusGuide()
        else search.forceActiveFocus()
    }
    function handleHelp(event: var): void {
        const result = Keymap.match(Keymap.layout("help"), event, Qt)
        event.accepted = true
        if (!result || !result.run) return
        if (result.id === "help" || result.id === "cancel") root.toggleHelp()
        else if (keyGuide.item) keyGuide.item.scroll(result.id === "up" || result.id === "page-up" ? -1 : 1,
            result.id === "page-up" || result.id === "page-down")
    }

    function focusSearch(): void {
        root.helpOpen = false
        search.forceActiveFocus()
        search.selectAll()
    }
    Shortcut { sequence: "Ctrl+L"; onActivated: root.focusSearch() }

    function clearFilter(): void {
        search.clear()
        root.filter = ""
        root.searchSelection = ""
    }
    function stepResult(delta: int): void {
        root.searchSelection = Search.step(root.results, root.searchSelection, delta)
        const index = root.results.findIndex(row => row.id === root.searchSelection)
        if (index >= 0) sidebarList.positionViewAtIndex(index, ListView.Contain)
    }
    function cancelReveal(): void {
        revealTimer.stop()
        revealScroll.stop()
        highlightTimer.stop()
        root.pendingReveal = null
        root.revealedItem = null
        root.revealMessage = ""
    }
    function openResult(row: var): void {
        if (!row) return
        root.searchSelection = row.id
        root.go(row.section, row.tab)
        if (!row.anchor) return
        root.pendingReveal = row
        root.revealAttempts = 0
        revealTimer.restart()
    }
    // Also used by IPC. No configuration writes or hidden preference changes.
    function openSetting(id: string): bool {
        const target = Search.destination(id)
        if (!target) return false
        root.clearFilter()
        root.openResult({id: target.id, section: target.section, tab: target.tab,
            anchor: target.id, fallback: target.fallback})
        return true
    }
    function tryReveal(): void {
        const request = root.pendingReveal
        if (!request || root.section !== request.section || root.tab !== request.tab) {
            root.cancelReveal()
            return
        }
        root.revealAttempts++
        let target = Search.anchor(pageLoader.item, request.anchor)
        // A collapsed reveal can still have nonzero child geometry. Do not
        // focus an inactive child, even during its closing animation.
        if (request.fallback && !SettingsService.musicWallpaper) target = null
        let fallback = false
        if (!target && request.fallback && root.revealAttempts >= 3) {
            target = Search.anchor(pageLoader.item, request.fallback)
            fallback = !!target
        }
        if (!target || page.height <= 0 || page.contentHeight <= 0) {
            if (root.revealAttempts < 20) return
            root.cancelReveal()
            root.revealMessage = Tr.t("Control not currently available")
            return
        }
        const point = target.mapToItem(page.contentItem, 0, 0)
        page.cancelFlick()
        const offset = page.originY + Search.revealOffset(page.contentY-page.originY,
            page.height, page.contentHeight, point.y-page.originY, target.height, 18)
        revealScroll.stop()
        if (Theme.motion > 0 && Math.abs(offset - page.contentY) > 1) {
            revealScroll.to = offset
            revealScroll.restart()
        } else page.contentY = offset
        root.revealedItem = target
        root.pendingReveal = null
        revealTimer.stop()
        root.revealMessage = fallback ? Tr.t("Enable Spotify artwork to show this control") : Tr.t("Setting found · Ctrl+L to search again")
        const control = Search.focusable(target)
        if (control) control.forceActiveFocus()
        highlightTimer.restart()
    }
    MotionNumber {
        id: revealScroll
        target: page
        property: "contentY"
        motionRole: "selection"
        legacyDuration: Theme.durationMedium
        legacyEasing: Easing.OutCubic
    }
    Timer { id: revealTimer; interval: 35; repeat: true; onTriggered: root.tryReveal() }
    Timer { id: highlightTimer; interval: 2400; onTriggered: { root.revealedItem = null; root.revealMessage = "" } }
    // A single overlay follows the actual production row. No per-row GPU
    // layer or permanent animation, and no pointer interception.
    Rectangle {
        parent: root.revealedItem || root
        anchors.fill: parent
        visible: root.revealedItem !== null
        radius: Theme.radiusSmall
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        z: 100
    }


    function matches(entry: var): bool {
        const term = root.filter.trim().toLowerCase()
        if (term === "")
            return true
        // Labels are translated; keywords are English, so both languages match.
        const parts = entry.tabs.map(part => part.label).join(" ").toLowerCase()
        return entry.label.toLowerCase().includes(term)
            || entry.keywords.includes(term)
            || entry.blurb.toLowerCase().includes(term)
            || parts.includes(term)
    }

    readonly property var shown: root.sections.filter(entry => root.matches(entry))

    // Flattened: a heading per non-empty group followed by its sections, so a
    // single ListView and scroll position covers the whole sidebar.
    readonly property var sidebar: {
        if (root.searching) return root.results
        const rows = []
        for (const group of root.categories) {
            const members = root.shown.filter(entry => entry.category === group.id)
            if (members.length === 0)
                continue
            rows.push({ heading: true, label: group.label, id: `head:${group.id}` })
            for (const entry of members)
                rows.push({ heading: false, label: entry.label,
                            icon: entry.icon, id: entry.id })
        }
        return rows
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: root.gap

        // ── SIDEBAR ─────────────────────────────────────────────────────────

        Rectangle {
            Layout.preferredWidth: 206
            Layout.maximumWidth: 206
            Layout.fillWidth: false
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.islandSurface
            border.color: Theme.islandBorder
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                // ── SIGNATURE ───────────────────────────────────────────────
                //
                // The name in the script face, beside the palette board painted
                // in the active palette.
                Item {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    implicitHeight: 38

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8

                        PaletteBoard {
                            anchors.verticalCenter: parent.verticalCenter
                            size: 34
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "impasto"
                            font.family: Theme.fontSignature
                            font.pixelSize: 28
                            color: Theme.text
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    radius: Theme.radiusSmall
                    color: Theme.island
                    border.color: search.activeFocus ? Theme.accent : Theme.islandBorder
                    border.width: 1

                    Behavior on border.color { MotionColor { motionRole: "feedback" } }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 9
                        anchors.rightMargin: 9
                        spacing: 8

                        Text {
                            text: "󰍉"
                            font.family: Theme.fontMono
                            font.pixelSize: 12
                            color: Theme.textMuted
                        }

                        TextInput {
                            id: search

                            Layout.fillWidth: true
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                            color: Theme.text
                            selectByMouse: true
                            selectionColor: Theme.accent
                            selectedTextColor: Theme.accentText
                            clip: true
                            focus: true

                            readOnly: root.helpOpen
                            onTextEdited: { root.searchSelection = ""; root.filter = text }
                            Keys.priority: Keys.BeforeItem
                            Keys.onShortcutOverride: event => {
                                const rows = root.helpOpen ? Keymap.layout("help") : root.keyRows
                                if (Keymap.match(rows, event, Qt, search.inputMethodComposing)) event.accepted = true
                            }
                            Keys.onPressed: event => {
                                if (search.inputMethodComposing) return
                                if (root.helpOpen) { root.handleHelp(event); return }
                                const help = Keymap.match(root.keyRows, event, Qt)
                                if (help && help.id === "help") {
                                    event.accepted = true
                                    if (help.run) root.toggleHelp()
                                    return
                                }
                                if (MenuKeys.dismiss(event, Qt)) {
                                    event.accepted = true
                                    if (search.text !== "") root.clearFilter()
                                    else root.closed()
                                    return
                                }
                                if (event.key === Qt.Key_Escape && search.text !== "") {
                                    event.accepted = true
                                    root.clearFilter()
                                    return
                                }
                                if (Actions.activation(event, Qt)) {
                                    if (root.searching) {
                                        event.accepted = true
                                        if (!event.isAutoRepeat) root.openResult(root.results.find(row => row.id === root.searchSelection))
                                    }
                                    return
                                }
                                if (root.searching) {
                                    if (MenuKeys.handle(event, Qt, { down: () => root.stepResult(1), up: () => root.stepResult(-1) })) return
                                    if (event.modifiers === Qt.NoModifier && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
                                        root.stepResult(event.key === Qt.Key_Up ? -1 : 1)
                                        event.accepted = true
                                    }
                                    return // C-f/C-b edit search text.
                                }
                                MenuKeys.handle(event, Qt, {
                                    down: () => root.stepSection(1), up: () => root.stepSection(-1),
                                    right: () => root.stepTab(1), left: () => root.stepTab(-1)
                                })
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: search.text === ""
                                text: Tr.t("Search settings")
                                font: search.font
                                color: Theme.textMuted
                            }
                        }
                        IconButton { icon: "󰌶"; accessibleName: Tr.t("Keyboard help · C-h"); keyboardFocusable: false; active: root.helpOpen; onClicked: root.toggleHelp() }
                        IconButton {
                            visible: !root.helpOpen && search.text !== ""
                            icon: "󰅖"
                            accessibleName: Tr.t("Clear search")
                            implicitWidth: 22
                            implicitHeight: 22
                            onClicked: { root.clearFilter(); search.forceActiveFocus() }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: !root.helpOpen && root.searching
                    text: root.results.length ? Tr.t("%1 results · C-k to open").arg(root.results.length) : Tr.t("No matching settings")
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                    elide: Text.ElideRight
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    ListView {
                    id: sidebarList
                    visible: !root.helpOpen
                    anchors.fill: parent
                    anchors.rightMargin: 12
                    clip: true
                    spacing: 1
                    model: root.sidebar
                    reuseItems: true
                    boundsBehavior: Flickable.StopAtBounds

                    delegate: Item {
                        id: entry

                        required property var modelData

                        readonly property bool active:
                            !entry.modelData.heading
                            && entry.modelData.id === (root.searching ? root.searchSelection : root.section)

                        width: ListView.view.width
                        height: entry.modelData.heading ? 24 : root.searching && entry.modelData.path ? 44 : 30

                        // Group heading; not clickable.
                        Text {
                            visible: entry.modelData.heading
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 3
                            text: entry.modelData.label
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeLabel
                            font.weight: Font.DemiBold
                            font.letterSpacing: 0.8
                            color: Theme.textMuted
                            opacity: 0.7
                        }

                        Rectangle {
                            visible: !entry.modelData.heading
                            anchors.fill: parent
                            radius: Theme.radiusSmall
                            color: entry.active ? Theme.islandSurfaceHover
                                : (entryMouse.containsMouse ? Theme.island : Qt.alpha(Theme.island, 0))
                            border.color: entry.active ? Theme.accent : "transparent"
                            border.width: 1

                            Behavior on color { MotionColor { motionRole: "feedback" } }
                            Behavior on border.color { MotionColor { motionRole: "feedback" } }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 11
                                anchors.rightMargin: 11
                                spacing: 11

                                Text {
                                    text: entry.modelData.icon ?? ""
                                    font.family: Theme.fontMono
                                    font.pixelSize: 13
                                    color: entry.active ? Theme.accent : Theme.textMuted
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        Layout.fillWidth: true
                                        text: entry.modelData.label
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeSmall
                                        font.weight: entry.active ? Font.DemiBold : Font.Normal
                                        color: entry.active ? Theme.accent : Theme.text
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        visible: root.searching && !!entry.modelData.path
                                        text: entry.modelData.path || ""
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeLabel
                                        color: Theme.textMuted
                                    }
                                }
                            }

                            MouseArea {
                                id: entryMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (root.searching) root.openResult(entry.modelData)
                                    else root.go(entry.modelData.id, "")
                                }
                            }
                        }
                    }
                    }
                    LauncherScrollBar {
                        anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: parent.right
                        visible: !root.helpOpen
                        width: 12; flickable: sidebarList; rowStep: 32
                    }
                    Loader {
                        id: keyGuide
                        anchors.fill: parent
                        visible: root.helpOpen
                        active: root.helpOpen
                        source: "../components/KeyGuide.qml"
                        onLoaded: {
                            item.rows = Qt.binding(() => Keymap.guideRows(root.keyRows))
                            item.dismissed.connect(root.toggleHelp)
                            item.focusGuide()
                        }
                    }
                }
            }
        }

        // ── PAGE ────────────────────────────────────────────────────────────

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.gap

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                IconButton {
                    icon: "󰅁"
                    iconSize: 13
                    enabled: root.cursor > 0
                    opacity: enabled ? 1 : 0.3
                    Behavior on opacity { MotionNumber { motionRole: "feedback" } }
                    onClicked: root.back()
                }

                IconButton {
                    icon: "󰅂"
                    iconSize: 13
                    enabled: root.cursor < root.trail.length - 1
                    opacity: enabled ? 1 : 0.3
                    Behavior on opacity { MotionNumber { motionRole: "feedback" } }
                    onClicked: root.forward()
                }

                Text {
                    Layout.fillWidth: true
                    text: root.revealMessage || Tr.t("Ctrl+L · Search settings")
                    elide: Text.ElideRight
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                }

                // This page, or this part of it, on the documentation site.
                IconButton {
                    icon: "󰋗"
                    iconSize: 13
                    onClicked: Qt.openUrlExternally(root.guide)
                }

                IconButton {
                    icon: "󰅖"
                    iconSize: 13
                    onClicked: root.closed()
                }
            }

            // One scroll area for the whole page, hero and strip included;
            // sections never scroll on their own.
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Flickable {
                id: page

                anchors.fill: parent
                anchors.rightMargin: 16
                clip: true
                contentWidth: width
                contentHeight: body.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                onMovementStarted: revealScroll.stop()

                ColumnLayout {
                    id: body

                    width: page.width
                    spacing: root.gap

                    SettingsHero {
                        Layout.fillWidth: true
                        icon: root.current.icon
                        title: root.current.label
                    }

                    TabStrip {
                        Layout.fillWidth: true
                        tabs: root.current.tabs
                        current: root.tab
                        onPicked: id => root.show(id)
                    }

                    Loader {
                        id: pageLoader

                        Layout.fillWidth: true
                        sourceComponent: root.current.page

                        readonly property string presentationKey: root.section + "/" + root.tab
                        onLoaded: {
                            pageLoader.item.tab = Qt.binding(() => root.tab)
                            pagePresentation.restart()
                        }
                        onPresentationKeyChanged: if (pagePresentation) pagePresentation.restart()
                        // Coalesce same-turn tab and Loader changes. Start only
                        // after the destination is present, without fading stale content.
                        Timer {
                            id: pagePresentation
                            interval: 0
                            onTriggered: {
                                if (!pageLoader.item) return
                                pageFade.stop()
                                if (Theme.motion > 0) pageFade.restart()
                                else pageLoader.opacity = 1
                            }
                        }

                        MotionNumber {
                            id: pageFade
                            target: pageLoader
                            property: "opacity"
                            from: 0.35
                            to: 1
                            motionRole: "enter"; legacyDuration: Theme.durationMedium; legacyEasing: Easing.OutCubic
                        }
                    }
                }
                }
                LauncherScrollBar {
                    anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.right: parent.right
                    width: 16; flickable: page; rowStep: 48
                    onSeekRequested: revealScroll.stop()
                }
            }
        }
    }

    Component { id: barPage;        BarSection {} }
    Component { id: islandPage;     IslandSection {} }
    // Widgets are arranged on the desktop itself, behind this window.
    Component { id: widgetsPage;    WidgetsSection {
        onArranging: root.closed() } }
    Component { id: modulesPage;    ModulesSection {} }
    // Open the control centre before closing, while this panel still exists
    // to emit the request.
    Component { id: controlsPage;   ControlsSection {
        onArranging: {
            root.panelRequested("controls")
            root.closed()
        } } }
    Component { id: dockPage;       DockSection {} }
    Component { id: launcherPage;   LauncherSection {} }
    Component { id: appearancePage; AppearanceSection {
        onPanelRequested: name => root.panelRequested(name) } }
    Component { id: windowsPage;    WindowsSection {} }
    Component { id: inputPage;      InputSection {} }
    Component { id: monitorsPage;   MonitorsSection {} }
    Component { id: scratchpadsPage; ScratchpadsSection {} }
    Component { id: keysPage;       KeysSection {} }
    Component { id: sessionPage;    SessionSection {} }
    Component { id: systemPage;     SystemSection {} }
}
