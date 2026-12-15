"""Compile independent Monad recipes and lower a verified snapshot to a pinned flake.

This experimental recipe lane never changes the system/profile declarations.
The supported builder is deliberately narrow; no arbitrary shell fragments are
accepted from the interchange schema.
"""
import hashlib
import json
import re
import tempfile
from pathlib import Path

from .backend import nix_command, state_dir
from .config import ROOT
from .monad import compile_module, locked_declarations
from .parallel import nix_parallel_args
from .process import run_logged
from .ui import status_line

VARIANTS = ('minimal', 'details')
FIELDS = {'name', 'version', 'source', 'sha256', 'builder', 'native_inputs',
          'runtime_inputs', 'phases', 'variant', 'details'}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def validate_catalogue(data):
    if not isinstance(data, dict) or type(data.get('schema')) is not int or data['schema'] != 1:
        raise ValueError('unsupported recipe schema')
    rows = data.get('recipes')
    if not isinstance(rows, list) or len(rows) != len(VARIANTS):
        raise ValueError('expected two recipe variants')
    index = {}
    for row in rows:
        if not isinstance(row, dict) or set(row) != FIELDS:
            raise ValueError('invalid recipe fields')
        if row['name'] != 'xos-session-info' or row['source'] != 'recipes/session-info.sh':
            raise ValueError('unsupported recipe name or source')
        if not isinstance(row['version'], str) or not re.fullmatch(r'\d+\.\d+\.\d+', row['version']):
            raise ValueError('invalid recipe version')
        if not isinstance(row['sha256'], str) or not re.fullmatch(r'[0-9a-f]{64}', row['sha256']):
            raise ValueError('invalid source hash')
        if (row['builder'] != 'shell-script' or row['phases'] != ['install', 'installCheck'] or
                row['native_inputs'] != ['makeWrapper'] or row['runtime_inputs'] != ['coreutils']):
            raise ValueError('unsupported builder, phase or input contract')
        variant = row['variant']
        if not isinstance(variant, str) or variant not in VARIANTS or variant in index:
            raise ValueError('unknown or duplicate recipe variant')
        if type(row['details']) is not bool or row['details'] != (variant == 'details'):
            raise ValueError('variant feature mismatch')
        index[variant] = row
    left, right = (index[v] for v in VARIANTS)
    if any(left[k] != right[k] for k in FIELDS - {'variant', 'details'}):
        raise ValueError('feature transformation changed unrelated recipe fields')
    return index


def select_recipe(data, variant, root=ROOT):
    index = validate_catalogue(data)
    if variant not in index:
        raise ValueError('unknown recipe variant')
    row = index[variant]
    path = root / row['source']
    if path.is_symlink() or path.parent.is_symlink() or not path.is_file():
        raise ValueError('recipe source must be a regular local file')
    source = path.read_bytes()
    if digest(source) != row['sha256']:
        raise ValueError('recipe source hash mismatch')
    return row, source


def recipe_fingerprint(root=ROOT):
    paths = ['recipes.mon', 'XOS/Recipes.mon', 'XOS/System.mon', 'nix/recipe-flake.nix', 'flake.lock']
    return {name: digest((root / name).read_bytes()) for name in paths}


def load_recipe(variant):
    locked_declarations()
    before = recipe_fingerprint()
    data = compile_module('recipes.mon')
    row, source = select_recipe(data, variant)
    if before != recipe_fingerprint():
        raise ValueError('recipe inputs changed during evaluation')
    return row, source, before


def report(variant, as_json):
    row, _, inputs = load_recipe(variant)
    data = {'schema': 1, 'kind': 'recipe-plan', 'recipe': row,
            'inputs': inputs, 'realized': False, 'host_changes': []}
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        print(f'XOS / RECIPE · {row["name"]} {row["version"]} · {variant}')
        status_line('OK', 'source', row['sha256'])
        status_line('INFO', 'native inputs', ', '.join(row['native_inputs']))
        status_line('INFO', 'runtime inputs', ', '.join(row['runtime_inputs']))
        for phase in row['phases']:
            status_line('INFO', phase, 'planned')
        print('  Verified declaration and source; no derivation realized or installed.')
    return 0


def build_recipe(variant):
    # Capture the exact backend and lock bytes before compilation, then verify
    # that neither changed. The Nix build sees only the private snapshot.
    lock = (ROOT / 'flake.lock').read_bytes()
    lowering = (ROOT / 'nix/recipe-flake.nix').read_bytes()
    row, source, inputs = load_recipe(variant)
    if digest(lock) != inputs['flake.lock'] or digest(lowering) != inputs['nix/recipe-flake.nix']:
        raise ValueError('recipe backend changed during evaluation')
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='recipe-', dir=state) as directory:
        snapshot = Path(directory)
        (snapshot / 'flake.nix').write_bytes(lowering)
        (snapshot / 'flake.lock').write_bytes(lock)
        (snapshot / 'recipe.json').write_text(json.dumps(row, sort_keys=True) + '\n')
        (snapshot / 'source.sh').write_bytes(source)
        command = nix_command() + ['build', '--no-update-lock-file', '--no-write-lock-file',
                                   '--no-link', '--print-out-paths', '--print-build-logs', '--log-format', 'internal-json'] + nix_parallel_args() + [f'path:{snapshot}#default']
        return run_logged(command, f'RECIPE {variant.upper()}', state / 'logs' / f'recipe-{variant}.log', cwd=ROOT)
