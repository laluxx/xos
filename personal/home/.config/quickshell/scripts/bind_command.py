#!/usr/bin/env python3
"""Install the requested Super+Shift+! shortcut without stealing workspace keys."""
import argparse
import json
import shutil
import sys
import launcher_bindings as base

DESC = 'Quickshell · Shell command (direct IPC)'
KEY = 'exclam'


def classify(rows, tool):
    # Shift+1 and Shift+exclam can alias on the active layout. Code binds
    # cannot be safely resolved from hyprctl's bind list alone.
    hits = [r for r in rows if r.get('modmask') == 65 and
            (str(r.get('key', '')).lower() in ('1', '!', 'exclam') or r.get('keycode')
             or str(r.get('key', '')).lower().startswith('code:'))]
    if len(hits) == 1:
        row = hits[0]
        if row.get('submap', '') in ('', 'default', None) and (
            (row.get('dispatcher') == '__lua' and row.get('description') == DESC) or
            (row.get('dispatcher') == 'exec' and row.get('arg') == base.ipc_command(tool, 'command'))):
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
        print(f'Super+Shift+exclam: {state}')
        if not args.apply or state == 'installed': return
        if state == 'conflict': parser.exit(1, 'Occupied or ambiguous chord; adjust the existing compositor binding first.\n')
        command = base.ipc_command(tool, 'command')
        if base.successful(base.run('hyprctl', 'eval', 'assert(type(hl.bind) == "function")')):
            result = base.run('hyprctl', 'eval', f'hl.bind("SUPER + SHIFT + {KEY}", hl.dsp.exec_cmd({json.dumps(command)}), {{ description = {json.dumps(DESC, ensure_ascii=False)} }})')
        else:
            result = base.run('hyprctl', 'keyword', 'bindd', f'SUPER SHIFT,{KEY},{DESC},exec,{command}')
        if not base.successful(result) or classify(base.inspect_binds(), tool) != 'installed':
            raise RuntimeError('Binding could not be verified')
    except (RuntimeError, OSError, ValueError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__': main()
