"""Recovery protocol: real child processes and private evidence, never disks."""
import json
import os
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest.mock import patch
from xos.config import ROOT
from xos import install_lab as lab

class RecoveryTests(unittest.TestCase):
    def test_guest_failure_is_immediate_and_reaped(self):
        with tempfile.TemporaryDirectory() as tmp:
            log=Path(tmp)/'serial.log'; start=time.monotonic()
            code=lab.probe([sys.executable,'-c','import time;print("XOS_LAB_FAILED_V1",flush=True);time.sleep(60)'],lab.MARKERS['install'],4,log)
            self.assertEqual(code,1); self.assertLess(time.monotonic()-start,3)
            self.assertIn(b'XOS_LAB_FAILED_V1',log.read_bytes())
    def test_legacy_console_failure_is_immediate(self):
        with tempfile.TemporaryDirectory() as tmp:
            log=Path(tmp)/'serial'; start=time.monotonic()
            code=lab.probe([sys.executable,'-c','import time;print("[\\x1b[31mFAILED\\x1b[0m] Failed to start XOS disposable installation laboratory.",flush=True);time.sleep(60)'],lab.MARKERS['install'],4,log)
            self.assertEqual(code,1); self.assertLess(time.monotonic()-start,3)
    def test_long_line_cannot_forge_success(self):
        with tempfile.TemporaryDirectory() as tmp:
            code=lab.probe([sys.executable,'-c','import sys,time;sys.stdout.write("x"*8192+"READY");sys.stdout.flush();time.sleep(.1);print()'],b'READY',2,Path(tmp)/'serial')
            self.assertNotEqual(code,0)
    def test_services_publish_failure_and_console(self):
        for name in ('install-lab.nix','installed-lab.nix'):
            data=(ROOT/'nix'/name).read_text()
            self.assertIn('ExecStopPost',data); self.assertIn('journal+console',data)
        self.assertIn('XOS_LAB_FAILED_V1',(ROOT/'nix/lab-failure.sh').read_text())
    def test_evidence_snapshot_and_interruption(self):
        from xos.generations import publish, inspect
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); record=state/'install-lab/pixel-example'; record.mkdir(parents=True)
            data={'schema':1,'kind':'install-lab','profile':'pixel','firmware':'bios','media_sha256':'a'*64,'flake_lock_sha256':'b'*64,'started_unix_ns':1,'stages':[],'ok':False}
            publish(record,data)
            self.assertEqual(inspect(state)['runs'][0]['status'],'incomplete')
            data['stages']=[{'stage':'Create disposable disk','exit_code':0,'wall_seconds':.1,'error':None},{'stage':'install','exit_code':1,'wall_seconds':.2,'error':None}]; data['finished_unix_ns']=2
            publish(record,data)
            self.assertEqual(inspect(state)['runs'][0]['status'],'failed')
            data['ok']=True; publish(record,data)
            self.assertEqual(inspect(state)['runs'][0]['status'],'invalid')
    def test_make_recovery_report(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=subprocess.run(['make','--no-print-directory','run','ARGS=--generation-history --json','COLOR=always'],cwd=ROOT,env=dict(os.environ,XDG_STATE_HOME=tmp),capture_output=True,text=True,timeout=20)
            self.assertEqual(p.returncode,0,p.stderr); self.assertEqual(json.loads(p.stdout)['runs'],[])
