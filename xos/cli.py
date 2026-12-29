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
from .ui import compilation_buffer, menu, welcome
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
    actions.add_argument("--build-graph", choices=["iso", "vm", "playground"], help="inspect the resolved Nix build-time derivation graph")
    actions.add_argument("--package-search", metavar="QUERY", help="search locked Monad package declarations")
    actions.add_argument("--package-info", metavar="PACKAGE", help="inspect exact declared package membership")
    actions.add_argument("--build-why", nargs=2, metavar=("OUTPUT", "DERIVATION"), help="explain a build-time dependency path")
    actions.add_argument("--build-timings", action="store_true", help="summarize observed build journal timings")
    actions.add_argument("--benchmark-plan", type=int, metavar="RUNS", help="measure repeated fresh read-only plan processes (1–20)")
    actions.add_argument("--refresh-current", action="store_true", help="replace the unedited desktop snapshot with this machine's current desktop")
    actions.add_argument("--capture-current", action="store_true", help="capture current desktop sources and visual preferences without replacing imports")
    actions.add_argument("--install-targets", action="store_true", help="read-only laptop disk suggestions")
    actions.add_argument("--configure-installer", action="store_true", help="compile Monad installation policy")
    actions.add_argument("--configure-carried", action="store_true", help="record which desktop packages the public cache serves")
    actions.add_argument("--ci-status", action="store_true", help="latest CI ID and gate result")
    actions.add_argument("--install-demo", action="store_true", help="visible disposable live installation; no host disk")
    actions.add_argument("--build-profile", action="store_true", help="read the versioned build performance journal")
    actions.add_argument("--recipe-plan", choices=["minimal", "details"], help="compile and inspect an experimental Monad source recipe")
    actions.add_argument("--recipe-build", choices=["minimal", "details"], help="realize and check a pinned source recipe without installation")
    actions.add_argument("--service-plan", action="store_true", help="project locked Monad service flags onto backend units")
    actions.add_argument("--service-status", action="store_true", help="observe selected units in host system and user managers")
    actions.add_argument("--service-journal", metavar="SCOPE:UNIT", help="explicit read-only current-boot journal query")
    actions.add_argument("--hardware", action="store_true", help="observe host hardware and profile service status")
    actions.add_argument("--install-plan", metavar="DISK", help="non-executable installation preview for an explicit whole disk")
    actions.add_argument("--record-install-plan", metavar="DISK", help="record a non-executable plan in the private evidence journal")
    actions.add_argument("--store-check", choices=["iso", "vm", "playground", "install-lab"], help="verify exact result registration in the selected Nix store")
    actions.add_argument("--store-trust", choices=["iso", "vm", "playground", "install-lab"], help="verify recursive Nix trust policy, without hashing contents")
    actions.add_argument("--retain-result", choices=["iso", "vm", "playground", "install-lab"], help="register a separate persistent root for an existing result")
    actions.add_argument("--source-inputs", action="store_true", help="audit runtime and workshop source identities")
    actions.add_argument("--store-roots", action="store_true", help="inspect profile and builder-specific result links without contacting the store")
    actions.add_argument("--save-release", action="store_true", help="retain a firmware and installation-tested ISO outside build cleanup")
    actions.add_argument("--stick-log", nargs="?", const="last", metavar="USB-ID", help="read the log a stick recorded while starting a real machine")
    actions.add_argument("--write-stick", nargs="?", const="last", metavar="USB-ID", help="erase one USB stick by its /dev/disk/by-id name (default: the last verified one) and write the qualified image")
    actions.add_argument("--release-history", action="store_true", help="inspect retained ISO rollback checkpoints")
    actions.add_argument("--generation-history", action="store_true", help="inspect durable disposable-VM generation evidence")
    actions.add_argument("--install-journal", action="store_true", help="read verified installation plan records")
    actions.add_argument("--disks", action="store_true", help="read-only inventory of disk devices and mounted filesystems")
    actions.add_argument("--verify-iso", action="store_true", help="verify the checksum of built live media")
    actions.add_argument("--diagnose-monad", action="store_true", help="compile system and profile declarations independently; preserve failures")
    actions.add_argument("--configure", action="store_true", help="compile the canonical Monad system declaration")
    actions.add_argument("--optimise-cache", action="store_true", help="deduplicate the private container store without garbage collection")
    actions.add_argument("--reference", action="store_true", help="capture a private, read-only Impasto reference inventory")
    actions.add_argument("--reference-frame", action="store_true", help="inspect and close one temporary reference frame from the existing Emacs daemon")
    actions.add_argument("--toolchain", metavar="MONAD", help="select a working local Monad compiler")
    actions.add_argument("--snapshot-monad", metavar="CHECKOUT", help="pin a source-only Monad toolchain snapshot")
    actions.add_argument("--build-monad", action="store_true", help="build and privately install the pinned Monad toolchain")
    run.add_argument("--json", action="store_true", help="machine-readable --plan or --package-plan output")
    run.add_argument("--local", action="store_true", help="use host tools for --playground (unpinned)")
    run.add_argument("--no-animation", action="store_true", help="disable pixel reveal")
    doc = commands.add_parser("doctor", help="read-only environment diagnosis")
    doc.add_argument("--json", action="store_true")
    checks = commands.add_parser("check", help="validate source and evaluate locked Nix outputs")
    check_actions = checks.add_mutually_exclusive_group()
    check_actions.add_argument("--ci", action="store_true", help="portable CI quality gate")
    check_actions.add_argument("--workflows", action="store_true", help="locked Actionlint validation")
    check_actions.add_argument("--offline", action="store_true", help="source checks only; no Nix evaluation")
    tests = commands.add_parser("test", help="headless regression and Wayland integration tests")
    tests.add_argument("--pattern", default="test_*.py", help="unittest file pattern for a focused regression run")
    choices = tests.add_mutually_exclusive_group()
    choices.add_argument("--runtime-package", action="store_true", help="execute the pinned packaged CLI against read-only source")
    choices.add_argument("--machine-policy", action="store_true", help="evaluate custom machine policy through real desktop and installer modules")
    choices.add_argument("--source-cache", action="store_true", help="verify actual locked ISO derivation identity under source changes")
    choices.add_argument("--unit", action="store_true", help="portable regression suite only")
    choices.add_argument("--personal-wayland", action="store_true", help="headless current desktop parity integration")
    choices.add_argument("--first-boot-wifi", action="store_true", help="join a simulated WPA2 network from the installer screen by keyboard")
    choices.add_argument("--laptop-vm", action="store_true", help="install the release ISO onto a disposable UEFI disk and verify its desktop")
    choices.add_argument("--personal-policy", action="store_true", help="check selected live/installed service policy and compression memory budget")
    choices.add_argument("--personal-pokeget", action="store_true", help="build the pinned terminal fork and verify offline ban-list behavior")
    choices.add_argument("--personal-emacs", action="store_true", help="realize and check the captured editor version and native features")
    choices.add_argument("--plugins", action="store_true", help="realize pinned Personal plugins without building an ISO")
    choices.add_argument("--web", action="store_true", help="native HTTP and headless browser profile regression")
    choices.add_argument("--wayland", action="store_true", help="mandatory headless desktop integration only")
    choices.add_argument("--iso-boot", action="store_true", help="boot the verified ISO in diskless QEMU with a bounded serial readiness test")
    choices.add_argument("--iso-uefi", action="store_true", help="boot the verified ISO with private OVMF firmware")
    choices.add_argument("--emacs", action="store_true", help="run the editor integration ERT suite")
    choices.add_argument("--docker", action="store_true", help="run the pinned Docker builder smoke test")
    choices.add_argument("--installer-ui", action="store_true", help="headless installation island protocol test")
    choices.add_argument("--installer-live", action="store_true", help="actual disposable installation retaining live desktop")
    choices.add_argument("--install-vm", action="store_true", help="install and reboot a fresh disposable BIOS VM")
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
    from .backend import selected_builder, result_link, selected_manifest
    if selected_builder() != "native":
        raise ValueError("interactive playground requires native Nix; use --playground --local for host tools")
    code = build("playground", builder="native")
    if code:
        return code
    return subprocess.call([str(result_link(state_dir(), "playground", selected_manifest()["profile"], "native") / "bin/xos-playground")])


def tests(args):
    if args.machine_policy:
        from .backend import verify_machine_policy
        return verify_machine_policy()
    if args.personal_policy:
        targets=[f'path:{ROOT}#checks.x86_64-linux.{name}' for name in ('iso-resource-policy','personal-service-policy')]
        return run_logged(nix_command()+['build','--no-update-lock-file','--print-build-logs',
                          '--log-format','internal-json',*nix_parallel_args(),*targets,'--no-link'],
                          'TEST PERSONAL POLICY',state_dir()/'logs/personal-policy.log',cwd=ROOT)
    if args.personal_pokeget:
        return run_logged(nix_command()+['build','--no-update-lock-file','--print-build-logs',
                          '--log-format','internal-json',*nix_parallel_args(),
                          f'path:{ROOT}#personal-pokeget','--no-link'],
                          'TEST PERSONAL POKEGET',state_dir()/'logs/personal-pokeget.log',cwd=ROOT)
    if args.personal_emacs:
        return run_logged(nix_command()+['build','--no-update-lock-file','--print-build-logs',
                          '--log-format','internal-json',*nix_parallel_args(),
                          f'path:{ROOT}#personal-emacs','--no-link'],
                          'TEST PERSONAL EMACS',state_dir()/'logs/personal-emacs.log',cwd=ROOT)
    if args.plugins:
        return run_logged(nix_command()+['build','--no-update-lock-file','--print-build-logs',
                          '--log-format','internal-json',*nix_parallel_args(),
                          f'path:{ROOT}#personal-plugins','--no-link'],
                          'TEST PERSONAL PLUGINS',state_dir()/'logs/personal-plugins.log',cwd=ROOT)
    if args.laptop_vm:
        from .laptop_lab import exercise
        return exercise()
    if args.personal_wayland:
        from .wayland import personal_test
        return personal_test()
    if args.runtime_package:
        from .source_inputs import verify_runtime
        return verify_runtime()
    if args.installer_ui:
        from .installer_test import run
        return run()
    if args.installer_live:
        from .install_lab import run
        return run("live")
    if args.source_cache:
        from .source_inputs import verify_cache
        return verify_cache()
    if args.install_vm:
        from .install_lab import run
        return run()
    if args.web:
        from .webtest import run
        return run()
    if args.iso_boot or args.iso_uefi:
        mode = "uefi" if args.iso_uefi else "bios"
        return run_logged([sys.executable, '-u', '-B', '-m', 'xos.iso_boot', mode], f'TEST LIVE ISO {mode.upper()}', state_dir()/f'logs/iso-{mode}.log', cwd=ROOT)
    if args.emacs:
        if not (ROOT/'tests/test-journal.el').is_file():
            raise ValueError('editor regression requires the complete XOS workshop checkout')
        return run_logged(['emacs', '--batch', '-Q', '-L', str(ROOT/'desktop'), '-l', str(ROOT/'tests/test-journal.el'), '-f', 'ert-run-tests-batch-and-exit'], 'TEST EDITOR', state_dir()/'logs/emacs-test.log', cwd=ROOT)
    if args.docker:
        from .backend import container_smoke
        return container_smoke()
    if args.first_boot_wifi:
        return run_logged(nix_command() + ["build", "--no-update-lock-file", "--print-build-logs", "--log-format", "internal-json"] + nix_parallel_args() + [
                                           f"path:{ROOT}#checks.x86_64-linux.first-boot-wifi", "--no-link"],
                          "TEST FIRST BOOT WIFI", state_dir() / "logs/first-boot-wifi.log")
    if args.vm:
        return run_logged(nix_command() + ["build", "--no-update-lock-file", "--print-build-logs", "--log-format", "internal-json"] + nix_parallel_args() + [
                                           f"path:{ROOT}#checks.x86_64-linux.desktop-boot", "--no-link"],
                          "TEST DESKTOP BOOT", state_dir() / "logs/desktop-boot.log")
    if not args.wayland:
        # Each module is an isolated shard; preserve unittest semantics and fail on an empty pattern.
        paths = sorted((ROOT / "tests").glob(args.pattern))
        if not paths:
            raise ValueError(f"no test files match {args.pattern!r}; use a complete XOS workshop checkout for developer tests")
        # Test subprocesses must not inherit the public workspace lock/state.
        from .monad import configured_compiler
        compiler = configured_compiler()
        with tempfile.TemporaryDirectory(prefix='xos-tests-') as scratch:
            jobs = []
            for path in paths:
                if not path.is_file():
                    continue
                env = dict(os.environ, XDG_STATE_HOME=os.path.join(scratch, path.stem), XOS_COLOR="auto")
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
    if args.save_release or args.release_history:
        from .release_history import report
        return report(args.save_release,args.json)
    if args.optimise_cache:
        from .backend import optimise_cache
        return optimise_cache()
    if args.reference or args.reference_frame:
        from .reference import report
        return report(args.json,args.reference_frame)
    if args.capture_current:
        from .personal import capture
        capture()
        return 0
    if args.refresh_current:
        from .personal import refresh
        refresh()
        return 0
    if args.ci_status:
        from .ci import status
        return status(args.json)
    if args.stick_log:
        from .stick import read_log
        return read_log(args.stick_log)
    if args.write_stick:
        from .stick import write
        return write(args.write_stick)
    if args.configure_carried:
        from .carried import configure
        return configure()
    if args.install_targets or args.configure_installer:
        from .installer import configure, report
        return configure() if args.configure_installer else report(args.json)
    if args.install_demo:
        from .install_lab import run
        return run("demo")
    if args.source_inputs:
        from .source_inputs import report
        return report(args.json)
    if args.store_check or args.store_trust:
        from .store_roots import check
        return check(args.store_check or args.store_trust, bool(args.store_trust), args.json)
    if args.retain_result:
        from .store_roots import retain
        return retain(args.retain_result)
    if args.store_roots:
        from .store_roots import report
        return report(args.json)
    if args.generation_history:
        from .generations import report
        return report(args.json)
    if args.recipe_plan or args.recipe_build:
        from .recipes import report, build_recipe
        return report(args.recipe_plan, args.json) if args.recipe_plan else build_recipe(args.recipe_build)
    if args.service_plan or args.service_status or args.service_journal is not None:
        from .services import report
        return report("plan" if args.service_plan else "status" if args.service_status else "journal",
                      args.service_journal, args.json)
    if args.hardware or args.install_plan or args.record_install_plan or args.install_journal:
        from .installation import report
        action = "hardware" if args.hardware else "journal" if args.install_journal else "record" if args.record_install_plan else "plan"
        return report(action, args.install_plan or args.record_install_plan, args.json)
    if args.build_preview:
        from .backend import preview
        return preview(args.build_preview)
    if args.package_search is not None or args.package_info is not None:
        from .catalogue import report
        return report(args.package_info if args.package_info is not None else args.package_search,
                      os.environ.get("XOS_PROFILE"), args.package_info is not None, args.json)
    if args.build_why:
        from .graph import report
        return report(args.build_why[0], args.json, args.build_why[1])
    if args.build_graph:
        from .graph import report
        return report(args.build_graph, args.json)
    if args.build_timings:
        from .timings import timing_report
        return timing_report(state_dir(), args.json)
    if args.benchmark_plan is not None:
        from .timings import benchmark_plan
        return benchmark_plan(args.benchmark_plan, args.json)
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
            machine = plan['machine']
            print(f"Machine: {machine['hostname']} · {machine['timezone']} · {machine['locale']}\n")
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
    if compilation_buffer():
        # `M-x compile RET make`: show the state of the workshop, line by line.
        return doctor(False)
    if not sys.stdin.isatty() or not sys.stdout.isatty():
        return 0
    return menu({"1": lambda: main(["run", "--plan"]),
                 "2": lambda: main(["test", "--wayland"]), "3": lambda: main(["run", "--playground"]),
                 "4": lambda: main(["run", "--iso"]), "5": lambda: main(["run", "--build"]),
                 "6": lambda: main(["run", "--vm"]), "d": lambda: main(["doctor"]), "c": lambda: main(["check"]),
                 "h": lambda: main(["run", "--hardware"]), "j": lambda: main(["run", "--install-journal"]),
                 "i": lambda: print("Snapshots: imports/\nProvenance: imports.json\nReview dependencies.json; active ports: desktop/ and nix/desktop.nix") or 0})


def parse_arguments(argv=None):
    argument_parser = parser()
    args = argument_parser.parse_args(argv)
    if args.command == "run":
        if args.json and not (args.release_history or args.reference or args.reference_frame or args.install_targets or args.ci_status or args.recipe_plan or args.plan or args.package_plan or args.package_search is not None or args.package_info is not None or args.build_why or args.build_timings or args.benchmark_plan is not None or args.build_graph or args.build_profile or args.disks or args.verify_iso or args.service_plan or args.service_status or args.service_journal is not None or args.hardware or args.install_plan or args.record_install_plan or args.install_journal or args.generation_history or args.source_inputs or args.store_roots or args.store_check or args.store_trust):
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
            if args.ci:
                from .ci import run_gate
                return run_gate()
            if args.workflows:
                return run_logged(nix_command()+["run","--no-update-lock-file",f"path:{ROOT}#workflow-lint","--",*map(str, sorted((ROOT/".github/workflows").glob("*.yml")))],"LINT WORKFLOWS",state_dir()/"logs/workflows.log",cwd=ROOT)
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
    if args.command == "run" and not mutates_workspace(arguments) and not (args.release_history or args.reference or args.reference_frame or args.install_targets or args.ci_status or args.recipe_plan or args.plan or args.package_plan or args.package_search is not None or args.package_info is not None or args.build_why or args.build_timings or args.benchmark_plan is not None or args.build_graph or args.build_profile or args.disks or args.verify_iso or args.build_preview or args.service_plan or args.service_status or args.service_journal is not None or args.hardware or args.install_plan or args.install_journal or args.generation_history or args.source_inputs or args.store_roots or args.store_check or args.store_trust):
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
    if arguments[0] == "test":
        return bool({"--iso-boot", "--iso-uefi", "--install-vm", "--installer-live"} & set(arguments[1:]))
    if arguments[0] != "run":
        return False
    flags = {arg.split("=", 1)[0] for arg in arguments[1:]}
    return bool(flags & {"--save-release", "--stick-log", "--write-stick", "--optimise-cache", "--capture-current", "--refresh-current", "--install-demo", "--configure-installer", "--configure-carried", "--store-check", "--store-trust", "--retain-result", "--recipe-plan", "--recipe-build", "--record-install-plan", "--configure", "--diagnose-monad", "--snapshot-monad", "--build-monad", "--toolchain", "--lock", "--import-configs", "--dependencies", "--brand-imports", "--native-tools", "--build", "--iso", "--vm", "--playground"})
