#!/usr/bin/env python3
"""Cycle 107 source-closure audit: certified neutral cases.

A clean dependency manifest is NOT evidence of native Monad execution.
Only a production monadc driver can issue the native acceptance receipt.
"""
from __future__ import annotations
import argparse, json, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure
ENTRY='Syntax.Agda.Core.Checkers.KernelNeutralCaseCanaries'
SCHEMA='monad-cycle107-certified-neutral-cases-v1'
CASES=13
REQUIRED={ENTRY,'Syntax.Agda.Core.Rules.KernelNeutralCaseHead',
          'Syntax.Agda.Core.Checkers.KernelNeutralCaseChecking',
          'Syntax.Agda.Core.Checkers.KernelBootstrapCaseNormalization',
          'Syntax.Agda.Core.Rules.BootstrapCertifiedCases',
          'Syntax.Agda.Core.Rules.KernelCaseTyping',
          'Syntax.Agda.Core.Checkers.KernelBidirectional'}
def generate(core:Path)->dict:
    graph=closure(core,ENTRY)
    names={item['module'] for item in graph['modules']}
    missing=REQUIRED-names
    if missing: raise ValueError('missing kernel authority: '+repr(sorted(missing)))
    return dict(schema=SCHEMA,entry=ENTRY,cases=CASES,modules=graph['modules'],
                module_count=graph['count'],
                obligations=['genuine variable-headed scrutinee witness',
                 'source and all branches checked against immutable KernelSignature',
                 'no Globals or visible constructors classified syntactically neutral',
                 'unsupported, ill-typed and exhausted reductions cannot become normal',
                 'complete term carries original KernelHasType via MixedHeadNormal'],
                 native_status='BLOCKED without production monadc compiler and evaluator')
def encode(obj):return (json.dumps(obj,indent=2,sort_keys=True,ensure_ascii=False)+'\n').encode()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--core',type=Path,default=Path('core'))
    p.add_argument('--manifest',type=Path,default=Path('core/bootstrap/cycle107-neutral-cases.json'))
    mode=p.add_mutually_exclusive_group(required=True)
    mode.add_argument('--write',action='store_true')
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--list',action='store_true')
    args=p.parse_args()
    try:
        data=generate(args.core);payload=encode(data)
        if args.write:
            args.manifest.parent.mkdir(parents=True,exist_ok=True)
            args.manifest.write_bytes(payload)
        elif args.check and (not args.manifest.is_file() or args.manifest.read_bytes()!=payload):
            raise ValueError('stale source closure, source hashes, or case count')
        if args.list:
            for m in data['modules']:print(str(args.core/m['path']))
        else:print(f'CYCLE107: {data["module_count"]} Monad modules, {CASES} source conformance cases')
        return 0
    except (ValueError,OSError) as e:
        print('FAIL:',e,file=sys.stderr);return 1
if __name__=='__main__':raise SystemExit(main())
