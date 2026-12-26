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
for mode in float fixed16 fixed24; do
    defs='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
    flags='-DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES'
    fixed=
    if [ "$mode" != float ]; then
        fixed=FIXED_POINT=1
        flags="$flags -DFIXED_POINT"
    fi
    if [ "$mode" = fixed24 ]; then
        defs="$defs ENABLE_RES24"
        flags="$flags -DENABLE_RES24"
    fi
    : > "$tmp/expected"
    : > "$tmp/bands"
    : > "$tmp/clip"
    : > "$tmp/info"
    for format in plain qext; do
        dir="$tmp/native"
        mkdir "$dir"
        git -C "$opus" archive HEAD | tar -x -C "$dir"
        if [ "$mode" != float ]; then
            sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$dir/Makefile.unix"
        fi
        qdefs="$defs"
        qflags="$flags"
        if [ "$format" = qext ]; then
            qdefs="$qdefs ENABLE_QEXT"
            qflags="$qflags -DENABLE_QEXT"
        fi
        make -s -C "$dir" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$qdefs" libopus.a
        cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_mask.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
        "$tmp/oracle" >> "$tmp/expected"
        cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_bands.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
        "$tmp/oracle" >> "$tmp/bands"
        cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_analysis.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
        "$tmp/oracle" >> "$tmp/info"
        if [ "$mode" = float ]; then
            cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_clip.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
            "$tmp/oracle" >> "$tmp/clip"
        elif [ "$mode" = fixed24 ]; then
            cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_clip_fixed.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
            "$tmp/oracle" >> "$tmp/clip"
        fi
        rm -rf "$dir"
    done
    case "$mode" in
        float) cp "$test_dir/custom_mask.blood.in" "$tmp/blood/main.blood";;
        fixed16) cp "$test_dir/custom_mask_fixed.blood.in" "$tmp/blood/main.blood";;
        fixed24) sed 's/RES24:bool=false/RES24:bool=true/' "$test_dir/custom_mask_fixed.blood.in" > "$tmp/blood/main.blood";;
    esac
    (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 672
    echo "$mode: 672 custom mask and lfe packets match native"
    case "$mode" in
        float) cp "$test_dir/custom_analysis.blood.in" "$tmp/blood/main.blood";;
        fixed16) cp "$test_dir/custom_analysis_fixed.blood.in" "$tmp/blood/main.blood";;
        fixed24) sed 's/RES24:bool=false/RES24:bool=true/' "$test_dir/custom_analysis_fixed.blood.in" > "$tmp/blood/main.blood";;
    esac
    (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
    diff -u "$tmp/info" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 672
    echo "$mode: 672 custom analysis and silk info packets match native"
    case "$mode" in
        float) cp "$test_dir/custom_bands.blood.in" "$tmp/blood/main.blood";;
        fixed16) cp "$test_dir/custom_bands_fixed.blood.in" "$tmp/blood/main.blood";;
        fixed24) sed 's/RES24:bool=false/RES24:bool=true/' "$test_dir/custom_bands_fixed.blood.in" > "$tmp/blood/main.blood";;
    esac
    (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
    diff -u "$tmp/bands" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 1260
    echo "$mode: 1260 custom band and channel packets match native"
    if [ "$mode" = float ]; then
        cp "$test_dir/custom_clip.blood.in" "$tmp/blood/main.blood"
        (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
        diff -u "$tmp/clip" "$tmp/actual"
        test "$(wc -l < "$tmp/actual")" = 120
        echo "120 custom input clipping packets match native"
    elif [ "$mode" = fixed24 ]; then
        cp "$test_dir/custom_clip_fixed.blood.in" "$tmp/blood/main.blood"
        (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
        diff -u "$tmp/clip" "$tmp/actual"
        test "$(wc -l < "$tmp/actual")" = 120
        echo "120 custom fixed24 input clipping packets match native"
    fi
done
