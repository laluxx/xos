#!/usr/bin/env python3
"""Measure the exact running shell's Linux process CPU and RSS, without changes."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]


def status(tool, shell):
    reply = subprocess.run([tool, '-p', str(shell), 'ipc', 'call', 'performance', 'status'],
                           capture_output=True, text=True, timeout=5, check=True)
    data = json.loads(reply.stdout)
    if data.get('ok') is not True or type(data.get('pid')) is not int or data['pid'] <= 0:
        raise ValueError('Cycle 28 performance endpoint unavailable')
    return data


def proc(pid):
    # stat comm can contain spaces and parentheses; split after last ')'.
    fields = Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()
    return {'ticks': int(fields[11]) + int(fields[12]), 'start': int(fields[19]),
            'rssBytes': int(fields[21]) * os.sysconf('SC_PAGE_SIZE')}


def compare(first, last, seconds, hz):
    if first['start'] != last['start'] or last['ticks'] < first['ticks'] or seconds <= 0:
        raise ValueError('Process changed during measurement')
    return {'intervalSeconds': round(seconds, 3),
            'cpuPercentOneCore': round((last['ticks'] - first['ticks']) / hz / seconds * 100, 2),
            'rssStartMiB': round(first['rssBytes'] / 1048576, 2),
            'rssEndMiB': round(last['rssBytes'] / 1048576, 2)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seconds', type=float, default=5)
    parser.add_argument('--label', default='unspecified', help='local measurement label, e.g. idle or gaming')
    parser.add_argument('--shell', type=Path, default=ROOT / 'shell.qml')
    args = parser.parse_args()
    if not .25 <= args.seconds <= 60: parser.error('Use 0.25–60 seconds')
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool: parser.exit(1, 'Quickshell unavailable\n')
    try:
        before = status(tool, args.shell.resolve())
        first = proc(before['pid']); start = time.monotonic()
        samples = [first]
        deadline = start + args.seconds
        while time.monotonic() < deadline:
            time.sleep(min(.5, max(0, deadline-time.monotonic())))
            point = proc(before['pid'])
            if point['start'] != first['start']: raise ValueError('Shell restarted')
            samples.append(point)
        last = samples[-1]; elapsed = time.monotonic() - start
        after = status(tool, args.shell.resolve())
        if before['pid'] != after['pid']: raise ValueError('Shell restarted')
        if before.get('generation') != after.get('generation'): raise ValueError('Configuration reloaded during steady-state measurement')
        metrics = compare(first, last, elapsed, os.sysconf('SC_CLK_TCK'))
        metrics.update(rssPeakSampleMiB=round(max(s['rssBytes'] for s in samples)/1048576,2), samples=len(samples))
        print(json.dumps({'label':args.label[:80], 'process': metrics,
                          'before': before, 'after': after,
                          'scope': 'Shell process only; excludes Cava, command children, compositor, GPU'}, indent=2))
    except (OSError, ValueError, IndexError, KeyError, subprocess.SubprocessError) as exc:
        parser.exit(1, f'Profile failed: {exc}\n')


if __name__ == '__main__': main()
