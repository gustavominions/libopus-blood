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
for mode in fixed16 fixed24; do
    defs='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
    flags='-DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -DFIXED_POINT'
    if [ "$mode" = fixed24 ]; then
        defs="$defs ENABLE_RES24"
        flags="$flags -DENABLE_RES24"
    fi
    : > "$tmp/expected"
    for format in plain qext; do
        dir="$tmp/native"
        mkdir "$dir"
        git -C "$opus" archive HEAD | tar -x -C "$dir"
        sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$dir/Makefile.unix"
        qdefs="$defs"
        qflags="$flags"
        if [ "$format" = qext ]; then
            qdefs="$qdefs ENABLE_QEXT"
            qflags="$qflags -DENABLE_QEXT"
        fi
        make -s -C "$dir" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$qdefs" libopus.a
        cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_fixed_float.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
        "$tmp/oracle" >> "$tmp/expected"
        rm -rf "$dir"
    done
    if [ "$mode" = fixed24 ]; then
        sed 's/RES24:bool=false/RES24:bool=true/' "$test_dir/custom_fixed_float.blood.in" > "$tmp/blood/main.blood"
    else
        cp "$test_dir/custom_fixed_float.blood.in" "$tmp/blood/main.blood"
    fi
    (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 200
    echo "$mode: 200 custom float frames match native"
done
