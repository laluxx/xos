"""Durable install-lab evidence; does not activate or retain system closures."""
import json
import math
import os
import re
import tempfile
from pathlib import Path
from .backend import state_dir
from .ui import status_line

STAGES = ['Create disposable disk', 'install', 'boot', 'upgrade', 'rollback']


def publish(directory, report):
    """Publish a whole snapshot, including after each completed phase."""
    with tempfile.NamedTemporaryFile(mode='w', dir=directory, delete=False) as stream:
        temporary = Path(stream.name)
        try:
            json.dump(report, stream, indent=2, allow_nan=False)
            stream.write('\n'); stream.flush(); os.fsync(stream.fileno())
            os.replace(temporary, directory/'summary.json')
            fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try: os.fsync(fd)
            finally: os.close(fd)
        finally:
            temporary.unlink(missing_ok=True)


def classify(data):
    if not isinstance(data, dict) or data.get('schema') != 1 or data.get('kind') != 'install-lab':
        raise ValueError('unsupported lab evidence')
    if not isinstance(data.get('profile'), str) or not re.fullmatch(r'[a-z][a-z0-9-]*', data['profile']):
        raise ValueError('invalid profile')
    for key in ('media_sha256', 'flake_lock_sha256'):
        if not isinstance(data.get(key), str) or not re.fullmatch(r'[a-f0-9]{64}', data[key]):
            raise ValueError('invalid digest')
    if data.get('firmware') != 'bios' or type(data.get('ok')) is not bool:
        raise ValueError('invalid lab identity')
    started = data.get('started_unix_ns'); finished = data.get('finished_unix_ns')
    if type(started) is not int or started < 0 or (finished is not None and (type(finished) is not int or finished < started)):
        raise ValueError('invalid timestamps')
    stages = data.get('stages')
    if not isinstance(stages, list) or len(stages) > len(STAGES):
        raise ValueError('invalid stages')
    failure = False
    for expected, stage in zip(STAGES, stages):
        if failure or not isinstance(stage, dict) or stage.get('stage') != expected or type(stage.get('exit_code')) is not int:
            raise ValueError('invalid stage sequence')
        seconds = stage.get('wall_seconds')
        if type(seconds) not in (int,float) or not math.isfinite(seconds) or seconds < 0:
            raise ValueError('invalid duration')
        failure = stage['exit_code'] != 0
    if data['ok']:
        if failure or len(stages) != len(STAGES) or finished is None:
            raise ValueError('success without full sequence')
        return 'passed'
    if finished is None:
        return 'incomplete'
    return 'failed' if failure else 'incomplete'


def inspect(state):
    runs = []
    for directory in sorted((state/'install-lab').glob('*')):
        if directory.is_symlink() or not directory.is_dir():
            continue
        path = directory/'summary.json'
        row = {'id': directory.name, 'status': 'incomplete', 'profile': None, 'completed_phases': []}
        try:
            if path.is_symlink(): raise ValueError('symlink evidence')
            if path.is_file():
                if path.stat().st_size > 1024*1024: raise ValueError('oversized evidence')
                data = json.loads(path.read_text()); status = classify(data)
                row.update(status=status, profile=data['profile'], media_sha256=data['media_sha256'],
                           flake_lock_sha256=data['flake_lock_sha256'],
                           completed_phases=[stage['stage'] for stage in data['stages'] if stage['exit_code']==0],
                           failed_phase=next((stage['stage'] for stage in data['stages'] if stage['exit_code']!=0),None))
        except (OSError, ValueError, TypeError, OverflowError) as error:
            row.update(status='invalid', error=str(error))
        runs.append(row)
    return {'schema':1, 'kind':'generation-history', 'scope':'disposable VM evidence only; not installed generations or retained store roots', 'runs':runs}


def report(as_json=False):
    data = inspect(state_dir())
    if as_json: print(json.dumps(data,indent=2))
    else:
        print('XOS / GENERATION HISTORY · disposable VM evidence')
        for row in data['runs']:
            status_line({'passed':'PASS','failed':'FAIL','incomplete':'WARN','invalid':'FAIL'}[row['status']],
                        ''.join(c if c.isprintable() else '?' for c in row['id']), row['status']+' · '+str(len(row['completed_phases']))+' phases')
        print(data['scope'])
    return int(any(row['status']=='invalid' for row in data['runs']))
