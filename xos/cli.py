"""The implementation behind make doctor, run, check, and test."""
import argparse
import json
import os
import subprocess
import sys
import tempfile
import signal

from .backend import boot_vm, build, nix_command, state_dir, system_plan
from .config import ROOT
from .doctor import doctor
from .inventory import import_configs, write_inventory
from .ui import menu, welcome
from .parallel import budget, nix_parallel_args
from .process import Job, run_batch, run_logged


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
    actions.add_argument("--package-plan", nargs=2, metavar=("FROM", "TO"), help="preview declared package changes between two locked Monad profiles")
    actions.add_argument("--build-preview", choices=["iso", "vm", "playground"], help="Nix dry-run: show missing builds and downloads")
    actions.add_argument("--build-profile", action="store_true", help="read the versioned build performance journal")
    actions.add_argument("--disks", action="store_true", help="read-only inventory of disk devices and mounted filesystems")
    actions.add_argument("--verify-iso", action="store_true", help="verify the checksum of built live media")
    actions.add_argument("--diagnose-monad", action="store_true", help="compile system and profile declarations independently; preserve failures")
    actions.add_argument("--configure", action="store_true", help="compile the canonical Monad system declaration")
    actions.add_argument("--toolchain", metavar="MONAD", help="select a working local Monad compiler")
    actions.add_argument("--snapshot-monad", metavar="CHECKOUT", help="pin a source-only Monad toolchain snapshot")
    actions.add_argument("--build-monad", action="store_true", help="build and privately install the pinned Monad toolchain")
    run.add_argument("--json", action="store_true", help="machine-readable --plan or --package-plan output")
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
    choices.add_argument("--web", action="store_true", help="native HTTP and headless browser profile regression")
    choices.add_argument("--wayland", action="store_true", help="mandatory headless desktop integration only")
    choices.add_argument("--iso-boot", action="store_true", help="boot the verified ISO in diskless QEMU with a bounded serial readiness test")
    choices.add_argument("--emacs", action="store_true", help="run the editor integration ERT suite")
    choices.add_argument("--docker", action="store_true", help="run the pinned Docker builder smoke test")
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
    if args.web:
        from .webtest import run
        return run()
    if args.iso_boot:
        return run_logged([sys.executable, '-u', '-B', '-m', 'xos.iso_boot'], 'TEST LIVE ISO', state_dir()/'logs/iso-boot.log', cwd=ROOT)
    if args.emacs:
        return run_logged(['emacs', '--batch', '-Q', '-L', str(ROOT/'desktop'), '-l', str(ROOT/'tests/test-journal.el'), '-f', 'ert-run-tests-batch-and-exit'], 'TEST EDITOR', state_dir()/'logs/emacs-test.log', cwd=ROOT)
    if args.docker:
        from .backend import container_smoke
        return container_smoke()
    if args.vm:
        return run_logged(nix_command() + ["build", "--no-update-lock-file", "--print-build-logs", "--log-format", "internal-json"] + nix_parallel_args() + [
                                           f"path:{ROOT}#checks.x86_64-linux.desktop-boot", "--no-link"],
                          "TEST DESKTOP BOOT", state_dir() / "logs/desktop-boot.log")
    if not args.wayland:
        # Each module is an isolated shard; preserve unittest semantics and fail on an empty pattern.
        paths = sorted((ROOT / "tests").glob(args.pattern))
        if not paths:
            raise ValueError(f"no test files match {args.pattern!r}")
        # Test subprocesses must not inherit the public workspace lock/state.
        from .monad import configured_compiler
        compiler = configured_compiler()
        with tempfile.TemporaryDirectory(prefix='xos-tests-') as scratch:
            jobs = []
            for path in paths:
                if not path.is_file():
                    continue
                env = dict(os.environ, XDG_STATE_HOME=os.path.join(scratch, path.stem))
                if compiler is not None:
                    env['MONAD_COMPILER'] = str(compiler)
                jobs.append(Job(path.stem, [sys.executable, '-u', '-B', '-m', 'unittest', 'discover', '-s', 'tests', '-p', path.name, '-v'],
                                state_dir() / 'logs' / f'{path.stem}.log', ROOT, env))
            if not jobs:
                raise ValueError('no test files selected')
            result = run_batch(jobs, budget())
        if result or args.unit:
            return result
    from .wayland import headless_test
    return headless_test()


def run(args):
    if args.build_preview:
        from .backend import preview
        return preview(args.build_preview)
    if args.build_profile:
        from .profiling import report
        return report(state_dir(), args.json)
    if args.disks or args.verify_iso:
        from .readiness import print_readiness
        return print_readiness('disks' if args.disks else 'iso', args.json)
    if args.diagnose_monad:
        from .monad import diagnose_declarations
        return diagnose_declarations()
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
    if args.package_plan:
        from .package_plan import package_plan, print_plan
        plan = package_plan(*args.package_plan)
        if args.json:
            print(json.dumps(plan, indent=2))
        else:
            print_plan(plan)
        return 0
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
        result = run_logged(nix_command(writable=True) + ["flake", "update", "--flake", f"path:{ROOT}"], "UPDATE LOCK (explicit)", state_dir() / "logs/lock.log", cwd=ROOT)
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
    return menu({"1": lambda: main(["run", "--plan"]),
                 "2": lambda: main(["test", "--wayland"]), "3": lambda: main(["run", "--playground"]),
                 "4": lambda: main(["run", "--iso"]), "5": lambda: main(["run", "--build"]),
                 "6": lambda: main(["run", "--vm"]), "d": lambda: main(["doctor"]), "c": lambda: main(["check"]),
                 "i": lambda: print("Snapshots: imports/\nProvenance: imports.json\nReview dependencies.json; active ports: desktop/ and nix/desktop.nix") or 0})


def parse_arguments(argv=None):
    argument_parser = parser()
    args = argument_parser.parse_args(argv)
    if args.command == "run":
        if args.json and not (args.plan or args.package_plan or args.build_profile or args.disks or args.verify_iso):
            argument_parser.error("--json requires a read-only report action")
        if args.local and not args.playground:
            argument_parser.error("--local requires --playground")
    return args


def dispatch(args):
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
    def interrupt(signum, frame):
        raise KeyboardInterrupt
    previous = signal.signal(signal.SIGTERM, interrupt)
    try:
        return _main(argv)
    except KeyboardInterrupt:
        print("\nXOS / interrupted", file=sys.stderr)
        return 130
    finally:
        signal.signal(signal.SIGTERM, previous)


def _main(argv=None):
    arguments = sys.argv[1:] if argv is None else argv
    args = parse_arguments(arguments)
    if args.command == "doctor" or (args.command == "run" and (args.build_profile or args.disks)):
        return dispatch(args)
    # The dashboard is idle until a choice is made. Each selected workflow
    # acquires its own guard instead of holding a shared lock while prompting.
    if args.command == "run" and not mutates_workspace(arguments) and not (args.plan or args.package_plan or args.build_profile or args.disks or args.verify_iso or args.build_preview):
        return dispatch(args)
    from .runtime import workspace_guard
    try:
        guard = workspace_guard(cleanup=True) if args.command == "clean" and not args.dry_run else workspace_guard(exclusive=mutates_workspace(arguments))
        with guard:
            return dispatch(args)
    except ValueError as error:
        print(f"XOS / {error}", file=sys.stderr)
        return 1


def mutates_workspace(arguments):
    if arguments[0] == "clean":
        return "--dry-run" not in arguments
    if arguments[0] != "run":
        return False
    flags = {arg.split("=", 1)[0] for arg in arguments[1:]}
    return bool(flags & {"--configure", "--diagnose-monad", "--snapshot-monad", "--build-monad", "--toolchain", "--lock", "--import-configs", "--dependencies", "--brand-imports", "--native-tools", "--build", "--iso", "--vm", "--playground"})
