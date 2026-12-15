"""Source snapshots and private builds of the Monad toolchain."""
import hashlib
import json
import os
import shutil
import subprocess
from pathlib import Path

from .backend import state_dir
from .config import ROOT
from .process import run_logged
from .parallel import budget

SOURCE_EXTENSIONS = {".c", ".h", ".inc", ".def", ".py", ".mon", ".mh", ".cmake", ".mk", ".map", ".ld", ".exports", ".s", ".S", ".modulemap"}


def source_file(relative):
    if any(part in {".git", "build", "__pycache__", ".cache", "node_modules"} for part in relative.parts):
        return False
    return relative.suffix in SOURCE_EXTENSIONS or relative.name in {"make", "Makefile", "CMakeLists.txt", "VERSION", "LICENSE", "COPYING"}


def tree_digest(directory):
    digest = hashlib.sha256()
    for path in sorted(directory.rglob("*")):
        if path.is_file() and source_file(path.relative_to(directory)):
            digest.update(path.relative_to(directory).as_posix().encode() + b"\x00" + path.read_bytes() + b"\x00")
    return digest.hexdigest()


def snapshot_toolchain(path):
    origin = Path(path).expanduser().resolve()
    if not (origin / "src/main.c").exists() or not (origin / "make").exists():
        raise ValueError("expected a Monad compiler checkout with src/main.c and ./make")
    destination = ROOT / "vendor/monad"
    if destination.exists():
        raise ValueError("vendor/monad already exists; move it before explicitly resnapshotting")
    files = [origin / "make", origin / "CMakeLists.txt"]
    for name in ["src", "core", "cmake", "include"]:
        if (origin / name).is_dir():
            files.extend(path for path in (origin / name).rglob("*") if path.is_file())
    for name in ["LICENSE", "COPYING", "VERSION"]:
        if (origin / name).exists():
            files.append(origin / name)
    count = 0
    for source in sorted(files):
        relative = source.relative_to(origin)
        if source.is_symlink() or not source_file(relative):
            continue
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        target.chmod(0o755 if source.stat().st_mode & 0o111 else 0o644)
        count += 1
    revision = subprocess.run(["git", "-C", str(origin), "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()
    record = {"schema": 1, "language": "Monad", "upstream": "https://github.com/laluxx/monadc",
              "revision": revision, "snapshot_sha256": tree_digest(destination),
              "files": count, "source_kind": "source snapshot including local changes; content hash is authoritative"}
    (ROOT / "toolchain.lock.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"Stored {count} Monad source files; exact tree hash in toolchain.lock.json")
    return 0


def prepare_work(source, work, record):
    """Reuse a patched source tree only when its source and patch identity match."""
    stamp = work.parent / (work.name + '.source.json')
    for patch in record.get('patches', []):
        patch_path = ROOT / patch['path']
        if hashlib.sha256(patch_path.read_bytes()).hexdigest() != patch['sha256']:
            raise ValueError(f"Monad patch hash mismatch: {patch_path.name}")
    # The compiler's own dependency tracker owns object-level invalidation.
    identity = {'source': record['snapshot_sha256'], 'patches': record.get('patches', []),
                'host': os.uname().machine, 'CC': os.environ.get('CC', ''),
                'CXX': os.environ.get('CXX', ''), 'CFLAGS': os.environ.get('CFLAGS', ''),
                'CXXFLAGS': os.environ.get('CXXFLAGS', ''), 'PATH': os.environ.get('PATH', '')}
    try:
        saved = json.loads(stamp.read_text())
        if saved['identity'] == identity and work.is_dir() and saved['patched'] == tree_digest(work):
            return True
    except (OSError, ValueError, KeyError, TypeError):
        pass
    stamp.unlink(missing_ok=True)
    if work.exists():
        shutil.rmtree(work)
    shutil.copytree(source, work)
    for patch in record.get("patches", []):
        patch_path = ROOT / patch["path"]
        if hashlib.sha256(patch_path.read_bytes()).hexdigest() != patch["sha256"]:
            raise ValueError(f"Monad patch hash mismatch: {patch_path.name}")
        result = subprocess.run(["patch", "--batch", "--directory", str(work), "-p1", "-i", str(patch_path)],
                                capture_output=True, text=True)
        if result.returncode:
            raise ValueError(f"Monad compatibility patch failed: {result.stdout}\n{result.stderr}")
    stamp.write_text(json.dumps({'identity': identity, 'patched': tree_digest(work)}) + '\n')
    return False


def build_toolchain():
    source = ROOT / "vendor/monad"
    record = json.loads((ROOT / "toolchain.lock.json").read_text())
    if tree_digest(source) != record["snapshot_sha256"]:
        raise ValueError("Monad source snapshot hash mismatch")
    work = state_dir() / "toolchain/work"
    prefix = state_dir() / "toolchain/native"
    reused = prepare_work(source, work, record)
    print(f"XOS / MONAD · {'incremental workspace' if reused else 'fresh pinned workspace'}", flush=True)
    command = [str(work / "make"), "--verbose", "--no-color", "--jobs", str(budget()), "all"]
    code = run_logged(command, "BUILD MONAD", state_dir() / "logs/monad-build.log")
    if code:
        return code
    code = run_logged(["env", f"PREFIX={prefix}", str(work / "make"), "--verbose", "--no-color", "--jobs", str(budget()), "install"],
                      "INSTALL PRIVATE MONAD", state_dir() / "logs/monad-install.log")
    if code:
        return code
    from .monad import set_toolchain
    return set_toolchain(prefix / "bin/monad")
