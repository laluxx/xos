# recorder.sh early|live|installed. Records this start behind the image on the
# stick, so a failure on a real machine can be read afterwards. It writes only
# to a USB stick that write-stick.sh stamped at this exact place.
find_stick() {
    local device
    for device in /dev/sd[a-z]; do
        [ -b "$device" ] || continue
        [ "$(dd if="$device" bs=1M skip=4096 count=1 status=none 2>/dev/null | head -c 16 | tr -d '\0')" = XOS_STICK_LOG_V1 ] || continue
        case $(readlink -f "/sys/class/block/${device#/dev/}") in */usb*) echo "$device"; return;; esac
    done
    return 1
}
facts() {
    echo "== $1 at $(cut -d' ' -f1 /proc/uptime)s"
    cat /sys/class/dmi/id/sys_vendor /sys/class/dmi/id/product_name /sys/class/dmi/id/bios_version 2>/dev/null
    cat /proc/cmdline; grep -E 'MemTotal|MemAvailable' /proc/meminfo
    echo "-- display"; ls /dev/dri /dev/fb0 2>&1; cat /sys/class/drm/card*/device/uevent 2>/dev/null
    echo "-- disks"; cat /proc/partitions; ls -l /dev/disk/by-label 2>&1
    echo "-- waiting for"; timeout 5 systemctl list-jobs --no-pager 2>&1
    echo "-- failed"; timeout 5 systemctl --failed --no-pager 2>&1
    echo "-- time"; timeout 5 systemd-analyze blame --no-pager 2>/dev/null | grep -v '\.device$' | head -n 40
}
record() { # OFFSET-MIB SIZE-MIB, text on stdin
    { head -c $(($2*1048576-1)); head -c $(($2*1048576)) /dev/zero 2>/dev/null; } | head -c $(($2*1048576)) \
        | dd of="$stick" bs=1M seek=$((4096+$1)) iflag=fullblock conv=fsync,notrunc status=none
}
