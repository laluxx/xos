"""Import source configuration only; record provenance and dependency evidence."""
import ast
import hashlib
import json
import re
import shutil
from pathlib import Path

from .config import ROOT, load_manifest

GROUPS = ("hypr", "quickshell", "kitty", "emacs", "fish", "ghostty", "niri",
          "mpv", "fuzzel", "yazi", "btop", "cava", "gtk-3.0", "gtk-4.0", "qt6ct")
SKIP_DIRS = {".git", ".cache", "cache", "__pycache__", "node_modules", "elpa",
             "eln-cache", "straight", "auto-save-list", "url", "request", "eshell",
             "multisession", "transient", "luau-lsp", ".terminal-python", "venv", ".venv",
             "build", ".build", "dist", "CMakeFiles"}
EXTENSIONS = {".qml", ".js", ".mjs", ".cjs", ".py", ".sh", ".bash", ".fish", ".lua", ".fnl", ".c", ".h",
              ".el", ".scm", ".conf", ".ini", ".toml", ".json", ".yaml", ".yml",
              ".css", ".rasi", ".svg", ".png", ".webp", ".jpg", ".jpeg", ".glsl",
              ".frag", ".vert", ".qsb", ".desktop", ".xml", ".txt", ".md", ".org"}
STATE_NAMES = {"history", "fish_variables", "bookmarks.eld", "places.eld", "recentf.eld",
               "projects.eld", "tramp", ".org-id-locations", ".lsp-session-v1"}
KNOWN_COMMANDS = {
    "Hyprland": "hyprland", "hyprctl": "hyprland", "qs": "quickshell",
    "quickshell": "quickshell", "kitty": "kitty", "emacs": "emacs-pgtk",
    "weston": "weston", "grim": "grim", "slurp": "slurp", "wl-copy": "wl-clipboard",
    "wl-paste": "wl-clipboard", "wpctl": "wireplumber", "pactl": "pulseaudio",
    "playerctl": "playerctl", "brightnessctl": "brightnessctl", "hyprpicker": "hyprpicker",
    "hyprsunset": "hyprsunset", "hypridle": "hypridle", "hyprlock": "hyprlock",
    "swww": "swww", "mpv": "mpv", "ffmpeg": "ffmpeg", "ffprobe": "ffmpeg",
    "cava": "cava", "nmcli": "networkmanager", "bluetoothctl": "bluez",
    "notify-send": "libnotify", "fuzzel": "fuzzel", "rofi": "rofi",
    "yazi": "yazi", "btop": "btop", "rg": "ripgrep", "fd": "fd", "git": "git",
    "curl": "curl", "jq": "jq", "python3": "python3", "bash": "bash",
    "fish": "fish", "nix": "nix", "make": "gnumake", "qemu-system-x86_64": "qemu",
    "virsh": "libvirt", "virt-manager": "virt-manager", "xdg-open": "xdg-utils",
    "aplay": "alsa-utils", "arecord": "alsa-utils", "pw-record": "pipewire",
    "pw-play": "pipewire", "wl-screenrec": "wl-screenrec", "wf-recorder": "wf-recorder",
    "wtype": "wtype", "ydotool": "ydotool", "socat": "socat", "bc": "bc",
    "fc-list": "fontconfig", "fc-match": "fontconfig", "inotifywait": "inotify-tools",
    "convert": "imagemagick", "magick": "imagemagick", "tesseract": "tesseract",
    "gsettings": "glib", "busctl": "systemd", "systemctl": "systemd",
    "loginctl": "systemd", "journalctl": "systemd", "lsblk": "util-linux",
    "findmnt": "util-linux", "udevadm": "systemd", "upower": "upower",
    "nvidia-smi": "linuxPackages.nvidia_x11", "pacman": None, "yay": None,
    "paru": None, "sudo": "sudo", "pkexec": "polkit", "chafa": "chafa",
}


def allowed_file(relative):
    if any(part in SKIP_DIRS for part in relative.parts):
        return False
    name = relative.name
    if (name in STATE_NAMES or name.startswith((".", "#")) or name.endswith(("~", ".elc", ".pyc"))
            or re.search(r"(?i)(secret|credential|token|password|authinfo|cookie|private\.key)", name)):
        return False
    return relative.suffix.lower() in EXTENSIONS or name in {"qmldir", "Makefile", "LICENSE", "COPYING", "config"}


def import_configs(root=ROOT, source=None):
    source = Path.home() / ".config" if source is None else source
    destination = root / "imports"
    # Never overwrite manual edits. Explicitly remove a snapshot to import it again.
    if (root / "imports.json").exists() or destination.exists():
        raise ValueError("imports already exist; edit them locally or move imports/ and imports.json before reimporting")
    entries, skipped = [], []
    for group in GROUPS:
        origin = source / group
        if not origin.is_dir():
            continue
        for path in sorted(origin.rglob("*")):
            relative = path.relative_to(origin)
            if not path.is_file() or not allowed_file(relative):
                continue
            if path.is_symlink() or path.stat().st_size > 2 * 1024 * 1024:
                skipped.append(f"{group}/{relative}")
                continue
            target = destination / group / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
            target.chmod(0o755 if path.stat().st_mode & 0o111 else 0o644)
            entries.append({"path": target.relative_to(root).as_posix(),
                            "source": f"~/.config/{group}/{relative.as_posix()}",
                            "sha256": hashlib.sha256(target.read_bytes()).hexdigest()})
    record = {"schema": 1, "policy": "source-only snapshot; secrets, caches, histories, symlinks and files over 2 MiB excluded",
              "files": entries, "skipped": skipped}
    (root / "imports.json").write_text(json.dumps(record, indent=2) + "\n")
    return record


def verify_imports(root=ROOT):
    record = json.loads((root / "imports.json").read_text())
    errors = []
    for entry in record["files"]:
        relative = Path(entry["path"])
        path = root / relative
        if relative.is_absolute() or ".." in relative.parts or relative.parts[0] != "imports":
            errors.append(f"invalid import path: {relative}")
        elif entry.get("status") == "deleted":
            if path.exists():
                errors.append(f"unexpected restored file: {relative}")
        elif not path.is_file():
            errors.append(f"missing: {relative}")
        elif hashlib.sha256(path.read_bytes()).hexdigest() != entry["sha256"]:
            errors.append(f"changed: {relative}")
    return errors


def refresh_imports(root=ROOT):
    path = root / "imports.json"
    if not path.exists():
        return
    record = json.loads(path.read_text())
    seen = set()
    for entry in record["files"]:
        seen.add(entry["path"])
        relative = Path(entry["path"])
        if relative.is_absolute() or ".." in relative.parts or relative.parts[0] != "imports":
            raise ValueError(f"invalid import path: {relative}")
        source = root / relative
        entry.setdefault("original_sha256", entry["sha256"])
        entry["sha256"] = hashlib.sha256(source.read_bytes()).hexdigest() if source.is_file() else None
        entry["status"] = ("deleted" if entry["sha256"] is None else
                           "original" if entry["sha256"] == entry["original_sha256"] else "modified")
    for source in sorted((root / "imports").rglob("*")):
        relative = source.relative_to(root).as_posix()
        if source.is_file() and relative not in seen and not source.is_symlink():
            record["files"].append({"path": relative, "source": None, "original_sha256": None,
                                    "sha256": hashlib.sha256(source.read_bytes()).hexdigest(), "status": "added"})
    record["files"].sort(key=lambda entry: entry["path"])
    path.write_text(json.dumps(record, indent=2) + "\n")


def inventory(root=ROOT):
    manifest_path = root / "xos.json"
    manifest = load_manifest(root) if manifest_path.exists() else {"packages": []}
    declared = {p["nix"] for p in manifest["packages"]}
    detected, emacs = {}, {}
    known_pattern = re.compile(r"(?<![\w-])(" + "|".join(map(re.escape, KNOWN_COMMANDS)) + r")(?![\w-])")
    scan = root / "imports" if (root / "imports").exists() else root
    for path in sorted(scan.rglob("*")):
        if not path.is_file() or path.suffix not in {".qml", ".js", ".py", ".sh", ".conf", ".el", ".fish", ".lua"}:
            continue
        text = path.read_text(errors="replace")
        location = path.relative_to(root).as_posix()
        commands = set()
        # Literal process argv and executable references. Evidence, not a dependency solver.
        commands.update(re.findall(r'(?:command\s*:|exec\s*=|exec-once\s*=)\s*\[?\s*["\']?([\w./-]+)', text))
        commands.update(known_pattern.findall(text))
        for command in commands:
            command = Path(command).name
            if command in {"sh", "env", "true", "false", "echo", "test", "if", "function", "return", "export", "local", "set"}:
                continue
            if command:
                detected.setdefault(command, set()).add(location)
        if path.suffix == ".el":
            for package in re.findall(r"\(use-package\s+([A-Za-z0-9_+-]+)", text):
                emacs.setdefault(package, set()).add(location)
    results = []
    for command, evidence in sorted(detected.items()):
        nix = KNOWN_COMMANDS.get(command)
        results.append({"command": command, "nix": nix,
                        "status": "declared" if nix in declared else "review",
                        "evidence": sorted(evidence)})
    inputs = {}
    lock = root / "flake.lock"
    if lock.exists():
        nodes = json.loads(lock.read_text())["nodes"]
        inputs = {name: node["locked"] for name, node in nodes.items() if "locked" in node}
    native = json.loads((root / "native-tools.json").read_text()) if (root / "native-tools.json").exists() else {}
    builder = json.loads((root / "builder.json").read_text()) if (root / "builder.json").exists() else {}
    return {"schema": 1, "inputs": inputs, "native": native, "builder": builder, "system": manifest["packages"],
            "build": [{"command": command, "nix": nix} for command, nix in
                      [("make", "gnumake"), ("python3", "python3"), ("nix", "nix"),
                       ("qemu-system-x86_64", "qemu")]],
            "detected": results,
            "emacs": [{"name": name, "status": "review: imported use-package declaration; not automatically fetched",
                       "evidence": sorted(evidence)} for name, evidence in sorted(emacs.items())],
            "scope": "Declared packages plus static executable/use-package evidence. Transitive Nix closure is emitted after image build; review entries are not installed automatically."}


def write_inventory(root=ROOT):
    refresh_imports(root)
    data = inventory(root)
    (root / "dependencies.json").write_text(json.dumps(data, indent=2) + "\n")
    return data
