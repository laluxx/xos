// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   M E D I A   S E R V I C E                                              │
// │   the player worth showing · mpris over d-bus                            │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

pragma Singleton

import QtQuick
import Quickshell
import Quickshell.Services.Mpris

import "."
import "../components/MediaInteraction.js" as Interaction

// Picks one MPRIS player and exposes it flatly: the one that is playing,
// otherwise the first controllable one, so a paused track stays on the island.
// A player with nothing in it does not count: a browser keeps one registered,
// stopped and without a title, after the tab that played has gone.
Singleton {
    id: root

    readonly property var players: Mpris.players.values
        .filter(player => player.isPlaying || (player.trackTitle ?? "") !== "")

    // The player picked in the media panel; the one playing otherwise, and
    // the first it can control.
    property var chosen: null

    function choose(player: var): void {
        root.chosen = player
        // A player that is paused pushes no position: ask for one.
        if (root.available)
            root.active.positionChanged()
    }

    readonly property MprisPlayer active: {
        if (root.chosen && root.players.indexOf(root.chosen) >= 0)
            return root.chosen
        const playing = root.players.find(player => player.isPlaying)
        if (playing)
            return playing
        return root.players.find(player => player.canControl) ?? null
    }

    readonly property bool available: root.active !== null
    readonly property bool playing: root.available && root.active.isPlaying

    readonly property string title: root.available ? (root.active.trackTitle ?? "") : ""
    readonly property string artist: root.available ? (root.active.trackArtist ?? "") : ""
    readonly property string album: root.available ? (root.active.trackAlbum ?? "") : ""
    readonly property string artUrl: root.available ? (root.active.trackArtUrl ?? "") : ""
    readonly property string identity: root.available ? (root.active.identity ?? "") : ""

    // The wallpaper follows Spotify independently of the player selected
    // in the island. Pausing retains the track; stopping/disconnecting falls
    // back to the user's normal wallpaper.
    readonly property var spotifyPlayers: root.players.filter(player =>
        player.playbackState !== MprisPlaybackState.Stopped).filter(player =>
        /^spotify(?:\b|$)/i.test(player.identity ?? "")
        || /^org\.mpris\.MediaPlayer2\.spotify(?:[._-]|$)/i.test(player.dbusName ?? ""))
    readonly property var spotify: root.spotifyPlayers.find(player => player.isPlaying)
        ?? root.spotifyPlayers[0] ?? null
    readonly property string spotifyArtUrl: root.spotify?.trackTitle
        ? (root.spotify.trackArtUrl ?? "") : ""

    readonly property string trackKey: root.available ? JSON.stringify([root.active.dbusName ?? "", root.title, root.artist, root.album, root.artUrl, root.length]) : ""

    readonly property bool canNext: root.available && root.active.canGoNext
    readonly property bool canPrevious: root.available && root.active.canGoPrevious
    readonly property bool canToggle: root.available && root.active.canTogglePlaying
    readonly property bool canSeek: root.available && root.active.canSeek && root.length > 0

    // Seconds. Streams report no length, so `progress` stays at 0.
    // A browser stream reports a length of days or none: neither is a length.
    readonly property real length: {
        const reported = root.available ? (root.active.length ?? 0) : 0
        return Number.isFinite(reported) && reported > 0 && reported < 86400 ? reported : 0
    }
    readonly property real position: {
        const reported = root.available ? (root.active.position ?? 0) : 0
        return Number.isFinite(reported) ? Math.max(0, reported) : 0
    }
    readonly property bool seekable: root.length > 0
    readonly property real progress: root.seekable
        ? Math.max(0, Math.min(1, root.position / root.length))
        : 0

    // MPRIS does not push position, so it is polled only while something on
    // screen holds a subscribe().
    property int watchers: 0

    readonly property Timer positionTimer: Timer {
        // Often enough for a seek bar and lyrics to follow the music.
        interval: 250
        repeat: true
        running: root.watchers > 0 && root.playing && root.seekable
        onTriggered: {
            if (root.available)
                root.active.positionChanged()
        }
    }

    function subscribe(): void {
        root.watchers += 1
        if (root.watchers === 1 && root.available) root.active.positionChanged()
    }

    function release(): void {
        root.watchers = Math.max(0, root.watchers - 1)
    }

    function toggle(): void {
        if (root.canToggle)
            root.active.togglePlaying()
    }

    function next(): void {
        if (root.canNext)
            root.active.next()
    }

    // `fraction` of the track's length.
    function seek(fraction: real): void {
        if (!root.canSeek || !Number.isFinite(fraction))
            return
        root.active.position = Math.max(0, Math.min(1, fraction)) * root.length
    }

    function seekBy(seconds: real): void {
        const target = Interaction.seekTarget(root.position, root.length, seconds)
        if (target !== null) root.seek(target)
    }

    function cyclePlayer(direction: int): void {
        const index = Interaction.nextIndex(root.players.length, root.players.indexOf(root.active), direction)
        if (index >= 0) root.choose(root.players[index])
    }

    function action(id: string): bool {
        if (id === "media-play-pause" && root.canToggle) root.toggle()
        else if (id === "media-next-track" && root.canNext) root.next()
        else if (id === "media-previous-track" && root.canPrevious) root.previous()
        else if (id === "media-seek-forward" && root.canSeek) root.seekBy(Math.max(1, Math.min(30, SettingsService.mediaPanelSeekStep)))
        else if (id === "media-seek-back" && root.canSeek) root.seekBy(-Math.max(1, Math.min(30, SettingsService.mediaPanelSeekStep)))
        else return false
        return true
    }

    function previous(): void {
        if (root.canPrevious)
            root.active.previous()
    }
}
