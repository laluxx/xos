#!/usr/bin/env python3
"""Cycle 108 isolated neutral-case conversion closure and native test gate.

This is a source/hash audit, not a Monad interpreter or compiler.
"""
from __future__ import annotations
import argparse, json, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure
ENTRY='Syntax.Agda.Core.Checkers.KernelNeutralCaseConversionCanaries'
SCHEMA='monad-cycle108-neutral-congruence-v1'
CASES=12
REQUIRED={ENTRY,'Syntax.Agda.Core.Rules.KernelNeutralCaseConversion',
'Syntax.Agda.Core.Checkers.KernelNeutralCaseConversion',
'Syntax.Agda.Core.Checkers.KernelNeutralCaseChecking',
'Syntax.Agda.Core.Checkers.KernelDefinitionalChecking',
'Syntax.Agda.Core.Rules.KernelCaseTyping'}
def generate(core:Path)->dict:
    graph=closure(core,ENTRY)
    names={entry['module'] for entry in graph['modules']}
    missing=REQUIRED-names
    if missing: raise ValueError('missing kernel dependency: '+str(sorted(missing)))
    return {'schema':SCHEMA,'entry':ENTRY,'cases':CASES,
            'modules':graph['modules'],'module_count':graph['count'],
            'obligations':['original dependent case motive and inventory',
              'positive neutral witness for BOTH scrutinees',
              'typed original scrutinee conversion at admitted family',
              'typed fibre equality and reclassification of target',
              'same requested type under every outer elimination frame',
              'no failures or fuel exhaustion promoted into certificates'],
            'native_status':'BLOCKED without verified production monadc execution'}
def encode(data):return (json.dumps(data,sort_keys=True,indent=2,ensure_ascii=False)+'\n').encode('utf-8')
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--core',type=Path,default=Path('core'))
    p.add_argument('--manifest',type=Path,default=Path('core/bootstrap/cycle108-neutral-conversion.json'))
    mode=p.add_mutually_exclusive_group(required=True)
    mode.add_argument('--write',action='store_true')
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--list',action='store_true')
    args=p.parse_args()
    try:
        data=generate(args.core);encoded=encode(data)
        if args.write:
            args.manifest.parent.mkdir(parents=True,exist_ok=True)
            args.manifest.write_bytes(encoded)
        elif args.check and (not args.manifest.exists() or args.manifest.read_bytes()!=encoded):
            raise ValueError('stale sources, hashes, closure or conformance count')
        if args.list:
            for entry in data['modules']:print(args.core/entry['path'])
        else:print(f'CYCLE108: {data["module_count"]} acyclic modules, {CASES} canaries')
        return 0
    except (ValueError,OSError) as exc:
        print('FAIL:',exc,file=sys.stderr);return 1
if __name__=='__main__':raise SystemExit(main())
