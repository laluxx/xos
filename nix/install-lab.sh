# Guest-only script: called exclusively by the dedicated lab NixOS module.
set -Eeuo pipefail
step=preflight
completed=0
trap 'rc=$?; xos-install-progress failed "$step" "$completed" 8 || true; printf "XOS lab failed at %s (line %s, exit %s)\n" "$step" "$LINENO" "$rc" >&2; exit "$rc"' ERR
progress() {
    step=$1
    case "$step" in
        partition) completed=1 ;; filesystem) completed=2 ;; mount) completed=3 ;;
        realize-system) completed=4 ;; write-generation-evidence) completed=5 ;;
        sync-and-unmount) completed=6 ;;
    esac
    xos-install-progress installing "$step" "$completed" 8
    printf 'XOS lab stage: %s\n' "$step"
}
phase_file=/sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-lab/raw
progress virtual-machine
systemd-detect-virt --vm --quiet
progress firmware-token
[[ -r "$phase_file" && $(tr -d '\000' < "$phase_file") == install ]]
progress device-settle
udevadm settle --timeout=30
# Require the dedicated virtio serial and exactly one whole disk. Never choose
# a disk by size or enumeration order. The host attaches only a fresh QCOW2.
target=/dev/disk/by-id/virtio-xos-install-lab
progress target-identity
[[ -L "$target" && $(readlink -f "$target") == /dev/vda && -b "$target" ]]
progress whole-disk-inventory
"$BASH" "$2"
progress target-layout
layout=$(lsblk --noheadings --raw --output TYPE "$target")
printf 'XOS lab target layout: %s\n' "$layout"
[[ $layout == disk ]]
progress signature-check
signatures=$(wipefs --noheadings "$target")
[[ -z $signatures ]]
progress mount-check
mounts=$(lsblk -nr -o MOUNTPOINTS "$target")
[[ -z $mounts ]]
progress mountpoint-check
! mountpoint -q /mnt || { echo "XOS lab refused mounted /mnt" >&2; exit 1; }
progress holder-check
[[ -z $(ls -A /sys/class/block/vda/holders) ]]
progress writable-check
[[ $(blockdev --getro "$target") == 0 ]]
progress size-check
[[ $(blockdev --getsize64 "$target") == 34359738368 ]]
progress bios-check
[[ ! -e /sys/firmware/efi ]]
# A DOS partition table with a 1 MiB GRUB embedding gap, BIOS-only lab.
progress partition
printf 'label: dos\nstart=2048, type=83, bootable\n' | sfdisk "$target"
udevadm settle --timeout=30
[[ -b /dev/vda1 ]]
progress filesystem
mkfs.ext4 -L XOS_LAB_ROOT /dev/vda1
progress mount
mount /dev/vda1 /mnt
trap 'umount -R /mnt || true' EXIT
progress realize-system
nixos-install --root /mnt --system "$1" --no-root-passwd --no-channel-copy --option substituters ""
progress write-generation-evidence
install -d -m 0700 /mnt/var/lib/xos
printf '%s\n' "$1" > /mnt/var/lib/xos/install-lab
progress sync-and-unmount
sync
umount -R /mnt
trap - EXIT
xos-install-progress complete ready-to-reboot 8 8
printf 'XOS_LAB_INSTALLED_V1\n' > /dev/ttyS0
completion_file=/sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-ui/raw
completion=poweroff
if [[ -r "$completion_file" ]]; then completion=$(tr -d '\000' < "$completion_file"); fi
# An ignored completion == offer keeps the live desktop running indefinitely.
xos-install-complete "$completion"
