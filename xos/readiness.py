"""Read-only hardware inventory and live media integrity checks. Never writes disks."""
import hashlib
import json
import subprocess

from .backend import state_dir


def disk_inventory():
    result = subprocess.run(['lsblk', '--json', '--bytes', '--output',
                             'NAME,PATH,TYPE,SIZE,MODEL,TRAN,RM,RO,FSTYPE,MOUNTPOINTS'],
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


def verify_iso(state=None):
    state = state_dir() if state is None else state
    # Select native results first, otherwise use the exported container directory.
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
        if actual != expected[0]:
            raise ValueError(f'ISO checksum mismatch: {path}')
        records.append({'path': str(path.resolve()), 'bytes': path.stat().st_size, 'sha256': actual})
    return records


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
