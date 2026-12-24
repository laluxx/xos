import QtQuick
import QtQuick.Layouts
import "Keymap.js" as Keymap
import "../theme"
import "../services"

// This guide owns local keyboard focus while visible, not a second compositor grab.
// Its owners restore the previous search/menu focus when it closes.
Rectangle {
    id: root
    property var rows: []
    property color ink: Theme.accent
    signal dismissed()
    readonly property var helpKeys: Keymap.layout("help")
    property int currentRow: -1
    readonly property real scrollPosition: view.contentY
    activeFocusOnTab: true
    Accessible.role: Accessible.List
    Accessible.name: Tr.t("Available shortcuts")
    onRowsChanged: currentRow = -1

    function focusGuide(): void { root.forceActiveFocus(Qt.ShortcutFocusReason) }
    Keys.priority: Keys.BeforeItem
    Keys.onShortcutOverride: event => {
        if (Keymap.match(root.helpKeys, event, Qt)) event.accepted = true
    }
    Keys.onPressed: event => {
        const result = Keymap.match(root.helpKeys, event, Qt)
        event.accepted = true
        if (!result || !result.run) return
        if (result.id === "help" || result.id === "cancel") root.dismissed()
        else root.scroll(result.id === "up" || result.id === "page-up" ? -1 : 1,
            result.id === "page-up" || result.id === "page-down")
    }
    Keys.onTabPressed: event => { event.accepted = true; root.scroll(1, false) }
    Keys.onBacktabPressed: event => { event.accepted = true; root.scroll(-1, false) }
    radius: Theme.radiusMedium
    color: Qt.alpha(Theme.text, 0.045)
    clip: true
    opacity: 0
    Component.onCompleted: opacity = 1
    Behavior on opacity { MotionNumber { motionRole: "entrance" } }

    function scroll(delta: int, page: bool): void {
        if (!root.rows.length || view.height <= 0) return
        view.cancelFlick()
        if (page) {
            view.contentY = Math.max(0, Math.min(Math.max(0, view.contentHeight - view.height), view.contentY + delta * Math.max(30, view.height - 24)))
            // Pick the first visible shortcut after paging, not a heading.
            for (let i = 0; i < root.rows.length; ++i) {
                const row = guideRows.itemAt(i)
                if (row && !root.rows[i].heading && row.y + row.height > view.contentY) {
                    root.currentRow = i
                    break
                }
            }
            return
        }
        const next = Keymap.guideStep(root.rows, root.currentRow, delta)
        if (next < 0 || next === root.currentRow) return
        const row = guideRows.itemAt(next)
        if (!row) return
        root.currentRow = next
        const top = row.y, bottom = row.y + row.height
        const wanted = top < view.contentY ? top : bottom > view.contentY + view.height ? bottom - view.height : view.contentY
        view.contentY = Math.max(0, Math.min(Math.max(0, view.contentHeight - view.height), wanted))
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: Tr.t("Available shortcuts"); color: Theme.text; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeRegular; font.weight: Font.DemiBold; elide: Text.ElideRight }
            Rectangle {
                Layout.preferredWidth: 56; Layout.preferredHeight: 26; radius: 13
                color: closeMouse.containsMouse ? Qt.alpha(root.ink, 0.18) : Qt.alpha(Theme.text, 0.06)
                Behavior on color { MotionColor { motionRole: "feedback" } }
                Text { anchors.centerIn: parent; text: "C-g ×"; color: Theme.text; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeSmall }
                Accessible.role: Accessible.Button
                Accessible.name: Tr.t("Close keyboard help")
                Accessible.onPressAction: root.dismissed()
                MouseArea { id: closeMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.dismissed() }
            }
        }
        Flickable {
            id: view
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; boundsBehavior: Flickable.StopAtBounds
            contentWidth: width; contentHeight: content.implicitHeight
            ColumnLayout {
                id: content
                width: view.width
                spacing: 3
                Repeater {
                    id: guideRows
                    model: root.rows
                    delegate: RowLayout {
                        id: guideRow
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        spacing: 8
                        Accessible.role: guideRow.modelData.heading ? Accessible.Heading : Accessible.ListItem
                        Accessible.name: guideRow.modelData.label
                        Accessible.selected: !guideRow.modelData.heading && root.currentRow === guideRow.index
                        Rectangle {
                            visible: !guideRow.modelData.heading
                            Layout.preferredWidth: Math.min(implicitWidth, Math.max(45, view.width * 0.55))
                            implicitWidth: keyText.implicitWidth + 12; implicitHeight: 26
                            radius: 7; color: Qt.alpha(root.ink, root.currentRow === guideRow.index ? 0.28 : 0.09)
                            Behavior on color { MotionColor { motionRole: "feedback" } }
                            Text { id: keyText; anchors.fill: parent; anchors.margins: 4; text: guideRow.modelData.keys; color: root.ink; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeSmall; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                        }
                        Text { Layout.fillWidth: true; text: Tr.t(guideRow.modelData.label); color: guideRow.modelData.heading ? Theme.textMuted : Theme.text; font.family: Theme.fontFamily; font.weight: guideRow.modelData.heading || root.currentRow === guideRow.index ? Font.DemiBold : Font.Normal; font.pixelSize: Theme.fontSizeSmall; elide: Text.ElideRight }
                    }
                }
            }
        }
        Text { Layout.fillWidth: true; text: Tr.t("C-n / C-p move · C-v / M-v page · C-g back"); color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeLabel; elide: Text.ElideRight }
    }
}
