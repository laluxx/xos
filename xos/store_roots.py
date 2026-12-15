"""Inspect workspace-owned Nix result-link candidates without following them.

A symlink is not proof of registration or validity. In particular a Docker
store path may not exist on the host. This report never contacts a daemon,
creates a volume, realizes a derivation, or invokes garbage collection.
"""
import json
import os
import re
from pathlib import Path

from .backend import state_dir
from .ui import status_line

LINK = re.compile(r'result-(install-lab|playground|iso|vm)-([a-z][a-z0-9-]{0,31})-(native|container)')
RETAINED = re.compile(r'retained-(install-lab|playground|iso|vm)-([a-z][a-z0-9-]{0,31})-(native|container)-([0-9a-f]{64})')
LEGACY = re.compile(r'result-(?:iso|vm|playground|install-lab-[a-z][a-z0-9-]{0,31})')
STORE = re.compile(r'/nix/store/[0123456789abcdfghijklmnpqrsvwxyz]{32}-[A-Za-z0-9+._?=-]+')


def inspect(state):
    rows = []
    for link in sorted([*state.glob('result-*'), *state.glob('retained-*')]):
        retained = RETAINED.fullmatch(link.name)
        match = LINK.fullmatch(link.name) or retained
        legacy = not match and LEGACY.fullmatch(link.name)
        if not match and not legacy:
            continue
        row = {'link': link.name, 'status': 'invalid', 'builder': None,
               'profile': None, 'output': None, 'store_path': None,
               'registration_verified': False, 'retained': bool(retained)}
        if match:
            row.update(output=match[1], profile=match[2], builder=match[3])
        if link.is_symlink():
            target = os.readlink(link)
            if STORE.fullmatch(target) and not target.endswith('.drv'):
                import hashlib
                if retained and hashlib.sha256(target.encode()).hexdigest() != retained[4]:
                    rows.append(row)
                    continue
                row.update(store_path=target, status='legacy' if legacy else 'candidate')
        rows.append(row)
    return {'schema': 1, 'kind': 'store-root-inventory', 'roots': rows,
            'scope': 'local result links only; registration, contents and signatures not verified',
            'host_changes': []}


def report(as_json=False):
    data = inspect(state_dir())
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        print('XOS / STORE ROOTS · READ ONLY')
        for row in data['roots']:
            status_line('FAIL' if row['status']=='invalid' else 'WARN' if row['status']=='legacy' else 'INFO',
                        row['link'], row['status'] + (' · ' + row['store_path'] if row['store_path'] else ''))
        print(f"  {len(data['roots'])} result link(s) · {data['scope']}")
    return int(any(row['status']=='invalid' for row in data['roots']))


def selected_root(output):
    from .backend import result_link, selected_builder, selected_manifest
    builder = selected_builder()
    profile = selected_manifest()['profile']
    state = state_dir()
    link = result_link(state, output, profile, builder)
    if not link.is_symlink():
        raise ValueError(f'No result link for {profile}/{builder}/{output}; build it first')
    target = os.readlink(link)
    if not STORE.fullmatch(target) or target.endswith('.drv'):
        raise ValueError('invalid result store path')
    return state, link, target, builder, profile


def store_command(builder):
    """Use exactly the same store namespace as the selected build backend."""
    from .backend import container_prefix
    if builder == 'native':
        return ['nix-store']
    if builder != 'container':
        raise ValueError('unknown store backend')
    args = container_prefix()
    args[args.index('--entrypoint')+1] = 'nix-store'
    return args


def registered(link, target, builder):
    import subprocess
    proc = subprocess.run(store_command(builder) + ['--query', '--roots', target],
                          capture_output=True, text=True, timeout=120)
    # The legacy CLI prints root names, not store paths. Some versions also
    # print an arrow and target; accept only the exact root identity in either
    # representation, never some other root that happens to keep this path live.
    return proc.returncode == 0 and any(
        line in {str(link), f'{link} -> {target}'} for line in proc.stdout.splitlines())


def check(output, trust=False, as_json=False):
    import subprocess
    from .backend import nix_command
    _, link, target, builder, profile = selected_root(output)
    data = {'schema': 1, 'kind': 'store-trust' if trust else 'store-root-check',
            'profile': profile, 'builder': builder, 'output': output,
            'link': str(link), 'store_path': target, 'contents_verified': False,
            'signature_only': False, 'host_changes': []}
    if trust:
        # Do not silently relax the configured trust policy or fetch a cache.
        proc = subprocess.run(nix_command(builder=builder) + ['--offline', 'store', 'verify',
                              '--recursive', '--no-contents', target],
                              capture_output=True, text=True, timeout=300)
        data.update(trust_verified=proc.returncode == 0, exit_code=proc.returncode)
        if proc.returncode:
            data['diagnostic'] = proc.stderr[-2048:]
        ok = data['trust_verified']
    else:
        ok = registered(link, target, builder)
        data.update(registration_verified=ok, exit_code=0 if ok else 1)
    if not link.is_symlink() or os.readlink(link) != target:
        raise ValueError('result link changed during store check')
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        print('XOS / STORE TRUST' if trust else 'XOS / STORE ROOT CHECK')
        status_line('PASS' if ok else 'FAIL', link.name,
                    ('configured Nix trust policy; contents not hashed' if trust else 'exact garbage-collector root registration')
                    if ok else 'verification failed; inspect selected store')
        if data.get('diagnostic'):
            print(''.join(c if c.isprintable() or c in '\n\t' else '?' for c in data['diagnostic']))
    return data['exit_code'] or (0 if ok else 1)


def retain(output):
    """Register a separate immutable result checkpoint, without activation."""
    from .process import run_logged
    state, link, target, builder, profile = selected_root(output)
    if not registered(link, target, builder):
        raise ValueError('Current result is not registered in the selected store')
    # Stable name, never move an indirect root: Nix's registry refers to its
    # original absolute location. Repeating the action is idempotent.
    import hashlib
    identity = hashlib.sha256(target.encode()).hexdigest()
    destination = state / f'retained-{output}-{profile}-{builder}-{identity}'
    if destination.exists() or destination.is_symlink():
        if not destination.is_symlink() or os.readlink(destination) != target:
            raise ValueError('existing retained result has unexpected identity')
    else:
        code = run_logged(store_command(builder) + ['--option', 'substitute', 'false',
                          '--option', 'max-jobs', '0', '--option', 'builders', '',
                          '--add-root', str(destination), '--realise', target],
                          'RETAIN STORE RESULT', state/'logs/retain-result.log')
        if code:
            return code
    if (not destination.is_symlink() or os.readlink(destination) != target
            or not registered(destination, target, builder)):
        raise ValueError('Nix did not confirm the retained root; inspect workspace state')
    status_line('PASS', destination.name, target)
    print('  Retained result, not activated; make clean removes this workspace root.')
    return 0
