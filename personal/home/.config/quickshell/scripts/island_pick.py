#!/usr/bin/env python3
"""Shell-native file picker client; outputs a JSON result."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import time
import uuid
ROOT = Path(__file__).resolve().parents[1]

def call(tool, method, *args):
    p = subprocess.run([tool, '-p', str(ROOT / 'shell.qml'), 'ipc', 'call', 'files', method, *args], capture_output=True, text=True, timeout=5)
    if p.returncode:
        raise RuntimeError(p.stderr.strip() or 'Picker IPC failed')
    try:
        result = json.loads(p.stdout.strip().splitlines()[-1])
    except (ValueError, IndexError) as exc:
        raise RuntimeError('Invalid picker IPC response') from exc
    if not isinstance(result, dict) or result.get('ok') is not True:
        raise RuntimeError(str(result.get('error', 'Picker refused request')) if isinstance(result, dict) else 'Invalid response')
    return result

def pick(tool, mode, path, timeout, *, ipc=call, clock=time.monotonic, sleep=time.sleep):
    ticket = uuid.uuid4().hex
    started = False
    try:
        started = True
        ipc(tool, 'pick', ticket, mode, path)
        deadline = clock() + timeout
        while clock() < deadline:
            result = ipc(tool, 'result', ticket)
            state = result.get('state')
            if state == 'pending':
                sleep(.25)
                continue
            if state not in ('selected', 'cancelled'):
                raise RuntimeError('Picker request lost or invalidated')
            if state == 'selected':
                values = result.get('paths') if mode == 'files' else [result.get('path')]
                if not isinstance(values, list) or not values or len(values) > 64 or not all(isinstance(p, str) and p.startswith('/') and '\0' not in p for p in values):
                    raise RuntimeError('Invalid picker result paths')
            ipc(tool, 'acknowledge', ticket)
            started = False
            return {k:v for k,v in result.items() if k != 'ok'}
        raise TimeoutError('Picker timed out')
    finally:
        if started:
            for method in ('cancel', 'acknowledge'):
                try:
                    ipc(tool, method, ticket)
                except (RuntimeError, OSError, subprocess.SubprocessError):
                    pass

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('mode', choices=['file', 'files', 'directory'])
    p.add_argument('path', nargs='?', default=str(Path.home()))
    p.add_argument('--timeout', type=int, default=300)
    args = p.parse_args()
    if not 1 <= args.timeout <= 3600:
        p.error('timeout must be between 1 and 3600 seconds')
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool:
        p.exit(2, 'Quickshell not found\n')
    try:
        result = pick(tool, args.mode, str(Path(args.path).expanduser().absolute()), args.timeout)
        print(json.dumps(result, ensure_ascii=True))
        return 0 if result['state'] == 'selected' else 1
    except KeyboardInterrupt:
        return 130
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        print(str(exc), file=sys.stderr)
        return 2

if __name__ == '__main__':
    raise SystemExit(main())
