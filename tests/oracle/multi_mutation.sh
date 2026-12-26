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
flags=-DENABLE_QEXT
defs='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
fixed=
if [ "${FIXED:-0}" = 1 ]; then
    flags="$flags -DFIXED_POINT"
    fixed=FIXED_POINT=1
fi
if [ "${RES24:-0}" = 1 ]; then
    test "${FIXED:-0}" = 1
    flags="$flags -DENABLE_RES24"
    defs="$defs ENABLE_RES24"
fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/multi_mutation.c" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/multi_mutation.blood.in" "$tmp/blood/main.blood"
if [ "${INDEPENDENT:-0}" = 1 ]; then
    sed -i 's/let coupled=if ch==8 {4u64} else {ch\/4}/let coupled=0u64/' "$tmp/blood/main.blood"
fi
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusMultiEncoder.new(/OpusFixedMultiEncoder.new(/;s/OpusMultiDecoder.new_rate(/OpusFixedMultiDecoder.new_rate(/;s/Vec.filled(max\*ch,0f32)/Vec.filled(max*ch,0i16)/g;s/=-12345.0/=-12345/g;s/!x\[i\].is_finite()||x\[i\].to_bits()!=y\[i\].to_bits()/x[i]!=y[i]/;s/!= -12345.0/!= -12345/g;s/decode_fec_float/decode_fec/g;s/\.decode_float(/.decode(/g;s/\.decode_float_checked(/.decode_checked(/g;s/decode_float_parallel/decode_parallel/g' "$tmp/blood/main.blood"
fi
if [ "${RES24:-0}" = 1 ]; then
    sed -i 's/OpusFixedMultiEncoder.new(/OpusFixedMultiEncoder.new_res24(/;s/OpusFixedMultiDecoder.new_rate(/OpusFixedMultiDecoder.new_res24(/;s/Vec.filled(max\*ch,0i16)/Vec.filled(max*ch,0i32)/g;s/decode_fec_parallel/decode_fec24_parallel/g;s/decode_fec(/decode_fec24(/g;s/decode_parallel/decode24_parallel/g;s/\.decode(/.decode24(/g;s/\.decode_checked(/.decode24_checked(/g;s/decode_fec_checked(/decode_fec24_checked(/g' "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
if [ "${ASAN:-0}" = 1 ]; then
    blood build opus.main --release --asan -o "$tmp/port"
else
    blood build opus.main --release -o "$tmp/port"
fi
"$tmp/port" > "$tmp/mutations"
"$tmp/native" < "$tmp/mutations"
