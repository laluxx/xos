#!/usr/bin/env python3
"""Cycle 109: verify the exact pointwise dependent branch closure.

This checks imports, hashes and canary count; it does not compile Monad.
"""
from __future__ import annotations
import argparse,json,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure
ENTRY='Syntax.Agda.Core.Checkers.KernelBranchCongruenceCanaries'
CASES=11
SCHEMA='monad-cycle109-branch-congruence-v1'
REQUIRED={ENTRY,'Syntax.Agda.Core.Rules.KernelCaseTyping',
'Syntax.Agda.Core.Rules.KernelBranchCongruence',
'Syntax.Agda.Core.Checkers.KernelBranchCongruenceChecking',
'Syntax.Agda.Core.Checkers.KernelNeutralCaseConversion',
'Syntax.Agda.Core.Checkers.KernelBidirectional',
'Syntax.Agda.Core.Checkers.KernelDefinitionalChecking'}
def generate(core:Path)->dict:
    graph=closure(core,ENTRY)
    names={p['module'] for p in graph['modules']}
    if REQUIRED-names:raise ValueError('missing original authority: '+str(sorted(REQUIRED-names)))
    return {'schema':SCHEMA,'entry':ENTRY,'cases':CASES,
      'module_count':graph['count'],'modules':graph['modules'],
      'obligations':['canonical constructor inventory from the original signature',
        'same family, scrutinee and motive across both native cases',
        'each branch independently typed at the original dependent branch goal',
        'every branch supplied with typed definitional-conversion evidence',
        'exact source and destination case typings',
        'optional neutral scrutinee change composed only after branch replacement',
        'no missing branches, wrong nominals or exhausted fuel accepted'],
      'native_status':'UNVERIFIED until a real production monadc executes the entrypoint'}
def encode(data):return (json.dumps(data,ensure_ascii=False,sort_keys=True,indent=2)+'\n').encode()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--core',type=Path,default=Path('core'))
    p.add_argument('--manifest',type=Path,default=Path('core/bootstrap/cycle109-branch-congruence.json'))
    mode=p.add_mutually_exclusive_group(required=True)
    mode.add_argument('--write',action='store_true')
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--list',action='store_true')
    args=p.parse_args()
    try:
        data=generate(args.core)
        if args.write:
            args.manifest.parent.mkdir(parents=True,exist_ok=True)
            args.manifest.write_bytes(encode(data))
        elif args.check and (not args.manifest.exists() or args.manifest.read_bytes()!=encode(data)):
            raise ValueError('stale dependency graph, conformance count or source hashes')
        if args.list:
            for entry in data['modules']: print(args.core/entry['path'])
        else:print(f'CYCLE109: {data["module_count"]} acyclic modules, {CASES} conformance cases')
        return 0
    except (OSError,ValueError) as error:
        print('FAIL:',error,file=sys.stderr);return 1
if __name__=='__main__':raise SystemExit(main())
