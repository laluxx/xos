"""Read-only hardware observations and non-executable installation plans.

No partitioning, formatting, mounting, activation or privilege escalation is
implemented here. A plan is an evidence snapshot, not an authorization token.
"""
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import tempfile
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor

from .backend import selected_manifest, state_dir
from .config import ROOT
from .readiness import disk_inventory
from .ui import status_line

SCHEMA = 1
MIN_BYTES = 32 * 1024**3


def _digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':'),
                                     ensure_ascii=True).encode()).hexdigest()


def _safe(value):
    # Device descriptions and external command output are not trusted terminal text.
    return ''.join(c if c.isprintable() else '?' for c in str(value))


def _firmware(sysroot):
    if not (sysroot / 'firmware').is_dir():
        return 'unknown'
    if (sysroot / 'firmware/efi').is_dir():
        return 'uefi'
    # Absence of EFI can also mean a restricted namespace or disabled EFI runtime.
    return 'efi-not-observed'


def _names(path):
    try:
        return sorted(p.name for p in path.iterdir())
    except OSError:
        return None


def _systemctl(unit):
    try:
        p = subprocess.run(['systemctl', 'show', '--no-pager', '--property=LoadState,ActiveState,SubState', unit],
                           capture_output=True, text=True, timeout=5)
        fields = dict(line.split('=', 1) for line in p.stdout.splitlines() if '=' in line)
        if p.returncode or not {'LoadState','ActiveState','SubState'} <= fields.keys():
            return {'unit':unit, 'status':'unknown'}
        return {'unit':unit, 'status':fields['ActiveState'], 'load':fields['LoadState'], 'substate':fields['SubState']}
    except (OSError, subprocess.TimeoutExpired):
        return {'unit':unit, 'status':'unknown'}


def _boot_time():
    try:
        p = subprocess.run(['systemd-analyze', 'time'], capture_output=True, text=True, timeout=5)
        return p.stdout.strip() if p.returncode == 0 else None
    except (OSError, subprocess.TimeoutExpired):
        return None


def hardware_report(sysroot=Path('/sys'), runroot=Path('/run')):
    manifest = selected_manifest()
    units = ['systemd-journald.service', 'dbus.service', 'polkit.service']
    if 'network' in manifest['services']:
        units.append('NetworkManager.service')
    if manifest['desktop']:
        units.extend(['greetd.service', 'upower.service', 'fwupd.service'])
    # Independent, bounded observations; don't start services or wait for devices.
    if (runroot / 'systemd/system').is_dir() and shutil.which('systemctl'):
        with ThreadPoolExecutor(max_workers=4) as pool:
            services = list(pool.map(_systemctl, units))
        boot_time = _boot_time()
    else:
        services = [{'unit': unit, 'status':'unknown'} for unit in units]
        boot_time = None
    return {'schema': SCHEMA, 'kind':'hardware', 'scope':'observed host only',
            'boot_certification': False, 'profile': manifest['profile'],
            'architecture':platform.machine(), 'firmware':_firmware(sysroot),
            'devices': {'network':_names(sysroot/'class/net'), 'graphics':_names(sysroot/'class/drm'),
                        'sound':_names(sysroot/'class/sound'), 'bluetooth':_names(sysroot/'class/bluetooth'),
                        'power':_names(sysroot/'class/power_supply')},
            'services':services, 'systemd_boot_time':boot_time,
            'note':'Device presence and service state do not prove functionality, UEFI compatibility, or successful XOS boot.'}


def install_plan(path):
    if not isinstance(path, str) or not re.fullmatch(r'/dev/[A-Za-z0-9][A-Za-z0-9_.-]*', path):
        raise ValueError('Specify an exact whole-disk path from --disks, e.g. /dev/vda')
    manifest = selected_manifest()
    candidates = [d for d in disk_inventory()['disks'] if d.get('path') == path and d.get('type') == 'disk']
    if len(candidates) != 1:
        raise ValueError('Target must uniquely match a whole disk in the current inventory')
    disk = candidates[0]
    reasons = []
    if disk.get('mounted') is not False or not isinstance(disk.get('mountpoints'), list) or any(disk['mountpoints']):
        reasons.append('Mounted or mount status unknown')
    if disk.get('ro') is not False:
        reasons.append('Read-only or write status unknown')
    if disk.get('rm') is not False or disk.get('tran') == 'usb':
        reasons.append('Removable or removal status unknown')
    if disk.get('children') or disk.get('fstype') or disk.get('pttype'):
        reasons.append('Existing partitions, holders or filesystem signatures observed')
    if 'fstype' not in disk or 'pttype' not in disk:
        reasons.append('Filesystem or partition-table status unknown')
    if type(disk.get('size')) is not int or disk['size'] < MIN_BYTES:
        reasons.append('Less than 32 GiB or unknown capacity (planning policy)')
    # lsblk is not a blank-disk proof; unrecognized signatures and other mounts may exist.
    snapshot = {key:disk.get(key) for key in ('path','size','model','tran','rm','ro','fstype','mountpoints','mounted','children','maj:min','pttype')}
    plan = {'schema':SCHEMA,'kind':'install-plan','profile':manifest['profile'],
            'system':manifest['system'],'version':manifest['version'],
            'manifest_sha256':_digest(manifest),
            'flake_lock_sha256':hashlib.sha256((ROOT/'flake.lock').read_bytes()).hexdigest(),
            'target':snapshot,'state':'blocked' if reasons else 'review','blockers':reasons,
            'executable':False,'writes_target':False,
            'steps':['Confirm verified release and firmware boot evidence',
                     'Reidentify target using stable hardware identity and recheck all mounts/holders',
                     'Review backups, partition strategy, encryption and account policy',
                     'Validate installation in disposable VM before physical disk use'],
            'note':'Review only. No disk is certified empty or safe. No execution or approval mechanism exists.'}
    plan['plan_id'] = _digest(plan)
    return plan


def _validate_plan(plan):
    if not isinstance(plan, dict):
        raise ValueError('Invalid installation journal record')
    content = dict(plan)
    identifier = content.pop('plan_id', None)
    if (content.get('schema') != SCHEMA or content.get('kind') != 'install-plan'
            or content.get('executable') is not False or content.get('writes_target') is not False
            or content.get('state') not in ('review','blocked')
            or not isinstance(content.get('target'), dict)
            or not isinstance(content['target'].get('path'), str)
            or not isinstance(content.get('blockers'), list)
            or not isinstance(content.get('profile'), str)
            or identifier != _digest(content)):
        raise ValueError('Invalid installation journal record or digest mismatch')
    return identifier


def record_plan(state, plan):
    """Publish immutable, content-addressed evidence; repeat writes are idempotent."""
    identifier = _validate_plan(plan)
    directory = state/'install-plans'
    directory.mkdir(mode=0o700, parents=True, exist_ok=True)
    target = directory/(identifier+'.json')
    with tempfile.NamedTemporaryFile(mode='w', dir=directory, delete=False) as stream:
        temporary = Path(stream.name)
        try:
            json.dump(plan, stream, indent=2, sort_keys=True)
            stream.write('\n'); stream.flush(); os.fsync(stream.fileno())
            try:
                os.link(temporary, target)
            except FileExistsError:
                if json.loads(target.read_text()) != plan:
                    raise ValueError('Existing installation journal record differs')
            fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try: os.fsync(fd)
            finally: os.close(fd)
        finally:
            temporary.unlink(missing_ok=True)
    return target


def read_journal(state):
    plans = []
    for path in sorted((state/'install-plans').glob('*.json')):
        plan = json.loads(path.read_text())
        if path.stem != _validate_plan(plan):
            raise ValueError('Installation journal filename does not match digest')
        plans.append(plan)
    return {'schema':SCHEMA,'kind':'install-journal','plans':plans}


def print_report(data):
    kind = data['kind']
    if kind == 'hardware':
        print(f"XOS / HARDWARE · {data['profile']} · observed host only")
        status_line('INFO','Firmware',_safe(data['firmware']))
        for name, devices in data['devices'].items():
            status_line('INFO' if devices else 'WARN', name, _safe(', '.join(devices) if devices else 'none observed / unavailable'))
        for unit in data['services']:
            status_line('OK' if unit['status']=='active' else 'WARN',_safe(unit['unit']),_safe(unit['status']))
        if data['systemd_boot_time']:
            status_line('INFO','Boot time',_safe(data['systemd_boot_time']))
        print(data['note'])
    elif kind == 'install-journal':
        print('XOS / INSTALL JOURNAL · evidence only')
        for plan in data['plans']:
            status_line('WARN','Blocked' if plan['state']=='blocked' else 'Review',_safe(plan['plan_id'][:12]+' · '+plan['target']['path']))
        print(f"  {len(data['plans'])} recorded plan(s); no execution history")
    else:
        print(f"XOS / INSTALL PREVIEW · {data['profile']} · NO DISK WRITES")
        status_line('WARN',data['state'].upper(),_safe(data['target']['path']))
        status_line('INFO','Device',_safe(data['target']['model']))
        status_line('INFO','Plan',data['plan_id'])
        for reason in data['blockers']:
            status_line('FAIL','Blocked',reason)
        for step in data['steps']:
            status_line('INFO','Review',step)
        print(data['note'])


def report(action, path=None, as_json=False):
    if action=='hardware': data=hardware_report()
    elif action=='journal': data=read_journal(state_dir())
    else:
        data=install_plan(path)
        if action=='record': record_plan(state_dir(),data)
    if as_json: print(json.dumps(data,indent=2))
    else: print_report(data)
    # Blocked preview remains machine-readable but returns nonzero.
    return int(data.get('state')=='blocked')
