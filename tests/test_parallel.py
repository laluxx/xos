"""Regressions for resource scheduling and streamed command batches."""
import contextlib
import io
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.parallel import budget, nix_parallel_args
from xos.process import Job, run_batch


class ParallelTests(unittest.TestCase):
    def test_explicit_cpu_budget(self):
        with patch.dict(os.environ, {'XOS_JOBS': '8', 'XOS_CORES': '2', 'XOS_NIX_JOBS': '4'}):
            self.assertEqual(budget(), 8)
            self.assertEqual(nix_parallel_args(), ['--max-jobs', '4', '--cores', '2'])

    def test_invalid_budget(self):
        with patch.dict(os.environ, {'XOS_JOBS': '0'}):
            with self.assertRaises(ValueError):
                budget()

    def test_batch_overlaps_and_preserves_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            script = "import pathlib,time,sys; p=pathlib.Path(sys.argv[1]); p.touch(); q=pathlib.Path(sys.argv[2]); end=time.monotonic()+3\nwhile not q.exists() and time.monotonic()<end: time.sleep(.02)\nprint('child '+p.name); sys.exit(0 if q.exists() else 9)"
            jobs = [Job(name, [sys.executable, '-u', '-c', script, str(root/name), str(root/other)], root/(name+'.log')) for name,other in [('a','b'),('b','a')]]
            with patch.dict(os.environ, {'XOS_VERBOSE': '1'}), contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(run_batch(jobs, 2), 0)
            self.assertIn('child a', out.getvalue())
            self.assertIn('child b', out.getvalue())
            self.assertNotIn('\x1b', out.getvalue())
            self.assertIn('child a', (root/'a.log').read_text())

    def test_batch_failure_does_not_skip_other_jobs(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            root = Path(tmp)
            jobs = [Job(str(code), [sys.executable, '-c', f'raise SystemExit({code})'], root/f'{code}.log') for code in (7,0)]
            self.assertEqual(run_batch(jobs, 1), 7)
            self.assertTrue((root/'0.log').exists())

    def test_invalid_cli_validated_before_workspace_lock(self):
        from xos.cli import main
        with patch('xos.runtime.workspace_guard', side_effect=AssertionError('lock before parse')):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as error:
                main(['run', '--vm', '--iso'])
        self.assertEqual(error.exception.code, 2)

    def test_make_exports_worker_policy(self):
        import json, subprocess
        from xos.config import ROOT
        result = subprocess.run(['make', '--no-print-directory', 'doctor', 'JOBS=6', 'CORES=2', 'NIX_JOBS=3', 'ARGS=--json'], cwd=ROOT, capture_output=True, text=True, timeout=30)
        checks = json.loads(result.stdout)['checks']
        worker = next(c for c in checks if c['name'] == 'workers')
        self.assertIn('6 CPU workers', worker['detail'])
        self.assertIn('--max-jobs 3 --cores 2', worker['detail'])

    def test_real_terminal_progress_and_cursor_restore(self):
        import pty, subprocess, errno
        with tempfile.TemporaryDirectory() as tmp:
            script = "from pathlib import Path; import sys; from xos.process import run_logged; sys.exit(run_logged([sys.executable,'-u','-c',\"import time; print('[1/2] compile'); time.sleep(.35); print('[2/2] link')\"], 'fixture', Path(sys.argv[1])))"
            master, slave = pty.openpty()
            env = dict(os.environ, TERM='xterm-256color', XOS_VERBOSE='1')
            env.pop('NO_COLOR', None); env.pop('XOS_NO_ANIMATION', None)
            process = subprocess.Popen([sys.executable, '-B', '-c', script, str(Path(tmp)/'child.log')], stdout=slave, stderr=slave, env=env)
            os.close(slave)
            data = bytearray()
            try:
                import select, time
                deadline = time.monotonic()+10
                while time.monotonic()<deadline:
                    if not select.select([master], [], [], .1)[0]: continue
                    try: chunk = os.read(master, 65536)
                    except OSError as error:
                        if error.errno == errno.EIO: break
                        raise
                    if not chunk: break
                    data.extend(chunk)
                self.assertEqual(process.wait(timeout=2), 0)
            finally:
                os.close(master)
                if process.poll() is None: process.kill(); process.wait()
            self.assertIn(b'\x1b[?25l', data)
            self.assertIn(b'\x1b[?25h', data)
            self.assertIn(b'\x1b[', data)
            self.assertIn(b'1/2', data)
            self.assertIn(b'DONE', data)
            self.assertIn(b'\x1b[', data)

    def test_output_is_sanitized_but_original_log_is_preserved(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()) as out:
            path = Path(tmp)/'raw.log'
            code = run_batch([Job('unsafe', [sys.executable, '-c', "print('\\x1b[2J\\x1b]0;title\\x07warning: bad')"], path)])
            self.assertEqual(code, 0)
            self.assertNotIn('\x1b', out.getvalue())
            self.assertIn('warning: bad', out.getvalue())
            self.assertIn(b'\x1b[2J', path.read_bytes())

    def test_dashboard_actions_reenter_guarded_dispatch(self):
        from xos.cli import main
        from contextlib import nullcontext
        with patch('xos.cli.sys.stdin.isatty', return_value=True), patch('xos.cli.sys.stdout.isatty', return_value=True), patch('xos.cli.welcome'), patch('xos.cli.menu', side_effect=lambda actions: actions['4']()), patch('xos.runtime.workspace_guard', return_value=nullcontext()) as guard, patch('xos.cli.build', return_value=0) as build:
            self.assertEqual(main(['run']), 0)
        guard.assert_called_once_with(exclusive=True)
        build.assert_called_once_with('iso')

    def test_quiet_mode_preserves_failure_tail(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()) as out, patch.dict(os.environ, {'XOS_VERBOSE':'0'}):
            path = Path(tmp)/'quiet.log'
            code = run_batch([Job('quiet', [sys.executable, '-c', "print('ordinary diagnostic'); raise SystemExit(4)"], path)])
            self.assertEqual(code, 4)
            self.assertIn('ordinary diagnostic', out.getvalue())
            self.assertIn('ordinary diagnostic', path.read_text())

    def test_spawn_error_keeps_other_jobs_running(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            root = Path(tmp)
            jobs = [Job('missing', [str(root/'nonexistent')], root/'missing.log'), Job('valid', [sys.executable, '-c', 'print(42)'], root/'valid.log')]
            self.assertEqual(run_batch(jobs, 2), 127)
            self.assertIn('42', (root/'valid.log').read_text())
            self.assertTrue((root/'missing.log').stat().st_size)

    def test_reporter_batches_and_tracks_real_compiler_progress(self):
        from xos.process import Reporter
        with contextlib.redirect_stdout(io.StringIO()) as out:
            reporter = Reporter(1,1)
            reporter.active['compile'] = (0, 'starting')
            reporter.lines('compile', ['[1/5] C source', '[2/5] C++ source', 'warning: example'])
            self.assertEqual(reporter.progress['compile'], (2,5))
            self.assertIn('warning: example', out.getvalue())
