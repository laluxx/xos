"""Observed wall-time summaries and repeatable read-only CLI measurements."""
import json
import math
import statistics
import subprocess
import sys
import time
from collections import defaultdict
from .config import ROOT
from .process import safe_text
from .ui import status_line


def summarize(records):
    groups = defaultdict(list)
    invalid = 0
    for row in records:
        if not isinstance(row, dict):
            invalid += 1; continue
        label, elapsed, code = (row.get(k) for k in ('label', 'wall_seconds', 'exit_code'))
        if (not isinstance(label, str) or not label or type(elapsed) not in (int, float)
                or not math.isfinite(elapsed) or elapsed < 0 or type(code) is not int):
            invalid += 1; continue
        groups[label].append((elapsed, code))
    jobs = []
    for label, rows in groups.items():
        successful = [elapsed for elapsed, code in rows if code == 0]
        jobs.append({'label': label, 'samples': len(rows), 'successful': len(successful),
                     'failed': len(rows)-len(successful), 'observed_wall_seconds': round(sum(v for v, _ in rows), 6),
                     'successful_median_seconds': statistics.median(successful) if successful else None})
    jobs.sort(key=lambda row: (-row['observed_wall_seconds'], row['label']))
    return {'schema': 1, 'kind': 'observed-build-timings', 'invalid_records': invalid,
            'comparable_workloads': False, 'jobs': jobs}


def timing_report(state, as_json=False):
    records = []
    for path in sorted((state/'logs').glob('*.profile.json')):
        try:
            record = json.loads(path.read_text())
            records.append(record if isinstance(record, dict) and record.get('schema') == 1 else None)
        except (OSError, ValueError):
            records.append(None)
    data = summarize(records)
    if as_json:
        print(json.dumps(data, indent=2, allow_nan=False))
    else:
        print('XOS / BUILD TIMINGS · observed wall time by job label')
        for row in data['jobs']:
            median = row['successful_median_seconds']
            detail = f"{row['successful']} successful · {row['failed']} failed · total {row['observed_wall_seconds']:.3f}s"
            if median is not None:
                detail += f' · successful median {median:.3f}s'
            status_line('WARN' if row['failed'] else 'OK', safe_text(row['label']), detail)
        if data['invalid_records']:
            status_line('WARN', 'Invalid journal records', str(data['invalid_records']))
        print('  Samples may overlap or represent different inputs; totals are not critical-path duration.')
    return 0


def benchmark_plan(count, as_json=False):
    if not 1 <= count <= 20:
        raise ValueError('benchmark repetitions must be between 1 and 20')
    command = [sys.executable, '-B', '-m', 'xos', 'run', '--plan', '--json']
    samples = []
    reference = None
    for _ in range(count):
        started = time.perf_counter()
        proc = subprocess.run(command, cwd=ROOT, capture_output=True, timeout=30)
        elapsed = time.perf_counter()-started
        if proc.returncode:
            raise ValueError('benchmark plan failed: '+safe_text(proc.stderr.decode(errors='replace'))[:1000])
        plan = json.loads(proc.stdout)
        if reference is None:
            reference = plan
        elif plan != reference:
            raise ValueError('plan changed during benchmark; results discarded')
        samples.append(round(elapsed, 9))
    data = {'schema':1, 'kind':'plan-benchmark', 'profile':reference['profile'],
            'cold_cache_controlled':False, 'samples_seconds':samples,
            'first_seconds':samples[0], 'subsequent_median_seconds':statistics.median(samples[1:]) if len(samples)>1 else None}
    if as_json:
        print(json.dumps(data,indent=2))
    else:
        print(f'XOS / PLAN BENCHMARK · {data["profile"]} · {count} fresh processes')
        for index, elapsed in enumerate(samples, 1):
            status_line('OK', f'Run {index:02}', f'{elapsed*1000:.2f} ms')
        print('  Includes Python startup and declaration validation. OS cache state is uncontrolled; no compilation measured.')
    return 0
