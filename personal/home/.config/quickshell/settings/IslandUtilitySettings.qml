import QtQuick
import QtQuick.Layouts
import "../components"
import "../services"
import "../theme"
ColumnLayout {
    Layout.fillWidth: true
    spacing: 12
    SettingGroup {
        title: Tr.t("Screen annotation")
        note: Tr.t("Super+A opens the overlay when bound. Tab hides the toolbar; H opens keyboard help.")
        SettingRow { objectName: "setting:annotationOled"; label: Tr.t("OLED toolbar")
            ToggleSwitch { checked: SettingsService.annotationOled; onToggled: checked => SettingsService.set("annotationOled", checked) }
        }
        SettingRow { objectName: "setting:annotationToolLabels"; label: Tr.t("Text tool labels")
            ToggleSwitch { checked: SettingsService.annotationToolLabels; onToggled: checked => SettingsService.set("annotationToolLabels", checked) }
        }
        SettingRow { objectName: "setting:annotationToolbar"; label: Tr.t("Show toolbar on open")
            ToggleSwitch { checked: SettingsService.annotationToolbar; onToggled: checked => SettingsService.set("annotationToolbar", checked) }
        }
        SettingRow { objectName: "setting:annotationHints"; label: Tr.t("Show keyboard hints")
            ToggleSwitch { checked: SettingsService.annotationHints; onToggled: checked => SettingsService.set("annotationHints", checked) }
        }
    }
    SettingGroup {
        title: Tr.t("Island navigation")
        note: Tr.t("Ctrl+Shift+Backspace returns to the previous panel. Closing the island clears its history.")
        SettingSlider { objectName: "setting:island-navigation-history"; label: Tr.t("Panel history limit"); from: 0; to: 16; stepSize: 1
            value: Math.max(0, Math.min(16, SettingsService.islandNavigationHistory)); onMoved: value => SettingsService.set("islandNavigationHistory", Math.round(value))
        }
        SettingRow { objectName: "setting:island-restore-focus"; label: Tr.t("Restore panel focus")
            ToggleSwitch { checked: SettingsService.islandRestoreFocus; onToggled: checked => SettingsService.set("islandRestoreFocus", checked) }
        }
        SettingRow { objectName: "setting:island-context-actions"; label: Tr.t("Show contextual handoffs")
            ToggleSwitch { checked: SettingsService.islandContextActions; onToggled: checked => SettingsService.set("islandContextActions", checked) }
        }
    }
    SettingGroup {
        title: Tr.t("Island appearance")
        SettingRow { objectName: "setting:islandHeaderTiles"; label: Tr.t("Decorative header icon tiles")
            ToggleSwitch { checked: SettingsService.islandHeaderTiles; onToggled: checked => SettingsService.set("islandHeaderTiles", checked) }
        }
    }
    SettingGroup {
        title: Tr.t("Island motion")
        note: Tr.t("Use directional movement when switching panels. Reduced motion always takes precedence.")
        SettingRow { objectName: "setting:island-content-slide"; label: Tr.t("Directional panel reveal")
            ToggleSwitch { checked: SettingsService.islandContentSlide; onToggled: checked => SettingsService.set("islandContentSlide", checked) }
        }
    }
    SettingGroup {
        title: Tr.t("Reading")
        note: Tr.t("Find, copy and resize documents and diagnostic logs in the shared reader.")
        SettingSlider { objectName: "setting:reader-log-size"; label: Tr.t("Log text size"); from: 10; to: 24; stepSize: 1; unit: " px"
            value: Math.max(10, Math.min(24, SettingsService.islandReaderLogSize)); onMoved: value => SettingsService.set("islandReaderLogSize", Math.round(value))
        }
        SettingRow { objectName: "setting:reader-follow-tail"; label: Tr.t("Follow live log output")
            ToggleSwitch { checked: SettingsService.islandReaderFollowTail; onToggled: checked => SettingsService.set("islandReaderFollowTail", checked) }
        }
    }
    SettingGroup {
        title: Tr.t("Terminal")
        note: Tr.t("A real PTY session. Requires python-pyte. The session is always ended when locking.")
        SettingSlider { objectName: "setting:terminal-sessions"; label: Tr.t("Maximum terminal sessions"); from: 1; to: 6; stepSize: 1
            value: SettingsService.islandTerminalSessions; onMoved: value => SettingsService.set("islandTerminalSessions", Math.round(value))
        }
        SettingSlider { objectName: "setting:terminal-history"; label: Tr.t("Terminal scrollback (new sessions)"); from: 0; to: 5000; stepSize: 250; unit: " lines"
            value: SettingsService.islandTerminalHistory; onMoved: value => SettingsService.set("islandTerminalHistory", Math.round(value))
        }
        SettingRow { objectName: "setting:terminal-colors"; label: Tr.t("Terminal ANSI colors")
            ToggleSwitch { checked: SettingsService.islandTerminalColors; onToggled: checked => SettingsService.set("islandTerminalColors", checked) }
        }
        SettingRow { objectName: "setting:terminal-keep"; label: Tr.t("Keep terminal alive")
            ToggleSwitch { checked: SettingsService.islandTerminalKeep; onToggled: checked => SettingsService.set("islandTerminalKeep", checked) }
        }
        SettingRow { objectName: "setting:terminal-cursor"; label: Tr.t("Terminal cursor shape")
            RowLayout {
                Repeater { model: ["underline", "block", "bar"]; delegate: PillButton {
                    required property string modelData
                    text: Tr.t(modelData); active: SettingsService.islandTerminalCursor === modelData
                    onClicked: SettingsService.set("islandTerminalCursor", modelData)
                } }
            }
        }
        SettingSlider { objectName: "setting:terminal-font"; label: Tr.t("Terminal font size"); from: 10; to: 24; stepSize: 1; unit: " px"
            value: SettingsService.islandTerminalFont; onMoved: value => SettingsService.set("islandTerminalFont", Math.round(value))
        }
        SettingSlider { objectName: "setting:terminal-rate"; label: Tr.t("Terminal update rate"); from: 10; to: 60; stepSize: 5; unit: " Hz"
            value: SettingsService.islandTerminalRate; onMoved: value => SettingsService.set("islandTerminalRate", Math.round(value))
        }
        SettingSlider { objectName: "setting:terminal-width"; label: Tr.t("Terminal width"); from: 420; to: 1400; stepSize: 20; unit: " px"
            value: SettingsService.islandTerminalWidth; onMoved: value => SettingsService.set("islandTerminalWidth", Math.round(value))
        }
        SettingSlider { objectName: "setting:terminal-height"; label: Tr.t("Terminal height"); from: 250; to: 850; stepSize: 20; unit: " px"
            value: SettingsService.islandTerminalHeight; onMoved: value => SettingsService.set("islandTerminalHeight", Math.round(value))
        }
    }
    SettingGroup {
        title: Tr.t("Files")
        note: Tr.t("File workspace and shell IPC selection. File operations never overwrite existing entries.")
        SettingRow { objectName: "setting:files-hidden"; label: Tr.t("Show hidden files")
            ToggleSwitch { checked: SettingsService.islandFilesHidden; onToggled: checked => SettingsService.set("islandFilesHidden", checked) }
        }
        SettingRow { objectName: "setting:files-sort"; label: Tr.t("File sort order")
            RowLayout {
                Repeater { model: ["name", "modified", "size"]; delegate: PillButton {
                    required property string modelData
                    text: Tr.t(modelData); active: SettingsService.islandFilesSort === modelData
                    onClicked: SettingsService.set("islandFilesSort", modelData)
                } }
            }
        }
        SettingRow { objectName: "setting:files-details"; label: Tr.t("Show file details")
            ToggleSwitch { checked: SettingsService.islandFilesDetails; onToggled: checked => SettingsService.set("islandFilesDetails", checked) }
        }
        SettingRow { objectName: "setting:files-thumbnails"; label: Tr.t("Image thumbnails")
            ToggleSwitch { checked: SettingsService.islandFilesThumbnails; onToggled: checked => SettingsService.set("islandFilesThumbnails", checked) }
        }
        SettingSlider { objectName: "setting:files-width"; label: Tr.t("File browser width"); from: 420; to: 1200; stepSize: 20; unit: " px"
            value: SettingsService.islandFilesWidth; onMoved: value => SettingsService.set("islandFilesWidth", Math.round(value))
        }
        SettingSlider { objectName: "setting:files-height"; label: Tr.t("File browser height"); from: 250; to: 850; stepSize: 20; unit: " px"
            value: SettingsService.islandFilesHeight; onMoved: value => SettingsService.set("islandFilesHeight", Math.round(value))
        }
    }
    SettingGroup {
        title: Tr.t("Changelog")
        note: Tr.t("Read the shipped release notes without a network request.")
        SettingSlider { objectName: "setting:changelog-font"; label: Tr.t("Changelog text size"); from: 12; to: 22; stepSize: 1; unit: " px"
            value: SettingsService.islandChangelogFont; onMoved: value => SettingsService.set("islandChangelogFont", Math.round(value))
        }
        SettingSlider { objectName: "setting:changelog-width"; label: Tr.t("Changelog width"); from: 420; to: 1400; stepSize: 20; unit: " px"
            value: SettingsService.islandChangelogWidth; onMoved: value => SettingsService.set("islandChangelogWidth", Math.round(value))
        }
        SettingSlider { objectName: "setting:changelog-height"; label: Tr.t("Changelog height"); from: 250; to: 900; stepSize: 20; unit: " px"
            value: SettingsService.islandChangelogHeight; onMoved: value => SettingsService.set("islandChangelogHeight", Math.round(value))
        }
    }
    PomodoroSettings {}
}
