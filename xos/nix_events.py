"""Best-effort Nix internal-json display adapter; raw child bytes remain authoritative.

Activity identifiers are local to a Nix process. A stop removes an activity,
not proof of a successful derivation; only the outer process reports success.
"""
import json
import time
from pathlib import PurePosixPath


class NixEvents:
    def __init__(self, clock=time.monotonic):
        self.active = {}
        self.totals = {}
        self.clock = clock
        self.started = {}
        self.completed = []

    def _timing(self, ident, state):
        start, name = self.started[ident]
        return {'derivation': name, 'wall_seconds': round(self.clock() - start, 6), 'state': state}

    def timings(self):
        return self.completed + [self._timing(ident, 'open') for ident in self.started]

    def feed(self, line):
        if not line.startswith('@nix '):
            return line
        try:
            event = json.loads(line[5:])
            if not isinstance(event, dict):
                return line
            action, ident = event.get('action'), event.get('id')
            kind, fields = event.get('type'), event.get('fields', [])
            if not isinstance(fields, list):
                return line
            if action == 'msg':
                message = event.get('msg')
                if not isinstance(message, str):
                    return line
                return {0: 'error: ', 1: 'warning: '}.get(event.get('level'), '') + message
            if type(ident) is not int:
                return line
            if action == 'start':
                text = event.get('text', '')
                if not isinstance(text, str):
                    return line
                self.active[ident] = [kind, text, fields, '']
                if kind == 105 and fields and isinstance(fields[0], str):
                    self.started.setdefault(ident, (self.clock(), fields[0]))
                return text or None
            if action == 'stop':
                if ident in self.started:
                    self.completed.append(self._timing(ident, 'stopped'))
                    self.started.pop(ident)
                self.active.pop(ident, None)
                self.totals.pop(ident, None)
                return None
            if action == 'result':
                entry = self.active.get(ident)
                if kind in (101, 104, 107) and fields and isinstance(fields[0], str):
                    if entry is not None:
                        entry[3] = fields[0]
                    return fields[0]
                if kind == 105 and entry is not None and len(fields) >= 2 and all(type(v) is int and v >= 0 for v in fields[:2]):
                    self.totals[ident] = tuple(fields[:2])
                return None
        except (ValueError, TypeError, KeyError):
            return line
        return None

    def summary(self):
        parts = []
        for ident, (done, expected) in self.totals.items():
            kind = self.active.get(ident, [None])[0]
            if kind in (103, 104):
                parts.append(f'{done}/{expected} {"built" if kind == 104 else "copied"}')
        active = sum(entry[0] == 105 for entry in self.active.values())
        if active:
            parts.append(f'{active} building')
        return ' · '.join(parts)

    def rows(self):
        rows = []
        for kind, text, fields, phase in self.active.values():
            if kind not in (100, 105, 108, 111):
                continue
            name = text
            if fields and isinstance(fields[0], str) and fields[0].startswith('/nix/store/'):
                name = PurePosixPath(fields[0]).name.split('-', 1)[-1]
            rows.append(f'{name} {phase}'.strip())
        return rows
