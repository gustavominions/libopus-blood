#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

mkdir "$tmp/opus"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='OPUS_AMBISONICS_MAX_ORDER=12' libopus.a
cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" \
    -I"$opus/silk" -I"$opus/src" "$test_dir/projection_decode.c" "$opus/libopus.a" -lm -o "$tmp/multi"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/projection_hoa.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/packets"
"$tmp/multi" 28 < "$tmp/packets"
