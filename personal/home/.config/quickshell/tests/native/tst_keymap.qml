import QtQuick
import QtTest
import "../../components/Keymap.js" as Keymap

TestCase {
    name: "KeymapNativePolicy"
    function test_activation_and_repeat() {
        const rows = Keymap.layout("session", {count:5})
        compare(Keymap.match(rows, {key:Qt.Key_K,modifiers:Qt.ControlModifier}, Qt).id, "activate")
        verify(!Keymap.match(rows, {key:Qt.Key_K,modifiers:Qt.ControlModifier,isAutoRepeat:true}, Qt).run)
        verify(Keymap.match(rows, {key:Qt.Key_N,modifiers:Qt.ControlModifier,isAutoRepeat:true}, Qt).run)
        verify(Keymap.match(rows, {key:Qt.Key_K,modifiers:Qt.ControlModifier}, Qt, true) === null)
    }
    function test_help_is_modal() {
        const rows = Keymap.layout("help")
        verify(Keymap.match(rows, {key:Qt.Key_K,modifiers:Qt.ControlModifier}, Qt) === null)
        compare(Keymap.match(rows, {key:Qt.Key_G,modifiers:Qt.ControlModifier}, Qt).id, "cancel")
        compare(Keymap.match(rows, {key:Qt.Key_PageDown,modifiers:Qt.NoModifier}, Qt).id, "page-down")
    }
}
