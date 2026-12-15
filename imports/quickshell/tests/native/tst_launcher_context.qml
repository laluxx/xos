import QtQuick
import QtTest
import "../../components/LauncherContext.js" as Context
import "../../components/SessionConfirmation.js" as Confirmation

Item {
    id: root
    width: 240; height: 80
    property bool contextOpen: false
    TextInput {
        id: field
        anchors.fill: parent
        text: "kitty"
        readOnly: root.contextOpen
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: event => {
            if (Context.chord(event, Qt, field.inputMethodComposing)) {
                event.accepted = true
                if (!event.isAutoRepeat) root.contextOpen = !root.contextOpen
            }
        }
        Keys.onEscapePressed: event => {
            event.accepted = root.contextOpen
            root.contextOpen = false
        }
    }
    TestCase {
        name: "LauncherContextNative"
        when: windowShown
        function test_chord_preserves_search_text() {
            root.contextOpen = false
            field.forceActiveFocus()
            keyClick(Qt.Key_Period, Qt.ControlModifier)
            verify(root.contextOpen)
            keyClick(Qt.Key_A)
            compare(field.text, "kitty")
            keyClick(Qt.Key_Escape)
            verify(!root.contextOpen)
            compare(field.text, "kitty")
        }
        function test_model_refresh() {
            const a = {kind:"app", id:"kitty.desktop"}
            const b = {kind:"app", id:"emacs.desktop"}
            const key = Context.identity(a)
            compare(Context.resolve([b,a],key).id,a.id)
            verify(Context.resolve([b],key) === null)
            compare(Context.actions(a,true)[1].label,"Unpin from dock")
            compare(Confirmation.timeoutMs(),3000)
        }
    }
}
