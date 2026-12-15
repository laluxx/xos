"""Cycle 61: launch-time owned signature + HIR-only session protocol.

The bootstrap is selected by the *launcher*, never transmitted by untrusted
compiler-source requests. This is a standalone integration harness, not monadc.
"""
from __future__ import annotations
import argparse
from copy import deepcopy
import json
from pathlib import Path
import cycle60_native_hir_bridge as c60

BOOTSTRAP = 'monad.agda.session-bootstrap.cycle61.v1'
PROTOCOL = 'monad.agda.session.cycle61.v1'

def canonical(data: dict) -> str:
    return json.dumps(data, ensure_ascii=False, allow_nan=False,
                      sort_keys=True, separators=(',', ':'))

def bootstrap(bundle: dict) -> dict:
    if set(bundle) != {'schema', 'hir', 'registry'} or bundle['schema'] != c60.SCHEMA:
        raise ValueError('expected Cycle 60 bundle')
    return {'schema': BOOTSTRAP, 'registry': bundle['registry']}

def review(bundle: dict, revision: int = 0) -> dict:
    if set(bundle) != {'schema', 'hir', 'registry'} or bundle['schema'] != c60.SCHEMA:
        raise ValueError('expected Cycle 60 bundle')
    return submit(revision, deepcopy(bundle['hir']))

def inspect() -> dict:
    return {'schema': PROTOCOL, 'op': 'inspect'}

def submit(revision: int, hir: dict | None = None, declarations: list | None = None) -> dict:
    if type(revision) is not int or not 0 <= revision <= 100000:
        raise ValueError('revision must be a nonnegative integer')
    return {'schema': PROTOCOL, 'op': 'submit', 'expected_revision': revision,
            'hir': hir, 'declarations': [] if declarations is None else declarations}

def declaration(owner: str, origin: str, typ: dict, body: dict) -> dict:
    return {'owner': owner, 'origin': origin, 'typ': typ, 'body': body}

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cycle60_bundle', type=Path)
    p.add_argument('bootstrap_output', type=Path)
    p.add_argument('requests_output', type=Path)
    args=p.parse_args()
    b=json.loads(args.cycle60_bundle.read_text(encoding='utf-8'))
    args.bootstrap_output.write_text(canonical(bootstrap(b))+'\n',encoding='utf-8')
    args.requests_output.write_text(canonical(inspect())+'\n'+canonical(review(b))+'\n',encoding='utf-8')
