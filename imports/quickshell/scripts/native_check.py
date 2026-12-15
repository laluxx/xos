#!/usr/bin/env python3
"""Run isolated Qt Quick tests; never start/stop the user's shell."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def qt_major(path):
    """Report the Qt major version a runner is linked against."""
    try:
        linked = subprocess.run(['ldd', path], capture_output=True, text=True,
                                timeout=10).stdout
    except (OSError, subprocess.TimeoutExpired):
        return None
    if 'libQt6QuickTest' in linked:
        return 6
    if 'libQt5QuickTest' in linked:
        return 5
    return None


def runner():
    override = os.environ.get('QMLTESTRUNNER')
    if override:
        return shutil.which(override)
    candidates = []
    for name in ('qmltestrunner6', 'qmltestrunner-qt6'):
        found = shutil.which(name)
        if found:
            candidates.append(found)
    for directory in ('/usr/lib/qt6/bin', '/usr/lib/qt6/libexec', '/usr/lib64/qt6/bin', '/usr/lib64/qt6/libexec'):
        found = shutil.which(str(Path(directory) / 'qmltestrunner'))
        if found:
            candidates.append(found)
    # A generic PATH entry may still be a Qt 5 build, which cannot load the
    # tests written for this Qt 6 installation.
    for name in ('qmltestrunner6', 'qmltestrunner-qt6', 'qmltestrunner'):
        found = shutil.which(name)
        if found:
            candidates.append(found)
    for found in dict.fromkeys(candidates):
        if qt_major(found) != 5:
            return found
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--required', action='store_true')
    args = parser.parse_args()
    tool = runner()
    if not tool:
        print('NATIVE QtTest: unavailable (install Qt 6 Quick Test or set QMLTESTRUNNER).')
        print('NATIVE QtTest: a Qt 5 runner is not sufficient; these tests target Qt 6.', file=sys.stderr)
        return 1 if args.required else 0
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software')
    print(f'NATIVE QtTest: {tool}', flush=True)
    try:
        return subprocess.run([tool, '-input', str(ROOT / 'tests/native')], env=env, timeout=60).returncode
    except (OSError, subprocess.TimeoutExpired) as exc:
        print(f'NATIVE QtTest: FAIL: {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
