#!/usr/bin/env bash
set -uo pipefail

emacs_bin=${1:-${EMACS:-emacs}}
shift || true

if [[ ! -x "$(command -v "$emacs_bin" 2>/dev/null || true)" && ! -x "$emacs_bin" ]]; then
  printf 'Witness test runner: Emacs executable not found: %s\n' "$emacs_bin" >&2
  exit 127
fi

if [[ -t 1 && "${NO_COLOR:-}" == "" ]]; then
  green=$'\033[32m'
  red=$'\033[1;31m'
  reset=$'\033[0m'
else
  green=''
  red=''
  reset=''
fi

printf '==> Witness ERT\n'

selector=${WITNESS_TEST_SELECTOR:-}
if [[ -n "$selector" ]]; then
  emacs_args=(-Q --batch -L . -l test/witness-test.el
              --eval "(ert-run-tests-batch-and-exit \"$selector\")")
else
  emacs_args=(-Q --batch -L . -l test/witness-test.el
              -f ert-run-tests-batch-and-exit)
fi

output=$(mktemp "${TMPDIR:-/tmp}/witness-ert.XXXXXX")
trap 'rm -f "$output"' EXIT

set +e
"$emacs_bin" "${emacs_args[@]}" "$@" >"$output" 2>&1
status=$?
set -e

# ERT emits variable-width progress and timing columns.  Buffer the tiny test
# transcript once so we can determine the longest test name, then render every
# result on a stable grid.  Only the status word is colored; progress, test
# identity and timings retain the user's normal compilation face.
awk -v green="$green" -v red="$red" -v reset="$reset" '
  function parse_result(line, a, n, p) {
    n = split(line, a, /[[:space:]]+/)
    # Leading whitespace yields an empty first field with some awk variants.
    if (a[1] == "") {
      for (p = 1; p < n; p++) a[p] = a[p + 1]
      n--
    }
    if (n >= 5 && (a[1] == "passed" || a[1] == "FAILED") &&
        a[2] ~ /^[0-9]+\/[0-9]+$/ && a[4] ~ /^\([0-9.]+$/ && a[5] == "sec)") {
      parsed_status = a[1]
      split(a[2], progress, "/")
      parsed_current = progress[1]
      parsed_total = progress[2]
      parsed_name = a[3]
      parsed_time = substr(a[4], 2) " sec"
      return 1
    }
    return 0
  }
  {
    lines[NR] = $0
    if (parse_result($0)) {
      if (length(parsed_name) > max_name) max_name = length(parsed_name)
      if (length(parsed_total) > max_total_digits)
        max_total_digits = length(parsed_total)
    }
  }
  END {
    for (i = 1; i <= NR; i++) {
      if (parse_result(lines[i])) {
        color = (parsed_status == "passed" ? green : red)
        printf "   %s%s%s [%*d/%s]  %-*s  (%s)\n", \
               color, parsed_status, reset, \
               max_total_digits, parsed_current, parsed_total, \
               max_name, parsed_name, parsed_time
      } else {
        print lines[i]
      }
    }
  }
' "$output"

exit "$status"
