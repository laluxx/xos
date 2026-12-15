#!/usr/bin/env python3
"""Exercise the real reader in Qt Quick Test with isolated shell theme/controls.

Quickshell's modules are registered by its executable, so stock qmltestrunner
cannot load the complete shell. Use only the reader and its JS unchanged;
substitute lightweight chrome and theme tokens. Never start the live shell.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from native_check import runner

THEME = """pragma Singleton
import QtQuick
QtObject {
    property string fontMono: "monospace"
    property string fontFamily: "sans-serif"
    property int fontSizeRegular: 14
    property int fontSizeSmall: 12
    property var padding: ({normal: 12, small: 6})
    property int radiusMedium: 10
    property int radiusSmall: 6
    property color surface: "#151515"
    property color surfaceHover: "#222222"
    property color text: "white"
    property color textMuted: "#aaaaaa"
    property color accent: "#66aaff"
    property color accentText: "black"
    property color border: "#444444"
}
"""
PILL = """import QtQuick
Rectangle {
    property string text: ""
    property string accessibleName: text
    property bool active: false
    property int horizontalPadding: 12
    property color foreground: active ? "black" : "white"
    signal clicked()
    implicitWidth: label.implicitWidth + 2 * horizontalPadding
    implicitHeight: 28
    Text { id: label; text: parent.text }
    MouseArea { anchors.fill: parent; onClicked: parent.clicked() }
}
"""

def main():
    tool = runner()
    if not tool:
        print("Qt 6 Quick Test runner unavailable", file=sys.stderr)
        return 1
    with tempfile.TemporaryDirectory(prefix="cycle36-reader-") as tmp:
        stage = Path(tmp)
        components = stage / "components"
        theme = stage / "theme"
        harness = stage / "tests" / "reader-harness"
        for folder in (components, theme, harness):
            folder.mkdir(parents=True)
        for name in ("IslandReader.qml", "ReaderPolicy.js"):
            shutil.copy2(ROOT / "components" / name, components / name)
        shutil.copy2(ROOT / "tests/reader-harness/tst_cycle36_reader.qml", harness)
        (theme / "qmldir").write_text("singleton Theme 1.0 Theme.qml\nsingleton Tr 1.0 Tr.qml\n")
        (theme / "Theme.qml").write_text(THEME)
        (theme / "Tr.qml").write_text('pragma Singleton\nimport QtQuick\nQtObject { function t(value) { return value } }\n')
        (components / "PillButton.qml").write_text(PILL)
        (components / "LauncherScrollBar.qml").write_text('import QtQuick\nItem { required property Flickable flickable; property real rowStep; implicitWidth: 16 }\n')
        env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
        return subprocess.run([tool, "-input", str(harness)], env=env, timeout=30).returncode

if __name__ == "__main__":
    sys.exit(main())
