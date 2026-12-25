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
cc -O2 -DUSE_ALLOCA -DENABLE_QEXT -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/native/include" -I"$tmp/native/celt" "$test_dir/qext_shape.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/qext_shape.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/oracle" > "$tmp/expected"
diff "$tmp/values" "$tmp/expected"
printf '%s\n' '1536 qext float shape configurations match'
mkdir "$tmp/fixed"
git -C "$opus" archive HEAD | tar -x -C "$tmp/fixed"
make -s -C "$tmp/fixed" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="ENABLE_QEXT ENABLE_RES24 ENABLE_OPUS_CUSTOM_API CUSTOM_MODES" libopus.a
cc -O2 -DUSE_ALLOCA -DFIXED_POINT -DENABLE_QEXT -DENABLE_RES24 -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/fixed/include" -I"$tmp/fixed/celt" "$test_dir/qext_shape.c" "$tmp/fixed/libopus.a" -lm -o "$tmp/oracle_fixed"
cp "$test_dir/qext_fixed_shape.blood.in" "$tmp/blood/main.blood"
blood run --release opus.main > "$tmp/values_fixed"
"$tmp/oracle_fixed" > "$tmp/expected_fixed"
diff "$tmp/values_fixed" "$tmp/expected_fixed"
printf "%s\n" "1536 qext fixed shape configurations match"
