#!/usr/bin/env python3
"""Generate and verify a deterministic incremental Quickshell release.

A frozen baseline defines the actual before state; the previous inventory
defines the expected historical state. Unchanged missing or drifted paths
remain visible in the cumulative inventory. No deletion is representable by
the existing overlay archive protocol.
"""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
STACK = 'docs/release-stack.json'
MAX_FILE = 32 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024
MODES = (0o644, 0o755)


def cycle_id(value):
    if not isinstance(value, str) or not re.fullmatch(r'[0-9]{2,}', value):
        raise ValueError(f'invalid cycle identifier: {value!r}')
    return value


def manifest_name(cycle):
    return f'docs/cycle-{cycle_id(cycle)}-manifest.json'


def excluded(name):
    return any(part.startswith('.') or part == '__pycache__'
               for part in name.parts) or name.parts[0] in ('caelestia', 'caelestia.tar.gz')


def safe_path(name):
    if not isinstance(name, str):
        raise ValueError('non-string release path')
    path = PurePosixPath(name)
    if (not path.parts or path.is_absolute() or str(path) != name
            or '..' in path.parts or '\\' in name or '\x00' in name
            or excluded(path)):
        raise ValueError(f'unsafe release path: {name!r}')
    return path


def sha(data):
    return hashlib.sha256(data).hexdigest()


def json_bytes(value):
    return (json.dumps(value, indent=2) + '\n').encode('utf-8')


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f'duplicate JSON key: {key}')
        result[key] = value
    return result


def parse_json(data):
    return json.loads(data, object_pairs_hook=unique_object)


def checked_path(root, name):
    path = root
    for part in safe_path(name).parts:
        path = path / part
        if path.is_symlink():
            raise ValueError(f'symlink in release path: {name}')
    return path


def payload(root, name):
    path = checked_path(root, name)
    metadata = path.stat()
    if not stat.S_ISREG(metadata.st_mode) or metadata.st_size > MAX_FILE:
        raise ValueError(f'nonregular or oversized release file: {name}')
    data = path.read_bytes()
    if len(data) > MAX_FILE:
        raise ValueError(f'oversized release file: {name}')
    return data, 0o755 if metadata.st_mode & 0o111 else 0o644


def fingerprint(content):
    data, mode = content
    return sha(data), mode


def scan(root):
    """Fingerprint active regular files only, never follow symlinks."""
    if root.is_symlink() or not root.is_dir():
        raise ValueError(f'expected a real directory: {root}')
    result = {}
    for directory, dirs, files in os.walk(root, followlinks=False):
        folder = Path(directory)
        dirs[:] = sorted(d for d in dirs
                         if not excluded((folder / d).relative_to(root)))
        for d in dirs:
            if (folder / d).is_symlink():
                raise ValueError(f'symlink in release tree: {folder / d}')
        for filename in sorted(files):
            relative = (folder / filename).relative_to(root)
            if excluded(relative):
                continue
            name = relative.as_posix()
            result[name] = fingerprint(payload(root, name))
    return result


def valid_fingerprint(digest, mode, *, optional=False):
    if optional and digest is None and mode is None:
        return None
    if (not isinstance(digest, str) or not re.fullmatch(r'[0-9a-f]{64}', digest)
            or type(mode) is not int or mode not in MODES):
        raise ValueError(f'invalid fingerprint: {digest!r}, {mode!r}')
    return digest, mode


def inventory_records(inventory):
    cycle = cycle_id(inventory['cycle'])
    records = {}
    for item in inventory['files']:
        name = str(safe_path(item['path']))
        if name in records or name == STACK or name == manifest_name(cycle):
            raise ValueError(f'duplicate or self-referential inventory path: {name}')
        if int(cycle_id(item['introduced'])) > int(cycle):
            raise ValueError(f'future introduction cycle: {name}')
        valid_fingerprint(item['sha256'], item['mode'])
        records[name] = item
    inventory_retired(inventory, records)
    return records


def inventory_retired(inventory, active=None):
    """Return audit-only retired paths; they never encode archive deletions."""
    cycle = cycle_id(inventory['cycle'])
    active = set(active or ())
    items = inventory.get('retired', [])
    if not isinstance(items, list):
        raise ValueError('retired inventory must be a list')
    records = {}
    for item in items:
        name = str(safe_path(item['path']))
        if (name in active or name in records or name == STACK
                or name == manifest_name(cycle)):
            raise ValueError(f'duplicate or self-referential retired path: {name}')
        if int(cycle_id(item['introduced'])) > int(cycle):
            raise ValueError(f'future retired-path introduction cycle: {name}')
        valid_fingerprint(item['sha256'], item['mode'])
        if not isinstance(item.get('reason'), str) or not item['reason'].strip():
            raise ValueError(f'retired path needs a reason: {name}')
        records[name] = item
    return records


def manifest_records(manifest):
    cycle = cycle_id(manifest['cycle'])
    records = {}
    for item in manifest['files']:
        name = str(safe_path(item['path']))
        if name in records or name == manifest_name(cycle):
            raise ValueError(f'duplicate or self-referential manifest path: {name}')
        before = valid_fingerprint(item['before'], item['before_mode'], optional=True)
        after = valid_fingerprint(item['after'], item['after_mode'])
        if before == after:
            raise ValueError(f'unchanged manifest entry: {name}')
        records[name] = before, after
    if STACK not in records:
        raise ValueError('manifest must include cumulative inventory')
    return records


def changes(before, after, ignored=()):
    return sorted(name for name in set(before) | set(after)
                  if name not in ignored and before.get(name) != after.get(name))


def make_entry(name, before, after):
    if after is None:
        raise ValueError(f'overlay protocol cannot remove: {name}')
    return {'path': name, 'before': before[0] if before else None,
            'after': after[0], 'before_mode': before[1] if before else None,
            'after_mode': after[1]}


def generate(root, baseline, cycle, recovery_baseline=None, *,
             adopt_local=False, retire=()):
    """Return inventory, manifest and warnings; never modify any input."""
    cycle = cycle_id(cycle)
    own_manifest = manifest_name(cycle)
    previous = parse_json(payload(baseline, STACK)[0])
    records = inventory_records(previous)
    previous_retired = inventory_retired(previous, records)
    if int(cycle) != int(previous['cycle']) + 1:
        raise ValueError(f'cycle {cycle} must follow {previous["cycle"]}')
    base, live = scan(baseline), scan(root)
    before = scan(recovery_baseline) if recovery_baseline is not None else base
    if before.get(STACK) != base.get(STACK):
        raise ValueError('recovery baseline has a different prior inventory')
    if own_manifest in before or own_manifest in base:
        raise ValueError('new manifest already exists in baseline')
    retirement_reasons = {}
    for path, reason in retire:
        name = str(safe_path(path))
        if name in retirement_reasons:
            raise ValueError(f'duplicate retirement request: {name}')
        if name not in records:
            raise ValueError(f'cannot retire a path absent from active inventory: {name}')
        if not isinstance(reason, str) or not reason.strip():
            raise ValueError(f'retired path needs a reason: {name}')
        if name in base or name in live:
            raise ValueError(f'cannot retire a path present in baseline or live tree: {name}')
        retirement_reasons[name] = reason.strip()
    for name in previous_retired:
        if name in base or name in live:
            raise ValueError(f'retired inventory path is present: {name}')
    ignored = (STACK, own_manifest)
    recovered = changes(before, base, ignored)
    changed = changes(base, live, ignored)
    delta = changes(before, live, ignored)
    if any(name not in live for name in delta):
        raise ValueError('overlay protocol cannot remove: ' +
                         ', '.join(name for name in delta if name not in live))
    # The recovery snapshot must represent repairs, not arbitrary changes.
    for name in recovered:
        record = records.get(name)
        expected = (record['sha256'], record['mode']) if record else None
        if expected != base.get(name):
            if not (record is None and re.fullmatch(r'docs/cycle-[0-9]+-manifest\.json', name)
                    and name in base and name not in before):
                raise ValueError(f'recovery does not match prior inventory: {name}')
    warnings = []
    updated = dict(records)
    retired = dict(previous_retired)
    for name, reason in retirement_reasons.items():
        retired[name] = {**records[name], 'reason': reason}
        del updated[name]
    if adopt_local:
        for name, existing in records.items():
            if name in retirement_reasons or name not in live:
                continue
            digest, mode = live[name]
            updated[name] = {**existing, 'sha256': digest, 'mode': mode}
    for name in sorted(set(changed) | set(recovered)):
        if name not in live:
            raise ValueError(f'overlay protocol cannot remove: {name}')
        existing = records.get(name)
        if existing and name in changed:
            expected = existing['sha256'], existing['mode']
            if base.get(name) != expected and not adopt_local:
                warnings.append(f'changed path had inherited drift: {name}')
        # Later manifests have historically been excluded from the inventory.
        # Preserve that convention for a recovered old manifest.
        if existing is None and re.fullmatch(r'docs/cycle-[0-9]+-manifest\.json', name):
            continue
        digest, mode = live[name]
        updated[name] = {'path': name,
                         'introduced': existing['introduced'] if existing else cycle,
                         'sha256': digest, 'mode': mode}
    inventory = {'cycle': cycle, 'files': [updated[name] for name in sorted(updated)]}
    if retired:
        inventory['retired'] = [retired[name] for name in sorted(retired)]
    for name, record in sorted(updated.items()):
        expected = record['sha256'], record['mode']
        if live.get(name) != expected:
            status = 'missing' if name not in live else 'drifted'
            warnings.append(f'inherited {status} inventory path: {name}')
    new_stack = sha(json_bytes(inventory)), 0o644
    if live.get(STACK) not in (base.get(STACK), new_stack):
        raise ValueError('live inventory differs from both baseline and generated inventory')
    after = dict(live, **{STACK: new_stack})
    manifest = {'cycle': cycle, 'files': [
        make_entry(name, before.get(name), after[name])
        for name in sorted(set(delta) | {STACK})]}
    manifest_records(manifest)
    if own_manifest in live and live[own_manifest] != (sha(json_bytes(manifest)), 0o644):
        raise ValueError('live manifest differs from generated manifest')
    return inventory, manifest, warnings


def atomic_write(path, data):
    fd, temp = tempfile.mkstemp(prefix='.release-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
            os.fchmod(stream.fileno(), 0o644)
        os.replace(temp, path)
    finally:
        if os.path.exists(temp):
            os.unlink(temp)


def verify_archive(archive, baseline=None, root=None):
    """Read and validate archive bytes independently of the writer.

    Optional baseline checks before fingerprints. Providing both trees also
    proves exact delta membership, so an omitted changed file cannot pass.
    """
    members = {}
    total = 0
    end = 0
    with gzip.open(archive, 'rb') as stream, tarfile.open(fileobj=stream, mode='r:') as tar:
        for member in tar:
            if member.type != tarfile.REGTYPE or not member.name.startswith('quickshell/'):
                raise ValueError(f'nonregular or outside archive member: {member.name}')
            name = str(safe_path(member.name[len('quickshell/'):]))
            if name in members:
                raise ValueError(f'duplicate archive member: {name}')
            total += member.size
            if member.size > MAX_FILE or total > MAX_TOTAL:
                raise ValueError('archive exceeds size limits')
            if (member.mode not in MODES or member.uid or member.gid or member.mtime
                    or member.uname or member.gname or member.pax_headers
                    or member.offset != end or member.offset_data != end + tarfile.BLOCKSIZE):
                raise ValueError(f'noncanonical archive metadata: {name}')
            data = tar.extractfile(member).read()
            if len(data) != member.size:
                raise ValueError(f'truncated archive member: {name}')
            members[name] = data, member.mode
            end = member.offset_data + member.size
            end += -end % tarfile.BLOCKSIZE
        # Consume the entire gzip stream (including its checksum and footer).
        # USTAR has two zero end blocks and padding to the next record boundary.
        padding = 2 * tarfile.BLOCKSIZE
        padding += -(end + padding) % tarfile.RECORDSIZE
        stream.seek(end)
        if stream.read(padding + 1) != bytes(padding):
            raise ValueError('noncanonical archive end padding')
    if list(members) != sorted(members):
        raise ValueError('archive members are not in canonical order')
    if STACK not in members:
        raise ValueError('archive is missing cumulative inventory')
    inventory = parse_json(members[STACK][0])
    indexed = inventory_records(inventory)
    retired = inventory_retired(inventory, indexed)
    own_manifest = manifest_name(inventory['cycle'])
    if own_manifest not in members or members[own_manifest][1] != 0o644:
        raise ValueError('archive is missing canonical cycle manifest')
    manifest = parse_json(members[own_manifest][0])
    if manifest['cycle'] != inventory['cycle']:
        raise ValueError('manifest and inventory cycle mismatch')
    records = manifest_records(manifest)
    if set(members) != set(records) | {own_manifest}:
        raise ValueError('archive members do not match manifest')
    for name, (_, after) in records.items():
        if fingerprint(members[name]) != after:
            raise ValueError(f'archive after fingerprint differs: {name}')
        if name == STACK:
            continue
        item = indexed.get(name)
        if item is None and re.fullmatch(r'docs/cycle-[0-9]+-manifest\.json', name):
            continue
        if item is None or (item['sha256'], item['mode']) != after:
            raise ValueError(f'cumulative inventory disagrees with manifest: {name}')
    if root is not None:
        for name, content in members.items():
            if fingerprint(payload(root, name)) != fingerprint(content):
                raise ValueError(f'archive differs from live tree: {name}')
        for name in retired:
            if checked_path(root, name).exists():
                raise ValueError(f'retired inventory path is present: {name}')
    if baseline is not None:
        before = scan(baseline)
        if any(name in before for name in retired):
            raise ValueError('archive retires a path present in its baseline')
        for name, (expected, _) in records.items():
            if before.get(name) != expected:
                raise ValueError(f'archive before fingerprint differs: {name}')
        if own_manifest in before:
            raise ValueError('manifest already existed in baseline')
        if root is not None:
            expected_names = set(changes(before, scan(root), (own_manifest,)))
            if set(records) != expected_names:
                raise ValueError('manifest omits or adds baseline-to-live changes')
        previous = parse_json(payload(baseline, STACK)[0])
        old = inventory_records(previous)
        old_retired = inventory_retired(previous, old)
        if int(inventory['cycle']) != int(previous['cycle']) + 1:
            raise ValueError('archive does not follow baseline inventory cycle')
        for name, item in old.items():
            if name in indexed:
                if indexed[name]['introduced'] != item['introduced']:
                    raise ValueError(f'cumulative inventory lost history: {name}')
                if name not in records and indexed[name] != item:
                    actual = before.get(name)
                    expected = indexed[name]['sha256'], indexed[name]['mode']
                    if STACK not in records or actual != expected:
                        raise ValueError(f'inventory changed without manifest entry: {name}')
            elif name in retired:
                if any(retired[name][field] != item[field]
                       for field in ('introduced', 'sha256', 'mode')):
                    raise ValueError(f'retired inventory lost history: {name}')
            else:
                raise ValueError(f'cumulative inventory lost history: {name}')
        for name, item in old_retired.items():
            if name in indexed:
                if (indexed[name]['introduced'] != item['introduced']
                        or name not in records or before.get(name) is not None):
                    raise ValueError(f'restored retired path lacks a valid delta: {name}')
            elif name not in retired or retired[name] != item:
                raise ValueError(f'retired inventory lost history: {name}')
        for name, item in retired.items():
            if name in old:
                prior = old[name]
                if any(item[field] != prior[field]
                       for field in ('introduced', 'sha256', 'mode')):
                    raise ValueError(f'retirement changed historical fingerprint: {name}')
            elif name in old_retired:
                if item != old_retired[name]:
                    raise ValueError(f'retired inventory changed without a delta: {name}')
            else:
                raise ValueError(f'unjustified retired inventory entry: {name}')
        for name in set(indexed) - set(old):
            if name in old_retired:
                if (name not in records
                        or indexed[name]['introduced'] != old_retired[name]['introduced']):
                    raise ValueError(f'restored retired path lacks a valid delta: {name}')
            elif name not in records or indexed[name]['introduced'] != inventory['cycle']:
                raise ValueError(f'unjustified new inventory entry: {name}')
    return len(records)


def pack(root, cycle, destination):
    """Write a reproducible archive only after validating all live payloads."""
    own_manifest = manifest_name(cycle)
    manifest_data = payload(root, own_manifest)
    manifest = parse_json(manifest_data[0])
    if manifest['cycle'] != cycle:
        raise ValueError('requested cycle does not match manifest')
    records = manifest_records(manifest)
    contents = {own_manifest: manifest_data}
    for name, (_, after) in records.items():
        content = payload(root, name)
        if fingerprint(content) != after:
            raise ValueError(f'live after fingerprint differs: {name}')
        contents[name] = content
    if destination.resolve().is_relative_to(root.resolve()):
        raise ValueError('archive destination must be outside the active tree')
    fd, temporary = tempfile.mkstemp(prefix='.release-', dir=destination.parent)
    try:
        with os.fdopen(fd, 'wb') as raw:
            with gzip.GzipFile(filename='', mode='wb', fileobj=raw, mtime=0) as gz:
                with tarfile.open(fileobj=gz, mode='w', format=tarfile.USTAR_FORMAT) as tar:
                    for name, (data, mode) in sorted(contents.items()):
                        info = tarfile.TarInfo('quickshell/' + name)
                        info.size, info.mode = len(data), mode
                        info.uid = info.gid = info.mtime = 0
                        tar.addfile(info, io.BytesIO(data))
        verify_archive(Path(temporary), root=root)
        os.chmod(temporary, 0o644)
        os.replace(temporary, destination)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)
    return sha(destination.read_bytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    gen = commands.add_parser('generate', help='derive release metadata; dry run by default')
    gen.add_argument('--root', type=Path, default=ROOT)
    gen.add_argument('--baseline', type=Path, required=True)
    gen.add_argument('--recovery-baseline', type=Path)
    gen.add_argument('--cycle', required=True)
    gen.add_argument('--adopt-local', action='store_true',
                     help='record current fingerprints for inherited local drift')
    gen.add_argument('--retire', action='append', default=[], metavar='PATH=REASON',
                     help='classify an already-absent historical path as retired')
    gen.add_argument('--write', action='store_true')
    pkg = commands.add_parser('pack', help='pack generated metadata and exact payloads')
    pkg.add_argument('--root', type=Path, default=ROOT)
    pkg.add_argument('--cycle', required=True)
    pkg.add_argument('--output', type=Path, required=True)
    verify = commands.add_parser('verify', help='independently verify an archive')
    verify.add_argument('--archive', type=Path, required=True)
    verify.add_argument('--baseline', type=Path)
    verify.add_argument('--root', type=Path)
    args = parser.parse_args()
    try:
        if args.command == 'generate':
            retire = []
            for value in args.retire:
                path, separator, reason = value.partition('=')
                if not separator:
                    raise ValueError('--retire requires PATH=REASON')
                retire.append((path, reason))
            inventory, manifest, warnings = generate(
                args.root, args.baseline, args.cycle, args.recovery_baseline,
                adopt_local=args.adopt_local, retire=retire)
            for warning in warnings:
                print(f'WARN {warning}', file=sys.stderr)
            for item in manifest['files']:
                print(f'{"ADD" if item["before"] is None else "UPDATE"} {item["path"]}')
            if args.write:
                atomic_write(checked_path(args.root, STACK), json_bytes(inventory))
                atomic_write(checked_path(args.root, manifest_name(args.cycle)), json_bytes(manifest))
            print(f'Cycle {args.cycle}: {len(manifest["files"])} delta paths; '
                  f'{len(inventory["files"]) + len(inventory.get("retired", []))} inventory paths; '
                  f'{len(warnings)} warnings; '
                  f'{"metadata written" if args.write else "dry run"}')
        elif args.command == 'pack':
            print(f'{args.output}: {pack(args.root, args.cycle, args.output)}')
        else:
            print(f'{args.archive}: {verify_archive(args.archive, args.baseline, args.root)} paths verified')
        return 0
    except (OSError, EOFError, ValueError, KeyError, TypeError, tarfile.TarError) as exc:
        print(f'FAIL {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
