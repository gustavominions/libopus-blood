#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
model=$(realpath "${2:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights_blob_dred_decode.bin" --model pitchdnn --model fargan --model plc --model dred_rdovae_dec
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
flags=
case "${DRED_MODE:-celt}" in
    silk) flags=-DORACLE_SILK ;;
    silk_rates) flags=-DORACLE_SILK_RATES ;;
    hybrid) flags=-DORACLE_HYBRID ;;
    mixed) flags=-DORACLE_MIXED ;;
    celt) ;;
    *) exit 1 ;;
esac
if [ "${QEXT96:-0}" = 1 ]; then
    flags="$flags -DORACLE_QEXT96"
    sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_QEXT' "$opus/Makefile.unix"
fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 $flags -I"$opus/include" -I"$opus/dnn" -I"$opus/celt" "$test_dir/dred_decode.c" "$opus/libopus.a" -lm -o "$tmp/native"
cc -O2 -I"$opus/include" -I"$opus/dnn" -I"$opus/celt" "$test_dir/celt_neural.c" "$opus/libopus.a" -lm -o "$tmp/resample"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_decode.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/native" > records.bin
blood run --release opus.main
if [ "${WASM:-0}" = 1 ]; then
    weights=$(wc -c < weights_blob_dred_decode.bin)
    cat weights_blob_dred_decode.bin records.bin > "$tmp/input.bin"
    cap=$(($(wc -c < "$tmp/input.bin")+1))
    sed -i "s/std.sys.Stdio,std.sys.Fs/std.sys.Stdio/;s@let data=std.sys.Fs.read(\"weights_blob_dred_decode.bin\")?@let input=std.sys.Stdio.read_all_bytes($cap)?\\n    let data=input.view_of()[..$weights]@;s@let records=std.sys.Fs.read(\"records.bin\")?@let records=input.view_of()[$weights..]@" main.blood
    cat > "$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({version:"preview1",args:["opus"],returnOnExit:true});
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module,wasi.getImportObject());
process.exitCode=wasi.start(instance);
JS
    blood build opus.main --release -o "$tmp/dred-native"
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/dred.wasm"
    "$tmp/dred-native" < "$tmp/input.bin" > "$tmp/expected"
    node --no-warnings "$tmp/run.mjs" "$tmp/dred.wasm" < "$tmp/input.bin" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    printf 'dred native/wasm recovery matches exactly\n'
fi
if [ "${QEXT96:-0}" != 1 ]; then
    cp "$test_dir/celt_neural.blood.in" main.blood
    blood run --release opus.main > "$tmp/values"
    "$tmp/resample" weights_blob_dred_decode.bin < "$tmp/values"
fi
