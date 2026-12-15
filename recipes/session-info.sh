# XOS session information. The recipe replaces the details token at build time.
case "${1:-}" in
  --self-test) printf '%s\n' '@details@'; exit 0 ;;
  '') ;;
  *) printf 'Usage: xos-session-info [--self-test]\n' >&2; exit 2 ;;
esac
printf 'XOS / SESSION\n'
printf 'Desktop: %s\n' "${XDG_CURRENT_DESKTOP:-unknown}"
printf 'Session: %s\n' "${XDG_SESSION_TYPE:-unknown}"
if [ '@details@' = 1 ]; then
  printf 'Kernel: %s\n' "$(uname -sr)"
  printf 'Architecture: %s\n' "$(uname -m)"
fi
