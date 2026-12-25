#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/float" "$tmp/fixed" "$tmp/blood"
for variant in float fixed; do
    git -C "$opus" archive HEAD | tar -x -C "$tmp/$variant"
done
make -s -C "$tmp/float" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
make -s -C "$tmp/fixed" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES='ENABLE_QEXT ENABLE_RES24 ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -DUSE_ALLOCA -DENABLE_QEXT -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/float/include" -I"$tmp/float/celt" "$test_dir/qext96_comb.c" "$tmp/float/libopus.a" -lm -o "$tmp/float_oracle"
cc -O2 -DUSE_ALLOCA -DFIXED_POINT -DENABLE_QEXT -DENABLE_RES24 -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/fixed/include" -I"$tmp/fixed/celt" "$test_dir/qext96_comb.c" "$tmp/fixed/libopus.a" -lm -o "$tmp/fixed_oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cd "$tmp/blood"
cp "$test_dir/qext96_comb.blood.in" main.blood
blood run --release opus.main > "$tmp/values"
"$tmp/float_oracle" > "$tmp/float_values"
"$tmp/fixed_oracle" > "$tmp/fixed_values"
awk 'NR % 2 == 1' "$tmp/values" > "$tmp/fixed_blood"
awk 'NR % 2 == 0' "$tmp/values" > "$tmp/float_blood"
cmp "$tmp/fixed_blood" "$tmp/fixed_values"
awk '
    NR == FNR {count[FNR]=NF; for(i=1;i<=NF;i++) v[FNR,i]=$i; rows=FNR; next}
    NF != count[FNR] {exit 1}
    {for(i=1;i<=NF;i++) {d=$i-v[FNR,i]; if(d<0)d=-d; if(d>0.000002)exit 1}}
    END {if(FNR!=rows || rows!=128)exit 1}
' "$tmp/float_values" "$tmp/float_blood"
printf '%s\n' '128 fixed and 128 float 96k comb configurations match'
