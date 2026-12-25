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
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights_blob_plc.bin" --model pitchdnn --model fargan --model plc
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
cc -O2 -U__SSE2__ -U__SSE__ -U__AVX__ -U__AVX2__ -DDISABLE_DEBUG_FLOAT -ffunction-sections -fdata-sections -Wl,--gc-sections -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_DEEP_PLC -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" -I"$opus/silk/float" -I"$opus/src" "$test_dir/lpcnet_plc.c" "$opus/dnn/lpcnet_enc.c" "$opus/dnn/lpcnet_plc.c" "$opus/dnn/plc_data.c" "$opus/dnn/fargan.c" "$opus/dnn/fargan_data.c" "$opus/dnn/freq.c" "$opus/dnn/lpcnet_tables.c" "$opus/dnn/burg.c" "$opus/celt/kiss_fft.c" "$opus/celt/celt_lpc.c" "$opus/celt/pitch.c" "$opus/dnn/pitchdnn.c" "$opus/dnn/pitchdnn_data.c" "$opus/dnn/nnet.c" "$opus/dnn/nnet_default.c" "$opus/dnn/parse_lpcnet_weights.c" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/lpcnet_plc.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/native" weights_blob_plc.bin < "$tmp/values"
