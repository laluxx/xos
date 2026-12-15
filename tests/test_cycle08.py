"""Cycle 08: real Make routes for Nix v4 and bounded development validation."""
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT
from xos.graph import summarize

V4 = {'version': 4, 'derivations': {
    'root.drv': {'inputs': {'srcs': [], 'drvs': {'leaf.drv': ['out']}}},
    'leaf.drv': {'inputs': {'srcs': [], 'drvs': {}}},
}}


class Cycle08Tests(unittest.TestCase):
    def test_v4_graph_matches_legacy(self):
        legacy = {'root.drv': {'inputDrvs': {'leaf.drv': ['out']}},
                  'leaf.drv': {'inputDrvs': {}}}
        self.assertEqual(summarize(V4), summarize(legacy))

    def test_unknown_envelope_and_missing_graph_fail(self):
        for raw in ({'version': 99, 'derivations': V4['derivations']},
                    {'version': 4, 'derivations': {}}, {'version': 4}):
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                summarize(raw)

    def test_v4_missing_edges_and_cycles_still_fail(self):
        for edge in ('missing.drv', 'root.drv'):
            raw = {'version': 4, 'derivations': {'root.drv': {'inputs': {'drvs': {edge: ['out']}}}}}
            with self.subTest(edge=edge), self.assertRaises(ValueError):
                summarize(raw)

    def test_v4_through_real_make(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            nix = root / 'nix'
            nix.write_text('#!/bin/sh\ncat <<\'EOF\'\n' + json.dumps(V4) + '\nEOF\n')
            nix.chmod(0o755)
            env = dict(os.environ, PATH=tmp + os.pathsep + os.environ['PATH'], XDG_STATE_HOME=str(root / 'state'))
            proc = subprocess.run(['make', '--no-print-directory', 'run', 'BUILDER=native',
                                   'ARGS=--build-graph iso --json', 'COLOR=always'], cwd=ROOT, env=env,
                                  text=True, capture_output=True, timeout=15)
            self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
            self.assertEqual(json.loads(proc.stdout)['derivations'], 2)

    def run_scope(self, scope, fail=False):
        with tempfile.TemporaryDirectory() as tmp:
            fake = Path(tmp) / 'make'
            fake.write_text('#!/bin/sh\n' + ('case "$*" in *ARGS=--unit*) exit 7;; esac\n' if fail else '') + 'exit 0\n')
            fake.chmod(0o755)
            proc = subprocess.run(['bash', 'context/validate-cycle-05.sh', '08', scope], cwd=ROOT,
                                  env=dict(os.environ, PATH=tmp + os.pathsep + os.environ['PATH']),
                                  capture_output=True, text=True, timeout=30)
            self.assertEqual(proc.returncode, int(fail), proc.stdout + proc.stderr)
            directory = Path(re.search(r'^HANDOFF DIRECTORY: (.+)$', proc.stdout, re.M)[1])
            try:
                return json.loads((directory / 'summary.json').read_text())
            finally:
                shutil.rmtree(directory)

    def test_quick_does_not_build_or_boot_and_reports_omissions(self):
        report = self.run_scope('quick', fail=True)
        self.assertEqual(report['scope'], 'quick')
        self.assertFalse(report['complete'])
        self.assertFalse(report['ok'])
        labels = {row['label'] for row in report['stages']}
        self.assertIn('Full portable suite', labels)
        self.assertIn('Editor journal ERT', labels)
        self.assertIn('Non-destructive cleanup preview', labels)
        self.assertNotIn('Live ISO build', labels)
        self.assertIn('Live ISO build', report['omitted'])
        self.assertIn('Disposable BIOS install + upgrade + rollback', report['omitted'])

    def test_boot_scope_and_full_preserve_all_gates(self):
        boot = self.run_scope('boot')
        full = self.run_scope('full')
        self.assertFalse(boot['complete'])
        self.assertTrue(full['complete'])
        self.assertEqual(len(full['stages']), 37)
        self.assertEqual(full['omitted'], [])
        self.assertTrue({'Live ISO build', 'Selected ISO checksum', 'Diskless BIOS boot', 'Diskless UEFI boot'} <= {row['label'] for row in boot['stages']})
        self.assertIn('Disposable BIOS install + upgrade + rollback', boot['omitted'])

    def test_invalid_scope_fails_before_execution(self):
        proc = subprocess.run(['bash', 'context/validate-cycle-05.sh', '08', 'typo'], cwd=ROOT,
                              capture_output=True, text=True, timeout=5)
        self.assertEqual(proc.returncode, 2)
        self.assertNotIn('Evidence directory:', proc.stdout)

class LabBuilderTests(unittest.TestCase):
    def test_container_lab_exports_only_its_own_media(self):
        from unittest.mock import patch
        from xos import install_lab as lab
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp)
            media = state / 'install-lab-media' / 'pixel' / 'lab.iso'
            media.parent.mkdir(parents=True)
            media.write_bytes(b'lab')
            with patch.object(lab.shutil, 'which', return_value='/usr/bin/tool'), \
                 patch.object(lab.shutil, 'disk_usage', return_value=type(shutil.disk_usage(tmp))(0,0,40*1024**3)), \
                 patch.object(lab, 'selected_builder', return_value='container'), \
                 patch.object(lab, 'selected_manifest', return_value={'profile':'pixel'}), \
                 patch.object(lab, 'state_dir', return_value=state), \
                 patch.object(lab, 'nix_command', return_value=['docker','run']) as nix, \
                 patch.object(lab, 'export_container_iso', return_value=[media], create=True) as export, \
                 patch.object(lab, 'run_logged', return_value=0) as run:
                self.assertEqual(lab.run(), 0)
            nix.assert_called_once_with(builder='container')
            self.assertEqual(export.call_args.kwargs['destination'], media.parent)
            self.assertTrue(run.call_args_list[0].args[0][-1].endswith('#install-lab-pixel'))
            self.assertEqual(run.call_args_list[1].args[0][-1], str(media))
            self.assertFalse((state/'images').exists())

    def test_container_export_destination_is_separate(self):
        from unittest.mock import patch
        from xos.backend import export_container_iso
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp)
            link = state/'result-install-lab-pixel'
            link.symlink_to('/nix/store/lab')
            destination = state/'install-lab-media'/'pixel'
            def docker(args, **kw):
                if args[1] == 'cp': (Path(args[-1])/'lab.iso').write_bytes(b'lab')
                return subprocess.CompletedProcess(args,0,stdout='container-id\n')
            with patch('xos.backend.subprocess.run',side_effect=docker):
                self.assertEqual(export_container_iso(link,state,destination=destination),[destination/'lab.iso'])
            self.assertFalse((state/'images').exists())


if __name__ == '__main__':
    unittest.main()
