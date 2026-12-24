import QtQuick
import QtTest
import "../../components"

Item {
    id: root
    width: 440; height: 480
    property int dismissals: 0
    property int leaked: 0
    Shortcut { sequence: "Ctrl+N"; onActivated: root.leaked++ }
    TextInput { id: original; text: "preserved search"; width: 300; height: 32 }
    KeyGuide {
        id: guide
        y: 40; width: 400; height: 300
        onDismissed: { root.dismissals++; original.forceActiveFocus() }
    }
    TestCase {
        name: "Cycle45RealKeyGuide"
        when: windowShown
        function init() {
            root.dismissals = 0; root.leaked = 0
            guide.rows = [{heading:true, label:"Navigation", keys:""}, {label:"Next", keys:"C-n"}, {label:"Previous", keys:"C-p"}]
            guide.height = 300
            original.forceActiveFocus()
            guide.focusGuide()
            tryVerify(() => guide.activeFocus)
            wait(50)
        }
        function test_real_keys_and_restore() {
            keyClick(Qt.Key_N, Qt.ControlModifier)
            compare(guide.currentRow, 1)
            keyClick(Qt.Key_N, Qt.ControlModifier)
            compare(guide.currentRow, 2)
            keyClick(Qt.Key_P, Qt.ControlModifier)
            compare(guide.currentRow, 1)
            compare(root.leaked, 0)
            keyClick(Qt.Key_G, Qt.ControlModifier)
            compare(root.dismissals, 1)
            verify(original.activeFocus)
            compare(original.text, "preserved search")
        }
        function test_overflow_and_pages() {
            guide.rows = Array.from({length:45}, (_,i) => ({label:"Shortcut " + i, keys:"C-n"}))
            guide.height = 150
            wait(50)
            for (let i=0; i<12; ++i) keyClick(Qt.Key_N, Qt.ControlModifier)
            compare(guide.currentRow, 11)
            verify(guide.scrollPosition > 0)
            const before = guide.scrollPosition
            keyClick(Qt.Key_V, Qt.ControlModifier)
            verify(guide.scrollPosition > before)
            keyClick(Qt.Key_V, Qt.AltModifier)
            verify(guide.scrollPosition <= before + 1)
        }
    }
}
