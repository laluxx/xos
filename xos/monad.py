"""Compile actual Monad configurations; never interpret a shadow DSL in Python."""
import hashlib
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
    pinned_core = ROOT / "vendor/monad/core"
    checkout = compiler.parent.parent.parent
    core = pinned_core if pinned_core.exists() else checkout / "core"
    if core.exists():
        # Core compilers may cache artifacts beside modules. Work on a private copy.
        shutil.copytree(core, directory / "core", ignore=shutil.ignore_patterns("*.o", "*.ll", "*.bc", "*.json", "build", "__pycache__"))
        env["MONAD_CORE"] = str(directory / "core")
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
            failure = state_dir() / "monad/last-failure"
            failure.mkdir(parents=True, exist_ok=True)
            shutil.copy2(executable, failure / "evaluator")
            (failure / "Main.mon").write_text(text)
            raise ValueError(f"Monad evaluator timed out; artifact: {failure}/evaluator") from error
        if result.returncode:
            failure = state_dir() / "monad/last-failure"
            failure.mkdir(parents=True, exist_ok=True)
            shutil.copy2(executable, failure / "evaluator")
            (failure / "Main.mon").write_text(text)
            raise ValueError(f"Monad evaluator failed (exit {result.returncode}); artifact: {failure}/evaluator\n" + result.stderr[-4000:])
        try:
            return json.loads(result.stdout)
        except ValueError as error:
            raise ValueError("Monad evaluator did not emit valid JSON:\n" + result.stdout[-2000:]) from error


def compile_system(compiler=None, source=None, root=ROOT):
    return validate_manifest(compile_module("system.mon", compiler, source, root))


def verify_system_lock(root=ROOT):
    try:
        lock = json.loads((root / "system.lock.json").read_text())
        manifest = (root / "xos.json").read_bytes()
        errors = []
        if lock["source_sha256"] != source_fingerprint(root):
            errors.append("Monad declarations changed; run make run ARGS=--configure")
        if lock["manifest_sha256"] != hashlib.sha256(manifest).hexdigest():
            errors.append("generated xos.json was edited; regenerate it from system.mon")
        return errors
    except (OSError, ValueError, KeyError) as error:
        return [f"system declaration lock unavailable: {error}"]


def configure():
    compiler = configured_compiler()
    manifest = compile_system(compiler)
    profiles = compile_module("profiles.mon", compiler=compiler)
    text = json.dumps(manifest, indent=2) + "\n"
    (ROOT / "xos.json").write_text(text)
    profiles_text = json.dumps(profiles, indent=2) + "\n"
    (ROOT / "profiles.json").write_text(profiles_text)
    lock = {"schema": 1, "language": "Monad", "source_sha256": source_fingerprint(),
            "manifest_sha256": hashlib.sha256(text.encode()).hexdigest(),
            "profiles_sha256": hashlib.sha256(profiles_text.encode()).hexdigest(),
            "compiler_sha256": hashlib.sha256(compiler.read_bytes()).hexdigest()}
    (ROOT / "system.lock.json").write_text(json.dumps(lock, indent=2) + "\n")
    from .inventory import write_inventory
    write_inventory()
    print("Monad system compiled: system.mon -> xos.json + system.lock.json")
    return 0
