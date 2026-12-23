#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Make the OnePlus 7T DTB accept the dtbo already on the phone.

The bootloader merges a dtbo entry written for the 4.14 kernel into the DTB.
Every label those overlays need is pointed at an inert node, which the kernel
drops at boot. This allows "fastboot boot" without writing any partition.
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import tempfile

DTBO_MAGIC = 0xD7B7AB1E
FDT_MAGIC = b"\xd0\x0d\xfe\xed"
SINK = "neptune-overlay-sink"


def run(*cmd):
    return subprocess.run([str(c) for c in cmd], check=True, capture_output=True, text=True).stdout


def load_overlays(paths):
    blobs = []
    for path in paths:
        raw = path.read_bytes()
        if raw[:4] == FDT_MAGIC:
            blobs.append(raw)
            continue
        magic, _, _, entry_size, count, offset = struct.unpack_from(">6I", raw)
        if magic != DTBO_MAGIC:
            raise SystemExit(f"{path}: neither a DTB overlay nor a dtbo image")
        for index in range(count):
            size, start = struct.unpack_from(">2I", raw, offset + index * entry_size)
            blobs.append(raw[start:start + size])
    return blobs


def block(text, name):
    """Return the span of a top-level node in dtc output."""
    match = re.search(rf"^\t{re.escape(name)} \{{.*?^\t\}};\n", text, re.M | re.S)
    return match.span() if match else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dtc-dir", type=Path, required=True)
    parser.add_argument("--dtb", type=Path, required=True)
    parser.add_argument("--dtbo", type=Path, nargs="+", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    dtc, apply = args.dtc_dir / "dtc", args.dtc_dir / "fdtoverlay"

    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        overlays, labels = [], set()
        for index, blob in enumerate(load_overlays(args.dtbo)):
            path = tmp / f"{index}.dtbo"
            path.write_bytes(blob)
            overlays.append(path)
            text = run(dtc, "-q", "-I", "dtb", "-O", "dts", path)
            if "target-path" in text:
                raise SystemExit(f"overlay {index} uses target-path, which bypasses the sink")
            span = block(text, "__fixups__")
            if span:
                labels.update(re.findall(r"^\t\t([\w-]+) =", text[slice(*span)], re.M))

        base = run(dtc, "-q", "-I", "dtb", "-O", "dts", args.dtb)
        span = block(base, "__symbols__")
        if span:
            base = base[:span[0]] + base[span[1]:]
        handles = [int(v, 16) for v in re.findall(r"\bphandle = <(0x[0-9a-f]+)>", base)]
        first = max(handles) + 1
        nodes, symbols = [], []
        for index, label in enumerate(sorted(labels)):
            nodes.append(f"\t\tn{index} {{ phandle = <{first + index:#x}>; }};\n")
            symbols.append(f'\t\t{label} = "/{SINK}/n{index}";\n')
        end = base.rindex("};")
        base = (base[:end] + f"\n\t{SINK} {{\n" + "".join(nodes) + "\t};\n\n\t__symbols__ {\n" +
                "".join(symbols) + "\t};\n" + base[end:])
        source = tmp / "out.dts"
        source.write_text(base)
        run(dtc, "-q", "-I", "dts", "-O", "dtb", "-o", args.output, source)

        # Everything outside the sink must survive every overlay unchanged.
        def native(path):
            text = run(dtc, "-q", "-s", "-I", "dtb", "-O", "dts", path)
            for name in (SINK, "__symbols__"):
                span = block(text, name)
                text = text[:span[0]] + text[span[1]:]
            return text

        want = native(args.output)
        for index, path in enumerate(overlays):
            merged = tmp / "merged.dtb"
            run(apply, "-i", args.output, "-o", merged, path)
            if native(merged) != want:
                raise SystemExit(f"overlay {index} changed native nodes")
    print(f"{args.output}: {len(labels)} labels, {len(overlays)} overlays verified")


if __name__ == "__main__":
    main()
