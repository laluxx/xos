import json
import os
from pathlib import Path
import selectors
import signal
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import bind_command
import command_index
import profile_shell


class JobTests(unittest.TestCase):
    def launch(self, command):
        p = subprocess.Popen([sys.executable, str(ROOT / 'scripts/command_job.py'), command],
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE, env={**os.environ, 'SHELL': '/bin/sh'})
        self.addCleanup(self.cleanup_job, p)
        return p

    def cleanup_job(self, p):
        if p.poll() is None:
            p.terminate()
            try: p.wait(timeout=3)
            except subprocess.TimeoutExpired: p.kill(); p.wait()
        for f in (p.stdin, p.stdout, p.stderr):
            if f and not f.closed: f.close()

    def collect(self, p):
        # Keep the owner pipe open while waiting for the job to finish.
        p.wait(timeout=5)
        return [json.loads(line) for line in p.stdout.read().splitlines()]

    def test_output_and_exit(self):
        rows = self.collect(self.launch("printf 'hello'; printf 'error' >&2; exit 7"))
        self.assertEqual(rows[0]['kind'], 'started')
        self.assertEqual(''.join(x['text'] for x in rows if x['kind'] == 'output'), 'helloerror')
        self.assertEqual(rows[-1], {'kind': 'finished', 'code': 7, 'cancelled': False})

    def test_no_newline_output_bounded(self):
        p = self.launch("python3 -c 'import sys; sys.stdout.write(chr(120)*200000)' ")
        # Drain while child runs; bounded JSON records may exceed a pipe buffer.
        rows = [json.loads(line) for line in p.stdout]
        p.wait(timeout=5)
        chunks = [x for x in rows if x['kind'] == 'output']
        self.assertTrue(chunks)
        self.assertTrue(all(len(x['text']) <= 16384 for x in chunks))
        self.assertEqual(sum(len(x['text']) + x['dropped'] for x in chunks), 200000)
        self.assertEqual(rows[-1]['code'], 0)

    def test_stop_and_owner_loss(self):
        for owner_loss in (False, True):
            p = self.launch('sleep 20')
            self.assertEqual(json.loads(p.stdout.readline())['kind'], 'started')
            if owner_loss: p.stdin.close()
            else: p.send_signal(signal.SIGTERM)
            rows = self.collect(p)
            self.assertEqual(rows[-1]['kind'], 'finished')
            self.assertTrue(rows[-1]['cancelled'])
            self.assertNotEqual(rows[-1]['code'], 0)

    def test_ignoring_term_is_escalated(self):
        p = self.launch("trap '' TERM; printf ready; sleep 20")
        self.assertEqual(json.loads(p.stdout.readline())['kind'], 'started')
        self.assertEqual(json.loads(p.stdout.readline())['text'], 'ready')
        start = time.monotonic(); p.terminate()
        rows = self.collect(p)
        self.assertTrue(rows[-1]['cancelled'])
        self.assertLess(time.monotonic() - start, 3.5)

    def test_descendant_pipe_does_not_hold_job_open(self):
        rows = self.collect(self.launch('sleep 20 & exit 0'))
        self.assertEqual(rows[-1]['code'], 0)

    def test_index_is_bounded_and_does_not_execute(self):
        with tempfile.TemporaryDirectory() as d:
            for name in ('foo', 'bar', 'not-executable'):
                p = Path(d) / name; p.write_text('do not execute')
                p.chmod(0o755 if name != 'not-executable' else 0o644)
            self.assertEqual(command_index.names(d), ['bar', 'foo'])
            self.assertEqual(len(command_index.names(d, 1)), 1)

    def test_binding_conflicts(self):
        self.assertEqual(bind_command.classify([], 'qs'), 'free')
        for key in ('1', 'exclam', '!'):
            self.assertEqual(bind_command.classify([{'modmask':65,'key':key}], 'qs'), 'conflict')
        self.assertEqual(bind_command.classify([{'modmask':65,'keycode':10}], 'qs'), 'conflict')
        self.assertEqual(bind_command.classify([{'modmask':65,'key':'exclam','description':bind_command.DESC,'dispatcher':'__lua'}], 'qs'), 'installed')

    def test_profile_counter_math(self):
        first = {'ticks':100, 'start':42, 'rssBytes':1048576}
        last = {'ticks':125, 'start':42, 'rssBytes':2097152}
        self.assertEqual(profile_shell.compare(first,last,2,100)['cpuPercentOneCore'],12.5)
        with self.assertRaises(ValueError): profile_shell.compare(first,{**last,'start':43},2,100)
        self.assertGreater(profile_shell.proc(os.getpid())['rssBytes'], 0)
