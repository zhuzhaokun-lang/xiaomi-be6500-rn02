#!/usr/bin/env bash
# Host-only. Run with a prepared OpenWrt tree, a clean empty output directory,
# and matching LuCI translations compiled in the same tree.
set -euo pipefail
export src=$(realpath "$1")
export here=$(cd "$(dirname "$0")" && pwd)
export zh=$(realpath "$2")
export out=$PWD
export PATH="$src/staging_dir/host/bin:$PATH"
export SOURCE_DATE_EPOCH=1797571675
k="$src/build_dir/target-aarch64_cortex-a53_musl/linux-qualcommbe_ipq53xx"
test ! -e root
test -e "$k/root.squashfs"
test -f "$src/private-key.pem"
cp "$k/image-ipq5312-be6500.dtb" split.dtb
# Preserve the two fdtput passes used to produce the reference DTB.
fdtput -t s split.dtb /chosen bootargs-append ' ubi.mtd=rootfs ubi.block=0,1 root=/dev/ubiblock0_1 rootfstype=squashfs cma=0 console=ttyMSM0,115200n8'
fdtput -t s split.dtb /chosen bootargs-append ' ubi.mtd=rootfs ubi.mtd=overlay,0,20,1 ubi.block=1,rn02_rom root=/dev/ubiblock1_0 rootfstype=squashfs cma=0 console=ttyMSM0,115200n8'
gzip -n -9 -c "$k/Image" >kernel.gz
cp "$here/split.its" .
mkimage -f split.its split-kernel.itb
test "$(fdtget split-kernel.itb /configurations default)" = config@mi01.2
cp "$k/root.squashfs" input.squashfs
fakeroot bash <<'FAKE'
set -euo pipefail
unsquashfs4 -no-progress -d root input.squashfs
test -c root/dev/console
cmp "$src/public-key.pem" root/etc/apk/keys/public-key.pem
local_apk() {
  apk --no-network --no-progress --repositories-file /dev/null --no-scripts --root "$out/root" --arch aarch64_cortex-a53 --keys-dir "$out/root/etc/apk/keys" "$@"
}
local_apk add "$zh"/luci-i18n-{base,firewall,package-manager}-zh-cn-*.apk
mapfile -t drop < "$here/removed.txt"
local_apk del "${drop[@]}"
q=lib/firmware/ath12k/QCN9274
p=ath12k-firmware-qcn9274-ddwrt
mkdir -p "subset/$q/hw1.0" subset/lib/apk/packages
cp -a "root/$q/hw1.0/Notice.txt" "subset/$q/hw1.0/"
cp -a "root/$q/hw2.0" "subset/$q/"
(cd subset && find "$q" -type f -printf '/%p\n' | LC_ALL=C sort >"lib/apk/packages/$p.list")
chown -R 0:0 subset
SOURCE_DATE_EPOCH=0 apk mkpkg --info "name:$p" --info 'version:2026.11.07~774f0cca-r2' \
  --info 'description:QCN9274 hw2.0 firmware for RN02, local subset' --info 'arch:aarch64_cortex-a53' \
  --info 'origin:feeds/base/firmware/ath12k-firmware' --info 'url:https://github.com/VIKINGYFY/ath12k-firmware-ddwrt.git' \
  --info 'depends:libc' --info "provides:$p-any" --info 'tags:openwrt:section=firmware' \
  --files "$out/subset" --sign-key "$src/private-key.pem" --output "$out/rn02-qcn9274.apk"
local_apk add "$out/rn02-qcn9274.apk"
cp -R "$here/overlay/." root/
chmod 755 root/etc/init.d/rn02-*
chmod 775 root/etc/board.d/02_network
ln -sf ../init.d/rn02-boot-ok root/etc/rc.d/S99rn02-boot-ok
ln -sf ../init.d/rn02-plugins root/etc/rc.d/S09rn02-plugins
: >root/tmp/log/apk.log
test ! -e root/etc/dropbear/authorized_keys
test ! -e root/etc/config/wireless
grep -q '^root::' root/etc/shadow
mksquashfs4 root rn02-rom.squashfs -nopad -noappend -root-owned -comp xz -Xpreset 9 -Xe -Xlc 0 -Xlp 2 -Xpb 2 -b 512k -no-xattrs -block-readers 4 -small-readers 4 -processors 4 -no-progress
FAKE
for spec in split-kernel.itb:50 rn02-rom.squashfs:128; do
  size=$(stat -c%s "${spec%:*}")
  test "$(((size + 126975) / 126976))" = "${spec#*:}"
done
for n in 19 23; do
  ubinize -Q "$((SOURCE_DATE_EPOCH+n))" -o "rn02-split-mtd$n.ubi" -p 128KiB -m 2048 -s 2048 -O 2048 "$here/part$n.ini"
done
sha256sum split-kernel.itb rn02-rom.squashfs rn02-split-mtd*.ubi
