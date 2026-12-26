#!/bin/sh
set -eu
vectors=$(cd "${1:?pass a local vector directory}" && pwd)
rate=${2:-48000}
case "$rate" in
    8000|12000|16000|24000|48000) ;;
    *) echo "invalid rate: $rate" >&2; exit 1 ;;
esac
for i in 01 02 03 04 05 06 07 08 09 10 11 12; do
    base="$vectors/testvector$i"
    test -s "$base.bit" || { echo "missing $base.bit" >&2; exit 1; }
    if [ ! -s "$base.dec" ] && [ ! -s "${base}m.dec" ]; then
        echo "missing reference for $base" >&2
        exit 1
    fi
done

root=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
mkdir "$tmp/tools"
cp "$root/tools/opus_demo.blood" "$root/tools/opus_compare.blood" "$tmp/tools/"
cd "$tmp"
blood build --release opus.tools.demo.main -o "$tmp/demo"
blood build --release opus.tools.compare.main -o "$tmp/compare"

for mode in float fixed; do
    for channels in 1 2; do
        for i in 01 02 03 04 05 06 07 08 09 10 11 12; do
            base="$vectors/testvector$i"
            set -- -d "$rate" "$channels" -ignore_extensions
            if [ "$mode" = fixed ]; then set -- "$@" -fixed; fi
            "$tmp/demo" "$@" "$base.bit" "$tmp/pcm"
            set -- -r "$rate"
            if [ "$channels" = 2 ]; then set -- -s "$@"; fi
            if [ -s "$base.dec" ] && "$tmp/compare" "$@" "$base.dec" "$tmp/pcm" >"$tmp/primary" 2>&1; then
                cat "$tmp/primary"
            elif [ -s "${base}m.dec" ] && "$tmp/compare" "$@" "${base}m.dec" "$tmp/pcm" >"$tmp/alternate" 2>&1; then
                cat "$tmp/alternate"
            else
                echo "$mode $channels $i: comparison failed" >&2
                cat "$tmp/primary" "$tmp/alternate" 2>/dev/null || :
                exit 1
            fi
            echo "$mode $channels $i: passed"
            rm -f "$tmp/primary" "$tmp/alternate"
        done
    done
done
