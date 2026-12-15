#!/usr/bin/env python3
"""Monad-declared, non-activating staging of the original Impasto Hyprland tree."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import sys

ROOT = Path(__file__).resolve().parents[2]
MAX_FILE = 4 * 1024 * 1024
MAX_FILES = 256
STORE_PLUGIN = re.compile(r'/nix/store/[0123456789abcdfghijklmnpqrsvwxyz]{32}-[A-Za-z0-9._+-]+/(?:[A-Za-z0-9_+-][A-Za-z0-9._+-]*/)*[A-Za-z0-9_+-][A-Za-z0-9._+-]*\.so')
SAFE_REL = re.compile(r'[A-Za-z0-9_+-][A-Za-z0-9_+./-]*')
SAFE_COMMAND = re.compile(r'[A-Za-z0-9_+-][A-Za-z0-9_.+-]*')
FIELDS = {'schema', 'kind', 'entrypoint', 'modules', 'files', 'commands', 'old_plugin', 'external_configs'}


def load_declaration():
    # Use the actual project compiler, including its private core/cache isolation.
    if str(ROOT) not in sys.path:
        sys.path.insert(0, str(ROOT))
    from xos.monad import compile_module
    return compile_module('context/impasto/hyprland.mon')


def strings(value, field, pattern, maximum=MAX_FILES):
    if (not isinstance(value, list) or not 1 <= len(value) <= maximum
            or any(not isinstance(s, str) or len(s) > 256 or not pattern.fullmatch(s) for s in value)
            or len(set(value)) != len(value)):
        raise ValueError(f'invalid declaration field: {field}')
    return value


def relative(s):
    p = PurePosixPath(s)
    if p.is_absolute() or any(x in ('.', '..') for x in s.split('/')) or str(p) != s:
        raise ValueError(f'unsafe relative path: {s}')
    return p


def validate(d):
    if (not isinstance(d, dict) or set(d) != FIELDS or type(d['schema']) is not int
            or d['schema'] != 1 or d['kind'] != 'impasto-hyprland-deployment' or d['entrypoint'] != 'hyprland.lua'):
        raise ValueError('unsupported Monad deployment schema')
    modules = strings(d['modules'], 'modules', SAFE_COMMAND, 64)
    files = strings(d['files'], 'files', SAFE_REL)
    strings(d['commands'], 'commands', SAFE_COMMAND)
    for name in strings(d['external_configs'], 'external_configs', SAFE_REL):
        relative(name)
    old = d['old_plugin']
    if not isinstance(old, str) or not re.fullmatch(r'/home/[A-Za-z0-9_.-]+/\.local/lib/hypr/virtual-desktops\.so', old):
        raise ValueError('unexpected legacy plugin path')
    required = {'hyprland.lua', 'hyprland.fnl', 'modules/programs.lua', 'modules/programs.fnl',
                'modules/keybinds.lua', 'modules/keybinds.fnl',
                'lisp/hyprlisp.fnl', 'lisp/hyprlisp-reader.fnl', 'lisp/hyprlisp/api.fnl',
                'lisp/hyprlisp/native.fnl', 'scripts/screenshot.sh', 'scripts/clip.sh',
                'scripts/restore-wallpaper.sh', 'scripts/wallpaper.sh', 'icons/clips.svg',
                'scheme/current.conf', 'apexshot.conf', 'xdph.conf'}
    required.update(f'modules/{m}.{ext}' for m in modules for ext in ('lua', 'fnl'))
    if not required <= set(files):
        raise ValueError('declaration omits a required module or source pair')
    for name in files:
        p = relative(name)
        if name in ('hyprland.lua', 'hyprland.fnl', 'apexshot.conf', 'xdph.conf'):
            continue
        if len(p.parts) < 2 or p.parts[0] not in ('modules', 'lisp', 'icons', 'scripts', 'scheme'):
            raise ValueError(f'file outside Hyprland configuration policy: {name}')
        if p.suffix not in ('.lua', '.fnl', '.sh', '.svg', '.conf'):
            raise ValueError(f'file type not authorized: {name}')
    return d


def source_file(root, name):
    path = root
    for part in relative(name).parts:
        path = path / part
        if path.is_symlink():
            raise ValueError(f'symlink source refused: {name}')
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, 'rb') as stream:
        meta = os.fstat(stream.fileno())
        if not stat.S_ISREG(meta.st_mode) or meta.st_size > MAX_FILE:
            raise ValueError(f'unsupported source file: {name}')
        data = stream.read(MAX_FILE + 1)
        after = os.fstat(stream.fileno())
        if len(data) != meta.st_size or len(data) > MAX_FILE or after.st_mtime_ns != meta.st_mtime_ns:
            raise ValueError(f'source changed or exceeds size limit: {name}')
    return data, 0o755 if meta.st_mode & 0o111 else 0o644


def digest(data):
    return hashlib.sha256(data).hexdigest()


def plan(root, declaration, plugin=None):
    d = validate(declaration)
    root = Path(root).resolve(strict=True)
    if not root.is_dir():
        raise ValueError('source is not a directory')
    if plugin is not None and (not STORE_PLUGIN.fullmatch(plugin) or '..' in PurePosixPath(plugin).parts):
        raise ValueError('plugin must be an explicit, shell-safe /nix/store/.../*.so path')
    source = {name: source_file(root, name) for name in d['files']}
    payload = dict(source)
    lua_entry = source['hyprland.lua'][0]
    fnl_entry = source['hyprland.fnl'][0]
    expected_order = [x for x in d['modules'] if x != 'programs']
    if (re.findall(rb'load_module\("([^"\n]+)"\)', lua_entry) != [x.encode() for x in expected_order]
            or re.findall(rb'\(load-module "([^"\n]+)"\)', fnl_entry) != [x.encode() for x in expected_order]):
        raise ValueError('entrypoint module order differs from declaration; review original before porting')
    old = d['old_plugin'].encode()
    relocations = []
    for name, count in (('modules/keybinds.fnl', 1), ('modules/keybinds.lua', 2)):
        original, mode = source[name]
        if original.count(old) != count:
            raise ValueError(f'unexpected plugin references in {name}: expected {count}, found {original.count(old)}')
        if plugin is not None:
            payload[name] = (original.replace(old, plugin.encode()), mode)
            relocations.append({'file': name, 'count': count})
    for name, (data, _) in payload.items():
        if plugin is not None and old in data:
            raise ValueError(f'legacy plugin path remains in {name}')
    manifest = {name: {'source_sha256': digest(source[name][0]), 'staged_sha256': digest(data),
                       'mode': oct(mode)} for name, (data, mode) in sorted(payload.items())}
    report = {'schema': 1, 'kind': 'impasto-hyprland-stage', 'source': str(root),
              'entrypoint': d['entrypoint'], 'module_order': expected_order,
              'plugin': plugin, 'plugin_abi_verified': False, 'relocations': relocations,
              'binding_calls': {'source': source['modules/keybinds.lua'][0].count(b'hl.bind('),
                                'staged': payload['modules/keybinds.lua'][0].count(b'hl.bind(')},
              'files': manifest, 'required_commands': d['commands'],
              'commands_missing_in_inspector_path': [c for c in d['commands'] if shutil.which(c) is None],
              'external_configs': d['external_configs'],
              'blockers': [] if plugin else ['plugin path unresolved'],
              'runtime_verified': False, 'activation_performed': False,
              'notes': ['Command lookup is on the inspector host, not the guest.',
                        'The plugin store path is declared, not verified or built.',
                        'The original monitor rule and HOME/.config script paths are retained.',
                        'Autostart includes a recorder and wallpaper/shell processes; staging executes none.',
                        'Dynamic profile keys and optional custom modules require separate guest verification.',
                        'Legacy hyprland.conf is not the Lua entry point and is not staged.']}
    return payload, report


def stage(destination, payload, report, source):
    if report['blockers']:
        raise ValueError('cannot stage unresolved deployment: ' + '; '.join(report['blockers']))
    dest = Path(destination).expanduser().absolute()
    parent = dest.parent.resolve(strict=True)
    dest = parent / dest.name
    config = Path(os.environ.get('XDG_CONFIG_HOME') or Path.home() / '.config').resolve()
    forbidden = (ROOT.resolve(), Path(source).resolve(), config, (Path.home()/'.config').resolve())
    if any(dest == p or p in dest.parents for p in forbidden):
        raise ValueError('stage must be outside source checkout and live configuration')
    # mkdir is exclusive: never overwrite an existing tree (including a symlink).
    dest.mkdir(mode=0o700)
    try:
        for name, (data, mode) in sorted(payload.items()):
            path = dest / relative(name)
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open('xb') as f:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
            path.chmod(mode)
        # A manifest is a completion record, not an activation authorization.
        with (dest/'xos-stage.json').open('x') as f:
            json.dump(report, f, indent=2, sort_keys=True)
            f.write('\n')
            f.flush()
            os.fsync(f.fileno())
    except BaseException:
        shutil.rmtree(dest)
        raise


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('plan', 'stage'))
    parser.add_argument('--source', type=Path, default=ROOT/'imports/hypr')
    parser.add_argument('--plugin')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args(argv)
    if (args.action == 'stage') != (args.output is not None):
        parser.error('stage requires --output; plan does not accept it')
    try:
        payload, report = plan(args.source, load_declaration(), args.plugin)
        if args.action == 'stage':
            stage(args.output, payload, report, args.source)
        print(json.dumps(report, indent=2, sort_keys=True))
        return 1 if report['blockers'] else 0
    except (ValueError, OSError, RuntimeError) as e:
        print(f'XOS / Impasto deployment: {e}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
