import json
import os
import sys
import subprocess
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT


def disk(path='/dev/nvme0n1', **kw):
    return dict(path=path, type='disk', size=256*1024**3, model='Laptop NVMe',
                tran='nvme', rm=False, ro=False, mounted=False, mountpoints=[None], children=[]) | kw


class InstallerTests(unittest.TestCase):
    def test_internal_target_recommendation_and_multiple_choice(self):
        from xos.installer import candidates
        data = candidates({'disks': [disk(), disk('/dev/sda', tran='sata'),
                                    disk('/dev/sdb', tran='usb'), disk('/dev/sdc', mounted=True)]})
        self.assertEqual(len(data['candidates']), 2)
        self.assertEqual(data['recommended'], '/dev/nvme0n1')
        self.assertTrue(data['selection_required'])
        self.assertFalse(data['writes_target'])

    def test_unknown_removable_mounted_and_busy_are_excluded(self):
        from xos.installer import candidates
        for value in (disk(rm=None), disk(ro=None), disk(tran=None), disk(size=1),
                      disk(mounted=None),
                      disk(mountpoints=['/iso']), disk(children=[{'type': 'crypt'}]),
                      disk(path='/dev/../dev/sda')):
            self.assertEqual(candidates({'disks': [value]})['candidates'], [])

    def test_progress_publishes_atomically_and_requires_final_phase(self):
        from xos.install_progress import publish, validate
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/'progress.json'
            publish(path, 'installing', 'filesystem', 3, 10)
            row = validate(json.loads(path.read_text()))
            self.assertEqual(row['completed'], 3)
            with self.assertRaises(ValueError):
                publish(path, 'complete', 'done', 9, 10)
            publish(path, 'complete', 'ready-to-reboot', 10, 10)
            self.assertEqual(json.loads(path.read_text())['reboot'], 'offer')
            self.assertEqual(list(path.parent.glob('*.tmp')), [])

    def test_bad_progress_never_becomes_success(self):
        from xos.install_progress import validate
        for value in ({}, {'schema': 1, 'state': 'complete', 'completed': True, 'total': 1},
                      {'schema': 1, 'state': 'complete', 'completed': 2, 'total': 1}):
            with self.assertRaises(ValueError):
                validate(value)

    def test_policy_rejects_malformed_and_unsupported_values(self):
        from xos.installer import validate_policy, policy
        for value in ([], None, {**policy(), 'schema': True}, {**policy(), 'physical_execution': 1}, {**policy(), 'physical_execution': None}):
            with self.assertRaises(ValueError):
                validate_policy(value)

    def test_policy_is_real_monad_and_completion_is_never_timed(self):
        from xos.installer import policy
        data = policy()
        self.assertEqual(data['completion'], 'offer-reboot')
        self.assertIs(data['physical_execution'], True)
        self.assertEqual(data['minimum_bytes'], 32*1024**3)
        self.assertIn('ready-to-reboot', [phase['id'] for phase in data['phases']])

    def test_island_component_is_packaged_with_the_native_shell(self):
        self.assertIn('InstallIsland.qml', (ROOT/'nix/packages.nix').read_text())
        policy = json.loads((ROOT/'source-policy.json').read_text())
        for name in ('install.mon', 'installer.json', 'installer.lock.json'):
            self.assertIn(name, policy['runtime_roots'])

    def test_public_candidate_route_is_read_only(self):
        result = subprocess.run(['make', '--no-print-directory', 'run',
                                 'ARGS=--install-targets --json'], cwd=ROOT, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(json.loads(result.stdout)['writes_target'])

    def test_guest_completion_keeps_live_session_when_offer_requested(self):
        script = (ROOT/'nix/install-lab.sh').read_text()
        self.assertIn('opt/xos/install-ui/raw', script)
        self.assertIn('ready-to-reboot', script)
        self.assertIn('xos-install-progress', script)
        self.assertIn('completion == offer', script)

    def test_completion_offer_executes_no_power_command(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp); invoked = path/'invoked'
            tool = path/'systemctl'
            tool.write_text('#!/bin/sh\ntouch "$XOS_POWER_FIXTURE"\n'); tool.chmod(0o755)
            env = dict(os.environ, PATH=tmp+os.pathsep+os.environ['PATH'], XOS_POWER_FIXTURE=str(invoked))
            def finish(mode):
                return subprocess.run(['bash', str(ROOT/'nix/install-completion.sh'), mode],
                                      env=env, capture_output=True, text=True)
            self.assertEqual(finish('offer').returncode, 0)
            self.assertFalse(invoked.exists())
            self.assertNotEqual(finish('unknown').returncode, 0)
            self.assertFalse(invoked.exists())
            self.assertEqual(finish('poweroff').returncode, 0)
            self.assertTrue(invoked.exists())

    def test_live_offer_probe_rejects_exit_and_reaps_owned_child(self):
        from unittest.mock import patch
        from xos.live_install import observe
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            # A process-protocol fixture, never a fake installed system.
            with patch('xos.live_install.capture_screen', return_value=True):
                success = [sys.executable, '-c', 'import time;print("XOS_LAB_INSTALLED_V1",flush=True);time.sleep(30)']
                self.assertEqual(observe(success, path, path/'qmp', 3, settle=.1), 0)
                exited = [sys.executable, '-c', 'print("XOS_LAB_INSTALLED_V1",flush=True)']
                self.assertNotEqual(observe(exited, path, path/'qmp', 3, settle=.1), 0)

    def test_live_evidence_identifies_exact_media_and_cleans_private_disk(self):
        import hashlib
        from types import SimpleNamespace
        from unittest.mock import patch
        from xos import live_install
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp); image = path/'protocol-fixture.iso'; image.write_bytes(b'fixture')
            with patch.object(live_install, 'state_dir', return_value=path), \
                 patch.object(live_install, 'selected_manifest', return_value={'profile': 'pixel', 'desktop': True}), \
                 patch.object(live_install.shutil, 'disk_usage', return_value=SimpleNamespace(free=40*1024**3)), \
                 patch.object(live_install.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0)), \
                 patch.object(live_install, 'command', return_value=['fixture-qemu', '-display', 'none']), \
                 patch.object(live_install, 'observe', return_value=0):
                self.assertEqual(live_install.exercise(image), 0)
            report = json.loads(next((path/'live-install').glob('*/summary.json')).read_text())
            self.assertEqual(report['media_sha256'], hashlib.sha256(b'fixture').hexdigest())
            self.assertEqual(report['profile'], 'pixel')
            self.assertGreaterEqual(report['finished_unix_ns'], report['started_unix_ns'])
            self.assertFalse(list((path/'live-install').glob('*/disk-*')))


if __name__ == '__main__':
    unittest.main()
