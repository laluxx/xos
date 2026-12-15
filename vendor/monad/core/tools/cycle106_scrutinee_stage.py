#!/usr/bin/env python3
"""Pinned source closure for Cycle 106 contextual, typed case evaluation.

This is only a source dependency audit; it is not native compilation, and
no successful source audit can be interpreted as a theorem-checker pass.
"""
from __future__ import annotations
import argparse,json,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from cycle101_bootstrap_closure import closure
ENTRY='Syntax.Agda.Core.Checkers.KernelScrutineeExposureCanaries'
SCHEMA='monad-cycle106-scrutinee-exposure-v1'
CASES=12
REQUIRED={
 ENTRY,
 'Syntax.Agda.Core.Checkers.KernelBootstrapCaseNormalization',
 'Syntax.Agda.Core.Checkers.KernelBootstrapCaseReplay',
 'Syntax.Agda.Core.Checkers.KernelCaseScrutineeChecking',
 'Syntax.Agda.Core.Checkers.KernelMixedRetyping',
 'Syntax.Agda.Core.Rules.BootstrapCertifiedCases',
 'Syntax.Agda.Core.Rules.KernelCaseTyping',
 'Syntax.Agda.Core.Checkers.KernelNativeIotaReplay',
 'Syntax.Agda.Core.Checkers.KernelBidirectional',
}
def generate(core:Path)->dict:
    graph=closure(core,ENTRY)
    names={r['module'] for r in graph['modules']}
    missing=REQUIRED-names
    if missing:raise ValueError('missing kernel modules: '+repr(sorted(missing)))
    return dict(schema=SCHEMA,entry=ENTRY,cases=CASES,modules=graph['modules'],
      module_count=graph['count'],
      rules=['scrutinee-context','fibre-conversion','certified-iota','beta'],
      obligations=['source and target cases independently checked',
        'dependent motive formed in original family context',
        'KCFibreInstantiation and exact original-result typing',
        'no synthetic constructor inventory or equality reflection'],
      native_status='BLOCKED until production monadc accepts and executes this closure')
def encode(data):return (json.dumps(data,indent=2,sort_keys=True,ensure_ascii=False)+'\n').encode()
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core',type=Path,default=Path('core'))
    parser.add_argument('--manifest',type=Path,default=Path('core/bootstrap/cycle106-scrutinee.json'))
    modes=parser.add_mutually_exclusive_group(required=True)
    modes.add_argument('--write',action='store_true')
    modes.add_argument('--check',action='store_true')
    modes.add_argument('--list',action='store_true')
    a=parser.parse_args()
    try:
        data=generate(a.core);blob=encode(data)
        if a.write:
            a.manifest.parent.mkdir(parents=True,exist_ok=True);a.manifest.write_bytes(blob)
        if a.check and (not a.manifest.is_file() or a.manifest.read_bytes()!=blob):
            raise ValueError('stale closure, source hashes, order, or canary count')
        if a.list:
            for r in data['modules']: print(str(a.core/r['path']))
        else:print(f"Cycle 106: {data['module_count']} module closure; {CASES} canaries")
        return 0
    except (ValueError,OSError) as err:
        print('FAIL:',err,file=sys.stderr);return 1
if __name__=='__main__':raise SystemExit(main())
