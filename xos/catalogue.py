"""Read-only package discovery over verified Monad-emitted profile manifests."""
import json
from .config import ROOT
from .monad import locked_declarations
from .profiles import validate_profiles
from .package_plan import display_text
from .ui import status_line


def catalogue(query, selected, exact=False, root=ROOT):
    if not isinstance(query, str) or not query.strip():
        raise ValueError('package query must not be empty')
    lock, artifacts = locked_declarations(root)
    document = validate_profiles(json.loads(artifacts['profiles.json']))
    profiles = document['profiles']
    selected = document['default'] if selected is None else selected
    if selected not in {p['id'] for p in profiles}:
        raise ValueError(f'unknown profile: {selected}')
    index = {}
    for profile in profiles:
        for package in profile['manifest']['packages']:
            index.setdefault(package['nix'], {})[profile['id']] = package['role']
    rows = []
    terms = query.casefold().split()
    for name, roles in sorted(index.items()):
        haystack = ' '.join([name, *roles.values()]).casefold()
        if (name != query if exact else query != '*' and not all(term in haystack for term in terms)):
            continue
        rows.append({'nix': name, 'profiles': sorted(roles), 'roles': dict(sorted(roles.items())),
                     'selected': selected in roles})
    if exact and not rows:
        raise ValueError(f'package not declared: {display_text(query)}')
    return {'schema': 1, 'kind': 'declared-package-catalogue', 'resolved': False,
            'profile': selected, 'query': query, 'profiles_sha256': lock['profiles_sha256'],
            'packages': rows, 'host_changes': []}


def report(query, selected, exact, as_json):
    data = catalogue(query, selected, exact)
    if as_json:
        print(json.dumps(data, indent=2))
    else:
        selected = data['profile']
        print(f'XOS / PACKAGE CATALOGUE · {selected} · {len(data["packages"])} match(es)')
        for item in data['packages']:
            roles = item['roles']; role = roles.get(selected, next(iter(roles.values())))
            status_line('OK' if item['selected'] else 'INFO', item['nix'],
                        f'{display_text(role)} · {", ".join(item["profiles"])}')
        print('  Declared roots only; not installed packages or a resolved dependency closure.')
    return 0
