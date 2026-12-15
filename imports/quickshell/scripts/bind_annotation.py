#!/usr/bin/env python3
"""Install Super+A only when unoccupied (or already owned by this shell)."""
import argparse
import json
import shutil
import subprocess
import launcher_bindings as base

DESC = 'Quickshell · Annotation (direct IPC)'


def classify(rows, tool):
    hits = [r for r in rows if r.get('modmask') == 64 and
            (str(r.get('key', '')).upper() == 'A' or r.get('keycode') or str(r.get('key', '')).lower().startswith('code:'))]
    if len(hits) == 1:
        row = hits[0]
        if (str(row.get('key', '')).upper() == 'A' and row.get('submap', '') in ('', 'default', None) and
                ((row.get('dispatcher') == '__lua' and row.get('description') == DESC) or
                 (row.get('dispatcher') == 'exec' and row.get('arg') == base.ipc_command(tool, 'annotation')))):
            return 'installed'
    return 'conflict' if hits else 'free'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool or not shutil.which('hyprctl'):
        parser.exit(1, 'Quickshell/Hyprland unavailable\n')
    try:
        state = classify(base.inspect_binds(), tool)
        print(f'Super+A: {state}')
        if not args.apply or state == 'installed':
            return
        if state == 'conflict':
            parser.exit(1, 'Occupied or ambiguous chord; resolve the existing binding explicitly.\n')
        command = base.ipc_command(tool, 'annotation')
        if base.successful(base.run('hyprctl', 'eval', 'assert(type(hl.bind) == "function")')):
            result = base.run('hyprctl', 'eval', f'hl.bind("SUPER + A", hl.dsp.exec_cmd({json.dumps(command)}), {{ description = {json.dumps(DESC, ensure_ascii=False)} }})')
        else:
            result = base.run('hyprctl', 'keyword', 'bindd', f'SUPER,A,{DESC},exec,{command}')
        if not base.successful(result) or classify(base.inspect_binds(), tool) != 'installed':
            raise RuntimeError('Binding could not be verified')
    except (RuntimeError, OSError, ValueError, subprocess.SubprocessError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__':
    main()
