#!/usr/bin/env python3
"""Read-only, bounded directory snapshots for the island. Paths are data, never shell code."""
import argparse
import heapq
import json
import os
import stat
from pathlib import Path

LIMIT = 1500


def directory(path, hidden=False, query='', limit=LIMIT, sort='name'):
    """Return a stable, folders-first snapshot; memory O(limit), even for huge folders."""
    limit = max(1, min(LIMIT, limit))
    folder = Path(path or '~').expanduser().resolve(strict=True)
    if not folder.is_dir():
        raise ValueError('Not a directory')
    if sort not in ('name', 'modified', 'size'):
        raise ValueError('Unknown sort order')
    query = query.casefold()
    count = 0

    def entries():
        nonlocal count
        with os.scandir(folder) as scan:
            for entry in scan:
                if (not hidden and entry.name.startswith('.')) or query not in entry.name.casefold():
                    continue
                try:
                    is_dir = entry.is_dir()
                    is_file = entry.is_file()
                except OSError:
                    continue
                # Do not hand sockets, device nodes or FIFOs to external applications.
                if not (is_dir or is_file):
                    continue
                try:
                    info = entry.stat(follow_symlinks=False)
                except OSError:
                    continue
                count += 1
                operation_identity = [str(n) for n in (info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns)]
                identity = operation_identity if stat.S_ISREG(info.st_mode) else None
                order = -info.st_mtime_ns if sort == 'modified' else -info.st_size if sort == 'size' and not is_dir else 0
                yield (not is_dir, order, entry.name.casefold(), entry.name, is_dir, entry.is_symlink(), info.st_size, int(info.st_mtime), identity, operation_identity)

    rows = heapq.nsmallest(limit, entries())
    return {'ok': True, 'path': str(folder), 'parent': str(folder.parent), 'home': str(Path.home()),
            'count': count, 'entries': [{'name': name, 'path': str(folder / name), 'directory': is_dir,
                                         'symlink': link, 'size': size, 'modified': modified, 'identity': identity, 'operationIdentity': operation_identity} for _, _, _, name, is_dir, link, size, modified, identity, operation_identity in rows]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path')
    parser.add_argument('--hidden', action='store_true')
    parser.add_argument('--query', default='')
    parser.add_argument('--sort', choices=['name', 'modified', 'size'], default='name')
    args = parser.parse_args()
    try:
        result = directory(args.path, args.hidden, args.query, sort=args.sort)
    except (OSError, ValueError, RuntimeError) as exc:
        result = {'ok': False, 'message': str(exc)}
    print(json.dumps(result, ensure_ascii=True))


if __name__ == '__main__':
    main()
