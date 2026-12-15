#!/usr/bin/env python3
"""Inspect or explicitly install the three requested compositor shortcuts.

No persistent compositor file is rewritten. The path-qualified IPC command
selects the active top-level configuration, never the nested Caelestia tree.
"""
import argparse
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
ACTIONS = {"X": ("launch",), "C": ("toggle", "session"), "D": ("desktop",)}
DESCRIPTIONS = {"X": "Quickshell · Open applications (direct IPC)",
                "C": "Quickshell · Session (direct IPC)",
                "D": "Quickshell · Desktop focus (direct IPC)"}
NATIVE = {"X": "Shell · Open the launcher", "C": "Session · Session menu", "D": "Shell · Toggle desktop focus"}


def run(*args):
    return subprocess.run(args, text=True, capture_output=True, timeout=8, check=False)


def successful(result):
    return result.returncode == 0 and result.stdout.strip().lower() == "ok"


def ipc_command(qs, *action):
    return shlex.join([qs, "-p", str(ROOT / "shell.qml"), "ipc", "call", "panel", *action])


def inspect_binds():
    result = run("hyprctl", "binds", "-j")
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or result.stdout.strip())
    rows = json.loads(result.stdout)
    if not isinstance(rows, list):
        raise RuntimeError("hyprctl did not return a bind list")
    return rows


def matching(rows, key):
    return [row for row in rows if row.get("modmask") == 64
            and str(row.get("key", "")).upper() == key
            and row.get("submap", "") in ("", "default", None)]


def owned(row, key, qs):
    return ((row.get("dispatcher") == "__lua" and row.get("description") == DESCRIPTIONS[key])
            or (row.get("dispatcher") == "exec"
                and row.get("arg") == ipc_command(qs, *ACTIONS[key])))


def report(rows, qs):
    all_ready = True
    for key in ACTIONS:
        hits = matching(rows, key)
        if not hits:
            print(f"  MISSING  SUPER+{key}")
            all_ready = False
            continue
        for row in hits:
            description = row.get("description", "")
            print(f"  SUPER+{key}  {row.get('dispatcher', '?')} {row.get('arg', '')}  {description}")
        if len(hits) != 1 or not owned(hits[0], key, qs):
            all_ready = False
            if len(hits) > 1:
                print("    CONFLICT: multiple bindings")
            elif hits[0].get("description") == NATIVE[key]:
                print("    Native profile binding; verify that the shortcut is dispatched.")
            else:
                print("    Not the path-qualified shell action binding.")
    return all_ready


def lua_source(rows, qs):
    lines = []
    for key, action in ACTIONS.items():
        # Hyprland unbind is case-sensitive. Include the registered spelling
        # as well as the conventional spelling, without touching other chords.
        hits = matching(rows, key)
        spellings = {key, key.lower(), *(str(r["key"]) for r in hits)} if hits else set()
        for spelling in sorted(spellings):
            lines.append(f'hl.unbind({json.dumps("SUPER + " + spelling)})')
        command = json.dumps(ipc_command(qs, *action), ensure_ascii=False)
        description = json.dumps(DESCRIPTIONS[key], ensure_ascii=False)
        lines.append(f'hl.bind("SUPER + {key}", hl.dsp.exec_cmd({command}), '
                     f'{{ description = {description} }})')
    return "\n".join(lines)


def apply(rows, qs):
    # A generic unbind may affect the same chord in another submap on some
    # compositor versions. Refuse rather than damage a modal keymap.
    scoped = [row for row in rows if row.get("modmask") == 64
              and str(row.get("key", "")).upper() in ACTIONS
              and row.get("submap", "") not in ("", "default", None)]
    if scoped:
        raise RuntimeError("SUPER+X/C/D also occur in a named submap; edit the default bindings manually")
    probe = run("hyprctl", "eval", 'assert(type(hl.bind) == "function")')
    if successful(probe):
        result = run("hyprctl", "eval", lua_source(rows, qs))
        if not successful(result):
            raise RuntimeError("Lua bind update failed: " + result.stdout + result.stderr)
        return
    # Older hyprlang provider. Do not fall through if a Lua update fails.
    for key, action in ACTIONS.items():
        for spelling in sorted({str(r["key"]) for r in matching(rows, key)}):
            result = run("hyprctl", "keyword", "unbind", f"SUPER,{spelling}")
            if not successful(result):
                raise RuntimeError("unbind failed: " + result.stdout + result.stderr)
        result = run("hyprctl", "keyword", "bindd", f"SUPER,{key},{DESCRIPTIONS[key]},exec,{ipc_command(qs, *action)}")
        if not successful(result):
            raise RuntimeError("bind failed: " + result.stdout + result.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apply", action="store_true", help="replace only SUPER+X/C/D in the running compositor")
    args = parser.parse_args()
    qs = shutil.which("qs") or shutil.which("quickshell")
    if not qs or not shutil.which("hyprctl") or not os.environ.get("HYPRLAND_INSTANCE_SIGNATURE"):
        print("  SKIP     Quickshell/Hyprland session unavailable")
        return 1 if args.apply else 0
    try:
        state = run(qs, "-p", str(ROOT / "shell.qml"), "ipc", "call", "panel", "state")
        try:
            payload = json.loads(state.stdout.strip().splitlines()[-1])
        except (ValueError, IndexError):
            payload = {}
        if state.returncode != 0 or not payload.get("ok"):
            raise RuntimeError("top-level IPC not ready; reload your running shell first: "
                               + (state.stderr.strip() or state.stdout.strip()))
        print("  IPC      " + json.dumps(payload, ensure_ascii=False))
        rows = inspect_binds()
        ready = report(rows, qs)
        if args.apply and not ready:
            print("  APPLY    replacing only SUPER+X, SUPER+C and SUPER+D for this session")
            apply(rows, qs)
            ready = report(inspect_binds(), qs)
            if not ready:
                raise RuntimeError("binding verification failed; inspect hyprctl binds")
        if args.apply:
            print("  OK       all three bindings verified; a compositor reload may reset them")
        return 0 if ready or not args.apply else 1
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as error:
        print(f"  ERROR    {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
