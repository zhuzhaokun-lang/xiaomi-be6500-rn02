#!/bin/bash
set -euo pipefail
export SOURCE_DATE_EPOCH=1797571675
test ! -e root
echo 'f1f310b52b2d2d71230163ad8fb19ccf3bd89c6b4c9a7e82de151750871560c3  cfg-rom.squashfs' |sha256sum -c -
fakeroot bash <<'FAKE'
set -eu
unsquashfs4 -no-progress -d root cfg-rom.squashfs >unpack.log
test -c root/dev/console
test -f root/tmp/log/apk.log
test ! -L root/tmp/log/apk.log
: >root/tmp/log/apk.log
touch -d "@$SOURCE_DATE_EPOCH" root/tmp/log/apk.log
mksquashfs4 root rn02-rom.squashfs -nopad -noappend -root-owned -comp xz -Xpreset 9 -Xe -Xlc 0 -Xlp 2 -Xpb 2 -b 512k -no-xattrs -block-readers 4 -small-readers 4 -processors 4 -no-progress >pack.log
unsquashfs4 -no-progress -d verify rn02-rom.squashfs >verify.log
test -c verify/dev/console
test -x verify/etc/rc.d/S09rn02-plugins
test -x verify/etc/rc.d/S99rn02-boot-ok
test ! -s verify/tmp/log/apk.log
test "$(stat -c%s rn02-rom.squashfs)" -le 16252928
FAKE
