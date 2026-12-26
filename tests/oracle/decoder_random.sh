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
flags=
fixed=
defs=ENABLE_QEXT
if [ "${FIXED:-0}" = 1 ]; then flags=-DFIXED_POINT; fixed=FIXED_POINT=1; fi
if [ "${RES24:-0}" = 1 ]; then test "${FIXED:-0}" = 1; flags="$flags -DENABLE_RES24"; defs="$defs ENABLE_RES24"; fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
if [ "${FEC:-0}" = 1 ]; then flags="$flags -DORACLE_FEC"; fi
if [ "${CAPACITY:-0}" = 1 ]; then test "${FEC:-0}" = 0; flags="$flags -DORACLE_CAPACITY"; fi
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/decoder_random.c" "$tmp/opus/libopus.a" -lm -o "$tmp/decode"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/decoder_random.blood.in" "$tmp/blood/main.blood"
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusDecoder/OpusFixedDecoder/g;s/OpusScratch/OpusFixedScratch/g;s/0.0f32;23040/0i16;23040/;s/-12345.0/-12345/g;s/decode_float_checked(/decode_checked(/;s/decode_fec_float_checked(/decode_fec_checked(/;/for v in pcm\[\.\.end\]/d' "$tmp/blood/main.blood"
fi
if [ "${RES24:-0}" = 1 ]; then
    sed -i 's/OpusFixedDecoder.new_rate/OpusFixedDecoder.new_res24/;s/0i16;23040/0i32;23040/;s/\.decode_checked(/.decode24_checked(/;s/\.decode_fec_checked(/.decode_fec24_checked(/' "$tmp/blood/main.blood"
fi
if [ "${FEC:-0}" = 1 ]; then sed -i 's/ORACLE_FEC:bool=false/ORACLE_FEC:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${CAPACITY:-0}" = 1 ]; then sed -i 's/ORACLE_CAPACITY:bool=false/ORACLE_CAPACITY:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
"$tmp/decode" > "$tmp/expected"
blood run --release opus.main > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
printf '%s random packet results match native\n' "$(wc -l < "$tmp/actual")"
