"""Both consumers must reject service policy they cannot implement.

Nix checks evaluate a pure local function with the dummy store, without
Nixpkgs, network access, realization or a running daemon.
"""
import json
import shutil
import subprocess
import unittest

from xos.config import ROOT


@unittest.skipUnless(shutil.which('nix-instantiate'), 'Nix evaluator unavailable')
class NixServicePolicyTests(unittest.TestCase):
    def evaluate(self, expression):
        return subprocess.run([
            'nix-instantiate', '--eval', '--strict', '--json', '--store', 'dummy://',
            '--expr', f'let policy = import {ROOT}/nix/service-policy.nix; in {expression}',
        ], capture_output=True, text=True, timeout=15)

    def test_supported_services_match_the_python_capability_boundary(self):
        from xos.config import SUPPORTED_SERVICES, validate_services
        result = self.evaluate('policy.supported')
        self.assertEqual(result.returncode, 0, result.stderr)
        supported = json.loads(result.stdout)
        self.assertEqual(set(supported), SUPPORTED_SERVICES)
        self.assertEqual(validate_services(supported), supported)
        for service in supported:
            result = self.evaluate(f'policy.validate "fixture" [ {json.dumps(service)} ]')
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(json.loads(result.stdout), [service])

    def test_unsupported_duplicate_and_malformed_services_fail_closed(self):
        for expression in ('[ "netwrok" ]', '[ "network" "network" ]',
                           '[ 1 ]', '[ null ]', '"network"', 'null'):
            with self.subTest(expression=expression):
                result = self.evaluate(f'policy.validate "fixture" ({expression})')
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('fixture', result.stderr)

    def test_no_optional_services_is_valid(self):
        result = self.evaluate('policy.validate "fixture" []')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout), [])


if __name__ == '__main__':
    unittest.main()
