#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -ffunction-sections -Wl,--gc-sections -I"$opus/include" -I"$opus/celt" "$test_dir/celt_plc_math.c" "$opus/celt/celt_lpc.c" "$opus/celt/pitch.c" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
cp "$test_dir/celt_plc_math.blood.in" "$tmp/main.blood"
cd "$tmp"
./native > records.bin
blood run --release opus.main
