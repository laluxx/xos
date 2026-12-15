#!/usr/bin/env python3
"""Bounded Cycle 52 reference pipeline. Exit 0 is NOT native proof success.

Exit 0: reference-evaluated/published; 1: rejected/disagreement;
Exit 2: unknown/blocked. Reports are machine-readable but untrusted.
"""
from __future__ import annotations
import argparse
import json
from pathlib import Path
from cycle52_convergence_reference import run


def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('request',type=Path)
    parser.add_argument('--budget',type=int,default=100000)
    args=parser.parse_args()
    try:
        request=args.request.read_bytes()
    except OSError as exc:
        print(json.dumps({'status':'REJECTED','phase':'input','detail':str(exc)}))
        return 1
    result=run(request,budget=args.budget)
    import hashlib
    print(json.dumps({'status':result.status,'phase':result.phase,'detail':result.detail,
                      'revision':result.revision,
                      'artifact_sha256':[hashlib.sha256(b).hexdigest() for b in result.artifacts],
                      'native_kernel_certified':False},sort_keys=True,ensure_ascii=True))
    if result.status in ('REFERENCE_EVALUATED','REFERENCE_PUBLISHED'):
        return 0
    return 2 if result.status=='UNKNOWN' else 1

if __name__=='__main__':
    raise SystemExit(main())
