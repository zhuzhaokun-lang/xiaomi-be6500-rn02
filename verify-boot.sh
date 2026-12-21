#!/bin/sh
set -eu
test "$(cat /tmp/sysinfo/board_name)" = xiaomi,be6500
test "$(cat /sys/class/ubi/ubi0/mtd_num)" = 19
test "$(cat /sys/class/ubi/ubi1/mtd_num)" = 23
test "$(cat /sys/class/ubi/ubi0_2/reserved_ebs)" = 262
test "$(cat /sys/class/ubi/ubi1_1/reserved_ebs)" = 62
test "$(fw_printenv -n flag_try_sys1_failed)" = 0
test "$(fw_printenv -n flag_boot_rootfs)" = 0
test "$(fw_printenv -n flag_last_success)" = 0
test "$(fw_printenv -n flag_boot_success)" = 1
test "$(fw_printenv -n flag_ota_reboot)" = 0
grep -q ' /rom squashfs ro,' /proc/mounts
grep -q '^/dev/ubi0_2 /overlay ubifs rw,' /proc/mounts
echo '612302f443126e7de960df41b4c0a7ec32b579ff870e602c4f8db29970b699d3  /dev/ubi0_0' | sha256sum -c -
echo 'f682af3b166e536f146ab5492e955e01532c695ef98b9bf3781e46db10fc444d  /dev/ubi1_0' | sha256sum -c -
for n in wan lan1 lan2 lan3; do test -e "/sys/class/net/$n"; done
echo 'RN02 slot 0 and ROM OK'
if [ "${1:-}" = full ]; then
  test "$(cat /sys/class/ubi/ubi2/mtd_num)" = 20
  test "$(cat /sys/class/ubi/ubi2_0/reserved_ebs)" = 312
  /etc/init.d/rn02-plugins check
  echo 'RN02 plugin mounts OK'
fi
