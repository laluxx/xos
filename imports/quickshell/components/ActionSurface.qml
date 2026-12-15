import QtQuick
import "../theme"

// Shared keyboard activation for simple action controls. Pointer feedback
// stays in StateLayer. Activation is a request, not an internal toggle.
Rectangle {
    id: root

    property string accessibleName: ""
    property bool keyboardFocusable: true
    property int accessibleRole: Accessible.Button
    property bool accessibleCheckable: false
    property bool accessibleChecked: false

    property bool separateSpaceAction: false

    signal clicked()
    signal spaceClicked()

    activeFocusOnTab: root.keyboardFocusable && root.enabled
    Accessible.role: root.accessibleRole
    Accessible.name: root.accessibleName
    Accessible.focusable: root.keyboardFocusable && root.enabled
    Accessible.focused: root.activeFocus
    Accessible.checkable: root.accessibleCheckable
    Accessible.checked: root.accessibleChecked
    Accessible.onPressAction: {
        if (root.enabled && root.keyboardFocusable) root.clicked()
    }

    Keys.onPressed: event => {
        if (event.modifiers !== Qt.NoModifier && event.modifiers !== Qt.KeypadModifier)
            return
        if (event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter && event.key !== Qt.Key_Space)
            return
        if (!root.enabled || !root.keyboardFocusable) return
        event.accepted = true
        if (!event.isAutoRepeat) {
            if (event.key === Qt.Key_Space && root.separateSpaceAction) root.spaceClicked()
            else root.clicked()
        }
    }

    // A focus outline is independent of hover and the selected state.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -2
        radius: root.radius > 0 ? root.radius + 2 : 0
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        visible: root.activeFocus && root.enabled && root.keyboardFocusable
        z: 100
    }
}
