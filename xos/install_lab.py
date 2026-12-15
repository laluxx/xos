"""Disposable BIOS installation/reboot lab. No caller-supplied target disk."""
import hashlib
import json
import os
import re
import selectors
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from .backend import selected_manifest, selected_builder, state_dir, nix_command, export_container_iso, result_link
from .config import ROOT
from .parallel import nix_parallel_args
from .process import run_logged
from .ui import status_line

MARKERS = {'install': b'XOS_LAB_INSTALLED_V1', 'boot': b'XOS_LAB_BOOTED_V1',
           'upgrade': b'XOS_LAB_UPGRADED_V1', 'rollback': b'XOS_LAB_ROLLED_BACK_V1'}
FAILURE_MARKER = b'XOS_LAB_FAILED_V1'
CONSOLE_CSI = re.compile(rb'\x1b\[[0-?]*[ -/]*[@-~]')
LAB_FAILURE_LINES = {
    b'[FAILED] Failed to start XOS disposable installation laboratory.',
    b'[FAILED] Failed to start Verify disk boot, generation changes and persistent journal.',
    b'[DEPEND] Dependency failed for XOS disposable installation laboratory.',
    b'[DEPEND] Dependency failed for Verify disk boot, generation changes and persistent journal.',
}
MIN_FREE = 12 * 1024**3


def command(directory, image, phase):
    if phase not in MARKERS or (image is not None) != (phase == 'install'):
        raise ValueError('Invalid install-lab phase/media combination')
    disk = directory / 'disk.qcow2'
    if not stat.S_ISREG(disk.lstat().st_mode) or disk.is_symlink() or disk.stat().st_nlink != 1:
        raise ValueError('Lab disk must be a private regular file')
    if ',' in str(disk):
        raise ValueError('Lab disk path must not contain commas')
    if image is not None and (not image.is_file() or image.resolve().suffix != '.iso' or image.resolve() == disk.resolve()):
        raise ValueError('Lab media must be a regular ISO file')
    binary = shutil.which('qemu-system-x86_64')
    if not binary:
        raise ValueError('QEMU unavailable')
    # QEMU's implicit PC floppy appears as fd0 TYPE=disk in Linux, even
    # without media. Declare devices explicitly; never relax the disk guard.
    args = [binary, '-nodefaults', '-vga', 'virtio', '-accel', 'kvm' if os.access('/dev/kvm',os.R_OK|os.W_OK) else 'tcg',
            '-m','4096','-smp','2','-nic','none','-display','none','-monitor','none',
            '-serial','stdio','-no-reboot','-boot','d' if image else 'c',
            '-drive',f'if=none,id=lab,format=qcow2,file={disk}',
            '-device','virtio-blk-pci,drive=lab,serial=xos-install-lab',
            '-fw_cfg',f'name=opt/xos/install-lab,string={phase}']
    if image is not None:
        args += ['-cdrom',str(image.resolve())]
    return args


def probe(args, marker, timeout, log):
    """Require an exact, newline-terminated marker AND clean guest exit."""
    deadline = time.monotonic() + timeout
    found = False
    tail = b''
    overflow = False
    with log.open('wb') as stream:
        child = subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,start_new_session=True)
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(child.stdout,selectors.EVENT_READ)
                while time.monotonic() < deadline:
                    for key,_ in selector.select(min(.25,max(0,deadline-time.monotonic()))):
                        data = os.read(key.fd,65536)
                        if not data:
                            selector.unregister(key.fileobj)
                            remaining = max(0,deadline-time.monotonic())
                            try: code = child.wait(timeout=remaining)
                            except subprocess.TimeoutExpired: return 124
                            return (code if code > 0 else 1) if code else (0 if found else 1)
                        stream.write(data); stream.flush()
                        # Parent's normal renderer sanitizes terminal control characters.
                        print(data.decode(errors='replace'),end='',flush=True)
                        lines = data.split(b'\n')
                        for line in lines[:-1]:
                            if not overflow and len(tail) + len(line) <= 4096:
                                complete = (tail + line).rstrip(b'\r')
                                if complete == FAILURE_MARKER or CONSOLE_CSI.sub(b'', complete).strip() in LAB_FAILURE_LINES:
                                    return 1
                                found |= complete == marker
                            tail = b''
                            overflow = False
                        if len(tail) + len(lines[-1]) > 4096:
                            overflow = True
                            tail = b''
                        elif not overflow:
                            tail += lines[-1]
            return 124
        finally:
            if child.poll() is None:
                try: os.killpg(child.pid,signal.SIGTERM)
                except ProcessLookupError: pass
                try: child.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    os.killpg(child.pid,signal.SIGKILL); child.wait()
            child.stdout.close()


def exercise(state, image, profile, timeout):
    if timeout <= 0 or not re.fullmatch(r'[a-z][a-z0-9-]*',profile):
        raise ValueError('Invalid install lab profile or timeout')
    if shutil.disk_usage(state).free < MIN_FREE:
        raise ValueError('Install lab needs at least 12 GiB free in workspace state (sparse disk grows during installation)')
    with image.open('rb') as stream: digest = hashlib.file_digest(stream,'sha256').hexdigest()
    evidence = state/'install-lab'; evidence.mkdir(parents=True,exist_ok=True)
    record = Path(tempfile.mkdtemp(prefix=profile+'-',dir=evidence))
    report = {'schema':1,'kind':'install-lab','profile':profile,'media_sha256':digest,
              'firmware':'bios','started_unix_ns':time.time_ns(),
              'flake_lock_sha256':hashlib.sha256((ROOT/'flake.lock').read_bytes()).hexdigest(),
              'scope':'disposable VM only; no physical installation certification',
              'stages':[],'ok':False}
    from .generations import publish
    publish(record, report)
    def stage(name, fn):
        status_line('START',name)
        start=time.monotonic(); error=None
        try: code=fn()
        except (OSError,ValueError,subprocess.TimeoutExpired) as exc:
            code=124 if isinstance(exc,subprocess.TimeoutExpired) else 1
            error=str(exc)
        except KeyboardInterrupt:
            code=130
            error='interrupted'
        report['stages'].append({'stage':name,'exit_code':code,'wall_seconds':round(time.monotonic()-start,6), 'error':error})
        publish(record, report)
        status_line('PASS' if code == 0 else 'FAIL',name,f'exit {code}')
        if error: print('XOS / '+error,flush=True)
        return code
    try:
        with tempfile.TemporaryDirectory(prefix='disk-',dir=record) as tmp:
            directory=Path(tmp); disk=directory/'disk.qcow2'
            code=stage('Create disposable disk',lambda: subprocess.run([shutil.which('qemu-img'),'create','-f','qcow2',str(disk),'32G'],timeout=30).returncode)
            if code: return code
            for phase in MARKERS:
                code=stage(phase,lambda: probe(command(directory,image if phase=='install' else None,phase),MARKERS[phase],timeout,record/(phase+'.log')))
                if code: return code
        report['ok']=True
        return 0
    finally:
        report['finished_unix_ns']=time.time_ns()
        publish(record, report)
        print(f'XOS / install lab evidence: {record}',flush=True)


def run(mode='regression'):
    if mode not in ('regression', 'live', 'demo'):
        raise ValueError('Unknown installation lab mode')
    if not shutil.which('qemu-img') or not shutil.which('qemu-system-x86_64'):
        raise ValueError('QEMU and qemu-img are required for the install lab')
    builder=selected_builder()
    profile=selected_manifest()['profile']; state=state_dir(); state.mkdir(parents=True,exist_ok=True)
    timeout=int(os.environ.get('XOS_INSTALL_LAB_TIMEOUT','1200'))
    if timeout < 1: raise ValueError('XOS_INSTALL_LAB_TIMEOUT must be positive')
    if shutil.disk_usage(state).free < MIN_FREE: raise ValueError('Install lab needs at least 12 GiB workspace free space')
    link=result_link(state,'install-lab',profile,builder)
    args=nix_command(builder=builder)+['build','--no-update-lock-file','--print-build-logs','--log-format','internal-json']+nix_parallel_args()+['--out-link',str(link),f'path:{ROOT}#install-lab-{profile}']
    code=run_logged(args,'BUILD INSTALL LAB',state/'logs/install-lab-build.log',cwd=ROOT)
    if code: return code
    images=(export_container_iso(link,state,destination=state/'install-lab-media'/profile)
            if builder == 'container' else list((link/'iso').glob('*.iso')))
    if len(images)!=1: raise ValueError('Expected exactly one dedicated installation lab ISO')
    module = 'xos.install_lab' if mode == 'regression' else 'xos.live_install'
    extra = ['--visible'] if mode == 'demo' else []
    return run_logged([sys.executable,'-u','-B','-m',module,str(images[0]),*extra], 'INSTALL / REBOOT LAB',state/'logs/install-lab.log',cwd=ROOT)


if __name__=='__main__':
    def interrupt(signum,frame): raise KeyboardInterrupt
    signal.signal(signal.SIGTERM,interrupt)
    try:
        # Only the Make route constructs the lab media; never accept a disk path.
        if len(sys.argv)!=2: raise ValueError('Expected dedicated lab ISO')
        sys.exit(exercise(state_dir(),Path(sys.argv[1]),selected_manifest()['profile'],int(os.environ.get('XOS_INSTALL_LAB_TIMEOUT','1200'))))
    except (OSError,ValueError,subprocess.TimeoutExpired) as error:
        print(f'XOS / {error}',file=sys.stderr); sys.exit(1)
    except KeyboardInterrupt:
        sys.exit(130)
