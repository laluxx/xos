"""Check the exact original-import closure; this is NOT native compilation."""
from __future__ import annotations

import hashlib
import importlib.util
import json
import pathlib
import unittest

CORE = pathlib.Path(__file__).resolve().parents[1]
ENTRY = 'Syntax.Agda.Core.Checkers.KernelSingletonReplayCanaries'
MANIFEST = CORE / 'build/test/cycle127/replay-canaries-closure.json'

spec = importlib.util.spec_from_file_location(
    'cycle101_closure', CORE / 'tools/cycle101_bootstrap_closure.py')
assert spec is not None and spec.loader is not None
closure_tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(closure_tool)


class Cycle127Closure(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.snapshot = closure_tool.closure(CORE, ENTRY)
        cls.saved = json.loads(MANIFEST.read_text(encoding='utf-8'))

    def test_exact_real_closure_has_no_missing_local_imports(self):
        self.assertEqual(self.snapshot['entry'], ENTRY)
        self.assertEqual(self.snapshot['count'], 185)

    def test_import_graph_is_acyclic_and_deterministic(self):
        modules = self.snapshot['modules']
        order = {entry['module']: i for i, entry in enumerate(modules)}
        for entry in modules:
            self.assertTrue((CORE / entry['path']).is_file())
            for imported in entry['imports']:
                self.assertIn(imported, order)
                self.assertLess(order[imported], order[entry['module']])

    def test_real_tuple_prelude_resolves_previous_import_failure(self):
        entries = {entry['module']: entry for entry in self.snapshot['modules']}
        self.assertIn('Data.Tuple', entries)
        self.assertEqual(entries['Data.Tuple']['path'], 'prelude/Data/Tuple.mon')
        self.assertIn('Data.Tuple', entries['Data.Fin']['imports'])

    def test_module_digest_manifest_is_exact_and_not_forged(self):
        self.assertEqual(self.saved, self.snapshot)
        for entry in self.saved['modules']:
            actual = hashlib.sha256((CORE / entry['path']).read_bytes()).hexdigest()
            self.assertEqual(entry['sha256'], actual)

    def test_raw_program_includes_source_replay_modules(self):
        modules = {e['module'] for e in self.snapshot['modules']}
        self.assertTrue({
            'Syntax.Agda.Core.Rules.KernelSingletonContraction',
            'Syntax.Agda.Core.Rules.KernelSingletonReplay',
            'Syntax.Agda.Core.Checkers.KernelSingletonContraction',
            'Syntax.Agda.Core.Checkers.KernelSingletonReplay',
            'Syntax.Agda.Core.Checkers.KernelProgramChecking',
        } <= modules)


if __name__ == '__main__':
    unittest.main()
