#!/usr/bin/env bash
# Monad Mode exhaustive Make diagnostics with nested report preservation.
# Runs in a disposable source copy: does not modify your original checkout.
# Usage:
#   bash monad-mode-diagnostics.sh /path/to/monad-mode
#   bash monad-mode-diagnostics.sh --bootstrap '/path/to/monad-mode.tar.gz'
#   bash monad-mode-diagnostics.sh --bootstrap --delta cycle-06.tar.gz \
#        --baseline /path/to/cycle-05/monad-mode /path/to/monad-mode
# Optional environment: MONAD_DIAG_TIMEOUT=300 MONAD_BENCH_UNITS=750

set -uo pipefail
export LC_ALL=C

usage() {
  cat <<'HELP'
Usage: bash monad-mode-diagnostics.sh [OPTIONS] [SOURCE]

SOURCE                  monad-mode/ directory, a parent containing monad-mode/,
                        or a .tar.gz containing a monad-mode/ root. Default: .
--emacs PATH            Emacs executable (otherwise use $EMACS, PATH, or
                        /Applications/Emacs.app/Contents/MacOS/Emacs).
--bootstrap             Run 'make bootstrap' to download local Emacs packages
                        (needs internet; nothing installed into your checkout).
--delta PATH            Run 'make verify-delta DELTA=PATH'. Only valid for an
                        incremental cycle TAR.GZ, not a full-project archive.
--baseline PATH         Supply BASELINE=PATH to verify-delta (previous tree).
--output PATH           Choose the final diagnostics .tar.gz path.
--timeout SECONDS       Per-target timeout (default: 300; aggregates longer).
--no-source             Do not include a clean copy of source in the report.
--only A,B,C            Only run selected Make targets (for quick reruns).
--help                  Show this help.

Runs every public non-parameterized Make target, including reports and benchmarks.
Checks 'verify-delta' when --delta is supplied; 'bootstrap' when requested.
Preserves logs, native .build/reports sublogs, error excerpts and system versions.
All compilation, cleanup, and package installation run on a temporary copy.
HELP
}

BOOTSTRAP=0
EMACS_EXE="${EMACS:-}"
INCLUDE_SOURCE=1
DELTA=''
BASELINE=''
SOURCE=''
ONLY=''
OUTPUT=''
TIMEOUT="${MONAD_DIAG_TIMEOUT:-300}"

while (($#)); do
  case "$1" in
    --bootstrap) BOOTSTRAP=1; shift ;;
    --no-source) INCLUDE_SOURCE=0; shift ;;
    --only) if (($# < 2)); then echo 'ERROR: --only requires targets' >&2; exit 2; fi; ONLY="$2"; shift 2 ;;
    --delta|--baseline|--output|--timeout|--emacs)
      option="$1"
      if (($# < 2)); then printf 'ERROR: missing argument for %s\n' "$option" >&2; exit 2; fi
      case "$option" in
        --emacs) EMACS_EXE="$2" ;;
        --delta) DELTA="$2" ;;
        --baseline) BASELINE="$2" ;;
        --output) OUTPUT="$2" ;;
        --timeout) TIMEOUT="$2" ;;
      esac
      shift 2 ;;
    --help|-h) usage; exit 0 ;;
    --*) printf 'ERROR: unknown option: %s\n' "$1" >&2; usage >&2; exit 2 ;;
    *) if [[ -n "$SOURCE" ]]; then echo 'ERROR: provide only one SOURCE' >&2; exit 2; fi
       SOURCE="$1"; shift ;;
  esac
done

if [[ ! "$TIMEOUT" =~ ^[1-9][0-9]*$ ]]; then
  printf 'ERROR: --timeout must be a positive whole number\n' >&2; exit 2
fi
SOURCE="${SOURCE:-.}"
if [[ -n "$ONLY" && ! "$ONLY" =~ ^[a-z0-9-]+(,[a-z0-9-]+)*$ ]]; then
  echo 'ERROR: --only expects a comma-separated list of Make target names' >&2
  exit 2
fi
for prog in python3 make tar; do
  if ! command -v "$prog" >/dev/null 2>&1; then
    echo "ERROR: '$prog' is required." >&2; exit 2
  fi
done
if [[ -n "$DELTA" && ! -f "$DELTA" ]]; then echo "ERROR: delta not found: $DELTA" >&2; exit 2; fi
if [[ -n "$BASELINE" && ! -d "$BASELINE" ]]; then echo "ERROR: baseline not found: $BASELINE" >&2; exit 2; fi
if [[ -n "$BASELINE" && -z "$DELTA" ]]; then echo 'ERROR: --baseline needs --delta' >&2; exit 2; fi

if [[ -z "$EMACS_EXE" ]]; then
  if command -v emacs >/dev/null 2>&1; then
    EMACS_EXE="$(command -v emacs)"
  elif [[ -x /Applications/Emacs.app/Contents/MacOS/Emacs ]]; then
    EMACS_EXE=/Applications/Emacs.app/Contents/MacOS/Emacs
  fi
fi
if [[ -n "$EMACS_EXE" ]] && ! command -v "$EMACS_EXE" >/dev/null 2>&1; then
  printf 'ERROR: invalid --emacs or EMACS binary: %s\n' "$EMACS_EXE" >&2
  exit 2
fi
if [[ -n "$EMACS_EXE" ]]; then export EMACS="$EMACS_EXE"; fi

# Resolve input paths before changing directory; all test paths are absolute.
abs_path() { python3 -c 'import os,sys;print(os.path.abspath(sys.argv[1]))' "$1"; }
SOURCE="$(abs_path "$SOURCE")"
[[ -z "$DELTA" ]] || DELTA="$(abs_path "$DELTA")"
[[ -z "$BASELINE" ]] || BASELINE="$(abs_path "$BASELINE")"
if [[ -z "$OUTPUT" ]]; then
  OUTPUT="$(pwd)/monad-mode-diagnostics-$(date -u +%Y%m%d-%H%M%S).tar.gz"
fi
OUTPUT="$(abs_path "$OUTPUT")"
case "$OUTPUT" in *.tar.gz|*.tgz) ;; *) echo 'ERROR: --output must end with .tar.gz or .tgz' >&2; exit 2 ;; esac

WORK="$(mktemp -d "${TMPDIR:-/tmp}/monad-mode-diag.XXXXXXXX")" || exit 2
REPORT="$WORK/monad-mode-diagnostics"
TREE="$WORK/worktree/monad-mode"
mkdir -p "$REPORT/logs" "$REPORT/meta" "$WORK/worktree"
# Keep the workspace if interrupted for investigation, but remove on success.
cleanup() {
  if [[ "${KEEP_MONAD_DIAG_WORK:-0}" == 1 ]]; then
    echo "Working copy retained at: $WORK"
  else
    rm -rf "$WORK"
  fi
}
trap cleanup EXIT

# Unpack securely and omit unrelated .git history, cached packages and binaries.
if ! python3 - "$SOURCE" "$TREE" <<'PY'
from pathlib import Path, PurePosixPath
import os, shutil, sys, tarfile
src, dest = Path(sys.argv[1]), Path(sys.argv[2])
EXCLUDE_DIRS = {'.git', '.packages', '.build', '__pycache__', '.venv', 'node_modules'}
EXCLUDE_SUFFIX = {'.elc', '.pyc', '.pyo'}
if src.is_dir():
    if not (src / 'Makefile').is_file() and (src / 'monad-mode' / 'Makefile').is_file():
        src = src / 'monad-mode'
    if not (src / 'Makefile').is_file():
        sys.exit(f'ERROR: no Makefile in {src}')
    def ignore(path, names):
        return {name for name in names if name in EXCLUDE_DIRS
                or Path(path, name).is_symlink()
                or Path(name).suffix in EXCLUDE_SUFFIX}
    shutil.copytree(src, dest, ignore=ignore)
elif src.is_file():
    dest.mkdir(parents=True)
    with tarfile.open(src, 'r:gz') as archive:
        members = archive.getmembers()
        if len(members) > 30000:
            sys.exit('ERROR: excessive archive member count')
        total = 0
        for item in members:
            p = PurePosixPath(item.name)
            if (p.is_absolute() or not p.parts or p.parts[0] != 'monad-mode'
                or '..' in p.parts or '\\' in item.name):
                sys.exit(f'ERROR: unsafe or unexpected archive path: {item.name}')
            if any(x in EXCLUDE_DIRS for x in p.parts) or p.suffix in EXCLUDE_SUFFIX:
                continue
            if not (item.isdir() or item.isfile()):
                sys.exit(f'ERROR: non-regular archive member: {item.name}')
            if item.isfile():
                total += item.size
                if total > 256 * 1024 * 1024:
                    sys.exit('ERROR: source exceeds 256 MiB safety bound')
            out = dest.joinpath(*p.parts[1:])
            if item.isdir():
                out.mkdir(parents=True, exist_ok=True)
            elif item.isfile():
                out.parent.mkdir(parents=True, exist_ok=True)
                with archive.extractfile(item) as stream, out.open('wb') as fh:
                    shutil.copyfileobj(stream, fh)
else:
    sys.exit(f'ERROR: no such source: {src}')
if not (dest / 'Makefile').is_file():
    sys.exit('ERROR: unpacked source has no monad-mode/Makefile')
print('Prepared disposable working copy:', dest)
PY
then
  exit 2
fi

# Snapshot the exact source that is being tested, before make modifies it.
if ((INCLUDE_SOURCE)); then
  tar -czf "$REPORT/monad-mode-tested-source.tar.gz" -C "$WORK/worktree" monad-mode
fi
# Preserve an existing local package-lint installation for native checks.
# Never point Emacs back at the original install or include it in the source
# snapshot. A missing dependency should not be manufactured by this runner.
if [[ -d "$SOURCE/.packages" ]]; then
  PACKAGE_INPUT="$SOURCE/.packages"
elif [[ -d "$SOURCE/monad-mode/.packages" ]]; then
  PACKAGE_INPUT="$SOURCE/monad-mode/.packages"
else
  PACKAGE_INPUT=''
fi
if [[ -n "$PACKAGE_INPUT" ]]; then
  python3 - "$PACKAGE_INPUT" "$TREE/.packages" <<'PY_PACKAGES'
from pathlib import Path
import shutil, sys
source, destination = map(Path, sys.argv[1:])
total = 0
for path in source.rglob('*'):
    if path.is_file() and not path.is_symlink():
        total += path.stat().st_size
if total > 256 * 1024 * 1024:
    print('WARNING: existing .packages exceeds 256 MiB; run --bootstrap for dependencies')
else:
    def ignore(directory, entries):
        return [name for name in entries if Path(directory, name).is_symlink()]
    shutil.copytree(source, destination, ignore=ignore, dirs_exist_ok=True)
    print('Preserved local Emacs packages in disposable copy (original unchanged)')
PY_PACKAGES
fi
cp "$TREE/Makefile" "$REPORT/Makefile.tested"
python3 - "$TREE" "$REPORT/source-sha256.tsv" <<'PY'
from pathlib import Path
import hashlib,sys
root, out = Path(sys.argv[1]), Path(sys.argv[2])
with out.open('w') as fh:
    for p in sorted(root.rglob('*')):
        if p.is_file():
            print(hashlib.sha256(p.read_bytes()).hexdigest(), p.relative_to(root).as_posix(), sep='\t', file=fh)
PY

{
  echo 'Monad Mode exhaustive diagnostics / nested Make reports v2'
  echo "UTC: $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
  echo "Input type: $([[ -d "$SOURCE" ]] && echo directory || echo tar.gz)"
  echo "Bootstrap selected: $BOOTSTRAP"
  echo "Source copy included: $INCLUDE_SOURCE"
  echo "Per-target timeout: $TIMEOUT seconds"
  echo "Targets selected: ${ONLY:-all}"
  echo "MONAD_BENCH_UNITS: ${MONAD_BENCH_UNITS:-<Makefile defaults>}"
  echo "OS: $(uname -srm 2>/dev/null || true)"
  echo "Bash: $BASH_VERSION"
  echo "Make: $(make --version 2>/dev/null | head -1)"
  echo "Python: $(python3 --version 2>&1)"
  if [[ -n "$EMACS_EXE" ]]; then
    echo "Emacs: $("$EMACS_EXE" --version 2>/dev/null | head -1)"
  else
    echo 'Emacs: NOT FOUND (Emacs-dependent targets will be SKIPPED)'
  fi
  echo "TAR: $(tar --version 2>/dev/null | head -1 || true)"
} > "$REPORT/environment.txt"
if [[ -d "$SOURCE/.git" ]] && command -v git >/dev/null 2>&1; then
  git -c safe.directory="$SOURCE" -C "$SOURCE" rev-parse HEAD > "$REPORT/git-head.txt" 2>&1 || true
  git -c safe.directory="$SOURCE" -C "$SOURCE" status --short > "$REPORT/git-status.txt" 2>&1 || true
fi

cat > "$WORK/runner.py" <<'PY'
"""One isolated Make target: full log, hard timeout, optional Emacs backtrace."""
import json, os, signal, subprocess, sys, time
from pathlib import Path
logpath, metapath, cwd, timeout, *command = sys.argv[1:]
timeout = int(timeout)
start = time.monotonic()
status = 'PASS'
code = 0
with open(logpath, 'w', encoding='utf-8', errors='replace') as log:
    log.write('COMMAND: ' + ' '.join(command) + '\n' + 'TIMEOUT: ' + str(timeout) + 's\n' + '=' * 72 + '\n')
    log.flush()
    try:
        p = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT,
                             cwd=cwd, start_new_session=True)
        try:
            code = p.wait(timeout=timeout)
            if code:
                status = 'FAIL'
        except subprocess.TimeoutExpired:
            status = 'TIMEOUT'
            code = 124
            log.write('\n[DIAGNOSTIC] Hard timeout. Trying SIGUSR2 for an Emacs backtrace.\n')
            log.flush()
            try:
                os.killpg(p.pid, signal.SIGUSR2)
                p.wait(timeout=2)
            except (ProcessLookupError, subprocess.TimeoutExpired):
                pass
            if p.poll() is None:
                try:
                    os.killpg(p.pid, signal.SIGTERM)
                    p.wait(timeout=3)
                except (ProcessLookupError, subprocess.TimeoutExpired):
                    pass
            if p.poll() is None:
                try:
                    os.killpg(p.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                p.wait()
    except OSError as exc:
        code, status = 127, 'ERROR'
        log.write(f'Cannot execute: {exc}\n')
    elapsed = round(time.monotonic() - start, 3)
    log.write(f'\n[DIAGNOSTIC RESULT] {status} exit={code} elapsed={elapsed}s\n')
Path(metapath).write_text(json.dumps(dict(status=status, exit_code=code,
                                          elapsed_seconds=elapsed, command=command)) + '\n')
print(f'{status}|{code}|{elapsed}')
PY

cat > "$WORK/collect-native.py" <<'PY_NATIVE'
"""Copy new native Make reports out of a disposable worktree and expose failures."""
import json, re, shutil, sys
from pathlib import Path
worktree, report, run_id, target, status, outer_log = (Path(sys.argv[1]), Path(sys.argv[2]),
                                                      sys.argv[3], sys.argv[4],
                                                      sys.argv[5], Path(sys.argv[6]))
root = worktree / '.build' / 'reports'
state = report / 'meta' / 'seen-reports.json'
seen = set(json.loads(state.read_text())) if state.exists() else set()
new = []
if root.is_dir():
    for item in sorted(root.glob('*/report.json')):
        relative = item.relative_to(root).as_posix()
        if relative not in seen:
            new.append(item)
            seen.add(relative)
state.write_text(json.dumps(sorted(seen), indent=2) + '\n')
collected = []
findings = []
for item in new:
    destination = report / 'native-reports' / f'{run_id}-{target}' / item.parent.name
    shutil.copytree(item.parent, destination, symlinks=False, ignore=shutil.ignore_patterns('*.elc'))
    try:
        payload = json.loads(item.read_text(encoding='utf-8', errors='replace'))
    except (OSError, ValueError) as exc:
        findings.append(f'Cannot parse native report: {exc}')
        continue
    collected.append({'suite': payload.get('name', target), 'status': payload.get('status'),
                      'path': destination.relative_to(report).as_posix(),
                      'totals': payload.get('totals', {})})
    for step in payload.get('steps', []):
        if step.get('status') == 'PASS':
            continue
        lines = list(step.get('errors') or [])
        if not lines:
            logfile = item.parent / step.get('log', '')
            if logfile.is_file():
                raw = logfile.read_text(encoding='utf-8', errors='replace').splitlines()
                lines = [line.strip()[:300] for line in raw if re.search(
                    r'(?i)(error|fail|warning|unexpected|backtrace|traceback)', line)]
        summary = f"{step.get('target', '?')} / {step.get('status', '?')}"
        findings.append(summary + ': ' + (' | '.join(lines[:4]) or 'see preserved native log'))
if status != 'PASS' and not findings:
    raw = outer_log.read_text(encoding='utf-8', errors='replace').splitlines()
    picked = [line.strip()[:300] for line in raw if re.search(
        r'(?i)(\.el:[0-9]+|error:|FAILED|Traceback|Debugger entered|package-lint unavailable|cannot execute|no such file)',
        line) and not line.strip().startswith(('make:', '[DIAGNOSTIC'))]
    findings = list(dict.fromkeys(picked))[:6] or ['No diagnostic extracted; inspect logs/']
result = {'target': target, 'status': status, 'native_reports': collected, 'findings': findings}
(report / 'meta' / f'{run_id}-native.json').write_text(json.dumps(result, indent=2) + '\n')
with (report / 'findings.jsonl').open('a', encoding='utf-8') as fh:
    fh.write(json.dumps(result, ensure_ascii=False) + '\n')
if status != 'PASS':
    print(f'         Nested Make reports preserved: {len(collected)}')
    for finding in findings[:9]:
        print('         ! ' + finding[:360])
    if len(findings) > 9:
        print(f'         ... {len(findings) - 9} more failures in findings.jsonl')
else:
    print(f'         Nested reports: {len(collected)}' if collected else '', end='\n' if collected else '')
PY_NATIVE

RESULTS="$REPORT/results.tsv"
printf 'target\tstatus\texit_code\telapsed_seconds\tlog\n' > "$RESULTS"
INDEX=0
PASS=0
FAIL=0
SKIP=0
EMACS_PRESENT=0
[[ -n "$EMACS_EXE" ]] && EMACS_PRESENT=1

skip_target() {
  local target="$1" reason="$2" filename=""
  INDEX=$((INDEX + 1))
  printf -v filename '%03d-%s.log' "$INDEX" "$target"
  printf 'SKIPPED: %s\n' "$reason" > "$REPORT/logs/$filename"
  printf '%s\tSKIP\t-\t0\tlogs/%s\n' "$target" "$filename" >> "$RESULTS"
  SKIP=$((SKIP + 1))
  printf '[SKIP]    %-32s %s\n' "$target" "$reason"
}

run_make() {
  local target="$1" limit="$2"; shift 2
  if [[ -n "$ONLY" && ",$ONLY," != *",$target,"* ]]; then return; fi
  if (( !EMACS_PRESENT )) && [[ "$target" != help && "$target" != clean && "$target" != clean-bytecode && "$target" != test-tools && "$target" != verify-delta ]]; then
    skip_target "$target" 'Emacs executable not installed'
    return
  fi
  local filename result status code elapsed
  INDEX=$((INDEX + 1))
  printf -v filename '%03d-%s.log' "$INDEX" "$target"
  printf '[RUN]     %-32s ' "$target"
  result="$(python3 "$WORK/runner.py" "$REPORT/logs/$filename" "$REPORT/meta/$INDEX.json" "$TREE" "$limit" make --no-print-directory "$target" "$@")"
  IFS='|' read -r status code elapsed <<< "$result"
  printf '%s (exit=%s, %ss)\n' "$status" "$code" "$elapsed"
  printf '%s\t%s\t%s\t%s\tlogs/%s\n' "$target" "$status" "$code" "$elapsed" "$filename" >> "$RESULTS"
  if [[ "$status" == PASS ]]; then
    PASS=$((PASS + 1))
  else
    FAIL=$((FAIL + 1))
    echo '         Diagnostic details:'
    # Pull the real error lines from the nested machine-readable report.
  fi
  python3 "$WORK/collect-native.py" "$TREE" "$REPORT" "$INDEX" "$target" \
    "$status" "$REPORT/logs/$filename"
}

printf '\nTesting %s (the original input will not be modified)\n\n' "$SOURCE"
run_make help "$TIMEOUT"
if ((BOOTSTRAP)); then
  run_make bootstrap 900
else
  skip_target bootstrap 'network/package installation opt-in; rerun with --bootstrap'
fi

run_make test-tools "$TIMEOUT"
if [[ -n "$DELTA" ]]; then
  if [[ -n "$BASELINE" ]]; then
    run_make verify-delta "$TIMEOUT" "DELTA=$DELTA" "BASELINE=$BASELINE"
  else
    run_make verify-delta "$TIMEOUT" "DELTA=$DELTA"
  fi
else
  skip_target verify-delta 'requires --delta PATH (incremental TAR.GZ)'
fi

# Compilation, focused suites, entire suite, structural and timing guards.
for target in compile compile-strict test \
              test-cycle02 test-cycle03 test-cycle04 test-cycle05 test-cycle06 \
              test-performance test-performance-strict test-font-lock-regression \
              checkdoc package-lint doctor lint; do
  run_make "$target" "$TIMEOUT"
done

# Individual benchmarks, then Makefile's aggregate and sampling profile.
for target in benchmark-font-lock benchmark-font-lock-simple benchmark-eldoc \
              benchmark-matchers benchmark-semantic benchmark-interaction \
              benchmark-declarations benchmark-navigation benchmark-status-info; do
  run_make "$target" "$TIMEOUT"
done
run_make benchmark "$((TIMEOUT * 4))"
run_make profile "$((TIMEOUT * 4))"

# End-to-end gates are intentionally rerun, preserving their own evidence.
run_make check "$((TIMEOUT * 3))"
run_make all "$((TIMEOUT * 3))"

# Instrumented Make's public reporting commands and full aggregate suite.
# Test clean-reports LAST: it intentionally erases the temporary reports,
# after the collector has already copied them into our final archive.
run_make status "$TIMEOUT"
run_make trend "$TIMEOUT"
run_make bundle "$TIMEOUT"
run_make diagnostics "$((TIMEOUT * 6))"
run_make diagnostics-bundle "$((TIMEOUT * 6))"
run_make clean "$TIMEOUT"
run_make clean-bytecode "$TIMEOUT"
run_make clean-reports "$TIMEOUT"

{
  printf 'Monad Mode exhaustive diagnostics summary\n'
  printf 'PASS=%s FAIL=%s SKIP=%s\n' "$PASS" "$FAIL" "$SKIP"
  printf 'Input: %s\n' "$SOURCE"
  printf 'Environment: see environment.txt\n\n'
  printf 'ALL TARGETS (full logs in logs/):\n'
  awk -F '\t' 'NR>1 { printf "%-33s %-8s exit=%-4s seconds=%-8s %s\n", $1,$2,$3,$4,$5 }' "$RESULTS"
  printf '\nACTIONABLE DETAILS: findings.jsonl; nested native logs: native-reports/\n'
  printf '\nFAILED/TIMED OUT TARGETS:\n'
  awk -F '\t' 'NR>1 && $2!="PASS" && $2!="SKIP" {print "  " $1 " -> " $5}' "$RESULTS"
  printf '\nSKIPPED TARGETS:\n'
  awk -F '\t' 'NR>1 && $2=="SKIP" {print "  " $1 " -> " $5}' "$RESULTS"
  printf '\nInterpretation: PASS means this target actually returned exit code 0.\n'
  printf 'SKIP is not a pass. Package-lint is meaningful only when installed.\n'
  printf 'Source is a pre-test snapshot; all Makefile side effects were confined to a disposable worktree.\n'
} > "$REPORT/SUMMARY.txt"

mkdir -p "$(dirname "$OUTPUT")"
if ! tar -czf "$OUTPUT" -C "$WORK" monad-mode-diagnostics; then
  echo "ERROR: cannot create final report archive: $OUTPUT" >&2; exit 2
fi
printf '\n============================================================\n'
printf 'RESULTS: %s PASS, %s FAIL, %s SKIP\n' "$PASS" "$FAIL" "$SKIP"
printf 'UPLOAD THIS FILE FOR THE NEXT CYCLE:\n%s\n' "$OUTPUT"
printf 'Nested native Make reports and actionable findings are included.\n'
printf '============================================================\n'

# Nonzero on failing targets lets CI fail; report is still always produced.
if ((FAIL)); then exit 1; fi
if ((SKIP)); then exit 3; fi
exit 0
