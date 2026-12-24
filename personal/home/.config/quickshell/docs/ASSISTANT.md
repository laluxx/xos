# Ask island and Leonart voice

The **Ask** capsule opens a small assistant workspace in the Dynamic Island.
It uses the account already signed in to Codex and requests `gpt-6.1-sol`
through the local Codex app-server. It does not keep an API key in Quickshell.
The assistant worker starts only when Ask is opened; its thread is ephemeral
and the local chat history is held in memory for the current shell session.

## Connected apps and action cards

The worker discovers installed callable apps with the Codex app-server and
mentions Gmail only for mail-related requests. The app-server tool list is
filtered so only read-only Gmail tools are enabled; write tools and destructive
actions are disabled. The model receives untrusted email content as data and
returns structured answer and action-card fields. Quickshell validates every
card again before showing it. Email cards open the selected message in Gmail
and dismiss the island. Links are limited to HTTP(S), and task, copy, prompt
and local-panel cards run only after a click.

The optional **My day** switch adds up to 32 unfinished local tasks and 24
cached events for the current day to that request. It is off by default. Audio
is never sent to Codex: transcription runs locally. Requests include the typed
or recognized text and a local timestamp; tasks and calendar data are included
only when **My day** is enabled.

## Local voice

`scripts/leonart_voice.py` runs the wake detector and speech recognition in the
local `voice-venv`. Vosk listens for LEONART and phonetic variants; faster-whisper
transcribes a captured utterance with the local multilingual model. Piper
generates Leonart's spoken replies from the local voice file. Audio capture is
disabled while the screen is locked, and the assistant capsule shows a small
status dot while the wake listener or dictation is listening.

The controls within Ask can disable the LEONART wake phrase and spoken replies
independently. Dictation and spoken replies are also available without
the wake phrase. The local worker expects these files under
`~/.local/share/quickshell/`:

- `voice-venv/bin/python`, with `vosk`, `faster-whisper` and `piper-tts`
- `voice-models/vosk-model-small-en-us-0.15`
- `voice-models/whisper/` (multilingual faster-whisper model)
- `voice-models/voice.onnx` and its matching `.onnx.json` (Piper voice)

If the local voice environment is unavailable, typed requests and the connected
assistant still work. Voice errors are shown in the Ask island.

## Local acceptance

Before describing Gmail retrieval as verified, make a real read-only request
such as “show me the last 10 failed CI emails” and confirm that the result
contains actual Gmail message IDs, each card opens its corresponding message,
and the island closes. This should be done only when the user requests that
mailbox query. Also check the wake phrase, lock behavior, dictation and speech
output on the target audio devices.
