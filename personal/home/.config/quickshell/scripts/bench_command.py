#!/usr/bin/env python3
"""Real subprocess benchmark: quiet worker wakeups and bounded output flood."""
import json
import os
from pathlib import Path
import subprocess
import sys
import time

from profile_shell import proc, compare

ROOT = Path(__file__).resolve().parents[1]


def switches(pid):
    rows = Path(f'/proc/{pid}/status').read_text().splitlines()
    return sum(int(row.split(':')[1]) for row in rows if row.startswith(('voluntary_ctxt_switches:', 'nonvoluntary_ctxt_switches:')))


def launch(command):
    return subprocess.Popen([sys.executable, str(ROOT / 'scripts/command_job.py'), command],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            env={**os.environ,'SHELL':'/bin/sh'})


def main():
    quiet = launch('sleep 10')
    try:
        assert json.loads(quiet.stdout.readline())['kind'] == 'started'
        time.sleep(.15)
        first = proc(quiet.pid); before = switches(quiet.pid); start = time.monotonic()
        time.sleep(2)
        elapsed = time.monotonic() - start; last = proc(quiet.pid); after = switches(quiet.pid)
        idle = compare(first, last, elapsed, os.sysconf('SC_CLK_TCK'))
        idle['contextSwitches'] = after-before
    finally:
        quiet.terminate(); quiet.wait(timeout=4); quiet.stdin.close(); quiet.stdout.close()
    start = time.monotonic()
    flood = launch("python3 -c 'import sys; sys.stdout.write(chr(120)*1000000)'")
    try:
        rows = [json.loads(line) for line in flood.stdout]
        flood.wait(timeout=4)
    finally:
        flood.stdin.close(); flood.stdout.close()
    chunks = [r for r in rows if r['kind']=='output']
    assert rows[-1]['code'] == 0
    assert sum(len(r['text'])+r['dropped'] for r in chunks) == 1000000
    print(json.dumps({'quietWorker':idle,'outputFlood':{'inputCharacters':1000000,
        'records':len(chunks),'maxRecordCharacters':max(map(lambda r:len(r['text']),chunks)),
        'droppedBeforeQml':sum(r['dropped'] for r in chunks),'elapsedMs':round((time.monotonic()-start)*1000,1)},
        'scope':'Measured Linux Python worker only; not QML or compositor FPS'},indent=2))


if __name__ == '__main__': main()
