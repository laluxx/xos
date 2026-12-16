"""Install the release ISO onto one private QCOW2, then boot that disk in UEFI."""
import hashlib
import json
import os
from pathlib import Path
import selectors
import shutil
import signal
import stat
import subprocess
import tempfile
import time

from .backend import state_dir
from .iso_boot import firmware_args, capture_screen


def command(directory, disk, image, monitor, phase):
    if phase not in ('install','verify') or (image is not None) != (phase == 'install'):
        raise ValueError('Invalid laptop test phase')
    metadata=disk.lstat()
    if (not stat.S_ISREG(metadata.st_mode) or disk.is_symlink() or metadata.st_nlink != 1
            or ',' in str(disk) or disk.suffix != '.qcow2'):
        raise ValueError('The laptop test requires its private regular QCOW2')
    args=['qemu-system-x86_64','-nodefaults','-vga','virtio','-machine','q35',
          '-accel','kvm' if os.access('/dev/kvm',os.R_OK|os.W_OK) else 'tcg',
          '-m','6144','-smp','4','-nic','none','-display','none','-monitor','none',
          '-serial','stdio','-no-reboot','-boot','d' if image else 'c',
          '-drive',f'if=none,id=xos,format=qcow2,file={disk}',
          '-device','virtio-blk-pci,drive=xos,serial=xos-laptop-test',
          '-fw_cfg',f'name=opt/xos/laptop-test,string={phase}',
          '-qmp',f'unix:{monitor},server=on,wait=off']+firmware_args(directory)
    if image: args+=['-cdrom',str(image)]
    return args


def probe(args, directory, monitor, marker, timeout):
    deadline=time.monotonic()+timeout
    found=None; tail=b''
    with (directory/'serial.log').open('wb') as log:
        child=subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,start_new_session=True)
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(child.stdout,selectors.EVENT_READ)
                while time.monotonic()<deadline:
                    for key,_ in selector.select(.25):
                        data=os.read(key.fd,65536)
                        if not data: return 1
                        log.write(data);log.flush()
                        tail+=data
                        lines=tail.split(b'\n');tail=lines.pop()[-4096:]
                        for line in lines:
                            if line.rstrip(b'\r') == b'XOS_LAPTOP_FAILED_V1': return 1
                            if line.rstrip(b'\r') == marker: found=time.monotonic()
                    if child.poll() is not None: return 1
                    if found and time.monotonic()-found >= 8:
                        if not capture_screen(monitor,directory/'desktop.png'):
                            raise ValueError('Cannot capture the actual live/installed desktop')
                        return 0
            return 124
        finally:
            if child.poll() is None:
                os.killpg(child.pid,signal.SIGTERM)
                try:child.wait(timeout=5)
                except subprocess.TimeoutExpired:os.killpg(child.pid,signal.SIGKILL);child.wait()
            child.stdout.close()


def exercise():
    from .readiness import verify_iso
    from .config import ROOT
    state=state_dir()
    release=verify_iso(state,'personal')[0]
    image=Path(release['path'])
    if shutil.disk_usage(state).free < 24*1024**3: raise ValueError('Laptop installation test needs 24 GiB free')
    parent=state/'laptop-test';parent.mkdir(exist_ok=True)
    record=Path(tempfile.mkdtemp(prefix='personal-',dir=parent))
    report={'schema':1,'kind':'laptop-installation','scope':'one disposable QCOW2; no physical disk passthrough',
            'media_sha256':release['sha256'],
            'flake_lock_sha256':hashlib.sha256((ROOT/'flake.lock').read_bytes()).hexdigest(),
            'firmware':'uefi','ok':False,'stages':[]}
    try:
        with tempfile.TemporaryDirectory(prefix='disk-',dir=record) as tmp:
            disk=Path(tmp)/'laptop.qcow2'
            subprocess.run(['qemu-img','create','-f','qcow2',str(disk),'40G'],check=True,capture_output=True)
            for phase,marker in [('install',b'XOS_LAPTOP_INSTALLED_V1'),('verify',b'XOS_LAPTOP_BOOTED_V1')]:
                directory=record/phase;directory.mkdir()
                with tempfile.TemporaryDirectory(prefix='xos-laptop-') as sockets:
                    monitor=Path(sockets)/'qmp'
                    start=time.monotonic()
                    code=probe(command(directory,disk,image if phase=='install' else None,monitor,phase),
                               directory,monitor,marker,int(os.environ.get('XOS_LAPTOP_TEST_TIMEOUT','1200')))
                    report['stages'].append({'phase':phase,'exit_code':code,'seconds':round(time.monotonic()-start,3)})
                    print(f'XOS / laptop {phase} / exit {code} / {directory}',flush=True)
                    if code: return code
            report['ok']=True
            return 0
    finally:
        (record/'summary.json').write_text(json.dumps(report,indent=2)+'\n')
        print('XOS / laptop test evidence: '+str(record),flush=True)
