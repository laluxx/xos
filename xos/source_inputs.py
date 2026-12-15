"""Audit the runtime/workshop source boundary; verify real Nix cache identities."""
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import tempfile
from pathlib import Path

from .config import ROOT
from .ui import status_line


def policy():
    data = json.loads((ROOT / 'source-policy.json').read_text())
    if data['schema'] != 1:
        raise ValueError('unsupported XOS source policy')
    return data


def allowed(relative, kind, config):
    if kind not in ('runtime', 'workshop'):
        raise ValueError('unknown source projection')
    roots = config['runtime_roots'] + (config['workshop_extra_roots'] if kind == 'workshop' else [])
    parts = relative.parts
    return bool(parts and parts[0] in roots and not (
        parts[0] in config['python_roots'] and (
            any(part in config['python_cache_dirs'] for part in parts) or
            any(parts[-1].endswith(suffix) for suffix in config['python_cache_suffixes']))))


def entries(root, kind):
    """Use lstat, never follow a symlink into an external source tree."""
    config = policy()
    def walk(directory):
        for path in sorted(directory.iterdir(), key=lambda p: p.name):
            relative = path.relative_to(root)
            if not allowed(relative, kind, config):
                continue
            mode = path.lstat().st_mode
            if stat.S_ISLNK(mode):
                yield path, relative, 'link', os.readlink(path)
            elif stat.S_ISDIR(mode):
                yield path, relative, 'directory', None
                yield from walk(path)
            elif stat.S_ISREG(mode):
                yield path, relative, 'file', bool(mode & stat.S_IXUSR)
            else:
                raise ValueError(f'unsupported source entry: {relative}')
    yield from walk(root)


def identity(root=ROOT, kind='runtime'):
    """A deterministic audit digest, explicitly not Nix's NAR hash."""
    digest = hashlib.sha256()
    count = size = 0
    roots = set()
    for path, relative, category, detail in entries(root, kind):
        roots.add(relative.parts[0])
        if category == 'file':
            with path.open('rb') as stream:
                content = hashlib.file_digest(stream, 'sha256').hexdigest()
            size += path.stat().st_size
            count += 1
        else:
            content = None
        encoded = json.dumps([relative.as_posix(), category, detail, content], ensure_ascii=True,
                             separators=(',', ':')).encode()
        digest.update(encoded + b'\n')
    return {'sha256': digest.hexdigest(), 'files': count, 'bytes': size, 'roots': sorted(roots)}


def report(as_json=False):
    result = {'schema': 1, 'kind': 'source-inputs', 'digest_kind': 'xos-source-audit-v1',
              'nix_identity_verified': False, 'runtime': identity(ROOT, 'runtime'),
              'workshop': identity(ROOT, 'workshop'),
              'workshop_available': (ROOT/'tests').is_dir() and (ROOT/'context').is_dir()}
    if as_json:
        print(json.dumps(result, indent=2))
    else:
        print('XOS / SOURCE INPUTS · content audit')
        for kind in ('runtime', 'workshop'):
            row = result[kind]
            status_line('INFO', kind, f"{row['files']} files · {row['bytes']:,} bytes · {row['sha256'][:16]}")
            print('    ' + ' · '.join(row['roots']))
        print('Audit digests, not Nix store identities. Use make test ARGS=--source-cache for real evaluation.')
    return 0


def snapshot(root, destination):
    destination.mkdir()
    for path, relative, category, detail in entries(root, 'workshop'):
        target = destination / relative
        if category == 'directory':
            target.mkdir()
        elif category == 'link':
            target.symlink_to(detail)
        else:
            shutil.copyfile(path, target)
            target.chmod(0o755 if detail else 0o644)


def evaluate_drv(command, root, profile, system):
    args = command + ['eval', '--raw', '--no-update-lock-file', '--no-write-lock-file',
                      '--option', 'allow-import-from-derivation', 'false',
                      f'path:{root}#packages.{system}.iso-{profile}.drvPath']
    result = subprocess.run(args, text=True, capture_output=True, timeout=300)
    if result.returncode:
        raise ValueError('Nix source cache evaluation failed:\n' + result.stderr[-4000:])
    output = result.stdout.strip()
    if not re.fullmatch(r'/nix/store/[0-9a-z]{32}-[^/\s]+\.drv', output):
        raise ValueError('Nix did not return an ISO derivation path')
    return output


def verify_runtime():
    """Execute the actual packaged CLI against its read-only filtered source."""
    from .backend import nix_command, selected_builder, selected_manifest
    profile = selected_manifest()['profile']
    command = nix_command()
    if selected_builder() == 'container':
        command[2:2] = ['--env', f'XOS_PROFILE={profile}']
    command += ['run', '--no-update-lock-file', f'path:{ROOT}#default', '--']
    for action in (['run', '--plan', '--json'], ['check', '--offline']):
        result = subprocess.run(command+action, capture_output=True, text=True, timeout=600)
        if result.returncode:
            raise ValueError('Packaged runtime failed:\n'+result.stderr[-6000:]+'\n'+result.stdout[-3000:])
        if action[0] == 'run':
            data = json.loads(result.stdout)
            if data.get('profile') != profile or data.get('host_changes') != []:
                raise ValueError('Packaged CLI selected the wrong profile or reported host changes')
        status_line('PASS', 'Packaged runtime: '+' '.join(action), 'actual pinned CLI in read-only Nix store')
    return 0


def verify_cache():
    """Compare actual locked derivation identities without realizing an ISO."""
    from .backend import nix_command, selected_builder, selected_manifest, state_dir
    if not (ROOT/'tests').is_dir() or not (ROOT/'context').is_dir():
        raise ValueError('source-cache test requires the complete XOS workshop checkout')
    manifest = selected_manifest()
    builder = selected_builder()
    command = nix_command(builder=builder)
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='source-cache-', dir=state) as directory:
        root = Path(directory) / 'source'
        snapshot(ROOT, root)
        profile, system = manifest['profile'], manifest['system']
        print(f'XOS / SOURCE CACHE · {profile} · {builder}', flush=True)
        lock = (root/'flake.lock').read_bytes()
        def evaluate():
            output = evaluate_drv(command, root, profile, system)
            if (root/'flake.lock').read_bytes() != lock:
                raise ValueError('Nix modified the locked input during source-cache validation')
            return output
        first = evaluate()
        status_line('OK', 'Baseline derivation', first)
        # Private snapshot only: real developer inputs and scratch changes.
        for relative in ('tests/cycle15-cache-probe.txt', 'context/cycle15-cache-probe.org', 'scratch.iso'):
            (root/relative).write_text('XOS cache regression probe\n')
        second = evaluate()
        if first != second:
            raise ValueError(f'workshop-only change invalidated ISO: {first} -> {second}')
        status_line('OK', 'Workshop churn', 'same ISO derivation')
        with (root/'xos/__init__.py').open('a') as stream:
            stream.write('\n# XOS runtime cache regression probe\n')
        third = evaluate()
        if third == first:
            raise ValueError('runtime source change failed to invalidate ISO derivation')
        status_line('OK', 'Runtime change', third)
    print('No image realized. Temporary source snapshot removed.', flush=True)
    return 0
