"""Deep clean only this workspace's generated state, never imported source."""
import shutil
import subprocess
from pathlib import Path

from .backend import state_dir
from .config import ROOT
from .ui import status_line

GENERATED_DIRS = {"build", "dist", ".state", "artifacts", "__pycache__", ".pytest_cache", ".ruff_cache", ".mypy_cache"}
GENERATED_SUFFIXES = {".iso", ".qcow2", ".pyc", ".pyo", ".o", ".a", ".bc", ".ll"}


def clean_source_artifacts(root=ROOT, dry_run=False):
    removed = []
    def visit(directory):
        for path in sorted(directory.iterdir()):
            if path.name in {".git", "imports", "vendor"}:
                continue
            generated = (path.name in GENERATED_DIRS or path.name == "result" or path.name.startswith("result-")
                         or path.suffix in GENERATED_SUFFIXES)
            if generated:
                removed.append(path)
                if not dry_run:
                    if path.is_symlink() or path.is_file():
                        path.unlink()
                    elif path.is_dir():
                        shutil.rmtree(path)
            elif path.is_dir() and not path.is_symlink():
                visit(path)
    visit(root)
    return removed


def clean(dry_run=False):
    state = state_dir()
    volume = f"xos-nix-{state.name}"
    volume_exists = False
    if shutil.which("docker"):
        probe = subprocess.run(["docker", "volume", "inspect", volume], capture_output=True, timeout=10)
        volume_exists = probe.returncode == 0
        if volume_exists and not dry_run:
            active = subprocess.run(["docker", "ps", "--quiet", "--filter", f"volume={volume}"],
                                    capture_output=True, text=True, timeout=10)
            if active.stdout.strip():
                raise ValueError("XOS's private Nix volume is in use by an active build; stop that build before make clean")
    paths = clean_source_artifacts(ROOT, dry_run=dry_run)
    if volume_exists:
        print(f"{'Would remove' if dry_run else 'Removing'} private Nix volume: {volume}")
        if not dry_run:
            subprocess.run(["docker", "volume", "rm", volume], check=True)
    if state.exists():
        print(f"{'Would remove' if dry_run else 'Removing'} workspace state: {state}")
        if not dry_run:
            shutil.rmtree(state)
    for path in paths:
        status_line("SKIP" if dry_run else "DONE", str(path.relative_to(ROOT)), "would remove" if dry_run else "removed")
    print("Source, imported assets, declarations, lockfiles and dependency records preserved.")
    return 0
