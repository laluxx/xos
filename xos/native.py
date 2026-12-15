"""A pinned, private compatibility build for local Aquamarine 0.16.0 hosts."""
import hashlib
import json
import shutil
import subprocess
import tarfile
import urllib.request
from pathlib import Path

from .backend import state_dir
from .config import ROOT
from .parallel import budget
from .process import run_logged


def source_spec():
    return json.loads((ROOT / "native-tools.json").read_text())["aquamarine"]


def native_library():
    return state_dir() / "native/aquamarine/lib/libaquamarine.so.15"


def prepare_native():
    spec = source_spec()
    missing = [tool for tool in spec["build_tools"] if not shutil.which(tool)]
    if missing:
        raise ValueError(f"missing local build tools: {', '.join(missing)}")
    version = subprocess.run(["pkg-config", "--modversion", "aquamarine"],
                             capture_output=True, text=True, timeout=10).stdout.strip()
    if version != spec["version"]:
        raise ValueError(f"private compatibility library targets Aquamarine {spec['version']}; host has {version or 'unknown'}")
    directory = state_dir() / "native"
    directory.mkdir(parents=True, exist_ok=True)
    archive = directory / "aquamarine.tar.gz"
    if not archive.exists() or hashlib.sha256(archive.read_bytes()).hexdigest() != spec["sha256"]:
        print("XOS / fetching pinned Aquamarine source", flush=True)
        with urllib.request.urlopen(spec["url"], timeout=30) as response:
            data = response.read(4 * 1024 * 1024)
        if hashlib.sha256(data).hexdigest() != spec["sha256"]:
            raise ValueError("Aquamarine archive checksum mismatch")
        archive.write_bytes(data)
    source = directory / "source"
    if source.exists():
        shutil.rmtree(source)
    source.mkdir()
    # Do not let an archive create links or paths outside this owned directory.
    with tarfile.open(archive) as tar:
        for member in tar.getmembers():
            parts = Path(member.name).parts[1:]
            if not parts:
                continue
            target = source.joinpath(*parts)
            if not target.resolve().is_relative_to(source.resolve()) or not (member.isfile() or member.isdir()):
                raise ValueError(f"unsafe archive member: {member.name}")
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(member) as stream:
                    target.write_bytes(stream.read())
                target.chmod(member.mode & 0o777)
    prefix = directory / "aquamarine"
    commands = [
        ["patch", "--batch", "-p1", "-i", str(ROOT / spec["patch"])],
        ["cmake", "-S", str(source), "-B", str(source / "build"), "-G", "Ninja",
         "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_INSTALL_PREFIX={prefix}", "-DCMAKE_INSTALL_LIBDIR=lib"],
        ["cmake", "--build", str(source / "build"), "--target", "aquamarine", "--parallel", str(budget()), "--verbose"],
        ["cmake", "--install", str(source / "build")],
    ]
    print("XOS / building private Wayland compatibility library", flush=True)
    for label, command in zip(("PATCH AQUAMARINE", "CONFIGURE CMAKE", "COMPILE AQUAMARINE", "INSTALL AQUAMARINE"), commands):
        if run_logged(command, label, directory / f"{label.lower().replace(' ', '-')}.log", cwd=source):
            raise ValueError(f"native compatibility build failed: {label}")
    print(f"Ready: {native_library()}", flush=True)
    return 0
