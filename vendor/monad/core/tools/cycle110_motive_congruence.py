#!/usr/bin/env python3
"""Cycle 110: independent, hash-pinned Monad motive-congruence bootstrap stage.

This script proves the local dependency graph is closed and acyclic, and
compares the exact bytes of every imported source. It NEVER substitutes for
compilation, derivation checking, or execution of the Monad implementation.
"""
from __future__ import annotations
import argparse
import json
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure

ENTRY = 'Syntax.Agda.Core.Checkers.KernelMotiveCongruenceCanaries'
CASES = 13
SCHEMA = 'monad-cycle110-motive-congruence-v1'
REQUIRED = {
    ENTRY,
    'Syntax.Agda.Core.Rules.KernelCaseTyping',
    'Syntax.Agda.Core.Rules.KernelMotiveCongruence',
    'Syntax.Agda.Core.Checkers.KernelMotiveCongruenceChecking',
    'Syntax.Agda.Core.Checkers.KernelBranchCongruenceChecking',
    'Syntax.Agda.Core.Checkers.KernelDefinitionalChecking',
    'Syntax.Agda.Core.Checkers.KernelBidirectional',
    'Syntax.Agda.Core.Syntax.KernelSignature',
}

def generate(core: Path) -> dict:
    graph = closure(core, ENTRY)
    names = {m['module'] for m in graph['modules']}
    missing = REQUIRED - names
    if missing:
        raise ValueError('missing authority modules: ' + ', '.join(sorted(missing)))
    cases_source = (core/'Syntax/Agda/Core/Checkers/KernelMotiveCongruenceCanaries.mon').read_text()
    found = sorted(set(__import__('re').findall(r'\b110(?:0\d|1[0-3])\b', cases_source)))
    if len(found) != CASES:
        raise ValueError(f'expected exactly {CASES} distinct source case IDs, got {len(found)}')
    return {
        'schema': SCHEMA,
        'entry': ENTRY,
        'cases': CASES,
        'module_count': graph['count'],
        'modules': graph['modules'],
        'obligations': [
            'admit both native cases from the one original KernelSignature',
            'the nominal family and exact scrutinee must coincide',
            'original constructor inventory and branch IDs are immutable',
            'construct definitional equality of motives in the family-extended context',
            'typecheck each original method at both dependent branch goals',
            'construct typed conversion of each pair of branch goals',
            'instantiate motive equality at a checked family scrutinee',
            'convert the destination case back to the original result fibre',
            'compose independently checked method replacement by KCTransitive',
            'never interpret exhausted fuel or failed reduction as equality',
        ],
        'native_status': 'BLOCKED unless production monadc compiles and executes source',
    }

def encode(data: dict) -> bytes:
    return (json.dumps(data, sort_keys=True, ensure_ascii=False, indent=2)+'\n').encode()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path('core'))
    parser.add_argument('--manifest', type=Path,
                        default=Path('core/bootstrap/cycle110-motive-congruence.json'))
    option = parser.add_mutually_exclusive_group(required=True)
    option.add_argument('--write', action='store_true')
    option.add_argument('--check', action='store_true')
    option.add_argument('--list', action='store_true')
    opts = parser.parse_args()
    try:
        result = generate(opts.core)
        if opts.write:
            opts.manifest.parent.mkdir(parents=True, exist_ok=True)
            opts.manifest.write_bytes(encode(result))
        elif opts.check and (not opts.manifest.exists() or
                             opts.manifest.read_bytes() != encode(result)):
            raise ValueError('dependency closure, case count or hashes changed')
        if opts.list:
            for item in result['modules']:
                print(opts.core/item['path'])
        else:
            print(f'CYCLE110: {result["module_count"]} acyclic modules, {CASES} conformance cases')
        return 0
    except (OSError, ValueError) as exc:
        print('FAIL:', exc, file=sys.stderr)
        return 1

if __name__ == '__main__':
    raise SystemExit(main())
