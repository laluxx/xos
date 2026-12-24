#!/usr/bin/env python3
"""Run actual KeyGuide.qml with real Qt events and isolated theme tokens."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from native_check import runner


def main():
    tool = runner()
    if not tool:
        print('Qt 6 Quick Test runner unavailable; real KeyGuide test NOT run', file=sys.stderr)
        return 1
    with tempfile.TemporaryDirectory(prefix='cycle45-keyguide-') as tmp:
        stage = Path(tmp)
        components, theme, services, tests = (stage / n for n in ('components', 'theme', 'services', 'tests/keyguide-harness'))
        for folder in (components, theme, services, tests):
            folder.mkdir(parents=True)
        for name in ('KeyGuide.qml', 'Keymap.js'):
            shutil.copy2(ROOT / 'components' / name, components / name)
        shutil.copy2(ROOT / 'tests/keyguide-harness/tst_keyguide.qml', tests)
        (theme / 'qmldir').write_text('singleton Theme 1.0 Theme.qml\nsingleton Tr 1.0 Tr.qml\nMotionNumber 1.0 MotionNumber.qml\nMotionColor 1.0 MotionColor.qml\n')
        (theme / 'Theme.qml').write_text('''pragma Singleton
import QtQuick
QtObject {
    property color accent: "white"
    property color text: "white"
    property color textMuted: "#999999"
    property int radiusMedium: 8
    property int fontSizeRegular: 14
    property int fontSizeSmall: 12
    property int fontSizeLabel: 10
    property string fontFamily: "sans-serif"
    property string fontMono: "monospace"
}
''')
        (theme / 'Tr.qml').write_text('pragma Singleton\nimport QtQuick\nQtObject { function t(value) { return value } }\n')
        (theme / 'MotionNumber.qml').write_text('import QtQuick\nNumberAnimation { property string motionRole; duration: 0 }\n')
        (theme / 'MotionColor.qml').write_text('import QtQuick\nColorAnimation { property string motionRole; duration: 0 }\n')
        (services / 'Dummy.qml').write_text('import QtQuick\nQtObject {}\n')
        env = dict(os.environ, QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software')
        return subprocess.run([tool, '-input', str(tests)], env=env, timeout=30).returncode


if __name__ == '__main__':
    sys.exit(main())
