"""Portable quality gate with immutable input checks and durable run identity."""
import hashlib
import json
import os
import subprocess
import time
import uuid
from pathlib import Path

from .backend import state_dir
from .config import ROOT

INPUTS = ('flake.lock', 'system.lock.json', 'toolchain.lock.json', 'profiles.json', 'xos.json')


def fingerprints(root):
    return {name: hashlib.sha256((root/name).read_bytes()).hexdigest() for name in INPUTS}


def run_gate(root=ROOT, state=None):
    state = state_dir() if state is None else state
    directory = state/'ci'/uuid.uuid4().hex
    directory.mkdir(parents=True)
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip() if (root/'.git').exists() else 'unavailable'
    local_id = 'local:' + directory.name
    identifier = ':'.join(('github', os.environ['GITHUB_RUN_ID'], os.environ.get('GITHUB_RUN_ATTEMPT', '1'),
                           os.environ.get('GITHUB_JOB', 'gate'))) if os.environ.get('GITHUB_RUN_ID') else local_id
    report = {'schema': 1, 'kind': 'portable-quality-gate', 'ci_id': identifier, 'revision': revision,
              'started_unix_ns': time.time_ns(), 'stages': [], 'ok': False}
    before = fingerprints(root)
    stages = [('Git whitespace', ['git', 'diff', '--check']),
              ('Offline sources', ['make', '--no-print-directory', 'check', 'ARGS=--offline']),
              ('Locked declarations', ['make', '--no-print-directory', 'run', 'ARGS=--plan --json'])]
    scripts = sorted(p for folder in ('nix', 'context', '.githooks') for p in (root/folder).glob('*')
                     if p.is_file() and (p.suffix == '.sh' or folder == '.githooks'))
    stages += [(f'Shell syntax: {p.relative_to(root)}', ['bash', '-n', str(p)]) for p in scripts]
    stages.append(('Portable regressions', ['make', '--no-print-directory', 'test', 'ARGS=--unit']))
    for index, (name, args) in enumerate(stages):
        started = time.monotonic()
        log = directory/f'{index:02}.log'
        try:
            with log.open('wb') as stream:
                result = subprocess.run(args, cwd=root, stdout=stream, stderr=subprocess.STDOUT, timeout=600)
                code = result.returncode
        except (OSError, subprocess.TimeoutExpired) as error:
            log.write_text(str(error))
            code = 124 if isinstance(error, subprocess.TimeoutExpired) else 1
        report['stages'].append({'name': name, 'exit_code': code, 'seconds': round(time.monotonic()-started, 6),
                                 'log': str(log)})
        print(f"XOS / {'PASS' if code == 0 else 'FAIL'} / {name} / {log}", flush=True)
        if code:
            print(log.read_text(errors='replace')[-6000:], flush=True)
    report['inputs_unchanged'] = before == fingerprints(root)
    report['ok'] = report['inputs_unchanged'] and all(row['exit_code'] == 0 for row in report['stages'])
    report['finished_unix_ns'] = time.time_ns()
    data = json.dumps(report, indent=2)+'\n'
    (directory/'summary.json').write_text(data)
    latest = state/'ci/latest.json'
    temporary = latest.with_suffix('.'+directory.name+'.tmp')
    temporary.write_text(data)
    os.replace(temporary, latest)
    print(f'XOS / CI ID / {identifier}\nXOS / CI report / {directory}/summary.json', flush=True)
    return 0 if report['ok'] else 1


def status(as_json=False):
    path = state_dir()/'ci/latest.json'
    if not path.is_file():
        raise ValueError('No quality gate record; run make check ARGS=--ci')
    data = json.loads(path.read_text())
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        print(f"XOS / {data['ci_id']} / {'PASS' if data['ok'] else 'FAIL'} / {data['revision']}")
    return 0 if data['ok'] else 1
