#!/usr/bin/env bash
# Complete non-destructive release gates; every stage is attempted.
set -u -o pipefail
[[ -f Makefile && -f system.mon && -d xos ]] || { echo 'Run from the XOS root.' >&2; exit 2; }
cycle=${1:-05}
[[ $cycle == 05 || $cycle == 06 || $cycle == 07 || $cycle == 08 || $cycle == 09 || $cycle == 10 || $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]] || { echo "Unsupported validation cycle: $cycle" >&2; exit 2; }
scope=${2:-full}
case "$scope" in full|quick|boot) ;; *) echo "Unsupported validation scope: $scope" >&2; exit 2;; esac
[[ $cycle == 08 || $cycle == 09 || $cycle == 10 || $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 || $scope == full ]] || { echo 'Partial scopes require cycle 08.' >&2; exit 2; }
logdir=$(mktemp -d "${TMPDIR:-/tmp}/xos-cycle${cycle}.XXXXXXXX") || exit 2
export XOS_NO_ANIMATION=1
color=0
if [[ ! -v NO_COLOR && ${XOS_COLOR:-auto} != never ]]; then
    if [[ ${XOS_COLOR:-auto} == always || ( -t 1 && ${TERM:-dumb} != dumb ) ]]; then color=1; fi
fi
# Plain per-stage logs remain usable by any editor. The outer console may color summaries.
paint() { if (( color )); then printf '\033[38;2;%sm%s\033[0m' "$1" "$2"; else printf '%s' "$2"; fi; }
failed=0; index=0; started=$SECONDS
printf 'XOS / RELEASE VALIDATION · profile %s\n' "${XOS_PROFILE:-pixel}"
printf 'Scope: %s (only full attempts every release gate)\n' "$scope"
: > "$logdir/omitted.txt" || exit 74
printf 'Git revision: %s\n' "$(git rev-parse --short HEAD 2>/dev/null || echo unavailable)"
printf 'Evidence directory: %s\n' "$logdir"
run() {
    local label=$1 rc start=$SECONDS file; local -a codes; shift
    index=$((index+1)); printf -v file '%s/%02d.log' "$logdir" "$index"
    printf '\n'; paint '155;170;255' "  ├─ [$index] $label"; printf '\n'
    NO_COLOR= "$@" 2>&1 | tee "$file"; codes=("${PIPESTATUS[@]}"); rc=${codes[0]}
    if (( codes[1] != 0 )); then printf "Evidence write failed: %s\n" "$file" >&2; (( rc != 0 )) || rc=74; fi
    printf '%s\t%s\t%s\t%s\n' "$rc" "$((SECONDS-start))" "$label" "${file##*/}" >> "$logdir/status.tsv" || exit 74
    if (( rc != 0 )); then failed=$((failed+1)); paint '255;129;151' "  ✗ FAIL $label · exit $rc"; else paint '131;245;193' "  ✓ PASS $label"; fi
    printf ' · %ss\n' "$((SECONDS-start))"
}
omit() { printf '%s\n' "$1" >> "$logdir/omitted.txt" || exit 74; }
full() { if [[ $scope == full ]]; then run "$@"; else omit "$1"; fi; }
boot() { if [[ $scope != quick ]]; then run "$@"; else omit "$1"; fi; }
m() { timeout --signal=INT --kill-after=30s "${XOS_STAGE_TIMEOUT:-90m}" make --no-print-directory JOBS="${XOS_JOBS:-auto}" CORES="${XOS_CORES:-auto}" NIX_JOBS="${XOS_NIX_JOBS:-auto}" VERBOSE="${XOS_VERBOSE:-1}" COLOR=never "$@"; }
run 'Environment / doctor' m doctor
run 'Dashboard smoke' m run ARGS=--no-animation </dev/null
run 'Offline source checks' m check ARGS=--offline
full 'Pinned Monad toolchain' m run ARGS=--build-monad
full 'Independent Monad diagnosis' m run ARGS=--diagnose-monad
full 'Compile Monad declarations' m run ARGS=--configure
run 'System plan (text)' m run ARGS=--plan
full 'System plan (JSON)' m run 'ARGS=--plan --json'
run 'Package preview (text)' m run 'ARGS=--package-plan core forge'
run 'Package preview (JSON)' m run 'ARGS=--package-plan pixel forge --json'
full 'Package preview (no-op)' m run 'ARGS=--package-plan pixel pixel --json'
full 'Package preview (reverse)' m run 'ARGS=--package-plan forge core --json'
run 'Full portable suite' m test ARGS=--unit
full 'Locked Nix evaluation' m check
boot 'Resolved ISO build graph' m run 'ARGS=--build-graph iso'
full 'ISO dependency preview' m run 'ARGS=--build-preview iso'
boot 'Live ISO build' m iso
boot 'Selected ISO checksum' m run ARGS=--verify-iso
boot 'Diskless BIOS boot' m test ARGS=--iso-boot
boot 'Diskless UEFI boot' m test ARGS=--iso-uefi
run 'Read-only disk inventory' m run 'ARGS=--disks --json'
full 'Native Wayland compatibility tools' m run ARGS=--native-tools
boot 'Headless Wayland integration' m test ARGS=--wayland
run 'Editor journal ERT' m test ARGS=--emacs
full 'Docker builder smoke' m test ARGS=--docker
full 'Pinned Nix VM boot regression' m test ARGS=--vm
full 'VM build output' m run ARGS=--build
full 'Native HTTP + browser + exported Monad' m test ARGS=--web
run 'Build journal (text)' m run ARGS=--build-profile
full 'Build journal (JSON)' m run 'ARGS=--build-profile --json'
if [[ $cycle == 06 || $cycle == 07 || $cycle == 08 || $cycle == 09 || $cycle == 10 || $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    run 'Host hardware and service observations (text)' m run ARGS=--hardware
    full 'Host hardware and service observations (JSON)' m run 'ARGS=--hardware --json'
    run 'Installation journal integrity' m run 'ARGS=--install-journal --json'
    full 'Installation safety regression (fixture devices)' m test 'ARGS=--unit --pattern=test_cycle06.py'
fi
if [[ $cycle == 07 || $cycle == 08 || $cycle == 09 || $cycle == 10 || $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    full 'Install lab protocol regression' m test 'ARGS=--unit --pattern=test_cycle07.py'
    full 'Disposable BIOS install + upgrade + rollback' m test ARGS=--install-vm
fi
if [[ $cycle == 09 || $cycle == 10 || $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    run 'Declared package catalogue' m run "ARGS=--package-search '*' --json"
    run 'Declared package membership' m run 'ARGS=--package-info git --json'
fi
if [[ $cycle == 10 || $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    run 'Observed build timings' m run 'ARGS=--build-timings --json'
    run 'Read-only plan benchmark' m run 'ARGS=--benchmark-plan 3 --json'
fi
if [[ $cycle == 11 || $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    run 'Declared service projection' m run 'ARGS=--service-plan --json'
    run 'Host service observations' m run 'ARGS=--service-status'
fi
if [[ $cycle == 12 || $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    full 'Monad recipe plan (minimal)' m run 'ARGS=--recipe-plan minimal --json'
    full 'Monad recipe plan (details)' m run 'ARGS=--recipe-plan details --json'
    full 'Pinned source recipe build (minimal)' m run 'ARGS=--recipe-build minimal'
    full 'Pinned source recipe build (details)' m run 'ARGS=--recipe-build details'
fi
if [[ $cycle == 13 || $cycle == 14 || $cycle == 15 ]]; then
    run 'Generation history evidence' m run 'ARGS=--generation-history --json'
fi
if [[ $cycle == 14 || $cycle == 15 ]]; then
    run 'Workspace store root inventory' m run 'ARGS=--store-roots --json'
    boot 'Selected ISO store root registration' m run 'ARGS=--store-check iso --json'
    full 'Selected ISO recursive store trust' m run 'ARGS=--store-trust iso --json'
fi
if [[ $cycle == 15 ]]; then
    run 'Runtime and workshop source inputs' m run 'ARGS=--source-inputs --json'
    full 'Real ISO derivation cache boundary' m test ARGS=--source-cache
fi
run 'Non-destructive cleanup preview' m clean ARGS=--dry-run
printf '\nXOS / RELEASE GATES · %s passed · %s failed · %ss\n' "$((index-failed))" "$failed" "$((SECONDS-started))"
python3 - "$logdir" "$scope" <<'PY'
import json,sys
from pathlib import Path
root=Path(sys.argv[1])
rows=[]
for line in (root/'status.tsv').read_text().splitlines():
    code, seconds, label, file = line.split('\t',3)
    rows.append({'label':label,'exit_code':int(code),'wall_seconds':int(seconds),'log':file})
omitted=(root/'omitted.txt').read_text().splitlines()
(root/'summary.json').write_text(json.dumps({'schema':1,'scope':sys.argv[2],'complete':not omitted,'ok':all(not row['exit_code'] for row in rows),'stages':rows,'omitted':omitted},indent=2)+'\n')
if omitted:
    print(f'  NOT RUN  {len(omitted)} gates excluded by {sys.argv[2]} scope; not release certification')
for row in rows:
    print(f"  {'PASS' if row['exit_code']==0 else 'FAIL'}  {row['wall_seconds']:>5}s  {row['label']}")
PY
summary_rc=$?
printf '\nHANDOFF DIRECTORY: %s\n' "$logdir"
(( failed == 0 && summary_rc == 0 ))
