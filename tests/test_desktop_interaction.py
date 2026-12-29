"""Snapshot launcher policy and real, isolated Qt desktop mouse events."""
import shlex
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT
from xos.webtest import browser_environment


class DesktopInteractionTests(unittest.TestCase):
    def test_launcher_and_wallpaper_policy(self):
        node = shutil.which('node')
        if not node:
            self.skipTest('Node unavailable')
        result = subprocess.run([node, '--test', str(ROOT/'tests/desktop-interaction.test.cjs')],
                                capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_native_desktop_taps(self):
        compiler, pkg_config = shutil.which('c++'), shutil.which('pkg-config')
        if not compiler or not pkg_config:
            self.skipTest('C++ compiler and Qt 6 Quick Test development files required')
        flags = subprocess.run([pkg_config, '--cflags', '--libs', 'Qt6QuickTest', 'Qt6Gui'],
                               capture_output=True, text=True, timeout=10)
        if flags.returncode:
            self.skipTest('Qt 6 Quick Test development files unavailable')
        with tempfile.TemporaryDirectory(prefix='xos-desktop-taps-') as temporary:
            environment = browser_environment(Path(temporary))
            environment.update(QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software',
                               QML_DISABLE_DISK_CACHE='1')
            runner = str(Path(temporary)/'desktop-test')
            build = subprocess.run([compiler, '-fPIC', str(ROOT/'tests/qml/runner.cpp'), '-o', runner,
                                    *shlex.split(flags.stdout)],
                                   capture_output=True, text=True, timeout=30)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            result = subprocess.run([runner, '-input', str(ROOT/'tests/qml')],
                env=environment, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
