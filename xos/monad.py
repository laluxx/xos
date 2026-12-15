"""Compile actual Monad configurations; never interpret a shadow DSL in Python."""
import hashlib
import fcntl
import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

from .backend import state_dir
from .config import ROOT, validate_manifest


def configured_compiler():
    explicit = os.environ.get("MONAD_COMPILER")
    if explicit and Path(explicit).is_file():
        return Path(explicit)
    local = state_dir() / "toolchain.json"
    if local.exists():
        path = Path(json.loads(local.read_text())["compiler"])
        if path.is_file():
            return path
    found = shutil.which("monad")
    if found:
        result = subprocess.run([found, "--help"], capture_output=True, timeout=10)
        if result.returncode == 0:
            return Path(found)
    return None


def set_toolchain(path):
    compiler = Path(path).expanduser().resolve()
    if not compiler.is_file():
        raise ValueError(f"Monad compiler not found: {compiler}")
    result = subprocess.run([str(compiler), "--help"], capture_output=True, timeout=10)
    if result.returncode:
        raise ValueError("Monad compiler cannot run: " + result.stderr.decode(errors="replace"))
    state_dir().mkdir(parents=True, exist_ok=True)
    record = {"compiler": str(compiler), "sha256": hashlib.sha256(compiler.read_bytes()).hexdigest()}
    (state_dir() / "toolchain.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"Monad compiler selected: {compiler}")
    return 0


def source_fingerprint(root=ROOT):
    paths = [root / "system.mon", root / "XOS/System.mon"]
    for optional in ["profiles.mon", "XOS/Profiles.mon"]:
        if (root / optional).exists():
            paths.append(root / optional)
    digest = hashlib.sha256()
    for path in sorted(paths):
        digest.update(path.relative_to(root).as_posix().encode() + b"\x00" + path.read_bytes() + b"\x00")
    return digest.hexdigest()


def toolchain_environment(compiler, directory):
    env = dict(os.environ)
    home = directory / "home"
    home.mkdir(exist_ok=True)
    env["HOME"] = str(home)
    env["XDG_CACHE_HOME"] = str(home / ".cache")
    pinned_core = ROOT / "vendor/monad/core"
    checkout = compiler.parent.parent.parent
    core = pinned_core if pinned_core.exists() else checkout / "core"
    if core.exists():
        # Core compilers may cache artifacts beside modules. Work on a private copy.
        shutil.copytree(core, directory / "core", ignore=shutil.ignore_patterns("*.o", "*.ll", "*.bc", "*.json", "build", "__pycache__"))
        env["MONAD_CORE"] = str(directory / "core")
        env["MONAD_CORE_CACHE"] = str(directory / "core-cache")
        record = json.loads((ROOT / "toolchain.lock.json").read_text())
        for patch in record.get("patches", []):
            if patch.get("scope") != "core":
                continue
            path = ROOT / patch["path"]
            if hashlib.sha256(path.read_bytes()).hexdigest() != patch["sha256"]:
                raise ValueError(f"Monad core patch hash mismatch: {path.name}")
            subprocess.run(["patch", "--batch", "-p1", "-i", str(path)],
                           cwd=directory, capture_output=True, text=True, check=True)
    runtime = compiler.parent.parent / "lib/libmonad.a"
    if not runtime.exists():
        runtime = checkout / "build/lib/libmonad.a"
    if runtime.exists():
        env["MONAD_RUNTIME_LIB"] = str(runtime)
    return env


def compile_module(entry, compiler=None, source=None, root=ROOT):
    compiler = configured_compiler() if compiler is None else Path(compiler)
    if compiler is None:
        raise ValueError("Monad compiler unavailable; use make run ARGS='--toolchain /path/to/monad'")
    with tempfile.TemporaryDirectory(prefix="xos-monad-") as temporary:
        directory = Path(temporary)
        shutil.copytree(root / "XOS", directory / "XOS")
        configuration = (root / "system.mon").read_text()
        if entry == "system.mon" and source is not None:
            configuration = source
        (directory / "System.mon").write_text(configuration)
        text = (root / entry).read_text() if source is None else source
        path = directory / "Main.mon"
        if entry == "system.mon":
            text = "import System\nimport XOS.System\nmodule Main\nshow (emit-system xos)\n"
        path.write_text(text)
        executable = directory / "emit-system"
        env = toolchain_environment(compiler, directory)
        result = subprocess.run([str(compiler), "-q", str(path), "-o", str(executable)],
                                cwd=directory, env=env, capture_output=True, text=True, timeout=120)
        if result.returncode:
            raise ValueError("Monad configuration rejected:\n" + (result.stderr or result.stdout)[-8000:])
        try:
            result = subprocess.run([str(executable)], cwd=directory, env=env, capture_output=True, text=True, timeout=15)
        except subprocess.TimeoutExpired as error:
            failure = state_dir() / "monad" / (Path(entry).stem + "-failure")
            failure.mkdir(parents=True, exist_ok=True)
            shutil.copy2(executable, failure / "evaluator")
            (failure / "Main.mon").write_text(text)
            shutil.copytree(directory / "XOS", failure / "XOS", dirs_exist_ok=True)
            shutil.copy2(directory / "System.mon", failure / "System.mon")
            raise ValueError(f"Monad evaluator timed out; artifact: {failure}/evaluator") from error
        if result.returncode:
            failure = state_dir() / "monad" / (Path(entry).stem + "-failure")
            failure.mkdir(parents=True, exist_ok=True)
            shutil.copy2(executable, failure / "evaluator")
            (failure / "Main.mon").write_text(text)
            shutil.copytree(directory / "XOS", failure / "XOS", dirs_exist_ok=True)
            shutil.copy2(directory / "System.mon", failure / "System.mon")
            raise ValueError(f"Monad evaluator failed (exit {result.returncode}); artifact: {failure}/evaluator\n" + result.stderr[-4000:])
        try:
            return json.loads(result.stdout)
        except ValueError as error:
            raise ValueError("Monad evaluator did not emit valid JSON:\n" + result.stdout[-2000:]) from error


def compile_system(compiler=None, source=None, root=ROOT):
    result = compile_module("system.mon", compiler, source, root)
    try:
        return validate_manifest(result)
    except (ValueError, TypeError, KeyError) as error:
        raise ValueError(f"Monad manifest rejected: {error}") from error


def diagnose_declarations():
    """Run independent compiler boundaries, without publishing generated files."""
    from .profiles import validate_profiles
    from .ui import status_line
    compiler = configured_compiler()
    if compiler is None:
        raise ValueError('Monad compiler unavailable; run make run ARGS=--build-monad')
    failed = False
    for entry, action in [('system.mon', lambda: compile_system(compiler)),
                          ('profiles.mon', lambda: validate_profiles(compile_module('profiles.mon', compiler=compiler)))]:
        try:
            action()
            status_line('OK', entry, 'compiled, executed and validated')
        except (ValueError, OSError, subprocess.SubprocessError) as error:
            status_line('FAIL', entry, str(error))
            failed = True
    return int(failed)


def locked_declarations(root=ROOT):
    """Read and verify a single byte snapshot of both Monad interchange artifacts."""
    try:
        lock = json.loads((root / "system.lock.json").read_bytes())
        if not isinstance(lock, dict) or lock.get("schema") != 1 or lock.get("language") != "Monad":
            raise ValueError("unsupported Monad declaration lock")
        errors = []
        if lock.get("source_sha256") != source_fingerprint(root):
            errors.append("Monad declarations changed; run make run ARGS=--configure")
        artifacts = {}
        for name, key in (("xos.json", "manifest_sha256"), ("profiles.json", "profiles_sha256")):
            data = (root / name).read_bytes()
            if lock.get(key) != hashlib.sha256(data).hexdigest():
                errors.append(f"generated {name} differs from its Monad lock; run make run ARGS=--configure")
            artifacts[name] = data
        if errors:
            raise ValueError("; ".join(errors))
        return lock, artifacts
    except (OSError, ValueError, TypeError) as error:
        raise ValueError(f"system declaration lock unavailable or invalid: {error}") from error


def verify_system_lock(root=ROOT):
    try:
        locked_declarations(root)
        return []
    except ValueError as error:
        return [str(error)]


def ensure_configured():
    """Bootstrap missing or stale interchange files through the real compiler."""
    if not verify_system_lock():
        return
    if configured_compiler() is None:
        from .toolchain import build_toolchain
        if build_toolchain():
            raise ValueError("could not build the pinned Monad toolchain")
    if configure():
        raise ValueError("Monad declaration generation failed")
    errors = verify_system_lock()
    if errors:
        raise ValueError("; ".join(errors))


def configure():
    state_dir().mkdir(parents=True, exist_ok=True)
    with (state_dir() / "declarations.lock").open("a") as lock:
        fcntl.flock(lock.fileno(), fcntl.LOCK_EX)
        return _configure_locked()


def _configure_locked():
    source_sha = source_fingerprint()
    source_files = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
                    for name in ("system.mon", "profiles.mon", "XOS/System.mon", "XOS/Profiles.mon")}
    compiler = configured_compiler()
    manifest = compile_system(compiler)
    from .profiles import validate_profiles
    print("XOS / MONAD · system.mon validated; evaluating profiles.mon", flush=True)
    profiles = validate_profiles(compile_module("profiles.mon", compiler=compiler))
    if source_fingerprint() != source_sha:
        raise ValueError("Monad declarations changed during compilation; retry --configure")
    text = json.dumps(manifest, indent=2) + "\n"
    profiles_text = json.dumps(profiles, indent=2) + "\n"
    lock = {"schema": 1, "language": "Monad", "source_sha256": source_sha,
            "source_files": source_files,
            "manifest_sha256": hashlib.sha256(text.encode()).hexdigest(),
            "profiles_sha256": hashlib.sha256(profiles_text.encode()).hexdigest(),
            "compiler_sha256": hashlib.sha256(compiler.read_bytes()).hexdigest()}
    for name, content in (("xos.json", text), ("profiles.json", profiles_text),
                          ("system.lock.json", json.dumps(lock, indent=2) + "\n")):
        temporary = ROOT / (name + f".{os.getpid()}.tmp")
        temporary.write_text(content)
        os.replace(temporary, ROOT / name)
    from .inventory import write_inventory
    write_inventory()
    print("Monad system compiled: system.mon -> xos.json + system.lock.json")
    return 0
