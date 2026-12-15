#!/usr/bin/env python3
"""Build a deterministic cumulative overlay from the original and ordered deltas.

No filesystem extraction: final payloads and accepted history are derived from
archive members. The original provides historical fingerprints only.
"""
import argparse
import gzip
import io
import json
from pathlib import Path
import re
import tarfile

import install_release as install


def fingerprint(data, mode):
    return [install.hash_bytes(data), 0o755 if mode & 0o111 else 0o644]


def read_delta(path):
    out = {}
    with tarfile.open(path, 'r:gz') as tar:
        for m in tar:
            if not m.isfile() or not m.name.startswith('quickshell/'):
                raise ValueError(f'non-file or outside delta root: {m.name}')
            name = str(install.safe(m.name[len('quickshell/'):]))
            if name in out or m.size > install.MAX_FILE:
                raise ValueError(f'duplicate or oversized delta member: {name}')
            out[name] = (tar.extractfile(m).read(), m.mode)
    return out


def build(original, deltas, destination):
    versions, payloads = {}, {}
    for delta in deltas:
        for name, (data, mode) in read_delta(delta).items():
            fp = fingerprint(data, mode)
            history = versions.setdefault(name, [])
            if fp not in history:
                history.append(fp)
            payloads[name] = (data, fp[1])
    manifests = []
    for name, (data, _) in payloads.items():
        match = re.fullmatch(r'docs/cycle-(\d+)-manifest\.json', name)
        if match:
            cycle = json.loads(data).get('cycle')
            if not isinstance(cycle, str) or not cycle.isdecimal() or cycle != match.group(1):
                raise ValueError(f'invalid cycle manifest: {name}')
            manifests.append((int(cycle), cycle))
    if not manifests:
        raise ValueError('deltas do not contain a cycle manifest')
    _, latest_cycle = max(manifests)
    with tarfile.open(original, 'r:gz') as tar:
        seen = set()
        for m in tar:
            if not m.name.startswith('quickshell/'):
                continue
            name = m.name[len('quickshell/'):]
            if name not in versions:
                continue
            if not m.isfile() or name in seen or m.size > install.MAX_FILE:
                raise ValueError(f'invalid original member: {name}')
            seen.add(name)
            fp = fingerprint(tar.extractfile(m).read(), m.mode)
            if fp not in versions[name]:
                versions[name].insert(0, fp)
    records = []
    for name, (data, mode) in sorted(payloads.items()):
        final = fingerprint(data, mode)
        records.append({'path': name, 'after': final, 'known': [fp for fp in versions[name] if fp != final]})
    index_name = install.INDEX[len('quickshell/'):]
    if index_name in payloads:
        raise ValueError('index must not be a delta member')
    payloads[index_name] = (json.dumps({'schema': 1, 'cycle': latest_cycle, 'files': records}, indent=2, sort_keys=True).encode() + b'\n', 0o644)
    with destination.open('wb') as raw, gzip.GzipFile(filename='', mode='wb', fileobj=raw, mtime=0) as gz, tarfile.open(fileobj=gz, mode='w', format=tarfile.USTAR_FORMAT) as tar:
        for name, (data, mode) in sorted(payloads.items()):
            member = tarfile.TarInfo('quickshell/' + name)
            member.size, member.mode = len(data), mode
            member.uid = member.gid = member.mtime = 0
            tar.addfile(member, io.BytesIO(data))
    install.read_bundle(destination)
    return len(records)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('original', type=Path)
    parser.add_argument('deltas', type=Path, nargs='+')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    print(f'{build(args.original, args.deltas, args.output)} recoverable files: {args.output}')
