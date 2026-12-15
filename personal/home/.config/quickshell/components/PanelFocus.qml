import QtQuick
import "SpatialNavigation.js" as Spatial
import "MenuKeys.js" as MenuKeys

// Boundary for a single loaded panel. Child Keys handlers retain priority;
// this scope only routes unhandled chords when explicitly enabled. Deferred
// fallback is invalidated by every content/ownership change, including close.
FocusScope {
    id: root
    property Item contentRoot: null
    property bool keyboardAllowed: false
    property bool spatialEnabled: false
    property int generation: 0
    focus: keyboardAllowed
    signal dismissed()

    onContentRootChanged: scheduleFallback()
    onKeyboardAllowedChanged: scheduleFallback()
    onActiveFocusChanged: scheduleFallback()

    function scheduleFallback(): void { Spatial.scheduleFallback(root, Qt) }
    function step(direction: string): bool { return Spatial.focusStep(root, direction, Qt) }

    Keys.priority: Keys.AfterItem
    Keys.onEscapePressed: event => {
        if (root.keyboardAllowed) root.dismissed()
        else event.accepted = false
    }
    Keys.onPressed: event => {
        if (!root.keyboardAllowed) return
        if (MenuKeys.dismiss(event, Qt)) {
            event.accepted = true
            root.dismissed()
            return
        }
        const direction = MenuKeys.direction(event.key, event.modifiers, Qt)
        if (direction && root.step(direction)) event.accepted = true
    }
}
