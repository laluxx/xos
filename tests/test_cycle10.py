import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from xos.config import ROOT

class TimingTests(unittest.TestCase):
    def test_summarize_success_and_failure_separately(self):
        from xos.timings import summarize
        data=summarize([{'label':'build','wall_seconds':1.0,'exit_code':0}, {'label':'build','wall_seconds':3.0,'exit_code':0}, {'label':'build','wall_seconds':100,'exit_code':1}, {'label':'other','wall_seconds':4,'exit_code':0}])
        self.assertEqual(data['jobs'][0]['label'],'build')
        self.assertEqual(data['jobs'][0]['successful_median_seconds'],2)
        self.assertEqual(data['jobs'][0]['failed'],1)
        self.assertEqual(data['jobs'][0]['observed_wall_seconds'],104)
        self.assertEqual(data['jobs'][0]['successful'],2)
    def test_invalid_records_are_not_counted(self):
        from xos.timings import summarize
        data=summarize([{}, {'label':'x','wall_seconds':float('nan'),'exit_code':0}, {'label':'x','wall_seconds':-1,'exit_code':0}, {'label':'x','wall_seconds':True,'exit_code':0}])
        self.assertEqual(data['invalid_records'],4); self.assertEqual(data['jobs'],[])
    def test_benchmark_actual_make(self):
        p=subprocess.run(['make','--no-print-directory','run','ARGS=--benchmark-plan 3 --json','COLOR=always','PROFILE=pixel'],cwd=ROOT,text=True,capture_output=True,timeout=25)
        self.assertEqual(p.returncode,0,p.stderr)
        data=json.loads(p.stdout); self.assertEqual(data['kind'],'plan-benchmark'); self.assertEqual(len(data['samples_seconds']),3)
        self.assertTrue(all(x>0 for x in data['samples_seconds'])); self.assertFalse(data['cold_cache_controlled'])
        self.assertEqual(data['profile'],'pixel')
    def test_invalid_benchmark_count(self):
        for count in (0,21):
            p=subprocess.run(['make','--no-print-directory','run',f'ARGS=--benchmark-plan {count}'],cwd=ROOT,text=True,capture_output=True,timeout=10)
            self.assertNotEqual(p.returncode,0)
    def test_make_journal_aggregation(self):
        from xos.backend import state_dir
        from unittest.mock import patch
        with tempfile.TemporaryDirectory() as tmp:
            env=dict(os.environ,XDG_STATE_HOME=tmp)
            with patch.dict(os.environ,env): logs=state_dir()/'logs'
            logs.mkdir(parents=True)
            (logs/'a.profile.json').write_text(json.dumps({'schema':1,'label':'ISO','wall_seconds':2.5,'exit_code':0}))
            (logs/'b.profile.json').write_text('not json')
            p=subprocess.run(['make','--no-print-directory','run','ARGS=--build-timings --json'],cwd=ROOT,env=env,text=True,capture_output=True,timeout=10)
            self.assertEqual(p.returncode,0,p.stderr)
            data=json.loads(p.stdout); self.assertEqual(data['invalid_records'],1); self.assertEqual(data['jobs'][0]['label'],'ISO')
