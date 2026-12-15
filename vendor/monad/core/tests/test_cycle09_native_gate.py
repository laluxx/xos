#!/usr/bin/env python3
"""Cycle 09 evidence-runner regressions.

ALL compiler/make/probe processes created here are TEST DOUBLES, not Monad.
A successful simulated full gate proves the runner's orchestration only.
Real acceptance requires run_cycle09_native.sh in a full compiler checkout.
"""

from __future__ import annotations

import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

CORE = Path(__file__).resolve().parents[1]
GATE_PATH = CORE / 'tests/native_gate.py'
spec = importlib.util.spec_from_file_location('cycle09_gate', GATE_PATH)
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)


class IrPolicy(unittest.TestCase):
    def test_requires_relevant_ordered_comparison(self):
        self.assertEqual(gate.ir_checks(' %x = fcmp oeq float %a, %b', 'oeq'), [])
        self.assertEqual(gate.ir_checks(' %x = fcmp olt float %a, %b', 'ole|olt'), [])
        self.assertEqual(gate.ir_checks(' %x = fcmp ole float %a, %b', 'ole|olt'), [])
        self.assertTrue(gate.ir_checks(' %x = icmp eq i32 %a, %b', 'oeq'))
        self.assertTrue(gate.ir_checks(' %x = fcmp une float %a, %b', 'oeq'))
        self.assertTrue(gate.ir_checks('; fcmp oeq float a, b', 'oeq'))

    def test_unsafe_fast_math_flags_fail_even_when_comparison_present(self):
        for flag in gate.UNSAFE_FLAGS:
            with self.subTest(flag=flag):
                text = f'%x = fcmp {flag} oeq float %a, %b'
                self.assertTrue(any('unsafe' in e for e in gate.ir_checks(text, 'oeq')))
        mixed = '%x = fcmp oeq float %a, %b\n%y = fcmp nnan olt float %a, %b'
        self.assertTrue(gate.ir_checks(mixed, 'oeq'))

    def test_probe_must_be_explicitly_located_and_shell_is_not_evaluated(self):
        self.assertIsNone(gate.split_probe(None)[0])
        self.assertIsNone(gate.split_probe('foo --help')[0])
        self.assertIsNone(gate.split_probe('"unterminated')[0])
        self.assertEqual(gate.split_probe('/usr/bin/probe --strict')[0],
                         ['/usr/bin/probe', '--strict'])
        self.assertEqual(gate.split_probe('./my-probe "a b"')[0],
                         ['./my-probe', 'a b'])


COMPILER_STUB = '''#!/bin/sh
# Cycle 09 runner test double; this is NOT a Monad compiler.
cmd="$1"
source="$2"
if [ "$2" = "--emit-ir" ]; then
    source="$1"
    if [ "${STUB_EMIT_IR:-yes}" = yes ]; then
        case "$source" in
          *Data/Eq.mon) predicate=oeq ;;
          *Data/Ord.mon) predicate=ole ;;
          *) predicate= ;;
        esac
        if [ -n "$predicate" ]; then
            flags=
            if [ "${STUB_BAD_IR:-}" = yes ]; then flags='nnan '; fi
            printf '%%x = fcmp %s%s float %%a, %%b\n' "$flags" "$predicate" > "${source%.mon}.ll"
        fi
    fi
    printf 'FAKE native gate command emit-ir %s\n' "$source"
    exit 0
fi
if [ "${STUB_FAIL_SOURCE:-}" = "$source" ] && [ "$cmd" = check ]; then exit 6; fi
if [ "${STUB_FAIL_TEST:-}" = "$source" ] && [ "$cmd" = test ]; then exit 7; fi
if [ "$cmd" = check ] && [ "${STUB_EMIT_IR:-yes}" = yes ]; then
    case "$source" in
      *Data/Eq.mon) predicate=oeq ;;
      *Data/Ord.mon) predicate=ole ;;
      *) predicate= ;;
    esac
    if [ -n "$predicate" ]; then
        flags=
        if [ "${STUB_BAD_IR:-}" = yes ]; then flags='nnan '; fi
        printf '%%x = fcmp %s%s float %%a, %%b\n' "$flags" "$predicate" > "${source%.mon}.ll"
    fi
fi
printf 'FAKE native gate command %s %s\n' "$cmd" "$source"
'''
PROBE_STUB = '''#!/usr/bin/env python3
# Cycle 09 runner test double; oracle is intentionally Python, NOT native Monad.
import json
import os
import sys
sys.path.insert(0, os.environ['STUB_TESTS_PATH'])
from test_cycle05_json_probe import build_vectors
by_id = {req['id']: expected for req, expected in build_vectors()}
if os.environ.get('STUB_FAIL_PROBE') == 'yes':
    sys.exit(19)
for line in sys.stdin:
    request = json.loads(line)
    result = {'id': request['id'], **by_id[request['id']]}
    if os.environ.get('STUB_WRONG_JSON') == 'yes':
        result['ok'] = not result['ok']
    print(json.dumps(result, separators=(',', ':')))
'''


class GateIntegrationWithSimulatedProcesses(unittest.TestCase):
    """Real subprocesses and files, but mocked compiler and differential probe."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='monad-cycle09-')
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        for module in gate.MODULES:
            path = self.root / module
            path.parent.mkdir(parents=True, exist_ok=True)
            # Source layout is a fixture; only file existence matters to these stubs.
            path.write_text('not a compiler source test fixture\n')
        tests = self.root / 'core/tests'
        tests.symlink_to(CORE / 'tests', target_is_directory=True)
        (self.root / 'build/bin').mkdir(parents=True)
        self.compiler = self.root / 'build/bin/monad'
        self.compiler.write_text(COMPILER_STUB)
        self.compiler.chmod(0o755)
        self.make = self.root / 'make'
        self.make.write_text('#!/bin/sh\nexit "${STUB_MAKE_EXIT:-0}"\n')
        self.make.chmod(0o755)
        self.probe = self.root / 'probe'
        self.probe.write_text(PROBE_STUB)
        self.probe.chmod(0o755)
        self.report = self.root / 'test-evidence.json'
        self.environment = {'STUB_TESTS_PATH': str(CORE / 'tests')}

    def evaluate(self, env=None, probe=True):
        with patch.dict(os.environ, {**self.environment, **(env or {})}, clear=False):
            runner = gate.Gate(self.root, self.report,
                               str(self.probe) if probe else None, timeout=20)
            with patch('builtins.print'):  # keep test output short
                status = runner.execute()
        result = json.loads(self.report.read_text())
        self.assertEqual(status, {'PASS': 0, 'FAIL': 1, 'BLOCKED': 2}[result['overall']])
        ids = {g['id']: g for g in result['gates']}
        self.assertEqual(len(ids), len(result['gates']))
        self.assertEqual(sum(result['counts'].values()), len(ids))
        return status, result, ids

    def test_complete_simulation_checks_all_evidence_and_hashes(self):
        status, report, ids = self.evaluate()
        self.assertEqual(status, 0)
        self.assertTrue(all(row['status'] == 'PASS' for row in report['gates']))
        self.assertGreater(ids['json.differential']['cases'], 1000)
        self.assertEqual(ids['float.eq.ir']['status'], 'PASS')
        self.assertEqual(ids['float.ord.ir']['status'], 'PASS')
        self.assertEqual(ids['make.test-core']['status'], 'PASS')
        self.assertEqual(ids['test.IO.File']['status'], 'PASS')
        self.assertEqual(ids['reference.python']['status'], 'PASS')
        self.assertEqual(report['sources']['core/Data/Json.mon'],
                         gate.digest(self.root / 'core/Data/Json.mon'))
        self.assertEqual(report['schema'], 'monad-core-native-gate-v1')

    def test_missing_compiler_is_blocked_not_pass_or_source_only_success(self):
        self.compiler.unlink()
        status, _, ids = self.evaluate()
        self.assertEqual(status, 2)
        self.assertEqual(ids['compiler.available']['status'], 'BLOCKED')
        self.assertEqual(ids['test.IO.File']['status'], 'BLOCKED')
        self.assertEqual(ids['reference.python']['status'], 'PASS')
        self.assertEqual(ids['json.differential']['status'], 'BLOCKED')

    def test_missing_probe_is_blocked_and_cannot_be_optional_skip(self):
        status, _, ids = self.evaluate(probe=False)
        self.assertEqual(status, 2)
        self.assertEqual(ids['json.probe.available']['status'], 'BLOCKED')
        self.assertEqual(ids['json.differential']['status'], 'BLOCKED')

    def test_stale_preexisting_ir_cannot_pass(self):
        eq = self.root / 'core/prelude/Data/Eq.ll'
        ord_ = self.root / 'core/prelude/Data/Ord.ll'
        eq.write_text('%x = fcmp oeq float %a, %b\n')
        ord_.write_text('%x = fcmp ole float %a, %b\n')
        status, _, ids = self.evaluate({'STUB_EMIT_IR': 'no'})
        self.assertEqual(status, 2)
        self.assertEqual(ids['float.eq.ir']['status'], 'BLOCKED')
        self.assertEqual(ids['float.ord.ir']['status'], 'BLOCKED')

    def test_missing_ir_is_blocked_even_when_compiler_returns_zero(self):
        status, _, ids = self.evaluate({'STUB_EMIT_IR': 'no'})
        self.assertEqual(status, 2)
        self.assertEqual(ids['float.eq.ir']['status'], 'BLOCKED')

    def test_bad_ir_is_failure_not_missing_proof(self):
        status, _, ids = self.evaluate({'STUB_BAD_IR': 'yes'})
        self.assertEqual(status, 1)
        self.assertEqual(ids['float.eq.ir']['status'], 'FAIL')
        self.assertIn('unsafe', ids['float.eq.ir']['detail'])

    def test_failed_compiler_check_blocks_dependents_and_records_failure(self):
        status, _, ids = self.evaluate({'STUB_FAIL_SOURCE': 'core/Data/Json.mon'})
        self.assertEqual(status, 1)
        self.assertEqual(ids['check.Data.Json']['status'], 'FAIL')
        self.assertEqual(ids['check.Data.Json']['exit_code'], 6)
        self.assertEqual(ids['test.Data.Json']['status'], 'BLOCKED')
        self.assertEqual(ids['json.differential']['status'], 'BLOCKED')
        self.assertEqual(ids['make.test-core']['status'], 'BLOCKED')

    def test_failure_in_native_test_or_core_suite_marks_failed(self):
        for env, name in (({'STUB_FAIL_TEST': 'core/IO/File.mon'}, 'test.IO.File'),
                          ({'STUB_MAKE_EXIT': '4'}, 'make.test-core')):
            with self.subTest(env=env):
                status, _, ids = self.evaluate(env)
                self.assertEqual(status, 1)
                self.assertEqual(ids[name]['status'], 'FAIL')

    def test_wrong_differential_json_is_fail_not_skip(self):
        status, _, ids = self.evaluate({'STUB_WRONG_JSON': 'yes'})
        self.assertEqual(status, 1)
        self.assertEqual(ids['json.differential']['status'], 'FAIL')

    def test_probe_crash_marks_failure(self):
        status, _, ids = self.evaluate({'STUB_FAIL_PROBE': 'yes'})
        self.assertEqual(status, 1)
        self.assertEqual(ids['json.differential']['status'], 'FAIL')

    def test_provenance_changes_with_source_bytes(self):
        _, before, _ = self.evaluate()
        (self.root / 'core/Data/Json.mon').write_text('changed test source\n')
        _, after, _ = self.evaluate()
        self.assertNotEqual(before['sources']['core/Data/Json.mon'],
                            after['sources']['core/Data/Json.mon'])


if __name__ == '__main__':
    unittest.main(verbosity=2)
