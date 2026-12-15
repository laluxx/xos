# Read-only guest inventory guard. No arguments, no disk mutations.
set -euo pipefail
export LC_ALL=C
inventory=$(lsblk --nodeps --noheadings --raw --output KNAME,TYPE) || {
    echo 'XOS lab inventory: lsblk failed' >&2
    exit 1
}
printf 'XOS lab block inventory (kernel name / type):\n%s\n' "$inventory"
# Do not hide extra disks, even RAM-backed ones. The lab disables zram.
# Reject malformed rows, duplicates, unknown whole-device types and any
# second disk. Optical installation media and loop-mounted image are expected.
if ! printf '%s\n' "$inventory" | awk '
    NF != 2 || $1 !~ /^[A-Za-z0-9_.-]+$/ || seen[$1]++ { bad=1; next }
    $2 == "disk" { disks++; if ($1 != "vda") bad=1; next }
    $2 != "rom" && $2 != "loop" { bad=1 }
    END { exit !(disks == 1 && !bad) }
'; then
    echo 'XOS lab inventory: expected exactly the dedicated vda disk plus optical/loop media' >&2
    exit 1
fi
