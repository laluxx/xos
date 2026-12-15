#!/usr/bin/env python3
"""Record reproducibility inputs without exporting personal settings or tokens."""
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent


def sha256(path):
    if not path.is_file():
        return None
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def version(*argv):
    if not shutil.which(argv[0]):
        return None
    try:
        result = subprocess.run(argv, capture_output=True, text=True, timeout=5, check=False)
        if result.returncode == 0:
            return (result.stdout or result.stderr).strip()[:4096]
        return {'exit': result.returncode}
    except (OSError, subprocess.TimeoutExpired):
        return {'unavailable': True}


def snapshot():
    home = Path.home()
    state = Path(os.environ.get('XDG_STATE_HOME') or home / '.local/state') / 'quickshell'
    release_cycle = json.loads((ROOT / 'docs/release-stack.json').read_text())['cycle']
    # No raw profile data, media URLs, environment identifiers, or
    # monitor serials are explicitly collected. Review tool output before sharing.
    return {
        'schema': 1,
        'system': {'os': platform.system(), 'release': platform.release(), 'architecture': platform.machine()},
        'tools': {
            'quickshell': version('qs', '--version') if shutil.which('qs') else version('quickshell', '--version'),
            'qmllint': version('qmllint', '--version'),
            'hyprland': version('hyprctl', 'version'),
            'node': version('node', '--version'),
            'cava': version('cava', '-v'),
            'python': platform.python_version(),
        },
        'session': {'wayland': bool(os.environ.get('WAYLAND_DISPLAY')), 'hyprland': bool(os.environ.get('HYPRLAND_INSTANCE_SIGNATURE'))},
        'reference': {
            'commit': version('git', '-C', str(ROOT / 'caelestia'), 'rev-parse', 'HEAD'),
            'appearance_sha256': sha256(ROOT / 'caelestia/config/AppearanceConfig.qml'),
            'flake_lock_sha256': sha256(ROOT / 'caelestia/flake.lock'),
        },
        'release_manifest_sha256': sha256(ROOT / f'docs/cycle-{release_cycle}-manifest.json'),
        'state_sha256': {name: sha256(state / name) for name in ('settings.json', 'profiles.json')},
    }


if __name__ == '__main__':
    print(json.dumps(snapshot(), indent=2, sort_keys=True))
