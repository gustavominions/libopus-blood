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
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights_blob_dred_stream.bin" --model pitchdnn --model dred_rdovae_enc
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
flags=
if [ "${QEXT:-0}" = 1 ]; then flags=-DENABLE_QEXT; fi
defs="${flags#-D}"
if [ "${WEIGHTS:-0}" = 1 ]; then flags="$flags -DUSE_WEIGHTS_FILE"; defs="$defs USE_WEIGHTS_FILE"; fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$opus/include" -I"$opus/src" -I"$opus/celt" "$test_dir/dred_control.c" "$opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_control.blood.in" "$tmp/blood/main.blood"
if [ "${QEXT:-0}" = 1 ]; then sed -i 's/ORACLE_QEXT:bool=false/ORACLE_QEXT:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${WEIGHTS:-0}" = 1 ]; then sed -i 's/RELOAD:bool=false/RELOAD:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/native" weights_blob_dred_stream.bin > "$tmp/expected"
diff -u "$tmp/expected" "$tmp/values"
test "$(wc -l < "$tmp/values")" = 528
echo "528 dred control frames match native"
if [ "${WASM:-0}" = 1 ]; then
    cap=$(($(wc -c < weights_blob_dred_stream.bin)+1))
    sed -i "s/std.sys.Stdio,std.sys.Fs/std.sys.Stdio/;s@let data=std.sys.Fs.read(\"weights_blob_dred_stream.bin\")?@let input=std.sys.Stdio.read_all_bytes($cap)?\\n    let data=input.view_of()@" main.blood
    cat > "$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({version:"preview1",args:["opus"],returnOnExit:true});
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module,wasi.getImportObject());
process.exitCode = wasi.start(instance);
JS
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/dred.wasm"
    node --no-warnings "$tmp/run.mjs" "$tmp/dred.wasm" < weights_blob_dred_stream.bin > "$tmp/wasm"
    diff -u "$tmp/expected" "$tmp/wasm"
    echo "528 dred control frames match wasm"
fi
