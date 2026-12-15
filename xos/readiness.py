"""Read-only hardware inventory and live media integrity checks. Never writes disks."""
import hashlib
import json
import os
import re
import tempfile
import time
from pathlib import Path
import subprocess

from .backend import state_dir


def disk_inventory():
    result = subprocess.run(['lsblk', '--json', '--bytes', '--output',
                             'NAME,PATH,TYPE,SIZE,MODEL,TRAN,RM,RO,FSTYPE,MOUNTPOINTS,MAJ:MIN,PTTYPE'],
                            capture_output=True, text=True, timeout=15)
    if result.returncode:
        raise ValueError('lsblk inventory failed: ' + result.stderr)
    def mounted(node):
        return any(node.get('mountpoints') or []) or any(mounted(c) for c in node.get('children', []))
    disks = []
    for node in json.loads(result.stdout)['blockdevices']:
        if node.get('type') == 'disk':
            disks.append({**node, 'mounted': mounted(node)})
    return {'schema': 1, 'writes': False, 'disks': disks}


def release_record(state, profile):
    if not re.fullmatch(r'[a-z][a-z0-9-]{0,31}', profile):
        raise ValueError(f'Invalid release profile: {profile!r}')
    target = state / 'releases' / (profile + '.json')
    try:
        record = json.loads(target.read_text())
        image = Path(record['path']).resolve(strict=True)
        if (record.get('schema') != 1 or record['profile'] != profile
                or not re.fullmatch(r'[0-9a-f]{64}', record['sha256'])
                or image.suffix != '.iso' or not image.is_file()
                or not (image.is_relative_to(state.resolve()) or image.is_relative_to('/nix/store'))
                or image.stat().st_size != record['bytes']):
            raise ValueError('invalid release metadata or image size/checksum')
    except (OSError, KeyError, TypeError, ValueError) as error:
        raise ValueError(f'No valid ISO release for {profile}; run make iso PROFILE={profile}: {error}') from error
    return target, record, image


def verify_iso(state=None, profile=None):
    # The public workflow selects a locked profile. Explicit state without a
    # profile retains the low-level legacy inventory API for existing callers.
    if state is None:
        from .backend import selected_manifest
        state = state_dir()
        profile = profile or selected_manifest()['profile']
    if profile is not None:
        _, record, image = release_record(state, profile)
        paths = [image]
    else:
        record = None
        paths = sorted((state/'result-iso'/'iso').glob('*.iso'))
        if not paths:
            paths = sorted((state/'images').glob('*.iso'))
    if not paths:
        raise ValueError('No built ISO found; run make iso')
    records = []
    for path in paths:
        checksum = state / (path.name + '.sha256')
        expected = checksum.read_text().split() if checksum.is_file() else []
        if len(expected) != 2 or expected[1] != path.name:
            raise ValueError(f'Invalid or missing checksum: {checksum}')
        with path.open('rb') as stream:
            actual = hashlib.file_digest(stream, 'sha256').hexdigest()
        if actual != expected[0] or (record is not None and actual != record['sha256']):
            raise ValueError(f'ISO checksum mismatch: {path}')
        records.append({'path': str(path.resolve()), 'bytes': path.stat().st_size, 'sha256': actual})
    return records


def record_boot(state, profile, digest, firmware, code, elapsed):
    if firmware not in {'bios', 'uefi'}:
        raise ValueError('Unknown firmware mode')
    target, record, _ = release_record(state, profile)
    if verify_iso(state, profile)[0]['sha256'] != digest:
        raise ValueError('Release changed during boot; refusing to attach evidence')
    evidence = record.get('verification', {})
    if not isinstance(evidence, dict):
        evidence = {}
    evidence[firmware] = {'sha256': digest, 'exit_code': code,
                          'readiness': code == 0, 'wall_seconds': round(elapsed, 6),
                          'finished_unix_ns': time.time_ns(), 'scope': 'diskless service readiness'}
    record['verification'] = evidence
    # Preserve the old website field for successful BIOS checks only.
    if firmware == 'bios':
        record['boot_seconds'] = elapsed if code == 0 else None
    with tempfile.NamedTemporaryFile(mode='w', dir=target.parent, delete=False) as stream:
        temporary = Path(stream.name)
        json.dump(record, stream, indent=2)
        stream.write('\n')
    try:
        os.replace(temporary, target)
    finally:
        temporary.unlink(missing_ok=True)


def print_readiness(action, as_json=False):
    if action == 'disks':
        data = disk_inventory()
        if as_json:
            print(json.dumps(data, indent=2))
        else:
            print('XOS / DISK INVENTORY · READ ONLY · no disk selected')
            for disk in data['disks']:
                print(f"  {disk['path']} · {disk.get('size', '?')} bytes · {'MOUNTED' if disk['mounted'] else 'unmounted (not verified safe)'}")
    else:
        data = verify_iso()
        if as_json:
            print(json.dumps({'schema': 1, 'images': data}, indent=2))
        else:
            print('XOS / VERIFIED IMAGE CHECKSUMS · not a boot certification')
            for image in data:
                print(f"  {image['sha256']}  {image['path']}")
    return 0
