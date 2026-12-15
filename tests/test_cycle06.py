import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT
from xos import installation as ins


def disk(**kw):
    return dict(path='/dev/vda', type='disk', size=64*1024**3, model='Virtual disk',
                tran='virtio', rm=False, ro=False, fstype=None, mountpoints=[None],
                mounted=False, children=[], pttype=None) | kw


class InstallTests(unittest.TestCase):
    def plan(self, node=None):
        with patch.object(ins, 'disk_inventory', return_value={'disks':[node or disk()]}):
            return ins.install_plan('/dev/vda')

    def test_preview_is_not_authorization_and_is_deterministic(self):
        a = self.plan(); b = self.plan()
        self.assertEqual(a, b)
        self.assertFalse(a['executable']); self.assertFalse(a['writes_target'])
        self.assertEqual(len(a['plan_id']),64)
        self.assertEqual(a['state'], 'review')

    def test_existing_or_uncertain_disk_is_blocked(self):
        for node in [disk(children=[{'type':'part'}]), disk(fstype='ext4'), disk(mounted=True),
                     disk(ro=True), disk(rm=True), disk(tran='usb'), disk(pttype='gpt'), disk(rm=None), disk(size=1), disk(mountpoints=None)]:
            with self.subTest(node=node):
                self.assertEqual(self.plan(node)['state'], 'blocked')

    def test_no_implicit_target(self):
        with patch.object(ins,'disk_inventory',return_value={'disks':[disk()]}):
            for path in ['/dev/vdb','vda','/dev/../dev/vda']:
                with self.assertRaises(ValueError): ins.install_plan(path)

    def test_journal_integrity_and_idempotence(self):
        with tempfile.TemporaryDirectory() as tmp:
            state=Path(tmp); plan=self.plan()
            self.assertEqual(ins.record_plan(state,plan), ins.record_plan(state,plan))
            self.assertEqual(ins.read_journal(state)['plans'],[plan])
            p=next((state/'install-plans').glob('*.json'))
            p.write_text(p.read_text().replace('Virtual disk','Different disk'))
            with self.assertRaises(ValueError): ins.read_journal(state)

    def test_blocked_plan_can_be_recorded_but_not_executed(self):
        with tempfile.TemporaryDirectory() as tmp:
            plan=self.plan(disk(ro=True)); ins.record_plan(Path(tmp),plan)
            self.assertEqual(ins.read_journal(Path(tmp))['plans'][0]['state'],'blocked')

    def test_make_json_reports(self):
        with tempfile.TemporaryDirectory() as tmp:
            env=dict(os.environ,XDG_STATE_HOME=tmp, XOS_COLOR='always')
            for flag in ['--hardware','--install-journal']:
                result=subprocess.run(['make','--no-print-directory','run',f'ARGS={flag} --json','COLOR=always'],cwd=ROOT,env=env,capture_output=True,text=True,timeout=30)
                self.assertEqual(result.returncode,0,result.stderr)
                self.assertEqual(json.loads(result.stdout)['schema'],1)

    def test_hardware_report_never_claims_boot(self):
        result=ins.hardware_report()
        self.assertEqual(result['scope'],'observed host only')
        self.assertFalse(result['boot_certification'])
        self.assertIn('firmware',result)
        self.assertIn('services',result)

    def test_display_sanitizes_untrusted_device_text(self):
        from io import StringIO
        from contextlib import redirect_stdout
        plan=self.plan(disk(model='bad\x1b[2J\nname'))
        output=StringIO()
        with redirect_stdout(output): ins.print_report(plan)
        self.assertNotIn('\x1b',output.getvalue())
        self.assertNotIn('\nname',output.getvalue())

    def test_public_preview_and_record_with_fixture_lsblk(self):
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp); fake=base/'lsblk'; state=base/'state'
            node=disk(pttype='gpt'); node.pop('mounted')
            fake.write_text('#!/bin/sh\ncat "'+str(base/'disk.json')+'"\n'); fake.chmod(0o755)
            (base/'disk.json').write_text(json.dumps({'blockdevices':[node]}))
            env=dict(os.environ,XDG_STATE_HOME=str(state),PATH=tmp+os.pathsep+os.environ['PATH'])
            def run(args):
                return subprocess.run(['make','--no-print-directory','run','ARGS='+args],cwd=ROOT,env=env,capture_output=True,text=True,timeout=30)
            result=run('--install-plan /dev/vda --json')
            self.assertNotEqual(result.returncode,0)
            self.assertEqual(json.loads(result.stdout)['state'],'blocked')
            self.assertFalse(list(state.rglob('install-plans/*.json')))
            result=run('--record-install-plan /dev/vda --json')
            self.assertNotEqual(result.returncode,0)
            self.assertEqual(len(list(state.rglob('install-plans/*.json'))),1)
            result=run('--install-journal --json')
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(json.loads(result.stdout)['plans'][0]['state'],'blocked')
            node['pttype']=None
            (base/'disk.json').write_text(json.dumps({'blockdevices':[node]}))
            result=run('--install-plan /dev/vda --json')
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(json.loads(result.stdout)['state'],'review')
            self.assertEqual(len(list(state.rglob('install-plans/*.json'))),1)

    def test_firmware_and_missing_sysfs(self):
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp)
            self.assertEqual(ins.hardware_report(base,base)['firmware'],'unknown')
            (base/'firmware/efi').mkdir(parents=True)
            report=ins.hardware_report(base,base)
            self.assertEqual(report['firmware'],'uefi')
            self.assertIsNone(report['devices']['network'])
            self.assertTrue(all(x['status']=='unknown' for x in report['services']))

    def test_full_handoff_tries_new_gates(self):
        import re, shutil
        with tempfile.TemporaryDirectory() as tmp:
            fake=Path(tmp)/'make'
            fake.write_text('#!/bin/sh\ncase "$*" in *ARGS=--hardware*) exit 7;; esac\nexit 0\n'); fake.chmod(0o755)
            result=subprocess.run(['bash','context/validate-cycle-05.sh','06'],cwd=ROOT,env=dict(os.environ,PATH=tmp+os.pathsep+os.environ['PATH']),text=True,capture_output=True,timeout=30)
            self.assertEqual(result.returncode,1,result.stdout+result.stderr)
            directory=Path(re.search(r'^HANDOFF DIRECTORY: (.+)$',result.stdout,re.M)[1])
            try:
                rows=json.loads((directory/'summary.json').read_text())['stages']
                self.assertEqual(len(rows),35)
                self.assertEqual([x['exit_code'] for x in rows if x['exit_code']],[7,7])
                self.assertEqual(rows[-1]['label'],'Non-destructive cleanup preview')
            finally: shutil.rmtree(directory)
