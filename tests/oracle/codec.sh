#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" \
    -I"$opus/silk" -I"$opus/src" "$test_dir/encode.c" "$opus/libopus.a" -lm -o "$tmp/encode"
cc -O2 -I"$opus/include" "$test_dir/decode.c" "$opus/libopus.a" -lm -o "$tmp/decode"
mkdir -p "$tmp/blood/tests"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
"$tmp/encode" > "$tmp/blood/tests/upstream_decoder_tests.blood"
cd "$tmp/blood"
blood test --release -k "upstream decoder"
cp "$test_dir/encode.blood.in" main.blood
blood run --release opus.main > "$tmp/packets"
"$tmp/decode" < "$tmp/packets"
