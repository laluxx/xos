"""Cycle 60: transport Cycle 59 typed HIR to the separate C++ checker.

This is intentionally a packaging boundary, not an independent elaborator.
The native reviewer must treat BOTH this signature and HIR as untrusted input;
validation does not authenticate compiler state or produce theorem evidence.
"""
from __future__ import annotations
import argparse
import json
from pathlib import Path
import cycle54_agda_scope_graph_reference as graphref
import cycle59_agda_typed_hir_reference as hir
import test_cycle57_agda_module_fusion as fixtures

SCHEMA = 'monad.agda.native-review.cycle60.v1'

def bundle(source: str, graph: graphref.ScopeGraph) -> dict:
    unit = hir.propose(source, graph)
    registry = []
    for module in sorted(graph.registry.modules, key=lambda m: m.path):
        registry.append({
            'path': module.path,
            'parameters': [{'name': name, 'typ': hir._expr_to_wire(typ)}
                           for name, typ in module.parameters],
            'exports': [{'origin': e.identity, 'kind': e.kind,
                         'typ': hir._expr_to_wire(e.typ) if e.typ is not None else None,
                         'body': hir._expr_to_wire(e.body) if e.body is not None else None}
                        for e in module.exports],
        })
    return {'schema': SCHEMA, 'hir': json.loads(hir.to_json(unit)), 'registry': registry}

def save_bundle(source: str, graph: graphref.ScopeGraph, path: Path) -> None:
    payload = bundle(source, graph)
    path.write_text(json.dumps(payload, ensure_ascii=False, sort_keys=True,
                               separators=(',', ':'), allow_nan=False) + '\n', encoding='utf-8')

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--application', action='store_true', help='use registered lexical A and x binders')
    args = p.parse_args()
    if args.application:
        from test_cycle59_agda_typed_hir import applied_graph
        graph = applied_graph()
    else:
        graph = graphref.ScopeGraph(fixtures.REG)
    save_bundle(args.source.read_text(encoding='utf-8'), graph, args.output)
