import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../../services"
import "../../theme"

Item {
    id: root
    signal closed()
    property string selected: XosInstallService.targets.length === 1 ? XosInstallService.targets[0].id : ""
    readonly property string state: XosInstallService.state
    readonly property var chosen: XosInstallService.targets.find(row => row.id === root.selected)
    component Label: Text {
        font.family: Theme.fontFamily
        font.pixelSize: 14
        color: Theme.text
        textFormat: Text.PlainText
    }
    component Action: Rectangle {
        id: action
        property string text: ""
        signal triggered()
        implicitHeight: 40; implicitWidth: 150; radius: 20
        color: enabled ? Theme.accent : Theme.surface
        opacity: enabled ? 1 : .5
        Label { anchors.centerIn: parent; text: action.text; color: enabled ? Theme.accentText : Theme.textMuted }
        MouseArea { anchors.fill: parent; enabled: action.enabled; cursorShape: Qt.PointingHandCursor; onClicked: action.triggered() }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        Label { text: root.state === "complete" ? "Your XOS is ready" : "Make this laptop yours"; font.pixelSize: 25; font.weight: Font.DemiBold }
        Label { Layout.fillWidth: true; text: "Your desktop, wallpaper and settings. Installed offline."; color: Theme.textMuted; wrapMode: Text.WordWrap }
        ColumnLayout {
            visible: root.state === "review"
            Layout.fillWidth: true; spacing: 8
            Repeater {
                model: XosInstallService.targets
                Rectangle {
                    required property var modelData
                    Layout.fillWidth: true; implicitHeight: 48; radius: 12
                    color: root.selected === modelData.id ? Theme.surfaceHover : Theme.surface
                    border.width: root.selected === modelData.id ? 1 : 0; border.color: Theme.accent
                    Label { anchors.verticalCenter: parent.verticalCenter; x: 14; width: parent.width - 28; elide: Text.ElideRight
                        text: (modelData.model || "Internal disk") + " · " + Math.round(modelData.size / 1073741824) + " GiB · " + modelData.path }
                    MouseArea { anchors.fill: parent; onClicked: root.selected = parent.modelData.id }
                }
            }
            Label { visible: XosInstallService.targets.length === 0; text: "No eligible internal disk. Nothing has been changed."; color: Theme.textMuted }
            Label { text: "Account: l · " + (XosInstallService.row.storage ?? ""); color: Theme.textMuted; font.pixelSize: 12 }
            TextField {
                id: password
                Layout.fillWidth: true
                placeholderText: "Choose your login password (at least 8 characters)"
                echoMode: TextInput.Password; maximumLength: 256
                font.family: Theme.fontFamily
                color: Theme.text; placeholderTextColor: Theme.textMuted
                background: Rectangle { radius: 12; color: Theme.surface; implicitHeight: 42 }
            }
            CheckBox {
                id: erase
                Layout.fillWidth: true
                text: "Erase the selected disk and install XOS"
                contentItem: Label { text: erase.text; leftPadding: 32; wrapMode: Text.WordWrap }
            }
            RowLayout {
                Action { text: "Install XOS"; enabled: !!root.chosen && erase.checked && password.text.length >= 8 && !XosInstallService.working
                    onTriggered: { XosInstallService.install(root.selected, password.text); password.clear(); erase.checked = false } }
                Action { text: "Refresh disks"; onTriggered: XosInstallService.refresh() }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.state === "installing" || root.state === "complete"
            Label { text: root.state === "complete" ? "Everything is in place. Reboot whenever you are ready." : (XosInstallService.row.phase ?? "Preparing").replace(/-/g, " ") }
            Rectangle {
                Layout.fillWidth: true; implicitHeight: 6; radius: 3; color: Theme.surface
                Rectangle { height: parent.height; radius: 3; width: parent.width * XosInstallService.fraction; color: Theme.accent
                    Behavior on width { NumberAnimation { duration: 650; easing.type: Easing.OutCubic } } }
            }
            Label { text: root.state === "complete" ? "The live desktop stays here until you choose Reboot." : "You can keep using the live desktop. Progress stays in the island."; color: Theme.textMuted; font.pixelSize: 12 }
            Action { visible: root.state === "complete"; text: "Reboot"; onTriggered: XosInstallService.reboot() }
        }
        Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: root.state === "failed"; text: XosInstallService.row.message ?? "Installation stopped"; color: Theme.accent }
        Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: XosInstallService.error; visible: text.length > 0; color: Theme.accent }
        Item { Layout.fillHeight: true }
        Action { text: "Keep using live"; onTriggered: root.closed() }
    }
}
