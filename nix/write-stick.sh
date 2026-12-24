#!/bin/bash
# write-stick.sh IMAGE SHA256 USB-IDENTITY. Erases exactly that USB stick.
set -euo pipefail
image=$1 expected=$2 id=$3
[[ $id =~ ^usb-[A-Za-z0-9._:-]+-0:0$ && -L /dev/disk/by-id/$id ]] || { echo "refused: $id is not connected"; exit 1; }
dev=$(readlink -f "/dev/disk/by-id/$id")
[[ $dev =~ ^/dev/sd[a-z]$ ]]
read -r tran type rm < <(lsblk -dnro TRAN,TYPE,RM "$dev")
[[ $tran == usb && $type == disk && $rm == 1 ]]
serial=$(lsblk -dnro SERIAL "$dev"); [[ -n $serial && $id == *"$serial"* ]]
[[ -z $(lsblk -nro MOUNTPOINTS "$dev" | tr -d '[:space:]') ]] || { echo "refused: $dev is mounted"; exit 1; }
size=$(stat -Lc %s "$image"); (( $(blockdev --getsize64 "$dev") > size ))
[[ $(sha256sum < "$image" | cut -d' ' -f1) == "$expected" ]] || { echo "refused: image hash differs"; exit 1; }
echo "target $dev verified; writing $size bytes"
M=4194304
# Not bootable until everything else is in place.
dd if=/dev/zero of="$dev" bs=$M count=1 oflag=direct conv=fsync status=none
# Keep blocks that an interrupted run already wrote correctly.
start=$(python3 -I - "$image" "$dev" <<'P'
import sys
M=4194304
with open(sys.argv[1],'rb') as a, open(sys.argv[2],'rb') as b:
    a.seek(M); b.seek(M); n=1
    while True:
        x=a.read(M)
        if not x or x!=b.read(M): break
        n+=1
print(n)
P
)
echo "already correct: $((start*4)) MiB"
dd if="$image" of="$dev" bs=$M skip=$start seek=$start oflag=direct conv=fsync,notrunc status=none
dd if="$image" of="$dev" bs=$M count=1 oflag=direct conv=fsync,notrunc status=none
# Room behind the image where a start on a real machine records its log.
if (( size < 4096*1048576 && $(blockdev --getsize64 "$dev") > 4108*1048576 )); then
    { printf XOS_STICK_LOG_V1; cat /dev/zero; } 2>/dev/null | head -c 12582912 \
        | dd of="$dev" bs=1M seek=4096 iflag=fullblock conv=fsync,notrunc status=none || true
fi
sync; blockdev --flushbufs "$dev"
echo "written; reading back"
actual=$(dd if="$dev" bs=4M iflag=direct,count_bytes count="$size" status=none | sha256sum | cut -d' ' -f1)
echo "readback $actual"
[[ $actual == "$expected" ]] || { echo "FAILED: readback differs"; exit 1; }
udevadm settle; udisksctl power-off -b "$dev" && echo "ejected"
echo XOS_STICK_VERIFIED
