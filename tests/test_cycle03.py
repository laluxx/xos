"""Boot-readiness, profiling and diagnostic contracts; real child processes."""
import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT
from xos.process import Job, run_batch, Reporter


class Cycle03Tests(unittest.TestCase):
    def test_batch_profile_records_success_and_failure(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            root = Path(tmp)
            jobs = [Job(str(code), [sys.executable, '-c', f"print('hello'); raise SystemExit({code})"], root / f'{code}.log') for code in (0, 7)]
            self.assertEqual(run_batch(jobs, 2), 7)
            records = [json.loads(p.read_text()) for p in root.glob('*.profile.json')]
            self.assertEqual(sorted(r['exit_code'] for r in records), [0, 7])
            for record in records:
                self.assertGreater(record['wall_seconds'], 0)
                self.assertEqual(record['output_bytes'], 6)
                self.assertTrue(Path(record['log']).is_file())

    def test_live_tree_only_persists_diagnostics(self):
        from xos.ui import Capabilities
        with contextlib.redirect_stdout(io.StringIO()) as out, patch.dict(os.environ, {'XOS_VERBOSE':'1'}):
            reporter = Reporter(1,1)
            reporter.caps = Capabilities(False, True)
            reporter.active['build'] = (0,'')
            reporter.lines('build', ['ordinary compiler output','warning: evidence'])
            self.assertNotIn('ordinary compiler output',out.getvalue())
            self.assertIn('warning: evidence',out.getvalue())

    def test_missing_spawn_has_profile(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            root = Path(tmp)
            self.assertEqual(run_batch([Job('bad',[str(root/'absent')],root/'bad.log')]),127)
            record = json.loads((root/'bad.log.profile.json').read_text())
            self.assertEqual(record['exit_code'],127)

    def test_make_profile_report_json(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = subprocess.run(['make','--no-print-directory','run','ARGS=--build-profile --json'],cwd=ROOT,env=dict(os.environ,XDG_STATE_HOME=tmp),capture_output=True,text=True,timeout=20)
            self.assertEqual(p.returncode,0,p.stderr)
            self.assertEqual(json.loads(p.stdout)['jobs'],[])

    def test_compiler_manifest_boundary_reports_monad(self):
        from xos.monad import compile_system
        with patch('xos.monad.compile_module',return_value={'schema':1,'name':42}):
            with self.assertRaisesRegex(ValueError,'Monad manifest'):
                compile_system()

    def test_docker_smoke_uses_pinned_image_and_no_socket(self):
        from xos.backend import container_smoke
        with patch('xos.backend.shutil.which',return_value='docker'), patch('xos.process.run_logged',return_value=0) as run:
            self.assertEqual(container_smoke(),0)
        command = run.call_args.args[0]
        self.assertEqual(command[:3],['docker','run','--rm'])
        self.assertTrue(any('@sha256:' in x for x in command))
        self.assertNotIn('--privileged',command)
        self.assertNotIn('/var/run/docker.sock',' '.join(command))
        self.assertIn('readonly',' '.join(command))

    def test_read_only_disk_inventory(self):
        from xos.readiness import disk_inventory
        payload = {'blockdevices':[{'name':'sda','path':'/dev/sda','type':'disk','mountpoints':[None],'children':[{'name':'sda1','mountpoints':['/']}]}]}
        with patch('xos.readiness.subprocess.run',return_value=subprocess.CompletedProcess([],0,json.dumps(payload),'')) as run:
            result = disk_inventory()
        self.assertTrue(result['disks'][0]['mounted'])
        self.assertEqual(result['writes'],False)
        self.assertEqual(run.call_args.args[0][0],'lsblk')

    def test_checksum_rejects_modified_iso(self):
        from xos.readiness import verify_iso
        import hashlib
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp); images = state/'result-iso'/'iso'; images.mkdir(parents=True)
            image = images/'xos.iso'; image.write_bytes(b'iso')
            (state/'xos.iso.sha256').write_text(hashlib.sha256(b'iso').hexdigest()+'  xos.iso\n')
            self.assertEqual(verify_iso(state)[0]['sha256'],hashlib.sha256(b'iso').hexdigest())
            image.write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError,'checksum'):
                verify_iso(state)

    def test_memory_caps_automatic_workers(self):
        from xos.parallel import budget, nix_parallel_args
        with patch.dict(os.environ, {'XOS_JOBS':'auto','XOS_CORES':'auto','XOS_NIX_JOBS':'auto','XOS_MEMORY_PER_JOB_MIB':'1024'}), patch('xos.parallel.available_cpus', return_value=16), patch('xos.parallel.available_memory_mib',return_value=6144):
            self.assertEqual(budget(),5)
            self.assertEqual(nix_parallel_args(), ['--max-jobs','1','--cores','4'])

    def test_silent_build_reports_heartbeat(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()) as out, patch.dict(os.environ,{'XOS_HEARTBEAT_SECONDS':'0.1'}):
            self.assertEqual(run_batch([Job('quiet', [sys.executable,'-c','import time; time.sleep(.4)'], Path(tmp)/'quiet.log')]),0)
            self.assertIn('no output',out.getvalue())

    def test_incremental_toolchain_work_preserves_objects(self):
        from xos.toolchain import prepare_work, tree_digest
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); source=root/'source'; source.mkdir(); (source/'make').write_text('build')
            work=root/'work'; record={'snapshot_sha256':tree_digest(source)}
            self.assertFalse(prepare_work(source,work,record))
            (work/'build').mkdir(); (work/'build/object.o').write_text('cached')
            self.assertTrue(prepare_work(source,work,record))
            self.assertEqual((work/'build/object.o').read_text(),'cached')
            (work/'make').write_text('tampered')
            self.assertFalse(prepare_work(source,work,record))
            self.assertFalse((work/'build/object.o').exists())

    def test_test_shards_use_private_state(self):
        from xos.cli import tests, parse_arguments
        with patch('xos.cli.run_batch',return_value=0) as run, patch('xos.monad.configured_compiler',return_value=None):
            self.assertEqual(tests(parse_arguments(['test','--unit'])),0)
        jobs=run.call_args.args[0]
        self.assertEqual(len({j.env['XDG_STATE_HOME'] for j in jobs}),len(jobs))
        self.assertTrue(all(j.env['XDG_STATE_HOME'] != os.environ.get('XDG_STATE_HOME') for j in jobs))

    def test_nix_activity_tree_tracks_start_stop_and_real_progress(self):
        from xos.nix_events import NixEvents
        events = NixEvents()
        def feed(**record): return events.feed('@nix '+json.dumps(record))
        feed(action='start',id=1,type=104,text='building',fields=[])
        feed(action='start',id=2,parent=1,type=105,text="building '/nix/store/hash-example.drv'",fields=['/nix/store/hash-example.drv'])
        feed(action='result',id=1,type=105,fields=[3,9,1,0])
        self.assertIn('3/9',events.summary())
        self.assertIn('example.drv',events.rows()[0])
        self.assertEqual(feed(action='msg',level=0,msg='something broke'), 'error: something broke')
        feed(action='stop',id=2)
        self.assertEqual(events.rows(),[])
        self.assertEqual(events.feed('@nix invalid'),'@nix invalid')

    def test_nix_preview_never_realizes_output(self):
        from xos.backend import preview_command
        with patch.dict(os.environ, {'XOS_BUILDER':'native'}):
            args = preview_command('iso')
        self.assertIn('--dry-run',args)
        self.assertIn('--no-link',args)
        self.assertIn('--no-update-lock-file',args)
        self.assertNotIn('--out-link',args)

    def test_boot_images_do_not_use_nested_overlay(self):
        text=(ROOT/'flake.nix').read_text()
        self.assertIn('nestedPkgs',text)
        self.assertIn('source = import ./nix/source.nix',text)
        self.assertIn('packages = import ./nix/packages.nix { inherit pkgs source manifest; };',text)
        self.assertIn('playground = nestedPackages.playground;',text)

    def test_boot_services_have_bounded_journal(self):
        text=(ROOT/'nix/desktop.nix').read_text()
        self.assertIn('services.journald.settings.Journal',text)
        self.assertIn('SystemMaxUse = "256M"',text)
        self.assertIn('RuntimeMaxUse = "64M"',text)
        self.assertIn('services.fwupd.enable',text)
        self.assertIn('hardware.enableRedistributableFirmware',text)
        self.assertIn('services.upower.enable',text)

    def test_iso_smoke_requires_marker_and_reaps_process(self):
        from xos.iso_boot import probe_command
        with contextlib.redirect_stdout(io.StringIO()):
            # The serial login prompt can print control codes on the marker's line.
            framed = probe_command([sys.executable,'-u','-c','import time; print("prompt\\x1b\\\\XOS_LIVE_READY_V1"); time.sleep(20)'],2)
            self.assertEqual(framed, 0)
            good = probe_command([sys.executable,'-u','-c','import time; print("XOS_LIVE_READY_V1"); time.sleep(20)'],2)
            bad = probe_command([sys.executable,'-u','-c','print("not ready")'],2)
            timed = probe_command([sys.executable,'-u','-c','import time; time.sleep(20)'],.15)
        self.assertEqual((good,bad,timed),(0,1,124))

    def test_iso_qemu_has_no_host_disk_or_network(self):
        from xos.iso_boot import qemu_command
        with patch('xos.iso_boot.shutil.which',return_value='/usr/bin/qemu-system-x86_64'):
            args=qemu_command('/tmp/test.iso')
        self.assertEqual(args[args.index('-cdrom')+1],'/tmp/test.iso')
        self.assertEqual(args[args.index('-nic')+1],'none')
        self.assertNotIn('-drive',args)
        self.assertIn('-snapshot',args)

    def test_emacs_journal_test_is_wired_to_make(self):
        from xos.cli import tests, parse_arguments
        with patch('xos.cli.run_logged',return_value=0) as run:
            self.assertEqual(tests(parse_arguments(['test','--emacs'])),0)
        self.assertIn('ert-run-tests-batch-and-exit',run.call_args.args[0])
