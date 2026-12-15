import QtQuick
import QtQuick.Layouts
import Quickshell
import Quickshell.Widgets

import "../components"
import "../services"
import "../theme"

// The controls and actual desktop use the same rendering component. The
// reveal is driven by the profile preference, not by a second UI state.
SettingGroup {
    id: root
    title: Tr.t("Music wallpaper")
    note: Tr.t("Let Spotify artwork become the desktop, without replacing your saved wallpaper.")
    hint: Tr.t("Enable for personal artwork use where permitted. Pause retains the cover; closing Spotify restores the desktop.")

    SettingRow {
        objectName: "setting:music-wallpaper"
        label: Tr.t("Spotify artwork")
        reading: SettingsService.musicWallpaper ? Tr.t("Enabled") : Tr.t("Off")
        ToggleSwitch {
            checked: SettingsService.musicWallpaper
            onToggled: checked => SettingsService.set("musicWallpaper", checked)
        }
    }

    Item {
        id: reveal
        Layout.fillWidth: true
        property real revealHeight: SettingsService.musicWallpaper ? controls.implicitHeight + 20 : 0
        Layout.preferredHeight: revealHeight
        visible: height > 0
        clip: true
        Behavior on revealHeight {
            MotionNumber { motionRole: "geometry"; legacyDuration: Theme.durationMorph; legacyEasing: Theme.easing }
        }

        ColumnLayout {
            id: controls
            x: 10
            y: 10
            width: parent.width - 20
            spacing: 4
            enabled: SettingsService.musicWallpaper
            opacity: SettingsService.musicWallpaper ? 1 : 0
            Behavior on opacity { MotionNumber { motionRole: SettingsService.musicWallpaper ? "enter" : "exit"; legacyDuration: Theme.durationMedium; legacyEasing: Easing.OutCubic } }

            ClippingRectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 142
                radius: Theme.radiusLarge
                color: Theme.island

                ArtworkBackdrop {
                    id: preview
                    coordinated: true
                    tintStrength: ArtworkService.options.artworkTint / 100
                    pulseStrength: ArtworkService.options.artworkPulse / 100
                    anchors.fill: parent
                    artwork: SettingsService.musicWallpaper ? MediaService.spotifyArtUrl : ""
                    blur: SettingsService.musicWallpaperBlur
                    saturation: SettingsService.musicWallpaperSaturation
                    brightness: SettingsService.musicWallpaperBrightness
                    duration: Math.round(SettingsService.musicWallpaperDuration * Theme.motion)
                    zoom: SettingsService.musicWallpaperZoom
                    quality: SettingsService.musicWallpaperQuality
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 42
                    color: "#99000000"
                    AnimatedLabel {
                        anchors.fill: parent
                        anchors.margins: 12
                        value: preview.loadFailed ? Tr.t("Artwork unavailable")
                            : preview.pending ? Tr.t("Loading artwork…")
                            : preview.displayedArtwork === MediaService.spotifyArtUrl && preview.hasArtwork
                                ? (MediaService.spotify?.trackTitle ?? "")
                                : Tr.t("Waiting for Spotify artwork")
                        color: "white"
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }

            SettingSlider {
                objectName: "setting:music-blur"
                label: Tr.t("Blur")
                value: SettingsService.musicWallpaperBlur * 100
                unit: "%"
                onMoved: value => SettingsService.set("musicWallpaperBlur", value / 100)
            }
            SettingSlider {
                objectName: "setting:music-saturation"
                label: Tr.t("Saturation")
                from: 0; to: 200
                value: (SettingsService.musicWallpaperSaturation + 1) * 100
                unit: "%"
                onMoved: value => SettingsService.set("musicWallpaperSaturation", value / 100 - 1)
            }
            SettingSlider {
                objectName: "setting:music-brightness"
                label: Tr.t("Brightness")
                from: 0; to: 150
                value: (SettingsService.musicWallpaperBrightness + 1) * 100
                unit: "%"
                onMoved: value => SettingsService.set("musicWallpaperBrightness", value / 100 - 1)
            }
            SettingSlider {
                objectName: "setting:music-zoom"
                label: Tr.t("Artwork zoom")
                from: 100; to: 180
                value: SettingsService.musicWallpaperZoom * 100
                unit: "%"
                onMoved: value => SettingsService.set("musicWallpaperZoom", value / 100)
            }
            SettingRow {
                objectName: "setting:music-quality"
                label: Tr.t("Render quality")
                reading: Tr.t("Balanced saves GPU memory; full preserves detail at low blur")
                SegmentedControl {
                    options: [ { id: "balanced", label: Tr.t("Balanced") },
                               { id: "full", label: Tr.t("Full") } ]
                    current: SettingsService.musicWallpaperQuality
                    onSelected: id => SettingsService.set("musicWallpaperQuality", id)
                }
            }
            SettingSlider {
                objectName: "setting:music-transition"
                label: Tr.t("Transition duration")
                from: 100; to: 2000; stepSize: 50
                value: SettingsService.musicWallpaperDuration
                unit: " ms"
                onMoved: value => SettingsService.set("musicWallpaperDuration", value)
            }
            PillButton {
                Layout.alignment: Qt.AlignRight
                text: Tr.t("Reset effects")
                onClicked: {
                    SettingsService.set("musicWallpaperBlur", 0.72)
                    SettingsService.set("musicWallpaperSaturation", 0.15)
                    SettingsService.set("musicWallpaperBrightness", -0.22)
                    SettingsService.set("musicWallpaperDuration", 850)
                    SettingsService.set("musicWallpaperZoom", 1)
                    SettingsService.set("musicWallpaperQuality", "balanced")
                }
            }
        }
    }
}
