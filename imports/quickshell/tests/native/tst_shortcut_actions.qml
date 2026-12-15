import QtQuick
import QtTest
import "../../components/ShortcutActions.js" as Actions
import "../../components/ShortcutSelection.js" as Selection

Item {
    id: root
    width: 240; height: 100
    property int activations: 0
    TextInput {
        id: field
        anchors.fill: parent
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: event => {
            if (Actions.activation(event, Qt)) {
                event.accepted = true
                if (!event.isAutoRepeat) root.activations++
            }
        }
    }
    TestCase {
        name: "ShortcutChordNative"
        when: windowShown
        function test_ctrl_k_does_not_edit_query() {
            field.text = "kitty"
            field.forceActiveFocus()
            keyClick(Qt.Key_K, Qt.ControlModifier)
            compare(root.activations, 1)
            compare(field.text, "kitty")
            keyClick(Qt.Key_Return)
            compare(root.activations, 2)
        }
        function test_confirm() {
            const first = Selection.request({id: "a", armed: 0}, "a", true, 1000)
            verify(!first.run)
            verify(!Selection.request(first.state, "a", true, 1100).run)
            verify(Selection.request(first.state, "a", true, 1300).run)
        }
    }
}
