"""Read-only capability checks. A broken Nix store is a failure, not a warning."""
import json
import os
import platform
import shutil
import subprocess
import sys

from .backend import nix_command, selected_builder, state_dir
from .config import ROOT, load_manifest


def probe(name, status, detail):
    return {"name": name, "status": status, "detail": detail}


def diagnose():
    checks = []
    checks.append(probe("builder", "ok", selected_builder()))
    checks.append(probe("python", "ok" if sys.version_info >= (3, 11) else "fail", platform.python_version()))
    host = f"{platform.machine()}-{platform.system().lower()}"
    checks.append(probe("host", "ok" if host == "x86_64-linux" else "fail", host))
    for name in ["make", "nix", "qemu-system-x86_64"]:
        binary = shutil.which(name)
        checks.append(probe(name, "ok" if binary else "fail", binary or "not installed"))
    if shutil.which("nix"):
        try:
            result = subprocess.run(nix_command() + ["store", "info", "--json"],
                                    capture_output=True, text=True, timeout=15)
            detail = "store reachable" if not result.returncode else result.stderr.strip()
            checks.append(probe("nix-store", "ok" if not result.returncode else "fail", detail))
        except subprocess.TimeoutExpired:
            checks.append(probe("nix-store", "fail", "store probe timed out after 15s"))
    checks.append(probe("kvm", "ok" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "warn",
                        "hardware acceleration" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "VMs will need software emulation"))
    for name in ["weston", "Hyprland", "hyprctl", "quickshell", "kitty", "emacs", "grim", "dbus-run-session"]:
        binary = shutil.which(name)
        checks.append(probe(f"wayland/{name}", "ok" if binary else "warn", binary or "local playground unavailable; use pinned Nix output"))
    try:
        load_manifest()
        lock = json.loads((ROOT / "flake.lock").read_text())
        locked = lock["nodes"]["nixpkgs"]["locked"]
        assert locked["rev"] and locked["narHash"]
        checks.append(probe("inputs", "ok", locked["rev"]))
    except (ValueError, KeyError, OSError, AssertionError) as error:
        checks.append(probe("inputs", "fail", f"manifest/lock invalid: {error}"))
    free = shutil.disk_usage(ROOT).free / 1024 ** 3
    checks.append(probe("disk", "ok" if free >= 12 else "warn", f"{free:.1f} GiB free; image builds can require 12+ GiB"))
    checks.append(probe("state", "ok", str(state_dir())))
    return checks


def doctor(as_json=False):
    checks = diagnose()
    if as_json:
        print(json.dumps({"checks": checks, "ok": not any(c["status"] == "fail" for c in checks)}, indent=2))
    else:
        print("XOS / DOCTOR\n")
        for check in checks:
            print(f"  {check['status'].upper():4}  {check['name']}: {check['detail']}")
    return int(any(c["status"] == "fail" for c in checks))
