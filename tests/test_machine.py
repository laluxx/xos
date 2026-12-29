"""Monad resolves machine policy; consumers validate and project its output."""
import copy
import json
import shutil
import subprocess
import unittest
from unittest.mock import patch

from xos.config import ROOT, load_manifest, validate_manifest, validate_machine
from xos.monad import compile_module, configured_compiler
from xos.profiles import load_profiles


DEFAULT = {'hostname': 'xos', 'timezone': 'UTC', 'locale': 'en_US.UTF-8'}
CUSTOM = {'hostname': 'atlas', 'timezone': 'Etc/UTC', 'locale': 'it_IT.UTF-8'}
BOUNDARIES = [
    {'hostname': '0', 'timezone': 'Etc/GMT+1', 'locale': 'fil_PH.UTF-8'},
    {'hostname': 'a' * 63, 'timezone': 'America/Argentina/Buenos_Aires', 'locale': 'en_US.UTF-8'},
]


class MachineTests(unittest.TestCase):
    def test_full_check_keeps_both_evaluation_failures_visible(self):
        from xos.checks import check
        for flake_code, expected, called in ((7, 7, False), (0, 9, True)):
            with self.subTest(flake_code=flake_code), \
                 patch('xos.checks.offline_checks', return_value=[]), \
                 patch('xos.monad.verify_system_lock', return_value=[]), \
                 patch('xos.checks.nix_command', return_value=['nix']), \
                 patch('xos.checks.evaluate_outputs', return_value=flake_code), \
                 patch('xos.backend.verify_machine_policy', return_value=9) as probe:
                self.assertEqual(check(), expected)
                self.assertEqual(probe.called, called)

    def test_public_projection_probe_is_locked_read_only_and_propagates_failure(self):
        from xos.cli import main
        with patch('xos.backend.nix_command', return_value=['nix']), \
             patch('xos.process.run_logged', return_value=7) as run:
            self.assertEqual(main(['test', '--machine-policy']), 7)
        command = run.call_args.args[0]
        self.assertIn('eval', command)
        self.assertIn('--no-update-lock-file', command)
        self.assertIn('--no-write-lock-file', command)
        self.assertIn('allow-import-from-derivation', command)
        self.assertIn(f'path:{ROOT}#lib.machineProjection', command)
        self.assertNotIn('build', command)

    def test_existing_editions_preserve_machine_identity_and_localization(self):
        self.assertEqual(load_manifest()['machine'], DEFAULT)
        for profile in load_profiles()['profiles']:
            expected = DEFAULT | {'timezone': 'Europe/Rome'} if profile['id'] in ('pixel', 'forge', 'studio') else DEFAULT
            self.assertEqual(profile['manifest']['machine'], expected, profile['id'])

    def test_missing_unknown_and_malformed_machine_policy_fails_closed(self):
        for machine in (None, {}, DEFAULT | {'timezone': '../Rome'},
                        DEFAULT | {'hostname': '-invalid'}, DEFAULT | {'hostname': 'UPPER'},
                        DEFAULT | {'hostname': 'x' * 64}, DEFAULT | {'hostname': 'a.b'},
                        DEFAULT | {'locale': 'en_US'}, DEFAULT | {'locale': 7},
                        DEFAULT | {'timezone': 'Europe//Rome'}, DEFAULT | {'timezone': 'Europe/Rome\n'},
                        DEFAULT | {'timezome': 'UTC'}):
            manifest = copy.deepcopy(load_manifest())
            manifest['machine'] = machine
            with self.subTest(machine=machine), self.assertRaisesRegex(ValueError, 'machine'):
                validate_manifest(manifest)
        manifest = copy.deepcopy(load_manifest())
        manifest.pop('machine', None)
        with self.assertRaisesRegex(ValueError, 'machine'):
            validate_manifest(manifest)

    def test_valid_machine_boundaries_are_accepted_by_the_consumer(self):
        for value in BOUNDARIES:
            with self.subTest(value=value):
                self.assertEqual(validate_machine(value), value)

    @unittest.skipUnless(configured_compiler(), 'Monad compiler unavailable')
    def test_real_monad_preserves_valid_boundary_values(self):
        expressions = ['(emit-machine (Machine ' + ' '.join(json.dumps(value[key])
                       for key in ('hostname', 'timezone', 'locale')) + '))' for value in BOUNDARIES]
        expression = '"[" ++ ' + ' ++ "," ++ '.join(expressions) + ' ++ "]"'
        source = f'import XOS.System\nmodule Main\nshow ({expression})\n'
        self.assertEqual(compile_module('profiles.mon', source=source), BOUNDARIES)

    @unittest.skipUnless(configured_compiler(), 'Monad compiler unavailable')
    def test_real_monad_resolves_inheritance_and_explicit_replacement(self):
        source = (ROOT / 'profiles.mon').read_text().replace('show (emit-profiles xos profiles)', '''
define custom :: Profile
  Profile "custom" "Custom" "pixel" "Explicit machine policy" "#abcdef" (list) (list) True (profile-services profiles "pixel") (Machine "atlas" "Etc/UTC" "it_IT.UTF-8")
define child :: Profile
  Profile "child" "Child" "custom" "Inherited machine policy" "#abcdef" (list) (list) True (profile-services profiles "pixel") nil
show (emit-profiles xos (append profiles (list custom child)))
''')
        result = compile_module('profiles.mon', source=source)
        manifests = {p['id']: p['manifest'] for p in result['profiles']}
        self.assertEqual(manifests['custom']['machine'], CUSTOM)
        self.assertEqual(manifests['child']['machine'], CUSTOM)
        self.assertEqual(manifests['pixel']['machine']['timezone'], 'Europe/Rome')

    @unittest.skipUnless(configured_compiler(), 'Monad compiler unavailable')
    def test_real_monad_rejects_invalid_machine_values(self):
        for value in ('Machine "-invalid" "UTC" "en_US.UTF-8"',
                      'Machine "xos" "Europe//Rome" "en_US.UTF-8"',
                      'Machine "xos" "UTC" "not-a-locale"'):
            source = f'import XOS.System\nmodule Main\nshow (emit-machine ({value}))\n'
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, 'machine'):
                compile_module('profiles.mon', source=source)

    @unittest.skipUnless(shutil.which('nix-instantiate'), 'Nix evaluator unavailable')
    def test_pure_nix_adapter_uses_custom_values_and_rejects_unknown_fields(self):
        def evaluate(machine):
            value = json.dumps(json.dumps(machine))
            return subprocess.run(['nix-instantiate', '--eval', '--strict', '--json', '--store', 'dummy://',
                '--expr', f'(import {ROOT}/nix/machine-policy.nix).project (builtins.fromJSON {value})'],
                capture_output=True, text=True, timeout=15)
        for machine in [CUSTOM, *BOUNDARIES]:
            result = evaluate(machine)
            self.assertEqual(result.returncode, 0, result.stderr)
            projection = json.loads(result.stdout)
            self.assertEqual(projection['networking']['hostName'], machine['hostname'])
            self.assertEqual(projection['time']['timeZone'], machine['timezone'])
            self.assertEqual(projection['i18n']['defaultLocale'], machine['locale'])
        for value in (None, {}, DEFAULT | {'timezome': 'UTC'}, DEFAULT | {'hostname': '-invalid'},
                      DEFAULT | {'timezone': 'Europe//Rome'}, DEFAULT | {'locale': 7}):
            with self.subTest(value=value):
                self.assertNotEqual(evaluate(value).returncode, 0)


if __name__ == '__main__':
    unittest.main()
