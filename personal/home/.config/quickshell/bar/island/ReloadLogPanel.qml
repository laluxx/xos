import QtQuick
import QtQuick.Layouts

import "../../theme"
import "../../components"
import "../../services"

ColumnLayout {
    id: root

    signal closed()

    property string details: ""

    spacing: 12

    IslandPanelHeader {
        title: Tr.t("Configuration reload failed")
        subtitle: Tr.t("Quickshell diagnostics")
        icon: "󰅚"
        onClosed: root.closed()
    }

    IslandReader {
        Layout.fillWidth: true
        Layout.fillHeight: true
        documentText: root.details !== "" ? root.details : "Quickshell provided no additional error details."
        fontPixelSize: SettingsService.islandReaderLogSize
    }

    Text {
        Layout.fillWidth: true
        text: "Ctrl+F Find · F3 Next · Escape Close"
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeLabel
        color: Theme.textMuted
    }
}
