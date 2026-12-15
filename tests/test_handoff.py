"""Exercise the handoff's aggregation with a fake Make driver, never fake OS data."""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT


DRIVER = r'''
import http.server, json, os, sys
from pathlib import Path
args = sys.argv[1:]
with Path(os.environ['XOS_HANDOFF_CALLS']).open('a') as log:
    log.write(json.dumps(args) + '\n')
if 'serve' in args:
    port = int(next(arg.split('=', 1)[1] for arg in args if arg.startswith('PORT=')))
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            data = b'XOS / Monad / healthy\n' if self.path == '/health' else b'handoff transport fixture'
            self.send_response(200)
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        def log_message(self, *args): pass
    with http.server.HTTPServer(('127.0.0.1', port), Handler) as server:
        try: server.serve_forever()
        except KeyboardInterrupt: pass
elif os.environ.get('XOS_HANDOFF_FAIL_UNIT') == '1' and 'ARGS=--unit' in args:
    sys.exit(7)
'''


class HandoffTests(unittest.TestCase):
    def run_handoff(self, fail_unit=False):
        with tempfile.TemporaryDirectory(prefix='xos-handoff-test-') as temporary:
            directory = Path(temporary)
            make = directory / 'make'
            make.write_text(f'#!{sys.executable}\n' + DRIVER)
            make.chmod(0o755)
            calls = directory / 'calls.jsonl'
            environment = dict(os.environ, PATH=str(directory) + os.pathsep + os.environ['PATH'],
                               XOS_HANDOFF_CALLS=str(calls), XOS_HANDOFF_FAIL_UNIT=str(int(fail_unit)))
            result = subprocess.run(['bash', 'context/validate-cycle-02.sh'], cwd=ROOT, env=environment,
                                    capture_output=True, text=True, timeout=45)
            match = re.search(r'^Validation output: (.+)/validation.log$', result.stdout, re.M)
            self.assertIsNotNone(match, result.stdout + result.stderr)
            logdir = Path(match.group(1))
            self.assertEqual(logdir.parent, Path('/tmp'))
            self.assertTrue(logdir.name.startswith('xos-cycle02.'))
            try:
                statuses = [(int(code), label) for code, label in
                            (line.split('\t', 1) for line in (logdir / 'status.tsv').read_text().splitlines())]
                invocations = [json.loads(line) for line in calls.read_text().splitlines()]
                return result, statuses, invocations
            finally:
                shutil.rmtree(logdir)

    def test_all_twenty_stages_report_success_and_source_revision(self):
        result, statuses, calls = self.run_handoff()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(len(statuses), 20)
        self.assertTrue(all(code == 0 for code, _ in statuses))
        self.assertEqual(len(calls), 20)
        self.assertIn('Git revision:', result.stdout)
        self.assertIn('Source:', result.stdout)
        self.assertIn('Working tree:', result.stdout)

    def test_failed_stage_is_preserved_and_later_stages_still_run(self):
        result, statuses, calls = self.run_handoff(fail_unit=True)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertEqual([entry for entry in statuses if entry[0]], [(7, 'Full portable suite')])
        self.assertEqual(statuses[-1], (0, 'Non-destructive cleanup preview'))
        self.assertIn((0, 'Live ISO build'), statuses)
        self.assertIn((0, 'Native website HTTP smoke'), statuses)
        self.assertEqual(len(calls), 20)
