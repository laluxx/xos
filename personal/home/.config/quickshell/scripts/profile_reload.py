#!/usr/bin/env python3
"""Explicitly reload the current shell and measure generation readiness."""
import argparse
import json
from pathlib import Path
import shutil
import statistics
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def ipc(tool, shell, target, verb, *, timeout=5):
    result = subprocess.run(
        [tool, '-p', str(shell), 'ipc', 'call', target, verb],
        capture_output=True, text=True, timeout=timeout, check=False)
    if result.returncode:
        raise ValueError(result.stderr.strip() or f'IPC exited {result.returncode}')
    for line in reversed(result.stdout.splitlines()):
        try:
            reply = json.loads(line)
        except ValueError:
            continue
        if isinstance(reply, dict):
            if reply.get('ok') is True:
                return reply
            raise ValueError(reply.get('error', 'shell IPC rejected the request'))
    raise ValueError('shell IPC returned no JSON response')


def generation_status(tool, shell):
    reply = ipc(tool, shell, 'shell', 'generation')
    generation = reply.get('generation')
    if not isinstance(generation, str) or not generation:
        raise ValueError('shell generation endpoint is unavailable')
    return reply


def reload_once(tool, shell, *, timeout=30, interval=.1,
                monotonic=time.monotonic, sleep=time.sleep):
    before = generation_status(tool, shell)
    started = monotonic()
    request = subprocess.run(
        [tool, '-p', str(shell), 'ipc', 'call', 'shell', 'reload'],
        capture_output=True, text=True, timeout=5, check=False)
    if request.returncode:
        raise ValueError(request.stderr.strip() or f'reload request exited {request.returncode}')
    deadline = started + timeout
    last_error = None
    while monotonic() < deadline:
        try:
            after = generation_status(tool, shell)
            if after['generation'] != before['generation']:
                return {
                    'completionMs': round((monotonic() - started) * 1000, 2),
                    'generationReadyMs': after.get('generationReadyMs'),
                    'lastReloadAt': after.get('lastReloadAt'),
                }
            last_error = 'generation has not changed'
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            last_error = str(error)
        sleep(min(interval, max(0, deadline - monotonic())))
    raise TimeoutError(f'shell generation did not change within {timeout:g}s ({last_error})')


def summarize(samples):
    if not samples:
        raise ValueError('at least one reload sample is required')
    completion = [sample['completionMs'] for sample in samples]
    ready = [sample['generationReadyMs'] for sample in samples
             if isinstance(sample.get('generationReadyMs'), (int, float))]
    result = {
        'runs': len(samples),
        'medianCompletionMs': round(statistics.median(completion), 2),
        'minimumCompletionMs': round(min(completion), 2),
    }
    if ready:
        result['medianGenerationReadyMs'] = round(statistics.median(ready), 2)
    return result


def measure(tool, shell, runs=3, timeout=30):
    samples = [reload_once(tool, shell, timeout=timeout) for _ in range(runs)]
    return {'samples': samples, 'summary': summarize(samples)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true',
                        help='required; reload the current shell')
    parser.add_argument('--runs', type=int, default=3)
    parser.add_argument('--timeout', type=float, default=30)
    parser.add_argument('--shell', type=Path, default=ROOT / 'shell.qml')
    args = parser.parse_args()
    if not args.apply:
        parser.error('refusing to reload the shell without --apply')
    if not 1 <= args.runs <= 20 or not 1 <= args.timeout <= 120:
        parser.error('runs must be 1–20 and timeout 1–120 seconds')
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool:
        parser.exit(1, 'Quickshell unavailable\n')
    try:
        result = measure(tool, args.shell.resolve(), args.runs, args.timeout)
        result['shell'] = str(args.shell.resolve())
        result['scope'] = 'IPC request to a changed shell generation; includes initialization and QML cache effects'
        print(json.dumps(result, indent=2))
        return 0
    except (OSError, ValueError, TimeoutError, subprocess.SubprocessError) as error:
        print(f'Reload profile failed: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
