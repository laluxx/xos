#!/usr/bin/env bash
set -euo pipefail

sample=$(cat <<'OUT'
Running 12 tests (date, selector t)
   passed   1/12  short-name (0.001000 sec)
   FAILED   2/12  this-is-the-longest-test-name (0.123456 sec)
   passed   12/12  middle-name (1.000000 sec)
Ran 12 tests, 11 results as expected, 1 unexpected
OUT
)

formatted=$(printf '%s\n' "$sample" | awk '
  function parse_result(line, a, n, p) {
    n = split(line, a, /[[:space:]]+/)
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
      if (parse_result(lines[i]))
        printf "   %s [%*d/%s]  %-*s  (%s)\n", parsed_status, max_total_digits, parsed_current, parsed_total, max_name, parsed_name, parsed_time
      else print lines[i]
    }
  }
')

mapfile -t result_lines < <(printf '%s\n' "$formatted" | grep -E '^[[:space:]]+(passed|FAILED) ')
[[ ${#result_lines[@]} -eq 3 ]]
[[ ${result_lines[0]} == *'passed [ 1/12]'* ]]
[[ ${result_lines[1]} == *'FAILED [ 2/12]'* ]]

# All timing fields must begin in the same output column.
col0=$(awk 'BEGIN{print index(ARGV[1], "(")}' "${result_lines[0]}")
col1=$(awk 'BEGIN{print index(ARGV[1], "(")}' "${result_lines[1]}")
col2=$(awk 'BEGIN{print index(ARGV[1], "(")}' "${result_lines[2]}")
[[ $col0 -eq $col1 && $col1 -eq $col2 ]]
