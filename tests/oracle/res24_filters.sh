#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES='ENABLE_RES24 ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -DDISABLE_FLOAT_API -DFIXED_POINT -DENABLE_RES24 -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/silk/fixed" -I"$opus/src" "$test_dir/res24_filters.c" "$opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/res24_filters.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/native" > "$tmp/expected"
blood run --release opus.main > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
printf '%s res24 filter sequences match native exactly\n' "$(wc -l < "$tmp/actual")"
