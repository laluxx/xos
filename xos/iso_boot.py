"""Bounded, diskless BIOS/UEFI live-media smoke test; not a full desktop certification."""
import os
import json
import selectors
import shutil
import subprocess
import sys
import time
import socket
import tempfile
import signal
from pathlib import Path

MARKER = b'XOS_LIVE_READY_V1'


def firmware_args(directory):
    code, variables = os.environ.get('XOS_OVMF_CODE'), os.environ.get('XOS_OVMF_VARS')
    if bool(code) != bool(variables):
        raise ValueError('Set both XOS_OVMF_CODE and XOS_OVMF_VARS')
    pairs = [(code, variables)] if code else [
        ('/usr/share/edk2/x64/OVMF_CODE.4m.fd', '/usr/share/edk2/x64/OVMF_VARS.4m.fd'),
        ('/usr/share/OVMF/OVMF_CODE_4M.fd', '/usr/share/OVMF/OVMF_VARS_4M.fd'),
        ('/usr/share/edk2/ovmf/OVMF_CODE.fd', '/usr/share/edk2/ovmf/OVMF_VARS.fd'),
        ('/usr/share/OVMF/OVMF_CODE.fd', '/usr/share/OVMF/OVMF_VARS.fd'),
    ]
    for code, variables in pairs:
        if Path(code).is_file() and Path(variables).is_file():
            if ',' in str(code) or ',' in str(directory):
                raise ValueError('OVMF paths must not contain commas')
            private = directory / 'OVMF_VARS.fd'
            shutil.copyfile(variables, private)
            private.chmod(0o600)
            return ['-drive', f'if=pflash,format=raw,unit=0,readonly=on,file={Path(code).resolve()}',
                    '-drive', f'if=pflash,format=raw,unit=1,file={private}']
    raise ValueError('OVMF firmware unavailable; install edk2/ovmf or set XOS_OVMF_CODE and XOS_OVMF_VARS')


def qemu_command(image, monitor=None, firmware=None):
    binary = shutil.which('qemu-system-x86_64')
    if not binary:
        raise ValueError('qemu-system-x86_64 unavailable')
    accel = 'kvm' if os.access('/dev/kvm', os.R_OK | os.W_OK) else 'tcg'
    command = [binary, '-accel', accel, '-m', '4096', '-smp', '2', '-boot', 'd',
            '-cdrom', str(image), '-snapshot', '-nic', 'none', '-display', 'none',
            '-serial', 'stdio', '-monitor', 'none', '-no-reboot']
    if firmware is not None:
        command += ['-machine', 'q35'] + firmware
    if monitor is not None:
        command += ['-qmp', f'unix:{monitor},server=on,wait=off']
    return command


def capture_screen(monitor, destination):
    try:
        with socket.socket(socket.AF_UNIX) as client:
            client.settimeout(3)
            client.connect(str(monitor))
            stream = client.makefile('rwb')
            json.loads(stream.readline())
            for command in ({'execute': 'qmp_capabilities'},
                            {'execute': 'screendump', 'arguments': {'filename': str(destination), 'format': 'png'}}):
                stream.write(json.dumps(command).encode() + b'\n'); stream.flush()
                while True:
                    reply = json.loads(stream.readline())
                    if 'error' in reply:
                        raise ValueError(str(reply['error']))
                    if 'return' in reply:
                        break
        return Path(destination).is_file()
    except (OSError, ValueError):
        return False


def probe_command(command, timeout, monitor=None, screenshot=None):
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True)
    def interrupt(signum, frame):
        raise KeyboardInterrupt
    previous = signal.signal(signal.SIGTERM, interrupt)
    interrupted = False
    tail = b''
    deadline = time.monotonic() + timeout
    try:
        with selectors.DefaultSelector() as selector:
            selector.register(process.stdout, selectors.EVENT_READ)
            while time.monotonic() < deadline:
                for key, _ in selector.select(min(.25, max(0, deadline-time.monotonic()))):
                    data = os.read(key.fd, 65536)
                    if not data:
                        print('\nXOS / boot exited before readiness marker', flush=True)
                        return 1
                    print(data.decode(errors='replace'), end='', flush=True)
                    tail = tail + data
                    # Match an exact line, not arbitrary serial output containing the token.
                    if any(line.strip() == MARKER or line.rstrip(b'\r').endswith(b'\x1b\\' + MARKER) for line in tail.split(b'\n')[:-1]):
                        print('\nXOS / live media reached service readiness', flush=True)
                        return 0
                    tail = tail.rsplit(b'\n',1)[-1][-4096:]
        print('\nXOS / ISO boot readiness timed out', flush=True)
        return 124
    except KeyboardInterrupt:
        interrupted = True
        raise
    finally:
        if not interrupted and monitor is not None and screenshot is not None:
            if capture_screen(monitor, screenshot):
                print(f'\nXOS / guest framebuffer: {screenshot}', flush=True)
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            process.wait(timeout=1)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
        process.stdout.close()
        signal.signal(signal.SIGTERM, previous)


def main():
    from .readiness import verify_iso, record_boot
    from .backend import selected_manifest, state_dir
    firmware = sys.argv[1] if len(sys.argv) > 1 else 'bios'
    if firmware not in {'bios', 'uefi'}:
        raise ValueError('Unknown firmware mode')
    profile = selected_manifest()['profile']
    state = state_dir()
    images = verify_iso(state, profile)
    timeout = int(os.environ.get('XOS_ISO_BOOT_TIMEOUT', '360'))
    if timeout < 1:
        raise ValueError('XOS_ISO_BOOT_TIMEOUT must be positive')
    for image in images:
        print(f'XOS / {firmware.upper()} ISO SMOKE · {image["path"]}', flush=True)
        destination = state / 'artifacts' / ('iso-' + image['sha256'][:16] + '-' + firmware + '.png')
        destination.parent.mkdir(parents=True, exist_ok=True)
        started = time.monotonic()
        with tempfile.TemporaryDirectory(prefix='xos-iso-') as temporary:
            monitor = Path(temporary) / 'qmp.sock'
            args = firmware_args(Path(temporary)) if firmware == 'uefi' else None
            code = probe_command(qemu_command(image['path'], monitor, args), timeout, monitor, destination)
        record_boot(state, profile, image['sha256'], firmware, code, time.monotonic()-started)
        if code:
            return code
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        print(f'XOS / {error}', file=sys.stderr)
        sys.exit(1)
