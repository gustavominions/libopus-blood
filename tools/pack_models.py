#!/usr/bin/env python3
import argparse
import hashlib
import re
import struct
import tarfile

sha = "a5177ec6fb7d15058e99e57029746100121f68e4890b1467d4094aa336b6013e"
models = ("pitchdnn", "fargan", "plc", "dred_rdovae_enc", "dred_rdovae_dec",
          "lace", "nolace", "bbwenet", "lossgen")
types = {"float": (0, "f"), "int": (1, "i"), "opus_int8": (3, "b")}


def records(source, debug_float):
    arrays = re.findall(r"static const (float|int|opus_int8) (\w+)\[(\d+)\]\s*=\s*\{([^}]+)\};", source)
    names = {name for _, name, _, _ in arrays}
    for kind, name, count, values in arrays:
        if not debug_float and name.endswith("_weights_float") and name[:-5] + "int8" in names:
            continue
        values = [v.strip() for v in values.split(",") if v.strip()]
        if len(values) != int(count):
            raise ValueError(name)
        typeid, fmt = types[kind]
        cast = float if fmt == "f" else int
        data = struct.pack("<" + str(len(values)) + fmt, *(cast(v.removesuffix("f")) for v in values))
        padded = (len(data) + 63) // 64 * 64
        yield struct.pack("<4s4i44s", b"DNNw", 0, typeid, len(data), padded, name.encode("ascii"))
        yield data
        yield bytes(padded - len(data))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("archive")
    p.add_argument("output")
    p.add_argument("--model", choices=models, action="append")
    p.add_argument("--float", action="store_true", dest="debug_float")
    args = p.parse_args()
    with open(args.archive, "rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    if digest != sha:
        raise SystemExit("model archive checksum mismatch")
    with tarfile.open(args.archive, "r:gz") as archive, open(args.output, "wb") as out:
        for model in args.model or models:
            source = archive.extractfile("dnn/" + model + "_data.c").read().decode("ascii")
            for block in records(source, args.debug_float):
                out.write(block)


if __name__ == "__main__":
    main()
