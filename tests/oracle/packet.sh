#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

cc -O2 -ffunction-sections -fdata-sections -DOPUS_BUILD -DUSE_ALLOCA \
    -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" \
    -c "$opus/src/opus.c" -o "$tmp/opus.o"
cc -O2 -DOPUS_BUILD -DUSE_ALLOCA \
    -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" \
    -Wl,--gc-sections "$test_dir/packet.c" "$tmp/opus.o" -o "$tmp/packet"
"$tmp/packet"
