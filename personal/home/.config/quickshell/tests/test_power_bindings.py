import json
from pathlib import Path
import re
import subprocess
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import bind_power as bank
import extended_bindings as extra


class PowerBindingsTest(unittest.TestCase):
    def row(self, **kwargs):
        return dict({'key': 'U', 'modmask': 65, 'submap': '', 'keycode': 0,
                     'dispatcher': 'exec', 'arg': 'other'}, **kwargs)

    def test_exactly_fifty_unique_chords_and_actions(self):
        self.assertEqual(len(bank.BINDINGS), 50)
        self.assertEqual(len({(b.mask, b.key) for b in bank.BINDINGS}), 50)
        self.assertEqual(len({b.action for b in bank.BINDINGS}), 50)
        self.assertEqual(len({b.description for b in bank.BINDINGS}), 50)
        self.assertEqual(bank.USAGE.action, ('panel', 'open', 'screentime'))
        self.assertNotIn((64, 'U'), {(b.mask, b.key) for b in bank.BINDINGS})
        self.assertEqual(extra.EXTRAS['U'], ('open', 'screentime'))
        self.assertEqual(extra.description('U'), bank.USAGE.description)

    def test_targets_exist_in_ipc_and_catalogues(self):
        qml = (ROOT / 'Commands.qml').read_text()
        panel = re.search(r'target: "panel"\s+readonly property var names: (\[.*?\])', qml, re.S)
        names = json.loads(panel.group(1))
        for b in bank.BINDINGS:
            with self.subTest(chord=b.chord):
                target, verb, *params = b.action
                section = qml.split(f'target: "{target}"', 1)[1].split('IpcHandler {', 1)[0]
                self.assertRegex(section, rf'function {verb}\(')
                if (target, verb) == ('panel', 'open'):
                    self.assertIn(params[0], names)
                if (target, verb) == ('panel', 'mediaAction'):
                    self.assertIn(f'id === "{params[0]}"', (ROOT / 'services/MediaService.qml').read_text())
                if (target, verb) == ('settings', 'open'):
                    self.assertIn(f'"id": "{params[0]}"', (ROOT / 'components/SettingsSearch.js').read_text())
                if (target, verb) == ('capture', 'open'):
                    self.assertIn(params[0], ['region', 'window', 'screen'])

    def test_usage_migration_never_touches_existing_super_u(self):
        b = bank.USAGE
        self.assertEqual(bank.classify([self.row(modmask=64)], b, 'qs'), 'free')
        self.assertEqual(bank.classify([self.row(arg=bank.base.ipc_command('qs', 'search', 'universal'))], b, 'qs'), 'legacy-usage-conflict')
        self.assertEqual(bank.classify([self.row(dispatcher='__lua', description='Quickshell · Extra U (direct IPC)')], b, 'qs'), 'legacy-usage-conflict')
        self.assertEqual(bank.classify([self.row(dispatcher='global', arg='quickshell:screentime')], b, 'qs'), 'native')
        self.assertEqual(bank.classify([self.row()], b, 'qs'), 'conflict')

    def test_occupied_flags_submaps_codes_and_duplicates(self):
        b = bank.USAGE
        row = self.row(arg=b.command('qs'))
        self.assertEqual(bank.classify([row], b, 'qs'), 'installed')
        self.assertEqual(bank.classify([row, row], b, 'qs'), 'conflict')
        for flag in bank.FLAGS:
            self.assertEqual(bank.classify([dict(row, **{flag: True})], b, 'qs'), 'conflict')
        self.assertEqual(bank.classify([dict(row, submap='resize')], b, 'qs'), 'conflict')
        self.assertEqual(bank.classify([self.row(key='code:24', keycode=24), row], b, 'qs'), 'conflict')
        self.assertEqual(bank.classify([self.row(dispatcher='__lua', description=b.description)], b, 'qs'), 'installed')

    def test_install_has_no_unbind_reload_or_file_mutation(self):
        for b in bank.BINDINGS:
            for lua in [True, False]:
                with patch.object(bank.base, 'run', return_value=subprocess.CompletedProcess([], 0, 'ok', '')) as run:
                    bank.install(b, 'qs', lua)
                    argv = ' '.join(run.call_args.args)
                    self.assertIn(b.description, argv)
                    self.assertNotIn('unbind', argv)
                    self.assertNotIn('reload', argv)
                    self.assertIn('ipc call ' + ' '.join(b.action), argv)

    def test_offline_list(self):
        p = subprocess.run([sys.executable, str(ROOT / 'scripts/bind_power.py'), '--list'], capture_output=True, text=True, check=True)
        self.assertEqual(len(p.stdout.splitlines()), 50)
        self.assertIn('SUPER + SHIFT + U', p.stdout.splitlines()[0])

    def test_persistent_candidates_are_reviewable_and_usage_only(self):
        for dialect in ('lua', 'hyprlang'):
            p = subprocess.run([sys.executable, str(ROOT / 'scripts/bind_power.py'), '--emit', dialect, '--usage-only'], capture_output=True, text=True, check=True)
            self.assertEqual(len(p.stdout.splitlines()), 2)
            self.assertIn('ipc call panel open screentime', p.stdout)
            self.assertNotIn('unbind', p.stdout)
            self.assertIn('SUPER + SHIFT + U' if dialect == 'lua' else 'SUPER SHIFT,U', p.stdout)
