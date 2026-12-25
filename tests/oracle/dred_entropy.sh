#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
model=$(realpath "${2:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
test "$(sha256sum "$model" | cut -d' ' -f1)" = a5177ec6fb7d15058e99e57029746100121f68e4890b1467d4094aa336b6013e
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 libopus.a
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
cc -O2 -U__SSE2__ -U__SSE__ -U__AVX__ -U__AVX2__ -ffunction-sections -fdata-sections -Wl,--gc-sections -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_DRED -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" -I"$opus/silk/float" -I"$opus/src" "$test_dir/dred_entropy.c" "$opus/dnn/dred_encoder.c" "$opus/dnn/dred_decoder.c" "$opus/dnn/dred_coding.c" "$opus/dnn/dred_rdovae_stats_data.c" "$opus/dnn/nnet_default.c" "$opus/libopus.a" -lm -o "$tmp/native"
mkdir "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_entropy.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/native" < "$tmp/values"
