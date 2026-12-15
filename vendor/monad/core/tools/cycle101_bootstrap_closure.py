#!/usr/bin/env python3
"""Deterministic, actual-import bootstrap-closure and native blocker audit.

Does NOT compile Monad, interpret terms, or claim source-level proof checking.
The generated file is a snapshot of the exact *file content* and dependency
order needed to compile the Cycle 101 canaries. It fails on missing imports,
duplicated module identities, or cycles in the module-dependency graph.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

ENTRY = "Syntax.Agda.Core.Checkers.KernelBootstrapCanaries"
IMPORT = re.compile(r"^\s*import\s+([A-Za-z][\w.]*)\s*$", re.M)
MODULE = re.compile(r"^module\s+([A-Za-z][\w.]*)\b(?=\s*(?:where\b|\[|$))", re.M)

def digest(blob: bytes) -> str:
    return hashlib.sha256(blob).hexdigest()

def discover(core: Path) -> tuple[dict[str, Path], dict[str, list[str]], list[str]]:
    files: dict[str, Path] = {}
    imports: dict[str, list[str]] = {}
    duplicates: list[str] = []
    for file in sorted(core.rglob('*.mon')):
        # Match core_runner's source inventory. Emacs lock symlinks and
        # other hidden editor state are not shipped Monad modules.
        if any(part.startswith('.') for part in file.relative_to(core).parts):
            continue
        if "tests" in file.relative_to(core).parts:
            continue  # standalone programs can each legitimately declare Main
        # Source is an untrusted artifact; detect ambiguous module declarations.
        source = file.read_text('utf-8')
        names = MODULE.findall(source)
        if not names:
            continue  # executable fixtures may be standalone, not modules
        if len(names) != 1:
            duplicates.append(f"multiple module declarations: {file}")
            continue
        name = names[0]
        if name in files:
            duplicates.append(f"duplicate module {name}: {files[name]}, {file}")
            continue
        files[name] = file
        imports[name] = sorted(set(IMPORT.findall(source)))
    return files, imports, duplicates

def closure(core: Path, entry: str = ENTRY) -> dict:
    core = core.resolve()
    files, imports, duplicate_errors = discover(core)
    if duplicate_errors:
        raise ValueError('; '.join(duplicate_errors))
    ordered: list[str] = []
    active: list[str] = []
    complete: set[str] = set()
    missing: dict[str, list[str]] = {}
    depth: dict[str, int] = {}
    def visit(name: str, parent: str | None = None) -> None:
        if name not in files:
            missing.setdefault(name, [])
            if parent and parent not in missing[name]:
                missing[name].append(parent)
            return
        if name in active:
            idx = active.index(name)
            raise ValueError("module import cycle: " + " -> ".join(active[idx:] + [name]))
        if name in complete:
            return
        active.append(name)
        for imported in imports[name]:
            visit(imported, name)
        active.pop()
        complete.add(name)
        ordered.append(name)
    visit(entry)
    if missing:
        explain = "; ".join(f"{name} imported by {','.join(sorted(users))}" for name, users in sorted(missing.items()))
        raise ValueError("unresolved bootstrap imports: " + explain)
    # All paths are relative to core/, so the manifest is machine independent.
    entries = []
    for name in ordered:
        path = files[name]
        relative = path.relative_to(core).as_posix()
        entries.append({"module": name, "path": relative,
                        "sha256": digest(path.read_bytes()),
                        "imports": imports[name]})
    content = {"schema": "monad-bootstrap-closure-v1", "entry": entry,
               "count": len(entries), "modules": entries,
               "requirements": ["compiler accepts every module source",
                                "compiled bootstrap-result evaluates",
                                "all positive and negative cases match their expected phase",
                                "stage-2 compiler uses its own admitted worklist"]}
    return content

def bytes_for(data: dict) -> bytes:
    return (json.dumps(data, indent=2, sort_keys=True, ensure_ascii=False) + '\n').encode('utf-8')

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path('core'))
    parser.add_argument('--entry', default=ENTRY)
    parser.add_argument('--manifest', type=Path,
                        default=Path('core/bootstrap/cycle101-closure.json'))
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--write', action='store_true')
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--list', action='store_true')
    args = parser.parse_args(argv)
    try:
        current = closure(args.core, args.entry)
        expected = bytes_for(current)
        if args.write:
            args.manifest.parent.mkdir(parents=True, exist_ok=True)
            args.manifest.write_bytes(expected)
        elif args.check:
            if args.manifest.read_bytes() != expected:
                print('FAIL: bootstrap dependency closure or source digests changed; refresh manifest after review', file=sys.stderr)
                return 1
        elif args.list:
            for mod in current['modules']:
                print(str(args.core / mod['path']))
        if not args.list:
            print(f"BOOTSTRAP CLOSURE: {current['count']} real Monad modules; entry={args.entry}")
        return 0
    except (OSError, ValueError) as err:
        print(f"FAIL: {err}", file=sys.stderr)
        return 1

if __name__ == '__main__':
    raise SystemExit(main())
