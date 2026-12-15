import QtQuick
import QtQuick.Layouts
import "../components"
import "../services"
SettingGroup {
    title: Tr.t("Pomodoro")
    note: Tr.t("Focus and break durations, used by the island timer.")
    Repeater {
        model: [{key:"pomodoroFocus",label:"Focus",max:180},{key:"pomodoroBreak",label:"Short break",max:60},{key:"pomodoroLong",label:"Long break",max:120},{key:"pomodoroRounds",label:"Focus sessions before long break",max:12}]
        SettingSlider {
            required property var modelData
            label: Tr.t(modelData.label); from: 1; to: modelData.max; stepSize: 1; unit: modelData.key === "pomodoroRounds" ? "" : " min"
            value: SettingsService[modelData.key]; onMoved: value => SettingsService.set(modelData.key,Math.round(value))
        }
    }
    SettingRow { label: Tr.t("Automatically start next phase"); ToggleSwitch { checked: SettingsService.pomodoroAuto; onToggled: checked => SettingsService.set("pomodoroAuto",checked) } }
    SettingRow { label: Tr.t("Completion notification"); ToggleSwitch { checked: SettingsService.pomodoroSound; onToggled: checked => SettingsService.set("pomodoroSound",checked) } }
}
