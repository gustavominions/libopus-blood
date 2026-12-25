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
opus="$tmp/native"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -DENABLE_OSCE -DENABLE_OSCE_BWE -DDISABLE_LACE -DDISABLE_NOLACE -DDISABLE_BBWENET \
    -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" \
    -I"$opus/src" "$test_dir/osce_features.c" "$opus/dnn/osce_features.c" "$opus/dnn/freq.c" \
    "$opus/dnn/burg.c" "$opus/dnn/lpcnet_tables.c" "$opus/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/osce_features.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/oracle" < "$tmp/values"
