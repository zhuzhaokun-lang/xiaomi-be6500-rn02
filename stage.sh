#!/bin/sh
# Experimental RN02 layout construction. No default action or reboot.
# Execute only in the matching initramfs after verifying off-device backups.
set -eu
cd /tmp/rn02
trap 'echo "STOP. Stay in RAM. Check the console before any further action." >&2' EXIT
sh ./check.sh
eq() { test "$(cat "$1")" = "$2"; }
sum() { echo "$1  $2" | sha256sum -c -; }
blank() { test -z "$(ls -A "$1")"; }
proof() {
  test -f "./backup/mtd$1.sha256"
  h="$(cat "./backup/mtd$1.sha256")"
  test "${#h}" = 64
  case "$h" in *[!0-9a-f]*) exit 1 ;; esac
  sum "$h" "/dev/mtd${1}ro"
  eq "/sys/class/mtd/mtd$1/ecc_failures" 0
}
attach() {
  ubiattach -m "$1" -d "$2"
  eq "/sys/class/ubi/ubi$2/mtd_num" "$1"
  eq "/sys/class/ubi/ubi$2/ro_mode" 0
}
vol() {
  u=/sys/class/ubi/ubi$1
  eq "$u/name" "$2"
  eq "$u/reserved_ebs" "$3"
  eq "$u/corrupted" 0
  eq "$u/upd_marker" 0
  eq "$u/type" dynamic
}
kernel() {
  vol 0_0 kernel 50
  vol 0_2 rootfs_data 262
  test ! -e /sys/class/ubi/ubi0_1
  sum 612302f443126e7de960df41b4c0a7ec32b579ff870e602c4f8db29970b699d3 /dev/ubi0_0
}
rom() {
  vol 1_0 rn02_rom 128
  vol 1_1 cfg 62
  sum f682af3b166e536f146ab5492e955e01532c695ef98b9bf3781e46db10fc444d /dev/ubi1_0
}
webmarker='xiaomi,be6500 overlay 106168320 cfg rn02-web v1'
checkweb() {
  mkdir check-web
  mount -t ubifs -o ro /dev/ubi1_1 check-web
  eq check-web/.rn02-web-volume "$webmarker"
  umount check-web
  rmdir check-web
}
case "${1:-}" in
  prepare)
    proof 19
    proof 20
    proof 23
    sum 8fecf636d41fa0d45bd265acfeb840f10a24d3d92c4e50a9f7228ead50f5809c rn02-split-mtd23.ubi
    sum 30dd0c430beba25eb751e0969b5c4c2c9fb7d732fe9cbdbfd11c189b1bb16225 rn02-split-mtd19.ubi
    mkdir prepared
    ;;
  erase-23)
    test -d prepared
    proof 23
    sum 8fecf636d41fa0d45bd265acfeb840f10a24d3d92c4e50a9f7228ead50f5809c rn02-split-mtd23.ubi
    mkdir writing-23
    ubiformat /dev/mtd23 -y -f rn02-split-mtd23.ubi
    sync
    attach 23 1
    rom
    sum 266dc50e249dc582046afb2d62c71ca89b1c915e7792cd306b72996671faddb2 /dev/ubi1_1
    mkdir web
    mount -t ubifs /dev/ubi1_1 web
    blank web
    chmod 700 web
    mkdir -m 755 web/www
    mkdir -m 700 web/work-www
    echo "$webmarker" >web/.rn02-web-volume
    sync
    umount web
    checkweb
    rom
    ubidetach -m 23
    mkdir verified-23
    ;;
  erase-19)
    test -d verified-23
    proof 19
    proof 20
    attach 23 1
    rom
    checkweb
    ubidetach -m 23
    sum 30dd0c430beba25eb751e0969b5c4c2c9fb7d732fe9cbdbfd11c189b1bb16225 rn02-split-mtd19.ubi
    mkdir writing-19
    ubiformat /dev/mtd19 -y -f rn02-split-mtd19.ubi
    sync
    attach 19 0
    kernel
    ubidetach -m 19
    mkdir verified-19
    ;;
  erase-backup-slot-20)
    # Separate RAM session only after successful unattended slot 0 boot.
    test ! -d prepared
    test ! -d writing-19
    test "$(cat ./slot0-ok)" = 'RN02 slot 0 and ROM OK'
    attach 19 0
    kernel
    attach 23 1
    rom
    checkweb
    ubidetach -m 23
    ubidetach -m 19
    proof 20
    mkdir writing-20
    ubiformat /dev/mtd20 -y
    sync
    attach 20 2
    eq /sys/class/ubi/ubi2/avail_eraseblocks 312
    ubimkvol /dev/ubi2 -n 0 -N rn02_plugins -m
    vol 2_0 rn02_plugins 312
    mkdir programs
    mount -t ubifs /dev/ubi2_0 programs
    blank programs
    chmod 700 programs
    mkdir -m 755 programs/usr programs/www
    mkdir -m 700 programs/work-usr programs/work-www
    echo 'xiaomi,be6500 rootfs_1 61079552 rn02_plugins v1' >programs/.rn02-volume
    sync
    umount programs
    mount -t ubifs -o ro /dev/ubi2_0 programs
    eq programs/.rn02-volume 'xiaomi,be6500 rootfs_1 61079552 rn02_plugins v1'
    umount programs
    ubidetach -m 20
    ;;
  *) echo 'Read FLASH.md first. No operation selected.' >&2; exit 1 ;;
esac
sync
trap - EXIT
echo "OK $1"
