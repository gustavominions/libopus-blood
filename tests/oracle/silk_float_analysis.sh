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
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -I"$tmp/opus/include" -I"$tmp/opus/celt" -I"$tmp/opus/silk" -I"$tmp/opus/silk/float" "$test_dir/silk_float_analysis.c" "$tmp/opus/libopus.a" -lm -o "$tmp/clip"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/silk_float_analysis.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/clip" > "$tmp/expected"
blood run --release opus.main > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
printf '%s silk floating point analysis cases match native\n' "$(wc -l < "$tmp/actual")"
