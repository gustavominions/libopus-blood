#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -DENABLE_QEXT -I"$tmp/native/include" "$test_dir/surround_encode_parity.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/surround_encode_parity.blood.in" "$tmp/blood/main.blood"
if [ "${QEXT:-0}" = 1 ]; then
    sed -i 's/OpusMultiEncoder.new_surround(/OpusMultiEncoder.new_surround_qext(/;s/OpusMultiEncoder.new(/OpusMultiEncoder.new_qext(/' "$tmp/blood/main.blood"
fi
(cd "$tmp/blood"; blood build --release opus.main -o "$tmp/port")
"$tmp/oracle" > "$tmp/expected"
BLOOD_THREADS="${BLOOD_THREADS:-4}" "$tmp/port" > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 1344
echo "1344 surround packets match native exactly"
"$tmp/oracle" low > "$tmp/expected"
BLOOD_THREADS="${BLOOD_THREADS:-4}" "$tmp/port" low > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 1440
echo "1440 low bitrate surround packets match native exactly"
for mode in fixed16 fixed24; do
    sed 's/OpusMultiEncoder/OpusFixedMultiEncoder/g' "$test_dir/surround_encode_parity.blood.in" > "$tmp/blood/main.blood"
    if [ "$mode" = fixed24 ]; then
        sed -i 's/OpusFixedMultiEncoder.new_surround(/OpusFixedMultiEncoder.new_surround_res24(/;s/OpusFixedMultiEncoder.new(/OpusFixedMultiEncoder.new_res24(/' "$tmp/blood/main.blood"
    fi
    (cd "$tmp/blood"; blood build --release opus.main -o "$tmp/port")
    BLOOD_THREADS="${BLOOD_THREADS:-4}" "$tmp/port" > "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 1344
    BLOOD_THREADS="${BLOOD_THREADS:-4}" "$tmp/port" low > "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 1440
    echo "$mode: 2784 ordered/parallel packets match exactly"
done
