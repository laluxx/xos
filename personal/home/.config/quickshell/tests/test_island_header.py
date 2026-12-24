"""Exercise the actual header layout on Qt Quick without starting Quickshell."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import native_check


class IslandHeaderTest(unittest.TestCase):
    def test_responsive_layout_and_action_recovery(self):
        runner = native_check.runner()
        if not runner:
            self.skipTest("Qt 6 Quick Test unavailable")
        with tempfile.TemporaryDirectory(prefix="qs-header-") as folder:
            root = Path(folder)
            components, theme = root / "components", root / "theme"
            components.mkdir()
            theme.mkdir()
            shutil.copyfile(ROOT / "components/IslandPanelHeader.qml",
                            components / "IslandPanelHeader.qml")
            # The standalone Qt runner lacks the Quickshell window/service
            # runtime. Substitute only the theme and leaf control dimensions;
            # the header, its layout and focus behavior are the actual source.
            (theme / "qmldir").write_text(
                "singleton Theme 1.0 Theme.qml\nsingleton Tr 1.0 Tr.qml\n")
            (theme / "Theme.qml").write_text("""
pragma Singleton
import QtQuick
QtObject {
    property string fontMono: "monospace"
    property string fontFamily: "sans-serif"
    property int fontSizeLarge: 18
    property int fontSizeSmall: 12
    property bool islandHeaderTiles: false
    property int radiusSmall: 8
    property color accent: "blue"
    property color text: "white"
    property color textMuted: "grey"
}
""")
            (theme / "Tr.qml").write_text("""
pragma Singleton
import QtQuick
QtObject { function t(s) { return s } }
""")
            (components / "IconButton.qml").write_text("""
import QtQuick
Rectangle {
    property string icon
    property int iconSize
    property string accessibleName
    signal clicked()
    implicitWidth: 32
    implicitHeight: 28
    activeFocusOnTab: true
}
""")
            (root / "tst_header.qml").write_text("""
import QtQuick
import QtTest
import "components"
Item {
    width: 800
    height: 300
    IslandPanelHeader {
        id: header
        width: 760
        height: implicitHeight
        title: "Choose a file or folder"
        icon: "F"
        subtitle: "A subtitle"
        canGoBack: true
        actions: [
            Rectangle { id: first; width: 120; height: 28; activeFocusOnTab: true },
            Rectangle { id: second; width: 120; height: 28; activeFocusOnTab: true },
            Rectangle { id: last; width: 120; height: 28; activeFocusOnTab: true }
        ]
    }
    TestCase {
        name: "ResponsiveHeader"
        when: windowShown
        function test_layout() {
            tryCompare(header, "compact", false)
            compare(header.implicitHeight, header.topHeight)
            header.width = 330
            tryCompare(header, "compact", true)
            verify(header.implicitHeight > header.topHeight)
            verify(first.mapToItem(header, 0, 0).y >= header.topHeight)
            last.forceActiveFocus()
            tryVerify(() => last.mapToItem(header, last.width, 0).x <= header.width)
            header.width = 760
            tryCompare(header, "compact", false)
            verify(first.mapToItem(header, 0, 0).x >= 0)
            verify(last.mapToItem(header, last.width, 0).x < header.width - 32)
        }
        function test_no_actions() {
            first.visible = false
            second.visible = false
            last.visible = false
            tryCompare(header, "hasActions", false)
            compare(header.implicitHeight, header.topHeight)
            last.visible = true
            tryCompare(header, "hasActions", true)
            first.visible = true
            second.visible = true
        }
    }
}
""")
            result = subprocess.run(
                [runner, "-input", str(root / "tst_header.qml")],
                env=dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software"),
                capture_output=True, text=True, timeout=20,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
