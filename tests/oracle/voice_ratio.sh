#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
for mode in float fixed fixed_analysis; do
    mkdir "$tmp/native"
    git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
    fixed=
    flags='-DOPUS_BUILD -DUSE_ALLOCA'
    if [ "$mode" != float ]; then fixed=FIXED_POINT=1; flags="$flags -DFIXED_POINT"; fi
    if [ "$mode" = fixed_analysis ]; then sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$tmp/native/Makefile.unix"; fi
    make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" $fixed libopus.a
    cc -O2 $flags -I"$tmp/native/include" -I"$tmp/native/src" -I"$tmp/native/celt" -I"$tmp/native/silk" "$test_dir/voice_ratio.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
    "$tmp/oracle" >"$tmp/expected"
    cp "$test_dir/voice_ratio.blood.in" "$tmp/blood/main.blood"
    if [ "$mode" != float ]; then sed -i 's/OpusEncoder.new(/OpusFixedEncoder.new(/;s/OpusEncScratch/OpusFixedEncScratch/' "$tmp/blood/main.blood"; fi
    if [ "$mode" = fixed_analysis ]; then sed -i '/let k=OpusFixedEncScratch.new()/i\        e.set_analysis_enabled(true)' "$tmp/blood/main.blood"; fi
    (cd "$tmp/blood" && blood run --release opus.main) >"$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l <"$tmp/actual")" = 216
    echo "$mode: 216 voice ratio control frames match native"
    rm -rf "$tmp/native"
done
