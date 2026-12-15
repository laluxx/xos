#!/usr/bin/env python3
"""Load shipped cycle notes, never execute Markdown or read arbitrary paths."""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1] / 'docs'
MAX_NOTE = 65536


def versions(folder=ROOT):
    rows = []
    for path in folder.glob('CYCLE-*.md'):
        match = re.fullmatch(r'CYCLE-(\d{2,})\.md', path.name)
        if not match or path.is_symlink() or not path.is_file():
            continue
        with path.open(encoding='utf-8', errors='replace') as stream:
            text = stream.read(MAX_NOTE + 1)
        rows.append({'cycle': int(match[1]), 'title': text.split('\n', 1)[0].lstrip('# ').strip(),
                     'markdown': text[:MAX_NOTE], 'truncated': len(text) > MAX_NOTE})
    return sorted(rows, key=lambda row: row['cycle'], reverse=True)[:200]


if __name__ == '__main__':
    print(json.dumps(versions(), ensure_ascii=True))
