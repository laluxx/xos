import base64
import copy
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import fidelity as f


def raw(key='Return', arg='kitty', dispatcher='exec', **kwargs):
    return dict(key=key, keycode=0, modmask=64, submap='', dispatcher=dispatcher,
                arg=arg, locked=False, **kwargs)


def fixture(rows=None):
    return {'schema': 1, 'kind': 'impasto-fidelity',
            'sources': {root: {'available': False, 'files': {}, 'skipped': 0} for root in f.ROOTS},
            'hyprland': {'available': True, 'config_clean': True,
                         'binds': f.normalise_binds(rows or [raw()], '/home/ref')},
            'emacs': {'available': True, 'graphical_frame': True, 'init_loaded': True,
                      'version': '31.0', 'themes': ['kaolin-galaxy'],
                      'global_keys': dict.fromkeys(f.KEYS, 'example'),
                      'libraries': dict.fromkeys(f.LIBRARIES, True),
                      'functions': dict.fromkeys(f.FUNCTIONS, True),
                      'faces': {k: 'example' for k in (':family', ':height', ':weight', ':foreground', ':background')}}}


class FidelityTests(unittest.TestCase):
    def test_current_hyprland_ipc_retains_string_submap_and_all_flags(self):
        value=raw(submap_universal='',longPress=False,auto_consuming=True,allow_input_capture=True)
        row=f.normalise_binds([value],'/home/ref')[0]
        self.assertEqual(row['flags']['submap_universal'],'')
        self.assertTrue(row['flags']['auto_consuming'])
        self.assertTrue(row['flags']['allow_input_capture'])

    def test_unknown_boolean_flags_fail_instead_of_disappearing(self):
        with self.assertRaises(ValueError):
            f.normalise_binds([raw(future_unknown_flag=True)],'/home/ref')

    def test_native_lua_callback_addresses_are_opaque_and_process_local(self):
        a=f.normalise_binds([raw(dispatcher='function: 0x1234',arg='')],'/home/ref')
        b=f.normalise_binds([raw(dispatcher='function: 0x5678',arg='')],'/home/ref')
        self.assertTrue(a[0]['opaque'])
        self.assertEqual(a,b)
        self.assertIsNone(a[0]['arg_sha256'])

    def test_dispatcher_objects_without_arguments_do_not_prove_actions(self):
        row=f.normalise_binds([raw(dispatcher='HL.Dispatcher(exec_cmd)',arg='')],'/home/ref')[0]
        self.assertTrue(row['opaque'])
        self.assertIsNone(row['arg_sha256'])
    def test_hashes_mode_and_private_exclusions(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td); hypr = root / 'hypr'; hypr.mkdir()
            (hypr / 'a.lua').write_text('return 1')
            (hypr / 'a.lua').chmod(0o755)
            (hypr / 'secret.json').write_text('must not fingerprint')
            (hypr / '.git').mkdir(); (hypr / '.git' / 'config').write_text('private')
            (hypr / 'link.lua').symlink_to('/etc/passwd')
            files = f.file_inventory(root)['hypr']['files']
            self.assertEqual(list(files), ['a.lua'])
            self.assertTrue(files['a.lua']['executable'])
            self.assertEqual(files['a.lua']['sha256'], f.digest(b'return 1'))

    def test_real_make_source_and_exclusive_output(self):
        repo = Path(__file__).resolve().parents[2]
        with tempfile.TemporaryDirectory() as td:
            root = Path(td); (root / 'hypr').mkdir(); (root / 'hypr' / 'hyprland.lua').write_text('return 1')
            out = root / 'report.json'
            args = ['make', '-f', 'context/impasto.mk', 'impasto-source', f'CONFIG_ROOT={root}', f'OUTPUT={out}']
            one = subprocess.run(args, cwd=repo, capture_output=True)
            self.assertEqual(one.returncode, 0, one.stderr)
            self.assertEqual(out.stat().st_mode & 0o777, 0o600)
            previous = out.read_bytes()
            two = subprocess.run(args, cwd=repo, capture_output=True)
            self.assertNotEqual(two.returncode, 0)
            self.assertEqual(out.read_bytes(), previous)

    def test_missing_bind_and_changed_action(self):
        a = fixture([raw('E', 'emacsclient'), raw('Q', 'close')])
        b = fixture([raw('E', 'emacs')])
        report = f.compare(a, b)
        self.assertFalse(report['observed_parity'])
        self.assertEqual(report['binds']['missing'][0]['key'], 'Q')
        self.assertEqual(report['binds']['changed'][0]['key'], 'E')

    def test_home_normalisation_and_privacy(self):
        a = f.normalise_binds([raw(arg='run /home/ref/.config/hypr/a.sh private-argument')], '/home/ref')
        b = f.normalise_binds([raw(arg='run /home/xos/.config/hypr/a.sh private-argument')], '/home/xos')
        self.assertEqual(a, b)
        self.assertNotIn('private-argument', json.dumps(a))

    def test_opaque_lua_ids_are_not_behavior_proof(self):
        a = fixture([raw('E', '12', '__lua')]); b = fixture([raw('E', '99', '__lua')])
        report = f.compare(a, b)
        self.assertTrue(report['observed_parity'])
        self.assertFalse(report['full_behavior_verified'])
        self.assertEqual(len(report['binds']['opaque']), 1)

    def test_duplicates_order_flags_and_submaps(self):
        a = fixture([raw('E', 'one'), raw('E', 'two')]); b = fixture([raw('E', 'two'), raw('E', 'one')])
        self.assertFalse(f.compare(a, b)['observed_parity'])
        b = copy.deepcopy(a); b['hyprland']['binds'][0]['flags']['locked'] = True
        self.assertFalse(f.compare(a, b)['observed_parity'])
        b = copy.deepcopy(a); b['hyprland']['binds'][0]['submap'] = 'resize'
        self.assertFalse(f.compare(a, b)['observed_parity'])

    def test_editor_mismatch_and_missing_probe(self):
        a = fixture(); b = copy.deepcopy(a); b['emacs']['global_keys']['C-x j'] = 'unbound'
        report = f.compare(a, b)
        self.assertFalse(report['observed_parity'])
        self.assertIn('C-x j', report['editor_differences']['global_keys'])
        b['emacs'] = {'available': False}; b['hyprland']['binds'][0]['key'] = 'Z'
        report = f.compare(a, b)
        self.assertFalse(report['observed_parity'])
        self.assertEqual(report['binds']['missing'][0]['key'], 'Return')

    def test_rejects_empty_or_malformed_evidence(self):
        for rows in ([], [{'key': 'E'}], [dict(raw(), modmask=True)]):
            with self.assertRaises(ValueError):
                f.normalise_binds(rows, '/home/ref')
        a = fixture(); b = copy.deepcopy(a); b['emacs']['global_keys'] = {}
        with self.assertRaises(ValueError):
            f.compare(a, b)
        b = copy.deepcopy(a); b['hyprland']['binds'] = []
        with self.assertRaises(ValueError):
            f.compare(a, b)

    def test_hyprland_probe_no_mutating_calls(self):
        with patch.dict(os.environ, {'HYPRLAND_INSTANCE_SIGNATURE': 'fixture'}), patch.object(f, 'run', side_effect=[json.dumps([raw()]), '']) as runner:
            self.assertTrue(f.hyprland('/home/ref')['config_clean'])
            self.assertEqual([x.args[0] for x in runner.call_args_list], [['hyprctl', '-j', 'binds'], ['hyprctl', 'configerrors']])
        with patch.dict(os.environ, {}, clear=True):
            with self.assertRaises(ValueError):
                f.hyprland('/home/ref')

    def test_emacs_probe_uses_existing_server(self):
        sample = fixture()['emacs']; encoded = json.dumps(base64.b64encode(json.dumps(sample).encode()).decode())
        with patch.object(f, 'run', return_value=encoded) as runner:
            self.assertEqual(f.emacs('fixture'), sample)
            args = runner.call_args.args[0]
            self.assertEqual(args[:4], ['emacsclient', '--alternate-editor=/bin/false', '--socket-name', 'fixture'])
            self.assertNotIn('package-install', args[-1])
            self.assertNotIn('server-start', args[-1])

    def test_graphical_probe_cleans_its_owned_frame_even_if_observation_fails(self):
        with patch.object(f,'run',side_effect=['',ValueError('observation unavailable'),'t']) as runner:
            with self.assertRaises(ValueError): f.emacs(probe_frame=True)
            self.assertEqual(runner.call_count,3)
            self.assertIn('--create-frame',runner.call_args_list[0].args[0])
            cleanup=runner.call_args_list[-1].args[0][-1]
            self.assertIn('xos-reference-id',cleanup)
            self.assertIn('delete-frame',cleanup)


if __name__ == '__main__':
    unittest.main()
