"""Versioned per-process performance journal. No command arguments or environment secrets."""
import json
import os
import time
from pathlib import Path


def record_job(path, label, start, code, activities=None):
    path = Path(path)
    record = {'schema': 1, 'label': label, 'log': str(path),
              'wall_seconds': round(time.monotonic() - start, 6),
              'finished_unix_ns': time.time_ns(), 'exit_code': code,
              'output_bytes': path.stat().st_size}
    if activities is not None:
        record['activities'] = activities
    target = path.with_name(path.name + '.profile.json')
    temporary = target.with_name(target.name + f'.{os.getpid()}.tmp')
    temporary.write_text(json.dumps(record, indent=2) + '\n')
    os.replace(temporary, target)


def report(state, as_json=False):
    jobs = []
    for path in (state / 'logs').glob('*.profile.json'):
        try:
            record = json.loads(path.read_text())
            if (isinstance(record, dict) and record.get('schema') == 1
                    and all(isinstance(record.get(k), int) for k in ('finished_unix_ns', 'output_bytes', 'exit_code'))
                    and isinstance(record.get('wall_seconds'), (int, float))
                    and all(isinstance(record.get(k), str) for k in ('label', 'log'))):
                jobs.append(record)
        except (OSError, ValueError, TypeError):
            continue
    jobs.sort(key=lambda r: r['finished_unix_ns'], reverse=True)
    if as_json:
        print(json.dumps({'schema': 1, 'jobs': jobs}, indent=2))
    else:
        from .ui import status_line
        print('XOS / BUILD JOURNAL · latest 30 jobs')
        for job in jobs[:30]:
            status_line('FAIL' if job['exit_code'] else 'OK', job['label'],
                        f"{job['wall_seconds']:.3f}s · {job['output_bytes']:,} bytes · {job['log']}")
        if not jobs:
            print('  No completed build jobs recorded yet.')
    return 0
