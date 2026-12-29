"""Independent source validation lanes; Nix evaluation remains a separate layer."""
import ast
import json
import re
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor

from .backend import nix_command, state_dir
from .config import ROOT, load_manifest, render
from .inventory import inventory
from .parallel import budget
from .process import run_logged
from .ui import status_line

DERIVATION_PROBE = ('value: assert builtins.isAttrs value && (value.type or "") == "derivation"; '
                    'assert builtins.isString value.drvPath; value.drvPath')


def evaluate_outputs():
    """Release each evaluated Nix graph before starting the next output."""
    flags = ['eval', '--no-update-lock-file', '--no-write-lock-file',
             '--option', 'allow-import-from-derivation', 'false']
    result = subprocess.run(nix_command() + flags + ['--json', f'path:{ROOT}#lib.evaluationTargets'],
                            capture_output=True, text=True, timeout=120)
    if result.returncode:
        from .process import safe_text
        print(safe_text(result.stderr))
        return result.returncode
    targets = json.loads(result.stdout)
    if not isinstance(targets, list) or not targets or any(not isinstance(target, str)
            or not re.fullmatch(r'(?:packages|checks|devShells|nixosConfigurations)\.[A-Za-z0-9_.-]+\.drvPath', target)
            for target in targets) or len(targets) != len(set(targets)):
        raise ValueError('invalid Nix evaluation target catalogue')
    for index, target in enumerate(targets, 1):
        code = run_logged(nix_command() + flags + ['--raw', '--apply', DERIVATION_PROBE,
            f'path:{ROOT}#{target.removesuffix(".drvPath")}'],
            f'EVALUATE {index}/{len(targets)} {target}', state_dir() / 'logs' / f'evaluate-{index}.log', cwd=ROOT)
        if code:
            return code
    return 0


def source_lanes():
    def python():
        errors = []
        for folder in ('xos', 'tests'):
            for path in sorted((ROOT / folder).rglob('*.py')):
                try: ast.parse(path.read_text(), filename=str(path))
                except (OSError, SyntaxError) as error: errors.append(str(error))
        return errors

    def templates():
        manifest = load_manifest()
        errors = []
        for path in sorted((ROOT / 'desktop').glob('*.in')):
            try: render(path.read_text(), manifest['theme'])
            except (OSError, ValueError) as error: errors.append(f'{path.name}: {error}')
        return errors

    def ledger():
        errors = []
        for name in ('flake.lock', 'imports.json', 'dependencies.json'):
            try: json.loads((ROOT / name).read_text())
            except (OSError, ValueError) as error: errors.append(f'{name}: {error}')
        if not errors and json.loads((ROOT / 'dependencies.json').read_text()) != inventory(ROOT):
            errors.append('dependency inventory is stale; run make run ARGS=--dependencies')
        return errors

    def nix():
        if not shutil.which('nix-instantiate'):
            return None
        errors = []
        for path in [ROOT / 'flake.nix', *sorted((ROOT / 'nix').glob('*.nix'))]:
            result = subprocess.run(['nix-instantiate', '--store', 'dummy://', '--parse', str(path)], capture_output=True, text=True, timeout=30)
            if result.returncode: errors.append(result.stderr.strip())
        return errors

    def installer():
        from .installer import policy
        policy()
        return []

    def personal():
        from .personal import verify
        return verify() if (ROOT/'personal.json').exists() else []

    return [('Python syntax', python), ('Manifest + theme templates', templates), ('Dependency inventory + JSON', ledger),
            ('Monad installation policy', installer), ('Personal source provenance', personal), ('Nix syntax', nix)]


def offline_checks(report=False):
    from concurrent.futures import as_completed
    import time
    lanes = source_lanes()
    def execute(fn):
        start = time.monotonic()
        try: return fn(), time.monotonic()-start
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
            return [str(error)], time.monotonic()-start
    errors = []
    with ThreadPoolExecutor(max_workers=min(budget(), len(lanes))) as pool:
        futures = {pool.submit(execute, fn): name for name,fn in lanes}
        for future in as_completed(futures):
            result, elapsed = future.result()
            if report:
                status_line('SKIP' if result is None else 'FAIL' if result else 'OK', futures[future], f'{elapsed:.2f}s' + (' · nix-instantiate unavailable' if result is None else ''))
            errors.extend(result or [])
    return sorted(errors)


def check(offline=False):
    print(f'XOS / SOURCE CHECK  ·  up to {budget()} workers', flush=True)
    if not (ROOT / 'tests').is_dir():
        status_line('SKIP', 'Developer test sources', 'runtime payload; use the full workshop checkout')
    errors = offline_checks(report=True)
    for error in errors: status_line('FAIL', error)
    if errors: return 1
    # These are generated by Monad, not Python. Preserve the existing source-only
    # check contract, but do not silently imply that the catalogue is current.
    from .monad import verify_system_lock
    for error in verify_system_lock(): status_line('WARN', 'Monad declaration lock', error)
    if not (ROOT / 'profiles.json').exists():
        status_line('WARN', 'Profile catalogue', 'missing profiles.json; run --configure with a working Monad compiler')
    if offline:
        status_line('SKIP', 'NixOS evaluation', '--offline')
        return 0
    code = evaluate_outputs()
    if code:
        return code
    from .backend import verify_machine_policy
    return verify_machine_policy()
