import QtQuick
import QtTest
import "../../components/SpatialNavigation.js" as Spatial

// This suite exercises Qt's real item tree and focus API without loading
// Quickshell services, creating Wayland surfaces or accessing user profiles.
Item {
    width: 320
    height: 200

    FocusScope {
        id: scope
        anchors.fill: parent
        property bool keyboardAllowed: true
        property bool spatialEnabled: true
        property Item contentRoot: body
        property int generation: 0

        Item {
            id: body
            function focusEntry(): void { editor.forceActiveFocus(Qt.ShortcutFocusReason) }
            anchors.fill: parent
            Rectangle {
                id: first
                x: 10; y: 10; width: 50; height: 40
                activeFocusOnTab: true
            }
            Rectangle {
                id: second
                x: 80; y: 10; width: 50; height: 40
                activeFocusOnTab: true
            }
            Item {
                id: clipper
                x: 10; y: 80; width: 40; height: 40
                clip: true
                Rectangle {
                    id: clipped
                    x: 30; y: 30; width: 30; height: 30
                    activeFocusOnTab: true
                }
            }
            TextInput {
                id: editor
                x: 10; y: 150; width: 100; height: 30
                activeFocusOnTab: true
            }
        }
    }

    TestCase {
        name: "IslandFocusNative"
        when: windowShown

        function init() {
            scope.keyboardAllowed = true
            first.forceActiveFocus()
            tryCompare(first, "activeFocus", true)
        }

        function test_directionalFocus() {
            verify(Spatial.focusStep(scope, "right", Qt))
            tryCompare(second, "activeFocus", true)
            verify(Spatial.focusStep(scope, "left", Qt))
            tryCompare(first, "activeFocus", true)
        }

        function test_clipGeometry() {
            const rect = Spatial.visibleRect(scope, clipped, Qt)
            compare(rect.x, 40)
            compare(rect.y, 110)
            compare(rect.width, 10)
            compare(rect.height, 10)
        }

        function test_editorOwnsFocus() {
            editor.forceActiveFocus()
            tryCompare(editor, "activeFocus", true)
            verify(!Spatial.focusStep(scope, "up", Qt))
            verify(editor.activeFocus)
        }

        function test_noOwnership() {
            scope.keyboardAllowed = false
            verify(!Spatial.focusStep(scope, "right", Qt))
            verify(first.activeFocus)
        }

        function test_entryFocusAfterScopeAcquiresFocus() {
            body.forceActiveFocus()
            Spatial.scheduleFallback(scope, Qt)
            tryCompare(editor, "activeFocus", true)
            keyClick(Qt.Key_Q)
            keyClick(Qt.Key_U)
            keyClick(Qt.Key_E)
            keyClick(Qt.Key_R)
            keyClick(Qt.Key_Y)
            compare(editor.text.toLowerCase(), "query")
            editor.text = ""
        }

        function test_deferredFallbackPreservesFocus() {
            second.forceActiveFocus()
            tryCompare(second, "activeFocus", true)
            Spatial.scheduleFallback(scope, Qt)
            wait(50)
            verify(second.activeFocus)
        }
    }
}
