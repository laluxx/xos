"""Project Monad service flags and observe host managers without activation."""
import json
import subprocess

from .backend import selected_manifest
from .process import safe_text


def project(manifest):
    flags = manifest['services']
    if set(flags) - {'network', 'audio', 'personal', 'printing', 'bluetooth', 'desktop-integration', 'containers', 'virtualization', 'remote-access'}:
        raise ValueError('Unknown Monad service flag')
    system = ['systemd-journald.service', 'dbus.service', 'polkit.service']
    if 'network' in flags:
        system.append('NetworkManager.service')
    if manifest['desktop']:
        system += ['display-manager.service' if 'personal' in flags else 'greetd.service',
                   'upower.service', 'fwupd.service']
    if 'personal' in flags:
        system += ['accounts-daemon.service', 'power-profiles-daemon.service']
    if 'printing' in flags:
        system += ['cups.socket', 'avahi-daemon.service']
    if 'bluetooth' in flags:
        system.append('bluetooth.service')
    if 'containers' in flags:
        system += ['docker.service','containerd.service']
    if 'virtualization' in flags:
        system += ['libvirtd.socket']
    if 'remote-access' in flags:
        system += ['anydesk.service']
    desktop_user=[]
    if 'desktop-integration' in flags:
        system += ['udisks2.service','systemd-resolved.service','systemd-timesyncd.service']
        desktop_user=['gnome-keyring-daemon.service','gvfs-daemon.service',
                      'xdg-desktop-portal.service','xdg-desktop-portal-gtk.service',
                      'xdg-desktop-portal-hyprland.service','xdg-user-dirs.service']
    return {'schema': 1, 'profile': manifest['profile'], 'scope': 'declared target policy',
            'system': system, 'user': ['pipewire.service', 'wireplumber.service', 'pipewire-pulse.service']
            if 'audio' in flags else [], 'host_changes': []} | {
                'user': (['pipewire.service', 'wireplumber.service', 'pipewire-pulse.service']
                         if 'audio' in flags else []) + (['emacs.service', 'xos-island.service', 'xos-wallpaper.service'] if 'personal' in flags else []) + desktop_user}


def observe(plan):
    rows = []
    for scope in ('system', 'user'):
        for unit in plan[scope]:
            args = ['systemctl'] + (['--user'] if scope == 'user' else [])
            try:
                result = subprocess.run(args + ['show', '--no-pager',
                    '--property=LoadState,ActiveState,SubState', unit], capture_output=True, text=True, timeout=5)
                fields = dict(line.split('=', 1) for line in result.stdout.splitlines() if '=' in line)
                status = fields if result.returncode == 0 else {'ActiveState': 'unknown'}
            except (OSError, subprocess.TimeoutExpired):
                status = {'ActiveState': 'unknown'}
            rows.append({'scope': scope, 'unit': unit, **status})
    return {**plan, 'scope': 'observed host only', 'certified': False, 'observations': rows}


def journal(plan, selection):
    scope, separator, unit = selection.partition(':')
    if not separator or scope not in ('system', 'user') or unit not in plan[scope]:
        raise ValueError('Use an exact SCOPE:UNIT from --service-plan')
    args = ['journalctl'] + (['--user'] if scope == 'user' else [])
    result = subprocess.run(args + ['--boot', '--no-pager', '--lines=100', '--output=short-iso',
                                    '--unit', unit], capture_output=True, text=True, timeout=10)
    if result.returncode:
        raise ValueError('Host journal unavailable: ' + safe_text(result.stderr))
    return {**plan, 'scope': 'explicit bounded host journal', 'unit': selection,
            'journal': safe_text(result.stdout)}


def report(action, selection=None, as_json=False):
    data = project(selected_manifest())
    if action == 'status':
        data = observe(data)
    elif action == 'journal':
        data = journal(data, selection)
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        print('XOS / SERVICES · ' + data['scope'])
        if 'journal' in data:
            print(data['journal'])
        elif 'observations' in data:
            for row in data['observations']:
                print(f"  {row['scope']}:{row['unit']} · {safe_text(row.get('ActiveState', 'unknown'))}")
        else:
            for scope in ('system', 'user'):
                for unit in data[scope]:
                    print(f'  {scope}:{unit}')
    return 0
