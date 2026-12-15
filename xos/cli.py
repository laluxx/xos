"""The implementation behind make doctor, run, check, and test."""
import argparse
import json
import os
import subprocess
import sys

from .backend import boot_vm, build, nix_command, state_dir, system_plan
from .config import ROOT
from .doctor import doctor
from .inventory import import_configs, write_inventory
from .ui import menu, welcome


def parser():
    root = argparse.ArgumentParser(description="XOS / a desktop you can rebuild")
    commands = root.add_subparsers(dest="command", required=True)
    run = commands.add_parser("run", help="pixel dashboard, image emitter and local playground")
    actions = run.add_mutually_exclusive_group()
    for flag, help_text in [
        ("plan", "show the declared system without changing the host"),
        ("build", "build the locked desktop VM"),
        ("vm", "build and boot the locked desktop VM"),
        ("iso", "emit a branded bootable live ISO and checksum"),
        ("playground", "launch a nested Wayland desktop"),
        ("native-tools", "build a private pinned Wayland compatibility library for host-tool tests"),
        ("brand-imports", "apply XOS branding to imported source and refresh provenance"),
        ("lock", "explicitly update and store the Nix input lock"),
        ("import-configs", "snapshot source configs once; never overwrite local edits"),
        ("dependencies", "regenerate the JSON dependency inventory")]:
        actions.add_argument(f"--{flag}", action="store_true", help=help_text)
    actions.add_argument("--configure", action="store_true", help="compile the canonical Monad system declaration")
    actions.add_argument("--toolchain", metavar="MONAD", help="select a working local Monad compiler")
    actions.add_argument("--snapshot-monad", metavar="CHECKOUT", help="pin a source-only Monad toolchain snapshot")
    actions.add_argument("--build-monad", action="store_true", help="build and privately install the pinned Monad toolchain")
    run.add_argument("--json", action="store_true", help="machine-readable --plan output")
    run.add_argument("--local", action="store_true", help="use host tools for --playground (unpinned)")
    run.add_argument("--no-animation", action="store_true", help="disable pixel reveal")
    doc = commands.add_parser("doctor", help="read-only environment diagnosis")
    doc.add_argument("--json", action="store_true")
    checks = commands.add_parser("check", help="validate source and evaluate locked Nix outputs")
    checks.add_argument("--offline", action="store_true", help="source checks only; no Nix evaluation")
    tests = commands.add_parser("test", help="headless regression and Wayland integration tests")
    tests.add_argument("--pattern", default="test_*.py", help="unittest file pattern for a focused regression run")
    choices = tests.add_mutually_exclusive_group()
    choices.add_argument("--unit", action="store_true", help="portable regression suite only")
    choices.add_argument("--wayland", action="store_true", help="mandatory headless desktop integration only")
    choices.add_argument("--vm", action="store_true", help="build the full NixOS boot regression")
    serve = commands.add_parser("serve", help="serve the Monad profile website locally")
    serve.add_argument("--port", type=int, default=8080)
    cleaning = commands.add_parser("clean", help="deep clean workspace artifacts and private build state")
    cleaning.add_argument("--dry-run", action="store_true", help="show cleanup paths without deleting anything")
    return root


def playground(local=False):
    if local:
        from .wayland import local_playground
        return local_playground()
    code = build("playground")
    if code:
        return code
    return subprocess.call([str(state_dir() / "result-playground/bin/xos-playground")])


def tests(args):
    if args.vm:
        from .process import run_logged
        return run_logged(nix_command() + ["build", "--no-update-lock-file", "--max-jobs", "2", "--cores", "2",
                                           f"path:{ROOT}#checks.x86_64-linux.desktop-boot", "--no-link"],
                          "TEST DESKTOP BOOT", state_dir() / "logs/desktop-boot.log")
    if not args.wayland:
        result = subprocess.call([sys.executable, "-B", "-m", "unittest", "discover", "-s", "tests", "-p", args.pattern, "-v"], cwd=ROOT)
        if result or args.unit:
            return result
    from .wayland import headless_test
    return headless_test()


def run(args):
    if args.snapshot_monad:
        from .toolchain import snapshot_toolchain
        return snapshot_toolchain(args.snapshot_monad)
    if args.build_monad:
        from .toolchain import build_toolchain
        return build_toolchain()
    if args.toolchain:
        from .monad import set_toolchain
        return set_toolchain(args.toolchain)
    if args.configure:
        from .monad import configure
        return configure()
    if args.plan:
        plan = system_plan()
        if args.json:
            print(json.dumps(plan, indent=2))
        else:
            print(f"XOS / {plan['version']} / {plan['system']}\n")
            for package in plan["packages"]:
                print(f"  {package['nix']:28} {package['role']}")
            print(f"\nOutputs: {', '.join(plan['outputs'])}\nState: {plan['state']}\n{plan['stage']}")
        return 0
    if args.build:
        return build("vm")
    if args.vm:
        return boot_vm()
    if args.iso:
        return build("iso")
    if args.playground:
        return playground(args.local)
    if args.native_tools:
        from .native import prepare_native
        return prepare_native()
    if args.brand_imports:
        from .branding import brand_imports
        return brand_imports()
    if args.lock:
        result = subprocess.call(nix_command(writable=True) + ["flake", "update", "--flake", f"path:{ROOT}"], cwd=ROOT)
        if not result:
            write_inventory()
        return result
    if args.import_configs:
        record = import_configs()
        write_inventory()
        print(f"Stored {len(record['files'])} source files in imports/; provenance in imports.json")
        return 0
    if args.dependencies:
        data = write_inventory()
        print(f"Stored dependencies.json: {len(data['system'])} declared, {len(data['detected'])} detected commands, {len(data['emacs'])} Emacs declarations")
        return 0
    welcome(not args.no_animation)
    if not sys.stdin.isatty() or not sys.stdout.isatty():
        return 0
    from .checks import check
    from .wayland import headless_test
    return menu({"1": lambda: run(parser().parse_args(["run", "--plan"])),
                 "2": headless_test, "3": playground, "4": lambda: build("iso"),
                 "5": lambda: build("vm"), "6": boot_vm, "d": doctor, "c": check,
                 "i": lambda: print("Snapshots: imports/\nProvenance: imports.json\nReview dependencies.json; active ports: desktop/ and nix/desktop.nix") or 0})


def dispatch(argv=None):
    argument_parser = parser()
    args = argument_parser.parse_args(argv)
    if args.command == "run":
        if args.json and not args.plan:
            argument_parser.error("--json requires --plan")
        if args.local and not args.playground:
            argument_parser.error("--local requires --playground")
    try:
        if args.command == "run":
            return run(args)
        if args.command == "doctor":
            return doctor(args.json)
        if args.command == "check":
            from .checks import check
            return check(args.offline)
        if args.command == "test":
            return tests(args)
        if args.command == "serve":
            from .website import serve
            return serve(args.port)
        if args.command == "clean":
            from .clean import clean
            return clean(args.dry_run)
    except KeyboardInterrupt:
        print("\nXOS / interrupted", file=sys.stderr)
        return 130
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f"XOS / {error}\nRun make doctor for environment details.", file=sys.stderr)
        return 1
    return 0


def main(argv=None):
    arguments = sys.argv[1:] if argv is None else argv
    if not arguments or "--help" in arguments or arguments[0] == "doctor":
        return dispatch(arguments)
    from .runtime import workspace_guard
    try:
        with workspace_guard(exclusive=arguments[0] == "clean" and "--dry-run" not in arguments):
            return dispatch(arguments)
    except ValueError as error:
        print(f"XOS / {error}", file=sys.stderr)
        return 1
