#!/usr/bin/env python3
"""Cycle 58 executable reference demo over the frozen Cycle 57 fixture registry.

NOT a production Agda frontend, HIR compiler, or trusted type checker.
Exit 0 on a checked reference transaction, nonzero on rejection.
"""
import argparse
import json
from pathlib import Path
import sys

import cycle54_agda_scope_graph_reference as g
import cycle58_agda_source_elaboration_reference as e
import test_cycle57_agda_module_fusion as frozen_fixture


def run(path: Path):
    source=path.read_text(encoding='utf-8')
    base=g.ScopeGraph(frozen_fixture.REG)
    checked=e.elaborate(source,base)
    e.recheck(checked,source,base)
    payload={'status':'REFERENCE_ELABORATED',
             'trusted':False,'admission':'independent-kernel-required',
             'source_sha256':checked.source_digest,
             'registry_sha256':checked.registry_digest,
             'original_revision':checked.original_revision,
             'new_revision':checked.graph.revision,
             'events':[{'kind':ev.kind,'owner':ev.owner,'line':ev.span.line}
                       for ev in checked.events],
             'requests':[{'tag':r.tag,'origin':r.origin,'owner':r.owner,
                          'line':r.span.line,'admission':r.admission}
                         for r in checked.requests]}
    return payload

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path,help='bounded Unicode Agda source fixture')
    args=parser.parse_args()
    try:
        payload=run(args.source)
    except (e.SourceError, e.m.ModuleError, e.k.KernelError, UnicodeError, OSError) as exc:
        print(json.dumps({'status':'REJECTED','reason':str(exc)},ensure_ascii=False))
        sys.exit(1)
    print(json.dumps(payload,ensure_ascii=False,sort_keys=True,indent=2))
