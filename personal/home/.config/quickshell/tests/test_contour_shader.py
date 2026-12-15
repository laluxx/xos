from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import subprocess

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import build_contour_shader as shader
import extended_bindings as binds


class ShaderBuildTest(unittest.TestCase):
    def test_success_publishes_verified_package(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            output = root / 'generated' / 'shader.qsb'
            def fake_run(args, **kwargs):
                if '--qt6' in args:
                    Path(args[args.index('-o') + 1]).write_bytes(b'fixture')
                else:
                    self.assertEqual(Path(args[-1]).read_bytes(), b'fixture')
                return subprocess.CompletedProcess(args, 0)
            with patch.object(shader.subprocess, 'run', side_effect=fake_run) as run:
                self.assertEqual(shader.bake('qsb', root/'source.frag', output), output)
                self.assertEqual(run.call_count, 2)
            self.assertEqual(output.read_bytes(), b'fixture')

    def test_failed_verification_preserves_existing_binary(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            output = root / 'shader.qsb'
            output.write_bytes(b'previous')
            def fake_run(args, **kwargs):
                if '--qt6' in args:
                    Path(args[args.index('-o') + 1]).write_bytes(b'invalid')
                else:
                    raise subprocess.CalledProcessError(1, args)
            with patch.object(shader.subprocess, 'run', side_effect=fake_run):
                with self.assertRaises(subprocess.CalledProcessError):
                    shader.bake('qsb', root/'source.frag', output)
            self.assertEqual(output.read_bytes(), b'previous')

    def test_missing_tool_is_detected(self):
        with patch.dict(shader.os.environ, {'QSB': '/invalid/qsb'}):
            self.assertIsNone(shader.find_qsb())

    def test_digit_bank_conflicts_are_checked_separately(self):
        row = dict(key='1',modmask=72,submap='',keycode=0,dispatcher='exec',arg='other')
        self.assertEqual(binds.classify([row], '1', 'qs', True), 'conflict')
        self.assertEqual(binds.classify([dict(row,modmask=65)], '1', 'qs', True), 'free')
        self.assertEqual(binds.classify([dict(row,arg=binds.base.ipc_command('qs',*binds.VISUALIZER['1']))], '1', 'qs', True), 'installed')
        self.assertEqual(binds.classify([dict(row,key='code:12',keycode=12)], '1', 'qs', True), 'conflict')

    def test_digit_install_does_not_unbind(self):
        ok = subprocess.CompletedProcess([],0,'ok','')
        for lua in (True, False):
            with patch.object(binds.base,'run',return_value=ok) as run:
                binds.install('1','qs',lua,True)
                args=' '.join(run.call_args.args)
                self.assertIn('contour-style',args)
                self.assertNotIn('unbind',args)
                self.assertIn('ALT',args)
