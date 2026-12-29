import QtQuick
import QtTest
import "../../personal/home/.config/quickshell/components"

Item {
    id: scene
    width: 200
    height: 200
    TestCase {
        id: testCase
        name: "DesktopWallpaperTaps"
        when: windowShown

        Component {
            id: desktop
            Item {
                width: 200
                height: 200
                property bool editing: false
                property var directions: []
                DesktopWallpaperTap {
                    editing: parent.editing
                    onNavigate: direction => parent.directions.push(direction)
                }
            }
        }

        function test_double_click_data() {
            return [
                {tag: "forward", modifiers: Qt.NoModifier, editing: false, expected: 1},
                {tag: "previous", modifiers: Qt.ShiftModifier, editing: false, expected: -1},
                {tag: "shift-with-control", modifiers: Qt.ShiftModifier | Qt.ControlModifier, editing: false, expected: -1},
                {tag: "other-modifier", modifiers: Qt.ControlModifier, editing: false, expected: 1},
                {tag: "editing", modifiers: Qt.NoModifier, editing: true, expected: 0},
                {tag: "editing-shift", modifiers: Qt.ShiftModifier, editing: true, expected: 0},
            ]
        }
        function test_double_click(data) {
            const item = createTemporaryObject(desktop, scene, {editing: data.editing})
            verify(item)
            waitForRendering(item)
            mouseDoubleClickSequence(item, 100, 100, Qt.LeftButton, data.modifiers, 20)
            compare(item.directions.length, data.expected === 0 ? 0 : 1)
            if (data.expected !== 0) compare(item.directions[0], data.expected)
        }
        function test_single_click_does_not_change_wallpaper() {
            const item = createTemporaryObject(desktop, scene)
            waitForRendering(item)
            mouseClick(item, 100, 100, Qt.LeftButton, Qt.ShiftModifier)
            compare(item.directions.length, 0)
        }
        function test_right_double_click_does_not_change_wallpaper() {
            const item = createTemporaryObject(desktop, scene)
            waitForRendering(item)
            mouseDoubleClickSequence(item, 100, 100, Qt.RightButton, Qt.ShiftModifier, 20)
            compare(item.directions.length, 0)
        }
    }
}
