"""Locked Nix entry points. All commands are argv arrays, never shell text."""
import hashlib
import json
import os
import shutil
import subprocess
from pathlib import Path

from .config import ROOT, load_manifest

OUTPUTS = {"vm", "iso", "playground"}


def container_prefix(writable=False):
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    image = json.loads((ROOT / "builder.json").read_text())["image"]
    if "@sha256:" not in image:
        raise ValueError("container image must be pinned by digest")
    args = ["docker", "run", "--rm", "--mount", f"type=volume,source=xos-nix-{state.name},target=/nix",
            "--mount", f"type=bind,source={ROOT},target={ROOT}" + ("" if writable else ",readonly"),
            "--mount", f"type=bind,source={state},target={state}", "--workdir", str(ROOT)]
    if os.access("/dev/kvm", os.R_OK | os.W_OK):
        args += ["--device", "/dev/kvm"]
    return args + ["--entrypoint", "nix", image]


def selected_builder():
    builder = os.environ.get("XOS_BUILDER", "auto")
    if builder not in {"auto", "native", "container"}:
        raise ValueError(f"unknown builder: {builder}")
    if builder != "auto":
        return builder
    if shutil.which("nix"):
        try:
            native = subprocess.run(["nix", "--extra-experimental-features", "nix-command flakes", "store", "info", "--json"],
                                    capture_output=True, timeout=5)
            if native.returncode == 0:
                return "native"
        except (OSError, subprocess.SubprocessError):
            pass
    if shutil.which("docker"):
        try:
            docker = subprocess.run(["docker", "info", "--format", "{{.ServerVersion}}"], capture_output=True, timeout=5)
            if docker.returncode == 0:
                return "container"
        except (OSError, subprocess.SubprocessError):
            pass
    return "native"


def nix_command(writable=False):
    builder = selected_builder()
    command = container_prefix(writable) if builder == "container" else ["nix"]
    command += ["--extra-experimental-features", "nix-command flakes"]
    if builder == "container":
        command += ["--option", "sandbox", "false"]
    return command


def state_dir():
    base = Path(os.environ.get("XDG_STATE_HOME", str(Path.home() / ".local/state")))
    identity = hashlib.sha256(str(ROOT).encode()).hexdigest()[:12]
    path = (base / "xos" / identity).resolve()
    if path.is_relative_to(ROOT):
        raise ValueError("XDG_STATE_HOME must be outside the flake source tree")
    return path


def build_command(output, state):
    if output not in OUTPUTS:
        raise ValueError(f"unknown build output: {output}")
    return nix_command() + ["build", "--no-update-lock-file", "--max-jobs", "2",
                            "--cores", "2", "--out-link", str(state / f"result-{output}"),
                            f"path:{ROOT}#{output}"]


def system_plan():
    data = load_manifest()
    return {"schema": 1, "name": data["name"], "version": data["version"],
            "system": data["system"], "engine": "nix", "outputs": sorted(OUTPUTS),
            "packages": data["packages"], "theme": data["theme"], "host_changes": [],
            "state": str(state_dir()), "source": str(ROOT),
            "stage": "live desktop and VM; disk installation not implemented"}


def build(output):
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    from .process import run_logged
    code = run_logged(build_command(output, state), f"BUILD {output.upper()}", state / "logs" / f"build-{output}.log")
    if code:
        return code
    result = state / f"result-{output}"
    print(f"\nEmitted {output}: {result}", flush=True)
    closure = subprocess.run(nix_command() + ["path-info", "--recursive", "--json", str(result)],
                             capture_output=True, text=True)
    if closure.returncode:
        print(closure.stderr)
        return closure.returncode
    (state / f"closure-{output}.json").write_text(closure.stdout)
    if output == "iso":
        image_dir = export_container_iso(result, state) if selected_builder() == "container" else result / "iso"
        for path in sorted(image_dir.glob("*.iso")):
            with path.open("rb") as stream:
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            checksum = state / (path.name + ".sha256")
            checksum.write_text(f"{digest}  {path.name}\n")
            print(f"Image: {path}\nSHA256: {checksum}", flush=True)
    return 0


def export_container_iso(result, state):
    image = json.loads((ROOT / "builder.json").read_text())["image"]
    created = subprocess.run(["docker", "create", "--mount",
                              f"type=volume,source=xos-nix-{state.name},target=/nix", image],
                             check=True, capture_output=True, text=True)
    container = created.stdout.strip()
    destination = state / "images"
    destination.mkdir(exist_ok=True)
    try:
        subprocess.run(["docker", "cp", f"{container}:{os.readlink(result)}/iso/.", str(destination)], check=True)
    finally:
        subprocess.run(["docker", "rm", container], check=True, capture_output=True)
    return destination


def boot_vm():
    if selected_builder() == "container":
        raise ValueError("interactive VM boot uses native Nix; container builds support --iso, --build and make test ARGS=--vm")
    code = build("vm")
    if code:
        return code
    state = state_dir()
    directory = state / "vm"
    directory.mkdir(exist_ok=True)
    runner = state / "result-vm/bin/run-xos-vm"
    return subprocess.call([str(runner)], cwd=directory)
