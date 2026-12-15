"""Release gates: real byte integrity, private firmware and precise boot evidence."""
import hashlib
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.readiness import verify_iso
from xos.iso_boot import qemu_command

class ReleaseTests(unittest.TestCase):
    def fixture(self, state, profile, data):
        image = state / 'images' / f'xos-{profile}.iso'
        image.parent.mkdir(exist_ok=True)
        image.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        (state / 'releases').mkdir(exist_ok=True)
        (state / 'releases' / f'{profile}.json').write_text(json.dumps({'schema':1,'profile':profile,'path':str(image),'bytes':len(data),'sha256':digest,'verification':{}}))
        (state / (image.name+'.sha256')).write_text(f'{digest}  {image.name}\n')
        return image, digest

    def test_selected_profile_never_falls_back_to_another_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); image,digest=self.fixture(state,'forge',b'forge')
            with self.assertRaisesRegex(ValueError,'pixel'):
                verify_iso(state, profile='pixel')
            self.assertEqual(verify_iso(state, profile='forge')[0]['sha256'],digest)

    def test_evidence_is_tied_to_exact_bytes_and_failed_probe_is_not_green(self):
        from xos.readiness import record_boot
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); image,digest=self.fixture(state,'pixel',b'pixel')
            record_boot(state,'pixel',digest,'bios',0,1.5)
            record_boot(state,'pixel',digest,'uefi',124,2.0)
            data=json.loads((state/'releases/pixel.json').read_text())
            self.assertEqual(data['verification']['bios']['exit_code'],0)
            self.assertEqual(data['verification']['uefi']['exit_code'],124)
            image.write_bytes(b'wrong')
            with self.assertRaisesRegex(ValueError,'checksum'):
                record_boot(state,'pixel',digest,'bios',0,1.5)

    def test_uefi_uses_readonly_code_and_private_vars(self):
        from xos.iso_boot import firmware_args
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); code=state/'CODE.fd'; template=state/'VARS.fd'; private=state/'private'; private.mkdir()
            code.write_bytes(b'code'); template.write_bytes(b'vars')
            with patch.dict('os.environ',{'XOS_OVMF_CODE':str(code),'XOS_OVMF_VARS':str(template)}):
                args=firmware_args(private)
            self.assertIn('readonly=on',args[1]); self.assertIn(str(code),args[1])
            self.assertIn(str(private/'OVMF_VARS.fd'),args[3]); self.assertEqual((private/'OVMF_VARS.fd').read_bytes(),b'vars')
            self.assertNotIn(str(template),args[3])
            with patch('xos.iso_boot.shutil.which',return_value='qemu'):
                command=qemu_command('xos.iso',firmware=args)
            self.assertIn('-nic',command); self.assertIn('none',command); self.assertIn('q35',command)

    def test_release_evidence_make_route(self):
        from xos.cli import parse_arguments
        self.assertTrue(parse_arguments(['test','--iso-uefi']).iso_uefi)

class GraphTests(unittest.TestCase):
    def test_graph_counts_shared_dependencies_without_double_counting(self):
        from xos.graph import summarize
        raw={'a.drv':{'inputDrvs':{'b.drv':['out'],'c.drv':['out']}},
             'b.drv':{'inputDrvs':{'d.drv':['out']}}, 'c.drv':{'inputDrvs':{'d.drv':['out']}},
             'd.drv':{'inputs':{'drvs':{}}}}
        result=summarize(raw)
        self.assertEqual((result['derivations'],result['edges'],result['max_depth']),(4,4,3))
        self.assertEqual(result['roots'],['a.drv'])
        self.assertEqual(result['nodes']['d.drv']['dependents'],2)

    def test_graph_rejects_truncated_or_cyclic_input(self):
        from xos.graph import summarize
        for raw in ({'a.drv':{'inputDrvs':{'missing.drv':[]}}}, {'a.drv':{'inputDrvs':{'a.drv':[]}}}, {'a.drv':{}}):
            with self.subTest(raw=raw),self.assertRaises(ValueError):
                summarize(raw)

    def test_graph_command_never_builds_or_updates_lock(self):
        from xos.graph import graph_command
        with patch.dict('os.environ',{'XOS_PROFILE':'forge','XOS_BUILDER':'native'}):
            args=graph_command('iso')
        self.assertIn('derivation',args); self.assertIn('--recursive',args)
        self.assertIn('--no-update-lock-file',args); self.assertTrue(args[-1].endswith('#iso-forge'))
        self.assertNotIn('build',args)

class DisplayTests(unittest.TestCase):
    def test_force_color_for_editor_without_cursor_motion(self):
        import io
        from xos.ui import capabilities
        caps=capabilities(io.StringIO(),{'XOS_COLOR':'always','TERM':'dumb'})
        self.assertTrue(caps.color); self.assertFalse(caps.animation)
        self.assertFalse(capabilities(io.StringIO(),{'XOS_COLOR':'always','NO_COLOR':''}).color)

    def test_nix_activity_timing_distinguishes_stop_from_success(self):
        from xos.nix_events import NixEvents
        clock=[10.0]
        events=NixEvents(clock=lambda:clock[0])
        def feed(**record): events.feed('@nix '+json.dumps(record))
        feed(action='start',id=1,type=105,text='building',fields=['/nix/store/hash-one.drv'])
        clock[0]=12.5; feed(action='stop',id=1)
        feed(action='start',id=2,type=105,text='building',fields=['/nix/store/hash-two.drv'])
        clock[0]=13.0
        data=events.timings()
        self.assertEqual(data[0]['wall_seconds'],2.5)
        self.assertEqual(data[0]['state'],'stopped')
        self.assertEqual(data[1]['state'],'open')
        self.assertNotIn('success',data[0])

    def test_activity_journal_is_written_by_actual_runner(self):
        import contextlib, io, sys
        from xos.process import run_logged
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
            path=Path(tmp)/'nix.log'
            code='import json; print("@nix "+json.dumps(dict(action="start",id=1,type=105,text="build",fields=["/nix/store/hash-one.drv"]))); print("@nix "+json.dumps(dict(action="stop",id=1)))'
            self.assertEqual(run_logged([sys.executable,'-c',code,'internal-json'],'nix',path),0)
            record=json.loads(path.with_name('nix.log.profile.json').read_text())
            self.assertEqual(record['activities'][0]['state'],'stopped')
            self.assertEqual(record['exit_code'],0)

    def test_handoff_preserves_failures_and_attempts_every_stage(self):
        import os, subprocess, sys, re, shutil
        from xos.config import ROOT
        with tempfile.TemporaryDirectory() as tmp:
            fake=Path(tmp)/'make'
            fake.write_text('#!/bin/sh\ncase "$*" in *ARGS=--iso-uefi*) exit 7;; esac\nexit 0\n'); fake.chmod(0o755)
            result=subprocess.run(['bash','context/validate-cycle-05.sh'],cwd=ROOT,env=dict(os.environ,PATH=tmp+os.pathsep+os.environ['PATH']),text=True,capture_output=True,timeout=20)
            self.assertEqual(result.returncode,1,result.stdout+result.stderr)
            directory=Path(re.search(r'^HANDOFF DIRECTORY: (.+)$',result.stdout,re.M)[1])
            try:
                summary=json.loads((directory/'summary.json').read_text())
                self.assertEqual(len(summary['stages']),31)
                self.assertFalse(summary['ok'])
                self.assertEqual([row['label'] for row in summary['stages'] if row['exit_code']],['Diskless UEFI boot'])
                self.assertEqual(summary['stages'][-1]['label'],'Non-destructive cleanup preview')
            finally: shutil.rmtree(directory)

class MakeBootTests(unittest.TestCase):
    fixture = ReleaseTests.fixture

    def test_make_boot_pipeline_with_simulated_guest(self):
        import os, subprocess, sys
        from xos.backend import state_dir
        from xos.config import ROOT
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp); binary=base/'qemu-system-x86_64'
            binary.write_text(f'#!{sys.executable}\nimport time\nprint("XOS_LIVE_READY_V1",flush=True)\ntime.sleep(30)\n'); binary.chmod(0o755)
            code=base/'CODE.fd'; variables=base/'VARS.fd'; code.write_bytes(b'code'); variables.write_bytes(b'vars')
            env=dict(os.environ,XDG_STATE_HOME=str(base/'state'),PATH=tmp+os.pathsep+os.environ['PATH'],XOS_OVMF_CODE=str(code),XOS_OVMF_VARS=str(variables),XOS_ISO_BOOT_TIMEOUT='4')
            with patch.dict(os.environ,env): state=state_dir()
            state.mkdir(parents=True)
            image,digest=self.fixture(state,'pixel',b'fixture-not-a-real-iso')
            for mode in ('--iso-boot','--iso-uefi'):
                result=subprocess.run(['make','--no-print-directory','test','ARGS='+mode,'PROFILE=pixel','VERBOSE=0'],cwd=ROOT,env=env,capture_output=True,text=True,timeout=10)
                self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            record=json.loads((state/'releases/pixel.json').read_text())
            self.assertEqual(set(record['verification']),{'bios','uefi'})
            self.assertTrue(all(v['sha256']==digest and v['exit_code']==0 for v in record['verification'].values()))
