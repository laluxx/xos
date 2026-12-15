#!/bin/bash
# Run the hang test on every .mon file with a hard timeout.
# On hang: send SIGUSR2 (debug-on-event) to force a backtrace to stderr, then SIGKILL.
DIR="${1:-$HOME/xos/projects/c/monadc/how_to/slop}"
TIMEOUT="${MONAD_TEST_TIMEOUT:-15}"
ELDIR="$(cd "$(dirname "$0")/.." && pwd)"   # repo root
OUT=/tmp/monad-hang-test
mkdir -p "$OUT"
: > "$OUT/summary.txt"

emacs_invocation() {
  emacs -Q --batch \
    -l "$ELDIR/monad-mode.el" \
    -l "$ELDIR/test/batch-open-hang.el" \
    "$1"
}

for f in "$DIR"/*.mon; do
  base=$(basename "$f")
  log="$OUT/$base.log"
  emacs_invocation "$f" > "$log" 2>&1 &
  pid=$!
  t0=$(date +%s)
  hung=0
  while kill -0 $pid 2>/dev/null; do
    now=$(date +%s)
    if (( now - t0 >= TIMEOUT )); then hung=1; break; fi
    sleep 0.2
  done
  if (( hung )); then
    echo "HUNG   $base (>${TIMEOUT}s) — sending SIGUSR2 for backtrace"
    kill -USR2 $pid 2>/dev/null
    sleep 3
    kill -9 $pid 2>/dev/null
    wait $pid 2>/dev/null
    bt=$(grep -A 12 "Backtrace" "$log" | head -15 | tr '\n' '|' | cut -c1-400)
    echo "HUNG   $base  BT: $bt" >> "$OUT/summary.txt"
  else
    if grep -q "HANG-TEST: done.*ERROR" "$log"; then
      errline=$(grep "HANG-TEST: done" "$log" | sed 's/.*ERROR=//')
      echo "FAIL   $base  $errline" >> "$OUT/summary.txt"
    else
      secs=$(grep -o "in [0-9.]*s" "$log" | tail -1 | tr -d 'ins ')
      echo "OK     $base  ${secs:-?}s" >> "$OUT/summary.txt"
    fi
  fi
done

echo
echo "================ SUMMARY ================"
cat "$OUT/summary.txt"
echo "Logs in $OUT/"
