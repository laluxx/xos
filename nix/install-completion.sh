# Guest-only completion policy; never schedules a reboot.
set -euo pipefail
case "${1:-}" in
    offer)
        printf 'XOS / Installation complete. Reboot is available in the island; the live desktop stays active.\n'
        ;;
    poweroff)
        # Automated disposable regression only: subsequent boots verify the disk.
        systemctl --no-block poweroff
        ;;
    *) echo 'XOS / Unknown completion policy' >&2; exit 1 ;;
esac
