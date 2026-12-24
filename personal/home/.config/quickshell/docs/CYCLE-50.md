# Cycle 50 — Ask island and Leonart

- Add an Ask capsule to the right side of the bar and an assistant panel sized
  for the existing Dynamic Island. Keep keyboard chat and dictation together;
  stream the answer and place validated next steps beside it.
- Connect GPT 6.1 Sol through the local Codex app-server with an ephemeral
  thread, cancellation and bounded structured answers. Discover callable apps
  and enable only read-only Gmail tools. Email results become cards which open
  the selected Gmail message and dismiss the island.
- Add a local LEONART wake listener, local transcription and local speech
  output, with independent persisted controls, lock-aware microphone shutdown
  and a visible listening dot on the bar.
- Keep task and cached calendar context opt-in. Audio stays local; requests
  include the request text and local timestamp, with tasks and events included
  only when the user enables **My day**.

## Validation and open acceptance

- Python source parsed successfully without writing bytecode.
- Qt 6.12 `qmllint` completed on the new services, panel and bar chip. It
  reports the same `pragma Singleton` lookup warnings as existing service files;
  there are no new syntax or type diagnostics.
- Codex app-server authentication, the exact model and callable Gmail metadata
  were available on this machine. A mailbox query was not issued; run the
  read-only search, message-open and dismiss flow during local acceptance.
- Cycle 50 metadata generation reports 24 changed or added paths, 497
  cumulative inventory paths and zero inherited warnings. The local-only
  `caelestia.tar.gz` reference snapshot is excluded from release scans.
- Native visual behavior, microphone wake accuracy, lock transitions, dictation
  and speech playback still need acceptance on the running desktop. The
  installed small English wake model listens for LEONART and close phonetic
  variants; recognition depends on pronunciation and room noise.
