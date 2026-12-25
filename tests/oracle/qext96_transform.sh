#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/float" "$tmp/fixed" "$tmp/blood"
for variant in float fixed; do
    git -C "$opus" archive HEAD | tar -x -C "$tmp/$variant"
done
make -s -C "$tmp/float" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
make -s -C "$tmp/fixed" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES='ENABLE_QEXT ENABLE_RES24 ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -DUSE_ALLOCA -DENABLE_QEXT -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/float/include" -I"$tmp/float/celt" "$test_dir/custom_mode.c" "$tmp/float/libopus.a" -lm -o "$tmp/float_oracle"
cc -O2 -DUSE_ALLOCA -DFIXED_POINT -DENABLE_QEXT -DENABLE_RES24 -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/fixed/include" -I"$tmp/fixed/celt" "$test_dir/fixed_mdct.c" "$tmp/fixed/libopus.a" -lm -o "$tmp/fixed_oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cd "$tmp/blood"
cp "$test_dir/qext96_mode.blood.in" main.blood
blood run --release opus.main > "$tmp/values"
"$tmp/float_oracle" < "$tmp/values"
cp "$test_dir/qext96_fixed_mdct.blood.in" main.blood
blood run --release opus.main > "$tmp/values_fixed"
"$tmp/fixed_oracle" < "$tmp/values_fixed"
