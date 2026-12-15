import QtQuick
import QtQuick.Layouts
import "../theme"
import "../services"

// Explicit URL-loaded by its owner. This read-only guide does not acquire a
// second keyboard grab or focus scope; scrolling is driven by the owner.
Rectangle {
    id: root
    property var rows: []
    signal dismissed()
    radius: Theme.radiusMedium
    color: Qt.alpha(Theme.text, 0.045)
    clip: true
    opacity: 0
    Component.onCompleted: opacity = 1
    Behavior on opacity { MotionNumber { motionRole: "entrance" } }

    function scroll(delta: int, page: bool): void {
        const distance = page ? Math.max(30, view.height - 24) : 36
        view.cancelFlick()
        view.contentY = Math.max(0, Math.min(Math.max(0, view.contentHeight - view.height), view.contentY + delta * distance))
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
                color: closeMouse.containsMouse ? Qt.alpha(Theme.accent, 0.18) : Qt.alpha(Theme.text, 0.06)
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
                    model: root.rows
                    delegate: RowLayout {
                        id: guideRow
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 8
                        Rectangle {
                            visible: !guideRow.modelData.heading
                            Layout.preferredWidth: Math.min(implicitWidth, Math.max(45, view.width * 0.55))
                            implicitWidth: keyText.implicitWidth + 12; implicitHeight: 26
                            radius: 7; color: Qt.alpha(Theme.accent, 0.13)
                            Text { id: keyText; anchors.fill: parent; anchors.margins: 4; text: guideRow.modelData.keys; color: Theme.accent; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeSmall; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                        }
                        Text { Layout.fillWidth: true; text: Tr.t(guideRow.modelData.label); color: guideRow.modelData.heading ? Theme.textMuted : Theme.text; font.family: Theme.fontFamily; font.weight: guideRow.modelData.heading ? Font.DemiBold : Font.Normal; font.pixelSize: Theme.fontSizeSmall; elide: Text.ElideRight }
                    }
                }
            }
        }
        Text { Layout.fillWidth: true; text: Tr.t("C-n / C-p scroll · C-g back"); color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeLabel; elide: Text.ElideRight }
    }
}
