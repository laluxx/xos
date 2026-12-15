"""Summarize Nix's build-time DAG, not the runtime closure or package solver."""
import json
import subprocess
import sys
from collections import deque

from .backend import OUTPUTS, nix_command, selected_manifest
from .config import ROOT


def graph_command(output):
    if output not in OUTPUTS:
        raise ValueError(f'unknown output: {output}')
    return nix_command() + ['derivation', 'show', '--recursive', '--no-update-lock-file',
                            f'path:{ROOT}#{output}-{selected_manifest()["profile"]}']


def summarize(raw):
    # Nix >= 2.33 wraps its derivation map in a version-4 envelope.
    # Fail closed on future versions rather than mistaking metadata for nodes.
    if isinstance(raw, dict) and ('version' in raw or 'derivations' in raw):
        if type(raw.get('version')) is not int or raw['version'] != 4:
            raise ValueError(f'Unsupported Nix derivation graph version: {raw.get("version")!r}')
        raw = raw.get('derivations')
    if not isinstance(raw, dict) or not raw:
        raise ValueError('Nix returned an empty or invalid derivation graph')
    dependencies = {}
    for key, record in raw.items():
        if not isinstance(key, str) or not key.endswith('.drv') or not isinstance(record, dict):
            raise ValueError('Unsupported Nix derivation graph entry')
        inputs = record.get('inputs')
        edges = record.get('inputDrvs', inputs.get('drvs') if isinstance(inputs, dict) else None)
        if not isinstance(edges, dict):
            raise ValueError(f'Unsupported Nix derivation schema for {key}')
        # Newer derivation formats may omit the /nix/store prefix.
        resolved = set()
        for name in edges:
            if name in raw:
                resolved.add(name)
            elif '/nix/store/' + name in raw:
                resolved.add('/nix/store/' + name)
            elif name.removeprefix('/nix/store/') in raw:
                resolved.add(name.removeprefix('/nix/store/'))
            else:
                raise ValueError(f'Incomplete Nix graph: {name}')
        dependencies[key] = resolved
    reverse = {key: set() for key in dependencies}
    for key, edges in dependencies.items():
        for edge in edges:
            reverse[edge].add(key)
    remaining = {key: len(edges) for key, edges in dependencies.items()}
    ready = deque(sorted(key for key, count in remaining.items() if count == 0))
    depth = {key: 1 for key in ready}
    visited = 0
    while ready:
        key = ready.popleft()
        visited += 1
        for consumer in sorted(reverse[key]):
            depth[consumer] = max(depth.get(consumer, 1), depth[key] + 1)
            remaining[consumer] -= 1
            if not remaining[consumer]:
                ready.append(consumer)
    if visited != len(dependencies):
        raise ValueError('Cyclic Nix derivation graph')
    return {'schema': 1, 'kind': 'build-time-derivations', 'derivations': visited,
            'edges': sum(map(len, dependencies.values())), 'max_depth': max(depth.values()),
            'roots': sorted(key for key in reverse if not reverse[key]),
            'nodes': {key: {'inputs': sorted(dependencies[key]), 'dependents': len(reverse[key]), 'depth': depth[key]}
                      for key in sorted(dependencies)}}


def explain(graph, query):
    nodes = graph['nodes']
    matches = [query] if query in nodes else sorted(key for key in nodes if query in key.rsplit('/', 1)[-1])
    if not matches:
        raise ValueError(f'Unknown derivation: {query}')
    if len(matches) != 1:
        raise ValueError(f'Ambiguous derivation: {query}; use an exact store path')
    target = matches[0]
    queue = deque((root, [root]) for root in graph['roots'])
    seen = set()
    while queue:
        key, path = queue.popleft()
        if key == target:
            return {'schema': 1, 'kind': 'build-dependency-explanation',
                    'target': target, 'path': path, 'edges': len(path) - 1}
        if key in seen:
            continue
        seen.add(key)
        queue.extend((child, path + [child]) for child in nodes[key]['inputs'] if child not in seen)
    raise ValueError(f'Derivation is not reachable from an output: {query}')


def report(output, as_json=False, query=None):
    result = subprocess.run(graph_command(output), stdout=subprocess.PIPE, text=True, timeout=600)
    if result.returncode:
        return result.returncode
    data = summarize(json.loads(result.stdout))
    if query is not None:
        data = explain(data, query)
    data.update(output=output, profile=selected_manifest()['profile'])
    if as_json:
        print(json.dumps(data, indent=2))
    elif query is not None:
        from .process import safe_text
        print(f'XOS / BUILD DEPENDENCY · {data["profile"]}/{output}')
        for key in data['path']:
            print('  → ' + safe_text(key))
    else:
        from .ui import status_line
        print(f'XOS / BUILD DAG · {data["profile"]}/{output}')
        status_line('OK', f'{data["derivations"]:,} derivations', f'{data["edges"]:,} edges · {data["max_depth"]} levels (not time)')
        print('  Shared prerequisites (top 10; includes cached/build-only nodes)')
        for key, node in sorted(data['nodes'].items(), key=lambda item: (-item[1]['dependents'], item[0]))[:10]:
            from .process import safe_text
            print(f'  ├─ {node["dependents"]:5} consumers · {safe_text(key.rsplit("/", 1)[-1])}')
    return 0
