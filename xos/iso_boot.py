"""Bounded, diskless BIOS live-media smoke test; not a full desktop certification."""
import os
import selectors
import shutil
import subprocess
import sys
import time

MARKER = b'XOS_LIVE_READY_V1'


def qemu_command(image):
    binary = shutil.which('qemu-system-x86_64')
    if not binary:
        raise ValueError('qemu-system-x86_64 unavailable')
    accel = 'kvm' if os.access('/dev/kvm', os.R_OK | os.W_OK) else 'tcg'
    return [binary, '-accel', accel, '-m', '4096', '-smp', '2', '-boot', 'd',
            '-cdrom', str(image), '-snapshot', '-nic', 'none', '-display', 'none',
            '-serial', 'stdio', '-monitor', 'none', '-no-reboot']


def probe_command(command, timeout):
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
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
                    if any(line.strip() == MARKER for line in tail.split(b'\n')[:-1]):
                        print('\nXOS / live media reached service readiness', flush=True)
                        return 0
                    tail = tail.rsplit(b'\n',1)[-1][-4096:]
        print('\nXOS / ISO boot readiness timed out', flush=True)
        return 124
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill(); process.wait()
        process.stdout.close()


def main():
    from .readiness import verify_iso
    images = verify_iso()
    timeout = int(os.environ.get('XOS_ISO_BOOT_TIMEOUT', '360'))
    if timeout < 1:
        raise ValueError('XOS_ISO_BOOT_TIMEOUT must be positive')
    for image in images:
        print('XOS / BIOS ISO SMOKE · '+image['path'], flush=True)
        code = probe_command(qemu_command(image['path']), timeout)
        if code:
            return code
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        print(f'XOS / {error}', file=sys.stderr)
        sys.exit(1)
