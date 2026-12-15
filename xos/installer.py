"""Laptop target suggestions and verified Monad policy; no disk writes."""
import hashlib
import json
import os
import re

from .config import ROOT
from .readiness import disk_inventory

SOURCES = ('install.mon', 'XOS/Install.mon', 'XOS/System.mon')


def hashes(root=ROOT):
    return {name: hashlib.sha256((root/name).read_bytes()).hexdigest() for name in SOURCES}


def validate_policy(data):
    if (not isinstance(data, dict) or type(data.get('schema')) is not int or data['schema'] != 1
            or type(data.get('minimum_bytes')) is not int
            or data['minimum_bytes'] < 32*1024**3 or data.get('completion') != 'offer-reboot'
            or data.get('physical_execution') is not False
            or data.get('transports') != ['nvme', 'sata', 'ata', 'mmc']
            or data.get('phases') != ['preflight', 'partition', 'filesystem', 'mount', 'realize-system',
                                    'write-generation-evidence', 'sync-and-unmount', 'ready-to-reboot']):
        raise ValueError('Unsupported installation policy; physical execution is not implemented')
    return data


def configure():
    from .monad import compile_module
    before = hashes()
    data = validate_policy(compile_module('install.mon'))
    if before != hashes():
        raise ValueError('Installation policy changed during compilation')
    encoded = (json.dumps(data, indent=2)+'\n').encode()
    lock = {'schema': 1, 'source_files': before, 'policy_sha256': hashlib.sha256(encoded).hexdigest()}
    for name, content in [('installer.json', encoded),
                          ('installer.lock.json', (json.dumps(lock, indent=2)+'\n').encode())]:
        temporary = ROOT/(name+f'.{os.getpid()}.tmp')
        try:
            temporary.write_bytes(content)
            os.replace(temporary, ROOT/name)
        finally:
            temporary.unlink(missing_ok=True)
    print('XOS / emitted installation policy through Monad')
    return 0


def policy():
    lock = json.loads((ROOT/'installer.lock.json').read_text())
    raw = (ROOT/'installer.json').read_bytes()
    if lock['source_files'] != hashes() or lock['policy_sha256'] != hashlib.sha256(raw).hexdigest():
        raise ValueError('Stale installation policy; run make run ARGS=--configure-installer')
    return validate_policy(json.loads(raw))


def candidates(inventory, declaration=None):
    declaration = policy() if declaration is None else validate_policy(declaration)
    choices = []
    def busy(row):
        return (any(row.get('mountpoints') or []) or row.get('mounted') is True
                or row.get('type') in ('crypt', 'lvm', 'raid0', 'raid1', 'mpath')
                or any(busy(child) for child in row.get('children', [])))
    for row in inventory['disks']:
        if (row.get('type') != 'disk' or row.get('rm') is not False or row.get('ro') is not False
                or row.get('tran') not in declaration['transports'] or type(row.get('size')) is not int
                or row['size'] < declaration['minimum_bytes'] or busy(row) or row.get('mounted') is not False
                or not isinstance(row.get('mountpoints'), list)
                or not re.fullmatch(r'/dev/[A-Za-z0-9_-]+', row.get('path', ''))):
            continue
        choices.append({key: row.get(key) for key in ('path', 'size', 'model', 'tran')})
    choices.sort(key=lambda row: (declaration['transports'].index(row['tran']), row['path']))
    return {'schema': 1, 'kind': 'installation-target-suggestions', 'candidates': choices,
            'recommended': choices[0]['path'] if choices else None, 'selection_required': len(choices) > 1,
            'writes_target': False, 'physical_execution': False,
            'note': 'Review suggestions only. Physical execution awaits a verified laptop installer.'}


def report(as_json=False):
    data = candidates(disk_inventory())
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        print('XOS / LAPTOP TARGETS · read-only suggestions')
        for row in data['candidates']:
            print(f"  {row['path']} · {row['size']//1024**3} GiB · {row['tran']}")
        print(data['note'])
    return 0
