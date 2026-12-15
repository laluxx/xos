import QtQuick
import QtQuick.Layouts
import "../../theme"
import "../../services"
import "../../components"

FocusScope {
    id: root
    signal closed()
    ColumnLayout {
        anchors.fill: parent; spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Text { text: Tr.t("Pomodoro"); font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeLarge; font.bold: true; color: Theme.text }
            Item { Layout.fillWidth: true }
            PillButton { text: Tr.t("Close"); onClicked: root.closed() }
        }
        Text { Layout.alignment: Qt.AlignHCenter; text: TimerService.pomodoro ? TimerService.phaseLabel() : Tr.t("Focus"); color: Theme.accent; font.family: Theme.fontFamily }
        Text { Layout.alignment: Qt.AlignHCenter; text: TimerService.pomodoro ? TimerService.display : `${SettingsService.pomodoroFocus}:00`; color: Theme.text; font.family: Theme.fontMono; font.pixelSize: 42 }
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 5; radius: 3; color: Theme.surface
            Rectangle { height: parent.height; radius: parent.radius; width: parent.width * (TimerService.pomodoro ? TimerService.progress : 1); color: Theme.accent; Behavior on width { MotionNumber { motionRole: "feedback" } } }
        }
        Text { Layout.alignment: Qt.AlignHCenter; color: Theme.textMuted; text: TimerService.running && !TimerService.pomodoro ? Tr.t("Another timer is active") : `${TimerService.completed} ${Tr.t("focus sessions completed")}` }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            PillButton { text: TimerService.running && TimerService.pomodoro ? (TimerService.paused ? Tr.t("Resume") : Tr.t("Pause")) : Tr.t("Start"); active: true; enabled: !TimerService.running || TimerService.pomodoro; onClicked: { if (TimerService.running) TimerService.toggle(); else TimerService.startPomodoro() } }
            PillButton { text: Tr.t("Reset"); enabled: TimerService.pomodoro; onClicked: TimerService.resetPomodoro() }
        }
    }
}
