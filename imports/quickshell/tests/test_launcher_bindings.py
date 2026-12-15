import contextlib
import importlib.util
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parent.parent

def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / 'scripts' / (name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

bindings = load('launcher_bindings')
apps = load('applications')

def row(key, mask=64, description='', dispatcher='exec', arg='', submap=''):
    return {'key': key, 'modmask': mask, 'description': description,
            'dispatcher': dispatcher, 'arg': arg, 'submap': submap}

class BindingsTest(unittest.TestCase):
    def test_scope_is_top_level_not_nested(self):
        command = bindings.ipc_command('/usr/bin/qs', 'apps')
        self.assertIn(str(ROOT / 'shell.qml'), command)
        self.assertNotIn('caelestia/shell.qml', command)
        self.assertTrue(command.endswith('ipc call panel apps'))

    def test_only_exact_super_chords_in_default_submap(self):
        rows = [row('x'), row('X',65), row('x',submap='resize'), row('c'), row('a')]
        self.assertEqual(bindings.matching(rows,'X'), rows[:1])
        self.assertEqual(bindings.matching(rows,'C'), [rows[3]])

    def test_lua_commands_are_specific_and_preserve_other_keys(self):
        source = bindings.lua_source([row('x'),row('c'),row('z')],'/usr/bin/qs')
        self.assertIn('hl.unbind("SUPER + x")',source)
        self.assertIn('hl.bind("SUPER + X"',source)
        self.assertIn('hl.bind("SUPER + C"',source)
        self.assertNotIn('SUPER + Z',source)
        self.assertIn('ipc call panel toggle session',source)
        self.assertIn(bindings.DESCRIPTIONS['X'],source)

    def test_desktop_bind_is_path_qualified_and_preserves_shifted_d(self):
        rows = [row('D'), row('D',65), row('d',submap='resize')]
        self.assertEqual(bindings.matching(rows,'D'), rows[:1])
        self.assertTrue(bindings.ipc_command('/usr/bin/qs',*bindings.ACTIONS['D']).endswith('ipc call panel desktop'))
        self.assertIn('hl.bind("SUPER + D"',bindings.lua_source(rows,'/usr/bin/qs'))
        with patch.object(bindings,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'named submap'):
                bindings.apply(rows,'/usr/bin/qs')
            run.assert_not_called()

    def test_conflicting_bind_is_reported(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            ready = bindings.report([row('X'),row('X'),row('C')],'/usr/bin/qs')
        self.assertFalse(ready)
        self.assertIn('CONFLICT',out.getvalue())

    def test_three_owned_bindings_are_accepted(self):
        rows = [row(key,description=bindings.DESCRIPTIONS[key],dispatcher='__lua') for key in bindings.ACTIONS]
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertTrue(bindings.report(rows,'/usr/bin/qs'))

    def test_legacy_direct_dispatch_verified(self):
        rows = [row(key,arg=bindings.ipc_command('/usr/bin/qs',*action)) for key,action in bindings.ACTIONS.items()]
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertTrue(bindings.report(rows,'/usr/bin/qs'))

    def test_lua_failure_is_not_retried_as_legacy(self):
        ok = subprocess.CompletedProcess([],0,'ok\n','')
        failed = subprocess.CompletedProcess([],0,'Lua error','')
        with patch.object(bindings,'run',side_effect=[ok,failed]) as run:
            with self.assertRaises(RuntimeError):
                bindings.apply([row('X')],'/usr/bin/qs')
            self.assertEqual(run.call_count,2)

    def test_named_submap_is_not_mutated(self):
        with patch.object(bindings,'run') as run:
            with self.assertRaisesRegex(RuntimeError,'named submap'):
                bindings.apply([row('X',submap='resize')],'/usr/bin/qs')
            run.assert_not_called()

    def test_legacy_fallback_when_eval_not_available(self):
        ok = subprocess.CompletedProcess([],0,'ok\n','')
        failed = subprocess.CompletedProcess([],1,'unknown command','')
        with patch.object(bindings,'run',side_effect=[failed]+[ok]*6) as run:
            bindings.apply([row('X'),row('C'),row('D')],'/usr/bin/qs')
            self.assertEqual(run.call_count,7)
            self.assertIn('SUPER,X,' + bindings.DESCRIPTIONS['X'] + ',exec',run.call_args_list[2].args[-1])

class DesktopEntryTest(unittest.TestCase):
    def test_individual_metadata_fields_and_terminal_flag(self):
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp) / 'test.desktop'
            file.write_text('[Desktop Entry]\nType=Application\nName=Test\nComment=Visit sites\nGenericName=Browser\nKeywords=internet;secure;\nTerminal=true\nExec=test --foo\nStartupWMClass=TestClass\nCategories=Network;WebBrowser;\n')
            entry = apps.read_entry(file)
            self.assertEqual(entry['comment'],'Visit sites')
            self.assertEqual(entry['genericName'],'Browser')
            self.assertEqual(entry['desktopKeywords'],'internet;secure;')
            self.assertTrue(entry['terminal'])
            self.assertEqual(entry['categories'],['Network','WebBrowser'])
            self.assertEqual(entry['wmclass'],'TestClass')
            self.assertEqual(entry['exec'],'test --foo')

if __name__ == '__main__':
    unittest.main()
