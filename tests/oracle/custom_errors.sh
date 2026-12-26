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
if [ "${FIXED:-0}" = 1 ]; then
    flags=-DFIXED_POINT
    fixed=FIXED_POINT=1
fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/custom_errors.c" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/custom_errors.blood.in" "$tmp/blood/main.blood"
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusCustomEncoder.new(mode)/OpusCustomFixedEncoder.new_checked(mode)?/;s/OpusCustomDecoder.new(mode)/OpusCustomFixedDecoder.new_checked(mode)?/;s/encode16_checked/encode_checked/g;s/\.encode16(/.encode(/g;s/decode16_checked/decode_checked/g;s/let e=OpusCustomFixedEncoder.new_checked(mode)?/let e=match OpusCustomFixedEncoder.new(mode) {.Some(v)=>v,_=>return 1}/;s/let d=OpusCustomFixedDecoder.new_checked(mode)?/let d=match OpusCustomFixedDecoder.new(mode) {.Some(v)=>v,_=>return 1}/' "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
"$tmp/native" > "$tmp/expected"
blood run --release opus.main > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
printf '%s custom codec status cases match native\n' "$(wc -l < "$tmp/actual")"
