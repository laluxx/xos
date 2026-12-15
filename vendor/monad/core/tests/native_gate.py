#!/usr/bin/env python3
"""Cycle 09: conservative native-Core acceptance with attributable evidence.

Exit 0: all required gates ran and passed.
Exit 1: at least one executed gate failed.
Exit 2: no executed gate failed, but at least one required gate was blocked.

This does NOT implement or emulate the Monad compiler. Simulated harness tests
live in test_cycle09_native_gate.py and never establish native acceptance.
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile
import time
from typing import Any

MODULES = (
    'core/IO.mon',
    'core/prelude/Sequence.mon',
    'core/IO/File.mon',
    'core/prelude/Data/Eq.mon',
    'core/prelude/Data/Ord.mon',
    'core/Data/Json.mon',
)
TEST_MODULES = (
    'core/IO/File.mon',
    'core/prelude/Data/Eq.mon',
    'core/prelude/Data/Ord.mon',
    'core/Data/Json.mon',
)
IR_OUTPUTS = {
    'float.eq.ir': ('core/prelude/Data/Eq.ll', 'oeq'),
    'float.ord.ir': ('core/prelude/Data/Ord.ll', 'ole|olt'),
}
# Inspect comparisons as produced, not LLVM source declarations or comments.
FCMP = re.compile(r'\bfcmp\s+([^\n]+)')
UNSAFE_FLAGS = {'fast', 'nnan', 'ninf', 'nsz', 'arcp', 'contract', 'reassoc', 'afn'}
MAX_CAPTURE = 8192


def digest(path: Path) -> str | None:
    if not path.is_file():
        return None
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(128 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def git_revision(root: Path) -> str | None:
    try:
        p = subprocess.run(['git', '-C', str(root), 'rev-parse', 'HEAD'],
                           stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                           text=True, timeout=5, check=False)
    except (OSError, subprocess.TimeoutExpired):
        return None
    if p.returncode != 0:
        return None
    rev = p.stdout.strip()
    return rev if re.fullmatch(r'[0-9a-fA-F]{40,64}', rev) else None


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat(timespec='seconds')


def tail(s: str) -> str:
    return s[-MAX_CAPTURE:]


def ir_checks(source: str, predicate: str) -> list[str]:
    """Detect requested ordered op AND reject all unsafe fcmp flags.

    LLVM predicates do not have to occur on the first fcmp in a function.
    Other comparisons are permitted; they simply may not be fast-math.
    """
    errors = []
    seen = False
    wanted = re.compile(r'^(?:' + predicate + r')$')
    for row in source.splitlines():
        # Strip LLVM line comments; only count actual instructions.
        row = row.split(';', 1)[0]
        m = FCMP.search(row)
        if not m:
            continue
        operands = m.group(1).strip().split()
        prefix = []
        for tok in operands:
            if tok in UNSAFE_FLAGS:
                prefix.append(tok)
            else:
                break
        if prefix:
            errors.append('unsafe LLVM comparison flags: ' + ', '.join(prefix))
        if len(operands) > len(prefix) and wanted.fullmatch(operands[len(prefix)]):
            seen = True
    if not seen:
        errors.append('ordered Float predicate (' + predicate + ') not present')
    return errors


def split_probe(raw: str | None) -> tuple[list[str] | None, str | None]:
    if not raw or not raw.strip():
        return None, 'MONAD_JSON_PROBE/--json-probe is not configured'
    try:
        parts = shlex.split(raw)
    except ValueError as exc:
        return None, 'invalid probe command: ' + str(exc)
    if not parts:
        return None, 'probe command is empty'
    # Require an explicitly located executable: do not search PATH or eval.
    if not ('/' in parts[0]):
        return None, 'probe must name an executable path, not a PATH command'
    return parts, None


class Gate:
    def __init__(self, root: Path, report: Path, probe: str | None,
                 timeout: float = 120.0):
        self.root = root.resolve()
        self.report = report
        self.probe_raw = probe
        self.timeout = timeout
        self.results: list[dict[str, Any]] = []
        self.by_id: dict[str, str] = {}
        self.started = utc_now()
        self.compiler = self.root / 'build/bin/monad'
        self.make = self.root / 'make'
        self.scratch_home = tempfile.TemporaryDirectory(prefix='monad-cycle09-home-')
        self.env = os.environ.copy()
        self.env['HOME'] = self.scratch_home.name
        self.env['MONAD_CORE'] = str(self.root / 'core')
        self.ir_pre = {}
        for identifier, (relative, _) in IR_OUTPUTS.items():
            file = root / relative
            self.ir_pre[identifier] = file.stat().st_mtime_ns if file.is_file() else None
        self.compilation_started_ns = None

    def record(self, identifier: str, category: str, status: str, detail: str,
               **extra: Any) -> None:
        assert status in {'PASS', 'FAIL', 'BLOCKED'}
        assert identifier not in self.by_id, identifier
        self.by_id[identifier] = status
        item = dict(id=identifier, category=category, status=status, detail=detail)
        item.update(extra)
        self.results.append(item)
        print(f'{status:7s} {identifier}: {detail}', flush=True)

    def ready(self, identifier: str, path: Path, category='prerequisite') -> bool:
        if path.is_file() and os.access(path, os.X_OK):
            self.record(identifier, category, 'PASS', 'executable is present',
                        path=str(path), sha256=digest(path))
            return True
        self.record(identifier, category, 'BLOCKED', 'missing or non-executable', path=str(path))
        return False

    def run(self, identifier: str, category: str, argv: list[str],
            *, env: dict[str, str] | None = None) -> bool:
        start = time.monotonic()
        try:
            run_env = self.env if env is None else {**self.env, **env}
            completed = subprocess.run(argv, cwd=self.root, env=run_env, text=True,
                                       stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                       timeout=self.timeout, check=False)
            elapsed = round(1000 * (time.monotonic() - start))
            good = completed.returncode == 0
            self.record(identifier, category, 'PASS' if good else 'FAIL',
                        'exit code ' + str(completed.returncode),
                        argv=argv, exit_code=completed.returncode, elapsed_ms=elapsed,
                        stdout_tail=tail(completed.stdout), stderr_tail=tail(completed.stderr))
            return good
        except (OSError, subprocess.TimeoutExpired) as exc:
            self.record(identifier, category, 'FAIL', str(exc), argv=argv,
                        elapsed_ms=round(1000 * (time.monotonic() - start)))
            return False

    def blocked(self, identifier: str, category: str, reason: str) -> None:
        self.record(identifier, category, 'BLOCKED', reason)

    def differential(self, argv: list[str]) -> None:
        identifier = 'json.differential'
        try:
            # Never silently skip when the optional unit-test probe is absent.
            sys.path.insert(0, str(self.root / 'core/tests'))
            from test_cycle05_json_probe import build_vectors, assert_probe_matches
            from unittest import TestCase
            vectors = build_vectors()
            requests = [req for req, _ in vectors]
            expected = [outcome for _, outcome in vectors]
            data = ''.join(json.dumps(v, separators=(',', ':')) + '\n'
                           for v in requests)
            start = time.monotonic()
            process = subprocess.run(argv, input=data, cwd=self.root, env=self.env,
                                     text=True,
                                     stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                     timeout=max(self.timeout, 120.0), check=False)
            elapsed = round((time.monotonic() - start) * 1000)
            if process.returncode:
                raise RuntimeError('probe returned ' + str(process.returncode) + ': ' +
                                   tail(process.stderr))
            actual = [json.loads(line) for line in process.stdout.splitlines()]
            assert_probe_matches(TestCase(), requests, expected, actual)
            self.record(identifier, 'native-differential', 'PASS',
                        f'{len(vectors)} JSONL corpus cases matched', argv=argv,
                        cases=len(vectors), elapsed_ms=elapsed,
                        stderr_tail=tail(process.stderr))
        except (OSError, subprocess.TimeoutExpired, RuntimeError, ValueError,
                AssertionError, ImportError) as exc:
            self.record(identifier, 'native-differential', 'FAIL',
                        tail(str(exc)), argv=argv)
        finally:
            try:
                sys.path.remove(str(self.root / 'core/tests'))
            except ValueError:
                pass

    def verify_ir(self, identifier: str, path: str, predicate: str) -> None:
        file = self.root / path
        provenance = dict(path=path, sha256=digest(file),
                          previous_mtime_ns=self.ir_pre[identifier])
        if not file.is_file():
            self.blocked(identifier, 'fresh-ir', 'compiler did not produce ' + path)
            return
        current = file.stat().st_mtime_ns
        provenance['mtime_ns'] = current
        before = self.ir_pre[identifier]
        # Checked-in/stale LLVM .ll can never satisfy an acceptance gate.
        if (before is not None and current <= before) or (
                self.compilation_started_ns is not None and
                current < self.compilation_started_ns - 1_000_000_000):
            self.record(identifier, 'fresh-ir', 'BLOCKED',
                        'LLVM IR was not freshly generated by this invocation',
                        **provenance)
            return
        errors = ir_checks(file.read_text(encoding='utf-8', errors='replace'), predicate)
        self.record(identifier, 'fresh-ir', 'FAIL' if errors else 'PASS',
                    '; '.join(errors) if errors else 'fresh ordered Float fcmp with no unsafe flags',
                    **provenance)

    def execute(self) -> int:
        layout = all((self.root / name).is_file() for name in MODULES)
        if not layout:
            self.record('checkout.layout', 'prerequisite', 'BLOCKED',
                        'Core module files missing; point --root at full repository checkout')
        else:
            self.record('checkout.layout', 'prerequisite', 'PASS', 'Core module layout exists')
        compiler_ok = self.ready('compiler.available', self.compiler) if layout else False
        make_ok = self.ready('make.available', self.make) if layout else False

        checks = {}
        self.compilation_started_ns = time.time_ns()
        for module in MODULES:
            ident = 'check.' + module.removeprefix('core/').removesuffix('.mon').replace('/', '.')
            if compiler_ok:
                checks[module] = self.run(ident, 'native-check',
                                          [str(self.compiler), 'check', module])
            else:
                checks[module] = False
                self.blocked(ident, 'native-check', 'compiler prerequisite unavailable')
        for module in TEST_MODULES:
            ident = 'test.' + module.removeprefix('core/').removesuffix('.mon').replace('/', '.')
            if checks[module]:
                self.run(ident, 'native-test', [str(self.compiler), 'test', module])
            else:
                self.blocked(ident, 'native-test', 'source check did not pass')

        for identifier, (path, predicate) in IR_OUTPUTS.items():
            module = 'core/prelude/Data/Eq.mon' if 'eq' in identifier else 'core/prelude/Data/Ord.mon'
            if checks[module]:
                with tempfile.TemporaryDirectory(prefix='monad-cycle09-ir-') as directory:
                    output = str(Path(directory) / identifier)
                    self.run('emit.' + identifier, 'ir-emission',
                             [str(self.compiler), module, '--emit-ir', '-o', output])
                self.verify_ir(identifier, path, predicate)
            else:
                self.blocked(identifier, 'fresh-ir', 'corresponding source check did not pass')

        if make_ok and compiler_ok and all(checks.values()):
            self.run('make.test-core', 'native-suite', [str(self.make), 'test-core'])
        else:
            self.blocked('make.test-core', 'native-suite', 'make/compiler/source checks unavailable')

        if layout:
            self.run('reference.python', 'source-reference',
                     [sys.executable, '-B', '-m', 'unittest', 'discover',
                      '-s', 'core/tests', '-p', 'test_cycle0[1-8]*.py', '-q'])
        else:
            self.blocked('reference.python', 'source-reference', 'Core layout unavailable')

        probe, error = split_probe(self.probe_raw)
        if error:
            self.blocked('json.probe.available', 'prerequisite', error)
            self.blocked('json.differential', 'native-differential', 'no probe command')
        elif not checks['core/Data/Json.mon']:
            self.blocked('json.probe.available', 'prerequisite',
                         'cannot certify probe against a failed/missing current-source check')
            self.blocked('json.differential', 'native-differential',
                         'current JSON source did not pass checking')
        else:
            # The user must build the probe from current sources. A binary hash
            # does not by itself attest to that lineage; record this limit.
            first = (self.root / probe[0]).resolve() if not Path(probe[0]).is_absolute() else Path(probe[0])
            if not (first.is_file() and os.access(first, os.X_OK)):
                self.blocked('json.probe.available', 'prerequisite',
                             'probe executable missing or not executable')
                self.blocked('json.differential', 'native-differential', 'probe unavailable')
            else:
                self.record('json.probe.available', 'prerequisite', 'PASS',
                            'user-supplied executable (native provenance is external)',
                            command=probe, sha256=digest(first))
                self.differential(probe)

        return self.write_report()

    def write_report(self) -> int:
        status = ('FAIL' if 'FAIL' in self.by_id.values() else
                  'BLOCKED' if 'BLOCKED' in self.by_id.values() else 'PASS')
        report = {
            'schema': 'monad-core-native-gate-v1',
            'cycle': 9,
            'started_utc': self.started,
            'finished_utc': utc_now(),
            'root': str(self.root),
            'git_commit': git_revision(self.root),
            'overall': status,
            'meaning': 'PASS requires every required gate to execute successfully; '
                       'reference checks and external JSON probe do not attest native lineage alone',
            'sources': {p: digest(self.root / p) for p in MODULES},
            'runner_sha256': digest(Path(__file__)),
            'gates': self.results,
            'counts': {s: sum(row['status'] == s for row in self.results)
                       for s in ('PASS', 'FAIL', 'BLOCKED')},
        }
        self.report.parent.mkdir(parents=True, exist_ok=True)
        # Atomic report replacement avoids leaving a partial PASS report on crash.
        name = None
        try:
            with tempfile.NamedTemporaryFile(mode='w', encoding='utf-8',
                                             dir=self.report.parent, prefix='.native-gate-',
                                             delete=False) as stream:
                name = stream.name
                json.dump(report, stream, indent=2, sort_keys=True)
                stream.write('\n')
                stream.flush()
                os.fsync(stream.fileno())
            os.replace(name, self.report)
        finally:
            if name and os.path.exists(name):
                os.unlink(name)
        print(f'Overall: {status}. Evidence: {self.report}', flush=True)
        self.scratch_home.cleanup()
        return {'PASS': 0, 'FAIL': 1, 'BLOCKED': 2}[status]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path,
                        default=Path(__file__).resolve().parents[2],
                        help='real Monad repository root (default: inferred from script)')
    parser.add_argument('--report', type=Path, default=None,
                        help='JSON evidence path (default: ROOT/core/build/cycle09-native-evidence.json)')
    parser.add_argument('--json-probe', default=None,
                        help='user-built current-source JSONL probe command, shell-style argv (no shell)')
    parser.add_argument('--timeout', type=float, default=120.,
                        help='maximum seconds for each compiler or suite command')
    args = parser.parse_args(argv)
    if not (0 < args.timeout <= 3600):
        parser.error('timeout must be in (0, 3600] seconds')
    root = args.root.resolve()
    report = (args.report or (root / 'core/build/cycle09-native-evidence.json')).resolve()
    return Gate(root, report, args.json_probe or os.environ.get('MONAD_JSON_PROBE'),
                args.timeout).execute()


if __name__ == '__main__':
    raise SystemExit(main())
