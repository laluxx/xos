#!/usr/bin/env python3
"""Install Excalidraw's official OFL Excalifont locally; never on shell startup.

The distribution deliberately contains no font binaries. Convert the publisher's
WOFF2 to TrueType for Qt FontLoader, preserving font name/license tables.
"""
import argparse
import io
import os
from pathlib import Path
import tempfile
import urllib.request

URL = 'https://excalidraw.nyc3.cdn.digitaloceanspaces.com/fonts/Excalifont-Regular.woff2'
LIMIT = 8 * 1024 * 1024


def destination():
    return Path(os.environ.get('XDG_DATA_HOME') or Path.home() / '.local/share') / 'quickshell/fonts/Excalifont-Regular.ttf'


def read_bounded(stream):
    data = stream.read(LIMIT + 1)
    if len(data) > LIMIT or data[:4] not in (b'wOF2', b'\x00\x01\x00\x00'):
        raise ValueError('Expected a bounded WOFF2 or TrueType font')
    return data


def install(data, target):
    from fontTools.ttLib import TTFont
    with TTFont(io.BytesIO(data), recalcTimestamp=False) as font:
        family = font['name'].getBestFamilyName()
        if family != 'Excalifont':
            raise ValueError(f'Unexpected font family: {family!r}')
        # Preserve OFL and attribution metadata; do not subset or rename.
        font.flavor = None
        target.parent.mkdir(parents=True, exist_ok=True)
        fd, name = tempfile.mkstemp(prefix='.excalifont-', dir=target.parent)
        os.close(fd)
        try:
            font.save(name)
            os.replace(name, target)
        finally:
            Path(name).unlink(missing_ok=True)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--file', type=Path, help='Use a local copy downloaded from https://plus.excalidraw.com/excalifont')
    args = parser.parse_args()
    try:
        if args.file:
            with args.file.open('rb') as f:
                data = read_bounded(f)
        else:
            with urllib.request.urlopen(URL, timeout=20) as f:
                if not f.geturl().startswith('https://excalidraw.nyc3.cdn.digitaloceanspaces.com/'):
                    raise ValueError('Unexpected font download destination')
                data = read_bounded(f)
        print(install(data, destination()))
    except ImportError:
        parser.exit(1, 'Install Python fonttools and brotli, then retry. No shell configuration was modified.\n')
    except Exception as exc:
        parser.exit(1, f'Font installation failed: {exc}\n')


if __name__ == '__main__':
    main()
