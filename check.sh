#!/bin/sh
# Read-only check. The caller must independently verify the physical RN02 label,
# the stock bootloader, backup copies and the exact initramfs transfer CRC.
set -eu
trap 'echo "STOP: RN02 check failed" >&2' EXIT
eq() { test "$(cat "$1")" = "$2"; }
env_eq() { test "$(fw_printenv -n "$1")" = "$2"; }
part() {
  m=/sys/class/mtd/mtd$1
  eq "$m/name" "$2"
  eq "$m/offset" "$3"
  eq "$m/size" "$4"
  eq "$m/erasesize" 131072
  eq "$m/writesize" 2048
  eq "$m/oobsize" 128
  eq "$m/bad_blocks" 0
  eq "$m/ecc_failures" 0
  test -c "/dev/mtd$1"
  test -c "/dev/mtd${1}ro"
}
eq /tmp/sysinfo/board_name xiaomi,be6500
test "$(uname -r)" = 6.18.67
grep -q '^tmpfs / tmpfs rw,' /proc/mounts
if grep -Eq 'ubi|mtd| /overlay | /rom ' /proc/mounts; then exit 1; fi
for m in /sys/class/ubi/ubi*/mtd_num; do test ! -e "$m"; done
eq /sys/class/mtd/mtd13/name 0:appsblenv
eq /sys/class/mtd/mtd13/offset 11534336
part 19 rootfs 17039360 44040192
part 20 rootfs_1 61079552 44040192
part 23 overlay 106168320 28049408
env_eq bootcmd bootmiwifi
env_eq flag_last_success 0
env_eq flag_boot_rootfs 0
env_eq flag_boot_success 1
env_eq flag_ota_reboot 0
case "$(fw_printenv -n flag_try_sys1_failed)" in 0|1) ;; *) exit 1 ;; esac
allenv=$(fw_printenv)
if printf '%s\n' "$allenv" | grep -q '^owrt_'; then exit 1; fi
unset allenv
for c in ubiformat ubiattach ubidetach ubimkvol ubiupdatevol sha256sum wget; do
  command -v "$c" >/dev/null
done
trap - EXIT
echo 'RN02 RAM layout OK'
