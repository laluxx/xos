// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   B A R   S E C T I O N                                                  │
// │   bar · island, layout, workspaces and notifications                     │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import QtQuick.Layouts
import Quickshell

import "../theme"
import "../services"
import "../components"

// Three parts: how the bar is drawn, what it carries (`ModulesPart`), and the
// workspaces its strip shows. What the island shows is `IslandSection`.
SettingsSection {
    id: root

    // The visible part; set by `SettingsPanel`.
    property string tab: ""

    // ── STYLE ───────────────────────────────────────────────────────────────

    ColumnLayout {
        Layout.fillWidth: true
        spacing: root.spacing
        visible: root.tab === "style"

        SettingGroup {
            title: Tr.t("Shape")
            note: Tr.t("How the bar is drawn round the island.")
            hint: Tr.t("The style keeps what is on the bar and only changes how it is drawn: grouped round the island, spread to the two edges, all inside one capsule, or a bezel across the top edge. What each side carries is arranged in Layout. Rounded corners round every screen, and curve under the bezel's ends.")

            SettingTiles {
                objectName: "setting:bar-style"
                label: Tr.t("Style")
                reading: Tr.t((SettingsService.barStyles.find(
                    entry => entry.id === SettingsService.barStyle) ?? { note: "" }).note)

                Repeater {
                    model: SettingsService.barStyles

                    PreviewTile {
                        id: styleTile

                        required property var modelData

                        caption: Tr.t(styleTile.modelData.label)
                        selected: SettingsService.barStyle === styleTile.modelData.id
                        onPicked: SettingsService.set("barStyle", styleTile.modelData.id)

                        BarPreview {
                            anchors.centerIn: parent
                            attached: SettingsService.islandAttached
                            barStyle: styleTile.modelData.id
                        }
                    }
                }
            }

            SettingRow {
                label: Tr.t("Rounded corners")
                reading: SettingsService.screenCorners
                    ? Tr.t("Every screen's corners curve like the windows")
                    : Tr.t("Square, as the panel is")

                ToggleSwitch {
                    checked: SettingsService.screenCorners
                    onToggled: checked => SettingsService.set("screenCorners", checked)
                }
            }

            // Locked in one capsule, where the sides sit on its band.
            SettingRow {
                label: Tr.t("Sides")
                reading: SettingsService.barSides === "bare"
                    ? Tr.t("The icons on the wallpaper")
                    : Tr.t("Each group in a capsule")
                locked: SettingsService.barStyle === "island" || SettingsService.barStyle === "bezel"
                reason: Tr.t("In one island the sides sit on its band")

                SegmentedControl {
                    options: [
                        { id: "capsule", label: Tr.t("In capsules") },
                        { id: "bare", label: Tr.t("On the wallpaper") }
                    ]
                    current: SettingsService.barSides
                    onSelected: id => SettingsService.set("barSides", id)
                }
            }

            SettingRow {
                label: Tr.t("On every screen")
                reading: SettingsService.barEverywhere
                    ? Tr.t("One on each, and the one you are on is the live one")
                    : Tr.t("Only on the screen you are on")
                locked: Quickshell.screens.length < 2
                reason: Tr.t("Only one screen is on")

                ToggleSwitch {
                    checked: SettingsService.barEverywhere
                    onToggled: checked => SettingsService.set("barEverywhere", checked)
                }
            }

            SettingRow {
                label: Tr.t("Hide until pointed at")

                ToggleSwitch {
                    checked: SettingsService.barAutohide
                    onToggled: checked => SettingsService.set("barAutohide", checked)
                }
            }
        }

        SettingGroup {
            title: Tr.t("Scale")
            note: Tr.t("The bar itself is the preview: it repaints over this window as the sliders move.")
            hint: Tr.t("Everything on the bar scales with its height. The top margin is the gap to the screen edge (the island ignores it in notch mode), and the side margin is the inset from the left and right edges.")

            SettingSlider {
                objectName: "setting:bar-height"
                label: Tr.t("Bar height")
                value: SettingsService.barHeight
                from: 24
                to: 48
                unit: " px"
                onMoved: value => SettingsService.set("barHeight", Math.round(value))
            }

            SettingSlider {
                objectName: "setting:bar-top-margin"
                label: Tr.t("Top margin")
                value: SettingsService.barMargin
                from: 0
                to: 32
                unit: " px"
                onMoved: value => SettingsService.set("barMargin", Math.round(value))
            }

            SettingSlider {
                objectName: "setting:bar-side-margin"
                label: Tr.t("Side margin")
                value: SettingsService.barSideMargin
                from: 0
                to: 48
                unit: " px"
                onMoved: value => SettingsService.set("barSideMargin", Math.round(value))
            }
        }

        SettingGroup {
            title: Tr.t("Look")
            note: Tr.t("What the bar and the island are made of.")
            hint: Tr.t("Classic is solid black, Glass the terminal's tinted ground over a blur of the wallpaper, and Liquid a clear frosted pane that lets the wallpaper's own colours through. The island is always the bar's.")

            GroundRow {
                key: "surfaceStyle"
            }

            SettingRow {
                objectName: "setting:bar-shadow"
                label: Tr.t("Shadow")
                reading: SettingsService.barShadow
                    ? Tr.t("Lifted off the wallpaper") : Tr.t("Flat")

                ToggleSwitch {
                    checked: SettingsService.barShadow
                    onToggled: checked => SettingsService.set("barShadow", checked)
                }
            }
        }
    }

    // ── LAYOUT ──────────────────────────────────────────────────────────────

    ModulesPart {
        Layout.fillWidth: true
        spacing: root.spacing
        visible: root.tab === "layout"
    }

    // The tray items the applications have now, to leave out of the bar.
    SettingGroup {
        visible: root.tab === "layout" && TrayService.all.length > 0
        title: Tr.t("Tray")
        note: Tr.t("The applications that are showing a tray icon.")

        Repeater {
            model: ScriptModel {
                objectProp: "id"
                values: TrayService.all
            }

            SettingRow {
                id: trayRow

                required property var modelData
                readonly property bool shown: Array.from(SettingsService.trayHidden ?? [])
                    .indexOf(trayRow.modelData.id) < 0

                label: trayRow.modelData.tooltipTitle || trayRow.modelData.title || trayRow.modelData.id
                reading: trayRow.modelData.id

                ToggleSwitch {
                    checked: trayRow.shown
                    onToggled: checked => {
                        const rest = Array.from(SettingsService.trayHidden ?? [])
                            .filter(id => id !== trayRow.modelData.id)
                        SettingsService.set("trayHidden", checked ? rest : rest.concat([trayRow.modelData.id]))
                    }
                }
            }
        }
    }

    // ── WORKSPACES ──────────────────────────────────────────────────────────

    SettingGroup {
        visible: root.tab === "workspaces"
        title: Tr.t("Workspaces")
        note: Tr.t("Use a fixed group or the adaptive strip, which also shows occupied workspaces.")

        SettingBlock {
            Loader {
                Layout.fillWidth: true
                active: root.tab === "workspaces"
                sourceComponent: WorkspaceStyles {}
            }
        }

        SettingRow {
            objectName: "setting:workspace-groups"
            label: Tr.t("Fixed workspace groups")
            reading: SettingsService.workspaceGrouped
                ? Tr.t("Show a fixed group around the active workspace")
                : Tr.t("Keep the adaptive strip and occupied workspaces")

            ToggleSwitch {
                checked: SettingsService.workspaceGrouped
                onToggled: checked => SettingsService.set("workspaceGrouped", checked)
            }
        }

        SettingRow {
            objectName: "setting:workspace-sliding"
            label: Tr.t("Sliding dot indicator")
            reading: Tr.t("A single active pill travels between stable dot slots")

            ToggleSwitch {
                checked: SettingsService.workspaceSlidingIndicator
                onToggled: checked => SettingsService.set("workspaceSlidingIndicator", checked)
            }
        }

        SettingRow {
            objectName: "setting:workspace-trail"
            label: Tr.t("Workspace indicator trail")
            reading: Tr.t("Stretch the sliding dot between workspaces")
            ToggleSwitch {
                checked: SettingsService.workspaceTrail
                enabled: SettingsService.workspaceSlidingIndicator
                onToggled: checked => SettingsService.set("workspaceTrail", checked)
            }
        }

        SettingRow {
            objectName: "setting:workspace-wheel"
            label: Tr.t("Scroll to switch workspaces")
            reading: Tr.t("Wheel and touchpad gestures move between workspace IDs")

            ToggleSwitch {
                checked: SettingsService.workspaceWheel
                onToggled: checked => SettingsService.set("workspaceWheel", checked)
            }
        }

        SettingRow {
            objectName: "setting:workspace-apps"
            label: Tr.t("Applications")
            reading: SettingsService.workspaceApps
                ? Tr.t("The focused workspace's icons after its mark")
                : Tr.t("The marks alone")

            ToggleSwitch {
                checked: SettingsService.workspaceApps
                onToggled: checked => SettingsService.set("workspaceApps", checked)
            }
        }

        SettingRow {
            objectName: "setting:workspace-numbers"
            label: Tr.t("Numbers while Super is held")
            reading: SettingsService.workspaceNumbersOnSuper
                ? Tr.t("Holding Super shows each workspace's number")
                : Tr.t("The style stays as it is")

            ToggleSwitch {
                checked: SettingsService.workspaceNumbersOnSuper
                onToggled: checked => SettingsService.set("workspaceNumbersOnSuper", checked)
            }
        }

        SettingSlider {
            objectName: "setting:workspace-count"
            label: Tr.t("Workspaces shown")
            value: HyprlandService.slots
            from: 1
            to: HyprlandService.maximum
            onMoved: value => SettingsService.set("workspaceCount", Math.round(value))
        }

        SettingSlider {
            objectName: "setting:workspace-maximum"
            label: Tr.t("Workspaces available")
            // Per screen, each screen has ten.
            value: HyprlandService.maximum
            from: 4
            to: HyprlandService.perScreen ? 10 : 20
            onMoved: value => {
                const max = Math.round(value)
                SettingsService.set("workspaceMax", max)
                // The ceiling cannot end up below the floor.
                if (SettingsService.workspaceCount > max)
                    SettingsService.set("workspaceCount", max)
            }
        }

        SettingRow {
            label: Tr.t("Workspace numbers")
            reading: SettingsService.workspaceNumbers === "real"
                ? Tr.t("Every workspace shows its own number: 23 reads as 23")
                : Tr.t("A screen numbers its own ten from 1")
            locked: !HyprlandService.perScreen
            reason: Tr.t("Only with one set of workspaces for each screen")

            SegmentedControl {
                options: [
                    { id: "block", label: Tr.t("From 1") },
                    { id: "real", label: Tr.t("Real") }
                ]
                current: SettingsService.workspaceNumbers
                onSelected: id => SettingsService.set("workspaceNumbers", id)
            }
        }

        SettingRow {
            label: Tr.t("With more screens")
            reading: HyprlandService.perScreen
                ? Tr.t("Ten for each screen: the main one 1–10, the next 11–20")
                : Tr.t("Every screen shares the same ten")
            locked: Quickshell.screens.length < 2
            reason: Tr.t("Only one screen is on")

            SegmentedControl {
                options: [
                    { id: "shared", label: Tr.t("Shared") },
                    { id: "screen", label: Tr.t("Per screen") }
                ]
                current: SettingsService.workspaceMode
                onSelected: id => SettingsService.set("workspaceMode", id)
            }
        }
    }
}
