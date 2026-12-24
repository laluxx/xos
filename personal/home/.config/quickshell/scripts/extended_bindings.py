#!/usr/bin/env python3
"""Opt-in shortcuts. Never unbind or overwrite a user's existing extra chord."""
import argparse
import json
import os
import shutil
import sys
import subprocess
import launcher_bindings as base

# SUPER+SHIFT avoids the usual workspace and editing chords. The compositor
# remains authoritative: occupied chords (even in a submap) are skipped.
EXTRAS = {
    'A': ('toggle', 'appearance'), 'B': ('toggle', 'board'),
    'D': ('search', 'desk'), 'E': ('search', 'emoji'),
    'F': ('search', 'windows'), 'I': ('toggle', 'controls'),
    'K': ('toggle', 'keys'), 'M': ('toggle', 'player'),
    'N': ('toggle', 'notes'), 'O': ('toggle', 'overview'),
    'P': ('toggle', 'palette'), 'S': ('toggle', 'stats'),
    'T': ('search', 'timer'), 'V': ('search', 'clipboard'),
    'U': ('open', 'screentime'), 'Y': ('search', 'calculate'), 'W': ('toggle', 'wifi'),
    'C': ('visualizer', 'toggle'),
    'G': ('visualizer', 'glow'),
    'H': ('visualizer', 'settings'),
    'J': ('visualizer', 'composition'),
    'L': ('visualizer', 'style'),
    'Q': ('visualizer', 'palette'),
    'R': ('visualizer', 'motion'),
    'X': ('visualizer', 'gain-up'),
    'Z': ('visualizer', 'gain-down'),
}
MASK = 65
VISUALIZER = {
    '1': ('visualizer', 'contour-style'),
    '2': ('visualizer', 'contour-halo'),
    '3': ('visualizer', 'contour-fill'),
    '4': ('visualizer', 'contour-depth-up'),
    '5': ('visualizer', 'contour-depth-down'),
    '6': ('visualizer', 'contour-width-up'),
    '7': ('visualizer', 'contour-width-down'),
    '8': ('visualizer', 'contour-phase'),
    '9': ('visualizer', 'contour-mapping'),
    '0': ('visualizer', 'contour-rate'),
    'F1': ('visualizer', 'profile-aurora'),
    'F2': ('visualizer', 'profile-minimal'),
    'F3': ('visualizer', 'profile-pulse'),
    'F4': ('visualizer', 'profile-ambient'),
    'F5': ('visualizer', 'profile-classic'),
    'F6': ('visualizer', 'profile-economy'),
    'F7': ('visualizer', 'profile-next'),
    'F8': ('visualizer', 'profile-previous'),
    'F9': ('visualizer', 'profile-undo'),
    'F10': ('visualizer', 'audio-adaptive'),
    'F11': ('visualizer', 'audio-transient'),
}
VISUALIZER_MASK = 72

def description(key, visualizer=False):
    if key == 'U' and not visualizer:
        return 'Quickshell · Power keys · Application usage history'
    return 'Quickshell · ' + ('Visualizer ' if visualizer else 'Extra ') + key + ' (direct IPC)'


def classify(rows, key, qs, visualizer=False):
    mask = VISUALIZER_MASK if visualizer else MASK
    actions = VISUALIZER if visualizer else EXTRAS
    matches = [r for r in rows if r.get('modmask') == mask and
               str(r.get('key', '')).upper() == key]
    # A code-based binding may alias a symbolic key under the current layout.
    # Without a keymap resolver, decline to install any extras in that case.
    codes = [r for r in rows if r.get('modmask') == mask and
             (r.get('keycode') or str(r.get('key','')).lower().startswith('code:'))]
    if len(matches) == 1:
        row = matches[0]
        if row.get('submap','') in ('', 'default', None) and (
                (row.get('dispatcher') == '__lua' and row.get('description') == description(key, visualizer)) or
                (row.get('dispatcher') == 'exec' and row.get('arg') == base.ipc_command(qs,*actions[key]))):
            return 'installed'
    if matches or codes:
        return 'conflict'
    return 'free'


def install(key, qs, lua, visualizer=False):
    actions = VISUALIZER if visualizer else EXTRAS
    modifier = "ALT" if visualizer else "SHIFT"
    command = base.ipc_command(qs,*actions[key])
    if lua:
        source = f'hl.bind("SUPER + {modifier} + {key}", hl.dsp.exec_cmd({json.dumps(command)}), {{ description = {json.dumps(description(key, visualizer), ensure_ascii=False)} }})'
        result = base.run('hyprctl','eval',source)
    else:
        result = base.run('hyprctl','keyword','bindd',f'SUPER {modifier},{key},{description(key, visualizer)},exec,{command}')
    if not base.successful(result):
        raise RuntimeError(f'SUPER+{modifier}+{key}: {result.stdout}{result.stderr}')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply',action='store_true')
    parser.add_argument('--visualizer',action='store_true', help='use the separate Super+Alt digit and function-key bank')
    args=parser.parse_args()
    qs=shutil.which('qs') or shutil.which('quickshell')
    if not qs or not shutil.which('hyprctl') or not os.environ.get('HYPRLAND_INSTANCE_SIGNATURE'):
        print('Hyprland / Quickshell unavailable',file=sys.stderr)
        return 1
    try:
        state=base.run(qs,'-p',str(base.ROOT/'shell.qml'),'ipc','call','panel','state')
        if state.returncode or not json.loads(state.stdout.strip().splitlines()[-1]).get('ok'):
            raise RuntimeError('top-level shell IPC is not ready')
        rows=base.inspect_binds()
        lua=False
        if args.apply:
            lua=base.successful(base.run('hyprctl','eval','assert(type(hl.bind) == "function")'))
        for key, action in (VISUALIZER if args.visualizer else EXTRAS).items():
            status=classify(rows,key,qs,args.visualizer)
            if status == 'free' and args.apply:
                # Re-read before every installation; never intentionally overwrite.
                status=classify(base.inspect_binds(),key,qs,args.visualizer)
                if status == 'free':
                    install(key,qs,lua,args.visualizer)
                    rows=base.inspect_binds()
                    status=classify(rows,key,qs,args.visualizer)
                    if status != 'installed': raise RuntimeError('binding verification failed: '+key)
            modifier = "ALT" if args.visualizer else "SHIFT"
            print(f'{status:10} SUPER+{modifier}+{key}  {" ".join(action)}')
        return 0
    except (OSError,ValueError,RuntimeError,IndexError,subprocess.TimeoutExpired) as error:
        print(str(error),file=sys.stderr)
        return 1

if __name__=='__main__': sys.exit(main())
