#!/usr/bin/env python3
"""50 optional keyboard-first chords using existing, path-qualified shell IPC.
No shell reload, persistent compositor edit, or unrelated unbind is performed.
"""
import argparse
from dataclasses import dataclass
import json
import shlex
import shutil
import sys
import subprocess
import launcher_bindings as base


@dataclass(frozen=True)
class Binding:
    mask: int
    modifiers: str
    key: str
    label: str
    action: tuple

    @property
    def chord(self):
        return ' + '.join(self.modifiers.split() + [self.key])

    @property
    def description(self):
        return f'Quickshell · Power keys · {self.label}'

    def command(self, tool):
        return shlex.join([tool, '-p', str(base.ROOT / 'shell.qml'), 'ipc', 'call', *self.action])


# Super+U is intentionally absent. The Shift variant opens historical app use.
USAGE = Binding(65, 'SUPER SHIFT', 'U', 'Application usage history', ('panel', 'open', 'screentime'))
PANELS = [
    ('A', 'Appearance', 'appearance'), ('B', 'Bluetooth', 'bluetooth'),
    ('C', 'Controls', 'controls'), ('D', 'Task board', 'board'),
    ('E', 'Files', 'files'), ('F', 'Packages', 'packages'),
    ('G', 'Games', 'games'), ('H', 'Keyboard help workspace', 'keys'),
    ('I', 'Motion inspector', 'motionInspector'), ('J', 'Changelog', 'changelog'),
    ('K', 'Camera', 'camera'), ('L', 'Night light', 'nightlight'),
    ('M', 'Media player', 'player'), ('N', 'Notes', 'notes'),
    ('O', 'Overview', 'overview'), ('P', 'Pomodoro', 'pomodoro'),
    ('Q', 'Session', 'session'), ('R', 'Recording controls', 'record'),
    ('S', 'Sound', 'sound'), ('T', 'Terminal', 'terminal'),
    ('U', 'System statistics', 'stats'), ('V', 'Virtual machines', 'machines'),
    ('W', 'Wi-Fi', 'wifi'), ('X', 'Microphone', 'microphone'),
    ('Y', 'Brightness', 'brightness'), ('Z', 'Development servers', 'servers'),
]
ACTIONS = [
    ('A', 'Application search', ('panel', 'search', 'apps')),
    ('B', 'Clipboard search', ('panel', 'search', 'clipboard')),
    ('C', 'Calculator search', ('panel', 'search', 'calculate')),
    ('D', 'Desktop action search', ('panel', 'search', 'desk')),
    ('E', 'Emoji search', ('panel', 'search', 'emoji')),
    ('F', 'Universal search', ('panel', 'search', 'universal')),
    ('G', 'Timer search', ('panel', 'search', 'timer')),
    ('H', 'Window search', ('panel', 'search', 'windows')),
    ('I', 'Screen annotation', ('panel', 'annotation')),
    ('J', 'Command runner', ('panel', 'command')),
    ('K', 'Previous track', ('panel', 'mediaAction', 'media-previous-track')),
    ('L', 'Play or pause', ('panel', 'mediaAction', 'media-play-pause')),
    ('M', 'Next track', ('panel', 'mediaAction', 'media-next-track')),
    ('N', 'Seek backward', ('panel', 'mediaAction', 'media-seek-back')),
    ('O', 'Seek forward', ('panel', 'mediaAction', 'media-seek-forward')),
    ('P', 'Capture region', ('capture', 'open', 'region')),
    ('Q', 'Capture window', ('capture', 'open', 'window')),
    ('R', 'Capture screen', ('capture', 'open', 'screen')),
    ('S', 'Settings', ('settings', 'summon')),
    ('T', 'Launcher settings', ('settings', 'open', 'launcherOled')),
    ('U', 'Theme palette', ('panel', 'open', 'palette')),
    ('V', 'Power controls', ('panel', 'open', 'power')),
    ('W', 'Pet workspace', ('panel', 'open', 'pet')),
]
BINDINGS = (USAGE, *[Binding(68, 'SUPER CTRL', k, label, ('panel', 'open', panel)) for k, label, panel in PANELS],
            *[Binding(69, 'SUPER CTRL SHIFT', k, label, action) for k, label, action in ACTIONS])

FLAGS = ('release', 'mouse', 'longPress', 'long_press', 'non_consuming', 'click', 'drag', 'device', 'repeat', 'locked')


def classify(rows, binding, tool):
    candidates = [r for r in rows if r.get('modmask') == binding.mask]
    if any(r.get('keycode') or str(r.get('key', '')).lower().startswith('code:') for r in candidates):
        return 'conflict'
    hits = [r for r in candidates if str(r.get('key', '')).upper() == binding.key]
    if not hits:
        return 'free'
    if len(hits) != 1:
        return 'conflict'
    row = hits[0]
    if row.get('submap', '') not in ('', 'default', None) or any(row.get(flag) for flag in FLAGS):
        return 'conflict'
    dispatcher = row.get('dispatcher')
    if dispatcher == 'exec' and row.get('arg') == binding.command(tool):
        return 'installed'
    if dispatcher in ('__lua', 'HL.Dispatcher(exec_cmd)') and row.get('description') == binding.description:
        return 'installed'
    if binding == USAGE:
        if dispatcher == 'global' and str(row.get('arg', '')).endswith(':screentime'):
            return 'native'
        if dispatcher == 'exec' and row.get('arg') == base.ipc_command(tool, 'search', 'universal'):
            return 'legacy-usage-conflict'
        if dispatcher in ('__lua', 'HL.Dispatcher(exec_cmd)') and row.get('description') == 'Quickshell · Extra U (direct IPC)':
            return 'legacy-usage-conflict'
    return 'conflict'


def install(binding, tool, lua):
    command, desc = binding.command(tool), binding.description
    if lua:
        source = f'hl.bind({json.dumps(binding.chord)}, hl.dsp.exec_cmd({json.dumps(command, ensure_ascii=False)}), {{ description = {json.dumps(desc, ensure_ascii=False)} }})'
        result = base.run('hyprctl', 'eval', source)
    else:
        result = base.run('hyprctl', 'keyword', 'bindd', f'{binding.modifiers},{binding.key},{desc},exec,{command}')
    if not base.successful(result):
        raise RuntimeError(f'{binding.chord}: {result.stdout}{result.stderr}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    options = parser.add_mutually_exclusive_group()
    options.add_argument('--list', action='store_true', help='print the offline catalogue')
    options.add_argument('--apply', action='store_true', help='install only currently free chords')
    options.add_argument('--emit', choices=('lua', 'hyprlang'), help='print candidate persistent configuration for manual review')
    parser.add_argument('--usage-only', action='store_true', help='limit the operation to Super+Shift+U')
    args = parser.parse_args()
    bindings = (USAGE,) if args.usage_only else BINDINGS
    if args.list:
        for binding in bindings:
            print(f'{binding.chord:28} {binding.label:28} {" ".join(binding.action)}')
        return 0
    tool = shutil.which('qs') or shutil.which('quickshell')
    if args.emit:
        print('-- Review existing chords before sourcing; generated candidates only.' if args.emit == 'lua' else '# Review existing chords before sourcing; generated candidates only.')
        for binding in bindings:
            command = binding.command(tool or 'qs')
            if args.emit == 'lua':
                print(f'hl.bind({json.dumps(binding.chord)}, hl.dsp.exec_cmd({json.dumps(command, ensure_ascii=False)}), {{ description = {json.dumps(binding.description, ensure_ascii=False)} }})')
            else:
                print(f'bindd = {binding.modifiers},{binding.key},{binding.description},exec,{command}')
        return 0
    if not tool or not shutil.which('hyprctl'):
        parser.exit(1, 'Quickshell/Hyprland unavailable; use --list for offline catalogue\n')
    try:
        rows = base.inspect_binds()
        if args.apply:
            probe = base.run(tool, '-p', str(base.ROOT / 'shell.qml'), 'ipc', 'call', 'panel', 'list')
            if probe.returncode or not json.loads(probe.stdout.strip().splitlines()[-1]).get('ok'):
                raise RuntimeError('Top-level shell IPC unavailable; no binds changed')
            lua = base.successful(base.run('hyprctl', 'eval', 'assert(type(hl.bind) == "function")'))
        blocked = 0
        for binding in bindings:
            status = classify(rows, binding, tool)
            if args.apply and status == 'free':
                status = classify(base.inspect_binds(), binding, tool)
                if status == 'free':
                    install(binding, tool, lua)
                    rows = base.inspect_binds()
                    status = classify(rows, binding, tool)
                    if status != 'installed':
                        raise RuntimeError(f'{binding.chord}: installation could not be verified')
            blocked += status in ('conflict', 'legacy-usage-conflict')
            print(f'{status:24} {binding.chord:28} {binding.label}')
            if status == 'legacy-usage-conflict':
                print('  Existing universal-search binding: remove/replace that exact chord in your compositor config; then run --apply --usage-only. Super+U is untouched.')
        print(f'{len(bindings)} requested; {blocked} occupied/ambiguous. No occupied chord was replaced.')
        return 2 if args.apply and blocked else 0
    except (RuntimeError, OSError, ValueError, IndexError, subprocess.SubprocessError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__':
    raise SystemExit(main())
