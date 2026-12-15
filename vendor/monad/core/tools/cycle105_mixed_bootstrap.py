#!/usr/bin/env python3
"""Cycle 105 exact Monad-source dependency closure; NOT a compiler or theorem prover.

The manifest is a reproducible source inventory for the actual Monad mixed
β/ζ/π/J/ι conformance entrypoint. A clean manifest is only a prerequisite:
compilation and execution MUST be performed by a real monadc-native driver.
"""
from __future__ import annotations
import argparse
import json
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure

ENTRY = 'Syntax.Agda.Core.Checkers.KernelBootstrapCaseCanaries'
SCHEMA = 'monad-cycle105-linked-iota-bootstrap-v1'
CASES = 14
RULES = ['beta', 'zeta', 'first', 'dependent-second', 'J-refl',
         'function-head', 'certified-constructor-iota']
REQUIRED = {
    ENTRY,
    'Syntax.Agda.Core.Rules.BootstrapCertifiedCases',
    'Syntax.Agda.Core.Checkers.KernelBootstrapCaseReplay',
    'Syntax.Agda.Core.Checkers.KernelBootstrapCaseNormalization',
    'Syntax.Agda.Core.Checkers.KernelNativeIotaReplay',
    'Syntax.Agda.Core.Checkers.KernelLinkedEliminationExamples',
    'Syntax.Agda.Core.Rules.BootstrapHeadMachine',
    'Syntax.Agda.Core.Rules.KernelCaseTyping',
}

def generate(core: Path) -> dict:
    graph = closure(core, ENTRY)
    names = {m['module'] for m in graph['modules']}
    missing = REQUIRED - names
    if missing:
        raise ValueError('trusted source missing: '+', '.join(sorted(missing)))
    return dict(schema=SCHEMA, entry=ENTRY, cases=CASES, rules=RULES,
                module_count=graph['count'], modules=graph['modules'],
                proof_boundary='KernelHasType + KernelConverts + original linked inventory',
                limits=['no reduction under binders','no general induction',
                        'no untyped constructor dispatch','no native acceptance without driver'],
                native_status='UNVERIFIED: actual monadc compiler execution required')

def encode(obj:dict)->bytes:
    return (json.dumps(obj, sort_keys=True, indent=2, ensure_ascii=False)+'\n').encode()

def main(argv=None)->int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core',type=Path,default=Path('core'))
    parser.add_argument('--manifest',type=Path,default=Path('core/bootstrap/cycle105-mixed-head.json'))
    mode=parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--write',action='store_true')
    mode.add_argument('--list',action='store_true')
    args=parser.parse_args(argv)
    try:
        data=generate(args.core)
        blob=encode(data)
        if args.write:
            args.manifest.parent.mkdir(parents=True,exist_ok=True)
            args.manifest.write_bytes(blob)
        elif args.check:
            if not args.manifest.is_file() or args.manifest.read_bytes()!=blob:
                raise ValueError('stale source hashes, order, canary count or dependency closure')
        if args.list:
            for module in data['modules']:
                print(str(args.core/module['path']))
        else:
            print(f"CYCLE105 certified mixed bootstrap: {data['module_count']} modules, {CASES} canaries")
        return 0
    except (OSError,ValueError) as e:
        print('FAIL:',e,file=sys.stderr)
        return 1

if __name__=='__main__':
    raise SystemExit(main())
