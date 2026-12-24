import QtQuick
import QtQuick.Layouts
import Quickshell.Widgets
import "../theme"
import "../services"

// A URL-loaded, read-only inspector. The owner retains search focus and
// validates any requested action against the current selection.
Rectangle {
    id: root
    property var detail: null
    property bool compact: false
    property color ink: Theme.launcherNeutralInk
    readonly property color buttonInk: SettingsService.launcherButtonColors ? Theme.accent : Theme.launcherNeutralInk
    property bool contextAvailable: false
    signal actionsRequested()
    readonly property string identity: detail?.key ?? ""
    readonly property string requestedPicture: detail?.picture ?? ""
    property string loadedPicture: ""
    property bool initialized: false
    readonly property bool motionEnabled: Theme.motion > 0
    radius: Theme.radiusMedium
    color: Qt.alpha(Theme.launcherText, 0.045)
    border.width: 1
    border.color: Qt.alpha(root.ink, 0.22)
    Behavior on border.color { MotionColor { motionRole: "feedback" } }
    clip: true

    // A former selection's image must never accompany a new title. Delay
    // loading until movement settles; cache only public image resources.
    function requestPicture(): void {
        pictureDelay.stop()
        loadedPicture = ""
        if (requestedPicture !== "") pictureDelay.restart()
    }
    onRequestedPictureChanged: if (initialized) requestPicture()
    onIdentityChanged: {
        if (!initialized) return
        reveal.stop()
        body.opacity = motionEnabled ? 0.65 : 1
        if (motionEnabled) reveal.restart()
        scroller.contentY = 0
    }
    onMotionEnabledChanged: if (initialized && !motionEnabled) { reveal.stop(); body.opacity = 1 }
    Component.onCompleted: { initialized = true; requestPicture() }
    Timer { id: pictureDelay; interval: 110; onTriggered: root.loadedPicture = root.requestedPicture }
    MotionNumber { id: reveal; target: body; property: "opacity"; to: 1; motionRole: "feedback"; legacyEasing: Easing.OutCubic }

    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: root.compact ? 8 : 12
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            Text {
                Layout.fillWidth: true
                text: Tr.t(root.detail?.heading ?? "Preview")
                textFormat: Text.PlainText
                color: Theme.launcherMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
                elide: Text.ElideRight
            }
            Rectangle {
                visible: root.contextAvailable && root.detail !== null
                Layout.preferredWidth: 56; Layout.preferredHeight: 22; radius: 11
                color: actionMouse.containsMouse ? Qt.alpha(root.buttonInk, .22) : Qt.alpha(root.buttonInk, .10)
                Behavior on color { MotionColor { motionRole: "feedback" } }
                Text { anchors.centerIn: parent; text: "C-.  ›"; font.family: Theme.fontMono; font.pixelSize: Theme.fontSizeSmall; color: root.buttonInk }
                Accessible.role: Accessible.Button
                Accessible.name: Tr.t("Contextual actions")
                Accessible.onPressAction: root.actionsRequested()
                MouseArea { id: actionMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.actionsRequested() }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: root.compact
            Layout.preferredHeight: root.compact ? 40 : 68
            spacing: 10
            visible: root.detail !== null
            ClippingRectangle {
                Layout.preferredWidth: root.compact ? 38 : 58
                Layout.preferredHeight: root.compact ? 38 : 58
                radius: Theme.radiusSmall
                color: Qt.alpha(root.ink, .12)
                Image {
                    id: art
                    anchors.fill: parent
                    source: root.loadedPicture
                    sourceSize.width: 160; sourceSize.height: 160
                    asynchronous: true
                    cache: root.detail?.kind !== "clip"
                    fillMode: Image.PreserveAspectFit
                    visible: status === Image.Ready && root.loadedPicture === root.requestedPicture
                }
                Text {
                    anchors.centerIn: parent
                    visible: !art.visible
                    text: root.detail?.kind === "app" ? "󰀻" : (root.detail?.icon || "󰍉")
                    textFormat: Text.PlainText
                    font.family: Theme.fontMono; font.pixelSize: root.compact ? 19 : 26; color: root.ink
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text { Layout.fillWidth: true; text: root.detail?.title ?? ""; textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere; maximumLineCount: 2; elide: Text.ElideRight; color: Theme.launcherText; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeRegular; font.weight: Font.DemiBold }
                Text { Layout.fillWidth: true; text: root.compact && root.detail?.facts?.length > 0
                        ? Tr.t(root.detail.facts[0].label) + ": " + root.detail.facts[0].text
                        : (root.detail?.subtitle ?? ""); textFormat: Text.PlainText; elide: Text.ElideRight; color: Theme.launcherMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall; visible: text !== "" }
            }
        }
        Text {
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: root.detail === null
            text: Tr.t("Select a result to inspect")
            textFormat: Text.PlainText; color: Theme.launcherMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        Flickable {
            id: scroller
            Layout.fillWidth: true; Layout.fillHeight: true
            visible: !root.compact && root.detail !== null
            clip: true; boundsBehavior: Flickable.StopAtBounds
            contentWidth: width; contentHeight: facts.implicitHeight
            ColumnLayout {
                id: facts
                width: scroller.width; spacing: 9
                Repeater {
                    model: root.detail?.facts ?? []
                    delegate: ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true; spacing: 2
                        Text { Layout.fillWidth: true; text: Tr.t(modelData.label); textFormat: Text.PlainText; color: Theme.launcherMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: modelData.text; textFormat: Text.PlainText; color: Theme.launcherText; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSizeSmall; wrapMode: Text.WrapAnywhere; maximumLineCount: 8; elide: Text.ElideRight }
                    }
                }
            }
        }
    }
}
