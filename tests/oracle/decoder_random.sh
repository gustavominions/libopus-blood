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
if [ "${FIXED:-0}" = 1 ]; then flags=-DFIXED_POINT; fixed=FIXED_POINT=1; fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES=ENABLE_QEXT libopus.a
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/decoder_random.c" "$tmp/opus/libopus.a" -lm -o "$tmp/decode"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/decoder_random.blood.in" "$tmp/blood/main.blood"
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusDecoder/OpusFixedDecoder/g;s/OpusScratch/OpusFixedScratch/g;s/0.0f32;23040/0i16;23040/;s/-12345.0/-12345/g;s/decode_float(/decode(/;/for v in pcm\[\.\.end\]/d' "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
"$tmp/decode" > "$tmp/expected"
blood run --release opus.main > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
printf '%s random packet results match native\n' "$(wc -l < "$tmp/actual")"
