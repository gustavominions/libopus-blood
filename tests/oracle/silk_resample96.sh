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
cc -O2 -DOPUS_BUILD -DENABLE_QEXT -DUSE_ALLOCA -I"$tmp/native/include" -I"$tmp/native/celt" -I"$tmp/native/silk" "$test_dir/silk_resample96.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/silk_resample96.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/oracle" > records.bin
blood run --release opus.main
if [ -n "${ARM64_CC:-}" ]; then
    BLOOD_CC="$ARM64_CC" blood build opus.main --release --target linux-arm64 -o "$tmp/arm"
    "${QEMU_AARCH64:-qemu-aarch64}" -L "${ARM64_SYSROOT:?set the arm64 runtime sysroot}" "$tmp/arm"
fi
if [ "${WASM:-0}" = 1 ]; then
    cap=$(($(wc -c < records.bin)+1))
    sed -i "s/std.sys.Stdio,std.sys.Fs/std.sys.Stdio/;s@let records=std.sys.Fs.read(\"records.bin\")?@let input=std.sys.Stdio.read_all_bytes($cap)?\\n    let records=input.view_of()@" main.blood
    cat > "$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({version:"preview1",args:["opus"],returnOnExit:true});
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module,wasi.getImportObject());
process.exitCode = wasi.start(instance);
JS
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
    node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" < records.bin
fi
