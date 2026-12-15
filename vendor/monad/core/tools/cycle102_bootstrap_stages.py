#!/usr/bin/env python3
"""Cycle 102: reproducible, source-hashed, *staged* Monad bootstrap closure.

Every entry comes from real .mon import directives. This tool does not compile
Monad or accept a claimed native result. Missing sources, duplicate identities,
cycles, changed bytes and a non-monotone stage ladder all fail closed.

Native compilation belongs to the separate run_cycle102_monadc.sh gate.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from cycle101_bootstrap_closure import closure

# The first stage is deliberately the canonical term syntax, not a duplicate
# "bootstrap AST". Later stages add algorithms and executable canaries.
STAGES = (
    ('syntax', 'Syntax.Agda.Core.Syntax.Term', 0),
    ('equality', 'Syntax.Agda.Core.Checkers.StructuralEquality', 0),
    ('algebra', 'Syntax.Agda.Core.Checkers.KernelBootstrapFoundation', 0),
    ('canaries', 'Syntax.Agda.Core.Checkers.KernelBootstrapFoundationCanaries', 36),
    ('full', 'Syntax.Agda.Core.Checkers.KernelBootstrapCanaries', 24),
)
SCHEMA = 'monad-bootstrap-stages-v1'

def stages(core: Path) -> dict:
    result = []
    previous: set[str] = set()
    for stage, entry, required_cases in STAGES:
        current = closure(core, entry)
        names = {row['module'] for row in current['modules']}
        # The full canary is an INDEPENDENT evolving entrypoint;
        # it does not import the smaller foundational test harness.
        if stage != 'full' and not previous.issubset(names):
            missing = sorted(previous - names)
            raise ValueError(f'{stage}: stage is not cumulative, lost {missing}')
        if previous == names:
            raise ValueError(f'{stage}: stage adds no actual Monad source modules')
        # Dependency-first order and hashes are generated in the Cycle 101
        # closure implementation; do not reimplement module discovery.
        index = {row['module']: i for i, row in enumerate(current['modules'])}
        for row in current['modules']:
            for imported in row['imports']:
                if imported not in index or index[imported] >= index[row['module']]:
                    raise ValueError(f'{stage}: invalid import order for {row["module"]}')
        result.append({
            'stage': stage,
            'entry': entry,
            'required_cases': required_cases,
            'module_count': len(current['modules']),
            'new_modules': sorted(names - previous),
            'independent_entrypoint': stage == 'full',
            'modules': current['modules'],
        })
        previous = names
    return {
        'schema': SCHEMA,
        'stages': result,
        'native_contract': {
            'proof_source': 'Compiled Monad only; never Python models',
            'fail_closed': True,
            'native_gate': 'core/tests/run_cycle102_monadc.sh',
            'stages_are_compilation_requirements_not_agda_parity': True,
        },
    }

def serialized(document: dict) -> bytes:
    return (json.dumps(document, ensure_ascii=False, sort_keys=True, indent=2) + '\n').encode('utf8')

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path('core'))
    parser.add_argument('--manifest', type=Path, default=Path('core/bootstrap/cycle102-stages.json'))
    parser.add_argument('--stage', choices=[stage[0] for stage in STAGES])
    actions = parser.add_mutually_exclusive_group(required=True)
    actions.add_argument('--write', action='store_true')
    actions.add_argument('--check', action='store_true')
    actions.add_argument('--list', action='store_true')
    args = parser.parse_args(argv)
    try:
        actual = stages(args.core)
        output = serialized(actual)
        if args.write:
            args.manifest.parent.mkdir(parents=True, exist_ok=True)
            args.manifest.write_bytes(output)
        elif args.check:
            if args.manifest.read_bytes() != output:
                print('FAIL: Cycle 102 stage manifest stale or source dependencies changed', file=sys.stderr)
                return 1
        elif args.list:
            if not args.stage:
                parser.error('--list requires --stage')
            row = next(s for s in actual['stages'] if s['stage'] == args.stage)
            for mod in row['modules']:
                print((args.core / mod['path']).as_posix())
        if not args.list:
            for row in actual['stages']:
                print(f"{row['stage']}: {row['module_count']} modules, "
                      f"{len(row['new_modules'])} new, {row['required_cases']} conformance cases")
        return 0
    except (OSError, ValueError) as exc:
        print(f'FAIL: {exc}', file=sys.stderr)
        return 1

if __name__ == '__main__':
    raise SystemExit(main())
