#!/bin/sh
set -eu
baseline=$(cd "${1:?pass the baseline checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
build() {
    mkdir "$tmp/$2"
    cp "$1/package.blood" "$tmp/$2/"
    cp -R "$1/src" "$tmp/$2/"
    cp "$test_dir/stereo_one_bench.blood.in" "$tmp/$2/main.blood"
    (cd "$tmp/$2"; blood build opus.main --release -o "$tmp/$2-one")
    sed 's/OpusEncoder.new(/OpusFixedEncoder.new_res24(/;s/OpusEncScratch/OpusFixedEncScratch/;s/e.set_qext(false)/let _=e.set_qext(false)/' "$test_dir/stereo_rdo_bench.blood.in" > "$tmp/$2/main.blood"
    (cd "$tmp/$2"; blood build opus.main --release -o "$tmp/$2-codec")
}
build "$baseline" base
build "$root" port
python3 - "$tmp" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

root = sys.argv[1]
repeats = int(os.environ.get("REPEATS", "7"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
cases = [("one", (str(size),)) for size in (80, 320, 1275)]
cases += [("codec", args) for args in (
    ("48000", "2.5", "64000", "vbr", "corr"),
    ("48000", "2.5", "128000", "vbr", "corr"),
    ("48000", "2.5", "256000", "cbr", "corr"),
    ("96000", "2.5", "128000", "vbr", "corr"),
    ("48000", "5", "128000", "cbr", "corr"),
    ("48000", "10", "128000", "cbr", "corr"),
    ("48000", "20", "128000", "cbr", "corr"),
)]
for kind, args in cases:
    times = {name: [] for name in ("base", "port")}
    hashes = set()
    for r in range(repeats):
        for name in (("base", "port") if r % 2 == 0 else ("port", "base")):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            hashes.add(subprocess.check_output([f"{root}/{name}-{kind}", *args], text=True).strip())
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[name].append(1000 * (after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime))
    if len(hashes) != 1:
        raise SystemExit(f"checksum mismatch: {kind} {args}")
    a, b = (statistics.median(times[name]) for name in ("base", "port"))
    print(f"{kind} {' '.join(args)}: base {a:.2f} ms, port {b:.2f} ms, {a/b:.2f}x, exact")
PY
