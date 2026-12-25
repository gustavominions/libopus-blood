#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/blood"
cc -O2 -U__SSE2__ -U__SSE__ -U__AVX__ -U__AVX2__ -ffunction-sections -fdata-sections -Wl,--gc-sections -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_DEEP_PLC -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" "$test_dir/lpcnet_freq.c" "$opus/dnn/freq.c" "$opus/dnn/burg.c" "$opus/dnn/lpcnet_tables.c" "$opus/celt/kiss_fft.c" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/lpcnet_freq.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/native" < "$tmp/values"
