#!/usr/bin/env python3
import re
from pathlib import Path


def emit(name, values):
    lines = ["    " + ", ".join(values[i:i+8]) + ","
             for i in range(0, len(values), 8)]
    return f"priv const {name}: [f32; {len(values)}] = [\n" + "\n".join(lines) + "\n]\n"


def main():
    root = Path(__file__).resolve().parents[1] / "src" / "codec"
    source = (root / "opus_celt_float_fft.blood").read_text()
    raw = re.search(r"priv const CELT_NATIVE_FFT480[^=]*=\s*\[(.*?)\]", source, re.S).group(1)
    t = [v.strip() for v in raw.split(",") if v.strip()]
    assert len(t) == 960
    real, imag, offsets = [], [], []
    for radix, stages in ((3, (4, 8, 16, 32)), (4, (4, 8)), (5, (12, 24, 48, 96))):
        for m in stages:
            offsets.append(f"priv const CELT_TWIDDLE_{radix}_{m}: u64 = {len(real)}")
            step = 480 // (radix * m)
            for k in range(1, radix):
                for j in range(m):
                    at = 2 * k * j * step
                    real.append(t[at])
                    imag.append(t[at+1])
    assert len(real) == len(imag) == 876
    raw = re.search(r"priv const CELT_NATIVE_FFT960[^=]*=\s*\[(.*?)\]", source, re.S).group(1)
    t = [v.strip() for v in raw.split(",") if v.strip()]
    assert len(t) == 1920
    for radix, m in ((3,64), (4,16), (5,192)):
        offsets.append(f"priv const CELT_TWIDDLE_{radix}_{m}: u64 = {len(real)}")
        step = 960 // (radix * m)
        for k in range(1, radix):
            for j in range(m):
                at = 2 * k * j * step
                real.append(t[at])
                imag.append(t[at+1])
    text = "namespace opus\n\n" + "\n".join(offsets) + "\n\n"
    text += emit("CELT_STANDARD_TWIDDLE_R", real)
    text += "\n" + emit("CELT_STANDARD_TWIDDLE_I", imag)
    (root / "opus_celt_fft_twiddle.blood").write_text(text)


if __name__ == "__main__":
    main()
