#!/usr/bin/env python3
"""Bake the optional contour shader with the user's installed Qt toolchain.

A failed build never replaces a previous package. The tracked GLSL source is
immutable; the generated artifact is intentionally outside release inventory.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'desktop/contour.frag'
OUTPUT = ROOT / 'desktop/.generated/contour-25.frag.qsb'


def find_qsb():
    explicit = os.environ.get('QSB')
    if explicit:
        return shutil.which(explicit)
    for candidate in ('qsb', 'qsb-qt6', '/usr/lib/qt6/bin/qsb',
                      '/usr/lib/qt6/libexec/qsb', '/usr/lib64/qt6/bin/qsb',
                      '/usr/lib64/qt6/libexec/qsb'):
        tool = shutil.which(candidate)
        if tool:
            return tool
    return None


def bake(tool, source=SOURCE, output=OUTPUT):
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.qsb-', dir=output.parent) as directory:
        candidate = Path(directory) / 'contour.frag.qsb'
        subprocess.run([tool, '--qt6', '-o', str(candidate), str(source)], check=True, timeout=60)
        if not candidate.is_file() or candidate.stat().st_size == 0:
            raise RuntimeError('shader baker did not produce a package')
        # Verify the baker can deserialize the result before publishing it.
        subprocess.run([tool, '-d', str(candidate)], check=True, timeout=30,
                       stdout=subprocess.DEVNULL)
        os.replace(candidate, output)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check-tool', action='store_true')
    args = parser.parse_args()
    tool = find_qsb()
    if not tool:
        print('Qt shader baker unavailable; install Qt 6 Shader Tools or set QSB. Shapes remains available.')
        return 1
    if args.check_tool:
        print(f'Qt shader baker: {tool}')
        return 0
    try:
        print(f'Baked: {bake(tool)}')
        return 0
    except (OSError, subprocess.SubprocessError, RuntimeError) as exc:
        print(f'Shader build failed: {exc}')
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
