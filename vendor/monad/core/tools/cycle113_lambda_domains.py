#!/usr/bin/env python3
"""Audit imports and authored converted lambda canary inventory; does not execute Monad."""
from __future__ import annotations
import argparse
from pathlib import Path
import re
import sys
from cycle101_bootstrap_closure import closure

ENTRY = 'Syntax.Agda.Core.Checkers.KernelConvertedLambdaCanaries'
CASES = 14

def audit(core: Path) -> dict:
    path = core/'Syntax/Agda/Core/Checkers/KernelConvertedLambdaCanaries.mon'
    ids = re.findall(r'Lambda(?:EqualityOf|CheckOf|MotiveOf) (113\d\d)', path.read_text())
    if len(ids) != CASES or len(set(ids)) != CASES:
        raise ValueError('expected fourteen distinct Cycle 113 canaries')
    graph = closure(core, ENTRY)
    required = {'Syntax.Agda.Core.Rules.KernelDefinitionalEquality',
                'Syntax.Agda.Core.Checkers.KernelBidirectional',
                'Syntax.Agda.Core.Checkers.KernelDefinitionalChecking',
                'Syntax.Agda.Core.Rules.KernelPiContextTransport',
                'Syntax.Agda.Core.Checkers.KernelPiContextTransportChecking',
                'Syntax.Agda.Core.Checkers.KernelMotiveCongruenceChecking'}
    if required - {m['module'] for m in graph['modules']}:
        raise ValueError('missing original kernel/map/formation dependencies')
    return graph

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--list', action='store_true')
    args = parser.parse_args()
    try:
        graph = audit(args.core)
    except (OSError, ValueError) as error:
        print(f'BLOCKED: {error}', file=sys.stderr)
        return 2
    if args.list:
        for module in graph['modules']:
            print(args.core/module['path'])
    else:
        print(f'CYCLE113: {graph["count"]} acyclic modules; {CASES} authored canaries; native UNVERIFIED')
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
