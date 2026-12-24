#!/usr/bin/env python3
"""Verify or rebuild a strict incremental release, without touching live files.

A manifest is generated against the exact previous release. A missing or
locally modified file is a conflict, not a reason to overwrite it blindly.
"""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import sys
import re
import tarfile

ROOT = Path(__file__).resolve().parent.parent


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() and not path.is_symlink() else None


def safe_path(name):
    path = PurePosixPath(name)
    if not path.parts or path.is_absolute() or '..' in path.parts or str(path) != name or '\\' in name or path.parts[0] in ('caelestia', 'caelestia.tar.gz'):
        raise ValueError(f'unsafe release path: {name}')
    return path


def release_manifest_name(manifest):
    cycle = manifest['cycle']
    if not isinstance(cycle, str) or not re.fullmatch(r'[0-9]{2,}', cycle):
        raise ValueError('invalid cycle identifier')
    return f'docs/cycle-{cycle}-manifest.json'


def checked_path(root, name):
    relative = safe_path(name)
    path = root
    for part in relative.parts:
        path = path / part
        if path.is_symlink():
            raise ValueError(f'symlink in release path: {name}')
    return path


def mode(path):
    return 0o755 if path.stat().st_mode & 0o111 else 0o644


def verify(root, manifest, stage):
    failures = []
    seen = {release_manifest_name(manifest)}
    for entry in manifest['files']:
        name = entry['path']
        if name in seen:
            raise ValueError(f'duplicate or self-referential release path: {name}')
        seen.add(name)
        path = checked_path(root, name)
        expected = entry[stage]
        actual = digest(path)
        if actual != expected or (expected is None and path.exists()):
            failures.append(f'{name}: expected {expected or "absent"}, got {actual or "absent/nonregular"}')
        elif actual is not None and entry.get(stage + '_mode') is not None:
            if mode(path) != entry[stage + '_mode']:
                failures.append(f'{name}: executable mode differs')
    return failures


def pack(root, manifest, destination):
    conflicts = verify(root, manifest, 'after')
    if conflicts:
        raise ValueError('\n'.join(conflicts))
    # Explicit order, modes, owners, timestamps and empty gzip filename.
    names = sorted([e['path'] for e in manifest['files']] + [release_manifest_name(manifest)])
    if len(set(names)) != len(names):
        raise ValueError('duplicate release path')
    with destination.open('wb') as raw, gzip.GzipFile(filename='', mode='wb', fileobj=raw, mtime=0) as gz, tarfile.open(fileobj=gz, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for name in names:
            path = checked_path(root, name)
            payload = path.read_bytes()
            info = tarfile.TarInfo('quickshell/' + name)
            info.size = len(payload)
            info.mode = mode(path)
            info.uid = info.gid = info.mtime = 0
            tar.addfile(info, io.BytesIO(payload))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--manifest', type=Path, help='defaults to the selected root release inventory')
    parser.add_argument('--stage', choices=('before', 'after'), default='after')
    parser.add_argument('--pack', type=Path)
    args = parser.parse_args()
    try:
        inventory = json.loads((args.root / "docs/release-stack.json").read_text()) if args.manifest is None else None
        manifest_path = args.manifest or (args.root / release_manifest_name(inventory))
        manifest = json.loads(manifest_path.read_text())
        failures = verify(args.root, manifest, args.stage)
        if failures:
            print('\n'.join(failures), file=sys.stderr)
            return 1
        print(f'Cycle {manifest["cycle"]} / {args.stage}: {len(manifest["files"])} paths verified')
        if args.pack:
            if args.stage != 'after':
                raise ValueError('packing requires --stage after')
            pack(args.root, manifest, args.pack)
            print(f'{args.pack}: {digest(args.pack)}')
        return 0
    except (OSError, ValueError, KeyError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
