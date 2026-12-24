pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

// Spoken replies only. Microphone capture and wake-word listening are removed.
Singleton {
    id: root

    readonly property string python: `${Quickshell.env("HOME")}/.local/share/quickshell/voice-venv/bin/python`
    readonly property string script: Quickshell.shellPath("scripts/leonart_speak.py")
    readonly property string pythonLibraries: `${Quickshell.env("HOME")}/.local/share/quickshell/voice-venv/lib/python3.12/site-packages/nvidia/cublas/lib:${Quickshell.env("HOME")}/.local/share/quickshell/voice-venv/lib/python3.12/site-packages/nvidia/cudnn/lib:${Quickshell.env("LD_LIBRARY_PATH") || ""}`
    readonly property var speakerEnvironment: ({LD_LIBRARY_PATH:root.pythonLibraries, PYTHONUNBUFFERED:"1"})

    property string error: ""
    property bool speakerActive: false
    property bool speakerStopping: false
    property string queuedSpeech: ""

    readonly property bool speaking: speakerActive

    function speak(text: string): void {
        if (!SettingsService.assistantVoiceEnabled || !text.trim()) return
        error = ""
        queuedSpeech = text
        if (speakerActive && !speakerStopping) {
            speakerStopping = true
            if (speaker.running) speaker.running = false
        } else if (!speakerActive && !speakerStopping) {
            startSpeaking()
        }
    }

    function startSpeaking(): void {
        if (speakerActive) return
        const text = queuedSpeech
        queuedSpeech = ""
        if (!text || !SettingsService.assistantVoiceEnabled) return
        speakerStopping = false
        speakerActive = true
        speaker.running = true
        Qt.callLater(() => speaker.write(JSON.stringify({text:text}) + "\n"))
    }

    function stopSpeaking(): void {
        queuedSpeech = ""
        if (speakerActive && !speakerStopping) {
            speakerStopping = true
            if (speaker.running) speaker.running = false
        }
    }

    function acceptSpeech(line: string): void {
        let event
        try { event = JSON.parse(line) } catch (_) { return }
        if (event.kind === "error") error = String(event.message || "Leonart could not speak")
    }

    Process {
        id: speaker
        command: [root.python, root.script, "speak"]
        stdinEnabled: true
        environment: root.speakerEnvironment
        stdout: SplitParser { onRead: line => root.acceptSpeech(line) }
        onExited: (exitCode, status) => {
            if (!root.speakerStopping && exitCode !== 0 && !root.error)
                root.error = "Leonart’s voice could not play."
            const restartSpeech = root.queuedSpeech.length > 0 && SettingsService.assistantVoiceEnabled
            root.speakerActive = false
            root.speakerStopping = false
            if (restartSpeech) Qt.callLater(root.startSpeaking)
        }
    }

    Connections {
        target: SettingsService
        function onAssistantVoiceEnabledChanged(): void {
            if (!SettingsService.assistantVoiceEnabled) root.stopSpeaking()
        }
    }
}
