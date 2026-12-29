"""Locked Nix entry points. All commands are argv arrays, never shell text."""
import hashlib
import json
import os
import shutil
import subprocess
import time
import tempfile
from pathlib import Path

from .config import ROOT, load_manifest
from .parallel import builder_memory_mib, nix_parallel_args

OUTPUTS = {"vm", "iso", "playground"}


def container_prefix(writable=False):
    memory = builder_memory_mib()
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    image = json.loads((ROOT / "builder.json").read_text())["image"]
    if "@sha256:" not in image:
        raise ValueError("container image must be pinned by digest")
    args = ["docker", "run", "--rm", f'--memory={memory}m', f'--memory-swap={memory}m',
            "--mount", f"type=volume,source=xos-nix-{state.name},target=/nix",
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


def nix_command(writable=False, builder=None):
    builder = selected_builder() if builder is None else builder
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


def result_link(state, output, profile, builder):
    """The native and Docker stores are different namespaces, even at /nix/store."""
    import re
    if output not in OUTPUTS | {"install-lab"} or builder not in {"native", "container"}:
        raise ValueError("invalid build root identity")
    if not re.fullmatch(r"[a-z][a-z0-9-]{0,31}", profile):
        raise ValueError("invalid build root profile")
    return state / f"result-{output}-{profile}-{builder}"


def build_command(output, state, builder=None):
    if output not in OUTPUTS:
        raise ValueError(f"unknown build output: {output}")
    builder = selected_builder() if builder is None else builder
    profile = selected_manifest()['profile']
    return nix_command(builder=builder) + ["build", "--no-update-lock-file", "--print-build-logs", "--log-format", "internal-json"] + nix_parallel_args() + [
                            "--out-link", str(result_link(state, output, profile, builder)), f"path:{ROOT}#{output}-{profile}"]


def preview_command(output):
    if output not in OUTPUTS:
        raise ValueError(f'unknown build output: {output}')
    return nix_command() + ['build', '--dry-run', '--no-link', '--no-update-lock-file', '--log-format', 'raw', f"path:{ROOT}#{output}-{selected_manifest()['profile']}"]


def preview(output):
    from .process import run_logged
    return run_logged(preview_command(output), f'PREVIEW {output.upper()}', state_dir()/'logs'/f'preview-{output}.log')


def selected_manifest():
    from .monad import locked_declarations
    from .profiles import validate_profiles
    _, artifacts = locked_declarations()
    catalogue = validate_profiles(json.loads(artifacts["profiles.json"]))
    identifier = os.environ.get("XOS_PROFILE", catalogue["default"])
    for profile in catalogue["profiles"]:
        if profile["id"] == identifier:
            return profile["manifest"]
    raise ValueError(f"unknown profile: {identifier}")


def optimise_cache():
    if selected_builder() != 'container':
        raise ValueError('Cache optimisation is limited to the workspace private container store; use BUILDER=container')
    from .process import run_logged
    return run_logged(nix_command(builder='container')+['store','optimise'],
                      'OPTIMISE PRIVATE CACHE',state_dir()/'logs/optimise-cache.log')


def system_plan():
    data = selected_manifest()
    return {"schema": 1, "name": data["name"], "version": data["version"],
            "system": data["system"], "profile": data["profile"], "engine": "nix", "outputs": sorted(OUTPUTS),
            "packages": data["packages"], "theme": data["theme"], "machine": data['machine'], "host_changes": [],
            "state": str(state_dir()), "source": str(ROOT),
            "stage": "experimental UEFI installation with first-boot desktop delivery"
                     if 'personal' in data['services'] else "live development environment and VM"}


def verify_machine_policy():
    """Evaluate custom policy in isolation from the full multi-profile graph."""
    from .process import run_logged
    return run_logged(nix_command() + ['eval', '--json', '--no-update-lock-file',
        '--no-write-lock-file', '--option', 'allow-import-from-derivation', 'false',
        f'path:{ROOT}#lib.machineProjection'], 'TEST MACHINE PROJECTION',
        state_dir() / 'logs/machine-policy.log', cwd=ROOT)


def build(output, builder=None):
    manifest = selected_manifest()
    started = time.monotonic()
    state = state_dir()
    state.mkdir(parents=True, exist_ok=True)
    from .process import run_logged
    builder = selected_builder() if builder is None else builder
    code = run_logged(build_command(output, state, builder), f"BUILD {output.upper()}", state / "logs" / f"build-{output}.log")
    if code:
        return code
    result = result_link(state, output, manifest["profile"], builder)
    print(f"\nEmitted {output}: {result}", flush=True)
    closure = subprocess.run(nix_command(builder=builder) + ["path-info", "--recursive", "--json", str(result)],
                             capture_output=True, text=True)
    if closure.returncode:
        print(closure.stderr)
        return closure.returncode
    (state / f"closure-{output}-{manifest['profile']}-{builder}.json").write_text(closure.stdout)
    if output == "iso":
        images = export_container_iso(result, state) if builder == "container" else sorted((result / "iso").glob("*.iso"))
        if not images:
            raise ValueError(f"ISO build produced no images: {result}")
        for path in images:
            with path.open("rb") as stream:
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            checksum = state / (path.name + ".sha256")
            checksum.write_text(f"{digest}  {path.name}\n")
            record_release(path, manifest, digest, time.monotonic() - started, builder)
            print(f"Image: {path}\nSHA256: {checksum}", flush=True)
    return 0


def record_release(path, manifest, digest, elapsed, builder):
    """Publish measured build evidence; boot verification is recorded separately."""
    from .monad import locked_declarations
    lock, _ = locked_declarations()
    directory = state_dir() / "releases"
    directory.mkdir(parents=True, exist_ok=True)
    record = {"schema": 1, "profile": manifest["profile"], "path": str(path.resolve()),
              "sha256": digest, "bytes": path.stat().st_size, "build_seconds": elapsed,
              "source_sha256": lock["source_sha256"], "builder": builder,
              "manifest_sha256": hashlib.sha256(json.dumps(manifest, sort_keys=True).encode()).hexdigest(),
              "nix_lock_sha256": hashlib.sha256((ROOT / "flake.lock").read_bytes()).hexdigest(),
              "verification": {}}
    target = directory / (manifest["profile"] + ".json")
    temporary = target.with_suffix(f".{os.getpid()}.tmp")
    temporary.write_text(json.dumps(record, indent=2) + "\n")
    os.replace(temporary, target)


def export_container_iso(result, state, *, destination=None):
    image = json.loads((ROOT / "builder.json").read_text())["image"]
    created = subprocess.run(["docker", "create", "--mount",
                              f"type=volume,source=xos-nix-{state.name},target=/nix", image],
                             check=True, capture_output=True, text=True)
    container = created.stdout.strip()
    destination = state / "images" if destination is None else destination
    destination.mkdir(parents=True, exist_ok=True)
    images = []
    try:
        with tempfile.TemporaryDirectory(prefix="export-", dir=destination) as temporary:
            subprocess.run(["docker", "cp", f"{container}:{os.readlink(result)}/iso/.", temporary], check=True)
            for path in sorted(Path(temporary).glob("*.iso")):
                target = destination / path.name
                os.replace(path, target)
                images.append(target)
    finally:
        subprocess.run(["docker", "rm", container], check=True, capture_output=True)
    return images


def boot_vm():
    if selected_builder() == "container":
        raise ValueError("interactive VM boot uses native Nix; container builds support --iso, --build and make test ARGS=--vm")
    code = build("vm", builder="native")
    if code:
        return code
    state = state_dir()
    directory = state / "vm"
    directory.mkdir(exist_ok=True)
    runner = result_link(state, "vm", selected_manifest()["profile"], "native") / "bin/run-xos-vm"
    return subprocess.call([str(runner)], cwd=directory)


def container_smoke():
    """Actually execute the pinned image and contact its private store."""
    if not shutil.which('docker'):
        raise ValueError('Docker unavailable; install or connect Docker explicitly')
    from .process import run_logged
    command = nix_command(builder='container')
    code = run_logged(command + ['store', 'info', '--json'],
                      'DOCKER / PINNED STORE', state_dir() / 'logs/docker-smoke.log')
    if code:
        return code
    return run_logged(command + ['build', '--no-link', '--no-update-lock-file', '--log-format', 'internal-json',
                                 f'path:{ROOT}#checks.x86_64-linux.container-smoke'],
                      'DOCKER / LOCKED BUILD', state_dir() / 'logs/docker-build.log')
