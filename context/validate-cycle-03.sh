#!/usr/bin/env bash
# Run from the repository root. Preserve the existing workspace and its logs.
set -u -o pipefail
[[ -f Makefile && -f system.mon && -d xos ]] || { echo 'Run from the XOS root.' >&2; exit 2; }
logdir=$(mktemp -d /tmp/xos-cycle03.XXXXXXXX) || exit 2
export XOS_NO_ANIMATION=1 NO_COLOR=1
exec > >(tee "$logdir/validation.log") 2>&1
failed=0
run() {
    local label=$1 rc; shift
    printf '\n===== %s =====\n' "$label"
    "$@"; rc=$?
    printf '%s\t%s\n' "$rc" "$label" >> "$logdir/status.tsv"
    if (( rc != 0 )); then failed=1; fi
    printf 'EXIT %s: %s\n' "$rc" "$label"
}
m() { timeout --signal=INT --kill-after=30s "${XOS_STAGE_TIMEOUT:-90m}" make --no-print-directory JOBS="${XOS_JOBS:-auto}" CORES="${XOS_CORES:-auto}" NIX_JOBS="${XOS_NIX_JOBS:-auto}" VERBOSE="${XOS_VERBOSE:-1}" "$@"; }
website() {
    python3 - "$logdir" <<'PY'
import os, signal, socket, subprocess, sys, time, urllib.request
from pathlib import Path
logdir = Path(sys.argv[1])
with socket.socket() as sock:
    sock.bind(('127.0.0.1', 0))
    port = sock.getsockname()[1]
url = f'http://127.0.0.1:{port}'
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
with (logdir / 'website.log').open('wb') as log:
    process = subprocess.Popen(['make', '--no-print-directory', 'serve', f'PORT={port}', 'JOBS=auto'], stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    try:
        deadline = time.monotonic() + 240
        while time.monotonic() < deadline:
            if process.poll() is not None:
                raise RuntimeError(f'make serve exited {process.returncode}')
            try:
                with opener.open(url + '/health', timeout=2) as reply:
                    if reply.status == 200 and b'XOS / Monad / healthy' in reply.read():
                        break
            except OSError:
                time.sleep(0.5)
        else:
            raise RuntimeError('website readiness timed out')
        for path in ('/', '/style.css', '/app.js', '/decoration.svg', '/xos-mark.svg', '/profiles.json', '/profiles.mon', '/releases.json'):
            with opener.open(url + path, timeout=5) as reply:
                if reply.status != 200 or not reply.read():
                    raise RuntimeError(f'invalid response: {path}')
                print(f'HTTP 200 {path}', flush=True)
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGINT)
            try:
                process.wait(timeout=15)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
        print((logdir / 'website.log').read_text(errors='replace'), flush=True)
PY
}
run 'Environment / doctor' m doctor
run 'Dashboard smoke' m run ARGS=--no-animation </dev/null
run 'Offline source checks' m check ARGS=--offline
run 'Pinned Monad toolchain' m run ARGS=--build-monad
run 'Independent Monad diagnosis' m run ARGS=--diagnose-monad
run 'Compile Monad declarations' m run ARGS=--configure
run 'System plan (text)' m run ARGS=--plan
run 'System plan (JSON)' m run 'ARGS=--plan --json'
run 'Package preview (text)' m run 'ARGS=--package-plan core forge'
run 'Package preview (JSON)' m run 'ARGS=--package-plan pixel forge --json'
run 'Package preview (no-op)' m run 'ARGS=--package-plan pixel pixel --json'
run 'Package preview (reverse)' m run 'ARGS=--package-plan forge core --json'
run 'Full portable suite' m test ARGS=--unit
run 'Locked Nix evaluation' m check
run 'ISO dependency preview' m run 'ARGS=--build-preview iso'
run 'Live ISO build' m iso
run 'ISO checksum' m run ARGS=--verify-iso
run 'Diskless ISO boot smoke' m test ARGS=--iso-boot
run 'Read-only disk inventory' m run 'ARGS=--disks --json'
run 'Native Wayland compatibility tools' m run ARGS=--native-tools
run 'Headless Wayland integration' m test ARGS=--wayland
run 'Editor journal ERT' m test ARGS=--emacs
run 'Docker builder smoke' m test ARGS=--docker
run 'Pinned Nix VM boot regression' m test ARGS=--vm
run 'VM build output' m run ARGS=--build
run 'Native website HTTP smoke' website
run 'Build journal (text)' m run ARGS=--build-profile
run 'Build journal (JSON)' m run 'ARGS=--build-profile --json'
run 'Non-destructive cleanup preview' m clean ARGS=--dry-run
printf '\n===== EXIT STATUS SUMMARY =====\n'
cat "$logdir/status.tsv"
printf '\nHANDOFF DIRECTORY: %s\n' "$logdir"
exit "$failed"
