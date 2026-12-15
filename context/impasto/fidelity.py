#!/usr/bin/env python3
"""Read-only Impasto session evidence; never loads or activates a configuration."""
from __future__ import annotations

import argparse
from collections import defaultdict
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile

ROOTS = ('hypr', 'emacs', 'quickshell', 'kitty', 'fish', 'ghostty', 'fuzzel',
         'gtk-3.0', 'gtk-4.0', 'qt6ct', 'btop', 'cava', 'mpv', 'yazi')
EXT = {'.lua', '.fnl', '.el', '.qml', '.js', '.mjs', '.conf', '.fish', '.sh',
       '.py', '.toml', '.ini', '.css', '.svg', '.png', '.jpg', '.jpeg', '.webp',
       '.json', '.org', '.md', '.frag', '.vert', '.service', '.desktop', '.rasi'}
EXCLUDED = re.compile(r'(^\.|cache|history|credential|secret|token|password|authinfo|cookie|session|recentf|^eln|^elpa$|^straight$|^var$|^auto-save|^backups?$)', re.I)
KEYS = ('C-x j', 'C-x s', 'C-x C-r', 'C-x k', 'C-h M-f', 'C-h C-l', 'C-h t',
        'C-c c', 'C-c f', 'C-c r', 'C-c p', 'C-c n', 'C-c i', 'C-M-<tab>', 'M-n', 'M-p')
LIBRARIES = ('witness', 'kaolin-themes', 'doom-modeline', 'consult', 'vertico',
             'corfu', 'orderless', 'marginalia', 'embark', 'magit', 'ewm')
FUNCTIONS = ('laluxx/global-search', 'laluxx/global-file-search', 'consult-recent-file',
             'consult-buffer', 'witness-jump', 'witness-set')
FLAGS = ('locked', 'mouse', 'release', 'repeat', 'repeating', 'non_consuming',
         'has_description', 'catch_all', 'long_press', 'submap_universal', 'transparent',
         'ignore_mods', 'multi_key', 'bypass', 'dont_inhibit', 'longPress',
         'auto_consuming', 'allow_input_capture')
MAX_FILE = 4 * 1024 * 1024
MAX_REPORT = 16 * 1024 * 1024
MAX_FILES = 12000


def digest(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def file_inventory(root: Path) -> dict:
    """Allowlisted source fingerprints, no contents or nested symlink targets."""
    results = {}
    for component in ROOTS:
        base = root / component
        if not base.is_dir():
            results[component] = {'available': False, 'files': {}, 'skipped': 0}
            continue
        files = {}
        skipped = 0
        for folder, dirs, names in os.walk(base.resolve(), followlinks=False):
            here = Path(folder)
            dirs[:] = sorted(d for d in dirs if not EXCLUDED.search(d) and not (here / d).is_symlink())
            for name in sorted(names):
                path = here / name
                if EXCLUDED.search(name) or (path.suffix.lower() not in EXT and name not in ('Makefile', 'qmldir', 'config')):
                    continue
                if len(files) >= MAX_FILES:
                    raise ValueError(f'{component}: inventory limit exceeded')
                meta = path.lstat()
                if not stat.S_ISREG(meta.st_mode) or meta.st_size > MAX_FILE:
                    skipped += 1
                    continue
                # O_NOFOLLOW prevents a symlink substitution at the final path.
                fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
                with os.fdopen(fd, 'rb') as stream:
                    opened = os.fstat(stream.fileno())
                    if not stat.S_ISREG(opened.st_mode):
                        skipped += 1
                        continue
                    data = stream.read(MAX_FILE + 1)
                    after = os.fstat(stream.fileno())
                if (len(data) > MAX_FILE or opened.st_size != len(data)
                        or opened.st_mtime_ns != after.st_mtime_ns):
                    raise ValueError(f'{component}: source changed while reading')
                files[path.relative_to(base.resolve()).as_posix()] = {
                    'sha256': digest(data), 'executable': bool(opened.st_mode & 0o111)}
        results[component] = {'available': True, 'files': files, 'skipped': skipped}
    return results


def string(value, label):
    if not isinstance(value, str) or len(value) > 65536:
        raise ValueError(f'invalid {label}')
    return value


def opaque_dispatcher(dispatcher):
    return dispatcher in ('__lua','lua') or dispatcher.startswith('HL.Dispatcher(')


def normalise_binds(rows, home):
    if not isinstance(rows, list) or not rows or len(rows) > 20000:
        raise ValueError('missing or invalid live bind array')
    result = []
    for row in rows:
        if not isinstance(row, dict):
            raise ValueError('invalid bind entry')
        key = string(row.get('key'), 'key')
        modmask = row.get('modmask')
        keycode = row.get('keycode')
        if type(modmask) is not int or modmask < 0 or type(keycode) is not int:
            raise ValueError('invalid bind modifier mask or keycode')
        submap = string(row.get('submap'), 'submap')
        dispatcher = string(row.get('dispatcher'), 'dispatcher')
        if not dispatcher:
            raise ValueError('missing dispatcher')
        arg = string(row.get('arg'), 'arg')
        flags = {}
        if any(isinstance(v,bool) and k not in FLAGS for k,v in row.items()):
            raise ValueError('Unknown boolean flag in live Hyprland IPC')
        for name in FLAGS:
            if name in row:
                if type(row[name]) is not bool and not (name == 'submap_universal' and isinstance(row[name],str)):
                    raise ValueError(f'invalid bind flag {name}')
                flags[name] = row[name]
        # Lua references are process-local identifiers, not portable action IDs.
        if re.fullmatch(r'function: 0x[0-9a-fA-F]+',dispatcher): dispatcher='__lua'
        opaque = opaque_dispatcher(dispatcher)
        # Replace this user's home only; never expose argument/description text.
        normalized = re.sub(re.escape(home) + r'(?=/|[\s\"\']|$)', '<HOME>', arg) if home != '/' else arg
        result.append({'key': key, 'keycode': keycode, 'modmask': modmask,
                       'submap': submap, 'dispatcher': dispatcher, 'flags': flags,
                       'opaque': opaque, 'arg_sha256': None if opaque else digest(normalized.encode())})
    return result


def run(argv, environment=None):
    process = subprocess.run(argv, capture_output=True, timeout=12, check=False, env=environment)
    if process.returncode:
        raise ValueError(f'{Path(argv[0]).name} exit {process.returncode}')
    if len(process.stdout) > MAX_REPORT:
        raise ValueError('probe output too large')
    return process.stdout.decode('utf-8', errors='strict')


def hyprland(home, environment=None):
    if not (os.environ if environment is None else environment).get('HYPRLAND_INSTANCE_SIGNATURE'):
        raise ValueError('no current Hyprland instance in this terminal')
    rows = normalise_binds(json.loads(run(['hyprctl', '-j', 'binds'],environment)), home)
    errors = run(['hyprctl', 'configerrors'],environment).strip()
    return {'available': True, 'binds': rows,
            'config_clean': errors.lower() in ('', 'ok', 'no errors', 'no errors.', 'no config errors', 'no config errors.')}


def lisp_strings(values):
    return ' '.join(json.dumps(value) for value in values)


def emacs_expression():
    return r'''(progn (require 'json)
      (let* ((frame (catch 'found (dolist (f (frame-list))
                      (when (display-graphic-p f) (throw 'found f))) nil))
             (keys (make-hash-table :test 'equal))
             (libs (make-hash-table :test 'equal))
             (funcs (make-hash-table :test 'equal))
             (faces (make-hash-table :test 'equal))
             (report (make-hash-table :test 'equal)))
        (dolist (k '(%s))
          (let ((v (lookup-key (current-global-map) (kbd k))))
            (puthash k (cond ((null v) "unbound") ((symbolp v) (symbol-name v))
                             ((integerp v) "incomplete") (t "opaque")) keys)))
        (dolist (lib '(%s)) (puthash lib (if (locate-library lib) t :false) libs))
        (dolist (fn '(%s)) (puthash fn (if (fboundp (intern fn)) t :false) funcs))
        (when frame
          (dolist (attribute '(:family :height :weight :foreground :background))
            (puthash (symbol-name attribute) (format "%%s" (face-attribute 'default attribute frame t)) faces)))
        (puthash "version" emacs-version report)
        (puthash "graphical_frame" (if frame t :false) report)
        (puthash "init_loaded" (if (and after-init-time user-init-file (not (bound-and-true-p init-file-had-error))) t :false) report)
        (puthash "themes" (vconcat (mapcar #'symbol-name custom-enabled-themes)) report)
        (puthash "global_keys" keys report)
        (puthash "libraries" libs report)
        (puthash "functions" funcs report)
        (puthash "faces" faces report)
        (base64-encode-string (encode-coding-string (json-serialize report) 'utf-8) t)))''' % (
            lisp_strings(KEYS), lisp_strings(LIBRARIES), lisp_strings(FUNCTIONS))


def emacs(socket=None, environment=None, probe_frame=False):
    import base64
    argv = ['emacsclient', '--alternate-editor=/bin/false']
    if socket:
        argv.extend(['--socket-name', socket])
    if probe_frame:
        import uuid
        identity=uuid.uuid4().hex
        parameters='((name . "XOS reference probe") (xos-reference-id . "'+identity+'") (width . 100) (height . 35))'
        cleanup='(dolist (f (frame-list)) (when (equal (frame-parameter f (quote xos-reference-id)) "'+identity+'") (delete-frame f t)))'
        try:
            run(argv+['--create-frame','--no-wait','--frame-parameters',parameters],environment)
            raw=json.loads(run(argv+['--eval',emacs_expression()],environment))
        finally:
            run(argv+['--eval',cleanup],environment)
    else:
        raw=json.loads(run(argv+['--eval',emacs_expression()],environment))
    data = json.loads(base64.b64decode(raw, validate=True).decode('utf-8'))
    if not isinstance(data, dict):
        raise ValueError('invalid editor probe')
    return {'available': True, **data}


def unavailable(error):
    # Error details may contain private paths or command output; never export them.
    return {'available': False, 'error_type': type(error).__name__}


def capture(root, socket=None, source_only=False, environment=None):
    data = {'schema': 1, 'kind': 'impasto-fidelity', 'sources': file_inventory(root)}
    if source_only:
        return data
    for name, fn in [('hyprland', lambda: hyprland(str(Path.home()),environment)),
                     ('emacs', lambda: emacs(socket,environment))]:
        try:
            data[name] = fn()
        except (OSError, ValueError, UnicodeError, subprocess.SubprocessError) as error:
            data[name] = unavailable(error)
    return data


def source_diff(before, after):
    result = {}
    for root in ROOTS:
        left = before.get(root, {})
        right = after.get(root, {})
        a, b = left.get('files', {}), right.get('files', {})
        result[root] = {'reference_available': left.get('available', False),
                        'candidate_available': right.get('available', False),
                        'reference_count': len(a), 'candidate_count': len(b),
                        'missing': sorted(a.keys() - b.keys()), 'extra': sorted(b.keys() - a.keys()),
                        'changed': sorted(k for k in a.keys() & b.keys() if a[k] != b[k]),
                        'reference_skipped': left.get('skipped', 0), 'candidate_skipped': right.get('skipped', 0)}
    return result


def grouped(rows):
    groups = defaultdict(list)
    for row in rows:
        identity = (row['modmask'], row['key'], row['keycode'], row['submap'])
        groups[identity].append({k: row[k] for k in ('dispatcher', 'flags', 'opaque', 'arg_sha256')})
    return groups


def bind_diff(before, after):
    a, b = grouped(before), grouped(after)
    def display(identity):
        return dict(zip(('modmask', 'key', 'keycode', 'submap'), identity))
    return {'reference_count': len(before), 'candidate_count': len(after),
            'missing': [display(k) for k in sorted(a.keys() - b.keys())],
            'extra': [display(k) for k in sorted(b.keys() - a.keys())],
            'changed': [display(k) for k in sorted(a.keys() & b.keys()) if a[k] != b[k]],
            'opaque': [display(k) for k in sorted(a.keys() & b.keys())
                       if any(r['opaque'] for r in a[k] + b[k])]}


def validate_snapshot(data):
    if not isinstance(data, dict) or type(data.get('schema')) is not int or data['schema'] != 1 or data.get('kind') != 'impasto-fidelity':
        raise ValueError('unsupported snapshot')
    sources = data.get('sources')
    if not isinstance(sources, dict) or set(sources) != set(ROOTS):
        raise ValueError('invalid source inventory')
    for component in sources.values():
        if (not isinstance(component, dict) or type(component.get('available')) is not bool
                or type(component.get('skipped')) is not int or component['skipped'] < 0
                or not isinstance(component.get('files'), dict)):
            raise ValueError('invalid source component')
        for path, entry in component['files'].items():
            if (not isinstance(path, str) or Path(path).is_absolute() or '..' in Path(path).parts
                    or not isinstance(entry, dict) or not re.fullmatch('[0-9a-f]{64}', entry.get('sha256', ''))
                    or type(entry.get('executable')) is not bool):
                raise ValueError('invalid source record')
    for name in ('hyprland', 'emacs'):
        live = data.get(name, {'available': False})
        if not isinstance(live, dict) or type(live.get('available')) is not bool:
            raise ValueError('invalid live snapshot')
        if not live['available']:
            continue
        if name == 'hyprland':
            if type(live.get('config_clean')) is not bool or not isinstance(live.get('binds'), list) or not live['binds']:
                raise ValueError('invalid live Hyprland snapshot')
            for row in live['binds']:
                if (not isinstance(row, dict) or type(row.get('modmask')) is not int or row['modmask'] < 0
                        or type(row.get('keycode')) is not int or not isinstance(row.get('key'), str)
                        or not isinstance(row.get('submap'), str) or not isinstance(row.get('dispatcher'), str)
                        or type(row.get('opaque')) is not bool or not isinstance(row.get('flags'), dict)
                        or any(k not in FLAGS or (type(v) is not bool and not (k == 'submap_universal' and isinstance(v,str))) for k, v in row['flags'].items())
                        or row['opaque'] != opaque_dispatcher(row['dispatcher'])):
                    raise ValueError('invalid registered bind')
                if row['opaque']:
                    if row.get('arg_sha256') is not None:
                        raise ValueError('opaque action must not have a hash')
                elif not isinstance(row.get('arg_sha256'), str) or not re.fullmatch('[0-9a-f]{64}', row['arg_sha256']):
                    raise ValueError('invalid action fingerprint')
        else:
            for field in ('graphical_frame', 'init_loaded'):
                if type(live.get(field)) is not bool:
                    raise ValueError('invalid editor state')
            if not isinstance(live.get('version'), str) or not isinstance(live.get('themes'), list) or any(not isinstance(t, str) for t in live['themes']):
                raise ValueError('invalid editor metadata')
            for field, names, expected_type in [('global_keys', KEYS, str), ('libraries', LIBRARIES, bool),
                                                  ('functions', FUNCTIONS, bool)]:
                values = live.get(field)
                if not isinstance(values, dict) or set(values) != set(names) or any(type(v) is not expected_type for v in values.values()):
                    raise ValueError('incomplete editor evidence')
            faces = live.get('faces')
            if not isinstance(faces, dict) or any(not isinstance(v, str) for v in faces.values()) or (live['graphical_frame'] and set(faces) != {':family', ':height', ':weight', ':foreground', ':background'}):
                raise ValueError('invalid editor faces')


def compare(reference, candidate):
    for data in (reference, candidate):
        validate_snapshot(data)
    report = {'schema': 1, 'kind': 'impasto-comparison',
              'source_differences': source_diff(reference['sources'], candidate['sources']),
              'full_behavior_verified': False, 'observed_parity': False, 'blockers': []}
    for name in ('hyprland', 'emacs'):
        if not all(d.get(name, {}).get('available') is True for d in (reference, candidate)):
            report['blockers'].append(f'{name} live evidence unavailable')
            continue
        a, b = reference[name], candidate[name]
        if name == 'hyprland':
            report['binds'] = bind_diff(a['binds'], b['binds'])
            if not a.get('config_clean') or not b.get('config_clean'):
                report['blockers'].append('Hyprland configuration errors or unknown status')
            if any(report['binds'][k] for k in ('missing', 'extra', 'changed')):
                report['blockers'].append('Hyprland registrations differ')
        else:
            report['editor_differences'] = {}
            for key in ('global_keys', 'libraries', 'functions', 'faces'):
                diff = {k: {'reference': a[key].get(k), 'candidate': b[key].get(k)}
                        for k in sorted(a[key].keys() | b[key].keys()) if a[key].get(k) != b[key].get(k)}
                if diff:
                    report['editor_differences'][key] = diff
            if a.get('themes') != b.get('themes'):
                report['editor_differences']['themes'] = {'reference': a.get('themes'), 'candidate': b.get('themes')}
            if not all(x.get('graphical_frame') is True and x.get('init_loaded') is True for x in (a, b)):
                report['blockers'].append('Emacs graphical initialization not established')
            if report['editor_differences']:
                report['blockers'].append('Emacs observable settings differ')
            report['editor_versions'] = [a.get('version'), b.get('version')]
    report['observed_parity'] = not report['blockers']
    return report


def read_json(path):
    with path.open('rb') as stream:
        raw = stream.read(MAX_REPORT + 1)
    if len(raw) > MAX_REPORT:
        raise ValueError('snapshot too large')
    return json.loads(raw)


def output(data, path):
    text = json.dumps(data, indent=2, sort_keys=True, ensure_ascii=True) + '\n'
    if path is None:
        print(text, end='')
        return
    # Exclusive publication avoids destroying previous evidence, including symlinks.
    fd, tmp = tempfile.mkstemp(prefix='.impasto-', dir=path.parent)
    try:
        with os.fdopen(fd, 'w', encoding='utf-8') as stream:
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
        os.link(tmp, path)
    finally:
        os.unlink(tmp)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    for name in ('capture', 'source'):
        cmd = sub.add_parser(name)
        cmd.add_argument('--root', type=Path, default=Path(os.environ.get('XDG_CONFIG_HOME', str(Path.home() / '.config'))))
        cmd.add_argument('--output', type=Path)
        if name == 'capture':
            cmd.add_argument('--emacs-socket')
    cmd = sub.add_parser('compare')
    cmd.add_argument('reference', type=Path)
    cmd.add_argument('candidate', type=Path)
    cmd.add_argument('--output', type=Path)
    args = parser.parse_args(argv)
    try:
        if args.command == 'compare':
            report = compare(read_json(args.reference), read_json(args.candidate))
            status = 0 if report['observed_parity'] else 1
        else:
            if not args.root.is_dir():
                raise ValueError('source root missing')
            report = capture(args.root, getattr(args, 'emacs_socket', None), args.command == 'source')
            validate_snapshot(report)
            status = 0 if args.command == 'source' or (report['hyprland'].get('config_clean') is True and report['emacs'].get('graphical_frame') is True and report['emacs'].get('init_loaded') is True) else 1
        output(report, args.output)
        return status
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f'Impasto fidelity: {type(error).__name__}; inspect local inputs', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
