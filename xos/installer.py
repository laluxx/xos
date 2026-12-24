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


PHASES = ('preflight', 'partition', 'filesystem', 'mount', 'realize-system',
          'write-generation-evidence', 'sync-and-unmount', 'ready-to-reboot')
FINISH = ('online', 'download', 'activate', 'restart')


def _rows(data, key, fields):
    """A nonempty list of records with exactly these typed fields."""
    rows = data.get(key)
    if (not isinstance(rows, list) or not rows or any(
            not isinstance(row, dict) or set(row) != set(fields)
            or any(type(row[name]) is not kind for name, kind in fields.items()) for row in rows)):
        raise ValueError(f'Unsupported installation policy: {key}')
    return rows


def _require(condition, message):
    if not condition:
        raise ValueError('Unsupported installation policy: ' + message)


def validate_policy(data):
    _require(isinstance(data, dict) and type(data.get('schema')) is int and data['schema'] == 3, 'schema')
    _require(type(data.get('minimum_bytes')) is int and data['minimum_bytes'] >= 32*1024**3, 'minimum disk size')
    _require(data.get('completion') == 'offer-reboot', 'completion must stay an offer')
    _require(type(data.get('physical_execution')) is bool, 'physical execution')
    _require(data.get('transports') == ['nvme', 'sata', 'ata', 'mmc'], 'transports')
    # These values reach sfdisk, mkfs and mount arguments: accept known shapes only.
    layout = _rows(data, 'layout', {'label': str, 'filesystem': str, 'mount': str, 'gib': int})
    _require([(row['filesystem'], row['mount']) for row in layout] == [('vfat', '/boot'), ('ext4', '/')],
             'layout must be a vfat /boot followed by an ext4 /')
    _require(all(re.fullmatch(r'[A-Z][A-Z0-9_]{0,10}', row['label']) for row in layout)
             and len({row['label'] for row in layout}) == len(layout), 'partition labels')
    _require(1 <= layout[0]['gib'] <= 8 and layout[1]['gib'] == 0, 'partition sizes')
    account = data.get('account')
    _require(isinstance(account, dict) and set(account) == {'name', 'minimum_password'}
             and re.fullmatch(r'[a-z][a-z0-9_-]{0,30}', str(account['name'])) and account['name'] != 'root'
             and type(account['minimum_password']) is int and 1 <= account['minimum_password'] <= 64, 'account')
    for key, names in (('phases', PHASES), ('finish', FINISH)):
        rows = _rows(data, key, {'id': str, 'title': str, 'weight': int})
        _require(tuple(row['id'] for row in rows) == names and all(row['weight'] > 0 for row in rows)
                 and sum(row['weight'] for row in rows) == 100, key)
    # Signed paths only: a cache URL must not carry its own trust settings.
    caches = data.get('caches')
    _require(isinstance(caches, list) and caches and all(isinstance(url, str)
             and re.fullmatch(r'https://[a-z0-9.-]+(/[A-Za-z0-9._/-]*)?', url) for url in caches), 'caches')
    prompts = _rows(data, 'prompts', {'kind': str, 'ask': str, 'title': str, 'detail': str})
    _require([(row['kind'], row['ask']) for row in prompts] == [
        ('choice', 'several-disks'), ('network', 'offline'), ('secret', 'always'), ('confirm', 'always')],
        'a password and an explicit erase confirmation are always asked')
    tones = _rows(data, 'tones', {'id': str, 'color': str})
    _require(all(re.fullmatch(r'#[0-9a-f]{6}', row['color']) for row in tones)
             and {'muted', 'phase', 'success', 'danger'} <= {row['id'] for row in tones}, 'tones')
    rules = _rows(data, 'rules', {'kind': str, 'text': str, 'tone': str})
    _require(all(row['kind'] in ('starts', 'contains') and row['text']
                 and row['tone'] in {tone['id'] for tone in tones} for row in rules), 'log rules')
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
            'note': 'Read-only suggestions. Installation requires the UEFI live island, exact disk review and erase confirmation.'}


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
