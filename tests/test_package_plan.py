"""Synthetic interchange fixtures only; never generate production Monad declarations in Python."""
import hashlib
import json
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT, load_manifest
from xos.monad import source_fingerprint, verify_system_lock


class PackagePlanTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name) / 'xos'
        self.root.mkdir()
        for name in ('system.mon', 'profiles.mon', 'xos.json', 'flake.lock', 'Makefile'):
            shutil.copy2(ROOT / name, self.root / name)
        for name in ('XOS', 'xos'):
            shutil.copytree(ROOT / name, self.root / name, ignore=shutil.ignore_patterns('__pycache__'))
        base = load_manifest(self.root)
        def profile(name, packages, services):
            return {'id': name, 'manifest': {**base, 'profile': name, 'desktop': name != 'core',
                                              'services': services, 'packages': packages}}
        self.catalogue = {'schema': 1, 'default': 'core', 'profiles': [
            profile('core', [{'nix': 'git', 'role': 'Old role'}, {'nix': 'curl', 'role': 'Network'},
                             {'nix': 'fish', 'role': 'Shell'}], ['network']),
            profile('forge', [{'nix': 'gdb', 'role': 'Debugger'}, {'nix': 'git', 'role': 'New role'},
                              {'nix': 'fish', 'role': 'Shell'}], ['audio', 'network'])]}
        self.write_fixture()

    def write_fixture(self):
        (self.root / 'profiles.json').write_text(json.dumps(self.catalogue))
        self.lock = {'schema': 1, 'language': 'Monad', 'source_sha256': source_fingerprint(self.root),
                     'manifest_sha256': self.digest('xos.json'), 'profiles_sha256': self.digest('profiles.json'),
                     'compiler_sha256': 'a' * 64}
        (self.root / 'system.lock.json').write_text(json.dumps(self.lock))

    def digest(self, name):
        return hashlib.sha256((self.root / name).read_bytes()).hexdigest()

    def make(self, args):
        env = {**os.environ, 'XDG_STATE_HOME': str(Path(self.temp.name) / 'state'), 'NO_COLOR': '1'}
        return subprocess.run(['make', '--no-print-directory', 'run', 'ARGS=' + args], cwd=self.root,
                              env=env, text=True, capture_output=True, timeout=15)

    def test_profile_hash_tamper(self):
        self.assertEqual(verify_system_lock(self.root), [])
        with (self.root / 'profiles.json').open('a') as f:
            f.write('\n')
        self.assertTrue(any('profiles.json' in e for e in verify_system_lock(self.root)))

    def test_missing_profile_hash(self):
        del self.lock['profiles_sha256']
        (self.root / 'system.lock.json').write_text(json.dumps(self.lock))
        self.assertTrue(verify_system_lock(self.root))

    def test_make_json_plan(self):
        result = self.make('--package-plan core forge --json')
        self.assertEqual(result.returncode, 0, result.stderr)
        plan = json.loads(result.stdout)
        self.assertEqual(plan['packages']['add'], [{'nix': 'gdb', 'role': 'Debugger'}])
        self.assertEqual(plan['packages']['remove'][0]['nix'], 'curl')
        self.assertEqual(plan['packages']['unchanged'][0]['nix'], 'fish')
        self.assertEqual(plan['packages']['metadata_changed'][0]['nix'], 'git')
        self.assertEqual(plan['services']['add'], ['audio'])
        self.assertEqual(plan['host_changes'], [])
        self.assertFalse(plan['resolved'])
        self.assertEqual(plan['inputs']['flake_lock_sha256'], self.digest('flake.lock'))
        self.assertEqual(plan, json.loads(self.make('--package-plan core forge --json').stdout))

    def test_machine_changes_are_visible_in_json_and_text_previews(self):
        self.catalogue['profiles'][0]['manifest']['machine'] = {
            'hostname': 'xos', 'timezone': 'UTC', 'locale': 'en_US.UTF-8'}
        self.catalogue['profiles'][1]['manifest']['machine'] = {
            'hostname': 'atlas', 'timezone': 'Europe/Rome', 'locale': 'it_IT.UTF-8'}
        self.write_fixture()
        result = self.make('--package-plan core forge --json')
        self.assertEqual(result.returncode, 0, result.stderr)
        plan = json.loads(result.stdout)
        self.assertEqual(plan['machine']['before'], self.catalogue['profiles'][0]['manifest']['machine'])
        self.assertEqual(plan['machine']['after'], self.catalogue['profiles'][1]['manifest']['machine'])
        text = self.make('--package-plan core forge')
        self.assertEqual(text.returncode, 0, text.stderr)
        for value in ('atlas', 'Europe/Rome', 'it_IT.UTF-8'):
            self.assertIn(value, text.stdout)

    def test_noop_and_reverse(self):
        plan = json.loads(self.make('--package-plan core core --json').stdout)
        self.assertEqual(plan['packages']['add'], [])
        self.assertEqual(plan['packages']['remove'], [])
        reverse = json.loads(self.make('--package-plan forge core --json').stdout)
        self.assertEqual(reverse['packages']['add'][0]['nix'], 'curl')

    def test_stale_and_missing_inputs_fail_closed(self):
        for name in ('profiles.json', 'xos.json', 'system.mon'):
            with self.subTest(name=name):
                path = self.root / name
                old = path.read_bytes()
                path.write_bytes(old + b'\n')
                result = self.make('--package-plan core forge --json')
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, '')
                path.write_bytes(old)
        (self.root / 'profiles.json').unlink()
        self.assertNotEqual(self.make('--package-plan core forge').returncode, 0)

    def test_unknown_profile_and_conflicting_actions(self):
        self.assertIn('unknown profile', self.make('--package-plan core unknown').stderr)
        self.assertNotEqual(self.make('--package-plan core forge --iso').returncode, 0)

    def test_plain_output_and_no_source_mutations(self):
        names = ('system.mon', 'profiles.json', 'xos.json', 'system.lock.json', 'flake.lock')
        before = {name: self.digest(name) for name in names}
        result = self.make('--package-plan core forge')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('ADD', result.stdout)
        self.assertIn('REMOVE', result.stdout)
        self.assertNotIn('\x1b', result.stdout)
        self.assertEqual(before, {name: self.digest(name) for name in names})

    def test_invalid_emitted_catalogue(self):
        self.catalogue['profiles'][0]['manifest']['services'] = 'network'
        self.write_fixture()
        result = self.make('--package-plan core forge --json')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('services', result.stderr)

    def test_unknown_service_cannot_be_previewed_as_a_supported_change(self):
        self.catalogue['profiles'][1]['manifest']['services'].append('netwrok')
        self.write_fixture()
        result = self.make('--package-plan core forge --json')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, '')
        self.assertIn('forge', result.stderr)
        self.assertIn('netwrok', result.stderr)
        self.assertNotIn('Traceback', result.stderr)

    def test_unsupported_service_diagnostic_cannot_inject_terminal_controls(self):
        self.catalogue['profiles'][1]['manifest']['services'].append('\x1b[2Junknown\nservice')
        self.write_fixture()
        result = self.make('--package-plan core forge --json')
        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn('\x1b', result.stderr)
        self.assertNotIn('unknown\nservice', result.stderr)

    def test_bad_manifest_types_are_rejected_without_traceback(self):
        self.catalogue['profiles'][0]['manifest']['packages'][0]['nix'] = 7
        self.write_fixture()
        result = self.make('--package-plan core forge --json')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('invalid Nix attribute', result.stderr)
        self.assertNotIn('Traceback', result.stderr)

    def test_terminal_controls_in_metadata_are_not_rendered(self):
        self.catalogue['profiles'][1]['manifest']['packages'][0]['role'] = '\x1b[2JDebugger\nmore'
        self.write_fixture()
        result = self.make('--package-plan core forge')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn('\x1b', result.stdout)
        self.assertNotIn('\nmore', result.stdout)

    def test_semantic_colors(self):
        import io
        from unittest.mock import patch
        from xos.package_plan import package_plan, print_plan
        from xos.ui import Capabilities
        with patch('xos.ui.capabilities', return_value=Capabilities(True, False)), patch('sys.stdout', new_callable=io.StringIO) as out:
            print_plan(package_plan('core', 'forge', self.root))
            value = out.getvalue()
        for rgb in ('131;245;193', '255;129;151', '246;207;131'):
            self.assertIn('\x1b[1;38;2;' + rgb + 'm', value)
