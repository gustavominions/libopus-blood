#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
model=$(realpath "${2:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
opus="$tmp/native"
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights.bin" --model bbwenet
tar -xzf "$model" -C "$opus" dnn/bbwenet_data.c dnn/bbwenet_data.h
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -DENABLE_OSCE -DENABLE_OSCE_BWE -DDISABLE_LACE -DDISABLE_NOLACE -DUSE_WEIGHTS_FILE -DDISABLE_DEBUG_FLOAT \
    -DOPUS_BUILD -DUSE_ALLOCA -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ \
    -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" -I"$opus/src" \
    "$test_dir/bbwenet.c" "$opus/dnn/bbwenet_data.c" "$opus/dnn/osce_features.c" "$opus/dnn/nndsp.c" \
    "$opus/dnn/nnet.c" "$opus/dnn/nnet_default.c" "$opus/dnn/parse_lpcnet_weights.c" "$opus/dnn/freq.c" \
    "$opus/dnn/burg.c" "$opus/dnn/lpcnet_tables.c" "$opus/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/bbwenet.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/oracle" weights.bin < "$tmp/values"
