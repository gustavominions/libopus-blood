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
for name in opus96_decode opus96_transition opus96_multi_decode; do
    cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -I"$tmp/native/include" -I"$tmp/native/celt" -I"$tmp/native/silk" -I"$tmp/native/src" "$test_dir/$name.c" "$tmp/native/libopus.a" -lm -o "$tmp/$name"
done
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cd "$tmp/blood"
for name in opus96_decode opus96_transition opus96_multi_decode; do
    cp "$test_dir/$name.blood.in" main.blood
    "$tmp/$name" > records.bin
    blood run --release opus.main
done
