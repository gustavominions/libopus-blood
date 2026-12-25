#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
flags=''
if [ "${SOURCE96:-0}" = 1 ]; then flags="-DSOURCE96"; fi
if [ "${IGNORE_EXTENSIONS:-0}" = 1 ]; then flags="$flags -DIGNORE_EXTENSIONS"; fi
cc -O2 $flags -DUSE_ALLOCA -DENABLE_QEXT -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/native/include" -I"$tmp/native/celt" "$test_dir/qext_decode.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/qext_decode.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
if [ "${IGNORE_EXTENSIONS:-0}" = 1 ]; then sed -i 's/let test_ignore=false/let test_ignore=true/' main.blood; fi
"$tmp/oracle" > records.bin
blood run --release opus.main
