#!/usr/bin/env python3
"""Cycle 21 reference recheck CLI; never grants trusted theorem authority.

Exit: 0 REFERENCE_CHECKED, 1 REJECTED, 2 UNKNOWN / I/O inaccessible.
The CLI does not install declarations or write a privileged certificate.
"""
from __future__ import annotations
import argparse
import json
from pathlib import Path
from kernel_artifact_reference import MAX_BYTES, Review, review


def main() -> int:
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('artifact',type=Path)
    args=ap.parse_args()
    try:
        if args.artifact.stat().st_size > MAX_BYTES:
            verdict=Review('REJECTED','artifact exceeds byte limit')
        else:
            verdict=review(args.artifact.read_bytes())
    except OSError as ex:
        verdict=Review('UNKNOWN',f'could not read source: {ex}')
    print(json.dumps({'status':verdict.status,'reason':verdict.reason,
                      'sha256':verdict.digest},sort_keys=True,ensure_ascii=True))
    return {'REFERENCE_CHECKED':0,'REJECTED':1,'UNKNOWN':2}[verdict.status]

if __name__=='__main__':raise SystemExit(main())
