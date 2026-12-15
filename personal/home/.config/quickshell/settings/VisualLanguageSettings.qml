import QtQuick
import QtQuick.Layouts
import "../theme"
import "../services"
import "../components"

// Profile-scoped geometry, independent of the compositor, palette, fonts
// and animation preset. A live specimen uses the same production controls.
ColumnLayout {
    id: root
    Layout.fillWidth: true
    spacing: Theme.settingSectionGap

    SettingGroup {
        title: qsTr("Visual language")
        note: qsTr("Caelestia's reference metrics in logical pixels. Your chosen fonts and window rounding are unchanged.")

        SettingRow {
            label: qsTr("Design vocabulary")
            reading: Theme.caelestiaVisual ? qsTr("Caelestia") : qsTr("Impasto")
            SegmentedControl {
                labelled: true
                options: [ { id: "caelestia", label: "Caelestia" }, { id: "impasto", label: "Impasto" } ]
                current: Theme.visualPreset
                onSelected: id => SettingsService.set("visualPreset", id)
            }
        }
        SettingSlider {
            objectName: "setting:shell-rounding"
            label: qsTr("Corner rounding")
            from: 0; to: 150; stepSize: 5; unit: "%"
            value: SettingsService.roundingScale
            onMoved: value => SettingsService.set("roundingScale", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:shell-spacing"
            label: qsTr("Spacing")
            from: 75; to: 125; stepSize: 5; unit: "%"
            value: SettingsService.spacingScale
            onMoved: value => SettingsService.set("spacingScale", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:shell-padding"
            label: qsTr("Padding")
            from: 75; to: 125; stepSize: 5; unit: "%"
            value: SettingsService.paddingScale
            onMoved: value => SettingsService.set("paddingScale", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:shell-type-size"
            label: qsTr("Type size")
            from: 85; to: 120; stepSize: 5; unit: "%"
            value: SettingsService.typeScale
            onMoved: value => SettingsService.set("typeScale", Math.round(value))
        }
        SettingRow {
            objectName: "setting:shell-reference-scale"
            label: qsTr("Reference scale")
            reading: qsTr("Restore the selected vocabulary's proportions")
            PillButton {
                text: qsTr("Reset scales")
                onClicked: {
                    for (const key of ["roundingScale", "spacingScale", "paddingScale", "typeScale"])
                        SettingsService.set(key, 100)
                }
            }
        }
    }

    SettingGroup {
        id: specimen
        title: qsTr("Live specimen")
        property bool demoEnabled: true
        property real demoValue: 62
        SettingRow {
            label: qsTr("Control states")
            reading: qsTr("Try mouse, Tab, Space and Enter")
            ToggleSwitch {
                accessibleName: qsTr("Specimen toggle")
                checked: specimen.demoEnabled
                onToggled: value => specimen.demoEnabled = value
            }
        }
        SettingSlider {
            label: qsTr("Split track")
            value: specimen.demoValue
            locked: !specimen.demoEnabled
            unit: "%"
            onMoved: value => specimen.demoValue = value
        }
        SettingRow {
            label: qsTr("Typography and action")
            reading: Theme.fontFamily + " · " + Theme.fontSizeRegular + " px"
            PillButton {
                text: qsTr("Reset specimen")
                onClicked: { specimen.demoValue = 62; specimen.demoEnabled = true }
            }
        }
    }
}
