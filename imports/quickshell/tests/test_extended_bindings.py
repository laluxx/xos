import sys
from pathlib import Path
import unittest
from unittest.mock import patch
import subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
import extended_bindings as extra

class ExtendedBindingsTest(unittest.TestCase):
    def row(self, key='A', **kwargs):
        return dict({'key':key,'modmask':65,'submap':'','keycode':0,'dispatcher':'exec','arg':'other'},**kwargs)
    def test_unoccupied_only(self):
        self.assertEqual(extra.classify([], 'A','qs'),'free')
        self.assertEqual(extra.classify([self.row()], 'A','qs'),'conflict')
        self.assertEqual(extra.classify([self.row('a',submap='resize')], 'A','qs'),'conflict')
        self.assertEqual(extra.classify([self.row(modmask=64)], 'A','qs'),'free')
    def test_code_based_aliases_decline_installation(self):
        self.assertEqual(extra.classify([self.row('code:38',keycode=38)],'A','qs'),'conflict')
    def test_existing_exact_command_is_idempotent(self):
        row=self.row(arg=extra.base.ipc_command('qs',*extra.EXTRAS['A']))
        self.assertEqual(extra.classify([row],'A','qs'),'installed')
        self.assertEqual(extra.classify([row,row],'A','qs'),'conflict')
    def test_opaque_lua_requires_exact_description(self):
        row=self.row(dispatcher='__lua',description=extra.description('A'))
        self.assertEqual(extra.classify([row],'A','qs'),'installed')
        self.assertEqual(extra.classify([dict(row,description='custom')],'A','qs'),'conflict')
    def test_install_uses_bind_only_no_unbind(self):
        ok=subprocess.CompletedProcess([],0,'ok','')
        for lua in [True,False]:
            with patch.object(extra.base,'run',return_value=ok) as run:
                extra.install('A','qs',lua)
                args=' '.join(run.call_args.args)
                self.assertIn('ipc call panel toggle appearance',args)
                self.assertNotIn('unbind',args)
                self.assertIn(extra.description('A'),args)
