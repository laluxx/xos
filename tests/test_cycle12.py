import hashlib
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT


def fixture(source):
    common = dict(name='xos-session-info', version='0.1.0', source='recipes/session-info.sh',
                  sha256=hashlib.sha256(source).hexdigest(), builder='shell-script',
                  native_inputs=['makeWrapper'], runtime_inputs=['coreutils'],
                  phases=['install', 'installCheck'])
    return {'schema':1, 'recipes':[dict(common, variant='minimal', details=False),
                                    dict(common, variant='details', details=True)]}


class RecipeTests(unittest.TestCase):
    def test_validate_and_select_typed_recipe(self):
        from xos.recipes import select_recipe
        raw=b'printf "@details@"\n'
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); (root/'recipes').mkdir(); (root/'recipes/session-info.sh').write_bytes(raw)
            row, source=select_recipe(fixture(raw),'details',root)
            self.assertTrue(row['details']); self.assertEqual(source,raw)
            self.assertEqual(row['phases'],['install','installCheck'])

    def test_reject_tampering_and_path_escape(self):
        from xos.recipes import select_recipe
        raw=b'@details@'
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); (root/'recipes').mkdir(); p=root/'recipes/session-info.sh'; p.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'hash'): select_recipe(fixture(raw),'minimal',root)
            data=fixture(raw); data['recipes'][0]['source']='../escape'
            with self.assertRaises(ValueError): select_recipe(data,'minimal',root)
            p.unlink(); p.symlink_to('/etc/passwd')
            with self.assertRaises(ValueError): select_recipe(fixture(raw),'minimal',root)

    def test_reject_invalid_variants_and_phases(self):
        from xos.recipes import validate_catalogue
        for key,value in [('variant','details'),('details','false'),('phases',['arbitrary']),('native_inputs',['evil;command']),('sha256','no')]:
            data=fixture(b'@details@'); data['recipes'][0][key]=value
            with self.subTest(key=key), self.assertRaises(ValueError): validate_catalogue(data)

    def test_make_plan_fixture_compiler(self):
        raw=(ROOT/'recipes/session-info.sh').read_bytes()
        with tempfile.TemporaryDirectory() as tmp:
            compiler=Path(tmp)/'compiler'
            # This fixture only tests the compiler process protocol, not Monad semantics.
            compiler.write_text('#!/usr/bin/env python3\nimport sys,pathlib\np=pathlib.Path(sys.argv[sys.argv.index("-o")+1]); p.write_text('+repr('#!/bin/sh\nprintf \'%s\\n\' '+"'"+json.dumps(fixture(raw))+"'"+'\n')+'); p.chmod(0o755)\n'); compiler.chmod(0o755)
            env=dict(os.environ,MONAD_COMPILER=str(compiler),XDG_STATE_HOME=tmp+'/state')
            p=subprocess.run(['make','--no-print-directory','run','COLOR=always','ARGS=--recipe-plan details --json'],cwd=ROOT,env=env,capture_output=True,text=True,timeout=30)
            self.assertEqual(p.returncode,0,p.stderr); data=json.loads(p.stdout)
            self.assertTrue(data['recipe']['details']); self.assertEqual(data['host_changes'],[])
            self.assertFalse(data['realized'])

    def test_build_snapshot_and_command(self):
        from xos.recipes import build_recipe, recipe_fingerprint
        raw=(ROOT/'recipes/session-info.sh').read_bytes()
        with tempfile.TemporaryDirectory() as tmp, patch('xos.recipes.state_dir',return_value=Path(tmp)), patch('xos.recipes.nix_command',return_value=['nix']), patch('xos.recipes.load_recipe',return_value=(fixture(raw)['recipes'][0],raw,recipe_fingerprint())), patch('xos.recipes.run_logged') as run:
            def inspect(command,*args,**kwargs):
                self.assertIn('--no-update-lock-file',command); self.assertIn('--no-write-lock-file',command); self.assertIn('--no-link',command)
                path=Path(command[-1].removeprefix('path:').split('#')[0]); self.assertEqual((path/'source.sh').read_bytes(),raw)
                self.assertEqual((path/'flake.lock').read_bytes(),(ROOT/'flake.lock').read_bytes())
                self.assertEqual(json.loads((path/'recipe.json').read_text())['variant'],'minimal')
                return 7
            run.side_effect=inspect
            self.assertEqual(build_recipe('minimal'),7)
            self.assertFalse(list(Path(tmp).glob('recipe-*')))

    def test_source_script_variants(self):
        raw=(ROOT/'recipes/session-info.sh').read_text()
        for variant in ('0','1'):
            script=raw.replace('@details@',variant)
            p=subprocess.run(['bash','-c',script,'xos-session-info','--self-test'],capture_output=True,text=True)
            self.assertEqual(p.returncode,0,p.stderr); self.assertEqual(p.stdout.strip(),variant)

    def test_checked_in_source_pin_and_behavior(self):
        raw=(ROOT/'recipes/session-info.sh').read_bytes()
        self.assertIn(hashlib.sha256(raw).hexdigest(),(ROOT/'recipes.mon').read_text())
        for variant in ('0','1'):
            script=raw.decode().replace('@details@',variant)
            env=dict(os.environ,XDG_CURRENT_DESKTOP='XOS',XDG_SESSION_TYPE='wayland')
            p=subprocess.run(['bash','-c',script],env=env,capture_output=True,text=True)
            self.assertEqual(p.returncode,0,p.stderr)
            self.assertIn('Desktop: XOS',p.stdout)
            self.assertEqual('Kernel: ' in p.stdout,variant=='1')

    def test_make_conflicting_actions(self):
        p=subprocess.run(['make','--no-print-directory','run','ARGS=--recipe-plan minimal --plan'],cwd=ROOT,capture_output=True,text=True)
        self.assertNotEqual(p.returncode,0)

if __name__=='__main__': unittest.main()
