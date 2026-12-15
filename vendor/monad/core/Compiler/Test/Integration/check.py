#!/usr/bin/env python3
"""A source-distribution-aware compiler validation entry point.

The inventory is intentionally a path/declaration check, not a Monad parser.
Native checking and Boolean evaluation are separate, explicitly configured
host processes. A successful Python reference test can never satisfy either
native obligation. The runner does not guess the host compiler's CLI.
"""
from __future__ import annotations

import argparse
from collections import deque
from dataclasses import dataclass
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys
from typing import Iterable


IMPORT = re.compile(r'^\s*import\s+([\w.]+)', re.MULTILINE)
MODULE = re.compile(r'^\s*module\s+([\w.]+)\s*(?:where\b|\[)', re.MULTILINE)
LAW = re.compile(r'^([\w?\-]+)\s*:\s*Bool[ \t]*$', re.MULTILINE)

FOCUSED = (
    'Compiler.Driver.OptimizedRuntime',
    'Compiler.Driver.StrengthRuntime',
    'Compiler.Driver.UsageRuntime',
    'Compiler.Driver.KernelOptimized',
    'Compiler.Test.ClosureCycle03',
    'Compiler.Test.FirstOrderCycle04',
    'Compiler.Test.BVICycle06',
    'Compiler.Test.DataCycle07',
    'Compiler.Test.KernelFrontend',
    'Compiler.Test.KernelRepresentation',
    *(f'Compiler.Test.OptimizeCycle{cycle}' for cycle in range(22, 35)),
    'Compiler.Test.IntegrationCycle35',
)
UMBRELLA = ('Compiler.Driver.Pipeline', 'Compiler.Test.Integration.Umbrella')


@dataclass(frozen=True)
class Source:
    path: Path
    imports: tuple[str, ...]
    declared: str | None
    laws: tuple[str, ...]


@dataclass(frozen=True)
class Closure:
    root: str
    modules: tuple[str, ...]
    missing: dict[str, tuple[str, ...]]
    external: dict[str, tuple[str, ...]]
    declarations: dict[str, str | None]


class Inventory:
    """Resolve nominal module paths; first configured source root wins.

    External dependencies without a supplied source file are reported, not
    treated as missing internal modules: they can be provided by the host.
    If supplied, their own imports are traversed too.
    """

    def __init__(self, roots: Iterable[Path]):
        self.roots = tuple(dict.fromkeys(root.resolve() for root in roots))
        self.cache: dict[str, Source | None] = {}

    def load(self, name: str) -> Source | None:
        if name not in self.cache:
            relative = Path(*name.split('.')).with_suffix('.mon')
            path = next((root / relative for root in self.roots
                         if (root / relative).is_file()), None)
            if path is None:
                self.cache[name] = None
            else:
                text = path.read_text(encoding='utf-8')
                declaration = MODULE.search(text)
                self.cache[name] = Source(
                    path, tuple(dict.fromkeys(IMPORT.findall(text))),
                    declaration.group(1) if declaration else None,
                    tuple(dict.fromkeys(LAW.findall(text))),
                )
        return self.cache[name]

    def compiler_modules(self) -> tuple[str, ...]:
        return tuple(sorted({'.'.join(path.relative_to(root).with_suffix('').parts)
                             for root in self.roots
                             for path in (root / 'Compiler').rglob('*.mon')}))

    def closure(self, root: str) -> Closure:
        # Breadth-first traversal gives one shortest dependency chain per
        # absent module, even when the import graph has cycles or diamonds.
        pending = deque([(root, (root,))])
        seen: set[str] = set()
        found: list[str] = []
        missing: dict[str, tuple[str, ...]] = {}
        external: dict[str, tuple[str, ...]] = {}
        mismatched: dict[str, str | None] = {}
        while pending:
            name, chain = pending.popleft()
            if name in seen:
                continue
            seen.add(name)
            source = self.load(name)
            if source is None:
                target = missing if name.startswith('Compiler.') or name == root else external
                target[name] = chain
                continue
            found.append(name)
            if source.declared != name:
                mismatched[name] = source.declared
            pending.extend((dep, chain + (dep,)) for dep in source.imports)
        return Closure(root, tuple(found), missing, external, mismatched)

    def missing_internal(self) -> dict[str, list[str]]:
        result: dict[str, list[str]] = {}
        for name in self.compiler_modules():
            source = self.load(name)
            if source is None:
                continue
            for dep in source.imports:
                if dep.startswith('Compiler.') and self.load(dep) is None:
                    result.setdefault(dep, []).append(name)
        return dict(sorted(result.items()))


def run_command(argv: list[str], cwd: Path, timeout: float) -> dict:
    """Capture exact command and output; never invoke a shell implicitly."""
    try:
        proc = subprocess.run(argv, cwd=cwd, capture_output=True, text=True,
                              timeout=timeout, check=False, errors='replace')
    except (OSError, subprocess.TimeoutExpired) as error:
        return {'status': 'FAIL', 'argv': argv, 'error': str(error)}
    return {'status': 'PASS' if proc.returncode == 0 else 'FAIL',
            'argv': argv, 'returncode': proc.returncode,
            'stdout': proc.stdout, 'stderr': proc.stderr}


def host_arguments(template: str, *, root: Path, module: str,
                   file: Path, assertion: str = '') -> list[str]:
    # Split before substitution so paths with spaces remain one argument.
    return [token.format(root=str(root), module=module, file=str(file),
                         assertion=assertion) for token in shlex.split(template)]


def evaluate_law(template: str, root: Path, module: str, file: Path,
                 law: str, timeout: float) -> dict:
    result = run_command(host_arguments(template, root=root, module=module,
                                        file=file, assertion=law), root, timeout)
    # The adapter contract is exact: stdout must be a single True token.
    # Exit status alone cannot certify an evaluated Boolean declaration.
    if result['status'] == 'PASS' and result['stdout'].strip() != 'True':
        result['status'] = 'FAIL'
        result['error'] = 'expected the exact Boolean result True'
    return result


def print_status(status: str, label: str, detail: str = '') -> None:
    print(f'{status:7} {label}' + (f'  — {detail}' if detail else ''), flush=True)


def check(args: argparse.Namespace) -> int:
    root = args.root.resolve()
    inventory = Inventory([root, *args.source_root])
    if not (root / 'Compiler').is_dir():
        print_status('FAIL', 'source root', f'{root}/Compiler is absent')
        return 1
    roots = tuple(dict.fromkeys(args.module or FOCUSED + (UMBRELLA if args.umbrella else ())))
    report: dict = {'source_roots': [str(p) for p in inventory.roots],
                    'missing_internal': inventory.missing_internal(),
                    'roots': {}, 'references': {}, 'native': {}, 'laws': {}}
    print(f'Compiler validation · {len(inventory.compiler_modules())} module paths')
    print(f'Whole-tree missing internal modules: {len(report["missing_internal"])}')
    failure = False
    for module in roots:
        closure = inventory.closure(module)
        ready = not closure.missing and not closure.declarations
        report['roots'][module] = {'status': 'PASS' if ready else 'BLOCKED',
                                   'modules': list(closure.modules),
                                   'missing': closure.missing,
                                   'external_unresolved': closure.external,
                                   'declaration_mismatches': closure.declarations}
        print_status('PASS' if ready else 'BLOCKED', f'paths {module}',
                     f'{len(closure.modules)} files; {len(closure.missing)} missing internal; '
                     f'{len(closure.external)} external unresolved')
        if not ready:
            failure = True
            for chain in closure.missing.values():
                print('        ' + ' → '.join(chain))
            for path, declared in closure.declarations.items():
                print(f'        {path} declares {declared!r}')
    if args.strict_tree and report['missing_internal']:
        failure = True
        print_status('FAIL', 'whole-tree dependency closure')

    if not args.no_reference:
        # Explicit inventory; a missing historical suite cannot silently
        # reduce the number of tests executed. Do not inherit Python -O.
        for cycle in range(22, 36):
            path = root / 'Compiler' / 'Test' / 'Reference' / f'optimize_cycle{cycle}.py'
            if not path.is_file():
                result = {'status': 'FAIL', 'error': f'absent suite: {path}'}
            else:
                result = run_command([sys.executable, '-E', '-B', str(path)], path.parent, args.timeout)
            report['references'][str(cycle)] = result
            print_status(result['status'], f'reference cycle {cycle}')
            failure |= result['status'] != 'PASS'

    # Separate native host checking from actual evaluation of canaries.
    # Missing native adapters are a blocker, not a passing test.
    for module in roots:
        source = inventory.load(module)
        if report['roots'][module]['status'] != 'PASS' or source is None:
            result = {'status': 'BLOCKED', 'error': 'source dependency closure incomplete'}
        elif not args.check_command:
            result = {'status': 'BLOCKED', 'error': 'no native type-check adapter configured'}
        else:
            result = run_command(host_arguments(args.check_command, root=root, module=module,
                                                file=source.path), root, args.timeout)
        report['native'][module] = result
        print_status(result['status'], f'native check {module}')
        if result['status'] == 'FAIL' or (args.require_native and result['status'] != 'PASS'):
            failure = True
        if source is None or not module.startswith('Compiler.Test.'):
            continue
        # Focused regression modules expose nullary Bool laws expected True.
        # Inventory simple one-line signatures, not arbitrary syntax.
        for law in source.laws:
            if result['status'] != 'PASS' or not args.eval_command:
                observation = {'status': 'BLOCKED', 'error': 'native check/evaluator unavailable'}
            else:
                observation = evaluate_law(args.eval_command, root, module, source.path,
                                           law, args.timeout)
            report['laws'][f'{module}.{law}'] = observation
            if observation['status'] != 'BLOCKED':
                print_status(observation['status'], f'law {module}.{law}')
            if observation['status'] == 'FAIL' or (args.require_native and observation['status'] != 'PASS'):
                failure = True
    report['summary'] = {kind: {status: sum(value['status'] == status for value in report[kind].values())
                                for status in ('PASS', 'FAIL', 'BLOCKED')}
                         for kind in ('roots', 'references', 'native', 'laws')}
    report['exit_code'] = int(failure)
    print(json.dumps(report['summary'], indent=2))
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    return int(failure)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path.cwd(), help='directory containing Compiler/')
    parser.add_argument('--source-root', type=Path, action='append', default=[], help='additional module root')
    parser.add_argument('--module', action='append', help='override focused root list (repeatable)')
    parser.add_argument('--umbrella', action='store_true', help='include aggregate driver and dispatch tests')
    parser.add_argument('--strict-tree', action='store_true', help='fail on any missing internal import')
    parser.add_argument('--no-reference', action='store_true')
    parser.add_argument('--check-command', help='host type-check argv template: {root}, {module}, {file}')
    parser.add_argument('--eval-command', help='host Boolean argv template: additionally {assertion}; print True')
    parser.add_argument('--require-native', action='store_true', help='fail if any native check or law is blocked')
    parser.add_argument('--timeout', type=float, default=120, help='seconds per host or reference command')
    parser.add_argument('--json', type=Path, help='write detailed machine-readable results')
    args = parser.parse_args()
    if args.timeout <= 0:
        parser.error('--timeout must be positive')
    if args.require_native and (not args.check_command or not args.eval_command):
        parser.error('--require-native requires both --check-command and --eval-command')
    if args.eval_command and not args.check_command:
        parser.error('--eval-command requires --check-command')
    for option in ('check_command', 'eval_command'):
        template = getattr(args, option)
        if template:
            try:
                expanded = host_arguments(template, root=args.root, module='Example',
                                          file=Path('Example.mon'), assertion='example?')
                if not expanded or not ({'{module}', '{file}'} & set(re.findall(r'\{\w+\}', template))):
                    parser.error(f'--{option.replace("_", "-")} must name a module or file placeholder')
                if option == 'eval_command' and '{assertion}' not in template:
                    parser.error('--eval-command must include {assertion}')
            except (ValueError, KeyError) as error:
                parser.error(f'invalid command template: {error}')
    return check(args)


if __name__ == '__main__':
    raise SystemExit(main())
