// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   A P P E A R A N C E   S E C T I O N                                    │
// │   appearance · palette, windows, fonts and motion                        │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import QtQuick.Layouts

import "../theme"
import "../services"
import "../components"
import "../theme/MotionTokens.js" as MotionTokens
import "../theme/MorphGeometry.js" as Morph

// The wallpaper and its palette, the terminal, type and the shell's motion.
// What Hyprland does to windows is `WindowsSection`.
SettingsSection {
    id: root

    // The visible part; set by `SettingsPanel`.
    property string tab: ""

    signal panelRequested(string panel)

    property string editedMotionRole: "geometry"
    readonly property var editedMotion: MotionTokens.overrideFor(SettingsService.motionOverrides, root.editedMotionRole)
    readonly property var motionRoleNames: MotionTokens.roleNames()
    readonly property var motionCurveNames: ["", ...MotionTokens.curveNames()]

    function changeMotion(field: string, value: var): void {
        SettingsService.set("motionOverrides", MotionTokens.editOverride(SettingsService.motionOverrides,
            root.editedMotionRole, field, value))
    }

    Component.onCompleted: FontService.load()

    // The names `theme_manager.py` takes in `themeTargets`.
    readonly property var themeApplications: [
        { id: "terminal", label: "kitty" }, { id: "greeting", label: Tr.t("Terminal greeting") },
        { id: "btop", label: "btop" }, { id: "cava", label: "cava" },
        { id: "yazi", label: "yazi" }, { id: "nvim", label: "Neovim" },
        { id: "imv", label: "imv" }, { id: "gtk", label: "GTK" },
        { id: "qt", label: Tr.t("Qt and KDE") }, { id: "vesktop", label: "Vesktop" },
        { id: "spotify", label: "Spotify" }, { id: "vscodium", label: "VSCodium" },
        { id: "zen", label: "Zen" }, { id: "nautilus", label: "Nautilus" }
    ]

    function themeTargetOn(id: string): bool {
        const targets = SettingsService.themeTargets
        return SettingsService.shapeOf(targets) !== "list" || targets.indexOf(id) >= 0
    }

    // Null stays for "all", so a program added later is on by default.
    function setThemeTarget(id: string, on: bool): void {
        const kept = root.themeApplications.map(app => app.id)
            .filter(name => name === id ? on : root.themeTargetOn(name))
        SettingsService.set("themeTargets", kept.length === root.themeApplications.length ? null : kept)
    }

    // ── WALLPAPER ───────────────────────────────────────────────────────────

    ColumnLayout {
        Layout.fillWidth: true
        spacing: root.spacing
        visible: root.tab === "wallpaper"

        // Theme and wallpaper are chosen in the island's appearance panel;
        // this row only opens it.
        SettingGroup {
            title: Tr.t("Theme")
            note: Tr.t("The palette follows the wallpaper, and both are chosen in the island.")
            hint: Tr.t("This opens the island's appearance panel, where wallpapers and palettes are chosen together.")

            SettingRow {
                label: Tr.t("Theme and wallpaper")
                reading: Tr.t(Theme.activeName)

                PillButton {
                    text: Tr.t("Open")
                    icon: "󰏘"
                    active: true
                    implicitWidth: 92
                    implicitHeight: 30
                    onClicked: root.panelRequested("appearance")
                }
            }
        }

        MusicWallpaperSettings {}

        // Each tile loops its awww transition in miniature.
        SettingGroup {
            title: Tr.t("Transition")
            note: Tr.t("How the next wallpaper arrives over the last one.")
            hint: Tr.t("Random picks one of the effects above each time a wallpaper is applied.")

            SettingTiles {
                label: Tr.t("Effect")

                Repeater {
                    model: WallpaperService.transitions

                    PreviewTile {
                        id: transitionTile

                        required property var modelData

                        stageHeight: 52
                        caption: Tr.t(transitionTile.modelData.label)
                        selected: SettingsService.wallpaperTransition === transitionTile.modelData.id
                        onPicked: SettingsService.set("wallpaperTransition", transitionTile.modelData.id)

                        WallpaperTransitionPreview {
                            anchors.centerIn: parent
                            effect: transitionTile.modelData.id
                        }
                    }
                }
            }
        }

        // What `theme_manager.py` writes when the palette changes. Left on,
        // each program gets a theme file in its own config folder.
        SettingGroup {
            title: Tr.t("Applications")
            note: Tr.t("The programs the palette is written to.")
            hint: Tr.t("Each program on this list gets a theme file in its own config folder when the palette changes. Turn one off to leave its files alone.")

            Repeater {
                model: root.themeApplications

                SettingRow {
                    id: applicationRow

                    required property var modelData

                    label: applicationRow.modelData.label

                    ToggleSwitch {
                        checked: root.themeTargetOn(applicationRow.modelData.id)
                        onToggled: checked => root.setThemeTarget(applicationRow.modelData.id, checked)
                    }
                }
            }
        }
    }

    // ── TERMINAL ────────────────────────────────────────────────────────────

    ColumnLayout {
        Layout.fillWidth: true
        spacing: root.spacing
        visible: root.tab === "terminal"

        SettingGroup {
            title: Tr.t("Look")
            note: Tr.t("What kitty's window is made of.")
            hint: Tr.t("Classic is solid black, Glass the accent-tinted ground over a blur of the wallpaper, and Liquid a clear frosted pane. Its typeface is the monospace one, under Type.")

            GroundRow {
                key: "terminalGround"
            }
        }

        // The tiles play the generated greeting scenes in the current palette.
        SettingGroup {
            title: Tr.t("Greeting")
            note: Tr.t("The animation shown beside fastfetch when you run fa.")
            hint: Tr.t("Four pixel-art scenes, redrawn in the current palette whenever it changes. Random picks a new one on every run, and fa with a scene name (fa koi) plays that one.")

            SettingTiles {
                label: Tr.t("Scene")

                Repeater {
                    model: ThemeService.greetings

                    PreviewTile {
                        id: greetingTile

                        required property var modelData

                        stageHeight: 124
                        caption: Tr.t(greetingTile.modelData.label)
                        selected: SettingsService.greeting === greetingTile.modelData.id
                        onPicked: SettingsService.set("greeting", greetingTile.modelData.id)

                        GreetingPreview {
                            anchors.centerIn: parent
                            scene: greetingTile.modelData.id
                            version: ThemeService.greetingStamp
                        }
                    }
                }
            }
        }
    }

    // ── TYPE ────────────────────────────────────────────────────────────────
    //
    // Families come from fontconfig: Qt silently substitutes a family that is
    // not installed, so a typed name could look applied when it is not.

    ColumnLayout {
        Layout.fillWidth: true
        spacing: root.spacing
        visible: root.tab === "type"

        VisualLanguageSettings {}

        SettingGroup {
            title: Tr.t("Interface")
            note: Tr.t("Everything Quickshell draws.")

            SettingBlock {
                padding: 6

                FontPicker {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 132
                    families: FontService.sans
                    current: SettingsService.fontFamily
                    sample: Tr.t("The quick brown fox 0123")
                    onPicked: family => SettingsService.set("fontFamily", family)
                }
            }
        }

        SettingGroup {
            title: Tr.t("Monospace")
            note: Tr.t("The bar's glyphs and readings, and the terminal.")
            hint: Tr.t("kitty is given the same family, so the terminal and the shell always match. It must be a Nerd Font, or the bar's icons show as empty boxes.")

            SettingBlock {
                padding: 6

                FontPicker {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 132
                    families: FontService.mono
                    current: SettingsService.fontMono
                    sample: "il1 O0 {} => 0123"
                    warning: Tr.t("Icons need a Nerd Font patched family.")
                    onPicked: family => SettingsService.set("fontMono", family)
                }
            }
        }
    }

    // ── MOTION ──────────────────────────────────────────────────────────────
    //
    // The shell's own pace; the windows' animation is Hyprland's, on the
    // Windows page, and neither can use the other's curves.

    ColumnLayout {
        Layout.fillWidth: true
        spacing: root.spacing
        visible: root.tab === "motion"

        SettingGroup {
            title: Tr.t("Game mode")
            note: Tr.t("Everything still, for a game or a slow machine.")
            hint: Tr.t("Hides passive bars, docks, decks and desktop content, stops the spectrum, artwork extraction and background statistics, and disables shell and Hyprland effects. Explicit panels, desktop focus, authentication and readouts remain available. Your settings are restored when game mode is turned off.")

            SettingRow {
                objectName: "setting:shell-game-mode"
                label: Tr.t("Game mode")
                reading: ShortcutService.current("Shell · Turn game mode on or off")

                ToggleSwitch {
                    checked: SettingsService.gameMode
                    onToggled: checked => SettingsService.set("gameMode", checked)
                }
            }
        }

        SettingGroup {
            title: Tr.t("The shell")
            note: Tr.t("The island, its panels, the chips — everything Qt draws.")

            SettingSlider {
                objectName: "setting:shell-motion-duration"
                label: Tr.t("Motion duration")
                from: 0
                to: 200
                stepSize: 5
                unit: "%"
                value: SettingsService.motionScale
                onMoved: value => SettingsService.set("motionScale", Math.round(value))
            }

            // Named only when no preset matches, since the chosen tile
            // already says which it is.
            SettingTiles {
                objectName: "setting:shell-motion-preset"
                label: Tr.t("Pace")
                reading: Theme.motionPresets.some(
                    row => row.scale === SettingsService.motionScale
                        && row.curve === SettingsService.motionCurve) ? "" : Tr.t("Custom")

                Repeater {
                    model: Theme.motionPresets

                    PreviewTile {
                        id: shellTile

                        required property var modelData

                        stageHeight: 52
                        caption: Tr.t(shellTile.modelData.label)
                        selected: SettingsService.motionScale === shellTile.modelData.scale
                            && SettingsService.motionCurve === shellTile.modelData.curve
                        onPicked: {
                            SettingsService.set("motionScale", shellTile.modelData.scale)
                            SettingsService.set("motionCurve", shellTile.modelData.curve)
                        }

                        IslandMotionPreview {
                            anchors.centerIn: parent
                            preset: shellTile.modelData
                        }
                    }
                }
            }
        }

        SettingGroup {
            title: Tr.t("Semantic motion")
            note: Tr.t("Overrides multiply the global pace. Inherit preserves the selected preset. Geometry stays within its destination bounds; zero global motion always wins.")

            SettingRow {
                objectName: "setting:shell-motion-role"
                label: Tr.t("Animation role")
                reading: root.editedMotionRole
                RowLayout {
                    PillButton {
                        text: Tr.t("Previous")
                        onClicked: root.editedMotionRole = root.motionRoleNames[(root.motionRoleNames.indexOf(root.editedMotionRole) + root.motionRoleNames.length - 1) % root.motionRoleNames.length]
                    }
                    PillButton {
                        text: Tr.t("Next")
                        onClicked: root.editedMotionRole = root.motionRoleNames[(root.motionRoleNames.indexOf(root.editedMotionRole) + 1) % root.motionRoleNames.length]
                    }
                }
            }
            SettingSlider {
                objectName: "setting:shell-motion-role-speed"
                label: Tr.t("Role duration multiplier")
                from: 0; to: 200; stepSize: 5; unit: "%"
                value: root.editedMotion.scale ?? 100
                reading: root.editedMotion.scale === undefined ? Tr.t("Inherited") : `${root.editedMotion.scale}%`
                onMoved: value => root.changeMotion("scale", Math.round(value))
            }
            SettingRow {
                objectName: "setting:shell-motion-role-curve"
                label: Tr.t("Role easing curve")
                reading: root.editedMotion.curve ?? Tr.t("Inherited")
                RowLayout {
                    PillButton {
                        text: Tr.t("Previous")
                        onClicked: {
                            const i = root.motionCurveNames.indexOf(root.editedMotion.curve ?? "")
                            root.changeMotion("curve", root.motionCurveNames[(i + root.motionCurveNames.length - 1) % root.motionCurveNames.length] || null)
                        }
                    }
                    PillButton {
                        text: Tr.t("Next")
                        onClicked: {
                            const i = root.motionCurveNames.indexOf(root.editedMotion.curve ?? "")
                            root.changeMotion("curve", root.motionCurveNames[(i + 1) % root.motionCurveNames.length] || null)
                        }
                    }
                }
            }
            SettingRow {
                label: Tr.t("Test role motion")
                reading: Tr.t("Illustrative shape · actual selected timing")
                RowLayout {
                    Item {
                        id: roleSample
                        implicitWidth: 110
                        implicitHeight: 44
                        property bool expanded: false
                        property real phase: expanded ? 1 : 0
                        Behavior on phase {
                            MotionNumber {
                                motionRole: root.editedMotionRole
                                legacyDuration: Theme.durationMorph
                                legacyEasing: Theme.easing
                            }
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: Morph.coordinate(42, 104, roleSample.phase)
                            height: Morph.coordinate(14, 38, roleSample.phase)
                            radius: height / 2
                            color: Theme.accent
                        }
                    }
                    PillButton {
                        text: Tr.t("Preview")
                        onClicked: roleSample.expanded = !roleSample.expanded
                    }
                }
            }
            SettingRow {
                label: Tr.t("Restore inheritance")
                RowLayout {
                    PillButton {
                        text: Tr.t("Role")
                        onClicked: SettingsService.set("motionOverrides", MotionTokens.editOverride(
                            MotionTokens.editOverride(SettingsService.motionOverrides, root.editedMotionRole, "scale", null),
                            root.editedMotionRole, "curve", null))
                    }
                    PillButton {
                        text: Tr.t("All roles")
                        onClicked: SettingsService.set("motionOverrides", ({}))
                    }
                }
            }
        }
    }
}
