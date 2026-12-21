#!/bin/sh
# Run on an isolated Linux PC, from the unpacked firmware directory.
# Argument is a new private directory OUTSIDE this directory.
set -eu
umask 077
dest=${1:?new backup directory required}
mkdir "$dest"
secure=$(cd "$dest" && pwd -P)
case "$secure/" in "$(pwd -P)/"*) echo 'Keep backups outside the firmware directory' >&2; exit 1 ;; esac
host=root@192.168.31.1
get() {
  n="$1"
  f=mtd$n
  ssh -T "$host" "cat /dev/${f}ro" >"$secure/$f.img"
  (cd "$secure" && sha256sum "$f.img") >"$secure/$f.check"
  h=$(cut -d' ' -f1 "$secure/$f.check")
  test -s "$secure/$f.img"
  ssh -T "$host" "echo '$h  /dev/${f}ro' | sha256sum -c -"
  printf '%s\n' "$h" >"$secure/$f.sha256"
}
if [ "${2:-}" = refresh20 ]; then
  get 20
else
  ssh -T "$host" 'cat /proc/mtd' >"$secure/partitions.txt"
  for n in $(sed -n 's/^mtd\([0-9][0-9]*\):.*/\1/p' "$secure/partitions.txt"); do get "$n"; done
  for n in 13 14 15 17 19 20 23; do test -s "$secure/mtd$n.sha256"; done
fi
echo 'Backup hashes verified'
