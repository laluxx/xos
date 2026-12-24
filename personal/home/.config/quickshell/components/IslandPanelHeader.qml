import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import "../theme"

// Keep navigation in a stable position while moving optional actions onto a
// second line when there is no longer room for a readable title.
Item {
    id: root

    property string title: ""
    property string subtitle: ""
    property string icon: ""
    property string closeLabel: Tr.t("Close")
    property bool canGoBack: false
    property alias actions: actionRow.data
    signal back()
    signal closed()

    readonly property int gap: 8
    readonly property bool hasActions: actionRow.implicitWidth > 0
    readonly property real titleReserve: Math.min(220, titleGroup.implicitWidth)
    readonly property bool compact: hasActions && width < titleReserve + actionRow.implicitWidth + closeButton.implicitWidth + gap * 2 + 8
    readonly property real topHeight: Math.max(titleGroup.implicitHeight, closeButton.implicitHeight, compact ? 0 : actionRow.implicitHeight + 4)

    Layout.fillWidth: true
    implicitHeight: topHeight + (compact ? gap + actionView.height : 0)

    RowLayout {
        id: titleGroup
        x: 0
        y: (root.topHeight - height) / 2
        width: Math.max(0, (root.compact || !root.hasActions ? closeButton.x : actionView.x) - root.gap)
        height: implicitHeight
        spacing: 6

        IconButton {
            icon: "󰅁"
            iconSize: 16
            visible: root.canGoBack
            accessibleName: Tr.t("Previous panel")
            onClicked: root.back()
        }

        Rectangle {
            visible: root.icon !== ""
            Layout.preferredWidth: Theme.islandHeaderTiles ? 34 : headerGlyph.implicitWidth
            Layout.preferredHeight: Theme.islandHeaderTiles ? 34 : headerGlyph.implicitHeight
            radius: Theme.radiusSmall
            color: Theme.islandHeaderTiles ? Qt.alpha(Theme.accent, .12) : "transparent"
            border.width: Theme.islandHeaderTiles ? 1 : 0
            border.color: Qt.alpha(Theme.accent, .20)
            Text {
                id: headerGlyph
                anchors.centerIn: parent
                text: root.icon
                font.family: Theme.fontMono
                font.pixelSize: 20
                color: Theme.islandHeaderTiles ? Theme.accent : Theme.textMuted
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 2

            Text {
                Layout.fillWidth: true
                text: root.title
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLarge
                font.bold: true
                color: Theme.text
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: root.subtitle
                textFormat: Text.PlainText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.textMuted
                elide: Text.ElideRight
            }
        }
    }

    Flickable {
        id: actionView
        // Keep the row logically visible even when empty. Row ignores hidden
        // children, so hiding its ancestor here would prevent it recovering
        // when a contextual action becomes available again.
        x: root.compact ? 0 : Math.max(0, closeButton.x - root.gap - width)
        y: root.compact ? root.topHeight + root.gap : (root.topHeight - height) / 2
        width: !root.hasActions ? 0 : root.compact ? root.width : Math.min(root.width, actionRow.implicitWidth + 4)
        height: root.hasActions ? actionRow.implicitHeight + 4 : 0
        contentWidth: actionRow.implicitWidth + 4
        contentHeight: height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.HorizontalFlick
        interactive: contentWidth > width
        onWidthChanged: contentX = Math.max(0, Math.min(contentX, contentWidth - width))
        onContentWidthChanged: contentX = Math.max(0, Math.min(contentX, contentWidth - width))

        Row {
            id: actionRow
            x: 2
            y: 2
            spacing: 5
        }

        Connections {
            target: root.Window.window
            function onActiveFocusItemChanged(): void {
                let item = root.Window.window?.activeFocusItem
                while (item && item.parent !== actionRow) item = item.parent
                if (!item) return
                const left = item.x + actionRow.x - 2
                const right = left + item.width + 4
                if (left < actionView.contentX) actionView.contentX = left
                else if (right > actionView.contentX + actionView.width)
                    actionView.contentX = Math.min(right - actionView.width, actionView.contentWidth - actionView.width)
            }
        }
    }

    IconButton {
        id: closeButton
        x: root.width - width
        y: (root.topHeight - height) / 2
        icon: "󰅖"
        iconSize: 16
        accessibleName: root.closeLabel
        onClicked: root.closed()
    }
}
