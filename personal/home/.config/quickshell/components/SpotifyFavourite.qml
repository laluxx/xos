import QtQuick
import QtQuick.Layouts
import "../theme"
import "../services"

// Mounted only in the explicitly opened media panel. No local favourite
// fiction: filled heart is displayed only after a confirmed Spotify reply.
ColumnLayout {
    id: root
    spacing: 3
    visible: SpotifyLibraryService.supported
    property bool subscribed: false
    function syncDemand(): void {
        if (visible === subscribed) return
        subscribed = visible
        if (subscribed) SpotifyLibraryService.subscribe()
        else SpotifyLibraryService.release()
    }
    onVisibleChanged: syncDemand()
    Component.onCompleted: syncDemand()
    Component.onDestruction: if (subscribed) SpotifyLibraryService.release()
    PillButton {
        Layout.alignment: Qt.AlignHCenter
        icon: SpotifyLibraryService.saved ? "♥" : "♡"
        active: SpotifyLibraryService.saved
        enabled: SpotifyLibraryService.uri !== "" && !SpotifyLibraryService.busy
        text: SpotifyLibraryService.busy ? "Spotify…"
            : SpotifyLibraryService.saved ? "Liked · remove"
            : SpotifyLibraryService.known ? "Like song" : "Check liked status"
        accessibleName: text + " (Control+L in media panel)"
        accessibleCheckable: SpotifyLibraryService.known
        accessibleChecked: SpotifyLibraryService.saved
        onClicked: SpotifyLibraryService.activate()
    }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        text: SpotifyLibraryService.uri === "" ? "Spotify track identity unavailable"
            : SpotifyLibraryService.error
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeLabel
        color: Theme.textMuted
    }
}
