"""Read-only installer inventory and isolated persistent build roots."""
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT


class InventoryTests(unittest.TestCase):
    def probe(self, inventory, code=0):
        with tempfile.TemporaryDirectory() as tmp:
            fake = Path(tmp) / 'lsblk'
            fake.write_text('#!/bin/sh\nprintf "%s" "$XOS_FIXTURE"\nexit "$XOS_EXIT"\n')
            fake.chmod(0o755)
            env = dict(os.environ, PATH=tmp + os.pathsep + os.environ['PATH'],
                       XOS_FIXTURE=inventory, XOS_EXIT=str(code))
            return subprocess.run(['bash', str(ROOT/'nix/lab-inventory.sh')], env=env,
                                  text=True, capture_output=True, timeout=5)

    def test_exact_target_with_readonly_media(self):
        p = self.probe('loop0 loop\nsr0 rom\nvda disk\n')
        self.assertEqual(p.returncode, 0, p.stderr)
        self.assertIn('vda disk', p.stdout)

    def test_extra_disk_or_no_disk_refused(self):
        for inventory in ('vda disk\nvdb disk\n', 'vda disk\nzram0 disk\n',
                          'sr0 rom\n', 'vda disk\nvda disk\n', 'vda disk\nunknown\n'):
            with self.subTest(inventory=inventory):
                p = self.probe(inventory)
                self.assertNotEqual(p.returncode, 0)
                self.assertIn('inventory', p.stderr)

    def test_failed_inventory_refused(self):
        self.assertNotEqual(self.probe('vda disk\n', 1).returncode, 0)

    def test_lab_only_swap_and_helper(self):
        module = (ROOT/'nix/install-lab.nix').read_text()
        self.assertIn('zramSwap.enable = lib.mkForce false', module)
        self.assertIn('./lab-inventory.sh', module)
        self.assertNotIn('zramSwap.enable', (ROOT/'nix/iso.nix').read_text())


class RootTests(unittest.TestCase):
    def test_build_roots_do_not_collide(self):
        from xos.backend import build_command
        state = Path('/tmp/xos-test-state')
        paths = set()
        for profile in ('pixel','core'):
            for builder in ('native','container'):
                with patch.dict(os.environ, {'XOS_PROFILE':profile}), patch('xos.backend.nix_command', return_value=['nix']):
                    args = build_command('iso', state, builder)
                    paths.add(args[args.index('--out-link')+1])
        self.assertEqual(len(paths), 4)

    def test_store_report_no_follow_or_unverified_claim(self):
        from xos.store_roots import inspect
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp); store = '/nix/store/' + 'a'*32 + '-iso'
            (state/'result-iso-pixel-container').symlink_to(store)
            (state/'result-vm-core-native').symlink_to('/etc/passwd')
            (state/'result-iso').symlink_to(store)
            (state/'result-playground-pixel-native').mkdir()
            rows = {r['link']:r for r in inspect(state)['roots']}
            self.assertEqual(rows['result-iso-pixel-container']['status'],'candidate')
            self.assertEqual(rows['result-iso-pixel-container']['builder'],'container')
            self.assertEqual(rows['result-vm-core-native']['status'],'invalid')
            self.assertEqual(rows['result-iso']['status'],'legacy')
            self.assertEqual(rows['result-playground-pixel-native']['status'],'invalid')

    def test_make_store_report_json(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=subprocess.run(['make','--no-print-directory','run','ARGS=--store-roots --json','COLOR=always'],cwd=ROOT,
                             env=dict(os.environ,XDG_STATE_HOME=tmp),capture_output=True,text=True,timeout=15)
            self.assertEqual(p.returncode,0,p.stderr)
            self.assertEqual(json.loads(p.stdout)['roots'],[])

    def test_registered_requires_exact_root(self):
        from xos.store_roots import registered
        root=Path('/tmp/result'); target='/nix/store/'+'a'*32+'-iso'
        with patch('xos.store_roots.store_command',return_value=['nix-store']), patch('subprocess.run') as run:
            run.return_value=subprocess.CompletedProcess([],0,stdout='/some/other/root\n')
            self.assertFalse(registered(root,target,'native'))
            run.return_value=subprocess.CompletedProcess([],0,stdout=str(root)+'\n')
            self.assertTrue(registered(root,target,'native'))
            self.assertEqual(run.call_args.args[0],['nix-store','--query','--roots',target])
            run.return_value=subprocess.CompletedProcess([],1,stdout=str(root)+'\n')
            self.assertFalse(registered(root,target,'native'))

    def test_retention_uses_exact_existing_store_path(self):
        from xos.store_roots import retain, inspect
        import hashlib
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); target='/nix/store/'+'a'*32+'-iso'; link=state/'result-iso-pixel-native'; link.symlink_to(target)
            with patch('xos.store_roots.selected_root',return_value=(state,link,target,'native','pixel')), patch('xos.store_roots.registered',return_value=True), patch('xos.store_roots.store_command',return_value=['nix-store']), patch('xos.process.run_logged') as run:
                def create(argv,*args,**kwargs):
                    self.assertIn('--realise',argv); self.assertEqual(argv[-1],target)
                    self.assertIn('substitute',argv); self.assertIn('max-jobs',argv); self.assertIn('builders',argv)
                    Path(argv[argv.index('--add-root')+1]).symlink_to(target)
                    return 0
                run.side_effect=create
                self.assertEqual(retain('iso'),0); self.assertEqual(retain('iso'),0)
                self.assertEqual(run.call_count,1)
            retained=[r for r in inspect(state)['roots'] if r['retained']]
            self.assertEqual(len(retained),1); self.assertEqual(retained[0]['status'],'candidate')
            checkpoint=state/retained[0]['link']; checkpoint.unlink(); checkpoint.symlink_to(target+'-changed')
            self.assertEqual([r for r in inspect(state)['roots'] if r['retained']][0]['status'],'invalid')

    def test_store_trust_does_not_skip_trust(self):
        from xos.store_roots import check
        from io import StringIO
        from contextlib import redirect_stdout
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); target='/nix/store/'+'a'*32+'-iso'; link=state/'result-iso-pixel-native'; link.symlink_to(target)
            with patch('xos.store_roots.selected_root',return_value=(state,link,target,'native','pixel')), patch('xos.backend.nix_command',return_value=['nix']), patch('subprocess.run',return_value=subprocess.CompletedProcess([],2,stdout='',stderr='untrusted')) as run:
                output=StringIO()
                with redirect_stdout(output): self.assertEqual(check('iso',True,True),2)
                self.assertFalse(json.loads(output.getvalue())['trust_verified'])
                self.assertIn('--no-contents',run.call_args.args[0]); self.assertNotIn('--no-trust',run.call_args.args[0])
                self.assertNotIn('--repair',run.call_args.args[0]); self.assertIn('--offline',run.call_args.args[0])


class DisplayAndHandoffTests(unittest.TestCase):
    def test_normal_verbosity_batches_copy_notices_without_losing_raw_log(self):
        import contextlib, io, sys
        from xos.process import run_logged
        # Only a well-known Nix information line is batched. Warnings are not.
        messages=["copying '/nix/store/example-%d' to the store" % i for i in range(70)]
        messages.append('warning: preserve me')
        source='import json; [print("@nix "+json.dumps({"action":"msg","level":2,"msg":m})) for m in '+repr(messages)+']'
        for verbosity in ('1','2'):
            with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, {'XOS_VERBOSE':verbosity}), contextlib.redirect_stdout(io.StringIO()) as out:
                log=Path(tmp)/'nix.log'
                self.assertEqual(run_logged([sys.executable,'-c',source,'internal-json'],'NIX',log),0)
                self.assertIn(messages[0], log.read_text()); self.assertIn(messages[-2],log.read_text())
                self.assertIn('warning: preserve me',out.getvalue())
                if verbosity=='1':
                    self.assertNotIn(messages[-2],out.getvalue()); self.assertIn('70 source-copy notices',out.getvalue())
                else:
                    self.assertIn(messages[-2],out.getvalue())

    def test_full_handoff_includes_root_checks_without_retaining_or_signing(self):
        import re, shutil
        with tempfile.TemporaryDirectory() as tmp:
            fake=Path(tmp)/'make'; fake.write_text('#!/bin/sh\ncase "$*" in *ARGS=--store-check*) exit 7;; esac\nexit 0\n'); fake.chmod(0o755)
            result=subprocess.run(['bash','context/validate-cycle-05.sh','14','full'],cwd=ROOT,
                                  env=dict(os.environ,PATH=tmp+os.pathsep+os.environ['PATH']),text=True,capture_output=True,timeout=30)
            self.assertEqual(result.returncode,1,result.stdout+result.stderr)
            directory=Path(re.search(r'^HANDOFF DIRECTORY: (.+)$',result.stdout,re.M)[1])
            try:
                rows=json.loads((directory/'summary.json').read_text())['stages']
                self.assertEqual(len(rows),51)
                self.assertEqual([r['label'] for r in rows if r['exit_code']],['Selected ISO store root registration'])
                self.assertIn('Selected ISO recursive store trust',[r['label'] for r in rows])
                self.assertEqual(rows[-1]['label'],'Non-destructive cleanup preview')
            finally: shutil.rmtree(directory)


if __name__ == '__main__': unittest.main()
