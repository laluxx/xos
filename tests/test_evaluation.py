"""Evaluate one output per process: never retain the complete Nix graph."""
import json
import subprocess
import tempfile
import shutil
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT


class EvaluationTests(unittest.TestCase):
    def test_memory_admission_is_refreshed_before_every_output(self):
        from xos.checks import evaluate_outputs
        targets = ['checks.x.a.drvPath', 'checks.x.b.drvPath']
        with tempfile.TemporaryDirectory() as temporary, \
             patch('xos.checks.state_dir', return_value=Path(temporary)), \
             patch('xos.checks.nix_command', side_effect=[['catalogue'], ['first-budget'], ['second-budget']]), \
             patch('xos.checks.subprocess.run', return_value=subprocess.CompletedProcess([], 0, json.dumps(targets), '')), \
             patch('xos.checks.run_logged', return_value=0) as run:
            self.assertEqual(evaluate_outputs(), 0)
        self.assertEqual([call.args[0][0] for call in run.call_args_list], ['first-budget', 'second-budget'])

    @unittest.skipUnless(shutil.which('nix-instantiate'), 'Nix evaluator unavailable')
    def test_catalogue_covers_output_names_without_forcing_graphs(self):
        expression = f'''import {ROOT}/nix/evaluation-targets.nix {{
          system = "fixture";
          flake = {{
            packages.fixture.a = throw "package forced";
            checks.fixture.b = throw "check forced";
            devShells.fixture.default = throw "shell forced";
            nixosConfigurations.c = throw "system forced";
          }};
        }}'''
        result = subprocess.run(['nix-instantiate', '--eval', '--strict', '--json',
            '--store', 'dummy://', '--expr', expression], capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout), [
            'packages.fixture.a.drvPath', 'checks.fixture.b.drvPath',
            'devShells.fixture.default.drvPath', 'nixosConfigurations.c.config.system.build.toplevel.drvPath'])

    def test_outputs_are_evaluated_sequentially_in_fresh_locked_processes(self):
        from xos.checks import evaluate_outputs
        targets = ['checks.x86_64-linux.unit.drvPath', 'packages.x86_64-linux.iso-pixel.drvPath']
        with tempfile.TemporaryDirectory() as temporary, \
             patch('xos.checks.state_dir', return_value=Path(temporary)), \
             patch('xos.checks.nix_command', return_value=['nix']), \
             patch('xos.checks.subprocess.run', return_value=subprocess.CompletedProcess([], 0, json.dumps(targets), '')), \
             patch('xos.checks.run_logged', side_effect=[0, 0]) as run:
            self.assertEqual(evaluate_outputs(), 0)
        self.assertEqual(len(run.call_args_list), 2)
        for call, target in zip(run.call_args_list, targets):
            command = call.args[0]
            self.assertIn('eval', command)
            self.assertIn('--no-update-lock-file', command)
            self.assertIn('--no-write-lock-file', command)
            self.assertIn('allow-import-from-derivation', command)
            self.assertIn('--apply', command)
            self.assertEqual(command[-1], f'path:{ROOT}#{target.removesuffix(".drvPath")}')

    @unittest.skipUnless(shutil.which('nix-instantiate'), 'Nix evaluator unavailable')
    def test_derivation_probe_rejects_non_derivation_outputs(self):
        from xos.checks import DERIVATION_PROBE
        for value in ('{}', '"not a derivation"', '{ type = "derivation"; drvPath = 7; }'):
            result = subprocess.run(['nix-instantiate', '--eval', '--strict', '--store', 'dummy://',
                '--expr', f'({DERIVATION_PROBE}) ({value})'], capture_output=True, text=True, timeout=15)
            self.assertNotEqual(result.returncode, 0)

    def test_failed_or_oom_killed_output_cannot_be_reported_as_success(self):
        from xos.checks import evaluate_outputs
        for code in (7, 137):
            with self.subTest(code=code), tempfile.TemporaryDirectory() as temporary, \
                 patch('xos.checks.state_dir', return_value=Path(temporary)), \
                 patch('xos.checks.nix_command', return_value=['nix']), \
                 patch('xos.checks.subprocess.run', return_value=subprocess.CompletedProcess([], 0,
                    json.dumps(['checks.x86_64-linux.unit.drvPath', 'checks.x86_64-linux.other.drvPath']), '')), \
                 patch('xos.checks.run_logged', return_value=code) as run:
                self.assertEqual(evaluate_outputs(), code)
                self.assertEqual(run.call_count, 1)


if __name__ == '__main__':
    unittest.main()
