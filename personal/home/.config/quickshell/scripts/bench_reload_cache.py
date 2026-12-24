#!/usr/bin/env python3
"""Compare first and subsequent explicit shell-reload timings."""
import argparse
import json
from pathlib import Path
import shutil
import statistics
import subprocess
import sys

from profile_reload import measure

ROOT = Path(__file__).resolve().parents[1]


def compare(samples):
    if not samples:
        raise ValueError('at least one reload sample is required')
    first = samples[0]['completionMs']
    warm = [sample['completionMs'] for sample in samples[1:]]
    return {
        'firstCompletionMs': first,
        'subsequentMedianCompletionMs': round(statistics.median(warm), 2) if warm else None,
        'subsequentRuns': len(warm),
        'scope': 'reload timing only; QML cache effects are not isolated',
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true',
                        help='required; reload the current shell')
    parser.add_argument('--runs', type=int, default=5)
    parser.add_argument('--timeout', type=float, default=30)
    parser.add_argument('--shell', type=Path, default=ROOT / 'shell.qml')
    args = parser.parse_args()
    if not args.apply:
        parser.error('refusing to reload the shell without --apply')
    if not 2 <= args.runs <= 20 or not 1 <= args.timeout <= 120:
        parser.error('runs must be 2–20 and timeout 1–120 seconds')
    tool = shutil.which('qs') or shutil.which('quickshell')
    if not tool:
        parser.exit(1, 'Quickshell unavailable\n')
    try:
        result = measure(tool, args.shell.resolve(), args.runs, args.timeout)
        result['comparison'] = compare(result['samples'])
        print(json.dumps(result, indent=2))
        return 0
    except (OSError, ValueError, TimeoutError, subprocess.SubprocessError) as error:
        print(f'Reload benchmark failed: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
