"""Offline source checks and locked NixOS evaluation are separate layers."""
import ast
import json
import shutil
import subprocess

from .backend import nix_command
from .config import ROOT, load_manifest, render
from .inventory import inventory


def offline_checks():
    manifest = load_manifest()
    errors = []
    for folder in ["xos", "tests"]:
        for path in sorted((ROOT / folder).rglob("*.py")):
            try:
                ast.parse(path.read_text(), filename=str(path))
            except SyntaxError as error:
                errors.append(str(error))
    for path in sorted((ROOT / "desktop").glob("*.in")):
        try:
            render(path.read_text(), manifest["theme"])
        except ValueError as error:
            errors.append(f"{path.name}: {error}")
    for name in ["flake.lock", "imports.json", "dependencies.json"]:
        try:
            json.loads((ROOT / name).read_text())
        except (ValueError, OSError) as error:
            errors.append(f"{name}: {error}")
    if not errors:
        saved = json.loads((ROOT / "dependencies.json").read_text())
        if saved != inventory(ROOT):
            errors.append("dependency inventory is stale; run make run ARGS=--dependencies")
    # Parsing does not need a daemon or fetch any inputs.
    if shutil.which("nix-instantiate"):
        for path in [ROOT / "flake.nix", *sorted((ROOT / "nix").glob("*.nix"))]:
            result = subprocess.run(["nix-instantiate", "--store", "dummy://", "--parse", str(path)],
                                    capture_output=True, text=True, timeout=30)
            if result.returncode:
                errors.append(result.stderr.strip())
    return errors


def check(offline=False):
    errors = offline_checks()
    for error in errors:
        print(f"FAIL {error}")
    if errors:
        return 1
    print("OK manifest, Python syntax, Nix syntax, theme templates and dependency inventory", flush=True)
    if offline:
        print("NixOS evaluation omitted (--offline).")
        return 0
    return subprocess.call(nix_command() + ["flake", "check", "--no-build", "--no-update-lock-file", f"path:{ROOT}"], cwd=ROOT)
