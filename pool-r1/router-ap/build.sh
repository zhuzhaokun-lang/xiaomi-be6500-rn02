#!/bin/bash
set -euo pipefail
export SOURCE_DATE_EPOCH=1797571675
export base="$rd/dist/files/rn02-pool.squashfs"
echo "396e0fec658c45b977045b2dd31419fc22980694d7f16e02a384cf4e807e1690  $base" | sha256sum -c -
export pkg=$PWD/pkg out=$PWD/release
mkdir -p "$out"
export here=$PWD
chmod 755 "$pkg/etc/init.d/rn02-mode" "$pkg/usr/libexec/rn02-mode"
mkdir -p "$pkg/etc/rc.d"
ln -sfn ../init.d/rn02-mode "$pkg/etc/rc.d/S14rn02-mode"
find "$pkg" -type d -exec chmod 755 '{}' +
find "$pkg" -type f ! -name rn02-mode -exec chmod 644 '{}' +
cd "$(mktemp -d "$here/squash.XXXXXX")"
echo "$PWD" >"$here/last-squash"
fakeroot bash <<'FAKE'
set -euo pipefail
unsquashfs4 -no-progress -d root "$base" > unpack.log
test -c root/dev/console
test -x root/www/cgi-bin/luci
grep -q '^root::' root/etc/shadow
while IFS= read -r rel; do
 [ ! -e "root/$rel" ] && [ ! -L "root/$rel" ] || exit 3
 cp -a "$pkg/$rel" "root/$rel"
done < <(cd "$pkg" && find . \( -type f -o -type l \))
test -x root/etc/rc.d/S14rn02-mode
busybox ash -n root/usr/libexec/rn02-mode
busybox ash -n root/etc/init.d/rn02-mode
mksquashfs4 root rn02-ap.squashfs -nopad -noappend -root-owned -comp xz -Xpreset 9 -Xe -Xlc 0 -Xlp 2 -Xpb 2 -b 512k -no-xattrs -block-readers 4 -small-readers 4 -processors 4 -no-progress >squash.log
unsquashfs4 -no-progress -d checked rn02-ap.squashfs >verify.log
test -c checked/dev/console
test -x checked/etc/rc.d/S14rn02-mode
test -x checked/usr/libexec/rn02-mode
test ! -e checked/etc/rn02-mode
grep -q '^root::' checked/etc/shadow
python3 - <<'PY'
from pathlib import Path
from hashlib import sha256
import stat,os
def entries(p):
 r={}
 for x in p.rglob('*'):
  t=x.lstat().st_mode
  if stat.S_ISREG(t): value=sha256(x.read_bytes()).hexdigest()
  elif stat.S_ISLNK(t): value=os.readlink(x)
  elif stat.S_ISDIR(t): continue
  else: value=x.lstat().st_rdev
  r[str(x.relative_to(p))]=(t,value)
 return r
src=entries(Path('root'))
out=entries(Path('checked'))
app=entries(Path(os.environ["pkg"]))
assert src==out, [f for f in out if src.get(f)!=out[f]][:10]
assert len(app)==6 and all(out[k]==v for k,v in app.items())
assert Path("rn02-ap.squashfs").stat().st_size <= 126976*128
print("SQUASHFS PASS",len(src)-len(app),"original entries and",len(app),"added files incl. startup link")
PY
size=$(stat -c %s rn02-ap.squashfs)
echo "Size=$size Spare=$((126976*128-size))"
cp rn02-ap.squashfs "$here/"
FAKE
