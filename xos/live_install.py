"""Observe an actual disposable live installation without rebooting the guest."""
import json
import hashlib
import os
import selectors
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from .backend import selected_manifest, state_dir
from .config import ROOT
from .install_lab import command, MARKERS, FAILURE_MARKER, LAB_FAILURE_LINES, CONSOLE_CSI, MIN_FREE
from .iso_boot import capture_screen


def observe(args, directory, monitor, timeout, settle=5, visible=False):
    deadline = time.monotonic() + timeout
    installed = None
    tail = b''
    overflow = False
    with (directory/'serial.log').open('wb') as log:
        child = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(child.stdout, selectors.EVENT_READ)
                while time.monotonic() < deadline:
                    for key, _ in selector.select(.25):
                        raw = os.read(key.fd, 65536)
                        if not raw:
                            return 1
                        log.write(raw); log.flush()
                        for piece in raw.splitlines(keepends=True):
                            if len(tail) + len(piece) > 4096:
                                overflow = True
                            if not overflow:
                                tail += piece
                            if piece.endswith(b'\n'):
                                line = tail.rstrip(b'\r\n')
                                if not overflow and (line == FAILURE_MARKER or CONSOLE_CSI.sub(b'', line).strip() in LAB_FAILURE_LINES):
                                    return 1
                                if not overflow and line == MARKERS['install']:
                                    installed = time.monotonic()
                                tail = b''; overflow = False
                    if child.poll() is not None:
                        return 1
                    if installed is not None and time.monotonic() - installed >= settle:
                        if not capture_screen(monitor, directory/'live-complete.png'):
                            raise ValueError('Cannot capture the completed live desktop')
                        print('PASS / installed; ignored reboot offer retained the live VM', flush=True)
                        if visible:
                            return 0 if child.wait() == 0 else 1
                        return 0
            return 124
        finally:
            if child.poll() is None:
                os.killpg(child.pid, signal.SIGTERM)
                try: child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    os.killpg(child.pid, signal.SIGKILL); child.wait()
            child.stdout.close()


def exercise(image, visible=False):
    state = state_dir()
    if not selected_manifest()['desktop']:
        raise ValueError('The live island requires a desktop profile, for example PROFILE=pixel')
    if visible and not (os.environ.get('WAYLAND_DISPLAY') or os.environ.get('DISPLAY')):
        raise ValueError('The visible demo needs a desktop; use make test ARGS=--installer-live headlessly')
    if shutil.disk_usage(state).free < MIN_FREE:
        raise ValueError('Live installer demonstration requires 12 GiB free')
    destination = state/'live-install'; destination.mkdir(exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix=selected_manifest()['profile']+'-', dir=destination))
    with image.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    report = {'schema': 1, 'scope': 'disposable VM only', 'completion': 'offer-reboot', 'ok': False,
              'profile': selected_manifest()['profile'], 'media_sha256': digest,
              'flake_lock_sha256': hashlib.sha256((ROOT/'flake.lock').read_bytes()).hexdigest(),
              'started_unix_ns': time.time_ns()}
    try:
        with tempfile.TemporaryDirectory(prefix='disk-', dir=directory) as diskdir, tempfile.TemporaryDirectory(prefix='xos-live-') as sockets:
            diskdir = Path(diskdir)
            subprocess.run(['qemu-img', 'create', '-f', 'qcow2', str(diskdir/'disk.qcow2'), '32G'], check=True, capture_output=True)
            args = command(diskdir, image, 'install')
            args += ['-fw_cfg', 'name=opt/xos/install-ui,string=offer',
                     '-qmp', f'unix:{sockets}/qmp,server=on,wait=off']
            if visible:
                args[args.index('-display')+1] = 'gtk'
            code = observe(args, directory, Path(sockets)/'qmp', int(os.environ.get('XOS_INSTALL_LAB_TIMEOUT', '1200')), visible=visible)
            report.update(ok=code == 0, exit_code=code)
            return code
    finally:
        report['finished_unix_ns'] = time.time_ns()
        (directory/'summary.json').write_text(json.dumps(report, indent=2)+'\n')
        print(f'XOS / live installation evidence: {directory}', flush=True)


if __name__ == '__main__':
    def interrupt(signum, frame): raise KeyboardInterrupt
    signal.signal(signal.SIGTERM, interrupt)
    try:
        if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != '--visible'):
            raise ValueError('Expected dedicated lab ISO and optional --visible')
        sys.exit(exercise(Path(sys.argv[1]), len(sys.argv) == 3))
    except KeyboardInterrupt:
        sys.exit(130)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f'XOS / {error}', file=sys.stderr); sys.exit(1)
