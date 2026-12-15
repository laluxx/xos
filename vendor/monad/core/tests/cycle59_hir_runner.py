#!/usr/bin/env python3
"""Cycle 59 CLI: propose, serialize and independently reference-recheck HIR.

Sample:
    python3 -B core/tests/cycle59_hir_runner.py core/tests/fixtures/Cycle59-Good.agda
    python3 -B core/tests/cycle59_hir_runner.py core/tests/fixtures/Cycle59-Rejected.agda

REFERENCE ONLY — not a production kernel checker or theorem certificate.
"""
import argparse
import json
from pathlib import Path
import sys

import scoped_kernel_reference as k
import cycle53_agda_modules_reference as m
import cycle54_agda_scope_graph_reference as g
import cycle56_agda_dependent_modules_reference as d
import cycle58_agda_source_elaboration_reference as s
import cycle59_agda_typed_hir_reference as h
import test_cycle57_agda_module_fusion as fixture


def run(file: Path, output: Path | None = None):
    source=file.read_text(encoding='utf-8')
    graph=g.ScopeGraph(fixture.REG)
    candidate=h.propose(source,graph)
    wire=h.to_json(candidate)
    review=h.review_wire(wire,source,graph)
    if output is not None:output.write_text(wire+'\n',encoding='utf-8')
    return {'status':review.status,'trusted':review.trusted,
            'schema':candidate.schema,'source_sha256':review.source_sha256,
            'registry_sha256':review.registry_sha256,'result_revision':review.result_revision,
            'checked_nodes':review.checked_nodes,'checked_declarations':review.checked_declarations,
            'checked_applications':review.checked_applications,
            'publication':'NOT_AUTHORIZED_BY_REFERENCE_CHECKER',
            'hir_sha256':candidate.digest}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('file',type=Path)
    parser.add_argument('--hir-out',type=Path,default=None)
    args=parser.parse_args()
    try: result=run(args.file,args.hir_out)
    except (h.HIRError,m.ModuleError,d.DependentError,s.SourceError,k.KernelError,
            OSError,UnicodeError,RecursionError,ValueError) as exc:
        result={'status':'REJECTED','trusted':False,'reason':str(exc)}
        print(json.dumps(result,ensure_ascii=False,sort_keys=True));sys.exit(1)
    print(json.dumps(result,ensure_ascii=False,sort_keys=True,indent=2))
