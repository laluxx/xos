#!/usr/bin/env python3
"""List executable names on PATH, without invoking them or scanning recursively."""
import json
import os


def names(path, limit=4096):
    found = set()
    for directory in dict.fromkeys(path.split(os.pathsep)):
        # Ignore relative/empty PATH entries; commands run from home.
        if not os.path.isabs(directory): continue
        try:
            with os.scandir(directory) as entries:
                for item in entries:
                    if len(found) >= limit: break
                    if not item.name or len(item.name) > 128 or any(ord(c) < 32 for c in item.name): continue
                    try:
                        if item.is_file() and os.access(item.path, os.X_OK): found.add(item.name)
                    except OSError: pass
        except OSError: pass
        if len(found) >= limit: break
    return sorted(found)


if __name__ == '__main__':
    print(json.dumps(names(os.environ.get('PATH', '')), ensure_ascii=True))
