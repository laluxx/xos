import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from xos.config import ROOT

class CatalogueTests(unittest.TestCase):
    def make(self, args, profile='pixel'):
        return subprocess.run(['make','--no-print-directory','run',f'PROFILE={profile}', 'COLOR=always', f'ARGS={args}'], cwd=ROOT, capture_output=True,text=True,timeout=20)
    def test_search_make(self):
        p=self.make('--package-search editor --json')
        self.assertEqual(p.returncode,0,p.stderr)
        data=json.loads(p.stdout)
        self.assertEqual(data['kind'],'declared-package-catalogue')
        self.assertFalse(data['resolved'])
        self.assertEqual([x['nix'] for x in data['packages']],['agda','bash-language-server','emacs-pgtk','emacsPackages.pdf-tools','fd','lua-language-server','pyright','ripgrep','tree-sitter-grammars.tree-sitter-llvm','tree-sitter-grammars.tree-sitter-typescript'])
        self.assertIn('quiet',next(row for row in data['packages'] if row['nix']=='emacs-pgtk')['profiles'])
        self.assertNotIn('core',next(row for row in data['packages'] if row['nix']=='emacs-pgtk')['profiles'])
    def test_exact_package_and_absence(self):
        p=self.make('--package-info cmake --json','core')
        self.assertEqual(p.returncode,0,p.stderr)
        row=json.loads(p.stdout)['packages'][0]
        self.assertFalse(row['selected']); self.assertEqual(row['profiles'],['forge'])
        self.assertNotEqual(self.make('--package-info nonexistent').returncode,0)
        self.assertEqual(json.loads(self.make('--package-search nonexistent --json').stdout)['packages'],[])
    def test_no_mutations(self):
        names=['system.mon','profiles.mon','profiles.json','system.lock.json','flake.lock']
        before=[(ROOT/n).read_bytes() for n in names]
        self.assertEqual(self.make('--package-info git').returncode,0)
        self.assertEqual(before,[(ROOT/n).read_bytes() for n in names])
    def test_explanation_shortest_path(self):
        from xos.graph import summarize, explain
        g=summarize({'r.drv':{'inputDrvs':{'a.drv':[], 'b.drv':[]}},'a.drv':{'inputDrvs':{'b.drv':[]}},'b.drv':{'inputDrvs':{}}})
        self.assertEqual(explain(g,'b.drv')['path'],['r.drv','b.drv'])
        self.assertEqual(explain(g,'r.drv')['path'],['r.drv'])
        with self.assertRaises(ValueError): explain(g,'unknown')
    def test_ambiguous_derivation(self):
        from xos.graph import summarize, explain
        g=summarize({'/nix/store/aaa-foo.drv':{'inputDrvs':{}},'/nix/store/bbb-foo.drv':{'inputDrvs':{}}})
        with self.assertRaisesRegex(ValueError,'Ambiguous'): explain(g,'foo')
    def test_graph_why_make(self):
        with tempfile.TemporaryDirectory() as tmp:
            nix=Path(tmp)/'nix'; nix.write_text('#!/bin/sh\nprintf \'%s\\n\' \'{"r.drv":{"inputDrvs":{"leaf.drv":[]}},"leaf.drv":{"inputDrvs":{}}}\'\n'); nix.chmod(0o755)
            env=dict(os.environ,PATH=tmp+os.pathsep+os.environ['PATH'],XDG_STATE_HOME=tmp+'/state')
            p=subprocess.run(['make','--no-print-directory','run','BUILDER=native','ARGS=--build-why iso leaf.drv --json'],cwd=ROOT,env=env,capture_output=True,text=True,timeout=20)
            self.assertEqual(p.returncode,0,p.stderr); self.assertEqual(json.loads(p.stdout)['path'],['r.drv','leaf.drv'])
