#!/usr/bin/env python3
"""Sample live spectrum IPC counters without recording audio or screenshots.

Reports publication rates over the measurement interval, not compositor FPS.
Does not start, reload, or modify the shell.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
COUNTERS = ('sourceFrames', 'invalidFrames', 'inactiveFrames', 'clockTicks',
            'publications', 'clockPublications', 'tailTicks', 'invalidIntervals')


def sample(tool, shell):
    result = subprocess.run([tool, '-p', str(shell), 'ipc', 'call', 'visualizer', 'status'],
                            capture_output=True, text=True, timeout=5, check=True)
    data = json.loads(result.stdout)
    if data.get('ok') is not True or not isinstance(data.get('diagnostics'), dict):
        raise ValueError('Cycle 22 visualizer diagnostics unavailable')
    return data['diagnostics']


def compare(before, after, seconds):
    if before['epoch'] != after['epoch']:
        raise ValueError('shell restarted during measurement; retry')
    if seconds <= 0:
        raise ValueError('nonpositive measurement interval')
    delta = {key: after['counters'][key] - before['counters'][key] for key in COUNTERS}
    if any(v < 0 for v in delta.values()):
        raise ValueError('counters reset during measurement; retry')
    return {'intervalSeconds': round(seconds, 3), 'counts': delta,
            'ratesPerSecond': {key: round(value / seconds, 2) for key, value in delta.items()},
            'resourcesAtEnd': after['resources'], 'sourceAgeMsAtEnd': after['sourceAgeMs'],
            'scope': 'QML data publication and clock callbacks; not compositor FPS or GPU timing'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seconds', type=float, default=5)
    parser.add_argument('--shell', type=Path, default=ROOT / 'shell.qml')
    args = parser.parse_args()
    if not 0.25 <= args.seconds <= 60:
        parser.error('--seconds must be between 0.25 and 60')
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool:
        parser.exit(1, 'Quickshell executable unavailable.\n')
    try:
        before = sample(tool, args.shell.resolve())
        start = time.monotonic()
        time.sleep(args.seconds)
        after = sample(tool, args.shell.resolve())
        print(json.dumps(compare(before, after, time.monotonic() - start), indent=2))
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as exc:
        parser.exit(1, f'Probe failed ({type(exc).__name__}); check the running Cycle 22 shell and IPC endpoint.\n')


if __name__ == '__main__':
    main()
