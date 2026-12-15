#!/usr/bin/env python3
"""Inspect/install three opt-in island utility shortcuts; never unbind a chord."""
import argparse
import json
import shutil
import subprocess
import launcher_bindings as base

BINDINGS = {'T': ('terminal', 'Island terminal'), 'F': ('files', 'Island files'), 'L': ('changelog', 'Changelog')}
MASK = 72  # Super+Alt


def description(key):
    return f'Quickshell · {BINDINGS[key][1]} (direct IPC)'


def command(key, tool):
    return base.ipc_command(tool, 'open', BINDINGS[key][0])


def classify(rows, key, tool):
    candidates = [r for r in rows if r.get('modmask') == MASK]
    hits = [r for r in candidates if str(r.get('key', '')).upper() == key]
    ambiguous = any(r.get('keycode') or str(r.get('key', '')).lower().startswith('code:') for r in candidates)
    if len(hits) == 1 and not ambiguous:
        row = hits[0]
        if row.get('submap', '') in ('', 'default', None) and (
            (row.get('dispatcher') in ('__lua', 'HL.Dispatcher(exec_cmd)') and row.get('description') == description(key)) or
            (row.get('dispatcher') == 'exec' and row.get('arg') == command(key, tool))):
            return 'installed'
    return 'conflict' if hits or ambiguous else 'free'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool or not shutil.which('hyprctl'):
        parser.exit(1, 'Quickshell/Hyprland unavailable\n')
    try:
        rows = base.inspect_binds()
        states = {key: classify(rows, key, tool) for key in BINDINGS}
        for key, state in states.items():
            print(f'Super+Alt+{key}: {state} ({BINDINGS[key][1]})')
        if not args.apply:
            return 0
        if 'conflict' in states.values():
            parser.exit(1, 'Occupied or ambiguous chord. No bindings changed.\n')
        probe = base.run(tool, '-p', str(base.ROOT / 'shell.qml'), 'ipc', 'call', 'panel', 'list')
        if probe.returncode or not json.loads(probe.stdout.strip().splitlines()[-1]).get('ok'):
            raise RuntimeError('Top-level shell IPC unavailable')
        lua = base.successful(base.run('hyprctl', 'eval', 'assert(type(hl.bind) == "function")'))
        for key, state in states.items():
            if state == 'installed':
                continue
            # Re-read immediately before each mutation.
            if classify(base.inspect_binds(), key, tool) != 'free':
                raise RuntimeError(f'Super+Alt+{key} changed during installation')
            cmd, desc = command(key, tool), description(key)
            if lua:
                result = base.run('hyprctl', 'eval', f'hl.bind("SUPER + ALT + {key}", hl.dsp.exec_cmd({json.dumps(cmd)}), {{ description = {json.dumps(desc, ensure_ascii=False)} }})')
            else:
                result = base.run('hyprctl', 'keyword', 'bindd', f'SUPER ALT,{key},{desc},exec,{cmd}')
            if not base.successful(result) or classify(base.inspect_binds(), key, tool) != 'installed':
                raise RuntimeError(f'Super+Alt+{key} could not be verified; inspect current binds')
        return 0
    except (RuntimeError, OSError, ValueError, IndexError, subprocess.SubprocessError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__':
    raise SystemExit(main())
