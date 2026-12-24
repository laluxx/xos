// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   L A U N C H E R   S E C T I O N                                        │
// │   launcher · results, prefixes and clipboard                             │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import QtQuick.Layouts

import "../theme"
import "../services"
import "../components"

// Launcher modes are chosen by the first character typed; the sigils are
// listed and changed here.
SettingsSection {
    id: root

    // The visible part; set by `SettingsPanel`.
    property string tab: ""

    // Letters, digits and spaces start an application search, so none of them
    // can be a sigil, and neither can one another mode already uses.
    function accepts(mode: string, sigil: string): bool {
        if (sigil.length !== 1 || /[A-Za-z0-9 ]/.test(sigil))
            return false
        return !LauncherService.modes.some(other =>
            other.id !== mode && other.prefix === sigil)
    }

    SettingGroup {
        visible: root.tab === "appearance"
        title: Tr.t("Launcher appearance")
        note: Tr.t("Classic bottom search capsule, quiet OLED surfaces and monochrome glyphs. Enable color, artwork and controls independently. OLED is automatically bypassed for dark foreground palettes.")
        SettingRow { objectName: "setting:launcherGlobalDefault"; label: Tr.t("Global search by default")
            ToggleSwitch { checked: SettingsService.launcherGlobalDefault; onToggled: checked => SettingsService.set("launcherGlobalDefault", checked) }
        }
        SettingRow { objectName: "setting:launcherGlobalFuzzy"; label: Tr.t("Forgiving search")
            ToggleSwitch { checked: SettingsService.launcherGlobalFuzzy; onToggled: checked => SettingsService.set("launcherGlobalFuzzy", checked) }
        }
        SettingRow { objectName: "setting:launcherSourceBar"; label: Tr.t("Always show source controls")
            ToggleSwitch { checked: SettingsService.launcherSourceBar; onToggled: checked => SettingsService.set("launcherSourceBar", checked) }
        }
        SettingRow { objectName: "setting:launcherGlobalWeb"; label: Tr.t("Offer web search when empty")
            ToggleSwitch { checked: SettingsService.launcherGlobalWeb; onToggled: checked => SettingsService.set("launcherGlobalWeb", checked) }
        }
        SettingRow { objectName: "setting:launcherSearchLocations"; label: Tr.t("Search saved folders")
            ToggleSwitch { checked: SettingsService.launcherSearchLocations; onToggled: checked => SettingsService.set("launcherSearchLocations", checked) }
        }
        SettingRow { objectName: "setting:launcherSearchTop"; label: Tr.t("Search field above results")
            ToggleSwitch { checked: SettingsService.launcherSearchTop; onToggled: checked => SettingsService.set("launcherSearchTop", checked) }
        }
        SettingRow { objectName: "setting:launcherEnterHint"; label: Tr.t("Selected result Enter hint")
            ToggleSwitch { checked: SettingsService.launcherEnterHint; onToggled: checked => SettingsService.set("launcherEnterHint", checked) }
        }
        SettingRow {
            objectName: "setting:launcherOled"
            label: Tr.t("OLED black surface")
            ToggleSwitch { checked: SettingsService.launcherOled; onToggled: checked => SettingsService.set("launcherOled", checked) }
        }
        SettingRow {
            objectName: "setting:launcherModeRail"
            label: Tr.t("Mode rail")
            ToggleSwitch { checked: SettingsService.launcherModeRail; onToggled: checked => SettingsService.set("launcherModeRail", checked) }
        }
        SettingRow {
            objectName: "setting:launcherExtraActions"
            label: Tr.t("Extra action buttons")
            ToggleSwitch { checked: SettingsService.launcherExtraActions; onToggled: checked => SettingsService.set("launcherExtraActions", checked) }
        }
        SettingRow {
            objectName: "setting:launcherSubtitles"
            label: Tr.t("Result subtitles")
            ToggleSwitch { checked: SettingsService.launcherSubtitles; onToggled: checked => SettingsService.set("launcherSubtitles", checked) }
        }
        SettingRow {
            objectName: "setting:launcherSemanticColors"
            label: Tr.t("Semantic accents")
            ToggleSwitch { checked: SettingsService.launcherSemanticColors; onToggled: checked => SettingsService.set("launcherSemanticColors", checked) }
        }
        SettingRow {
            objectName: "setting:launcherButtonColors"
            label: Tr.t("Colored buttons")
            ToggleSwitch { checked: SettingsService.launcherButtonColors; onToggled: checked => SettingsService.set("launcherButtonColors", checked) }
        }
        SettingRow {
            objectName: "setting:launcherHelpButton"
            label: Tr.t("Keyboard help button")
            ToggleSwitch { checked: SettingsService.launcherHelpButton; onToggled: checked => SettingsService.set("launcherHelpButton", checked) }
        }
        SettingRow {
            objectName: "setting:launcherClearButton"
            label: Tr.t("Clear search button")
            ToggleSwitch { checked: SettingsService.launcherClearButton; onToggled: checked => SettingsService.set("launcherClearButton", checked) }
        }
        SettingRow {
            objectName: "setting:launcherIconTiles"
            label: Tr.t("Tinted icon tiles")
            ToggleSwitch { checked: SettingsService.launcherIconTiles; onToggled: checked => SettingsService.set("launcherIconTiles", checked) }
        }
        SettingRow {
            objectName: "setting:launcherSelectionOutline"
            label: Tr.t("Selection outline")
            ToggleSwitch { checked: SettingsService.launcherSelectionOutline; onToggled: checked => SettingsService.set("launcherSelectionOutline", checked) }
        }
        SettingRow {
            objectName: "setting:launcherSelectionMarker"
            label: Tr.t("Selection marker")
            ToggleSwitch { checked: SettingsService.launcherSelectionMarker; onToggled: checked => SettingsService.set("launcherSelectionMarker", checked) }
        }
        SettingRow {
            objectName: "setting:launcherHoverSelect"
            label: Tr.t("Pointer movement selects")
            ToggleSwitch { checked: SettingsService.launcherHoverSelect; onToggled: checked => SettingsService.set("launcherHoverSelect", checked) }
        }
        SettingRow {
            objectName: "setting:launcherSearchRound"
            label: Tr.t("Pill-shaped search field")
            ToggleSwitch { checked: SettingsService.launcherSearchRound; onToggled: checked => SettingsService.set("launcherSearchRound", checked) }
        }
        SettingSlider {
            objectName: "setting:launcherMotionSpeed"
            label: Tr.t("Selection motion duration")
            value: SettingsService.launcherMotionSpeed
            from: 50; to: 150; stepSize: 5; unit: "%"
            onMoved: value => SettingsService.set("launcherMotionSpeed", Math.round(value))
        }
        SettingRow { objectName: "setting:launcherArtwork"; label: Tr.t("Full-color application icons and thumbnails")
            ToggleSwitch { checked: SettingsService.launcherArtwork; onToggled: checked => SettingsService.set("launcherArtwork", checked) }
        }
        SettingRow { objectName: "setting:launcherResultIcons"; label: Tr.t("Result icons")
            ToggleSwitch { checked: SettingsService.launcherResultIcons; onToggled: checked => SettingsService.set("launcherResultIcons", checked) }
        }
        SettingRow { objectName: "setting:launcherSourceLabels"; label: Tr.t("Universal source labels")
            ToggleSwitch { checked: SettingsService.launcherSourceLabels; onToggled: checked => SettingsService.set("launcherSourceLabels", checked) }
        }
        SettingRow { objectName: "setting:launcherPinnedMarks"; label: Tr.t("Pinned application marks")
            ToggleSwitch { checked: SettingsService.launcherPinnedMarks; onToggled: checked => SettingsService.set("launcherPinnedMarks", checked) }
        }
        SettingSlider {
            objectName: "setting:launcherSelectionStrength"; label: Tr.t("Selection tint strength")
            from: 4; to: 30; stepSize: 1; unit: "%"; value: Math.max(4,Math.min(30,SettingsService.launcherSelectionStrength))
            onMoved: value => SettingsService.set("launcherSelectionStrength", Math.round(value))
        }
        SettingRow {
            label: Tr.t("Restore classic OLED appearance")
            PillButton { text: Tr.t("Reset"); onClicked: {
                SettingsService.set("launcherResultIcons", true)
                SettingsService.set("launcherArtwork", false)
                SettingsService.set("launcherSourceLabels", false)
                SettingsService.set("launcherPinnedMarks", false)
                SettingsService.set("launcherSelectionStrength", 10)
                SettingsService.set("launcherSourceBar", false)
                SettingsService.set("launcherSearchTop", false)
                SettingsService.set("launcherEnterHint", false)
                SettingsService.set("launcherOled", true)
                SettingsService.set("launcherModeRail", false)
                SettingsService.set("launcherExtraActions", false)
                SettingsService.set("launcherSubtitles", true)
                SettingsService.set("launcherButtonColors", false)
                SettingsService.set("launcherHelpButton", false)
                SettingsService.set("launcherClearButton", false)
                SettingsService.set("launcherSemanticColors", false)
                SettingsService.set("launcherIconTiles", false)
                SettingsService.set("launcherSelectionOutline", false)
                SettingsService.set("launcherSelectionMarker", false)
                SettingsService.set("launcherHoverSelect", true)
                SettingsService.set("launcherSearchRound", true)
                SettingsService.set("launcherMotionSpeed", 85)
            } }
        }
    }

    // ── RESULTS ─────────────────────────────────────────────────────────────

    SettingGroup {
        visible: root.tab === "results"
        title: Tr.t("The list")
        note: Tr.t("What the launcher lists with nothing typed, and how tall it gets.")
        hint: Tr.t("By use ranks applications by launches, with older launches counting for less; those kept on the dock come first until something else is used more. As tall as the answer sizes the island to the results, up to the limit above; off, the box is fixed and the list scrolls.")

        SettingRow {
            objectName: "setting:launcher-order"
            label: Tr.t("Order")

            SegmentedControl {
                options: [
                    { id: "recent", label: Tr.t("By use") },
                    { id: "alphabetical", label: Tr.t("Alphabetical") }
                ]
                current: SettingsService.launcherOrder
                onSelected: id => SettingsService.set("launcherOrder", id)
            }
        }

        SettingRow {
            objectName: "setting:launcher-super-tap"
            label: Tr.t("Tap Super")
            reading: SettingsService.superTapLauncher
                ? Tr.t("A matching Super press and release opens the launcher")
                : Tr.t("Super alone does nothing")

            ToggleSwitch {
                checked: SettingsService.superTapLauncher
                onToggled: checked => SettingsService.set("superTapLauncher", checked)
            }
        }

        SettingSlider {
            objectName: "setting:launcher-results"
            label: Tr.t("Results shown")
            value: SettingsService.launcherResults
            from: 4
            to: 14
            reading: `${SettingsService.launcherResults} ${Tr.t("rows")}`
            onMoved: value => SettingsService.set("launcherResults", Math.round(value))
        }

        SettingRow {
            objectName: "setting:launcher-fit"
            label: Tr.t("As tall as the answer")
            reading: SettingsService.launcherFits
                ? Tr.t("Only as tall as it needs") : Tr.t("A fixed box")

            ToggleSwitch {
                checked: SettingsService.launcherFits
                onToggled: checked => SettingsService.set("launcherFits", checked)
            }
        }

        SettingRow {
            objectName: "setting:launcher-scrollbar"
            label: Tr.t("Always show scrollbar")
            ToggleSwitch {
                checked: SettingsService.launcherScrollbarAlways
                onToggled: checked => SettingsService.set("launcherScrollbarAlways", checked)
            }
        }

        SettingRow {
            objectName: "setting:launcher-action-prefix"
            label: Tr.t("Caelestia action prefix (/)")
            reading: Tr.t("Also open shell actions with /, unless another mode uses it")
            ToggleSwitch {
                checked: SettingsService.launcherLegacyActions
                onToggled: checked => SettingsService.set("launcherLegacyActions", checked)
            }
        }

        SettingRow {
            objectName: "setting:launcher-filters"
            label: Tr.t("Caelestia application filters (@)")
            reading: Tr.t("Use @i, @c, @d, @e, @w, @g, @k or @t followed by a space")
            ToggleSwitch {
                checked: SettingsService.launcherLegacyFilters
                onToggled: checked => SettingsService.set("launcherLegacyFilters", checked)
            }
        }

        SettingSlider {
            objectName: "setting:launcher-width"
            label: Tr.t("Application launcher width")
            value: SettingsService.launcherWidth
            from: 480; to: 800; stepSize: 20; unit: "px"
            onMoved: value => SettingsService.set("launcherWidth", Math.round(value))
        }
        SettingRow {
            objectName: "setting:launcher-density"
            label: Tr.t("Result density")
            SegmentedControl {
                options: [{id:"compact",label:Tr.t("Compact")}, {id:"normal",label:Tr.t("Normal")}, {id:"comfortable",label:Tr.t("Roomy")}]
                current: SettingsService.launcherDensity
                onSelected: id => SettingsService.set("launcherDensity", id)
            }
        }

        // Skeleton preview of the list at the chosen length.
        SettingBlock {
            Behavior on implicitHeight {
                MotionNumber { motionRole: "geometry"; legacyEasing: Theme.easing }
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 250
                implicitHeight: rows.implicitHeight + 20
                radius: Theme.radiusMedium
                color: Theme.island
                border.color: Theme.islandBorder
                border.width: 1

                ColumnLayout {
                    id: rows

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 5

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.bottomMargin: 3
                        spacing: 8

                        Text {
                            text: "󰍉"
                            font.family: Theme.fontMono
                            font.pixelSize: 10
                            color: Theme.textMuted
                        }

                        Rectangle {
                            Layout.preferredWidth: 52
                            Layout.preferredHeight: 4
                            radius: 2
                            color: Theme.textMuted
                            opacity: 0.5
                        }

                        Item { Layout.fillWidth: true }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 1
                        color: Theme.hairline
                    }

                    Repeater {
                        model: SettingsService.launcherResults

                        Rectangle {
                            required property int index

                            Layout.fillWidth: true
                            implicitHeight: Math.round(LauncherService.rowHeight * 0.32)
                            radius: Math.max(0, Theme.radiusSmall - 2)
                            color: index === 0 ? Theme.islandSurfaceHover : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                spacing: 8

                                Rectangle {
                                    Layout.preferredWidth: 9
                                    Layout.preferredHeight: 9
                                    radius: 3
                                    color: Theme.islandSurfaceHover
                                    border.color: Theme.islandBorder
                                    border.width: 1
                                }

                                // Varied widths, so the skeleton reads as
                                // names rather than stripes.
                                Rectangle {
                                    Layout.preferredWidth: 48 + (index * 37) % 76
                                    Layout.preferredHeight: 4
                                    radius: 2
                                    color: Theme.textMuted
                                    opacity: index === 0 ? 0.8 : 0.4
                                }

                                Item { Layout.fillWidth: true }
                            }
                        }
                    }
                }
            }
        }
    }

    SettingGroup {
        visible: root.tab === "results"
        title: Tr.t("Universal search")
        note: Tr.t("Search existing desktop services from one catalogue. Clipboard is available only as an explicit source.")
        SettingSlider {
            objectName: "setting:launcher-universal-limit"
            label: Tr.t("Results per source")
            value: SettingsService.launcherUniversalLimit
            from: 2
            to: 24
            reading: String(SettingsService.launcherUniversalLimit)
            onMoved: value => SettingsService.set("launcherUniversalLimit", Math.round(value))
        }
        SettingRow {
            objectName: "setting:launcher-keep-recent"
            label: Tr.t("Remember recent public actions")
            reading: Tr.t("Save application, setting, panel and workspace IDs locally; never private search text")
            ToggleSwitch {
                checked: SettingsService.launcherKeepRecent
                onToggled: checked => SettingsService.set("launcherKeepRecent", checked)
            }
        }
        SettingRow {
            label: Tr.t("Recent actions")
            reading: String(LauncherService.recentActions.length)
            PillButton { text: Tr.t("Clear"); enabled: LauncherService.recentActions.length > 0; onClicked: LauncherService.clearRecent() }
        }
        SettingRow { label: Tr.t("Universal search"); reading: "Super+Space / C-Space / M-u" }
        SettingRow { label: Tr.t("Filter source / recent actions"); reading: "C-s / C-r" }
        SettingRow { label: Tr.t("Jump between groups"); reading: "M-n / M-p" }
        SettingRow { label: Tr.t("Fuzzy match (opt-in)"); reading: "~" }
        SettingRow { label: Tr.t("Explicit source"); reading: "apps: / settings: / clip:" }
    }

    SettingGroup {
        visible: root.tab === "results"
        title: Tr.t("Result inspector")
        note: Tr.t("Preview the selected item without leaving search. Alt+I toggles the inspector for the current launcher session.")
        SettingRow {
            objectName: "setting:launcher-preview-mode"
            label: Tr.t("Show previews")
            SegmentedControl {
                options: [{id:"off",label:Tr.t("Off")}, {id:"universal",label:Tr.t("Universal")}, {id:"always",label:Tr.t("Always")}]
                current: SettingsService.launcherPreviewMode
                onSelected: id => SettingsService.set("launcherPreviewMode", id)
            }
        }
        SettingSlider {
            objectName: "setting:launcher-preview-width"
            label: Tr.t("Expanded width")
            value: SettingsService.launcherPreviewWidth
            from: 760; to: 1080
            unit: "px"
            onMoved: value => SettingsService.set("launcherPreviewWidth", Math.round(value))
        }
        SettingRow {
            objectName: "setting:launcher-annotations"
            label: Tr.t("Result annotations")
            ToggleSwitch {
                checked: SettingsService.launcherAnnotations
                onToggled: checked => SettingsService.set("launcherAnnotations", checked)
            }
        }
        SettingRow { label: Tr.t("Toggle preview for this session"); reading: "M-i" }
    }

    // Keep the discoverability next to the controls the chords affect.
    SettingGroup {
        visible: root.tab === "results"
        title: Tr.t("Keyboard navigation")
        note: Tr.t("These shortcuts work inside the launcher, not inside other applications.")
        SettingRow { label: Tr.t("Next / previous"); reading: "C-n / C-p" }
        SettingRow { label: Tr.t("Forward / backward"); reading: "C-f / C-b" }
        SettingRow { label: Tr.t("Activate / dismiss"); reading: "C-k / C-g" }
        SettingRow { label: Tr.t("Pin or unpin application"); reading: "C-o" }
        SettingRow { label: Tr.t("Context actions"); reading: "C-. / M-1…9" }
        SettingRow { label: Tr.t("Apps / desk / windows"); reading: "M-a / M-d / M-w" }
        SettingRow { label: Tr.t("Clipboard / emoji / timer"); reading: "M-c / M-e / M-t" }
        SettingRow { label: Tr.t("Calculator / universal"); reading: "M-m / M-u" }
        SettingRow { label: Tr.t("Keyboard help / refine search"); reading: "C-h / C-l" }
        SettingRow { label: Tr.t("Recent actions / source"); reading: "C-r / C-s" }
        SettingRow { label: Tr.t("Next / previous source group"); reading: "M-n / M-p" }
        SettingRow { label: Tr.t("Browse settings from desk mode"); reading: "/settings" }
    }

    // ── FALLBACKS ───────────────────────────────────────────────────────────
    SettingGroup {
        visible: root.tab === "results"
        title: Tr.t("Fallbacks")
        note: Tr.t("Rows under the applications that act on the text as typed.")
        hint: Tr.t("Open an address, search the web, run the text as a command, or run it in a terminal that stays open. Only in the plain-text mode; a command runs as soon as its row is chosen.")

        SettingField {
            label: Tr.t("Web search address")
            reading: Tr.t("The text is added at the end, encoded")
            placeholder: LauncherService.defaultSearchUrl
            value: SettingsService.launcherSearchUrl
            onEdited: value => SettingsService.set("launcherSearchUrl", value.trim())
        }
    }

    // ── SIGILS ──────────────────────────────────────────────────────────────
    //
    // Each sigil is edited in place, at the end of its mode's row.

    SettingGroup {
        visible: root.tab === "sigils"
        title: Tr.t("Sigils")
        note: Tr.t("Plain text searches applications, and a sigil in front switches mode. Click one to change it.")

        Repeater {
            model: LauncherService.modes

            SettingRow {
                id: mode

                required property var modelData
                readonly property bool fixed: mode.modelData.id === "apps"

                label: Tr.t(mode.modelData.label)
                reading: Tr.t(mode.modelData.hint)

                Rectangle {
                    implicitWidth: 34
                    implicitHeight: 28
                    radius: Theme.radiusSmall
                    color: Theme.island
                    border.color: sigil.activeFocus ? Theme.accent : Theme.islandBorder
                    border.width: 1

                    Behavior on border.color { MotionColor { motionRole: "feedback" } }

                    Text {
                        anchors.centerIn: parent
                        visible: mode.fixed
                        text: "abc"
                        font.family: Theme.fontMono
                        font.pixelSize: 8
                        font.weight: Font.DemiBold
                        color: Theme.accent
                    }

                    TextInput {
                        id: sigil

                        anchors.fill: parent
                        visible: !mode.fixed
                        horizontalAlignment: TextInput.AlignHCenter
                        verticalAlignment: TextInput.AlignVCenter
                        maximumLength: 1
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontSizeSmall
                        font.weight: Font.DemiBold
                        color: Theme.accent
                        selectByMouse: true

                        text: mode.modelData.prefix
                        onTextEdited: {
                            if (root.accepts(mode.modelData.id, sigil.text))
                                SettingsService.setLauncherPrefix(
                                    mode.modelData.id, sigil.text)
                        }
                        // Revert to the stored value, so a rejected
                        // character does not look accepted.
                        onEditingFinished:
                            sigil.text = Qt.binding(() => mode.modelData.prefix)
                    }
                }
            }
        }
    }

    // ── CLIPBOARD ───────────────────────────────────────────────────────────
    //
    // The clipboard history is a launcher mode, so its settings live here.

    SettingGroup {
        visible: root.tab === "clipboard"
        title: Tr.t("Clipboard history")
        note: Tr.t("Everything copied, searchable from the launcher.")
        hint: Tr.t("Copies from password managers are never stored, and turning the history off stops the watcher entirely. Emptying on lock is off by default, since the lock already protects the session.")

        SettingRow {
            label: Tr.t("Keep a history")
            reading: SettingsService.clipboardHistory
                ? Tr.t("Watching") : Tr.t("Nothing kept")

            ToggleSwitch {
                checked: SettingsService.clipboardHistory
                onToggled: checked => SettingsService.set("clipboardHistory", checked)
            }
        }

        // Locked rather than hidden while the history is off.
        SettingSlider {
            label: Tr.t("Entries kept")
            value: SettingsService.clipboardKeep
            from: 20
            to: 500
            locked: !SettingsService.clipboardHistory
            reason: Tr.t("No history is being kept")
            onMoved: value => SettingsService.set("clipboardKeep", Math.round(value))
        }

        SettingRow {
            label: Tr.t("Keep images")
            reading: SettingsService.clipboardImages
                ? Tr.t("Pictures as well as text") : Tr.t("Text only")
            locked: !SettingsService.clipboardHistory
            reason: Tr.t("No history is being kept")

            ToggleSwitch {
                checked: SettingsService.clipboardImages
                onToggled: checked => SettingsService.set("clipboardImages", checked)
            }
        }

        SettingRow {
            label: Tr.t("Empty it on lock")
            reading: SettingsService.clipboardWipeOnLock
                ? Tr.t("Thrown away on lock") : Tr.t("Kept across a lock")
            locked: !SettingsService.clipboardHistory
            reason: Tr.t("No history is being kept")

            ToggleSwitch {
                checked: SettingsService.clipboardWipeOnLock
                onToggled: checked => SettingsService.set("clipboardWipeOnLock", checked)
            }
        }
    }
}
