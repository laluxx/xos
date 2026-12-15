import QtQuick
import Quickshell
import "../services"
import "InkPolicy.js" as Ink

// The closed state owns only bounded vector documents, not a surface or clock.
Scope {
    id: root
    property bool active: false
    property var output: null
    property var documents: ({})
    property var brush: Ink.settings(SettingsService.annotationBrush)
    function saveBrush(): void { if (SettingsService.arrived) SettingsService.set("annotationBrush",Ink.settings(brush)) }
    property string tool: "pen"
    property int openings: 0
    property bool passive: false
    readonly property var scene: output ? documents[output.name] : null
    function toggle(screen): bool {
        if (active) { if (passive) passive=false; else close(); return true }
        if (!screen || LockService.locked || LockService.pendingCapture || CaptureService.active) return false
        const key = screen.name
        const next = Object.assign({}, documents)
        if (!Object.prototype.hasOwnProperty.call(next,key)) {
            const names = Object.keys(next)
            if (names.length >= 4) delete next[names[0]]
            next[key] = Ink.document()
        }
        documents = next
        output = screen
        active = true
        openings++
        return true
    }
    function close(): void { active = false; passive = false; output = null }
    function clearAll(): void { close(); documents = ({}) }
    function snapshot(): var {
        const scenes = Object.values(documents)
        return {active:active, mapped:surface.instances.length > 0, passive:passive, documents:scenes.length,
            objects:scenes.reduce((n,d)=>n+d.objects.length,0), points:scenes.reduce((n,d)=>n+d.points,0),
            openings:openings, paints:surface.instances[0]?.paintCount ?? 0, paintMs:surface.instances[0]?.paintMs ?? 0}
    }
    Connections {
        target: SettingsService
        function onAnnotationBrushChanged(): void { root.brush=Ink.settings(SettingsService.annotationBrush) }
    }
    Connections {
        target: LockService
        function onLockedChanged(): void { if (LockService.locked) root.clearAll() }
        function onPendingCaptureChanged(): void { if (LockService.pendingCapture) root.clearAll() }
    }
    Connections {
        target: CaptureService
        function onActiveChanged(): void { if (CaptureService.active) root.close() }
    }
    readonly property bool outputPresent: output !== null && Quickshell.screens.includes(output)
    onOutputPresentChanged: if(active && !outputPresent)close()
    Variants {
        id: surface
        model: root.active && root.output !== null ? [root.output] : []
        AnnotationOverlay {
            required property var modelData
            screen: modelData
            controller: root
        }
    }
}
