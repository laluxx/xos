#!/usr/bin/env python3
"""Optional, isolated terminal dependencies; never modify system Python.

The hidden project-local directory is excluded from release archives. Normal
worker startup only probes existing dependencies, and never installs packages.
"""
import argparse
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
LOCAL = ROOT / '.terminal-python'
REQUIREMENTS = ('pyte==0.8.2', 'wcwidth==0.9.5')


def activate_local():
    # -S is an explicit request to suppress optional Python sites, including
    # this fallback. It also lets dependency-failure tests remain hermetic.
    if not sys.flags.no_site and importlib.util.find_spec('pyte') is None and LOCAL.is_dir():
        sys.path.insert(0, str(LOCAL))
    return importlib.util.find_spec('pyte') is not None


def install():
    if activate_local():
        print('Terminal dependencies already available')
        return 0
    if LOCAL.exists():
        print(f'Existing dependency directory is incomplete: {LOCAL}', file=sys.stderr)
        return 1
    stage = Path(tempfile.mkdtemp(prefix='.terminal-python-stage-', dir=ROOT))
    try:
        subprocess.run([sys.executable, '-m', 'pip', 'install', '--disable-pip-version-check',
                        '--target', str(stage), *REQUIREMENTS], check=True)
        subprocess.run([sys.executable, '-I', '-c',
                        'import sys; sys.path.insert(0, sys.argv[1]); import pyte, wcwidth; pyte.HistoryScreen(10,4)',
                        str(stage)], check=True)
        # Never overwrite an existing installation, including one concurrently
        # created by another setup command.
        if LOCAL.exists():
            raise FileExistsError(LOCAL)
        stage.rename(LOCAL)
        print(f'Terminal dependencies installed privately: {LOCAL}')
        return 0
    except (OSError, subprocess.CalledProcessError) as exc:
        print(f'Terminal dependency setup failed: {exc}', file=sys.stderr)
        return 1
    finally:
        if stage.exists():
            shutil.rmtree(stage)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--install', action='store_true')
    args = parser.parse_args()
    if args.install:
        return install()
    if activate_local():
        print('Terminal dependencies available')
        return 0
    print('Terminal requires pyte; install python-pyte or run make terminal-deps')
    return 1


if __name__ == '__main__':
    sys.exit(main())
