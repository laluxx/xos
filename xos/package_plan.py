"""Read-only comparison of Monad-emitted declarations; not a package solver."""
import hashlib
import json

from .config import ROOT, validate_manifest
from .monad import locked_declarations
from .profiles import validate_profiles
from .ui import status_line


def package_plan(before, after, root=ROOT):
    lock, artifacts = locked_declarations(root)
    validate_manifest(json.loads(artifacts['xos.json']))
    catalogue = validate_profiles(json.loads(artifacts['profiles.json']))
    profiles = {profile['id']: profile['manifest'] for profile in catalogue['profiles']}
    for identifier in (before, after):
        if identifier not in profiles:
            raise ValueError(f'unknown profile: {identifier}')
    old, new = profiles[before], profiles[after]
    if old['system'] != new['system']:
        raise ValueError('cannot compare profiles for different systems')
    left, right = ({p['nix']: p for p in manifest['packages']} for manifest in (old, new))
    shared = sorted(left.keys() & right.keys())
    old_services, new_services = set(old['services']), set(new['services'])
    flake = (root / 'flake.lock').read_bytes()
    if not isinstance(json.loads(flake), dict):
        raise ValueError('invalid flake.lock')
    return {
        'schema': 1, 'kind': 'declaration-preview', 'engine': 'nix',
        'from': before, 'to': after, 'system': new['system'], 'resolved': False,
        'inputs': {key: lock[key] for key in ('source_sha256', 'manifest_sha256', 'profiles_sha256')} |
                  {'flake_lock_sha256': hashlib.sha256(flake).hexdigest()},
        'packages': {
            'add': [right[key] for key in sorted(right.keys() - left.keys())],
            'remove': [left[key] for key in sorted(left.keys() - right.keys())],
            'metadata_changed': [{'nix': key, 'before': left[key], 'after': right[key]} for key in shared if left[key] != right[key]],
            'unchanged': [right[key] for key in shared if left[key] == right[key]],
        },
        'services': {'add': sorted(new_services - old_services), 'remove': sorted(old_services - new_services)},
        'desktop': {'before': old['desktop'], 'after': new['desktop']},
        'machine': {'before': old['machine'], 'after': new['machine']},
        'host_changes': [],
    }


def display_text(text):
    """Prevent declaration metadata from injecting terminal control sequences."""
    return "".join(char if char.isprintable() else " " for char in text)


def print_plan(plan):
    print(f"XOS / PACKAGE PREVIEW · {plan['from']} → {plan['to']} · {plan['system']}")
    packages = plan['packages']
    for key, badge in (('add', 'ADD'), ('remove', 'REMOVE'), ('metadata_changed', 'META')):
        for item in packages[key]:
            detail = (f"{item['before']['role']} → {item['after']['role']}" if key == 'metadata_changed' else item['role'])
            status_line(badge, item['nix'], display_text(detail))
    for key, badge in (('add', 'ADD'), ('remove', 'REMOVE')):
        for service in plan['services'][key]:
            status_line(badge, f'service: {display_text(service)}')
    if plan['desktop']['before'] != plan['desktop']['after']:
        status_line('META', 'desktop', f"{plan['desktop']['before']} → {plan['desktop']['after']}")
    for field, before in plan['machine']['before'].items():
        after = plan['machine']['after'][field]
        if before != after:
            status_line('META', f'machine.{field}', f'{before} → {after}')
    print(f"  {len(packages['add'])} added · {len(packages['remove'])} removed · "
          f"{len(packages['metadata_changed'])} metadata changes · {len(packages['unchanged'])} unchanged")
    print('  Declared roots only; no dependency resolution, installation or activation.')
