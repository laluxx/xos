import QtQuick
import QtQuick.Layouts
import Quickshell
import Quickshell.Io
import "../../theme"
import "../../services"
import "../../components"
import "../../components/MenuKeys.js" as MenuKeys

// Shipped Markdown is the single source of truth. No remote fetch, polling,
// release-note duplication, or side effects on opening a version.
FocusScope {
    id: root
    signal closed()
    signal navigationBack()
    property bool canGoBack: false
    property int requestedCycle: 0
    property string lastNavigationFocus: "versions"
    function navigationFocusKey(): string { return lastNavigationFocus }
    function navigationContext(): var { return release ? {cycle:release.cycle} : {} }
    function restoreNavigationFocus(key: string): void {
        if (key === "article") article.focusDocument()
        else if (key === "filter") versionFilter.forceActiveFocus()
        else forceSearchFocus()
    }
    function selectRequestedCycle(): void {
        if (requestedCycle <= 0) return
        const index = releases.findIndex(release => Number(release.cycle) === requestedCycle)
        if (index >= 0) { versionFilter.clear(); select(index) }
    }
    onRequestedCycleChanged: selectRequestedCycle()
    property var releases: []
    property int selected: 0
    property string error: ""
    readonly property var release: releases[selected] || null
    readonly property var visibleReleases: {
        const query = versionFilter.text.trim().toLowerCase()
        if (!query) return releases
        return releases.filter(item => {
            const cycle = String(item.cycle).padStart(2, "0")
            return (Tr.t("Cycle") + " " + cycle + " " + item.title).toLowerCase().includes(query)
                || String(item.cycle) === query
        })
    }
    readonly property int visibleSelected: release ? visibleReleases.findIndex(item => item.cycle === release.cycle) : -1
    readonly property bool missingRequestedCycle: requestedCycle > 0 && !reader.running && releases.length > 0 && !releases.some(item => Number(item.cycle) === requestedCycle)
    function forceSearchFocus(): void { versions.forceActiveFocus() }
    function selectVisible(index: int): void {
        if (!visibleReleases.length) return
        const item = visibleReleases[Math.max(0, Math.min(visibleReleases.length - 1, index))]
        select(releases.findIndex(candidate => candidate.cycle === item.cycle))
    }
    function moveVisible(delta: int): void {
        selectVisible(visibleSelected < 0 ? (delta < 0 ? visibleReleases.length - 1 : 0) : visibleSelected + delta)
    }
    function select(index: int): void {
        if (!releases.length || index < 0) return
        const next = Math.max(0, Math.min(releases.length - 1, index))
        selected = next
        const visibleIndex = visibleSelected
        if (visibleIndex >= 0) versions.positionViewAtIndex(visibleIndex,ListView.Contain)
    }
    Component.onCompleted: { reader.running = true; forceSearchFocus() }
    Process {
        id: reader
        command: ["python3", Quickshell.shellPath("scripts/island_changelog.py")]
        onExited: code => { if (code !== 0) root.error = Tr.t("Could not read release notes") }
        stdout: StdioCollector {
            onStreamFinished: {
                try { root.releases = JSON.parse(text); root.selectRequestedCycle() }
                catch (_) { root.error = Tr.t("Could not read release notes") }
            }
        }
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 12
        IslandPanelHeader {
            title: Tr.t("Changelog")
            subtitle: root.release ? Tr.t("Cycle") + " " + String(root.release.cycle).padStart(2, "0") : Tr.t("WHAT'S NEW")
            icon: "󰋚"
            canGoBack: root.canGoBack
            onBack: root.navigationBack()
            onClosed: root.closed()
            actions: [
                PillButton {
                    text: Tr.t("Latest")
                    enabled: root.releases.length > 0 && (root.selected !== 0 || versionFilter.text !== "")
                    onClicked: { versionFilter.clear(); root.select(0); root.forceSearchFocus() }
                }
            ]
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 12
            ColumnLayout {
                Layout.preferredWidth: Math.max(108, Math.min(220, root.width * 0.27))
                Layout.minimumWidth: 96
                Layout.fillHeight: true
                spacing: 5
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 32
                    color: Theme.surface; radius: Theme.radiusSmall
                    border.color: versionFilter.activeFocus ? Theme.accent : Theme.border
                    Text {
                        anchors.fill: parent; anchors.margins: 7
                        visible: !versionFilter.text; text: Tr.t("Find cycle…")
                        color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                        verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                    }
                    TextInput {
                        id: versionFilter
                        anchors.fill: parent; anchors.margins: 7
                        color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                        clip: true; selectByMouse: true; verticalAlignment: Text.AlignVCenter
                        Accessible.name: Tr.t("Filter release versions")
                        onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "filter"
                        Keys.priority: Keys.BeforeItem
                        Keys.onPressed: event => {
                            if (versionFilter.inputMethodComposing) return
                            MenuKeys.handle(event, Qt, {down: () => { root.moveVisible(1); versions.forceActiveFocus() }, up: () => { root.moveVisible(-1); versions.forceActiveFocus() }})
                        }
                        Keys.onDownPressed: { root.moveVisible(1); versions.forceActiveFocus() }
                        onAccepted: { if (root.visibleReleases.length) { root.selectVisible(Math.max(0, root.visibleSelected)); versions.forceActiveFocus() } }
                    }
                }
                ListView {
                    id: versions
                    onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "versions"
                    Layout.fillWidth: true; Layout.fillHeight: true
                    activeFocusOnTab: true; clip: true; spacing: 4
                    model: root.visibleReleases
                    currentIndex: root.visibleSelected
                    keyNavigationEnabled: false
                    Accessible.name: Tr.t("Release versions")
                    Keys.onUpPressed: root.moveVisible(-1)
                    Keys.onDownPressed: root.moveVisible(1)
                    Keys.onPressed: event => {
                        if (MenuKeys.handle(event, Qt, {down: () => root.moveVisible(1), up: () => root.moveVisible(-1), right: () => article.focusDocument(), left: () => versionFilter.forceActiveFocus()})) return
                        if (event.key === Qt.Key_Home) root.selectVisible(0)
                        else if (event.key === Qt.Key_End) root.selectVisible(versions.count - 1)
                        else return
                        event.accepted = true
                    }
                    Keys.onRightPressed: article.focusDocument()
                    delegate: Rectangle {
                        id: row
                        required property int index; required property var modelData
                        readonly property bool chosen: root.release?.cycle === modelData.cycle
                        width: versions.width; height: 46; radius: Theme.radiusMedium
                        color: chosen ? Theme.surfaceHover : hover.hovered ? Theme.surface : "transparent"
                        border.color: chosen && versions.activeFocus ? Theme.accent : "transparent"
                        Behavior on color { MotionColor { motionRole: "feedback" } }
                        Accessible.role: Accessible.ListItem
                        Accessible.name: row.modelData.title
                        Accessible.selected: row.chosen
                        ColumnLayout {
                            anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8
                            anchors.topMargin: 5; anchors.bottomMargin: 5; spacing: 0
                            Text {
                                Layout.fillWidth: true
                                text: `${Tr.t("Cycle")} ${String(row.modelData.cycle).padStart(2,"0")}`
                                color: row.chosen ? Theme.accent : Theme.text; font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeRegular; font.bold: row.chosen; elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: row.modelData.title.replace(/^Cycle\s+\d+\s*[-–—:]?\s*/i, "")
                                textFormat: Text.PlainText
                                color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                                elide: Text.ElideRight
                            }
                        }
                        HoverHandler { id: hover }
                        TapHandler { onTapped: { root.selectVisible(row.index); versions.forceActiveFocus() } }
                    }
                    Text {
                        parent: versions
                        anchors.centerIn: parent; width: parent.width - 8
                        visible: !versions.count && versionFilter.text !== ""
                        text: Tr.t("No matching versions"); wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
                        font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall; color: Theme.textMuted
                    }
                }
            }
            IslandReader {
                id: article
                Layout.fillHeight: true; Layout.fillWidth: true
                markdown: true
                documentKey: root.release ? String(root.release.cycle) : "loading"
                documentText: root.release ? root.release.markdown : reader.running ? Tr.t("Loading release notes…") : root.error || Tr.t("No release notes installed")
                fontPixelSize: Math.max(12, Math.min(22, SettingsService.islandChangelogFont))
                onActiveFocusChanged: if (activeFocus) root.lastNavigationFocus = "article"
            }
        }
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: root.missingRequestedCycle ? Tr.t("Requested cycle %1 is not installed").arg(root.requestedCycle) : root.release?.truncated ? Tr.t("Release note truncated at the read limit") : Tr.t("Local release notes · Up/Down to change version"); color: Theme.textMuted; font.pixelSize: Theme.fontSizeSmall }
    }
}
