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
# Native stereo_analysis reads beyond eBands for custom modes with fewer than 13 bands.
# Compare those modes with the same safe coupled-stereo fallback as Blood.
sed -i '/static int stereo_analysis(const CELTMode \*m, const celt_norm \*X,/{n;n;a\   if (m->nbEBands < 13) return 0;
}' "$opus/celt/celt_encoder.c"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -DFIXED_POINT -DDISABLE_FLOAT_API -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" "$test_dir/fixed_encoder.c" "$opus/libopus.a" -lm -o "$tmp/decoder"
mkdir -p "$tmp/blood/tests"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/fixed_encoder.blood.in" "$tmp/blood/tests/digest.blood"
"$tmp/decoder" > "$tmp/results"
cd "$tmp/blood"
awk '/^test /{n++; if(n%16==1) {f=sprintf("tests/fixed%03d.blood",n); print "namespace opus" > f}} f {print > f}' "$tmp/results"
blood test --release -k "native fixed encoder"
