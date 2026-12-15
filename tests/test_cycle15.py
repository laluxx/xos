"""Regression contract: runtime content, not workshop churn, drives images."""
import json
import os
import subprocess
import tempfile
import shutil
import re
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT


class SourceTests(unittest.TestCase):
    def test_locked_manifest_is_present_in_both_source_projections(self):
        from xos.source_inputs import allowed, policy
        for kind in ('runtime', 'workshop'):
            for name in ('xos.json', 'profiles.json', 'system.lock.json', 'flake.lock'):
                self.assertTrue(allowed(Path(name), kind, policy()), f'{kind} omits {name}')
    def fixture(self, root):
        for path, data in {'xos/main.py':'print(1)', 'desktop/init.el.in':'hello',
                           'tests/test_example.py':'test', 'context/workflow.org':'dev',
                           '.git/config':'private', 'README.org':'guide', 'scratch.iso':'disk'}.items():
            target = root / path; target.parent.mkdir(parents=True, exist_ok=True); target.write_text(data)

    def test_developer_churn_does_not_change_runtime_identity(self):
        from xos.source_inputs import identity
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); self.fixture(root)
            before = identity(root, 'runtime'); workshop = identity(root, 'workshop')
            for path in ('tests/test_example.py', 'context/workflow.org', '.git/config', 'scratch.iso'):
                (root/path).write_text('changed')
            self.assertEqual(identity(root, 'runtime'), before)
            self.assertNotEqual(identity(root, 'workshop'), workshop)
            (root/'xos/main.py').write_text('print(2)')
            self.assertNotEqual(identity(root, 'runtime'), before)

    def test_modes_symlinks_and_bytes_affect_identity(self):
        from xos.source_inputs import identity
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); self.fixture(root)
            first=identity(root,'runtime'); (root/'xos/main.py').chmod(0o755)
            second=identity(root,'runtime'); self.assertNotEqual(first,second)
            (root/'xos/link').symlink_to('main.py'); third=identity(root,'runtime')
            self.assertNotEqual(second,third)
            (root/'xos/link').unlink(); (root/'xos/link').symlink_to('missing')
            self.assertNotEqual(third,identity(root,'runtime'))

    def test_python_cache_is_not_shipped(self):
        from xos.source_inputs import identity
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); self.fixture(root); first=identity(root,'runtime')
            cache=root/'xos/__pycache__'; cache.mkdir(); (cache/'main.pyc').write_bytes(b'noise')
            self.assertEqual(first,identity(root,'runtime'))

    def test_make_json_and_no_private_git_contents(self):
        p=subprocess.run(['make','--no-print-directory','run','ARGS=--source-inputs --json'],cwd=ROOT,text=True,capture_output=True,timeout=30)
        self.assertEqual(p.returncode,0,p.stderr)
        data=json.loads(p.stdout); self.assertEqual(data['kind'],'source-inputs')
        self.assertIn('tests',data['workshop']['roots']); self.assertNotIn('tests',data['runtime']['roots'])
        self.assertNotIn('.git',data['workshop']['roots'])
        self.assertFalse(data['nix_identity_verified'])

    def test_nix_source_policy_wired_without_reading_filtered_path(self):
        flake=(ROOT/'flake.nix').read_text(); packages=(ROOT/'nix/packages.nix').read_text()
        self.assertIn('source = import ./nix/source.nix',flake)
        self.assertIn('workshopSource',flake)
        self.assertNotIn('builtins.readFile (source +',packages)
        self.assertNotIn('cp ${source}/desktop/',packages)

    def test_cache_gate_compares_real_derivations_and_cleans_snapshot(self):
        from xos.source_inputs import verify_cache
        with tempfile.TemporaryDirectory() as tmp, patch('xos.backend.state_dir',return_value=Path(tmp)), patch('xos.backend.nix_command',return_value=['nix']), patch('xos.backend.selected_manifest',return_value={'profile':'core','system':'x86_64-linux'}), patch('xos.backend.selected_builder',return_value='native'), patch('xos.source_inputs.evaluate_drv') as evaluate:
            seen=[]
            def fixture(command, root, profile, system):
                self.assertEqual(command,['nix']); self.assertEqual(profile,'core')
                self.assertFalse((root/'.git').exists()); self.assertTrue((root/'flake.lock').exists())
                seen.append(root)
                from xos.source_inputs import identity
                return '/nix/store/'+identity(root,'runtime')['sha256'][:32]+'-iso.drv'
            evaluate.side_effect=fixture
            self.assertEqual(verify_cache(),0); self.assertEqual(len(seen),3)
            self.assertFalse(seen[0].exists())

    def test_evaluation_is_locked_and_does_not_realize(self):
        from xos.source_inputs import evaluate_drv
        expected='/nix/store/'+'a'*32+'-iso.drv'
        with patch('subprocess.run',return_value=subprocess.CompletedProcess([],0,stdout=expected,stderr='')) as run:
            self.assertEqual(evaluate_drv(['nix'],Path('/tmp/source'),'core','x86_64-linux'),expected)
            argv=run.call_args.args[0]
            self.assertIn('eval',argv); self.assertIn('--no-write-lock-file',argv)
            self.assertIn('--no-update-lock-file',argv); self.assertIn('allow-import-from-derivation',argv)
            self.assertNotIn('build',argv); self.assertNotIn('--impure',argv)
            self.assertEqual(argv[-1],'path:/tmp/source#packages.x86_64-linux.iso-core.drvPath')
            run.return_value=subprocess.CompletedProcess([],0,stdout='not-a-derivation',stderr='')
            with self.assertRaisesRegex(ValueError,'derivation path'):
                evaluate_drv(['nix'],Path('/tmp/source'),'core','x86_64-linux')

    def test_real_gate_refuses_false_invariance(self):
        from xos.source_inputs import verify_cache
        def copy_fixture(root, dest):
            dest.mkdir(); (dest/'tests').mkdir(); (dest/'context').mkdir(); (dest/'xos').mkdir()
            (dest/'xos/__init__.py').write_text(''); (dest/'flake.lock').write_text('locked')
        for sequence, message in [(('a','b'),'workshop-only'),(('a','a','a'),'runtime source')]:
            with tempfile.TemporaryDirectory() as tmp, patch('xos.backend.state_dir',return_value=Path(tmp)), patch('xos.backend.nix_command',return_value=['nix']), patch('xos.backend.selected_manifest',return_value={'profile':'core','system':'x86_64-linux'}), patch('xos.backend.selected_builder',return_value='native'), patch('xos.source_inputs.snapshot',side_effect=copy_fixture), patch('xos.source_inputs.evaluate_drv',side_effect=sequence):
                with self.assertRaisesRegex(ValueError,message): verify_cache()
                self.assertEqual(list(Path(tmp).iterdir()),[])

    def test_full_handoff_dispatches_both_new_gates(self):
        with tempfile.TemporaryDirectory() as tmp:
            fake=Path(tmp)/'make'; fake.write_text('#!/bin/sh\ncase "$*" in *ARGS=--source-cache*) exit 7;; esac\nexit 0\n'); fake.chmod(0o755)
            result=subprocess.run(['bash','context/validate-cycle-05.sh','15','full'],cwd=ROOT,
                                  env=dict(os.environ,PATH=tmp+os.pathsep+os.environ['PATH']),text=True,capture_output=True,timeout=40)
            self.assertEqual(result.returncode,1,result.stdout+result.stderr)
            directory=Path(re.search(r'^HANDOFF DIRECTORY: (.+)$',result.stdout,re.M)[1])
            try:
                rows=json.loads((directory/'summary.json').read_text())['stages']
                self.assertEqual(len(rows),53)
                self.assertEqual([r['label'] for r in rows if r['exit_code']],['Real ISO derivation cache boundary'])
                self.assertIn('Runtime and workshop source inputs',[r['label'] for r in rows])
            finally: shutil.rmtree(directory)


if __name__ == '__main__': unittest.main()
