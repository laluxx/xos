// ╭──────────────────────────────────────────────────────────────────────────╮
// │                                                                          │
// │   W I D G E T S   S E C T I O N                                          │
// │   desktop · arranging, the widgets' look, and when they leave            │
// │                                                                          │
// │   github.com/andreumassanet/impasto                                      │
// │                                                                          │
// ╰──────────────────────────────────────────────────────────────────────────╯

import QtQuick
import QtQuick.Layouts
import Quickshell

import "../theme"
import "../services"
import "../components"
import "../desktop"
import "../desktop/SpectrumPolicy.js" as Spectrum

// The desktop under the windows: the way into arranging it, the look every
// widget follows unless it has its own, and what leaves when a window opens.
// Widgets are placed, resized and styled on the desktop itself; this page
// only enters that mode.
SettingsSection {
    id: root

    // Unused: this page has no parts, but `SettingsPanel` sets it on all pages.
    property string tab: ""

    // `SettingsPanel` closes the window on this.
    signal arranging()
    readonly property var visualizer: Spectrum.normalise(SettingsService.perimeterSpectrum)
    property bool liveSpectrumPreview: false
    function setVisualizer(key: string, value: var): void {
        const next = Object.assign({}, root.visualizer)
        next[key] = value
        SettingsService.set("perimeterSpectrum", Spectrum.normalise(next))
    }

    // The studio is a draft, not another live preference writer. Applying or
    // undoing checks the exact current snapshot before touching the profile.
    property var studioBase: null
    property var studioDraft: null
    property var studioUndo: null
    property var studioCommitted: null
    property string studioName: ""
    property string studioImport: ""
    property string studioMonitor: ""
    property string studioEdge: "top"
    property string studioStatus: ""
    property bool studioAnimate: true
    readonly property var studioCurrent: Spectrum.snapshot(SettingsService.perimeterSpectrum, SettingsService.spectrumOverrides)
    readonly property var studioLibrary: Spectrum.presetLibrary(SettingsService.spectrumPresets)
    readonly property bool studioEditing: studioDraft !== null
    readonly property bool studioConflict: studioEditing && !Spectrum.sameSnapshot(studioBase,studioCurrent)
    readonly property bool studioGlobal: studioMonitor === "" && studioEdge === ""
    readonly property bool studioTarget: studioGlobal || Spectrum.validTarget(studioMonitor,studioEdge)
    readonly property var studioView: studioDraft ?? studioCurrent
    readonly property var studioPatch: Spectrum.targetPatch(studioView.overrides,studioMonitor,studioEdge)
    // For a monitor-wide target show its own values over the base, rather than
    // accidentally displaying one of the global edge overrides.
    readonly property var studioValues: studioEdge === "" ? Object.assign({},studioView.base,studioPatch)
        : Spectrum.edgeOptions(studioView.base,studioView.overrides,studioMonitor,studioEdge)
    function beginStudio(): void {
        studioBase = studioCurrent
        studioDraft = Spectrum.snapshot(studioCurrent.base,studioCurrent.overrides)
        studioStatus = Tr.t("Preview only — desktop unchanged")
    }
    function stagePreset(value: var): void {
        if (!studioEditing) beginStudio()
        studioDraft = Spectrum.snapshot(value.base,value.overrides)
        studioStatus = Tr.t("Preset staged — apply to update desktop")
    }
    function editStudio(key: string,value: var): void {
        if (!studioEditing || !studioTarget) return
        if (studioGlobal) {
            const next = Object.assign({},studioDraft.base)
            next[key] = value
            studioDraft = Spectrum.snapshot(next,studioDraft.overrides)
        } else studioDraft = Spectrum.snapshot(studioDraft.base,
            Spectrum.editOverride(studioDraft.overrides,studioMonitor,studioEdge,key,value))
    }
    function clearStudioTarget(): void {
        if (!studioEditing || !studioTarget || studioGlobal) return
        studioDraft = Spectrum.snapshot(studioDraft.base,
            Spectrum.replaceOverride(studioDraft.overrides,studioMonitor,studioEdge,{}))
    }
    function applyStudio(): void {
        if (!studioEditing || studioConflict || !SettingsService.arrived) return
        const next = studioDraft
        const previous = studioCurrent
        SettingsService.set("perimeterSpectrum",next.base)
        SettingsService.set("spectrumOverrides",next.overrides)
        studioUndo = previous
        studioCommitted = next
        studioDraft = null
        studioBase = null
        studioStatus = Tr.t("Applied to desktop")
    }
    function undoStudio(): void {
        if (studioEditing || !studioUndo || !SettingsService.arrived
            || !Spectrum.sameSnapshot(studioCommitted,studioCurrent)) return
        SettingsService.set("perimeterSpectrum",studioUndo.base)
        SettingsService.set("spectrumOverrides",studioUndo.overrides)
        studioUndo = null
        studioCommitted = null
        studioStatus = Tr.t("Previous visualizer restored")
    }
    function saveStudio(): void {
        if (!SettingsService.arrived) return
        const next = Spectrum.savePreset(studioLibrary,studioName,studioView)
        if (!next) { studioStatus = Tr.t("Use a valid name; library holds 16 presets"); return }
        SettingsService.set("spectrumPresets",next)
        studioStatus = Tr.t("Preset saved")
    }
    function importStudio(): void {
        const next = Spectrum.importPreset(studioImport)
        if (!next) { studioStatus = Tr.t("Invalid or unsupported preset"); return }
        studioName = next.name
        stagePreset(next)
        studioImport = ""
    }
    function fieldLabel(label: string,key: string): string {
        return studioGlobal ? label : label + (Object.prototype.hasOwnProperty.call(studioPatch,key) ? " · " + Tr.t("Override") : " · " + Tr.t("Inherited"))
    }

    SettingGroup {
        title: Tr.t("The desktop")
        note: Tr.t("Widgets are arranged directly on the wallpaper.")
        hint: Tr.t("Arranging brings the widgets in front of the windows, with a card of every module, moved by the space between them. Drag one onto the grid, pull a widget's corner to change its shape, click it for a look of its own, and drop it back on the card to take it off. Escape or the right button ends it, and the right button on any widget opens the same mode from the picture. This window closes meanwhile.")

        SettingRow {
            label: Tr.t("Arrange the desktop")
            reading: DesktopService.widgets.length > 0
                ? `${DesktopService.widgets.length} ${Tr.t("on the wallpaper")}`
                : Tr.t("Nothing on the wallpaper yet")

            PillButton {
                text: Tr.t("Edit")
                implicitHeight: 30
                onClicked: {
                    // The card opens on the screen this window is on.
                    DesktopService.edit(true, root.QsWindow.window?.screen?.name
                        || MonitorService.effectivePrimaryName)
                    root.arranging()
                }
            }
        }
    }

    SettingGroup {
        title: Tr.t("Look")
        note: Tr.t("Every widget follows these unless it was given a look of its own.")
        hint: Tr.t("While arranging, click a widget to override these for it alone. Modern shows a figure with a caption, Analogue draws an object such as a dial or a gauge, and Sticker cuts it out as coloured stickers on the wallpaper; the ground and the background set what the first two are made of and how opaque.")

        SettingTiles {
            label: Tr.t("Face")

            Repeater {
                model: DesktopService.themes

                PreviewTile {
                    id: themeTile

                    required property var modelData

                    stageHeight: 64
                    caption: Tr.t(themeTile.modelData.label)
                    selected: SettingsService.desktopTheme === themeTile.modelData.id
                    onPicked: SettingsService.set("desktopTheme", themeTile.modelData.id)

                    ThemeSwatch {
                        anchors.centerIn: parent
                        theme: themeTile.modelData.id
                        factor: 0.3
                    }
                }
            }
        }

        GroundRow {
            key: "desktopGround"
        }

        SettingSlider {
            label: Tr.t("Background")
            value: SettingsService.desktopOpacity
            from: 0
            to: 100
            stepSize: 5
            unit: "%"
            onMoved: value => SettingsService.set("desktopOpacity", Math.round(value))
        }

        SettingRow {
            label: Tr.t("Shadow")
            reading: SettingsService.widgetShadow
                ? Tr.t("Lifted off the wallpaper") : Tr.t("Flat")

            ToggleSwitch {
                checked: SettingsService.widgetShadow
                onToggled: checked => SettingsService.set("widgetShadow", checked)
            }
        }
    }

    SettingGroup {
        title: Tr.t("Behaviour")
        note: Tr.t("What makes way when a window opens on the workspace.")
        hint: Tr.t("The notes stuck on the screen's edges and the spectrum's bars leave when a window opens and come back when the last one closes; the spectrum stops listening meanwhile. Off, the notes stay over the windows and the bars under them.")

        SettingRow {
            objectName: "setting:desktop-notes"
            label: Tr.t("Notes on the edges")
            reading: SettingsService.deckOnEmpty
                ? Tr.t("Gone while a window is open") : Tr.t("Over the windows")

            ToggleSwitch {
                checked: SettingsService.deckOnEmpty
                onToggled: checked => SettingsService.set("deckOnEmpty", checked)
            }
        }

        SettingRow {
            objectName: "setting:desktop-spectrum"
            label: Tr.t("Spectrum")
            reading: SettingsService.spectrumOnEmpty
                ? Tr.t("Gone while a window is open") : Tr.t("Under the windows")

            ToggleSwitch {
                checked: SettingsService.spectrumOnEmpty
                onToggled: checked => SettingsService.set("spectrumOnEmpty", checked)
            }
        }
    }

    SettingGroup {
        title: Tr.t("Audio visualizer")
        note: Tr.t("Four-edge GPU spectrum on the wallpaper. Disabling this restores individually arranged edge strips.")
        SettingRow {
            objectName: "setting:visualizer-enabled"
            label: Tr.t("Perimeter visualizer")
            ToggleSwitch {
                checked: root.visualizer.enabled
                onToggled: checked => root.setVisualizer("enabled", checked)
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 182
            Rectangle {
                anchors.fill: parent
                anchors.margins: 12
                radius: Theme.radiusLarge
                color: Theme.island
                clip: true
                // Load explicitly to avoid introducing a custom type in the
                // shell startup chain. The preview shares the real shader.
                Loader {
                    anchors.fill: parent
                    active: parent.visible
                    source: Qt.resolvedUrl("../desktop/PerimeterSpectrum.qml")
                    onLoaded: {
                        item.scaleFactor = 0.32
                        item.sample = Qt.binding(() => !root.liveSpectrumPreview)
                        item.listening = Qt.binding(() => root.liveSpectrumPreview && root.visible
                            && !SettingsService.gameMode && !LockService.locked)
                    }
                }
                Text {
                    anchors.centerIn: parent
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSizeSmall
                    text: root.liveSpectrumPreview ? Tr.t("Live audio") : Tr.t("Sample spectrum")
                }
            }
        }
        SettingRow {
            label: Tr.t("Live preview")
            reading: root.liveSpectrumPreview ? Tr.t("Actual audio") : Tr.t("Static sample")
            ToggleSwitch {
                checked: root.liveSpectrumPreview
                onToggled: checked => root.liveSpectrumPreview = checked
            }
        }
        SettingRow {
            label: Tr.t("Restore visualizer defaults")
            PillButton {
                text: Tr.t("Reset")
                onClicked: {
                    SettingsService.set("perimeterSpectrum", Spectrum.normalise(null))
                    SettingsService.set("spectrumOverrides", [])
                }
            }
        }
    }
    SettingGroup {
        title: Tr.t("Visualizer studio")
        note: Tr.t("Edit a separate preview, then apply. Saved presets are shared across profiles; edge overrides belong to the active profile.")
        SettingRow {
            objectName: "setting:visualizer-studio"
            label: Tr.t("Studio session")
            reading: root.studioConflict ? Tr.t("Settings changed elsewhere — discard and reopen") : root.studioStatus
            PillButton {
                text: root.studioEditing ? Tr.t("Discard") : Tr.t("Edit")
                onClicked: {
                    if (root.studioEditing) {
                        root.studioDraft = null; root.studioBase = null
                        root.studioStatus = Tr.t("Draft discarded")
                    } else root.beginStudio()
                }
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 220
            visible: root.studioEditing
            Rectangle {
                anchors.fill: parent; anchors.margins: 12
                radius: Theme.radiusLarge; color: Theme.island; clip: true
                Loader {
                    anchors.fill: parent
                    active: root.studioEditing && root.visible
                    source: Qt.resolvedUrl("../desktop/PerimeterSpectrum.qml")
                    onLoaded: {
                        item.scaleFactor = 0.32
                        item.sample = true
                        item.animateSample = Qt.binding(() => root.studioAnimate)
                        item.options = Qt.binding(() => root.studioView.base)
                        item.overrides = Qt.binding(() => root.studioView.overrides)
                        item.monitorName = Qt.binding(() => root.studioMonitor)
                    }
                }
                Text {
                    anchors.centerIn: parent; color: Theme.textMuted
                    font.pixelSize: Theme.fontSizeSmall
                    text: root.studioMonitor || Tr.t("All monitors")
                }
            }
        }
        SettingRow {
            label: Tr.t("Animate studio sample")
            ToggleSwitch {
                checked: root.studioAnimate
                onToggled: value => root.studioAnimate = value
            }
        }
        SettingRow {
            label: Tr.t("Apply draft")
            reading: root.studioEditing ? Tr.t("Preview does not change desktop until applied") : Tr.t("No draft")
            PillButton {
                text: Tr.t("Apply")
                active: true
                enabled: root.studioEditing && !root.studioConflict && SettingsService.arrived
                onClicked: root.applyStudio()
            }
        }
        SettingRow {
            label: Tr.t("Undo last studio apply")
            PillButton {
                text: Tr.t("Undo")
                enabled: !root.studioEditing && root.studioUndo !== null && SettingsService.arrived
                    && Spectrum.sameSnapshot(root.studioCommitted,root.studioCurrent)
                onClicked: root.undoStudio()
            }
        }
        SettingField {
            objectName: "setting:visualizer-studiomonitor"
            label: Tr.t("Monitor connector")
            reading: Tr.t("Blank = all monitors. Connected: ") + Quickshell.screens.map(s => s.name).join(", ")
            placeholder: Tr.t("e.g. DP-1")
            value: root.studioMonitor
            onEdited: value => root.studioMonitor = value
        }
        SettingRow {
            objectName: "setting:visualizer-studioedge"
            label: Tr.t("Edge override target")
            reading: root.studioGlobal ? Tr.t("Global draft values") : root.studioTarget ? Tr.t("Monitor-edge overrides take precedence") : Tr.t("Enter a valid monitor connector")
            SegmentedControl {
                options: [{id:"",label:Tr.t("All")},{id:"top",label:Tr.t("Top")},
                    {id:"bottom",label:Tr.t("Bottom")},{id:"left",label:Tr.t("Left")},{id:"right",label:Tr.t("Right")}]
                current: root.studioEdge
                onSelected: id => root.studioEdge = id
            }
        }
        Repeater {
            model: [{key:"depth",label:Tr.t("Amplitude height"),min:16,max:400,step:4,unit:" px"},
                {key:"bar",label:Tr.t("Bar width"),min:2,max:24,step:1,unit:" px"},
                {key:"gap",label:Tr.t("Bar spacing"),min:1,max:16,step:1,unit:" px"},
                {key:"floor",label:Tr.t("Minimum height"),min:0,max:12,step:1,unit:" px"},
                {key:"opacity",label:Tr.t("Opacity"),min:5,max:100,step:5,unit:"%"}]
            delegate: SettingSlider {
                required property var modelData
                label: root.fieldLabel(modelData.label,modelData.key)
                value: root.studioValues[modelData.key]
                from: modelData.min; to: modelData.max; stepSize: modelData.step; unit: modelData.unit
                locked: !root.studioEditing || !root.studioTarget
                onMoved: value => root.editStudio(modelData.key,Math.round(value))
            }
        }
        Repeater {
            model: [{key:"style",label:Tr.t("Style"),choices:["rounded","square","segments","dots","wave"]},
                {key:"fill",label:Tr.t("Fill"),choices:["fade","solid","blend"]},
                {key:"mapping",label:Tr.t("Frequency layout"),choices:["corners","along"]}]
            delegate: SettingRow {
                id: choiceRow
                required property var modelData
                label: root.fieldLabel(modelData.label,modelData.key)
                locked: !root.studioEditing || !root.studioTarget
                SegmentedControl {
                    options: choiceRow.modelData.choices.map(c => ({id:c,label:Tr.t(c)}))
                    current: root.studioValues[choiceRow.modelData.key]
                    onSelected: id => root.editStudio(choiceRow.modelData.key,id)
                }
            }
        }
        SettingRow {
            label: root.fieldLabel(Tr.t("Reverse bands"),"reverse")
            locked: !root.studioEditing || !root.studioTarget
            ToggleSwitch {
                checked: root.studioValues.reverse
                onToggled: value => root.editStudio("reverse",value)
            }
        }
        Repeater {
            model: [["depth","bar","gap"],["floor","opacity","reverse"],["style","fill","mapping"]]
            delegate: SettingRow {
                id: inheritRow
                required property var modelData
                readonly property var keys: modelData.filter(k => Object.prototype.hasOwnProperty.call(root.studioPatch,k))
                visible: keys.length > 0
                label: Tr.t("Inherit one field")
                SegmentedControl {
                    options: inheritRow.keys.map(k => ({id:k,label:Tr.t(k)}))
                    current: ""
                    enabled: root.studioEditing && root.studioTarget
                    onSelected: id => root.editStudio(id,undefined)
                }
            }
        }
        SettingRow {
            label: Tr.t("Reset target to inherited values")
            reading: `${Object.keys(root.studioPatch).length} ${Tr.t("overrides")}`
            PillButton {
                text: Tr.t("Inherit all")
                enabled: root.studioEditing && root.studioTarget && Object.keys(root.studioPatch).length > 0
                onClicked: root.clearStudioTarget()
            }
        }
    }
    SettingGroup {
        title: Tr.t("Visualizer profiles")
        note: Tr.t("Complete curated looks. Switching preserves enabled edges, monitor scope and saved overrides. Preview in the studio or apply directly; undo is available until another visualizer change.")
        SettingRow {
            objectName: "setting:visualizer-profiles"
            label: Tr.t("Active visualizer profile")
            reading: SettingsService.visualizerProfileLabel === "custom" ? Tr.t("Custom") : SettingsService.visualizerProfileLabel
            PillButton {
                text: Tr.t("Next")
                enabled: SettingsService.arrived && !root.studioEditing
                onClicked: SettingsService.visualizerProfileAction("profile-next")
            }
            PillButton {
                text: Tr.t("Undo")
                enabled: SettingsService.canUndoVisualizer && !root.studioEditing
                onClicked: SettingsService.visualizerProfileAction("profile-undo")
            }
        }
        Repeater {
            model: Spectrum.visualProfiles
            delegate: SettingRow {
                id: curatedRow
                required property var modelData
                label: Tr.t(modelData.label)
                reading: Tr.t(modelData.note)
                PillButton {
                    text: Tr.t("Preview")
                    enabled: !root.studioEditing
                    onClicked: {
                        root.studioName = curatedRow.modelData.label
                        root.stagePreset(Spectrum.snapshot(Spectrum.profileOptions(root.visualizer,curatedRow.modelData.id),SettingsService.spectrumOverrides))
                    }
                }
                PillButton {
                    text: Tr.t("Apply")
                    active: SettingsService.visualizerProfile === curatedRow.modelData.id
                    enabled: SettingsService.arrived && !root.studioEditing
                    onClicked: SettingsService.visualizerProfileAction("profile-" + curatedRow.modelData.id)
                }
            }
        }
    }
    SettingGroup {
        title: Tr.t("Visualizer presets")
        note: Tr.t("Save the entire visualizer including overrides. Preview stages a draft; Apply replaces the current visualizer with this saved snapshot. Replacing a named preset requires an explicit Replace action.")
        SettingField {
            objectName: "setting:visualizer-studiopresets"
            label: Tr.t("Preset name")
            placeholder: Tr.t("My spectrum")
            value: root.studioName
            onEdited: value => root.studioName = value
        }
        SettingRow {
            label: Tr.t("Save current look or draft")
            reading: `${root.studioLibrary.length} / 16`
            PillButton {
                readonly property bool replacing: root.studioLibrary.some(p => p.name.toLowerCase() === Spectrum.presetName(root.studioName).toLowerCase())
                text: replacing ? Tr.t("Replace") : Tr.t("Save")
                enabled: SettingsService.arrived && Spectrum.presetName(root.studioName) !== ""
                    && (replacing || root.studioLibrary.length < 16)
                onClicked: root.saveStudio()
            }
        }
        Repeater {
            model: root.studioLibrary
            delegate: SettingRow {
                id: presetRow
                required property var modelData
                label: modelData.name
                reading: `${modelData.overrides.length} ${Tr.t("targets")}`
                RowLayout {
                    PillButton {
                        text: Tr.t("Preview")
                        enabled: !root.studioEditing
                        onClicked: { root.studioName = presetRow.modelData.name; root.stagePreset(presetRow.modelData) }
                    }
                    PillButton {
                        text: Tr.t("Apply")
                        enabled: SettingsService.arrived && !root.studioEditing
                        onClicked: SettingsService.applyVisualizerPreset(presetRow.modelData.name)
                    }
                    PillButton {
                        text: Tr.t("Copy")
                        onClicked: LauncherService.copy(Spectrum.exportPreset(presetRow.modelData.name,presetRow.modelData))
                    }
                    PillButton {
                        id: removePreset
                        property string armedKey: ""
                        readonly property string currentKey: Spectrum.exportPreset(presetRow.modelData.name,presetRow.modelData)
                        text: armedKey === currentKey ? Tr.t("Confirm") : Tr.t("Delete")
                        enabled: SettingsService.arrived
                        onClicked: {
                            if (armedKey !== currentKey) { armedKey = currentKey; disarm.restart(); return }
                            SettingsService.set("spectrumPresets",root.studioLibrary.filter(p => p.name !== presetRow.modelData.name))
                        }
                        Timer { id: disarm; interval: 2500; onTriggered: removePreset.armedKey = "" }
                    }
                }
            }
        }
        SettingRow {
            label: Tr.t("Export current look or draft")
            PillButton {
                text: Tr.t("Copy JSON")
                onClicked: LauncherService.copy(Spectrum.exportPreset(root.studioName,root.studioView))
            }
        }
        SettingField {
            objectName: "setting:visualizer-studioimport"
            label: Tr.t("Import preset JSON")
            placeholder: Tr.t("Paste exported JSON")
            value: root.studioImport
            onEdited: value => root.studioImport = value
        }
        SettingRow {
            label: Tr.t("Validate and stage imported preset")
            PillButton {
                text: Tr.t("Preview import")
                enabled: !root.studioEditing && root.studioImport.length > 0 && root.studioImport.length <= 65536
                onClicked: root.importStudio()
            }
        }
    }
    SettingGroup {
        title: Tr.t("Screen edges")
        note: Tr.t("Select which edges and monitors receive the spectrum.")
        SettingRow {
            objectName: "setting:visualizer-top"
            label: Tr.t("Top edge")
            ToggleSwitch {
                checked: root.visualizer.top
                onToggled: checked => root.setVisualizer("top", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-bottom"
            label: Tr.t("Bottom edge")
            ToggleSwitch {
                checked: root.visualizer.bottom
                onToggled: checked => root.setVisualizer("bottom", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-left"
            label: Tr.t("Left edge")
            ToggleSwitch {
                checked: root.visualizer.left
                onToggled: checked => root.setVisualizer("left", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-right"
            label: Tr.t("Right edge")
            ToggleSwitch {
                checked: root.visualizer.right
                onToggled: checked => root.setVisualizer("right", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-scope"
            label: Tr.t("Monitor scope")
            SegmentedControl {
                options: [{id:"all",label:Tr.t("All")} , {id:"primary",label:Tr.t("Primary")} , {id:"focused",label:Tr.t("Focused")} ]
                current: root.visualizer.scope
                onSelected: id => root.setVisualizer("scope", id)
            }
        }
    }
    SettingGroup {
        title: Tr.t("Continuous perimeter")
        note: Tr.t("Hybrid combines bars with a continuous contour. Individual edges fade independently. The optional shader requires make build-contour-shader and a shell restart.")
        SettingRow {
            objectName: "setting:visualizer-composition"
            label: Tr.t("Perimeter composition")
            SegmentedControl {
                options: [{id:"strips",label:Tr.t("Strips")} , {id:"hybrid",label:Tr.t("Hybrid")} , {id:"contour",label:Tr.t("Contour")} ]
                current: root.visualizer.composition
                onSelected: id => root.setVisualizer("composition", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-contourstyle"
            label: Tr.t("Contour style")
            SegmentedControl {
                options: [{id:"line",label:Tr.t("Line")} , {id:"double",label:Tr.t("Double")} , {id:"ribbon",label:Tr.t("Ribbon")} ]
                current: root.visualizer.contourStyle
                onSelected: id => root.setVisualizer("contourStyle", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-contourbackend"
            label: Tr.t("Contour renderer")
            SegmentedControl {
                options: [{id:"shape",label:Tr.t("Shapes")}, {id:"shader",label:Tr.t("Shader (experimental)")}]
                current: root.visualizer.contourBackend
                onSelected: id => root.setVisualizer("contourBackend", id)
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-contourinnerreach"
            label: Tr.t("Inner line reach")
            value: root.visualizer.contourInnerReach
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourInnerReach", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourfillopacity"
            label: Tr.t("Ribbon fill opacity")
            value: root.visualizer.contourFillOpacity
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourFillOpacity", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourhalostrength"
            label: Tr.t("Contour halo intensity")
            value: root.visualizer.contourHaloStrength
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourHaloStrength", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourhalowidth"
            label: Tr.t("Contour halo width")
            value: root.visualizer.contourHaloWidth
            from: 2; to: 48; stepSize: 2; unit: " px"
            onMoved: value => root.setVisualizer("contourHaloWidth", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourcolormix"
            label: Tr.t("Contour accent blend")
            value: root.visualizer.contourColorMix
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourColorMix", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourfloor"
            label: Tr.t("Contour minimum displacement")
            value: root.visualizer.contourFloor
            from: 0; to: 30; stepSize: 1; unit: "%"
            onMoved: value => root.setVisualizer("contourFloor", Math.round(value))
        }
        SettingRow {
            objectName: "setting:visualizer-contourrate"
            label: Tr.t("Contour update limit")
            SegmentedControl {
                options: [{id:"30",label:"30 Hz"}, {id:"60",label:"60 Hz"}, {id:"display",label:Tr.t("Display")}]
                current: root.visualizer.contourRate
                onSelected: id => root.setVisualizer("contourRate",id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-contourcolor"
            label: Tr.t("Contour ink")
            SegmentedControl {
                options: [{id:"primary",label:Tr.t("Primary")} , {id:"secondary",label:Tr.t("Secondary")} ]
                current: root.visualizer.contourColor
                onSelected: id => root.setVisualizer("contourColor", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-contourmapping"
            label: Tr.t("Contour frequency mapping")
            SegmentedControl {
                options: [{id:"mirror",label:Tr.t("Mirror")} , {id:"cycle",label:Tr.t("Cycle")} ]
                current: root.visualizer.contourMapping
                onSelected: id => root.setVisualizer("contourMapping", id)
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-contourradius"
            label: Tr.t("Contour corner radius")
            value: root.visualizer.contourRadius
            from: 8; to: 180; stepSize: 2; unit: " px"
            onMoved: value => root.setVisualizer("contourRadius", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourdepth"
            label: Tr.t("Contour reach")
            value: root.visualizer.contourDepth
            from: 0; to: 240; stepSize: 4; unit: " px"
            onMoved: value => root.setVisualizer("contourDepth", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourwidth"
            label: Tr.t("Contour line width")
            value: root.visualizer.contourWidth
            from: 1; to: 12; stepSize: 1; unit: " px"
            onMoved: value => root.setVisualizer("contourWidth", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contouropacity"
            label: Tr.t("Contour opacity")
            value: root.visualizer.contourOpacity
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourOpacity", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourdetail"
            label: Tr.t("Contour sample budget")
            value: root.visualizer.contourDetail
            from: 64; to: 384; stepSize: 16; unit: ""
            onMoved: value => root.setVisualizer("contourDetail", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contourphase"
            label: Tr.t("Contour frequency phase")
            value: root.visualizer.contourPhase
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourPhase", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-contoursmoothing"
            label: Tr.t("Contour frequency smoothing")
            value: root.visualizer.contourSmoothing
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("contourSmoothing", Math.round(value))
        }
    }
    SettingGroup {
        title: Tr.t("Spectrum geometry")
        note: Tr.t("Logical pixels on the desktop; the preview is scaled.")
        SettingSlider {
            objectName: "setting:visualizer-depth"
            label: Tr.t("Amplitude height")
            value: root.visualizer.depth
            from: 16; to: 400; stepSize: 4; unit: " px"
            onMoved: value => root.setVisualizer("depth", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-inset"
            label: Tr.t("Screen inset")
            value: root.visualizer.inset
            from: 0; to: 80; stepSize: 1; unit: " px"
            onMoved: value => root.setVisualizer("inset", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-bar"
            label: Tr.t("Bar width")
            value: root.visualizer.bar
            from: 2; to: 24; stepSize: 1; unit: " px"
            onMoved: value => root.setVisualizer("bar", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-gap"
            label: Tr.t("Bar spacing")
            value: root.visualizer.gap
            from: 1; to: 16; stepSize: 1; unit: " px"
            onMoved: value => root.setVisualizer("gap", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-floor"
            label: Tr.t("Minimum bar height")
            value: root.visualizer.floor
            from: 0; to: 12; stepSize: 1; unit: " px"
            onMoved: value => root.setVisualizer("floor", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-opacity"
            label: Tr.t("Visualizer opacity")
            value: root.visualizer.opacity
            from: 5; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("opacity", Math.round(value))
        }
    }
    SettingGroup {
        title: Tr.t("Spectrum appearance")
        note: Tr.t("Choose the shader style, palette and frequency layout.")
        SettingRow {
            objectName: "setting:visualizer-style"
            label: Tr.t("Spectrum style")
            SegmentedControl {
                options: [{id:"rounded",label:Tr.t("Round")} , {id:"square",label:Tr.t("Square")} , {id:"segments",label:Tr.t("Cells")} , {id:"dots",label:Tr.t("Dots")} , {id:"wave",label:Tr.t("Wave")} ]
                current: root.visualizer.style
                onSelected: id => root.setVisualizer("style", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-fill"
            label: Tr.t("Spectrum fill")
            SegmentedControl {
                options: [{id:"fade",label:Tr.t("Fade")} , {id:"solid",label:Tr.t("Solid")} , {id:"blend",label:Tr.t("Blend")} ]
                current: root.visualizer.fill
                onSelected: id => root.setVisualizer("fill", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-palette"
            label: Tr.t("Spectrum palette")
            SegmentedControl {
                options: [{id:"theme",label:Tr.t("Theme")} , {id:"contrast",label:Tr.t("Contrast")} , {id:"warm",label:Tr.t("Warm")} , {id:"cool",label:Tr.t("Cool")} , {id:"mono",label:Tr.t("Mono")} , {id:"artwork",label:Tr.t("Artwork")} ]
                current: root.visualizer.palette
                onSelected: id => root.setVisualizer("palette", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-mapping"
            label: Tr.t("Frequency layout")
            SegmentedControl {
                options: [{id:"corners",label:Tr.t("Corners")} , {id:"along",label:Tr.t("Along")} ]
                current: root.visualizer.mapping
                onSelected: id => root.setVisualizer("mapping", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-reverse"
            label: Tr.t("Reverse bands")
            ToggleSwitch {
                checked: root.visualizer.reverse
                onToggled: checked => root.setVisualizer("reverse", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-peaks"
            label: Tr.t("Peak markers")
            ToggleSwitch {
                checked: root.visualizer.peaks
                onToggled: checked => root.setVisualizer("peaks", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-hidesilence"
            label: Tr.t("Hide in silence")
            ToggleSwitch {
                checked: root.visualizer.hideSilence
                onToggled: checked => root.setVisualizer("hideSilence", checked)
            }
        }
    }
    SettingGroup {
        title: Tr.t("Audio dynamics")
        note: Tr.t("Optional visual gain and spectral transient shaping. The audible music and the shared mono Cava capture are unchanged.")
        SettingRow {
            objectName: "setting:visualizer-audioadaptive"
            label: Tr.t("Adaptive visual gain")
            ToggleSwitch {
                checked: root.visualizer.audioAdaptive
                onToggled: value => root.setVisualizer("audioAdaptive",value)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-audiofocus"
            label: Tr.t("Transient frequency emphasis")
            SegmentedControl {
                options: [{id:"balanced",label:Tr.t("Balanced")},{id:"bass",label:Tr.t("Bass")},{id:"treble",label:Tr.t("Treble")}]
                current: root.visualizer.audioFocus
                onSelected: id => root.setVisualizer("audioFocus",id)
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-audiotarget"
            label: Tr.t("Target visual energy")
            value: root.visualizer.audioTarget
            from: 10; to: 80; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("audioTarget",Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-audioadapttime"
            label: Tr.t("Gain adaptation time")
            value: root.visualizer.audioAdaptTime
            from: 250; to: 5000; stepSize: 50; unit: " ms"
            onMoved: value => root.setVisualizer("audioAdaptTime",Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-audiomaxgain"
            label: Tr.t("Adaptive gain limit")
            value: root.visualizer.audioMaxGain
            from: 100; to: 300; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("audioMaxGain",Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-audiotransient"
            label: Tr.t("Transient emphasis")
            value: root.visualizer.audioTransient
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("audioTransient",Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-audiothreshold"
            label: Tr.t("Transient threshold")
            value: root.visualizer.audioThreshold
            from: 100; to: 400; stepSize: 10; unit: "%"
            onMoved: value => root.setVisualizer("audioThreshold",Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-audiodecay"
            label: Tr.t("Transient decay")
            value: root.visualizer.audioDecay
            from: 80; to: 800; stepSize: 10; unit: " ms"
            onMoved: value => root.setVisualizer("audioDecay",Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-audioremap"
            label: Tr.t("Frequency remapping exponent")
            value: root.visualizer.audioRemap
            from: 50; to: 200; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("audioRemap",Math.round(value))
        }
    }
    SettingGroup {
        title: Tr.t("Audio response")
        note: Tr.t("A shared envelope processes the same 64 Cava bands for every edge.")
        SettingSlider {
            objectName: "setting:visualizer-gain"
            label: Tr.t("Sensitivity")
            value: root.visualizer.gain
            from: 0; to: 300; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("gain", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-bass"
            label: Tr.t("Bass emphasis")
            value: root.visualizer.bass
            from: 0; to: 300; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("bass", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-mid"
            label: Tr.t("Midrange emphasis")
            value: root.visualizer.mid
            from: 0; to: 300; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("mid", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-treble"
            label: Tr.t("Treble emphasis")
            value: root.visualizer.treble
            from: 0; to: 300; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("treble", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-gate"
            label: Tr.t("Noise gate")
            value: root.visualizer.gate
            from: 0; to: 30; stepSize: 1; unit: "%"
            onMoved: value => root.setVisualizer("gate", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-attack"
            label: Tr.t("Attack time")
            value: root.visualizer.attack
            from: 0; to: 250; stepSize: 5; unit: " ms"
            onMoved: value => root.setVisualizer("attack", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-release"
            label: Tr.t("Release time")
            value: root.visualizer.release
            from: 0; to: 1000; stepSize: 10; unit: " ms"
            onMoved: value => root.setVisualizer("release", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-peakdecay"
            label: Tr.t("Peak decay")
            value: root.visualizer.peakDecay
            from: 100; to: 3000; stepSize: 50; unit: " ms"
            onMoved: value => root.setVisualizer("peakDecay", Math.round(value))
        }
    }
    SettingGroup {
        title: Tr.t("Artwork composition")
        note: Tr.t("Artwork palette follows Spotify independently of the selected player. The wallpaper is never rewritten. Theme colors are used when extraction is unavailable.")
        SettingRow {
            label: Tr.t("Spotify palette")
            reading: ArtworkService.status === "ready" ? Tr.t("Artwork ready")
                : ArtworkService.status === "pending" ? Tr.t("Extracting colors…")
                : ArtworkService.status === "fallback" ? Tr.t("Theme fallback") : Tr.t("Inactive")
            Row {
                spacing: 6
                PillButton {
                    visible: ArtworkService.status === "fallback"
                    text: Tr.t("Retry")
                    implicitHeight: 28
                    onClicked: ArtworkService.retry()
                }
                Repeater {
                    model: [ArtworkService.primary, ArtworkService.secondary]
                    delegate: Rectangle {
                        required property color modelData
                        width: 28; height: 28; radius: 9
                        color: modelData
                        border.color: Theme.border
                    }
                }
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-artworkmix"
            label: Tr.t("Artwork color blend")
            value: root.visualizer.artworkMix
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("artworkMix", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-artworkvividness"
            label: Tr.t("Artwork vividness")
            value: root.visualizer.artworkVividness
            from: 0; to: 200; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("artworkVividness", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-artworktint"
            label: Tr.t("Wallpaper palette tint")
            value: root.visualizer.artworkTint
            from: 0; to: 40; stepSize: 1; unit: "%"
            onMoved: value => root.setVisualizer("artworkTint", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-artworkpulse"
            label: Tr.t("Wallpaper audio pulse")
            value: root.visualizer.artworkPulse
            from: 0; to: 20; stepSize: 1; unit: "%"
            onMoved: value => root.setVisualizer("artworkPulse", Math.round(value))
        }
        SettingRow {
            objectName: "setting:visualizer-artworkmediaaccent"
            label: Tr.t("Spotify seek bar accent")
            ToggleSwitch {
                checked: root.visualizer.artworkMediaAccent
                onToggled: checked => root.setVisualizer("artworkMediaAccent", checked)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-artworkshellaccent"
            label: Tr.t("Temporary shell accent")
            ToggleSwitch {
                checked: root.visualizer.artworkShellAccent
                onToggled: checked => root.setVisualizer("artworkShellAccent", checked)
            }
        }
    }

    SettingGroup {
        title: Tr.t("Rendering and motion")
        note: Tr.t("Capture stays at 30 Hz. Interpolation follows Qt's animation clock; rate limits apply to spectrum updates, not display refresh. Zero shell motion uses direct updates.")
        SettingRow {
            objectName: "setting:visualizer-renderrate"
            label: Tr.t("Spectrum update rate")
            SegmentedControl {
                options: [{id:"source",label:Tr.t("Source")}, {id:"60",label:"60"},
                    {id:"90",label:"90"}, {id:"120",label:"120"}, {id:"display",label:Tr.t("Display")}]
                current: root.visualizer.renderRate
                onSelected: id => root.setVisualizer("renderRate", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-interpolation"
            label: Tr.t("Frame interpolation")
            SegmentedControl {
                options: [{id:"direct",label:Tr.t("Direct")}, {id:"linear",label:Tr.t("Linear")}, {id:"smooth",label:Tr.t("Smooth")}, {id:"inertial",label:Tr.t("Inertial")}]
                current: root.visualizer.interpolation
                onSelected: id => root.setVisualizer("interpolation", id)
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-blendtime"
            label: Tr.t("Frame blend time")
            value: root.visualizer.blendTime
            from: 0; to: 80; stepSize: 2; unit: " ms"
            onMoved: value => root.setVisualizer("blendTime", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-amplitudecurve"
            label: Tr.t("Amplitude exponent")
            value: root.visualizer.amplitudeCurve
            from: 20; to: 200; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("amplitudeCurve", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-baseink"
            label: Tr.t("Base intensity")
            value: root.visualizer.baseInk
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("baseInk", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-tipink"
            label: Tr.t("Fade tip intensity")
            value: root.visualizer.tipInk
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("tipInk", Math.round(value))
        }
    }

    SettingGroup {
        title: Tr.t("Spectrum effects")
        note: Tr.t("Layer effects independently. Zero intensity disables the corresponding pass. Afterimages follow Peak decay; reflections reserve part of the original strip depth. Lower glow resolution reduces the offscreen texture size.")
        SettingRow {
            label: Tr.t("Effect recipe")
            reading: Spectrum.effectRecipeName(root.visualizer) === "" ? Tr.t("Custom") : ""
            SegmentedControl {
                options: [{id:"clean",label:Tr.t("Clean")}, {id:"halo",label:Tr.t("Halo")},
                    {id:"echo",label:Tr.t("Echo")}, {id:"glass",label:Tr.t("Glass")},
                    {id:"ribbon",label:Tr.t("Ribbon")}]
                current: Spectrum.effectRecipeName(root.visualizer)
                onSelected: id => SettingsService.set("perimeterSpectrum",
                    Spectrum.applyEffectRecipe(root.visualizer, id))
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-glowstrength"
            label: Tr.t("Glow intensity")
            value: root.visualizer.glowStrength
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("glowStrength", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-glowradius"
            label: Tr.t("Glow radius")
            value: root.visualizer.glowRadius
            from: 4; to: 64; stepSize: 2; unit: " px"
            onMoved: value => root.setVisualizer("glowRadius", Math.round(value))
        }
        SettingRow {
            objectName: "setting:visualizer-glowcolor"
            label: Tr.t("Glow color")
            SegmentedControl {
                options: [{id:"primary",label:Tr.t("Primary")}, {id:"secondary",label:Tr.t("Secondary")}]
                current: root.visualizer.glowColor
                onSelected: id => root.setVisualizer("glowColor", id)
            }
        }
        SettingRow {
            objectName: "setting:visualizer-glowquality"
            label: Tr.t("Glow resolution")
            SegmentedControl {
                options: [{id:"100",label:"100%"}, {id:"50",label:"50%"}, {id:"25",label:"25%"}]
                current: String(root.visualizer.glowQuality)
                onSelected: id => root.setVisualizer("glowQuality", Number(id))
            }
        }
        SettingSlider {
            objectName: "setting:visualizer-trailstrength"
            label: Tr.t("Peak afterimage")
            value: root.visualizer.trailStrength
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("trailStrength", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-reflectionstrength"
            label: Tr.t("Reflection opacity")
            value: root.visualizer.reflectionStrength
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("reflectionStrength", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-reflectiondepth"
            label: Tr.t("Reflection depth")
            value: root.visualizer.reflectionDepth
            from: 10; to: 45; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("reflectionDepth", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-ribbonstrength"
            label: Tr.t("Ribbon opacity")
            value: root.visualizer.ribbonStrength
            from: 0; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("ribbonStrength", Math.round(value))
        }
        SettingSlider {
            objectName: "setting:visualizer-ribbonscale"
            label: Tr.t("Ribbon reach")
            value: root.visualizer.ribbonScale
            from: 10; to: 100; stepSize: 5; unit: "%"
            onMoved: value => root.setVisualizer("ribbonScale", Math.round(value))
        }
        SettingRow {
            objectName: "setting:visualizer-ribboncolor"
            label: Tr.t("Ribbon color")
            SegmentedControl {
                options: [{id:"primary",label:Tr.t("Primary")}, {id:"secondary",label:Tr.t("Secondary")}]
                current: root.visualizer.ribbonColor
                onSelected: id => root.setVisualizer("ribbonColor", id)
            }
        }
    }

}
