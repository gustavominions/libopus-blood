#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" \
    "$test_dir/range.c" "$opus/celt/entenc.c" "$opus/celt/entdec.c" \
    "$opus/celt/entcode.c" -o "$tmp/range"
"$tmp/range"
