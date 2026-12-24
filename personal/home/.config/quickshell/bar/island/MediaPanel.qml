// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   M E D I A   P A N E L                                                  │
// │   the player in the island · cover, track, controls and lyrics           │
// │                                                                          │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import "../../components/MediaInteraction.js" as Interaction
import "../../components/MenuKeys.js" as MenuKeys
import QtQuick.Layouts
import Quickshell

import "../../theme"
import "../../services"
import "../../components"

// What the media piece opens: a wide panel. The cover, in the shape the shell uses
// (`mediaCover`) and turning with the music when round, then the track, a
// seek bar, the controls, a switcher when more than one player is around, and
// the lyrics beside them, the line being sung large.
// Space plays or pauses, Left and Right seek by 5 seconds.
FocusScope {
    id: root

    signal closed()
    readonly property bool artworkAccent: SettingsService.mediaPanelAccent && ArtworkService.options.artworkMediaAccent
        && MediaService.active === MediaService.spotify && MediaService.artUrl !== ""
        && MediaService.artUrl === ArtworkService.wanted
    readonly property color playbackInk: artworkAccent ? ArtworkService.primary : Theme.accent

    readonly property bool showArtwork: SettingsService.mediaPanelArtwork && width >= 480
    readonly property bool showLyrics: SettingsService.mediaPanelLyrics && SettingsService.lyrics && width >= 680
    readonly property int seekStep: Math.max(1, Math.min(30, SettingsService.mediaPanelSeekStep))
    property bool lyricsSubscribed: false
    property bool mounted: false
    function updateLyrics(): void {
        if (!root.mounted || root.lyricsSubscribed === root.showLyrics) return
        root.lyricsSubscribed = root.showLyrics
        if (root.lyricsSubscribed) LyricsService.subscribe()
        else LyricsService.release()
    }
    onShowLyricsChanged: root.updateLyrics()

    Component.onCompleted: {
        root.forceActiveFocus()
        MediaService.subscribe()
        root.mounted = true
        root.updateLyrics()
    }
    Component.onDestruction: {
        MediaService.release()
        if (root.lyricsSubscribed) LyricsService.release()
        // A player picked here is picked for as long as the panel is open.
        MediaService.choose(null)
    }

    Keys.onPressed: event => {
        if (event.modifiers === Qt.ControlModifier) {
            if (event.key === Qt.Key_L && SpotifyLibraryService.supported) {
                event.accepted = true
                if (!event.isAutoRepeat) SpotifyLibraryService.activate()
            } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
                event.accepted = true
                if (!event.isAutoRepeat) MediaService.cyclePlayer(event.key === Qt.Key_Left ? -1 : 1)
            } else if (event.key === Qt.Key_C && MediaService.available) {
                event.accepted = true
                if (!event.isAutoRepeat) LauncherService.copy([MediaService.title, MediaService.artist].filter(Boolean).join(" — "))
            } else {
                MenuKeys.handle(event, Qt, {left: () => MediaService.seekBy(-root.seekStep), right: () => MediaService.seekBy(root.seekStep), up: () => MediaService.previous(), down: () => MediaService.next()})
            }
            return
        }
        if (event.modifiers !== Qt.NoModifier && event.modifiers !== Qt.ShiftModifier) return
        const step = event.modifiers === Qt.ShiftModifier ? root.seekStep * 3 : root.seekStep
        if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
            event.accepted = true
            MediaService.seekBy(event.key === Qt.Key_Left ? -step : step)
        } else if (event.modifiers === Qt.NoModifier && [Qt.Key_Space, Qt.Key_Up, Qt.Key_Down, Qt.Key_Home, Qt.Key_End].includes(event.key)) {
            event.accepted = true
            if (event.isAutoRepeat) return
            if (event.key === Qt.Key_Space) MediaService.toggle()
            else if (event.key === Qt.Key_Up) MediaService.previous()
            else if (event.key === Qt.Key_Down) MediaService.next()
            else MediaService.seek(event.key === Qt.Key_Home ? 0 : 1)
        }
    }

    function clock(seconds: real): string { return Interaction.clock(seconds) }

    Text {
        anchors.centerIn: parent
        visible: !MediaService.available
        text: Tr.t("Nothing is playing")
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeMedium
        color: Theme.textMuted
    }

    RowLayout {
        anchors.fill: parent
        visible: MediaService.available
        spacing: 18

        // The cover, in the shape the shell uses.
        Item {
            id: disc

            visible: root.showArtwork
            Layout.preferredWidth: Math.min(244, root.width * 0.30)
            Layout.fillHeight: true

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: ModuleService.contextRequested("media", JSON.stringify(["panel", "now-playing"]), root.QsWindow.window?.screen?.name ?? "")
            }
            Loader {
                active: root.showArtwork && MediaService.available
                anchors.centerIn: parent
                width: Math.max(0, Math.min(disc.width, disc.height) - 12)
                height: width
                sourceComponent: CoverArt {
                    spin: SettingsService.mediaPanelSpin
                    cornerScale: 0.6
                    sourceEdge: 600
                }
            }
        }

        ColumnLayout {
            Layout.preferredWidth: 300
            Layout.minimumWidth: 0
            Layout.maximumWidth: root.showLyrics ? 340 : 10000
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6

            Item { Layout.fillHeight: true }

            Text {
                Layout.fillWidth: true
                text: [MediaService.identity, MediaService.playing ? Tr.t("Playing") : Tr.t("Paused")].filter(Boolean).join("  ·  ")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLabel
                color: root.playbackInk
                elide: Text.ElideRight
            }

            AnimatedLabel {
                Layout.fillWidth: true
                value: MediaService.title
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLarge + 3
                font.weight: Font.DemiBold
                color: Theme.text
            }

            AnimatedLabel {
                Layout.fillWidth: true
                value: [MediaService.artist, MediaService.album].filter(part => part !== "").join(" · ")
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeRegular
                color: Theme.textMuted
            }

            // One commit on release; preview stays local and is invalidated on a track switch.
            Item {
                id: scrub
                Layout.fillWidth: true
                Layout.preferredHeight: 24
                Layout.topMargin: 8
                property string snapshot: ""
                property real draft: 0
                readonly property bool dragging: scrubMouse.pressed && snapshot !== "" && snapshot === MediaService.trackKey
                property real displayProgress: dragging ? draft : MediaService.progress
                Behavior on displayProgress {
                    enabled: !scrubMouse.pressed && MediaService.playing && Theme.motion > 0
                    MotionNumber { motionRole: "feedback"; legacyDuration: 120; legacyEasing: Easing.Linear }
                }
                readonly property real displayPosition: dragging ? draft * MediaService.length : MediaService.position

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: scrubMouse.containsMouse || scrub.dragging ? 6 : 4
                    radius: height / 2
                    color: Theme.islandSurface
                    Behavior on height { MotionNumber { motionRole: "feedback" } }
                    Rectangle {
                        width: parent.width * scrub.displayProgress
                        height: parent.height
                        radius: parent.radius
                        color: root.playbackInk
                    }
                }
                Rectangle {
                    width: 10; height: 10; radius: 5
                    anchors.verticalCenter: parent.verticalCenter
                    x: Math.max(0, Math.min(scrub.width - width, scrub.width * scrub.displayProgress - width / 2))
                    color: root.playbackInk
                    opacity: MediaService.canSeek && (scrubMouse.containsMouse || scrub.dragging) ? 1 : 0
                    Behavior on opacity { MotionNumber { motionRole: "feedback" } }
                }
                MouseArea {
                    id: scrubMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: MediaService.canSeek
                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onPressed: mouse => {
                        scrub.snapshot = MediaService.trackKey
                        scrub.draft = Interaction.fraction(mouse.x, width) ?? MediaService.progress
                    }
                    onPositionChanged: mouse => {
                        if (scrub.dragging) scrub.draft = Interaction.fraction(mouse.x, width) ?? scrub.draft
                    }
                    onReleased: mouse => {
                        const value = Interaction.commit(scrub.snapshot, MediaService.trackKey, Interaction.fraction(mouse.x, width), MediaService.canSeek)
                        scrub.snapshot = ""
                        if (value !== null) MediaService.seek(value)
                    }
                    onCanceled: scrub.snapshot = ""
                }
            }

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: root.clock(scrub.displayPosition)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                    font.features: { "tnum": 1 }
                    color: Theme.textMuted
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: !MediaService.seekable ? "—" : SettingsService.mediaPanelRemaining ? "−" + root.clock(Math.max(0, MediaService.length - scrub.displayPosition)) : root.clock(MediaService.length)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                    font.features: { "tnum": 1 }
                    color: Theme.textMuted
                }
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 18

                IconButton {
                    accessibleName: Tr.t("Previous track")
                    icon: "󰒮"
                    iconSize: 20
                    enabled: MediaService.canPrevious
                    onClicked: MediaService.previous()
                }

                // Round at rest, a squircle while playing.
                ActionSurface {
                    accessibleName: MediaService.playing ? Tr.t("Pause") : Tr.t("Play")
                    enabled: MediaService.canToggle
                    opacity: enabled ? 1 : 0.45
                    onClicked: MediaService.toggle()
                    implicitWidth: 52
                    implicitHeight: 52
                    radius: MediaService.playing ? 16 : 26
                    color: root.playbackInk

                    Behavior on radius {
                        MotionNumber { motionRole: "selection"; legacyDuration: Theme.durationMedium; legacyEasing: Theme.easing }
                    }

                    Text {
                        anchors.centerIn: parent
                        text: MediaService.playing ? "󰏤" : "󰐊"
                        font.family: Theme.fontMono
                        font.pixelSize: 24
                        color: (root.playbackInk.r * 0.299 + root.playbackInk.g * 0.587 + root.playbackInk.b * 0.114) > 0.55 ? "#111111" : "#ffffff"
                    }

                    StateLayer {
                        cornerRadius: parent.radius
                        ink: Theme.accentText
                        onClicked: MediaService.toggle()
                    }
                }

                IconButton {
                    accessibleName: Tr.t("Next track")
                    icon: "󰒭"
                    iconSize: 20
                    enabled: MediaService.canNext
                    onClicked: MediaService.next()
                }
            }

            PillButton {
                Layout.alignment: Qt.AlignHCenter
                visible: SettingsService.mediaPanelExtras && (MediaService.spotify !== null || SettingsService.musicWallpaper)
                text: Tr.t("Music wallpaper")
                active: SettingsService.musicWallpaper
                icon: "󰸉"
                onClicked: SettingsService.set("musicWallpaper", !SettingsService.musicWallpaper)
            }

            Loader {
                Layout.fillWidth: true
                active: SettingsService.mediaPanelExtras
                sourceComponent: SpotifyFavourite {}
            }

            // The player switcher, with more than one player around.
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: 6
                visible: MediaService.players.length > 1
                spacing: 6

                Repeater {
                    model: MediaService.players

                    ActionSurface {
                        id: chip

                        required property var modelData
                        readonly property bool current: MediaService.active === chip.modelData

                        accessibleName: chipLabel.text
                        accessibleCheckable: true
                        accessibleChecked: chip.current
                        onClicked: MediaService.choose(chip.modelData)
                        width: Math.min(parent.width, chipLabel.implicitWidth + 20)
                        height: 26
                        radius: 13
                        color: chip.current ? Theme.accent : Theme.islandSurface

                        Text {
                            id: chipLabel

                            anchors.centerIn: parent
                            width: Math.min(implicitWidth, Math.max(0, chip.width - 16))
                            elide: Text.ElideRight
                            text: chip.modelData.identity || Tr.t("Player")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                            color: chip.current ? Theme.accentText : Theme.text
                        }

                        StateLayer {
                            cornerRadius: chip.radius
                            onClicked: chip.clicked()
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }
        }

        // The lyrics: timed, the line being sung large and its neighbours
        // dimmed; untimed, as plain text; otherwise what is the matter.
        Item {
            id: words
            visible: root.showLyrics

            readonly property bool timed: LyricsService.available && LyricsService.synced

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Text {
                anchors.centerIn: parent
                width: parent.width
                visible: !words.timed
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: LyricsService.available && !LyricsService.instrumental
                    ? LyricsService.lines.slice(0, 10).map(line => line.text).join("\n")
                    : Tr.t(LyricsService.status !== "" ? LyricsService.status : "No lyrics")
                font.family: Theme.fontFamily
                font.pixelSize: LyricsService.available && !LyricsService.instrumental
                    ? Theme.fontSizeSmall : Theme.fontSizeRegular
                color: Theme.textMuted
            }

            ListView {
                anchors.fill: parent
                visible: words.timed
                model: root.showLyrics && words.timed ? LyricsService.lines : []
                currentIndex: LyricsService.current
                highlightRangeMode: ListView.StrictlyEnforceRange
                preferredHighlightBegin: height / 2 - 20
                preferredHighlightEnd: height / 2 + 20
                highlightMoveDuration: Theme.motion > 0 ? Theme.durationMorph : 0
                interactive: false
                spacing: 6

                delegate: Text {
                    required property var modelData
                    required property int index
                    readonly property bool current: index === LyricsService.current

                    width: ListView.view.width
                    wrapMode: Text.WordWrap
                    text: modelData.text || "♪"
                    font.family: Theme.fontFamily
                    font.pixelSize: current ? Theme.fontSizeLarge + 2 : Theme.fontSizeRegular
                    font.weight: current ? Font.DemiBold : Font.Normal
                    color: current ? Theme.text : Theme.textMuted
                    opacity: current ? 1 : Math.max(0.25, 1 - Math.abs(index - LyricsService.current) * 0.2)

                    Behavior on font.pixelSize { MotionNumber { motionRole: "feedback" } }
                }
            }
        }
    }
}
