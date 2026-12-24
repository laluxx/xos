#!/usr/bin/env python3
"""Read-only installation preflight; not a QML parser or native loader."""
import argparse
import json
from pathlib import Path
import re
import sys

import cycle_delta as delta

ROOT = Path(__file__).resolve().parents[1]
INVENTORY = 'docs/release-stack.json'
IMPORT = re.compile(r'^[ \t]*(?:\.import|import)\s+"([^"\n]+)"', re.M)
LOADER = re.compile(r'^[ \t]*source:\s*(?:Qt\.resolvedUrl\(\s*)?"([^"\n]+\.qml)"', re.M)
EXPORT = re.compile(r'^(?:singleton\s+|internal\s+)?([A-Z]\w*)\s+(?:\d+\.\d+\s+)?(\S+\.qml)$')


def active_sources(root):
    return sorted(p for p in root.rglob('*') if p.suffix in ('.qml', '.js')
                  and 'caelestia' not in p.relative_to(root).parts
                  and not any(part.startswith('.') for part in p.relative_to(root).parts)
                  and p.is_file())


def audit(root, inventory, strict=False):
    errors, drift = [], []
    seen = set()
    for entry in inventory['files']:
        name = entry['path']
        if name in seen:
            errors.append(f'duplicate inventory path: {name}')
            continue
        seen.add(name)
        try:
            path = delta.checked_path(root, name)
        except ValueError as exc:
            errors.append(str(exc))
            continue
        if not path.is_file():
            errors.append(f'missing Cycle {entry["introduced"]} file: {name}')
        elif delta.digest(path) != entry['sha256'] or delta.mode(path) != entry['mode']:
            drift.append(f'local content/mode differs: {name}')
    retired = inventory.get('retired', [])
    if not isinstance(retired, list):
        errors.append('retired inventory must be a list')
        retired = []
    for entry in retired:
        if not isinstance(entry, dict) or not isinstance(entry.get('path'), str):
            errors.append('invalid retired inventory entry')
            continue
        name = entry['path']
        if name in seen:
            errors.append(f'duplicate inventory path: {name}')
            continue
        seen.add(name)
        if not isinstance(entry.get('reason'), str) or not entry['reason'].strip():
            errors.append(f'retired inventory path needs a reason: {name}')
        try:
            path = delta.checked_path(root, name)
        except ValueError as exc:
            errors.append(str(exc))
            continue
        if path.exists():
            errors.append(f'retired inventory path is present: {name}')
    for source in active_sources(root):
        text = source.read_text(encoding='utf-8')
        for match in list(IMPORT.finditer(text)) + list(LOADER.finditer(text)):
            target = match.group(1)
            if target.startswith(('qrc:', 'qs:', ':/')):
                continue  # virtual paths are checked by the native engine
            path = source.parent / target
            if not path.exists():
                line = text.count('\n', 0, match.start()) + 1
                errors.append(f'{source.relative_to(root)}:{line}: missing local {"source" if match.re is LOADER else "import"} {target}')
    # Existing root qmldir is a tooling export list, not the authority for
    # Quickshell's generated per-directory modules. Validate its own targets.
    descriptor = root / 'qmldir'
    if not descriptor.is_file():
        errors.append('missing root qmldir')
    else:
        exports = set()
        for line, raw in enumerate(descriptor.read_text().splitlines(), 1):
            match = EXPORT.fullmatch(raw.strip())
            if not match:
                continue
            name, target = match.groups()
            if name in exports:
                errors.append(f'qmldir:{line}: duplicate export {name}')
            exports.add(name)
            if not (root / target).is_file():
                errors.append(f'qmldir:{line}: {name} points to missing {target}')
    if strict:
        errors.extend(drift)
    return errors, drift


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--strict', action='store_true', help='also reject local content or mode changes')
    args = parser.parse_args()
    try:
        inventory = json.loads((args.root / INVENTORY).read_text())
        errors, drift = audit(args.root, inventory, args.strict)
        retired = inventory.get('retired', [])
        retired_count = len(retired) if isinstance(retired, list) else 0
        for issue in errors:
            print(f'FAIL  {issue}', file=sys.stderr)
        if not args.strict:
            for issue in drift:
                print(f'WARN  {issue}')
        print(f'Configuration root: {args.root.resolve()}')
        if errors:
            print(f'Fix inventory preflight failures before starting or reloading the shell. See docs/CYCLE-{inventory["cycle"]}.md.', file=sys.stderr)
        print(f'QML preflight: {len(inventory["files"]) + retired_count} cumulative paths; {len(errors)} errors; {len(drift)} local changes')
        return bool(errors)
    except (OSError, ValueError, KeyError) as exc:
        print(f'FAIL  {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
