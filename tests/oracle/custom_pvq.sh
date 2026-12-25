#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" \
    "$test_dir/custom_pvq.c" "$opus/celt/cwrs.c" "$opus/celt/entenc.c" "$opus/celt/entdec.c" \
    "$opus/celt/entcode.c" -lm -o "$tmp/pvq"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/custom_pvq.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/blood_values"
"$tmp/pvq" > "$tmp/c_values"
cmp "$tmp/blood_values" "$tmp/c_values"
cat "$tmp/c_values"
