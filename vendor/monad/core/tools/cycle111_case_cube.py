#!/usr/bin/env python3
"""Cycle 111: hash-pinned, acyclic three-axis dependent-case bootstrap stage.

This audits source dependencies and canary inventory. It does NOT compile,
execute or typecheck the Monad definitions. Those require the native gate.
"""
from __future__ import annotations
import argparse
import json
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure

ENTRY = 'Syntax.Agda.Core.Checkers.KernelCaseCongruenceCubeCanaries'
CASES = 18
SCHEMA = 'monad-cycle111-coherent-case-congruence-v1'
REQUIRED = {
    ENTRY,
    'Syntax.Agda.Core.Rules.KernelCaseCongruenceCube',
    'Syntax.Agda.Core.Checkers.KernelCaseCongruenceCubeChecking',
    'Syntax.Agda.Core.Checkers.KernelMotiveCongruenceChecking',
    'Syntax.Agda.Core.Checkers.KernelBranchCongruenceChecking',
    'Syntax.Agda.Core.Checkers.KernelNeutralCaseConversion',
    'Syntax.Agda.Core.Rules.KernelCaseTyping',
    'Syntax.Agda.Core.Checkers.KernelBidirectional',
    'Syntax.Agda.Core.Syntax.KernelSignature',
}

def generate(core: Path) -> dict:
    graph = closure(core, ENTRY)
    names = {entry['module'] for entry in graph['modules']}
    if REQUIRED - names:
        raise ValueError('missing kernel authority: ' + ', '.join(sorted(REQUIRED - names)))
    source = (core/'Syntax/Agda/Core/Checkers/KernelCaseCongruenceCubeCanaries.mon').read_text()
    ids = sorted(set(re.findall(r'\b111(?:0[1-9]|1[0-8])\b', source)))
    if len(ids) != CASES or ids != [str(i) for i in range(11101, 11119)]:
        raise ValueError(f'incorrect Monad canary inventory: {ids!r}')
    return {
        'schema': SCHEMA,
        'entry': ENTRY,
        'cases': CASES,
        'module_count': graph['count'],
        'modules': graph['modules'],
        'obligations': [
            'validate immutable original family and both raw case judgments',
            'prove the two motives convertible under their original dependent binder',
            'check every method against its original constructor telescope',
            'construct one upper and one lower horizontal case-conversion edge',
            'certify both neutral scrutinee edges positively, never by evaluation failure',
            'prove P(s) judgmentally convertible to Q(t) at a checked universe',
            'retype the final case at the exact caller-requested type',
            'retain both proof routes without claiming proof irrelevance',
            'support fixed scrutinee constructor cases without inventing neutral evidence',
            'reject unsupported programs and fuel exhaustion fail-closed',
        ],
        'native_status': 'BLOCKED without real production monadc compilation and execution',
    }

def encode(data: dict) -> bytes:
    return (json.dumps(data, sort_keys=True, ensure_ascii=False, indent=2)+'\n').encode()

def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path('core'))
    parser.add_argument('--manifest', type=Path,
                        default=Path('core/bootstrap/cycle111-case-cube.json'))
    operation=parser.add_mutually_exclusive_group(required=True)
    operation.add_argument('--write', action='store_true')
    operation.add_argument('--check', action='store_true')
    operation.add_argument('--list', action='store_true')
    opts=parser.parse_args()
    try:
        actual=generate(opts.core)
        if opts.write:
            opts.manifest.parent.mkdir(parents=True, exist_ok=True)
            opts.manifest.write_bytes(encode(actual))
        elif opts.check and (not opts.manifest.exists() or
                             opts.manifest.read_bytes()!=encode(actual)):
            raise ValueError('stale source-hash closure or canary inventory')
        if opts.list:
            for m in actual['modules']:
                print(opts.core / m['path'])
        else:
            print(f'CYCLE111: {actual["module_count"]} acyclic modules, {CASES} canaries')
        return 0
    except (OSError,ValueError) as exc:
        print('FAIL:',exc,file=sys.stderr)
        return 1

if __name__=='__main__':
    raise SystemExit(main())
