#!/usr/bin/env python3
"""Repair a cumulative Quickshell release without overwriting unknown edits.

Run from outside the live configuration with its instance stopped. The archive
is read, never extracted blindly. No changes are made unless --apply is given.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import sys
import tarfile
import tempfile

INDEX = 'quickshell/docs/recovery-index.json'
MAX_FILE = 32 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024


def hash_bytes(data):
    return hashlib.sha256(data).hexdigest()


def safe(name):
    if not isinstance(name, str):
        raise ValueError('non-string path')
    p = PurePosixPath(name)
    if not p.parts or p.is_absolute() or str(p) != name or '..' in p.parts or '\\' in name or any(x.startswith('.') for x in p.parts) or p.parts[0] in ('caelestia', 'caelestia.tar.gz'):
        raise ValueError(f'unsafe path: {name}')
    return p


def target(root, name):
    path = root
    for part in safe(name).parts:
        path = path / part
        if path.is_symlink():
            raise ValueError(f'symlink in install path: {name}')
        if path != root / name and path.exists() and not path.is_dir():
            raise ValueError(f'non-directory parent: {name}')
    return path


def fingerprint(path):
    if not path.exists():
        return None
    if not path.is_file():
        raise ValueError(f'not a regular file: {path}')
    if path.stat().st_size > MAX_FILE:
        raise ValueError(f'file too large: {path}')
    return [hash_bytes(path.read_bytes()), 0o755 if path.stat().st_mode & 0o111 else 0o644]


def read_bundle(archive):
    with tarfile.open(archive, 'r:gz') as tar:
        members = {}
        total = 0
        for m in tar:
            if m.name in members or not m.isfile() or not m.name.startswith('quickshell/'):
                raise ValueError(f'invalid archive member: {m.name}')
            safe(m.name[len('quickshell/'):])
            total += m.size
            if m.size > MAX_FILE or total > MAX_TOTAL:
                raise ValueError('archive exceeds size limits')
            members[m.name] = m
        if INDEX not in members:
            raise ValueError('not a cumulative recovery archive; incremental cycle deltas are not accepted')
        index = json.load(tar.extractfile(members[INDEX]))
        cycle = index.get('cycle')
        if index.get('schema') != 1 or not isinstance(cycle, str) or not cycle.isdecimal() or len(cycle) < 2:
            raise ValueError('unsupported recovery index')
        records, payloads = {}, {}
        for entry in index['files']:
            name = str(safe(entry['path']))
            member = 'quickshell/' + name
            if name in records or member == INDEX or member not in members:
                raise ValueError(f'duplicate or missing entry: {name}')
            m = members[member]
            data = tar.extractfile(m).read()
            if entry['after'] != [hash_bytes(data), m.mode] or m.mode not in (0o644, 0o755):
                raise ValueError(f'corrupt payload: {name}')
            if not isinstance(entry['known'], list):
                raise ValueError(f'invalid history: {name}')
            records[name], payloads[name] = entry, data
        if set(members) != {INDEX} | {'quickshell/' + n for n in records}:
            raise ValueError('archive contains unindexed files')
    return records, payloads


def plan(root, records):
    changes, conflicts = [], []
    for name, entry in sorted(records.items()):
        try:
            old = fingerprint(target(root, name))
            if old == entry['after']:
                continue
            if old is None or old in entry['known']:
                changes.append((name, old))
            else:
                conflicts.append(f'{name}: unrecognized local contents or executable mode')
        except (OSError, ValueError) as error:
            conflicts.append(f'{name}: {error}')
    return changes, conflicts


def apply(root, records, payloads, changes):
    # A backup lives outside the watched configuration. The user must stop
    # Quickshell first: per-file atomicity is not a whole-tree transaction.
    backup = Path(tempfile.mkdtemp(prefix='quickshell-recovery-', dir=root.parent))
    print(f'Backup: {backup}', flush=True)
    completed = []
    try:
        for name, old in changes:
            path = target(root, name)
            if fingerprint(path) != old:
                raise ValueError(f'concurrent change: {name}')
            if old is not None:
                saved = backup / name
                saved.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, saved)
            path.parent.mkdir(parents=True, exist_ok=True)
            fd, tmp = tempfile.mkstemp(prefix='.release-', dir=path.parent)
            try:
                with os.fdopen(fd, 'wb') as stream:
                    stream.write(payloads[name])
                    os.fchmod(stream.fileno(), records[name]['after'][1])
                    stream.flush()
                    os.fsync(stream.fileno())
                os.replace(tmp, path)
            finally:
                if os.path.exists(tmp):
                    os.unlink(tmp)
            completed.append((name, old))
    finally:
        (backup / 'install-log.json').write_text(json.dumps({'completed': completed}, indent=2) + '\n')
    return backup


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--root', type=Path, default=Path(os.environ.get('XDG_CONFIG_HOME') or Path.home() / '.config') / 'quickshell')
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    try:
        root = args.root.absolute()
        if root.is_symlink() or not root.is_dir() or not (root / 'shell.qml').is_file():
            raise ValueError('root must be an existing top-level Quickshell configuration, not a symlink')
        records, payloads = read_bundle(args.archive)
        changes, conflicts = plan(root, records)
        print(f'Root: {root.resolve()}')
        for name, old in changes:
            print(f'{"RESTORE" if old is None else "UPDATE ":7} {name}')
        for conflict in conflicts:
            print(f'CONFLICT {conflict}', file=sys.stderr)
        print(f'{len(records)} indexed files; {len(changes)} changes; {len(conflicts)} conflicts')
        if conflicts:
            print('No files changed. Resolve conflicts before applying.', file=sys.stderr)
            return 1
        if args.apply and changes:
            apply(root, records, payloads, changes)
            remaining, conflicts = plan(root, records)
            if remaining or conflicts:
                raise ValueError('post-install verification failed')
            print('Recovery verified. Run make check and make verify-stack before starting Quickshell.')
        elif not args.apply:
            print('Dry run only. Stop the shell, then repeat with --apply.')
        return 0
    except (OSError, ValueError, KeyError, TypeError, tarfile.TarError) as error:
        print(f'FAIL {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
