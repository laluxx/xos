// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   W O R K S P A C E S   W I D G E T                                      │
// │   the workspace strip · dots, bars, rings or the number written out      │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import QtQuick.Layouts

import Quickshell
import Quickshell.Widgets

import "../../theme"
import "../../services"
import "../../components"
import "../../components/WorkspaceNavigation.js" as Navigation
import "../../components/WorkspaceMorph.js" as Morph

// Three states, by shape and weight alone:
//
//     focused    the accent: a wide pill, the tallest bar, the largest ring,
//                or a pill behind the number
//     occupied   solid but dim, or the number in full
//     empty      dimmer still: a grey dot or bar, a hollow ring, a grey number
//
// The first few are always shown; the rest appear with use. The dot's pill
// and the number's pill slide between positions rather than switching. Drawn
// in the accent: unlike the battery it carries no warning, so it follows the
// palette.
Rectangle {
    id: root

    // Inside the one capsule it drops its own capsule and padding.
    property bool chromeless: false
    property bool overWallpaper: false
    readonly property color dim: root.overWallpaper ? Theme.barInkDim : Theme.indicatorDim
    // `SettingsService.workspaceStyle` unless a picker draws another; plain
    // numbers while Super is held, when `workspaceNumbersOnSuper` says so.
    property string style: SettingsService.workspaceNumbersOnSuper === true && HyprlandService.superHeld
        ? "numbers" : SettingsService.workspaceStyle
    // A still strip for the settings: five, the second focused, the first and
    // third occupied, and nothing to click.
    property bool preview: false


    // One clock for all marks, not one geometry animation per style per slot.
    property var morphState: Morph.stationary(style)
    property bool initialized: false
    readonly property int styleBudget: preview || !visible ? 0 : Math.round(Theme.motionDuration("selection", Theme.durationMedium)*.75)
    readonly property var weights: Morph.weights(morphState)
    readonly property real writtenWeight: weights[3] + weights[4] + weights[5] + weights[6]
    readonly property real plateWeight: writtenWeight + (SettingsService.workspaceSlidingIndicator ? weights[0] : 0)
    function retargetStyle(): void {
        if (!initialized) return
        if (styleBudget === 0) morphState = Morph.stationary(style)
        else morphState = ({x: morphState.x, v: morphState.v, pending: true})
    }
    onStyleChanged: retargetStyle()
    onStyleBudgetChanged: { retargetStyle(); if (styleBudget === 0) syncSlots() }
    FrameAnimation {
        running: root.initialized && root.morphState.pending && root.styleBudget > 0
        onTriggered: root.morphState = Morph.advance(root.morphState, root.style, frameTime * 1000, root.styleBudget)
    }
    readonly property var wantedIds: preview ? [1,2,3,4,5]
        : SettingsService.workspaceGrouped ? groupIds
        : Morph.candidates(HyprlandService.baseOn(screenName), HyprlandService.slots,
            HyprlandService.occupiedIds, activeId, HyprlandService.span).filter(n => root.isShown(n))
    ListModel { id: slotsModel }
    property var currentIds: []
    property bool initialPopulation: true
    function syncSlots(): void {
        if (!initialized) return
        const desired = new Set(wantedIds)
        // Keep only a bounded outgoing set during the closing transition.
        // Re-entering IDs retain their delegate, including in-flight motion.
        const outgoing = currentIds.filter(id => !desired.has(id))
        const retained = styleBudget > 0 ? outgoing.slice(-Math.max(10,desired.size)) : []
        const next = Array.from(new Set(wantedIds.concat(retained))).sort((a,b) => a-b)
        for (const edit of Morph.edits(currentIds,next)) {
            if (edit.remove) slotsModel.remove(edit.at)
            else slotsModel.insert(edit.at, {workspaceId: edit.id, shown: true, entering: !initialPopulation})
        }
        currentIds = next
        for (let i=0; i<next.length; ++i) {
            const shown = desired.has(next[i])
            if (slotsModel.get(i).shown !== shown) slotsModel.setProperty(i,"shown",shown)
        }
    }
    function pruneSlots(): void {
        const next = currentIds.slice()
        for (let i=next.length-1; i>=0; --i) {
            const slot = repeater.itemAt(i)
            if (slot && !slot.shown && slot.presence <= 0) {
                slotsModel.remove(i)
                next.splice(i,1)
            }
        }
        currentIds = next
    }
    function performanceSnapshot(): var { return {delegates:slotsModel.count, styleClock:morphState.pending && styleBudget>0} }
    onWantedIdsChanged: syncSlots()
    Component.onCompleted: {
        morphState = Morph.stationary(style)
        initialized = true
        syncSlots()
        initialPopulation = false
    }

    // The strip is about the screen it is drawn on: which workspace it is
    // showing and, per screen, which ten are its own. Off a screen of its own
    // it falls back to the focused one.
    readonly property string screenName: root.QsWindow.window?.screen?.name ?? ""
    readonly property int activeId: root.preview ? 2
        : HyprlandService.activeOn(root.screenName) || HyprlandService.activeId

    // Stable dot slots allow the active pill to travel without moving every
    // neighbouring workspace. Existing styles and explicit profiles survive.
    readonly property bool slidingDots: root.style === "dots" && SettingsService.workspaceSlidingIndicator
    readonly property var navigationBounds: Navigation.bounds(root.activeId,
        HyprlandService.baseOn(root.screenName), HyprlandService.maximum, HyprlandService.perScreen)
    readonly property var groupIds: Navigation.group(root.activeId, root.navigationBounds, HyprlandService.slots)
    property var wheelState: ({ kind: "", remainder: 0, steps: 0 })
    property int pendingWorkspace: 0
    property string pendingSpecial: ""

    Timer {
        id: wheelReset
        interval: 220
        onTriggered: {
            root.pendingWorkspace = 0
            root.pendingSpecial = ""
            root.wheelState = ({ kind: "", remainder: 0, steps: 0 })
        }
    }

    onActiveIdChanged: if (root.pendingWorkspace === root.activeId) root.pendingWorkspace = 0

    function scroll(event: var): void {
        if (root.preview || !SettingsService.workspaceWheel) {
            event.accepted = false
            return
        }
        const pixels = event.pixelDelta.y || event.pixelDelta.x
        const angle = event.angleDelta.y || event.angleDelta.x
        if (!pixels && !angle) {
            event.accepted = false
            return
        }
        event.accepted = true
        root.wheelState = Navigation.wheel(root.wheelState, pixels, angle)
        wheelReset.restart()
        if (!root.wheelState.steps)
            return
        const specialName = HyprlandService.specialOn(root.screenName)
        // Match Caelestia: close the special workspace before scrolling the
        // ordinary strip. One close request per gesture avoids reopening it.
        if (specialName !== "") {
            if (root.pendingSpecial !== specialName) {
                root.pendingSpecial = specialName
                HyprlandService.toggleSpecial(specialName.replace(/^special:/, ""))
            }
            return
        }
        if (root.pendingSpecial !== "")
            return
        const from = root.pendingWorkspace || root.activeId
        const target = Navigation.step(from, root.wheelState.steps, root.navigationBounds)
        if (target !== from && target !== root.activeId) {
            root.pendingWorkspace = target
            HyprlandService.focus(target)
        }
    }

    readonly property int dotSize: 6
    readonly property int activeWidth: 22
    readonly property int barWidth: 3
    readonly property int ringSize: 7
    readonly property real slotSpacing: 8 - 6 * root.writtenWeight
    // Around a number, inside its pill.
    readonly property int glyphPad: 6
    readonly property int pillHeight: Math.min(20, Theme.capsuleHeight - 10)
    // The focused workspace's applications, one icon per class, after its
    // mark: inside the pill in the written styles, beside the shape in the
    // others (`workspaceApps`).
    property bool apps: SettingsService.workspaceApps
    readonly property int appsShown: 4
    readonly property int appsSpacing: 5
    readonly property int appIconSize: root.pillHeight - 6

    // The icons for a workspace: its windows' classes, each once, resolved
    // the way the dock resolves them. The preview borrows the dock's first
    // pinned applications rather than asking for windows.
    function appIconsOn(n: int): var {
        const icons = []
        if (root.preview) {
            for (const id of DockService.pinned.slice(0, 2)) {
                const entry = DockService.entryOf(id)
                if (entry)
                    icons.push(Theme.appIcon(entry.icon))
            }
            return icons
        }
        const seen = []
        for (const client of HyprlandService.clientsOn(n)) {
            const windowClass = client.class || client.initialClass || ""
            if (windowClass === "" || seen.indexOf(windowClass) >= 0)
                continue
            seen.push(windowClass)
            const entry = DockService.entryOf(DockService.idFor(windowClass))
            icons.push(Theme.appIcon(entry ? entry.icon : windowClass.toLowerCase()))
            if (icons.length === root.appsShown)
                break
        }
        return icons
    }

    // The number a workspace is written as, in the written styles.
    function glyphOf(n: int, alphabet: string): string {
        switch (alphabet) {
        case "roman": {
            if (n < 1 || n > 99) return String(n)
            const table = [[90, "XC"], [50, "L"], [40, "XL"], [10, "X"], [9, "IX"], [5, "V"], [4, "IV"], [1, "I"]]
            let out = ""
            for (const [value, mark] of table)
                while (n >= value) { out += mark; n -= value }
            return out
        }
        case "kanji": {
            if (n < 1 || n > 99) return String(n)
            const digits = ["", "一", "二", "三", "四", "五", "六", "七", "八", "九"]
            if (n < 10)
                return digits[n]
            return (n >= 20 ? digits[Math.floor(n / 10)] : "") + "十" + digits[n % 10]
        }
        case "greek":
            return "αβγδεζηθικλμνξοπρστυφχψω".charAt(n - 1) || String(n)
        default:
            return String(n)
        }
    }

    function isShown(n: int): bool {
        return root.preview ? n <= 5 : SettingsService.workspaceGrouped
            ? root.groupIds.indexOf(n) >= 0 : HyprlandService.isVisibleOn(n, root.screenName)
    }

    function isOccupied(n: int): bool {
        return root.preview ? n === 1 || n === 3 : HyprlandService.isOccupied(n)
    }

    implicitHeight: Theme.capsuleHeight
    // Each slot carries its own gap, so a collapsed one takes no space; the
    // spare gap is subtracted here.
    implicitWidth: Math.max(0, layout.implicitWidth - root.slotSpacing)
        + (root.chromeless ? 0 : (20 - 8 * root.writtenWeight))
    radius: Theme.radiusPill

    color: root.chromeless ? "transparent" : Theme.islandGround
    border.color: Theme.islandRim
    border.width: root.chromeless ? 0 : 1

    GlassSheen {
        shape: root
        visible: Theme.glass && !root.chromeless
    }

    // One active indicator travels between stable dot slots or written marks.
    WorkspacePlate {
        trailEnabled: SettingsService.workspaceTrail && root.slidingDots
        motionRole: "workspace"
        readonly property Item slot: {
            repeater.count
            const index = root.currentIds.indexOf(root.activeId)
            return index >= 0 ? repeater.itemAt(index) : null
        }

        visible: opacity > 0 && !!slot && slot.shown
        opacity: root.plateWeight
        targetX: slot ? layout.x + slot.x + (slot.width-targetWidth)/2
            - slot.iconsWidth*(1-root.writtenWeight)*slot.presence/2 : 0
        targetWidth: slot && root.plateWeight > 0 ? (root.activeWidth * (root.plateWeight-root.writtenWeight)
            + slot.writtenWidth + slot.iconsWidth*root.writtenWeight)/root.plateWeight*slot.presence : 0
        height: root.dotSize + (root.pillHeight - root.dotSize) * root.writtenWeight
        anchors.verticalCenter: parent.verticalCenter
        animated: !root.preview && !root.morphState.pending
    }

    RowLayout {
        id: layout
        anchors.centerIn: parent
        // Row spacing would still surround a collapsed slot.
        spacing: 0

        // Sparse model: only displayed workspace IDs own delegates. Retained
        // IDs survive style changes and structural edits without recreation.
        Repeater {
            id: repeater
            model: slotsModel
            Item {
                id: slot
                required property int workspaceId
                required property bool shown
                required property bool entering
                readonly property real presence: presenceMotion.value
                MotionScalar {
                    id: presenceMotion
                    destination: slot.shown ? 1 : 0
                    animateInitial: slot.entering
                    role: "feedback"
                    animate: root.styleBudget > 0
                }
                onPresenceChanged: if (!shown && presence <= 0) Qt.callLater(root.pruneSlots)
                onShownChanged: if (!shown && presence <= 0) Qt.callLater(root.pruneSlots)
                readonly property bool focused: root.activeId === workspaceId
                readonly property bool occupied: root.isOccupied(workspaceId)
                readonly property bool hovered: mouse.containsMouse
                readonly property var icons: root.apps && focused ? root.appIconsOn(workspaceId) : []
                readonly property real iconsWidth: icons.length * (root.appIconSize + root.appsSpacing)
                readonly property real dotWidth: SettingsService.workspaceSlidingIndicator ? root.activeWidth : root.dotSize + (root.activeWidth-root.dotSize)*focusMotion.value
                readonly property real ringWidth: root.ringSize + 2*focusMotion.value
                readonly property real writtenWidth: numeral.weight*numeral.naturalWidth + roman.weight*roman.naturalWidth
                    + kanji.weight*kanji.naturalWidth + greek.weight*greek.naturalWidth
                readonly property real glyphWidth: root.writtenWeight > 0 ? writtenWidth/root.writtenWeight : root.pillHeight
                readonly property int workspaceNumber: root.preview ? workspaceId : HyprlandService.numberOn(workspaceId,root.screenName)
                readonly property color glyphInk: focused ? Theme.accentText : hovered && !root.overWallpaper ? Theme.accent : occupied ? Theme.text : root.dim
                MotionScalar { id: focusMotion; destination: slot.focused ? 1 : 0; role: "workspace"; animate: root.styleBudget > 0 && (root.weights[1] > 0 || root.weights[2] > 0 || (!SettingsService.workspaceSlidingIndicator && root.weights[0] > 0)) }
                readonly property real shape: root.weights[0]*dotWidth + root.weights[1]*root.barWidth
                    + root.weights[2]*(root.ringSize+2) + writtenWidth
                Layout.preferredWidth: (shape + iconsWidth + root.slotSpacing)*presence
                opacity: presence
                visible: presence > 0
                clip: presence < 1
                Layout.preferredHeight: Theme.capsuleHeight
                Layout.alignment: Qt.AlignVCenter

                // A single shape morphs dots, bars and rings. Its geometry is
                // derived from the shared weights, with no per-style loaders.
                Rectangle {
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: -slot.iconsWidth/2
                    width: root.weights[0]*(SettingsService.workspaceSlidingIndicator ? root.dotSize : slot.dotWidth)
                        + root.weights[1]*root.barWidth + root.weights[2]*slot.ringWidth
                        + root.writtenWeight*slot.glyphWidth
                    height: root.weights[0]*root.dotSize + root.weights[1]*((slot.occupied ? 9 : 5) + (slot.occupied ? 5 : 9)*focusMotion.value)
                        + root.weights[2]*slot.ringWidth + root.writtenWeight*root.pillHeight
                    radius: Math.min(width,height)/2
                    visible: opacity > 0
                    opacity: Math.max(0, 1-root.writtenWeight-(slot.focused && SettingsService.workspaceSlidingIndicator ? root.weights[0] : 0))
                    color: Qt.alpha(slot.focused || slot.hovered || slot.occupied ? Theme.accent : root.dim,
                        slot.focused || slot.hovered ? 1 : slot.occupied ? .55 : 1-root.weights[2])
                    border.color: root.dim
                    border.width: slot.focused || slot.hovered || slot.occupied ? 0 : 1.5*root.weights[2]
                    Behavior on color { enabled: !root.preview && !root.morphState.pending; MotionColor { motionRole: "feedback" } }
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: Math.max(0,slot.width-root.slotSpacing)
                    height: root.pillHeight
                    radius: height/2
                    visible: opacity > 0
                    opacity: root.overWallpaper && slot.hovered && !slot.focused ? root.writtenWeight : 0
                    color: Theme.surfaceHoverIn(QsWindow.window)
                }
                Row {
                    anchors.centerIn: parent
                    spacing: root.appsSpacing
                    Item {
                        width: slot.shape
                        height: root.pillHeight
                        GlyphFace {
                            id: numeral
                            alphabet: "numbers"
                            selectedStyle: root.style
                            weight: root.weights[3]
                            label: active ? root.glyphOf(slot.workspaceNumber,alphabet) : ""
                            minimumWidth: root.pillHeight
                            horizontalPadding: root.glyphPad
                            ink: slot.glyphInk
                        }
                        GlyphFace {
                            id: roman
                            alphabet: "roman"
                            selectedStyle: root.style
                            weight: root.weights[4]
                            label: active ? root.glyphOf(slot.workspaceNumber,alphabet) : ""
                            minimumWidth: root.pillHeight
                            horizontalPadding: root.glyphPad
                            ink: slot.glyphInk
                        }
                        GlyphFace {
                            id: kanji
                            alphabet: "kanji"
                            selectedStyle: root.style
                            weight: root.weights[5]
                            label: active ? root.glyphOf(slot.workspaceNumber,alphabet) : ""
                            minimumWidth: root.pillHeight
                            horizontalPadding: root.glyphPad
                            ink: slot.glyphInk
                        }
                        GlyphFace {
                            id: greek
                            alphabet: "greek"
                            selectedStyle: root.style
                            weight: root.weights[6]
                            label: active ? root.glyphOf(slot.workspaceNumber,alphabet) : ""
                            minimumWidth: root.pillHeight
                            horizontalPadding: root.glyphPad
                            ink: slot.glyphInk
                        }
                    }
                    Repeater {
                        model: slot.icons
                        IconImage {
                            required property string modelData
                            anchors.verticalCenter: parent.verticalCenter
                            implicitSize: root.appIconSize
                            source: modelData
                        }
                    }
                }

                // Fills the slot, gap included; a 6 px target is too small.
                StateLayer {
                    id: mouse
                    enabled: !root.preview && slot.shown
                    visualFeedback: false
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: event => {
                        if (event.button === Qt.RightButton)
                            ModuleService.contextRequested("workspaces", JSON.stringify(["workspace", String(slot.workspaceId)]), root.screenName)
                        else HyprlandService.focus(slot.workspaceId)
                    }
                    onWheel: event => root.scroll(event)
                }
            }
        }

        // A special workspace open over this screen, in every style: its
        // name and the applications in it; a click hides it. Never in a
        // preview, which is a picture of the strip and not of this screen.
        Rectangle {
            id: special

            readonly property string name: root.preview ? ""
                : HyprlandService.specialOn(root.screenName)
            readonly property string short: special.name.replace(/^special:/, "")
            readonly property var icons: {
                const icons = []
                if (special.name === "") return icons
                const seen = []
                for (const client of HyprlandService.specialClientsOf(special.name)) {
                    const windowClass = client.class || client.initialClass || ""
                    if (windowClass === "" || seen.indexOf(windowClass) >= 0)
                        continue
                    seen.push(windowClass)
                    const entry = DockService.entryOf(DockService.idFor(windowClass))
                    icons.push(Theme.appIcon(entry ? entry.icon : windowClass.toLowerCase()))
                    if (icons.length === root.appsShown)
                        break
                }
                return icons
            }

            visible: special.name !== ""
            Layout.leftMargin: visible ? root.slotSpacing + 2 : 0
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: visible ? specialRow.implicitWidth + 2 * root.glyphPad + 2 : 0
            implicitHeight: root.pillHeight
            radius: height / 2
            color: Qt.alpha(Theme.accent, 0.22)
            border.color: Theme.accent
            border.width: 1

            Row {
                id: specialRow

                anchors.centerIn: parent
                spacing: root.appsSpacing

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    // The label Settings › Scratchpads gives it, else its name.
                    text: special.short === "scratchpad" ? Tr.t("Scratchpad")
                        : (Array.from(SettingsService.overviewScratchpads ?? [])
                            .find(pad => pad.name === special.short)?.label || special.short)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    font.weight: Font.DemiBold
                    color: Theme.text
                }

                Repeater {
                    model: special.icons

                    IconImage {
                        required property string modelData

                        anchors.verticalCenter: parent.verticalCenter
                        implicitSize: root.appIconSize
                        source: modelData
                    }
                }
            }

            StateLayer {
                cornerRadius: special.radius
                onClicked: HyprlandService.toggleSpecial(special.short)
                onWheel: event => root.scroll(event)
            }
        }
    }
}
