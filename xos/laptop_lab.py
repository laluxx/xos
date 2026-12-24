"""Install the release ISO the way its owner does, then boot that disk alone.

The guest is an ordinary UEFI laptop: an NVMe disk that already holds another
system, the ISO on USB, and a keyboard. Nothing tells the live system it is
under test. The probe types a password into the installer and presses Enter.
The installed disk then boots with a network, loses it for a while during the
download, and must still turn itself into the complete desktop.
"""
import hashlib
import json
import os
from pathlib import Path
import selectors
import shutil
import signal
import socket
import stat
import subprocess
import tempfile
import time
import zlib

from .backend import selected_manifest, state_dir
from .iso_boot import firmware_args, capture_screen


PASSWORD='x' # The shortest one install.mon accepts.
STARTED,INSTALLED,BOOTED=b'==> Check this machine',b'XOS_LAPTOP_INSTALLED_V1',b'XOS_LAPTOP_BOOTED_V1'
LIVE=b'XOS_LIVE_READY_V1'
DOWNLOADING,READY=b'==> Download your desktop',b'XOS_DESKTOP_READY_V1'
FIRMWARE_STUCK=75
PHASES=('install','finish','verify')


def command(directory, disk, image, monitor, phase):
    if phase not in PHASES or (image is not None) != (phase == 'install'):
        raise ValueError('Invalid laptop test phase')
    metadata=disk.lstat()
    if (not stat.S_ISREG(metadata.st_mode) or disk.is_symlink() or metadata.st_nlink != 1
            or ',' in str(disk) or disk.suffix != '.raw'):
        raise ValueError('The laptop test requires its private regular disk image')
    args=['qemu-system-x86_64','-nodefaults','-vga','none',
          # The installer is drawn in software, so test it on a dense laptop panel.
          '-device','virtio-vga'+(',xres=2880,yres=1800' if phase != 'verify' else ''),'-machine','q35',
          # A USB-C screen on a second graphics chip.
          '-device','virtio-gpu-pci,id=second,xres=1920,yres=1080',
          '-accel','kvm' if os.access('/dev/kvm',os.R_OK|os.W_OK) else 'tcg',
          '-m','4096','-smp','6',*(['-netdev','user,id=net','-device','virtio-net-pci,id=lan,netdev=net'] if phase == 'finish' else ['-nic','none']),'-display','none','-monitor','none',
          # The owner's laptop starts in 2023, when no current certificate is valid.
          '-rtc','base=2023-05-15T00:20:27',
          '-serial','stdio','-no-reboot',
          '-drive',f'if=none,id=xos,format=raw,file={disk},discard=unmap,cache=unsafe',
          # Laptops put the disk behind a PCIe port, not on the root bus.
          '-device','pcie-root-port,id=diskport,chassis=1','-device','nvme,drive=xos,serial=XOS-LAPTOP,bus=diskport',
          '-device','qemu-xhci','-device','usb-kbd','-device','usb-tablet',
          '-qmp',f'unix:{monitor},server=on,wait=off']+firmware_args(directory)
    if image:
        args+=['-drive',f'if=none,id=usb,format=raw,readonly=on,file={image}',
               # OVMF intermittently fails to read any stick behind emulated xHCI,
               # including images that boot on hardware. EHCI is reliable.
               '-device','usb-ehci,id=stick',
               '-device','usb-storage,drive=usb,bus=stick.0,removable=on,bootindex=0']
    elif phase == 'verify': args+=['-fw_cfg','name=opt/xos/laptop-test,string=verify']
    return args


def occupied_disk(path):
    """A sparse disk with another system's partitions, so erasure is exercised."""
    with path.open('wb') as stream: stream.truncate(40*1024**3)
    subprocess.run(['sfdisk','--quiet',str(path)],check=True,text=True,capture_output=True,
                   input='label: gpt\nsize=1GiB, type=U, name=OLD_EFI\ntype=L, name=OLD_ROOT\n')
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        old=Path(tmp)/'old'
        with old.open('wb') as stream: stream.truncate(1024**3)
        subprocess.run(['mkfs.ext4','-q','-F','-L','OLD_ROOT',str(old)],check=True,capture_output=True)
        subprocess.run(['dd',f'if={old}',f'of={path}','bs=1M','seek=1025','conv=notrunc,sparse','status=none'],check=True)


def qmp(monitor, *requests, pause=0):
    with socket.socket(socket.AF_UNIX) as client:
        client.settimeout(5); client.connect(str(monitor)); stream=client.makefile('rwb')
        json.loads(stream.readline())
        def send(row):
            stream.write(json.dumps(row).encode()+b'\n'); stream.flush()
            while True:
                reply=json.loads(stream.readline())
                if 'error' in reply: raise ValueError(str(reply['error']))
                if 'return' in reply: return
        send({'execute':'qmp_capabilities'})
        for request in requests:
            send(request); time.sleep(pause)


def press(monitor, *keys):
    """Send real key presses through QEMU's USB keyboard."""
    qmp(monitor,*[{'execute':'send-key','arguments':{'keys':[{'type':'qcode','data':part} for part in key.split('+')]}}
                  for key in keys],pause=.13)


def cable(monitor, connected):
    qmp(monitor,{'execute':'set_link','arguments':{'name':'lan','up':connected}})


def lit(png):
    """Whether a screenshot shows a picture rather than a blank screen."""
    data=b''; at=8
    while at+8 <= len(png):
        size=int.from_bytes(png[at:at+4],'big')
        if png[at+4:at+8] == b'IDAT': data+=png[at+8:at+8+size]
        at+=size+12
    return len(set(zlib.decompress(data))) > 32


def probe(args, directory, monitor, phase, timeout):
    deadline=time.monotonic()+timeout
    seen={}; tail=b''; asked=0; pictured=False; began=time.monotonic(); loader=b''
    child=subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,start_new_session=True)
    def picture(name):
        if not capture_screen(monitor,directory/name): raise ValueError('Cannot capture the guest screen')
        second=directory/name.replace('.png','-second.png')
        qmp(monitor,{'execute':'screendump','arguments':{'filename':str(second),'format':'png','device':'second'}})
        for path in (directory/name,second):
            if not lit(path.read_bytes()): raise ValueError('The second screen is black' if path == second else 'The screen is black')
    try:
        with (directory/'serial.log').open('wb') as log, selectors.DefaultSelector() as selector:
            selector.register(child.stdout,selectors.EVENT_READ)
            while time.monotonic()<deadline:
                now=time.monotonic()
                for key,_ in selector.select(.25):
                    data=os.read(key.fd,65536)
                    if not data:
                        # -no-reboot turns the accepted Reboot offer into a clean exit.
                        return 0 if ('reboot' in seen or READY in seen) and child.wait(timeout=10) == 0 else 1
                    log.write(data);log.flush();tail+=data
                    if b'BdsDxe: starting' not in loader: loader=(loader+data)[-65536:]
                    *lines,tail=tail.split(b'\n');tail=tail[-4096:]
                    for line in lines:
                        for marker in (LIVE,STARTED,INSTALLED,BOOTED,DOWNLOADING,READY):
                            if line.rstrip(b'\r').endswith(marker): seen.setdefault(marker,now)
                        if b'XOS / installer request stopped' in line: return 1
                if b'BdsDxe: starting' not in loader:
                    if now-began > 45: return FIRMWARE_STUCK
                    continue
                if phase == 'verify':
                    if BOOTED in seen and now-seen[BOOTED] >= 8:
                        picture('desktop.png'); return 0
                    continue
                if phase == 'finish':
                    if DOWNLOADING in seen:
                        waited=now-seen[DOWNLOADING]
                        if waited >= 40 and 'cut' not in seen:
                            picture('downloading.png'); cable(monitor,False); seen['cut']=now
                        if 'cut' in seen and waited >= 85 and 'joined' not in seen:
                            picture('offline.png'); cable(monitor,True); seen['joined']=now
                    if READY in seen and 'pictured' not in seen:
                        picture('ready.png'); seen['pictured']=now
                    continue
                if LIVE in seen and STARTED not in seen and now-max(seen[LIVE]+6,asked) >= 8:
                    # The island opens itself; retyping replaces an early attempt.
                    if asked == 0: picture('review.png')
                    press(monitor,'ctrl+a',*PASSWORD,'ret'); asked=time.monotonic()
                if STARTED in seen and not pictured and now-seen[STARTED] >= 40:
                    picture('installing.png'); pictured=True
                if INSTALLED in seen and 'reboot' not in seen and now-seen[INSTALLED] >= 10:
                    # Ignored for ten seconds, the offer must still be waiting.
                    picture('desktop.png'); press(monitor,'ret'); seen['reboot']=now
                if 'reboot' in seen and now-seen['reboot'] > 90: return 1
        return 124
    finally:
        if child.poll() is None:
            os.killpg(child.pid,signal.SIGTERM)
            try:child.wait(timeout=5)
            except subprocess.TimeoutExpired:os.killpg(child.pid,signal.SIGKILL);child.wait()
        child.stdout.close()


def attempt(build, directory, monitor, phase, timeout):
    """Start again only when the emulated firmware never started the medium.

    OVMF intermittently reports "Not Found" for media that boot from identical
    copies. Nothing of XOS has run by then; every restart is recorded.
    """
    for restarts in range(3):
        monitor.unlink(missing_ok=True)
        code=probe(build(),directory,monitor,phase,timeout)
        if code != FIRMWARE_STUCK: break
        log=directory/'serial.log'
        if log.exists(): log.rename(directory/f'firmware-stuck-{restarts+1}.log')
    return code,restarts


def exercise():
    from .readiness import verify_iso
    from .config import ROOT
    state=state_dir()
    profile=selected_manifest()['profile']
    release=verify_iso(state,profile)[0]
    image=Path(release['path'])
    if shutil.disk_usage(state).free < 44*1024**3: raise ValueError('Laptop installation test needs 44 GiB free')
    parent=state/'laptop-test';parent.mkdir(exist_ok=True)
    record=Path(tempfile.mkdtemp(prefix=profile+'-',dir=parent))
    report={'schema':1,'kind':'laptop-installation','scope':'keyboard-driven install, networked first boot and offline desktop on one disposable NVMe image; no physical disk passthrough',
            'media_sha256':release['sha256'],
            'flake_lock_sha256':hashlib.sha256((ROOT/'flake.lock').read_bytes()).hexdigest(),
            'firmware':'uefi','ok':False,'stages':[]}
    try:
        with tempfile.TemporaryDirectory(prefix='disk-',dir=record) as tmp:
            disk=Path(tmp)/'laptop.raw'
            occupied_disk(disk)
            for phase in PHASES:
                directory=record/phase;directory.mkdir()
                with tempfile.TemporaryDirectory(prefix='xos-laptop-') as sockets:
                    monitor=Path(sockets)/'qmp'
                    start=time.monotonic()
                    code,restarts=attempt(lambda:command(directory,disk,image if phase=='install' else None,monitor,phase),
                               directory,monitor,phase,int(os.environ.get('XOS_LAPTOP_TEST_TIMEOUT','3600')))
                    report['stages'].append({'phase':phase,'exit_code':code,'firmware_restarts':restarts,'seconds':round(time.monotonic()-start,3)})
                    print(f'XOS / laptop {phase} / exit {code} / {directory}',flush=True)
                    if code: return code
            report['ok']=True
            return 0
    finally:
        (record/'summary.json').write_text(json.dumps(report,indent=2)+'\n')
        print('XOS / laptop test evidence: '+str(record),flush=True)
