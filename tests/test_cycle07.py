"""Install lab host protocol: real child processes, no actual disks or QEMU."""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from collections import namedtuple
shutil_usage = namedtuple("usage", "total used free")
from unittest.mock import patch

from xos.config import ROOT
from xos import install_lab as lab

class LabTests(unittest.TestCase):
    def test_command_is_private_and_removes_media(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); disk=root/'disk.qcow2'; disk.touch(); iso=root/'lab.iso'; iso.touch()
            with patch.object(lab.shutil,'which',return_value='/usr/bin/qemu-system-x86_64'):
                install=lab.command(root,iso,'install'); boot=lab.command(root,None,'boot')
            self.assertIn('none',install); self.assertIn('-nic',install)
            self.assertIn('-nodefaults', install)
            self.assertIn('virtio', install)
            self.assertIn('-cdrom',install); self.assertNotIn('-cdrom',boot)
            self.assertNotIn('-snapshot',install)
            self.assertIn('virtio-blk-pci,drive=lab,serial=xos-install-lab',install)
            self.assertIn('name=opt/xos/install-lab,string=install',install)
            self.assertFalse(any('/dev/' in arg for arg in install))
            with self.assertRaises(ValueError): lab.command(root,Path('/dev/sda'),'install')
            disk.unlink(); disk.symlink_to(iso)
            with self.assertRaises(ValueError): lab.command(root,iso,'install')

    def test_protocol_requires_exact_marker_and_clean_exit(self):
        with tempfile.TemporaryDirectory() as tmp:
            log=Path(tmp)/'serial.log'
            def run(source): return lab.probe([sys.executable,'-c',source],b'READY',2,log)
            self.assertEqual(run('print("READY",flush=True)'),0)
            self.assertNotEqual(run('print("not READY",flush=True)'),0)
            self.assertNotEqual(run('print("READY",flush=True);raise SystemExit(4)'),0)
            self.assertNotEqual(run('import sys;sys.stdout.write("READY")'),0)
            self.assertEqual(lab.probe([sys.executable,'-c','import time;print("READY",flush=True);time.sleep(30)'],b'READY',2,log),124)
            self.assertIn(b'READY',log.read_bytes())

    def test_orchestrator_stops_on_failure_and_cleans_disk(self):
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); iso=state/'lab.iso'; iso.write_bytes(b'iso')
            def create(command,**kwargs): Path(command[-2]).touch(); return subprocess.CompletedProcess(command,0)
            with patch.object(lab.shutil,'which',return_value='/usr/bin/tool'), patch.object(lab.shutil,'disk_usage',return_value=shutil_usage(0,0,40*1024**3)), patch.object(lab.subprocess,'run',side_effect=create), patch.object(lab,'probe',side_effect=[0,5]) as probe:
                code=lab.exercise(state,iso,'pixel',10)
            self.assertEqual(code,5); self.assertEqual(probe.call_count,2)
            report=json.loads(next((state/'install-lab').glob('*/summary.json')).read_text())
            self.assertFalse(report['ok']); self.assertEqual([x['exit_code'] for x in report['stages']],[0,0,5]); self.assertFalse(list(state.rglob('*.qcow2')))

    def test_make_rejects_missing_tools_and_preserves_no_disk(self):
        with tempfile.TemporaryDirectory() as tmp:
            env=dict(os.environ,XDG_STATE_HOME=tmp,PATH='/usr/bin:/bin',XOS_BUILDER='native')
            if lab.shutil.which('qemu-img',path=env['PATH']) and lab.shutil.which('qemu-system-x86_64',path=env['PATH']): self.skipTest('QEMU present; not launching actual lab in portable test')
            p=subprocess.run(['make','test','ARGS=--install-vm',f'PYTHON={sys.executable}'],cwd=ROOT,env=env,capture_output=True,text=True,timeout=10)
            self.assertNotEqual(p.returncode,0); self.assertIn('QEMU',p.stdout+p.stderr); self.assertFalse(list(Path(tmp).rglob('*.qcow2')))

    def test_guest_script_has_no_generic_target_or_host_activation(self):
        script=(ROOT/'nix/install-lab.sh').read_text()
        self.assertIn('/sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-lab/raw',script)
        self.assertIn('/dev/disk/by-id/virtio-xos-install-lab',script)
        self.assertIn('nixos-install --root /mnt --system',script)
        self.assertNotIn('nixos-rebuild switch',script)
        self.assertNotIn('install-lab.nix',(ROOT/'nix/iso.nix').read_text())
        self.assertEqual(subprocess.run(['bash','-n',str(ROOT/'nix/install-lab.sh')]).returncode,0)

    def test_all_phases_and_handoff(self):
        import re, shutil
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); iso=state/'lab.iso'; iso.write_bytes(b'iso')
            def create(command,**kwargs): Path(command[-2]).touch(); return subprocess.CompletedProcess(command,0)
            with patch.object(lab.shutil,'which',return_value='/usr/bin/tool'), patch.object(lab.shutil,'disk_usage',return_value=shutil_usage(0,0,40*1024**3)), patch.object(lab.subprocess,'run',side_effect=create), patch.object(lab,'probe',return_value=0) as probe:
                self.assertEqual(lab.exercise(state,iso,'pixel',10),0)
            report=json.loads(next((state/'install-lab').glob('*/summary.json')).read_text())
            self.assertTrue(report['ok']); self.assertEqual([x['stage'] for x in report['stages']],['Create disposable disk','install','boot','upgrade','rollback'])
            self.assertEqual([call.args[1] for call in probe.call_args_list],list(lab.MARKERS.values()))
            self.assertTrue(all('-cdrom' not in call.args[0] for call in probe.call_args_list[1:]))
            self.assertFalse(list(state.rglob('*.qcow2')))
            fake=state/'make'; fake.write_text('#!/bin/sh\ncase "$*" in *ARGS=--install-vm*) exit 7;; esac\nexit 0\n'); fake.chmod(0o755)
            result=subprocess.run(['bash','context/validate-cycle-05.sh','07'],cwd=ROOT,env=dict(os.environ,PATH=tmp+os.pathsep+os.environ['PATH']),text=True,capture_output=True,timeout=30)
            self.assertEqual(result.returncode,1,result.stdout+result.stderr)
            directory=Path(re.search(r'^HANDOFF DIRECTORY: (.+)$',result.stdout,re.M)[1])
            try:
                rows=json.loads((directory/'summary.json').read_text())['stages']; self.assertEqual(len(rows),37)
                self.assertEqual([x['exit_code'] for x in rows if x['exit_code']],[7]); self.assertEqual(rows[-1]['label'],'Non-destructive cleanup preview')
            finally: shutil.rmtree(directory)
