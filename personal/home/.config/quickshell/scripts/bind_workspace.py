#!/usr/bin/env python3
"""Install free workspace chords without replacing any existing binding."""
import argparse
import json
import shutil
import sys
import subprocess
import launcher_bindings as base

# Stable unique descriptions keep the executable Keys panel unambiguous even
# when the earlier Super+Alt+F utility shortcut is installed as well.
BINDINGS = {
    'A': (64, 'SUPER', ('annotation',), 'Annotation', 'annotation'),
    'O': (72, 'SUPER ALT', ('toggle', 'overview'), 'System overview', 'overview'),
    'G': (72, 'SUPER ALT', ('toggle', 'appearance'), 'Appearance workspace', 'appearance'),
    'Q': (72, 'SUPER ALT', ('search', 'emoji'), 'Emoji search', 'search-emoji'),
    'R': (72, 'SUPER ALT', ('search', 'timer'), 'Timer search', 'search-timer'),
    'C': (72, 'SUPER ALT', ('command',), 'Shell command', 'shellCommand'),
    'Space': (64, 'SUPER', ('launch',), 'Launcher search', 'launcher'),
    'E': (64, 'SUPER', ('open', 'files'), 'File workspace', 'islandFiles'),
    'K': (72, 'SUPER ALT', ('toggle', 'keys'), 'Keyboard workspace', 'keys'),
    'B': (72, 'SUPER ALT', ('toggle', 'board'), 'Board workspace', 'board'),
    'T': (72, 'SUPER ALT', ('open', 'terminal'), 'Island terminal', 'islandTerminal'),
    'N': (72, 'SUPER ALT', ('toggle', 'notes'), 'Notes workspace', 'notes'),
    'P': (72, 'SUPER ALT', ('open', 'pomodoro'), 'Pomodoro workspace', 'pomodoro'),
    'L': (72, 'SUPER ALT', ('open', 'changelog'), 'Changelog', 'changelog'),
    'I': (72, 'SUPER ALT', ('toggle', 'controls'), 'Control workspace', 'controls'),
    'U': (72, 'SUPER ALT', ('search', 'universal'), 'Universal search', 'search-universal'),
    'W': (72, 'SUPER ALT', ('search', 'windows'), 'Window search', 'search-windows'),
    'V': (72, 'SUPER ALT', ('search', 'clipboard'), 'Clipboard search', 'search-clipboard'),
    'Y': (72, 'SUPER ALT', ('search', 'calculate'), 'Calculator search', 'search-calculate'),
    'D': (72, 'SUPER ALT', ('search', 'desk'), 'Desktop actions', 'search-desk'),
    'M': (72, 'SUPER ALT', ('toggle', 'player'), 'Media workspace', 'media'),
    'S': (72, 'SUPER ALT', ('toggle', 'stats'), 'System statistics', 'stats'),
    'F9': (73, 'SUPER ALT SHIFT', ('mediaAction', 'media-previous-track'), 'Previous track', 'media-previous-track'),
    'F10': (73, 'SUPER ALT SHIFT', ('mediaAction', 'media-play-pause'), 'Play or pause', 'media-play-pause'),
    'F11': (73, 'SUPER ALT SHIFT', ('mediaAction', 'media-next-track'), 'Next track', 'media-next-track'),
}


def description(key):
    return f'Quickshell · {BINDINGS[key][3]} (direct IPC)'


def classify(rows, key, tool):
    mask, _, action, _, native = BINDINGS[key]
    candidates = [r for r in rows if r.get('modmask') == mask]
    hits = [r for r in candidates if str(r.get('key', '')).casefold() == key.casefold()]
    ambiguous = any(r.get('keycode') or str(r.get('key', '')).lower().startswith('code:') for r in candidates)
    if len(hits) == 1 and not ambiguous:
        row = hits[0]
        if row.get('submap', '') in ('', 'default', None) and not any(row.get(flag) for flag in ('release', 'mouse', 'longPress', 'long_press', 'non_consuming', 'click', 'drag', 'device', 'repeat')):
            if (row.get('dispatcher') == 'exec' and row.get('arg') == base.ipc_command(tool, *action)) or (row.get('dispatcher') in ('__lua', 'HL.Dispatcher(exec_cmd)') and row.get('description') == description(key)):
                return 'installed'
            if row.get('dispatcher') == 'global' and str(row.get('arg', '')).endswith(':' + native):
                return 'native'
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
            print(f'{BINDINGS[key][1]} {key}: {state} ({BINDINGS[key][3]})')
        if not args.apply:
            return 0
        probe = base.run(tool, '-p', str(base.ROOT / 'shell.qml'), 'ipc', 'call', 'panel', 'list')
        if probe.returncode or not json.loads(probe.stdout.strip().splitlines()[-1]).get('ok'):
            raise RuntimeError('Top-level shell IPC unavailable')
        lua = base.successful(base.run('hyprctl', 'eval', 'assert(type(hl.bind) == "function")'))
        for key, state in states.items():
            if state != 'free':
                continue
            if classify(base.inspect_binds(), key, tool) != 'free':
                print(f'{key}: changed during installation; skipped', file=sys.stderr)
                continue
            _, modifiers, action, _, _ = BINDINGS[key]
            command = base.ipc_command(tool, *action)
            desc = description(key)
            if lua:
                chord = ' + '.join(modifiers.split() + [key.upper()])
                result = base.run('hyprctl', 'eval', f'hl.bind({json.dumps(chord)}, hl.dsp.exec_cmd({json.dumps(command)}), {{ description = {json.dumps(desc, ensure_ascii=False)} }})')
            else:
                result = base.run('hyprctl', 'keyword', 'bindd', f'{modifiers},{key},{desc},exec,{command}')
            if not base.successful(result) or classify(base.inspect_binds(), key, tool) != 'installed':
                raise RuntimeError(f'{modifiers} {key} could not be verified')
        return 0
    except (RuntimeError, OSError, ValueError, IndexError, subprocess.SubprocessError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__':
    raise SystemExit(main())
