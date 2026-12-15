import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT


class QualityGateTests(unittest.TestCase):
    def test_public_gate_options_survive_cycle_overlays(self):
        result = subprocess.run(['make', '--no-print-directory', 'check', 'ARGS=--help'],
                                cwd=ROOT, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('--ci', result.stdout)
        self.assertIn('--workflows', result.stdout)
    def test_failed_stage_is_reported_with_run_identity_and_later_stages(self):
        from xos.ci import run_gate
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp)
            def execute(args, **kwargs):
                return subprocess.CompletedProcess(args, 7 if 'ARGS=--offline' in args else 0, stdout='a'*40)
            with patch('xos.ci.subprocess.run', side_effect=execute), \
                 patch.dict(os.environ, GITHUB_RUN_ID='1234', GITHUB_RUN_ATTEMPT='2', GITHUB_JOB='portable'):
                self.assertEqual(run_gate(ROOT, state), 1)
            result = json.loads((state/'ci/latest.json').read_text())
            self.assertEqual(result['ci_id'], 'github:1234:2:portable')
            self.assertEqual([x['exit_code'] for x in result['stages'] if x['exit_code']], [7])
            self.assertEqual(result['stages'][-1]['name'], 'Portable regressions')
            self.assertFalse(result['ok'])

    def test_lock_mutation_fails_even_when_commands_succeed(self):
        from xos.ci import run_gate
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)/'source'; root.mkdir()
            for name in ('flake.lock', 'system.lock.json', 'toolchain.lock.json', 'profiles.json', 'xos.json'):
                (root/name).write_text('{}')
            def execute(args, **kwargs):
                (root/'flake.lock').write_text('changed')
                return subprocess.CompletedProcess(args, 0)
            with patch('xos.ci.subprocess.run', side_effect=execute):
                self.assertEqual(run_gate(root, Path(tmp)/'state'), 1)
            data = json.loads((Path(tmp)/'state/ci/latest.json').read_text())
            self.assertFalse(data['inputs_unchanged'])

    def test_workflows_are_immutable_and_restricted(self):
        import re
        paths = list((ROOT/'.github/workflows').glob('*.yml'))
        self.assertTrue(paths, 'CI workflows are missing')
        for path in paths:
            text = path.read_text()
            self.assertNotIn('pull_request_target', text)
            self.assertIn('contents: read', text)
            for action in re.findall(r'uses:\s*(\S+)', text):
                self.assertRegex(action, r'^[\w-]+/[\w-]+@[0-9a-f]{40}$')
        portable = (ROOT/'.github/workflows/ci.yml').read_text()
        self.assertIn('make check ARGS=--ci', portable)
        self.assertIn('if: always()', portable)


if __name__ == '__main__':
    unittest.main()
