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
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" "$test_dir/custom_dynamic.c" "$opus/libopus.a" -lm -o "$tmp/custom_dynamic"
mkdir -p "$tmp/blood/tests"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
"$tmp/custom_dynamic" > "$tmp/results"
cd "$tmp/blood"
awk '/^test /{n++; if(n%16==1) {f=sprintf("tests/dynamic%03d.blood",n); print "namespace opus" > f}} f {print > f}' "$tmp/results"
blood test --release -k "native dynamic"
