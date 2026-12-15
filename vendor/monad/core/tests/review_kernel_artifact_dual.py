#!/usr/bin/env python3
"""Examine canonical artifact with TWO independent Python reference engines.

Exit 0: agreement on reference checking (NOT native theorem admission)
Exit 1: rejection or disagreement
Exit 2: unknown / resource exhaustion
"""
from __future__ import annotations
import argparse
import json
from pathlib import Path
from dual_kernel_reference import compare


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('artifact', type=Path)
    p.add_argument('--second-budget', type=int, default=100000)
    args = p.parse_args()
    try:
        blob = args.artifact.read_bytes()
        result = compare(blob, second_budget=args.second_budget)
    except (OSError, ValueError) as ex:
        print(json.dumps({'status':'ERROR','reason':str(ex)}))
        return 1
    print(json.dumps({'status':result.status, 'first':result.primary,
                      'second':result.secondary, 'sha256':result.digest},
                     sort_keys=True, ensure_ascii=True))
    return 0 if result.status == 'AGREED_REFERENCE_CHECKED' else (
        2 if result.status == 'UNKNOWN' else 1)

if __name__ == '__main__':
    raise SystemExit(main())
