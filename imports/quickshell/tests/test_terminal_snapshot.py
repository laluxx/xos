"""Terminal transcript and cwd protocol, with optional real PTY coverage."""
from collections import deque
import importlib.util
import json
import os
from pathlib import Path
import select
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from island_terminal import request_id, shell_directory, MAX_REQUEST
from terminal_frame import Frames, transcript, MAX_TRANSCRIPT_UNITS
from terminal_dependencies import activate_local

activate_local()


def cell(text=' '):
    return SimpleNamespace(data=text)


def row(text):
    return {index: cell(char) for index, char in enumerate(text)}


def screen(history=(), live=(), limit=5000):
    return SimpleNamespace(history=SimpleNamespace(top=deque(history, maxlen=limit)),
                           buffer=dict(enumerate(live)), default_char=cell())


class SnapshotTest(unittest.TestCase):
    def test_rows_and_order(self):
        s = screen([row('older   '), row('')], [{0: cell('界'), 1: cell(''), 2: cell('a')}, row(' newest  ')])
        f = Frames()
        f.offset = 2
        self.assertEqual(transcript(s, 8, 2), {'text': 'older\n\n界a\n newest', 'truncated': False})
        self.assertEqual(f.offset, 2)
        self.assertEqual(len(s.history.top), 2)

    def test_utf16_suffix_preserves_surrogate_pairs(self):
        s = screen([row('discard')], [row('a😀b')])
        self.assertEqual(transcript(s, 8, 1, 3), {'text': '😀b', 'truncated': True})
        self.assertEqual(transcript(s, 8, 1, 2), {'text': 'b', 'truncated': True})
        self.assertEqual(transcript(s, 8, 1, 0), {'text': '', 'truncated': True})

    def test_real_budget_and_history_retention(self):
        line = row('😀' * 180)
        s = screen([line] * 1000, [row('tail')])
        result = transcript(s, 180, 1, MAX_TRANSCRIPT_UNITS + 100)
        self.assertTrue(result['truncated'])
        self.assertLessEqual(len(result['text'].encode('utf-16-le')) // 2, MAX_TRANSCRIPT_UNITS)
        self.assertTrue(result['text'].endswith('\ntail'))
        self.assertTrue(transcript(screen([row('full')], [], limit=1), 10, 0)['truncated'])
        # Historical rows preserve content from the width before a resize.
        self.assertEqual(transcript(screen([row('123456789')]), 4, 0)['text'], '123456789')

    def test_request_bounds(self):
        for value in (None, False, True, 0, -1, 1.0, '1', MAX_REQUEST + 1):
            self.assertIsNone(request_id({'request': value}))
        self.assertEqual(request_id({'request': 1}), 1)
        self.assertEqual(request_id({'request': MAX_REQUEST}), MAX_REQUEST)

    @unittest.skipUnless(sys.platform.startswith('linux'), 'Linux /proc required')
    def test_shell_directory(self):
        self.assertEqual(shell_directory(os.getpid()), {'directory': os.getcwd(), 'error': ''})
        failure = shell_directory(-1)
        self.assertEqual(failure['directory'], '')
        self.assertTrue(failure['error'])


@unittest.skipUnless(sys.platform.startswith('linux') and importlib.util.find_spec('pyte'),
                     'Linux and optional pyte required')
class WorkerTest(unittest.TestCase):
    def test_worker_requests_visibility_and_live_cwd(self):
        with tempfile.TemporaryDirectory(prefix='qs-terminal-test-') as folder:
            root = Path(folder)
            other = root / 'other'
            other.mkdir()
            shell = root / 'shell'
            # No login files, user shell config, or interactive commands.
            shell.write_text("""#!/bin/sh
stty -echo
printf 'worker-start\\n'
while IFS= read -r command; do
    case "$command" in
        change) cd other && printf 'changed-dir\\n' ;;
        hidden) printf 'hidden-output\\n' ;;
        lines) i=0; while [ "$i" -lt 12 ]; do printf 'row-%s\\n' "$i"; i=$((i+1)); done ;;
    esac
done
""")
            shell.chmod(0o700)
            worker = subprocess.Popen(
                [sys.executable, str(ROOT / 'scripts/island_terminal.py'), '--cwd', folder,
                 '--columns', '40', '--rows', '4', '--history', '30'],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                env=dict(os.environ, SHELL=str(shell)),
            )
            pending = bytearray()
            seen = []

            def send(*events):
                worker.stdin.write(b''.join(json.dumps(event).encode() + b'\n' for event in events))
                worker.stdin.flush()

            def collect(predicate, timeout=4):
                deadline = time.monotonic() + timeout
                while time.monotonic() < deadline:
                    while b'\n' in pending:
                        raw, _, rest = pending.partition(b'\n')
                        pending[:] = rest
                        event = json.loads(raw)
                        seen.append(event)
                        if predicate(event):
                            return event
                    if not select.select([worker.stdout], [], [], max(0, deadline-time.monotonic()))[0]:
                        break
                    chunk = os.read(worker.stdout.fileno(), 65536)
                    if not chunk:
                        break
                    pending.extend(chunk)
                self.fail('Worker did not emit expected event: ' + repr(seen[-4:]))

            def screen_has(event, value):
                return event['kind'] == 'screen' and any(
                    value in ''.join(run[1] for run in runs) for _, runs in event['changes'])

            try:
                collect(lambda event: screen_has(event, 'worker-start'))
                send({'kind': 'input', 'text': 'change\nlines\n'})
                collect(lambda event: screen_has(event, 'row-11'))
                send({'kind': 'cwd', 'request': 1}, {'kind': 'history', 'request': 2})
                cwd = collect(lambda event: event['kind'] == 'cwd')
                self.assertEqual(cwd, {'kind': 'cwd', 'request': 1, 'directory': str(other), 'error': ''})
                snapshot = collect(lambda event: event['kind'] == 'history')
                self.assertEqual(snapshot['request'], 2)
                self.assertIn('row-0\nrow-1', snapshot['text'])
                self.assertIn('row-11', snapshot['text'])
                self.assertFalse(snapshot['truncated'])
                send({'kind': 'visible', 'value': False}, {'kind': 'history', 'request': 3},
                     {'kind': 'cwd', 'request': 4}, {'kind': 'input', 'text': 'hidden\n'})
                # No hidden output or unsolicited snapshots while the PTY keeps running.
                time.sleep(.2)
                self.assertFalse(select.select([worker.stdout], [], [], 0)[0])
                self.assertFalse(pending)
                send({'kind': 'visible', 'value': True}, {'kind': 'history', 'request': True},
                     {'kind': 'cwd', 'request': MAX_REQUEST + 1},
                     {'kind': 'history', 'request': 5})
                snapshot = collect(lambda event: event['kind'] == 'history')
                self.assertEqual(snapshot['request'], 5)
                self.assertIn('hidden-output', snapshot['text'])
                self.assertFalse(any(event.get('request') in (3, 4, MAX_REQUEST + 1) for event in seen))
                send({'kind': 'stop'})
                collect(lambda event: event['kind'] == 'closed')
                self.assertEqual(worker.wait(timeout=4), 0)
            finally:
                if worker.poll() is None:
                    worker.terminate()
                    worker.wait(timeout=4)
                worker.stdin.close()
                worker.stdout.close()
                worker.stderr.close()


if __name__ == '__main__':
    unittest.main()
